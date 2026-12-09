package com.example.ui.screens

import androidx.activity.compose.BackHandler
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.itemsIndexed
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.ArrowBack
import androidx.compose.material.icons.filled.Add
import androidx.compose.material.icons.filled.MusicNote
import androidx.compose.material.icons.filled.Pause
import androidx.compose.material.icons.filled.PlayArrow
import androidx.compose.material.icons.filled.Repeat
import androidx.compose.material.icons.filled.SkipNext
import androidx.compose.material.icons.filled.SkipPrevious
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Slider
import androidx.compose.material3.SliderDefaults
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.unit.dp
import com.example.services.MusicPlayerState
import com.example.ui.theme.AmadeusColors

private fun formatMs(ms: Int): String {
    val totalSec = (ms / 1000).coerceAtLeast(0)
    return "%02d:%02d".format(totalSec / 60, totalSec % 60)
}

@Composable
fun MusicScreen(
    state: MusicPlayerState,
    spectrum: FloatArray,
    onAddUris: (List<android.net.Uri>) -> Unit,
    onSelectTrack: (Int) -> Unit,
    onTogglePlayPause: () -> Unit,
    onPrev: () -> Unit,
    onNext: () -> Unit,
    onSeek: (Int) -> Unit,
    onCycleRepeat: () -> Unit,
    onBack: () -> Unit
) {
    BackHandler { onBack() }

    val pickerLauncher = rememberLauncherForActivityResult(
        ActivityResultContracts.OpenMultipleDocuments()
    ) { uris ->
        onAddUris(uris)
    }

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
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                Row(verticalAlignment = Alignment.CenterVertically) {
                    IconButton(
                        onClick = onBack,
                        modifier = Modifier.testTag("music_back_button")
                    ) {
                        Icon(
                            imageVector = Icons.AutoMirrored.Filled.ArrowBack,
                            contentDescription = "Back",
                            tint = AmadeusColors.CyberAmber
                        )
                    }
                    Column {
                        Text(
                            text = "AUDIO // SPECTRUM PLAYER",
                            style = MaterialTheme.typography.labelMedium,
                            color = AmadeusColors.CyberAmber
                        )
                        Text(
                            text = "${state.tracks.size} tracks ready",
                            style = MaterialTheme.typography.labelSmall,
                            color = AmadeusColors.NeuralCyan
                        )
                    }
                }

                OutlinedButton(
                    onClick = { pickerLauncher.launch(arrayOf("audio/*")) },
                    modifier = Modifier.testTag("music_import_button")
                ) {
                    Icon(Icons.Filled.Add, contentDescription = null, modifier = Modifier.size(16.dp))
                    Text(" IMPORT")
                }
            }

            // 16-Band Spectrum Canvas
            Canvas(
                modifier = Modifier
                    .fillMaxWidth()
                    .height(84.dp)
                    .clip(RoundedCornerShape(10.dp))
                    .background(Color(0xFF070B13))
                    .border(1.dp, AmadeusColors.BorderMuted, RoundedCornerShape(10.dp))
                    .padding(horizontal = 10.dp, vertical = 10.dp)
            ) {
                val count = 16
                val slotW = size.width / count
                val barW = slotW * 0.65f
                for (i in 0 until count) {
                    val v = spectrum.getOrElse(i) { 0.05f }.coerceIn(0.05f, 1f)
                    val h = size.height * v
                    val color = if (i < 5) AmadeusColors.CyberAmber else if (i < 11) AmadeusColors.NeuralCyan else AmadeusColors.ElectricMagenta
                    drawRoundRect(
                        color = color,
                        topLeft = Offset(i * slotW + (slotW - barW) / 2f, size.height - h),
                        size = Size(barW, h),
                        cornerRadius = CornerRadius(4f, 4f)
                    )
                }
            }

            // Track List
            LazyColumn(
                verticalArrangement = Arrangement.spacedBy(6.dp),
                modifier = Modifier.weight(1f)
            ) {
                itemsIndexed(state.tracks) { idx, item ->
                    val active = idx == state.currentIndex
                    Row(
                        modifier = Modifier
                            .fillMaxWidth()
                            .clip(RoundedCornerShape(10.dp))
                            .background(if (active) Color(0xFF141E2E) else AmadeusColors.PanelDark)
                            .border(
                                width = 1.dp,
                                color = if (active) AmadeusColors.NeuralCyan else AmadeusColors.BorderMuted,
                                shape = RoundedCornerShape(10.dp)
                            )
                            .clickable { onSelectTrack(idx) }
                            .padding(12.dp)
                            .testTag("music_track_$idx"),
                        horizontalArrangement = Arrangement.spacedBy(10.dp),
                        verticalAlignment = Alignment.CenterVertically
                    ) {
                        Icon(
                            imageVector = Icons.Filled.MusicNote,
                            contentDescription = null,
                            tint = if (active) AmadeusColors.NeuralCyan else AmadeusColors.TextSecondary
                        )
                        Column(modifier = Modifier.weight(1f)) {
                            Text(
                                text = item.title,
                                style = MaterialTheme.typography.titleMedium,
                                color = if (active) AmadeusColors.NixieGlow else AmadeusColors.TextPrimary
                            )
                            Text(
                                text = item.subtitle,
                                style = MaterialTheme.typography.labelSmall,
                                color = AmadeusColors.TextSecondary
                            )
                        }
                        if (active && state.isPlaying) {
                            Text("PLAY", style = MaterialTheme.typography.labelSmall, color = AmadeusColors.NeuralCyan)
                        }
                    }
                }
            }

            // Playback Controls
            Column(
                modifier = Modifier
                    .fillMaxWidth()
                    .clip(RoundedCornerShape(12.dp))
                    .background(AmadeusColors.PanelDark)
                    .border(1.dp, AmadeusColors.BorderMuted, RoundedCornerShape(12.dp))
                    .padding(12.dp)
            ) {
                val track = state.currentTrack
                Text(
                    text = track?.title ?: "No Track Selected",
                    style = MaterialTheme.typography.titleMedium,
                    color = AmadeusColors.TextPrimary
                )
                Slider(
                    value = state.positionMs.toFloat(),
                    onValueChange = { onSeek(it.toInt()) },
                    valueRange = 0f..state.durationMs.coerceAtLeast(1).toFloat(),
                    colors = SliderDefaults.colors(
                        thumbColor = AmadeusColors.CyberAmber,
                        activeTrackColor = AmadeusColors.NeuralCyan
                    )
                )
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.SpaceBetween
                ) {
                    Text(formatMs(state.positionMs), style = MaterialTheme.typography.labelSmall, color = AmadeusColors.TextSecondary)
                    Text(formatMs(state.durationMs), style = MaterialTheme.typography.labelSmall, color = AmadeusColors.TextSecondary)
                }
                Spacer(Modifier.height(6.dp))
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.SpaceEvenly,
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    OutlinedButton(
                        onClick = onCycleRepeat,
                        modifier = Modifier.testTag("music_repeat_button")
                    ) {
                        Icon(Icons.Filled.Repeat, contentDescription = "Repeat mode", modifier = Modifier.size(16.dp))
                        Text(" ${state.repeatMode.label}")
                    }
                    IconButton(onClick = onPrev, modifier = Modifier.testTag("music_prev_button")) {
                        Icon(Icons.Filled.SkipPrevious, contentDescription = "Previous", tint = AmadeusColors.TextPrimary)
                    }
                    Button(
                        onClick = onTogglePlayPause,
                        colors = ButtonDefaults.buttonColors(containerColor = AmadeusColors.CyberAmber),
                        modifier = Modifier.testTag("music_playpause_button")
                    ) {
                        Icon(
                            imageVector = if (state.isPlaying) Icons.Filled.Pause else Icons.Filled.PlayArrow,
                            contentDescription = if (state.isPlaying) "Pause" else "Play",
                            tint = Color.Black
                        )
                    }
                    IconButton(onClick = onNext, modifier = Modifier.testTag("music_next_button")) {
                        Icon(Icons.Filled.SkipNext, contentDescription = "Next", tint = AmadeusColors.TextPrimary)
                    }
                }
            }
        }
    }
}
