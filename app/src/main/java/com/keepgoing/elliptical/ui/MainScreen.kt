package com.keepgoing.elliptical.ui

import android.app.Activity
import android.content.pm.ActivityInfo
import android.widget.Toast
import androidx.activity.compose.BackHandler
import androidx.compose.foundation.background
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.RowScope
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
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Add
import androidx.compose.material.icons.filled.Bolt
import androidx.compose.material.icons.filled.ChevronRight
import androidx.compose.material.icons.filled.Edit
import androidx.compose.material.icons.filled.Home
import androidx.compose.material.icons.filled.Pause
import androidx.compose.material.icons.filled.Person
import androidx.compose.material.icons.filled.Refresh
import androidx.compose.material.icons.filled.Tune
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.NavigationBar
import androidx.compose.material3.NavigationBarItem
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.RadioButton
import androidx.compose.material3.Scaffold
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.DisposableEffect
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalView
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.SpanStyle
import androidx.compose.ui.text.buildAnnotatedString
import androidx.compose.ui.text.withStyle
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.lifecycle.compose.collectAsStateWithLifecycle
import com.keepgoing.elliptical.EllipticalController
import com.keepgoing.elliptical.R
import com.keepgoing.elliptical.model.ConnectionPhase
import com.keepgoing.elliptical.model.MachineFamily
import com.keepgoing.elliptical.model.MachineState
import com.keepgoing.elliptical.model.WorkoutRecord
import com.keepgoing.elliptical.model.WorkoutStats
import com.keepgoing.elliptical.model.WorkoutStatus
import com.keepgoing.elliptical.workout.WorkoutTracker
import java.util.Calendar

private enum class Tab { HOME, SPORT, ME }
private enum class Page { TABS, WORKOUT, SUMMARY, ADVANCED }

/**
 * Main screen: bottom navigation switches between Home / Sport / Me. Tapping
 * 自由踏 on the Sport tab opens the landscape workout; finishing a workout
 * opens the summary page. All original Compose code.
 */
