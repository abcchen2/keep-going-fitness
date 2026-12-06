package com.keepgoing.elliptical.ui

import androidx.compose.animation.core.LinearEasing
import androidx.compose.animation.core.RepeatMode
import androidx.compose.animation.core.animateFloat
import androidx.compose.animation.core.infiniteRepeatable
import androidx.compose.animation.core.rememberInfiniteTransition
import androidx.compose.animation.core.tween
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawingPadding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Add
import androidx.compose.material.icons.filled.Bluetooth
import androidx.compose.material.icons.filled.BluetoothDisabled
import androidx.compose.material.icons.filled.Bolt
import androidx.compose.material.icons.filled.HelpOutline
import androidx.compose.material.icons.filled.Info
import androidx.compose.material.icons.filled.KeyboardArrowDown
import androidx.compose.material.icons.filled.KeyboardArrowUp
import androidx.compose.material.icons.filled.PlayArrow
import androidx.compose.material.icons.filled.Refresh
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.draw.drawBehind
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.PathEffect
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.keepgoing.elliptical.EllipticalController
import com.keepgoing.elliptical.R
import com.keepgoing.elliptical.model.ConnectionPhase
import com.keepgoing.elliptical.model.FoundDevice
import com.keepgoing.elliptical.model.MachineFamily
import com.keepgoing.elliptical.model.MachineState
import com.keepgoing.elliptical.model.WorkoutRecord
import java.util.Calendar
import kotlin.math.PI
import kotlin.math.cos
import kotlin.math.sin

/**
 * Home tab, redesigned 2026-11-23 from the owner's mockups. Three states:
 * scanning for a machine, connected, and nothing found. The layout follows the
 * mockups; the colours follow the owner's mockups (deep navy + yellow). The
 * 1-2-3 checklist only appears in the nothing-found state, kept compact so
 * the rescan buttons stay on screen without scrolling.
 */
