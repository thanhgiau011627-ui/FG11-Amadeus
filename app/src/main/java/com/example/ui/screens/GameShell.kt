package com.example.ui.screens

import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.WindowInsets
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.navigationBars
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.AutoAwesome
import androidx.compose.material.icons.filled.EmojiEvents
import androidx.compose.material.icons.filled.Gavel
import androidx.compose.material.icons.filled.LibraryBooks
import androidx.compose.material.icons.filled.WorkspacePremium
import androidx.compose.material3.Button
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.NavigationBar
import androidx.compose.material3.NavigationBarItem
import androidx.compose.material3.NavigationBarItemDefaults
import androidx.compose.material3.NavigationRail
import androidx.compose.material3.NavigationRailItem
import androidx.compose.material3.NavigationRailItemDefaults
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Scaffold
import androidx.compose.material3.SnackbarHost
import androidx.compose.material3.SnackbarHostState
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.credentials.CredentialManager
import androidx.lifecycle.ViewModelProvider.AndroidViewModelFactory.Companion.APPLICATION_KEY
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import androidx.lifecycle.viewmodel.compose.viewModel
import androidx.lifecycle.viewmodel.initializer
import androidx.lifecycle.viewmodel.viewModelFactory
import androidx.navigation.NavDestination.Companion.hasRoute
import androidx.navigation.compose.NavHost
import androidx.navigation.compose.composable
import androidx.navigation.compose.currentBackStackEntryAsState
import androidx.navigation.compose.rememberNavController
import com.example.GameViewModel
import com.example.R
import com.example.UiState
import com.example.ai.WibuJudgeAiRepo
import com.example.auth.signOutUser
import com.example.data.GameRepository
import com.example.data.WibuLawsRepo
import com.example.ui.components.GameHudHeader
import com.example.ui.navigation.AppRoute
import com.example.ui.theme.AmadeusColors
import com.google.firebase.firestore.FirebaseFirestore

private data class NavTabItem(
    val route: AppRoute,
    val labelRes: Int,
    val icon: ImageVector,
    val tag: String
)

private val gameTabs = listOf(
    NavTabItem(AppRoute.SummonHub, R.string.tab_summon, Icons.Filled.AutoAwesome, "nav_summon"),
    NavTabItem(AppRoute.Codex, R.string.tab_codex, Icons.Filled.LibraryBooks, "nav_codex"),
    NavTabItem(AppRoute.Arena, R.string.tab_arena, Icons.Filled.Gavel, "nav_arena"),
    NavTabItem(AppRoute.Bounties, R.string.tab_quests, Icons.Filled.WorkspacePremium, "nav_bounties"),
    NavTabItem(AppRoute.HallOfFame, R.string.tab_hall, Icons.Filled.EmojiEvents, "nav_hall")
)

