package com.example.ui.screens

import androidx.compose.foundation.ExperimentalFoundationApi
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.combinedClickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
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
import androidx.compose.foundation.lazy.grid.GridCells
import androidx.compose.foundation.lazy.grid.LazyVerticalGrid
import androidx.compose.foundation.lazy.grid.itemsIndexed
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.AccessTime
import androidx.compose.material.icons.filled.AutoAwesome
import androidx.compose.material.icons.filled.Group
import androidx.compose.material.icons.filled.Home
import androidx.compose.material.icons.filled.MusicNote
import androidx.compose.material.icons.filled.Psychology
import androidx.compose.material.icons.filled.Settings
import androidx.compose.material.icons.filled.VolumeUp
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.example.HomeWallpaperKind
import com.example.R
import com.example.SystemTelemetry
import com.example.ui.theme.AmadeusColors
import com.example.ui.theme.OrbitronFont

data class HomeTileSpec(
    val id: Int,
    val label: String,
    val icon: ImageVector,
    val accent: Color,
    val routeKey: String
)

private val HOME_TILE_DEFS = listOf(
    HomeTileSpec(0, "Amadeus", Icons.Filled.Psychology, Color(0xFF00E5FF), "amadeus"),
    HomeTileSpec(1, "Smart Home", Icons.Filled.Home, Color(0xFF34D399), "smart_home"),
    HomeTileSpec(2, "Music", Icons.Filled.MusicNote, Color(0xFFA78BFA), "music"),
    HomeTileSpec(3, "Q-Volume", Icons.Filled.VolumeUp, Color(0xFFFF8C1A), "volume"),
    HomeTileSpec(4, "Chrono", Icons.Filled.AccessTime, Color(0xFF60A5FA), "analog"),
    HomeTileSpec(5, "Wibu Gacha", Icons.Filled.AutoAwesome, Color(0xFFF472B6), "summon"),
    HomeTileSpec(6, "Lab Members", Icons.Filled.Group, Color(0xFFFBBF24), "lab_members"),
    HomeTileSpec(7, "Sys Config", Icons.Filled.Settings, Color(0xFF94A3B8), "config")
)

