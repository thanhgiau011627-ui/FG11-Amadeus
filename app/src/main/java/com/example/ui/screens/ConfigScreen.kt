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
import androidx.compose.foundation.layout.imePadding
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.ArrowBack
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.FilterChip
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Slider
import androidx.compose.material3.Switch
import androidx.compose.material3.Tab
import androidx.compose.material3.TabRow
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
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
import androidx.compose.ui.unit.dp
import com.example.SystemTelemetry
import com.example.data.AiUserConfig
import com.example.data.SmartHomeConfig
import com.example.data.TvConfig
import com.example.services.TvAction
import com.example.services.TvStatus
import com.example.ui.theme.AmadeusColors
import kotlin.math.roundToInt

@Composable
fun ConfigScreen(
    telemetry: SystemTelemetry,
    brightness: Int,
    invertDisplay: Boolean,
    aiConfig: AiUserConfig,
    smartHomeConfig: SmartHomeConfig,
    tvConfig: TvConfig,
    tvStatus: TvStatus,
    onSaveDisplay: (Int, Boolean) -> Unit,
    onSaveSmartHome: (SmartHomeConfig) -> Unit,
    onSaveTvEndpoint: (String, String) -> Unit,
    onTriggerTvAction: (TvAction) -> Unit,
    onSaveAiConfig: (AiUserConfig) -> Unit,
    onResetAiDefaults: () -> Unit,
    onExportJson: () -> String,
    onImportJson: (String) -> Result<Unit>,
    onBack: () -> Unit
) {
    BackHandler { onBack() }

    var tabIdx by remember { mutableIntStateOf(0) }
    var showJsonModal by remember { mutableStateOf(false) }
    var jsonDraft by remember { mutableStateOf("") }
    var notice by remember { mutableStateOf("") }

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
            Row(verticalAlignment = Alignment.CenterVertically) {
                IconButton(
                    onClick = onBack,
                    modifier = Modifier.testTag("config_back_button")
                ) {
                    Icon(
                        imageVector = Icons.AutoMirrored.Filled.ArrowBack,
                        contentDescription = "Back",
                        tint = AmadeusColors.CyberAmber
                    )
                }
                Text(
                    text = "SYSTEM // CONFIG",
                    style = MaterialTheme.typography.labelMedium,
                    color = AmadeusColors.CyberAmber
                )
            }

            TabRow(
                selectedTabIndex = tabIdx,
                containerColor = AmadeusColors.PanelDark,
                contentColor = AmadeusColors.CyberAmber
            ) {
                Tab(
                    selected = tabIdx == 0,
                    onClick = { tabIdx = 0 },
                    text = { Text("SYS_WIFI & IOT") },
                    modifier = Modifier.testTag("config_tab_sys")
                )
                Tab(
                    selected = tabIdx == 1,
                    onClick = { tabIdx = 1 },
                    text = { Text("AMADEUS_CFG") },
                    modifier = Modifier.testTag("config_tab_ai")
                )
            }

            if (notice.isNotEmpty()) {
                Text(notice, style = MaterialTheme.typography.labelSmall, color = AmadeusColors.NeuralCyan)
            }

            Column(
                modifier = Modifier
                    .weight(1f)
                    .verticalScroll(rememberScrollState()),
                verticalArrangement = Arrangement.spacedBy(12.dp)
            ) {
                if (tabIdx == 0) {
                    var briDraft by remember(brightness) { mutableIntStateOf(brightness) }
                    var invDraft by remember(invertDisplay) { mutableStateOf(invertDisplay) }

                    var mqttHost by remember(smartHomeConfig.host) { mutableStateOf(smartHomeConfig.host) }
                    var mqttPort by remember(smartHomeConfig.port) { mutableStateOf(smartHomeConfig.port.toString()) }
                    var mqttUser by remember(smartHomeConfig.user) { mutableStateOf(smartHomeConfig.user) }

                    var tvIp by remember(tvConfig.ip) { mutableStateOf(tvConfig.ip) }
                    var tvMac by remember(tvConfig.mac) { mutableStateOf(tvConfig.mac) }

                    // Network Status
                    Column(
                        modifier = Modifier
                            .fillMaxWidth()
                            .clip(RoundedCornerShape(10.dp))
                            .background(AmadeusColors.PanelDark)
                            .border(1.dp, AmadeusColors.BorderMuted, RoundedCornerShape(10.dp))
                            .padding(12.dp),
                        verticalArrangement = Arrangement.spacedBy(6.dp)
                    ) {
                        Text("NETWORK & DISPLAY", style = MaterialTheme.typography.labelMedium, color = AmadeusColors.NeuralCyan)
                        Text(
                            text = "Wi-Fi: ${if (telemetry.wifiConnected) "CONNECTED (${telemetry.wifiRssi} dBm)" else "OFFLINE"}",
                            style = MaterialTheme.typography.bodyMedium
                        )
                        Text("Panel Brightness: $briDraft%")
                        Slider(
                            value = briDraft.toFloat(),
                            onValueChange = {
                                briDraft = it.roundToInt()
                                onSaveDisplay(briDraft, invDraft)
                            },
                            valueRange = 20f..100f
                        )
                        Row(
                            modifier = Modifier.fillMaxWidth(),
                            horizontalArrangement = Arrangement.SpaceBetween,
                            verticalAlignment = Alignment.CenterVertically
                        ) {
                            Text("Invert Terminal Colors")
                            Switch(
                                checked = invDraft,
                                onCheckedChange = {
                                    invDraft = it
                                    onSaveDisplay(briDraft, invDraft)
                                }
                            )
                        }
                    }

                    // Smart Home MQTT
                    Column(
                        modifier = Modifier
                            .fillMaxWidth()
                            .clip(RoundedCornerShape(10.dp))
                            .background(AmadeusColors.PanelDark)
                            .border(1.dp, AmadeusColors.BorderMuted, RoundedCornerShape(10.dp))
                            .padding(12.dp),
                        verticalArrangement = Arrangement.spacedBy(8.dp)
                    ) {
                        Text("SMARTHOME MQTT (ADAFRUIT IO)", style = MaterialTheme.typography.labelMedium, color = AmadeusColors.NeuralCyan)
                        OutlinedTextField(value = mqttHost, onValueChange = { mqttHost = it }, label = { Text("Broker Host") }, singleLine = true, modifier = Modifier.fillMaxWidth())
                        OutlinedTextField(value = mqttPort, onValueChange = { mqttPort = it.filter { c -> c.isDigit() } }, label = { Text("Port") }, singleLine = true, modifier = Modifier.fillMaxWidth())
                        OutlinedTextField(value = mqttUser, onValueChange = { mqttUser = it }, label = { Text("Username") }, singleLine = true, modifier = Modifier.fillMaxWidth())
                        Text(
                            text = if (smartHomeConfig.key.isNotBlank()) {
                                "MQTT_KEY loaded via BuildConfig."
                            } else {
                                "MQTT_KEY unset — configure via Secrets panel in AI Studio."
                            },
                            style = MaterialTheme.typography.labelSmall,
                            color = AmadeusColors.TextSecondary
                        )
                        Button(
                            onClick = {
                                onSaveSmartHome(
                                    smartHomeConfig.copy(
                                        host = mqttHost,
                                        port = mqttPort.toIntOrNull() ?: 1883,
                                        user = mqttUser
                                    )
                                )
                                notice = "SmartHome MQTT configuration saved."
                            },
                            colors = ButtonDefaults.buttonColors(containerColor = AmadeusColors.CyberAmber)
                        ) {
                            Text("Save MQTT", color = Color.Black)
                        }
                    }

                    // TV Wake-on-LAN & DIAL
                    Column(
                        modifier = Modifier
                            .fillMaxWidth()
                            .clip(RoundedCornerShape(10.dp))
                            .background(AmadeusColors.PanelDark)
                            .border(1.dp, AmadeusColors.BorderMuted, RoundedCornerShape(10.dp))
                            .padding(12.dp),
                        verticalArrangement = Arrangement.spacedBy(8.dp)
                    ) {
                        Text("LAN TV DIAL / WAKE-ON-LAN", style = MaterialTheme.typography.labelMedium, color = AmadeusColors.NeuralCyan)
                        OutlinedTextField(value = tvIp, onValueChange = { tvIp = it }, label = { Text("TV IP (e.g. 192.168.1.10)") }, singleLine = true, modifier = Modifier.fillMaxWidth())
                        OutlinedTextField(value = tvMac, onValueChange = { tvMac = it }, label = { Text("TV MAC (e.g. D4:AB:CD:EF:2C:F5)") }, singleLine = true, modifier = Modifier.fillMaxWidth())
                        val tvStatusStr = when (tvStatus) {
                            TvStatus.Idle -> "Idle"
                            is TvStatus.Running -> tvStatus.detail
                            is TvStatus.Success -> tvStatus.detail
                            is TvStatus.Failed -> "Failed: ${tvStatus.reason}"
                        }
                        Text("TV Status: $tvStatusStr", style = MaterialTheme.typography.labelSmall, color = AmadeusColors.TextSecondary)
                        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                            Button(onClick = {
                                onSaveTvEndpoint(tvIp, tvMac)
                                notice = "TV endpoint saved."
                            }) { Text("Save TV") }
                            OutlinedButton(onClick = { onTriggerTvAction(TvAction.OPEN_YOUTUBE) }) { Text("Test YouTube") }
                        }
                    }
                } else {
                    // AMADEUS_CFG Tab
                    var personaDraft by remember(aiConfig.personaId) { mutableStateOf(aiConfig.personaId) }
                    var modelDraft by remember(aiConfig.modelName) { mutableStateOf(aiConfig.modelName) }
                    var promptDraft by remember(aiConfig.customPromptOverride) { mutableStateOf(aiConfig.customPromptOverride) }
                    var rateDraft by remember(aiConfig.speechRate) { mutableFloatStateOf(aiConfig.speechRate) }
                    var pitchDraft by remember(aiConfig.speechPitch) { mutableFloatStateOf(aiConfig.speechPitch) }
                    var keepAliveDraft by remember(aiConfig.keepAliveMs) { mutableIntStateOf(aiConfig.keepAliveMs) }

                    val supportedModels = listOf(
                        "gemini-4-hydrogen",
                        "gemini-3.5-flash-lite",
                        "gemini-3.8-flash",
                        "gemini-4-argon"
                    )

                    Column(
                        modifier = Modifier
                            .fillMaxWidth()
                            .clip(RoundedCornerShape(10.dp))
                            .background(AmadeusColors.PanelDark)
                            .border(1.dp, AmadeusColors.BorderMuted, RoundedCornerShape(10.dp))
                            .padding(12.dp),
                        verticalArrangement = Arrangement.spacedBy(10.dp)
                    ) {
                        Text("PERSONA & GEMINI MODEL", style = MaterialTheme.typography.labelMedium, color = AmadeusColors.NeuralCyan)
                        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                            FilterChip(selected = personaDraft == "kurisu", onClick = { personaDraft = "kurisu" }, label = { Text("Kurisu") })
                            FilterChip(selected = personaDraft == "frieren", onClick = { personaDraft = "frieren" }, label = { Text("Frieren") })
                        }

                        Text("Model:", style = MaterialTheme.typography.labelSmall)
                        supportedModels.chunked(2).forEach { pair ->
                            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                                pair.forEach { m ->
                                    FilterChip(
                                        selected = modelDraft == m,
                                        onClick = { modelDraft = m },
                                        label = { Text(m) }
                                    )
                                }
                            }
                        }

                        OutlinedTextField(
                            value = promptDraft,
                            onValueChange = { promptDraft = it },
                            label = { Text("Custom System Prompt Override (blank = default)") },
                            maxLines = 4,
                            modifier = Modifier.fillMaxWidth()
                        )

                        Text("Speech Rate: ${(rateDraft * 100).roundToInt() / 100f}")
                        Slider(value = rateDraft, onValueChange = { rateDraft = it }, valueRange = 0.7f..1.5f)

                        Text("Speech Pitch: ${(pitchDraft * 100).roundToInt() / 100f}")
                        Slider(value = pitchDraft, onValueChange = { pitchDraft = it }, valueRange = 0.7f..1.5f)

                        Text("Keep-Alive Timeout: ${keepAliveDraft / 1000}s")
                        Slider(
                            value = keepAliveDraft.toFloat(),
                            onValueChange = { keepAliveDraft = it.roundToInt() },
                            valueRange = 15000f..110000f
                        )

                        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                            Button(
                                onClick = {
                                    onSaveAiConfig(
                                        aiConfig.copy(
                                            personaId = personaDraft,
                                            modelName = modelDraft,
                                            customPromptOverride = promptDraft,
                                            speechRate = rateDraft,
                                            speechPitch = pitchDraft,
                                            keepAliveMs = keepAliveDraft
                                        )
                                    )
                                    notice = "Amadeus AI configuration saved."
                                },
                                colors = ButtonDefaults.buttonColors(containerColor = AmadeusColors.CyberAmber)
                            ) {
                                Text("Save AI Config", color = Color.Black)
                            }
                            OutlinedButton(onClick = {
                                onResetAiDefaults()
                                notice = "AI configuration reset to defaults."
                            }) {
                                Text("Reset Defaults")
                            }
                        }

                        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                            OutlinedButton(onClick = {
                                jsonDraft = onExportJson()
                                showJsonModal = true
                            }) {
                                Text("Export / Import JSON")
                            }
                        }
                    }
                }
            }
        }
    }

    if (showJsonModal) {
        AlertDialog(
            onDismissRequest = { showJsonModal = false },
            title = { Text("Amadeus OS JSON Config") },
            text = {
                OutlinedTextField(
                    value = jsonDraft,
                    onValueChange = { jsonDraft = it },
                    modifier = Modifier
                        .fillMaxWidth()
                        .height(240.dp)
                )
            },
            confirmButton = {
                TextButton(onClick = {
                    val res = onImportJson(jsonDraft)
                    notice = if (res.isSuccess) "JSON imported!" else "Invalid JSON: ${res.exceptionOrNull()?.message}"
                    showJsonModal = false
                }) { Text("Import JSON") }
            },
            dismissButton = {
                TextButton(onClick = { showJsonModal = false }) { Text("Close") }
            }
        )
    }
}
