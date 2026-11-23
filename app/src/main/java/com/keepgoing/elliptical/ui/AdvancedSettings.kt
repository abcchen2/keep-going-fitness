package com.keepgoing.elliptical.ui

import android.widget.Toast
import androidx.activity.compose.BackHandler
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
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.safeDrawingPadding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.ArrowBack
import androidx.compose.material.icons.filled.ChevronRight
import androidx.compose.material.icons.filled.ContentCopy
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.Card
import androidx.compose.material3.CardDefaults
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.RadioButton
import androidx.compose.material3.Scaffold
import androidx.compose.material3.Switch
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalClipboardManager
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.stringResource
import androidx.compose.ui.text.AnnotatedString
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.keepgoing.elliptical.EllipticalController
import com.keepgoing.elliptical.R
import com.keepgoing.elliptical.model.CalorieAlgorithm
import com.keepgoing.elliptical.model.FtmsResistanceEncoding
import com.keepgoing.elliptical.model.ProtocolChoice

private enum class EditTarget { MAX_OVERRIDE, CAL_FACTOR }

/**
 * Advanced settings page, from the owner's mockup (image 5). All debug
 * options live here, not on the Me tab. Changes are staged and applied with
 * the fixed Save button at the bottom. Weight is NOT here: the profile weight
 * on the Me tab is the single source — HuanTong boards and the old calorie
 * formula already read it from settings.userWeightKg.
 */
