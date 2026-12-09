import SwiftUI
import UIKit

/// How long "Hold to finish" has to be held.
private let holdToFinishSec = 1.2

/// Workout page while connected (port of ui/WorkoutScreen.kt): session bar, timer, six metrics,
/// resistance card and the pause / hold-to-finish buttons. No tab bar.
/// Target minutes / cadence come from RootView (quick start or the Sport banner),
/// mirroring the Android LandscapeWorkout target display.
struct WorkoutScreen: View {
    let targetMinutes: Int
    let targetRpm: Int
    let onTargetRpmChange: (Int) -> Void

    @EnvironmentObject private var controller: EllipticalController
    @EnvironmentObject private var workout: WorkoutTracker
    @State private var showDetails = false
    @State private var showRpmTarget = false

    var body: some View {
        let state = controller.state
        let stats = workout.stats
        VStack(spacing: 0) {
            SessionBar(state: state, onDetails: { showDetails = true }, onDisconnect: { controller.disconnect() })
            ScrollView {
                VStack(spacing: 16) {
                    TimerView(stats: stats, targetMinutes: targetMinutes)
                    MachineNotices(state: state)
                    if state.family.controllable {
                        CadenceTargetBar(state: state, targetRpm: targetRpm, onTap: { showRpmTarget = true })
                    }
                    DarkCard(padding: 16) { LiveMetrics(stats: stats, state: state) }
                    if state.protocolKind == .demo {
                        DemoRow()
                    }
                    if state.readOnly {
                        // Treadmills: no resistance control at all, only the read-only notice (req 1.6).
                        ReadOnlyNotice()
                    } else if state.family == .rower {
                        Hint(text: L("workout_rower_note")).frame(maxWidth: .infinity, alignment: .leading)
                    } else {
                        ResistanceCard(state: state, onSet: { controller.setResistance($0) })
                        ResistanceHints(state: state)
                    }
                }
                .padding(.bottom, 4)
            }
            WorkoutButtons(stats: stats, tracker: workout)
                .padding(.top, 12)
            Text(state.phase == .ready || state.phase == .reconnecting ? L("workout_footer") : " ")
                .font(.system(size: 12))
                .foregroundColor(Theme.textSecondary)
                .frame(maxWidth: .infinity)
                .padding(.vertical, 12)
        }
        .padding(.horizontal, 20)
        .background(Theme.background.ignoresSafeArea())
        .sheet(isPresented: $showDetails) {
            DeviceDetails(state: state, stats: stats) { showDetails = false }
        }
        .sheet(isPresented: $showRpmTarget) {
            RpmTargetSheet(targetRpm: targetRpm, onSelect: { rpm in
                onTargetRpmChange(rpm)
                showRpmTarget = false
            }, onClose: { showRpmTarget = false })
        }
    }
}

private struct SessionBar: View {
    let state: MachineState
    let onDetails: () -> Void
    let onDisconnect: () -> Void

    var body: some View {
        VStack(alignment: .leading, spacing: 4) {
            HStack {
                Button(action: onDetails) {
                    HStack(spacing: 10) {
                        PhaseDot(phase: state.phase)
                        Text(title)
                            .font(.system(size: 16, weight: .medium))
                            .foregroundColor(Theme.text)
                            .lineLimit(1)
                            .truncationMode(.middle)
                        Image(systemName: "info.circle")
                            .font(.system(size: 15))
                            .foregroundColor(Theme.textSecondary)
                    }
                    .frame(minHeight: 44)
                    .contentShape(Rectangle())
                }
                .buttonStyle(.plain)
                .accessibilityHint(L("workout_device_details"))
                Spacer()
                Button(L("action_disconnect"), action: onDisconnect)
                    .font(.system(size: 15))
                    .foregroundColor(Theme.textSecondary)
                    .frame(minHeight: 44)
            }
            .frame(height: 56)
            if let err = state.lastError {
                Hint(text: L(err), color: Theme.error).padding(.bottom, 8)
            }
        }
    }

    private var title: String {
        if state.phase == .ready, let name = state.deviceName { return name }
        return [L(state.phase.labelKey), state.deviceName].compactMap { $0 }.joined(separator: " · ")
    }
}

private struct TimerView: View {
    let stats: WorkoutStats
    let targetMinutes: Int

