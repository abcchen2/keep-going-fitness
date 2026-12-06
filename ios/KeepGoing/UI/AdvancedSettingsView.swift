import SwiftUI
import UIKit

/// Advanced settings page, from the owner's mockup (image 5). All debug
/// options live here, not on the Me tab. Changes are staged and applied with
/// the fixed Save button at the bottom. Weight is NOT here: the profile weight
/// on the Me tab is the single source — HuanTong boards and the old calorie
/// formula already read it from settings.userWeightKg.
/// Port of ui/AdvancedSettings.kt.
struct AdvancedSettingsView: View {
    @EnvironmentObject private var controller: EllipticalController

    let onBack: () -> Void
    let onToast: (String) -> Void

    @State private var protocolChoice: ProtocolChoice = .auto
    @State private var enc: FtmsResistanceEncoding = .uint8x10
    @State private var algo: CalorieAlgorithm = .officialNew
    @State private var maxOverride = "0"
    @State private var factor = "100"
    @State private var verbose = false
    @State private var showLogs = false
    @State private var editTarget: EditTarget = .maxOverride
    @State private var editDraft = ""
    @State private var showEditDialog = false

    private enum EditTarget { case maxOverride, calFactor }

    var body: some View {
        if showLogs {
            LogViewerView(logs: controller.logs, onBack: { showLogs = false })
        } else {
            VStack(spacing: 0) {
                HStack(spacing: 4) {
                    Button(action: onBack) {
                        Image(systemName: "chevron.left")
                            .font(.system(size: 22, weight: .semibold))
                            .foregroundColor(Theme.text)
                            .frame(width: 44, height: 44)
                            .contentShape(Rectangle())
                    }
                    .buttonStyle(.plain)
                    Text(L("adv_title"))
                        .font(.system(size: 22, weight: .bold))
                        .foregroundColor(Theme.text)
                    Spacer()
                }
                .padding(.horizontal, 8)
                .padding(.vertical, 8)
                ScrollView {
                    VStack(alignment: .leading, spacing: 16) {
                        Text(L("adv_sub"))
                            .font(.system(size: 14))
                            .foregroundColor(Theme.textSecondary)
                        AdvGroup(title: L("adv_group_protocol"), sub: L("adv_group_protocol_sub")) {
                            AdvOptionCard(options: [
                                AdvOption(title: L(ProtocolChoice.auto.labelKey),
                                          sub: L("adv_protocol_auto_sub"),
                                          tag: L("adv_tag_recommended"),
                                          selected: protocolChoice == .auto) { protocolChoice = .auto },
                                AdvOption(title: L(ProtocolChoice.v2.labelKey),
                                          selected: protocolChoice == .v2) { protocolChoice = .v2 },
                                AdvOption(title: L(ProtocolChoice.v1.labelKey),
                                          selected: protocolChoice == .v1) { protocolChoice = .v1 },
                                AdvOption(title: L(ProtocolChoice.huanTong.labelKey),
                                          selected: protocolChoice == .huanTong) { protocolChoice = .huanTong },
                                AdvOption(title: L(ProtocolChoice.ftms.labelKey),
                                          selected: protocolChoice == .ftms) { protocolChoice = .ftms },
                            ])
                        }
                        AdvGroup(title: L("adv_group_ftms"), sub: L("adv_group_ftms_sub")) {
                            AdvOptionCard(options: [
                                AdvOption(title: L("adv_ftms_official"),
                                          tag: L("adv_tag_default"),
                                          selected: enc == .uint8x10) { enc = .uint8x10 },
                                AdvOption(title: L("adv_ftms_sint16"),
                                          selected: enc == .sint16x10) { enc = .sint16x10 },
                                AdvOption(title: L("adv_ftms_raw"),
                                          selected: enc == .uint8x1) { enc = .uint8x1 },
                            ])
                        }
                        AdvGroup(title: L("adv_group_calorie"), sub: L("adv_group_calorie_sub")) {
                            AdvOptionCard(options: [
                                AdvOption(title: L("adv_cal_new"),
                                          tag: L("adv_tag_recommended"),
                                          selected: algo == .officialNew) { algo = .officialNew },
                                AdvOption(title: L("adv_cal_old"),
                                          sub: L("adv_cal_old_sub"),
                                          selected: algo == .officialOld) { algo = .officialOld },
                            ])
                        }
                        VStack(spacing: 0) {
                            AdvValueRow(title: L("adv_row_max_override"),
                                        sub: L("adv_row_max_override_sub"),
                                        value: maxOverride) {
                                editTarget = .maxOverride
                                editDraft = maxOverride
                                showEditDialog = true
                            }
                            Divider().background(Color.white.opacity(0.08))
                            AdvValueRow(title: L("adv_row_cal_factor"),
                                        sub: L("adv_row_cal_factor_sub"),
                                        value: "\(factor)%") {
                                editTarget = .calFactor
                                editDraft = factor
                                showEditDialog = true
                            }
                        }
                        .frame(maxWidth: .infinity)
                        .background(Theme.card)
                        .clipShape(RoundedRectangle(cornerRadius: 20, style: .continuous))
                        AdvGroup(title: L("card_debug"), sub: nil) {
                            VStack(spacing: 0) {
                                HStack {
                                    VStack(alignment: .leading, spacing: 2) {
                                        Text(L("adv_row_verbose"))
                                            .font(.system(size: 16, weight: .medium))
                                            .foregroundColor(Theme.text)
                                        Text(L("adv_row_verbose_sub"))
                                            .font(.system(size: 13))
                                            .foregroundColor(Theme.textSecondary)
                                    }
                                    .frame(maxWidth: .infinity, alignment: .leading)
                                    Toggle("", isOn: $verbose)
                                        .labelsHidden()
                                        .tint(Theme.accent)
                                }
                                .padding(.horizontal, 16)
                                .padding(.vertical, 12)
                                Divider().background(Color.white.opacity(0.08)).padding(.horizontal, 16)
                                AdvTextRow(title: L("adv_row_view_log"), onClick: { showLogs = true }) {
                                    Image(systemName: "chevron.right")
                                        .font(.system(size: 15, weight: .semibold))
                                        .foregroundColor(Theme.textSecondary)
                                }
                                Divider().background(Color.white.opacity(0.08)).padding(.horizontal, 16)
                                AdvTextRow(title: L("adv_row_copy_log"), onClick: {
                                    UIPasteboard.general.string = controller.logs.joined(separator: "\n")
                                    onToast(L("adv_copied"))
                                }) {
                                    Image(systemName: "doc.on.doc")
                                        .font(.system(size: 16))
                                        .foregroundColor(Theme.textSecondary)
                                }
                                Divider().background(Color.white.opacity(0.08)).padding(.horizontal, 16)
                                AdvTextRow(title: L("adv_row_clear_log"), titleColor: Theme.error, onClick: {
                                    controller.clearLogs()
                                    onToast(L("adv_cleared"))
                                }) {}
                                Divider().background(Color.white.opacity(0.08)).padding(.horizontal, 16)
                                VStack(alignment: .leading, spacing: 4) {
                                    Text(L("adv_row_latest"))
                                        .font(.system(size: 13))
                                        .foregroundColor(Theme.textSecondary)
                                    Text(controller.logs.last ?? L("adv_log_empty"))
                                        .font(.system(size: 12, design: .monospaced))
                                        .foregroundColor(Theme.text)
                                        .lineLimit(2)
                                }
                                .padding(.horizontal, 16)
                                .padding(.vertical, 12)
                                .frame(maxWidth: .infinity, alignment: .leading)
                            }
                            .frame(maxWidth: .infinity)
                            .background(Theme.card)
                            .clipShape(RoundedRectangle(cornerRadius: 20, style: .continuous))
                        }
                    }
                    .padding(.horizontal, 16)
                    .padding(.vertical, 8)
                }
                Button(action: save) {
                    Text(L("action_save"))
                        .font(.system(size: 18, weight: .bold))
                        .foregroundColor(Theme.onAccent)
                        .frame(maxWidth: .infinity, minHeight: 56)
                        .background(Theme.accent)
                        .clipShape(RoundedRectangle(cornerRadius: 28, style: .continuous))
                }
                .buttonStyle(.plain)
                .padding(16)
            }
            .background(Theme.background.ignoresSafeArea())
            .onAppear(perform: load)
            .alert(L(editTarget == .maxOverride ? "adv_row_max_override" : "adv_row_cal_factor"),
                   isPresented: $showEditDialog) {
                TextField("", text: $editDraft)
                    .keyboardType(.numberPad)
                Button(L("adv_confirm")) {
                    if let v = Int(editDraft) {
                        if editTarget == .maxOverride {
                            maxOverride = String(min(max(v, 0), 100))
                        } else {
                            factor = String(min(max(v, 30), 200))
                        }
                    }
                }
                Button(L("action_cancel"), role: .cancel) {}
            } message: {
                Text(L(editTarget == .maxOverride ? "adv_row_max_override_sub" : "adv_row_cal_factor_sub"))
            }
        }
    }