@Composable
fun AdvancedSettingsPage(controller: EllipticalController, logs: List<String>, onBack: () -> Unit) {
    val context = LocalContext.current
    val s = controller.settings
    var protocol by remember { mutableStateOf(s.protocolChoice) }
    var enc by remember { mutableStateOf(s.ftmsEncoding) }
    var algo by remember { mutableStateOf(s.calorieAlgorithm) }
    var maxOverride by remember { mutableStateOf(s.maxResistanceOverride.toString()) }
    var factor by remember { mutableStateOf(s.calorieFactorPercent.toString()) }
    var verbose by remember { mutableStateOf(controller.verboseNotify) }
    var showLogs by remember { mutableStateOf(false) }
    var editTarget by remember { mutableStateOf<EditTarget?>(null) }
    val clipboard = LocalClipboardManager.current

    BackHandler(enabled = showLogs) { showLogs = false }

    if (showLogs) {
        LogViewerPage(logs = logs, onBack = { showLogs = false })
        return
    }

    Scaffold(
        modifier = Modifier.fillMaxSize().background(SportBackground).safeDrawingPadding(),
        containerColor = SportBackground,
        topBar = {
            Row(
                Modifier.fillMaxWidth().padding(horizontal = 8.dp, vertical = 8.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                IconButton(onClick = onBack) {
                    Icon(Icons.Filled.ArrowBack, contentDescription = null, tint = Color.White)
                }
                Text(
                    stringResource(R.string.adv_title),
                    fontSize = 22.sp,
                    fontWeight = FontWeight.Bold,
                    color = Color.White,
                )
            }
        },
        bottomBar = {
            Box(Modifier.fillMaxWidth().background(SportBackground).padding(16.dp)) {
                Button(
                    onClick = {
                        s.protocolChoice = protocol
                        s.ftmsEncoding = enc
                        s.calorieAlgorithm = algo
                        maxOverride.toIntOrNull()?.let { s.maxResistanceOverride = it }
                        factor.toIntOrNull()?.let { s.calorieFactorPercent = it }
                        controller.verboseNotify = verbose
                        controller.refreshRange()
                        Toast.makeText(context, R.string.adv_saved, Toast.LENGTH_SHORT).show()
                        onBack()
                    },
                    colors = ButtonDefaults.buttonColors(
                        containerColor = SportYellow,
                        contentColor = SportBackground,
                    ),
                    shape = RoundedCornerShape(28.dp),
                    modifier = Modifier.fillMaxWidth().height(56.dp),
                ) {
                    Text(stringResource(R.string.action_save), fontSize = 18.sp, fontWeight = FontWeight.Bold)
                }
            }
        },
    ) { padding ->
        LazyColumn(
            modifier = Modifier.fillMaxSize().padding(padding),
            contentPadding = PaddingValues(horizontal = 16.dp, vertical = 8.dp),
            verticalArrangement = Arrangement.spacedBy(16.dp),
        ) {
            item {
                Text(stringResource(R.string.adv_sub), fontSize = 14.sp, color = SportTextSecondary)
            }
            item {
                AdvGroup(
                    title = stringResource(R.string.adv_group_protocol),
                    sub = stringResource(R.string.adv_group_protocol_sub),
                ) {
                    AdvOptionCard(
                        listOf(
                            AdvOption(
                                title = stringResource(ProtocolChoice.AUTO.labelRes),
                                sub = stringResource(R.string.adv_protocol_auto_sub),
                                tag = stringResource(R.string.adv_tag_recommended),
                                selected = protocol == ProtocolChoice.AUTO,
                            ) { protocol = ProtocolChoice.AUTO },
                            AdvOption(
                                title = stringResource(ProtocolChoice.V2.labelRes),
                                selected = protocol == ProtocolChoice.V2,
                            ) { protocol = ProtocolChoice.V2 },
                            AdvOption(
                                title = stringResource(ProtocolChoice.V1.labelRes),
                                selected = protocol == ProtocolChoice.V1,
                            ) { protocol = ProtocolChoice.V1 },
                            AdvOption(
                                title = stringResource(ProtocolChoice.HUANTONG.labelRes),
                                selected = protocol == ProtocolChoice.HUANTONG,
                            ) { protocol = ProtocolChoice.HUANTONG },
                            AdvOption(
                                title = stringResource(ProtocolChoice.FTMS.labelRes),
                                selected = protocol == ProtocolChoice.FTMS,
                            ) { protocol = ProtocolChoice.FTMS },
                        ),
                    )
                }
            }
            item {
                AdvGroup(
                    title = stringResource(R.string.adv_group_ftms),
                    sub = stringResource(R.string.adv_group_ftms_sub),
                ) {
                    AdvOptionCard(
                        listOf(
                            AdvOption(
                                title = stringResource(R.string.adv_ftms_official),
                                tag = stringResource(R.string.adv_tag_default),
                                selected = enc == FtmsResistanceEncoding.UINT8_X10,
                            ) { enc = FtmsResistanceEncoding.UINT8_X10 },
                            AdvOption(
                                title = stringResource(R.string.adv_ftms_sint16),
                                selected = enc == FtmsResistanceEncoding.SINT16_X10,
                            ) { enc = FtmsResistanceEncoding.SINT16_X10 },
                            AdvOption(
                                title = stringResource(R.string.adv_ftms_raw),
                                selected = enc == FtmsResistanceEncoding.UINT8_X1,
                            ) { enc = FtmsResistanceEncoding.UINT8_X1 },
                        ),
                    )
                }
            }
            item {
                AdvGroup(
                    title = stringResource(R.string.adv_group_calorie),
                    sub = stringResource(R.string.adv_group_calorie_sub),
                ) {
                    AdvOptionCard(
                        listOf(
                            AdvOption(
                                title = stringResource(R.string.adv_cal_new),
                                tag = stringResource(R.string.adv_tag_recommended),
                                selected = algo == CalorieAlgorithm.OFFICIAL_NEW,
                            ) { algo = CalorieAlgorithm.OFFICIAL_NEW },
                            AdvOption(
                                title = stringResource(R.string.adv_cal_old),
                                sub = stringResource(R.string.adv_cal_old_sub),
                                selected = algo == CalorieAlgorithm.OFFICIAL_OLD,
                            ) { algo = CalorieAlgorithm.OFFICIAL_OLD },
                        ),
                    )
                }
            }
            item {
                Card(
                    shape = RoundedCornerShape(20.dp),
                    colors = CardDefaults.cardColors(containerColor = SportSurface),
                    modifier = Modifier.fillMaxWidth(),
                ) {
                    Column {
                        AdvValueRow(
                            title = stringResource(R.string.adv_row_max_override),
                            sub = stringResource(R.string.adv_row_max_override_sub),
                            value = maxOverride,
                        ) { editTarget = EditTarget.MAX_OVERRIDE }
                        HorizontalDivider(color = Color.White.copy(alpha = 0.08f))
                        AdvValueRow(
                            title = stringResource(R.string.adv_row_cal_factor),
                            sub = stringResource(R.string.adv_row_cal_factor_sub),
                            value = "$factor%",
                        ) { editTarget = EditTarget.CAL_FACTOR }
                    }
                }
            }
            item {
                AdvGroup(title = stringResource(R.string.card_debug), sub = null) {
                    Card(
                        shape = RoundedCornerShape(20.dp),
                        colors = CardDefaults.cardColors(containerColor = SportSurface),
                        modifier = Modifier.fillMaxWidth(),
                    ) {
                        Column(Modifier.padding(vertical = 4.dp)) {
                            Row(
                                Modifier.fillMaxWidth().padding(horizontal = 16.dp, vertical = 12.dp),
                                verticalAlignment = Alignment.CenterVertically,
                            ) {
                                Column(Modifier.weight(1f)) {
                                    Text(
                                        stringResource(R.string.adv_row_verbose),
                                        fontSize = 16.sp,
                                        fontWeight = FontWeight.Medium,
                                        color = Color.White,
                                    )
                                    Text(
                                        stringResource(R.string.adv_row_verbose_sub),
                                        fontSize = 13.sp,
                                        color = SportTextSecondary,
                                    )
                                }
                                Switch(checked = verbose, onCheckedChange = { verbose = it })
                            }
                            HorizontalDivider(
                                color = Color.White.copy(alpha = 0.08f),
                                modifier = Modifier.padding(horizontal = 16.dp),
                            )
                            AdvTextRow(
                                title = stringResource(R.string.adv_row_view_log),
                                onClick = { showLogs = true },
                            ) {
                                Icon(Icons.Filled.ChevronRight, contentDescription = null, tint = SportTextSecondary)
                            }
                            HorizontalDivider(
                                color = Color.White.copy(alpha = 0.08f),
                                modifier = Modifier.padding(horizontal = 16.dp),
                            )
                            AdvTextRow(
                                title = stringResource(R.string.adv_row_copy_log),
                                onClick = {
                                    clipboard.setText(AnnotatedString(logs.joinToString("\n")))
                                    Toast.makeText(context, R.string.adv_copied, Toast.LENGTH_SHORT).show()
                                },
                            ) {
                                Icon(Icons.Filled.ContentCopy, contentDescription = null, tint = SportTextSecondary)
                            }
                            HorizontalDivider(
                                color = Color.White.copy(alpha = 0.08f),
                                modifier = Modifier.padding(horizontal = 16.dp),
                            )
                            AdvTextRow(
                                title = stringResource(R.string.adv_row_clear_log),
                                titleColor = MaterialTheme.colorScheme.error,
                                onClick = {
                                    controller.clearLogs()
                                    Toast.makeText(context, R.string.adv_cleared, Toast.LENGTH_SHORT).show()
                                },
                            ) { }
                            HorizontalDivider(
                                color = Color.White.copy(alpha = 0.08f),
                                modifier = Modifier.padding(horizontal = 16.dp),
                            )
                            Column(Modifier.fillMaxWidth().padding(horizontal = 16.dp, vertical = 12.dp)) {
                                Text(
                                    stringResource(R.string.adv_row_latest),
                                    fontSize = 13.sp,
                                    color = SportTextSecondary,
                                )
                                Spacer(Modifier.height(4.dp))
                                Text(
                                    logs.lastOrNull() ?: stringResource(R.string.adv_log_empty),
                                    fontFamily = FontFamily.Monospace,
                                    fontSize = 12.sp,
                                    color = Color.White,
                                    maxLines = 2,
                                )
                            }
                        }
                    }
                }
            }
        }
    }

    editTarget?.let { target ->
        val isMax = target == EditTarget.MAX_OVERRIDE
        var draft by remember(target) {
            mutableStateOf(if (isMax) maxOverride else factor)
        }
        AlertDialog(
            onDismissRequest = { editTarget = null },
            title = {
                Text(
                    stringResource(
                        if (isMax) R.string.adv_row_max_override else R.string.adv_row_cal_factor,
                    ),
                )
            },
            text = {
                Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    Text(
                        stringResource(
                            if (isMax) R.string.adv_row_max_override_sub else R.string.adv_row_cal_factor_sub,
                        ),
                        fontSize = 14.sp,
                        color = SportTextSecondary,
                    )
                    OutlinedTextField(
                        value = draft,
                        onValueChange = { draft = it.filter(Char::isDigit).take(3) },
                        keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Number),
                        singleLine = true,
                        modifier = Modifier.fillMaxWidth(),
                    )
                }
            },
            confirmButton = {
                TextButton(onClick = {
                    draft.toIntOrNull()?.let { v ->
                        if (isMax) maxOverride = v.coerceIn(0, 100).toString()
                        else factor = v.coerceIn(30, 200).toString()
                    }
                    editTarget = null
                }) { Text(stringResource(R.string.adv_confirm)) }
            },
            dismissButton = {
                TextButton(onClick = { editTarget = null }) { Text(stringResource(R.string.action_cancel)) }
            },
        )
    }
}

