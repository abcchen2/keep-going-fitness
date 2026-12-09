package com.keepgoing.elliptical.protocol

import android.content.Context
import android.os.SystemClock
import androidx.annotation.StringRes
import com.keepgoing.elliptical.R
import com.keepgoing.elliptical.ble.BleUuids
import com.keepgoing.elliptical.ble.GattLink
import com.keepgoing.elliptical.ble.u
import com.keepgoing.elliptical.ble.u16le
import com.keepgoing.elliptical.ble.shortName
import com.keepgoing.elliptical.ble.toHex
import com.keepgoing.elliptical.model.AppSettings
import com.keepgoing.elliptical.model.ConnectionPhase
import com.keepgoing.elliptical.model.MachineError
import com.keepgoing.elliptical.model.MachineFamily
import com.keepgoing.elliptical.model.MachineState
import com.keepgoing.elliptical.model.ProtocolKind
import com.keepgoing.elliptical.model.WorkoutCommand
import java.util.UUID

/** What a protocol implementation may use. Everything runs on the main thread. */
interface ProtocolHost {
    /** Application context, used for localised strings. */
    val context: Context
    val link: GattLink
    val deviceName: String
    val settings: AppSettings
    val state: MachineState
    fun update(transform: (MachineState) -> MachineState)
    fun log(line: String)
    fun postDelayed(delayMs: Long, block: () -> Unit): Runnable
    fun cancel(r: Runnable)

    /**
     * The protocol learned the machine family (spec multi-machine, req 1.3). TREADMILL closes the
     * write gate for good, marks the session read-only and remembers the address; any other family
     * opens the gate and releases the held writes. [reason] is a string resource for the log.
     */
    fun resolveFamily(family: MachineFamily, @StringRes reason: Int)
}

abstract class MachineProtocol(protected val host: ProtocolHost) {
    abstract val kind: ProtocolKind

    /** Called once after service discovery + MTU. Subscribe, read capabilities, etc. */
    abstract fun start()

    abstract fun onNotify(ch: UUID, value: ByteArray)

    /** Sends a resistance level (already clamped to the machine range by the controller). */
    abstract fun setResistance(level: Int)

    /** Start/pause/stop for machines that need it. 1.0 and HuanTong boards have no such command. */
    open fun sendWorkout(cmd: WorkoutCommand) {}

    /** Stop timers. The link is closed by the controller. */
    open fun release() {
        stopHeartRateWatchdog()
    }

    // ------------------------------------------------------------- shared helpers

    protected val link: GattLink get() = host.link

    protected fun log(line: String) = host.log(line)

    /** Localised string (follows the system language). */
    protected fun s(@StringRes id: Int, vararg args: Any): String = host.context.getString(id, *args)

    protected fun logRes(@StringRes id: Int, vararg args: Any) = log(s(id, *args))

    /** Resistance range from the built-in tables, unless the user set an override. */
    protected fun applyRange(min: Int, max: Int, @StringRes source: Int, mode: Int? = null) {
        val override = host.settings.maxResistanceOverride
        val realMax = if (override > 0) override else max
        val realSource = if (override > 0) R.string.range_manual else source
        val newMin = min.coerceAtLeast(1)
        val newMax = realMax.coerceAtLeast(newMin)
        host.update {
            it.copy(
                resistanceMin = newMin,
                resistanceMax = newMax,
                resistanceRangeSource = realSource,
                resistanceMode = mode ?: it.resistanceMode,
                targetResistance = it.targetResistance.coerceIn(newMin, newMax),
            )
        }
        if (mode == null) {
            logRes(R.string.log_range, newMin, newMax, s(realSource))
        } else {
            logRes(R.string.log_range_mode, newMin, newMax, s(realSource), s(ResistanceTables.modeText(mode)))
        }
    }

    protected fun reportResistance(level: Int) {
        if (level <= 0) return
        host.update { it.copy(reportedResistance = level) }
    }

    protected fun reportRpm(rpm: Double) {
        // Sanity window for RPM values.
        if (rpm >= 0 && rpm <= 200) {
            host.update { it.copy(rpm = rpm, rpmUpdatedAt = SystemClock.elapsedRealtime()) }
        }
    }