@Composable
internal fun HomeTab(
    controller: EllipticalController,
    state: MachineState,
    devices: List<FoundDevice>,
    history: List<WorkoutRecord>,
    sessionActive: Boolean,
    withBluetooth: (() -> Unit) -> Unit,
    onQuickStart: (Int) -> Unit,
    onStartWorkout: () -> Unit,
    autoScan: Boolean,
    onAutoScanDone: () -> Unit,
) {
    // Scan once when the tab first appears in this session, so the radar screen
    // is what the user sees on opening the app.
    LaunchedEffect(autoScan) {
        if (autoScan) {
            withBluetooth { controller.startScan() }
            onAutoScanDone()
        }
    }

    var showHelp by remember { mutableStateOf(false) }
    var pickDemo by remember { mutableStateOf(false) }
    var showCustomTarget by remember { mutableStateOf(false) }

    val connected = state.phase == ConnectionPhase.READY ||
        state.phase == ConnectionPhase.RECONNECTING
    val scanning = state.phase == ConnectionPhase.SCANNING ||
        state.phase == ConnectionPhase.CONNECTING ||
        state.phase == ConnectionPhase.SETTING_UP
    val searched = !autoScan
    val likely = devices.filter { controller.likelyMachine(it) }
    val others = devices.filter { !controller.likelyMachine(it) }
    val notFound = !connected && !scanning && searched && likely.isEmpty()

    LazyColumn(
        modifier = Modifier.fillMaxSize().background(SportBackground).safeDrawingPadding(),
        contentPadding = PaddingValues(16.dp),
        verticalArrangement = Arrangement.spacedBy(14.dp),
    ) {
        item {
            HomeHeader(connected = connected, onHelp = { showHelp = true })
        }
        if (connected) {
            item { ConnectedDeviceCard(state, onDisconnect = { controller.disconnect() }) }
            item { StartCard(onStart = onStartWorkout) }
            item { Text(stringResource(R.string.home_quick), fontSize = 18.sp, fontWeight = FontWeight.Bold, color = Color.White) }
            item {
                QuickStartGrid(
                    onQuickStart = onQuickStart,
                    onCustom = { showCustomTarget = true },
                )
            }
            item { WeekCard(history, sessionActive) }
        } else {
            item { Radar(scanning = scanning, found = !notFound, radarSize = if (notFound) 180.dp else 280.dp) }
            item {
                Column(horizontalAlignment = Alignment.CenterHorizontally, modifier = Modifier.fillMaxWidth()) {
                    val title = when {
                        notFound -> stringResource(R.string.home_not_found_title)
                        state.phase == ConnectionPhase.CONNECTING ||
                            state.phase == ConnectionPhase.SETTING_UP -> stringResource(R.string.home_connecting)
                        else -> stringResource(R.string.home_searching_title)
                    }
                    Text(title, fontSize = 26.sp, fontWeight = FontWeight.Bold, color = Color.White, textAlign = TextAlign.Center)
                    Spacer(Modifier.height(8.dp))
                    val sub = when {
                        notFound -> stringResource(R.string.home_not_found_sub)
                        state.phase == ConnectionPhase.CONNECTING ||
                            state.phase == ConnectionPhase.SETTING_UP -> state.deviceName ?: ""
                        else -> stringResource(R.string.home_searching_sub)
                    }
                    if (sub.isNotEmpty()) {
                        Text(sub, fontSize = 15.sp, color = SportTextSecondary, textAlign = TextAlign.Center)
                    }
                }
            }
            if (notFound) {
                item { NotFoundChecklist() }
                item {
                    Button(
                        onClick = { withBluetooth { controller.startScan() } },
                        colors = ButtonDefaults.buttonColors(containerColor = SportYellow, contentColor = SportBackground),
                        shape = RoundedCornerShape(28.dp),
                        modifier = Modifier.fillMaxWidth().height(52.dp),
                    ) {
                        Icon(Icons.Filled.Refresh, contentDescription = null)
                        Spacer(Modifier.width(8.dp))
                        Text(stringResource(R.string.home_rescan), fontSize = 18.sp, fontWeight = FontWeight.Bold)
                    }
                }
                item {
                    OutlinedButton(
                        onClick = { pickDemo = true },
                        colors = ButtonDefaults.outlinedButtonColors(contentColor = Color.White),
                        border = BorderStroke(1.dp, Color.White.copy(alpha = 0.6f)),
                        shape = RoundedCornerShape(28.dp),
                        modifier = Modifier.fillMaxWidth().height(52.dp),
                    ) {
                        Text(stringResource(R.string.home_try_demo), fontSize = 17.sp)
                    }
                }
            } else {
                if (state.phase == ConnectionPhase.SCANNING) {
                    item {
                        Row(
                            modifier = Modifier.fillMaxWidth(),
                            horizontalArrangement = Arrangement.Center,
                        ) {
                            TipPill()
                        }
                    }
                }
                if (devices.isNotEmpty()) {
                    item {
                        Row(verticalAlignment = Alignment.CenterVertically) {
                            Text(stringResource(R.string.home_nearby), fontSize = 18.sp, fontWeight = FontWeight.Bold, color = Color.White)
                            Spacer(Modifier.weight(1f))
                            if (state.phase == ConnectionPhase.SCANNING) {
                                TextButton(onClick = { controller.stopScan() }) {
                                    Text(stringResource(R.string.action_stop_scan), color = SportYellow, fontSize = 15.sp)
                                }
                            } else if (state.phase == ConnectionPhase.CONNECTING ||
                                state.phase == ConnectionPhase.SETTING_UP
                            ) {
                                TextButton(onClick = { controller.disconnect() }) {
                                    Text(stringResource(R.string.action_cancel), color = SportYellow, fontSize = 15.sp)
                                }
                            }
                        }
                    }
                    likely.firstOrNull()?.let { d ->
                        item {
                            RecommendedDeviceCard(d) {
                                withBluetooth { controller.connect(d.address, d.name) }
                            }
                        }
                    }
                    if (others.isNotEmpty()) {
                        item {
                            OtherDevices(others) { d ->
                                withBluetooth { controller.connect(d.address, d.name) }
                            }
                        }
                    }
                } else if (!scanning && !searched) {
                    item {
                        Button(
                            onClick = { withBluetooth { controller.startScan() } },
                            colors = ButtonDefaults.buttonColors(containerColor = SportYellow, contentColor = SportBackground),
                            shape = RoundedCornerShape(28.dp),
                            modifier = Modifier.fillMaxWidth().height(56.dp),
                        ) {
                            Text(stringResource(R.string.home_start_scan), fontSize = 18.sp, fontWeight = FontWeight.Bold)
                        }
                    }
                }
                item {
                    DemoHintCard(onDemo = { pickDemo = true })
                }
            }
        }
    }

    if (pickDemo) {
        DemoPicker(onPick = { pickDemo = false; controller.startDemo(it) }, onDismiss = { pickDemo = false })
    }
    if (showHelp) {
        HelpDialog(onDismiss = { showHelp = false })
    }
    if (showCustomTarget) {
        val options = listOf(0, 15, 30, 45, 60)
        AlertDialog(
            onDismissRequest = { showCustomTarget = false },
            title = { Text(stringResource(R.string.target_title)) },
            text = {
                Column {
                    options.forEach { minutes ->
                        RadioRow(
                            label = if (minutes == 0) stringResource(R.string.target_none)
                            else stringResource(R.string.target_minutes, minutes),
                            selected = false,
                        ) {
                            onQuickStart(minutes)
                            showCustomTarget = false
                        }
                    }
                }
            },
            confirmButton = {},
            dismissButton = {
                TextButton(onClick = { showCustomTarget = false }) { Text(stringResource(R.string.action_cancel)) }
            },
        )
    }
}

