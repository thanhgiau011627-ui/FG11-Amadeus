package com.example

import android.app.Application
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.media.AudioManager
import android.net.ConnectivityManager
import android.net.NetworkCapabilities
import android.net.wifi.WifiManager
import android.os.BatteryManager
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.viewModelScope
import com.example.ai.AmadeusAiRepository
import com.example.ai.AmadeusEyes
import com.example.ai.AmadeusMood
import com.example.ai.AmadeusMouths
import com.example.ai.AmadeusStage
import com.example.ai.ChatHistoryEntry
import com.example.ai.MoodEvents
import com.example.ai.MoodLookTable
import com.example.ai.PersonaDef
import com.example.ai.PersonaDefs
import com.example.data.AiUserConfig
import com.example.data.AppPreferencesRepo
import com.example.data.SmartHomeConfig
import com.example.data.SteinsGateVolumeData
import com.example.data.TvConfig
import com.example.data.WibuGachaManager
import com.example.data.WibuLawCard
import com.example.data.WibuLawsRepo
import com.example.data.WibuPullResult
import com.example.services.MusicPlayerManager
import com.example.services.MusicPlayerState
import com.example.services.SmartHomeRepository
import com.example.services.SmartHomeState
import com.example.services.SolarTimes
import com.example.services.TimeSolarCalculator
import com.example.services.TvAction
import com.example.services.TvStatus
import com.example.services.TvYouTubeRepository
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableSharedFlow
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.SharedFlow
import kotlinx.coroutines.flow.SharingStarted
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asSharedFlow
import kotlinx.coroutines.flow.asStateFlow
import kotlinx.coroutines.flow.combine
import kotlinx.coroutines.flow.stateIn
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch
import org.json.JSONObject
import java.time.LocalDateTime
import java.time.format.DateTimeFormatter
import kotlin.random.Random

enum class HomeWallpaperKind {
    DAY_AMADEUS,
    NIGHT_DARK,
    DARU_AHRI
}

data class SystemTelemetry(
    val clockHhMm: String = "00:00",
    val secondsStr: String = "00",
    val dateStr: String = "LAB OS",
    val batteryPct: Int = 100,
    val wifiConnected: Boolean = true,
    val wifiRssi: Int = -52,
    val solarTimes: SolarTimes = TimeSolarCalculator.computeSolarTimes(),
    val isDaytime: Boolean = true
)

data class AmadeusUiState(
    val stage: AmadeusStage = AmadeusStage.LISTEN,
    val mood: AmadeusMood = AmadeusMood.CALM,
    val persona: PersonaDef = PersonaDefs.byId("kurisu"),
    val muted: Boolean = false,
    val caption: String = "Amadeus neural link online. Speak or transmit a message.",
    val isBusy: Boolean = false,
    val eyeIndex: Int = AmadeusEyes.CALM_OPEN,
    val mouthIndex: Int = AmadeusMouths.CLOSED,
    val angryHits: Int = 0,
    val errorMessage: String? = null
)

sealed interface NavEvent {
    data class ToScreen(val routeKey: String) : NavEvent
}

class MainViewModel(application: Application) : AndroidViewModel(application) {
    private val appContext = application.applicationContext

    val prefsRepo = AppPreferencesRepo(appContext)
    val gachaManager = WibuGachaManager(appContext, prefsRepo)
    val smartHomeRepo = SmartHomeRepository(prefsRepo)
    val tvRepo = TvYouTubeRepository(prefsRepo)
    val musicManager = MusicPlayerManager(appContext)
    val aiRepo = AmadeusAiRepository(appContext)

    init {
        WibuLawsRepo.ensureLoaded(appContext)
        viewModelScope.launch {
            gachaManager.ensureLoaded()
        }
    }

    val homeTileOrder: StateFlow<List<Int>> = prefsRepo.homeTileOrderFlow
        .stateIn(viewModelScope, SharingStarted.Eagerly, (0..7).toList())

