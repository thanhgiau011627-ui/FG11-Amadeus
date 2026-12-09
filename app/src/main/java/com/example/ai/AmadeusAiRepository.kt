package com.example.ai

import android.content.Context
import android.content.Intent
import android.os.Bundle
import android.speech.RecognitionListener
import android.speech.RecognizerIntent
import android.speech.SpeechRecognizer
import android.speech.tts.TextToSpeech
import android.speech.tts.UtteranceProgressListener
import android.util.Log
import com.example.data.AiUserConfig
import com.google.firebase.Firebase
import com.google.firebase.ai.GenerativeModel
import com.google.firebase.ai.ai
import com.google.firebase.ai.type.Content
import com.google.firebase.ai.type.QuotaExceededException
import com.google.firebase.ai.type.RequestTimeoutException
import com.google.firebase.ai.type.Schema
import com.google.firebase.ai.type.ServerException
import com.google.firebase.ai.type.ThinkingLevel
import com.google.firebase.ai.type.content
import com.google.firebase.ai.type.generationConfig
import com.google.firebase.ai.type.thinkingConfig
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.TimeoutCancellationException
import kotlinx.coroutines.currentCoroutineContext
import kotlinx.coroutines.delay
import kotlinx.coroutines.ensureActive
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch
import kotlinx.coroutines.withTimeout
import org.json.JSONObject
import java.util.Locale
import kotlin.math.abs
import kotlin.math.sin
import kotlin.random.Random

data class AmadeusStructuredResult(
    val reply: String,
    val mood: AmadeusMood,
    val openScreen: String,
    val giveTokens: Int,
    val tvAction: String,
    val setPersona: String
)

data class ChatHistoryEntry(
    val isUser: Boolean,
    val text: String,
    val mood: AmadeusMood = AmadeusMood.CALM
)

enum class AmadeusStage {
    IDLE,
    LISTEN,
    USER,
    THINK,
    TALK,
    MUTED
}

class AmadeusAiRepository(private val context: Context) {
    companion object {
        private const val TAG = "AmadeusAiRepo"
        private const val PRIMARY_TIMEOUT_MS = 25_000L
        private const val FALLBACK_TIMEOUT_MS = 35_000L
        private val TRANSIENT_HTTP_STATUS_REGEX = Regex("\\b(?:429|503|504)\\b")
        private val NON_TRANSIENT_HTTP_STATUS_REGEX = Regex("\\b(?:400|401|403)\\b")
        private val TRANSIENT_PHRASES = listOf(
            "unavailable", "overloaded", "high demand",
            "resource exhausted", "resource_exhausted",
            "quota", "rate limit", "too many requests", "deadline exceeded"
        )
    }

    private val scope = CoroutineScope(SupervisorJob() + Dispatchers.Main.immediate)

    private val responseSchema = Schema.obj(
        properties = mapOf(
            "reply" to Schema.string(description = "In-character spoken response (concise, natural, 1-3 sentences unless explanation requested)"),
            "mood" to Schema.enumeration(
                values = listOf("calm", "shy", "angry", "happy", "sad", "sleepy"),
                description = "Emotional expression of the persona"
            ),
            "open_screen" to Schema.enumeration(
                values = listOf("none", "volume", "steins_gate", "lab_members", "amadeus"),
                description = "Screen to open when user explicitly asks, otherwise 'none'"
            ),
            "give_tokens" to Schema.integer(description = "Optional token gift 0..50 (0 if not gifting)"),
            "tv_action" to Schema.enumeration(
                values = listOf("none", "power_on", "open_youtube", "close_youtube"),
                description = "TV control action when explicitly requested, otherwise 'none'"
            ),
            "set_persona" to Schema.enumeration(
                values = listOf("none", "kurisu", "frieren"),
                description = "Target persona ID when explicitly asked to switch character, otherwise 'none'"
            )
        )
    )

    private val history = mutableListOf<Content>()
    private val _chatHistory = MutableStateFlow<List<ChatHistoryEntry>>(emptyList())
    val chatHistory: StateFlow<List<ChatHistoryEntry>> = _chatHistory.asStateFlow()

