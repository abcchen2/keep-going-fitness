package com.keepgoing.elliptical.ui

import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.Icon
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.keepgoing.elliptical.R
import com.keepgoing.elliptical.model.DataSource
import com.keepgoing.elliptical.model.MachineFamily
import com.keepgoing.elliptical.model.WorkoutStats

/**
 * Summary after "Hold to finish": total time, six averages and totals, the data source note,
 * then "Save record" / "Don't save". Workouts shorter than the minimum are never recorded,
 * so they only get "Done".
 */
@Composable
internal fun SummaryScreen(stats: WorkoutStats, minRecordSec: Int, onSave: () -> Unit, onDiscard: () -> Unit) {
    Column(Modifier.fillMaxSize().background(Palette.background).padding(horizontal = 20.dp)) {
        Column(
            Modifier.weight(1f).verticalScroll(rememberScrollState()),
            horizontalAlignment = Alignment.CenterHorizontally,
        ) {
            Spacer(Modifier.height(40.dp))
            Box(Modifier.size(64.dp).background(Palette.accent.copy(alpha = 0.15f), CircleShape), contentAlignment = Alignment.Center) {
                Icon(CheckIcon, contentDescription = null, tint = Palette.accent, modifier = Modifier.size(32.dp))
            }
            Spacer(Modifier.height(14.dp))
            Text(stringResource(R.string.summary_title), color = Palette.text, fontSize = 22.sp, fontWeight = FontWeight.SemiBold)
            Spacer(Modifier.height(28.dp))
            Text(stringResource(R.string.summary_total_time), color = Palette.textSecondary, fontSize = 14.sp)
            Text(
                formatDuration(stats.activeSec),
                color = Palette.text,
                fontSize = if (stats.activeSec >= 3600) 68.sp else 88.sp,
                fontWeight = FontWeight.Bold,
                style = TabularNumbers,
                maxLines = 1,
                softWrap = false,
            )
            Spacer(Modifier.height(24.dp))
            DarkCard { SummaryMetrics(stats) }
            Spacer(Modifier.height(14.dp))
            Hint(sourcesNote(stats), modifier = Modifier.fillMaxWidth(), textAlign = TextAlign.Center)
            if (!stats.recorded) {
                Spacer(Modifier.height(6.dp))
                Hint(
                    stringResource(R.string.summary_too_short, minRecordSec),
                    modifier = Modifier.fillMaxWidth(),
                    textAlign = TextAlign.Center,
                )
            }
            Spacer(Modifier.height(16.dp))
        }
        Column(Modifier.padding(vertical = 12.dp), verticalArrangement = Arrangement.spacedBy(4.dp)) {
            Button(
                onClick = onSave,
                modifier = Modifier.fillMaxWidth().height(60.dp),
                shape = ButtonShape,
                colors = ButtonDefaults.buttonColors(containerColor = Palette.accent, contentColor = Palette.onAccent),
            ) {
                Text(
                    stringResource(if (stats.recorded) R.string.action_save_record else R.string.action_done),
                    fontSize = 17.sp,
                    fontWeight = FontWeight.SemiBold,
                )
            }
            if (stats.recorded) {
                TextButton(onClick = onDiscard, modifier = Modifier.fillMaxWidth().heightIn(min = 48.dp)) {
                    Text(stringResource(R.string.action_discard), color = Palette.textSecondary, fontSize = 16.sp)
                }
            }
        }
    }
}

@Composable
private fun SummaryMetrics(stats: WorkoutStats) {
    val (distance, distanceUnit) = distanceParts(stats.distanceM)
    val totals = listOf(
        Triple(stringResource(R.string.metric_distance), distance.takeIf { stats.distanceSource != DataSource.NOT_REPORTED }, distanceUnit),
        Triple(
            stringResource(R.string.metric_calories),
            "%.1f".format(stats.calories).takeIf { stats.calorieSource != DataSource.NOT_REPORTED },
            stringResource(R.string.unit_kcal),
        ),
    )
    // Average movement signal and resistance per family (avg resistance only where the app sets it).
    val family = when (stats.family) {
        MachineFamily.ROWER -> listOf(
            Triple(stringResource(R.string.metric_avg_stroke_rate), "%.0f".format(stats.avgRpm), stringResource(R.string.unit_spm)),
            Triple(stringResource(R.string.metric_strokes), stats.strokes.toString(), null),
        )
        MachineFamily.TREADMILL -> listOf(
            Triple(stringResource(R.string.metric_avg_speed), "%.1f".format(stats.avgRpm), stringResource(R.string.unit_kmh)),
        )
        else -> listOf(
            Triple(stringResource(R.string.metric_avg_cadence), "%.0f".format(stats.avgRpm), stringResource(R.string.unit_rpm)),
            Triple(stringResource(R.string.metric_avg_resistance), "%.1f".format(stats.avgResistance), null),
        )
    }
    val heart = listOf(
        Triple(stringResource(R.string.metric_avg_hr), stats.avgHeartRate?.toString(), stringResource(R.string.unit_bpm)),
        Triple(stringResource(R.string.metric_max_hr), stats.maxHeartRate?.toString(), stringResource(R.string.unit_bpm)),
    )
    MetricGrid(totals + family + heart, columns = 2)
}

/** "Distance and calories: official formula" when both share a source, else both sources. */
@Composable
private fun sourcesNote(stats: WorkoutStats): String =
    if (stats.distanceSource == stats.calorieSource) {
        stringResource(R.string.summary_sources, stringResource(stats.distanceSource.labelRes))
    } else {
        stringResource(R.string.label_sources, stringResource(stats.distanceSource.labelRes), stringResource(stats.calorieSource.labelRes))
    }
