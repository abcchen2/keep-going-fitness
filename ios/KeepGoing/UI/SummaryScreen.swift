import SwiftUI

/// Summary after "Hold to finish" (port of ui/SummaryScreen.kt): total time, six averages and
/// totals, the data source note, then "Save record" / "Don't save". Workouts shorter than the
/// minimum are never recorded, so they only get "Done".
struct SummaryScreen: View {
    @EnvironmentObject private var workout: WorkoutTracker

    var body: some View {
        let stats = workout.stats
        VStack(spacing: 0) {
            ScrollView {
                VStack(spacing: 0) {
                    Image(systemName: "checkmark")
                        .font(.system(size: 28, weight: .semibold))
                        .foregroundColor(Theme.accent)
                        .frame(width: 64, height: 64)
                        .background(Theme.accent.opacity(0.15))
                        .clipShape(Circle())
                        .accessibilityHidden(true)
                        .padding(.top, 40)
                    Text(L("summary_title"))
                        .font(.system(size: 22, weight: .semibold))
                        .foregroundColor(Theme.text)
                        .padding(.top, 14)
                    Text(L("summary_total_time"))
                        .font(.system(size: 14))
                        .foregroundColor(Theme.textSecondary)
                        .padding(.top, 28)
                    Text(Format.duration(stats.activeSec))
                        .font(.system(size: stats.activeSec >= 3600 ? 68 : 88, weight: .bold))
                        .monospacedDigit()
                        .foregroundColor(Theme.text)
                        .lineLimit(1)
                        .minimumScaleFactor(0.5)
                    DarkCard { SummaryMetrics(stats: stats) }
                        .padding(.top, 24)
                    Hint(text: sourcesNote(stats), alignment: .center)
                        .frame(maxWidth: .infinity)
                        .padding(.top, 14)
                    if !stats.recorded {
                        Hint(text: L("summary_too_short", workout.minimumRecordSec), alignment: .center)
                            .frame(maxWidth: .infinity)
                            .padding(.top, 6)
                    }
                }
                .padding(.bottom, 16)
            }
            VStack(spacing: 4) {
                PrimaryButton(title: L(stats.recorded ? "action_save_record" : "action_done")) { workout.reset() }
                if stats.recorded {
                    Button { workout.discard() } label: {
                        Text(L("action_discard"))
                            .font(.system(size: 16))
                            .foregroundColor(Theme.textSecondary)
                            .frame(maxWidth: .infinity, minHeight: 48)
                    }
                    .buttonStyle(.plain)
                }
            }
            .padding(.vertical, 12)
        }
        .padding(.horizontal, 20)
        .background(Theme.background.ignoresSafeArea())
    }

    /// "Distance and calories: official formula" when both share a source, else both sources.
    private func sourcesNote(_ s: WorkoutStats) -> String {
        if s.distanceSource == s.calorieSource {
            return L("summary_sources", L(s.distanceSource.labelKey))
        }
        return L("label_sources", L(s.distanceSource.labelKey), L(s.calorieSource.labelKey))
    }
}

private struct SummaryMetrics: View {
    let stats: WorkoutStats

    var body: some View {
        MetricGrid(items: items, columns: 2)
    }

    private var items: [MetricItem] {
        let (distance, distanceUnit) = Format.distanceParts(stats.distanceM)
        let totals = [
            MetricItem(label: L("metric_distance"),
                       value: stats.distanceSource == .notReported ? nil : distance, unit: distanceUnit),
            MetricItem(label: L("metric_calories"),
                       value: stats.calorieSource == .notReported ? nil : Format.one(stats.calories), unit: L("unit_kcal")),
        ]
        // Average movement signal and resistance per family (avg resistance only where the app sets it).
        let family: [MetricItem]
        switch stats.family {
        case .rower:
            family = [
                MetricItem(label: L("metric_avg_stroke_rate"), value: Format.zero(stats.avgRpm), unit: L("unit_spm")),
                MetricItem(label: L("metric_strokes"), value: String(stats.strokes), unit: nil),
            ]
        case .treadmill:
            family = [MetricItem(label: L("metric_avg_speed"), value: Format.one(stats.avgRpm), unit: L("unit_kmh"))]
        default:
            family = [
                MetricItem(label: L("metric_avg_cadence"), value: Format.zero(stats.avgRpm), unit: L("unit_rpm")),
                MetricItem(label: L("metric_avg_resistance"), value: Format.one(stats.avgResistance), unit: nil),
            ]
        }
        let heart = [
            MetricItem(label: L("metric_avg_hr"), value: stats.avgHeartRate.map { String($0) }, unit: L("unit_bpm")),
            MetricItem(label: L("metric_max_hr"), value: stats.maxHeartRate.map { String($0) }, unit: L("unit_bpm")),
        ]
        return totals + family + heart
    }
}
