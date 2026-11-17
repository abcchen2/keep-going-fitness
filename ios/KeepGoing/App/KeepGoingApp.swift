import SwiftUI
import UIKit

@main
struct KeepGoingApp: App {
    @StateObject private var controller = EllipticalController()

    var body: some Scene {
        WindowGroup {
            RootView()
                .environmentObject(controller)
                .environmentObject(controller.workout)
        }
    }
}

/// Three pages, one per step of a workout, like the Android MainScreen:
///  - Home with the tab bar (Workout, History, Settings) while not connected,
///  - Workout page (no tab bar) while connecting or connected,
///  - Summary page after a workout is finished, until it is saved or discarded.
struct RootView: View {
    @EnvironmentObject private var controller: EllipticalController
    @EnvironmentObject private var workout: WorkoutTracker
    @State private var tab = 0

    var body: some View {
        let phase = controller.state.phase
        let inSession = phase != .idle && phase != .scanning
        Group {
            if workout.stats.status == .finished {
                SummaryScreen()
            } else if inSession {
                WorkoutScreen()
            } else {
                TabView(selection: $tab) {
                    HomeScreen()
                        .tabItem { Label(L("tab_workout"), systemImage: "figure.mixed.cardio") }
                        .tag(0)
                    HistoryTab()
                        .tabItem { Label(L("tab_history"), systemImage: "calendar") }
                        .tag(1)
                    SettingsTab()
                        .tabItem { Label(L("tab_settings"), systemImage: "gearshape") }
                        .tag(2)
                }
            }
        }
        .tint(Theme.accent)
        .preferredColorScheme(.dark)
        .onAppear(perform: styleTabBar)
    }

    /// Tab bar on the card colour with the secondary text colour for unselected items.
    private func styleTabBar() {
        let appearance = UITabBarAppearance()
        appearance.configureWithOpaqueBackground()
        appearance.backgroundColor = UIColor(Theme.card)
        appearance.shadowColor = .clear
        let normal = appearance.stackedLayoutAppearance.normal
        normal.iconColor = UIColor(Theme.textSecondary)
        normal.titleTextAttributes = [.foregroundColor: UIColor(Theme.textSecondary)]
        UITabBar.appearance().standardAppearance = appearance
        UITabBar.appearance().scrollEdgeAppearance = appearance
    }
}
