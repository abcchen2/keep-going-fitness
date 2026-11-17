package com.keepgoing.elliptical.ui

import androidx.activity.compose.BackHandler
import androidx.annotation.StringRes
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.LazyListScope
import androidx.compose.foundation.lazy.LazyListState
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.lazy.rememberLazyListState
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.outlined.DateRange
import androidx.compose.material.icons.outlined.PlayArrow
import androidx.compose.material.icons.outlined.Settings
import androidx.compose.material3.Button
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.NavigationBar
import androidx.compose.material3.NavigationBarItem
import androidx.compose.material3.NavigationBarItemDefaults
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.RadioButton
import androidx.compose.material3.Scaffold
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.platform.LocalClipboardManager
import androidx.compose.ui.platform.LocalView
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.AnnotatedString
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import com.keepgoing.elliptical.EllipticalController
import com.keepgoing.elliptical.R
import com.keepgoing.elliptical.model.CalorieAlgorithm
import com.keepgoing.elliptical.model.ConnectionPhase
import com.keepgoing.elliptical.model.FtmsResistanceEncoding
import com.keepgoing.elliptical.model.MachineFamily
import com.keepgoing.elliptical.model.ProtocolChoice
import com.keepgoing.elliptical.model.WorkoutRecord
import com.keepgoing.elliptical.model.WorkoutStatus

/** Bottom navigation destinations. Workout is the start tab; Back from another tab returns to it. */
private enum class Tab(@StringRes val labelRes: Int, val icon: ImageVector) {
    WORKOUT(R.string.tab_workout, Icons.Outlined.PlayArrow),
    HISTORY(R.string.tab_history, Icons.Outlined.DateRange),
    SETTINGS(R.string.tab_settings, Icons.Outlined.Settings),
}

/**
 * Three pages, one per step of a workout (design "椭圆机续命 App 界面设计说明"):
 *  - Home with the tab bar while not connected,
 *  - Workout page (no tab bar) while connecting or connected,
 *  - Summary page after a workout is finished, until it is saved or discarded.
 */
@Composable
fun MainScreen(controller: EllipticalController, withBluetooth: (() -> Unit) -> Unit) {
    val state by controller.state.collectAsStateWithLifecycle()
    val devices by controller.devices.collectAsStateWithLifecycle()
    val logs by controller.logs.collectAsStateWithLifecycle()
    val stats by controller.workout.stats.collectAsStateWithLifecycle()
    val history by controller.workout.history.collectAsStateWithLifecycle()

    val view = LocalView.current
    val active = state.phase == ConnectionPhase.READY || state.phase == ConnectionPhase.RECONNECTING
    DisposableEffect(active) {
        view.keepScreenOn = active
        onDispose { view.keepScreenOn = false }
    }

    val inSession = state.phase != ConnectionPhase.IDLE && state.phase != ConnectionPhase.SCANNING

    var tab by rememberSaveable { mutableStateOf(Tab.WORKOUT) }
    val onHome = stats.status != WorkoutStatus.FINISHED && !inSession
    BackHandler(enabled = onHome && tab != Tab.WORKOUT) { tab = Tab.WORKOUT }
    // One scroll state per tab so switching tabs keeps each tab's position.
    val historyList = rememberLazyListState()
    val settingsList = rememberLazyListState()

    if (stats.status == WorkoutStatus.FINISHED) {
        SummaryScreen(
            stats = stats,
            minRecordSec = controller.workout.minimumRecordSec,
            onSave = { controller.workout.reset() },
            onDiscard = { controller.workout.discard() },
        )
        return
    }
    if (inSession) {
        var pedalling by remember(state.protocol) { mutableStateOf(controller.demoPedalling) }
        WorkoutScreen(
            state = state,
            stats = stats,
            tracker = controller.workout,
            screenKeptOn = active,
            demoPedalling = pedalling,
            onDemoPedalling = {
                pedalling = it
                controller.demoPedalling = it
            },
            onSetResistance = { controller.setResistance(it) },
            onDisconnect = { controller.disconnect() },
        )
        return
    }

    Scaffold(
        containerColor = Palette.background,
        bottomBar = { BottomBar(tab, onSelect = { tab = it }) },
    ) { padding ->
        val modifier = Modifier.fillMaxSize().padding(padding)
        when (tab) {
            Tab.WORKOUT -> HomeScreen(
                modifier = modifier,
                state = state,
                stats = stats,
                devices = devices,
                lastName = controller.settings.lastDeviceName ?: controller.settings.lastDeviceAddress,
                likelyMachine = { controller.likelyMachine(it) },
                onConnectLast = { withBluetooth { controller.connectLast() } },
                onScan = { withBluetooth { controller.startScan() } },
                onStopScan = { controller.stopScan() },
                onConnect = { d -> withBluetooth { controller.connect(d.address, d.name) } },
                // Demo mode needs no Bluetooth permission (spec demo-mode, req 1.2).
                onDemo = { controller.startDemo(it) },
                onFinishWorkout = { controller.workout.finish() },
            )
            Tab.HISTORY -> TabColumn(modifier, historyList) {
                item { HistoryHeader(hasRecords = history.isNotEmpty(), onClear = { controller.workout.clearHistory() }) }
                items(history) { HistoryRow(it) }
            }
            Tab.SETTINGS -> TabColumn(modifier, settingsList) {
                item { SettingsCard(controller) }
                item { DebugCard(controller, logs, connected = state.phase == ConnectionPhase.READY) }
            }
        }
    }
}

