package com.keepgoing.elliptical.protocol

import android.bluetooth.BluetoothGattCharacteristic
import com.keepgoing.elliptical.R
import com.keepgoing.elliptical.ble.BleUuids
import com.keepgoing.elliptical.ble.bytesOf
import com.keepgoing.elliptical.ble.s16le
import com.keepgoing.elliptical.ble.toHex
import com.keepgoing.elliptical.ble.u
import com.keepgoing.elliptical.ble.u16le
import com.keepgoing.elliptical.model.FtmsResistanceEncoding
import com.keepgoing.elliptical.model.MachineFamily
import com.keepgoing.elliptical.model.ProtocolKind
import com.keepgoing.elliptical.model.UiText
import com.keepgoing.elliptical.model.WorkoutCommand
import java.util.UUID
import kotlin.math.roundToInt

/**
 * FTMS (0x1826) as spoken by Mobi machines (FtmsHandler in official app 4.5.17).
 *
 * Differences from what a generic FTMS client does:
 *  - "Set Target Resistance Level" is sent as `04 PP` with ONE byte PP = level × 10
 *    (FTMS 1.0 UINT8, resolution 0.1). Sending SINT16 (`04 lo hi`) or the raw level
 *    makes the machine land on the wrong level (level 8 sent raw = 0.8 -> level 1).
 *  - "Request Control" (`00`) is written first, before subscribing to anything.
 *  - Supported Resistance Level Range (2AD6) min/max are SINT16 × 0.1.
 *  - Cross Trainer Data (2ACE) uses a 2-byte flags field on most Mobi ellipticals instead of
 *    the 3 bytes required by the spec ("MB-E1010" / "Fibonacci" use 3). The official parser
 *    picks whichever size makes the payload length add up; this one does the same.
 *  - Start = `07`, Stop = `08 01`, Pause = `08 02`.
 */
class FtmsProtocol(host: ProtocolHost) : MachineProtocol(host) {
    override val kind = ProtocolKind.FTMS

    private var controlPoint: BluetoothGattCharacteristic? = null
    private var crossTrainerFlagSize =
        if (host.deviceName.startsWith("MB-E1010") || host.deviceName.startsWith("Fibonacci")) 3 else 2
    private var lastCommand: ByteArray? = null
    private var retriedAfterDenied = false

    override fun start() {
        val svc = BleUuids.FTMS_SERVICE
        controlPoint = link.characteristic(svc, BleUuids.FTMS_CONTROL_POINT)
        val cp = controlPoint
        if (host.state.readOnly) {
            // Treadmill: the control point is never touched, not even Request Control (req 1.2).
            logRes(R.string.log_ftms_read_only)
        } else if (cp == null) {
            logRes(R.string.warn_no_2ad9)
        } else {
            // The official app never subscribes to the control point. Spec-compliant machines
            // require it before accepting writes, Mobi machines do not care, so enable it when offered.
            if (cp.properties and BluetoothGattCharacteristic.PROPERTY_INDICATE != 0) link.enableNotify(cp)
            logRes(R.string.log_ftms_request_control)
            link.write(cp, bytesOf(0x00))
        }

        link.characteristic(svc, BleUuids.FTMS_FEATURE)?.let { ch ->
            link.read(ch) { v -> if (v != null && v.size >= 8) onFeatures(v) }
        }
        link.characteristic(svc, BleUuids.FTMS_RESISTANCE_RANGE)?.let { ch ->
            link.read(ch) { v -> if (v != null) onResistanceRange(v) }
        }
        for (id in listOf(
            BleUuids.FTMS_CROSS_TRAINER_DATA,
            BleUuids.FTMS_INDOOR_BIKE_DATA,
            BleUuids.FTMS_ROWER_DATA,
            BleUuids.FTMS_TREADMILL_DATA,
            BleUuids.FTMS_TRAINING_STATUS,
            BleUuids.FTMS_STATUS,
        )) {
            val ch = link.characteristic(svc, id) ?: continue
            if (ch.properties and (BluetoothGattCharacteristic.PROPERTY_NOTIFY or BluetoothGattCharacteristic.PROPERTY_INDICATE) != 0) {
                link.enableNotify(ch)
            }
        }
        setupStandardServices()
        // Until the first data notification says otherwise, guess from the data characteristics
        // offered, in the order 0x2ACD > 0x2ACE > 0x2AD1 > 0x2AD2 (the controller already closed
        // the gate when 0x2ACD exists).
        val guess = when {
            link.characteristic(svc, BleUuids.FTMS_TREADMILL_DATA) != null -> MachineFamily.TREADMILL
            link.characteristic(svc, BleUuids.FTMS_CROSS_TRAINER_DATA) != null -> MachineFamily.ELLIPTICAL
            link.characteristic(svc, BleUuids.FTMS_ROWER_DATA) != null -> MachineFamily.ROWER
            link.characteristic(svc, BleUuids.FTMS_INDOOR_BIKE_DATA) != null -> MachineFamily.BIKE
            else -> MachineFamily.UNKNOWN
        }
        guess.typeCode?.let { reportMachineType(it, null) }
        host.update {
            it.copy(controlReady = true, machineDescription = it.machineDescription ?: UiText(describe(guess)))
        }
    }

