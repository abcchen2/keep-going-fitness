package com.keepgoing.elliptical.ui

import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Color

/**
 * Palette from the owner's mockups: deep navy background, white text,
 * yellow accent, green only for connected/success states. All original
 * Compose code; no assets from any other app.
 */
val SportBackground = Color(0xFF141B2D)
val SportSurface = Color(0xFF232B3E)
val SportSurfaceVariant = Color(0xFF2E3850)
val SportYellow = Color(0xFFFFE155)
val SportGreen = Color(0xFF4ADE80)
val SportTextSecondary = Color(0x99FFFFFF)

private val colors = darkColorScheme(
    primary = SportYellow,
    onPrimary = SportBackground,
    primaryContainer = Color(0xFF3D3517),
    onPrimaryContainer = SportYellow,
    secondary = SportGreen,
    onSecondary = SportBackground,
    tertiary = SportYellow,
    background = SportBackground,
    onBackground = Color.White,
    surface = SportSurface,
    onSurface = Color.White,
    surfaceVariant = SportSurfaceVariant,
    onSurfaceVariant = SportTextSecondary,
    error = Color(0xFFEF5350),
    onError = Color.White,
)

@Composable
fun KeepGoingTheme(content: @Composable () -> Unit) {
    MaterialTheme(colorScheme = colors, content = content)
}