@Composable
private fun AdvGroup(title: String, sub: String?, content: @Composable () -> Unit) {
    Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
        Text(title, fontSize = 18.sp, fontWeight = FontWeight.Bold, color = Color.White)
        if (sub != null) {
            Text(sub, fontSize = 14.sp, color = SportTextSecondary)
        }
        content()
    }
}

private data class AdvOption(
    val title: String,
    val sub: String? = null,
    val tag: String? = null,
    val selected: Boolean,
    val onClick: () -> Unit,
)

/** Single-select card: selected row highlighted, recommended/default tag pill. */
@Composable
private fun AdvOptionCard(options: List<AdvOption>) {
    Card(
        shape = RoundedCornerShape(20.dp),
        colors = CardDefaults.cardColors(containerColor = SportSurface),
        modifier = Modifier.fillMaxWidth(),
    ) {
        Column(Modifier.padding(vertical = 4.dp)) {
            options.forEachIndexed { i, o ->
                if (i > 0) {
                    HorizontalDivider(
                        color = Color.White.copy(alpha = 0.08f),
                        modifier = Modifier.padding(horizontal = 16.dp),
                    )
                }
                Row(
                    Modifier.fillMaxWidth()
                        .padding(horizontal = 8.dp, vertical = 2.dp)
                        .background(
                            if (o.selected) SportYellow.copy(alpha = 0.10f) else Color.Transparent,
                            RoundedCornerShape(12.dp),
                        )
                        .clickable(onClick = o.onClick)
                        .padding(horizontal = 8.dp, vertical = 10.dp),
                    verticalAlignment = Alignment.CenterVertically,
                ) {
                    RadioButton(selected = o.selected, onClick = o.onClick)
                    Spacer(Modifier.width(4.dp))
                    Column(Modifier.weight(1f)) {
                        Text(
                            o.title,
                            fontSize = 16.sp,
                            fontWeight = FontWeight.Medium,
                            color = Color.White,
                        )
                        if (o.sub != null) {
                            Text(o.sub, fontSize = 13.sp, color = SportTextSecondary)
                        }
                    }
                    if (o.tag != null) {
                        Box(
                            Modifier.background(SportYellow, RoundedCornerShape(6.dp))
                                .padding(horizontal = 8.dp, vertical = 3.dp),
                        ) {
                            Text(
                                o.tag,
                                fontSize = 11.sp,
                                fontWeight = FontWeight.Bold,
                                color = SportBackground,
                            )
                        }
                    }
                }
            }
        }
    }
}