@Composable
private fun TabColumn(modifier: Modifier, listState: LazyListState, content: LazyListScope.() -> Unit) {
    LazyColumn(
        modifier = modifier,
        state = listState,
        contentPadding = PaddingValues(horizontal = 20.dp, vertical = 16.dp),
        verticalArrangement = Arrangement.spacedBy(12.dp),
        content = content,
    )
}

@Composable
private fun BottomBar(selected: Tab, onSelect: (Tab) -> Unit) {
    NavigationBar(containerColor = Palette.card, tonalElevation = 0.dp) {
        Tab.entries.forEach { t ->
            NavigationBarItem(
                selected = t == selected,
                onClick = { onSelect(t) },
                icon = { Icon(t.icon, contentDescription = null) },
                label = { Text(stringResource(t.labelRes)) },
                colors = NavigationBarItemDefaults.colors(
                    selectedIconColor = Palette.accent,
                    selectedTextColor = Palette.accent,
                    indicatorColor = Palette.control,
                    unselectedIconColor = Palette.textSecondary,
                    unselectedTextColor = Palette.textSecondary,
                ),
            )
        }
    }
}

@Composable
private fun HistoryHeader(hasRecords: Boolean, onClear: () -> Unit) {
    Column {
        Row(Modifier.fillMaxWidth().height(48.dp), verticalAlignment = Alignment.CenterVertically) {
            Text(
                stringResource(R.string.card_history),
                fontWeight = FontWeight.Bold,
                fontSize = 28.sp,
                color = Palette.text,
                modifier = Modifier.weight(1f),
            )
            if (hasRecords) {
                TextButton(onClick = onClear) { Text(stringResource(R.string.action_clear_history), color = Palette.textSecondary) }
            }
        }
        if (!hasRecords) {
            Spacer(Modifier.height(8.dp))
            Hint(stringResource(R.string.history_empty))
        }
    }
}

