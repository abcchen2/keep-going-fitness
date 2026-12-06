import SwiftUI
import UIKit

/// Home tab, redesigned 2026-11-23 from the owner's mockups. Three states:
/// scanning for a machine, connected, and nothing found. The layout follows the
/// mockups; the colours follow the owner's mockups (deep navy + yellow). The
/// 1-2-3 checklist only appears in the nothing-found state, kept compact so
/// the rescan buttons stay on screen without scrolling.
/// Port of ui/HomeTab.kt.
struct HomeScreen: View {
    @EnvironmentObject private var controller: EllipticalController
    @EnvironmentObject private var workout: WorkoutTracker
    @State private var pickDemo = false

    /// Scan once when the tab first appears in this session.
    let autoScan: Bool
    let onAutoScanDone: () -> Void
    let onQuickStart: (Int) -> Void
    let onStartWorkout: () -> Void
    let onShowToast: (String) -> Void

    @State private var showHelp = false
    @State private var showCustomTarget = false

    var body: some View {
        let state = controller.state
        let connected = state.phase == .ready || state.phase == .reconnecting
        let scanning = state.phase == .scanning || state.phase == .connecting || state.phase == .settingUp
        let searched = !autoScan
        let likely = controller.devices.filter { controller.likelyMachine($0) }
        let others = controller.devices.filter { !controller.likelyMachine($0) }
        let notFound = !connected && !scanning && searched && likely.isEmpty
        let sessionActive = workout.stats.status == .running || workout.stats.status == .paused
            || workout.stats.status == .autoPaused

        ScrollView {
            VStack(alignment: .leading, spacing: 14) {
                HomeHeader(connected: connected, onHelp: { showHelp = true })
                if let issue = controller.bluetoothIssue {
                    VStack(alignment: .leading, spacing: 8) {
                        Hint(text: L(issue), color: Theme.error)
                        Button(L("ios_open_settings")) {
                            if let url = URL(string: UIApplication.openSettingsURLString) {
                                UIApplication.shared.open(url)
                            }
                        }
                        .foregroundColor(Theme.accent)
                    }
                }
                if connected {
                    ConnectedDeviceCard(state: state, onDisconnect: { controller.disconnect() })
                    StartCard(onStart: onStartWorkout)
                    Text(L("home_quick"))
                        .font(.system(size: 18, weight: .bold))
                        .foregroundColor(Theme.text)
                    QuickStartGrid(onQuickStart: onQuickStart, onCustom: { showCustomTarget = true })
                    WeekCard(history: workout.history, sessionActive: sessionActive)
                } else {
                    RadarView(scanning: scanning, found: !notFound, size: notFound ? 180 : 280)
                        .frame(maxWidth: .infinity)
                    VStack(spacing: 8) {
                        Text(titleText(notFound: notFound, phase: state.phase))
                            .font(.system(size: 26, weight: .bold))
                            .foregroundColor(Theme.text)
                            .multilineTextAlignment(.center)
                        let sub = subtitleText(notFound: notFound, phase: state.phase, deviceName: state.deviceName)
                        if !sub.isEmpty {
                            Text(sub)
                                .font(.system(size: 15))
                                .foregroundColor(Theme.textSecondary)
                                .multilineTextAlignment(.center)
                        }
                    }
                    .frame(maxWidth: .infinity)
                    if notFound {
                        NotFoundChecklist()
                        Button(action: { controller.startScan() }) {
                            HStack(spacing: 8) {
                                Image(systemName: "arrow.clockwise").font(.system(size: 18, weight: .semibold))
                                Text(L("home_rescan")).font(.system(size: 18, weight: .bold))
                            }
                            .foregroundColor(Theme.onAccent)
                            .frame(maxWidth: .infinity, minHeight: 52)
                            .background(Theme.accent)
                            .clipShape(RoundedRectangle(cornerRadius: 28, style: .continuous))
                        }
                        .buttonStyle(.plain)
                        Button(action: { pickDemo = true }) {
                            Text(L("home_try_demo"))
                                .font(.system(size: 17))
                                .foregroundColor(Theme.text)
                                .frame(maxWidth: .infinity, minHeight: 52)
                                .overlay(
                                    RoundedRectangle(cornerRadius: 28, style: .continuous)
                                        .stroke(Color.white.opacity(0.6), lineWidth: 1)
                                )
                                .contentShape(RoundedRectangle(cornerRadius: 28, style: .continuous))
                        }
                        .buttonStyle(.plain)
                    } else {
                        if state.phase == .scanning {
                            TipPill()
                                .frame(maxWidth: .infinity)
                        }
                        if !controller.devices.isEmpty {
                            HStack {
                                Text(L("home_nearby"))
                                    .font(.system(size: 18, weight: .bold))
                                    .foregroundColor(Theme.text)
                                Spacer()
                                if state.phase == .scanning {
                                    Button(L("action_stop_scan")) { controller.stopScan() }
                                        .foregroundColor(Theme.accent)
                                        .font(.system(size: 15))
                                } else if state.phase == .connecting || state.phase == .settingUp {
                                    Button(L("action_cancel")) { controller.disconnect() }
                                        .foregroundColor(Theme.accent)
                                        .font(.system(size: 15))
                                }
                            }
                            if let first = likely.first {
                                RecommendedDeviceCard(device: first) {
                                    controller.connect(address: first.address, name: first.name)
                                }
                            }
                            if !others.isEmpty {
                                OtherDevices(devices: others) { d in
                                    controller.connect(address: d.address, name: d.name)
                                }
                            }
                        } else if !scanning && !searched {
                            Button(action: { controller.startScan() }) {
                                Text(L("home_start_scan"))
                                    .font(.system(size: 18, weight: .bold))
                                    .foregroundColor(Theme.onAccent)
                                    .frame(maxWidth: .infinity, minHeight: 56)
                                    .background(Theme.accent)
                                    .clipShape(RoundedRectangle(cornerRadius: 28, style: .continuous))
                            }
                            .buttonStyle(.plain)
                        }
                        DemoHintCard(onDemo: { pickDemo = true })
                    }
                }
            }
            .padding(.horizontal, 16)
            .padding(.vertical, 16)
        }
        .background(Theme.background.ignoresSafeArea())
        .onAppear {
            // Scan once when the tab first appears in this session, so the radar screen
            // is what the user sees on opening the app.
            if autoScan {
                controller.startScan()
                onAutoScanDone()
            }
        }
        .alert(L("home_help_title"), isPresented: $showHelp) {
            Button(L("home_got_it")) {}
        } message: {
            // Short tips only — the numbered 1-2-3 checklist lives on the
            // nothing-found screen, not here.
            Text([L("home_searching_sub"), L("home_close_official"), L("home_demo_hint")].joined(separator: "\n\n"))
        }
        // Demo mode for each family; the elliptical comes first (spec multi-machine, req 7.1).
        .confirmationDialog(L("home_demo_title"), isPresented: $pickDemo, titleVisibility: .visible) {
            ForEach([MachineFamily.elliptical, .bike, .rower, .treadmill], id: \.self) { family in
                Button(L(family.labelKey)) { controller.startDemo(family) }
            }
            Button(L("action_close"), role: .cancel) {}
        }
        .confirmationDialog(L("target_title"), isPresented: $showCustomTarget, titleVisibility: .visible) {
            ForEach([0, 15, 30, 45, 60], id: \.self) { minutes in
                Button(minutes == 0 ? L("target_none") : L("target_minutes", minutes)) {
                    onQuickStart(minutes)
                }
            }
            Button(L("action_cancel"), role: .cancel) {}
        }
    }