@Composable
fun MainScreen(controller: EllipticalController, withBluetooth: (() -> Unit) -> Unit) {
    val state by controller.state.collectAsStateWithLifecycle()
    val devices by controller.devices.collectAsStateWithLifecycle()
    val logs by controller.logs.collectAsStateWithLifecycle()
    val stats by controller.workout.stats.collectAsStateWithLifecycle()
    val history by controller.workout.history.collectAsStateWithLifecycle()
    val context = LocalContext.current
    val activity = context as? Activity

    var tab by rememberSaveable { mutableStateOf(Tab.HOME) }
    var page by remember { mutableStateOf(Page.TABS) }
    var homeAutoScanned by remember { mutableStateOf(false) }
    var summaryStats by remember { mutableStateOf<WorkoutStats?>(null) }
    var targetMinutes by remember { mutableStateOf(0) }
    var targetRpm by remember { mutableStateOf(60) }

    val view = LocalView.current
    val active = state.phase == ConnectionPhase.READY || state.phase == ConnectionPhase.RECONNECTING
    DisposableEffect(active) {
        view.keepScreenOn = active
        onDispose { view.keepScreenOn = false }
    }

    // Landscape only during the workout; portrait everywhere else. The manifest
    // declares configChanges so rotating does not recreate the activity.
    DisposableEffect(page) {
        activity?.requestedOrientation =
            if (page == Page.WORKOUT) ActivityInfo.SCREEN_ORIENTATION_LANDSCAPE
            else ActivityInfo.SCREEN_ORIENTATION_PORTRAIT
        onDispose { }
    }

    // Finishing a workout opens the summary page.
    LaunchedEffect(stats.status) {
        if (stats.status == WorkoutStatus.FINISHED && page == Page.WORKOUT) {
            summaryStats = stats
            page = Page.SUMMARY
        }
    }

    BackHandler(enabled = page != Page.TABS) {
        when (page) {
            Page.WORKOUT -> {
                if (stats.status == WorkoutStatus.RUNNING) controller.workout.pause()
                page = Page.TABS
            }
            Page.SUMMARY -> {
                controller.workout.reset()
                summaryStats = null
                page = Page.TABS
                tab = Tab.SPORT
            }
            Page.ADVANCED -> page = Page.TABS
            else -> {}
        }
    }

    fun enterWorkout() {
        if (state.phase != ConnectionPhase.READY && stats.status == WorkoutStatus.IDLE) {
            Toast.makeText(context, R.string.toast_connect_first, Toast.LENGTH_SHORT).show()
            tab = Tab.HOME
            return
        }
        when (stats.status) {
            WorkoutStatus.FINISHED -> {
                controller.workout.reset()
                controller.workout.start()
            }
            WorkoutStatus.IDLE -> controller.workout.start()
            else -> {}
        }
        summaryStats = null
        page = Page.WORKOUT
    }

    when (page) {
        Page.WORKOUT -> LandscapeWorkout(
            state = state,
            stats = stats,
            tracker = controller.workout,
            targetMinutes = targetMinutes,
            targetRpm = targetRpm,
            onTargetRpmChange = { targetRpm = it },
            onSetResistance = { controller.setResistance(it) },
            onExit = {
                if (stats.status == WorkoutStatus.RUNNING) controller.workout.pause()
                page = Page.TABS
            },
        )
        Page.SUMMARY -> summaryStats?.let { s ->
            WorkoutSummary(
                stats = s,
                deviceName = state.deviceName,
                nickname = controller.settings.nickname,
                onViewHistory = {
                    page = Page.TABS
                    tab = Tab.ME
                },
                onClose = {
                    controller.workout.reset()
                    summaryStats = null
                    page = Page.TABS
                    tab = Tab.SPORT
                },
            )
        }
        Page.ADVANCED -> AdvancedSettingsPage(
            controller = controller,
            logs = logs,
            onBack = { page = Page.TABS },
        )
        Page.TABS -> {
            val todayStart = remember {
                Calendar.getInstance().apply {
                    set(Calendar.HOUR_OF_DAY, 0)
                    set(Calendar.MINUTE, 0)
                    set(Calendar.SECOND, 0)
                    set(Calendar.MILLISECOND, 0)
                }.timeInMillis
            }
            val todayRecords = history.filter { it.startedAt >= todayStart }
            val sessionActive = stats.status == WorkoutStatus.RUNNING ||
                stats.status == WorkoutStatus.PAUSED || stats.status == WorkoutStatus.AUTO_PAUSED
            val todayKcal = todayRecords.sumOf { it.calories } +
                if (sessionActive) stats.calories else 0.0

            Scaffold(
                bottomBar = {
                    NavigationBar(containerColor = MaterialTheme.colorScheme.surface) {
                        NavigationBarItem(
                            selected = tab == Tab.HOME,
                            onClick = { tab = Tab.HOME },
                            icon = { Icon(Icons.Filled.Home, contentDescription = null) },
                            label = { Text(stringResource(R.string.nav_home)) },
                        )
                        NavigationBarItem(
                            selected = tab == Tab.SPORT,
                            onClick = { tab = Tab.SPORT },
                            icon = { Icon(Icons.Filled.Bolt, contentDescription = null) },
                            label = { Text(stringResource(R.string.nav_sport)) },
                        )
                        NavigationBarItem(
                            selected = tab == Tab.ME,
                            onClick = { tab = Tab.ME },
                            icon = { Icon(Icons.Filled.Person, contentDescription = null) },
                            label = { Text(stringResource(R.string.nav_me)) },
                        )
                    }
                },
            ) { padding ->
                Box(Modifier.padding(padding)) {
                    when (tab) {
                        Tab.HOME -> HomeTab(
                            controller = controller,
                            state = state,
                            devices = devices,
                            history = history,
                            sessionActive = sessionActive,
                            withBluetooth = withBluetooth,
                            onQuickStart = { minutes ->
                                targetMinutes = minutes
                                enterWorkout()
                            },
                            onStartWorkout = { enterWorkout() },
                            autoScan = !homeAutoScanned,
                            onAutoScanDone = { homeAutoScanned = true },
                        )
                        Tab.SPORT -> SportTab(
                            controller = controller,
                            state = state,
                            todayKcal = todayKcal,
                            running = stats.status == WorkoutStatus.RUNNING ||
                                stats.status == WorkoutStatus.AUTO_PAUSED,
                            runningTime = formatDuration(stats.activeSec),
                            targetMinutes = targetMinutes,
                            onTargetChange = { targetMinutes = it },
                            onFreeRide = { enterWorkout() },
                            onGoHome = { tab = Tab.HOME },
                            onOpenSettings = { tab = Tab.ME },
                        )
                        Tab.ME -> MeTab(
                            controller,
                            state,
                            history,
                            onOpenAdvanced = { page = Page.ADVANCED },
                        )
                    }
                }
            }
        }
    }
}

