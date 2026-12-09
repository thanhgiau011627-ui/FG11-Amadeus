package com.example.services

import android.content.Context
import android.media.MediaPlayer
import android.net.Uri
import android.provider.OpenableColumns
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
import java.io.File
import java.io.FileOutputStream
import kotlin.math.PI
import kotlin.math.abs
import kotlin.math.sin
import kotlin.random.Random

enum class RepeatMode(val label: String) {
    ALL("ALL"),
    ONE("ONE"),
    SHUF("SHUF")
}

data class AudioTrackItem(
    val id: String,
    val title: String,
    val subtitle: String,
    val uri: Uri,
    val isBuiltIn: Boolean = false
)

data class MusicPlayerState(
    val tracks: List<AudioTrackItem> = emptyList(),
    val currentIndex: Int = 0,
    val isPlaying: Boolean = false,
    val positionMs: Int = 0,
    val durationMs: Int = 1,
    val repeatMode: RepeatMode = RepeatMode.ALL,
    val error: String? = null
) {
    val currentTrack: AudioTrackItem? get() = tracks.getOrNull(currentIndex)
}

class MusicPlayerManager(private val context: Context) {
    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.Main.immediate)
    private var mediaPlayer: MediaPlayer? = null
    private var tickerJob: Job? = null

    private val _state = MutableStateFlow(MusicPlayerState())
    val state: StateFlow<MusicPlayerState> = _state.asStateFlow()

    private val _spectrum = MutableStateFlow(FloatArray(16) { 0f })
    val spectrum: StateFlow<FloatArray> = _spectrum.asStateFlow()

    private val decayBins = FloatArray(16)

    init {
        scope.launch(Dispatchers.IO) {
            val builtIn = ensureBuiltInSynthTracks()
            _state.value = _state.value.copy(tracks = builtIn)
        }
    }

    fun addPickedUris(uris: List<Uri>) {
        if (uris.isEmpty()) return
        val added = uris.map { uri ->
            runCatching {
                context.contentResolver.takePersistableUriPermission(
                    uri,
                    android.content.Intent.FLAG_GRANT_READ_URI_PERMISSION
                )
            }
            val name = queryDisplayName(uri)
            AudioTrackItem(
                id = uri.toString(),
                title = name.substringBeforeLast("."),
                subtitle = "Imported Audio",
                uri = uri,
                isBuiltIn = false
            )
        }
        val merged = (_state.value.tracks + added).distinctBy { it.id }
        _state.value = _state.value.copy(tracks = merged, error = null)
        if (!_state.value.isPlaying && added.isNotEmpty()) {
            val firstNewIdx = merged.indexOfFirst { it.id == added.first().id }.coerceAtLeast(0)
            playTrack(firstNewIdx)
        }
    }

    fun playTrack(index: Int) {
        val list = _state.value.tracks
        if (list.isEmpty()) return
        val safeIdx = ((index % list.size) + list.size) % list.size
        val item = list[safeIdx]

        releasePlayer()
        runCatching {
            val mp = MediaPlayer().apply {
                setDataSource(context, item.uri)
                prepare()
                setOnCompletionListener { onTrackCompleted() }
                start()
            }
            mediaPlayer = mp
            _state.value = _state.value.copy(
                currentIndex = safeIdx,
                isPlaying = true,
                positionMs = 0,
                durationMs = mp.duration.coerceAtLeast(1),
                error = null
            )
            startTicker()
        }.onFailure { err ->
            _state.value = _state.value.copy(
                isPlaying = false,
                error = err.localizedMessage ?: "Failed to play ${item.title}"
            )
        }
    }

    fun togglePlayPause() {
        val mp = mediaPlayer
        if (mp == null) {
            playTrack(_state.value.currentIndex)
            return
        }
        if (mp.isPlaying) {
            mp.pause()
            _state.value = _state.value.copy(isPlaying = false)
        } else {
            mp.start()
            _state.value = _state.value.copy(isPlaying = true)
            startTicker()
        }
    }

    fun next() {
        val s = _state.value
        if (s.tracks.isEmpty()) return
        val nextIdx = when (s.repeatMode) {
            RepeatMode.SHUF -> if (s.tracks.size > 1) {
                var r = Random.nextInt(s.tracks.size)
                if (r == s.currentIndex) r = (r + 1) % s.tracks.size
                r
            } else 0
            else -> (s.currentIndex + 1) % s.tracks.size
        }
        playTrack(nextIdx)
    }

    fun prev() {
        val s = _state.value
        if (s.tracks.isEmpty()) return
        if (s.positionMs > 3000) {
            seekTo(0)
            return
        }
        val prevIdx = (s.currentIndex - 1 + s.tracks.size) % s.tracks.size
        playTrack(prevIdx)
    }

    fun seekTo(ms: Int) {
        val mp = mediaPlayer ?: return
        val clamped = ms.coerceIn(0, _state.value.durationMs)
        runCatching { mp.seekTo(clamped) }
        _state.value = _state.value.copy(positionMs = clamped)
    }

    fun cycleRepeatMode() {
        val next = when (_state.value.repeatMode) {
            RepeatMode.ALL -> RepeatMode.ONE
            RepeatMode.ONE -> RepeatMode.SHUF
            RepeatMode.SHUF -> RepeatMode.ALL
        }
        _state.value = _state.value.copy(repeatMode = next)
    }

    private fun onTrackCompleted() {
        val s = _state.value
        if (s.tracks.isEmpty()) return
        when (s.repeatMode) {
            RepeatMode.ONE -> playTrack(s.currentIndex)
            RepeatMode.ALL -> next()
            RepeatMode.SHUF -> next()
        }
    }

    private fun startTicker() {
        tickerJob?.cancel()
        tickerJob = scope.launch {
            while (isActive) {
                val mp = mediaPlayer
                val playing = mp?.isPlaying == true
                if (playing && mp != null) {
                    val pos = runCatching { mp.currentPosition }.getOrDefault(0)
                    val dur = runCatching { mp.duration }.getOrDefault(1).coerceAtLeast(1)
                    _state.value = _state.value.copy(positionMs = pos, durationMs = dur, isPlaying = true)
                    val t = pos / 1000.0
                    for (b in 0 until 16) {
                        val target = (0.30f + 0.55f * abs(sin(t * (2.6 + b * 0.45) + b * 0.7)).toFloat() +
                            Random.nextFloat() * 0.15f).coerceIn(0.06f, 1f)
                        decayBins[b] = decayBins[b] * 0.55f + target * 0.45f
                    }
                    _spectrum.value = decayBins.copyOf()
                } else {
                    var any = false
                    for (b in 0 until 16) {
                        decayBins[b] = (decayBins[b] * 0.80f).let { if (it < 0.01f) 0f else it }
                        if (decayBins[b] > 0f) any = true
                    }
                    _spectrum.value = decayBins.copyOf()
                    if (!any && !_state.value.isPlaying) break
                }
                delay(50)
            }
        }
    }

    private fun releasePlayer() {
        tickerJob?.cancel()
        runCatching {
            mediaPlayer?.stop()
            mediaPlayer?.release()
        }
        mediaPlayer = null
    }

    private fun queryDisplayName(uri: Uri): String {
        context.contentResolver.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use { c ->
            if (c.moveToFirst()) {
                val idx = c.getColumnIndex(OpenableColumns.DISPLAY_NAME)
                if (idx >= 0) return c.getString(idx) ?: "Audio Track"
            }
        }
        return uri.lastPathSegment ?: "Audio Track"
    }

    private fun ensureBuiltInSynthTracks(): List<AudioTrackItem> {
        val dir = File(context.cacheDir, "amadeus_synth").apply { mkdirs() }
        val defs = listOf(
            Triple("steiner_8bit.wav", "Gate of Steiner (Lab Synth)", intArrayOf(330, 392, 440, 494, 440, 392, 330, 294)),
            Triple("neural_link.wav", "Amadeus Neural Pulse", intArrayOf(262, 330, 392, 523, 494, 392, 330, 262)),
            Triple("divergence_chime.wav", "Divergence 1.048596", intArrayOf(440, 523, 659, 587, 523, 440, 392, 440))
        )
        return defs.map { (fileName, title, notes) ->
            val file = File(dir, fileName)
            if (!file.exists() || file.length() < 1000L) {
                writeSynthWav(file, notes)
            }
            AudioTrackItem(
                id = "builtin:$fileName",
                title = title,
                subtitle = "Future Gadget Lab Built-in",
                uri = Uri.fromFile(file),
                isBuiltIn = true
            )
        }
    }

    private fun writeSynthWav(file: File, notesHz: IntArray) {
        val sampleRate = 22050
        val noteSamples = sampleRate / 3
        val loops = 3
        val totalSamples = notesHz.size * noteSamples * loops
        val dataBytes = totalSamples * 2
        val header = ByteArray(44)
        fun putInt(offset: Int, v: Int) {
            header[offset] = (v and 0xFF).toByte()
            header[offset + 1] = ((v ushr 8) and 0xFF).toByte()
            header[offset + 2] = ((v ushr 16) and 0xFF).toByte()
            header[offset + 3] = ((v ushr 24) and 0xFF).toByte()
        }
        fun putShort(offset: Int, v: Int) {
            header[offset] = (v and 0xFF).toByte()
            header[offset + 1] = ((v ushr 8) and 0xFF).toByte()
        }
        "RIFF".toByteArray().copyInto(header, 0)
        putInt(4, 36 + dataBytes)
        "WAVEfmt ".toByteArray().copyInto(header, 8)
        putInt(16, 16)
        putShort(20, 1)
        putShort(22, 1)
        putInt(24, sampleRate)
        putInt(28, sampleRate * 2)
        putShort(32, 2)
        putShort(34, 16)
        "data".toByteArray().copyInto(header, 36)
        putInt(40, dataBytes)

        val pcm = ByteArray(dataBytes)
        var sIdx = 0
        repeat(loops) {
            for (freq in notesHz) {
                for (i in 0 until noteSamples) {
                    val t = i.toDouble() / sampleRate
                    val env = ((1.0 - i.toDouble() / noteSamples) * 0.75 + 0.15).coerceIn(0.0, 1.0)
                    val tone = 0.65 * sin(2.0 * PI * freq * t) + 0.25 * sin(2.0 * PI * (freq * 1.5) * t)
                    val sample = (tone * env * 11000.0).toInt().coerceIn(-32767, 32767)
                    val p = sIdx * 2
                    pcm[p] = (sample and 0xFF).toByte()
                    pcm[p + 1] = ((sample ushr 8) and 0xFF).toByte()
                    sIdx++
                }
            }
        }
        FileOutputStream(file).use {
            it.write(header)
            it.write(pcm)
        }
    }
}