    private func titleText(notFound: Bool, phase: ConnectionPhase) -> String {
        if notFound { return L("home_not_found_title") }
        if phase == .connecting || phase == .settingUp { return L("home_connecting") }
        return L("home_searching_title")
    }

    private func subtitleText(notFound: Bool, phase: ConnectionPhase, deviceName: String?) -> String {
        if notFound { return L("home_not_found_sub") }
        if phase == .connecting || phase == .settingUp { return deviceName ?? "" }
        return L("home_searching_sub")
    }
}

private struct HomeHeader: View {
    let connected: Bool
    let onHelp: () -> Void

    var body: some View {
        HStack(alignment: .center) {
            if connected {
                VStack(alignment: .leading, spacing: 2) {
                    Text(greetingText())
                        .font(.system(size: 15))
                        .foregroundColor(Theme.textSecondary)
                    Text(L("home_headline"))
                        .font(.system(size: 28, weight: .bold))
                        .foregroundColor(Theme.text)
                }
            } else {
                ZStack {
                    RoundedRectangle(cornerRadius: 16, style: .continuous)
                        .fill(Theme.accent)
                        .frame(width: 52, height: 52)
                    Image(systemName: "bolt.fill")
                        .font(.system(size: 28, weight: .semibold))
                        .foregroundColor(Theme.onAccent)
                }
                Text(L("app_name"))
                    .font(.system(size: 24, weight: .bold))
                    .foregroundColor(Theme.text)
            }
            Spacer(minLength: 12)
            Button(action: onHelp) {
                Image(systemName: "questionmark")
                    .font(.system(size: 20, weight: .semibold))
                    .foregroundColor(Theme.text)
                    .frame(width: 44, height: 44)
                    .overlay(Circle().stroke(Color.white.opacity(0.4), lineWidth: 1))
                    .contentShape(Circle())
            }
            .buttonStyle(.plain)
        }
    }

