import CoreBluetooth
import Foundation

/// FTMS (0x1826) as spoken by Mobi machines (FtmsHandler in official app 4.5.17). Port of FtmsProtocol.kt.
///
/// Differences from what a generic FTMS client does:
///  - "Set Target Resistance Level" is sent as `04 PP` with ONE byte PP = level × 10.
///  - "Request Control" (`00`) is written first.
///  - Supported Resistance Level Range (2AD6) min/max are SINT16 × 0.1.
///  - Cross Trainer Data (2ACE) uses a 2-byte flags field on most Mobi ellipticals instead of
///    the 3 bytes required by the spec ("MB-E1010" / "Fibonacci" use 3); the size that makes
///    the payload length add up wins.
///  - Start = `07`, Stop = `08 01`, Pause = `08 02`.
final class FtmsProtocol: MachineProtocol {
    override var kind: ProtocolKind { .ftms }

    private var controlPoint: CBCharacteristic?
    private var crossTrainerFlagSize: Int
    private var lastCommand: [UInt8]?
    private var retriedAfterDenied = false

    override init(host: ProtocolHost) {
        let name = host.deviceName
        crossTrainerFlagSize = (name.hasPrefix("MB-E1010") || name.hasPrefix("Fibonacci")) ? 3 : 2
        super.init(host: host)
    }

    override func start() {
        let svc = BleUuids.ftmsService
        controlPoint = link.characteristic(svc, BleUuids.ftmsControlPoint)
        if host.state.readOnly {
            // Treadmill: the control point is never touched, not even Request Control (req 1.2).
            logRes("log_ftms_read_only")
        } else if let cp = controlPoint {
            // The official app never subscribes to the control point. Spec-compliant machines
            // require it before accepting writes; Mobi machines do not care.
            if cp.properties.contains(.indicate) { link.enableNotify(cp) }
            logRes("log_ftms_request_control")
            link.write(cp, bytesOf(0x00))
        } else {
            logRes("warn_no_2ad9")
        }

        if let ch = link.characteristic(svc, BleUuids.ftmsFeature) {
            link.read(ch) { [weak self] v in
                guard let self, let v, v.count >= 8 else { return }
                self.onFeatures(v)
            }
        }
        if let ch = link.characteristic(svc, BleUuids.ftmsResistanceRange) {
            link.read(ch) { [weak self] v in
                guard let self, let v else { return }
                self.onResistanceRange(v)
            }
        }
        for id in [BleUuids.ftmsCrossTrainerData, BleUuids.ftmsIndoorBikeData, BleUuids.ftmsRowerData,
                   BleUuids.ftmsTreadmillData, BleUuids.ftmsTrainingStatus, BleUuids.ftmsStatus] {
            guard let ch = link.characteristic(svc, id) else { continue }
            if ch.properties.contains(.notify) || ch.properties.contains(.indicate) {
                link.enableNotify(ch)
            }
        }
        setupStandardServices()
        // Until the first data notification says otherwise, guess from the data characteristics
        // offered, in the order 0x2ACD > 0x2ACE > 0x2AD1 > 0x2AD2 (the controller already closed
        // the gate when 0x2ACD exists).
        let guess: MachineFamily
        if link.characteristic(svc, BleUuids.ftmsTreadmillData) != nil {
            guess = .treadmill
        } else if link.characteristic(svc, BleUuids.ftmsCrossTrainerData) != nil {
            guess = .elliptical
        } else if link.characteristic(svc, BleUuids.ftmsRowerData) != nil {
            guess = .rower
        } else if link.characteristic(svc, BleUuids.ftmsIndoorBikeData) != nil {
            guess = .bike
        } else {
            guess = .unknown
        }
        if let code = guess.typeCode { reportMachineType(code, nil) }
        let desc = Self.describe(guess)
        host.update {
            $0.controlReady = true
            if $0.machineDescription == nil { $0.machineDescription = UiText(desc) }
        }
    }

    private var familyFromData = false

