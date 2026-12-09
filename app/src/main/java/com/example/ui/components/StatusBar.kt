package com.example.ui.components

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.statusBarsPadding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.BatteryFull
import androidx.compose.material.icons.filled.Wifi
import androidx.compose.material.icons.filled.WifiOff
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import com.example.SystemTelemetry
import com.example.ui.theme.AmadeusColors

@Composable
fun AmadeusStatusBar(
    telemetry: SystemTelemetry,
    screenTag: String,
    aiReady: Boolean,
    tokens: Int,
    modifier: Modifier = Modifier
) {
    Row(
        modifier = modifier
            .fillMaxWidth()
            .background(Color(0xD8050810))
            .statusBarsPadding()
            .height(34.dp)
            .padding(horizontal = 12.dp),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.SpaceBetween
    ) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Box(
                modifier = Modifier
                    .size(8.dp)
                    .clip(CircleShape)
                    .background(if (aiReady) AmadeusColors.NeuralCyan else AmadeusColors.CyberAmber)
            )
            Spacer(Modifier.width(6.dp))
            Text(
                text = "${telemetry.clockHhMm}:${telemetry.secondsStr}",
                style = MaterialTheme.typography.labelMedium,
                fontWeight = FontWeight.Bold,
                color = AmadeusColors.NixieGlow,
                modifier = Modifier.testTag("status_clock")
            )
            Spacer(Modifier.width(8.dp))
            Text(
                text = "// $screenTag",
                style = MaterialTheme.typography.labelSmall,
                color = AmadeusColors.TextSecondary,
                maxLines = 1,
                overflow = TextOverflow.Ellipsis
            )
        }

        Row(
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.spacedBy(8.dp)
        ) {
            Box(
                modifier = Modifier
                    .clip(RoundedCornerShape(4.dp))
                    .background(Color(0xFF1A1206))
                    .border(1.dp, AmadeusColors.CyberAmber.copy(alpha = 0.4f), RoundedCornerShape(4.dp))
                    .padding(horizontal = 6.dp, vertical = 1.dp)
            ) {
                Text(
                    text = "$tokens TOK",
                    style = MaterialTheme.typography.labelSmall,
                    color = AmadeusColors.NixieGlow
                )
            }

            Icon(
                imageVector = if (telemetry.wifiConnected) Icons.Filled.Wifi else Icons.Filled.WifiOff,
                contentDescription = if (telemetry.wifiConnected) "Network connected" else "Network offline",
                tint = if (telemetry.wifiConnected) AmadeusColors.NeuralCyan else AmadeusColors.StatusBad,
                modifier = Modifier.size(15.dp)
            )

            Row(verticalAlignment = Alignment.CenterVertically) {
                Icon(
                    imageVector = Icons.Filled.BatteryFull,
                    contentDescription = "Battery percentage",
                    tint = if (telemetry.batteryPct > 20) AmadeusColors.StatusGood else AmadeusColors.StatusBad,
                    modifier = Modifier.size(15.dp)
                )
                Text(
                    text = "${telemetry.batteryPct}%",
                    style = MaterialTheme.typography.labelSmall,
                    color = AmadeusColors.TextPrimary
                )
            }
        }
    }
}
