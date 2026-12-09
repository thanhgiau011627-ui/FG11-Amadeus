package com.example.ui.screens

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.statusBarsPadding
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.AutoAwesome
import androidx.compose.material.icons.filled.Balance
import androidx.compose.material.icons.filled.MergeType
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.testTag
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.credentials.CredentialManager
import com.example.R
import com.example.ai.AmadeusEyes
import com.example.ai.AmadeusMood
import com.example.ai.AmadeusMouths
import com.example.ai.PersonaDefs
import com.example.auth.GoogleSignInButton
import com.example.auth.attemptAutoSignIn
import com.example.ui.components.AmadeusAvatarView
import com.example.ui.theme.AmadeusColors
import com.example.ui.theme.JetBrainsMonoFont
import kotlinx.coroutines.delay
import kotlinx.coroutines.isActive

@Composable
fun AuthScreen(
    onAuthSuccess: () -> Unit
) {
    val context = LocalContext.current
    val scope = rememberCoroutineScope()
    val credentialManager = remember(context) { CredentialManager.create(context) }

    var errorMsg by remember { mutableStateOf<String?>(null) }
    var eyeIdx by remember { mutableStateOf(AmadeusEyes.CALM_OPEN) }

    LaunchedEffect(Unit) {
        attemptAutoSignIn(
            context = context,
            credentialManager = credentialManager,
            onAuthSuccess = onAuthSuccess,
            onUnauthenticated = {},
            scope = scope
        )
    }

    LaunchedEffect(Unit) {
        while (isActive) {
            delay(2800L)
            eyeIdx = AmadeusEyes.CLOSED
            delay(110L)
            eyeIdx = AmadeusEyes.CALM_OPEN
        }
    }

    Box(
        modifier = Modifier
            .fillMaxSize()
            .background(AmadeusColors.BgVoid)
            .testTag("auth_screen")
    ) {
        Image(
            painter = painterResource(id = R.drawable.img_gacha_altar_bg_1796822232983),
            contentDescription = null,
            contentScale = ContentScale.Crop,
            modifier = Modifier
                .fillMaxSize()
                .alpha(0.45f)
        )

        Box(
            modifier = Modifier
                .fillMaxSize()
                .background(
                    Brush.verticalGradient(
                        listOf(
                            Color(0xB805070D),
                            Color(0x6605070D),
                            Color(0xEA05070D)
                        )
                    )
                )
        )

        Column(
            modifier = Modifier
                .widthIn(max = 520.dp)
                .fillMaxSize()
                .align(Alignment.Center)
                .statusBarsPadding()
                .navigationBarsPadding()
                .padding(horizontal = 24.dp, vertical = 20.dp),
            horizontalAlignment = Alignment.CenterHorizontally,
            verticalArrangement = Arrangement.SpaceBetween
        ) {
            Column(
                horizontalAlignment = Alignment.CenterHorizontally,
                verticalArrangement = Arrangement.spacedBy(8.dp)
            ) {
                Text(
                    text = "WORLDLINE // 1.048596%",
                    fontFamily = JetBrainsMonoFont,
                    fontSize = 11.sp,
                    color = AmadeusColors.NeuralCyan
                )
                Text(
                    text = "WIBU LAWS",
                    style = MaterialTheme.typography.displayLarge,
                    color = AmadeusColors.CyberAmber,
                    textAlign = TextAlign.Center
                )
                Text(
                    text = "AMADEUS DECREE SUMMONER",
                    fontFamily = JetBrainsMonoFont,
                    fontSize = 12.sp,
                    letterSpacing = 2.sp,
                    color = AmadeusColors.TextPrimary,
                    textAlign = TextAlign.Center
                )
            }

            AmadeusAvatarView(
                persona = PersonaDefs.byId("kurisu"),
                mood = AmadeusMood.CALM,
                eyeIndex = eyeIdx,
                mouthIndex = AmadeusMouths.SMILE_S,
                muted = false,
                onTapAvatar = {},
                modifier = Modifier.size(164.dp)
            )

            Surface(
                color = Color(0xCC0D1322),
                border = BorderStroke(1.dp, AmadeusColors.BorderMuted),
                shape = RoundedCornerShape(18.dp),
                modifier = Modifier.fillMaxWidth()
            ) {
                Column(
                    modifier = Modifier.padding(18.dp),
                    verticalArrangement = Arrangement.spacedBy(12.dp)
                ) {
                    FeatureRow(
                        icon = Icons.Filled.AutoAwesome,
                        title = "Triệu Hồi 37 Thẻ Luật Wibu (N → UR)",
                        subtitle = "Pity bảo hiểm 30 lượt, Banner Rate-Up mỗi ngày & Dung Hợp 3→1.",
                        tint = AmadeusColors.CyberAmber
                    )
                    FeatureRow(
                        icon = Icons.Filled.Balance,
                        title = "Đấu Trường Phán Quyết AI Tối Cao",
                        subtitle = "Lập Bộ Bài 3 Lá để Kurisu hoặc Frieren trực tiếp chấm điểm biện hộ.",
                        tint = AmadeusColors.NeuralCyan
                    )
                    FeatureRow(
                        icon = Icons.Filled.MergeType,
                        title = "Thức Tỉnh Sao & Bảng Vàng Cloud",
                        subtitle = "Đồng bộ bộ sưu tập, xếp hạng lực chiến & phần thưởng điểm danh qua Google.",
                        tint = AmadeusColors.ElectricMagenta
                    )

                    if (!errorMsg.isNullOrBlank()) {
                        Text(
                            text = errorMsg!!,
                            style = MaterialTheme.typography.bodyMedium,
                            color = AmadeusColors.StatusBad,
                            modifier = Modifier
                                .fillMaxWidth()
                                .clip(RoundedCornerShape(8.dp))
                                .background(Color(0x28EF4444))
                                .border(1.dp, AmadeusColors.StatusBad.copy(alpha = 0.6f), RoundedCornerShape(8.dp))
                                .padding(10.dp)
                        )
                    }

                    Spacer(modifier = Modifier.height(2.dp))

                    GoogleSignInButton(
                        onAuthSuccess = {
                            errorMsg = null
                            onAuthSuccess()
                        },
                        onAuthError = { msg -> errorMsg = msg }
                    )
                }
            }
        }
    }
}

@Composable
private fun FeatureRow(
    icon: ImageVector,
    title: String,
    subtitle: String,
    tint: Color
) {
    Row(
        verticalAlignment = Alignment.Top,
        horizontalArrangement = Arrangement.spacedBy(12.dp)
    ) {
        Box(
            modifier = Modifier
                .size(34.dp)
                .clip(RoundedCornerShape(9.dp))
                .background(tint.copy(alpha = 0.16f))
                .border(1.dp, tint.copy(alpha = 0.5f), RoundedCornerShape(9.dp)),
            contentAlignment = Alignment.Center
        ) {
            Icon(icon, contentDescription = null, tint = tint, modifier = Modifier.size(18.dp))
        }
        Column {
            Text(
                text = title,
                style = MaterialTheme.typography.titleMedium,
                fontSize = 14.sp,
                color = AmadeusColors.TextPrimary
            )
            Text(
                text = subtitle,
                style = MaterialTheme.typography.bodyMedium,
                fontSize = 12.sp,
                color = AmadeusColors.TextSecondary
            )
        }
    }
}