    private func load() {
        let s = controller.settings
        protocolChoice = s.protocolChoice
        enc = s.ftmsEncoding
        algo = s.calorieAlgorithm
        maxOverride = String(s.maxResistanceOverride)
        factor = String(s.calorieFactorPercent)
        verbose = controller.verboseNotify
    }

    private func save() {
        let s = controller.settings
        s.protocolChoice = protocolChoice
        s.ftmsEncoding = enc
        s.calorieAlgorithm = algo
        if let v = Int(maxOverride) { s.maxResistanceOverride = v }
        if let v = Int(factor) { s.calorieFactorPercent = v }
        controller.verboseNotify = verbose
        controller.refreshRange()
        onToast(L("adv_saved"))
        onBack()
    }
}

private struct AdvGroup<Content: View>: View {
    let title: String
    let sub: String?
    @ViewBuilder let content: () -> Content

    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            Text(title)
                .font(.system(size: 18, weight: .bold))
                .foregroundColor(Theme.text)
            if let sub {
                Text(sub)
                    .font(.system(size: 14))
                    .foregroundColor(Theme.textSecondary)
            }
            content()
        }
    }
}

private struct AdvOption {
    let title: String
    let sub: String?
    let tag: String?
    let selected: Bool
    let onClick: () -> Void

