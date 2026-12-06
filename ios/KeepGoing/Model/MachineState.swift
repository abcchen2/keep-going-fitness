import Foundation

// Port of model/MachineState.kt. String resource ids become string keys (see L.swift).

/// Monotonic milliseconds, the counterpart of Android SystemClock.elapsedRealtime().
func monotonicMs() -> Int64 { Int64(ProcessInfo.processInfo.systemUptime * 1000) }

/// Wall-clock milliseconds since 1970, like System.currentTimeMillis().
func wallClockMs() -> Int64 { Int64(Date().timeIntervalSince1970 * 1000) }

enum ConnectionPhase {
    case idle, scanning, connecting, settingUp, ready, reconnecting

    var labelKey: String {
        switch self {
        case .idle: return "phase_idle"
        case .scanning: return "phase_scanning"
        case .connecting: return "phase_connecting"
        case .settingUp: return "phase_setting_up"
        case .ready: return "phase_ready"
        case .reconnecting: return "phase_reconnecting"
        }
    }
}

enum ProtocolKind {
    case v2, v1, huanTong, ftms, demo

    var labelKey: String {
        switch self {
        case .v2: return "protocol_v2"
        case .v1: return "protocol_v1"
        case .huanTong: return "protocol_huantong"
        case .ftms: return "protocol_ftms"
        case .demo: return "protocol_demo"
        }
    }
}

/// User choice for protocol selection. AUTO detects the protocol in priority order.
/// Raw values are the Android enum names, used as the stored setting.
enum ProtocolChoice: String, CaseIterable {
    case auto = "AUTO", v2 = "V2", v1 = "V1", huanTong = "HUANTONG", ftms = "FTMS"

    var labelKey: String {
        switch self {
        case .auto: return "choice_auto"
        case .v2: return "choice_v2"
        case .v1: return "choice_v1"
        case .huanTong: return "choice_huantong"
        case .ftms: return "choice_ftms"
        }
    }

    var kind: ProtocolKind? {
        switch self {
        case .auto: return nil
        case .v2: return .v2
        case .v1: return .v1
        case .huanTong: return .huanTong
        case .ftms: return .ftms
        }
    }
}

/// How the FTMS "Set Target Resistance Level" (0x04) parameter is encoded.
/// A single byte = level × 10 (FTMS v1.0 UINT8, 0.1 resolution).
enum FtmsResistanceEncoding: String, CaseIterable {
    case uint8x10 = "UINT8_X10", sint16x10 = "SINT16_X10", uint8x1 = "UINT8_X1"
}

enum WorkoutCommand {
    case start, pause, stop

    var labelKey: String {
        switch self {
        case .start: return "cmd_start"
        case .pause: return "cmd_pause"
        case .stop: return "cmd_stop"
        }
    }
}

/// Machine family from the device type code the machine reports (spec multi-machine, req 2).
/// The movement signal is cadence for ellipticals and bikes, stroke rate for rowers and belt
/// speed for treadmills (whose live cell shows the step rate).
enum MachineFamily: CaseIterable {
    case elliptical, bike, rower, treadmill, unknown

    var typeCode: Int? {
        switch self {
        case .elliptical: return 11
        case .bike: return 10
        case .rower: return 9
        case .treadmill: return 12
        case .unknown: return nil
        }
    }

    var labelKey: String {
        switch self {
        case .elliptical: return "type_elliptical"
        case .bike: return "type_bike"
        case .rower: return "type_rowing"
        case .treadmill: return "type_treadmill"
        case .unknown: return "type_generic"
        }
    }

    /// Resistance can be set from the app (never for rowers and treadmills).
    var controllable: Bool { self != .rower && self != .treadmill }

    static func fromType(_ code: Int?) -> MachineFamily {
        guard let code else { return .unknown }
        return allCases.first { $0.typeCode == code } ?? .unknown
    }
}

/// Machine-side problem shown on the workout page.
enum MachineError: Equatable {
    /// 2.0 box 0x880E byte 1 = 2.
    case emergencyStop
    /// 1.0 box treadmill frame byte 17.
    case code(Int)
}

/// Calorie formula. Both are reimplemented in `CalorieModel` from the formulas and constants
/// observed from the machines' own behaviour, so totals match what owners saw on the machine.
/// Documented in docs/PROTOCOL.en.md §7.
enum CalorieAlgorithm: String, CaseIterable {
    case officialNew = "OFFICIAL_NEW", officialOld = "OFFICIAL_OLD"
}