    private var familyFromData = false

    /** The first data notification decides the family (req 2.1); a 0x2ACD one closes the gate. */
    private fun onDataFamily(family: MachineFamily) {
        if (familyFromData) return
        familyFromData = true
        if (host.state.machineType != family.typeCode) {
            family.typeCode?.let { reportMachineType(it, null) }
            host.update { it.copy(machineDescription = UiText(describe(family))) }
            logRes(R.string.log_ftms_family, s(family.labelRes))
        }
        if (family == MachineFamily.TREADMILL && !host.state.readOnly) {
            host.resolveFamily(MachineFamily.TREADMILL, R.string.reason_ftms_2acd)
        }
    }

    private fun describe(family: MachineFamily): Int = when (family) {
        MachineFamily.ELLIPTICAL -> R.string.ftms_desc_elliptical
        MachineFamily.BIKE -> R.string.ftms_desc_bike
        MachineFamily.ROWER -> R.string.ftms_desc_rower
        MachineFamily.TREADMILL -> R.string.ftms_desc_treadmill
        MachineFamily.UNKNOWN -> R.string.ftms_desc_generic
    }

    private fun onFeatures(v: ByteArray) {
        val machine = v[0].u() or (v[1].u() shl 8) or (v[2].u() shl 16) or (v[3].u() shl 24)
        val target = v[4].u() or (v[5].u() shl 8) or (v[6].u() shl 16) or (v[7].u() shl 24)
        var mode = 0
        if (machine shr 7 and 1 == 1) mode = 2          // Resistance Level Supported
        if (target shr 2 and 1 == 1) mode = 3           // Resistance Target Setting Supported
        log("2ACC: machine=0x%08X target=0x%08X".format(machine, target))
        host.update { it.copy(resistanceMode = mode) }
        if (target shr 2 and 1 == 0) logRes(R.string.log_ftms_no_target)
    }

    private fun onResistanceRange(v: ByteArray) {
        logRes(R.string.log_ftms_range_raw, v.toHex())
        if (v.size < 4) return
        val rawMin = v.s16le(0)
        val rawMax = v.s16le(2)
        var min = (rawMin * 0.1).roundToInt()
        var max = (rawMax * 0.1).roundToInt()
        if (max < 2 && rawMax in 2..100) {
            // Some boards report whole levels here instead of 0.1 units.
            logRes(R.string.log_ftms_range_integer)
            min = rawMin
            max = rawMax
        }
        if (max > 0) applyRange(min, max, R.string.src_device_2ad6)
    }

    override fun setResistance(level: Int) {
        val cp = controlPoint ?: return logRes(R.string.err_no_2ad9)
        val cmd = when (host.settings.ftmsEncoding) {
            FtmsResistanceEncoding.UINT8_X10 -> {
                val p = level * 10
                if (p > 255) logRes(R.string.log_ftms_truncated, level)
                bytesOf(0x04, p.coerceAtMost(255))
            }
            FtmsResistanceEncoding.SINT16_X10 -> {
                val p = level * 10
                bytesOf(0x04, p and 0xFF, (p shr 8) and 0xFF)
            }
            FtmsResistanceEncoding.UINT8_X1 -> bytesOf(0x04, level)
        }
        send(cp, cmd)
    }

    override fun sendWorkout(cmd: WorkoutCommand) {
        val cp = controlPoint ?: return
        send(
            cp,
            when (cmd) {
                WorkoutCommand.START -> bytesOf(0x07)
                WorkoutCommand.STOP -> bytesOf(0x08, 0x01)
                WorkoutCommand.PAUSE -> bytesOf(0x08, 0x02)
            },
        )
    }

    private fun send(cp: BluetoothGattCharacteristic, cmd: ByteArray) {
        lastCommand = cmd
        retriedAfterDenied = false
        link.write(cp, cmd)
    }