    /// Time-of-day greeting, matching the mockup's "下午好".
    private func greetingText() -> String {
        let hour = Calendar.current.component(.hour, from: Date())
        switch hour {
        case 5...11: return L("home_greeting_morning")
        case 12...17: return L("home_greeting_afternoon")
        default: return L("home_greeting_evening")
        }
    }
}

/// Radar: concentric rings, an orbiting dot and a pulsing outer ring while scanning.
private struct RadarView: View {
    let scanning: Bool
    let found: Bool
    let size: CGFloat

    var body: some View {
        TimelineView(.animation) { timeline in
            let t = timeline.date.timeIntervalSinceReferenceDate
            let angle = (t / 2.8).truncatingRemainder(dividingBy: 1) * 2 * .pi
            let pulse = 0.5 + 0.5 * sin(t * 2 * .pi / 2.8)
            Canvas { context, sz in
                let cx = sz.width / 2
                let cy = sz.height / 2
                let rOuter = min(sz.width, sz.height) * 0.48
                let rMid = min(sz.width, sz.height) * 0.35
                let rInner = min(sz.width, sz.height) * 0.23
                let ring: Color = found ? Theme.accent : .white
                func circle(_ r: CGFloat, alpha: CGFloat, width: CGFloat) {
                    let rect = CGRect(x: cx - r, y: cy - r, width: r * 2, height: r * 2)
                    context.stroke(Path(ellipseIn: rect), with: .color(ring.opacity(alpha)), lineWidth: width)
                }
                circle(rOuter, alpha: scanning ? 0.12 + 0.30 * pulse : 0.12, width: 1.5)
                circle(rMid, alpha: 0.14, width: 1)
                circle(rInner, alpha: 0.10, width: 1)
                if scanning {
                    let dot = CGPoint(x: cx + rOuter * cos(angle), y: cy + rOuter * sin(angle))
                    context.fill(Path(ellipseIn: CGRect(x: dot.x - 5, y: dot.y - 5, width: 10, height: 10)),
                                 with: .color(Theme.accent))
                    let dot2 = CGPoint(x: cx + rMid * cos(angle + 2.4), y: cy + rMid * sin(angle + 2.4))
                    context.fill(Path(ellipseIn: CGRect(x: dot2.x - 3, y: dot2.y - 3, width: 6, height: 6)),
                                 with: .color(Color.white.opacity(0.35)))
                }
            }
            .frame(width: size, height: size)
            .overlay {
                ZStack {
                    Circle()
                        .fill(found ? Theme.accent : Theme.control)
                        .frame(width: 96, height: 96)
                    BluetoothGlyph()
                        .stroke(found ? Theme.onAccent : Theme.textSecondary,
                                style: StrokeStyle(lineWidth: 4.5, lineCap: .round, lineJoin: .round))
                        .frame(width: 44, height: 44)
                }
            }
        }
        .frame(width: size, height: size)
    }
}

