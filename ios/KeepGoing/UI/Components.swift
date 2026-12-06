import SwiftUI
import UIKit

/// Colours from the owner's mockups (deep navy background, white text, yellow accent,
/// green only for connected/success states), same values as the Android `Theme`.
enum Theme {
    static let background = Color(hex: 0x141B2D)
    static let card = Color(hex: 0x232B3E)
    /// Background of the − / + buttons and empty resistance segments.
    static let control = Color(hex: 0x2E3850)
    static let outline = Color(hex: 0x3D4A6B)
    static let text = Color(hex: 0xFFFFFF)
    static let textSecondary = Color.white.opacity(0.6)
    static let accent = Color(hex: 0xFFE155)
    static let onAccent = Color(hex: 0x141B2D)
    /// Connected / success only.
    static let green = Color(hex: 0x4ADE80)
    static let warning = Color(hex: 0xF2B84B)
    static let error = Color(hex: 0xEF5350)

    /// Corner radius of cards and buttons (design: 20–24).
    static let cardRadius: CGFloat = 24
    static let buttonRadius: CGFloat = 20
}

extension Color {
    init(hex: UInt32) {
        self.init(
            red: Double((hex >> 16) & 0xFF) / 255.0,
            green: Double((hex >> 8) & 0xFF) / 255.0,
            blue: Double(hex & 0xFF) / 255.0
        )
    }
}

/// Scrollable page on the dark background, used by the History and Settings tabs.
struct TabPage<Content: View>: View {
    @ViewBuilder let content: () -> Content

    var body: some View {
        ScrollView {
            LazyVStack(alignment: .leading, spacing: 12) {
                content()
            }
            .padding(.horizontal, 20)
            .padding(.vertical, 16)
        }
        .background(Theme.background.ignoresSafeArea())
    }
}

/// Dark card used by every screen.
struct DarkCard<Content: View>: View {
    var padding: CGFloat = 20
    @ViewBuilder let content: () -> Content

    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            content()
        }
        .frame(maxWidth: .infinity, alignment: .leading)
        .padding(padding)
        .background(Theme.card)
        .clipShape(RoundedRectangle(cornerRadius: Theme.cardRadius, style: .continuous))
    }
}

/// Card with a title, used by the Settings and History tabs.
struct SectionCard<Content: View>: View {
    let title: String?
    @ViewBuilder let content: () -> Content

    init(_ title: String? = nil, @ViewBuilder content: @escaping () -> Content) {
        self.title = title
        self.content = content
    }

    var body: some View {
        DarkCard(padding: 16) {
            if let title {
                Text(title).font(.headline).foregroundColor(Theme.text)
            }
            content()
        }
    }
}

struct PhaseDot: View {
    let phase: ConnectionPhase
    var size: CGFloat = 10

    var body: some View {
        Circle().fill(color).frame(width: size, height: size)
    }

    private var color: Color {
        switch phase {
        case .ready: return Theme.green
        case .idle: return Theme.textSecondary
        default: return Theme.warning
        }
    }
}

/// One number with its label and unit (design: metric numbers 32). A missing value shows "—"
/// in the secondary colour, like the heart rate without a sensor.
struct MetricCell: View {
    let label: String
    let value: String?
    let unit: String?

    var body: some View {
        VStack(spacing: 2) {
            Text(label).font(.system(size: 13)).foregroundColor(Theme.textSecondary).lineLimit(1)
            HStack(alignment: .firstTextBaseline, spacing: 3) {
                Text(value ?? "—")
                    .font(.system(size: 32, weight: .semibold))
                    .monospacedDigit()
                    .foregroundColor(value == nil ? Theme.textSecondary : Theme.text)
                    .lineLimit(1)
                if value != nil, let unit {
                    Text(unit).font(.system(size: 13)).foregroundColor(Theme.textSecondary).lineLimit(1)
                }
            }
            .minimumScaleFactor(0.7)
        }
        .frame(maxWidth: .infinity)
    }
}

/// One cell of a `MetricGrid`.
struct MetricItem {
    let label: String
    let value: String?
    let unit: String?
}