    override fun onNotify(ch: UUID, value: ByteArray) {
        if (handleStandardNotify(ch, value) || value.isEmpty()) return
        when (ch) {
            BleUuids.FTMS_CONTROL_POINT -> onControlResponse(value)
            BleUuids.FTMS_CROSS_TRAINER_DATA -> {
                onDataFamily(MachineFamily.ELLIPTICAL)
                parseCrossTrainer(value)
            }
            BleUuids.FTMS_INDOOR_BIKE_DATA -> {
                onDataFamily(MachineFamily.BIKE)
                parseIndoorBike(value)
            }
            BleUuids.FTMS_ROWER_DATA -> {
                onDataFamily(MachineFamily.ROWER)
                parseRower(value)
            }
            BleUuids.FTMS_TREADMILL_DATA -> {
                onDataFamily(MachineFamily.TREADMILL)
                parseTreadmill(value)
            }
            BleUuids.FTMS_STATUS -> onMachineStatus(value)
            BleUuids.FTMS_TRAINING_STATUS -> if (value.size >= 2) logRes(R.string.log_ftms_training_status, value[1].u())
        }
    }

    private fun onControlResponse(v: ByteArray) {
        if (v.size < 3 || v[0].u() != 0x80) return
        val op = v[1].u()
        val result = v[2].u()
        val text = when (result) {
            1 -> s(R.string.ftms_result_1)
            2 -> s(R.string.ftms_result_2)
            3 -> s(R.string.ftms_result_3)
            4 -> s(R.string.ftms_result_4)
            5 -> s(R.string.ftms_result_5)
            else -> s(R.string.ftms_result_n, result)
        }
        logRes(R.string.log_ftms_response, op, text)
        if (result == 5 && !retriedAfterDenied) {
            val again = lastCommand ?: return
            val cp = controlPoint ?: return
            retriedAfterDenied = true
            logRes(R.string.log_ftms_retry)
            link.write(cp, bytesOf(0x00))
            link.write(cp, again)
        }
    }

    private fun onMachineStatus(v: ByteArray) {
        when (v[0].u()) {
            0x02 -> host.update { it.copy(machineRunState = if (v.size > 1 && v[1].u() == 2) R.string.run_paused else R.string.run_stopped) }
            0x04 -> host.update { it.copy(machineRunState = R.string.run_running) }
            0x07 -> if (v.size >= 2) logRes(R.string.log_ftms_target_ack, v[1].u() / 10.0)
            0xFF -> logRes(R.string.log_ftms_control_lost)
            else -> logRes(R.string.log_ftms_status, v.toHex())
        }
    }

    // ------------------------------------------------------------- data parsing (tables in FtmsData)

    private fun parseCrossTrainer(v: ByteArray) {
        if (v.size < 2) return
        val fields = FtmsData.present(FtmsData.crossTrainer, v.u16le(0))
        val body = fields.sumOf { it.size }
        val size = when (v.size) {
            2 + body -> 2
            3 + body -> 3
            else -> crossTrainerFlagSize
        }
        if (size != crossTrainerFlagSize) {
            logRes(R.string.log_ftms_flag_size, size)
            crossTrainerFlagSize = size
        }
        applyValues(FtmsData.decode(v, size, fields))
    }

    private fun parseIndoorBike(v: ByteArray) {
        if (v.size < 2) return logRejected(BleUuids.FTMS_INDOOR_BIKE_DATA, v)
        applyValues(FtmsData.parse(v, FtmsData.indoorBike))
    }

    private fun parseRower(v: ByteArray) {
        if (v.size < 2) return logRejected(BleUuids.FTMS_ROWER_DATA, v)
        val m = FtmsData.parse(v, FtmsData.rower)
        applySportData(
            SportData(
                strokeRate = m["strokeRate"],
                strokes = m["strokes"],
                distanceM = m["distance"],
                kcal = energy(m),
                heartRate = m["hr"]?.toInt(),
            ),
        )
    }

    private fun parseTreadmill(v: ByteArray) {
        if (v.size < 2) return logRejected(BleUuids.FTMS_TREADMILL_DATA, v)
        val m = FtmsData.parse(v, FtmsData.treadmill)
        applySportData(
            SportData(
                speedKmh = m["speed"],
                distanceM = m["distance"],
                incline = m["incline"],
                kcal = energy(m),
                heartRate = m["hr"]?.toInt(),
            ),
        )
    }

    /** Total energy; 0xFFFF means "not available" in FTMS. */
    private fun energy(m: Map<String, Double>): Double? = m["energy"]?.takeIf { it < 65535 }

    private fun applyValues(m: Map<String, Double>) {
        m["resistance"]?.let { reportResistance(it.roundToInt()) }
        // Total distance / total energy are running counters; WorkoutTracker uses the increments.
        applySportData(
            SportData(
                cadence = m["cadence"],
                speedKmh = m["speed"],
                distanceM = m["distance"],
                kcal = energy(m),
                heartRate = m["hr"]?.toInt(),
            ),
        )
    }
}