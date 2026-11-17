package com.keepgoing.elliptical.protocol

import com.keepgoing.elliptical.R
import com.keepgoing.elliptical.ble.BleUuids
import com.keepgoing.elliptical.ble.bytesOf
import com.keepgoing.elliptical.ble.toHex
import com.keepgoing.elliptical.ble.u
import com.keepgoing.elliptical.ble.u16be
import com.keepgoing.elliptical.model.MachineError
import com.keepgoing.elliptical.model.MachineFamily
import com.keepgoing.elliptical.model.ProtocolKind
import com.keepgoing.elliptical.model.WorkoutCommand
import java.util.UUID

/**
 * Mobi "2.0" box (GATT service 0x8800).
 *
 * Resistance control, as implemented by V2Handler.bleVer0x02Control() in the official app:
 *  1. Write `11 82 07` to 0x88FF once per connection ("unlock write permission").
 *     Without this the box silently ignores every 0x880F write.
 *  2. Write `02 LL VV` to 0x880F, where VV is the level and LL is the number of
 *     DECIMAL DIGITS of the level (String.valueOf(level).length): 5 -> `02 01 05`, 12 -> `02 02 0C`.
 *     LL is not a byte length; sending `02 01 0C` for level 12 is a malformed command.
 *  3. The machine echoes the active level on 0x8812 (notify/read).
 *
 * Start/pause/stop (`04` / `05` / `03` on 0x880F) are only sent when bit 1 of 0x8801[0] is set,
 * same condition as V2Handler.setCurMachineStatus().
 *
 * The same box drives bikes, rowers and treadmills; 0x8802 tells which. Until that read completes
 * the write gate holds every write, and a treadmill (type 12) closes it for good (spec multi-machine).
 */
class V2Protocol(host: ProtocolHost) : MachineProtocol(host) {
    override val kind = ProtocolKind.V2

    private var unlocked = false
    private var unlocking = false
    private val afterUnlock = ArrayDeque<() -> Unit>()

    /** 0x8801[0]: 1 = RPM via 8811 only, 2/3 = 8813 aggregate data (3 = both). */
    private var uploadMode = 0
    private var magnets = 1
    private var rangeFromDevice = false
    /** 0x8803 = 0x18: treadmill distance and kcal are sent ÷ 10 (V2Handler "is0x18Treadmill"). */
    private var treadmillTimes10 = false

    override fun start() {
        val svc = BleUuids.V2_SERVICE
        link.characteristic(svc, BleUuids.V2_UPLOAD_TYPE)?.let { ch ->
            link.read(ch) { v ->
                if (v != null && v.isNotEmpty()) {
                    uploadMode = v[0].u()
                    host.update { it.copy(v2UploadMode = uploadMode) }
                    logRes(if (supportsStartStop()) R.string.log_v2_upload_mode_start else R.string.log_v2_upload_mode, uploadMode)
                }
            }
        }
        link.characteristic(svc, BleUuids.V2_MACHINE_TYPE)?.let { ch ->
            link.read(ch) { v ->
                if (v != null && v.isNotEmpty()) {
                    treadmillTimes10 = v[0].u() == 0x18
                    host.update { it.copy(v2MachineType = v.toHex()) }
                    logRes(R.string.log_v2_machine_type, v.toHex())
                }
            }
        }
        val sportType = link.characteristic(svc, BleUuids.V2_SPORT_TYPE)
        if (sportType == null) {
            logRes(R.string.log_v2_no_sport_type)
            host.resolveFamily(MachineFamily.UNKNOWN, R.string.reason_no_8802)
        } else {
            link.read(sportType) { v ->
                if (v != null && v.size >= 2) {
                    onSportType(v[0].u(), v[1].u())
                } else {
                    // Same outcome as the official app, which keeps its defaults when the read fails.
                    host.resolveFamily(MachineFamily.UNKNOWN, R.string.reason_8802_failed)
                }
            }
        }
        link.characteristic(svc, BleUuids.V2_MAGNET)?.let { ch ->
            link.read(ch) { v ->
                if (v != null && v.isNotEmpty() && v[0].u() > 0) magnets = v[0].u()
            }
        }
        link.characteristic(svc, BleUuids.V2_RESISTANCE_RANGE)?.let { ch ->
            link.read(ch) { v ->
                if (v == null) return@read
                logRes(R.string.log_v2_range_raw, v.toHex())
                if (v.size >= 3 && v[2].u() > 0) {
                    rangeFromDevice = true
                    applyRange(v[1].u(), v[2].u(), R.string.src_device_8806, ResistanceTables.readWriteMode(v[0].u()))
                }
            }
        }
        link.characteristic(svc, BleUuids.V2_RESISTANCE_GEAR)?.let { ch ->
            if (ch.properties and android.bluetooth.BluetoothGattCharacteristic.PROPERTY_READ != 0) {
                link.read(ch) { v -> if (v != null && v.isNotEmpty()) reportResistance(v[0].u()) }
            }
        }
        for (id in listOf(
            BleUuids.V2_MACHINE_STATE,
            BleUuids.V2_INTERVAL,
            BleUuids.V2_RESISTANCE_GEAR,
            BleUuids.V2_ALL_DATA,
            BleUuids.V2_TREADMILL_SIGNAL,
            BleUuids.V2_ERROR,
        )) {
            link.characteristic(svc, id)?.let { link.enableNotify(it) }
        }
        setupStandardServices()
        if (link.characteristic(svc, BleUuids.V2_CONTROL) == null) {
            logRes(R.string.warn_no_880f)
        }
        // The GATT queue is FIFO, so commands sent from now on run after the setup reads.
        host.update { it.copy(controlReady = true) }
    }

