package com.example.ui.screens

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.lazy.itemsIndexed
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.Logout
import androidx.compose.material.icons.filled.EmojiEvents
import androidx.compose.material.icons.filled.Gavel
import androidx.compose.material.icons.filled.History
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.FilterChip
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.example.UiState
import com.example.data.LeaderboardEntry
import com.example.data.PullHistoryEntry
import com.example.data.TrialBattleRecord
import com.example.data.WibuLawsRepo
import com.example.ui.theme.AmadeusColors
import com.example.ui.theme.JetBrainsMonoFont
import java.text.SimpleDateFormat
import java.util.Locale

@Composable
fun HallOfFameScreen(
    currentUserId: String,
    leaderboardState: UiState<List<LeaderboardEntry>>,
    pullHistoryState: UiState<List<PullHistoryEntry>>,
    trialsState: UiState<List<TrialBattleRecord>>,
    onSignOut: () -> Unit,
    modifier: Modifier = Modifier
) {
    var activeTab by remember { mutableIntStateOf(0) }
    val dateFormatter = remember { SimpleDateFormat("dd/MM HH:mm", Locale.getDefault()) }

    Column(
        modifier = modifier
            .widthIn(max = 700.dp)
            .fillMaxSize()
            .padding(horizontal = 12.dp, vertical = 10.dp)
            .testTag("hall_of_fame_screen"),
        verticalArrangement = Arrangement.spacedBy(10.dp)
    ) {
        Row(
            modifier = Modifier.fillMaxWidth(),
            horizontalArrangement = Arrangement.SpaceBetween,
            verticalAlignment = Alignment.CenterVertically
        ) {
            Text(
                text = "BẢNG VÀNG & HỒ SƠ WORLDLINE",
                fontFamily = JetBrainsMonoFont,
                fontSize = 12.sp,
                fontWeight = FontWeight.Bold,
                color = AmadeusColors.CyberAmber
            )
            OutlinedButton(
                onClick = onSignOut,
                modifier = Modifier.testTag("sign_out_button")
            ) {
                Icon(Icons.AutoMirrored.Filled.Logout, contentDescription = null, modifier = Modifier.size(16.dp))
                Spacer(modifier = Modifier.width(6.dp))
                Text("Đăng xuất", fontSize = 12.sp)
            }
        }

        Row(
            modifier = Modifier.fillMaxWidth(),
            horizontalArrangement = Arrangement.spacedBy(8.dp)
        ) {
            listOf(
                Triple(0, "Xếp Hạng", Icons.Filled.EmojiEvents),
                Triple(1, "Lịch Sử Gacha", Icons.Filled.History),
                Triple(2, "Án Lệ Tòa", Icons.Filled.Gavel)
            ).forEach { (idx, title, icon) ->
                FilterChip(
                    selected = activeTab == idx,
                    onClick = { activeTab = idx },
                    leadingIcon = { Icon(icon, contentDescription = null, modifier = Modifier.size(15.dp)) },
                    label = { Text(title, fontSize = 11.sp, maxLines = 1) },
                    modifier = Modifier
                        .weight(1f)
                        .testTag("hall_tab_$idx")
                )
            }
        }

        Box(modifier = Modifier.weight(1f).fillMaxWidth()) {
            when (activeTab) {
                0 -> LeaderboardList(
                    state = leaderboardState,
                    currentUserId = currentUserId
                )
                1 -> PullHistoryList(
                    state = pullHistoryState,
                    formatter = dateFormatter
                )
                else -> TrialsHistoryList(
                    state = trialsState,
                    formatter = dateFormatter
                )
            }
        }
    }
}