@Composable
private fun HomeHeader(connected: Boolean, onHelp: () -> Unit) {
    Row(verticalAlignment = Alignment.CenterVertically) {
        if (connected) {
            Column(Modifier.weight(1f)) {
                Text(greetingText(), fontSize = 15.sp, color = SportTextSecondary)
                Text(
                    stringResource(R.string.home_headline),
                    fontSize = 28.sp,
                    fontWeight = FontWeight.Bold,
                    color = Color.White,
                )
            }
        } else {
            Box(
                Modifier.size(52.dp).background(SportYellow, RoundedCornerShape(16.dp)),
                contentAlignment = Alignment.Center,
            ) {
                Icon(Icons.Filled.Bolt, contentDescription = null, tint = SportBackground, modifier = Modifier.size(28.dp))
            }
            Spacer(Modifier.width(12.dp))
            Text(
                stringResource(R.string.app_name),
                fontSize = 24.sp,
                fontWeight = FontWeight.Bold,
                color = Color.White,
                modifier = Modifier.weight(1f),
            )
        }
        IconButton(
            onClick = onHelp,
            modifier = Modifier.size(44.dp).border(1.dp, Color.White.copy(alpha = 0.4f), CircleShape),
        ) {
            Icon(
                Icons.Filled.HelpOutline,
                contentDescription = null,
                tint = Color.White,
                modifier = Modifier.size(26.dp),
            )
        }
    }
}

/** Time-of-day greeting, matching the mockup's "下午好". */
@Composable
private fun greetingText(): String {
    val hour = Calendar.getInstance().get(Calendar.HOUR_OF_DAY)
    return when (hour) {
        in 5..11 -> stringResource(R.string.home_greeting_morning)
        in 12..17 -> stringResource(R.string.home_greeting_afternoon)
        else -> stringResource(R.string.home_greeting_evening)
    }
}

