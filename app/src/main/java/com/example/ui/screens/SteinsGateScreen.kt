package com.example.ui.screens

import androidx.activity.compose.BackHandler
import androidx.compose.foundation.background
import androidx.compose.foundation.border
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
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.KeyboardArrowLeft
import androidx.compose.material.icons.automirrored.filled.KeyboardArrowRight
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.Icon
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.example.data.WorldLineLoreRepo
import com.example.ui.theme.AmadeusColors
import com.example.ui.theme.OrbitronFont
import kotlinx.coroutines.delay

@Composable
fun SteinsGateScreen(
    autoAdvanceToDefault: () -> Unit,
    onSosHome: () -> Unit
) {
    BackHandler { onSosHome() }

    val nodes = WorldLineLoreRepo.nodes
    var index by remember { mutableIntStateOf(0) }
    var autoPlaying by remember { mutableIntStateOf(1) }

    LaunchedEffect(index, autoPlaying) {
        if (autoPlaying == 1) {
            delay(2100L)
            if (index + 1 < nodes.size) {
                index++
            } else {
                autoAdvanceToDefault()
            }
        }
    }

    val node = nodes[index]
    val accentColor = when {
        node.title.startsWith("Steins;Gate") -> AmadeusColors.NeuralCyan
        node.title.startsWith("Alpha") -> AmadeusColors.CyberAmber
        else -> Color(0xFF60A5FA)
    }

    Box(
        modifier = Modifier
            .fillMaxSize()
            .background(Color(0xFF04060B))
            .navigationBarsPadding()
            .padding(16.dp),
        contentAlignment = Alignment.Center
    ) {
        Column(
            modifier = Modifier
                .widthIn(max = 560.dp)
                .fillMaxSize(),
            verticalArrangement = Arrangement.SpaceBetween,
            horizontalAlignment = Alignment.CenterHorizontally
        ) {
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                Column {
                    Text(
                        text = "ATTRACTOR FIELD NODE ${index + 1}/${nodes.size}",
                        style = MaterialTheme.typography.labelSmall,
                        color = AmadeusColors.NeuralCyan
                    )
                    Text(
                        text = node.title.uppercase(),
                        style = MaterialTheme.typography.titleMedium,
                        color = accentColor
                    )
                }

                Button(
                    onClick = {
                        autoPlaying = 0
                        onSosHome()
                    },
                    colors = ButtonDefaults.buttonColors(
                        containerColor = Color(0xFF8B1D24),
                        contentColor = Color.White
                    ),
                    modifier = Modifier.testTag("steins_sos_button")
                ) {
                    Text("SOS // HOME", style = MaterialTheme.typography.labelMedium)
                }
            }

            // Nixie Divergence Meter Readout
            Column(
                modifier = Modifier
                    .fillMaxWidth()
                    .clip(RoundedCornerShape(14.dp))
                    .background(Color(0xFF0B0E17))
                    .border(1.5.dp, accentColor.copy(alpha = 0.65f), RoundedCornerShape(14.dp))
                    .padding(horizontal = 16.dp, vertical = 22.dp),
                horizontalAlignment = Alignment.CenterHorizontally
            ) {
                Text(
                    text = node.divergence,
                    fontFamily = OrbitronFont,
                    fontWeight = FontWeight.Bold,
                    fontSize = 36.sp,
                    letterSpacing = 2.sp,
                    color = AmadeusColors.NixieGlow,
                    textAlign = TextAlign.Center
                )
                Spacer(Modifier.height(8.dp))
                Text(
                    text = node.title,
                    style = MaterialTheme.typography.titleMedium,
                    color = accentColor,
                    textAlign = TextAlign.Center
                )
                Spacer(Modifier.height(14.dp))
                Column(
                    modifier = Modifier
                        .fillMaxWidth()
                        .height(140.dp)
                        .verticalScroll(rememberScrollState())
                        .clip(RoundedCornerShape(8.dp))
                        .background(Color(0xFF06090F))
                        .padding(12.dp)
                ) {
                    Text(
                        text = node.description,
                        style = MaterialTheme.typography.bodyMedium,
                        color = AmadeusColors.TextPrimary
                    )
                }
            }

            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.spacedBy(10.dp),
                verticalAlignment = Alignment.CenterVertically
            ) {
                OutlinedButton(
                    onClick = {
                        autoPlaying = 0
                        index = (index - 1 + nodes.size) % nodes.size
                    },
                    modifier = Modifier
                        .weight(1f)
                        .height(50.dp)
                        .testTag("steins_prev_button")
                ) {
                    Icon(Icons.AutoMirrored.Filled.KeyboardArrowLeft, contentDescription = "Previous worldline")
                    Text("PREV")
                }

                Button(
                    onClick = {
                        autoPlaying = 0
                        autoAdvanceToDefault()
                    },
                    colors = ButtonDefaults.buttonColors(containerColor = AmadeusColors.CyberAmber),
                    modifier = Modifier
                        .weight(1.3f)
                        .height(50.dp)
                        .testTag("steins_enter_button")
                ) {
                    Text("ENTER LINK", color = Color.Black, fontWeight = FontWeight.Bold)
                }

                OutlinedButton(
                    onClick = {
                        autoPlaying = 0
                        index = (index + 1) % nodes.size
                    },
                    modifier = Modifier
                        .weight(1f)
                        .height(50.dp)
                        .testTag("steins_next_button")
                ) {
                    Text("NEXT")
                    Icon(Icons.AutoMirrored.Filled.KeyboardArrowRight, contentDescription = "Next worldline")
                }
            }
        }
    }
}