    var body: some View {
        let paused = stats.status != .running
        VStack(spacing: 0) {
            Text(L(stats.status.labelKey))
                .font(.system(size: 15, weight: .medium))
                .foregroundColor(paused ? Theme.textSecondary : Theme.accent)
            Text(Format.duration(stats.activeSec))
                .font(.system(size: stats.activeSec >= 3600 ? 80 : 104, weight: .bold))
                .monospacedDigit()
                .foregroundColor(Theme.text)
                .lineLimit(1)
                .minimumScaleFactor(0.5)
                .opacity(paused ? 0.45 : 1)
            if targetMinutes > 0 {
                Text(L("workout_target_time", Format.duration(targetMinutes * 60)))
                    .font(.system(size: 15))
                    .foregroundColor(Theme.textSecondary)
                    .padding(.top, 2)
            }
        }
        .frame(maxWidth: .infinity)
        .padding(.top, 8)
    }
}

/// Cadence target bar (port of the Android LandscapeWorkout TargetBar):
/// gradient fill + yellow dot at the current cadence, caption below, tap to
/// change the target cadence. Progress is live cadence / target, clamped 0...1.
private struct CadenceTargetBar: View {
    let state: MachineState
    let targetRpm: Int
    let onTap: () -> Void

    var body: some View {
        let now = monotonicMs()
        let liveRpm = state.rpm.flatMap { $0 > 0 && now - state.rpmUpdatedAt <= 5000 ? $0 : nil } ?? 0
        let progress = targetRpm > 0 ? min(max(liveRpm / Double(targetRpm), 0), 1) : 0
        Button(action: onTap) {
            VStack(spacing: 4) {
                GeometryReader { geo in
                    ZStack(alignment: .leading) {
                        RoundedRectangle(cornerRadius: 5, style: .continuous)
                            .fill(Color.white.opacity(0.12))
                        LinearGradient(
                            colors: [Theme.accent, Theme.green],
                            startPoint: .leading, endPoint: .trailing
                        )
                        .clipShape(RoundedRectangle(cornerRadius: 5, style: .continuous))
                        .frame(width: max(geo.size.width * progress, progress > 0 ? 10 : 0))
                        Circle()
                            .fill(Theme.accent)
                            .frame(width: 22, height: 22)
                            .offset(x: max(geo.size.width * progress - 11, 0))
                    }
                }
                .frame(height: 10)
                Text(L("workout_standard_rpm") + " \(targetRpm) rpm · " + Format.zero(liveRpm))
                    .font(.system(size: 12))
                    .foregroundColor(Theme.textSecondary)
            }
            .padding(16)
            .frame(maxWidth: .infinity)
            .background(Theme.card)
            .clipShape(RoundedRectangle(cornerRadius: 16, style: .continuous))
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
    }
}

/// Target-cadence picker: same options as Android (40 / 50 / 60 / 70 / 80 rpm).
private struct RpmTargetSheet: View {
    let targetRpm: Int
    let onSelect: (Int) -> Void
    let onClose: () -> Void

    var body: some View {
        NavigationView {
            List([40, 50, 60, 70, 80], id: \.self) { rpm in
                Button(action: { onSelect(rpm) }) {
                    HStack {
                        Text("\(rpm) rpm")
                            .foregroundColor(Theme.text)
                        Spacer()
                        if rpm == targetRpm {
                            Image(systemName: "checkmark")
                                .foregroundColor(Theme.accent)
                        }
                    }
                }
            }
            .scrollContentBackground(.hidden)
            .background(Theme.background.ignoresSafeArea())
            .navigationTitle(L("workout_standard_rpm"))
            .navigationBarTitleDisplayMode(.inline)
            .toolbar {
                ToolbarItem(placement: .cancellationAction) {
                    Button(L("action_cancel"), action: onClose).foregroundColor(Theme.accent)
                }
            }
        }
        .preferredColorScheme(.dark)
    }
}

/// Six live numbers; which six depends on the machine family (req 2.3, 4, 5.6).
private struct LiveMetrics: View {
    let stats: WorkoutStats
    let state: MachineState

    var body: some View {
        MetricGrid(items: items, columns: 3)
    }

