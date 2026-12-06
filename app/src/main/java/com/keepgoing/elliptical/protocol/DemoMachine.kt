package com.keepgoing.elliptical.protocol

import com.keepgoing.elliptical.R
import com.keepgoing.elliptical.model.MachineFamily
import com.keepgoing.elliptical.model.ProtocolKind
import com.keepgoing.elliptical.model.UiText
import java.util.UUID
import kotlin.math.roundToInt
import kotlin.math.sin

/**
 * Software stand-in for a Mobi machine (specs: .kiro/specs/demo-mode, multi-machine req 7).
 *
 * It reports through the same MachineProtocol helpers as the real protocols, so the workout
 * tracker, calorie math and UI run their normal code paths. It never touches the GATT link.
 *  - Elliptical (default) and bike report cadence only, so the formula path of the tracker is used.
 *  - Rower and treadmill have no formula path: they report machine-side distance / kcal (and
 *    stroke) counters, like the real boxes. The treadmill resolves as a treadmill, so the
 *    read-only UI appears exactly as with a real one.
 */
class DemoMachine(host: ProtocolHost, val family: MachineFamily) : MachineProtocol(host) {
    override val kind = ProtocolKind.DEMO

    /** "Exercising" switch on the workout page. */
    var pedalling = true

    private var level = host.state.targetResistance.coerceIn(1, 24)
    private var heartRate = 85.0
    private var t = 0
    private var tick: Runnable? = null
    private var released = false

    // Machine-side running totals (rower, treadmill).
    private var distanceM = 0.0
    private var kcal = 0.0
    private var strokes = 0.0

    override fun start() {
        when (family) {
            MachineFamily.BIKE -> {
                applyRange(1, 32, R.string.src_demo)
                reportMachineType(ResistanceTables.TYPE_BIKE, 21)
            }
            MachineFamily.ROWER -> reportMachineType(ResistanceTables.TYPE_ROWING, 8)
            MachineFamily.TREADMILL -> reportMachineType(ResistanceTables.TYPE_TREADMILL, 19)
            else -> {
                applyRange(1, 24, R.string.src_demo)
                reportMachineType(ResistanceTables.TYPE_ELLIPTICAL, 19)
            }
        }
        host.update {
            it.copy(
                machineDescription = UiText(R.string.demo_desc, UiText(family.labelRes)),
                controlReady = true,
                reportedResistance = if (family.controllable) level else null,
            )
        }
        host.resolveFamily(family, R.string.reason_demo)
        logRes(R.string.log_demo_started, s(family.labelRes))
        schedule()
    }

    private fun schedule() {
        if (released) return
        tick = host.postDelayed(1000) {
            step()
            schedule()
        }
    }

    private fun step() {
        t++
        val wave = sin(t / 9.0)
        // Effort 0..1 drives the simulated heart rate for every family.
        val effort = when (family) {
            MachineFamily.ROWER -> {
                val spm = if (pedalling) 25 + 4 * wave else 0.0
                reportStrokeRate(spm)
                if (pedalling) {
                    strokes += spm / 60
                    distanceM += spm / 60 * 9.5        // ~9.5 m per stroke, about 2:10 / 500 m at 25 spm
                    kcal += 0.13 + 0.004 * (spm - 25)  // ~8 kcal/min
                }
                reportTotals(strokes = strokes)
                (spm - 15) / 20
            }
            MachineFamily.TREADMILL -> {
                val speed = if (pedalling) 6.5 + 1.5 * wave else 0.0
                val incline = if (pedalling) (1.5 + 1.5 * sin(t / 30.0)).roundToInt().toDouble() else 0.0
                if (pedalling) {
                    distanceM += speed / 3.6
                    kcal += 0.06 + 0.012 * speed + 0.01 * incline
                }
                applySportData(
                    SportData(
                        speedKmh = speed,
                        incline = incline,
                        stepRate = if (pedalling) (100 + 8 * speed).roundToInt().toDouble() else 0.0,
                    ),
                )
                reportTotals()
                speed / 9
            }
            else -> {
                val rpm = if (pedalling) (68 - 0.9 * (level - 1)).coerceIn(40.0, 75.0) + 6 * wave else 0.0
                reportRpm(rpm)
                (2.4 * level + 0.5 * (rpm - 50)) / 70
            }
        }

        // Heart rate drifts toward an effort-dependent target, max 2 bpm per second.
        val target = if (pedalling) (85 + 70 * effort).coerceIn(80.0, 170.0) else 80.0
        heartRate += (target - heartRate).coerceIn(-2.0, 2.0)
        reportHeartRate(heartRate.roundToInt())
    }

    /** Totals with the resolution the boxes use: whole metres, 0.1 kcal. */
    private fun reportTotals(strokes: Double? = null) {
        applySportData(
            SportData(
                distanceM = distanceM.toInt().toDouble(),
                kcal = (kcal * 10).toInt() / 10.0,
                strokes = strokes?.toInt()?.toDouble(),
            ),
        )
    }

    override fun setResistance(level: Int) {
        this.level = level
        // Like a 2.0 box echoing the active level on 0x8812.
        host.postDelayed(300) { if (!released) reportResistance(level) }
    }

    override fun onNotify(ch: UUID, value: ByteArray) = Unit

    override fun release() {
        released = true
        tick?.let { host.cancel(it) }
        tick = null
        super.release()
    }
}
