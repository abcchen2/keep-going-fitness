package com.keepgoing.elliptical.ui

import android.os.SystemClock
import androidx.compose.animation.core.LinearEasing
import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.tween
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.offset
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.ArrowBack
import androidx.compose.material.icons.filled.Bluetooth
import androidx.compose.material.icons.filled.Pause
import androidx.compose.material.icons.filled.PlayArrow
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.FilledTonalButton
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Slider
import androidx.compose.material3.SliderDefaults
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Rect
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.graphics.drawscope.clipPath
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.keepgoing.elliptical.R
import com.keepgoing.elliptical.model.ConnectionPhase
import com.keepgoing.elliptical.model.MachineError
import com.keepgoing.elliptical.model.MachineFamily
import com.keepgoing.elliptical.model.MachineState
import com.keepgoing.elliptical.model.WorkoutStats
import com.keepgoing.elliptical.model.WorkoutStatus
import com.keepgoing.elliptical.workout.WorkoutTracker
import kotlin.math.PI
import kotlin.math.roundToInt
import kotlin.math.sin

/**
 * Landscape workout screen: dark background, Bluetooth status and pause/end in
 * the top bar, big cadence on the left, resistance on the right, an animated
 * wave in the middle, target bars, and a bottom strip with resistance / time /
 * calories / heart rate. All original Compose drawing.
 */