    val displayBrightness: StateFlow<Int> = prefsRepo.displayBrightnessFlow
        .stateIn(viewModelScope, SharingStarted.Eagerly, 100)

    val displayInvert: StateFlow<Boolean> = prefsRepo.displayInvertFlow
        .stateIn(viewModelScope, SharingStarted.Eagerly, false)

    val passcode: StateFlow<String> = prefsRepo.passcodeFlow
        .stateIn(viewModelScope, SharingStarted.Eagerly, "1234")

    val voiceWakeKey: StateFlow<String> = prefsRepo.voiceWakeKeyFlow
        .stateIn(viewModelScope, SharingStarted.Eagerly, "Hey Christina")

    val aiConfig: StateFlow<AiUserConfig> = prefsRepo.aiConfigFlow
        .stateIn(viewModelScope, SharingStarted.Eagerly, AiUserConfig())

    val smartHomeConfig: StateFlow<SmartHomeConfig> = prefsRepo.smartHomeConfigFlow
        .stateIn(viewModelScope, SharingStarted.Eagerly, SmartHomeConfig())

    val tvConfig: StateFlow<TvConfig> = prefsRepo.tvConfigFlow
        .stateIn(viewModelScope, SharingStarted.Eagerly, TvConfig())

    val gachaState = gachaManager.state
    val smartHomeState: StateFlow<SmartHomeState> = smartHomeRepo.state
    val tvStatus: StateFlow<TvStatus> = tvRepo.status
    val musicState: StateFlow<MusicPlayerState> = musicManager.state
    val musicSpectrum: StateFlow<FloatArray> = musicManager.spectrum
    val chatHistory: StateFlow<List<ChatHistoryEntry>> = aiRepo.chatHistory
    val voiceLevel: StateFlow<Int> = aiRepo.voiceLevel
    val isListening: StateFlow<Boolean> = aiRepo.isListening

    private val _telemetry = MutableStateFlow(readTelemetry())
    val telemetry: StateFlow<SystemTelemetry> = _telemetry.asStateFlow()

    val wallpaperKind: StateFlow<HomeWallpaperKind> = combine(
        prefsRepo.wallpaperOverridePeriodFlow,
        _telemetry
    ) { overridePeriod, tel ->
        val curPeriod = TimeSolarCalculator.currentPeriodKey()
        when {
            overridePeriod == curPeriod -> HomeWallpaperKind.DARU_AHRI
            tel.isDaytime -> HomeWallpaperKind.DAY_AMADEUS
            else -> HomeWallpaperKind.NIGHT_DARK
        }
    }.stateIn(viewModelScope, SharingStarted.Eagerly, HomeWallpaperKind.DAY_AMADEUS)

    private val _amadeusState = MutableStateFlow(AmadeusUiState())
    val amadeusState: StateFlow<AmadeusUiState> = _amadeusState.asStateFlow()

    private val _navEvents = MutableSharedFlow<NavEvent>(extraBufferCapacity = 4)
    val navEvents: SharedFlow<NavEvent> = _navEvents.asSharedFlow()

    private val _lastPulledResults = MutableStateFlow<List<WibuPullResult>>(emptyList())
    val lastPulledResults: StateFlow<List<WibuPullResult>> = _lastPulledResults.asStateFlow()

    private val _volumeQuestionIdx = MutableStateFlow(Random.nextInt(SteinsGateVolumeData.questions.size))
    val volumeQuestionIdx: StateFlow<Int> = _volumeQuestionIdx.asStateFlow()

    @Volatile
    private var activeScreenTag: String = "Boot"
    @Volatile
    private var lastInteractionMs: Long = System.currentTimeMillis()
    @Volatile
    private var prevAmadeusMood: AmadeusMood = AmadeusMood.CALM

