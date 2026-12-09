package com.example.ui.components

import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.spring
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
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.statusBarsPadding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.VolumeOff
import androidx.compose.material.icons.automirrored.filled.VolumeUp
import androidx.compose.material.icons.filled.AutoAwesome
import androidx.compose.material.icons.filled.Bolt
import androidx.compose.material.icons.filled.Diamond
import androidx.compose.material.icons.filled.Lock
import androidx.compose.material.icons.filled.Star
import androidx.compose.material.icons.filled.Style
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.example.R
import com.example.data.PlayerProfile
import com.example.data.WibuLawCard
import com.example.ui.theme.AmadeusColors
import com.example.ui.theme.JetBrainsMonoFont

@Composable
fun GameHudHeader(
    profile: PlayerProfile,
    isMuted: Boolean,
    onToggleMute: () -> Unit,
    modifier: Modifier = Modifier
) {
    Surface(
        color = Color(0xD90A101C),
        border = BorderStroke(1.dp, AmadeusColors.BorderMuted),
        modifier = modifier
            .fillMaxWidth()
            .statusBarsPadding()
            .padding(horizontal = 12.dp, vertical = 6.dp),
        shape = RoundedCornerShape(14.dp)
    ) {
        Row(
            modifier = Modifier
                .fillMaxWidth()
                .padding(horizontal = 12.dp, vertical = 8.dp),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.SpaceBetween
        ) {
            Column(modifier = Modifier.weight(1f)) {
                Text(
                    text = profile.displayName,
                    style = MaterialTheme.typography.titleMedium,
                    color = AmadeusColors.TextPrimary,
                    maxLines = 1,
                    overflow = TextOverflow.Ellipsis
                )
                Row(
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.spacedBy(8.dp)
                ) {
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Icon(
                            imageVector = Icons.Filled.Bolt,
                            contentDescription = "Power",
                            tint = AmadeusColors.CyberAmber,
                            modifier = Modifier.size(13.dp)
                        )
                        Text(
                            text = "${profile.collectorPower} PWR",
                            fontFamily = JetBrainsMonoFont,
                            fontSize = 11.sp,
                            color = AmadeusColors.CyberAmber
                        )
                    }
                    Text(
                        text = "${profile.uniqueCardsCount}/37",
                        fontFamily = JetBrainsMonoFont,
                        fontSize = 11.sp,
                        color = AmadeusColors.NeuralCyan
                    )
                }
            }

            Row(
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.spacedBy(6.dp)
            ) {
                CurrencyPill(
                    icon = Icons.Filled.AutoAwesome,
                    label = "${profile.tokens}",
                    accent = AmadeusColors.NixieGlow,
                    tag = "hud_tokens"
                )
                CurrencyPill(
                    icon = Icons.Filled.Diamond,
                    label = "${profile.shards}",
                    accent = AmadeusColors.NeuralCyan,
                    tag = "hud_shards"
                )
                IconButton(
                    onClick = onToggleMute,
                    modifier = Modifier
                        .size(40.dp)
                        .testTag("hud_mute_button")
                ) {
                    Icon(
                        imageVector = if (isMuted) Icons.AutoMirrored.Filled.VolumeOff else Icons.AutoMirrored.Filled.VolumeUp,
                        contentDescription = if (isMuted) "Unmute Judge Voice" else "Mute Judge Voice",
                        tint = if (isMuted) AmadeusColors.StatusBad else AmadeusColors.NeuralCyan,
                        modifier = Modifier.size(20.dp)
                    )
                }
            }
        }
    }
}

@Composable
private fun CurrencyPill(
    icon: androidx.compose.ui.graphics.vector.ImageVector,
    label: String,
    accent: Color,
    tag: String
) {
    Row(
        modifier = Modifier
            .clip(RoundedCornerShape(20.dp))
            .background(Color(0xFF131C2D))
            .border(1.dp, accent.copy(alpha = 0.45f), RoundedCornerShape(20.dp))
            .padding(horizontal = 8.dp, vertical = 4.dp)
            .testTag(tag),
        verticalAlignment = Alignment.CenterVertically,
        horizontalArrangement = Arrangement.spacedBy(4.dp)
    ) {
        Icon(icon, contentDescription = null, tint = accent, modifier = Modifier.size(13.dp))
        Text(
            text = label,
            fontFamily = JetBrainsMonoFont,
            fontSize = 11.sp,
            fontWeight = FontWeight.Bold,
            color = accent
        )
    }
}