    private val _voiceLevel = MutableStateFlow(0)
    val voiceLevel: StateFlow<Int> = _voiceLevel.asStateFlow()

    private val _isSpeaking = MutableStateFlow(false)
    val isSpeaking: StateFlow<Boolean> = _isSpeaking.asStateFlow()

    private val _isListening = MutableStateFlow(false)
    val isListening: StateFlow<Boolean> = _isListening.asStateFlow()

    private var tts: TextToSpeech? = null
    private var ttsReady = false
    private var lipSyncJob: Job? = null
    private var speechRecognizer: SpeechRecognizer? = null

    init {
        tts = TextToSpeech(context.applicationContext) { status ->
            if (status == TextToSpeech.SUCCESS) {
                ttsReady = true
                tts?.setLanguage(Locale.US)
            }
        }
        tts?.setOnUtteranceProgressListener(object : UtteranceProgressListener() {
            override fun onStart(utteranceId: String?) {
                _isSpeaking.value = true
                startLipSyncOscillator()
            }

            override fun onDone(utteranceId: String?) {
                stopLipSyncOscillator()
            }

            @Deprecated("Deprecated in Java")
            override fun onError(utteranceId: String?) {
                stopLipSyncOscillator()
            }
        })
    }

    fun clearConversation() {
        history.clear()
        _chatHistory.value = emptyList()
    }

    fun stopSpeaking() {
        runCatching { tts?.stop() }
        stopLipSyncOscillator()
    }

    fun speak(text: String, cfg: AiUserConfig, muted: Boolean) {
        if (muted || text.isBlank()) return
        if (!ttsReady) return
        val locale = if (text.any { it in '\u00C0'..'\u1EF9' }) Locale("vi", "VN") else Locale.US
        runCatching {
            tts?.setLanguage(locale)
            tts?.setSpeechRate(cfg.speechRate.coerceIn(0.6f, 1.8f))
            tts?.setPitch(cfg.speechPitch.coerceIn(0.6f, 1.8f))
            tts?.speak(text, TextToSpeech.QUEUE_FLUSH, null, "amadeus_${System.currentTimeMillis()}")
        }.onFailure { Log.w(TAG, "TTS speak failed", it) }
    }

    fun startSpeechRecognition(
        onPartial: (String) -> Unit,
        onResult: (String) -> Unit,
        onError: (String) -> Unit
    ) {
        if (!SpeechRecognizer.isRecognitionAvailable(context)) {
            onError("Speech recognition unavailable on this device.")
            return
        }
        stopSpeechRecognition()
        val recognizer = SpeechRecognizer.createSpeechRecognizer(context)
        speechRecognizer = recognizer
        recognizer.setRecognitionListener(object : RecognitionListener {
            override fun onReadyForSpeech(params: Bundle?) {
                _isListening.value = true
            }
            override fun onBeginningOfSpeech() {}
            override fun onRmsChanged(rmsdB: Float) {
                if (_isListening.value) {
                    _voiceLevel.value = ((rmsdB.coerceIn(0f, 12f) / 12f) * 90f).toInt()
                }
            }
            override fun onBufferReceived(buffer: ByteArray?) {}
            override fun onEndOfSpeech() {
                _isListening.value = false
                _voiceLevel.value = 0
            }
            override fun onError(error: Int) {
                _isListening.value = false
                _voiceLevel.value = 0
                onError("Voice input error ($error). Hold MIC or type to talk.")
            }
            override fun onResults(results: Bundle?) {
                _isListening.value = false
                _voiceLevel.value = 0
                val text = results?.getStringArrayList(SpeechRecognizer.RESULTS_RECOGNITION)?.firstOrNull().orEmpty().trim()
                if (text.isNotBlank()) onResult(text) else onError("Didn't catch any speech.")
            }
            override fun onPartialResults(partialResults: Bundle?) {
                val partial = partialResults?.getStringArrayList(SpeechRecognizer.RESULTS_RECOGNITION)?.firstOrNull().orEmpty().trim()
                if (partial.isNotBlank()) onPartial(partial)
            }
            override fun onEvent(eventType: Int, params: Bundle?) {}
        })

        val intent = Intent(RecognizerIntent.ACTION_RECOGNIZE_SPEECH).apply {
            putExtra(RecognizerIntent.EXTRA_LANGUAGE_MODEL, RecognizerIntent.LANGUAGE_MODEL_FREE_FORM)
            putExtra(RecognizerIntent.EXTRA_PARTIAL_RESULTS, true)
            putExtra(RecognizerIntent.EXTRA_MAX_RESULTS, 1)
        }
        recognizer.startListening(intent)
    }

