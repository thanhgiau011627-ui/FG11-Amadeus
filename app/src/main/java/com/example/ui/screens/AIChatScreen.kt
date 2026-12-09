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
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.lazy.rememberLazyListState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.ArrowBack
import androidx.compose.material.icons.automirrored.filled.Send
import androidx.compose.material.icons.filled.DeleteOutline
import androidx.compose.material.icons.filled.Mic
import androidx.compose.material.icons.filled.Psychology
import androidx.compose.material.icons.filled.Stop
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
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
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.unit.dp
import androidx.core.content.ContextCompat
import com.example.R
import com.example.ai.ChatHistoryEntry
import com.example.ui.theme.AmadeusColors

@OptIn(ExperimentalFoundationApi::class)
@Composable
fun AIChatScreen(
    history: List<ChatHistoryEntry>,
    personaLabel: String,
    isBusy: Boolean,
    isListening: Boolean,
    errorMessage: String?,
    onSend: (String) -> Unit,
    onStartVoice: () -> Unit,
    onStopVoice: () -> Unit,
    onClearChat: () -> Unit,
    onOpenAmadeusAvatar: () -> Unit,
    onBack: () -> Unit
) {
    BackHandler { onBack() }

    val context = LocalContext.current
    var draft by remember { mutableStateOf("") }
    var micNotice by remember { mutableStateOf<String?>(null) }
    val listState = rememberLazyListState()

    val micPermLauncher = rememberLauncherForActivityResult(
        ActivityResultContracts.RequestPermission()
    ) { granted ->
        if (granted) {
            micNotice = null
            onStartVoice()
        } else {
            micNotice = "Microphone permission denied."
        }
    }

    LaunchedEffect(history.size) {
        if (history.isNotEmpty()) {
            listState.animateScrollToItem(history.lastIndex)
        }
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
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                Row(verticalAlignment = Alignment.CenterVertically) {
                    IconButton(
                        onClick = onBack,
                        modifier = Modifier.testTag("chat_back_button")
                    ) {
                        Icon(
                            imageVector = Icons.AutoMirrored.Filled.ArrowBack,
                            contentDescription = "Back",
                            tint = AmadeusColors.CyberAmber
                        )
                    }
                    Column {
                        Text(
                            text = stringResource(R.string.chat_title),
                            style = MaterialTheme.typography.labelMedium,
                            color = AmadeusColors.CyberAmber
                        )
                        Text(
                            text = "TARGET: $personaLabel",
                            style = MaterialTheme.typography.labelSmall,
                            color = AmadeusColors.NeuralCyan
                        )
                    }
                }
                Row {
                    IconButton(
                        onClick = onOpenAmadeusAvatar,
                        modifier = Modifier.testTag("chat_to_amadeus_button")
                    ) {
                        Icon(
                            imageVector = Icons.Filled.Psychology,
                            contentDescription = "Open Avatar View",
                            tint = AmadeusColors.NeuralCyan
                        )
                    }
                    IconButton(
                        onClick = onClearChat,
                        modifier = Modifier.testTag("chat_clear_button")
                    ) {
                        Icon(
                            imageVector = Icons.Filled.DeleteOutline,
                            contentDescription = "Clear Chat History",
                            tint = AmadeusColors.TextSecondary
                        )
                    }
                }
            }

            LazyColumn(
                state = listState,
                verticalArrangement = Arrangement.spacedBy(8.dp),
                modifier = Modifier
                    .weight(1f)
                    .fillMaxWidth()
                    .clip(RoundedCornerShape(10.dp))
                    .background(Color(0xFF070B13))
                    .border(1.dp, AmadeusColors.BorderMuted, RoundedCornerShape(10.dp))
                    .padding(10.dp)
            ) {
                if (history.isEmpty()) {
                    item {
                        Text(
                            text = ">> Amadeus terminal ready. Enter text or hold/tap MIC (long-press MIC for Live Avatar).",
                            style = MaterialTheme.typography.labelMedium,
                            color = AmadeusColors.TextSecondary
                        )
                    }
                }
                items(history) { item ->
                    val align = if (item.isUser) Alignment.CenterEnd else Alignment.CenterStart
                    val bg = if (item.isUser) Color(0xFF1A140A) else Color(0xFF0B1922)
                    val border = if (item.isUser) AmadeusColors.CyberAmber else item.mood.color
                    Box(modifier = Modifier.fillMaxWidth(), contentAlignment = align) {
                        Column(
                            modifier = Modifier
                                .widthIn(max = 420.dp)
                                .clip(RoundedCornerShape(8.dp))
                                .background(bg)
                                .border(1.dp, border.copy(alpha = 0.55f), RoundedCornerShape(8.dp))
                                .padding(horizontal = 10.dp, vertical = 8.dp)
                        ) {
                            Text(
                                text = if (item.isUser) "YOU" else "${personaLabel.uppercase()} ${item.mood.tag}",
                                style = MaterialTheme.typography.labelSmall,
                                color = border
                            )
                            Spacer(Modifier.height(2.dp))
                            Text(
                                text = item.text,
                                style = MaterialTheme.typography.bodyMedium,
                                color = AmadeusColors.TextPrimary
                            )
                        }
                    }
                }
            }

            val err = micNotice ?: errorMessage
            if (!err.isNullOrBlank()) {
                Text(
                    text = "[ERR] $err",
                    style = MaterialTheme.typography.labelSmall,
                    color = AmadeusColors.StatusBad
                )
            }

            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.spacedBy(8.dp),
                verticalAlignment = Alignment.CenterVertically
            ) {
                OutlinedTextField(
                    value = draft,
                    onValueChange = { draft = it },
                    placeholder = { Text(stringResource(R.string.chat_input_hint)) },
                    singleLine = true,
                    modifier = Modifier
                        .weight(1f)
                        .testTag("chat_input_field")
                )

                Box(
                    modifier = Modifier
                        .height(52.dp)
                        .clip(RoundedCornerShape(10.dp))
                        .background(if (isListening) AmadeusColors.StatusBad else Color(0xFF162436))
                        .border(1.dp, AmadeusColors.NeuralCyan.copy(alpha = 0.5f), RoundedCornerShape(10.dp))
                        .combinedClickable(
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
                            onLongClick = onOpenAmadeusAvatar
                        )
                        .padding(horizontal = 14.dp)
                        .testTag("chat_mic_button"),
                    contentAlignment = Alignment.Center
                ) {
                    Icon(
                        imageVector = if (isListening) Icons.Filled.Stop else Icons.Filled.Mic,
                        contentDescription = "Voice input (long-press for Avatar)",
                        tint = Color.White
                    )
                }

                Button(
                    onClick = {
                        val txt = draft.trim()
                        if (txt.isNotEmpty()) {
                            draft = ""
                            onSend(txt)
                        }
                    },
                    enabled = draft.isNotBlank() && !isBusy,
                    colors = ButtonDefaults.buttonColors(containerColor = AmadeusColors.CyberAmber),
                    modifier = Modifier
                        .height(52.dp)
                        .testTag("chat_send_button")
                ) {
                    Icon(
                        imageVector = Icons.AutoMirrored.Filled.Send,
                        contentDescription = "Transmit message",
                        tint = Color.Black
                    )
                }
            }
        }
    }
}