    protected fun reportHeartRate(hr: Int) {
        if (hr in 30..250) {
            val now = SystemClock.elapsedRealtime()
            hrValidAt = now
            hrContact = true
            host.update { it.copy(heartRate = hr, heartRateUpdatedAt = now) }
        } else if (hr == 0) {
            // 0 is not a valid heart rate: the grips report it when contact is lost.
            reportHeartRateLost()
        }
        // Other out-of-range values are dropped silently (sensor glitch).
    }

    /**
     * No heart-rate contact (hands off the grips, or the sensor reports contact
     * lost). The last reading is kept: grips drop single readings while the hands
     * are on them, and some machines send 0 in their data frames while 0x2A37
     * carries the heart rate, so clearing here made the value flicker. Without new
     * valid readings the UI stops showing it after its freshness window. Logs only
     * on the transition from a live reading so a long hands-off period stays quiet.
     */
    protected fun reportHeartRateLost() {
        if (hrContact) {
            hrContact = false
            logRes(R.string.log_hr_contact_lost)
        }
    }

    // ------------------------------------------------------------- heart-rate watchdog
    //
    // The heart-rate characteristic (0x2A37) is subscribed once in
    // [setupStandardServices]. Some machines stop sending those notifications
    // after contact is lost and never resume them on their own, so a re-grip
    // leaves the UI without heart rate until the user reconnects. While the
    // link is up and 0x2A37 delivered a heart rate before, re-enable the
    // notification when it has gone silent, or when it keeps reporting only
    // "no contact" for long. Never while valid readings arrive: rewriting the
    // CCCD can restart the machine's measurement. The firmware does the same.

    private var hrWatchdog: Runnable? = null
    private var hrLastResubscribeAt: Long = 0
    /** 0x2A37 delivered a valid heart rate on this link. */
    private var hrNotified = false
    /** Last valid heart rate from any source. */
    private var hrValidAt: Long = 0
    /** Last 0x2A37 notification of any value. */
    private var hrPacketAt: Long = 0
    /** The last reading was valid (for the contact-lost log). */
    private var hrContact = false

    private fun startHeartRateWatchdog() {
        if (hrWatchdog != null) return
        val check = object : Runnable {
            override fun run() {
                val s = host.state
                val now = SystemClock.elapsedRealtime()
                val silent = now - hrPacketAt >= HR_SILENT_MS
                val noReading = now - hrValidAt >= HR_NO_READING_MS
                if (s.phase == ConnectionPhase.READY && hrNotified &&
                    now - hrValidAt >= HR_SILENT_MS && (silent || noReading) &&
                    now - hrLastResubscribeAt >= HR_RESUBSCRIBE_MS
                ) {
                    link.characteristic(BleUuids.SERVICE_HEART_RATE, BleUuids.CHAR_HEART_RATE)?.let {
                        hrLastResubscribeAt = now
                        logRes(R.string.log_hr_resubscribe)
                        link.enableNotify(it)
                    }
                }
                hrWatchdog = host.postDelayed(HR_WATCHDOG_MS) { run() }
            }
        }
        hrWatchdog = host.postDelayed(HR_WATCHDOG_MS) { check.run() }
    }

    private fun stopHeartRateWatchdog() {
        hrWatchdog?.let { host.cancel(it) }
        hrWatchdog = null
    }

    protected fun reportMachineType(type: Int, subType: Int?) {
        host.update { it.copy(machineType = type, subType = subType) }
    }

    /** Rower stroke rate, strokes per minute. */
    protected fun reportStrokeRate(spm: Double) {
        if (spm >= 0 && spm <= 100) {
            host.update { it.copy(strokeRate = spm, strokeRateUpdatedAt = SystemClock.elapsedRealtime()) }
        }
    }

    /**
     * Values from one decoded data frame. Totals are stored as reported; the tracker uses their
     * increments. Heart rate 0 means no hand contact (see [reportHeartRate]).
     */
    protected fun applySportData(d: SportData) {
        d.cadence?.let { reportRpm(it) }
        d.strokeRate?.let { reportStrokeRate(it) }
        d.heartRate?.let { reportHeartRate(it) }
        val speed = d.speedKmh?.takeIf { it in 0.0..40.0 }
        val now = SystemClock.elapsedRealtime()
        host.update { s ->
            s.copy(
                deviceSpeedKmh = speed ?: s.deviceSpeedKmh,
                speedUpdatedAt = if (speed != null) now else s.speedUpdatedAt,
                deviceDistanceM = d.distanceM ?: s.deviceDistanceM,
                deviceCalories = d.kcal ?: s.deviceCalories,
                deviceStrokes = d.strokes ?: s.deviceStrokes,
                incline = d.incline ?: s.incline,
                stepRate = d.stepRate ?: s.stepRate,
            )
        }
        d.errorCode?.let { reportErrorCode(it) }
    }

