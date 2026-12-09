package com.example

import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import androidx.lifecycle.viewModelScope
import androidx.lifecycle.viewmodel.compose.viewModel
import androidx.navigation.compose.NavHost
import androidx.navigation.compose.composable
import androidx.navigation.compose.currentBackStackEntryAsState
import androidx.navigation.compose.rememberNavController
import com.example.ai.AmadeusMood
import com.example.ai.AmadeusStage
import com.example.ai.configureAppCheck
import com.example.ui.components.AmadeusStatusBar
import com.example.ui.navigation.AppRoute
import com.example.ui.screens.AIChatScreen
import com.example.ui.screens.AmadeusScreen
import com.example.ui.screens.AnalogScreen
import com.example.ui.screens.BootScreen
import com.example.ui.screens.ConfigScreen
import com.example.ui.screens.HomeScreen
import com.example.ui.screens.LabMembersScreen
import com.example.ui.screens.MusicScreen
import com.example.ui.screens.SmartHomeScreen
import com.example.ui.screens.SteinsGateScreen
import com.example.ui.screens.SummonScreen
import com.example.ui.screens.VolumeScreen
import com.example.ui.theme.AmadeusOSTheme
import kotlinx.coroutines.launch

class MainActivity : ComponentActivity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        enableEdgeToEdge()
        super.onCreate(savedInstanceState)

        // MUST execute before setContent, ViewModels, or Firebase operations.
        configureAppCheck(this, intent)

        setContent {
            AmadeusOSTheme {
                AmadeusRootApp()
            }
        }
    }
}