    init {
        startTelemetryLoop()
        startAmadeusAvatarLoop()
        viewModelScope.launch {
            aiConfig.collect { cfg ->
                val p = PersonaDefs.byId(cfg.personaId)
                if (_amadeusState.value.persona.id != p.id) {
                    _amadeusState.value = _amadeusState.value.copy(persona = p)
                }
            }
        }
    }

    fun onUserInteraction() {
        lastInteractionMs = System.currentTimeMillis()
    }

    fun onRouteChanged(routeName: String) {
        val old = activeScreenTag
        activeScreenTag = routeName
        lastInteractionMs = System.currentTimeMillis()

        smartHomeRepo.setKeepAlive(routeName == "SmartHome")
        if (old == "Amadeus" && routeName != "Amadeus") {
            aiRepo.stopSpeechRecognition()
            aiRepo.stopSpeaking()
            val curMood = _amadeusState.value.mood
            if (curMood == AmadeusMood.ANGRY) {
                MoodEvents.fireAngryExit()
            }
            MoodEvents.fireExit(curMood)
        }
    }

    fun swapHomeTiles(fromIdx: Int, toIdx: Int) {
        val list = homeTileOrder.value.toMutableList()
        if (fromIdx !in list.indices || toIdx !in list.indices || fromIdx == toIdx) return
        val tmp = list[fromIdx]
        list[fromIdx] = list[toIdx]
        list[toIdx] = tmp
        viewModelScope.launch { prefsRepo.saveHomeTileOrder(list) }
    }

    fun toggleMuteAmadeus() {
        val next = !_amadeusState.value.muted
        if (next) aiRepo.stopSpeaking()
        _amadeusState.value = _amadeusState.value.copy(
            muted = next,
            stage = if (next) AmadeusStage.MUTED else AmadeusStage.LISTEN
        )
    }

    fun sendToAmadeus(text: String) {
        val clean = text.trim()
        if (clean.isEmpty() || _amadeusState.value.isBusy) return
        onUserInteraction()
        val cur = _amadeusState.value
        _amadeusState.value = cur.copy(
            stage = AmadeusStage.THINK,
            isBusy = true,
            errorMessage = null,
            caption = "Processing neural response..."
        )
        viewModelScope.launch {
            val cfg = prefsRepo.getAiConfig()
            val persona = PersonaDefs.byId(cfg.personaId)
            val result = aiRepo.sendUserMessage(
                userText = clean,
                cfg = cfg,
                currentPersona = persona,
                onStreamingCaption = { partial ->
                    _amadeusState.value = _amadeusState.value.copy(
                        stage = AmadeusStage.TALK,
                        caption = partial
                    )
                }
            )
            result.onSuccess { res ->
                if (res.mood != prevAmadeusMood) {
                    MoodEvents.fireChange(prevAmadeusMood, res.mood)
                    prevAmadeusMood = res.mood
                }
                val newAngryHits = if (res.mood == AmadeusMood.ANGRY) {
                    _amadeusState.value.angryHits + 1
                } else 0

                _amadeusState.value = _amadeusState.value.copy(
                    mood = res.mood,
                    stage = AmadeusStage.TALK,
                    caption = res.reply,
                    isBusy = false,
                    angryHits = newAngryHits,
                    errorMessage = null
                )

                aiRepo.speak(res.reply, cfg, _amadeusState.value.muted)

                if (res.giveTokens > 0) {
                    gachaManager.addTokens(res.giveTokens)
                }
                val tvAct = TvAction.fromKey(res.tvAction)
                if (tvAct != TvAction.NONE) {
                    tvRepo.request(tvAct)
                }
                if (res.setPersona in listOf("kurisu", "frieren")) {
                    prefsRepo.setPersonaId(res.setPersona)
                }
                if (res.openScreen in listOf("volume", "steins_gate", "lab_members", "amadeus")) {
                    _navEvents.tryEmit(NavEvent.ToScreen(res.openScreen))
                }
            }.onFailure { err ->
                _amadeusState.value = _amadeusState.value.copy(
                    stage = AmadeusStage.LISTEN,
                    isBusy = false,
                    errorMessage = err.localizedMessage ?: "Neural link request failed."
                )
            }
        }
    }

