package com.keepgoing.elliptical.ui

import androidx.compose.animation.core.Animatable
import androidx.compose.animation.core.LinearEasing
import androidx.compose.animation.core.tween
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.gestures.detectHorizontalDragGestures
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.outlined.Info
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.Icon
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Switch
import androidx.compose.material3.SwitchDefaults
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.rememberUpdatedState
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.alpha
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.hapticfeedback.HapticFeedbackType
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalHapticFeedback
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.onLongClick
import androidx.compose.ui.semantics.role
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.keepgoing.elliptical.R
import com.keepgoing.elliptical.model.ConnectionPhase
import com.keepgoing.elliptical.model.DataSource
import com.keepgoing.elliptical.model.MachineError
import com.keepgoing.elliptical.model.MachineFamily
import com.keepgoing.elliptical.model.MachineState
import com.keepgoing.elliptical.model.ProtocolKind
import com.keepgoing.elliptical.model.WorkoutStats
import com.keepgoing.elliptical.model.WorkoutStatus
import com.keepgoing.elliptical.protocol.ResistanceTables
import com.keepgoing.elliptical.workout.WorkoutTracker
import kotlinx.coroutines.launch

/** How long "Hold to finish" has to be held. */
private const val HOLD_TO_FINISH_MS = 1200

/**
 * Workout page while connected: session bar, timer, six metrics, resistance card and the
 * pause / hold-to-finish buttons. No tab bar (design: "运动页不显示标签栏").
 */
@Composable
internal fun WorkoutScreen(
    state: MachineState,
    stats: WorkoutStats,
    tracker: WorkoutTracker,
    screenKeptOn: Boolean,
    demoPedalling: Boolean,
    onDemoPedalling: (Boolean) -> Unit,
    onSetResistance: (Int) -> Unit,
    onDisconnect: () -> Unit,
) {
    var showDetails by remember { mutableStateOf(false) }
    Column(Modifier.fillMaxSize().background(Palette.background).padding(horizontal = 20.dp)) {
        SessionBar(state, onDetails = { showDetails = true }, onDisconnect = onDisconnect)
        Column(
            Modifier.weight(1f).verticalScroll(rememberScrollState()),
            verticalArrangement = Arrangement.spacedBy(16.dp),
        ) {
            Timer(stats)
            MachineNotices(state)
            DarkCard(padding = 16.dp) { LiveMetrics(stats, state) }
            if (state.protocol == ProtocolKind.DEMO) {
                DemoRow(demoPedalling, onDemoPedalling)
            }
            when {
                // Treadmills: no resistance control at all, only the read-only notice (req 1.6).
                state.readOnly -> ReadOnlyNotice()
                state.family == MachineFamily.ROWER -> Hint(stringResource(R.string.workout_rower_note))
                else -> {
                    ResistanceCard(state, onSetResistance)
                    ResistanceHints(state)
                }
            }
            Spacer(Modifier.height(4.dp))
        }
        Spacer(Modifier.height(12.dp))
        WorkoutButtons(stats, tracker)
        Text(
            if (screenKeptOn) stringResource(R.string.workout_footer) else "",
            color = Palette.textSecondary,
            fontSize = 12.sp,
            textAlign = TextAlign.Center,
            modifier = Modifier.fillMaxWidth().padding(vertical = 12.dp),
        )
    }
    if (showDetails) DeviceDetailsDialog(state, stats, onDismiss = { showDetails = false })
}