    private fun onSportType(type: Int, subType: Int) {
        val desc = ResistanceTables.describe(type, subType)
        logRes(R.string.log_v2_sport_type, type, subType, desc.resolve(host.context))
        host.update { it.copy(machineDescription = desc) }
        reportMachineType(type, subType)
        val family = MachineFamily.fromType(type)
        host.resolveFamily(family, R.string.reason_8802)
        if (!rangeFromDevice && family.controllable) {
            val caps = ResistanceTables.v2(type, subType)
            applyRange(1, caps.max, R.string.src_official_table, caps.mode)
        }
    }

    private fun supportsStartStop() = (uploadMode shr 1) and 1 == 1

    override fun setResistance(level: Int) {
        val ch = link.characteristic(BleUuids.V2_SERVICE, BleUuids.V2_CONTROL)
            ?: return logRes(R.string.err_no_880f)
        val frame = bytesOf(0x02, level.toString().length, level)
        withUnlock { link.write(ch, frame) }
    }

    override fun sendWorkout(cmd: WorkoutCommand) {
        if (!supportsStartStop()) {
            logRes(R.string.log_v2_no_start, uploadMode)
            return
        }
        val ch = link.characteristic(BleUuids.V2_SERVICE, BleUuids.V2_CONTROL) ?: return
        val code = when (cmd) {
            WorkoutCommand.START -> 0x04
            WorkoutCommand.PAUSE -> 0x05
            WorkoutCommand.STOP -> 0x03
        }
        withUnlock { link.write(ch, bytesOf(code)) }
    }

    private fun withUnlock(block: () -> Unit) {
        if (unlocked) {
            block()
            return
        }
        afterUnlock.addLast(block)
        if (unlocking) return
        val ch = link.characteristic(BleUuids.V2_SERVICE, BleUuids.V2_UNLOCK)
        if (ch == null) {
            logRes(R.string.log_v2_no_unlock)
            unlocked = true
            drainUnlockQueue()
            return
        }
        unlocking = true
        logRes(R.string.log_v2_unlock)
        link.write(ch, bytesOf(0x11, 0x82, 0x07)) { ok ->
            unlocking = false
            unlocked = ok
            if (!ok) logRes(R.string.log_v2_unlock_failed)
            drainUnlockQueue()
        }
    }

    private fun drainUnlockQueue() {
        while (afterUnlock.isNotEmpty()) afterUnlock.removeFirst().invoke()
    }

    override fun onNotify(ch: UUID, value: ByteArray) {
        if (handleStandardNotify(ch, value) || value.isEmpty()) return
        val family = host.state.family
        when (ch) {
            BleUuids.V2_RESISTANCE_GEAR -> reportResistance(value[0].u())

            BleUuids.V2_INTERVAL -> if ((uploadMode == 1 || uploadMode == 3) && value.size >= 2) {
                when (family) {
                    // Rowers send one interval per stroke; turning them into strokes needs the official
                    // RowingAnalysis port, which waits for a log from a real rower (req 4.6).
                    MachineFamily.ROWER -> if (uploadMode == 1) markRowerUnsupported(ch, value)
                    MachineFamily.TREADMILL -> Unit
                    else -> {
                        val interval = value.u16be(0)
                        reportRpm(if (interval == 0) 0.0 else 60_000.0 / interval / magnets)
                    }
                }
            }

            // Layout per family in MobiFrames.v2AllData. Distance, kcal and strokes are running totals.
            BleUuids.V2_ALL_DATA -> if (uploadMode == 2 || uploadMode == 3) {
                val data = MobiFrames.v2AllData(value, family, treadmillTimes10)
                if (data == null) logRejected(ch, value) else applySportData(data)
            }

            BleUuids.V2_TREADMILL_SIGNAL -> if (family == MachineFamily.TREADMILL && value.size >= 2) {
                MobiFrames.stepRate(value[0].u(), value[1].u())?.let { rate -> host.update { it.copy(stepRate = rate) } }
            }

            BleUuids.V2_MACHINE_STATE -> {
                val state = when (value[0].u()) {
                    0 -> R.string.run_stopped
                    1 -> R.string.run_running
                    2 -> R.string.run_paused
                    else -> null.also { logRes(R.string.run_state_n, value[0].u()) }
                }
                host.update { it.copy(machineRunState = state) }
                if (family == MachineFamily.TREADMILL && value.size >= 2) onTreadmillState(value[1].u() == 2)
            }

            BleUuids.V2_ERROR -> logRes(R.string.log_v2_error, value.toHex())
        }
    }

    /** 0x880E byte 1 = 2: the treadmill's safety key was pulled (V2Handler: "跑步机已急停"). */
    private fun onTreadmillState(emergencyStop: Boolean) {
        val current = host.state.machineError
        if (emergencyStop && current != MachineError.EmergencyStop) {
            logRes(R.string.log_treadmill_emergency)
            host.update { it.copy(machineError = MachineError.EmergencyStop) }
        } else if (!emergencyStop && current == MachineError.EmergencyStop) {
            host.update { it.copy(machineError = null) }
        }
    }

    private fun markRowerUnsupported(ch: UUID, value: ByteArray) {
        if (!host.state.unsupportedData) {
            logRes(R.string.log_rower_unsupported)
            host.update { it.copy(unsupportedData = true) }
        }
        logRejected(ch, value)
    }
}