/** Radar: concentric rings, an orbiting dot and a pulsing outer ring while scanning. */
@Composable
private fun Radar(scanning: Boolean, found: Boolean, radarSize: Dp = 280.dp) {
    val transition = rememberInfiniteTransition(label = "radar")
    val angle by transition.animateFloat(
        initialValue = 0f,
        targetValue = 360f,
        animationSpec = infiniteRepeatable(tween(2800, easing = LinearEasing)),
        label = "orbit",
    )
    val pulse by transition.animateFloat(
        initialValue = 0.45f,
        targetValue = 1f,
        animationSpec = infiniteRepeatable(tween(1400), RepeatMode.Reverse),
        label = "pulse",
    )
    Box(
        Modifier.fillMaxWidth().height(radarSize),
        contentAlignment = Alignment.Center,
    ) {
        Canvas(Modifier.size(radarSize)) {
            val cx = size.width / 2
            val cy = size.height / 2
            val rOuter = size.minDimension * 0.48f
            val rMid = size.minDimension * 0.35f
            val rInner = size.minDimension * 0.23f
            val ring = if (found) SportYellow else Color.White
            drawCircle(
                color = ring.copy(alpha = (0.12f + 0.30f * pulse).let { if (scanning) it else 0.12f }),
                radius = rOuter,
                center = Offset(cx, cy),
                style = Stroke(width = 1.5.dp.toPx()),
            )
            drawCircle(
                color = ring.copy(alpha = 0.14f),
                radius = rMid,
                center = Offset(cx, cy),
                style = Stroke(width = 1.dp.toPx()),
            )
            drawCircle(
                color = ring.copy(alpha = 0.10f),
                radius = rInner,
                center = Offset(cx, cy),
                style = Stroke(width = 1.dp.toPx()),
            )
            if (scanning) {
                val rad = angle * PI.toFloat() / 180f
                drawCircle(
                    color = SportYellow,
                    radius = 5.dp.toPx(),
                    center = Offset(cx + rOuter * cos(rad), cy + rOuter * sin(rad)),
                )
                drawCircle(
                    color = Color.White.copy(alpha = 0.35f),
                    radius = 3.dp.toPx(),
                    center = Offset(cx + rMid * cos(rad + 2.4f), cy + rMid * sin(rad + 2.4f)),
                )
            }
        }
        Box(
            Modifier.size(96.dp).background(
                if (found) SportYellow else SportSurfaceVariant,
                CircleShape,
            ),
            contentAlignment = Alignment.Center,
        ) {
            Icon(
                if (found) Icons.Filled.Bluetooth else Icons.Filled.BluetoothDisabled,
                contentDescription = null,
                tint = if (found) SportBackground else SportTextSecondary,
                modifier = Modifier.size(44.dp),
            )
        }
    }
}