@Composable
fun LandscapeWorkout(
    state: MachineState,
    stats: WorkoutStats,
    tracker: WorkoutTracker,
    targetMinutes: Int,
    targetRpm: Int,
    onTargetRpmChange: (Int) -> Unit,
    onSetResistance: (Int) -> Unit,
    onExit: () -> Unit,
) {
    val now = SystemClock.elapsedRealtime()
    val liveRpm = state.rpm?.takeIf { it > 0 && now - state.rpmUpdatedAt <= 5000 } ?: 0.0
    // The last heart rate stays 3 s without a new valid reading (grips drop single readings).
    val liveHr = state.heartRate?.takeIf { now - state.heartRateUpdatedAt <= 3000 }
    var adjusting by remember { mutableStateOf(false) }
    var showEndDialog by remember { mutableStateOf(false) }
    var showRpmTarget by remember { mutableStateOf(false) }
    val paused = stats.status == WorkoutStatus.PAUSED || stats.status == WorkoutStatus.AUTO_PAUSED
    val level = state.reportedResistance ?: state.targetResistance
    // Bikes, rowers and treadmills (spec multi-machine): the big number on the left is the
    // family's movement signal, and resistance is only offered where the app may set it.
    val family = state.family
    val controllable = state.resistanceControllable
    val liveMovement = when (family) {
        MachineFamily.ROWER -> state.strokeRate?.takeIf { it > 0 && now - state.strokeRateUpdatedAt <= 5000 } ?: 0.0
        MachineFamily.TREADMILL -> stats.speedKmh
        else -> liveRpm
    }
    val movementLabel = when (family) {
        MachineFamily.ROWER -> stringResource(R.string.metric_stroke_rate)
        MachineFamily.TREADMILL -> stringResource(R.string.metric_speed)
        else -> stringResource(R.string.metric_cadence)
    }
    val movementUnit = when (family) {
        MachineFamily.ROWER -> stringResource(R.string.unit_spm)
        MachineFamily.TREADMILL -> stringResource(R.string.unit_kmh)
        else -> "rpm"
    }

    Column(
        Modifier.fillMaxSize().background(SportBackground).padding(horizontal = 20.dp, vertical = 8.dp),
        verticalArrangement = Arrangement.SpaceBetween,
    ) {
        // Top bar: back | Bluetooth | pause | end.
        Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
            IconButton(onClick = onExit) {
                Icon(Icons.Filled.ArrowBack, contentDescription = null, tint = Color.White)
            }
            Row(
                Modifier.clickable(onClick = onExit).padding(8.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                Box(
                    Modifier.size(28.dp).background(
                        if (state.phase == ConnectionPhase.READY) SportGreen else Color(0xFFE53935),
                        CircleShape,
                    ),
                    contentAlignment = Alignment.Center,
                ) {
                    Icon(Icons.Filled.Bluetooth, contentDescription = null, tint = Color.White, modifier = Modifier.size(16.dp))
                }
                Spacer(Modifier.width(8.dp))
                Text(
                    if (state.phase == ConnectionPhase.READY) state.deviceName ?: stringResource(R.string.bt_connected)
                    else stringResource(R.string.bt_connect),
                    color = if (state.phase == ConnectionPhase.READY) Color.White else Color(0xFFFF8A80),
                    fontSize = 15.sp,
                )
            }
            Spacer(Modifier.weight(1f))
            if (paused) {
                Text(
                    if (stats.status == WorkoutStatus.AUTO_PAUSED) stringResource(R.string.workout_auto_paused_hint)
                    else stringResource(R.string.workout_paused),
                    color = SportYellow,
                    fontSize = 14.sp,
                    modifier = Modifier.padding(end = 12.dp),
                )
            }
            IconButton(
                onClick = {
                    when (stats.status) {
                        WorkoutStatus.RUNNING, WorkoutStatus.AUTO_PAUSED -> tracker.pause()
                        WorkoutStatus.PAUSED -> tracker.resume()
                        else -> {}
                    }
                },
                enabled = stats.status != WorkoutStatus.IDLE,
            ) {
                Icon(
                    if (stats.status == WorkoutStatus.PAUSED) Icons.Filled.PlayArrow else Icons.Filled.Pause,
                    contentDescription = null,
                    tint = Color.White,
                    modifier = Modifier.size(28.dp),
                )
            }
            TextButton(
                onClick = { showEndDialog = true },
                enabled = stats.status != WorkoutStatus.IDLE,
            ) {
                Text(stringResource(R.string.action_end), color = Color.White, fontSize = 16.sp)
            }
        }

        MachineNotices(state)

        // Middle: cadence | wave + target bars | resistance.
        Row(
            Modifier.fillMaxWidth().weight(1f),
            verticalAlignment = Alignment.CenterVertically,
        ) {
            Column(Modifier.weight(1f), horizontalAlignment = Alignment.CenterHorizontally) {
                Text(movementLabel, color = SportTextSecondary, fontSize = 16.sp)
                Text(
                    if (family == MachineFamily.TREADMILL) "%.1f".format(liveMovement) else "%.0f".format(liveMovement),
                    color = Color.White,
                    fontSize = 64.sp,
                    fontWeight = FontWeight.Bold,
                )
                Text(movementUnit, color = SportTextSecondary, fontSize = 16.sp)
            }
            Column(
                Modifier.weight(1.5f),
                horizontalAlignment = Alignment.CenterHorizontally,
            ) {
                WaveCurve(rpm = liveMovement, modifier = Modifier.size(210.dp))
                Spacer(Modifier.height(10.dp))
                if (family == MachineFamily.ELLIPTICAL || family == MachineFamily.BIKE || family == MachineFamily.UNKNOWN) TargetBar(
                    progress = (liveRpm / targetRpm).toFloat().coerceIn(0f, 1f),
                    caption = stringResource(R.string.workout_standard_rpm) + " $targetRpm rpm · " + "%.0f".format(liveRpm),
                    onClick = { showRpmTarget = true },
                    modifier = Modifier.fillMaxWidth(0.85f),
                )
                Spacer(Modifier.height(8.dp))
                if (controllable) TargetBar(
                    progress = (level / state.resistanceMax.toFloat()).coerceIn(0f, 1f),
                    caption = stringResource(R.string.card_resistance) + " $level / ${state.resistanceMax}",
                    onClick = { adjusting = !adjusting },
                    modifier = Modifier.fillMaxWidth(0.85f),
                )
            }
            if (controllable) {
                Column(
                    Modifier.weight(1f).clickable { adjusting = !adjusting },
                    horizontalAlignment = Alignment.CenterHorizontally,
                ) {
                    Text(stringResource(R.string.card_resistance), color = SportTextSecondary, fontSize = 16.sp)
                    Text(level.toString(), color = Color.White, fontSize = 64.sp, fontWeight = FontWeight.Bold)
                    Text(stringResource(R.string.hint_adjust_resistance), color = SportTextSecondary, fontSize = 13.sp)
                }
            } else if (family == MachineFamily.ROWER) {
                Column(Modifier.weight(1f), horizontalAlignment = Alignment.CenterHorizontally) {
                    Text(stringResource(R.string.metric_strokes), color = SportTextSecondary, fontSize = 16.sp)
                    Text(stats.strokes.toString(), color = Color.White, fontSize = 64.sp, fontWeight = FontWeight.Bold)
                    Text(stringResource(R.string.workout_rower_note), color = SportTextSecondary, fontSize = 13.sp, textAlign = TextAlign.Center)
                }
            } else {
                // Treadmills: read only, no control at all (spec multi-machine, req 1.6).
                Column(Modifier.weight(1f), horizontalAlignment = Alignment.CenterHorizontally) {
                    Text(stringResource(R.string.workout_read_only_title), color = SportYellow, fontSize = 16.sp, fontWeight = FontWeight.SemiBold, textAlign = TextAlign.Center)
                    Text(stringResource(R.string.workout_read_only), color = SportTextSecondary, fontSize = 13.sp, textAlign = TextAlign.Center)
                }
            }
        }

        // Resistance adjuster, shown when the resistance area is tapped.
        if (adjusting && controllable) {
            ResistanceAdjustRow(state = state, onSet = onSetResistance)
        }

        // Bottom strip: resistance | time | calories | heart rate.
        Row(
            Modifier.fillMaxWidth().background(Color.Black.copy(alpha = 0.35f), RoundedCornerShape(12.dp))
                .padding(vertical = 10.dp),
        ) {
            if (controllable) {
                BottomCell(
                    label = stringResource(R.string.card_resistance),
                    value = stringResource(R.string.workout_resistance_manual),
                    modifier = Modifier.weight(1f).clickable { adjusting = !adjusting },
                )
            } else {
                BottomCell(
                    label = stringResource(R.string.metric_distance),
                    value = formatDistance(stats.distanceM),
                    modifier = Modifier.weight(1f),
                )
            }
            BottomCell(
                label = stringResource(R.string.metric_time),
                value = formatDuration(stats.activeSec),
                sub = if (targetMinutes > 0) stringResource(R.string.workout_target_time, formatDuration(targetMinutes * 60)) else null,
                modifier = Modifier.weight(1f),
            )
            BottomCell(
                label = stringResource(R.string.metric_calories),
                value = "%.1f".format(stats.calories),
                sub = "kcal",
                modifier = Modifier.weight(1f),
            )
            BottomCell(
                label = stringResource(R.string.metric_heart_rate),
                value = liveHr?.toString() ?: "—",
                sub = if (liveHr != null) "bpm" else if (stats.status != WorkoutStatus.IDLE) stringResource(R.string.hint_hr_grip) else null,
                valueColor = if (liveHr != null) SportGreen else Color.White,
                modifier = Modifier.weight(1f),
            )
        }
    }

    if (showEndDialog) {
        AlertDialog(
            onDismissRequest = { showEndDialog = false },
            title = { Text(stringResource(R.string.workout_end_title)) },
            text = { Text(stringResource(R.string.workout_end_body)) },
            confirmButton = {
                TextButton(onClick = {
                    showEndDialog = false
                    tracker.finish()
                }) { Text(stringResource(R.string.action_end)) }
            },
            dismissButton = {
                TextButton(onClick = { showEndDialog = false }) { Text(stringResource(R.string.action_cancel)) }
            },
        )
    }
    if (showRpmTarget) {
        val options = listOf(40, 50, 60, 70, 80)
        AlertDialog(
            onDismissRequest = { showRpmTarget = false },
            title = { Text(stringResource(R.string.workout_standard_rpm)) },
            text = {
                Column {
                    options.forEach { rpm ->
                        RadioRow(
                            label = "$rpm rpm",
                            selected = targetRpm == rpm,
                        ) {
                            onTargetRpmChange(rpm)
                            showRpmTarget = false
                        }
                    }
                }
            },
            confirmButton = {},
            dismissButton = {
                TextButton(onClick = { showRpmTarget = false }) { Text(stringResource(R.string.action_cancel)) }
            },
        )
    }
}

