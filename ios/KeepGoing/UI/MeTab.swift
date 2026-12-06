import SwiftUI
import UIKit

/// Me tab: profile card, weight card, the three daily settings, then the local workout
/// history below the settings card. Port of the MeTab in ui/MainScreen.kt.
struct MeTab: View {
    @EnvironmentObject private var controller: EllipticalController
    @EnvironmentObject private var workout: WorkoutTracker

    let onOpenAdvanced: () -> Void

    @State private var showNicknameDialog = false
    @State private var showWeightDialog = false
    @State private var showPauseDialog = false
    @State private var nicknameDraft = ""
    @State private var currentDraft = ""
    @State private var initialDraft = ""
    @State private var targetDraft = ""
    // Mirrors of the settings, so edits here refresh the view right away
    // (AppSettings is read on demand, not observable).
    @State private var nickname = ""
    @State private var userWeight = 0
    @State private var initialWeight = 0.0
    @State private var targetWeight = 0.0
    @State private var reconnect = true
    @State private var pauseSec = 60

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 12) {
                // Profile card: avatar with a small "+" badge, nickname, device name.
                HStack(spacing: 14) {
                    Button(action: { nicknameDraft = nickname; showNicknameDialog = true }) {
                        ZStack(alignment: .bottomTrailing) {
                            ZStack {
                                Circle().fill(Theme.control).frame(width: 64, height: 64)
                                Image(systemName: "person.fill")
                                    .font(.system(size: 36))
                                    .foregroundColor(Theme.textSecondary)
                            }
                            ZStack {
                                Circle().fill(Theme.accent).frame(width: 22, height: 22)
                                Image(systemName: "plus")
                                    .font(.system(size: 12, weight: .bold))
                                    .foregroundColor(Theme.onAccent)
                            }
                        }
                    }
                    .buttonStyle(.plain)
                    VStack(alignment: .leading, spacing: 2) {
                        Text(nickname)
                            .font(.system(size: 20, weight: .bold))
                            .foregroundColor(Theme.text)
                        Text(controller.state.deviceName ?? L("summary_device"))
                            .font(.system(size: 13))
                            .foregroundColor(Theme.textSecondary)
                    }
                    .frame(maxWidth: .infinity, alignment: .leading)
                    Button(action: { nicknameDraft = nickname; showNicknameDialog = true }) {
                        Image(systemName: "pencil")
                            .font(.system(size: 18))
                            .foregroundColor(Theme.textSecondary)
                    }
                    .buttonStyle(.plain)
                    .accessibilityLabel(L("action_edit"))
                }
                .padding(16)
                .frame(maxWidth: .infinity)
                .background(Theme.card)
                .clipShape(RoundedRectangle(cornerRadius: 20, style: .continuous))
                // Weight card: big current weight, gap to target, initial/target below.
                VStack(alignment: .leading, spacing: 0) {
                    HStack {
                        Text(L("profile_weight"))
                            .font(.system(size: 16, weight: .bold))
                            .foregroundColor(Theme.text)
                        Spacer()
                        Button(action: {
                            currentDraft = String(userWeight)
                            initialDraft = String(format: "%.1f", initialWeight)
                            targetDraft = String(format: "%.1f", targetWeight)
                            showWeightDialog = true
                        }) {
                            Text(L("me_update_weight"))
                                .font(.system(size: 15, weight: .medium))
                                .foregroundColor(Theme.accent)
                        }
                        .buttonStyle(.plain)
                    }
                    HStack(alignment: .bottom, spacing: 2) {
                        Text("\(userWeight)")
                            .font(.system(size: 44, weight: .bold))
                            .foregroundColor(Theme.text)
                        Text(" kg")
                            .font(.system(size: 16))
                            .foregroundColor(Theme.textSecondary)
                            .padding(.bottom, 8)
                    }
                    .padding(.top, 4)
                    let diff = Double(userWeight) - targetWeight
                    if diff > 0 {
                        Text(diffText(diff))
                            .font(.system(size: 15))
                    } else {
                        Text(L("me_weight_reached"))
                            .font(.system(size: 15))
                            .foregroundColor(Theme.green)
                    }
                    Divider()
                        .background(Color.white.opacity(0.08))
                        .padding(.vertical, 12)
                    HStack {
                        VStack(alignment: .leading, spacing: 2) {
                            Text(L("weight_initial"))
                                .font(.system(size: 13))
                                .foregroundColor(Theme.textSecondary)
                            Text(String(format: "%.1f kg", initialWeight))
                                .font(.system(size: 18, weight: .bold))
                                .foregroundColor(Theme.text)
                        }
                        .frame(maxWidth: .infinity, alignment: .leading)
                        Divider()
                            .background(Color.white.opacity(0.08))
                            .frame(width: 1, height: 40)
                        VStack(alignment: .leading, spacing: 2) {
                            Text(L("weight_target"))
                                .font(.system(size: 13))
                                .foregroundColor(Theme.textSecondary)
                            Text(String(format: "%.1f kg", targetWeight))
                                .font(.system(size: 18, weight: .bold))
                                .foregroundColor(Theme.text)
                        }
                        .frame(maxWidth: .infinity, alignment: .leading)
                        .padding(.leading, 16)
                    }
                }
                .padding(16)
                .frame(maxWidth: .infinity, alignment: .leading)
                .background(Theme.card)
                .clipShape(RoundedRectangle(cornerRadius: 20, style: .continuous))
                Text(L("card_settings"))
                    .font(.system(size: 18, weight: .bold))
                    .foregroundColor(Theme.text)
                    .padding(.top, 4)
                // Settings card: only the three daily items; the rest is in Advanced.
                VStack(spacing: 0) {
                    MeSettingRow(icon: "arrow.clockwise", titleKey: "settings_auto_reconnect",
                                 subKey: "me_auto_reconnect_sub") {
                        Toggle("", isOn: Binding(
                            get: { reconnect },
                            set: { reconnect = $0; controller.settings.autoReconnect = $0 }
                        ))
                        .labelsHidden()
                        .tint(Theme.accent)
                    }
                    Divider().background(Color.white.opacity(0.08))
                    MeSettingRow(icon: "pause.fill", titleKey: "me_auto_pause",
                                 subKey: "me_auto_pause_sub",
                                 onClick: { showPauseDialog = true }) {
                        Text(pauseSec <= 0 ? L("me_pause_never") : L("me_pause_sec", pauseSec))
                            .font(.system(size: 15))
                            .foregroundColor(Theme.text)
                        Image(systemName: "chevron.right")
                            .font(.system(size: 15, weight: .semibold))
                            .foregroundColor(Theme.textSecondary)
                    }
                    Divider().background(Color.white.opacity(0.08))
                    MeSettingRow(icon: "slider.horizontal.3", titleKey: "adv_title",
                                 subKey: "me_adv_sub",
                                 onClick: onOpenAdvanced) {
                        Image(systemName: "chevron.right")
                            .font(.system(size: 15, weight: .semibold))
                            .foregroundColor(Theme.textSecondary)
                    }
                }
                .frame(maxWidth: .infinity)
                .background(Theme.card)
                .clipShape(RoundedRectangle(cornerRadius: 20, style: .continuous))
                if !workout.history.isEmpty {
                    HistoryCard(history: workout.history, onClear: { workout.clearHistory() })
                }
            }
            .padding(.horizontal, 16)
            .padding(.vertical, 16)
        }
        .background(Theme.background.ignoresSafeArea())
        .onAppear(perform: reload)
        .alert(L("dialog_nickname_title"), isPresented: $showNicknameDialog) {
            TextField("", text: $nicknameDraft)
            Button(L("action_save")) {
                controller.settings.nickname = nicknameDraft
                nickname = controller.settings.nickname
            }
            Button(L("action_cancel"), role: .cancel) {}
        }
        .alert(L("dialog_weight_title"), isPresented: $showWeightDialog) {
            TextField(L("weight_current"), text: $currentDraft)
                .keyboardType(.numberPad)
            TextField(L("weight_initial"), text: $initialDraft)
                .keyboardType(.decimalPad)
            TextField(L("weight_target"), text: $targetDraft)
                .keyboardType(.decimalPad)
            Button(L("action_save")) {
                if let v = Int(currentDraft) {
                    controller.settings.userWeightKg = v
                    userWeight = controller.settings.userWeightKg
                }
                if let v = Double(initialDraft) {
                    controller.settings.initialWeightKg = v
                    initialWeight = v
                }
                if let v = Double(targetDraft) {
                    controller.settings.targetWeightKg = v
                    targetWeight = v
                }
            }
            Button(L("action_cancel"), role: .cancel) {}
        }
        .confirmationDialog(L("me_auto_pause"), isPresented: $showPauseDialog, titleVisibility: .visible) {
            ForEach([0, 30, 60, 90, 120], id: \.self) { sec in
                Button(sec == 0 ? L("me_pause_never") : L("me_pause_sec", sec)) {
                    controller.settings.autoPauseSec = sec
                    pauseSec = sec
                }
            }
            Button(L("action_cancel"), role: .cancel) {}
        }
    }

    private func reload() {
        let s = controller.settings
        nickname = s.nickname
        userWeight = s.userWeightKg
        initialWeight = s.initialWeightKg
        targetWeight = s.targetWeightKg
        reconnect = s.autoReconnect
        pauseSec = s.autoPauseSec
    }

    /// "距目标还差 X kg" with the number in yellow bold.
    private func diffText(_ diff: Double) -> AttributedString {
        let num = String(format: "%.1f kg", diff)
        var text = AttributedString(L("me_weight_diff", diff))
        text.foregroundColor = .white
        if let range = text.range(of: num) {
            text[range].foregroundColor = .yellow
            text[range].font = .system(size: 15, weight: .bold)
        }
        return text
    }
}