@Composable
private fun SessionBar(state: MachineState, onDetails: () -> Unit, onDisconnect: () -> Unit) {
    val details = stringResource(R.string.workout_device_details)
    Column {
        Row(Modifier.fillMaxWidth().height(56.dp), verticalAlignment = Alignment.CenterVertically) {
            Row(
                Modifier
                    .weight(1f)
                    .clip(RoundedCornerShape(12.dp))
                    .clickable(role = Role.Button, onClickLabel = details, onClick = onDetails)
                    .heightIn(min = 44.dp)
                    .padding(end = 8.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                PhaseDot(state.phase)
                Spacer(Modifier.width(10.dp))
                val name = state.deviceName
                Text(
                    if (state.phase == ConnectionPhase.READY && name != null) name
                    else listOfNotNull(stringResource(state.phase.labelRes), name).joinToString(" · "),
                    color = Palette.text,
                    fontSize = 16.sp,
                    fontWeight = FontWeight.Medium,
                    maxLines = 1,
                    overflow = TextOverflow.Ellipsis,
                    modifier = Modifier.weight(1f, fill = false),
                )
                Spacer(Modifier.width(6.dp))
                Icon(Icons.Outlined.Info, contentDescription = details, tint = Palette.textSecondary, modifier = Modifier.size(18.dp))
            }
            TextButton(onClick = onDisconnect, modifier = Modifier.heightIn(min = 44.dp)) {
                Text(stringResource(R.string.action_disconnect), color = Palette.textSecondary, fontSize = 15.sp)
            }
        }
        state.lastError?.let { Hint(stringResource(it), color = Palette.error, modifier = Modifier.padding(bottom = 8.dp)) }
    }
}

@Composable
private fun Timer(stats: WorkoutStats) {
    val paused = stats.status != WorkoutStatus.RUNNING
    Column(Modifier.fillMaxWidth().padding(top = 8.dp), horizontalAlignment = Alignment.CenterHorizontally) {
        Text(
            stringResource(stats.status.labelRes),
            color = if (paused) Palette.textSecondary else Palette.accent,
            fontSize = 15.sp,
            fontWeight = FontWeight.Medium,
        )
        Text(
            formatDuration(stats.activeSec),
            color = Palette.text,
            fontSize = if (stats.activeSec >= 3600) 80.sp else 104.sp,
            fontWeight = FontWeight.Bold,
            style = TabularNumbers,
            maxLines = 1,
            softWrap = false,
            modifier = Modifier.alpha(if (paused) 0.45f else 1f),
        )
    }
}

/** Six live numbers; which six depends on the machine family (req 2.3, 4, 5.6). */
@Composable
private fun LiveMetrics(stats: WorkoutStats, state: MachineState) {
    val now = android.os.SystemClock.elapsedRealtime()
    fun fresh(value: Double?, at: Long) = value?.takeIf { it > 0 && now - at <= 5000 }
    val (distance, distanceUnit) = distanceParts(stats.distanceM)
    val distanceCell = Triple(
        stringResource(R.string.metric_distance),
        distance.takeIf { stats.distanceSource != DataSource.NOT_REPORTED },
        distanceUnit,
    )
    val caloriesCell = Triple(
        stringResource(R.string.metric_calories),
        "%.1f".format(stats.calories).takeIf { stats.calorieSource != DataSource.NOT_REPORTED },
        stringResource(R.string.unit_kcal),
    )
    val burnCell = Triple(
        stringResource(R.string.metric_burn_rate),
        "%.1f".format(stats.kcalPerMin).takeIf { stats.calorieSource != DataSource.NOT_REPORTED },
        stringResource(R.string.unit_kcal_per_min),
    )
    val hrCell = Triple(stringResource(R.string.metric_heart_rate), state.heartRate?.toString(), stringResource(R.string.unit_bpm))
    val cells = when (state.family) {
        MachineFamily.ROWER -> listOf(
            distanceCell,
            caloriesCell,
            Triple(
                stringResource(R.string.metric_stroke_rate),
                fresh(state.strokeRate, state.strokeRateUpdatedAt)?.let { "%.0f".format(it) } ?: "0",
                stringResource(R.string.unit_spm),
            ),
            Triple(stringResource(R.string.metric_strokes), stats.strokes.toString(), null),
            burnCell,
            hrCell,
        )
        MachineFamily.TREADMILL -> listOf(
            distanceCell,
            caloriesCell,
            Triple(stringResource(R.string.metric_speed), "%.1f".format(stats.speedKmh), stringResource(R.string.unit_kmh)),
            Triple(stringResource(R.string.metric_incline), state.incline?.let { "%.0f".format(it) }, stringResource(R.string.unit_percent)),
            Triple(stringResource(R.string.metric_step_rate), state.stepRate?.let { "%.0f".format(it) }, stringResource(R.string.unit_steps_per_min)),
            hrCell,
        )
        else -> listOf(
            distanceCell,
            caloriesCell,
            Triple(stringResource(R.string.metric_speed), "%.1f".format(stats.speedKmh), stringResource(R.string.unit_kmh)),
            Triple(
                stringResource(R.string.metric_cadence),
                fresh(state.rpm, state.rpmUpdatedAt)?.let { "%.0f".format(it) } ?: "0",
                stringResource(R.string.unit_rpm),
            ),
            burnCell,
            hrCell,
        )
    }
    MetricGrid(cells, columns = 3)
}

/** Shown instead of the resistance card for treadmills (req 1.6). */
@Composable
private fun ReadOnlyNotice() {
    DarkCard(padding = 16.dp) {
        Text(stringResource(R.string.workout_read_only_title), color = Palette.warning, fontSize = 16.sp, fontWeight = FontWeight.SemiBold)
        Hint(stringResource(R.string.workout_read_only), color = Palette.text)
    }
}

/** Emergency stop, machine error codes and "not supported yet" data. */
@Composable
private fun MachineNotices(state: MachineState) {
    when (val e = state.machineError) {
        MachineError.EmergencyStop -> Hint(stringResource(R.string.workout_emergency_stop), color = Palette.error)
        is MachineError.Code -> Hint(stringResource(R.string.workout_machine_error, e.code), color = Palette.error)
        null -> Unit
    }
    if (state.unsupportedData) Hint(stringResource(R.string.workout_unsupported), color = Palette.warning)
}

@Composable
private fun DemoRow(pedalling: Boolean, onChange: (Boolean) -> Unit) {
    DarkCard(padding = 16.dp) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Column(Modifier.weight(1f)) {
                Text(stringResource(R.string.card_demo), color = Palette.text, fontWeight = FontWeight.Medium)
                Hint(stringResource(R.string.label_pedalling))
            }
            Switch(
                checked = pedalling,
                onCheckedChange = onChange,
                colors = SwitchDefaults.colors(checkedTrackColor = Palette.accent, checkedThumbColor = Palette.onAccent),
            )
        }
    }
}