    /** Treadmill error code (1.0 box frame byte 17); 0 = no error. Logged when it changes. */
    protected fun reportErrorCode(code: Int) {
        val current = host.state.machineError
        if (code == 0) {
            if (current is MachineError.Code) host.update { it.copy(machineError = null) }
            return
        }
        if (current == MachineError.Code(code)) return
        logRes(R.string.log_machine_error, code)
        host.update { it.copy(machineError = MachineError.Code(code)) }
    }

    private val rejected = HashMap<UUID, Int>()

    /**
     * A frame this protocol cannot interpret, logged in hex for volunteers (req 8.2). Capped at
     * [MAX_REJECTED_LOGS] per characteristic so a stream of them cannot push everything else out of the log.
     */
    protected fun logRejected(ch: UUID, value: ByteArray) {
        val n = (rejected[ch] ?: 0) + 1
        rejected[ch] = n
        if (n <= MAX_REJECTED_LOGS) logRes(R.string.log_frame_rejected, ch.shortName(), value.toHex())
    }

    /** Device information, battery and heart rate, handled the same way for every protocol. */
    protected fun setupStandardServices() {
        for (id in listOf(BleUuids.CHAR_MODEL_NUMBER, BleUuids.CHAR_FIRMWARE)) {
            val ch = link.characteristic(BleUuids.SERVICE_DEVICE_INFO, id) ?: continue
            link.read(ch) { v ->
                val text = v?.toString(Charsets.UTF_8)?.trim()?.trimEnd('\u0000') ?: return@read
                logRes(if (id == BleUuids.CHAR_MODEL_NUMBER) R.string.log_model else R.string.log_firmware, text)
                host.update {
                    if (id == BleUuids.CHAR_MODEL_NUMBER) it.copy(modelNumber = text) else it.copy(firmware = text)
                }
            }
        }
        link.characteristic(BleUuids.SERVICE_BATTERY, BleUuids.CHAR_BATTERY_LEVEL)?.let { ch ->
            link.read(ch) { v -> if (v != null && v.isNotEmpty()) host.update { it.copy(battery = v[0].u()) } }
        }
        link.characteristic(BleUuids.SERVICE_HEART_RATE, BleUuids.CHAR_HEART_RATE)?.let {
            link.enableNotify(it)
            startHeartRateWatchdog()
        }
    }

    /** @return true if [ch] was a standard characteristic and has been handled. */
    protected fun handleStandardNotify(ch: UUID, value: ByteArray): Boolean {
        when (ch) {
            BleUuids.CHAR_HEART_RATE -> {
                if (value.size >= 2) {
                    hrPacketAt = SystemClock.elapsedRealtime()
                    // Flags (Bluetooth Heart Rate Measurement): bit 0 = 16-bit value,
                    // bits 1-2 = sensor contact status (0 not supported, 1 supported but
                    // no contact, 2 contact detected). A no-contact frame may still carry
                    // an old value, so its number is not used.
                    val contact = (value[0].toInt() shr 1) and 0x03
                    if (contact == 1) {
                        reportHeartRateLost()
                    } else {
                        val hr = if (value[0].toInt() and 1 == 0) value[1].u() else if (value.size >= 3) value.u16le(1) else 0
                        if (hr in 30..250) hrNotified = true
                        reportHeartRate(hr)
                    }
                }
                return true
            }
            BleUuids.CHAR_BATTERY_LEVEL -> {
                if (value.isNotEmpty()) host.update { it.copy(battery = value[0].u()) }
                return true
            }
        }
        return false
    }

    private companion object {
        const val MAX_REJECTED_LOGS = 20

        /** Re-subscribe when 0x2A37 sent nothing at all for this long. */
        const val HR_SILENT_MS = 5_000L
        /** Re-subscribe when 0x2A37 kept sending, but no valid heart rate, for this long. */
        const val HR_NO_READING_MS = 15_000L
        /** Minimum gap between two watchdog re-subscriptions. */
        const val HR_RESUBSCRIBE_MS = 10_000L
        /** How often the watchdog checks for a stale heart rate. */
        const val HR_WATCHDOG_MS = 5_000L
    }
}
