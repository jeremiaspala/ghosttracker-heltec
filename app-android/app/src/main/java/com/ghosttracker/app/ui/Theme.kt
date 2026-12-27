package com.ghosttracker.app.ui

import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Shapes
import androidx.compose.material3.Typography
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp

// Paleta "ghost" — terminal/cyber, oscura, limpia.
object Ghost {
    val Bg            = Color(0xFF0A0E14)   // fondo casi negro azulado
    val Surface       = Color(0xFF121820)
    val SurfaceHi     = Color(0xFF1A2230)   // cards elevadas
    val Outline       = Color(0xFF263040)
    val Green         = Color(0xFF3DDC84)   // acento primario
    val GreenDim      = Color(0xFF15311F)
    val Cyan          = Color(0xFF38BDF8)
    val Violet        = Color(0xFFA78BFA)
    val Amber         = Color(0xFFFBBF24)
    val Red           = Color(0xFFFB7185)
    val RedDim        = Color(0xFF3A1620)
    val Ink           = Color(0xFFE6EDF3)
    val InkDim        = Color(0xFF8B97A6)
}

private val DarkColors = darkColorScheme(
    primary            = Ghost.Green,
    onPrimary          = Color(0xFF04200F),
    primaryContainer   = Ghost.GreenDim,
    onPrimaryContainer = Ghost.Green,
    secondary          = Ghost.Cyan,
    onSecondary        = Color(0xFF031722),
    secondaryContainer = Color(0xFF0E2A3A),
    onSecondaryContainer = Ghost.Cyan,
    tertiary           = Ghost.Violet,
    onTertiary         = Color(0xFF1A1030),
    background         = Ghost.Bg,
    onBackground       = Ghost.Ink,
    surface            = Ghost.Surface,
    onSurface          = Ghost.Ink,
    surfaceVariant     = Ghost.SurfaceHi,
    onSurfaceVariant   = Ghost.InkDim,
    surfaceContainer   = Ghost.SurfaceHi,
    surfaceContainerHigh = Color(0xFF202A3A),
    outline            = Ghost.Outline,
    outlineVariant     = Color(0xFF1C2532),
    error              = Ghost.Red,
    onError            = Color(0xFF2A0710),
    errorContainer     = Ghost.RedDim,
    onErrorContainer   = Ghost.Red,
)

private val GhostShapes = Shapes(
    extraSmall = RoundedCornerShape(8.dp),
    small      = RoundedCornerShape(12.dp),
    medium     = RoundedCornerShape(16.dp),
    large      = RoundedCornerShape(22.dp),
    extraLarge = RoundedCornerShape(28.dp),
)

private val GhostType = Typography(
    headlineSmall = TextStyle(fontWeight = FontWeight.Bold, fontSize = 24.sp, letterSpacing = (-0.2).sp),
    titleLarge    = TextStyle(fontWeight = FontWeight.Bold, fontSize = 20.sp),
    titleMedium   = TextStyle(fontWeight = FontWeight.SemiBold, fontSize = 16.sp),
    bodyMedium    = TextStyle(fontSize = 14.sp, lineHeight = 20.sp),
    bodySmall     = TextStyle(fontSize = 12.sp, lineHeight = 17.sp, color = Ghost.InkDim),
    labelLarge    = TextStyle(fontWeight = FontWeight.SemiBold, fontSize = 14.sp),
    labelSmall    = TextStyle(fontFamily = FontFamily.Monospace, fontSize = 11.sp, letterSpacing = 0.4.sp),
)

@Composable
fun GhostTrackerTheme(content: @Composable () -> Unit) {
    // App siempre en modo oscuro (herramienta de campo).
    MaterialTheme(
        colorScheme = DarkColors,
        typography = GhostType,
        shapes = GhostShapes,
        content = content
    )
}