    fun startVoiceInput() {
        onUserInteraction()
        if (_amadeusState.value.isBusy) return
        _amadeusState.value = _amadeusState.value.copy(
            stage = AmadeusStage.USER,
            caption = "Listening...",
            errorMessage = null
        )
        aiRepo.startSpeechRecognition(
            onPartial = { partial ->
                _amadeusState.value = _amadeusState.value.copy(caption = partial)
            },
            onResult = { finalText ->
                sendToAmadeus(finalText)
            },
            onError = { msg ->
                _amadeusState.value = _amadeusState.value.copy(
                    stage = if (_amadeusState.value.muted) AmadeusStage.MUTED else AmadeusStage.LISTEN,
                    errorMessage = msg
                )
            }
        )
    }

    fun stopVoiceInput() {
        aiRepo.stopSpeechRecognition()
        if (!_amadeusState.value.isBusy) {
            _amadeusState.value = _amadeusState.value.copy(
                stage = if (_amadeusState.value.muted) AmadeusStage.MUTED else AmadeusStage.LISTEN
            )
        }
    }

    fun setAmadeusMoodManual(mood: AmadeusMood) {
        if (mood != prevAmadeusMood) {
            MoodEvents.fireChange(prevAmadeusMood, mood)
            prevAmadeusMood = mood
        }
        _amadeusState.value = _amadeusState.value.copy(mood = mood)
    }

    fun pullGacha(count: Int, onResult: (List<WibuPullResult>) -> Unit = {}) {
        viewModelScope.launch {
            val res = gachaManager.pull(count)
            _lastPulledResults.value = res
            onResult(res)
        }
    }

    fun claimDailyBonus(onClaimed: (Pair<WibuPullResult, Int>?) -> Unit = {}) {
        viewModelScope.launch {
            val claimed = gachaManager.claimDailyIfReady()
            if (claimed != null) {
                _lastPulledResults.value = listOf(claimed.first)
            }
            onClaimed(claimed)
        }
    }

    fun mergeCard(card: WibuLawCard, onDone: (List<WibuPullResult>) -> Unit) {
        viewModelScope.launch {
            val res = gachaManager.mergeAll(card)
            if (res.isNotEmpty()) {
                _lastPulledResults.value = res
            }
            onDone(res)
        }
    }

    fun reviewCardWithAmadeus(card: WibuLawCard) {
        val prompt = WibuLawsRepo.buildAmadeusReviewPrompt(card)
        _navEvents.tryEmit(NavEvent.ToScreen("amadeus"))
        sendToAmadeus(prompt)
    }

    fun tradeWithDaru(onResult: (WibuLawCard?) -> Unit) {
        viewModelScope.launch {
            val traded = gachaManager.tradeWithDaru()
            if (traded != null) {
                prefsRepo.setWallpaperOverridePeriod(TimeSolarCalculator.currentPeriodKey())
            }
            onResult(traded)
        }
    }

    fun nextVolumeQuestion() {
        _volumeQuestionIdx.value = (_volumeQuestionIdx.value + 1) % SteinsGateVolumeData.questions.size
    }

    fun applyDeviceVolume(volumePercent: Int) {
        val am = appContext.getSystemService(Context.AUDIO_SERVICE) as AudioManager
        val maxVol = am.getStreamMaxVolume(AudioManager.STREAM_MUSIC)
        val target = ((volumePercent.coerceIn(0, 100) / 100f) * maxVol).toInt().coerceIn(0, maxVol)
        am.setStreamVolume(AudioManager.STREAM_MUSIC, target, AudioManager.FLAG_SHOW_UI)
    }