private struct TipPill: View {
    var body: some View {
        HStack(spacing: 8) {
            Image(systemName: "info.circle")
                .font(.system(size: 18))
                .foregroundColor(Theme.accent)
            Text(L("home_close_official"))
                .font(.system(size: 14))
                .foregroundColor(Theme.text)
        }
        .padding(.horizontal, 16)
        .padding(.vertical, 10)
        .background(Theme.card)
        .clipShape(Capsule())
    }
}

private func signalLabelKey(_ rssi: Int) -> String {
    if rssi >= -60 { return "home_signal_strong" }
    if rssi >= -75 { return "home_signal_medium" }
    return "home_signal_weak"
}

private struct SignalBars: View {
    let rssi: Int

    var body: some View {
        let active = rssi >= -60 ? 4 : rssi >= -75 ? 3 : 2
        let heights: [CGFloat] = [6, 10, 14, 18]
        HStack(alignment: .bottom, spacing: 2) {
            ForEach(0..<4, id: \.self) { i in
                RoundedRectangle(cornerRadius: 2, style: .continuous)
                    .fill(i < active ? Theme.accent : Color.white.opacity(0.2))
                    .frame(width: 4, height: heights[i])
            }
        }
    }
}

private struct RecommendedDeviceCard: View {
    let device: FoundDevice
    let onConnect: () -> Void

    var body: some View {
        HStack(spacing: 12) {
            ZStack {
                RoundedRectangle(cornerRadius: 14, style: .continuous)
                    .fill(Theme.control)
                    .frame(width: 56, height: 56)
                Image(systemName: "bolt.fill")
                    .font(.system(size: 28))
                    .foregroundColor(Theme.accent)
            }
            VStack(alignment: .leading, spacing: 4) {
                HStack(spacing: 8) {
                    Text(L("home_machine"))
                        .font(.system(size: 18, weight: .bold))
                        .foregroundColor(Theme.text)
                    Text(L("home_recommended"))
                        .font(.system(size: 11, weight: .bold))
                        .foregroundColor(Theme.onAccent)
                        .padding(.horizontal, 6)
                        .padding(.vertical, 2)
                        .background(Theme.accent)
                        .clipShape(RoundedRectangle(cornerRadius: 6, style: .continuous))
                }
                HStack(spacing: 6) {
                    SignalBars(rssi: device.rssi)
                    Text(L(signalLabelKey(device.rssi)) + " · " + (device.name ?? device.address))
                        .font(.system(size: 14))
                        .foregroundColor(Theme.textSecondary)
                        .lineLimit(1)
                        .truncationMode(.middle)
                }
            }
            .frame(maxWidth: .infinity, alignment: .leading)
            Button(action: onConnect) {
                Text(L("home_connect"))
                    .font(.system(size: 16, weight: .bold))
                    .foregroundColor(Theme.onAccent)
                    .padding(.horizontal, 20)
                    .padding(.vertical, 10)
                    .background(Theme.accent)
                    .clipShape(Capsule())
            }
            .buttonStyle(.plain)
        }
        .padding(16)
        .frame(maxWidth: .infinity)
        .background(Theme.card)
        .overlay(
            RoundedRectangle(cornerRadius: 20, style: .continuous)
                .stroke(Theme.accent, lineWidth: 1.5)
        )
        .clipShape(RoundedRectangle(cornerRadius: 20, style: .continuous))
    }
}

private struct OtherDevices: View {
    let devices: [FoundDevice]
    let onConnect: (FoundDevice) -> Void

    @State private var expanded = false

