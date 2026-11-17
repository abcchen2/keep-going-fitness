import SwiftUI
import UIKit

/// Home page while not connected (port of ui/HomeScreen.kt): one big Bluetooth button (connect
/// the last device, or scan), scan for other devices, demo link, and two setup tips at the bottom.
struct HomeScreen: View {
    @EnvironmentObject private var controller: EllipticalController
    @EnvironmentObject private var workout: WorkoutTracker
    @State private var pickDemo = false

    var body: some View {
        let state = controller.state
        let scanning = state.phase == .scanning
        let last = controller.lastDeviceLabel
        let status = workout.stats.status
        GeometryReader { geo in
            ScrollView {
                VStack(alignment: .leading, spacing: 0) {
                    HomeHeader(phase: state.phase)
                    if let err = state.lastError {
                        Hint(text: L(err), color: Theme.error).padding(.top, 8)
                    }
                    if status == .running || status == .paused || status == .autoPaused {
                        UnfinishedWorkout(stats: workout.stats) { workout.finish() }
                            .padding(.top, 16)
                    }
                    ConnectHero(scanning: scanning, lastName: last) {
                        if scanning {
                            controller.stopScan()
                        } else if last != nil {
                            controller.connectLast()
                        } else {
                            controller.startScan()
                        }
                    }
                    .padding(.top, 40)
                    if !scanning && last != nil {
                        OutlineButton(title: L("home_scan_other"), height: 56) { controller.startScan() }
                            .padding(.top, 28)
                    }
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
                        .padding(.top, 16)
                    }
                    if !controller.devices.isEmpty {
                        VStack(spacing: 8) {
                            ForEach(controller.devices) { d in
                                DeviceRow(device: d, highlight: controller.likelyMachine(d)) {
                                    controller.connect(address: d.address, name: d.name)
                                }
                            }
                        }
                        .padding(.top, 12)
                    }
                    Button { pickDemo = true } label: {
                        Text(L("home_demo_link"))
                            .font(.system(size: 15))
                            .foregroundColor(Theme.accent)
                            .frame(minHeight: 48)
                    }
                    .frame(maxWidth: .infinity)
                    .padding(.top, 8)
                    // Demo mode for each family; the elliptical comes first, as before (req 7.1).
                    .confirmationDialog(L("home_demo_title"), isPresented: $pickDemo, titleVisibility: .visible) {
                        ForEach([MachineFamily.elliptical, .bike, .rower, .treadmill], id: \.self) { family in
                            Button(L(family.labelKey)) { controller.startDemo(family) }
                        }
                        Button(L("action_close"), role: .cancel) {}
                    }
                    Spacer(minLength: 24)
                    Tips()
                }
                .padding(.horizontal, 20)
                .padding(.vertical, 16)
                .frame(maxWidth: .infinity, minHeight: geo.size.height, alignment: .topLeading)
            }
        }
        .background(Theme.background.ignoresSafeArea())
    }
}

private struct HomeHeader: View {
    let phase: ConnectionPhase

    var body: some View {
        VStack(alignment: .leading, spacing: 4) {
            HStack(alignment: .top) {
                // Two lines allowed: the English name does not fit next to the status chip.
                Text(L("app_name"))
                    .font(.system(size: 28, weight: .bold))
                    .foregroundColor(Theme.text)
                    .lineLimit(2)
                    .fixedSize(horizontal: false, vertical: true)
                Spacer(minLength: 8)
                HStack(spacing: 6) {
                    PhaseDot(phase: phase, size: 8)
                    Text(L(phase.labelKey)).font(.system(size: 13)).foregroundColor(Theme.textSecondary)
                }
                .padding(.horizontal, 12)
                .padding(.vertical, 6)
                .background(Theme.card)
                .clipShape(Capsule())
            }
            Text(L("app_subtitle")).font(.system(size: 14)).foregroundColor(Theme.textSecondary)
        }
    }
}

private struct ConnectHero: View {
    let scanning: Bool
    let lastName: String?
    let action: () -> Void

    @State private var pulse = false