    private var items: [MetricItem] {
        let now = monotonicMs()
        func fresh(_ value: Double?, _ at: Int64) -> Double? {
            guard let v = value, v > 0, now - at <= 5000 else { return nil }
            return v
        }
        // The last heart rate stays 3 s without a new valid reading (grips drop single readings).
        let liveHr = state.heartRate.flatMap { now - state.heartRateUpdatedAt <= 3000 ? $0 : nil }
        let (distance, distanceUnit) = Format.distanceParts(stats.distanceM)
        let distanceCell = MetricItem(label: L("metric_distance"),
                                      value: stats.distanceSource == .notReported ? nil : distance, unit: distanceUnit)
        let caloriesCell = MetricItem(label: L("metric_calories"),
                                      value: stats.calorieSource == .notReported ? nil : Format.one(stats.calories),
                                      unit: L("unit_kcal"))
        let burnCell = MetricItem(label: L("metric_burn_rate"),
                                  value: stats.calorieSource == .notReported ? nil : Format.one(stats.kcalPerMin),
                                  unit: L("unit_kcal_per_min"))
        let hrCell = MetricItem(label: L("metric_heart_rate"), value: liveHr.map { String($0) }, unit: L("unit_bpm"))
        switch state.family {
        case .rower:
            return [
                distanceCell,
                caloriesCell,
                MetricItem(label: L("metric_stroke_rate"),
                           value: fresh(state.strokeRate, state.strokeRateUpdatedAt).map { Format.zero($0) } ?? "0",
                           unit: L("unit_spm")),
                MetricItem(label: L("metric_strokes"), value: String(stats.strokes), unit: nil),
                burnCell,
                hrCell,
            ]
        case .treadmill:
            return [
                distanceCell,
                caloriesCell,
                MetricItem(label: L("metric_speed"), value: Format.one(stats.speedKmh), unit: L("unit_kmh")),
                MetricItem(label: L("metric_incline"), value: state.incline.map { Format.zero($0) }, unit: L("unit_percent")),
                MetricItem(label: L("metric_step_rate"), value: state.stepRate.map { Format.zero($0) }, unit: L("unit_steps_per_min")),
                hrCell,
            ]
        default:
            return [
                distanceCell,
                caloriesCell,
                MetricItem(label: L("metric_speed"), value: Format.one(stats.speedKmh), unit: L("unit_kmh")),
                MetricItem(label: L("metric_cadence"),
                           value: fresh(state.rpm, state.rpmUpdatedAt).map { Format.zero($0) } ?? "0",
                           unit: L("unit_rpm")),
                burnCell,
                hrCell,
            ]
        }
    }
}

/// Shown instead of the resistance card for treadmills (req 1.6).
private struct ReadOnlyNotice: View {
    var body: some View {
        DarkCard(padding: 16) {
            Text(L("workout_read_only_title")).font(.system(size: 16, weight: .semibold)).foregroundColor(Theme.warning)
            Hint(text: L("workout_read_only"), color: Theme.text)
        }
    }
}

/// Emergency stop, machine error codes and "not supported yet" data.
private struct MachineNotices: View {
    let state: MachineState

    var body: some View {
        VStack(alignment: .leading, spacing: 6) {
            switch state.machineError {
            case .emergencyStop?:
                Hint(text: L("workout_emergency_stop"), color: Theme.error)
            case .code(let code)?:
                Hint(text: L("workout_machine_error", code), color: Theme.error)
            case nil:
                EmptyView()
            }
            if state.unsupportedData {
                Hint(text: L("workout_unsupported"), color: Theme.warning)
            }
        }
        .frame(maxWidth: .infinity, alignment: .leading)
    }
}

private struct DemoRow: View {
    @EnvironmentObject private var controller: EllipticalController

    var body: some View {
        DarkCard(padding: 16) {
            Toggle(isOn: $controller.demoPedalling) {
                VStack(alignment: .leading, spacing: 2) {
                    Text(L("card_demo")).fontWeight(.medium).foregroundColor(Theme.text)
                    Hint(text: L("label_pedalling"))
                }
            }
            .tint(Theme.accent)
        }
    }
}

private struct ResistanceCard: View {
    let state: MachineState
    let onSet: (Int) -> Void

    /// Level under the finger while dragging the bar; nil otherwise (then the target is shown).
    @State private var dragLevel: Int? = nil