    var body: some View {
        VStack(spacing: 0) {
            Button(action: { expanded.toggle() }) {
                HStack {
                    Text(L("home_other_devices", devices.count))
                        .font(.system(size: 16))
                        .foregroundColor(Theme.text)
                    Spacer()
                    Image(systemName: expanded ? "chevron.up" : "chevron.down")
                        .font(.system(size: 15, weight: .semibold))
                        .foregroundColor(Theme.textSecondary)
                }
                .padding(.horizontal, 16)
                .padding(.vertical, 12)
                .contentShape(Rectangle())
            }
            .buttonStyle(.plain)
            if expanded {
                ForEach(Array(devices.enumerated()), id: \.offset) { i, d in
                    if i > 0 {
                        Divider().background(Color.white.opacity(0.08)).padding(.horizontal, 16)
                    }
                    Button(action: { onConnect(d) }) {
                        HStack {
                            VStack(alignment: .leading, spacing: 2) {
                                Text(d.name ?? L("label_no_name"))
                                    .font(.system(size: 16))
                                    .foregroundColor(Theme.text)
                                Text(d.address)
                                    .font(.system(size: 13))
                                    .foregroundColor(Theme.textSecondary)
                            }
                            Spacer()
                            Text("\(d.rssi) dBm")
                                .font(.system(size: 13))
                                .foregroundColor(Theme.textSecondary)
                        }
                        .padding(.horizontal, 16)
                        .padding(.vertical, 12)
                        .contentShape(Rectangle())
                    }
                    .buttonStyle(.plain)
                }
            }
        }
        .frame(maxWidth: .infinity)
        .background(Theme.card)
        .clipShape(RoundedRectangle(cornerRadius: 16, style: .continuous))
    }
}

private struct DemoHintCard: View {
    let onDemo: () -> Void

    var body: some View {
        HStack {
            VStack(alignment: .leading, spacing: 2) {
                Text(L("home_no_machine_q"))
                    .font(.system(size: 17, weight: .bold))
                    .foregroundColor(Theme.text)
                Text(L("home_demo_hint"))
                    .font(.system(size: 14))
                    .foregroundColor(Theme.textSecondary)
            }
            Spacer()
            Button(action: onDemo) {
                Text(L("home_demo"))
                    .font(.system(size: 15))
                    .foregroundColor(Theme.text)
                    .padding(.horizontal, 16)
                    .padding(.vertical, 8)
                    .overlay(
                        RoundedRectangle(cornerRadius: 24, style: .continuous)
                            .stroke(Color.white.opacity(0.6), lineWidth: 1)
                    )
                    .contentShape(RoundedRectangle(cornerRadius: 24, style: .continuous))
            }
            .buttonStyle(.plain)
        }
        .padding(16)
        .frame(maxWidth: .infinity)
        .overlay(
            RoundedRectangle(cornerRadius: 16, style: .continuous)
                .stroke(Color.white.opacity(0.4), style: StrokeStyle(lineWidth: 1, dash: [8, 6]))
        )
    }
}

/// Nothing-found checklist, shown only in the nothing-found state. Kept
/// deliberately compact (no card, small numbers, tight rows) so the rescan
/// and demo buttons below stay on screen without scrolling.
private struct NotFoundChecklist: View {
    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            ForEach([
                ("1", "home_step_power", "home_step_power_sub"),
                ("2", "home_step_close", "home_step_close_sub"),
                ("3", "home_step_near", "home_step_near_sub"),
            ], id: \.0) { num, title, sub in
                HStack(spacing: 12) {
                    ZStack {
                        Circle().fill(Theme.control).frame(width: 28, height: 28)
                        Text(num)
                            .font(.system(size: 15, weight: .bold))
                            .foregroundColor(Theme.accent)
                    }
                    VStack(alignment: .leading, spacing: 1) {
                        Text(L(title))
                            .font(.system(size: 15, weight: .bold))
                            .foregroundColor(Theme.text)
                        Text(L(sub))
                            .font(.system(size: 13))
                            .foregroundColor(Theme.textSecondary)
                    }
                }
            }
        }
        .frame(maxWidth: .infinity, alignment: .leading)
    }
}

private struct ConnectedDeviceCard: View {
    let state: MachineState
    let onDisconnect: () -> Void

