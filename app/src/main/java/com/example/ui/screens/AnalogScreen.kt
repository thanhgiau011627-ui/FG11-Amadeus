package com.example.ui.screens

import androidx.activity.compose.BackHandler
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.ArrowBack
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableLongStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.unit.dp
import com.example.R
import com.example.SystemTelemetry
import com.example.ui.theme.AmadeusColors
import kotlinx.coroutines.delay
import kotlinx.coroutines.isActive
import java.time.LocalTime
import kotlin.math.PI
import kotlin.math.cos
import kotlin.math.sin
import kotlin.random.Random

private data class RadarBlip(val angleRad: Float, val radiusFrac: Float, val speed: Float)

@Composable
fun AnalogScreen(
    telemetry: SystemTelemetry,
    spectrum: FloatArray,
    musicPlaying: Boolean,
    trackTitle: String?,
    onBack: () -> Unit
) {
    BackHandler { onBack() }

    var sweepDeg by remember { mutableFloatStateOf(0f) }
    var nowEpochMs by remember { mutableLongStateOf(System.currentTimeMillis()) }
    var constellationSeed by remember { mutableFloatStateOf(0f) }

    val blips = remember {
        List(7) {
            RadarBlip(
                angleRad = (Random.nextFloat() * 2f * PI).toFloat(),
                radiusFrac = 0.28f + Random.nextFloat() * 0.62f,
                speed = 0.015f + Random.nextFloat() * 0.025f
            )
        }
    }

    LaunchedEffect(Unit) {
        while (isActive) {
            sweepDeg = (sweepDeg + 4.5f) % 360f
            constellationSeed = (constellationSeed + 0.025f) % (2f * PI.toFloat())
            nowEpochMs = System.currentTimeMillis()
            delay(40L)
        }
    }

    val rssiNorm = ((telemetry.wifiRssi + 95) / 55f).coerceIn(0f, 1f)
    val beaconColor = when {
        !telemetry.wifiConnected -> AmadeusColors.StatusBad
        rssiNorm > 0.6f -> AmadeusColors.NeuralCyan
        rssiNorm > 0.3f -> AmadeusColors.CyberAmber
        else -> AmadeusColors.StatusBad
    }

    Box(
        modifier = Modifier
            .fillMaxSize()
            .background(AmadeusColors.BgVoid)
            .navigationBarsPadding()
    ) {
        Image(
            painter = painterResource(R.drawable.wall_cosmic_space),
            contentDescription = "Cosmic Chrono Backdrop",
            contentScale = ContentScale.Crop,
            modifier = Modifier.fillMaxSize(),
            alpha = 0.42f
        )

        Column(
            modifier = Modifier
                .widthIn(max = 600.dp)
                .fillMaxSize()
                .align(Alignment.Center)
                .padding(horizontal = 14.dp, vertical = 10.dp),
            verticalArrangement = Arrangement.SpaceBetween,
            horizontalAlignment = Alignment.CenterHorizontally
        ) {
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                Row(verticalAlignment = Alignment.CenterVertically) {
                    IconButton(
                        onClick = onBack,
                        modifier = Modifier.testTag("analog_back_button")
                    ) {
                        Icon(
                            imageVector = Icons.AutoMirrored.Filled.ArrowBack,
                            contentDescription = "Return to Home",
                            tint = AmadeusColors.CyberAmber
                        )
                    }
                    Text(
                        text = "CHRONO RADAR // STANDBY",
                        style = MaterialTheme.typography.labelMedium,
                        color = AmadeusColors.CyberAmber
                    )
                }

                Box(
                    modifier = Modifier
                        .clip(CircleShape)
                        .background(beaconColor.copy(alpha = 0.18f))
                        .border(1.dp, beaconColor, CircleShape)
                        .clickable { onBack() }
                        .padding(horizontal = 12.dp, vertical = 6.dp)
                        .testTag("analog_n_beacon")
                ) {
                    Text(
                        text = "N ${telemetry.wifiRssi}dBm",
                        style = MaterialTheme.typography.labelSmall,
                        color = beaconColor
                    )
                }
            }

            // Analog Clock + Radar & Visualizer Dial
            Box(
                modifier = Modifier
                    .weight(1f)
                    .fillMaxWidth()
                    .padding(vertical = 8.dp),
                contentAlignment = Alignment.Center
            ) {
                Canvas(
                    modifier = Modifier
                        .size(300.dp)
                        .aspectRatio(1f)
                        .clickable { constellationSeed += 0.7f }
                        .testTag("analog_radar_canvas")
                ) {
                    val cx = size.width / 2f
                    val cy = size.height / 2f
                    val outerR = size.minDimension * 0.46f
                    val dialR = outerR * 0.76f

                    // Radial 16-band Audio Visualizer Ring
                    for (b in 0 until 16) {
                        val aRad = (b / 16f) * 2f * PI.toFloat() - PI.toFloat() / 2f
                        val amp = spectrum.getOrElse(b) { 0f }.coerceIn(0f, 1f)
                        val barLen = (outerR - dialR) * (0.22f + amp * 0.78f)
                        val p0 = Offset(cx + cos(aRad) * (dialR + 4f), cy + sin(aRad) * (dialR + 4f))
                        val p1 = Offset(cx + cos(aRad) * (dialR + 4f + barLen), cy + sin(aRad) * (dialR + 4f + barLen))
                        drawLine(
                            color = if (musicPlaying) AmadeusColors.NeuralCyan else AmadeusColors.CyberAmber.copy(alpha = 0.45f),
                            start = p0,
                            end = p1,
                            strokeWidth = 6f,
                            cap = StrokeCap.Round
                        )
                    }

                    // Radar Rings
                    drawCircle(color = Color(0x99060A12), radius = dialR, center = Offset(cx, cy))
                    drawCircle(color = AmadeusColors.CyberAmber.copy(alpha = 0.6f), radius = dialR, center = Offset(cx, cy), style = Stroke(2f))
                    drawCircle(color = AmadeusColors.BorderMuted, radius = dialR * 0.66f, center = Offset(cx, cy), style = Stroke(1f))
                    drawCircle(color = AmadeusColors.BorderMuted, radius = dialR * 0.33f, center = Offset(cx, cy), style = Stroke(1f))

                    // Sweep Ray
                    val sweepRad = Math.toRadians(sweepDeg.toDouble()).toFloat()
                    drawLine(
                        color = AmadeusColors.NeuralCyan.copy(alpha = 0.65f),
                        start = Offset(cx, cy),
                        end = Offset(cx + cos(sweepRad) * dialR, cy + sin(sweepRad) * dialR),
                        strokeWidth = 2.5f
                    )

                    // Constellation Blips
                    val blipPoints = blips.mapIndexed { idx, b ->
                        val ang = b.angleRad + constellationSeed * b.speed * 15f + idx * 0.2f
                        Offset(cx + cos(ang) * dialR * b.radiusFrac, cy + sin(ang) * dialR * b.radiusFrac)
                    }
                    for (i in 0 until blipPoints.size - 1) {
                        drawLine(
                            color = AmadeusColors.NeuralCyan.copy(alpha = 0.24f),
                            start = blipPoints[i],
                            end = blipPoints[i + 1],
                            strokeWidth = 1f
                        )
                    }
                    blipPoints.forEach { pt ->
                        drawCircle(color = AmadeusColors.NeuralCyan, radius = 4f, center = pt)
                    }

                    // Analog Clock Hands
                    val nowTime = LocalTime.now()
                    val sec = nowTime.second + (nowEpochMs % 1000L) / 1000f
                    val min = nowTime.minute + sec / 60f
                    val hr = (nowTime.hour % 12) + min / 60f

                    val hrRad = Math.toRadians((hr * 30f - 90f).toDouble()).toFloat()
                    val minRad = Math.toRadians((min * 6f - 90f).toDouble()).toFloat()
                    val secRad = Math.toRadians((sec * 6f - 90f).toDouble()).toFloat()

                    for (tick in 0 until 12) {
                        val tr = Math.toRadians((tick * 30f - 90f).toDouble()).toFloat()
                        drawLine(
                            color = AmadeusColors.NixieGlow,
                            start = Offset(cx + cos(tr) * (dialR - 10f), cy + sin(tr) * (dialR - 10f)),
                            end = Offset(cx + cos(tr) * (dialR - 2f), cy + sin(tr) * (dialR - 2f)),
                            strokeWidth = if (tick % 3 == 0) 3.5f else 1.8f
                        )
                    }

                    drawLine(
                        color = AmadeusColors.TextPrimary,
                        start = Offset(cx, cy),
                        end = Offset(cx + cos(hrRad) * dialR * 0.50f, cy + sin(hrRad) * dialR * 0.50f),
                        strokeWidth = 5f,
                        cap = StrokeCap.Round
                    )
                    drawLine(
                        color = AmadeusColors.NixieGlow,
                        start = Offset(cx, cy),
                        end = Offset(cx + cos(minRad) * dialR * 0.74f, cy + sin(minRad) * dialR * 0.74f),
                        strokeWidth = 3.2f,
                        cap = StrokeCap.Round
                    )
                    drawLine(
                        color = AmadeusColors.ElectricMagenta,
                        start = Offset(cx, cy),
                        end = Offset(cx + cos(secRad) * dialR * 0.84f, cy + sin(secRad) * dialR * 0.84f),
                        strokeWidth = 1.6f,
                        cap = StrokeCap.Round
                    )
                    drawCircle(color = AmadeusColors.CyberAmber, radius = 5.5f, center = Offset(cx, cy))
                }
            }

            // Sunrise / Sunset + Audio Status Footer
            Column(
                modifier = Modifier
                    .fillMaxWidth()
                    .clip(RoundedCornerShape(10.dp))
                    .background(Color(0xC8070B14))
                    .border(1.dp, AmadeusColors.BorderMuted, RoundedCornerShape(10.dp))
                    .padding(12.dp),
                verticalArrangement = Arrangement.spacedBy(4.dp)
            ) {
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.SpaceBetween
                ) {
                    Text(
                        text = "SUNRISE ${telemetry.solarTimes.sunriseFormatted}",
                        style = MaterialTheme.typography.labelMedium,
                        color = AmadeusColors.NixieGlow
                    )
                    Text(
                        text = telemetry.dateStr,
                        style = MaterialTheme.typography.labelMedium,
                        color = AmadeusColors.TextPrimary
                    )
                    Text(
                        text = "SUNSET ${telemetry.solarTimes.sunsetFormatted}",
                        style = MaterialTheme.typography.labelMedium,
                        color = AmadeusColors.ElectricMagenta
                    )
                }
                if (musicPlaying && !trackTitle.isNullOrBlank()) {
                    Text(
                        text = "NOW PLAYING: $trackTitle",
                        style = MaterialTheme.typography.labelSmall,
                        color = AmadeusColors.NeuralCyan
                    )
                }
            }
        }
    }
}
