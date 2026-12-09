package com.example.ui.screens

import androidx.activity.compose.BackHandler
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
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.ArrowBack
import androidx.compose.material.icons.filled.Lightbulb
import androidx.compose.material.icons.filled.PowerSettingsNew
import androidx.compose.material.icons.filled.Refresh
import androidx.compose.material.icons.filled.Settings
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import com.example.services.SmartHomeConnState
import com.example.services.SmartHomeState
import com.example.ui.theme.AmadeusColors

@Composable
fun SmartHomeScreen(
    state: SmartHomeState,
    onToggleRelay: (Int) -> Unit,
    onSendRaw: (String) -> Unit,
    onAllOff: () -> Unit,
    onOpenConfig: () -> Unit,
    onBack: () -> Unit
) {
    BackHandler { onBack() }

    val badgeColor = when (state.connState) {
        SmartHomeConnState.CONNECTED -> AmadeusColors.StatusGood
        SmartHomeConnState.CONNECTING -> AmadeusColors.CyberAmber
        SmartHomeConnState.NO_CREDENTIALS -> AmadeusColors.StatusWarn
        SmartHomeConnState.ERROR -> AmadeusColors.StatusBad
        SmartHomeConnState.IDLE -> AmadeusColors.TextSecondary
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
                .padding(horizontal = 14.dp, vertical = 10.dp)
                .verticalScroll(rememberScrollState()),
            verticalArrangement = Arrangement.spacedBy(12.dp)
        ) {
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                Row(verticalAlignment = Alignment.CenterVertically) {
                    IconButton(
                        onClick = onBack,
                        modifier = Modifier.testTag("smarthome_back_button")
                    ) {
                        Icon(
                            imageVector = Icons.AutoMirrored.Filled.ArrowBack,
                            contentDescription = "Back",
                            tint = AmadeusColors.CyberAmber
                        )
                    }
                    Column {
                        Text(
                            text = "SMART HOME // MQTT HUB",
                            style = MaterialTheme.typography.labelMedium,
                            color = AmadeusColors.CyberAmber
                        )
                        Text(
                            text = state.lastMessage,
                            style = MaterialTheme.typography.labelSmall,
                            color = badgeColor
                        )
                    }
                }

                IconButton(
                    onClick = onOpenConfig,
                    modifier = Modifier.testTag("smarthome_config_button")
                ) {
                    Icon(
                        imageVector = Icons.Filled.Settings,
                        contentDescription = "Open MQTT Config",
                        tint = AmadeusColors.NeuralCyan
                    )
                }
            }

            if (state.connState == SmartHomeConnState.NO_CREDENTIALS) {
                Column(
                    modifier = Modifier
                        .fillMaxWidth()
                        .clip(RoundedCornerShape(12.dp))
                        .background(Color(0xFF1F1607))
                        .border(1.dp, AmadeusColors.StatusWarn, RoundedCornerShape(12.dp))
                        .padding(14.dp),
                    verticalArrangement = Arrangement.spacedBy(8.dp)
                ) {
                    Text(
                        text = "Adafruit IO Key Required",
                        style = MaterialTheme.typography.titleMedium,
                        color = AmadeusColors.StatusWarn
                    )
                    Text(
                        text = "Add MQTT_KEY in AI Studio Secrets or enter your Adafruit IO key in System Config to control live relays on dzes/feeds/MyHome.",
                        style = MaterialTheme.typography.bodyMedium,
                        color = AmadeusColors.TextPrimary
                    )
                    Button(
                        onClick = onOpenConfig,
                        colors = ButtonDefaults.buttonColors(containerColor = AmadeusColors.CyberAmber)
                    ) {
                        Text("Configure MQTT", color = Color.Black)
                    }
                }
            }

            // 4 Relay Switches (w0..w3)
            Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
                (0 until 4 step 2).forEach { baseIdx ->
                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        horizontalArrangement = Arrangement.spacedBy(10.dp)
                    ) {
                        for (idx in baseIdx..baseIdx + 1) {
                            val isOn = state.relays.getOrElse(idx) { false }
                            val accent = if (isOn) AmadeusColors.NeuralCyan else AmadeusColors.BorderMuted
                            Column(
                                modifier = Modifier
                                    .weight(1f)
                                    .clip(RoundedCornerShape(12.dp))
                                    .background(if (isOn) Color(0xFF0A2220) else AmadeusColors.PanelDark)
                                    .border(1.5.dp, accent, RoundedCornerShape(12.dp))
                                    .clickable { onToggleRelay(idx) }
                                    .padding(16.dp)
                                    .testTag("smarthome_relay_$idx"),
                                horizontalAlignment = Alignment.CenterHorizontally,
                                verticalArrangement = Arrangement.spacedBy(8.dp)
                            ) {
                                Icon(
                                    imageVector = Icons.Filled.Lightbulb,
                                    contentDescription = "Relay ${idx + 1}",
                                    tint = if (isOn) AmadeusColors.NeuralCyan else AmadeusColors.TextSecondary,
                                    modifier = Modifier.size(30.dp)
                                )
                                Text(
                                    text = "RELAY ${idx + 1} (w$idx)",
                                    style = MaterialTheme.typography.labelMedium,
                                    color = AmadeusColors.TextPrimary
                                )
                                Text(
                                    text = if (isOn) "ON" else "OFF",
                                    style = MaterialTheme.typography.titleMedium,
                                    fontWeight = FontWeight.Bold,
                                    color = if (isOn) AmadeusColors.NeuralCyan else AmadeusColors.TextSecondary
                                )
                            }
                        }
                    }
                }
            }

            // FX MODE, ALL LED, SYNC, ALL OFF
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.spacedBy(8.dp)
            ) {
                Button(
                    onClick = { onSendRaw("K") },
                    colors = ButtonDefaults.buttonColors(
                        containerColor = if (state.fxOn) AmadeusColors.ElectricMagenta else Color(0xFF162030)
                    ),
                    modifier = Modifier
                        .weight(1f)
                        .height(50.dp)
                        .testTag("smarthome_fx_button")
                ) {
                    Text(if (state.fxOn) "FX: ON" else "FX MODE", color = Color.White)
                }

                Button(
                    onClick = { onSendRaw("Led") },
                    colors = ButtonDefaults.buttonColors(containerColor = Color(0xFF162030)),
                    modifier = Modifier
                        .weight(1f)
                        .height(50.dp)
                        .testTag("smarthome_led_button")
                ) {
                    Text("ALL LED", color = AmadeusColors.NixieGlow)
                }
            }

            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.spacedBy(8.dp)
            ) {
                OutlinedButton(
                    onClick = { onSendRaw("Ard") },
                    modifier = Modifier
                        .weight(1f)
                        .height(50.dp)
                        .testTag("smarthome_sync_button")
                ) {
                    Icon(Icons.Filled.Refresh, contentDescription = null)
                    Text(" SYNC")
                }

                Button(
                    onClick = onAllOff,
                    colors = ButtonDefaults.buttonColors(containerColor = Color(0xFF7F1D1D)),
                    modifier = Modifier
                        .weight(1f)
                        .height(50.dp)
                        .testTag("smarthome_all_off_button")
                ) {
                    Icon(Icons.Filled.PowerSettingsNew, contentDescription = null, tint = Color.White)
                    Text(" ALL OFF", color = Color.White)
                }
            }
        }
    }
}
