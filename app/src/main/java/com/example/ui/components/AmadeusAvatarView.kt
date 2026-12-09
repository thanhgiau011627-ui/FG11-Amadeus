package com.example.ui.components

import android.content.Context
import android.graphics.BitmapFactory
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.FilterQuality
import androidx.compose.ui.graphics.ImageBitmap
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.IntOffset
import androidx.compose.ui.unit.IntSize
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.example.ai.AmadeusMood
import com.example.ai.PersonaDef
import com.example.ui.theme.AmadeusColors
import com.example.ui.theme.JetBrainsMonoFont
import kotlinx.coroutines.delay
import kotlinx.coroutines.isActive
import kotlin.math.PI
import kotlin.math.roundToInt
import kotlin.math.sin

object AmadeusSpriteCache {
    private val cache = HashMap<String, ImageBitmap>()

    fun load(context: Context, path: String): ImageBitmap? {
        cache[path]?.let { return it }
        return runCatching {
            context.assets.open(path).use { stream ->
                BitmapFactory.decodeStream(stream)?.asImageBitmap()?.also {
                    cache[path] = it
                }
            }
        }.getOrNull()
    }
}

@Composable
fun AmadeusAvatarView(
    persona: PersonaDef,
    mood: AmadeusMood,
    eyeIndex: Int,
    mouthIndex: Int,
    muted: Boolean,
    onTapAvatar: () -> Unit,
    modifier: Modifier = Modifier
) {
    val context = LocalContext.current
    val basePath = remember(persona.assetDir, mood.isShyArt) {
        if (mood.isShyArt) {
            "amadeus/${persona.assetDir}/base.png"
        } else {
            "amadeus/${persona.assetDir}/base.png"
        }
    }
    val baseBmp = remember(basePath) { AmadeusSpriteCache.load(context, basePath) }
    val eyeBmp = remember(persona.assetDir, eyeIndex) {
        AmadeusSpriteCache.load(context, "amadeus/${persona.assetDir}/eye_$eyeIndex.png")
    }
    val mouthBmp = remember(persona.assetDir, mouthIndex) {
        AmadeusSpriteCache.load(context, "amadeus/${persona.assetDir}/mouth_$mouthIndex.png")
    }

    Box(
        modifier = modifier
            .aspectRatio(1f)
            .clip(RoundedCornerShape(10.dp))
            .background(Color(0xFF0A0F18))
            .border(1.5.dp, mood.color.copy(alpha = 0.75f), RoundedCornerShape(10.dp))
            .clickable(onClick = onTapAvatar)
            .testTag("amadeus_avatar_box"),
        contentAlignment = Alignment.Center
    ) {
        Canvas(modifier = Modifier.fillMaxSize()) {
            val scaleX = size.width / 164f
            val scaleY = size.height / 164f

            baseBmp?.let { bmp ->
                drawImage(
                    image = bmp,
                    dstOffset = IntOffset.Zero,
                    dstSize = IntSize(size.width.roundToInt(), size.height.roundToInt()),
                    filterQuality = FilterQuality.None
                )
            }
            eyeBmp?.let { bmp ->
                drawImage(
                    image = bmp,
                    dstOffset = IntOffset((persona.eyeX * scaleX).roundToInt(), (persona.eyeY * scaleY).roundToInt()),
                    dstSize = IntSize((persona.eyeW * scaleX).roundToInt(), (persona.eyeH * scaleY).roundToInt()),
                    filterQuality = FilterQuality.None
                )
            }
            mouthBmp?.let { bmp ->
                drawImage(
                    image = bmp,
                    dstOffset = IntOffset((persona.mouthX * scaleX).roundToInt(), (persona.mouthY * scaleY).roundToInt()),
                    dstSize = IntSize((persona.mouthW * scaleX).roundToInt(), (persona.mouthH * scaleY).roundToInt()),
                    filterQuality = FilterQuality.None
                )
            }

            if (mood == AmadeusMood.SHY) {
                drawRect(
                    color = Color(0x28FF5599),
                    topLeft = Offset(size.width * 0.2f, size.height * 0.45f),
                    size = androidx.compose.ui.geometry.Size(size.width * 0.6f, size.height * 0.14f)
                )
            }
        }

        if (muted) {
            Text(
                text = "MUTED",
                color = Color.White,
                fontFamily = JetBrainsMonoFont,
                fontSize = 10.sp,
                fontWeight = FontWeight.Bold,
                modifier = Modifier
                    .align(Alignment.TopEnd)
                    .padding(6.dp)
                    .background(Color(0xB0EF4444), RoundedCornerShape(4.dp))
                    .padding(horizontal = 5.dp, vertical = 2.dp)
            )
        }
    }
}

@Composable
fun AmadeusWaveformCanvas(
    voiceLevel: Int,
    activeColor: Color,
    isActiveWave: Boolean,
    modifier: Modifier = Modifier
) {
    var phase by remember { mutableFloatStateOf(0f) }
    LaunchedEffect(isActiveWave) {
        while (isActive) {
            phase += if (isActiveWave) 0.35f else 0.10f
            delay(33L)
        }
    }

    Canvas(
        modifier = modifier
            .fillMaxWidth()
            .height(44.dp)
            .clip(RoundedCornerShape(8.dp))
            .background(Color(0xFF070B12))
            .border(1.dp, AmadeusColors.BorderMuted, RoundedCornerShape(8.dp))
    ) {
        val midY = size.height / 2f
        val normAmp = if (isActiveWave) {
            (voiceLevel / 100f).coerceIn(0.18f, 0.92f)
        } else {
            0.10f
        }
        drawLine(
            color = activeColor.copy(alpha = 0.25f),
            start = Offset(0f, midY),
            end = Offset(size.width, midY),
            strokeWidth = 1f
        )

        val path = Path()
        val steps = 72
        for (i in 0..steps) {
            val u = i.toFloat() / steps
            val x = u * size.width
            val env = sin(u * PI).toFloat()
            val y = midY + sin(u * 18f + phase) * (size.height * 0.40f * normAmp * env) +
                sin(u * 35f - phase * 1.7f) * (size.height * 0.14f * normAmp * env)
            if (i == 0) path.moveTo(x, y) else path.lineTo(x, y)
        }
        drawPath(
            path = path,
            color = activeColor,
            style = Stroke(width = 2.4f)
        )
    }
}
