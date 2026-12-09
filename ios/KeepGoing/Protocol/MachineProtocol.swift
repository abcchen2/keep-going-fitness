import CoreBluetooth
import Foundation

/// What a protocol implementation may use. Everything runs on the main queue.
/// Port of protocol/MachineProtocol.kt.
protocol ProtocolHost: AnyObject {
    var link: GattLink { get }
    var deviceName: String { get }
    var settings: AppSettings { get }
    var state: MachineState { get }
    func update(_ transform: (inout MachineState) -> Void)
    func log(_ line: String)
    @discardableResult
    func postDelayed(_ delayMs: Int, _ block: @escaping () -> Void) -> DispatchWorkItem
    func cancel(_ item: DispatchWorkItem)
    /// The protocol learned the machine family (spec multi-machine, req 1.3). treadmill closes the
    /// write gate for good, marks the session read-only and remembers the peripheral; any other
    /// family opens the gate and releases the held writes. `reasonKey` is a string key for the log.
    func resolveFamily(_ family: MachineFamily, _ reasonKey: String)
}

class MachineProtocol {
    unowned let host: ProtocolHost

    init(host: ProtocolHost) {
        self.host = host
    }

    var kind: ProtocolKind { fatalError("subclass must override kind") }

    /// Called once after service discovery. Subscribe, read capabilities, etc.
    func start() {}

    func onNotify(_ ch: CBUUID, _ value: [UInt8]) {}

    /// Sends a resistance level (already clamped to the machine range by the controller).
    func setResistance(_ level: Int) {}

    /// Start/pause/stop for machines that need it. 1.0 and HuanTong boards have no such command.
    func sendWorkout(_ cmd: WorkoutCommand) {}

    /// Stop timers. The link is closed by the controller.
    func release() {
        stopHeartRateWatchdog()
    }

    // ------------------------------------------------------------- shared helpers

    var link: GattLink { host.link }

    func log(_ line: String) { host.log(line) }

    func logRes(_ key: String, _ args: Any...) { host.log(Lf(key, args)) }

    /// Resistance range from the built-in tables, unless the user set an override.
    func applyRange(_ minLevel: Int, _ maxLevel: Int, _ sourceKey: String, mode: Int? = nil) {
        let override = host.settings.maxResistanceOverride
        let realMax = override > 0 ? override : maxLevel
        let realSource = override > 0 ? "range_manual" : sourceKey
        let newMin = max(minLevel, 1)
        let newMax = max(realMax, newMin)
        host.update {
            $0.resistanceMin = newMin
            $0.resistanceMax = newMax
            $0.resistanceRangeSource = realSource
            if let mode { $0.resistanceMode = mode }
            $0.targetResistance = min(max($0.targetResistance, newMin), newMax)
        }
        if let mode {
            logRes("log_range_mode", newMin, newMax, L(realSource), L(ResistanceTables.modeText(mode)))
        } else {
            logRes("log_range", newMin, newMax, L(realSource))
        }
    }

    func reportResistance(_ level: Int) {
        guard level > 0 else { return }
        host.update { $0.reportedResistance = level }
    }

    func reportRpm(_ rpm: Double) {
        // Sanity window for RPM values.
        guard rpm >= 0, rpm <= 200 else { return }
        let now = monotonicMs()
        host.update {
            $0.rpm = rpm
            $0.rpmUpdatedAt = now
        }
    }

    /// Machine heart rate (hand grips, 0x2A37 or the FTMS data field). A valid reading refreshes
    /// `heartRateUpdatedAt`; 0 means the grips report no contact (see reportHeartRateLost).
    /// Other out-of-range values are dropped silently (sensor glitch).
    func reportHeartRate(_ hr: Int) {
        if (30...250).contains(hr) {
            let now = monotonicMs()
            hrValidAt = now
            hrContact = true
            host.update {
                $0.heartRate = hr
                $0.heartRateUpdatedAt = now
            }
        } else if hr == 0 {
            reportHeartRateLost()
        }
    }

