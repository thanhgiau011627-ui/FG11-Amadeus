package com.example.ui.screens

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.Canvas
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
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.lazy.grid.GridCells
import androidx.compose.foundation.lazy.grid.LazyVerticalGrid
import androidx.compose.foundation.lazy.grid.itemsIndexed
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.AutoAwesome
import androidx.compose.material.icons.filled.CardGiftcard
import androidx.compose.material.icons.filled.Whatshot
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.FilterChip
import androidx.compose.material3.FilterChipDefaults
import androidx.compose.material3.Icon
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.example.R
import com.example.data.GachaBannerType
import com.example.data.GameCatalog
import com.example.data.PlayerProfile
import com.example.data.PullOutcome
import com.example.data.WibuLawCard
import com.example.data.WibuRarity
import com.example.services.TimeSolarCalculator
import com.example.ui.components.FlippablePullCard
import com.example.ui.theme.AmadeusColors
import com.example.ui.theme.JetBrainsMonoFont
import kotlinx.coroutines.delay
import kotlinx.coroutines.isActive
import kotlin.math.cos
import kotlin.math.sin

@OptIn(ExperimentalFoundationApi::class)
@Composable
fun SummonHubScreen(
    profile: PlayerProfile,
    rateUpCard: WibuLawCard?,
    lastPulled: List<PullOutcome>,
    isBusy: Boolean,
    onSummon: (GachaBannerType, Int, (List<PullOutcome>) -> Unit) -> Unit,
    onClaimDaily: ((PullOutcome, Long) -> Unit) -> Unit,
    modifier: Modifier = Modifier
) {
    var selectedBanner by remember { mutableStateOf(GachaBannerType.RATE_UP) }
    var rotDeg by remember { mutableFloatStateOf(0f) }
    var burstColor by remember { mutableStateOf(AmadeusColors.NeuralCyan) }
    var burstAlpha by remember { mutableFloatStateOf(0f) }
    var showRevealModal by remember { mutableStateOf(false) }
    var revealHeadline by remember { mutableStateOf("KẾT QUẢ TRIỆU HỒI") }
    val revealedIndices = remember { mutableStateListOf<Int>() }

    LaunchedEffect(Unit) {
        while (isActive) {
            rotDeg = (rotDeg + 1.4f) % 360f
            if (burstAlpha > 0f) burstAlpha = (burstAlpha - 0.035f).coerceAtLeast(0f)
            delay(33L)
        }
    }

    LaunchedEffect(showRevealModal, lastPulled) {
        if (showRevealModal && lastPulled.isNotEmpty()) {
            revealedIndices.clear()
            delay(220L)
            for (i in lastPulled.indices) {
                revealedIndices += i
                delay(if (lastPulled.size > 1) 120L else 60L)
            }
        }
    }

    val dailyAvailable = profile.lastDailyEpochDay != TimeSolarCalculator.localEpochDay()
    val pityProgress = (profile.pityCount.toFloat() / GameCatalog.PITY_THRESHOLD.toFloat()).coerceIn(0f, 1f)

    Box(
        modifier = modifier
            .fillMaxSize()
            .testTag("summon_hub_screen")
    ) {
        Image(
            painter = painterResource(id = R.drawable.img_gacha_altar_bg_1796822232983),
            contentDescription = null,
            contentScale = ContentScale.Crop,
            modifier = Modifier
                .fillMaxSize()
                .alpha(0.32f)
        )

        Column(
            modifier = Modifier
                .widthIn(max = 640.dp)
                .fillMaxSize()
                .align(Alignment.Center)
                .verticalScroll(rememberScrollState())
                .padding(horizontal = 14.dp, vertical = 10.dp),
            verticalArrangement = Arrangement.spacedBy(12.dp)
        ) {
            // Daily Streak & Login Gift Card
            Surface(
                color = Color(0xCC0E1626),
                border = BorderStroke(
                    1.dp,
                    if (dailyAvailable) AmadeusColors.NeuralCyan else AmadeusColors.BorderMuted
                ),
                shape = RoundedCornerShape(14.dp),
                modifier = Modifier.fillMaxWidth()
            ) {
                Row(
                    modifier = Modifier
                        .fillMaxWidth()
                        .padding(horizontal = 14.dp, vertical = 10.dp),
                    horizontalArrangement = Arrangement.SpaceBetween,
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    Column(modifier = Modifier.weight(1f)) {
                        Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                            Icon(
                                imageVector = Icons.Filled.Whatshot,
                                contentDescription = null,
                                tint = AmadeusColors.CyberAmber,
                                modifier = Modifier.size(16.dp)
                            )
                            Text(
                                text = "Chuỗi điểm danh: ${profile.dailyStreak} ngày",
                                style = MaterialTheme.typography.titleMedium,
                                fontSize = 14.sp
                            )
                        }
                        Text(
                            text = if (dailyAvailable) "Quà hôm nay: +${450 + (profile.dailyStreak.coerceAtMost(6) * 50)} TOK & 1 Thẻ Miễn Phí!"
                            else "Đã nhận quà hôm nay • Quay lại vào ngày mai.",
                            style = MaterialTheme.typography.bodyMedium,
                            fontSize = 12.sp,
                            color = if (dailyAvailable) AmadeusColors.NeuralCyan else AmadeusColors.TextSecondary
                        )
                    }

                    Button(
                        onClick = {
                            onClaimDaily { outcome, bonus ->
                                burstColor = outcome.card.rarity.mainColor
                                burstAlpha = outcome.card.rarity.flashPeakAlpha + 0.45f
                                revealHeadline = "QUÀ ĐIỂM DANH (+$bonus TOK)"
                                showRevealModal = true
                            }
                        },
                        enabled = dailyAvailable && !isBusy,
                        colors = ButtonDefaults.buttonColors(
                            containerColor = AmadeusColors.NeuralCyan,
                            contentColor = Color(0xFF001C16)
                        ),
                        modifier = Modifier.testTag("summon_daily_gift_button")
                    ) {
                        Icon(Icons.Filled.CardGiftcard, contentDescription = null, modifier = Modifier.size(16.dp))
                        Spacer(modifier = Modifier.width(6.dp))
                        Text(if (dailyAvailable) "NHẬN" else "ĐÃ NHẬN", fontWeight = FontWeight.Bold)
                    }
                }
            }

            // Banner Selector Chips
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.spacedBy(8.dp)
            ) {
                GachaBannerType.entries.forEach { banner ->
                    val active = selectedBanner == banner
                    FilterChip(
                        selected = active,
                        onClick = { selectedBanner = banner },
                        label = {
                            Text(
                                text = if (banner == GachaBannerType.RATE_UP) "UR Rate-Up" else "Standard Lab",
                                fontFamily = JetBrainsMonoFont,
                                fontSize = 12.sp
                            )
                        },
                        colors = FilterChipDefaults.filterChipColors(
                            selectedContainerColor = if (banner == GachaBannerType.RATE_UP) Color(0xFF3E1019) else Color(0xFF102A3A),
                            selectedLabelColor = if (banner == GachaBannerType.RATE_UP) WibuRarity.UR.coreColor else AmadeusColors.NeuralCyan
                        ),
                        modifier = Modifier.weight(1f).testTag("banner_chip_${banner.key}")
                    )
                }
            }

            // Featured Banner Artwork Card
            Surface(
                color = Color(0xD90E1320),
                border = BorderStroke(
                    1.2.dp,
                    if (selectedBanner == GachaBannerType.RATE_UP) WibuRarity.UR.mainColor.copy(alpha = 0.75f)
                    else AmadeusColors.NeuralCyan.copy(alpha = 0.55f)
                ),
                shape = RoundedCornerShape(16.dp),
                modifier = Modifier.fillMaxWidth()
            ) {
                Column {
                    Box(
                        modifier = Modifier
                            .fillMaxWidth()
                            .height(132.dp)
                    ) {
                        Image(
                            painter = painterResource(id = R.drawable.img_banner_featured_1796822231629),
                            contentDescription = "Featured Gacha Banner",
                            contentScale = ContentScale.Crop,
                            modifier = Modifier.fillMaxSize()
                        )
                        Box(
                            modifier = Modifier
                                .fillMaxSize()
                                .background(
                                    Brush.verticalGradient(
                                        listOf(Color(0x20000000), Color(0xE60B101C))
                                    )
                                )
                        )
                        Column(
                            modifier = Modifier
                                .align(Alignment.BottomStart)
                                .padding(12.dp)
                        ) {
                            Text(
                                text = selectedBanner.title.uppercase(),
                                style = MaterialTheme.typography.headlineSmall,
                                fontSize = 16.sp,
                                color = if (selectedBanner == GachaBannerType.RATE_UP) WibuRarity.UR.coreColor else AmadeusColors.NeuralCyan
                            )
                            Text(
                                text = selectedBanner.subtitle,
                                style = MaterialTheme.typography.bodyMedium,
                                fontSize = 12.sp,
                                color = AmadeusColors.TextPrimary,
                                maxLines = 2,
                                overflow = TextOverflow.Ellipsis
                            )
                        }
                    }

                    if (rateUpCard != null && selectedBanner == GachaBannerType.RATE_UP) {
                        Row(
                            modifier = Modifier
                                .fillMaxWidth()
                                .background(Color(0xFF1A0910))
                                .padding(horizontal = 12.dp, vertical = 8.dp),
                            verticalAlignment = Alignment.CenterVertically,
                            horizontalArrangement = Arrangement.SpaceBetween
                        ) {
                            Text(
                                text = "TÂM ĐIỂM HÔM NAY [UR #${rateUpCard.id}]: ${rateUpCard.topic}",
                                fontFamily = JetBrainsMonoFont,
                                fontSize = 11.sp,
                                color = WibuRarity.UR.coreColor,
                                maxLines = 1,
                                overflow = TextOverflow.Ellipsis,
                                modifier = Modifier.weight(1f)
                            )
                        }
                    }
                }
            }

            // Pity Convergence Meter
            Surface(
                color = Color(0xCC0D1320),
                border = BorderStroke(1.dp, AmadeusColors.BorderMuted),
                shape = RoundedCornerShape(12.dp),
                modifier = Modifier.fillMaxWidth()
            ) {
                Column(
                    modifier = Modifier.padding(horizontal = 14.dp, vertical = 10.dp),
                    verticalArrangement = Arrangement.spacedBy(6.dp)
                ) {
                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        horizontalArrangement = Arrangement.SpaceBetween
                    ) {
                        Text(
                            text = "PITY HỘI TỤ (BẢO HIỂM SSR/UR)",
                            fontFamily = JetBrainsMonoFont,
                            fontSize = 11.sp,
                            color = AmadeusColors.TextSecondary
                        )
                        Text(
                            text = "${profile.pityCount}/${GameCatalog.PITY_THRESHOLD}",
                            fontFamily = JetBrainsMonoFont,
                            fontSize = 11.sp,
                            fontWeight = FontWeight.Bold,
                            color = AmadeusColors.NixieGlow
                        )
                    }
                    LinearProgressIndicator(
                        progress = { pityProgress },
                        color = AmadeusColors.CyberAmber,
                        trackColor = Color(0xFF1C2538),
                        modifier = Modifier
                            .fillMaxWidth()
                            .height(7.dp)
                            .clip(RoundedCornerShape(4.dp))
                    )
                }
            }

            // Interactive Summoning Altar Circle
            Box(
                modifier = Modifier
                    .fillMaxWidth()
                    .padding(vertical = 4.dp),
                contentAlignment = Alignment.Center
            ) {
                Canvas(
                    modifier = Modifier
                        .size(210.dp)
                        .aspectRatio(1f)
                        .combinedClickable(
                            enabled = !isBusy,
                            onClick = {
                                onSummon(selectedBanner, 1) { res ->
                                    val top = res.maxBy { it.card.rarity.level }
                                    burstColor = top.card.rarity.mainColor
                                    burstAlpha = top.card.rarity.flashPeakAlpha + 0.5f
                                    revealHeadline = "TRIỆU HỒI ĐƠN x1"
                                    showRevealModal = true
                                }
                            },
                            onLongClick = {
                                onSummon(selectedBanner, 8) { res ->
                                    val top = res.maxBy { it.card.rarity.level }
                                    burstColor = top.card.rarity.mainColor
                                    burstAlpha = top.card.rarity.flashPeakAlpha + 0.65f
                                    revealHeadline = "TRIỆU HỒI LIÊN HOÀN x8"
                                    showRevealModal = true
                                }
                            }
                        )
                        .testTag("summon_altar_circle")
                ) {
                    val cx = size.width / 2f
                    val cy = size.height / 2f
                    val rOuter = size.minDimension * 0.46f
                    val rInner = rOuter * 0.72f

                    if (burstAlpha > 0.01f) {
                        drawCircle(
                            color = burstColor.copy(alpha = burstAlpha),
                            radius = rOuter * 1.12f,
                            center = Offset(cx, cy)
                        )
                    }

                    val ringPrimary = if (selectedBanner == GachaBannerType.RATE_UP) WibuRarity.UR.mainColor else AmadeusColors.CyberAmber
                    drawCircle(color = ringPrimary.copy(alpha = 0.85f), radius = rOuter, center = Offset(cx, cy), style = Stroke(3.5f))
                    drawCircle(color = AmadeusColors.NeuralCyan.copy(alpha = 0.6f), radius = rInner, center = Offset(cx, cy), style = Stroke(2.2f))

                    for (i in 0 until 12) {
                        val a = Math.toRadians((i * 30f + rotDeg).toDouble()).toFloat()
                        val rx = cx + cos(a) * ((rOuter + rInner) / 2f)
                        val ry = cy + sin(a) * ((rOuter + rInner) / 2f)
                        drawCircle(color = AmadeusColors.NixieGlow, radius = 4.5f, center = Offset(rx, ry))
                    }

                    fun drawPoly(offsetDeg: Float, col: Color) {
                        val p = Path()
                        for (k in 0 until 3) {
                            val a = Math.toRadians((k * 120f + offsetDeg).toDouble()).toFloat()
                            val x = cx + cos(a) * rInner * 0.90f
                            val y = cy + sin(a) * rInner * 0.90f
                            if (k == 0) p.moveTo(x, y) else p.lineTo(x, y)
                        }
                        p.close()
                        drawPath(p, color = col, style = Stroke(2.4f))
                    }
                    drawPoly(-rotDeg * 1.25f, AmadeusColors.NeuralCyan)
                    drawPoly(-rotDeg * 1.25f + 180f, AmadeusColors.ElectricMagenta)
                }

                Column(horizontalAlignment = Alignment.CenterHorizontally) {
                    Icon(
                        imageVector = Icons.Filled.AutoAwesome,
                        contentDescription = null,
                        tint = AmadeusColors.NixieGlow,
                        modifier = Modifier.size(26.dp)
                    )
                    Text(
                        text = if (isBusy) "SUMMONING..." else "CHẠM: x1 | GIỮ: x8",
                        fontFamily = JetBrainsMonoFont,
                        fontSize = 10.sp,
                        color = AmadeusColors.TextPrimary
                    )
                }
            }

            // Explicit Summon Action Buttons
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.spacedBy(10.dp)
            ) {
                OutlinedButton(
                    onClick = {
                        onSummon(selectedBanner, 1) { res ->
                            val top = res.maxBy { it.card.rarity.level }
                            burstColor = top.card.rarity.mainColor
                            burstAlpha = top.card.rarity.flashPeakAlpha + 0.5f
                            revealHeadline = "TRIỆU HỒI ĐƠN x1"
                            showRevealModal = true
                        }
                    },
                    enabled = !isBusy && profile.tokens >= selectedBanner.singleCost,
                    shape = RoundedCornerShape(12.dp),
                    modifier = Modifier
                        .weight(1f)
                        .height(52.dp)
                        .testTag("summon_x1_btn")
                ) {
                    Text(
                        text = "SUMMON x1 (${selectedBanner.singleCost})",
                        fontFamily = JetBrainsMonoFont,
                        fontSize = 12.sp,
                        fontWeight = FontWeight.Bold
                    )
                }

                Button(
                    onClick = {
                        onSummon(selectedBanner, 8) { res ->
                            val top = res.maxBy { it.card.rarity.level }
                            burstColor = top.card.rarity.mainColor
                            burstAlpha = top.card.rarity.flashPeakAlpha + 0.65f
                            revealHeadline = "TRIỆU HỒI LIÊN HOÀN x8"
                            showRevealModal = true
                        }
                    },
                    enabled = !isBusy && profile.tokens >= selectedBanner.multiCost,
                    colors = ButtonDefaults.buttonColors(
                        containerColor = if (selectedBanner == GachaBannerType.RATE_UP) WibuRarity.UR.mainColor else AmadeusColors.CyberAmber,
                        contentColor = Color.White
                    ),
                    shape = RoundedCornerShape(12.dp),
                    modifier = Modifier
                        .weight(1f)
                        .height(52.dp)
                        .testTag("summon_x8_btn")
                ) {
                    Text(
                        text = "SUMMON x8 (${selectedBanner.multiCost})",
                        fontFamily = JetBrainsMonoFont,
                        fontSize = 12.sp,
                        fontWeight = FontWeight.Bold
                    )
                }
            }
        }
    }

    if (showRevealModal && lastPulled.isNotEmpty()) {
        AlertDialog(
            onDismissRequest = { showRevealModal = false },
            containerColor = Color(0xFF0C1220),
            title = {
                Column {
                    Text(revealHeadline, style = MaterialTheme.typography.headlineSmall, color = AmadeusColors.CyberAmber)
                    Text(
                        text = "Chạm thẻ để lật hoặc nhấn Thu Vào Kho",
                        style = MaterialTheme.typography.bodyMedium,
                        fontSize = 12.sp,
                        color = AmadeusColors.TextSecondary
                    )
                }
            },
            text = {
                LazyVerticalGrid(
                    columns = GridCells.Fixed(if (lastPulled.size == 1) 1 else 2),
                    horizontalArrangement = Arrangement.spacedBy(8.dp),
                    verticalArrangement = Arrangement.spacedBy(8.dp),
                    contentPadding = PaddingValues(vertical = 4.dp),
                    modifier = Modifier
                        .fillMaxWidth()
                        .height(if (lastPulled.size == 1) 250.dp else 360.dp)
                ) {
                    itemsIndexed(lastPulled) { idx, outcome ->
                        val isFlipped = revealedIndices.contains(idx)
                        FlippablePullCard(
                            card = outcome.card,
                            firstDiscovery = outcome.firstDiscovery,
                            shardsGranted = outcome.shardsGranted,
                            flipped = isFlipped,
                            onFlip = {
                                if (!isFlipped) revealedIndices += idx
                            }
                        )
                    }
                }
            },
            confirmButton = {
                Button(
                    onClick = { showRevealModal = false },
                    colors = ButtonDefaults.buttonColors(containerColor = AmadeusColors.NeuralCyan, contentColor = Color.Black),
                    modifier = Modifier.testTag("reveal_accept_button")
                ) {
                    Text("THU VÀO KHO", fontWeight = FontWeight.Bold)
                }
            },
            dismissButton = {
                if (revealedIndices.size < lastPulled.size) {
                    TextButton(onClick = {
                        for (i in lastPulled.indices) {
                            if (!revealedIndices.contains(i)) revealedIndices += i
                        }
                    }) {
                        Text("LẬT HẾT")
                    }
                }
            }
        )
    }
}
