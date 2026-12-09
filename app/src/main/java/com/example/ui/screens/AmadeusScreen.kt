package com.example.ui.screens

import android.Manifest
import android.content.pm.PackageManager
import androidx.activity.compose.BackHandler
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.ExperimentalFoundationApi
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.combinedClickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.imePadding
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.ArrowBack
import androidx.compose.material.icons.automirrored.filled.Send
import androidx.compose.material.icons.automirrored.filled.VolumeOff
import androidx.compose.material.icons.automirrored.filled.VolumeUp
import androidx.compose.material.icons.filled.ChatBubbleOutline
import androidx.compose.material.icons.filled.Mic
import androidx.compose.material.icons.filled.Stop
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.FilterChip
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.OutlinedTextFieldDefaults
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.core.content.ContextCompat
import com.example.AmadeusUiState
import com.example.ai.AmadeusMood
import com.example.ai.AmadeusStage
import com.example.ui.components.AmadeusAvatarView
import com.example.ui.components.AmadeusWaveformCanvas
import com.example.ui.theme.AmadeusColors

@OptIn(ExperimentalFoundationApi::class)
@Composable
fun AmadeusScreen(
    state: AmadeusUiState,
    voiceLevel: Int,
    isListening: Boolean,
    onSendText: (String) -> Unit,
    onStartVoice: () -> Unit,
    onStopVoice: () -> Unit,
    onToggleMute: () -> Unit,
    onSwitchPersona: (String) -> Unit,
    onOpenChatLog: () -> Unit,
    onOpenLabMembers: () -> Unit,
    onCalmReset: () -> Unit,
    onBack: () -> Unit
) {
    BackHandler { onBack() }

    val context = LocalContext.current
    var draft by remember { mutableStateOf("") }
    var micNotice by remember { mutableStateOf<String?>(null) }

    val micPermLauncher = rememberLauncherForActivityResult(
        ActivityResultContracts.RequestPermission()
    ) { granted ->
        if (granted) {
            micNotice = null
            onStartVoice()
        } else {
            micNotice = "Microphone permission denied. Type a message below."
        }
    }

    val stageLabel = when (state.stage) {
        AmadeusStage.IDLE -> "CONNECTING"
        AmadeusStage.LISTEN -> "LISTEN"
        AmadeusStage.USER -> "USER MIC"
        AmadeusStage.THINK -> "THINKING"
        AmadeusStage.TALK -> "TALKING"
        AmadeusStage.MUTED -> "MUTED"
    }

    Box(
        modifier = Modifier
            .fillMaxSize()
            .background(AmadeusColors.BgVoid)
            .navigationBarsPadding()
            .imePadding()
    ) {
        Column(
            modifier = Modifier
                .widthIn(max = 600.dp)
                .fillMaxSize()
                .align(Alignment.Center)
                .padding(horizontal = 14.dp, vertical = 10.dp),
            verticalArrangement = Arrangement.spacedBy(10.dp)
        ) {
            // Top Header Row
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                Row(verticalAlignment = Alignment.CenterVertically) {
                    IconButton(
                        onClick = onBack,
                        modifier = Modifier.testTag("amadeus_back_button")
                    ) {
                        Icon(
                            imageVector = Icons.AutoMirrored.Filled.ArrowBack,
                            contentDescription = "Back",
                            tint = AmadeusColors.CyberAmber
                        )
                    }
                    Column {
                        Text(
                            text = "AMADEUS SYSTEM // ${state.persona.label.uppercase()}",
                            style = MaterialTheme.typography.labelMedium,
                            color = AmadeusColors.CyberAmber
                        )
                        Text(
                            text = "${state.mood.tag}  •  $stageLabel",
                            style = MaterialTheme.typography.labelSmall,
                            color = state.mood.color
                        )
                    }
                }

                Row(verticalAlignment = Alignment.CenterVertically) {
                    IconButton(
                        onClick = onOpenChatLog,
                        modifier = Modifier.testTag("amadeus_chatlog_button")
                    ) {
                        Icon(
                            imageVector = Icons.Filled.ChatBubbleOutline,
                            contentDescription = "Open Terminal Chat Log",
                            tint = AmadeusColors.NeuralCyan
                        )
                    }
                    IconButton(
                        onClick = onToggleMute,
                        modifier = Modifier.testTag("amadeus_mute_button")
                    ) {
                        Icon(
                            imageVector = if (state.muted) Icons.AutoMirrored.Filled.VolumeOff else Icons.AutoMirrored.Filled.VolumeUp,
                            contentDescription = if (state.muted) "Unmute Voice" else "Mute Voice",
                            tint = if (state.muted) AmadeusColors.StatusBad else AmadeusColors.NeuralCyan
                        )
                    }
                }
            }

            // Persona chips
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.spacedBy(8.dp)
            ) {
                FilterChip(
                    selected = state.persona.id == "kurisu",
                    onClick = { onSwitchPersona("kurisu") },
                    label = { Text("Kurisu [004]") },
                    modifier = Modifier.testTag("persona_kurisu_chip")
                )
                FilterChip(
                    selected = state.persona.id == "frieren",
                    onClick = { onSwitchPersona("frieren") },
                    label = { Text("Frieren [MAGE]") },
                    modifier = Modifier.testTag("persona_frieren_chip")
                )
            }

            // Upper Split: Avatar + Telemetry/Waveform OR Angry Takeover
            Row(
                modifier = Modifier
                    .fillMaxWidth()
                    .weight(0.95f),
                horizontalArrangement = Arrangement.spacedBy(10.dp),
                verticalAlignment = Alignment.CenterVertically
            ) {
                AmadeusAvatarView(
                    persona = state.persona,
                    mood = state.mood,
                    eyeIndex = state.eyeIndex,
                    mouthIndex = state.mouthIndex,
                    muted = state.muted,
                    onTapAvatar = onToggleMute,
                    modifier = Modifier
                        .size(164.dp)
                )

                Column(
                    modifier = Modifier
                        .weight(1f)
                        .clip(RoundedCornerShape(10.dp))
                        .background(Color(0xFF0A0F1A))
                        .border(1.dp, AmadeusColors.BorderMuted, RoundedCornerShape(10.dp))
                        .combinedClickable(
                            onClick = {},
                            onLongClick = onOpenLabMembers
                        )
                        .padding(10.dp)
                        .testTag("amadeus_profile_panel"),
                    verticalArrangement = Arrangement.spacedBy(8.dp)
                ) {
                    if (state.mood == AmadeusMood.ANGRY) {
                        Text(
                            text = "HOSTILITY OVERRIDE",
                            style = MaterialTheme.typography.labelMedium,
                            color = AmadeusColors.StatusBad,
                            fontWeight = FontWeight.Bold
                        )
                        Text(
                            text = "Exiting while ANGRY triggers SmartHome all-off & deducts gacha tokens.",
                            style = MaterialTheme.typography.labelSmall,
                            color = AmadeusColors.TextSecondary
                        )
                        Button(
                            onClick = onCalmReset,
                            colors = ButtonDefaults.buttonColors(containerColor = AmadeusColors.StatusBad),
                            modifier = Modifier.fillMaxWidth()
                        ) {
                            Text("APOLOGIZE", color = Color.White)
                        }
                    } else {
                        Text(
                            text = "SUBJECT: ${state.persona.subjectId}",
                            style = MaterialTheme.typography.labelSmall,
                            color = AmadeusColors.NeuralCyan
                        )
                        AmadeusWaveformCanvas(
                            voiceLevel = voiceLevel,
                            activeColor = state.mood.color,
                            isActiveWave = state.stage == AmadeusStage.TALK || state.stage == AmadeusStage.USER
                        )
                        Text(
                            text = "Long-press panel -> Lab Members • Tap avatar -> Mute",
                            style = MaterialTheme.typography.labelSmall,
                            color = AmadeusColors.TextSecondary
                        )
                    }
                }
            }

            // Live Caption Terminal
            Column(
                modifier = Modifier
                    .fillMaxWidth()
                    .weight(1f)
                    .clip(RoundedCornerShape(10.dp))
                    .background(Color(0xFF070B13))
                    .border(1.dp, state.mood.color.copy(alpha = 0.45f), RoundedCornerShape(10.dp))
                    .padding(12.dp)
                    .verticalScroll(rememberScrollState())
            ) {
                Text(
                    text = state.caption,
                    style = MaterialTheme.typography.bodyLarge,
                    color = AmadeusColors.TextPrimary,
                    modifier = Modifier.testTag("amadeus_live_caption")
                )
                val err = micNotice ?: state.errorMessage
                if (!err.isNullOrBlank()) {
                    Spacer(Modifier.height(6.dp))
                    Text(
                        text = "[ERR] $err",
                        style = MaterialTheme.typography.labelSmall,
                        color = AmadeusColors.StatusBad
                    )
                }
            }

            // Composer & Voice Input Row
            Row(
                modifier = Modifier.fillMaxWidth(),
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.spacedBy(8.dp)
            ) {
                OutlinedTextField(
                    value = draft,
                    onValueChange = { draft = it },
                    placeholder = { Text("Speak or type to ${state.persona.label}...") },
                    singleLine = true,
                    colors = OutlinedTextFieldDefaults.colors(
                        focusedBorderColor = AmadeusColors.NeuralCyan,
                        unfocusedBorderColor = AmadeusColors.BorderMuted
                    ),
                    modifier = Modifier
                        .weight(1f)
                        .testTag("amadeus_text_input")
                )

                Button(
                    onClick = {
                        if (isListening) {
                            onStopVoice()
                        } else {
                            val granted = ContextCompat.checkSelfPermission(
                                context,
                                Manifest.permission.RECORD_AUDIO
                            ) == PackageManager.PERMISSION_GRANTED
                            if (granted) onStartVoice() else micPermLauncher.launch(Manifest.permission.RECORD_AUDIO)
                        }
                    },
                    colors = ButtonDefaults.buttonColors(
                        containerColor = if (isListening) AmadeusColors.StatusBad else Color(0xFF162436)
                    ),
                    modifier = Modifier
                        .height(52.dp)
                        .testTag("amadeus_mic_button")
                ) {
                    Icon(
                        imageVector = if (isListening) Icons.Filled.Stop else Icons.Filled.Mic,
                        contentDescription = if (isListening) "Stop voice input" else "Voice input",
                        tint = Color.White
                    )
                }

                Button(
                    onClick = {
                        val msg = draft.trim()
                        if (msg.isNotEmpty()) {
                            draft = ""
                            onSendText(msg)
                        }
                    },
                    enabled = draft.isNotBlank() && !state.isBusy,
                    colors = ButtonDefaults.buttonColors(containerColor = AmadeusColors.CyberAmber),
                    modifier = Modifier
                        .height(52.dp)
                        .testTag("amadeus_send_button")
                ) {
                    Icon(
                        imageVector = Icons.AutoMirrored.Filled.Send,
                        contentDescription = "Transmit",
                        tint = Color.Black
                    )
                }
            }
        }
    }
}