@Composable
private fun TipPill() {
    Row(
        Modifier.background(SportSurface, RoundedCornerShape(20.dp)).padding(horizontal = 16.dp, vertical = 10.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Icon(Icons.Filled.Info, contentDescription = null, tint = SportYellow, modifier = Modifier.size(18.dp))
        Spacer(Modifier.width(8.dp))
        Text(stringResource(R.string.home_close_official), fontSize = 14.sp, color = Color.White)
    }
}

private fun signalLabelRes(rssi: Int): Int = when {
    rssi >= -60 -> R.string.home_signal_strong
    rssi >= -75 -> R.string.home_signal_medium
    else -> R.string.home_signal_weak
}

@Composable
private fun SignalBars(rssi: Int) {
    val active = when {
        rssi >= -60 -> 4
        rssi >= -75 -> 3
        else -> 2
    }
    val heights = listOf(6.dp, 10.dp, 14.dp, 18.dp)
    Row(verticalAlignment = Alignment.Bottom, horizontalArrangement = Arrangement.spacedBy(2.dp)) {
        heights.forEachIndexed { i, h ->
            Box(
                Modifier.size(4.dp, h).background(
                    if (i < active) SportYellow else Color.White.copy(alpha = 0.2f),
                    RoundedCornerShape(2.dp),
                ),
            )
        }
    }
}

@Composable
private fun RecommendedDeviceCard(d: FoundDevice, onConnect: () -> Unit) {
    Card(
        shape = RoundedCornerShape(20.dp),
        colors = CardDefaults.cardColors(containerColor = SportSurface),
        border = BorderStroke(1.5.dp, SportYellow),
        modifier = Modifier.fillMaxWidth(),
    ) {
        Row(Modifier.padding(16.dp), verticalAlignment = Alignment.CenterVertically) {
            Box(
                Modifier.size(56.dp).background(SportSurfaceVariant, RoundedCornerShape(14.dp)),
                contentAlignment = Alignment.Center,
            ) {
                Icon(Icons.Filled.Bolt, contentDescription = null, tint = SportYellow, modifier = Modifier.size(28.dp))
            }
            Spacer(Modifier.width(12.dp))
            Column(Modifier.weight(1f)) {
                Row(verticalAlignment = Alignment.CenterVertically) {
                    Text(stringResource(R.string.home_machine), fontSize = 18.sp, fontWeight = FontWeight.Bold, color = Color.White)
                    Spacer(Modifier.width(8.dp))
                    Box(
                        Modifier.background(SportYellow, RoundedCornerShape(6.dp)).padding(horizontal = 6.dp, vertical = 2.dp),
                    ) {
                        Text(stringResource(R.string.home_recommended), fontSize = 11.sp, fontWeight = FontWeight.Bold, color = SportBackground)
                    }
                }
                Spacer(Modifier.height(4.dp))
                Row(verticalAlignment = Alignment.CenterVertically) {
                    SignalBars(d.rssi)
                    Spacer(Modifier.width(6.dp))
                    Text(
                        stringResource(signalLabelRes(d.rssi)) + " · " + (d.name ?: d.address),
                        fontSize = 14.sp,
                        color = SportTextSecondary,
                    )
                }
            }
            Button(
                onClick = onConnect,
                colors = ButtonDefaults.buttonColors(containerColor = SportYellow, contentColor = SportBackground),
                shape = RoundedCornerShape(24.dp),
                contentPadding = PaddingValues(horizontal = 20.dp, vertical = 10.dp),
            ) {
                Text(stringResource(R.string.home_connect), fontSize = 16.sp, fontWeight = FontWeight.Bold)
            }
        }
    }
}

@Composable
private fun OtherDevices(others: List<FoundDevice>, onConnect: (FoundDevice) -> Unit) {
    var expanded by remember { mutableStateOf(false) }
    Card(
        shape = RoundedCornerShape(16.dp),
        colors = CardDefaults.cardColors(containerColor = SportSurface),
        modifier = Modifier.fillMaxWidth(),
    ) {
        Column(Modifier.padding(horizontal = 16.dp, vertical = 4.dp)) {
            Row(
                Modifier.fillMaxWidth().clickable { expanded = !expanded }.padding(vertical = 12.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                Text(
                    stringResource(R.string.home_other_devices, others.size),
                    fontSize = 16.sp,
                    color = Color.White,
                    modifier = Modifier.weight(1f),
                )
                Icon(
                    if (expanded) Icons.Filled.KeyboardArrowUp else Icons.Filled.KeyboardArrowDown,
                    contentDescription = null,
                    tint = SportTextSecondary,
                )
            }
            if (expanded) {
                others.forEachIndexed { i, d ->
                    if (i > 0) HorizontalDivider(color = Color.White.copy(alpha = 0.08f))
                    Row(
                        Modifier.fillMaxWidth().clickable { onConnect(d) }.padding(vertical = 12.dp),
                        verticalAlignment = Alignment.CenterVertically,
                    ) {
                        Column(Modifier.weight(1f)) {
                            Text(d.name ?: stringResource(R.string.label_no_name), fontSize = 16.sp, color = Color.White)
                            Text(d.address, fontSize = 13.sp, color = SportTextSecondary)
                        }
                        Text("${d.rssi} dBm", fontSize = 13.sp, color = SportTextSecondary)
                    }
                }
            }
        }
    }
}

private fun Modifier.dashedBorder(color: Color, cornerRadius: Dp): Modifier = drawBehind {
    val stroke = Stroke(
        width = 1.dp.toPx(),
        pathEffect = PathEffect.dashPathEffect(floatArrayOf(8.dp.toPx(), 6.dp.toPx()), 0f),
    )
    drawRoundRect(color = color, style = stroke, cornerRadius = CornerRadius(cornerRadius.toPx()))
}

@Composable
private fun DemoHintCard(onDemo: () -> Unit) {
    Row(
        Modifier.fillMaxWidth().dashedBorder(Color.White.copy(alpha = 0.4f), 16.dp).padding(16.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Column(Modifier.weight(1f)) {
            Text(stringResource(R.string.home_no_machine_q), fontSize = 17.sp, fontWeight = FontWeight.Bold, color = Color.White)
            Text(stringResource(R.string.home_demo_hint), fontSize = 14.sp, color = SportTextSecondary)
        }
        OutlinedButton(
            onClick = onDemo,
            colors = ButtonDefaults.outlinedButtonColors(contentColor = Color.White),
            border = BorderStroke(1.dp, Color.White.copy(alpha = 0.6f)),
            shape = RoundedCornerShape(24.dp),
        ) {
            Text(stringResource(R.string.home_demo), fontSize = 15.sp)
        }
    }
}

/**
 * Nothing-found checklist, shown only in the nothing-found state. Kept
 * deliberately compact (no card, small numbers, tight rows) so the rescan
 * and demo buttons below stay on screen without scrolling.
 */
@Composable
private fun NotFoundChecklist() {
    Column(Modifier.fillMaxWidth(), verticalArrangement = Arrangement.spacedBy(10.dp)) {
        val steps = listOf(
            Triple("1", R.string.home_step_power, R.string.home_step_power_sub),
            Triple("2", R.string.home_step_close, R.string.home_step_close_sub),
            Triple("3", R.string.home_step_near, R.string.home_step_near_sub),
        )
        steps.forEach { (num, title, sub) ->
            Row(verticalAlignment = Alignment.CenterVertically) {
                Box(
                    Modifier.size(28.dp).background(SportSurfaceVariant, CircleShape),
                    contentAlignment = Alignment.Center,
                ) {
                    Text(num, fontSize = 15.sp, fontWeight = FontWeight.Bold, color = SportYellow)
                }
                Spacer(Modifier.width(12.dp))
                Column {
                    Text(stringResource(title), fontSize = 15.sp, fontWeight = FontWeight.Bold, color = Color.White)
                    Text(stringResource(sub), fontSize = 13.sp, color = SportTextSecondary)
                }
            }
        }
    }
}

@Composable
private fun ConnectedDeviceCard(state: MachineState, onDisconnect: () -> Unit) {
    Card(
        shape = RoundedCornerShape(20.dp),
        colors = CardDefaults.cardColors(containerColor = SportSurface),
        modifier = Modifier.fillMaxWidth(),
    ) {
        Row(Modifier.padding(16.dp), verticalAlignment = Alignment.CenterVertically) {
            Box(
                Modifier.size(56.dp).background(SportGreen.copy(alpha = 0.18f), RoundedCornerShape(14.dp)),
                contentAlignment = Alignment.Center,
            ) {
                Icon(Icons.Filled.Bluetooth, contentDescription = null, tint = SportGreen, modifier = Modifier.size(28.dp))
            }
            Spacer(Modifier.width(12.dp))
            Column(Modifier.weight(1f)) {
                Text(
                    state.deviceName ?: stringResource(R.string.home_machine),
                    fontSize = 18.sp,
                    fontWeight = FontWeight.Bold,
                    color = Color.White,
                )
                Row(verticalAlignment = Alignment.CenterVertically) {
                    val ok = state.phase == ConnectionPhase.READY
                    Box(
                        Modifier.size(8.dp).background(
                            if (ok) SportGreen else SportYellow,
                            CircleShape,
                        ),
                    )
                    Spacer(Modifier.width(6.dp))
                    Text(
                        stringResource(if (ok) R.string.home_connected else R.string.home_reconnecting),
                        fontSize = 14.sp,
                        color = if (ok) SportGreen else SportYellow,
                    )
                }
            }
            TextButton(onClick = onDisconnect) {
                Text(stringResource(R.string.action_disconnect), fontSize = 15.sp, color = SportTextSecondary)
            }
        }
    }
}

@Composable
private fun StartCard(onStart: () -> Unit) {
    Column(
        Modifier.fillMaxWidth().background(SportYellow, RoundedCornerShape(24.dp)).padding(20.dp),
    ) {
        Text(stringResource(R.string.sport_free_ride), fontSize = 15.sp, color = SportBackground.copy(alpha = 0.7f))
        Text(
            stringResource(R.string.home_ready_title),
            fontSize = 30.sp,
            fontWeight = FontWeight.Bold,
            color = SportBackground,
        )
        Text(stringResource(R.string.home_ready_sub), fontSize = 15.sp, color = SportBackground.copy(alpha = 0.7f))
        Spacer(Modifier.height(16.dp))
        Button(
            onClick = onStart,
            colors = ButtonDefaults.buttonColors(containerColor = SportBackground, contentColor = SportYellow),
            shape = RoundedCornerShape(28.dp),
            modifier = Modifier.fillMaxWidth().height(56.dp),
        ) {
            Icon(Icons.Filled.PlayArrow, contentDescription = null)
            Spacer(Modifier.width(8.dp))
            Text(stringResource(R.string.home_start), fontSize = 18.sp, fontWeight = FontWeight.Bold)
        }
    }
}

@Composable
private fun QuickStartGrid(onQuickStart: (Int) -> Unit, onCustom: () -> Unit) {
    Column(verticalArrangement = Arrangement.spacedBy(12.dp)) {
        Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            QuickCard(
                minutes = 10,
                nameRes = R.string.home_warmup,
                bars = listOf(0.4f, 0.6f, 0.5f, 0.7f, 0.6f),
                modifier = Modifier.weight(1f),
            ) { onQuickStart(10) }
            QuickCard(
                minutes = 30,
                nameRes = R.string.home_fatburn,
                bars = listOf(0.7f, 0.9f, 0.8f, 1.0f, 0.85f),
                modifier = Modifier.weight(1f),
            ) { onQuickStart(30) }
        }
        Row(horizontalArrangement = Arrangement.spacedBy(12.dp)) {
            QuickCard(
                minutes = 20,
                nameRes = R.string.home_interval,
                bars = listOf(0.9f, 0.4f, 0.8f, 0.35f, 0.9f),
                modifier = Modifier.weight(1f),
            ) { onQuickStart(20) }
            Box(
                Modifier.weight(1f).height(96.dp).dashedBorder(Color.White.copy(alpha = 0.4f), 16.dp)
                    .clickable(onClick = onCustom).padding(14.dp),
            ) {
                Column {
                    Text(stringResource(R.string.home_arrange), fontSize = 14.sp, color = SportTextSecondary)
                    Spacer(Modifier.weight(1f))
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Text(stringResource(R.string.home_custom), fontSize = 20.sp, fontWeight = FontWeight.Bold, color = Color.White)
                        Spacer(Modifier.weight(1f))
                        Icon(Icons.Filled.Add, contentDescription = null, tint = SportTextSecondary)
                    }
                }
            }
        }
    }
}

@Composable
private fun QuickCard(minutes: Int, nameRes: Int, bars: List<Float>, modifier: Modifier, onClick: () -> Unit) {
    Card(
        shape = RoundedCornerShape(16.dp),
        colors = CardDefaults.cardColors(containerColor = SportSurface),
        modifier = modifier.height(96.dp).clickable(onClick = onClick),
    ) {
        Column(Modifier.padding(14.dp)) {
            Text(stringResource(R.string.target_minutes, minutes), fontSize = 14.sp, color = SportTextSecondary)
            Spacer(Modifier.weight(1f))
            Row(verticalAlignment = Alignment.Bottom) {
                Text(stringResource(nameRes), fontSize = 20.sp, fontWeight = FontWeight.Bold, color = Color.White)
                Spacer(Modifier.weight(1f))
                MiniBars(bars)
            }
        }
    }
}

@Composable
private fun MiniBars(heights: List<Float>) {
    Row(verticalAlignment = Alignment.Bottom, horizontalArrangement = Arrangement.spacedBy(3.dp)) {
        heights.forEach { f ->
            Box(
                Modifier.size(5.dp, (6 + f * 12).dp).background(SportYellow, RoundedCornerShape(2.dp)),
            )
        }
    }
}

@Composable
private fun WeekCard(history: List<WorkoutRecord>, sessionActive: Boolean) {
    val weekDays = remember(history, sessionActive) {
        val start = Calendar.getInstance().apply {
            firstDayOfWeek = Calendar.MONDAY
            set(Calendar.DAY_OF_WEEK, Calendar.MONDAY)
            set(Calendar.HOUR_OF_DAY, 0)
            set(Calendar.MINUTE, 0)
            set(Calendar.SECOND, 0)
            set(Calendar.MILLISECOND, 0)
        }.timeInMillis
        val days = history.filter { it.startedAt >= start }.mapTo(mutableSetOf()) {
            Calendar.getInstance().apply { timeInMillis = it.startedAt }.get(Calendar.DAY_OF_WEEK)
        }
        if (sessionActive) days += Calendar.getInstance().get(Calendar.DAY_OF_WEEK)
        days
    }
    val today = Calendar.getInstance().get(Calendar.DAY_OF_WEEK)
    val order = listOf(
        Calendar.MONDAY to R.string.home_wd_mon,
        Calendar.TUESDAY to R.string.home_wd_tue,
        Calendar.WEDNESDAY to R.string.home_wd_wed,
        Calendar.THURSDAY to R.string.home_wd_thu,
        Calendar.FRIDAY to R.string.home_wd_fri,
        Calendar.SATURDAY to R.string.home_wd_sat,
        Calendar.SUNDAY to R.string.home_wd_sun,
    )
    Card(
        shape = RoundedCornerShape(20.dp),
        colors = CardDefaults.cardColors(containerColor = SportSurface),
        modifier = Modifier.fillMaxWidth(),
    ) {
        Column(Modifier.padding(16.dp)) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Text(stringResource(R.string.home_week), fontSize = 17.sp, fontWeight = FontWeight.Bold, color = Color.White)
                Spacer(Modifier.weight(1f))
                Text(stringResource(R.string.home_days, weekDays.size), fontSize = 14.sp, color = SportTextSecondary)
            }
            Spacer(Modifier.height(12.dp))
            Row {
                order.forEach { (day, labelRes) ->
                    Column(
                        Modifier.weight(1f),
                        horizontalAlignment = Alignment.CenterHorizontally,
                    ) {
                        Text(stringResource(labelRes), fontSize = 13.sp, color = SportTextSecondary)
                        Spacer(Modifier.height(8.dp))
                        val trained = day in weekDays
                        val dotModifier = when {
                            trained -> Modifier.background(SportYellow, CircleShape)
                            day == today -> Modifier.border(2.dp, SportYellow, CircleShape)
                            else -> Modifier.background(SportSurfaceVariant, CircleShape)
                        }
                        Box(Modifier.size(34.dp).then(dotModifier))
                    }
                }
            }
        }
    }
}

