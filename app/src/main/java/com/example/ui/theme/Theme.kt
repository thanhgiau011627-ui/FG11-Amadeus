package com.example.ui.theme

import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Typography
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.Font
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.sp
import com.example.R

object AmadeusColors {
    val BgVoid = Color(0xFF05070D)
    val PanelDark = Color(0xFF0E1420)
    val PanelGlass = Color(0xCC0D131F)
    val BorderMuted = Color(0xFF233044)
    val CyberAmber = Color(0xFFFF8C1A)
    val NixieGlow = Color(0xFFFFAA33)
    val NeuralCyan = Color(0xFF00FFCC)
    val HoloBlue = Color(0xFF3B82F6)
    val ElectricMagenta = Color(0xFFFF3377)
    val TextPrimary = Color(0xFFF3F6FA)
    val TextSecondary = Color(0xFF93A1B8)
    val StatusGood = Color(0xFF22C55E)
    val StatusWarn = Color(0xFFF59E0B)
    val StatusBad = Color(0xFFEF4444)
}

val OrbitronFont = FontFamily(Font(R.font.orbitron, FontWeight.Bold))
val JetBrainsMonoFont = FontFamily(Font(R.font.jetbrains_mono, FontWeight.Normal))
val SpaceGroteskFont = FontFamily(Font(R.font.space_grotesk, FontWeight.Medium))

private val AmadeusColorScheme = darkColorScheme(
    primary = AmadeusColors.CyberAmber,
    onPrimary = Color(0xFF1A0D00),
    primaryContainer = Color(0xFF3A1D00),
    onPrimaryContainer = AmadeusColors.NixieGlow,
    secondary = AmadeusColors.NeuralCyan,
    onSecondary = Color(0xFF00211A),
    secondaryContainer = Color(0xFF00382D),
    onSecondaryContainer = Color(0xFF88FFE4),
    tertiary = AmadeusColors.ElectricMagenta,
    onTertiary = Color(0xFF2A0010),
    background = AmadeusColors.BgVoid,
    onBackground = AmadeusColors.TextPrimary,
    surface = AmadeusColors.PanelDark,
    onSurface = AmadeusColors.TextPrimary,
    surfaceVariant = Color(0xFF151D2B),
    onSurfaceVariant = AmadeusColors.TextSecondary,
    outline = AmadeusColors.BorderMuted,
    error = AmadeusColors.StatusBad,
    onError = Color.White
)

private val AmadeusTypography = Typography(
    displayLarge = TextStyle(
        fontFamily = OrbitronFont,
        fontWeight = FontWeight.Bold,
        fontSize = 36.sp,
        letterSpacing = 2.sp
    ),
    headlineSmall = TextStyle(
        fontFamily = OrbitronFont,
        fontWeight = FontWeight.SemiBold,
        fontSize = 18.sp,
        letterSpacing = 1.sp
    ),
    titleMedium = TextStyle(
        fontFamily = SpaceGroteskFont,
        fontWeight = FontWeight.SemiBold,
        fontSize = 16.sp
    ),
    bodyLarge = TextStyle(
        fontFamily = SpaceGroteskFont,
        fontWeight = FontWeight.Normal,
        fontSize = 15.sp,
        lineHeight = 21.sp
    ),
    bodyMedium = TextStyle(
        fontFamily = SpaceGroteskFont,
        fontWeight = FontWeight.Normal,
        fontSize = 13.sp,
        lineHeight = 18.sp
    ),
    labelMedium = TextStyle(
        fontFamily = JetBrainsMonoFont,
        fontWeight = FontWeight.Medium,
        fontSize = 12.sp,
        letterSpacing = 0.6.sp
    ),
    labelSmall = TextStyle(
        fontFamily = JetBrainsMonoFont,
        fontWeight = FontWeight.Normal,
        fontSize = 10.sp,
        letterSpacing = 0.5.sp
    )
)

@Composable
fun AmadeusOSTheme(content: @Composable () -> Unit) {
    MaterialTheme(
        colorScheme = AmadeusColorScheme,
        typography = AmadeusTypography,
        content = content
    )
}