struct MachineState {
    var phase: ConnectionPhase = .idle
    var deviceName: String?
    var deviceAddress: String?
    var protocolKind: ProtocolKind?
    /// Resolved at display time so it follows the system language.
    var machineDescription: UiText?
    var resistanceMin = 1
    var resistanceMax = 24
    /// Where the min/max came from, shown to the user (string key).
    var resistanceRangeSource = "range_default"
    /// Mobi resistance mode: 0 none, 1 write only, 2 read only, 3 read+write.
    var resistanceMode: Int?
    /// Last level this app sent (or will keep sending, for HuanTong).
    var targetResistance = 1
    /// Level reported back by the machine, if the protocol reports it.
    var reportedResistance: Int?
    /// Device type code as reported by the machine (9 rowing, 10 bike, 11 elliptical); nil = unknown.
    var machineType: Int?
    var subType: Int?
    /// Live cadence. Considered stale when rpmUpdatedAt is older than a few seconds.
    var rpm: Double?
    var rpmUpdatedAt: Int64 = 0
    /// Rower stroke rate (strokes per minute), stale like rpm.
    var strokeRate: Double?
    var strokeRateUpdatedAt: Int64 = 0
    /// Speed reported by the machine (km/h), if any.
    var deviceSpeedKmh: Double?
    var speedUpdatedAt: Int64 = 0
    /// Treadmill incline (%) and step rate (steps per minute), display only.
    var incline: Double?
    var stepRate: Double?
    /// Rower stroke counter (running total, like deviceDistanceM).
    var deviceStrokes: Double?
    var machineError: MachineError?
    /// Treadmill: the write gate is closed, nothing is ever sent to the machine (req 1).
    /// One-way for the session; a new connection starts with false and is re-checked.
    var readOnly = false
    /// The machine sends data this app cannot interpret yet (rowers with stroke intervals only).
    var unsupportedData = false
    /// Diagnostics for the log summary (req 8.1): 2.0 box 0x8801 and 0x8803 values.
    var v2UploadMode: Int?
    var v2MachineType: String?
    /// Running totals reported by the machine itself (V2 0x8813, FTMS 2ACE/2AD2). Absolute counters
    /// that may start non-zero or reset; the workout tracker only uses their per-second increments.
    var deviceDistanceM: Double?
    var deviceCalories: Double?
    /// Last machine heart rate; nil = no hand contact / no sensor. Cleared at once when the
    /// machine reports 0 or contact lost.
    var heartRate: Int?
    /// Monotonic timestamp of the last valid heart-rate reading; 0 = none seen yet. The UI
    /// only shows the value while it is fresh (5 s).
    var heartRateUpdatedAt: Int64 = 0
    var battery: Int?
    /// String key.
    var machineRunState: String?
    var modelNumber: String?
    var firmware: String?
    /// True once the protocol finished its setup and accepts resistance commands.
    var controlReady = false
    /// String key.
    var lastError: String?

    var family: MachineFamily { readOnly ? .treadmill : MachineFamily.fromType(machineType) }

    /// Resistance card and commands: never for treadmills (read-only) or rowers.
    var resistanceControllable: Bool { !readOnly && family.controllable }
}

struct FoundDevice: Identifiable {
    /// CoreBluetooth peripheral identifier (iOS has no MAC addresses).
    let address: String
    let name: String?
    let rssi: Int
    let serviceHints: [String]
    var id: String { address }
}

enum WorkoutStatus {
    case idle, running, autoPaused, paused, finished

    var labelKey: String {
        switch self {
        case .idle: return "status_idle"
        case .running: return "status_running"
        case .autoPaused: return "status_auto_paused"
        case .paused: return "status_paused"
        case .finished: return "status_finished"
        }
    }
}

/// Where a total comes from, so the user can judge the number.
enum DataSource {
    /// notReported: rowers and treadmills have no formula; without a machine counter the value is unknown.
    case none, machine, formula, notReported

    var labelKey: String {
        switch self {
        case .none: return "source_none"
        case .machine: return "source_machine"
        case .formula: return "source_formula"
        case .notReported: return "source_not_reported"
        }
    }
}

struct WorkoutStats {
    var status: WorkoutStatus = .idle
    var startedAt: Int64 = 0
    /// Seconds spent in RUNNING (pauses do not count).
    var activeSec = 0
    var distanceM = 0.0
    var calories = 0.0
    var distanceSource: DataSource = .none
    var calorieSource: DataSource = .none
    var speedKmh = 0.0
    var avgRpm = 0.0
    var avgResistance = 0.0
    var avgHeartRate: Int?
    var maxHeartRate: Int?
    /// Current calorie burn rate (kcal/min), shown so an unrealistic value is easy to spot.
    var kcalPerMin = 0.0
    /// True once a FINISHED workout has been written to the history (long enough to keep).
    var recorded = false
    /// Device type code of the machine (labels and units); nil = not known yet.
    var machineType: Int?
    /// Rower strokes counted in this workout.
    var strokes = 0

    var family: MachineFamily { MachineFamily.fromType(machineType) }
}

struct WorkoutRecord {
    let startedAt: Int64
    let activeSec: Int
    let distanceM: Double
    let calories: Double
    /// Average movement signal: cadence (rpm), stroke rate (spm) or belt speed (km/h, treadmill).
    let avgRpm: Double
    let avgResistance: Double
    let avgHeartRate: Int?
    let maxHeartRate: Int?
    /// Device type code; records from before multi-machine support load as 11 (elliptical).
    var machineType = 11
    var strokes: Int? = nil

    var family: MachineFamily { MachineFamily.fromType(machineType) }
}
