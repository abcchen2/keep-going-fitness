import CoreBluetooth
import Foundation

/// Mobi "1.0" box (service FFE0 / FFF0 / FFC0, frames starting with 0xAB). Port of V1Protocol.kt.
///
/// The machine streams status frames:
///   AB 04 st TT SS bb xx i0 i1 i2 i3 .. .. RR ..
///   TT = device type (11 = elliptical), SS = sub type, bb = battery,
///   i0..i3 = revolution interval in ms (big endian), RR (byte 13) = current resistance.
/// Rowers send `AB 03 …` frames (sub type = byte 6 >> 5); treadmills send `AB 04` with TT = 12 and
/// a different layout (MobiFrames.v1Treadmill), plus `AD` (step interval) and `AE` (fold state) frames.
///
/// Resistance write (writeEllipticalMachineBleVer0x01 in the official app), to FFE0/FFE3:
///   AB 03 00 TT SS LV xx
/// TT, SS and xx are COPIED from the most recent frame the machine sent. A fixed or
/// zero-filled frame is ignored by the box, and nothing can be sent before the first frame arrives.
/// The write gate holds writes until the first frame tells the family (spec multi-machine).
final class V1Protocol: MachineProtocol {
    override var kind: ProtocolKind { .v1 }

    private var lastFrame: [UInt8]?
    private var statusFrame: [UInt8]?
    private var pendingLevel: Int?
    private var typeKnown = false
    private var type = -1
    private var subType = -1
    private var writeChar: CBCharacteristic?
    private var timers: [DispatchWorkItem] = []

    override func start() {
        for svc in [BleUuids.v1ServiceFFE0, BleUuids.v1ServiceFFF0, BleUuids.v1ServiceFFC0] {
            for id in BleUuids.v1NotifyChars {
                guard let ch = link.characteristic(svc, id), ch.properties.contains(.notify) else { continue }
                // The official app delays the FFE4 subscription by 2 s on "MB-HW" boxes.
                if id == BleUuids.v1CharFFE4 && host.deviceName.hasPrefix("MB-HW") {
                    timers.append(host.postDelayed(2000) { [weak self] in self?.link.enableNotify(ch) })
                } else {
                    link.enableNotify(ch)
                }
            }
        }
        setupStandardServices()
        writeChar = link.characteristic(BleUuids.v1ServiceFFE0, BleUuids.v1WriteElliptical)
            ?? link.findCharacteristic(BleUuids.v1WriteElliptical)
        if writeChar == nil { logRes("warn_no_ffe3") }
        host.update {
            $0.controlReady = true
            if $0.machineDescription == nil { $0.machineDescription = UiText("v1_waiting_frame") }
        }
    }

    override func onNotify(_ ch: CBUUID, _ value: [UInt8]) {
        if handleStandardNotify(ch, value) || value.isEmpty { return }
        // Treadmill-only frames (V1Handler 102–117): any of them is treadmill evidence.
        if value[0] == 0xAD {
            treadmillEvidence("reason_v1_ad")
            if value.count >= 3, let rate = MobiFrames.stepRate(value[1], value[2]) {
                host.update { $0.stepRate = rate }
            }
            return
        }
        if value[0] == 0xAE {
            treadmillEvidence("reason_v1_ae")
            if value.count >= 4 && value[1] == 1 { logRes("log_v1_fold_state", Int(value[3])) }
            return
        }
        lastFrame = value
        guard value[0] == 0xAB, value.count >= 11 else {
            logRejected(ch, value)
            return
        }
        if value[1] == 4 { statusFrame = value }

        if value[2] <= 3 { host.update { $0.battery = Int(value[5]) } }

        if !typeKnown { learnType(value) }
        let family = MachineFamily.fromType(type)

        switch family {
        case .treadmill:
            if let data = MobiFrames.v1Treadmill(value, folding: subType == 18) { applySportData(data) }
            return
        case .rower:
            // Stroke intervals only; see V2Protocol / req 4.6.
            if !host.state.unsupportedData {
                logRes("log_rower_unsupported")
                host.update { $0.unsupportedData = true }
            }
            logRejected(ch, value)
            return
        default:
            break
        }

        let bikeOrElliptical = family == .bike || family == .elliptical
        if value[1] == 4 && bikeOrElliptical && value.count > 13 {
            reportResistance(Int(value[13]))
        }

        if bikeOrElliptical {
            let interval = value.u32be(7)
            if interval > 0 {
                var rpm = 60_000.0 / Double(interval)
                if type == ResistanceTables.typeElliptical && subType == 17 { rpm /= 2 }
                reportRpm(rpm)
            }
        }

        if let level = pendingLevel {
            pendingLevel = nil
            logRes("log_v1_sending_queued", level)
            setResistance(level)
        }
    }

    /// First `AB 04` (type in byte 3) or `AB 03` (rower) frame: machine type, range and write gate.
    private func learnType(_ value: [UInt8]) {
        switch value[1] {
        case 4:
            type = Int(value[3])
            subType = Int(value[4])
        case 3:
            type = ResistanceTables.typeRowing
            subType = Int(value[6]) >> 5
        default:
            return
        }
        typeKnown = true
        let desc = ResistanceTables.describe(type, subType)
        logRes("log_v1_frame", type, subType, desc.resolve(), value.hex)
        host.update { $0.machineDescription = desc }
        reportMachineType(type, subType)
        let family = MachineFamily.fromType(type)
        host.resolveFamily(family, "reason_v1_frame")
        if family.controllable {
            let caps = ResistanceTables.v1(type, subType)
            applyRange(1, caps.max, "src_official_table", mode: caps.mode)
        }
    }

    /// Also late evidence: a box first seen as another type is treated as a treadmill from now on.
    private func treadmillEvidence(_ reasonKey: String) {
        if type != ResistanceTables.typeTreadmill {
            typeKnown = true
            type = ResistanceTables.typeTreadmill
            reportMachineType(type, subType >= 0 ? subType : nil)
            let desc = ResistanceTables.typeName(type)
            host.update { $0.machineDescription = desc }
        }
        if !host.state.readOnly { host.resolveFamily(.treadmill, reasonKey) }
    }

    override func setResistance(_ level: Int) {
        guard let ch = writeChar else {
            logRes("err_no_ffe3")
            return
        }
        let frame = statusFrame ?? lastFrame.flatMap { $0.count > 6 ? $0 : nil }
        guard let f = frame else {
            pendingLevel = level
            logRes("log_v1_queued", level)
            return
        }
        link.write(ch, bytesOf(0xAB, 0x03, 0x00, Int(f[3]), Int(f[4]), level, Int(f[6])))
    }

    override func release() {
        timers.forEach { host.cancel($0) }
        timers.removeAll()
    }
}