    /// The first data notification decides the family (req 2.1); a 0x2ACD one closes the gate.
    private func onDataFamily(_ family: MachineFamily) {
        if familyFromData { return }
        familyFromData = true
        if host.state.machineType != family.typeCode {
            if let code = family.typeCode { reportMachineType(code, nil) }
            let desc = Self.describe(family)
            host.update { $0.machineDescription = UiText(desc) }
            logRes("log_ftms_family", L(family.labelKey))
        }
        if family == .treadmill && !host.state.readOnly {
            host.resolveFamily(.treadmill, "reason_ftms_2acd")
        }
    }

    private static func describe(_ family: MachineFamily) -> String {
        switch family {
        case .elliptical: return "ftms_desc_elliptical"
        case .bike: return "ftms_desc_bike"
        case .rower: return "ftms_desc_rower"
        case .treadmill: return "ftms_desc_treadmill"
        case .unknown: return "ftms_desc_generic"
        }
    }

    private func onFeatures(_ v: [UInt8]) {
        let machine = Int(v[0]) | (Int(v[1]) << 8) | (Int(v[2]) << 16) | (Int(v[3]) << 24)
        let target = Int(v[4]) | (Int(v[5]) << 8) | (Int(v[6]) << 16) | (Int(v[7]) << 24)
        var mode = 0
        if (machine >> 7) & 1 == 1 { mode = 2 }   // Resistance Level Supported
        if (target >> 2) & 1 == 1 { mode = 3 }    // Resistance Target Setting Supported
        log(String(format: "2ACC: machine=0x%08lX target=0x%08lX", machine, target))
        host.update { $0.resistanceMode = mode }
        if (target >> 2) & 1 == 0 { logRes("log_ftms_no_target") }
    }

    private func onResistanceRange(_ v: [UInt8]) {
        logRes("log_ftms_range_raw", v.hex)
        guard v.count >= 4 else { return }
        let rawMin = v.s16le(0)
        let rawMax = v.s16le(2)
        var minLevel = Int((Double(rawMin) * 0.1).rounded())
        var maxLevel = Int((Double(rawMax) * 0.1).rounded())
        if maxLevel < 2 && (2...100).contains(rawMax) {
            // Some boards report whole levels here instead of 0.1 units.
            logRes("log_ftms_range_integer")
            minLevel = rawMin
            maxLevel = rawMax
        }
        if maxLevel > 0 { applyRange(minLevel, maxLevel, "src_device_2ad6") }
    }

    override func setResistance(_ level: Int) {
        guard let cp = controlPoint else {
            logRes("err_no_2ad9")
            return
        }
        let cmd: [UInt8]
        switch host.settings.ftmsEncoding {
        case .uint8x10:
            let p = level * 10
            if p > 255 { logRes("log_ftms_truncated", level) }
            cmd = bytesOf(0x04, min(p, 255))
        case .sint16x10:
            let p = level * 10
            cmd = bytesOf(0x04, p & 0xFF, (p >> 8) & 0xFF)
        case .uint8x1:
            cmd = bytesOf(0x04, level)
        }
        send(cp, cmd)
    }

    override func sendWorkout(_ cmd: WorkoutCommand) {
        guard let cp = controlPoint else { return }
        switch cmd {
        case .start: send(cp, bytesOf(0x07))
        case .stop: send(cp, bytesOf(0x08, 0x01))
        case .pause: send(cp, bytesOf(0x08, 0x02))
        }
    }

    private func send(_ cp: CBCharacteristic, _ cmd: [UInt8]) {
        lastCommand = cmd
        retriedAfterDenied = false
        link.write(cp, cmd)
    }

    override func onNotify(_ ch: CBUUID, _ value: [UInt8]) {
        if handleStandardNotify(ch, value) || value.isEmpty { return }
        switch ch {
        case BleUuids.ftmsControlPoint: onControlResponse(value)
        case BleUuids.ftmsCrossTrainerData:
            onDataFamily(.elliptical)
            parseCrossTrainer(value)
        case BleUuids.ftmsIndoorBikeData:
            onDataFamily(.bike)
            parseIndoorBike(value)
        case BleUuids.ftmsRowerData:
            onDataFamily(.rower)
            parseRower(value)
        case BleUuids.ftmsTreadmillData:
            onDataFamily(.treadmill)
            parseTreadmill(value)
        case BleUuids.ftmsStatus: onMachineStatus(value)
        case BleUuids.ftmsTrainingStatus:
            if value.count >= 2 { logRes("log_ftms_training_status", Int(value[1])) }
        default: break
        }
    }