@Composable
fun GameShell(
    currentUserId: String,
    initialDisplayName: String?
) {
    val context = LocalContext.current
    val scope = rememberCoroutineScope()
    val credentialManager = remember(context) { CredentialManager.create(context) }

    val vm: GameViewModel = viewModel(
        key = currentUserId,
        factory = viewModelFactory {
            initializer {
                val app = checkNotNull(this[APPLICATION_KEY])
                WibuLawsRepo.ensureLoaded(app)
                val dbId = app.getString(R.string.firestore_database_id)
                GameViewModel(
                    repository = GameRepository(FirebaseFirestore.getInstance(dbId)),
                    aiRepo = WibuJudgeAiRepo(app),
                    currentUserId = currentUserId,
                    initialDisplayName = initialDisplayName
                )
            }
        }
    )

    val profileState by vm.profileState.collectAsStateWithLifecycle()
    val pullHistoryState by vm.pullHistoryState.collectAsStateWithLifecycle()
    val trialsState by vm.trialsState.collectAsStateWithLifecycle()
    val leaderboardState by vm.leaderboardState.collectAsStateWithLifecycle()
    val lastPulled by vm.lastPulled.collectAsStateWithLifecycle()
    val isBusy by vm.isActionBusy.collectAsStateWithLifecycle()
    val toastNotice by vm.toastNotice.collectAsStateWithLifecycle()
    val aiJudgeState by vm.aiJudgeState.collectAsStateWithLifecycle()
    val spriteFrame by vm.spriteFrame.collectAsStateWithLifecycle()
    val isMuted by vm.isMuted.collectAsStateWithLifecycle()
    val isSpeaking by vm.isSpeaking.collectAsStateWithLifecycle()
    val voiceLevel by vm.voiceLevel.collectAsStateWithLifecycle()
    val quizIdx by vm.quizIdx.collectAsStateWithLifecycle()

    val snackbarHostState = remember { SnackbarHostState() }
    LaunchedEffect(toastNotice) {
        val msg = toastNotice ?: return@LaunchedEffect
        snackbarHostState.showSnackbar(msg)
        vm.clearNotice()
    }

    when (val state = profileState) {
        UiState.Loading -> {
            Box(
                modifier = Modifier
                    .fillMaxSize()
                    .background(AmadeusColors.BgVoid),
                contentAlignment = Alignment.Center
            ) {
                Column(
                    horizontalAlignment = Alignment.CenterHorizontally,
                    verticalArrangement = Arrangement.spacedBy(12.dp)
                ) {
                    CircularProgressIndicator(color = AmadeusColors.CyberAmber)
                    Text(
                        text = "Đang đồng bộ hồ sơ Triệu Hồi Sư...",
                        style = MaterialTheme.typography.bodyMedium,
                        color = AmadeusColors.TextSecondary
                    )
                }
            }
        }

        is UiState.Error -> {
            Box(
                modifier = Modifier
                    .fillMaxSize()
                    .background(AmadeusColors.BgVoid)
                    .padding(24.dp),
                contentAlignment = Alignment.Center
            ) {
                Column(
                    horizontalAlignment = Alignment.CenterHorizontally,
                    verticalArrangement = Arrangement.spacedBy(12.dp)
                ) {
                    Text(
                        text = state.message,
                        style = MaterialTheme.typography.bodyLarge,
                        color = AmadeusColors.StatusBad
                    )
                    Button(
                        onClick = {
                            signOutUser(credentialManager, scope)
                        }
                    ) {
                        Text(stringResource(R.string.sign_out))
                    }
                }
            }
        }

        is UiState.Success -> {
            val profile = state.data
            val navController = rememberNavController()
            val backStackEntry by navController.currentBackStackEntryAsState()
            val destination = backStackEntry?.destination

            fun navigateTab(route: AppRoute) {
                navController.navigate(route) {
                    popUpTo(AppRoute.SummonHub) { saveState = true }
                    launchSingleTop = true
                    restoreState = true
                }
            }

            val wallpaperRes = when (profile.wallpaperId) {
                "cosmic" -> R.drawable.wall_cosmic_space
                "ahri" -> R.drawable.wall_ahri_10
                else -> null
            }

            BoxWithConstraints(
                modifier = Modifier
                    .fillMaxSize()
                    .background(AmadeusColors.BgVoid)
            ) {
                val useRail = maxWidth >= 700.dp

                if (wallpaperRes != null) {
                    Image(
                        painter = painterResource(id = wallpaperRes),
                        contentDescription = null,
                        contentScale = ContentScale.Crop,
                        modifier = Modifier
                            .fillMaxSize()
                            .alpha(0.24f)
                    )
                }

                Scaffold(
                    containerColor = Color.Transparent,
                    snackbarHost = { SnackbarHost(snackbarHostState) },
                    contentWindowInsets = WindowInsets(0, 0, 0, 0),
                    bottomBar = {
                        if (!useRail) {
                            NavigationBar(
                                containerColor = Color(0xEC090D16),
                                windowInsets = WindowInsets.navigationBars
                            ) {
                                gameTabs.forEach { tab ->
                                    val selected = destination?.hasRoute(tab.route::class) == true
                                    NavigationBarItem(
                                        selected = selected,
                                        onClick = { navigateTab(tab.route) },
                                        icon = {
                                            Icon(
                                                imageVector = tab.icon,
                                                contentDescription = stringResource(tab.labelRes)
                                            )
                                        },
                                        label = {
                                            Text(
                                                text = stringResource(tab.labelRes),
                                                fontSize = 11.sp,
                                                maxLines = 1
                                            )
                                        },
                                        colors = NavigationBarItemDefaults.colors(
                                            selectedIconColor = AmadeusColors.CyberAmber,
                                            selectedTextColor = AmadeusColors.CyberAmber,
                                            indicatorColor = Color(0x33FF8C1A),
                                            unselectedIconColor = AmadeusColors.TextSecondary,
                                            unselectedTextColor = AmadeusColors.TextSecondary
                                        ),
                                        modifier = Modifier.testTag(tab.tag)
                                    )
                                }
                            }
                        }
                    }
                ) { innerPadding ->
                    Row(
                        modifier = Modifier
                            .fillMaxSize()
                            .padding(innerPadding)
                    ) {
                        if (useRail) {
                            NavigationRail(
                                containerColor = Color(0xEC090D16),
                                modifier = Modifier.fillMaxHeight()
                            ) {
                                gameTabs.forEach { tab ->
                                    val selected = destination?.hasRoute(tab.route::class) == true
                                    NavigationRailItem(
                                        selected = selected,
                                        onClick = { navigateTab(tab.route) },
                                        icon = {
                                            Icon(
                                                imageVector = tab.icon,
                                                contentDescription = stringResource(tab.labelRes)
                                            )
                                        },
                                        label = {
                                            Text(
                                                text = stringResource(tab.labelRes),
                                                fontSize = 11.sp,
                                                maxLines = 1
                                            )
                                        },
                                        colors = NavigationRailItemDefaults.colors(
                                            selectedIconColor = AmadeusColors.CyberAmber,
                                            selectedTextColor = AmadeusColors.CyberAmber,
                                            indicatorColor = Color(0x33FF8C1A),
                                            unselectedIconColor = AmadeusColors.TextSecondary,
                                            unselectedTextColor = AmadeusColors.TextSecondary
                                        ),
                                        modifier = Modifier.testTag(tab.tag)
                                    )
                                }
                            }
                        }

                        Column(modifier = Modifier.weight(1f).fillMaxHeight()) {
                            GameHudHeader(
                                profile = profile,
                                isMuted = isMuted,
                                onToggleMute = { vm.toggleMute() }
                            )

                            NavHost(
                                navController = navController,
                                startDestination = AppRoute.SummonHub,
                                modifier = Modifier.weight(1f).fillMaxWidth()
                            ) {
                                composable<AppRoute.SummonHub> {
                                    SummonHubScreen(
                                        profile = profile,
                                        rateUpCard = vm.rateUpCard(),
                                        lastPulled = lastPulled,
                                        isBusy = isBusy,
                                        onSummon = { banner, cnt, cb ->
                                            vm.summonCards(profile, banner, cnt, cb)
                                        },
                                        onClaimDaily = { cb ->
                                            vm.claimDaily(profile, cb)
                                        }
                                    )
                                }

                                composable<AppRoute.Codex> {
                                    CodexScreen(
                                        profile = profile,
                                        spriteFrame = spriteFrame,
                                        aiJudgeState = aiJudgeState,
                                        isMuted = isMuted,
                                        isBusy = isBusy,
                                        onMergeCard = { card, cb ->
                                            vm.mergeDuplicates(profile, card, cb)
                                        },
                                        onAwakenStar = { card ->
                                            vm.awakenStar(profile, card)
                                        },
                                        onToggleDeckSlot = { cardId ->
                                            vm.toggleDeckSlot(profile, cardId)
                                        },
                                        onAskAiReview = { card ->
                                            vm.consultAiOnCard(profile, card)
                                        },
                                        onResetAi = { vm.resetAiJudgeState() }
                                    )
                                }

                                composable<AppRoute.Arena> {
                                    ArenaScreen(
                                        profile = profile,
                                        spriteFrame = spriteFrame,
                                        aiJudgeState = aiJudgeState,
                                        voiceLevel = voiceLevel,
                                        isSpeaking = isSpeaking,
                                        isMuted = isMuted,
                                        onSwitchPersona = { pid ->
                                            vm.selectPersona(profile, pid)
                                        },
                                        onLaunchTrial = { trialCase, card, arg ->
                                            vm.launchCourtTrial(profile, trialCase, card, arg)
                                        },
                                        onGoToSummon = { navigateTab(AppRoute.SummonHub) }
                                    )
                                }

                                composable<AppRoute.Bounties> {
                                    QuestsVaultScreen(
                                        profile = profile,
                                        quizIdx = quizIdx,
                                        isBusy = isBusy,
                                        onClaimQuest = { quest ->
                                            vm.claimQuest(profile, quest)
                                        },
                                        onSubmitQuizAnswer = { correct ->
                                            vm.submitQuizAnswer(profile, correct)
                                        },
                                        onUnlockThemeWithSr = { wallId ->
                                            vm.unlockThemeWithSr(profile, wallId)
                                        },
                                        onSelectWallpaper = { wallId ->
                                            vm.selectWallpaper(profile, wallId)
                                        },
                                        onSelectPersona = { pid ->
                                            vm.selectPersona(profile, pid)
                                        },
                                        onUpdateNickname = { nick ->
                                            vm.updateNickname(profile, nick)
                                        }
                                    )
                                }

                                composable<AppRoute.HallOfFame> {
                                    HallOfFameScreen(
                                        currentUserId = currentUserId,
                                        leaderboardState = leaderboardState,
                                        pullHistoryState = pullHistoryState,
                                        trialsState = trialsState,
                                        onSignOut = {
                                            signOutUser(credentialManager, scope)
                                        }
                                    )
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
