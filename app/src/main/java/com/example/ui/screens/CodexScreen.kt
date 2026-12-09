package com.example.ui.screens

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.lazy.LazyRow
import androidx.compose.foundation.lazy.grid.GridCells
import androidx.compose.foundation.lazy.grid.LazyVerticalGrid
import androidx.compose.foundation.lazy.grid.items
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.AutoFixHigh
import androidx.compose.material.icons.filled.CheckCircle
import androidx.compose.material.icons.filled.MergeType
import androidx.compose.material.icons.filled.Psychology
import androidx.compose.material.icons.filled.Star
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.FilterChip
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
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
import com.example.AiJudgeUiState
import com.example.SpriteFrameState
import com.example.ai.PersonaDefs
import com.example.data.GameCatalog
import com.example.data.PlayerProfile
import com.example.data.PullOutcome
import com.example.data.WibuLawCard
import com.example.data.WibuLawsRepo
import com.example.data.WibuRarity
import com.example.ui.components.AmadeusAvatarView
import com.example.ui.components.WibuTradingCardView
import com.example.ui.theme.AmadeusColors
import com.example.ui.theme.JetBrainsMonoFont

@Composable
fun CodexScreen(
    profile: PlayerProfile,
    spriteFrame: SpriteFrameState,
    aiJudgeState: AiJudgeUiState,
    isMuted: Boolean,
    isBusy: Boolean,
    onMergeCard: (WibuLawCard, (List<PullOutcome>) -> Unit) -> Unit,
    onAwakenStar: (WibuLawCard) -> Unit,
    onToggleDeckSlot: (Int) -> Unit,
    onAskAiReview: (WibuLawCard) -> Unit,
    onResetAi: () -> Unit,
    modifier: Modifier = Modifier
) {
    var filterRarity by remember { mutableStateOf<WibuRarity?>(null) }
    var ownedOnly by remember { mutableStateOf(false) }
    var selectedCard by remember { mutableStateOf<WibuLawCard?>(null) }
    var mergedPreview by remember { mutableStateOf<List<PullOutcome>>(emptyList()) }

    val filteredCards = remember(filterRarity, ownedOnly, profile.ownedCounts) {
        WibuLawsRepo.cards.filter { c ->
            (filterRarity == null || c.rarity == filterRarity) &&
                (!ownedOnly || profile.countOf(c.id) > 0)
        }
    }

    Column(
        modifier = modifier
            .widthIn(max = 720.dp)
            .fillMaxSize()
            .padding(horizontal = 12.dp, vertical = 8.dp)
            .testTag("codex_screen"),
        verticalArrangement = Arrangement.spacedBy(8.dp)
    ) {
        Surface(
            color = Color(0xCC0D1322),
            border = BorderStroke(1.dp, AmadeusColors.BorderMuted),
            shape = RoundedCornerShape(12.dp),
            modifier = Modifier.fillMaxWidth()
        ) {
            Row(
                modifier = Modifier
                    .fillMaxWidth()
                    .padding(horizontal = 12.dp, vertical = 8.dp),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                Column {
                    Text(
                        text = "BỘ SƯU TẬP LUẬT WIBU (${profile.uniqueCardsCount}/37)",
                        fontFamily = JetBrainsMonoFont,
                        fontSize = 12.sp,
                        fontWeight = FontWeight.Bold,
                        color = AmadeusColors.CyberAmber
                    )
                    Text(
                        text = "Tổng bản sao: ${profile.totalCopiesCount} • Bộ bài xuất chiến: ${profile.activeDeckIds.size}/3",
                        style = MaterialTheme.typography.bodyMedium,
                        fontSize = 11.sp,
                        color = AmadeusColors.TextSecondary
                    )
                }

                FilterChip(
                    selected = ownedOnly,
                    onClick = { ownedOnly = !ownedOnly },
                    label = { Text("Đã có", fontSize = 11.sp) },
                    modifier = Modifier.testTag("codex_owned_filter")
                )
            }
        }

        LazyRow(
            horizontalArrangement = Arrangement.spacedBy(6.dp),
            contentPadding = PaddingValues(vertical = 2.dp)
        ) {
            item {
                FilterChip(
                    selected = filterRarity == null,
                    onClick = { filterRarity = null },
                    label = { Text("ALL (37)") }
                )
            }
            items(WibuRarity.entries) { r ->
                FilterChip(
                    selected = filterRarity == r,
                    onClick = { filterRarity = r },
                    label = { Text(r.label, color = r.mainColor, fontWeight = FontWeight.Bold) }
                )
            }
        }

        LazyVerticalGrid(
            columns = GridCells.Adaptive(minSize = 156.dp),
            horizontalArrangement = Arrangement.spacedBy(8.dp),
            verticalArrangement = Arrangement.spacedBy(8.dp),
            contentPadding = PaddingValues(bottom = 12.dp),
            modifier = Modifier.weight(1f)
        ) {
            items(filteredCards, key = { it.id }) { card ->
                val count = profile.countOf(card.id)
                val star = profile.starOf(card.id)
                val inDeck = profile.activeDeckIds.contains(card.id.toLong())
                WibuTradingCardView(
                    card = card,
                    ownedCount = count,
                    starLevel = star,
                    inDeck = inDeck,
                    onClick = {
                        onResetAi()
                        selectedCard = card
                    }
                )
            }
        }
    }

    selectedCard?.let { card ->
        val count = profile.countOf(card.id)
        val star = profile.starOf(card.id)
        val inDeck = profile.activeDeckIds.contains(card.id.toLong())
        val canMerge = count >= GameCatalog.MERGE_REQUIRED && card.rarity != WibuRarity.UR
        val shardCost = GameCatalog.starUpgradeShardCost(star)
        val canAwaken = count > 0 && star in 1..4 && profile.shards >= shardCost
        val persona = PersonaDefs.byId(profile.activePersonaId)

        AlertDialog(
            onDismissRequest = {
                onResetAi()
                selectedCard = null
            },
            containerColor = Color(0xFF0C1322),
            title = {
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.SpaceBetween,
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    Text(
                        text = "[${card.rarity.label}] #${card.id}",
                        fontFamily = JetBrainsMonoFont,
                        color = card.rarity.mainColor
                    )
                    Text(
                        text = "${card.element.displayName} • x$count",
                        fontFamily = JetBrainsMonoFont,
                        fontSize = 11.sp,
                        color = card.element.color
                    )
                }
            },
            text = {
                Column(
                    modifier = Modifier.verticalScroll(rememberScrollState()),
                    verticalArrangement = Arrangement.spacedBy(10.dp)
                ) {
                    Text(
                        text = card.topic,
                        style = MaterialTheme.typography.titleMedium,
                        color = AmadeusColors.TextPrimary
                    )
                    Text(
                        text = card.rule,
                        style = MaterialTheme.typography.bodyMedium,
                        color = AmadeusColors.TextSecondary,
                        modifier = Modifier
                            .fillMaxWidth()
                            .clip(RoundedCornerShape(10.dp))
                            .background(Color(0xFF080D18))
                            .border(1.dp, card.rarity.mainColor.copy(alpha = 0.4f), RoundedCornerShape(10.dp))
                            .padding(10.dp)
                    )

                    if (count > 0) {
                        Row(
                            modifier = Modifier.fillMaxWidth(),
                            horizontalArrangement = Arrangement.SpaceBetween,
                            verticalAlignment = Alignment.CenterVertically
                        ) {
                            Row(verticalAlignment = Alignment.CenterVertically) {
                                repeat(5) { idx ->
                                    Icon(
                                        imageVector = Icons.Filled.Star,
                                        contentDescription = null,
                                        tint = if (idx < star) AmadeusColors.NixieGlow else Color(0xFF283247),
                                        modifier = Modifier.size(16.dp)
                                    )
                                }
                            }
                            Text(
                                text = "Lực chiến: ${card.powerAtStar(star)}",
                                fontFamily = JetBrainsMonoFont,
                                fontSize = 12.sp,
                                color = AmadeusColors.NixieGlow
                            )
                        }

                        Row(
                            modifier = Modifier.fillMaxWidth(),
                            horizontalArrangement = Arrangement.spacedBy(8.dp)
                        ) {
                            OutlinedButton(
                                onClick = { onToggleDeckSlot(card.id) },
                                modifier = Modifier.weight(1f).testTag("card_deck_toggle_btn")
                            ) {
                                Icon(Icons.Filled.CheckCircle, contentDescription = null, modifier = Modifier.size(15.dp))
                                Spacer(modifier = Modifier.width(4.dp))
                                Text(if (inDeck) "Bỏ khỏi Deck" else "Xếp vào Deck", fontSize = 11.sp)
                            }

                            Button(
                                onClick = { onAwakenStar(card) },
                                enabled = canAwaken && !isBusy,
                                colors = ButtonDefaults.buttonColors(
                                    containerColor = AmadeusColors.CyberAmber,
                                    contentColor = Color.Black
                                ),
                                modifier = Modifier.weight(1f).testTag("card_awaken_btn")
                            ) {
                                Icon(Icons.Filled.AutoFixHigh, contentDescription = null, modifier = Modifier.size(15.dp))
                                Spacer(modifier = Modifier.width(4.dp))
                                Text(
                                    text = if (star >= 5) "MAX 5★" else "Tăng Sao (${shardCost}S)",
                                    fontSize = 11.sp,
                                    fontWeight = FontWeight.Bold
                                )
                            }
                        }

                        if (canMerge) {
                            Button(
                                onClick = {
                                    onMergeCard(card) { res ->
                                        if (res.isNotEmpty()) mergedPreview = res
                                    }
                                },
                                enabled = !isBusy,
                                colors = ButtonDefaults.buttonColors(
                                    containerColor = AmadeusColors.ElectricMagenta,
                                    contentColor = Color.White
                                ),
                                modifier = Modifier.fillMaxWidth().testTag("card_merge_btn")
                            ) {
                                Icon(Icons.Filled.MergeType, contentDescription = null, modifier = Modifier.size(16.dp))
                                Spacer(modifier = Modifier.width(6.dp))
                                Text("DUNG HỢP 3→1 BẬC CAO HƠN", fontWeight = FontWeight.Bold)
                            }
                        }
                    }

                    // Live AI Card Analyst Box
                    Surface(
                        color = Color(0xFF080E1A),
                        border = BorderStroke(1.dp, AmadeusColors.NeuralCyan.copy(alpha = 0.4f)),
                        shape = RoundedCornerShape(12.dp),
                        modifier = Modifier.fillMaxWidth()
                    ) {
                        Column(
                            modifier = Modifier.padding(10.dp),
                            verticalArrangement = Arrangement.spacedBy(8.dp)
                        ) {
                            Row(
                                verticalAlignment = Alignment.CenterVertically,
                                horizontalArrangement = Arrangement.spacedBy(10.dp)
                            ) {
                                AmadeusAvatarView(
                                    persona = persona,
                                    mood = spriteFrame.mood,
                                    eyeIndex = spriteFrame.eyeIndex,
                                    mouthIndex = spriteFrame.mouthIndex,
                                    muted = isMuted,
                                    onTapAvatar = {},
                                    modifier = Modifier.size(64.dp)
                                )
                                Column(modifier = Modifier.weight(1f)) {
                                    Text(
                                        text = "Cố vấn ${persona.label}",
                                        style = MaterialTheme.typography.titleMedium,
                                        fontSize = 13.sp,
                                        color = AmadeusColors.NeuralCyan
                                    )
                                    Text(
                                        text = when (aiJudgeState) {
                                            AiJudgeUiState.Idle -> "Nhấn nút bên dưới để nghe bình luận & mẹo đấu trường về luật này."
                                            AiJudgeUiState.Thinking -> "Đang phân tích cấu trúc luật Wibu..."
                                            is AiJudgeUiState.Streaming -> aiJudgeState.text
                                            is AiJudgeUiState.VerdictReady -> aiJudgeState.text
                                            is AiJudgeUiState.Error -> aiJudgeState.message
                                        },
                                        style = MaterialTheme.typography.bodyMedium,
                                        fontSize = 12.sp,
                                        color = if (aiJudgeState is AiJudgeUiState.Error) AmadeusColors.StatusBad else AmadeusColors.TextPrimary
                                    )
                                    if (aiJudgeState is AiJudgeUiState.VerdictReady && !aiJudgeState.tacticalTip.isNullOrBlank()) {
                                        Text(
                                            text = "Mẹo chiến thuật: ${aiJudgeState.tacticalTip}",
                                            fontFamily = JetBrainsMonoFont,
                                            fontSize = 10.sp,
                                            color = AmadeusColors.NixieGlow,
                                            modifier = Modifier.padding(top = 4.dp)
                                        )
                                    }
                                }
                            }

                            Button(
                                onClick = { onAskAiReview(card) },
                                enabled = aiJudgeState !is AiJudgeUiState.Thinking && aiJudgeState !is AiJudgeUiState.Streaming,
                                colors = ButtonDefaults.buttonColors(
                                    containerColor = AmadeusColors.NeuralCyan,
                                    contentColor = Color.Black
                                ),
                                modifier = Modifier.fillMaxWidth().testTag("card_ask_ai_btn")
                            ) {
                                if (aiJudgeState is AiJudgeUiState.Thinking || aiJudgeState is AiJudgeUiState.Streaming) {
                                    CircularProgressIndicator(modifier = Modifier.size(16.dp), color = Color.Black, strokeWidth = 2.dp)
                                    Spacer(modifier = Modifier.width(6.dp))
                                    Text("ĐANG PHÂN TÍCH...")
                                } else {
                                    Icon(Icons.Filled.Psychology, contentDescription = null, modifier = Modifier.size(16.dp))
                                    Spacer(modifier = Modifier.width(6.dp))
                                    Text("HỎI GIÁM KHẢO AI", fontWeight = FontWeight.Bold)
                                }
                            }
                        }
                    }
                }
            },
            confirmButton = {
                TextButton(onClick = {
                    onResetAi()
                    selectedCard = null
                }) {
                    Text("ĐÓNG")
                }
            }
        )
    }

    if (mergedPreview.isNotEmpty()) {
        AlertDialog(
            onDismissRequest = { mergedPreview = emptyList() },
            containerColor = Color(0xFF0C1322),
            title = { Text("DUNG HỢP THÀNH CÔNG!", color = AmadeusColors.ElectricMagenta) },
            text = {
                Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    mergedPreview.forEach { res ->
                        Text(
                            text = "• [${res.card.rarity.label}] #${res.card.id} ${res.card.topic}",
                            style = MaterialTheme.typography.titleMedium,
                            fontSize = 14.sp,
                            color = res.card.rarity.coreColor
                        )
                    }
                }
            },
            confirmButton = {
                Button(onClick = { mergedPreview = emptyList() }) { Text("TUYỆT VỜI") }
            }
        )
    }
}
