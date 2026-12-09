package com.example

import android.util.Log
import androidx.lifecycle.ViewModel
import androidx.lifecycle.viewModelScope
import com.example.ai.AmadeusEyes
import com.example.ai.AmadeusMood
import com.example.ai.AmadeusMouths
import com.example.ai.MoodLookTable
import com.example.ai.PersonaDef
import com.example.ai.PersonaDefs
import com.example.ai.WibuJudgeAiRepo
import com.example.data.GachaBannerType
import com.example.data.GameCatalog
import com.example.data.GameRepository
import com.example.data.LeaderboardEntry
import com.example.data.PlayerProfile
import com.example.data.PullHistoryEntry
import com.example.data.PullOutcome
import com.example.data.SteinsGateVolumeData
import com.example.data.TrialBattleRecord
import com.example.data.WibuLawCard
import com.example.data.WibuLawsRepo
import com.example.data.WibuQuestDef
import com.example.data.WibuRarity
import com.example.data.WibuTrialCase
import com.example.services.TimeSolarCalculator
import com.google.firebase.firestore.FirebaseFirestoreException
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.SharingStarted
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.flow.catch
import kotlinx.coroutines.flow.map
import kotlinx.coroutines.flow.stateIn
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch
import kotlin.random.Random

sealed interface UiState<out T> {
    data object Loading : UiState<Nothing>
    data class Success<T>(val data: T) : UiState<T>
    data class Error(val message: String) : UiState<Nothing>
}

sealed interface AiJudgeUiState {
    data object Idle : AiJudgeUiState
    data object Thinking : AiJudgeUiState
    data class Streaming(val text: String, val mood: AmadeusMood) : AiJudgeUiState
    data class VerdictReady(
        val text: String,
        val mood: AmadeusMood,
        val score: Int? = null,
        val won: Boolean? = null,
        val tokensEarned: Long = 0L,
        val tacticalTip: String? = null
    ) : AiJudgeUiState
    data class Error(val message: String) : AiJudgeUiState
}

data class SpriteFrameState(
    val eyeIndex: Int = AmadeusEyes.CALM_OPEN,
    val mouthIndex: Int = AmadeusMouths.CLOSED,
    val mood: AmadeusMood = AmadeusMood.CALM
)