    /// No heart-rate contact (hands off the grips, or the sensor reports contact lost).
    /// The last reading is kept: grips drop single readings while the hands are on them, and
    /// some machines send 0 in their data frames while 0x2A37 carries the heart rate, so
    /// clearing here made the value flicker. Without new valid readings the UI stops showing
    /// it after its freshness window. Logs only on the transition from a live reading.
    func reportHeartRateLost() {
        if hrContact {
            hrContact = false
            logRes("log_hr_contact_lost")
        }
    }

    // ------------------------------------------------------------- heart-rate watchdog
    //
    // The heart-rate characteristic (0x2A37) is subscribed once in `setupStandardServices`.
    // Some machines stop sending those notifications after contact is lost and never resume
    // them on their own, so a re-grip leaves the UI without heart rate until the user
    // reconnects. While the link is up and 0x2A37 delivered a heart rate before, re-enable
    // the notification when it has gone silent, or when it keeps reporting only "no contact"
    // for long. Never while valid readings arrive: rewriting the CCCD can restart the
    // machine's measurement. The firmware does the same.

    /// Re-subscribe when 0x2A37 sent nothing at all for this long.
    private static let hrSilentMs: Int64 = 5_000
    /// Re-subscribe when 0x2A37 kept sending, but no valid heart rate, for this long.
    private static let hrNoReadingMs: Int64 = 15_000
    /// Minimum gap between two watchdog re-subscriptions.
    private static let hrResubscribeMs: Int64 = 10_000
    /// How often the watchdog checks for a stale heart rate.
    private static let hrWatchdogMs: Int64 = 5_000

    private var hrWatchdog: DispatchWorkItem?
    private var hrLastResubscribeAt: Int64 = 0
    /// 0x2A37 delivered a valid heart rate on this link.
    private var hrNotified = false
    /// Last valid heart rate from any source.
    private var hrValidAt: Int64 = 0
    /// Last 0x2A37 notification of any value.
    private var hrPacketAt: Int64 = 0
    /// The last reading was valid (for the contact-lost log).
    private var hrContact = false

    private func startHeartRateWatchdog() {
        guard hrWatchdog == nil else { return }
        scheduleHrWatchdogCheck()
    }

    private func scheduleHrWatchdogCheck() {
        hrWatchdog = host.postDelayed(Int(Self.hrWatchdogMs)) { [weak self] in
            self?.runHrWatchdogCheck()
        }
    }

    private func runHrWatchdogCheck() {
        let s = host.state
        let now = monotonicMs()
        let silent = now - hrPacketAt >= Self.hrSilentMs
        let noReading = now - hrValidAt >= Self.hrNoReadingMs
        if s.phase == .ready && hrNotified &&
            now - hrValidAt >= Self.hrSilentMs && (silent || noReading) &&
            now - hrLastResubscribeAt >= Self.hrResubscribeMs {
            if let ch = link.characteristic(BleUuids.serviceHeartRate, BleUuids.charHeartRate) {
                hrLastResubscribeAt = now
                logRes("log_hr_resubscribe")
                link.enableNotify(ch)
            }
        }
        scheduleHrWatchdogCheck()
    }

    private func stopHeartRateWatchdog() {
        if let item = hrWatchdog { host.cancel(item) }
        hrWatchdog = nil
    }

    func reportMachineType(_ type: Int, _ subType: Int?) {
        host.update {
            $0.machineType = type
            $0.subType = subType
        }
    }

    /// Rower stroke rate, strokes per minute.
    func reportStrokeRate(_ spm: Double) {
        guard spm >= 0, spm <= 100 else { return }
        let now = monotonicMs()
        host.update {
            $0.strokeRate = spm
            $0.strokeRateUpdatedAt = now
        }
    }