    private func onControlResponse(_ v: [UInt8]) {
        guard v.count >= 3, v[0] == 0x80 else { return }
        let op = Int(v[1])
        let result = Int(v[2])
        let text: String
        switch result {
        case 1: text = L("ftms_result_1")
        case 2: text = L("ftms_result_2")
        case 3: text = L("ftms_result_3")
        case 4: text = L("ftms_result_4")
        case 5: text = L("ftms_result_5")
        default: text = L("ftms_result_n", result)
        }
        logRes("log_ftms_response", op, text)
        if result == 5 && !retriedAfterDenied, let again = lastCommand, let cp = controlPoint {
            retriedAfterDenied = true
            logRes("log_ftms_retry")
            link.write(cp, bytesOf(0x00))
            link.write(cp, again)
        }
    }

    private func onMachineStatus(_ v: [UInt8]) {
        switch v[0] {
        case 0x02:
            let paused = v.count > 1 && v[1] == 2
            host.update { $0.machineRunState = paused ? "run_paused" : "run_stopped" }
        case 0x04:
            host.update { $0.machineRunState = "run_running" }
        case 0x07:
            if v.count >= 2 { logRes("log_ftms_target_ack", Double(v[1]) / 10.0) }
        case 0xFF:
            logRes("log_ftms_control_lost")
        default:
            logRes("log_ftms_status", v.hex)
        }
    }

    // ------------------------------------------------------------- data parsing (tables in FtmsData)

    private func parseCrossTrainer(_ v: [UInt8]) {
        guard v.count >= 2 else { return }
        let fields = FtmsData.present(FtmsData.crossTrainer, v.u16le(0))
        let body = fields.reduce(0) { $0 + $1.size }
        let size: Int
        if v.count == 2 + body {
            size = 2
        } else if v.count == 3 + body {
            size = 3
        } else {
            size = crossTrainerFlagSize
        }
        if size != crossTrainerFlagSize {
            logRes("log_ftms_flag_size", size)
            crossTrainerFlagSize = size
        }
        applyValues(FtmsData.decode(v, size, fields))
    }

    private func parseIndoorBike(_ v: [UInt8]) {
        guard v.count >= 2 else {
            logRejected(BleUuids.ftmsIndoorBikeData, v)
            return
        }
        applyValues(FtmsData.parse(v, FtmsData.indoorBike))
    }

    private func parseRower(_ v: [UInt8]) {
        guard v.count >= 2 else {
            logRejected(BleUuids.ftmsRowerData, v)
            return
        }
        let m = FtmsData.parse(v, FtmsData.rower)
        applySportData(SportData(
            strokeRate: m["strokeRate"], distanceM: m["distance"], kcal: energy(m),
            strokes: m["strokes"], heartRate: m["hr"].map { Int($0) }
        ))
    }

    private func parseTreadmill(_ v: [UInt8]) {
        guard v.count >= 2 else {
            logRejected(BleUuids.ftmsTreadmillData, v)
            return
        }
        let m = FtmsData.parse(v, FtmsData.treadmill)
        applySportData(SportData(
            speedKmh: m["speed"], distanceM: m["distance"], kcal: energy(m),
            incline: m["incline"], heartRate: m["hr"].map { Int($0) }
        ))
    }

    /// Total energy; 0xFFFF means "not available" in FTMS.
    private func energy(_ m: [String: Double]) -> Double? {
        guard let e = m["energy"], e < 65535 else { return nil }
        return e
    }

    private func applyValues(_ m: [String: Double]) {
        if let r = m["resistance"] { reportResistance(Int(r.rounded())) }
        // Total distance / total energy are running counters; WorkoutTracker uses the increments.
        applySportData(SportData(
            cadence: m["cadence"], speedKmh: m["speed"], distanceM: m["distance"], kcal: energy(m),
            heartRate: m["hr"].map { Int($0) }
        ))
    }
}