@Composable
private fun AmadeusRootApp(
    vm: MainViewModel = viewModel()
) {
    val navController = rememberNavController()
    val backStackEntry by navController.currentBackStackEntryAsState()
    val currentRouteString = backStackEntry?.destination?.route.orEmpty()

    val telemetry by vm.telemetry.collectAsStateWithLifecycle()
    val wallpaperKind by vm.wallpaperKind.collectAsStateWithLifecycle()
    val tileOrder by vm.homeTileOrder.collectAsStateWithLifecycle()
    val brightness by vm.displayBrightness.collectAsStateWithLifecycle()
    val invertDisplay by vm.displayInvert.collectAsStateWithLifecycle()
    val passcode by vm.passcode.collectAsStateWithLifecycle()
    val voiceWakeKey by vm.voiceWakeKey.collectAsStateWithLifecycle()
    val aiConfig by vm.aiConfig.collectAsStateWithLifecycle()
    val smartHomeConfig by vm.smartHomeConfig.collectAsStateWithLifecycle()
    val tvConfig by vm.tvConfig.collectAsStateWithLifecycle()
    val gachaState by vm.gachaState.collectAsStateWithLifecycle()
    val smartHomeState by vm.smartHomeState.collectAsStateWithLifecycle()
    val tvStatus by vm.tvStatus.collectAsStateWithLifecycle()
    val musicState by vm.musicState.collectAsStateWithLifecycle()
    val musicSpectrum by vm.musicSpectrum.collectAsStateWithLifecycle()
    val chatHistory by vm.chatHistory.collectAsStateWithLifecycle()
    val voiceLevel by vm.voiceLevel.collectAsStateWithLifecycle()
    val isListening by vm.isListening.collectAsStateWithLifecycle()
    val amadeusState by vm.amadeusState.collectAsStateWithLifecycle()
    val lastPulled by vm.lastPulledResults.collectAsStateWithLifecycle()
    val volumeQuestionIdx by vm.volumeQuestionIdx.collectAsStateWithLifecycle()

    fun routeTagFromQualified(q: String): String = when {
        q.endsWith("Boot") -> "Boot"
        q.endsWith("SteinsGate") -> "SteinsGate"
        q.endsWith("Home") -> "Home"
        q.endsWith("Amadeus") -> "Amadeus"
        q.endsWith("AIChat") -> "AIChat"
        q.endsWith("Analog") -> "Analog"
        q.endsWith("Volume") -> "Volume"
        q.endsWith("LabMembers") -> "LabMembers"
        q.endsWith("Summon") -> "Summon"
        q.endsWith("SmartHome") -> "SmartHome"
        q.endsWith("Music") -> "Music"
        q.endsWith("Config") -> "Config"
        else -> "Amadeus OS"
    }

    val screenTag = routeTagFromQualified(currentRouteString)
    LaunchedEffect(screenTag) {
        vm.onRouteChanged(screenTag)
    }

    fun navigateToKey(key: String) {
        val target: AppRoute = when (key) {
            "home" -> AppRoute.Home
            "amadeus" -> AppRoute.Amadeus
            "ai_chat" -> AppRoute.AIChat
            "analog" -> AppRoute.Analog
            "volume" -> AppRoute.Volume
            "lab_members" -> AppRoute.LabMembers
            "summon" -> AppRoute.Summon
            "smart_home" -> AppRoute.SmartHome
            "music" -> AppRoute.Music
            "config" -> AppRoute.Config
            "steins_gate" -> AppRoute.SteinsGate
            else -> AppRoute.Home
        }
        navController.navigate(target) {
            launchSingleTop = true
        }
    }

    LaunchedEffect(Unit) {
        vm.navEvents.collect { ev ->
            when (ev) {
                is NavEvent.ToScreen -> navigateToKey(ev.routeKey)
            }
        }
    }

    val showStatusBar = screenTag !in listOf("Boot", "SteinsGate")

    Box(modifier = Modifier.fillMaxSize()) {
        Column(modifier = Modifier.fillMaxSize()) {
            if (showStatusBar) {
                AmadeusStatusBar(
                    telemetry = telemetry,
                    screenTag = screenTag,
                    aiReady = amadeusState.stage != AmadeusStage.THINK,
                    tokens = gachaState.tokens
                )
            }

            NavHost(
                navController = navController,
                startDestination = AppRoute.Boot,
                modifier = Modifier.weight(1f)
            ) {
                composable<AppRoute.Boot> {
                    BootScreen(
                        onBootComplete = {
                            navController.navigate(AppRoute.SteinsGate) {
                                popUpTo(AppRoute.Boot) { inclusive = true }
                            }
                        }
                    )
                }

                composable<AppRoute.SteinsGate> {
                    SteinsGateScreen(
                        autoAdvanceToDefault = {
                            val nextRoute: AppRoute = if (tvConfig.autoOpenYt ||
                                gachaState.dayClaimed != com.example.services.TimeSolarCalculator.localEpochDay()
                            ) {
                                AppRoute.Home
                            } else {
                                AppRoute.Amadeus
                            }
                            navController.navigate(nextRoute) {
                                popUpTo(AppRoute.SteinsGate) { inclusive = true }
                            }
                        },
                        onSosHome = {
                            navController.navigate(AppRoute.Home) {
                                popUpTo(AppRoute.SteinsGate) { inclusive = true }
                            }
                        }
                    )
                }

                composable<AppRoute.Home> {
                    HomeScreen(
                        telemetry = telemetry,
                        wallpaperKind = wallpaperKind,
                        tileOrder = tileOrder,
                        tokens = gachaState.tokens,
                        personaLabel = amadeusState.persona.label,
                        onOpenRoute = { key -> navigateToKey(key) },
                        onSwapTiles = { from, to -> vm.swapHomeTiles(from, to) },
                        onUserTouch = { vm.onUserInteraction() }
                    )
                }

                composable<AppRoute.Amadeus> {
                    AmadeusScreen(
                        state = amadeusState,
                        voiceLevel = voiceLevel,
                        isListening = isListening,
                        onSendText = { vm.sendToAmadeus(it) },
                        onStartVoice = { vm.startVoiceInput() },
                        onStopVoice = { vm.stopVoiceInput() },
                        onToggleMute = { vm.toggleMuteAmadeus() },
                        onSwitchPersona = { pid ->
                            vm.viewModelScopeLaunch { vm.prefsRepo.setPersonaId(pid) }
                        },
                        onOpenChatLog = { navigateToKey("ai_chat") },
                        onOpenLabMembers = { navigateToKey("lab_members") },
                        onCalmReset = { vm.setAmadeusMoodManual(AmadeusMood.CALM) },
                        onBack = {
                            if (!navController.popBackStack()) navigateToKey("home")
                        }
                    )
                }

                composable<AppRoute.AIChat> {
                    AIChatScreen(
                        history = chatHistory,
                        personaLabel = amadeusState.persona.label,
                        isBusy = amadeusState.isBusy,
                        isListening = isListening,
                        errorMessage = amadeusState.errorMessage,
                        onSend = { vm.sendToAmadeus(it) },
                        onStartVoice = { vm.startVoiceInput() },
                        onStopVoice = { vm.stopVoiceInput() },
                        onClearChat = { vm.aiRepo.clearConversation() },
                        onOpenAmadeusAvatar = { navigateToKey("amadeus") },
                        onBack = {
                            if (!navController.popBackStack()) navigateToKey("home")
                        }
                    )
                }

                composable<AppRoute.Analog> {
                    AnalogScreen(
                        telemetry = telemetry,
                        spectrum = musicSpectrum,
                        musicPlaying = musicState.isPlaying,
                        trackTitle = musicState.currentTrack?.title,
                        onBack = {
                            if (!navController.popBackStack()) navigateToKey("home")
                        }
                    )
                }

                composable<AppRoute.Volume> {
                    VolumeScreen(
                        questionIdx = volumeQuestionIdx,
                        initialVolumePct = vm.getDeviceVolumePercent(),
                        onApplyVolume = { vm.applyDeviceVolume(it) },
                        onNextQuestion = { vm.nextVolumeQuestion() },
                        onBack = {
                            if (!navController.popBackStack()) navigateToKey("home")
                        }
                    )
                }

                composable<AppRoute.LabMembers> {
                    LabMembersScreen(
                        passcode = passcode,
                        voiceWakeKey = voiceWakeKey,
                        gachaState = gachaState,
                        currentMood = amadeusState.mood,
                        tvConfig = tvConfig,
                        onSavePasscode = { code -> vm.viewModelScopeLaunch { vm.prefsRepo.setPasscode(code) } },
                        onSaveWakeKey = { wake -> vm.viewModelScopeLaunch { vm.prefsRepo.setVoiceWakeKey(wake) } },
                        onSaveMoodConfig = { scale, cap ->
                            vm.viewModelScopeLaunch { vm.gachaManager.setMoodConfig(scale, cap) }
                        },
                        onOkabeAdminApply = { tokens, clearDaily, clearMood, newMood ->
                            vm.viewModelScopeLaunch {
                                vm.gachaManager.adminEditState(tokens, clearDaily, clearMood)
                                if (newMood != null) vm.setAmadeusMoodManual(newMood)
                            }
                        },
                        onTradeDaru = { cb -> vm.tradeWithDaru(cb) },
                        onSaveYouTubeCfg = { pool, used, autoOpen ->
                            vm.viewModelScopeLaunch {
                                vm.prefsRepo.saveYouTubeLists(pool, used)
                                vm.prefsRepo.setYouTubeAutoOpen(autoOpen)
                            }
                        },
                        onBack = {
                            if (!navController.popBackStack()) navigateToKey("home")
                        }
                    )
                }

                composable<AppRoute.Summon> {
                    SummonScreen(
                        gachaState = gachaState,
                        rateUpCard = vm.gachaManager.rateUpCard(),
                        lastPulled = lastPulled,
                        onPull = { cnt, cb -> vm.pullGacha(cnt, cb) },
                        onClaimDaily = { cb -> vm.claimDailyBonus(cb) },
                        onMergeCard = { card, cb -> vm.mergeCard(card, cb) },
                        onReviewCardWithAmadeus = { card -> vm.reviewCardWithAmadeus(card) },
                        onBack = {
                            if (!navController.popBackStack()) navigateToKey("home")
                        }
                    )
                }

                composable<AppRoute.SmartHome> {
                    SmartHomeScreen(
                        state = smartHomeState,
                        onToggleRelay = { vm.smartHomeRepo.toggleRelay(it) },
                        onSendRaw = { vm.smartHomeRepo.sendRaw(it) },
                        onAllOff = { vm.smartHomeRepo.allOff() },
                        onOpenConfig = { navigateToKey("config") },
                        onBack = {
                            if (!navController.popBackStack()) navigateToKey("home")
                        }
                    )
                }

                composable<AppRoute.Music> {
                    MusicScreen(
                        state = musicState,
                        spectrum = musicSpectrum,
                        onAddUris = { vm.musicManager.addPickedUris(it) },
                        onSelectTrack = { vm.musicManager.playTrack(it) },
                        onTogglePlayPause = { vm.musicManager.togglePlayPause() },
                        onPrev = { vm.musicManager.prev() },
                        onNext = { vm.musicManager.next() },
                        onSeek = { vm.musicManager.seekTo(it) },
                        onCycleRepeat = { vm.musicManager.cycleRepeatMode() },
                        onBack = {
                            if (!navController.popBackStack()) navigateToKey("home")
                        }
                    )
                }

                composable<AppRoute.Config> {
                    ConfigScreen(
                        telemetry = telemetry,
                        brightness = brightness,
                        invertDisplay = invertDisplay,
                        aiConfig = aiConfig,
                        smartHomeConfig = smartHomeConfig,
                        tvConfig = tvConfig,
                        tvStatus = tvStatus,
                        onSaveDisplay = { bri, inv ->
                            vm.viewModelScopeLaunch { vm.prefsRepo.setDisplaySettings(bri, inv) }
                        },
                        onSaveSmartHome = { cfg ->
                            vm.viewModelScopeLaunch { vm.prefsRepo.saveSmartHomeConfig(cfg) }
                        },
                        onSaveTvEndpoint = { ip, mac ->
                            vm.viewModelScopeLaunch { vm.prefsRepo.saveTvEndpoint(ip, mac) }
                        },
                        onTriggerTvAction = { act -> vm.tvRepo.request(act) },
                        onSaveAiConfig = { cfg ->
                            vm.viewModelScopeLaunch { vm.prefsRepo.saveAiConfig(cfg) }
                        },
                        onResetAiDefaults = {
                            vm.viewModelScopeLaunch { vm.prefsRepo.resetAiDefaults() }
                        },
                        onExportJson = { vm.exportConfigJson() },
                        onImportJson = { raw -> vm.importConfigJson(raw) },
                        onBack = {
                            if (!navController.popBackStack()) navigateToKey("home")
                        }
                    )
                }
            }
        }

        // Software Panel Brightness Dimmer & Invert Overlay (ported from DisplayDevice)
        val dimAlpha = ((100 - brightness) / 100f * 0.72f).coerceIn(0f, 0.72f)
        if (dimAlpha > 0.01f) {
            Box(
                modifier = Modifier
                    .fillMaxSize()
                    .background(Color.Black.copy(alpha = dimAlpha))
            )
        }
        if (invertDisplay) {
            Box(
                modifier = Modifier
                    .fillMaxSize()
                    .background(Color(0x2800FFCC))
            )
        }
    }
}

private inline fun MainViewModel.viewModelScopeLaunch(crossinline block: suspend () -> Unit) {
    viewModelScope.launch {
        block()
    }
}