    var body: some View {
        HStack(spacing: 12) {
            ZStack {
                RoundedRectangle(cornerRadius: 14, style: .continuous)
                    .fill(Theme.green.opacity(0.18))
                    .frame(width: 56, height: 56)
                BluetoothGlyph()
                    .stroke(Theme.green, style: StrokeStyle(lineWidth: 4, lineCap: .round, lineJoin: .round))
                    .frame(width: 28, height: 28)
            }
            VStack(alignment: .leading, spacing: 2) {
                Text(state.deviceName ?? L("home_machine"))
                    .font(.system(size: 18, weight: .bold))
                    .foregroundColor(Theme.text)
                HStack(spacing: 6) {
                    let ok = state.phase == .ready
                    Circle()
                        .fill(ok ? Theme.green : Theme.accent)
                        .frame(width: 8, height: 8)
                    Text(L(ok ? "home_connected" : "home_reconnecting"))
                        .font(.system(size: 14))
                        .foregroundColor(ok ? Theme.green : Theme.accent)
                }
            }
            .frame(maxWidth: .infinity, alignment: .leading)
            Button(L("action_disconnect"), action: onDisconnect)
                .font(.system(size: 15))
                .foregroundColor(Theme.textSecondary)
        }
        .padding(16)
        .frame(maxWidth: .infinity)
        .background(Theme.card)
        .clipShape(RoundedRectangle(cornerRadius: 20, style: .continuous))
    }
}

private struct StartCard: View {
    let onStart: () -> Void

    var body: some View {
        VStack(alignment: .leading, spacing: 4) {
            Text(L("sport_free_ride"))
                .font(.system(size: 15))
                .foregroundColor(Theme.onAccent.opacity(0.7))
            Text(L("home_ready_title"))
                .font(.system(size: 30, weight: .bold))
                .foregroundColor(Theme.onAccent)
            Text(L("home_ready_sub"))
                .font(.system(size: 15))
                .foregroundColor(Theme.onAccent.opacity(0.7))
            Button(action: onStart) {
                HStack(spacing: 8) {
                    Image(systemName: "play.fill").font(.system(size: 18))
                    Text(L("home_start")).font(.system(size: 18, weight: .bold))
                }
                .foregroundColor(Theme.accent)
                .frame(maxWidth: .infinity, minHeight: 56)
                .background(Theme.onAccent)
                .clipShape(RoundedRectangle(cornerRadius: 28, style: .continuous))
            }
            .buttonStyle(.plain)
            .padding(.top, 16)
        }
        .padding(20)
        .frame(maxWidth: .infinity, alignment: .leading)
        .background(Theme.accent)
        .clipShape(RoundedRectangle(cornerRadius: 24, style: .continuous))
    }
}

private struct QuickStartGrid: View {
    let onQuickStart: (Int) -> Void
    let onCustom: () -> Void

    var body: some View {
        VStack(spacing: 12) {
            HStack(spacing: 12) {
                QuickCard(minutes: 10, nameKey: "home_warmup", bars: [0.4, 0.6, 0.5, 0.7, 0.6]) {
                    onQuickStart(10)
                }
                QuickCard(minutes: 30, nameKey: "home_fatburn", bars: [0.7, 0.9, 0.8, 1.0, 0.85]) {
                    onQuickStart(30)
                }
            }
            HStack(spacing: 12) {
                QuickCard(minutes: 20, nameKey: "home_interval", bars: [0.9, 0.4, 0.8, 0.35, 0.9]) {
                    onQuickStart(20)
                }
                Button(action: onCustom) {
                    VStack(alignment: .leading, spacing: 0) {
                        Text(L("home_arrange"))
                            .font(.system(size: 14))
                            .foregroundColor(Theme.textSecondary)
                        Spacer()
                        HStack {
                            Text(L("home_custom"))
                                .font(.system(size: 20, weight: .bold))
                                .foregroundColor(Theme.text)
                            Spacer()
                            Image(systemName: "plus")
                                .font(.system(size: 16, weight: .semibold))
                                .foregroundColor(Theme.textSecondary)
                        }
                    }
                    .padding(14)
                    .frame(maxWidth: .infinity, minHeight: 96, alignment: .leading)
                    .overlay(
                        RoundedRectangle(cornerRadius: 16, style: .continuous)
                            .stroke(Color.white.opacity(0.4), style: StrokeStyle(lineWidth: 1, dash: [8, 6]))
                    )
                    .contentShape(RoundedRectangle(cornerRadius: 16, style: .continuous))
                }
                .buttonStyle(.plain)
            }
        }
    }
}