/**
 * Help dialog (? in the header). Short tips only — the numbered 1-2-3
 * checklist lives on the nothing-found screen, not here.
 */
@Composable
private fun HelpDialog(onDismiss: () -> Unit) {
    AlertDialog(
        onDismissRequest = onDismiss,
        title = { Text(stringResource(R.string.home_help_title)) },
        text = {
            Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
                Text(stringResource(R.string.home_searching_sub), fontSize = 14.sp)
                Text(stringResource(R.string.home_close_official), fontSize = 14.sp)
                Text(stringResource(R.string.home_demo_hint), fontSize = 14.sp, color = SportTextSecondary)
            }
        },
        confirmButton = {
            TextButton(onClick = onDismiss) { Text(stringResource(R.string.home_got_it)) }
        },
    )
}

/** Demo mode for each family; the elliptical comes first (spec multi-machine, req 7.1). */
@Composable
private fun DemoPicker(onPick: (MachineFamily) -> Unit, onDismiss: () -> Unit) {
    AlertDialog(
        onDismissRequest = onDismiss,
        containerColor = SportSurfaceVariant,
        title = { Text(stringResource(R.string.home_demo_title), color = Color.White) },
        text = {
            Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                listOf(MachineFamily.ELLIPTICAL, MachineFamily.BIKE, MachineFamily.ROWER, MachineFamily.TREADMILL).forEach { f ->
                    Text(
                        stringResource(f.labelRes),
                        color = Color.White,
                        fontSize = 17.sp,
                        modifier = Modifier
                            .fillMaxWidth()
                            .clip(RoundedCornerShape(12.dp))
                            .background(SportBackground)
                            .clickable { onPick(f) }
                            .padding(horizontal = 16.dp, vertical = 14.dp),
                    )
                }
            }
        },
        confirmButton = {
            TextButton(onClick = onDismiss) { Text(stringResource(R.string.action_close), color = SportYellow) }
        },
    )
}