@Composable
private fun LeaderboardList(
    state: UiState<List<LeaderboardEntry>>,
    currentUserId: String
) {
    when (state) {
        UiState.Loading -> CenteredLoading("Đang tải Bảng Vàng Triệu Hồi Sư...")
        is UiState.Error -> CenteredError(state.message)
        is UiState.Success -> {
            if (state.data.isEmpty()) {
                CenteredEmpty("Chưa có Triệu Hồi Sư nào trên bảng xếp hạng.")
            } else {
                LazyColumn(
                    verticalArrangement = Arrangement.spacedBy(8.dp),
                    contentPadding = PaddingValues(bottom = 12.dp)
                ) {
                    itemsIndexed(state.data, key = { _, item -> item.id }) { idx, entry ->
                        val isMe = entry.userId == currentUserId
                        val sigCard = if (entry.signatureCardId > 0) WibuLawsRepo.cardById(entry.signatureCardId.toInt()) else null
                        Surface(
                            color = if (isMe) Color(0xFF142536) else Color(0xD90E1422),
                            border = BorderStroke(
                                if (isMe) 1.5.dp else 1.dp,
                                if (isMe) AmadeusColors.NeuralCyan else AmadeusColors.BorderMuted
                            ),
                            shape = RoundedCornerShape(12.dp),
                            modifier = Modifier.fillMaxWidth()
                        ) {
                            Row(
                                modifier = Modifier
                                    .fillMaxWidth()
                                    .padding(12.dp),
                                horizontalArrangement = Arrangement.SpaceBetween,
                                verticalAlignment = Alignment.CenterVertically
                            ) {
                                Row(
                                    verticalAlignment = Alignment.CenterVertically,
                                    horizontalArrangement = Arrangement.spacedBy(10.dp),
                                    modifier = Modifier.weight(1f)
                                ) {
                                    Text(
                                        text = "#${idx + 1}",
                                        fontFamily = JetBrainsMonoFont,
                                        fontWeight = FontWeight.Bold,
                                        fontSize = 15.sp,
                                        color = when (idx) {
                                            0 -> AmadeusColors.CyberAmber
                                            1 -> AmadeusColors.NeuralCyan
                                            2 -> AmadeusColors.ElectricMagenta
                                            else -> AmadeusColors.TextSecondary
                                        }
                                    )
                                    Column {
                                        Text(
                                            text = if (isMe) "${entry.displayName} (Bạn)" else entry.displayName,
                                            style = MaterialTheme.typography.titleMedium,
                                            fontSize = 14.sp,
                                            maxLines = 1,
                                            overflow = TextOverflow.Ellipsis
                                        )
                                        Text(
                                            text = "${entry.uniqueCards}/37 thẻ • ${entry.arenaWins} thắng tòa" +
                                                (sigCard?.let { " • [${it.rarity.label}] #${it.id}" } ?: ""),
                                            fontFamily = JetBrainsMonoFont,
                                            fontSize = 10.sp,
                                            color = AmadeusColors.TextSecondary,
                                            maxLines = 1,
                                            overflow = TextOverflow.Ellipsis
                                        )
                                    }
                                }
                                Text(
                                    text = "${entry.collectorPower} PWR",
                                    fontFamily = JetBrainsMonoFont,
                                    fontWeight = FontWeight.Bold,
                                    fontSize = 13.sp,
                                    color = AmadeusColors.NixieGlow
                                )
                            }
                        }
                    }
                }
            }
        }
    }
}