    init(title: String, sub: String? = nil, tag: String? = nil, selected: Bool, onClick: @escaping () -> Void) {
        self.title = title
        self.sub = sub
        self.tag = tag
        self.selected = selected
        self.onClick = onClick
    }
}

/// Single-select card: selected row highlighted, recommended/default tag pill.
private struct AdvOptionCard: View {
    let options: [AdvOption]

    var body: some View {
        VStack(spacing: 0) {
            ForEach(Array(options.enumerated()), id: \.offset) { i, o in
                if i > 0 {
                    Divider().background(Color.white.opacity(0.08)).padding(.horizontal, 16)
                }
                Button(action: o.onClick) {
                    HStack(spacing: 8) {
                        ZStack {
                            Circle()
                                .stroke(o.selected ? Theme.accent : Theme.textSecondary, lineWidth: 2)
                                .frame(width: 20, height: 20)
                            if o.selected {
                                Circle().fill(Theme.accent).frame(width: 10, height: 10)
                            }
                        }
                        VStack(alignment: .leading, spacing: 2) {
                            Text(o.title)
                                .font(.system(size: 16, weight: .medium))
                                .foregroundColor(Theme.text)
                            if let sub = o.sub {
                                Text(sub)
                                    .font(.system(size: 13))
                                    .foregroundColor(Theme.textSecondary)
                            }
                        }
                        .frame(maxWidth: .infinity, alignment: .leading)
                        if let tag = o.tag {
                            Text(tag)
                                .font(.system(size: 11, weight: .bold))
                                .foregroundColor(Theme.onAccent)
                                .padding(.horizontal, 8)
                                .padding(.vertical, 3)
                                .background(Theme.accent)
                                .clipShape(RoundedRectangle(cornerRadius: 6, style: .continuous))
                        }
                    }
                    .padding(.horizontal, 8)
                    .padding(.vertical, 10)
                    .background(o.selected ? Theme.accent.opacity(0.10) : Color.clear)
                    .clipShape(RoundedRectangle(cornerRadius: 12, style: .continuous))
                    .contentShape(Rectangle())
                }
                .buttonStyle(.plain)
                .padding(.horizontal, 8)
                .padding(.vertical, 2)
            }
        }
        .padding(.vertical, 4)
        .frame(maxWidth: .infinity)
        .background(Theme.card)
        .clipShape(RoundedRectangle(cornerRadius: 20, style: .continuous))
    }
}

