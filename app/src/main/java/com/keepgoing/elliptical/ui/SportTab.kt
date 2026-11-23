package com.keepgoing.elliptical.ui

import androidx.compose.foundation.background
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
import androidx.compose.foundation.layout.offset
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawingPadding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.Bluetooth
import androidx.compose.material.icons.filled.ChevronRight
import androidx.compose.material.icons.filled.Flag
import androidx.compose.material.icons.filled.Settings
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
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
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.keepgoing.elliptical.EllipticalController
import com.keepgoing.elliptical.R
import com.keepgoing.elliptical.model.ConnectionPhase
import com.keepgoing.elliptical.model.MachineState

/**
 * Sport tab: Bluetooth and settings shortcuts, weight rows, the big 自由踏
 * banner, and the demo-mode switch. Only local features are shown — nothing
 * here needs a vendor's servers.
 */
@Composable
fun SportTab(
    controller: EllipticalController,
    state: MachineState,
    todayKcal: Double,
    running: Boolean,
    runningTime: String,
    targetMinutes: Int,
    onTargetChange: (Int) -> Unit,
    onFreeRide: () -> Unit,
    onGoHome: () -> Unit,
    onOpenSettings: () -> Unit,
) {
    val settings = controller.settings
    var showTargetDialog by remember { mutableStateOf(false) }

    LazyColumn(
        modifier = Modifier.fillMaxSize().background(SportBackground).safeDrawingPadding(),
        contentPadding = PaddingValues(16.dp),
        verticalArrangement = Arrangement.spacedBy(14.dp),
    ) {
        item {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Spacer(Modifier.weight(1f))
                IconButton(
                    onClick = onGoHome,
                    modifier = Modifier.size(44.dp).background(
                        if (state.phase == ConnectionPhase.READY) SportYellow else SportSurfaceVariant,
                        CircleShape,
                    ),
                ) {
                    Icon(
                        Icons.Filled.Bluetooth,
                        contentDescription = null,
                        tint = if (state.phase == ConnectionPhase.READY) SportBackground else Color.White,
                    )
                }
                Spacer(Modifier.width(10.dp))
                IconButton(
                    onClick = onOpenSettings,
                    modifier = Modifier.size(44.dp).background(SportSurfaceVariant, CircleShape),
                ) {
                    Icon(Icons.Filled.Settings, contentDescription = null, tint = Color.White)
                }
            }
        }
        item {
            Row(Modifier.fillMaxWidth()) {
                Column(Modifier.weight(1f)) {
                    Text(stringResource(R.string.sport_current_weight), color = SportTextSecondary, fontSize = 14.sp)
                    Row(verticalAlignment = Alignment.Bottom) {
                        Text("${settings.userWeightKg}", color = Color.White, fontSize = 26.sp, fontWeight = FontWeight.Bold)
                        Text(" kg", color = SportTextSecondary, fontSize = 14.sp)
                    }
                }
                Column(Modifier.weight(1f)) {
                    Text(stringResource(R.string.sport_today_burn), color = SportTextSecondary, fontSize = 14.sp)
                    Row(verticalAlignment = Alignment.Bottom) {
                        Text("%.0f".format(todayKcal), color = Color.White, fontSize = 26.sp, fontWeight = FontWeight.Bold)
                        Text(" kcal", color = SportTextSecondary, fontSize = 14.sp)
                    }
                }
            }
        }
        item {
            Card(
                shape = RoundedCornerShape(16.dp),
                colors = CardDefaults.cardColors(containerColor = SportSurfaceVariant),
            ) {
                Row(Modifier.fillMaxWidth().padding(16.dp)) {
                    Column(Modifier.weight(1f)) {
                        Text(stringResource(R.string.sport_initial_weight), color = SportTextSecondary, fontSize = 14.sp)
                        Text("%.1f kg".format(settings.initialWeightKg), color = Color.White, fontSize = 20.sp, fontWeight = FontWeight.Bold)
                    }
                    Column(horizontalAlignment = Alignment.End) {
                        Text(stringResource(R.string.sport_target_weight), color = SportTextSecondary, fontSize = 14.sp)
                        Text("%.1f kg".format(settings.targetWeightKg), color = Color.White, fontSize = 20.sp, fontWeight = FontWeight.Bold)
                    }
                }
            }
        }
        item {
            Box(
                Modifier.fillMaxWidth().height(92.dp).clip(RoundedCornerShape(16.dp))
                    .background(Brush.linearGradient(listOf(Color(0xFFFFE155), Color(0xFFF5B81E))))
                    .clickable(onClick = onFreeRide)
                    .padding(horizontal = 20.dp),
                contentAlignment = Alignment.CenterStart,
            ) {
                Row(Modifier.fillMaxWidth(), verticalAlignment = Alignment.CenterVertically) {
                    Text(
                        if (running) stringResource(R.string.sport_in_progress, runningTime) else stringResource(R.string.sport_free_ride),
                        color = SportBackground,
                        fontSize = 30.sp,
                        fontWeight = FontWeight.Bold,
                    )
                    Icon(Icons.Filled.ChevronRight, contentDescription = null, tint = SportBackground, modifier = Modifier.size(28.dp))
                    Icon(Icons.Filled.ChevronRight, contentDescription = null, tint = SportBackground.copy(alpha = 0.6f), modifier = Modifier.size(28.dp).offset(x = (-14).dp))
                    Spacer(Modifier.weight(1f))
                    Column(
                        Modifier.clickable { showTargetDialog = true }.padding(8.dp),
                        horizontalAlignment = Alignment.CenterHorizontally,
                    ) {
                        Icon(Icons.Filled.Flag, contentDescription = null, tint = SportBackground, modifier = Modifier.size(26.dp))
                        Text(
                            if (targetMinutes > 0) stringResource(R.string.sport_target_set, targetMinutes)
                            else stringResource(R.string.sport_set_target),
                            color = SportBackground,
                            fontSize = 13.sp,
                        )
                    }
                }
            }
        }
        item { DemoCard(controller) }
    }

    if (showTargetDialog) {
        val options = listOf(0, 15, 30, 45, 60)
        AlertDialog(
            onDismissRequest = { showTargetDialog = false },
            title = { Text(stringResource(R.string.target_title)) },
            text = {
                Column {
                    options.forEach { minutes ->
                        RadioRow(
                            label = if (minutes == 0) stringResource(R.string.target_none)
                            else stringResource(R.string.target_minutes, minutes),
                            selected = targetMinutes == minutes,
                        ) {
                            onTargetChange(minutes)
                            showTargetDialog = false
                        }
                    }
                }
            },
            confirmButton = {},
            dismissButton = {
                TextButton(onClick = { showTargetDialog = false }) {
                    Text(stringResource(R.string.action_cancel))
                }
            },
        )
    }
}

@Composable
private fun DemoCard(controller: EllipticalController) {
    var pedalling by remember { mutableStateOf(controller.demoPedalling) }
    SectionCard(stringResource(R.string.card_demo)) {
        Text(
            stringResource(R.string.hint_demo),
            style = MaterialTheme.typography.bodySmall,
            color = SportTextSecondary,
        )
        SwitchRow(stringResource(R.string.label_pedalling), pedalling) {
            pedalling = it
            controller.demoPedalling = it
        }
    }
}