    var body: some View {
        let minLevel = state.resistanceMin
        let maxLevel = max(state.resistanceMax, minLevel + 1)
        let target = state.targetResistance
        let shown = dragLevel ?? target
        DarkCard {
            HStack {
                Text(L("card_resistance")).font(.system(size: 16, weight: .semibold)).foregroundColor(Theme.text)
                Spacer()
                Text(L("workout_levels_total", maxLevel - minLevel + 1)).font(.system(size: 13)).foregroundColor(Theme.textSecondary)
            }
            HStack {
                stepButton("−", L("cd_resistance_down"), enabled: target > minLevel) { onSet(target - 1) }
                Text("\(shown)")
                    .font(.system(size: 76, weight: .bold))
                    .monospacedDigit()
                    .foregroundColor(Theme.text)
                    .lineLimit(1)
                    .frame(maxWidth: .infinity)
                    .accessibilityLabel(L("card_resistance"))
                    .accessibilityValue("\(shown)")
                stepButton("+", L("cd_resistance_up"), enabled: target < maxLevel) { onSet(target + 1) }
            }
            .padding(.vertical, 4)
            LevelBar(minLevel: minLevel, maxLevel: maxLevel, level: shown,
                     onPreview: { dragLevel = $0 },
                     onCommit: { level in
                         dragLevel = nil
                         if level != target { onSet(level) }
                     })
        }
        .onChange(of: target) { _ in dragLevel = nil }
    }

    private func stepButton(_ symbol: String, _ label: String, enabled: Bool, _ action: @escaping () -> Void) -> some View {
        Button(action: action) {
            Text(symbol)
                .font(.system(size: 36, weight: .medium))
                .foregroundColor(Theme.text)
                .frame(width: 72, height: 72)
                .background(Theme.control)
                .clipShape(RoundedRectangle(cornerRadius: Theme.buttonRadius, style: .continuous))
        }
        .buttonStyle(.plain)
        .disabled(!enabled)
        .opacity(enabled ? 1 : 0.35)
        .accessibilityLabel(label)
    }
}

/// One segment per level, filled up to the current level. Tap or drag along it to jump to a
/// level; the level is sent when the finger lifts.
private struct LevelBar: View {
    let minLevel: Int
    let maxLevel: Int
    let level: Int
    let onPreview: (Int) -> Void
    let onCommit: (Int) -> Void

    var body: some View {
        let count = maxLevel - minLevel + 1
        GeometryReader { geo in
            HStack(spacing: count <= 40 ? 3 : 0) {
                ForEach(minLevel...maxLevel, id: \.self) { i in
                    RoundedRectangle(cornerRadius: 3, style: .continuous)
                        .fill(i <= level ? Theme.accent : Theme.control)
                        .frame(height: 12)
                }
            }
            .frame(maxHeight: .infinity)
            .contentShape(Rectangle())
            .gesture(
                DragGesture(minimumDistance: 0)
                    .onChanged { onPreview(levelAt($0.location.x, geo.size.width, count)) }
                    .onEnded { onCommit(levelAt($0.location.x, geo.size.width, count)) }
            )
        }
        .frame(height: 32)
        .accessibilityHidden(true)
    }

    private func levelAt(_ x: CGFloat, _ width: CGFloat, _ count: Int) -> Int {
        let i = minLevel + Int(x / max(width, 1) * CGFloat(count))
        return min(max(i, minLevel), maxLevel)
    }
}

private struct ResistanceHints: View {
    let state: MachineState

    var body: some View {
        VStack(alignment: .leading, spacing: 6) {
            if !state.controlReady {
                Hint(text: L("hint_setting_up"), color: Theme.warning)
            }
            if state.protocolKind == .huanTong {
                Hint(text: L("hint_huantong"))
            }
            if state.protocolKind == .v1 && state.reportedResistance == nil {
                Hint(text: L("hint_v1"))
            }
        }
        .frame(maxWidth: .infinity, alignment: .leading)
    }
}

private struct WorkoutButtons: View {
    let stats: WorkoutStats
    let tracker: WorkoutTracker