@Composable
fun WibuTradingCardView(
    card: WibuLawCard,
    ownedCount: Int,
    starLevel: Int,
    inDeck: Boolean,
    onClick: () -> Unit,
    modifier: Modifier = Modifier
) {
    val unlocked = ownedCount > 0
    val borderColor = if (unlocked) card.rarity.mainColor else AmadeusColors.BorderMuted
    val bgBrush = if (unlocked) {
        Brush.verticalGradient(
            listOf(
                card.rarity.mainColor.copy(alpha = 0.20f),
                Color(0xFF0D1422),
                card.element.color.copy(alpha = 0.14f)
            )
        )
    } else {
        Brush.verticalGradient(listOf(Color(0xFF080B12), Color(0xFF0B101A)))
    }

    Box(
        modifier = modifier
            .clip(RoundedCornerShape(14.dp))
            .background(bgBrush)
            .border(if (inDeck) 2.dp else 1.2.dp, if (inDeck) AmadeusColors.NeuralCyan else borderColor.copy(alpha = 0.8f), RoundedCornerShape(14.dp))
            .clickable(onClick = onClick)
            .padding(10.dp)
            .testTag("wibu_card_tile_${card.id}")
    ) {
        Column(verticalArrangement = Arrangement.spacedBy(6.dp)) {
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                Box(
                    modifier = Modifier
                        .clip(RoundedCornerShape(6.dp))
                        .background(card.rarity.mainColor.copy(alpha = if (unlocked) 0.25f else 0.1f))
                        .border(1.dp, card.rarity.mainColor.copy(alpha = if (unlocked) 0.9f else 0.35f), RoundedCornerShape(6.dp))
                        .padding(horizontal = 6.dp, vertical = 2.dp)
                ) {
                    Text(
                        text = card.rarity.label,
                        fontFamily = JetBrainsMonoFont,
                        fontSize = 11.sp,
                        fontWeight = FontWeight.Bold,
                        color = if (unlocked) card.rarity.coreColor else AmadeusColors.TextSecondary
                    )
                }

                Text(
                    text = if (unlocked) "x$ownedCount" else "LOCKED",
                    fontFamily = JetBrainsMonoFont,
                    fontSize = 10.sp,
                    color = if (unlocked) AmadeusColors.TextPrimary else AmadeusColors.TextSecondary
                )
            }

            Row(
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.spacedBy(4.dp)
            ) {
                Box(
                    modifier = Modifier
                        .size(7.dp)
                        .clip(CircleShape)
                        .background(card.element.color)
                )
                Text(
                    text = "#${card.id} • ${card.element.key}",
                    fontFamily = JetBrainsMonoFont,
                    fontSize = 10.sp,
                    color = card.element.color
                )
            }

            Text(
                text = card.topic,
                style = MaterialTheme.typography.titleMedium,
                fontSize = 13.sp,
                lineHeight = 17.sp,
                color = if (unlocked) AmadeusColors.TextPrimary else AmadeusColors.TextSecondary,
                maxLines = 2,
                overflow = TextOverflow.Ellipsis,
                modifier = Modifier.height(34.dp)
            )

            Text(
                text = if (unlocked) card.rule else "Triệu hồi hoặc Dung Hợp để mở khóa đạo luật này.",
                style = MaterialTheme.typography.bodyMedium,
                fontSize = 11.sp,
                lineHeight = 15.sp,
                color = AmadeusColors.TextSecondary,
                maxLines = 2,
                overflow = TextOverflow.Ellipsis,
                modifier = Modifier.height(30.dp)
            )

            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.SpaceBetween,
                verticalAlignment = Alignment.CenterVertically
            ) {
                if (unlocked) {
                    Row(horizontalArrangement = Arrangement.spacedBy(1.dp)) {
                        repeat(5) { idx ->
                            Icon(
                                imageVector = Icons.Filled.Star,
                                contentDescription = null,
                                tint = if (idx < starLevel) AmadeusColors.NixieGlow else Color(0xFF283247),
                                modifier = Modifier.size(12.dp)
                            )
                        }
                    }
                    Text(
                        text = if (inDeck) "DECK" else "${card.powerAtStar(starLevel)}",
                        fontFamily = JetBrainsMonoFont,
                        fontSize = 10.sp,
                        fontWeight = FontWeight.Bold,
                        color = if (inDeck) AmadeusColors.NeuralCyan else card.rarity.coreColor
                    )
                } else {
                    Icon(
                        imageVector = Icons.Filled.Lock,
                        contentDescription = "Locked",
                        tint = AmadeusColors.TextSecondary,
                        modifier = Modifier.size(13.dp)
                    )
                    Text(
                        text = "PWR ${card.powerAtStar(1)}",
                        fontFamily = JetBrainsMonoFont,
                        fontSize = 10.sp,
                        color = AmadeusColors.TextSecondary
                    )
                }
            }
        }
    }
}