@Composable
private fun HistoryRow(r: WorkoutRecord) {
    val fmt = remember { java.text.SimpleDateFormat("MM-dd HH:mm", java.util.Locale.getDefault()) }
    DarkCard(padding = 16.dp) {
        Text(
            stringResource(
                R.string.history_line,
                fmt.format(java.util.Date(r.startedAt)),
                formatDuration(r.activeSec),
                formatDistance(r.distanceM),
                r.calories,
            ),
            color = Palette.text,
            fontWeight = FontWeight.Medium,
            style = TabularNumbers,
        )
        // Machine family first, then the family's movement average (req 6.4).
        val movement = when (r.family) {
            MachineFamily.ROWER -> listOfNotNull(
                r.strokes?.let { stringResource(R.string.stat_strokes, it) },
                stringResource(R.string.stat_avg_spm, r.avgRpm),
            )
            MachineFamily.TREADMILL -> listOf(stringResource(R.string.stat_avg_speed, r.avgRpm))
            else -> listOf(
                stringResource(R.string.stat_avg_rpm, r.avgRpm),
                stringResource(R.string.stat_avg_resistance, r.avgResistance),
            )
        }
        Text(
            (
                listOf(stringResource(r.family.labelRes)) + movement + listOfNotNull(
                    r.avgHeartRate?.let { stringResource(R.string.stat_avg_hr, it) },
                    r.maxHeartRate?.let { stringResource(R.string.stat_max_hr, it) },
                )
                ).joinToString(" · "),
            fontSize = 13.sp,
            color = Palette.textSecondary,
        )
    }
}

@Composable
private fun SettingsCard(controller: EllipticalController) {
    val s = controller.settings
    SectionCard(stringResource(R.string.card_settings)) {
        var protocol by remember { mutableStateOf(s.protocolChoice) }
        Text(stringResource(R.string.settings_protocol), fontWeight = FontWeight.Medium)
        ProtocolChoice.entries.forEach { c ->
            RadioRow(stringResource(c.labelRes), protocol == c) { protocol = c; s.protocolChoice = c }
        }
        HorizontalDivider()

        var enc by remember { mutableStateOf(s.ftmsEncoding) }
        Text(stringResource(R.string.settings_ftms_encoding), fontWeight = FontWeight.Medium)
        FtmsResistanceEncoding.entries.forEach { e ->
            RadioRow(stringResource(e.labelRes), enc == e) { enc = e; s.ftmsEncoding = e }
        }
        HorizontalDivider()

        var algo by remember { mutableStateOf(s.calorieAlgorithm) }
        Text(stringResource(R.string.settings_calorie_algorithm), fontWeight = FontWeight.Medium)
        CalorieAlgorithm.entries.forEach { a ->
            RadioRow(stringResource(a.labelRes), algo == a) { algo = a; s.calorieAlgorithm = a }
        }
        HorizontalDivider()

        var weight by remember { mutableStateOf(s.userWeightKg.toString()) }
        var maxOverride by remember { mutableStateOf(s.maxResistanceOverride.toString()) }
        var factor by remember { mutableStateOf(s.calorieFactorPercent.toString()) }
        var autoPause by remember { mutableStateOf(s.autoPauseSec.toString()) }
        OutlinedTextField(
            value = weight,
            onValueChange = { weight = it.filter(Char::isDigit).take(3) },
            label = { Text(stringResource(R.string.settings_weight)) },
            keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Number),
            singleLine = true,
            modifier = Modifier.fillMaxWidth(),
        )
        OutlinedTextField(
            value = maxOverride,
            onValueChange = { maxOverride = it.filter(Char::isDigit).take(3) },
            label = { Text(stringResource(R.string.settings_max_override)) },
            keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Number),
            singleLine = true,
            modifier = Modifier.fillMaxWidth(),
        )
        OutlinedTextField(
            value = factor,
            onValueChange = { factor = it.filter(Char::isDigit).take(3) },
            label = { Text(stringResource(R.string.settings_calorie_factor)) },
            keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Number),
            singleLine = true,
            modifier = Modifier.fillMaxWidth(),
        )
        OutlinedTextField(
            value = autoPause,
            onValueChange = { autoPause = it.filter(Char::isDigit).take(3) },
            label = { Text(stringResource(R.string.settings_auto_pause)) },
            keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Number),
            singleLine = true,
            modifier = Modifier.fillMaxWidth(),
        )
        Button(onClick = {
            weight.toIntOrNull()?.let { s.userWeightKg = it }
            maxOverride.toIntOrNull()?.let { s.maxResistanceOverride = it }
            factor.toIntOrNull()?.let { s.calorieFactorPercent = it }
            autoPause.toIntOrNull()?.let { s.autoPauseSec = it }
            weight = s.userWeightKg.toString()
            factor = s.calorieFactorPercent.toString()
            autoPause = s.autoPauseSec.toString()
            controller.refreshRange()
        }) { Text(stringResource(R.string.action_save)) }
        HorizontalDivider()

        var reconnect by remember { mutableStateOf(s.autoReconnect) }
        SwitchRow(stringResource(R.string.settings_auto_reconnect), reconnect) { reconnect = it; s.autoReconnect = it }
        var verbose by remember { mutableStateOf(controller.verboseNotify) }
        SwitchRow(stringResource(R.string.settings_verbose), verbose) { verbose = it; controller.verboseNotify = it }
    }
}

