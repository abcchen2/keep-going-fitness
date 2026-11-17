package com.keepgoing.elliptical.ui

import androidx.compose.animation.core.LinearEasing
import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.tween
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.Icon
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.scale
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.semantics.Role
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.keepgoing.elliptical.R
import com.keepgoing.elliptical.model.ConnectionPhase
import com.keepgoing.elliptical.model.FoundDevice
import com.keepgoing.elliptical.model.MachineFamily
import com.keepgoing.elliptical.model.MachineState
import com.keepgoing.elliptical.model.WorkoutStats
import com.keepgoing.elliptical.model.WorkoutStatus

/**
 * Home page while not connected: one big Bluetooth button (connect the last device, or scan),
 * scan for other devices, demo link, and two setup tips at the bottom.
 */
@Composable
internal fun HomeScreen(
    modifier: Modifier,
    state: MachineState,
    stats: WorkoutStats,
    devices: List<FoundDevice>,
    lastName: String?,
    likelyMachine: (FoundDevice) -> Boolean,
    onConnectLast: () -> Unit,
    onScan: () -> Unit,
    onStopScan: () -> Unit,
    onConnect: (FoundDevice) -> Unit,
    onDemo: (MachineFamily) -> Unit,
    onFinishWorkout: () -> Unit,
) {
    val scanning = state.phase == ConnectionPhase.SCANNING
    val scroll = rememberScrollState()
    var pickDemo by remember { mutableStateOf(false) }
    if (pickDemo) {
        DemoPicker(onPick = { pickDemo = false; onDemo(it) }, onDismiss = { pickDemo = false })
    }
    BoxWithConstraints(modifier) {
        Column(
            Modifier
                .fillMaxWidth()
                .verticalScroll(scroll)
                .heightIn(min = maxHeight)
                .padding(horizontal = 20.dp, vertical = 16.dp),
        ) {
            HomeHeader(state.phase)
            state.lastError?.let {
                Spacer(Modifier.height(8.dp))
                Hint(stringResource(it), color = Palette.error)
            }
            val unfinished = stats.status == WorkoutStatus.RUNNING ||
                stats.status == WorkoutStatus.PAUSED || stats.status == WorkoutStatus.AUTO_PAUSED
            if (unfinished) {
                Spacer(Modifier.height(16.dp))
                UnfinishedWorkout(stats, onFinishWorkout)
            }
            Spacer(Modifier.height(40.dp))
            ConnectHero(
                scanning = scanning,
                lastName = lastName,
                onClick = when {
                    scanning -> onStopScan
                    lastName != null -> onConnectLast
                    else -> onScan
                },
            )
            Spacer(Modifier.height(28.dp))
            if (!scanning && lastName != null) {
                OutlinedButton(
                    onClick = onScan,
                    modifier = Modifier.fillMaxWidth().height(56.dp),
                    shape = ButtonShape,
                    border = BorderStroke(1.dp, Palette.outline),
                    colors = ButtonDefaults.outlinedButtonColors(contentColor = Palette.text),
                ) { Text(stringResource(R.string.home_scan_other), fontSize = 16.sp, fontWeight = FontWeight.Medium) }
            }
            if (devices.isNotEmpty()) {
                Spacer(Modifier.height(12.dp))
                Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    devices.forEach { d -> DeviceRow(d, highlight = likelyMachine(d)) { onConnect(d) } }
                }
            }
            TextButton(
                onClick = { pickDemo = true },
                modifier = Modifier.align(Alignment.CenterHorizontally).heightIn(min = 48.dp).padding(top = 8.dp),
            ) { Text(stringResource(R.string.home_demo_link), color = Palette.accent, fontSize = 15.sp) }
            Spacer(Modifier.weight(1f).heightIn(min = 24.dp))
            Tips()
        }
    }
}