@Composable
private fun ResistanceCard(state: MachineState, onSet: (Int) -> Unit) {
    val min = state.resistanceMin
    val max = state.resistanceMax.coerceAtLeast(min + 1)
    val target = state.targetResistance
    // Level under the finger while dragging the bar; null otherwise (then the target is shown).
    var dragLevel by remember { mutableStateOf<Int?>(null) }
    LaunchedEffect(target) { dragLevel = null }
    val shown = dragLevel ?: target

    DarkCard {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Text(stringResource(R.string.card_resistance), color = Palette.text, fontSize = 16.sp, fontWeight = FontWeight.SemiBold, modifier = Modifier.weight(1f))
            Text(stringResource(R.string.workout_levels_total, max - min + 1), color = Palette.textSecondary, fontSize = 13.sp)
        }
        Row(Modifier.fillMaxWidth().padding(vertical = 4.dp), verticalAlignment = Alignment.CenterVertically) {
            StepButton("−", stringResource(R.string.cd_resistance_down), enabled = target > min) { onSet(target - 1) }
            Text(
                shown.toString(),
                color = Palette.text,
                fontSize = 76.sp,
                fontWeight = FontWeight.Bold,
                style = TabularNumbers,
                textAlign = TextAlign.Center,
                maxLines = 1,
                modifier = Modifier.weight(1f),
            )
            StepButton("+", stringResource(R.string.cd_resistance_up), enabled = target < max) { onSet(target + 1) }
        }
        LevelBar(min, max, shown, onPreview = { dragLevel = it }, onCommit = { level ->
            dragLevel = null
            if (level != target) onSet(level)
        })
    }
}

