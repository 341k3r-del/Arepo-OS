package com.esp32phonelink.ui.theme

import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Color

private val DarkColorScheme = darkColorScheme(
    primary = Color(0xFF39A9FF),
    onPrimary = Color(0xFF001B2A),
    secondary = Color(0xFF54E38E),
    tertiary = Color(0xFFFFC857),
    background = Color(0xFF07111D),
    onBackground = Color(0xFFE7F2FF),
    surface = Color(0xFF101E2D),
    onSurface = Color(0xFFE7F2FF),
    surfaceVariant = Color(0xFF172A3D),
    onSurfaceVariant = Color(0xFFB7CCE2),
    outline = Color(0xFF38536D)
)

@Composable
fun ESP32PhoneLinkTheme(
    content: @Composable () -> Unit
) {
    MaterialTheme(
        colorScheme = DarkColorScheme,
        typography = Typography,
        content = content
    )
}
