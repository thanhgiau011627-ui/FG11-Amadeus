package com.example.ai

import android.content.Context
import android.speech.tts.TextToSpeech
import android.speech.tts.UtteranceProgressListener
import android.util.Log
import com.example.data.WibuLawCard
import com.example.data.WibuTrialCase
import com.google.firebase.Firebase
import com.google.firebase.ai.GenerativeModel
import com.google.firebase.ai.ai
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

data class TrialVerdictResult(
    val verdict: String,
    val mood: AmadeusMood,
    val score: Int,
    val won: Boolean,
    val bonusTokens: Int
)

data class CardLoreReviewResult(
    val comment: String,
    val mood: AmadeusMood,
    val tacticalTip: String
)

class WibuJudgeAiRepo(context: Context) {
    companion object {
        private const val TAG = "WibuJudgeAi"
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

    private val trialSchema = Schema.obj(
        properties = mapOf(
            "verdict" to Schema.string(description = "In-character courtroom verdict in Vietnamese (2-4 crisp sentences)"),
            "mood" to Schema.enumeration(
                values = listOf("calm", "shy", "angry", "happy", "sad", "sleepy"),
                description = "Judge emotional reaction"
            ),
            "score" to Schema.integer(description = "Logical & witty effectiveness score from 0 to 100"),
            "won" to Schema.boolean(description = "True if the card + defense argument resolves or counters the dilemma"),
            "bonus_tokens" to Schema.integer(description = "Optional extra style bonus tokens 0..50")
        )
    )

    private val reviewSchema = Schema.obj(
        properties = mapOf(
            "comment" to Schema.string(description = "Witty in-character evaluation of this Wibu Law card in Vietnamese (2-3 sentences)"),
            "mood" to Schema.enumeration(
                values = listOf("calm", "shy", "angry", "happy", "sad", "sleepy"),
                description = "Judge facial mood"
            ),
            "tactical_tip" to Schema.string(description = "1 short sentence explaining which kind of opponent or courtroom trial this card counters best")
        )
    )

    private val _voiceLevel = MutableStateFlow(0)
    val voiceLevel: StateFlow<Int> = _voiceLevel.asStateFlow()

    private val _isSpeaking = MutableStateFlow(false)
    val isSpeaking: StateFlow<Boolean> = _isSpeaking.asStateFlow()

    private var tts: TextToSpeech? = null
    private var ttsReady = false
    private var lipSyncJob: Job? = null

    init {
        tts = TextToSpeech(context.applicationContext) { status ->
            if (status == TextToSpeech.SUCCESS) {
                ttsReady = true
                tts?.setLanguage(Locale("vi", "VN"))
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

    fun speak(text: String, muted: Boolean) {
        if (muted || text.isBlank() || !ttsReady) return
        val locale = if (text.any { it in '\u00C0'..'\u1EF9' }) Locale("vi", "VN") else Locale.US
        runCatching {
            tts?.setLanguage(locale)
            tts?.setSpeechRate(1.04f)
            tts?.setPitch(1.06f)
            tts?.speak(text, TextToSpeech.QUEUE_FLUSH, null, "judge_${System.currentTimeMillis()}")
        }.onFailure { Log.w(TAG, "TTS speak failed", it) }
    }

    fun stopSpeaking() {
        runCatching { tts?.stop() }
        stopLipSyncOscillator()
    }

    suspend fun evaluateTrial(
        trialCase: WibuTrialCase,
        playedCard: WibuLawCard,
        starLevel: Int,
        playerArgument: String,
        persona: PersonaDef,
        onStreamingVerdict: (String) -> Unit
    ): Result<TrialVerdictResult> {
        val primary = createModel("gemini-4-hydrogen", ThinkingLevel.LOW, persona.systemPrompt, trialSchema)
        val fallback = createModel("gemini-3.5-flash-lite", ThinkingLevel.MINIMAL, persona.systemPrompt, trialSchema)

        val prompt = buildString {
            appendLine("=== WIBU SUPREME COURTROOM TRIAL ===")
            appendLine("Case: ${trialCase.title}")
            appendLine("Dilemma: ${trialCase.dilemmaPrompt}")
            appendLine("Preferred Element: ${trialCase.preferredElement.displayName} (Score threshold to win: ${trialCase.difficultyScoreNeeded})")
            appendLine("Player's Card: [${playedCard.rarity.label}] #${playedCard.id} ${playedCard.topic}")
            appendLine("Card Element: ${playedCard.element.displayName} | Star Mastery: $starLevel★ | Power: ${playedCard.powerAtStar(starLevel)}")
            appendLine("Card Law Text: ${playedCard.rule}")
            appendLine("Player's Rebuttal: ${playerArgument.ifBlank { "(Không nói thêm, chỉ giơ thẳng Thẻ Luật Wibu ra trước tòa!)" }}")
            appendLine("Score generously (65..100) if the card's meaning OR the player's rebuttal cleverly solves/counters the dilemma, especially if Rarity >= SR or Element matches!")
        }

        return try {
            val rawJson = runWithFallback(primary, fallback) { model ->
                val sb = StringBuilder()
                model.generateContentStream(prompt).collect { chunk ->
                    val delta = chunk.text
                    if (!delta.isNullOrEmpty()) {
                        sb.append(delta)
                        extractJsonStringField(sb.toString(), "verdict")?.let { partial ->
                            if (partial.isNotEmpty()) onStreamingVerdict(partial)
                        }
                    }
                }
                sb.toString()
            }
            if (rawJson.isBlank()) {
                return Result.failure(IllegalStateException("Gemini returned an empty verdict."))
            }
            val obj = JSONObject(rawJson)
            val verdict = obj.optString("verdict").trim().ifEmpty { "Hội đồng xét xử đã ghi nhận lập luận của bạn." }
            val mood = AmadeusMood.fromKey(obj.optString("mood"))
            val score = obj.optInt("score", 70).coerceIn(0, 100)
            val won = obj.optBoolean("won", score >= trialCase.difficultyScoreNeeded)
            val bonusTokens = obj.optInt("bonus_tokens", 10).coerceIn(0, 50)
            Result.success(TrialVerdictResult(verdict, mood, score, won, bonusTokens))
        } catch (e: TimeoutCancellationException) {
            Log.e(TAG, "Trial evaluation timed out after fallback", e)
            Result.failure(Exception("Tòa án AI quá tải thời gian phản hồi. Vui lòng thử lại."))
        } catch (e: CancellationException) {
            throw e
        } catch (e: Exception) {
            Log.e(TAG, "Trial evaluation failed", e)
            Result.failure(e)
        }
    }

    suspend fun reviewCard(
        card: WibuLawCard,
        starLevel: Int,
        ownedCount: Int,
        persona: PersonaDef,
        onStreamingComment: (String) -> Unit
    ): Result<CardLoreReviewResult> {
        val primary = createModel("gemini-4-hydrogen", ThinkingLevel.LOW, persona.systemPrompt, reviewSchema)
        val fallback = createModel("gemini-3.5-flash-lite", ThinkingLevel.MINIMAL, persona.systemPrompt, reviewSchema)

        val prompt = buildString {
            appendLine("Đánh giá Thẻ Luật Wibu [${card.rarity.label}] #${card.id} (${card.element.displayName}).")
            appendLine("Chủ đề: ${card.topic}")
            appendLine("Nội dung luật: ${card.rule}")
            appendLine("Người chơi đang sở hữu: $ownedCount bản sao, Bậc sao: $starLevel★.")
            appendLine("Hãy bình luận hài hước/sắc sảo đúng tính cách nhân vật về đạo luật này và gợi ý mẹo dùng trong Đấu Trường.")
        }

        return try {
            val rawJson = runWithFallback(primary, fallback) { model ->
                val sb = StringBuilder()
                model.generateContentStream(prompt).collect { chunk ->
                    val delta = chunk.text
                    if (!delta.isNullOrEmpty()) {
                        sb.append(delta)
                        extractJsonStringField(sb.toString(), "comment")?.let { partial ->
                            if (partial.isNotEmpty()) onStreamingComment(partial)
                        }
                    }
                }
                sb.toString()
            }
            if (rawJson.isBlank()) {
                return Result.failure(IllegalStateException("Gemini returned an empty review."))
            }
            val obj = JSONObject(rawJson)
            val comment = obj.optString("comment").trim().ifEmpty { card.rule }
            val mood = AmadeusMood.fromKey(obj.optString("mood"))
            val tip = obj.optString("tactical_tip").trim().ifEmpty {
                "Mạnh khi đối đầu các vụ án thuộc hệ ${card.element.displayName}."
            }
            Result.success(CardLoreReviewResult(comment, mood, tip))
        } catch (e: TimeoutCancellationException) {
            Log.e(TAG, "Card review timed out after fallback", e)
            Result.failure(Exception("Phản hồi từ AI bị trễ. Vui lòng thử lại."))
        } catch (e: CancellationException) {
            throw e
        } catch (e: Exception) {
            Log.e(TAG, "Card review failed", e)
            Result.failure(e)
        }
    }

    private fun createModel(
        modelName: String,
        level: ThinkingLevel,
        systemInstructionText: String,
        schema: Schema
    ): GenerativeModel = Firebase.ai.generativeModel(
        modelName = modelName,
        generationConfig = generationConfig {
            responseMimeType = "application/json"
            responseSchema = schema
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

    private fun extractJsonStringField(partialJson: String, fieldName: String): String? {
        val marker = "\"$fieldName\""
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
        stopSpeaking()
        runCatching { tts?.shutdown() }
    }
}
