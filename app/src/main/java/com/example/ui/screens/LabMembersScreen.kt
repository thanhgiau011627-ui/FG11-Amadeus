package com.example.ui.screens

import androidx.activity.compose.BackHandler
import androidx.compose.foundation.ExperimentalFoundationApi
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.combinedClickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.lazy.LazyRow
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.ArrowBack
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.Checkbox
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Slider
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import com.example.R
import com.example.ai.AmadeusMood
import com.example.data.GachaState
import com.example.data.LabMembersRepo
import com.example.data.TvConfig
import com.example.data.WibuLawCard
import com.example.ui.theme.AmadeusColors
import kotlin.math.roundToInt

private enum class LabDialogMode {
    NONE,
    KURISU_WAKE_PASSCODE,
    KURISU_WAKE_EDIT,
    KURISU_CHANGE_PASSCODE,
    OKABE_ADMIN_PASSCODE,
    OKABE_ADMIN_EDIT,
    MAYURI_MOOD_CFG,
    LUKA_YOUTUBE_CFG,
    DARU_TRADE_RESULT
}

@OptIn(ExperimentalFoundationApi::class)
@Composable
fun LabMembersScreen(
    passcode: String,
    voiceWakeKey: String,
    gachaState: GachaState,
    currentMood: AmadeusMood,
    tvConfig: TvConfig,
    onSavePasscode: (String) -> Unit,
    onSaveWakeKey: (String) -> Unit,
    onSaveMoodConfig: (scalePct: Int, dailyCap: Int) -> Unit,
    onOkabeAdminApply: (tokens: Int?, clearDaily: Boolean, clearMoodGain: Boolean, newMood: AmadeusMood?) -> Unit,
    onTradeDaru: ((WibuLawCard?) -> Unit) -> Unit,
    onSaveYouTubeCfg: (poolCsv: String, usedCsv: String, autoOpen: Boolean) -> Unit,
    onBack: () -> Unit
) {
    BackHandler { onBack() }

    val members = LabMembersRepo.members
    var selectedMember by remember { mutableStateOf(members.first()) }
    var dialogMode by remember { mutableStateOf(LabDialogMode.NONE) }
    var passInput by remember { mutableStateOf("") }
    var passError by remember { mutableStateOf("") }
    var daruMessage by remember { mutableStateOf("") }

    Box(
        modifier = Modifier
            .fillMaxSize()
            .background(AmadeusColors.BgVoid)
            .navigationBarsPadding()
    ) {
        Column(
            modifier = Modifier
                .widthIn(max = 600.dp)
                .fillMaxSize()
                .align(Alignment.Center)
                .padding(horizontal = 14.dp, vertical = 10.dp),
            verticalArrangement = Arrangement.spacedBy(10.dp)
        ) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                IconButton(
                    onClick = onBack,
                    modifier = Modifier.testTag("lab_back_button")
                ) {
                    Icon(
                        imageVector = Icons.AutoMirrored.Filled.ArrowBack,
                        contentDescription = "Back",
                        tint = AmadeusColors.CyberAmber
                    )
                }
                Column {
                    Text(
                        text = "FUTURE GADGET LAB // ROSTER",
                        style = MaterialTheme.typography.labelMedium,
                        color = AmadeusColors.CyberAmber
                    )
                    Text(
                        text = "Tap or long-press selected avatar for lab secrets",
                        style = MaterialTheme.typography.labelSmall,
                        color = AmadeusColors.TextSecondary
                    )
                }
            }

            // Horizontal Avatar Strip
            LazyRow(
                horizontalArrangement = Arrangement.spacedBy(8.dp),
                contentPadding = PaddingValues(horizontal = 2.dp)
            ) {
                items(members) { m ->
                    val isSelected = m.id == selectedMember.id
                    Column(
                        horizontalAlignment = Alignment.CenterHorizontally,
                        modifier = Modifier
                            .clip(RoundedCornerShape(10.dp))
                            .background(if (isSelected) Color(0xFF172030) else Color(0xFF0A0F18))
                            .border(
                                width = if (isSelected) 2.dp else 1.dp,
                                color = if (isSelected) m.accentColor else AmadeusColors.BorderMuted,
                                shape = RoundedCornerShape(10.dp)
                            )
                            .clickable { selectedMember = m }
                            .padding(6.dp)
                            .testTag("lab_member_chip_${m.id}")
                    ) {
                        Image(
                            painter = painterResource(m.avatarRes),
                            contentDescription = m.fullName,
                            contentScale = ContentScale.Fit,
                            modifier = Modifier.size(46.dp, 88.dp)
                        )
                        Text(
                            text = "#00${m.id}",
                            style = MaterialTheme.typography.labelSmall,
                            color = m.accentColor
                        )
                    }
                }
            }

            // Selected Member Detail Panel + Secret Trigger on Portrait
            Column(
                modifier = Modifier
                    .weight(1f)
                    .fillMaxWidth()
                    .clip(RoundedCornerShape(14.dp))
                    .background(AmadeusColors.PanelDark)
                    .border(1.5.dp, selectedMember.accentColor.copy(alpha = 0.65f), RoundedCornerShape(14.dp))
                    .padding(14.dp)
                    .verticalScroll(rememberScrollState()),
                verticalArrangement = Arrangement.spacedBy(10.dp)
            ) {
                Row(
                    horizontalArrangement = Arrangement.spacedBy(14.dp),
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    Box(
                        modifier = Modifier
                            .clip(RoundedCornerShape(10.dp))
                            .background(Color(0xFF060910))
                            .border(1.dp, selectedMember.accentColor, RoundedCornerShape(10.dp))
                            .combinedClickable(
                                onClick = {
                                    passInput = ""
                                    passError = ""
                                    when (selectedMember.id) {
                                        4 -> dialogMode = LabDialogMode.KURISU_WAKE_PASSCODE
                                        2 -> dialogMode = LabDialogMode.MAYURI_MOOD_CFG
                                        3 -> {
                                            onTradeDaru { card ->
                                                daruMessage = if (card != null) {
                                                    "Traded SR card '${card.topic}' for Daru's secret Ahri Home Wallpaper (active until next solar shift)!"
                                                } else {
                                                    "No SR card owned yet! Pull Wibu Gacha to get an SR card to trade with Daru."
                                                }
                                                dialogMode = LabDialogMode.DARU_TRADE_RESULT
                                            }
                                        }
                                        6 -> dialogMode = LabDialogMode.LUKA_YOUTUBE_CFG
                                    }
                                },
                                onLongClick = {
                                    passInput = ""
                                    passError = ""
                                    when (selectedMember.id) {
                                        4 -> dialogMode = LabDialogMode.KURISU_CHANGE_PASSCODE
                                        1 -> dialogMode = LabDialogMode.OKABE_ADMIN_PASSCODE
                                    }
                                }
                            )
                            .padding(8.dp)
                            .testTag("lab_detail_portrait_${selectedMember.id}")
                    ) {
                        Image(
                            painter = painterResource(selectedMember.avatarRes),
                            contentDescription = "${selectedMember.fullName} Portrait",
                            modifier = Modifier.size(64.dp, 160.dp)
                        )
                    }

                    Column(verticalArrangement = Arrangement.spacedBy(4.dp)) {
                        Text(
                            text = "LAB MEM #00${selectedMember.id} • ${selectedMember.codename}",
                            style = MaterialTheme.typography.labelSmall,
                            color = selectedMember.accentColor
                        )
                        Text(
                            text = selectedMember.fullName,
                            style = MaterialTheme.typography.headlineSmall,
                            color = AmadeusColors.TextPrimary
                        )
                        Text(
                            text = selectedMember.roleTitle,
                            style = MaterialTheme.typography.bodyMedium,
                            color = AmadeusColors.NixieGlow
                        )
                        Text(
                            text = selectedMember.divergenceNote,
                            style = MaterialTheme.typography.labelSmall,
                            color = AmadeusColors.NeuralCyan
                        )
                    }
                }

                Text(
                    text = "\"${selectedMember.iconicLine}\"",
                    style = MaterialTheme.typography.bodyMedium,
                    color = AmadeusColors.NixieGlow
                )

                val secretHint = when (selectedMember.id) {
                    1 -> "Lab Secret: Long-press Okabe's portrait (passcode) for Gacha/Mood Admin."
                    2 -> "Lab Secret: Tap Mayuri's portrait to adjust Mood Reward Multiplier & Cap."
                    3 -> "Lab Secret: Tap Daru's portrait to trade 1 SR card for Ahri wallpaper."
                    4 -> "Lab Secret: Tap Kurisu for Voice Wake Key; long-press to change passcode."
                    6 -> "Lab Secret: Tap Luka's portrait for TV YouTube Pool & Auto-Open settings."
                    else -> null
                }
                if (secretHint != null) {
                    Text(
                        text = secretHint,
                        style = MaterialTheme.typography.labelSmall,
                        color = selectedMember.accentColor
                    )
                }
            }
        }
    }

    // Dialogs for Lab Member Secrets
    when (dialogMode) {
        LabDialogMode.KURISU_WAKE_PASSCODE, LabDialogMode.OKABE_ADMIN_PASSCODE -> {
            AlertDialog(
                onDismissRequest = { dialogMode = LabDialogMode.NONE },
                title = { Text("Lab Security Passcode") },
                text = {
                    Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                        OutlinedTextField(
                            value = passInput,
                            onValueChange = { passInput = it },
                            label = { Text("Passcode (default 1234)") },
                            singleLine = true
                        )
                        if (passError.isNotEmpty()) {
                            Text(passError, color = AmadeusColors.StatusBad, style = MaterialTheme.typography.labelSmall)
                        }
                    }
                },
                confirmButton = {
                    TextButton(onClick = {
                        if (passInput == passcode) {
                            dialogMode = if (dialogMode == LabDialogMode.KURISU_WAKE_PASSCODE) {
                                LabDialogMode.KURISU_WAKE_EDIT
                            } else {
                                LabDialogMode.OKABE_ADMIN_EDIT
                            }
                        } else {
                            passError = "Invalid passcode"
                        }
                    }) { Text("Unlock") }
                },
                dismissButton = {
                    TextButton(onClick = { dialogMode = LabDialogMode.NONE }) { Text("Cancel") }
                }
            )
        }

        LabDialogMode.KURISU_WAKE_EDIT -> {
            var wakeDraft by remember(voiceWakeKey) { mutableStateOf(voiceWakeKey) }
            AlertDialog(
                onDismissRequest = { dialogMode = LabDialogMode.NONE },
                title = { Text("Kurisu // Voice Wake Key") },
                text = {
                    OutlinedTextField(
                        value = wakeDraft,
                        onValueChange = { wakeDraft = it },
                        label = { Text("Wake Phrase") },
                        singleLine = true
                    )
                },
                confirmButton = {
                    TextButton(onClick = {
                        onSaveWakeKey(wakeDraft)
                        dialogMode = LabDialogMode.NONE
                    }) { Text("Save") }
                },
                dismissButton = {
                    TextButton(onClick = { dialogMode = LabDialogMode.NONE }) { Text("Cancel") }
                }
            )
        }

        LabDialogMode.KURISU_CHANGE_PASSCODE -> {
            var curDraft by remember { mutableStateOf("") }
            var newDraft by remember { mutableStateOf("") }
            AlertDialog(
                onDismissRequest = { dialogMode = LabDialogMode.NONE },
                title = { Text("Change Lab Passcode") },
                text = {
                    Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                        OutlinedTextField(value = curDraft, onValueChange = { curDraft = it }, label = { Text("Current Passcode") }, singleLine = true)
                        OutlinedTextField(value = newDraft, onValueChange = { newDraft = it }, label = { Text("New Passcode") }, singleLine = true)
                        if (passError.isNotEmpty()) Text(passError, color = AmadeusColors.StatusBad)
                    }
                },
                confirmButton = {
                    TextButton(onClick = {
                        if (curDraft == passcode && newDraft.isNotBlank()) {
                            onSavePasscode(newDraft)
                            dialogMode = LabDialogMode.NONE
                        } else {
                            passError = "Check current passcode & non-empty new passcode"
                        }
                    }) { Text("Save") }
                },
                dismissButton = {
                    TextButton(onClick = { dialogMode = LabDialogMode.NONE }) { Text("Cancel") }
                }
            )
        }

        LabDialogMode.OKABE_ADMIN_EDIT -> {
            var tokDraft by remember { mutableStateOf(gachaState.tokens.toString()) }
            var clearDaily by remember { mutableStateOf(false) }
            var clearMood by remember { mutableStateOf(false) }
            var moodDraft by remember { mutableStateOf(currentMood) }
            AlertDialog(
                onDismissRequest = { dialogMode = LabDialogMode.NONE },
                title = { Text("Hououin Kyouma // Admin") },
                text = {
                    Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                        OutlinedTextField(
                            value = tokDraft,
                            onValueChange = { tokDraft = it.filter { ch -> ch.isDigit() } },
                            label = { Text("Gacha Tokens") },
                            singleLine = true
                        )
                        Row(verticalAlignment = Alignment.CenterVertically) {
                            Checkbox(checked = clearDaily, onCheckedChange = { clearDaily = it })
                            Text("Reset Daily Gacha Claim")
                        }
                        Row(verticalAlignment = Alignment.CenterVertically) {
                            Checkbox(checked = clearMood, onCheckedChange = { clearMood = it })
                            Text("Reset Daily Mood Gain (${gachaState.moodGainToday})")
                        }
                        Text("Force Amadeus Mood:", style = MaterialTheme.typography.labelSmall)
                        Row(horizontalArrangement = Arrangement.spacedBy(4.dp)) {
                            AmadeusMood.entries.take(3).forEach { m ->
                                TextButton(onClick = { moodDraft = m }) {
                                    Text(m.key, color = if (moodDraft == m) m.color else AmadeusColors.TextSecondary)
                                }
                            }
                        }
                    }
                },
                confirmButton = {
                    TextButton(onClick = {
                        onOkabeAdminApply(tokDraft.toIntOrNull(), clearDaily, clearMood, moodDraft)
                        dialogMode = LabDialogMode.NONE
                    }) { Text("Apply") }
                },
                dismissButton = {
                    TextButton(onClick = { dialogMode = LabDialogMode.NONE }) { Text("Cancel") }
                }
            )
        }

        LabDialogMode.MAYURI_MOOD_CFG -> {
            var scale by remember(gachaState.moodScalePct) { mutableIntStateOf(gachaState.moodScalePct) }
            var cap by remember(gachaState.moodDailyCap) { mutableIntStateOf(gachaState.moodDailyCap) }
            AlertDialog(
                onDismissRequest = { dialogMode = LabDialogMode.NONE },
                title = { Text("Mayuri // Mood Token Config") },
                text = {
                    Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
                        Text("Mood Multiplier: $scale%")
                        Slider(value = scale.toFloat(), onValueChange = { scale = it.roundToInt() }, valueRange = 0f..300f)
                        Text("Daily Mood Token Cap: $cap")
                        Slider(value = cap.toFloat(), onValueChange = { cap = it.roundToInt() }, valueRange = 0f..1000f)
                    }
                },
                confirmButton = {
                    TextButton(onClick = {
                        onSaveMoodConfig(scale, cap)
                        dialogMode = LabDialogMode.NONE
                    }) { Text("Save") }
                },
                dismissButton = {
                    TextButton(onClick = { dialogMode = LabDialogMode.NONE }) { Text("Cancel") }
                }
            )
        }

        LabDialogMode.LUKA_YOUTUBE_CFG -> {
            var poolDraft by remember(tvConfig.ytPool) { mutableStateOf(tvConfig.ytPool) }
            var usedDraft by remember(tvConfig.ytUsed) { mutableStateOf(tvConfig.ytUsed) }
            var autoOpen by remember(tvConfig.autoOpenYt) { mutableStateOf(tvConfig.autoOpenYt) }
            AlertDialog(
                onDismissRequest = { dialogMode = LabDialogMode.NONE },
                title = { Text("Luka // TV YouTube Config") },
                text = {
                    Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                        OutlinedTextField(value = poolDraft, onValueChange = { poolDraft = it }, label = { Text("Video ID Pool (comma-separated)") })
                        OutlinedTextField(value = usedDraft, onValueChange = { usedDraft = it }, label = { Text("Used Video IDs") })
                        Row(verticalAlignment = Alignment.CenterVertically) {
                            Checkbox(checked = autoOpen, onCheckedChange = { autoOpen = it })
                            Text("Auto-open Summon after Boot")
                        }
                    }
                },
                confirmButton = {
                    TextButton(onClick = {
                        onSaveYouTubeCfg(poolDraft, usedDraft, autoOpen)
                        dialogMode = LabDialogMode.NONE
                    }) { Text("Save") }
                },
                dismissButton = {
                    TextButton(onClick = { dialogMode = LabDialogMode.NONE }) { Text("Cancel") }
                }
            )
        }

        LabDialogMode.DARU_TRADE_RESULT -> {
            AlertDialog(
                onDismissRequest = { dialogMode = LabDialogMode.NONE },
                title = { Text("Daru // Wallpaper Exchange") },
                text = { Text(daruMessage) },
                confirmButton = {
                    TextButton(onClick = { dialogMode = LabDialogMode.NONE }) { Text("OK") }
                }
            )
        }

        LabDialogMode.NONE -> Unit
    }
}