private struct MeSettingRow<Trailing: View>: View {
    let icon: String
    let titleKey: String
    let subKey: String
    var onClick: (() -> Void)? = nil
    @ViewBuilder let trailing: () -> Trailing

    var body: some View {
        HStack(spacing: 12) {
            ZStack {
                RoundedRectangle(cornerRadius: 12, style: .continuous)
                    .fill(Theme.control)
                    .frame(width: 44, height: 44)
                Image(systemName: icon)
                    .font(.system(size: 22))
                    .foregroundColor(Theme.accent)
            }
            VStack(alignment: .leading, spacing: 2) {
                Text(L(titleKey))
                    .font(.system(size: 16, weight: .bold))
                    .foregroundColor(Theme.text)
                Text(L(subKey))
                    .font(.system(size: 13))
                    .foregroundColor(Theme.textSecondary)
            }
            .frame(maxWidth: .infinity, alignment: .leading)
            trailing()
        }
        .padding(16)
        .contentShape(Rectangle())
        .onTapGesture { onClick?() }
    }
}

/// Local workout history, newest first. Moved here from the old History tab;
/// the history stays on the device only.
struct HistoryCard: View {
    let history: [WorkoutRecord]
    let onClear: () -> Void

    @State private var expanded = false

    var body: some View {
        SectionCard(L("card_history")) {
            let shown = expanded ? history : Array(history.prefix(3))
            ForEach(Array(shown.enumerated()), id: \.offset) { _, record in
                HistoryRow(record: record)
            }
            HStack(spacing: 20) {
                if history.count > 3 {
                    Button(expanded ? L("action_collapse") : L("action_show_all", history.count)) {
                        expanded.toggle()
                    }
                }
                Button(L("action_clear_history"), action: onClear)
            }
            .foregroundColor(Theme.accent)
            .font(.system(size: 15))
        }
    }
}

