import CoreBluetooth
import Foundation

/// Software stand-in for a Mobi machine (specs: .kiro/specs/demo-mode, multi-machine req 7).
/// Port of DemoMachine.kt.
///
/// Reports through the same MachineProtocol helpers as the real protocols, so the workout
/// tracker, calorie math and UI run their normal code paths. Never touches the GATT link.
///  - Elliptical (default) and bike report cadence only, so the formula path of the tracker is used.
///  - Rower and treadmill have no formula path: they report machine-side distance / kcal (and
///    stroke) counters, like the real boxes. The treadmill resolves as a treadmill, so the
///    read-only UI appears exactly as with a real one.
final class DemoMachine: MachineProtocol {
    override var kind: ProtocolKind { .demo }

    let family: MachineFamily
    /// "Exercising" switch on the workout page.
    var pedalling = true

    private var level: Int
    private var heartRate = 85.0
    private var t = 0
    private var tick: DispatchWorkItem?
    private var released = false

    // Machine-side running totals (rower, treadmill).
    private var distanceM = 0.0
    private var kcal = 0.0
    private var strokes = 0.0

    init(host: ProtocolHost, family: MachineFamily) {
        self.family = family
        level = min(max(host.state.targetResistance, 1), 24)
        super.init(host: host)
    }

    override func start() {
        switch family {
        case .bike:
            applyRange(1, 32, "src_demo")
            reportMachineType(ResistanceTables.typeBike, 21)
        case .rower:
            reportMachineType(ResistanceTables.typeRowing, 8)
        case .treadmill:
            reportMachineType(ResistanceTables.typeTreadmill, 19)
        default:
            applyRange(1, 24, "src_demo")
            reportMachineType(ResistanceTables.typeElliptical, 19)
        }
        let current = family.controllable ? level : nil
        let desc = UiText("demo_desc", UiText(family.labelKey))
        host.update {
            $0.machineDescription = desc
            $0.controlReady = true
            $0.reportedResistance = current
        }
        host.resolveFamily(family, "reason_demo")
        logRes("log_demo_started", L(family.labelKey))
        schedule()
    }

    private func schedule() {
        if released { return }
        tick = host.postDelayed(1000) { [weak self] in
            guard let self, !self.released else { return }
            self.step()
            self.schedule()
        }
    }

    private func step() {
        t += 1
        let wave = sin(Double(t) / 9.0)
        // Effort 0..1 drives the simulated heart rate for every family.
        let effort: Double
        switch family {
        case .rower:
            let spm = pedalling ? 25 + 4 * wave : 0
            reportStrokeRate(spm)
            if pedalling {
                strokes += spm / 60
                distanceM += spm / 60 * 9.5        // ~9.5 m per stroke, about 2:10 / 500 m at 25 spm
                kcal += 0.13 + 0.004 * (spm - 25)  // ~8 kcal/min
            }
            reportTotals(withStrokes: true)
            effort = (spm - 15) / 20
        case .treadmill:
            let speed = pedalling ? 6.5 + 1.5 * wave : 0
            let incline = pedalling ? (1.5 + 1.5 * sin(Double(t) / 30.0)).rounded() : 0
            if pedalling {
                distanceM += speed / 3.6
                kcal += 0.06 + 0.012 * speed + 0.01 * incline
            }
            applySportData(SportData(
                speedKmh: speed, incline: incline, stepRate: pedalling ? (100 + 8 * speed).rounded() : 0
            ))
            reportTotals(withStrokes: false)
            effort = speed / 9
        default:
            let rpm = pedalling ? min(max(68 - 0.9 * Double(level - 1), 40.0), 75.0) + 6 * wave : 0
            reportRpm(rpm)
            effort = (2.4 * Double(level) + 0.5 * (rpm - 50)) / 70
        }

        // Heart rate drifts toward an effort-dependent target, max 2 bpm per second.
        let target = pedalling ? min(max(85 + 70 * effort, 80.0), 170.0) : 80.0
        heartRate += min(max(target - heartRate, -2.0), 2.0)
        reportHeartRate(Int(heartRate.rounded()))
    }

    /// Totals with the resolution the boxes use: whole metres, 0.1 kcal.
    private func reportTotals(withStrokes: Bool) {
        applySportData(SportData(
            distanceM: distanceM.rounded(.down),
            kcal: (kcal * 10).rounded(.down) / 10,
            strokes: withStrokes ? strokes.rounded(.down) : nil
        ))
    }

    override func setResistance(_ level: Int) {
        self.level = level
        // Like a 2.0 box echoing the active level on 0x8812.
        host.postDelayed(300) { [weak self] in
            guard let self, !self.released else { return }
            self.reportResistance(level)
        }
    }

    override func release() {
        released = true
        if let item = tick { host.cancel(item) }
        tick = nil
        super.release()
    }
}