@Composable
private fun HomeHeader(phase: ConnectionPhase) {
    Column {
        Row(verticalAlignment = Alignment.Top) {
            // Two lines allowed: the English name does not fit next to the status chip.
            Text(
                stringResource(R.string.app_name),
                fontSize = 28.sp,
                lineHeight = 34.sp,
                fontWeight = FontWeight.Bold,
                color = Palette.text,
                modifier = Modifier.weight(1f).padding(end = 8.dp),
                maxLines = 2,
                overflow = TextOverflow.Ellipsis,
            )
            Row(
                Modifier
                    .padding(top = 4.dp)
                    .background(Palette.card, RoundedCornerShape(50))
                    .padding(horizontal = 12.dp, vertical = 6.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                PhaseDot(phase, 8.dp)
                Spacer(Modifier.width(6.dp))
                Text(stringResource(phase.labelRes), fontSize = 13.sp, color = Palette.textSecondary)
            }
        }
        Spacer(Modifier.height(4.dp))
        Text(stringResource(R.string.app_subtitle), fontSize = 14.sp, color = Palette.textSecondary)
    }
}

@Composable
private fun ConnectHero(scanning: Boolean, lastName: String?, onClick: () -> Unit) {
    val title = stringResource(
        when {
            scanning -> R.string.home_scanning
            lastName != null -> R.string.home_connect_last
            else -> R.string.action_scan
        },
    )
    val pulse = if (scanning) {
        val t = rememberInfiniteTransition(label = "scan")
        val v by t.animateFloat(1f, 1.12f, infiniteRepeatable(tween(900, easing = LinearEasing), RepeatMode.Reverse), label = "pulse")
        v
    } else {
        1f
    }
    Column(Modifier.fillMaxWidth(), horizontalAlignment = Alignment.CenterHorizontally) {
        Box(
            Modifier
                .size(176.dp)
                .scale(pulse)
                .clip(CircleShape)
                .background(Palette.accent.copy(alpha = 0.12f))
                .clickable(role = Role.Button, onClickLabel = title, onClick = onClick),
            contentAlignment = Alignment.Center,
        ) {
            Box(Modifier.size(132.dp).background(Palette.accent, CircleShape), contentAlignment = Alignment.Center) {
                Icon(BluetoothIcon, contentDescription = title, tint = Palette.onAccent, modifier = Modifier.size(56.dp))
            }
        }
        Spacer(Modifier.height(20.dp))
        Text(title, fontSize = 18.sp, fontWeight = FontWeight.SemiBold, color = Palette.text, textAlign = TextAlign.Center)
        if (!scanning && lastName != null) {
            Spacer(Modifier.height(4.dp))
            Text(lastName, fontSize = 14.sp, color = Palette.textSecondary, style = TabularNumbers, maxLines = 1, overflow = TextOverflow.Ellipsis)
        }
    }
}

/** A workout that was interrupted by a disconnect: reconnecting resumes it, or finish it here. */
@Composable
private fun UnfinishedWorkout(stats: WorkoutStats, onFinish: () -> Unit) {
    DarkCard(padding = 16.dp) {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Column(Modifier.weight(1f)) {
                Hint(stringResource(R.string.home_unfinished, stringResource(stats.status.labelRes)))
                Text(formatDuration(stats.activeSec), fontSize = 28.sp, fontWeight = FontWeight.SemiBold, color = Palette.text, style = TabularNumbers)
            }
            OutlinedButton(
                onClick = onFinish,
                shape = ButtonShape,
                border = BorderStroke(1.dp, Palette.outline),
                colors = ButtonDefaults.outlinedButtonColors(contentColor = Palette.text),
                modifier = Modifier.heightIn(min = 48.dp),
            ) { Text(stringResource(R.string.action_finish)) }
        }
    }
}

@Composable
private fun DeviceRow(d: FoundDevice, highlight: Boolean, onClick: () -> Unit) {
    Row(
        Modifier
            .fillMaxWidth()
            .clip(RoundedCornerShape(16.dp))
            .background(Palette.card)
            .then(if (highlight) Modifier.border(1.dp, Palette.accent, RoundedCornerShape(16.dp)) else Modifier)
            .clickable(role = Role.Button, onClick = onClick)
            .heightIn(min = 56.dp)
            .padding(horizontal = 16.dp, vertical = 10.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Column(Modifier.weight(1f)) {
            Text(d.name ?: stringResource(R.string.label_no_name), fontWeight = FontWeight.Medium, color = Palette.text)
            Text(
                d.address + if (d.serviceHints.isNotEmpty()) {
                    "  " + stringResource(R.string.label_services, d.serviceHints.joinToString(","))
                } else {
                    ""
                },
                fontSize = 12.sp,
                color = Palette.textSecondary,
                maxLines = 1,
                overflow = TextOverflow.Ellipsis,
            )
        }
        Text("${d.rssi} dBm", fontSize = 12.sp, color = Palette.textSecondary, style = TabularNumbers)
    }
}

/** Demo mode for each family; the elliptical comes first, as before (spec multi-machine, req 7.1). */
@Composable
private fun DemoPicker(onPick: (MachineFamily) -> Unit, onDismiss: () -> Unit) {
    AlertDialog(
        onDismissRequest = onDismiss,
        containerColor = Palette.card,
        title = { Text(stringResource(R.string.home_demo_title), color = Palette.text) },
        text = {
            Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                listOf(MachineFamily.ELLIPTICAL, MachineFamily.BIKE, MachineFamily.ROWER, MachineFamily.TREADMILL).forEach { f ->
                    Text(
                        stringResource(f.labelRes),
                        color = Palette.text,
                        fontSize = 17.sp,
                        modifier = Modifier
                            .fillMaxWidth()
                            .clip(RoundedCornerShape(12.dp))
                            .background(Palette.control)
                            .clickable(role = Role.Button) { onPick(f) }
                            .heightIn(min = 48.dp)
                            .padding(horizontal = 16.dp, vertical = 12.dp),
                    )
                }
            }
        },
        confirmButton = {
            TextButton(onClick = onDismiss) { Text(stringResource(R.string.action_close), color = Palette.accent) }
        },
    )
}

@Composable
private fun Tips() {
    Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
        listOf(R.string.home_tip_wake, R.string.home_tip_official).forEachIndexed { i, res ->
            Row(verticalAlignment = Alignment.Top) {
                Box(Modifier.size(22.dp).background(Palette.control, CircleShape), contentAlignment = Alignment.Center) {
                    Text("${i + 1}", fontSize = 12.sp, fontWeight = FontWeight.SemiBold, color = Palette.textSecondary)
                }
                Spacer(Modifier.width(10.dp))
                Hint(stringResource(res), modifier = Modifier.padding(top = 2.dp))
            }
        }
    }
}