/// Short title + one-line description + current value on the right; tap to edit.
private struct AdvValueRow: View {
    let title: String
    let sub: String
    let value: String
    let onClick: () -> Void

    var body: some View {
        Button(action: onClick) {
            HStack {
                VStack(alignment: .leading, spacing: 2) {
                    Text(title)
                        .font(.system(size: 16, weight: .medium))
                        .foregroundColor(Theme.text)
                    Text(sub)
                        .font(.system(size: 13))
                        .foregroundColor(Theme.textSecondary)
                }
                .frame(maxWidth: .infinity, alignment: .leading)
                Text(value)
                    .font(.system(size: 17, weight: .bold))
                    .foregroundColor(Theme.text)
                Image(systemName: "chevron.right")
                    .font(.system(size: 15, weight: .semibold))
                    .foregroundColor(Theme.textSecondary)
            }
            .padding(16)
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
    }
}

private struct AdvTextRow<Trailing: View>: View {
    let title: String
    var titleColor: Color = Theme.text
    let onClick: () -> Void
    @ViewBuilder let trailing: () -> Trailing

    var body: some View {
        Button(action: onClick) {
            HStack {
                Text(title)
                    .font(.system(size: 16, weight: .medium))
                    .foregroundColor(titleColor)
                    .frame(maxWidth: .infinity, alignment: .leading)
                trailing()
            }
            .padding(.horizontal, 16)
            .padding(.vertical, 14)
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
    }
}

private struct LogViewerView: View {
    let logs: [String]
    let onBack: () -> Void

    var body: some View {
        VStack(spacing: 0) {
            HStack(spacing: 4) {
                Button(action: onBack) {
                    Image(systemName: "chevron.left")
                        .font(.system(size: 22, weight: .semibold))
                        .foregroundColor(Theme.text)
                        .frame(width: 44, height: 44)
                        .contentShape(Rectangle())
                }
                .buttonStyle(.plain)
                Text(L("adv_log_title"))
                    .font(.system(size: 22, weight: .bold))
                    .foregroundColor(Theme.text)
                Spacer()
            }
            .padding(.horizontal, 8)
            .padding(.vertical, 8)
            if logs.isEmpty {
                Spacer()
                Text(L("adv_log_empty"))
                    .foregroundColor(Theme.textSecondary)
                Spacer()
            } else {
                ScrollView {
                    VStack(alignment: .leading, spacing: 4) {
                        ForEach(Array(logs.suffix(150).reversed().enumerated()), id: \.offset) { _, line in
                            Text(line)
                                .font(.system(size: 11, design: .monospaced))
                                .foregroundColor(Theme.text)
                                .frame(maxWidth: .infinity, alignment: .leading)
                                .fixedSize(horizontal: false, vertical: true)
                        }
                    }
                    .padding(16)
                }
            }
        }
        .background(Theme.background.ignoresSafeArea())
    }
}