@Composable
private fun BottomCell(
    label: String,
    value: String,
    modifier: Modifier,
    sub: String? = null,
    valueColor: Color = Color.White,
) {
    Column(modifier, horizontalAlignment = Alignment.CenterHorizontally) {
        Text(label, color = SportTextSecondary, fontSize = 14.sp)
        Text(value, color = valueColor, fontSize = 26.sp, fontWeight = FontWeight.Bold, textAlign = TextAlign.Center)
        if (sub != null) {
            Text(sub, color = SportTextSecondary, fontSize = 11.sp, textAlign = TextAlign.Center)
        }
    }
}

/** Gradient bar with a dot marking the current value. */
@Composable
private fun TargetBar(progress: Float, caption: String, onClick: () -> Unit, modifier: Modifier = Modifier) {
    Column(modifier.clickable(onClick = onClick), horizontalAlignment = Alignment.CenterHorizontally) {
        BoxWithConstraints(Modifier.fillMaxWidth().height(10.dp)) {
            Box(
                Modifier.fillMaxSize().background(Color.White.copy(alpha = 0.12f), RoundedCornerShape(5.dp)),
            )
            Box(
                Modifier.fillMaxWidth(progress).fillMaxHeight()
                    .background(
                        Brush.horizontalGradient(listOf(SportYellow, SportGreen)),
                        RoundedCornerShape(5.dp),
                    ),
            )
            Box(
                Modifier.align(Alignment.CenterStart)
                    .offset(x = (maxWidth * progress - 11.dp).coerceAtLeast(0.dp))
                    .size(22.dp)
                    .background(SportYellow, CircleShape),
            )
        }
        Spacer(Modifier.height(4.dp))
        Text(caption, color = SportTextSecondary, fontSize = 12.sp)
    }
}

