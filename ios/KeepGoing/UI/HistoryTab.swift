import SwiftUI
import UIKit

/// All saved workouts, newest first (spec ios-app, req 5).
struct HistoryTab: View {
    @EnvironmentObject private var workout: WorkoutTracker

    var body: some View {
        TabPage {
            HStack {
                Text(L("card_history")).font(.system(size: 28, weight: .bold)).foregroundColor(Theme.text)
                Spacer()
                if !workout.history.isEmpty {
                    Button(L("action_clear_history")) { workout.clearHistory() }
                        .foregroundColor(Theme.textSecondary)
                }
            }
            .frame(minHeight: 48)
            if workout.history.isEmpty {
                Hint(text: L("history_empty"))
            }
            ForEach(Array(workout.history.enumerated()), id: \.offset) { _, record in
                HistoryRow(record: record)
            }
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

    /// Machine family first, then the family's movement average (req 6.4).
    private var details: String {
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