    fun getDeviceVolumePercent(): Int {
        val am = appContext.getSystemService(Context.AUDIO_SERVICE) as AudioManager
        val maxVol = am.getStreamMaxVolume(AudioManager.STREAM_MUSIC).coerceAtLeast(1)
        val cur = am.getStreamVolume(AudioManager.STREAM_MUSIC)
        return ((cur * 100f) / maxVol).toInt().coerceIn(0, 100)
    }

    fun exportConfigJson(): String {
        val ai = aiConfig.value
        val sh = smartHomeConfig.value
        val tv = tvConfig.value
        return JSONObject().apply {
            put("personaId", ai.personaId)
            put("customPrompt", ai.customPromptOverride)
            put("modelName", ai.modelName)
            put("speechRate", ai.speechRate.toDouble())
            put("speechPitch", ai.speechPitch.toDouble())
            put("keepAliveMs", ai.keepAliveMs)
            put("brightness", displayBrightness.value)
            put("invert", displayInvert.value)
            put("mqttHost", sh.host)
            put("mqttPort", sh.port)
            put("mqttUser", sh.user)
            put("tvIp", tv.ip)
            put("tvMac", tv.mac)
            put("ytAutoOpen", tv.autoOpenYt)
        }.toString(2)
    }

    fun importConfigJson(raw: String): Result<Unit> = runCatching {
        val obj = JSONObject(raw)
        viewModelScope.launch {
            val curAi = prefsRepo.getAiConfig()
            prefsRepo.saveAiConfig(
                curAi.copy(
                    personaId = obj.optString("personaId", curAi.personaId),
                    customPromptOverride = obj.optString("customPrompt", curAi.customPromptOverride),
                    modelName = obj.optString("modelName", curAi.modelName),
                    speechRate = obj.optDouble("speechRate", curAi.speechRate.toDouble()).toFloat(),
                    speechPitch = obj.optDouble("speechPitch", curAi.speechPitch.toDouble()).toFloat(),
                    keepAliveMs = obj.optInt("keepAliveMs", curAi.keepAliveMs)
                )
            )
            prefsRepo.setDisplaySettings(
                obj.optInt("brightness", displayBrightness.value),
                obj.optBoolean("invert", displayInvert.value)
            )
            val curSh = prefsRepo.getSmartHomeConfig()
            prefsRepo.saveSmartHomeConfig(
                curSh.copy(
                    host = obj.optString("mqttHost", curSh.host),
                    port = obj.optInt("mqttPort", curSh.port),
                    user = obj.optString("mqttUser", curSh.user)
                )
            )
            val curTv = prefsRepo.getTvConfig()
            prefsRepo.saveTvEndpoint(
                obj.optString("tvIp", curTv.ip),
                obj.optString("tvMac", curTv.mac)
            )
            if (obj.has("ytAutoOpen")) {
                prefsRepo.setYouTubeAutoOpen(obj.optBoolean("ytAutoOpen", curTv.autoOpenYt))
            }
        }
    }

    private fun startTelemetryLoop() {
        viewModelScope.launch {
            while (isActive) {
                _telemetry.value = readTelemetry()
                val idleMs = System.currentTimeMillis() - lastInteractionMs
                if (activeScreenTag in listOf("Home", "Config", "Music") && idleMs > 60_000L) {
                    lastInteractionMs = System.currentTimeMillis()
                    _navEvents.tryEmit(NavEvent.ToScreen("analog"))
                }
                delay(1000L)
            }
        }
    }