@OptIn(ExperimentalFoundationApi::class)
@Composable
fun HomeScreen(
    telemetry: SystemTelemetry,
    wallpaperKind: HomeWallpaperKind,
    tileOrder: List<Int>,
    tokens: Int,
    personaLabel: String,
    onOpenRoute: (String) -> Unit,
    onSwapTiles: (Int, Int) -> Unit,
    onUserTouch: () -> Unit
) {
    var swapSelectedSlot by remember { mutableIntStateOf(-1) }

    Box(
        modifier = Modifier
            .fillMaxSize()
            .background(AmadeusColors.BgVoid)
            .navigationBarsPadding()
    ) {
        when (wallpaperKind) {
            HomeWallpaperKind.DARU_AHRI -> {
                Image(
                    painter = painterResource(R.drawable.wall_ahri_10),
                    contentDescription = "Special Lab Wallpaper",
                    contentScale = ContentScale.Crop,
                    modifier = Modifier.fillMaxSize(),
                    alpha = 0.28f
                )
            }
            HomeWallpaperKind.DAY_AMADEUS -> {
                Image(
                    painter = painterResource(R.drawable.wall_cosmic_space),
                    contentDescription = "Amadeus Lab Backdrop",
                    contentScale = ContentScale.Crop,
                    modifier = Modifier.fillMaxSize(),
                    alpha = 0.30f
                )
            }
            HomeWallpaperKind.NIGHT_DARK -> {
                Box(
                    modifier = Modifier
                        .fillMaxSize()
                        .background(
                            Brush.verticalGradient(
                                listOf(Color(0xFF04060C), Color(0xFF0B111E), Color(0xFF05070D))
                            )
                        )
                )
            }
        }

        Column(
            modifier = Modifier
                .fillMaxSize()
                .widthIn(max = 600.dp)
                .align(Alignment.Center)
                .padding(horizontal = 16.dp, vertical = 12.dp),
            horizontalAlignment = Alignment.CenterHorizontally
        ) {
            // Nixie Clock Header
            Column(
                modifier = Modifier
                    .fillMaxWidth()
                    .clip(RoundedCornerShape(14.dp))
                    .background(Color(0xC8090E18))
                    .border(1.dp, AmadeusColors.CyberAmber.copy(alpha = 0.45f), RoundedCornerShape(14.dp))
                    .padding(horizontal = 16.dp, vertical = 12.dp),
                horizontalAlignment = Alignment.CenterHorizontally
            ) {
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.SpaceBetween,
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    Text(
                        text = "> FG#11_AMADEUS_OS",
                        style = MaterialTheme.typography.labelSmall,
                        color = AmadeusColors.CyberAmber
                    )
                    Text(
                        text = "${telemetry.solarTimes.sunriseFormatted} / ${telemetry.solarTimes.sunsetFormatted}",
                        style = MaterialTheme.typography.labelSmall,
                        color = AmadeusColors.TextSecondary
                    )
                }
                Spacer(Modifier.height(4.dp))
                Row(
                    verticalAlignment = Alignment.Bottom,
                    horizontalArrangement = Arrangement.Center
                ) {
                    Text(
                        text = telemetry.clockHhMm,
                        fontFamily = OrbitronFont,
                        fontWeight = FontWeight.Bold,
                        fontSize = 44.sp,
                        letterSpacing = 3.sp,
                        color = AmadeusColors.NixieGlow
                    )
                    Text(
                        text = ":${telemetry.secondsStr}",
                        fontFamily = OrbitronFont,
                        fontWeight = FontWeight.SemiBold,
                        fontSize = 20.sp,
                        color = AmadeusColors.CyberAmber.copy(alpha = 0.85f),
                        modifier = Modifier.padding(bottom = 6.dp, start = 4.dp)
                    )
                }
                Text(
                    text = "${telemetry.dateStr}  •  DIVERGENCE 1.048596%",
                    style = MaterialTheme.typography.labelSmall,
                    color = AmadeusColors.NeuralCyan
                )
            }

            if (swapSelectedSlot >= 0) {
                Spacer(Modifier.height(6.dp))
                Text(
                    text = "REORDER MODE: Tap another tile to swap (long-press again to cancel)",
                    style = MaterialTheme.typography.labelSmall,
                    color = AmadeusColors.NixieGlow,
                    textAlign = TextAlign.Center
                )
            }

            Spacer(Modifier.height(10.dp))

            // 8 Circular Reorderable Tiles
            LazyVerticalGrid(
                columns = GridCells.Adaptive(minSize = 112.dp),
                contentPadding = PaddingValues(vertical = 4.dp),
                horizontalArrangement = Arrangement.spacedBy(12.dp),
                verticalArrangement = Arrangement.spacedBy(14.dp),
                modifier = Modifier.weight(1f)
            ) {
                itemsIndexed(tileOrder) { slotIdx, tileId ->
                    val spec = HOME_TILE_DEFS.getOrElse(tileId) { HOME_TILE_DEFS[0] }
                    val isSelectedForSwap = swapSelectedSlot == slotIdx
                    Column(
                        horizontalAlignment = Alignment.CenterHorizontally,
                        modifier = Modifier
                            .clip(RoundedCornerShape(12.dp))
                            .combinedClickable(
                                onClick = {
                                    onUserTouch()
                                    if (swapSelectedSlot >= 0) {
                                        if (swapSelectedSlot != slotIdx) {
                                            onSwapTiles(swapSelectedSlot, slotIdx)
                                        }
                                        swapSelectedSlot = -1
                                    } else {
                                        onOpenRoute(spec.routeKey)
                                    }
                                },
                                onLongClick = {
                                    onUserTouch()
                                    swapSelectedSlot = if (swapSelectedSlot == slotIdx) -1 else slotIdx
                                }
                            )
                            .padding(vertical = 6.dp)
                            .testTag("home_tile_${spec.routeKey}")
                    ) {
                        Box(
                            modifier = Modifier
                                .size(74.dp)
                                .aspectRatio(1f)
                                .clip(CircleShape)
                                .background(
                                    Brush.radialGradient(
                                        listOf(
                                            spec.accent.copy(alpha = 0.24f),
                                            Color(0xD80A101B)
                                        )
                                    )
                                )
                                .border(
                                    width = if (isSelectedForSwap) 2.5.dp else 1.5.dp,
                                    color = if (isSelectedForSwap) AmadeusColors.NixieGlow else spec.accent.copy(alpha = 0.8f),
                                    shape = CircleShape
                                ),
                            contentAlignment = Alignment.Center
                        ) {
                            Icon(
                                imageVector = spec.icon,
                                contentDescription = spec.label,
                                tint = spec.accent,
                                modifier = Modifier.size(32.dp)
                            )
                        }
                        Spacer(Modifier.height(6.dp))
                        Text(
                            text = spec.label,
                            style = MaterialTheme.typography.labelMedium,
                            color = AmadeusColors.TextPrimary,
                            maxLines = 1,
                            overflow = TextOverflow.Ellipsis,
                            textAlign = TextAlign.Center
                        )
                    }
                }
            }

            // 2-line OS Ticker
            Column(
                modifier = Modifier
                    .fillMaxWidth()
                    .clip(RoundedCornerShape(10.dp))
                    .background(Color(0xCE080C14))
                    .border(1.dp, AmadeusColors.BorderMuted, RoundedCornerShape(10.dp))
                    .padding(horizontal = 12.dp, vertical = 8.dp)
            ) {
                Text(
                    text = "ACTIVE LINK: $personaLabel  |  TOKENS: $tokens",
                    style = MaterialTheme.typography.labelSmall,
                    color = AmadeusColors.NeuralCyan,
                    maxLines = 1,
                    overflow = TextOverflow.Ellipsis
                )
                Text(
                    text = "Tip: Long-press any icon to rearrange • Idle transitions to Chrono Radar",
                    style = MaterialTheme.typography.labelSmall,
                    color = AmadeusColors.TextSecondary,
                    maxLines = 1,
                    overflow = TextOverflow.Ellipsis
                )
            }
        }
    }
}