    /// Values from one decoded data frame. Totals are stored as reported; the tracker uses their
    /// increments. Heart rate 0 means no hand contact (see reportHeartRate).
    func applySportData(_ d: SportData) {
        if let c = d.cadence { reportRpm(c) }
        if let spm = d.strokeRate { reportStrokeRate(spm) }
        if let hr = d.heartRate { reportHeartRate(hr) }
        let speed: Double? = d.speedKmh.flatMap { $0 >= 0 && $0 <= 40 ? $0 : nil }
        let now = monotonicMs()
        host.update { s in
            if let speed {
                s.deviceSpeedKmh = speed
                s.speedUpdatedAt = now
            }
            if let v = d.distanceM { s.deviceDistanceM = v }
            if let v = d.kcal { s.deviceCalories = v }
            if let v = d.strokes { s.deviceStrokes = v }
            if let v = d.incline { s.incline = v }
            if let v = d.stepRate { s.stepRate = v }
        }
        if let code = d.errorCode { reportErrorCode(code) }
    }

    /// Treadmill error code (1.0 box frame byte 17); 0 = no error. Logged when it changes.
    func reportErrorCode(_ code: Int) {
        let current = host.state.machineError
        if code == 0 {
            if case .code(_)? = current { host.update { $0.machineError = nil } }
            return
        }
        if current == MachineError.code(code) { return }
        logRes("log_machine_error", code)
        host.update { $0.machineError = .code(code) }
    }

    private var rejected: [CBUUID: Int] = [:]
    private static let maxRejectedLogs = 20

    /// A frame this protocol cannot interpret, logged in hex for volunteers (req 8.2). Capped at 20 per
    /// characteristic so a stream of them cannot push everything else out of the log.
    func logRejected(_ ch: CBUUID, _ value: [UInt8]) {
        let n = (rejected[ch] ?? 0) + 1
        rejected[ch] = n
        if n <= MachineProtocol.maxRejectedLogs { logRes("log_frame_rejected", ch.shortName, value.hex) }
    }

    /// Device information, battery and heart rate, handled the same way for every protocol.
    func setupStandardServices() {
        for id in [BleUuids.charModelNumber, BleUuids.charFirmware] {
            guard let ch = link.characteristic(BleUuids.serviceDeviceInfo, id) else { continue }
            link.read(ch) { [weak self] v in
                guard let self, let v else { return }
                let trim = CharacterSet.whitespacesAndNewlines.union(CharacterSet(charactersIn: "\u{0}"))
                let text = String(decoding: v, as: UTF8.self).trimmingCharacters(in: trim)
                let isModel = id == BleUuids.charModelNumber
                self.logRes(isModel ? "log_model" : "log_firmware", text)
                self.host.update {
                    if isModel { $0.modelNumber = text } else { $0.firmware = text }
                }
            }
        }
        if let ch = link.characteristic(BleUuids.serviceBattery, BleUuids.charBatteryLevel) {
            link.read(ch) { [weak self] v in
                guard let self, let v, let first = v.first else { return }
                self.host.update { $0.battery = Int(first) }
            }
        }
        if let ch = link.characteristic(BleUuids.serviceHeartRate, BleUuids.charHeartRate) {
            link.enableNotify(ch)
            startHeartRateWatchdog()
        }
    }

    /// Returns true if `ch` was a standard characteristic and has been handled.
    func handleStandardNotify(_ ch: CBUUID, _ value: [UInt8]) -> Bool {
        if ch == BleUuids.charHeartRate {
            if value.count >= 2 {
                hrPacketAt = monotonicMs()
                // Flags (Bluetooth Heart Rate Measurement): bit 0 = 16-bit value,
                // bits 1-2 = sensor contact status (0 not supported, 1 supported but
                // no contact, 2 contact detected). A no-contact frame may still carry
                // an old value, so its number is not used.
                let contact = (Int(value[0]) >> 1) & 0x03
                if contact == 1 {
                    reportHeartRateLost()
                } else {
                    let hr: Int
                    if value[0] & 1 == 0 {
                        hr = Int(value[1])
                    } else {
                        hr = value.count >= 3 ? value.u16le(1) : 0
                    }
                    if (30...250).contains(hr) { hrNotified = true }
                    reportHeartRate(hr)
                }
            }
            return true
        }
        if ch == BleUuids.charBatteryLevel {
            if let first = value.first { host.update { $0.battery = Int(first) } }
            return true
        }
        return false
    }
}