/**
 * Animated wave inside a ring: the wave grows and quickens with cadence.
 * Pure Compose drawing.
 */
@Composable
private fun WaveCurve(rpm: Double, modifier: Modifier) {
    val transition = rememberInfiniteTransition(label = "wave")
    val phase by transition.animateFloat(
        initialValue = 0f,
        targetValue = (2 * PI).toFloat(),
        animationSpec = infiniteRepeatable(tween(2400, easing = LinearEasing), RepeatMode.Restart),
        label = "phase",
    )
    Canvas(modifier) {
        val cx = size.width / 2
        val cy = size.height / 2
        val rOuter = size.minDimension / 2
        val rInner = rOuter * 0.82f
        drawCircle(
            color = SportYellow.copy(alpha = 0.2f),
            radius = rOuter,
            center = Offset(cx, cy),
            style = Stroke(width = 8.dp.toPx()),
        )
        drawCircle(
            color = SportYellow,
            radius = rInner,
            center = Offset(cx, cy),
            style = Stroke(width = 6.dp.toPx()),
        )
        val ampPx = (6 + (rpm * 0.35).coerceAtMost(20.0)).dp.toPx()
        val path = Path()
        var first = true
        var x = cx - rInner
        while (x <= cx + rInner) {
            val y = cy + ampPx * sin(((x - cx) / rInner * 2 * PI).toFloat() + phase).toDouble().toFloat()
            if (first) {
                path.moveTo(x, y)
                first = false
            } else {
                path.lineTo(x, y)
            }
            x += 4.dp.toPx()
        }
        val clip = Path().apply {
            addOval(Rect(cx - rInner, cy - rInner, cx + rInner, cy + rInner))
        }
        clipPath(clip) {
            drawPath(
                path = path,
                color = Color(0x324ADE80),
                style = Stroke(width = 10.dp.toPx(), cap = androidx.compose.ui.graphics.StrokeCap.Round),
            )
        }
    }
}

