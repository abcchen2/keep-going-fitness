import SwiftUI
import UIKit

/// Settings tab. In v1 it shows the log; the settings themselves come later (spec ios-app,
/// "Out of scope"). Until then the app uses the Android defaults. Device details are on the
/// workout page (tap the device name), because this tab is only reachable while not connected.
struct SettingsTab: View {
    var body: some View {
        TabPage {
            Text(L("tab_settings"))
                .font(.system(size: 28, weight: .bold))
                .foregroundColor(Theme.text)
                .frame(minHeight: 48)
            LogCard()
        }
    }
}

struct LogCard: View {
    @EnvironmentObject private var controller: EllipticalController

    var body: some View {
        SectionCard(L("card_debug")) {
            HStack(spacing: 16) {
                Button(L("action_copy_log")) {
                    UIPasteboard.general.string = controller.logs.joined(separator: "\n")
                }
                Button(L("action_clear")) { controller.clearLogs() }
            }
            .foregroundColor(Theme.accent)
            let lines = Array(controller.logs.suffix(150).reversed())
            ForEach(Array(lines.enumerated()), id: \.offset) { _, line in
                Text(line)
                    .font(.system(size: 11, design: .monospaced))
                    .foregroundColor(Theme.textSecondary)
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .fixedSize(horizontal: false, vertical: true)
            }
        }
    }
}