    fun stopSpeechRecognition() {
        _isListening.value = false
        _voiceLevel.value = 0
        runCatching {
            speechRecognizer?.stopListening()
            speechRecognizer?.destroy()
        }
        speechRecognizer = null
    }

    suspend fun sendUserMessage(
        userText: String,
        cfg: AiUserConfig,
        currentPersona: PersonaDef,
        onStreamingCaption: (String) -> Unit
    ): Result<AmadeusStructuredResult> {
        val cleanText = userText.trim()
        if (cleanText.isEmpty()) return Result.failure(IllegalArgumentException("Empty message"))

        _chatHistory.value = _chatHistory.value + ChatHistoryEntry(isUser = true, text = cleanText)

        val systemText = cfg.customPromptOverride.trim().ifEmpty { currentPersona.systemPrompt }
        val primaryName = normalizeModelName(cfg.modelName)
        val primaryLevel = thinkingLevelFor(primaryName)
        val primaryModel = createModel(primaryName, primaryLevel, systemText)
        val fallbackModel = createModel("gemini-3.5-flash-lite", ThinkingLevel.MINIMAL, systemText)

        return try {
            val rawJson = runWithFallback(primaryModel, fallbackModel) { model ->
                val chat = model.startChat(history = history.toList())
                val sb = StringBuilder()
                chat.sendMessageStream(cleanText).collect { chunk ->
                    val delta = chunk.text
                    if (!delta.isNullOrEmpty()) {
                        sb.append(delta)
                        extractStreamingReplyField(sb.toString())?.let { partialReply ->
                            if (partialReply.isNotEmpty()) onStreamingCaption(partialReply)
                        }
                    }
                }
                sb.toString()
            }

            if (rawJson.isBlank()) {
                return Result.failure(IllegalStateException("Gemini returned an empty response."))
            }

            val obj = JSONObject(rawJson)
            val reply = obj.optString("reply").trim().ifEmpty { "..." }
            val mood = AmadeusMood.fromKey(obj.optString("mood"))
            val openScreen = obj.optString("open_screen", "none")
            val giveTokens = obj.optInt("give_tokens", 0).coerceIn(0, 50)
            val tvAction = obj.optString("tv_action", "none")
            val setPersona = obj.optString("set_persona", "none")

            history += content("user") { text(cleanText) }
            history += content("model") { text(reply) }
            if (history.size > 20) {
                history.subList(0, history.size - 20).clear()
            }

            _chatHistory.value = _chatHistory.value + ChatHistoryEntry(
                isUser = false,
                text = reply,
                mood = mood
            )

            Result.success(
                AmadeusStructuredResult(
                    reply = reply,
                    mood = mood,
                    openScreen = openScreen,
                    giveTokens = giveTokens,
                    tvAction = tvAction,
                    setPersona = setPersona
                )
            )
        } catch (e: TimeoutCancellationException) {
            Log.e(TAG, "Gemini timed out after fallback", e)
            Result.failure(Exception("Neural link timed out. Please try again."))
        } catch (e: CancellationException) {
            throw e
        } catch (e: Exception) {
            Log.e(TAG, "Gemini inference failed", e)
            Result.failure(e)
        }
    }