struct HistoryRow: View {
    let record: WorkoutRecord

    var body: some View {
        let date = Date(timeIntervalSince1970: Double(record.startedAt) / 1000)
        DarkCard(padding: 16) {
            Text(L("history_line", Format.historyDate.string(from: date), Format.duration(record.activeSec),
                   Format.distance(record.distanceM), record.calories))
                .fontWeight(.medium)
                .monospacedDigit()
                .foregroundColor(Theme.text)
            Text(details).font(.system(size: 13)).foregroundColor(Theme.textSecondary)
        }
    }

    private var details: String {
        // Machine family first, then the family's movement average (spec multi-machine, req 6.4).
        var parts = [L(record.family.labelKey)]
        switch record.family {
        case .rower:
            if let strokes = record.strokes { parts.append(L("stat_strokes", strokes)) }
            parts.append(L("stat_avg_spm", record.avgRpm))
        case .treadmill:
            parts.append(L("stat_avg_speed", record.avgRpm))
        default:
            parts.append(L("stat_avg_rpm", record.avgRpm))
            parts.append(L("stat_avg_resistance", record.avgResistance))
        }
        if let hr = record.avgHeartRate { parts.append(L("stat_avg_hr", hr)) }
        if let hr = record.maxHeartRate { parts.append(L("stat_max_hr", hr)) }
        return parts.joined(separator: " · ")
    }
}
