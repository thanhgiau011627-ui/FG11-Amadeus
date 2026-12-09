package com.example.ui.screens

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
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
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Balance
import androidx.compose.material.icons.filled.Gavel
import androidx.compose.material.icons.filled.SwapHoriz
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.FilterChip
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.example.AiJudgeUiState
import com.example.R
import com.example.SpriteFrameState
import com.example.ai.PersonaDefs
import com.example.data.GameCatalog
import com.example.data.LabMembersRepo
import com.example.data.PlayerProfile
import com.example.data.WibuLawCard
import com.example.data.WibuLawsRepo
import com.example.data.WibuTrialCase
import com.example.ui.components.AmadeusAvatarView
import com.example.ui.components.AmadeusWaveformCanvas
import com.example.ui.theme.AmadeusColors
import com.example.ui.theme.JetBrainsMonoFont

@Composable
fun ArenaScreen(
    profile: PlayerProfile,
    spriteFrame: SpriteFrameState,
    aiJudgeState: AiJudgeUiState,
    voiceLevel: Int,
    isSpeaking: Boolean,
    isMuted: Boolean,
    onSwitchPersona: (String) -> Unit,
    onLaunchTrial: (WibuTrialCase, WibuLawCard, String) -> Unit,
    onGoToSummon: () -> Unit,
    modifier: Modifier = Modifier
) {
    val ownedCards = remember(profile.ownedCounts) {
        WibuLawsRepo.cards.filter { profile.countOf(it.id) > 0 }
    }
    val deckCards = remember(profile.activeDeckIds, ownedCards) {
        val equipped = profile.activeDeckIds.mapNotNull { id -> ownedCards.firstOrNull { it.id.toLong() == id } }
        equipped.ifEmpty { ownedCards.take(3) }
    }

    var selectedCase by remember { mutableStateOf(GameCatalog.trialCases.first()) }
    var selectedCardId by remember(deckCards) { mutableStateOf(deckCards.firstOrNull()?.id) }
    var argumentText by remember { mutableStateOf("") }

    val activeCard = remember(selectedCardId, ownedCards) {
        ownedCards.firstOrNull { it.id == selectedCardId } ?: deckCards.firstOrNull()
    }
    val persona = PersonaDefs.byId(profile.activePersonaId)
    val challenger = LabMembersRepo.members.firstOrNull { it.id == selectedCase.challengerMemberId }
        ?: LabMembersRepo.members.first()
    val isThinking = aiJudgeState is AiJudgeUiState.Thinking || aiJudgeState is AiJudgeUiState.Streaming

    Box(
        modifier = modifier
            .fillMaxSize()
            .testTag("arena_screen")
    ) {
        Image(
            painter = painterResource(id = R.drawable.img_arena_bg_1796822232345),
            contentDescription = null,
            contentScale = ContentScale.Crop,
            modifier = Modifier
                .fillMaxSize()
                .alpha(0.30f)
        )

        Column(
            modifier = Modifier
                .widthIn(max = 660.dp)
                .fillMaxSize()
                .align(Alignment.Center)
                .verticalScroll(rememberScrollState())
                .padding(horizontal = 12.dp, vertical = 10.dp),
            verticalArrangement = Arrangement.spacedBy(10.dp)
        ) {
            // Judge Bench Card (Live Animated Persona + Streaming Verdict)
            Surface(
                color = Color(0xD90C1220),
                border = BorderStroke(1.dp, spriteFrame.mood.color.copy(alpha = 0.65f)),
                shape = RoundedCornerShape(14.dp),
                modifier = Modifier.fillMaxWidth()
            ) {
                Column(
                    modifier = Modifier.padding(12.dp),
                    verticalArrangement = Arrangement.spacedBy(8.dp)
                ) {
                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        horizontalArrangement = Arrangement.spacedBy(12.dp),
                        verticalAlignment = Alignment.CenterVertically
                    ) {
                        AmadeusAvatarView(
                            persona = persona,
                            mood = spriteFrame.mood,
                            eyeIndex = spriteFrame.eyeIndex,
                            mouthIndex = spriteFrame.mouthIndex,
                            muted = isMuted,
                            onTapAvatar = {
                                val nextId = if (persona.id == "kurisu") "frieren" else "kurisu"
                                onSwitchPersona(nextId)
                            },
                            modifier = Modifier.size(96.dp)
                        )
                        Column(
                            modifier = Modifier.weight(1f),
                            verticalArrangement = Arrangement.spacedBy(4.dp)
                        ) {
                            Row(
                                modifier = Modifier.fillMaxWidth(),
                                horizontalArrangement = Arrangement.SpaceBetween,
                                verticalAlignment = Alignment.CenterVertically
                            ) {
                                Text(
                                    text = "CHỦ TỌA: ${persona.label.uppercase()}",
                                    fontFamily = JetBrainsMonoFont,
                                    fontSize = 11.sp,
                                    fontWeight = FontWeight.Bold,
                                    color = spriteFrame.mood.color
                                )
                                OutlinedButton(
                                    onClick = {
                                        val nextId = if (persona.id == "kurisu") "frieren" else "kurisu"
                                        onSwitchPersona(nextId)
                                    },
                                    contentPadding = PaddingValues(horizontal = 8.dp, vertical = 0.dp),
                                    modifier = Modifier.height(28.dp).testTag("arena_switch_judge_btn")
                                ) {
                                    Icon(Icons.Filled.SwapHoriz, contentDescription = null, modifier = Modifier.size(14.dp))
                                    Text(" Đổi", fontSize = 10.sp)
                                }
                            }
                            Text(
                                text = persona.titleBadge,
                                fontFamily = JetBrainsMonoFont,
                                fontSize = 10.sp,
                                color = AmadeusColors.TextSecondary
                            )
                            AmadeusWaveformCanvas(
                                voiceLevel = voiceLevel,
                                activeColor = spriteFrame.mood.color,
                                isActiveWave = isSpeaking || isThinking,
                                modifier = Modifier.height(34.dp)
                            )
                        }
                    }

                    // Verdict Output Box
                    val verdictDisplay = when (aiJudgeState) {
                        AiJudgeUiState.Idle -> "Chọn một Vụ Án, xuất ra Thẻ Luật Wibu phù hợp và trình bày lập luận trước Tòa Án AI!"
                        AiJudgeUiState.Thinking -> "Chủ tọa đang tra cứu Giáo trình Chính quy Wibu học..."
                        is AiJudgeUiState.Streaming -> aiJudgeState.text
                        is AiJudgeUiState.VerdictReady -> aiJudgeState.text
                        is AiJudgeUiState.Error -> aiJudgeState.message
                    }
                    Column(
                        modifier = Modifier
                            .fillMaxWidth()
                            .clip(RoundedCornerShape(10.dp))
                            .background(Color(0xFF070B13))
                            .border(1.dp, AmadeusColors.BorderMuted, RoundedCornerShape(10.dp))
                            .padding(10.dp),
                        verticalArrangement = Arrangement.spacedBy(6.dp)
                    ) {
                        if (aiJudgeState is AiJudgeUiState.VerdictReady && aiJudgeState.score != null) {
                            val win = aiJudgeState.won == true
                            Row(
                                modifier = Modifier.fillMaxWidth(),
                                horizontalArrangement = Arrangement.SpaceBetween,
                                verticalAlignment = Alignment.CenterVertically
                            ) {
                                Text(
                                    text = if (win) "PHÁN QUYẾT: THẮNG KIỆN (${aiJudgeState.score}/100)"
                                    else "PHÁN QUYẾT: BÁC ĐƠN (${aiJudgeState.score}/100)",
                                    fontFamily = JetBrainsMonoFont,
                                    fontWeight = FontWeight.Bold,
                                    fontSize = 12.sp,
                                    color = if (win) AmadeusColors.StatusGood else AmadeusColors.StatusWarn
                                )
                                if (aiJudgeState.tokensEarned > 0L) {
                                    Text(
                                        text = "+${aiJudgeState.tokensEarned} TOK",
                                        fontFamily = JetBrainsMonoFont,
                                        fontWeight = FontWeight.Bold,
                                        fontSize = 12.sp,
                                        color = AmadeusColors.NixieGlow
                                    )
                                }
                            }
                        }
                        Text(
                            text = verdictDisplay,
                            style = MaterialTheme.typography.bodyMedium,
                            color = if (aiJudgeState is AiJudgeUiState.Error) AmadeusColors.StatusBad else AmadeusColors.TextPrimary
                        )
                    }
                }
            }

            // Trial Case Carousel
            Text(
                text = "CHỌN VỤ ÁN TRANH TỤNG (${profile.arenaWins} THẮNG)",
                fontFamily = JetBrainsMonoFont,
                fontSize = 11.sp,
                color = AmadeusColors.CyberAmber
            )
            LazyRow(
                horizontalArrangement = Arrangement.spacedBy(8.dp)
            ) {
                items(GameCatalog.trialCases, key = { it.id }) { c ->
                    val isSel = selectedCase.id == c.id
                    val member = LabMembersRepo.members.firstOrNull { it.id == c.challengerMemberId }
                        ?: LabMembersRepo.members.first()
                    Surface(
                        color = if (isSel) Color(0xFF1A2338) else Color(0xCC0D1320),
                        border = BorderStroke(
                            if (isSel) 1.5.dp else 1.dp,
                            if (isSel) c.preferredElement.color else AmadeusColors.BorderMuted
                        ),
                        shape = RoundedCornerShape(12.dp),
                        modifier = Modifier
                            .width(230.dp)
                            .clickable { selectedCase = c }
                            .testTag("arena_case_${c.id}")
                    ) {
                        Row(
                            modifier = Modifier.padding(10.dp),
                            horizontalArrangement = Arrangement.spacedBy(10.dp),
                            verticalAlignment = Alignment.CenterVertically
                        ) {
                            Image(
                                painter = painterResource(id = member.avatarRes),
                                contentDescription = member.fullName,
                                contentScale = ContentScale.Crop,
                                modifier = Modifier
                                    .size(44.dp)
                                    .clip(CircleShape)
                                    .border(1.5.dp, member.accentColor, CircleShape)
                            )
                            Column(modifier = Modifier.weight(1f)) {
                                Text(
                                    text = c.title,
                                    style = MaterialTheme.typography.titleMedium,
                                    fontSize = 12.sp,
                                    maxLines = 1,
                                    overflow = TextOverflow.Ellipsis
                                )
                                Text(
                                    text = "Khắc chế: ${c.preferredElement.key} • +${c.rewardTokens} TOK",
                                    fontFamily = JetBrainsMonoFont,
                                    fontSize = 10.sp,
                                    color = c.preferredElement.color
                                )
                            }
                        }
                    }
                }
            }

            // Active Dilemma Brief
            Surface(
                color = Color(0xCC0E1525),
                border = BorderStroke(1.dp, selectedCase.preferredElement.color.copy(alpha = 0.55f)),
                shape = RoundedCornerShape(12.dp),
                modifier = Modifier.fillMaxWidth()
            ) {
                Row(
                    modifier = Modifier.padding(12.dp),
                    horizontalArrangement = Arrangement.spacedBy(10.dp),
                    verticalAlignment = Alignment.Top
                ) {
                    Image(
                        painter = painterResource(id = challenger.avatarRes),
                        contentDescription = challenger.fullName,
                        contentScale = ContentScale.Crop,
                        modifier = Modifier
                            .size(48.dp)
                            .clip(RoundedCornerShape(10.dp))
                    )
                    Column(modifier = Modifier.weight(1f), verticalArrangement = Arrangement.spacedBy(4.dp)) {
                        Text(
                            text = "${challenger.codename} • ${selectedCase.title}",
                            style = MaterialTheme.typography.titleMedium,
                            fontSize = 13.sp,
                            color = challenger.accentColor
                        )
                        Text(
                            text = selectedCase.dilemmaPrompt,
                            style = MaterialTheme.typography.bodyMedium,
                            fontSize = 12.sp,
                            color = AmadeusColors.TextPrimary
                        )
                    }
                }
            }

            // Card Selection from Deck / Owned Collection
            if (ownedCards.isEmpty()) {
                Surface(
                    color = Color(0xCC181016),
                    border = BorderStroke(1.dp, AmadeusColors.CyberAmber),
                    shape = RoundedCornerShape(12.dp),
                    modifier = Modifier.fillMaxWidth()
                ) {
                    Column(
                        modifier = Modifier.padding(16.dp),
                        horizontalAlignment = Alignment.CenterHorizontally,
                        verticalArrangement = Arrangement.spacedBy(8.dp)
                    ) {
                        Icon(Icons.Filled.Balance, contentDescription = null, tint = AmadeusColors.CyberAmber)
                        Text(
                            text = "Bạn chưa sở hữu Lá Luật Wibu nào để ra tòa!",
                            style = MaterialTheme.typography.titleMedium,
                            fontSize = 14.sp
                        )
                        Button(onClick = onGoToSummon) {
                            Text("ĐI TRIỆU HỒI NGAY")
                        }
                    }
                }
            } else {
                Text(
                    text = "XUẤT THẺ LUẬT BIỆN HỘ (BỘ BÀI & KHO THẺ)",
                    fontFamily = JetBrainsMonoFont,
                    fontSize = 11.sp,
                    color = AmadeusColors.NeuralCyan
                )
                LazyRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    items(ownedCards, key = { it.id }) { card ->
                        val isPicked = activeCard?.id == card.id
                        val star = profile.starOf(card.id)
                        val matchBonus = card.element == selectedCase.preferredElement
                        Column(
                            modifier = Modifier
                                .width(156.dp)
                                .clip(RoundedCornerShape(12.dp))
                                .background(
                                    Brush.verticalGradient(
                                        listOf(
                                            card.rarity.mainColor.copy(alpha = if (isPicked) 0.34f else 0.14f),
                                            Color(0xFF0A101C)
                                        )
                                    )
                                )
                                .border(
                                    width = if (isPicked) 2.dp else 1.dp,
                                    color = if (isPicked) AmadeusColors.NeuralCyan else card.rarity.mainColor.copy(alpha = 0.6f),
                                    shape = RoundedCornerShape(12.dp)
                                )
                                .clickable { selectedCardId = card.id }
                                .padding(10.dp)
                                .testTag("arena_card_pick_${card.id}"),
                            verticalArrangement = Arrangement.spacedBy(4.dp)
                        ) {
                            Row(
                                modifier = Modifier.fillMaxWidth(),
                                horizontalArrangement = Arrangement.SpaceBetween
                            ) {
                                Text(
                                    text = "[${card.rarity.label}] #${card.id}",
                                    fontFamily = JetBrainsMonoFont,
                                    fontSize = 11.sp,
                                    fontWeight = FontWeight.Bold,
                                    color = card.rarity.coreColor
                                )
                                if (matchBonus) {
                                    Text(
                                        text = "+BONUS",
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
                                text = card.topic,
                                style = MaterialTheme.typography.titleMedium,
                                fontSize = 12.sp,
                                maxLines = 2,
                                overflow = TextOverflow.Ellipsis
                            )
                            Text(
                                text = "${star}★ • PWR ${card.powerAtStar(star)}",
                                fontFamily = JetBrainsMonoFont,
                                fontSize = 10.sp,
                                color = AmadeusColors.NixieGlow
                            )
                        }
                    }
                }

                // Quick Tactical Argument Chips
                LazyRow(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                    items(selectedCase.suggestedArguments) { suggestion ->
                        FilterChip(
                            selected = argumentText == suggestion,
                            onClick = { argumentText = suggestion },
                            label = {
                                Text(
                                    text = suggestion,
                                    maxLines = 1,
                                    overflow = TextOverflow.Ellipsis,
                                    fontSize = 11.sp
                                )
                            }
                        )
                    }
                }

                OutlinedTextField(
                    value = argumentText,
                    onValueChange = { if (it.length <= 280) argumentText = it },
                    label = { Text("Lời biện hộ thêm (tùy chọn)") },
                    placeholder = { Text("Ví dụ: Theo Điều 37, không thể lấy ảo tưởng thay kiểm chứng!") },
                    maxLines = 3,
                    modifier = Modifier
                        .fillMaxWidth()
                        .testTag("arena_argument_input")
                )

                Button(
                    onClick = {
                        activeCard?.let { card ->
                            onLaunchTrial(selectedCase, card, argumentText)
                        }
                    },
                    enabled = activeCard != null && !isThinking,
                    colors = ButtonDefaults.buttonColors(
                        containerColor = AmadeusColors.CyberAmber,
                        contentColor = Color.Black
                    ),
                    shape = RoundedCornerShape(12.dp),
                    modifier = Modifier
                        .fillMaxWidth()
                        .height(54.dp)
                        .testTag("arena_submit_trial_btn")
                ) {
                    if (isThinking) {
                        CircularProgressIndicator(modifier = Modifier.size(20.dp), color = Color.Black, strokeWidth = 2.5.dp)
                        Spacer(modifier = Modifier.width(8.dp))
                        Text("TÒA ÁN AI ĐANG XÉT XỬ...", fontWeight = FontWeight.Bold)
                    } else {
                        Icon(Icons.Filled.Gavel, contentDescription = null, modifier = Modifier.size(20.dp))
                        Spacer(modifier = Modifier.width(8.dp))
                        Text("XUẤT CHIÊU BIỆN HỘ // AI PHÁN QUYẾT", fontWeight = FontWeight.Bold)
                    }
                }
            }
        }
    }
}
