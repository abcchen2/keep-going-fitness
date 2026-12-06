import SwiftUI

/// Sport tab: Bluetooth and settings shortcuts, weight rows, the big 自由踏
/// banner, and the demo-mode switch. Only local features are shown — nothing
/// here needs a vendor's servers.
/// Port of ui/SportTab.kt.
struct SportTab: View {
    @EnvironmentObject private var controller: EllipticalController

    let state: MachineState
    let todayKcal: Double
    let running: Bool
    let runningTime: String
    let targetMinutes: Int
    let onTargetChange: (Int) -> Void
    let onFreeRide: () -> Void
    let onGoHome: () -> Void
    let onOpenSettings: () -> Void

    @State private var showTargetDialog = false

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 14) {
                HStack {
                    Spacer()
                    Button(action: onGoHome) {
                        ZStack {
                            Circle()
                                .fill(state.phase == .ready ? Theme.accent : Theme.control)
                                .frame(width: 44, height: 44)
                            BluetoothGlyph()
                                .stroke(state.phase == .ready ? Theme.onAccent : Theme.text,
                                        style: StrokeStyle(lineWidth: 3.5, lineCap: .round, lineJoin: .round))
                                .frame(width: 22, height: 22)
                        }
                    }
                    .buttonStyle(.plain)
                    .padding(.trailing, 10)
                    Button(action: onOpenSettings) {
                        ZStack {
                            Circle().fill(Theme.control).frame(width: 44, height: 44)
                            Image(systemName: "gearshape")
                                .font(.system(size: 22))
                                .foregroundColor(Theme.text)
                        }
                    }
                    .buttonStyle(.plain)
                }
                HStack {
                    VStack(alignment: .leading, spacing: 2) {
                        Text(L("sport_current_weight"))
                            .font(.system(size: 14))
                            .foregroundColor(Theme.textSecondary)
                        HStack(alignment: .bottom, spacing: 2) {
                            Text("\(controller.settings.userWeightKg)")
                                .font(.system(size: 26, weight: .bold))
                                .foregroundColor(Theme.text)
                            Text(" kg")
                                .font(.system(size: 14))
                                .foregroundColor(Theme.textSecondary)
                        }
                    }
                    .frame(maxWidth: .infinity, alignment: .leading)
                    VStack(alignment: .leading, spacing: 2) {
                        Text(L("sport_today_burn"))
                            .font(.system(size: 14))
                            .foregroundColor(Theme.textSecondary)
                        HStack(alignment: .bottom, spacing: 2) {
                            Text(String(format: "%.0f", todayKcal))
                                .font(.system(size: 26, weight: .bold))
                                .foregroundColor(Theme.text)
                            Text(" kcal")
                                .font(.system(size: 14))
                                .foregroundColor(Theme.textSecondary)
                        }
                    }
                    .frame(maxWidth: .infinity, alignment: .leading)
                }
                HStack {
                    VStack(alignment: .leading, spacing: 2) {
                        Text(L("sport_initial_weight"))
                            .font(.system(size: 14))
                            .foregroundColor(Theme.textSecondary)
                        Text(String(format: "%.1f kg", controller.settings.initialWeightKg))
                            .font(.system(size: 20, weight: .bold))
                            .foregroundColor(Theme.text)
                    }
                    .frame(maxWidth: .infinity, alignment: .leading)
                    VStack(alignment: .trailing, spacing: 2) {
                        Text(L("sport_target_weight"))
                            .font(.system(size: 14))
                            .foregroundColor(Theme.textSecondary)
                        Text(String(format: "%.1f kg", controller.settings.targetWeightKg))
                            .font(.system(size: 20, weight: .bold))
                            .foregroundColor(Theme.text)
                    }
                }
                .padding(16)
                .frame(maxWidth: .infinity)
                .background(Theme.control)
                .clipShape(RoundedRectangle(cornerRadius: 16, style: .continuous))
                HStack(spacing: 0) {
                    Button(action: onFreeRide) {
                        HStack(spacing: 0) {
                            Text(running ? L("sport_in_progress", runningTime) : L("sport_free_ride"))
                                .font(.system(size: 30, weight: .bold))
                                .foregroundColor(Theme.onAccent)
                                .lineLimit(1)
                                .minimumScaleFactor(0.6)
                            Image(systemName: "chevron.right")
                                .font(.system(size: 26, weight: .semibold))
                                .foregroundColor(Theme.onAccent)
                            Image(systemName: "chevron.right")
                                .font(.system(size: 26, weight: .semibold))
                                .foregroundColor(Theme.onAccent.opacity(0.6))
                                .padding(.leading, -14)
                        }
                        .frame(maxWidth: .infinity, minHeight: 92, alignment: .leading)
                        .contentShape(Rectangle())
                    }
                    .buttonStyle(.plain)
                    Button(action: { showTargetDialog = true }) {
                        VStack(spacing: 2) {
                            Image(systemName: "flag.fill")
                                .font(.system(size: 24))
                                .foregroundColor(Theme.onAccent)
                            Text(targetMinutes > 0 ? L("sport_target_set", targetMinutes) : L("sport_set_target"))
                                .font(.system(size: 13))
                                .foregroundColor(Theme.onAccent)
                        }
                        .padding(8)
                        .contentShape(Rectangle())
                    }
                    .buttonStyle(.plain)
                }
                .padding(.horizontal, 20)
                .frame(maxWidth: .infinity, minHeight: 92)
                .background(
                    LinearGradient(
                        colors: [Color(hex: 0xFFE155), Color(hex: 0xF5B81E)],
                        startPoint: .leading, endPoint: .trailing
                    )
                )
                .clipShape(RoundedRectangle(cornerRadius: 16, style: .continuous))
                DemoCard()
            }
            .padding(.horizontal, 16)
            .padding(.vertical, 16)
        }
        .background(Theme.background.ignoresSafeArea())
        .confirmationDialog(L("target_title"), isPresented: $showTargetDialog, titleVisibility: .visible) {
            ForEach([0, 15, 30, 45, 60], id: \.self) { minutes in
                Button(minutes == 0 ? L("target_none") : L("target_minutes", minutes)) {
                    onTargetChange(minutes)
                }
            }
            Button(L("action_cancel"), role: .cancel) {}
        }
    }
}

private struct DemoCard: View {
    @EnvironmentObject private var controller: EllipticalController

    var body: some View {
        SectionCard(L("card_demo")) {
            Text(L("hint_demo"))
                .font(.system(size: 13))
                .foregroundColor(Theme.textSecondary)
            Toggle(isOn: $controller.demoPedalling) {
                Text(L("label_pedalling"))
                    .font(.system(size: 16))
                    .foregroundColor(Theme.text)
            }
            .tint(Theme.accent)
        }
    }
}
