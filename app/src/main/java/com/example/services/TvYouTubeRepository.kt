package com.example.services

import android.util.Log
import com.example.BuildConfig
import com.example.data.AppPreferencesRepo
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.launch
import org.json.JSONObject
import java.net.DatagramPacket
import java.net.DatagramSocket
import java.net.HttpURLConnection
import java.net.InetAddress
import java.net.URL
import java.net.URLEncoder
import kotlin.random.Random

enum class TvAction(val key: String) {
    NONE("none"),
    POWER_ON("power_on"),
    OPEN_YOUTUBE("open_youtube"),
    CLOSE_YOUTUBE("close_youtube");

    companion object {
        fun fromKey(key: String?): TvAction =
            entries.firstOrNull { it.key.equals(key?.trim(), ignoreCase = true) } ?: NONE
    }
}

sealed interface TvStatus {
    data object Idle : TvStatus
    data class Running(val action: TvAction, val detail: String) : TvStatus
    data class Success(val detail: String) : TvStatus
    data class Failed(val reason: String) : TvStatus
}

class TvYouTubeRepository(private val prefsRepo: AppPreferencesRepo) {
    companion object {
        private const val TAG = "TvYouTubeRepo"
        private val FALLBACK_IDS = listOf(
            "TPkV1_PpMlU", "reNj7XMgLOU", "0GOUzmIUjpM",
            "cgjefcu4lAU", "wIY4xSHhZmg", "L8DG8WmEcaw", "svXKi8WxAwY"
        )
        private val SEARCH_QUERIES = listOf(
            "Steins Gate OST",
            "anime lo-fi mix",
            "Frieren soundtrack",
            "Japanese city pop mix",
            "anime opening compilation"
        )
    }

    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
    private val _status = MutableStateFlow<TvStatus>(TvStatus.Idle)
    val status: StateFlow<TvStatus> = _status.asStateFlow()

    fun request(action: TvAction): Boolean {
        if (action == TvAction.NONE) return false
        if (_status.value is TvStatus.Running) return false
        _status.value = TvStatus.Running(action, "Scanning LAN for DIAL TV...")
        scope.launch { execute(action) }
        return true
    }

    suspend fun refillPoolIfNeeded(minCount: Int = 5) {
        val cfg = prefsRepo.getTvConfig()
        val pool = parseIds(cfg.ytPool).toMutableList()
        if (pool.size >= minCount) return
        val used = parseIds(cfg.ytUsed).toSet()

        val apiKey = BuildConfig.YT_API_KEY.takeUnless { it == "YOUR_YOUTUBE_API_KEY" }.orEmpty()
        if (apiKey.isNotBlank()) {
            val query = SEARCH_QUERIES.random()
            runCatching {
                val url = "https://www.googleapis.com/youtube/v3/search?part=id&type=video&maxResults=12" +
                    "&q=${URLEncoder.encode(query, "UTF-8")}&key=${URLEncoder.encode(apiKey, "UTF-8")}"
                val conn = (URL(url).openConnection() as HttpURLConnection).apply {
                    connectTimeout = 5000
                    readTimeout = 5000
                }
                if (conn.responseCode == 200) {
                    val text = conn.inputStream.bufferedReader().use { it.readText() }
                    val items = JSONObject(text).optJSONArray("items")
                    if (items != null) {
                        for (i in 0 until items.length()) {
                            val vid = items.getJSONObject(i).optJSONObject("id")?.optString("videoId").orEmpty()
                            if (vid.length == 11 && vid !in pool && vid !in used) {
                                pool += vid
                            }
                        }
                    }
                }
                conn.disconnect()
            }.onFailure { Log.w(TAG, "YouTube search failed", it) }
        }

        if (pool.isEmpty()) {
            pool += FALLBACK_IDS.filter { it !in used }.ifEmpty { FALLBACK_IDS }
        }
        prefsRepo.saveYouTubeLists(pool.joinToString(","), cfg.ytUsed)
    }