private struct QuickCard: View {
    let minutes: Int
    let nameKey: String
    let bars: [CGFloat]
    let onClick: () -> Void

    var body: some View {
        Button(action: onClick) {
            VStack(alignment: .leading, spacing: 0) {
                Text(L("target_minutes", minutes))
                    .font(.system(size: 14))
                    .foregroundColor(Theme.textSecondary)
                Spacer()
                HStack(alignment: .bottom) {
                    Text(L(nameKey))
                        .font(.system(size: 20, weight: .bold))
                        .foregroundColor(Theme.text)
                    Spacer()
                    MiniBars(heights: bars)
                }
            }
            .padding(14)
            .frame(maxWidth: .infinity, minHeight: 96, alignment: .leading)
            .background(Theme.card)
            .clipShape(RoundedRectangle(cornerRadius: 16, style: .continuous))
        }
        .buttonStyle(.plain)
    }
}

private struct MiniBars: View {
    let heights: [CGFloat]

    var body: some View {
        HStack(alignment: .bottom, spacing: 3) {
            ForEach(Array(heights.enumerated()), id: \.offset) { _, f in
                RoundedRectangle(cornerRadius: 2, style: .continuous)
                    .fill(Theme.accent)
                    .frame(width: 5, height: 6 + f * 12)
            }
        }
    }
}

private struct WeekCard: View {
    let history: [WorkoutRecord]
    let sessionActive: Bool

    var body: some View {
        let days = weekDays()
        let today = Calendar.current.component(.weekday, from: Date())
        let order: [(Int, String)] = [
            (2, "home_wd_mon"), (3, "home_wd_tue"), (4, "home_wd_wed"), (5, "home_wd_thu"),
            (6, "home_wd_fri"), (7, "home_wd_sat"), (1, "home_wd_sun"),
        ]
        VStack(alignment: .leading, spacing: 12) {
            HStack {
                Text(L("home_week"))
                    .font(.system(size: 17, weight: .bold))
                    .foregroundColor(Theme.text)
                Spacer()
                Text(L("home_days", days.count))
                    .font(.system(size: 14))
                    .foregroundColor(Theme.textSecondary)
            }
            HStack {
                ForEach(order, id: \.0) { day, labelKey in
                    VStack(spacing: 8) {
                        Text(L(labelKey))
                            .font(.system(size: 13))
                            .foregroundColor(Theme.textSecondary)
                        let trained = days.contains(day)
                        Circle()
                            .fill(trained ? Theme.accent : Theme.control)
                            .frame(width: 34, height: 34)
                            .overlay {
                                if !trained && day == today {
                                    Circle().stroke(Theme.accent, lineWidth: 2)
                                }
                            }
                    }
                    .frame(maxWidth: .infinity)
                }
            }
        }
        .padding(16)
        .frame(maxWidth: .infinity, alignment: .leading)
        .background(Theme.card)
        .clipShape(RoundedRectangle(cornerRadius: 20, style: .continuous))
    }

    /// Monday-start week: distinct days with a workout, plus today while a session is active.
    private func weekDays() -> Set<Int> {
        var cal = Calendar(identifier: .gregorian)
        cal.firstWeekday = 2
        let now = Date()
        let startOfWeek = cal.date(from: cal.dateComponents([.yearForWeekOfYear, .weekOfYear], from: now)) ?? now
        let startMs = Int64(startOfWeek.timeIntervalSince1970 * 1000)
        var days = Set<Int>()
        for r in history where r.startedAt >= startMs {
            days.insert(cal.component(.weekday, from: Date(timeIntervalSince1970: Double(r.startedAt) / 1000)))
        }
        if sessionActive { days.insert(cal.component(.weekday, from: now)) }
        return days
    }
}