@Composable
private fun StepButton(symbol: String, description: String, enabled: Boolean, onClick: () -> Unit) {
    Box(
        Modifier
            .size(72.dp)
            .clip(ButtonShape)
            .background(Palette.control)
            .clickable(enabled = enabled, role = Role.Button, onClick = onClick)
            .semantics { contentDescription = description }
            .alpha(if (enabled) 1f else 0.35f),
        contentAlignment = Alignment.Center,
    ) {
        Text(symbol, color = Palette.text, fontSize = 36.sp, fontWeight = FontWeight.Medium)
    }
}

/**
 * One segment per level (design: "24 档条形"), filled up to the current level. Tap or drag
 * along it to jump to a level; the level is sent when the finger lifts.
 */
@Composable
private fun LevelBar(min: Int, max: Int, level: Int, onPreview: (Int) -> Unit, onCommit: (Int) -> Unit) {
    val count = max - min + 1
    val preview by rememberUpdatedState(onPreview)
    val commit by rememberUpdatedState(onCommit)
    fun levelAt(x: Float, width: Int): Int =
        (min + (x / width.coerceAtLeast(1) * count).toInt()).coerceIn(min, max)
    Row(
        Modifier
            .fillMaxWidth()
            .height(32.dp)
            .pointerInput(min, max) {
                detectTapGestures { commit(levelAt(it.x, size.width)) }
            }
            .pointerInput(min, max) {
                var last = level
                detectHorizontalDragGestures(
                    onDragStart = { last = levelAt(it.x, size.width); preview(last) },
                    onDragEnd = { commit(last) },
                    onDragCancel = { commit(last) },
                ) { change, _ ->
                    last = levelAt(change.position.x, size.width)
                    preview(last)
                }
            },
        horizontalArrangement = Arrangement.spacedBy(if (count <= 40) 3.dp else 0.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        for (i in min..max) {
            Box(
                Modifier
                    .weight(1f)
                    .height(12.dp)
                    .background(if (i <= level) Palette.accent else Palette.control, RoundedCornerShape(3.dp)),
            )
        }
    }
}

@Composable
private fun ResistanceHints(state: MachineState) {
    if (!state.controlReady) Hint(stringResource(R.string.hint_setting_up), color = Palette.warning)
    if (state.protocol == ProtocolKind.HUANTONG) Hint(stringResource(R.string.hint_huantong))
    if (state.protocol == ProtocolKind.V1 && state.reportedResistance == null) Hint(stringResource(R.string.hint_v1))
}

@Composable
private fun WorkoutButtons(stats: WorkoutStats, tracker: WorkoutTracker) {
    when (stats.status) {
        WorkoutStatus.IDLE, WorkoutStatus.FINISHED -> Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
            Button(
                onClick = { tracker.start() },
                modifier = Modifier.fillMaxWidth().height(60.dp),
                shape = ButtonShape,
                colors = ButtonDefaults.buttonColors(containerColor = Palette.accent, contentColor = Palette.onAccent),
            ) { Text(stringResource(R.string.action_start), fontSize = 17.sp, fontWeight = FontWeight.SemiBold) }
            Hint(stringResource(R.string.hint_auto_start), modifier = Modifier.fillMaxWidth())
        }
        else -> Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            val paused = stats.status == WorkoutStatus.PAUSED
            OutlinedButton(
                onClick = { if (paused) tracker.resume() else tracker.pause() },
                modifier = Modifier.weight(1f).height(60.dp),
                shape = ButtonShape,
                border = BorderStroke(1.5.dp, Palette.outline),
                colors = ButtonDefaults.outlinedButtonColors(contentColor = Palette.text),
            ) {
                Text(stringResource(if (paused) R.string.action_resume else R.string.action_pause), fontSize = 17.sp, fontWeight = FontWeight.SemiBold)
            }
            HoldToFinishButton(Modifier.weight(1f), onFinish = { tracker.finish() })
        }
    }
}