@Composable
fun FlippablePullCard(
    card: WibuLawCard,
    firstDiscovery: Boolean,
    shardsGranted: Int,
    flipped: Boolean,
    onFlip: () -> Unit,
    modifier: Modifier = Modifier
) {
    val rotation by animateFloatAsState(
        targetValue = if (flipped) 0f else 180f,
        animationSpec = spring(dampingRatio = 0.72f, stiffness = 260f),
        label = "cardFlip"
    )
    val showFront = rotation < 90f

    Box(
        modifier = modifier
            .aspectRatio(0.74f)
            .graphicsLayer {
                rotationY = rotation
                cameraDistance = 12f * density
            }
            .clip(RoundedCornerShape(12.dp))
            .border(
                width = 1.8.dp,
                color = if (showFront) card.rarity.mainColor else AmadeusColors.CyberAmber.copy(alpha = 0.7f),
                shape = RoundedCornerShape(12.dp)
            )
            .clickable(onClick = onFlip)
    ) {
        if (!showFront) {
            Image(
                painter = painterResource(id = R.drawable.img_card_back_1796822233355),
                contentDescription = "Mystery Wibu Law Card Back",
                contentScale = ContentScale.Crop,
                modifier = Modifier.fillMaxSize()
            )
        } else {
            Column(
                modifier = Modifier
                    .fillMaxSize()
                    .background(
                        Brush.verticalGradient(
                            listOf(card.rarity.mainColor.copy(alpha = 0.30f), Color(0xFF0A0F1A))
                        )
                    )
                    .padding(8.dp),
                verticalArrangement = Arrangement.SpaceBetween
            ) {
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    horizontalArrangement = Arrangement.SpaceBetween,
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    Text(
                        text = card.rarity.label,
                        fontFamily = JetBrainsMonoFont,
                        fontWeight = FontWeight.Bold,
                        fontSize = 13.sp,
                        color = card.rarity.coreColor
                    )
                    if (firstDiscovery) {
                        Text(
                            text = "NEW!",
                            fontFamily = JetBrainsMonoFont,
                            fontWeight = FontWeight.Bold,
                            fontSize = 10.sp,
                            color = Color.Black,
                            modifier = Modifier
                                .clip(RoundedCornerShape(4.dp))
                                .background(AmadeusColors.NixieGlow)
                                .padding(horizontal = 4.dp, vertical = 1.dp)
                        )
                    } else if (shardsGranted > 0) {
                        Text(
                            text = "+${shardsGranted}S",
                            fontFamily = JetBrainsMonoFont,
                            fontSize = 10.sp,
                            color = AmadeusColors.NeuralCyan
                        )
                    }
                }

                Column(verticalArrangement = Arrangement.spacedBy(3.dp)) {
                    Text(
                        text = "#${card.id} ${card.element.key}",
                        fontFamily = JetBrainsMonoFont,
                        fontSize = 9.sp,
                        color = card.element.color
                    )
                    Text(
                        text = card.topic,
                        style = MaterialTheme.typography.bodyMedium,
                        fontWeight = FontWeight.Bold,
                        fontSize = 11.sp,
                        lineHeight = 14.sp,
                        color = AmadeusColors.TextPrimary,
                        maxLines = 3,
                        overflow = TextOverflow.Ellipsis
                    )
                }

                Text(
                    text = card.rule,
                    fontSize = 9.sp,
                    lineHeight = 12.sp,
                    color = AmadeusColors.TextSecondary,
                    maxLines = 2,
                    overflow = TextOverflow.Ellipsis,
                    textAlign = TextAlign.Start
                )
            }
        }
    }
}