    private fun startAmadeusAvatarLoop() {
        viewModelScope.launch {
            var blinkPhase = 0 // 0=rest, 1=closing, 2=closed, 3=opening
            var phaseEndMs = System.currentTimeMillis() + 2600L
            var doubleBlink = false
            var gazeUntilMs = 0L
            var gazeIdx = 0
            var restCycleStep = 0

            while (isActive) {
                if (activeScreenTag != "Amadeus") {
                    delay(180L)
                    continue
                }
                val now = System.currentTimeMillis()
                val cur = _amadeusState.value
                val look = MoodLookTable.entries[cur.mood] ?: MoodLookTable.entries[AmadeusMood.CALM]!!
                val speaking = aiRepo.isSpeaking.value
                val lvl = aiRepo.voiceLevel.value

                val newStage = when {
                    cur.muted -> AmadeusStage.MUTED
                    cur.isBusy && !speaking -> AmadeusStage.THINK
                    aiRepo.isListening.value -> AmadeusStage.USER
                    speaking -> AmadeusStage.TALK
                    else -> AmadeusStage.LISTEN
                }

                // Blink & gaze state machine ported from AmadeusManager.cpp
                var nextEye = cur.eyeIndex
                if (now >= phaseEndMs) {
                    when (blinkPhase) {
                        0 -> {
                            blinkPhase = 1
                            phaseEndMs = now + look.closeMs
                        }
                        1 -> {
                            blinkPhase = 2
                            phaseEndMs = now + look.holdMs
                        }
                        2 -> {
                            blinkPhase = 3
                            phaseEndMs = now + look.openMs
                        }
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
                        gazeIdx = if (Random.nextInt(100) < gazeChance) {
                            1 + Random.nextInt(look.gaze.size)
                        } else 0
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
                    nextEye = when (blinkPhase) {
                        2 -> AmadeusEyes.CLOSED
                        else -> look.midEye
                    }
                }

                val mouthSlot = when {
                    !speaking -> 0
                    lvl >= 68 -> 3
                    lvl >= 42 -> 2
                    lvl >= 18 -> 1
                    else -> 0
                }
                val nextMouth = look.mouthLevels.getOrElse(mouthSlot) { AmadeusMouths.CLOSED }

                if (cur.eyeIndex != nextEye || cur.mouthIndex != nextMouth || cur.stage != newStage) {
                    _amadeusState.value = cur.copy(
                        eyeIndex = nextEye,
                        mouthIndex = nextMouth,
                        stage = newStage
                    )
                }
                delay(42L)
            }
        }
    }

    @Suppress("DEPRECATION")
    private fun readTelemetry(): SystemTelemetry {
        val now = LocalDateTime.now()
        val solar = TimeSolarCalculator.computeSolarTimes(date = now.toLocalDate())
        val isDay = solar.isDaytime(now.toLocalTime())

        val battIntent = appContext.registerReceiver(null, IntentFilter(Intent.ACTION_BATTERY_CHANGED))
        val level = battIntent?.getIntExtra(BatteryManager.EXTRA_LEVEL, -1) ?: 100
        val scale = battIntent?.getIntExtra(BatteryManager.EXTRA_SCALE, 100) ?: 100
        val pct = if (scale > 0 && level >= 0) ((level * 100) / scale).coerceIn(0, 100) else 100

        val cm = appContext.getSystemService(Context.CONNECTIVITY_SERVICE) as ConnectivityManager
        val net = cm.activeNetwork
        val caps = net?.let { cm.getNetworkCapabilities(it) }
        val connected = caps?.hasCapability(NetworkCapabilities.NET_CAPABILITY_INTERNET) == true
        val wm = appContext.applicationContext.getSystemService(Context.WIFI_SERVICE) as? WifiManager
        val rssi = wm?.connectionInfo?.rssi ?: -55

        return SystemTelemetry(
            clockHhMm = now.format(DateTimeFormatter.ofPattern("HH:mm")),
            secondsStr = now.format(DateTimeFormatter.ofPattern("ss")),
            dateStr = now.format(DateTimeFormatter.ofPattern("EEE dd MMM")),
            batteryPct = pct,
            wifiConnected = connected,
            wifiRssi = rssi.coerceIn(-99, -30),
            solarTimes = solar,
            isDaytime = isDay
        )
    }

    override fun onCleared() {
        super.onCleared()
        aiRepo.release()
    }
}