/** Filled button that fills up while held and finishes the workout after [HOLD_TO_FINISH_MS]. */
@Composable
private fun HoldToFinishButton(modifier: Modifier, onFinish: () -> Unit) {
    val label = stringResource(R.string.workout_hold_to_finish)
    val progress = remember { Animatable(0f) }
    val scope = rememberCoroutineScope()
    val haptic = LocalHapticFeedback.current
    val finish by rememberUpdatedState(onFinish)
    Box(
        modifier
            .height(60.dp)
            .clip(ButtonShape)
            .background(Palette.accent)
            .pointerInput(Unit) {
                detectTapGestures(onPress = {
                    val job = scope.launch {
                        progress.snapTo(0f)
                        progress.animateTo(1f, tween(HOLD_TO_FINISH_MS, easing = LinearEasing))
                        haptic.performHapticFeedback(HapticFeedbackType.LongPress)
                        finish()
                    }
                    tryAwaitRelease()
                    if (job.isActive) {
                        job.cancel()
                        scope.launch { progress.animateTo(0f, tween(200)) }
                    }
                })
            }
            .semantics(mergeDescendants = true) {
                role = Role.Button
                onLongClick(label) { finish(); true }
            },
        contentAlignment = Alignment.Center,
    ) {
        Box(
            Modifier
                .align(Alignment.CenterStart)
                .fillMaxHeight()
                .fillMaxWidth(progress.value)
                .background(Color.Black.copy(alpha = 0.22f)),
        )
        Text(label, color = Palette.onAccent, fontSize = 17.sp, fontWeight = FontWeight.SemiBold)
    }
}

/** Technical details moved off the workout page: protocol, model, firmware, range, feedback. */
@Composable
private fun DeviceDetailsDialog(state: MachineState, stats: WorkoutStats, onDismiss: () -> Unit) {
    val context = LocalContext.current
    val lines = buildList {
        state.deviceName?.let { add(stringResource(R.string.label_device, it, state.deviceAddress.orEmpty())) }
        add(stringResource(state.phase.labelRes))
        state.protocol?.let { add(stringResource(R.string.label_protocol, stringResource(it.labelRes))) }
        state.machineDescription?.let { add(stringResource(R.string.label_machine, it.resolve(context))) }
        val extra = listOfNotNull(
            state.modelNumber?.let { stringResource(R.string.label_model, it) },
            state.firmware?.let { stringResource(R.string.label_firmware, it) },
            state.battery?.takeIf { it > 0 }?.let { stringResource(R.string.label_battery, it) },
        )
        if (extra.isNotEmpty()) add(extra.joinToString(" · "))
        if (state.resistanceControllable) {
            val range = stringResource(R.string.label_range, state.resistanceMin, state.resistanceMax, stringResource(state.resistanceRangeSource))
            add(state.resistanceMode?.let { stringResource(R.string.label_range_mode, range, stringResource(ResistanceTables.modeText(it))) } ?: range)
            add(stringResource(R.string.label_machine_feedback, state.reportedResistance?.toString() ?: "—"))
        } else if (state.readOnly) {
            add(stringResource(R.string.workout_read_only_title))
        }
        state.machineRunState?.let { add(stringResource(R.string.label_machine_state, stringResource(it))) }
        add(stringResource(R.string.label_sources, stringResource(stats.distanceSource.labelRes), stringResource(stats.calorieSource.labelRes)))
    }
    AlertDialog(
        onDismissRequest = onDismiss,
        containerColor = Palette.card,
        title = { Text(stringResource(R.string.workout_device_details), color = Palette.text) },
        text = {
            Column(verticalArrangement = Arrangement.spacedBy(6.dp)) {
                lines.forEach { Text(it, color = Palette.textSecondary, fontSize = 14.sp) }
            }
        },
        confirmButton = {
            TextButton(onClick = onDismiss) { Text(stringResource(R.string.action_close), color = Palette.accent) }
        },
    )
}