@Composable
private fun PullHistoryList(
    state: UiState<List<PullHistoryEntry>>,
    formatter: SimpleDateFormat
) {
    when (state) {
        UiState.Loading -> CenteredLoading("Đang tải nhật ký triệu hồi...")
        is UiState.Error -> CenteredError(state.message)
        is UiState.Success -> {
            if (state.data.isEmpty()) {
                CenteredEmpty("Bạn chưa triệu hồi lá bài nào. Hãy ghé Cổng Triệu Hồi!")
            } else {
                LazyColumn(
                    verticalArrangement = Arrangement.spacedBy(8.dp),
                    contentPadding = PaddingValues(bottom = 12.dp)
                ) {
                    items(state.data, key = { it.id }) { pull ->
                        val tsText = pull.createdAt?.toDate()?.let { formatter.format(it) } ?: "Mới đây"
                        Surface(
                            color = Color(0xD90E1422),
                            border = BorderStroke(1.dp, AmadeusColors.BorderMuted),
                            shape = RoundedCornerShape(12.dp),
                            modifier = Modifier.fillMaxWidth()
                        ) {
                            Row(
                                modifier = Modifier
                                    .fillMaxWidth()
                                    .padding(12.dp),
                                horizontalArrangement = Arrangement.SpaceBetween,
                                verticalAlignment = Alignment.CenterVertically
                            ) {
                                Column(modifier = Modifier.weight(1f)) {
                                    Row(
                                        horizontalArrangement = Arrangement.spacedBy(6.dp),
                                        verticalAlignment = Alignment.CenterVertically
                                    ) {
                                        Text(
                                            text = "[${pull.rarityLabel}] #${pull.cardId}",
                                            fontFamily = JetBrainsMonoFont,
                                            fontWeight = FontWeight.Bold,
                                            fontSize = 12.sp,
                                            color = AmadeusColors.NixieGlow
                                        )
                                        if (pull.firstDiscovery) {
                                            Text(
                                                text = "NEW",
                                                fontFamily = JetBrainsMonoFont,
                                                fontSize = 9.sp,
                                                color = Color.Black,
                                                modifier = Modifier
                                                    .clip(RoundedCornerShape(4.dp))
                                                    .background(AmadeusColors.NeuralCyan)
                                                    .padding(horizontal = 4.dp)
                                            )
                                        }
                                    }
                                    Text(
                                        text = pull.cardTopic,
                                        style = MaterialTheme.typography.titleMedium,
                                        fontSize = 13.sp,
                                        maxLines = 1,
                                        overflow = TextOverflow.Ellipsis
                                    )
                                }
                                Column(horizontalAlignment = Alignment.End) {
                                    Text(
                                        text = pull.bannerKey.uppercase(),
                                        fontFamily = JetBrainsMonoFont,
                                        fontSize = 10.sp,
                                        color = AmadeusColors.NeuralCyan
                                    )
                                    Text(
                                        text = tsText,
                                        fontFamily = JetBrainsMonoFont,
                                        fontSize = 10.sp,
                                        color = AmadeusColors.TextSecondary
                                    )
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}

@Composable
private fun TrialsHistoryList(
    state: UiState<List<TrialBattleRecord>>,
    formatter: SimpleDateFormat
) {
    when (state) {
        UiState.Loading -> CenteredLoading("Đang tải hồ sơ tòa án...")
        is UiState.Error -> CenteredError(state.message)
        is UiState.Success -> {
            if (state.data.isEmpty()) {
                CenteredEmpty("Chưa có phiên xét xử nào. Vào Đấu Trường để tranh tụng cùng AI!")
            } else {
                LazyColumn(
                    verticalArrangement = Arrangement.spacedBy(8.dp),
                    contentPadding = PaddingValues(bottom = 12.dp)
                ) {
                    items(state.data, key = { it.id }) { rec ->
                        val tsText = rec.createdAt?.toDate()?.let { formatter.format(it) } ?: "Mới đây"
                        val card = WibuLawsRepo.cardById(rec.playedCardId.toInt())
                        Surface(
                            color = Color(0xD90E1422),
                            border = BorderStroke(
                                1.dp,
                                if (rec.victory) AmadeusColors.StatusGood.copy(alpha = 0.55f) else AmadeusColors.BorderMuted
                            ),
                            shape = RoundedCornerShape(12.dp),
                            modifier = Modifier.fillMaxWidth()
                        ) {
                            Column(
                                modifier = Modifier.padding(12.dp),
                                verticalArrangement = Arrangement.spacedBy(4.dp)
                            ) {
                                Row(
                                    modifier = Modifier.fillMaxWidth(),
                                    horizontalArrangement = Arrangement.SpaceBetween
                                ) {
                                    Text(
                                        text = if (rec.victory) "THẮNG • ${rec.score}/100" else "BÁC ĐƠN • ${rec.score}/100",
                                        fontFamily = JetBrainsMonoFont,
                                        fontWeight = FontWeight.Bold,
                                        fontSize = 11.sp,
                                        color = if (rec.victory) AmadeusColors.StatusGood else AmadeusColors.StatusWarn
                                    )
                                    Text(
                                        text = "+${rec.tokensEarned} TOK • $tsText",
                                        fontFamily = JetBrainsMonoFont,
                                        fontSize = 10.sp,
                                        color = AmadeusColors.NixieGlow
                                    )
                                }
                                Text(
                                    text = "${rec.bossName} (Thẻ: ${card?.topic ?: "#${rec.playedCardId}"})",
                                    style = MaterialTheme.typography.titleMedium,
                                    fontSize = 13.sp
                                )
                                Text(
                                    text = rec.aiVerdict,
                                    style = MaterialTheme.typography.bodyMedium,
                                    fontSize = 12.sp,
                                    color = AmadeusColors.TextSecondary,
                                    maxLines = 3,
                                    overflow = TextOverflow.Ellipsis
                                )
                            }
                        }
                    }
                }
            }
        }
    }
}

@Composable
private fun CenteredLoading(msg: String) {
    Box(modifier = Modifier.fillMaxSize(), contentAlignment = Alignment.Center) {
        Column(horizontalAlignment = Alignment.CenterHorizontally, verticalArrangement = Arrangement.spacedBy(8.dp)) {
            CircularProgressIndicator(color = AmadeusColors.CyberAmber)
            Text(msg, style = MaterialTheme.typography.bodyMedium, color = AmadeusColors.TextSecondary)
        }
    }
}

@Composable
private fun CenteredError(msg: String) {
    Box(modifier = Modifier.fillMaxSize().padding(16.dp), contentAlignment = Alignment.Center) {
        Text(msg, style = MaterialTheme.typography.bodyMedium, color = AmadeusColors.StatusBad)
    }
}

@Composable
private fun CenteredEmpty(msg: String) {
    Box(modifier = Modifier.fillMaxSize().padding(16.dp), contentAlignment = Alignment.Center) {
        Text(msg, style = MaterialTheme.typography.bodyMedium, color = AmadeusColors.TextSecondary)
    }
}