    var body: some View {
        let title = scanning ? L("home_scanning") : (lastName != nil ? L("home_connect_last") : L("action_scan"))
        VStack(spacing: 0) {
            Button(action: action) {
                ZStack {
                    Circle().fill(Theme.accent.opacity(0.12)).frame(width: 176, height: 176)
                    Circle().fill(Theme.accent).frame(width: 132, height: 132)
                    BluetoothGlyph()
                        .stroke(Theme.onAccent, style: StrokeStyle(lineWidth: 4.5, lineCap: .round, lineJoin: .round))
                        .frame(width: 56, height: 56)
                }
                .scaleEffect(scanning && pulse ? 1.12 : 1)
            }
            .buttonStyle(.plain)
            .accessibilityLabel(title)
            .onAppear { startPulse() }
            .onChange(of: scanning) { _ in startPulse() }
            Text(title)
                .font(.system(size: 18, weight: .semibold))
                .foregroundColor(Theme.text)
                .multilineTextAlignment(.center)
                .padding(.top, 20)
                .accessibilityHidden(true)
            if !scanning, let lastName {
                Text(lastName)
                    .font(.system(size: 14))
                    .monospacedDigit()
                    .foregroundColor(Theme.textSecondary)
                    .lineLimit(1)
                    .truncationMode(.middle)
                    .padding(.top, 4)
            }
        }
        .frame(maxWidth: .infinity)
    }

    private func startPulse() {
        if scanning {
            withAnimation(.linear(duration: 0.9).repeatForever(autoreverses: true)) { pulse = true }
        } else {
            withAnimation(.default) { pulse = false }
        }
    }
}

/// A workout that was interrupted by a disconnect: reconnecting resumes it, or finish it here.
private struct UnfinishedWorkout: View {
    let stats: WorkoutStats
    let onFinish: () -> Void

    var body: some View {
        DarkCard(padding: 16) {
            HStack {
                VStack(alignment: .leading, spacing: 2) {
                    Hint(text: L("home_unfinished", L(stats.status.labelKey)))
                    Text(Format.duration(stats.activeSec))
                        .font(.system(size: 28, weight: .semibold))
                        .monospacedDigit()
                        .foregroundColor(Theme.text)
                }
                Spacer()
                OutlineButton(title: L("action_finish"), height: 48, action: onFinish)
                    .frame(width: 110)
            }
        }
    }
}

struct DeviceRow: View {
    let device: FoundDevice
    let highlight: Bool
    let onTap: () -> Void

    var body: some View {
        Button(action: onTap) {
            HStack {
                VStack(alignment: .leading, spacing: 2) {
                    Text(device.name ?? L("label_no_name")).fontWeight(.medium).foregroundColor(Theme.text)
                    Text(subtitle).font(.caption).foregroundColor(Theme.textSecondary).lineLimit(1).truncationMode(.middle)
                }
                Spacer()
                Text("\(device.rssi) dBm").font(.caption).monospacedDigit().foregroundColor(Theme.textSecondary)
            }
            .padding(.horizontal, 16)
            .padding(.vertical, 10)
            .frame(maxWidth: .infinity, minHeight: 56, alignment: .leading)
            .background(Theme.card)
            .overlay(
                RoundedRectangle(cornerRadius: 16, style: .continuous)
                    .stroke(highlight ? Theme.accent : Color.clear, lineWidth: 1)
            )
            .clipShape(RoundedRectangle(cornerRadius: 16, style: .continuous))
        }
        .buttonStyle(.plain)
    }

    private var subtitle: String {
        if device.serviceHints.isEmpty { return device.address }
        return device.address + "  " + L("label_services", device.serviceHints.joined(separator: ","))
    }
}

private struct Tips: View {
    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            ForEach(Array(["home_tip_wake", "home_tip_official"].enumerated()), id: \.offset) { i, key in
                HStack(alignment: .top, spacing: 10) {
                    Text("\(i + 1)")
                        .font(.system(size: 12, weight: .semibold))
                        .foregroundColor(Theme.textSecondary)
                        .frame(width: 22, height: 22)
                        .background(Theme.control)
                        .clipShape(Circle())
                    Hint(text: L(key)).padding(.top, 2)
                }
            }
        }
    }
}
