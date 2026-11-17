package com.keepgoing.elliptical.ui

import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.TextStyle

/** Colours from the app design spec ("椭圆机续命 App 界面设计说明"); one green accent on dark surfaces. */
object Palette {
    val background = Color(0xFF0E1210)
    val card = Color(0xFF171D19)
    /** Background of the − / + buttons and empty resistance segments. */
    val control = Color(0xFF26302A)
    val outline = Color(0xFF2F3A33)
    val text = Color(0xFFF2F5F3)
    val textSecondary = Color(0xFF9AA59E)
    val accent = Color(0xFF4CD07D)
    val onAccent = Color(0xFF05200F)
    val warning = Color(0xFFF2B84B)
    val error = Color(0xFFF2685C)
}

/** Tabular figures, so timers and counters do not shift while they change. */
val TabularNumbers = TextStyle(fontFeatureSettings = "tnum")

private val colors = darkColorScheme(
    primary = Palette.accent,
    onPrimary = Palette.onAccent,
    primaryContainer = Palette.control,
    onPrimaryContainer = Palette.accent,
    secondary = Palette.accent,
    onSecondary = Palette.onAccent,
    secondaryContainer = Palette.control,
    onSecondaryContainer = Palette.text,
    background = Palette.background,
    onBackground = Palette.text,
    surface = Palette.card,
    onSurface = Palette.text,
    surfaceVariant = Palette.control,
    onSurfaceVariant = Palette.textSecondary,
    surfaceContainer = Palette.card,
    surfaceContainerHigh = Palette.card,
    surfaceContainerHighest = Palette.control,
    outline = Palette.outline,
    outlineVariant = Palette.outline,
    error = Palette.error,
    onError = Palette.onAccent,
)

@Composable
fun KeepGoingTheme(content: @Composable () -> Unit) {
    MaterialTheme(colorScheme = colors, content = content)
}