    private suspend fun execute(action: TvAction) {
        val cfg = prefsRepo.getTvConfig()
        val savedIp = cfg.ip.trim()
        val macBytes = parseMac(cfg.mac)

        if (savedIp.isBlank() && macBytes == null) {
            _status.value = TvStatus.Failed("Configure TV IP / MAC in System Config first.")
            return
        }

        if (trySendCommand(action, savedIp, macBytes)) return

        if (action == TvAction.CLOSE_YOUTUBE || macBytes == null) {
            _status.value = TvStatus.Failed("TV did not respond to DIAL request.")
            return
        }

        _status.value = TvStatus.Running(action, "Sending Wake-on-LAN to ${cfg.mac}...")
        sendWol(macBytes)
        val deadline = System.currentTimeMillis() + 30_000L
        var lastWol = System.currentTimeMillis()
        while (System.currentTimeMillis() < deadline) {
            delay(3000)
            if (trySendCommand(action, savedIp, macBytes)) return
            if (System.currentTimeMillis() - lastWol > 12_000L) {
                lastWol = System.currentTimeMillis()
                sendWol(macBytes)
            }
        }
        _status.value = TvStatus.Failed("TV did not wake within 30s.")
    }

    private suspend fun trySendCommand(action: TvAction, savedIp: String, mac: ByteArray?): Boolean {
        val found = ssdpFindTv(savedIp, mac) ?: return false
        if (found.ip != savedIp && found.ip.isNotBlank()) {
            prefsRepo.saveTvEndpoint(found.ip, prefsRepo.getTvConfig().mac)
        }
        if (action == TvAction.POWER_ON) {
            _status.value = TvStatus.Success("TV is awake at ${found.ip}")
            return true
        }
        val appBase = resolveDialAppBase(found.location) ?: return false
        if (action == TvAction.CLOSE_YOUTUBE) {
            val code = httpCall("DELETE", "${appBase}YouTube/run", null)
            return if (code in listOf(200, 201, 404)) {
                _status.value = TvStatus.Success("YouTube closed on TV")
                true
            } else false
        }

        // OPEN_YOUTUBE
        refillPoolIfNeeded()
        val cfg = prefsRepo.getTvConfig()
        val pool = parseIds(cfg.ytPool).toMutableList()
        val used = parseIds(cfg.ytUsed).toMutableList()
        var chosenId: String? = null
        while (pool.isNotEmpty()) {
            val idx = Random.nextInt(pool.size)
            val candidate = pool.removeAt(idx)
            if (checkOEmbedExists(candidate)) {
                chosenId = candidate
                break
            }
        }
        val body = if (chosenId != null) "v=$chosenId" else ""
        val code = httpCall("POST", "${appBase}YouTube", body)
        if (code == 200 || code == 201) {
            if (chosenId != null) {
                used += chosenId
                prefsRepo.saveYouTubeLists(pool.joinToString(","), used.takeLast(50).joinToString(","))
            }
            _status.value = TvStatus.Success(
                if (chosenId != null) "Playing YouTube ($chosenId) on TV" else "Opened YouTube on TV"
            )
            return true
        }
        return false
    }

    private data class SsdpHit(val ip: String, val location: String)