@Composable
private fun ResistanceAdjustRow(state: MachineState, onSet: (Int) -> Unit) {
    val min = state.resistanceMin
    val max = state.resistanceMax.coerceAtLeast(min + 1)
    var slider by remember { mutableFloatStateOf(state.targetResistance.toFloat()) }
    LaunchedEffect(state.targetResistance) { slider = state.targetResistance.toFloat() }

    Row(verticalAlignment = Alignment.CenterVertically, modifier = Modifier.fillMaxWidth()) {
        FilledTonalButton(
            onClick = { onSet(state.targetResistance - 1) },
            modifier = Modifier.size(64.dp),
            shape = RoundedCornerShape(18.dp),
            enabled = state.targetResistance > min,
        ) { Text("−", fontSize = 32.sp) }
        Text(
            slider.roundToInt().toString(),
            color = SportYellow,
            fontSize = 36.sp,
            fontWeight = FontWeight.Bold,
            modifier = Modifier.width(64.dp),
            textAlign = TextAlign.Center,
        )
        Slider(
            value = slider.coerceIn(min.toFloat(), max.toFloat()),
            onValueChange = { slider = it },
            onValueChangeFinished = { onSet(slider.roundToInt()) },
            valueRange = min.toFloat()..max.toFloat(),
            steps = (max - min - 1).coerceAtLeast(0),
            colors = SliderDefaults.colors(
                thumbColor = SportYellow,
                activeTrackColor = SportYellow,
                inactiveTrackColor = SportYellow.copy(alpha = 0.3f),
            ),
            modifier = Modifier.weight(1f),
        )
        Button(
            onClick = { onSet(state.targetResistance + 1) },
            modifier = Modifier.size(64.dp),
            shape = RoundedCornerShape(18.dp),
            enabled = state.targetResistance < max,
        ) { Text("+", fontSize = 32.sp) }
    }
    Row(horizontalArrangement = Arrangement.spacedBy(6.dp), modifier = Modifier.fillMaxWidth()) {
        val presets = listOf(min, min + (max - min) / 4, min + (max - min) / 2, min + (max - min) * 3 / 4, max).distinct()
        presets.forEach { p ->
            OutlinedButton(
                onClick = { onSet(p) },
                modifier = Modifier.weight(1f),
            ) { Text("$p") }
        }
    }
}

/** Emergency stop, machine error codes and "not supported yet" data (spec multi-machine). */
@Composable
private fun MachineNotices(state: MachineState) {
    val text = when (val e = state.machineError) {
        MachineError.EmergencyStop -> stringResource(R.string.workout_emergency_stop)
        is MachineError.Code -> stringResource(R.string.workout_machine_error, e.code)
        null -> null
    }
    if (text != null) {
        Text(text, color = Color(0xFFFF8A80), fontSize = 14.sp, modifier = Modifier.fillMaxWidth(), textAlign = TextAlign.Center)
    }
    if (state.unsupportedData) {
        Text(stringResource(R.string.workout_unsupported), color = SportYellow, fontSize = 13.sp, modifier = Modifier.fillMaxWidth(), textAlign = TextAlign.Center)
    }
}