/** Short title + one-line description + current value on the right; tap to edit. */
@Composable
private fun AdvValueRow(title: String, sub: String, value: String, onClick: () -> Unit) {
    Row(
        Modifier.fillMaxWidth().clickable(onClick = onClick).padding(16.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Column(Modifier.weight(1f)) {
            Text(title, fontSize = 16.sp, fontWeight = FontWeight.Medium, color = Color.White)
            Text(sub, fontSize = 13.sp, color = SportTextSecondary)
        }
        Text(value, fontSize = 17.sp, fontWeight = FontWeight.Bold, color = Color.White)
        Spacer(Modifier.width(4.dp))
        Icon(Icons.Filled.ChevronRight, contentDescription = null, tint = SportTextSecondary)
    }
}

@Composable
private fun AdvTextRow(
    title: String,
    titleColor: Color = Color.White,
    onClick: () -> Unit,
    trailing: @Composable () -> Unit,
) {
    Row(
        Modifier.fillMaxWidth().clickable(onClick = onClick).padding(horizontal = 16.dp, vertical = 14.dp),
        verticalAlignment = Alignment.CenterVertically,
    ) {
        Text(
            title,
            fontSize = 16.sp,
            fontWeight = FontWeight.Medium,
            color = titleColor,
            modifier = Modifier.weight(1f),
        )
        trailing()
    }
}

@Composable
private fun LogViewerPage(logs: List<String>, onBack: () -> Unit) {
    Scaffold(
        modifier = Modifier.fillMaxSize().background(SportBackground).safeDrawingPadding(),
        containerColor = SportBackground,
        topBar = {
            Row(
                Modifier.fillMaxWidth().padding(horizontal = 8.dp, vertical = 8.dp),
                verticalAlignment = Alignment.CenterVertically,
            ) {
                IconButton(onClick = onBack) {
                    Icon(Icons.Filled.ArrowBack, contentDescription = null, tint = Color.White)
                }
                Text(
                    stringResource(R.string.adv_log_title),
                    fontSize = 22.sp,
                    fontWeight = FontWeight.Bold,
                    color = Color.White,
                )
            }
        },
    ) { padding ->
        if (logs.isEmpty()) {
            Box(Modifier.fillMaxSize().padding(padding), contentAlignment = Alignment.Center) {
                Text(stringResource(R.string.adv_log_empty), color = SportTextSecondary)
            }
        } else {
            LazyColumn(
                modifier = Modifier.fillMaxSize().padding(padding),
                contentPadding = PaddingValues(16.dp),
                verticalArrangement = Arrangement.spacedBy(4.dp),
            ) {
                items(logs.takeLast(150).asReversed()) {
                    Text(
                        it,
                        fontFamily = FontFamily.Monospace,
                        fontSize = 11.sp,
                        lineHeight = 14.sp,
                        color = Color.White,
                    )
                }
            }
        }
    }
}