    private fun normalizeModelName(raw: String): String {
        return when (raw.trim()) {
            "gemini-4-hydrogen", "gemini-3.5-flash-lite", "gemini-3.8-flash", "gemini-4-argon" -> raw.trim()
            else -> "gemini-4-hydrogen"
        }
    }

    private fun thinkingLevelFor(modelName: String): ThinkingLevel {
        return when (modelName) {
            "gemini-3.5-flash-lite" -> ThinkingLevel.MINIMAL
            else -> ThinkingLevel.LOW
        }
    }

    private fun createModel(
        modelName: String,
        level: ThinkingLevel,
        systemInstructionText: String
    ): GenerativeModel = Firebase.ai.generativeModel(
        modelName = modelName,
        generationConfig = generationConfig {
            responseMimeType = "application/json"
            responseSchema = responseSchema
            maxOutputTokens = 4096
            thinkingConfig = thinkingConfig {
                thinkingLevel = level
            }
        },
        systemInstruction = content { text(systemInstructionText) }
    )

    private fun isTransientAiFailure(e: Exception): Boolean {
        if (e is RequestTimeoutException || e is QuotaExceededException) return true
        if (e is ServerException) {
            val msg = e.message.orEmpty().lowercase()
            if ("app check" in msg || NON_TRANSIENT_HTTP_STATUS_REGEX.containsMatchIn(msg)) return false
            return TRANSIENT_HTTP_STATUS_REGEX.containsMatchIn(msg) ||
                TRANSIENT_PHRASES.any { it in msg }
        }
        return false
    }

    private suspend fun <T> runWithFallback(
        primary: GenerativeModel,
        fallback: GenerativeModel,
        block: suspend (GenerativeModel) -> T
    ): T {
        try {
            return withTimeout(PRIMARY_TIMEOUT_MS) { block(primary) }
        } catch (e: TimeoutCancellationException) {
            currentCoroutineContext().ensureActive()
            Log.w(TAG, "Primary model timed out; failing over to flash-lite", e)
        } catch (e: CancellationException) {
            throw e
        } catch (e: Exception) {
            if (!isTransientAiFailure(e)) throw e
            Log.w(TAG, "Primary model transient failure; failing over to flash-lite", e)
        }
        return withTimeout(FALLBACK_TIMEOUT_MS) { block(fallback) }
    }

    private fun extractStreamingReplyField(partialJson: String): String? {
        val marker = "\"reply\""
        val keyIdx = partialJson.indexOf(marker)
        if (keyIdx < 0) return null
        val colonIdx = partialJson.indexOf(':', keyIdx + marker.length)
        if (colonIdx < 0) return null
        val quoteStart = partialJson.indexOf('"', colonIdx + 1)
        if (quoteStart < 0) return null
        val out = StringBuilder()
        var i = quoteStart + 1
        while (i < partialJson.length) {
            val ch = partialJson[i]
            if (ch == '\\' && i + 1 < partialJson.length) {
                when (val next = partialJson[i + 1]) {
                    'n' -> out.append('\n')
                    'r' -> {}
                    't' -> out.append(' ')
                    '"', '\\', '/' -> out.append(next)
                    else -> out.append(next)
                }
                i += 2
                continue
            }
            if (ch == '"') break
            out.append(ch)
            i++
        }
        return out.toString()
    }

    private fun startLipSyncOscillator() {
        lipSyncJob?.cancel()
        lipSyncJob = scope.launch {
            var t = 0.0
            while (isActive && _isSpeaking.value) {
                val lvl = (24 + 58 * abs(sin(t * 9.5)) + Random.nextInt(0, 18)).toInt().coerceIn(8, 100)
                _voiceLevel.value = lvl
                t += 0.04
                delay(45)
            }
        }
    }

    private fun stopLipSyncOscillator() {
        lipSyncJob?.cancel()
        _isSpeaking.value = false
        _voiceLevel.value = 0
    }

    fun release() {
        stopSpeechRecognition()
        stopSpeaking()
        runCatching { tts?.shutdown() }
    }
}