class GameViewModel(
    private val repository: GameRepository,
    private val aiRepo: WibuJudgeAiRepo,
    private val currentUserId: String,
    initialDisplayName: String?
) : ViewModel() {

    private companion object {
        const val TAG = "GameViewModel"
        const val STOP_TIMEOUT_MS = 5000L
    }

    init {
        viewModelScope.launch {
            repository.ensureProfileInitialized(initialDisplayName)
        }
        startJudgeAvatarLoop()
    }

    val profileState: StateFlow<UiState<PlayerProfile>> = repository.observeProfile(currentUserId)
        .map<PlayerProfile?, UiState<PlayerProfile>> { profile ->
            if (profile != null) UiState.Success(profile) else UiState.Loading
        }
        .catch { error ->
            val firestoreError = generateSequence(error) { it.cause }
                .filterIsInstance<FirebaseFirestoreException>()
                .firstOrNull()
            if (firestoreError == null && error is CancellationException) throw error
            val rootError = firestoreError ?: error
            Log.w(TAG, "Error observing profile", rootError)
            emit(UiState.Error(rootError.localizedMessage ?: "Không thể tải hồ sơ người chơi."))
        }
        .stateIn(viewModelScope, SharingStarted.WhileSubscribed(STOP_TIMEOUT_MS), UiState.Loading)

    val pullHistoryState: StateFlow<UiState<List<PullHistoryEntry>>> = repository.observePullHistory(currentUserId)
        .map<List<PullHistoryEntry>, UiState<List<PullHistoryEntry>>> { UiState.Success(it) }
        .catch { error ->
            val firestoreError = generateSequence(error) { it.cause }
                .filterIsInstance<FirebaseFirestoreException>()
                .firstOrNull()
            if (firestoreError == null && error is CancellationException) throw error
            val rootError = firestoreError ?: error
            emit(UiState.Error(rootError.localizedMessage ?: "Lỗi tải lịch sử triệu hồi."))
        }
        .stateIn(viewModelScope, SharingStarted.WhileSubscribed(STOP_TIMEOUT_MS), UiState.Loading)

    val trialsState: StateFlow<UiState<List<TrialBattleRecord>>> = repository.observeTrials(currentUserId)
        .map<List<TrialBattleRecord>, UiState<List<TrialBattleRecord>>> { UiState.Success(it) }
        .catch { error ->
            val firestoreError = generateSequence(error) { it.cause }
                .filterIsInstance<FirebaseFirestoreException>()
                .firstOrNull()
            if (firestoreError == null && error is CancellationException) throw error
            val rootError = firestoreError ?: error
            emit(UiState.Error(rootError.localizedMessage ?: "Lỗi tải lịch sử đấu trường."))
        }
        .stateIn(viewModelScope, SharingStarted.WhileSubscribed(STOP_TIMEOUT_MS), UiState.Loading)

    val leaderboardState: StateFlow<UiState<List<LeaderboardEntry>>> = repository.observeLeaderboard()
        .map<List<LeaderboardEntry>, UiState<List<LeaderboardEntry>>> { UiState.Success(it) }
        .catch { error ->
            val firestoreError = generateSequence(error) { it.cause }
                .filterIsInstance<FirebaseFirestoreException>()
                .firstOrNull()
            if (firestoreError == null && error is CancellationException) throw error
            val rootError = firestoreError ?: error
            emit(UiState.Error(rootError.localizedMessage ?: "Lỗi tải bảng xếp hạng."))
        }
        .stateIn(viewModelScope, SharingStarted.WhileSubscribed(STOP_TIMEOUT_MS), UiState.Loading)

    private val _lastPulled = MutableStateFlow<List<PullOutcome>>(emptyList())
    val lastPulled: StateFlow<List<PullOutcome>> = _lastPulled.asStateFlow()

    private val _isActionBusy = MutableStateFlow(false)
    val isActionBusy: StateFlow<Boolean> = _isActionBusy.asStateFlow()

    private val _toastNotice = MutableStateFlow<String?>(null)
    val toastNotice: StateFlow<String?> = _toastNotice.asStateFlow()

    private val _aiJudgeState = MutableStateFlow<AiJudgeUiState>(AiJudgeUiState.Idle)
    val aiJudgeState: StateFlow<AiJudgeUiState> = _aiJudgeState.asStateFlow()

    private val _spriteFrame = MutableStateFlow(SpriteFrameState())
    val spriteFrame: StateFlow<SpriteFrameState> = _spriteFrame.asStateFlow()

    private val _isMuted = MutableStateFlow(false)
    val isMuted: StateFlow<Boolean> = _isMuted.asStateFlow()

    val isSpeaking: StateFlow<Boolean> = aiRepo.isSpeaking
    val voiceLevel: StateFlow<Int> = aiRepo.voiceLevel

    private val _quizIdx = MutableStateFlow(Random.nextInt(SteinsGateVolumeData.questions.size))
    val quizIdx: StateFlow<Int> = _quizIdx.asStateFlow()

    fun clearNotice() {
        _toastNotice.value = null
    }

    fun resetAiJudgeState() {
        _aiJudgeState.value = AiJudgeUiState.Idle
    }

    fun toggleMute() {
        val next = !_isMuted.value
        _isMuted.value = next
        if (next) aiRepo.stopSpeaking()
    }

    fun rateUpCard(): WibuLawCard? {
        val urCards = WibuLawsRepo.cardsByRarity(WibuRarity.UR)
        if (urCards.isEmpty()) return null
        val seed = TimeSolarCalculator.localEpochDay().toInt().coerceAtLeast(1)
        return urCards[seed % urCards.size]
    }

    fun summonCards(
        profile: PlayerProfile,
        banner: GachaBannerType,
        count: Int,
        onComplete: (List<PullOutcome>) -> Unit
    ) {
        if (_isActionBusy.value) return
        _isActionBusy.value = true
        viewModelScope.launch {
            val res = repository.performSummon(profile, banner, count, rateUpCard())
            _isActionBusy.value = false
            res.onSuccess { list ->
                _lastPulled.value = list
                onComplete(list)
            }.onFailure { err ->
                _toastNotice.value = err.localizedMessage ?: "Triệu hồi thất bại."
            }
        }
    }

    fun claimDaily(profile: PlayerProfile, onClaimed: (PullOutcome, Long) -> Unit) {
        if (_isActionBusy.value) return
        _isActionBusy.value = true
        viewModelScope.launch {
            val res = repository.claimDailyGift(profile, rateUpCard())
            _isActionBusy.value = false
            res.onSuccess { (outcome, bonus) ->
                _lastPulled.value = listOf(outcome)
                onClaimed(outcome, bonus)
            }.onFailure { err ->
                _toastNotice.value = err.localizedMessage ?: "Không thể nhận thưởng hôm nay."
            }
        }
    }

    fun mergeDuplicates(profile: PlayerProfile, card: WibuLawCard, onMerged: (List<PullOutcome>) -> Unit) {
        if (_isActionBusy.value) return
        _isActionBusy.value = true
        viewModelScope.launch {
            val res = repository.mergeDuplicates(profile, card)
            _isActionBusy.value = false
            res.onSuccess { outcomes ->
                _lastPulled.value = outcomes
                onMerged(outcomes)
            }.onFailure { err ->
                _toastNotice.value = err.localizedMessage ?: "Dung hợp thất bại."
            }
        }
    }

    fun awakenStar(profile: PlayerProfile, card: WibuLawCard) {
        if (_isActionBusy.value) return
        _isActionBusy.value = true
        viewModelScope.launch {
            val res = repository.awakenCardStar(profile, card)
            _isActionBusy.value = false
            res.onSuccess { nextStar ->
                _toastNotice.value = "Thẻ #${card.id} đã Thức Tỉnh lên $nextStar★!"
            }.onFailure { err ->
                _toastNotice.value = err.localizedMessage ?: "Thức tỉnh sao thất bại."
            }
        }
    }

    fun toggleDeckSlot(profile: PlayerProfile, cardId: Int) {
        viewModelScope.launch {
            repository.toggleDeckCard(profile, cardId).onFailure { err ->
                _toastNotice.value = err.localizedMessage ?: "Không thể cập nhật đội hình."
            }
        }
    }

    fun consultAiOnCard(profile: PlayerProfile, card: WibuLawCard) {
        val persona: PersonaDef = PersonaDefs.byId(profile.activePersonaId)
        _aiJudgeState.value = AiJudgeUiState.Thinking
        _spriteFrame.value = _spriteFrame.value.copy(mood = AmadeusMood.CALM)
        viewModelScope.launch {
            val res = aiRepo.reviewCard(
                card = card,
                starLevel = profile.starOf(card.id),
                ownedCount = profile.countOf(card.id),
                persona = persona,
                onStreamingComment = { partial ->
                    _aiJudgeState.value = AiJudgeUiState.Streaming(partial, _spriteFrame.value.mood)
                }
            )
            res.onSuccess { review ->
                _spriteFrame.value = _spriteFrame.value.copy(mood = review.mood)
                _aiJudgeState.value = AiJudgeUiState.VerdictReady(
                    text = review.comment,
                    mood = review.mood,
                    tacticalTip = review.tacticalTip
                )
                aiRepo.speak(review.comment, _isMuted.value)
            }.onFailure { err ->
                _aiJudgeState.value = AiJudgeUiState.Error(err.localizedMessage ?: "Không kết nối được với Giám Khảo AI.")
            }
        }
    }

    fun launchCourtTrial(
        profile: PlayerProfile,
        trialCase: WibuTrialCase,
        playedCard: WibuLawCard,
        playerArgument: String
    ) {
        if (_aiJudgeState.value is AiJudgeUiState.Thinking || _aiJudgeState.value is AiJudgeUiState.Streaming) return
        val persona = PersonaDefs.byId(profile.activePersonaId)
        _aiJudgeState.value = AiJudgeUiState.Thinking
        _spriteFrame.value = _spriteFrame.value.copy(mood = AmadeusMood.CALM)
        viewModelScope.launch {
            val res = aiRepo.evaluateTrial(
                trialCase = trialCase,
                playedCard = playedCard,
                starLevel = profile.starOf(playedCard.id),
                playerArgument = playerArgument,
                persona = persona,
                onStreamingVerdict = { partial ->
                    _aiJudgeState.value = AiJudgeUiState.Streaming(partial, _spriteFrame.value.mood)
                }
            )
            res.onSuccess { v ->
                _spriteFrame.value = _spriteFrame.value.copy(mood = v.mood)
                val earned = if (v.won) {
                    trialCase.rewardTokens + v.bonusTokens
                } else {
                    45L + (v.bonusTokens / 2)
                }
                _aiJudgeState.value = AiJudgeUiState.VerdictReady(
                    text = v.verdict,
                    mood = v.mood,
                    score = v.score,
                    won = v.won,
                    tokensEarned = earned
                )
                aiRepo.speak(v.verdict, _isMuted.value)
                repository.recordTrialVerdict(
                    profile = profile,
                    trialCase = trialCase,
                    playedCard = playedCard,
                    defenseArg = playerArgument,
                    aiVerdict = v.verdict,
                    personaId = persona.id,
                    score = v.score,
                    victory = v.won,
                    tokensEarned = earned
                ).onFailure { saveErr ->
                    _toastNotice.value = "Đã có phán quyết nhưng lỗi lưu cloud: ${saveErr.localizedMessage}"
                }
            }.onFailure { err ->
                _aiJudgeState.value = AiJudgeUiState.Error(err.localizedMessage ?: "Phiên tòa AI gặp sự cố.")
            }
        }
    }

    fun claimQuest(profile: PlayerProfile, quest: WibuQuestDef) {
        viewModelScope.launch {
            repository.claimQuestReward(profile, quest).onSuccess {
                _toastNotice.value = "Nhận +${quest.rewardTokens} TOK & +${quest.rewardShards} Shards!"
            }.onFailure { err ->
                _toastNotice.value = err.localizedMessage ?: "Không thể nhận thưởng."
            }
        }
    }

    fun submitQuizAnswer(profile: PlayerProfile, correct: Boolean) {
        _quizIdx.value = (_quizIdx.value + 1) % SteinsGateVolumeData.questions.size
        if (correct) {
            viewModelScope.launch {
                repository.grantQuizTokens(profile, 140L).onSuccess {
                    _toastNotice.value = "Chính xác! +140 TOK được chuyển vào kho."
                }.onFailure { err ->
                    _toastNotice.value = err.localizedMessage ?: "Lỗi lưu thưởng."
                }
            }
        } else {
            _toastNotice.value = "Chưa chính xác! Đọc lại Worldline Lore để lấy gợi ý nhé."
        }
    }

    fun unlockThemeWithSr(profile: PlayerProfile, wallpaperId: String) {
        viewModelScope.launch {
            repository.tradeSrCardForWallpaper(profile, wallpaperId).onSuccess { used ->
                _toastNotice.value = "Đã đổi thẻ SR #${used.id} lấy giao diện $wallpaperId!"
            }.onFailure { err ->
                _toastNotice.value = err.localizedMessage ?: "Chưa đủ điều kiện mở khóa."
            }
        }
    }

    fun selectPersona(profile: PlayerProfile, personaId: String) {
        viewModelScope.launch {
            repository.updateCustomization(profile, personaId = personaId)
        }
    }

    fun selectWallpaper(profile: PlayerProfile, wallpaperId: String) {
        viewModelScope.launch {
            repository.updateCustomization(profile, wallpaperId = wallpaperId)
        }
    }

    fun updateNickname(profile: PlayerProfile, nickname: String) {
        viewModelScope.launch {
            repository.updateCustomization(profile, displayName = nickname).onSuccess {
                _toastNotice.value = "Đã cập nhật danh hiệu Triệu Hồi Sư!"
            }
        }
    }

    private fun startJudgeAvatarLoop() {
        viewModelScope.launch {
            var blinkPhase = 0
            var phaseEndMs = System.currentTimeMillis() + 2400L
            var doubleBlink = false
            var gazeUntilMs = 0L
            var gazeIdx = 0
            var restCycleStep = 0

            while (isActive) {
                val now = System.currentTimeMillis()
                val cur = _spriteFrame.value
                val look = MoodLookTable.entries[cur.mood] ?: MoodLookTable.entries[AmadeusMood.CALM]!!
                val speaking = aiRepo.isSpeaking.value
                val lvl = aiRepo.voiceLevel.value

                var nextEye = cur.eyeIndex
                if (now >= phaseEndMs) {
                    when (blinkPhase) {
                        0 -> { blinkPhase = 1; phaseEndMs = now + look.closeMs }
                        1 -> { blinkPhase = 2; phaseEndMs = now + look.holdMs }
                        2 -> { blinkPhase = 3; phaseEndMs = now + look.openMs }
                        else -> {
                            if (doubleBlink) {
                                doubleBlink = false
                                blinkPhase = 1
                                phaseEndMs = now + look.closeMs
                            } else {
                                blinkPhase = 0
                                doubleBlink = Random.nextInt(100) < look.doublePct
                                phaseEndMs = now + Random.nextInt(look.restMinMs, look.restMaxMs + 1)
                                restCycleStep = (restCycleStep + 1) % 100
                            }
                        }
                    }
                }

                if (blinkPhase == 0) {
                    if (now >= gazeUntilMs) {
                        val gazeChance = if (speaking) look.gazeTalkPct else look.gazeListenPct
                        gazeIdx = if (Random.nextInt(100) < gazeChance) 1 + Random.nextInt(look.gaze.size) else 0
                        gazeUntilMs = now + Random.nextInt(look.gazeMinMs, look.gazeMaxMs + 1)
                    }
                    nextEye = if (gazeIdx > 0 && gazeIdx <= look.gaze.size) {
                        look.gaze[gazeIdx - 1]
                    } else if (look.altCount > 0 && Random.nextInt(100) < look.altPct) {
                        if (look.altCycle) look.altFirst + (restCycleStep % look.altCount) else look.altFirst
                    } else {
                        if (look.cycle) look.restFirst + (restCycleStep % look.restCount) else look.restFirst
                    }
                } else {
                    nextEye = if (blinkPhase == 2) AmadeusEyes.CLOSED else look.midEye
                }

                val mouthSlot = when {
                    !speaking -> 0
                    lvl >= 68 -> 3
                    lvl >= 42 -> 2
                    lvl >= 18 -> 1
                    else -> 0
                }
                val nextMouth = look.mouthLevels.getOrElse(mouthSlot) { AmadeusMouths.CLOSED }

                if (cur.eyeIndex != nextEye || cur.mouthIndex != nextMouth) {
                    _spriteFrame.value = cur.copy(eyeIndex = nextEye, mouthIndex = nextMouth)
                }
                delay(45L)
            }
        }
    }

    override fun onCleared() {
        super.onCleared()
        aiRepo.release()
    }
}