internal fun formatDuration(sec: Int): String =
    if (sec >= 3600) "%d:%02d:%02d".format(sec / 3600, sec % 3600 / 60, sec % 60) else "%02d:%02d".format(sec / 60, sec % 60)

@Composable
internal fun formatDistance(m: Double): String =
    if (m >= 1000) stringResource(R.string.unit_km, m / 1000) else stringResource(R.string.unit_m, m)

@Composable
internal fun SectionCard(title: String, content: @Composable () -> Unit) {
    Card(
        modifier = Modifier.fillMaxWidth(),
        shape = RoundedCornerShape(16.dp),
        colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.surface),
        elevation = CardDefaults.cardElevation(defaultElevation = 1.dp),
    ) {
        Column(Modifier.padding(16.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
            Text(title, fontWeight = FontWeight.SemiBold, fontSize = 16.sp)
            content()
        }
    }
}

// ------------------------------------------------------------------ Me tab

@Composable
private fun MeTab(
    controller: EllipticalController,
    state: MachineState,
    history: List<WorkoutRecord>,
    onOpenAdvanced: () -> Unit,
) {
    val settings = controller.settings
    var showNicknameDialog by remember { mutableStateOf(false) }
    var showWeightDialog by remember { mutableStateOf(false) }
    var showPauseDialog by remember { mutableStateOf(false) }
    var reconnect by remember { mutableStateOf(settings.autoReconnect) }
    // Read on each composition so edits elsewhere show up immediately.
    val nickname = settings.nickname
    LazyColumn(
        modifier = Modifier.fillMaxSize().background(MaterialTheme.colorScheme.background).safeDrawingPadding(),
        contentPadding = PaddingValues(16.dp),
        verticalArrangement = Arrangement.spacedBy(12.dp),
    ) {
        item {
            // Profile card: avatar with a small "+" badge, nickname, device name.
            Card(
                shape = RoundedCornerShape(20.dp),
                colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.surface),
                modifier = Modifier.fillMaxWidth(),
            ) {
                Row(Modifier.padding(16.dp), verticalAlignment = Alignment.CenterVertically) {
                    Box(
                        Modifier.size(64.dp).clickable { showNicknameDialog = true },
                    ) {
                        Box(
                            Modifier.size(64.dp).background(SportSurfaceVariant, CircleShape),
                            contentAlignment = Alignment.Center,
                        ) {
                            Icon(
                                Icons.Filled.Person,
                                contentDescription = null,
                                tint = SportTextSecondary,
                                modifier = Modifier.size(36.dp),
                            )
                        }
                        Box(
                            Modifier.size(22.dp).background(SportYellow, CircleShape)
                                .align(Alignment.BottomEnd),
                            contentAlignment = Alignment.Center,
                        ) {
                            Icon(
                                Icons.Filled.Add,
                                contentDescription = null,
                                tint = SportBackground,
                                modifier = Modifier.size(14.dp),
                            )
                        }
                    }
                    Spacer(Modifier.width(14.dp))
                    Column(Modifier.weight(1f)) {
                        Text(nickname, fontSize = 20.sp, fontWeight = FontWeight.Bold, color = Color.White)
                        Text(
                            state.deviceName ?: stringResource(R.string.summary_device),
                            style = MaterialTheme.typography.bodySmall,
                            color = SportTextSecondary,
                        )
                    }
                    IconButton(onClick = { showNicknameDialog = true }) {
                        Icon(
                            Icons.Filled.Edit,
                            contentDescription = stringResource(R.string.action_edit),
                            tint = SportTextSecondary,
                        )
                    }
                }
            }
        }
        item {
            // Weight card: big current weight, gap to target, initial/target below.
            Card(
                shape = RoundedCornerShape(20.dp),
                colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.surface),
                modifier = Modifier.fillMaxWidth(),
            ) {
                Column(Modifier.padding(16.dp)) {
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Text(
                            stringResource(R.string.profile_weight),
                            fontSize = 16.sp,
                            fontWeight = FontWeight.Bold,
                            color = Color.White,
                        )
                        Spacer(Modifier.weight(1f))
                        TextButton(
                            onClick = { showWeightDialog = true },
                            contentPadding = PaddingValues(0.dp),
                        ) {
                            Text(
                                stringResource(R.string.me_update_weight),
                                color = SportYellow,
                                fontSize = 15.sp,
                                fontWeight = FontWeight.Medium,
                            )
                        }
                    }
                    Row(verticalAlignment = Alignment.Bottom) {
                        Text(
                            "${settings.userWeightKg}",
                            fontSize = 44.sp,
                            fontWeight = FontWeight.Bold,
                            color = Color.White,
                        )
                        Text(
                            " kg",
                            fontSize = 16.sp,
                            color = SportTextSecondary,
                            modifier = Modifier.padding(bottom = 8.dp),
                        )
                    }
                    val diff = settings.userWeightKg - settings.targetWeightKg
                    if (diff > 0) {
                        val full = stringResource(R.string.me_weight_diff, diff)
                        val num = "%.1f kg".format(diff)
                        val idx = full.indexOf(num)
                        Text(
                            buildAnnotatedString {
                                if (idx >= 0) {
                                    append(full.substring(0, idx))
                                    withStyle(SpanStyle(color = SportYellow, fontWeight = FontWeight.Bold)) {
                                        append(num)
                                    }
                                    append(full.substring(idx + num.length))
                                } else {
                                    append(full)
                                }
                            },
                            fontSize = 15.sp,
                            color = Color.White,
                        )
                    } else {
                        Text(
                            stringResource(R.string.me_weight_reached),
                            fontSize = 15.sp,
                            color = SportGreen,
                        )
                    }
                    Spacer(Modifier.height(12.dp))
                    HorizontalDivider(color = Color.White.copy(alpha = 0.08f))
                    Spacer(Modifier.height(12.dp))
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Column(Modifier.weight(1f)) {
                            Text(
                                stringResource(R.string.weight_initial),
                                style = MaterialTheme.typography.bodySmall,
                                color = SportTextSecondary,
                            )
                            Text(
                                "%.1f kg".format(settings.initialWeightKg),
                                fontSize = 18.sp,
                                fontWeight = FontWeight.Bold,
                                color = Color.White,
                            )
                        }
                        Box(
                            Modifier.width(1.dp).height(40.dp)
                                .background(Color.White.copy(alpha = 0.08f)),
                        )
                        Column(Modifier.weight(1f).padding(start = 16.dp)) {
                            Text(
                                stringResource(R.string.weight_target),
                                style = MaterialTheme.typography.bodySmall,
                                color = SportTextSecondary,
                            )
                            Text(
                                "%.1f kg".format(settings.targetWeightKg),
                                fontSize = 18.sp,
                                fontWeight = FontWeight.Bold,
                                color = Color.White,
                            )
                        }
                    }
                }
            }
        }
        item {
            Text(
                stringResource(R.string.card_settings),
                fontSize = 18.sp,
                fontWeight = FontWeight.Bold,
                color = Color.White,
                modifier = Modifier.padding(top = 4.dp),
            )
        }
        item {
            // Settings card: only the three daily items; the rest is in Advanced.
            Card(
                shape = RoundedCornerShape(20.dp),
                colors = CardDefaults.cardColors(containerColor = MaterialTheme.colorScheme.surface),
                modifier = Modifier.fillMaxWidth(),
            ) {
                Column {
                    MeSettingRow(
                        icon = Icons.Filled.Refresh,
                        titleRes = R.string.settings_auto_reconnect,
                        subRes = R.string.me_auto_reconnect_sub,
                    ) {
                        Switch(
                            checked = reconnect,
                            onCheckedChange = { reconnect = it; settings.autoReconnect = it },
                        )
                    }
                    HorizontalDivider(color = Color.White.copy(alpha = 0.08f))
                    MeSettingRow(
                        icon = Icons.Filled.Pause,
                        titleRes = R.string.me_auto_pause,
                        subRes = R.string.me_auto_pause_sub,
                        onClick = { showPauseDialog = true },
                    ) {
                        Text(
                            if (settings.autoPauseSec <= 0) stringResource(R.string.me_pause_never)
                            else stringResource(R.string.me_pause_sec, settings.autoPauseSec),
                            fontSize = 15.sp,
                            color = Color.White,
                        )
                        Spacer(Modifier.width(4.dp))
                        Icon(Icons.Filled.ChevronRight, contentDescription = null, tint = SportTextSecondary)
                    }
                    HorizontalDivider(color = Color.White.copy(alpha = 0.08f))
                    MeSettingRow(
                        icon = Icons.Filled.Tune,
                        titleRes = R.string.adv_title,
                        subRes = R.string.me_adv_sub,
                        onClick = onOpenAdvanced,
                    ) {
                        Icon(Icons.Filled.ChevronRight, contentDescription = null, tint = SportTextSecondary)
                    }
                }
            }
        }
        if (history.isNotEmpty()) item { HistoryCard(history, onClear = { controller.workout.clearHistory() }) }
    }

    if (showNicknameDialog) {
        var draft by remember { mutableStateOf(nickname) }
        AlertDialog(
            onDismissRequest = { showNicknameDialog = false },
            title = { Text(stringResource(R.string.dialog_nickname_title)) },
            text = {
                OutlinedTextField(
                    value = draft,
                    onValueChange = { draft = it },
                    singleLine = true,
                    modifier = Modifier.fillMaxWidth(),
                )
            },
            confirmButton = {
                TextButton(onClick = {
                    settings.nickname = draft
                    showNicknameDialog = false
                }) { Text(stringResource(R.string.action_save)) }
            },
            dismissButton = {
                TextButton(onClick = { showNicknameDialog = false }) { Text(stringResource(R.string.action_cancel)) }
            },
        )
    }
    if (showWeightDialog) {
        var current by remember { mutableStateOf(settings.userWeightKg.toString()) }
        var initial by remember { mutableStateOf("%.1f".format(settings.initialWeightKg)) }
        var target by remember { mutableStateOf("%.1f".format(settings.targetWeightKg)) }
        AlertDialog(
            onDismissRequest = { showWeightDialog = false },
            title = { Text(stringResource(R.string.dialog_weight_title)) },
            text = {
                Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    OutlinedTextField(
                        value = current,
                        onValueChange = { current = it.filter { c -> c.isDigit() } .take(3) },
                        label = { Text(stringResource(R.string.weight_current)) },
                        keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Number),
                        singleLine = true,
                        modifier = Modifier.fillMaxWidth(),
                    )
                    OutlinedTextField(
                        value = initial,
                        onValueChange = { initial = it.filter { c -> c.isDigit() || c == '.' }.take(5) },
                        label = { Text(stringResource(R.string.weight_initial)) },
                        keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Decimal),
                        singleLine = true,
                        modifier = Modifier.fillMaxWidth(),
                    )
                    OutlinedTextField(
                        value = target,
                        onValueChange = { target = it.filter { c -> c.isDigit() || c == '.' }.take(5) },
                        label = { Text(stringResource(R.string.weight_target)) },
                        keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Decimal),
                        singleLine = true,
                        modifier = Modifier.fillMaxWidth(),
                    )
                }
            },
            confirmButton = {
                TextButton(onClick = {
                    current.toIntOrNull()?.let { settings.userWeightKg = it }
                    initial.toFloatOrNull()?.let { settings.initialWeightKg = it }
                    target.toFloatOrNull()?.let { settings.targetWeightKg = it }
                    showWeightDialog = false
                }) { Text(stringResource(R.string.action_save)) }
            },
            dismissButton = {
                TextButton(onClick = { showWeightDialog = false }) { Text(stringResource(R.string.action_cancel)) }
            },
        )
    }
    if (showPauseDialog) {
        val options = listOf(0, 30, 60, 90, 120)
        AlertDialog(
            onDismissRequest = { showPauseDialog = false },
            title = { Text(stringResource(R.string.me_auto_pause)) },
            text = {
                Column {
                    options.forEach { sec ->
                        RadioRow(
                            label = if (sec == 0) stringResource(R.string.me_pause_never)
                            else stringResource(R.string.me_pause_sec, sec),
                            selected = settings.autoPauseSec == sec,
                        ) {
                            settings.autoPauseSec = sec
                            showPauseDialog = false
                        }
                    }
                }
            },
            confirmButton = {},
            dismissButton = {
                TextButton(onClick = { showPauseDialog = false }) { Text(stringResource(R.string.action_cancel)) }
            },
        )
    }
}

