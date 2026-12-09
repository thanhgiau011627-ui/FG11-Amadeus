package com.example.ui.screens

import androidx.activity.compose.BackHandler
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.ExperimentalFoundationApi
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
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
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.LazyRow
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.ArrowBack
import androidx.compose.material.icons.filled.AutoAwesome
import androidx.compose.material.icons.filled.CardGiftcard
import androidx.compose.material.icons.filled.LibraryBooks
import androidx.compose.material.icons.filled.MergeType
import androidx.compose.material.icons.filled.Psychology
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.FilterChip
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Tab
import androidx.compose.material3.TabRow
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import com.example.data.GachaState
import com.example.data.WibuGachaManager
import com.example.data.WibuLawCard
import com.example.data.WibuLawsRepo
import com.example.data.WibuPullResult
import com.example.data.WibuRarity
import com.example.ui.theme.AmadeusColors
import kotlinx.coroutines.delay
import kotlinx.coroutines.isActive
import kotlin.math.PI
import kotlin.math.cos
import kotlin.math.sin

@OptIn(ExperimentalFoundationApi::class)
@Composable
fun SummonScreen(
    gachaState: GachaState,
    rateUpCard: WibuLawCard?,
    lastPulled: List<WibuPullResult>,
    onPull: (Int, (List<WibuPullResult>) -> Unit) -> Unit,
    onClaimDaily: ((Pair<WibuPullResult, Int>?) -> Unit) -> Unit,
    onMergeCard: (WibuLawCard, (List<WibuPullResult>) -> Unit) -> Unit,
    onReviewCardWithAmadeus: (WibuLawCard) -> Unit,
    onBack: () -> Unit
) {
    var tabIdx by remember { mutableIntStateOf(0) }
    BackHandler {
        if (tabIdx == 1) tabIdx = 0 else onBack()
    }

    var rotDeg by remember { mutableFloatStateOf(0f) }
    var burstColor by remember { mutableStateOf(AmadeusColors.NeuralCyan) }
    var burstAlpha by remember { mutableFloatStateOf(0f) }
    var showResultsModal by remember { mutableStateOf(false) }
    var statusNotice by remember { mutableStateOf<String?>(null) }

    LaunchedEffect(Unit) {
        while (isActive) {
            rotDeg = (rotDeg + 1.4f) % 360f
            if (burstAlpha > 0f) burstAlpha = (burstAlpha - 0.04f).coerceAtLeast(0f)
            delay(33L)
        }
    }

    val dailyAvailable = gachaState.dayClaimed != com.example.services.TimeSolarCalculator.localEpochDay()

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
            verticalArrangement = Arrangement.spacedBy(8.dp)
        ) {
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                Row(verticalAlignment = Alignment.CenterVertically) {
                    IconButton(
                        onClick = onBack,
                        modifier = Modifier.testTag("summon_back_button")
                    ) {
                        Icon(
                            imageVector = Icons.AutoMirrored.Filled.ArrowBack,
                            contentDescription = "Back",
                            tint = AmadeusColors.CyberAmber
                        )
                    }
                    Column {
                        Text(
                            text = "WIBU LAWS // SUMMON",
                            style = MaterialTheme.typography.labelMedium,
                            color = AmadeusColors.CyberAmber
                        )
                        Text(
                            text = "${gachaState.tokens} TOK  •  ${gachaState.ownedKinds}/${WibuLawsRepo.cards.size} Collected",
                            style = MaterialTheme.typography.labelSmall,
                            color = AmadeusColors.NeuralCyan
                        )
                    }
                }

                if (dailyAvailable) {
                    Button(
                        onClick = {
                            onClaimDaily { claimed ->
                                if (claimed != null) {
                                    burstColor = claimed.first.card.rarity.mainColor
                                    burstAlpha = claimed.first.card.rarity.flashPeakAlpha + 0.35f
                                    statusNotice = "Daily Bonus: +${claimed.second} TOK & 1x ${claimed.first.card.topic}!"
                                    showResultsModal = true
                                }
                            }
                        },
                        colors = ButtonDefaults.buttonColors(containerColor = AmadeusColors.NeuralCyan),
                        modifier = Modifier.testTag("summon_daily_button")
                    ) {
                        Icon(Icons.Filled.CardGiftcard, contentDescription = "Claim Daily", tint = Color.Black)
                        Text(" DAILY", color = Color.Black, fontWeight = FontWeight.Bold)
                    }
                }
            }

            TabRow(
                selectedTabIndex = tabIdx,
                containerColor = AmadeusColors.PanelDark,
                contentColor = AmadeusColors.CyberAmber
            ) {
                Tab(
                    selected = tabIdx == 0,
                    onClick = { tabIdx = 0 },
                    text = { Text("ALTAR SUMMON") },
                    icon = { Icon(Icons.Filled.AutoAwesome, contentDescription = null) },
                    modifier = Modifier.testTag("summon_tab_altar")
                )
                Tab(
                    selected = tabIdx == 1,
                    onClick = { tabIdx = 1 },
                    text = { Text("ARCHIVE (${gachaState.totalOwned})") },
                    icon = { Icon(Icons.Filled.LibraryBooks, contentDescription = null) },
                    modifier = Modifier.testTag("summon_tab_archive")
                )
            }

            if (tabIdx == 0) {
                // Magic Circle Altar Tab
                Column(
                    modifier = Modifier
                        .weight(1f)
                        .fillMaxWidth(),
                    horizontalAlignment = Alignment.CenterHorizontally,
                    verticalArrangement = Arrangement.SpaceBetween
                ) {
                    if (rateUpCard != null) {
                        Row(
                            modifier = Modifier
                                .fillMaxWidth()
                                .clip(RoundedCornerShape(8.dp))
                                .background(Color(0xFF1A080C))
                                .border(1.dp, WibuRarity.UR.mainColor.copy(alpha = 0.65f), RoundedCornerShape(8.dp))
                                .padding(horizontal = 10.dp, vertical = 6.dp),
                            horizontalArrangement = Arrangement.SpaceBetween,
                            verticalAlignment = Alignment.CenterVertically
                        ) {
                            Text(
                                text = "TODAY'S UR RATE-UP (60%): #${rateUpCard.id} ${rateUpCard.topic}",
                                style = MaterialTheme.typography.labelSmall,
                                color = WibuRarity.UR.coreColor
                            )
                        }
                    }

                    // Rotating Magic Circle Canvas
                    Box(
                        modifier = Modifier
                            .weight(1f)
                            .fillMaxWidth(),
                        contentAlignment = Alignment.Center
                    ) {
                        Canvas(
                            modifier = Modifier
                                .size(250.dp)
                                .aspectRatio(1f)
                                .combinedClickable(
                                    onClick = {
                                        onPull(1) { res ->
                                            if (res.isEmpty()) {
                                                statusNotice = "Need ${WibuGachaManager.PULL_COST} TOK for x1 Summon."
                                            } else {
                                                val top = res.maxBy { it.card.rarity.level }
                                                burstColor = top.card.rarity.mainColor
                                                burstAlpha = top.card.rarity.flashPeakAlpha + 0.45f
                                                showResultsModal = true
                                            }
                                        }
                                    },
                                    onLongClick = {
                                        onPull(WibuGachaManager.MULTI_PULL) { res ->
                                            if (res.isEmpty()) {
                                                statusNotice = "Need ${WibuGachaManager.PULL_COST * WibuGachaManager.MULTI_PULL} TOK for x8."
                                            } else {
                                                val top = res.maxBy { it.card.rarity.level }
                                                burstColor = top.card.rarity.mainColor
                                                burstAlpha = top.card.rarity.flashPeakAlpha + 0.55f
                                                showResultsModal = true
                                            }
                                        }
                                    }
                                )
                                .testTag("summon_magic_circle")
                        ) {
                            val cx = size.width / 2f
                            val cy = size.height / 2f
                            val rOuter = size.minDimension * 0.46f
                            val rInner = rOuter * 0.72f

                            if (burstAlpha > 0.01f) {
                                drawCircle(color = burstColor.copy(alpha = burstAlpha), radius = rOuter * 1.1f, center = Offset(cx, cy))
                            }

                            drawCircle(color = AmadeusColors.CyberAmber.copy(alpha = 0.75f), radius = rOuter, center = Offset(cx, cy), style = Stroke(3f))
                            drawCircle(color = AmadeusColors.NeuralCyan.copy(alpha = 0.55f), radius = rInner, center = Offset(cx, cy), style = Stroke(2f))

                            // 12 outer runes
                            for (i in 0 until 12) {
                                val a = Math.toRadians((i * 30f + rotDeg).toDouble()).toFloat()
                                val rx = cx + cos(a) * ((rOuter + rInner) / 2f)
                                val ry = cy + sin(a) * ((rOuter + rInner) / 2f)
                                drawCircle(color = AmadeusColors.NixieGlow, radius = 4.5f, center = Offset(rx, ry))
                            }

                            // Hexagram triangles rotating counter-clockwise
                            fun drawPoly(sides: Int, offsetDeg: Float, col: Color) {
                                val p = Path()
                                for (k in 0 until sides) {
                                    val a = Math.toRadians((k * (360f / sides) + offsetDeg).toDouble()).toFloat()
                                    val x = cx + cos(a) * rInner * 0.92f
                                    val y = cy + sin(a) * rInner * 0.92f
                                    if (k == 0) p.moveTo(x, y) else p.lineTo(x, y)
                                }
                                p.close()
                                drawPath(p, color = col, style = Stroke(2.2f))
                            }
                            drawPoly(3, -rotDeg * 1.2f, AmadeusColors.NeuralCyan)
                            drawPoly(3, -rotDeg * 1.2f + 180f, AmadeusColors.ElectricMagenta)
                        }
                    }

                    if (!statusNotice.isNullOrBlank()) {
                        Text(
                            text = statusNotice!!,
                            style = MaterialTheme.typography.labelSmall,
                            color = AmadeusColors.NixieGlow,
                            textAlign = TextAlign.Center
                        )
                    }

                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        horizontalArrangement = Arrangement.spacedBy(10.dp)
                    ) {
                        OutlinedButton(
                            onClick = {
                                onPull(1) { res ->
                                    if (res.isEmpty()) statusNotice = "Insufficient tokens (need 200 TOK)"
                                    else {
                                        burstColor = res.first().card.rarity.mainColor
                                        burstAlpha = 0.45f
                                        showResultsModal = true
                                    }
                                }
                            },
                            modifier = Modifier
                                .weight(1f)
                                .height(50.dp)
                                .testTag("summon_x1_button")
                        ) {
                            Text("SUMMON x1 (200)")
                        }
                        Button(
                            onClick = {
                                onPull(WibuGachaManager.MULTI_PULL) { res ->
                                    if (res.isEmpty()) statusNotice = "Insufficient tokens (need 1600 TOK)"
                                    else {
                                        burstColor = res.maxBy { it.card.rarity.level }.card.rarity.mainColor
                                        burstAlpha = 0.6f
                                        showResultsModal = true
                                    }
                                }
                            },
                            colors = ButtonDefaults.buttonColors(containerColor = AmadeusColors.CyberAmber),
                            modifier = Modifier
                                .weight(1f)
                                .height(50.dp)
                                .testTag("summon_x8_button")
                        ) {
                            Text("SUMMON x8 (1600)", color = Color.Black, fontWeight = FontWeight.Bold)
                        }
                    }
                }
            } else {
                // Wibu Cards Archive Tab
                var filterRarity by remember { mutableStateOf<WibuRarity?>(null) }
                var selectedCard by remember { mutableStateOf<WibuLawCard?>(null) }

                val filtered = remember(filterRarity, gachaState.ownedById) {
                    WibuLawsRepo.cards.filter { c ->
                        (filterRarity == null || c.rarity == filterRarity)
                    }
                }

                LazyRow(
                    horizontalArrangement = Arrangement.spacedBy(6.dp),
                    contentPadding = PaddingValues(vertical = 4.dp)
                ) {
                    item {
                        FilterChip(
                            selected = filterRarity == null,
                            onClick = { filterRarity = null },
                            label = { Text("ALL (${WibuLawsRepo.cards.size})") }
                        )
                    }
                    items(WibuRarity.entries) { r ->
                        FilterChip(
                            selected = filterRarity == r,
                            onClick = { filterRarity = r },
                            label = { Text(r.label, color = r.mainColor) }
                        )
                    }
                }

                LazyColumn(
                    verticalArrangement = Arrangement.spacedBy(8.dp),
                    modifier = Modifier.weight(1f)
                ) {
                    items(filtered, key = { it.id }) { card ->
                        val count = gachaState.countOf(card.id)
                        val canMerge = count >= WibuGachaManager.MERGE_NEED && card.rarity != WibuRarity.UR
                        Row(
                            modifier = Modifier
                                .fillMaxWidth()
                                .clip(RoundedCornerShape(10.dp))
                                .background(if (count > 0) AmadeusColors.PanelDark else Color(0xFF070A10))
                                .border(
                                    width = 1.dp,
                                    color = if (count > 0) card.rarity.mainColor.copy(alpha = 0.7f) else AmadeusColors.BorderMuted,
                                    shape = RoundedCornerShape(10.dp)
                                )
                                .combinedClickable(
                                    onClick = { selectedCard = card },
                                    onLongClick = { onReviewCardWithAmadeus(card) }
                                )
                                .padding(12.dp)
                                .testTag("wibu_card_${card.id}"),
                            horizontalArrangement = Arrangement.SpaceBetween,
                            verticalAlignment = Alignment.CenterVertically
                        ) {
                            Column(modifier = Modifier.weight(1f)) {
                                Row(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalAlignment = Alignment.CenterVertically) {
                                    Text(
                                        text = "[${card.rarity.label}]",
                                        style = MaterialTheme.typography.labelMedium,
                                        color = card.rarity.mainColor,
                                        fontWeight = FontWeight.Bold
                                    )
                                    Text(
                                        text = "#${card.id} ${card.topic}",
                                        style = MaterialTheme.typography.titleMedium,
                                        color = if (count > 0) AmadeusColors.TextPrimary else AmadeusColors.TextSecondary
                                    )
                                }
                                Text(
                                    text = if (count > 0) card.rule else "Locked — Summon in Altar to unlock lore",
                                    style = MaterialTheme.typography.bodyMedium,
                                    color = AmadeusColors.TextSecondary,
                                    maxLines = 2
                                )
                            }
                            Column(horizontalAlignment = Alignment.End) {
                                Text(
                                    text = "x$count",
                                    style = MaterialTheme.typography.labelMedium,
                                    color = if (count > 0) card.rarity.coreColor else AmadeusColors.TextSecondary
                                )
                                if (canMerge) {
                                    TextButton(onClick = {
                                        onMergeCard(card) { res ->
                                            if (res.isNotEmpty()) {
                                                statusNotice = "Merged into ${res.size} higher-tier card(s)!"
                                                showResultsModal = true
                                            }
                                        }
                                    }) {
                                        Icon(Icons.Filled.MergeType, contentDescription = "Merge", modifier = Modifier.size(16.dp))
                                        Text("MERGE")
                                    }
                                }
                            }
                        }
                    }
                }

                selectedCard?.let { card ->
                    AlertDialog(
                        onDismissRequest = { selectedCard = null },
                        title = { Text("[${card.rarity.label}] #${card.id} ${card.topic}", color = card.rarity.mainColor) },
                        text = {
                            Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                                Text(card.partName, style = MaterialTheme.typography.labelSmall, color = AmadeusColors.NeuralCyan)
                                Text(card.rule, style = MaterialTheme.typography.bodyMedium)
                                Text("Owned: x${gachaState.countOf(card.id)}", style = MaterialTheme.typography.labelMedium, color = AmadeusColors.NixieGlow)
                            }
                        },
                        confirmButton = {
                            TextButton(onClick = {
                                selectedCard = null
                                onReviewCardWithAmadeus(card)
                            }) {
                                Icon(Icons.Filled.Psychology, contentDescription = null, modifier = Modifier.size(16.dp))
                                Text(" Ask Amadeus")
                            }
                        },
                        dismissButton = {
                            TextButton(onClick = { selectedCard = null }) { Text("Close") }
                        }
                    )
                }
            }
        }
    }

    if (showResultsModal && lastPulled.isNotEmpty()) {
        AlertDialog(
            onDismissRequest = { showResultsModal = false },
            title = { Text("SUMMON RESULT (${lastPulled.size}x)") },
            text = {
                LazyColumn(verticalArrangement = Arrangement.spacedBy(6.dp), modifier = Modifier.height(260.dp)) {
                    items(lastPulled) { r ->
                        Row(
                            modifier = Modifier
                                .fillMaxWidth()
                                .clip(RoundedCornerShape(8.dp))
                                .background(Color(0xFF0A0E17))
                                .border(1.dp, r.card.rarity.mainColor.copy(alpha = 0.7f), RoundedCornerShape(8.dp))
                                .padding(8.dp),
                            horizontalArrangement = Arrangement.SpaceBetween,
                            verticalAlignment = Alignment.CenterVertically
                        ) {
                            Column(modifier = Modifier.weight(1f)) {
                                Text(
                                    text = "[${r.card.rarity.label}] ${r.card.topic}",
                                    style = MaterialTheme.typography.labelMedium,
                                    color = r.card.rarity.mainColor
                                )
                                Text(
                                    text = r.card.rule,
                                    style = MaterialTheme.typography.labelSmall,
                                    color = AmadeusColors.TextSecondary,
                                    maxLines = 2
                                )
                            }
                            if (r.isNew) {
                                Text("NEW", style = MaterialTheme.typography.labelSmall, color = AmadeusColors.NixieGlow)
                            }
                        }
                    }
                }
            },
            confirmButton = {
                TextButton(onClick = { showResultsModal = false }) { Text("Accept") }
            }
        )
    }
}