/// Metrics as rows of `columns` cells.
struct MetricGrid: View {
    let items: [MetricItem]
    let columns: Int

    var body: some View {
        VStack(spacing: 18) {
            ForEach(Array(stride(from: 0, to: items.count, by: columns)), id: \.self) { start in
                HStack(spacing: 0) {
                    ForEach(start..<min(start + columns, items.count), id: \.self) { i in
                        MetricCell(label: items[i].label, value: items[i].value, unit: items[i].unit)
                    }
                    ForEach(0..<(columns - min(columns, items.count - start)), id: \.self) { _ in
                        Spacer().frame(maxWidth: .infinity)
                    }
                }
            }
        }
    }
}

struct Hint: View {
    let text: String
    var color: Color = Theme.textSecondary
    var alignment: TextAlignment = .leading

    var body: some View {
        Text(text)
            .font(.system(size: 13))
            .foregroundColor(color)
            .multilineTextAlignment(alignment)
            .fixedSize(horizontal: false, vertical: true)
    }
}

/// Bluetooth rune as a line icon on a 24 grid. SF Symbols has no Bluetooth symbol.
struct BluetoothGlyph: Shape {
    func path(in rect: CGRect) -> Path {
        let s = min(rect.width, rect.height) / 24
        let ox = rect.midX - 12 * s
        let oy = rect.midY - 12 * s
        func p(_ x: CGFloat, _ y: CGFloat) -> CGPoint { CGPoint(x: ox + x * s, y: oy + y * s) }
        var path = Path()
        path.move(to: p(7, 7))
        path.addLine(to: p(17, 17))
        path.addLine(to: p(12, 22))
        path.addLine(to: p(12, 2))
        path.addLine(to: p(17, 7))
        path.addLine(to: p(7, 17))
        return path
    }
}

/// Large filled accent button (design: main buttons 56–64 high).
struct PrimaryButton: View {
    let title: String
    let action: () -> Void

    var body: some View {
        Button(action: action) {
            Text(title)
                .font(.system(size: 17, weight: .semibold))
                .foregroundColor(Theme.onAccent)
                .frame(maxWidth: .infinity, minHeight: 60)
                .background(Theme.accent)
                .clipShape(RoundedRectangle(cornerRadius: Theme.buttonRadius, style: .continuous))
        }
        .buttonStyle(.plain)
    }
}

/// Outlined button on the dark background.
struct OutlineButton: View {
    let title: String
    var height: CGFloat = 60
    let action: () -> Void

    var body: some View {
        Button(action: action) {
            Text(title)
                .font(.system(size: 17, weight: .semibold))
                .foregroundColor(Theme.text)
                .frame(maxWidth: .infinity, minHeight: height)
                .overlay(
                    RoundedRectangle(cornerRadius: Theme.buttonRadius, style: .continuous)
                        .stroke(Theme.outline, lineWidth: 1.5)
                )
                .contentShape(RoundedRectangle(cornerRadius: Theme.buttonRadius, style: .continuous))
        }
        .buttonStyle(.plain)
    }
}

enum Format {
    static func duration(_ sec: Int) -> String {
        if sec >= 3600 {
            return String(format: "%ld:%02ld:%02ld", sec / 3600, sec % 3600 / 60, sec % 60)
        }
        return String(format: "%02ld:%02ld", sec / 60, sec % 60)
    }

    static func distance(_ m: Double) -> String {
        m >= 1000 ? L("unit_km", m / 1000) : L("unit_m", m)
    }

    /// Distance split into number and unit, for `MetricCell`.
    static func distanceParts(_ m: Double) -> (String, String) {
        m >= 1000 ? (String(format: "%.2f", m / 1000), L("unit_kilometer")) : (String(format: "%.0f", m), L("unit_meter"))
    }

    static func one(_ v: Double) -> String { String(format: "%.1f", v) }

    static func zero(_ v: Double) -> String { String(format: "%.0f", v) }

    static let historyDate: DateFormatter = {
        let f = DateFormatter()
        f.dateFormat = "MM-dd HH:mm"
        return f
    }()
}