// ------------------------------------------------------------------ shared cards

@Composable
internal fun HistoryCard(history: List<WorkoutRecord>, onClear: () -> Unit) {
    var expanded by remember { mutableStateOf(false) }
    val fmt = remember { java.text.SimpleDateFormat("MM-dd HH:mm", java.util.Locale.getDefault()) }
    SectionCard(stringResource(R.string.card_history)) {
        val shown = if (expanded) history else history.take(3)
        shown.forEach { r ->
            Column {
                Text(
                    stringResource(
                        R.string.history_line,
                        fmt.format(java.util.Date(r.startedAt)),
                        formatDuration(r.activeSec),
                        formatDistance(r.distanceM),
                        r.calories,
                    ),
                    fontWeight = FontWeight.Medium,
                )
                // Machine family first, then the family's movement average (spec multi-machine, req 6.4).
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
                    style = MaterialTheme.typography.bodySmall,
                    color = SportTextSecondary,
                )
            }
        }
        Row {
            if (history.size > 3) {
                TextButton(onClick = { expanded = !expanded }) {
                    Text(if (expanded) stringResource(R.string.action_collapse) else stringResource(R.string.action_show_all, history.size))
                }
            }
            TextButton(onClick = onClear) { Text(stringResource(R.string.action_clear_history)) }
        }
    }
}