@Composable
private fun RadioRow(label: String, selected: Boolean, onClick: () -> Unit) {
    Row(
        Modifier.fillMaxWidth().clickable(onClick = onClick),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        RadioButton(selected = selected, onClick = onClick)
        Text(label)
    }
}

@Composable
private fun SwitchRow(label: String, checked: Boolean, onChange: (Boolean) -> Unit) {
    Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
        Text(label, modifier = Modifier.weight(1f))
        Switch(checked = checked, onCheckedChange = onChange)
    }
}

@Composable
private fun DebugCard(controller: EllipticalController, logs: List<String>, connected: Boolean) {
    var expanded by remember { mutableStateOf(false) }
    val clipboard = LocalClipboardManager.current
    SectionCard(stringResource(R.string.card_debug)) {
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
            TextButton(onClick = { expanded = !expanded }) {
                Text(if (expanded) stringResource(R.string.action_collapse) else stringResource(R.string.action_expand))
            }
            TextButton(onClick = { clipboard.setText(AnnotatedString(controller.logForSharing())) }) {
                Text(stringResource(R.string.action_copy_log))
            }
            TextButton(onClick = { controller.clearLogs() }) { Text(stringResource(R.string.action_clear)) }
        }
        if (!expanded) {
            logs.lastOrNull()?.let { Text(it, fontFamily = FontFamily.Monospace, fontSize = 11.sp, maxLines = 2) }
            return@SectionCard
        }
        if (connected) {
            var ch by remember { mutableStateOf("880f") }
            var hex by remember { mutableStateOf("") }
            var result by remember { mutableStateOf<String?>(null) }
            Text(stringResource(R.string.debug_raw_title), fontWeight = FontWeight.Medium)
            Row(horizontalArrangement = Arrangement.spacedBy(8.dp), verticalAlignment = Alignment.CenterVertically) {
                OutlinedTextField(
                    value = ch,
                    onValueChange = { ch = it.trim() },
                    label = { Text(stringResource(R.string.debug_characteristic)) },
                    singleLine = true,
                    modifier = Modifier.width(96.dp),
                )
                OutlinedTextField(
                    value = hex,
                    onValueChange = { hex = it },
                    label = { Text(stringResource(R.string.debug_hex_hint)) },
                    singleLine = true,
                    modifier = Modifier.weight(1f),
                )
            }
            val queued = stringResource(R.string.debug_queued)
            Button(onClick = { result = controller.sendRaw(ch, hex) ?: queued }) { Text(stringResource(R.string.action_send)) }
            result?.let { Hint(it) }
            HorizontalDivider()
        }
        Spacer(Modifier.height(4.dp))
        logs.takeLast(150).asReversed().forEach {
            Text(it, fontFamily = FontFamily.Monospace, fontSize = 11.sp, lineHeight = 14.sp)
        }
    }
}
