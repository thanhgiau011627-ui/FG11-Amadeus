package com.example.ui.screens

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.Image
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
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.CheckCircle
import androidx.compose.material.icons.filled.EmojiEvents
import androidx.compose.material.icons.filled.Lock
import androidx.compose.material.icons.filled.Palette
import androidx.compose.material.icons.filled.Person
import androidx.compose.material.icons.filled.Quiz
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.FilterChip
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.example.R
import com.example.ai.PersonaDefs
import com.example.data.GameCatalog
import com.example.data.PlayerProfile
import com.example.data.SteinsGateVolumeData
import com.example.data.WibuLawsRepo
import com.example.data.WibuQuestDef
import com.example.data.WibuRarity
import com.example.ui.theme.AmadeusColors
import com.example.ui.theme.JetBrainsMonoFont

@Composable
fun QuestsVaultScreen(
    profile: PlayerProfile,
    quizIdx: Int,
    isBusy: Boolean,
    onClaimQuest: (WibuQuestDef) -> Unit,
    onSubmitQuizAnswer: (Boolean) -> Unit,
    onUnlockThemeWithSr: (String) -> Unit,
    onSelectWallpaper: (String) -> Unit,
    onSelectPersona: (String) -> Unit,
    onUpdateNickname: (String) -> Unit,
    modifier: Modifier = Modifier
) {
    var activeTab by remember { mutableIntStateOf(0) }
    var nickInput by remember(profile.displayName) { mutableStateOf(profile.displayName) }

    val srCount = remember(profile.ownedCounts) {
        WibuLawsRepo.cardsByRarity(WibuRarity.SR).sumOf { profile.countOf(it.id) }
    }

    Column(
        modifier = modifier
            .widthIn(max = 680.dp)
            .fillMaxSize()
            .verticalScroll(rememberScrollState())
            .padding(horizontal = 12.dp, vertical = 10.dp)
            .testTag("quests_vault_screen"),
        verticalArrangement = Arrangement.spacedBy(10.dp)
    ) {
        Row(
            modifier = Modifier.fillMaxWidth(),
            horizontalArrangement = Arrangement.spacedBy(8.dp)
        ) {
            listOf(
                Triple(0, "Nhiệm Vụ", Icons.Filled.EmojiEvents),
                Triple(1, "Đố Vui Lore", Icons.Filled.Quiz),
                Triple(2, "Kho Daru", Icons.Filled.Palette)
            ).forEach { (idx, label, icon) ->
                FilterChip(
                    selected = activeTab == idx,
                    onClick = { activeTab = idx },
                    leadingIcon = { Icon(icon, contentDescription = null, modifier = Modifier.size(16.dp)) },
                    label = { Text(label, fontSize = 12.sp) },
                    modifier = Modifier
                        .weight(1f)
                        .testTag("bounty_tab_$idx")
                )
            }
        }

        when (activeTab) {
            0 -> {
                Text(
                    text = "NHIỆM VỤ & PHẦN THƯỞNG (${profile.claimedQuestIds.size}/${GameCatalog.quests.size})",
                    fontFamily = JetBrainsMonoFont,
                    fontSize = 11.sp,
                    color = AmadeusColors.CyberAmber
                )
                GameCatalog.quests.forEach { quest ->
                    val claimed = profile.claimedQuestIds.contains(quest.id)
                    val ready = quest.isUnlocked(profile) && !claimed
                    Surface(
                        color = Color(0xD90E1422),
                        border = BorderStroke(
                            1.dp,
                            when {
                                ready -> AmadeusColors.NeuralCyan
                                claimed -> AmadeusColors.StatusGood.copy(alpha = 0.45f)
                                else -> AmadeusColors.BorderMuted
                            }
                        ),
                        shape = RoundedCornerShape(14.dp),
                        modifier = Modifier.fillMaxWidth()
                    ) {
                        Row(
                            modifier = Modifier
                                .fillMaxWidth()
                                .padding(12.dp),
                            horizontalArrangement = Arrangement.SpaceBetween,
                            verticalAlignment = Alignment.CenterVertically
                        ) {
                            Column(
                                modifier = Modifier.weight(1f),
                                verticalArrangement = Arrangement.spacedBy(4.dp)
                            ) {
                                Text(
                                    text = quest.title,
                                    style = MaterialTheme.typography.titleMedium,
                                    fontSize = 14.sp,
                                    color = AmadeusColors.TextPrimary
                                )
                                Text(
                                    text = quest.description,
                                    style = MaterialTheme.typography.bodyMedium,
                                    fontSize = 12.sp,
                                    color = AmadeusColors.TextSecondary
                                )
                                Row(horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                                    Text(
                                        text = "Tiến độ: ${quest.progressText(profile)}",
                                        fontFamily = JetBrainsMonoFont,
                                        fontSize = 11.sp,
                                        color = if (ready || claimed) AmadeusColors.NeuralCyan else AmadeusColors.TextSecondary
                                    )
                                    Text(
                                        text = "+${quest.rewardTokens} TOK • +${quest.rewardShards}S",
                                        fontFamily = JetBrainsMonoFont,
                                        fontSize = 11.sp,
                                        color = AmadeusColors.NixieGlow
                                    )
                                }
                            }
                            Spacer(modifier = Modifier.width(8.dp))
                            when {
                                claimed -> {
                                    Icon(
                                        imageVector = Icons.Filled.CheckCircle,
                                        contentDescription = "Claimed",
                                        tint = AmadeusColors.StatusGood,
                                        modifier = Modifier.size(28.dp)
                                    )
                                }
                                ready -> {
                                    Button(
                                        onClick = { onClaimQuest(quest) },
                                        enabled = !isBusy,
                                        colors = ButtonDefaults.buttonColors(
                                            containerColor = AmadeusColors.NeuralCyan,
                                            contentColor = Color.Black
                                        ),
                                        modifier = Modifier.testTag("claim_quest_${quest.id}")
                                    ) {
                                        Text("NHẬN", fontWeight = FontWeight.Bold)
                                    }
                                }
                                else -> {
                                    OutlinedButton(onClick = {}, enabled = false) {
                                        Icon(Icons.Filled.Lock, contentDescription = null, modifier = Modifier.size(14.dp))
                                        Text(" CHƯA ĐỦ", fontSize = 11.sp)
                                    }
                                }
                            }
                        }
                    }
                }
            }

            1 -> {
                val question = SteinsGateVolumeData.questions[quizIdx % SteinsGateVolumeData.questions.size]
                Surface(
                    color = Color(0xD90E1422),
                    border = BorderStroke(1.dp, AmadeusColors.NeuralCyan.copy(alpha = 0.55f)),
                    shape = RoundedCornerShape(16.dp),
                    modifier = Modifier.fillMaxWidth()
                ) {
                    Column(
                        modifier = Modifier.padding(16.dp),
                        verticalArrangement = Arrangement.spacedBy(12.dp)
                    ) {
                        Row(
                            modifier = Modifier.fillMaxWidth(),
                            horizontalArrangement = Arrangement.SpaceBetween,
                            verticalAlignment = Alignment.CenterVertically
                        ) {
                            Text(
                                text = "STEINS;GATE ARCHIVE QUIZ",
                                fontFamily = JetBrainsMonoFont,
                                fontSize = 12.sp,
                                fontWeight = FontWeight.Bold,
                                color = AmadeusColors.NeuralCyan
                            )
                            Text(
                                text = "+140 TOK / ĐÚNG",
                                fontFamily = JetBrainsMonoFont,
                                fontSize = 11.sp,
                                color = AmadeusColors.NixieGlow
                            )
                        }
                        Text(
                            text = question.questionFormula.label,
                            fontFamily = JetBrainsMonoFont,
                            fontSize = 10.sp,
                            color = AmadeusColors.TextSecondary
                        )
                        Text(
                            text = question.question,
                            style = MaterialTheme.typography.titleMedium,
                            fontSize = 16.sp,
                            color = AmadeusColors.TextPrimary
                        )

                        Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                            question.options.forEachIndexed { idx, opt ->
                                OutlinedButton(
                                    onClick = { onSubmitQuizAnswer(opt.isCorrect) },
                                    shape = RoundedCornerShape(12.dp),
                                    modifier = Modifier
                                        .fillMaxWidth()
                                        .height(50.dp)
                                        .testTag("quiz_option_$idx")
                                ) {
                                    Text(
                                        text = opt.text,
                                        color = AmadeusColors.TextPrimary,
                                        modifier = Modifier.fillMaxWidth()
                                    )
                                }
                            }
                        }
                    }
                }
            }

            else -> {
                // Nickname editor
                Surface(
                    color = Color(0xD90E1422),
                    border = BorderStroke(1.dp, AmadeusColors.BorderMuted),
                    shape = RoundedCornerShape(14.dp),
                    modifier = Modifier.fillMaxWidth()
                ) {
                    Column(
                        modifier = Modifier.padding(14.dp),
                        verticalArrangement = Arrangement.spacedBy(8.dp)
                    ) {
                        Row(
                            verticalAlignment = Alignment.CenterVertically,
                            horizontalArrangement = Arrangement.spacedBy(6.dp)
                        ) {
                            Icon(Icons.Filled.Person, contentDescription = null, tint = AmadeusColors.CyberAmber, modifier = Modifier.size(18.dp))
                            Text("DANH HIỆU TRIỆU HỒI SƯ", fontFamily = JetBrainsMonoFont, fontSize = 11.sp, color = AmadeusColors.CyberAmber)
                        }
                        Row(
                            horizontalArrangement = Arrangement.spacedBy(8.dp),
                            verticalAlignment = Alignment.CenterVertically
                        ) {
                            OutlinedTextField(
                                value = nickInput,
                                onValueChange = { if (it.length <= 28) nickInput = it },
                                singleLine = true,
                                label = { Text("Nickname") },
                                modifier = Modifier
                                    .weight(1f)
                                    .testTag("nickname_input")
                            )
                            Button(
                                onClick = {
                                    val clean = nickInput.trim()
                                    if (clean.isNotEmpty()) onUpdateNickname(clean)
                                },
                                enabled = nickInput.trim().isNotEmpty(),
                                modifier = Modifier
                                    .height(52.dp)
                                    .testTag("save_nickname_btn")
                            ) {
                                Text("LƯU")
                            }
                        }
                    }
                }

                // AI Judge Persona Selector
                Surface(
                    color = Color(0xD90E1422),
                    border = BorderStroke(1.dp, AmadeusColors.BorderMuted),
                    shape = RoundedCornerShape(14.dp),
                    modifier = Modifier.fillMaxWidth()
                ) {
                    Column(
                        modifier = Modifier.padding(14.dp),
                        verticalArrangement = Arrangement.spacedBy(8.dp)
                    ) {
                        Text(
                            text = "GIÁM KHẢO TÒA ÁN AI MẶC ĐỊNH",
                            fontFamily = JetBrainsMonoFont,
                            fontSize = 11.sp,
                            color = AmadeusColors.NeuralCyan
                        )
                        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                            PersonaDefs.personas.forEach { persona ->
                                val active = profile.activePersonaId == persona.id
                                FilterChip(
                                    selected = active,
                                    onClick = { onSelectPersona(persona.id) },
                                    label = { Text(persona.label) },
                                    modifier = Modifier
                                        .weight(1f)
                                        .testTag("vault_persona_${persona.id}")
                                )
                            }
                        }
                    }
                }

                // Daru's Secret Vault Wallpapers
                Surface(
                    color = Color(0xD90E1422),
                    border = BorderStroke(1.dp, AmadeusColors.ElectricMagenta.copy(alpha = 0.5f)),
                    shape = RoundedCornerShape(14.dp),
                    modifier = Modifier.fillMaxWidth()
                ) {
                    Column(
                        modifier = Modifier.padding(14.dp),
                        verticalArrangement = Arrangement.spacedBy(10.dp)
                    ) {
                        Text(
                            text = "KHO MẬT CỦA DARU (ĐỔI 1 THẺ SR LẤY NỀN ĐỘC QUYỀN • ĐANG CÓ $srCount SR)",
                            fontFamily = JetBrainsMonoFont,
                            fontSize = 11.sp,
                            color = AmadeusColors.ElectricMagenta
                        )

                        VaultWallpaperTile(
                            id = "default",
                            title = "Amadeus Neural Dark",
                            previewRes = R.drawable.img_gacha_altar_bg_1796822232983,
                            unlocked = true,
                            equipped = profile.wallpaperId == "default",
                            canTrade = false,
                            onEquip = { onSelectWallpaper("default") },
                            onTrade = {}
                        )
                        VaultWallpaperTile(
                            id = "cosmic",
                            title = "Cosmic Deep Space",
                            previewRes = R.drawable.wall_cosmic_space,
                            unlocked = profile.unlockedWallpapers.contains("cosmic"),
                            equipped = profile.wallpaperId == "cosmic",
                            canTrade = srCount > 0 && !isBusy,
                            onEquip = { onSelectWallpaper("cosmic") },
                            onTrade = { onUnlockThemeWithSr("cosmic") }
                        )
                        VaultWallpaperTile(
                            id = "ahri",
                            title = "Nine-Tails Neon Vault",
                            previewRes = R.drawable.wall_ahri_10,
                            unlocked = profile.unlockedWallpapers.contains("ahri"),
                            equipped = profile.wallpaperId == "ahri",
                            canTrade = srCount > 0 && !isBusy,
                            onEquip = { onSelectWallpaper("ahri") },
                            onTrade = { onUnlockThemeWithSr("ahri") }
                        )
                    }
                }
            }
        }
    }
}

