package com.keepgoing.elliptical.ui

import android.content.Intent
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawingPadding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.ArrowBack
import androidx.compose.material.icons.filled.ChevronRight
import androidx.compose.material.icons.filled.Share
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.keepgoing.elliptical.R
import com.keepgoing.elliptical.model.MachineFamily
import com.keepgoing.elliptical.model.WorkoutStats
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale

/**
 * Workout summary: a header with the workout name and machine, big calories,
 * a record card with the session's numbers, a "view records" link and a share
 * button. All original drawing.
 */
@Composable
fun WorkoutSummary(
    stats: WorkoutStats,
    deviceName: String?,
    nickname: String,
    onViewHistory: () -> Unit,
    onClose: () -> Unit,
) {
    val context = LocalContext.current
    val dateFmt = remember { SimpleDateFormat("yyyy/MM/dd HH:mm", Locale.getDefault()) }
    val dateText = remember(stats.startedAt) {
        if (stats.startedAt > 0) dateFmt.format(Date(stats.startedAt)) else ""
    }
    val shareText = stringResource(
        R.string.share_text,
        formatDuration(stats.activeSec),
        formatDistance(stats.distanceM),
        stats.calories,
        stats.avgRpm,
    )

    Box(Modifier.fillMaxSize()) {
        GlowBackground(Modifier.fillMaxSize())
        Column(
            Modifier.fillMaxSize().safeDrawingPadding().padding(horizontal = 20.dp),
        ) {
            IconButton(onClick = onClose, modifier = Modifier.padding(top = 4.dp)) {
                Icon(Icons.Filled.ArrowBack, contentDescription = null, tint = Color.White)
            }
            Text(stringResource(R.string.summary_title), color = Color.White, fontSize = 28.sp, fontWeight = FontWeight.Bold)
            Text(
                deviceName ?: stringResource(R.string.summary_device),
                color = Color.White.copy(alpha = 0.75f),
                fontSize = 15.sp,
            )
            Spacer(Modifier.height(28.dp))
            Text(stringResource(R.string.summary_burned), color = Color.White.copy(alpha = 0.6f), fontSize = 16.sp)
            Row(verticalAlignment = Alignment.Bottom) {
                Text(
                    "%.0f".format(stats.calories),
                    color = SportGreen,
                    fontSize = 72.sp,
                    fontWeight = FontWeight.Bold,
                )
                Spacer(Modifier.width(8.dp))
                Text("kcal", color = Color.White.copy(alpha = 0.75f), fontSize = 18.sp, modifier = Modifier.padding(bottom = 14.dp))
            }
            Spacer(Modifier.height(16.dp))
            Card(
                shape = RoundedCornerShape(16.dp),
                colors = CardDefaults.cardColors(containerColor = SportSurfaceVariant),
            ) {
                Column(Modifier.fillMaxWidth().padding(16.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Box(
                            Modifier.size(48.dp).background(SportYellow, CircleShape),
                            contentAlignment = Alignment.Center,
                        ) {
                            Text(
                                nickname.firstOrNull()?.toString() ?: "我",
                                fontSize = 22.sp,
                                fontWeight = FontWeight.Bold,
                                color = SportBackground,
                            )
                        }
                        Spacer(Modifier.width(12.dp))
                        Text(nickname, color = Color.White, fontSize = 17.sp, fontWeight = FontWeight.SemiBold, modifier = Modifier.weight(1f))
                        Text(dateText, color = SportTextSecondary, fontSize = 13.sp)
                    }
                    Row(Modifier.fillMaxWidth()) {
                        Column(Modifier.weight(1f)) {
                            Text(stringResource(R.string.summary_time), color = SportTextSecondary, fontSize = 14.sp)
                            Text(formatDuration(stats.activeSec), color = Color.White, fontSize = 28.sp, fontWeight = FontWeight.Bold)
                        }
                        Column(Modifier.weight(1f)) {
                            Text(stringResource(R.string.summary_distance), color = SportTextSecondary, fontSize = 14.sp)
                            Text(formatDistance(stats.distanceM), color = Color.White, fontSize = 28.sp, fontWeight = FontWeight.Bold)
                        }
                    }
                    Row(Modifier.fillMaxWidth()) {
                        // Movement average per machine family (spec multi-machine); avg resistance
                        // only where the app sets it.
                        when (stats.family) {
                            MachineFamily.ROWER -> {
                                SummaryMini(stringResource(R.string.metric_avg_stroke_rate), "%.0f".format(stats.avgRpm), Modifier.weight(1f))
                                SummaryMini(stringResource(R.string.metric_strokes), stats.strokes.toString(), Modifier.weight(1f))
                            }
                            MachineFamily.TREADMILL ->
                                SummaryMini(stringResource(R.string.metric_avg_speed), "%.1f".format(stats.avgRpm), Modifier.weight(1f))
                            else ->
                                SummaryMini(stringResource(R.string.summary_avg_rpm), "%.0f".format(stats.avgRpm), Modifier.weight(1f))
                        }
                        SummaryMini(
                            stringResource(R.string.summary_avg_hr),
                            stats.avgHeartRate?.toString() ?: "—",
                            Modifier.weight(1f),
                        )
                        if (stats.family.controllable) {
                            SummaryMini(
                                stringResource(R.string.summary_avg_resistance),
                                "%.1f".format(stats.avgResistance),
                                Modifier.weight(1f),
                            )
                        }
                    }
                }
            }
            Spacer(Modifier.height(20.dp))
            Button(
                onClick = onViewHistory,
                colors = ButtonDefaults.buttonColors(containerColor = SportSurfaceVariant),
                modifier = Modifier.align(Alignment.CenterHorizontally),
            ) {
                Text(stringResource(R.string.summary_view_history), color = Color.White)
                Icon(Icons.Filled.ChevronRight, contentDescription = null, tint = Color.White)
            }
            Spacer(Modifier.weight(1f))
            OutlinedButton(
                onClick = {
                    val intent = Intent(Intent.ACTION_SEND).apply {
                        type = "text/plain"
                        putExtra(Intent.EXTRA_TEXT, shareText)
                    }
                    context.startActivity(Intent.createChooser(intent, null))
                },
                colors = ButtonDefaults.outlinedButtonColors(contentColor = SportGreen),
                border = androidx.compose.foundation.BorderStroke(2.dp, SportGreen),
                shape = RoundedCornerShape(12.dp),
                modifier = Modifier.fillMaxWidth().height(56.dp).padding(bottom = 12.dp),
            ) {
                Icon(Icons.Filled.Share, contentDescription = null, tint = SportGreen)
                Spacer(Modifier.width(8.dp))
                Text(stringResource(R.string.action_share), fontSize = 18.sp, fontWeight = FontWeight.Bold)
            }
        }
    }
}

@Composable
private fun SummaryMini(label: String, value: String, modifier: Modifier) {
    Column(modifier, horizontalAlignment = Alignment.CenterHorizontally) {
        Text(label, color = SportTextSecondary, fontSize = 13.sp)
        Text(value, color = Color.White, fontSize = 18.sp, fontWeight = FontWeight.SemiBold)
    }
}

/** Soft lime glow over a deep green gradient — no stars, no night sky. */
@Composable
private fun GlowBackground(modifier: Modifier) {
    Box(
        modifier.background(
            Brush.verticalGradient(listOf(Color(0xFF16241C), Color(0xFF0E1512))),
        ),
    ) {
        Canvas(Modifier.fillMaxSize()) {
            // Large translucent glow circles, partly off-screen.
            drawCircle(
                color = SportYellow.copy(alpha = 0.10f),
                radius = size.width * 0.55f,
                center = Offset(size.width * 0.85f, -size.height * 0.05f),
            )
            drawCircle(
                color = SportGreen.copy(alpha = 0.08f),
                radius = size.width * 0.45f,
                center = Offset(size.width * 0.05f, size.height * 1.02f),
            )
        }
    }
}