    var body: some View {
        switch stats.status {
        case .idle, .finished:
            VStack(alignment: .leading, spacing: 8) {
                PrimaryButton(title: L("action_start")) { tracker.start() }
                Hint(text: L("hint_auto_start"))
            }
        case .running, .autoPaused, .paused:
            let paused = stats.status == .paused
            HStack(spacing: 12) {
                OutlineButton(title: L(paused ? "action_resume" : "action_pause")) {
                    if paused { tracker.resume() } else { tracker.pause() }
                }
                HoldToFinishButton { tracker.finish() }
            }
        }
    }
}

/// Filled button that fills up while held and finishes the workout after `holdToFinishSec`.
private struct HoldToFinishButton: View {
    let onFinish: () -> Void
    @State private var progress: CGFloat = 0

    var body: some View {
        let shape = RoundedRectangle(cornerRadius: Theme.buttonRadius, style: .continuous)
        ZStack(alignment: .leading) {
            Theme.accent
            GeometryReader { geo in
                Color.black.opacity(0.22).frame(width: geo.size.width * progress)
            }
            Text(L("workout_hold_to_finish"))
                .font(.system(size: 17, weight: .semibold))
                .foregroundColor(Theme.onAccent)
                .frame(maxWidth: .infinity)
        }
        .frame(maxWidth: .infinity, minHeight: 60, maxHeight: 60)
        .clipShape(shape)
        .contentShape(shape)
        .onLongPressGesture(minimumDuration: holdToFinishSec, maximumDistance: 40, perform: {
            UIImpactFeedbackGenerator(style: .medium).impactOccurred()
            onFinish()
        }, onPressingChanged: { pressing in
            if pressing {
                withAnimation(.linear(duration: holdToFinishSec)) { progress = 1 }
            } else {
                withAnimation(.easeOut(duration: 0.2)) { progress = 0 }
            }
        })
        .accessibilityElement(children: .ignore)
        .accessibilityLabel(L("workout_hold_to_finish"))
        .accessibilityAddTraits(.isButton)
        .accessibilityAction { onFinish() }
    }
}

/// Technical details moved off the workout page: protocol, model, firmware, range, feedback.
private struct DeviceDetails: View {
    let state: MachineState
    let stats: WorkoutStats
    let onClose: () -> Void

    var body: some View {
        NavigationView {
            ScrollView {
                VStack(alignment: .leading, spacing: 10) {
                    ForEach(Array(lines.enumerated()), id: \.offset) { _, line in
                        Text(line)
                            .font(.system(size: 15))
                            .foregroundColor(Theme.textSecondary)
                            .frame(maxWidth: .infinity, alignment: .leading)
                            .fixedSize(horizontal: false, vertical: true)
                    }
                }
                .padding(20)
            }
            .background(Theme.background.ignoresSafeArea())
            .navigationTitle(L("workout_device_details"))
            .navigationBarTitleDisplayMode(.inline)
            .toolbar {
                ToolbarItem(placement: .confirmationAction) {
                    Button(L("action_close"), action: onClose).foregroundColor(Theme.accent)
                }
            }
        }
        .preferredColorScheme(.dark)
    }

    private var lines: [String] {
        var out: [String] = []
        if let name = state.deviceName { out.append(L("label_device", name, state.deviceAddress ?? "")) }
        out.append(L(state.phase.labelKey))
        if let kind = state.protocolKind { out.append(L("label_protocol", L(kind.labelKey))) }
        if let desc = state.machineDescription { out.append(L("label_machine", desc.resolve())) }
        var extra: [String] = []
        if let model = state.modelNumber { extra.append(L("label_model", model)) }
        if let fw = state.firmware { extra.append(L("label_firmware", fw)) }
        if let battery = state.battery, battery > 0 { extra.append(L("label_battery", battery)) }
        if !extra.isEmpty { out.append(extra.joined(separator: " · ")) }
        if state.resistanceControllable {
            let range = L("label_range", state.resistanceMin, state.resistanceMax, L(state.resistanceRangeSource))
            if let mode = state.resistanceMode {
                out.append(L("label_range_mode", range, L(ResistanceTables.modeText(mode))))
            } else {
                out.append(range)
            }
            out.append(L("label_machine_feedback", state.reportedResistance.map { String($0) } ?? "—"))
        } else if state.readOnly {
            out.append(L("workout_read_only_title"))
        }
        if let run = state.machineRunState { out.append(L("label_machine_state", L(run))) }
        out.append(L("label_sources", L(stats.distanceSource.labelKey), L(stats.calorieSource.labelKey)))
        return out
    }
}