@Composable
private fun VaultWallpaperTile(
    id: String,
    title: String,
    previewRes: Int,
    unlocked: Boolean,
    equipped: Boolean,
    canTrade: Boolean,
    onEquip: () -> Unit,
    onTrade: () -> Unit
) {
    Row(
        modifier = Modifier
            .fillMaxWidth()
            .clip(RoundedCornerShape(12.dp))
            .background(Color(0xFF0A0F1A))
            .border(
                1.dp,
                if (equipped) AmadeusColors.NeuralCyan else AmadeusColors.BorderMuted,
                RoundedCornerShape(12.dp)
            )
            .clickable(enabled = unlocked, onClick = onEquip)
            .padding(10.dp),
        horizontalArrangement = Arrangement.spacedBy(10.dp),
        verticalAlignment = Alignment.CenterVertically
    ) {
        Image(
            painter = painterResource(id = previewRes),
            contentDescription = title,
            contentScale = ContentScale.Crop,
            modifier = Modifier
                .size(52.dp)
                .clip(RoundedCornerShape(8.dp))
        )
        Column(modifier = Modifier.weight(1f)) {
            Text(title, style = MaterialTheme.typography.titleMedium, fontSize = 13.sp)
            Text(
                text = when {
                    equipped -> "Đang trang bị"
                    unlocked -> "Đã mở khóa • Chạm để dùng"
                    else -> "Giá: 1 Thẻ SR ngẫu nhiên"
                },
                fontFamily = JetBrainsMonoFont,
                fontSize = 11.sp,
                color = if (equipped) AmadeusColors.NeuralCyan else AmadeusColors.TextSecondary
            )
        }
        if (unlocked) {
            OutlinedButton(
                onClick = onEquip,
                enabled = !equipped,
                modifier = Modifier.testTag("equip_wall_$id")
            ) {
                Text(if (equipped) "ĐANG DÙNG" else "DÙNG", fontSize = 11.sp)
            }
        } else {
            Button(
                onClick = onTrade,
                enabled = canTrade,
                colors = ButtonDefaults.buttonColors(containerColor = AmadeusColors.ElectricMagenta),
                modifier = Modifier.testTag("unlock_wall_$id")
            ) {
                Text("ĐỔI 1 SR", fontSize = 11.sp, fontWeight = FontWeight.Bold)
            }
        }
    }
}