@Composable
internal fun RadioRow(label: String, selected: Boolean, onClick: () -> Unit) {
    Row(
        Modifier.fillMaxWidth().clickable(onClick = onClick),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        RadioButton(selected = selected, onClick = onClick)
        Text(label)
    }
}

@Composable
internal fun SwitchRow(label: String, checked: Boolean, onChange: (Boolean) -> Unit) {
    Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
        Text(label, modifier = Modifier.weight(1f))
        Switch(checked = checked, onCheckedChange = onChange)
    }
}

@Composable
private fun MeSettingRow(
    icon: ImageVector,
    @androidx.annotation.StringRes titleRes: Int,
    @androidx.annotation.StringRes subRes: Int,
    onClick: (() -> Unit)? = null,
    trailing: @Composable RowScope.() -> Unit,
) {
    Row(
        Modifier.fillMaxWidth()
            .then(if (onClick != null) Modifier.clickable(onClick = onClick) else Modifier)
            .padding(16.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Box(
            Modifier.size(44.dp).background(SportSurfaceVariant, RoundedCornerShape(12.dp)),
            contentAlignment = Alignment.Center,
        ) {
            Icon(icon, contentDescription = null, tint = SportYellow, modifier = Modifier.size(24.dp))
        }
        Spacer(Modifier.width(12.dp))
        Column(Modifier.weight(1f)) {
            Text(stringResource(titleRes), fontSize = 16.sp, fontWeight = FontWeight.Bold, color = Color.White)
            Text(stringResource(subRes), fontSize = 13.sp, color = SportTextSecondary)
        }
        trailing()
    }
}