    private fun ssdpFindTv(savedIp: String, mac: ByteArray?): SsdpHit? {
        val socket = DatagramSocket()
        socket.soTimeout = 700
        return try {
            val msearch = (
                "M-SEARCH * HTTP/1.1\r\n" +
                    "HOST: 239.255.255.250:1900\r\n" +
                    "MAN: \"ssdp:discover\"\r\n" +
                    "MX: 2\r\n" +
                    "ST: urn:dial-multiscreen-org:service:dial:1\r\n\r\n"
                ).toByteArray(Charsets.UTF_8)
            val mcast = InetAddress.getByName("239.255.255.250")
            repeat(2) {
                runCatching { socket.send(DatagramPacket(msearch, msearch.size, mcast, 1900)) }
                if (savedIp.isNotBlank()) {
                    runCatching {
                        socket.send(DatagramPacket(msearch, msearch.size, InetAddress.getByName(savedIp), 1900))
                    }
                }
            }
            val deadline = System.currentTimeMillis() + 2600L
            val buf = ByteArray(1536)
            while (System.currentTimeMillis() < deadline) {
                val pkt = DatagramPacket(buf, buf.size)
                try {
                    socket.receive(pkt)
                } catch (_: Exception) {
                    continue
                }
                val text = String(pkt.data, 0, pkt.length, Charsets.UTF_8)
                if (!text.contains("dial-multiscreen", ignoreCase = true)) continue
                val remoteIp = pkt.address.hostAddress.orEmpty()
                val wakeup = extractHeader(text, "WAKEUP")
                val macMatch = if (mac != null && wakeup != null) {
                    val m = Regex("MAC=([0-9A-Fa-f:-]{17})").find(wakeup)?.groupValues?.getOrNull(1)
                    parseMac(m.orEmpty())?.contentEquals(mac) == true
                } else false
                if ((savedIp.isNotBlank() && remoteIp == savedIp) || macMatch) {
                    val loc = extractHeader(text, "LOCATION") ?: continue
                    return SsdpHit(remoteIp, loc)
                }
            }
            null
        } catch (e: Exception) {
            Log.w(TAG, "SSDP error", e)
            null
        } finally {
            runCatching { socket.close() }
        }
    }

    private fun resolveDialAppBase(location: String): String? {
        return runCatching {
            val conn = (URL(location).openConnection() as HttpURLConnection).apply {
                requestMethod = "GET"
                connectTimeout = 3500
                readTimeout = 3500
            }
            val code = conn.responseCode
            val appUrl = conn.getHeaderField("Application-URL")
            conn.disconnect()
            if (code == 200 && !appUrl.isNullOrBlank()) {
                if (appUrl.endsWith("/")) appUrl else "$appUrl/"
            } else null
        }.getOrNull()
    }

    private fun httpCall(method: String, targetUrl: String, body: String?): Int {
        return runCatching {
            val conn = (URL(targetUrl).openConnection() as HttpURLConnection).apply {
                requestMethod = method
                connectTimeout = 3500
                readTimeout = 3500
                if (body != null) {
                    doOutput = true
                    setRequestProperty("Content-Type", "text/plain; charset=utf-8")
                    outputStream.use { it.write(body.toByteArray(Charsets.UTF_8)) }
                }
            }
            val code = conn.responseCode
            conn.disconnect()
            code
        }.getOrDefault(0)
    }

    private fun checkOEmbedExists(videoId: String): Boolean {
        return runCatching {
            val url = "https://www.youtube.com/oembed?url=https://www.youtube.com/watch?v=$videoId&format=json"
            val conn = (URL(url).openConnection() as HttpURLConnection).apply {
                requestMethod = "GET"
                connectTimeout = 3000
                readTimeout = 3000
            }
            val code = conn.responseCode
            conn.disconnect()
            code != 404 && code != 401
        }.getOrDefault(true)
    }

    private fun sendWol(mac: ByteArray) {
        val pkt = ByteArray(102)
        for (i in 0 until 6) pkt[i] = 0xFF.toByte()
        for (i in 0 until 16) {
            System.arraycopy(mac, 0, pkt, 6 + i * 6, 6)
        }
        runCatching {
            DatagramSocket().use { s ->
                s.broadcast = true
                val target = InetAddress.getByName("255.255.255.255")
                repeat(3) {
                    s.send(DatagramPacket(pkt, pkt.size, target, 9))
                }
            }
        }
    }

    private fun extractHeader(raw: String, name: String): String? {
        return raw.lineSequence()
            .firstOrNull { it.startsWith("$name:", ignoreCase = true) }
            ?.substringAfter(":")?.trim()
    }

    private fun parseMac(s: String): ByteArray? {
        val cleaned = s.trim().replace("-", ":")
        val parts = cleaned.split(":")
        if (parts.size != 6) return null
        return runCatching {
            ByteArray(6) { parts[it].toInt(16).toByte() }
        }.getOrNull()
    }

    private fun parseIds(csv: String): List<String> =
        csv.split(",", "\n", " ")
            .map { it.trim() }
            .filter { it.length == 11 }
            .distinct()
}
