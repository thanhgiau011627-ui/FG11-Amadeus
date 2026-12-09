package com.example.services

import android.util.Log
import com.example.ai.MoodEvents
import com.example.data.AppPreferencesRepo
import com.example.data.SmartHomeConfig
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch
import org.json.JSONObject
import java.io.ByteArrayOutputStream
import java.io.DataInputStream
import java.io.EOFException
import java.net.InetSocketAddress
import java.net.Socket
import java.util.concurrent.ConcurrentLinkedQueue
import kotlin.random.Random

enum class SmartHomeConnState {
    IDLE,
    NO_CREDENTIALS,
    CONNECTING,
    CONNECTED,
    ERROR
}

data class SmartHomeState(
    val connState: SmartHomeConnState = SmartHomeConnState.IDLE,
    val relays: List<Boolean> = listOf(false, false, false, false),
    val fxOn: Boolean = false,
    val stateKnown: Boolean = false,
    val lastMessage: String = "Standby (MQTT on-demand)"
)

class SmartHomeRepository(private val prefsRepo: AppPreferencesRepo) {
    companion object {
        private const val TAG = "SmartHomeRepo"
        private const val CMD_TOPIC = "dzes/feeds/MyHome"
        private const val STATE_TOPIC = "dzes/feeds/YourHome"
        private const val IDLE_DISCONNECT_MS = 12_000L
    }

    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.IO)
    private val rawQueue = ConcurrentLinkedQueue<String>()
    private val desiredRelays = IntArray(4) { -1 }

    private var workerJob: Job? = null
    @Volatile private var keepAliveFlag = false
    @Volatile private var lastActivityMs = 0L
    @Volatile private var currentRelays = BooleanArray(4)

    private val _state = MutableStateFlow(SmartHomeState())
    val state: StateFlow<SmartHomeState> = _state.asStateFlow()

    init {
        MoodEvents.onAngryExit {
            allOff()
        }
    }

    fun setKeepAlive(active: Boolean) {
        keepAliveFlag = active
        if (active) {
            touch()
        } else {
            lastActivityMs = System.currentTimeMillis()
        }
    }

    fun toggleRelay(idx: Int) {
        if (idx !in 0..3) return
        sendRaw("w$idx")
    }

    fun setRelay(idx: Int, on: Boolean) {
        if (idx !in 0..3) return
        desiredRelays[idx] = if (on) 1 else 0
        touch()
    }

    fun allOff() {
        for (i in 0..3) desiredRelays[i] = 0
        touch()
    }

    fun sendRaw(cmd: String) {
        if (cmd.isBlank()) return
        if (rawQueue.size < 8) {
            rawQueue.offer(cmd.take(16))
        }
        touch()
    }

    private fun touch() {
        lastActivityMs = System.currentTimeMillis()
        if (workerJob?.isActive == true) return
        workerJob = scope.launch { runSessionLoop() }
    }

    private suspend fun runSessionLoop() {
        val cfg: SmartHomeConfig = prefsRepo.getSmartHomeConfig()
        if (cfg.key.isBlank() || cfg.user.isBlank()) {
            _state.value = _state.value.copy(
                connState = SmartHomeConnState.NO_CREDENTIALS,
                lastMessage = "Missing Adafruit IO MQTT key in Config / Secrets"
            )
            rawQueue.clear()
            for (i in 0..3) desiredRelays[i] = -1
            return
        }

        while (scope.isActive && shouldStayConnected()) {
            var socket: Socket? = null
            try {
                _state.value = _state.value.copy(
                    connState = SmartHomeConnState.CONNECTING,
                    stateKnown = false,
                    lastMessage = "Connecting to ${cfg.host}:${cfg.port}..."
                )
                socket = Socket()
                socket.soTimeout = 3500
                socket.connect(InetSocketAddress(cfg.host, cfg.port), 5000)

                val input = DataInputStream(socket.getInputStream())
                val out = socket.getOutputStream()

                val clientId = "Amadeus_${Random.nextInt(0x100000, 0xFFFFFF).toString(16)}"
                out.write(buildConnectPacket(clientId, cfg.user, cfg.key))
                out.flush()

                val connAck = readPacket(input)
                if (connAck == null || (connAck.type != 2) || connAck.payload.size < 2 || connAck.payload[1].toInt() != 0) {
                    val code = connAck?.payload?.getOrNull(1)?.toInt() ?: -1
                    throw IllegalStateException("MQTT CONNACK rejected (code=$code)")
                }

                out.write(buildSubscribePacket(1, STATE_TOPIC))
                out.write(buildPublishPacket(CMD_TOPIC, "Ard"))
                out.flush()

                _state.value = _state.value.copy(
                    connState = SmartHomeConnState.CONNECTED,
                    lastMessage = "Connected (${cfg.user})"
                )

                var lastSync = System.currentTimeMillis()
                var lastCmd = 0L
                var lastPing = System.currentTimeMillis()
                val tries = IntArray(4)

                socket.soTimeout = 250
                while (scope.isActive && shouldStayConnected()) {
                    // 1. Drain inbound packets
                    try {
                        val pkt = readPacket(input)
                        if (pkt != null && pkt.type == 3) {
                            handlePublishPayload(pkt.payload)
                            lastActivityMs = System.currentTimeMillis()
                        }
                    } catch (_: java.net.SocketTimeoutException) {
                        // Normal non-blocking poll timeout
                    }

                    val now = System.currentTimeMillis()
                    if (!_state.value.stateKnown && now - lastSync >= 3200L) {
                        lastSync = now
                        out.write(buildPublishPacket(CMD_TOPIC, "Ard"))
                        out.flush()
                    }

                    // 2. Send queued raw commands
                    val raw = rawQueue.poll()
                    if (raw != null) {
                        out.write(buildPublishPacket(CMD_TOPIC, raw))
                        out.flush()
                        lastCmd = now
                        lastActivityMs = now
                    } else if (_state.value.stateKnown && now - lastCmd >= 400L) {
                        for (i in 0..3) {
                            val want = desiredRelays[i]
                            if (want < 0) continue
                            val cur = if (currentRelays[i]) 1 else 0
                            if (cur == want) {
                                desiredRelays[i] = -1
                                tries[i] = 0
                                continue
                            }
                            if (tries[i] >= 3) {
                                desiredRelays[i] = -1
                                tries[i] = 0
                                continue
                            }
                            out.write(buildPublishPacket(CMD_TOPIC, "w$i"))
                            out.flush()
                            tries[i]++
                            lastCmd = now
                            lastActivityMs = now
                            break
                        }
                    }

                    if (now - lastPing >= 20_000L) {
                        lastPing = now
                        out.write(byteArrayOf(0xC0.toByte(), 0x00))
                        out.flush()
                    }
                    delay(35)
                }

                runCatching {
                    out.write(byteArrayOf(0xE0.toByte(), 0x00))
                    out.flush()
                }
            } catch (e: Exception) {
                Log.w(TAG, "MQTT session error", e)
                _state.value = _state.value.copy(
                    connState = SmartHomeConnState.ERROR,
                    stateKnown = false,
                    lastMessage = e.localizedMessage ?: "MQTT connection failed"
                )
                delay(3500)
            } finally {
                runCatching { socket?.close() }
            }
        }

        _state.value = _state.value.copy(
            connState = SmartHomeConnState.IDLE,
            stateKnown = false,
            lastMessage = "Standby (MQTT disconnected)"
        )
    }

    private fun shouldStayConnected(): Boolean {
        if (keepAliveFlag) return true
        if (rawQueue.isNotEmpty() || desiredRelays.any { it >= 0 }) return true
        return System.currentTimeMillis() - lastActivityMs < IDLE_DISCONNECT_MS
    }

    private fun handlePublishPayload(payload: ByteArray) {
        if (payload.size < 2) return
        val topicLen = ((payload[0].toInt() and 0xFF) shl 8) or (payload[1].toInt() and 0xFF)
        if (payload.size < 2 + topicLen) return
        val body = String(payload, 2 + topicLen, payload.size - (2 + topicLen), Charsets.UTF_8).trim()
        runCatching {
            val obj = JSONObject(body)
            val arr = obj.optJSONArray("r")
            val newRelays = currentRelays.copyOf()
            var gotR = false
            if (arr != null && arr.length() >= 4) {
                for (i in 0..3) newRelays[i] = arr.optInt(i, 0) != 0
                gotR = true
            }
            val fx = if (obj.has("fx")) obj.optInt("fx", 0) != 0 else _state.value.fxOn
            currentRelays = newRelays
            _state.value = _state.value.copy(
                relays = newRelays.toList(),
                fxOn = fx,
                stateKnown = gotR || _state.value.stateKnown,
                lastMessage = "Synced ${newRelays.count { it }}/4 ON" + if (fx) " • FX ON" else ""
            )
        }
    }

    private data class MqttPacket(val type: Int, val payload: ByteArray)

    private fun readPacket(input: DataInputStream): MqttPacket? {
        val header = try {
            input.readUnsignedByte()
        } catch (_: EOFException) {
            return null
        }
        var multiplier = 1
        var value = 0
        var digit: Int
        do {
            digit = input.readUnsignedByte()
            value += (digit and 127) * multiplier
            multiplier *= 128
        } while ((digit and 128) != 0)
        val payload = ByteArray(value)
        input.readFully(payload)
        return MqttPacket(header ushr 4, payload)
    }

    private fun writeUtf8(out: ByteArrayOutputStream, str: String) {
        val bytes = str.toByteArray(Charsets.UTF_8)
        out.write((bytes.size ushr 8) and 0xFF)
        out.write(bytes.size and 0xFF)
        out.write(bytes)
    }

    private fun writeRemainingLength(out: ByteArrayOutputStream, len: Int) {
        var x = len
        do {
            var d = x % 128
            x /= 128
            if (x > 0) d = d or 128
            out.write(d)
        } while (x > 0)
    }

    private fun buildConnectPacket(clientId: String, user: String, pass: String): ByteArray {
        val varAndPayload = ByteArrayOutputStream()
        writeUtf8(varAndPayload, "MQTT")
        varAndPayload.write(4) // 3.1.1
        var flags = 0x02 // clean session
        if (user.isNotEmpty()) flags = flags or 0x80
        if (pass.isNotEmpty()) flags = flags or 0x40
        varAndPayload.write(flags)
        varAndPayload.write(0)
        varAndPayload.write(30) // keepAlive 30s
        writeUtf8(varAndPayload, clientId)
        if (user.isNotEmpty()) writeUtf8(varAndPayload, user)
        if (pass.isNotEmpty()) writeUtf8(varAndPayload, pass)
        val body = varAndPayload.toByteArray()

        val pkt = ByteArrayOutputStream()
        pkt.write(0x10)
        writeRemainingLength(pkt, body.size)
        pkt.write(body)
        return pkt.toByteArray()
    }

    private fun buildSubscribePacket(msgId: Int, topic: String): ByteArray {
        val bodyOut = ByteArrayOutputStream()
        bodyOut.write((msgId ushr 8) and 0xFF)
        bodyOut.write(msgId and 0xFF)
        writeUtf8(bodyOut, topic)
        bodyOut.write(0)
        val body = bodyOut.toByteArray()

        val pkt = ByteArrayOutputStream()
        pkt.write(0x82)
        writeRemainingLength(pkt, body.size)
        pkt.write(body)
        return pkt.toByteArray()
    }

    private fun buildPublishPacket(topic: String, msg: String): ByteArray {
        val bodyOut = ByteArrayOutputStream()
        writeUtf8(bodyOut, topic)
        bodyOut.write(msg.toByteArray(Charsets.UTF_8))
        val body = bodyOut.toByteArray()

        val pkt = ByteArrayOutputStream()
        pkt.write(0x30)
        writeRemainingLength(pkt, body.size)
        pkt.write(body)
        return pkt.toByteArray()
    }
}
