package com.example.ui.screens

import androidx.activity.compose.BackHandler
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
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
import androidx.compose.material.icons.automirrored.filled.ArrowBack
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
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.example.data.SteinsGateVolumeData
import com.example.ui.theme.AmadeusColors
import com.example.ui.theme.OrbitronFont
import kotlin.math.roundToInt

@Composable
fun VolumeScreen(
    questionIdx: Int,
    initialVolumePct: Int,
    onApplyVolume: (Int) -> Unit,
    onNextQuestion: () -> Unit,
    onBack: () -> Unit
) {
    BackHandler { onBack() }

    val question = SteinsGateVolumeData.questions.getOrElse(questionIdx) {
        SteinsGateVolumeData.questions.first()
    }
    var selectedChoice by remember(questionIdx) { mutableIntStateOf(-1) }
    var wrongCount by remember(questionIdx) { mutableIntStateOf(0) }
    var feedback by remember(questionIdx) { mutableStateOf("") }
    var answeredCorrect by remember(questionIdx) { mutableStateOf(false) }

    var sSlider by remember { mutableFloatStateOf((initialVolumePct / 100f).coerceIn(0f, 1f)) }
    val selectedOption = question.options.getOrNull(selectedChoice)
    val computedVol = remember(selectedChoice, sSlider, wrongCount, questionIdx) {
        if (selectedOption == null) {
            initialVolumePct
        } else if (wrongCount > 0 && !selectedOption.isCorrect) {
            SteinsGateVolumeData.normalizeToVolume(
                SteinsGateVolumeData.integrateSimpson(question.questionFormula, selectedOption.v0)
            )
        } else {
            SteinsGateVolumeData.normalizeToVolume(
                SteinsGateVolumeData.evalFormulaById(question.questionFormula, selectedOption.v0, sSlider)
            )
        }
    }
    var appliedMsg by remember { mutableStateOf("Device volume: $initialVolumePct%") }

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
                .padding(horizontal = 14.dp, vertical = 10.dp)
                .verticalScroll(rememberScrollState()),
            verticalArrangement = Arrangement.spacedBy(12.dp)
        ) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                IconButton(
                    onClick = onBack,
                    modifier = Modifier.testTag("volume_back_button")
                ) {
                    Icon(
                        imageVector = Icons.AutoMirrored.Filled.ArrowBack,
                        contentDescription = "Back",
                        tint = AmadeusColors.CyberAmber
                    )
                }
                Column {
                    Text(
                        text = "QUANTUM VOLUME CALIBRATION",
                        style = MaterialTheme.typography.labelMedium,
                        color = AmadeusColors.CyberAmber
                    )
                    Text(
                        text = "Challenge ${question.id}/10  •  ${question.questionFormula.label}",
                        style = MaterialTheme.typography.labelSmall,
                        color = AmadeusColors.NeuralCyan
                    )
                }
            }

            Column(
                modifier = Modifier
                    .fillMaxWidth()
                    .clip(RoundedCornerShape(12.dp))
                    .background(AmadeusColors.PanelDark)
                    .border(1.dp, AmadeusColors.BorderMuted, RoundedCornerShape(12.dp))
                    .padding(14.dp),
                verticalArrangement = Arrangement.spacedBy(8.dp)
            ) {
                Text(
                    text = question.question,
                    style = MaterialTheme.typography.titleMedium,
                    color = AmadeusColors.TextPrimary
                )
                question.options.forEachIndexed { idx, opt ->
                    val isSelected = selectedChoice == idx
                    val borderColor = when {
                        !isSelected -> AmadeusColors.BorderMuted
                        opt.isCorrect -> AmadeusColors.StatusGood
                        else -> AmadeusColors.StatusBad
                    }
                    Row(
                        modifier = Modifier
                            .fillMaxWidth()
                            .clip(RoundedCornerShape(8.dp))
                            .background(Color(0xFF0A0F18))
                            .border(1.5.dp, borderColor, RoundedCornerShape(8.dp))
                            .clickable {
                                selectedChoice = idx
                                if (opt.isCorrect) {
                                    answeredCorrect = true
                                    feedback = "Reading Steiner verified! Adjust parameter s to calibrate output."
                                } else {
                                    wrongCount++
                                    feedback = "Worldline mismatch (v0=${opt.v0.toInt()}). Try again or calibrate with Simpson integral."
                                }
                            }
                            .padding(horizontal = 12.dp, vertical = 12.dp)
                            .testTag("volume_choice_$idx"),
                        verticalAlignment = Alignment.CenterVertically
                    ) {
                        Text(
                            text = opt.text,
                            style = MaterialTheme.typography.bodyMedium,
                            color = AmadeusColors.TextPrimary
                        )
                    }
                }
                if (feedback.isNotEmpty()) {
                    Text(
                        text = feedback,
                        style = MaterialTheme.typography.labelMedium,
                        color = if (answeredCorrect) AmadeusColors.StatusGood else AmadeusColors.StatusBad
                    )
                }
            }

            Column(
                modifier = Modifier
                    .fillMaxWidth()
                    .clip(RoundedCornerShape(12.dp))
                    .background(AmadeusColors.PanelDark)
                    .border(1.dp, AmadeusColors.CyberAmber.copy(alpha = 0.5f), RoundedCornerShape(12.dp))
                    .padding(14.dp),
                verticalArrangement = Arrangement.spacedBy(8.dp)
            ) {
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.SpaceBetween,
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    Text(
                        text = question.questionFormula.label,
                        style = MaterialTheme.typography.labelSmall,
                        color = AmadeusColors.NeuralCyan
                    )
                    Text(
                        text = "$computedVol%",
                        fontFamily = OrbitronFont,
                        fontWeight = FontWeight.Bold,
                        fontSize = 24.sp,
                        color = AmadeusColors.NixieGlow
                    )
                }

                Slider(
                    value = sSlider,
                    onValueChange = { sSlider = it },
                    valueRange = 0f..1f,
                    enabled = answeredCorrect,
                    colors = SliderDefaults.colors(
                        thumbColor = AmadeusColors.CyberAmber,
                        activeTrackColor = AmadeusColors.NeuralCyan
                    ),
                    modifier = Modifier.testTag("volume_integral_slider")
                )

                Text(
                    text = if (answeredCorrect) {
                        "s = ${(sSlider * 100).roundToInt() / 100f} -> Mapped Output: $computedVol% ($appliedMsg)"
                    } else {
                        "Select the correct Steins;Gate answer above to unlock slider calibration"
                    },
                    style = MaterialTheme.typography.labelSmall,
                    color = AmadeusColors.TextSecondary
                )

                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.spacedBy(10.dp)
                ) {
                    OutlinedButton(
                        onClick = onNextQuestion,
                        modifier = Modifier
                            .weight(1f)
                            .height(48.dp)
                            .testTag("volume_next_q_button")
                    ) {
                        Text("NEXT QUESTION")
                    }
                    Button(
                        onClick = {
                            onApplyVolume(computedVol)
                            appliedMsg = "Applied $computedVol% to STREAM_MUSIC"
                        },
                        enabled = answeredCorrect,
                        colors = ButtonDefaults.buttonColors(containerColor = AmadeusColors.CyberAmber),
                        modifier = Modifier
                            .weight(1f)
                            .height(48.dp)
                            .testTag("volume_accept_button")
                    ) {
                        Text("ACCEPT", color = Color.Black, fontWeight = FontWeight.Bold)
                    }
                }
            }
        }
    }
}
