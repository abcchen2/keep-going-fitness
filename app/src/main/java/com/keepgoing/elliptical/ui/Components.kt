package com.keepgoing.elliptical.ui

import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.SolidColor
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.StrokeJoin
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.graphics.vector.path
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.keepgoing.elliptical.R
import com.keepgoing.elliptical.model.ConnectionPhase

/** Corner radius of cards and buttons (design: 20–24). */
internal val CardShape = RoundedCornerShape(24.dp)
internal val ButtonShape = RoundedCornerShape(20.dp)

/** Dark card used by every screen. */
@Composable
internal fun DarkCard(
    modifier: Modifier = Modifier,
    padding: Dp = 20.dp,
    content: @Composable ColumnScope.() -> Unit,
) {
    Column(
        modifier
            .fillMaxWidth()
            .background(Palette.card, CardShape)
            .padding(padding),
        verticalArrangement = Arrangement.spacedBy(8.dp),
        content = content,
    )
}

/** Card with a title, used by the Settings and History tabs. */
@Composable
internal fun SectionCard(title: String, content: @Composable ColumnScope.() -> Unit) {
    DarkCard(padding = 16.dp) {
        Text(title, fontWeight = FontWeight.SemiBold, fontSize = 16.sp, color = Palette.text)
        content()
    }
}

@Composable
internal fun PhaseDot(phase: ConnectionPhase, size: Dp = 10.dp) {
    val color = when (phase) {
        ConnectionPhase.READY -> Palette.accent
        ConnectionPhase.IDLE -> Palette.textSecondary
        else -> Palette.warning
    }
    Box(Modifier.size(size).background(color, CircleShape))
}

@Composable
internal fun Hint(
    text: String,
    modifier: Modifier = Modifier,
    color: Color = Palette.textSecondary,
    textAlign: TextAlign? = null,
) {
    Text(text, color = color, fontSize = 13.sp, lineHeight = 18.sp, textAlign = textAlign, modifier = modifier)
}

/**
 * One number with its label and unit (design: metric numbers 32). A missing value shows "—"
 * in the secondary colour, like the heart rate without a sensor.
 */
@Composable
internal fun MetricCell(label: String, value: String?, unit: String?, modifier: Modifier = Modifier) {
    Column(modifier, horizontalAlignment = Alignment.CenterHorizontally) {
        Text(label, color = Palette.textSecondary, fontSize = 13.sp, maxLines = 1, overflow = TextOverflow.Ellipsis)
        Row(verticalAlignment = Alignment.Bottom) {
            Text(
                value ?: "—",
                color = if (value == null) Palette.textSecondary else Palette.text,
                fontSize = 32.sp,
                fontWeight = FontWeight.SemiBold,
                style = TabularNumbers,
                maxLines = 1,
                softWrap = false,
            )
            if (value != null && unit != null) {
                Spacer(Modifier.width(3.dp))
                Text(
                    unit,
                    color = Palette.textSecondary,
                    fontSize = 13.sp,
                    maxLines = 1,
                    softWrap = false,
                    modifier = Modifier.padding(bottom = 6.dp),
                )
            }
        }
    }
}

/** Six metrics as rows of [columns] cells. */
@Composable
internal fun MetricGrid(cells: List<Triple<String, String?, String?>>, columns: Int) {
    Column(verticalArrangement = Arrangement.spacedBy(18.dp)) {
        cells.chunked(columns).forEach { row ->
            Row(Modifier.fillMaxWidth()) {
                row.forEach { (label, value, unit) -> MetricCell(label, value, unit, Modifier.weight(1f)) }
                repeat(columns - row.size) { Spacer(Modifier.weight(1f)) }
            }
        }
    }
}

internal fun formatDuration(sec: Int): String =
    if (sec >= 3600) "%d:%02d:%02d".format(sec / 3600, sec % 3600 / 60, sec % 60) else "%02d:%02d".format(sec / 60, sec % 60)

/** Distance as a combined string, for the history list. */
@Composable
internal fun formatDistance(m: Double): String =
    if (m >= 1000) stringResource(R.string.unit_km, m / 1000) else stringResource(R.string.unit_m, m)

/** Distance split into number and unit, for [MetricCell]. */
@Composable
internal fun distanceParts(m: Double): Pair<String, String> =
    if (m >= 1000) "%.2f".format(m / 1000) to stringResource(R.string.unit_kilometer)
    else "%.0f".format(m) to stringResource(R.string.unit_meter)

/** Bluetooth rune as a line icon (24 grid, stroke 2), so no icon library is needed. */
internal val BluetoothIcon: ImageVector by lazy {
    ImageVector.Builder("Bluetooth", 24.dp, 24.dp, 24f, 24f).apply {
        path(
            stroke = SolidColor(Color.Black),
            strokeLineWidth = 2f,
            strokeLineCap = StrokeCap.Round,
            strokeLineJoin = StrokeJoin.Round,
        ) {
            moveTo(7f, 7f)
            lineTo(17f, 17f)
            lineTo(12f, 22f)
            lineTo(12f, 2f)
            lineTo(17f, 7f)
            lineTo(7f, 17f)
        }
    }.build()
}

/** Check mark as a line icon (24 grid, stroke 2). */
internal val CheckIcon: ImageVector by lazy {
    ImageVector.Builder("Check", 24.dp, 24.dp, 24f, 24f).apply {
        path(
            stroke = SolidColor(Color.Black),
            strokeLineWidth = 2f,
            strokeLineCap = StrokeCap.Round,
            strokeLineJoin = StrokeJoin.Round,
        ) {
            moveTo(5f, 12.5f)
            lineTo(10f, 17.5f)
            lineTo(19f, 7f)
        }
    }.build()
}
