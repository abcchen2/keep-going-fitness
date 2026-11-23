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

/// Pages, like the Android MainScreen: the three tabs (Home, Sport, Me),
/// the full-screen landscape workout, and the finish summary. The workout is
/// an explicit page now — it used to open on its own whenever the machine was
/// connected, which made the Home connected state (greeting, start card,
/// quick start) unreachable.
struct RootView: View {
    @EnvironmentObject private var controller: EllipticalController
    @EnvironmentObject private var workout: WorkoutTracker

    @State private var page: Page = .tabs
    @State private var tab = 0
    // Target minutes from a quick start or the Sport banner; kept for the
    // target-time countdown, which is not ported yet (the Swift tracker has
    // no target support), so it is not passed anywhere for now.
    @State private var targetMinutes = 0
    @State private var homeAutoScanned = false
    @State private var toast: String? = nil
    @State private var toastWorkItem: DispatchWorkItem? = nil

    private enum Page { case tabs, workout, summary, advanced }

    var body: some View {
        ZStack(alignment: .bottom) {
            Group {
                switch page {
                case .tabs:
                    TabView(selection: $tab) {
                        HomeScreen(
                            autoScan: !homeAutoScanned,
                            onAutoScanDone: { homeAutoScanned = true },
                            onQuickStart: { minutes in
                                targetMinutes = minutes
                                enterWorkout()
                            },
                            onStartWorkout: { enterWorkout() },
                            onShowToast: { showToast($0) }
                        )
                        .tabItem { Label(L("nav_home"), systemImage: "house") }
                        .tag(0)
                        SportTab(
                            onGoHome: { tab = 0 },
                            onShowToast: { showToast($0) },
                            onOpenAdvanced: { page = .advanced },
                            onFreeRide: { enterWorkout() }
                        )
                        .tabItem { Label(L("nav_sport"), systemImage: "bolt") }
                        .tag(1)
                        MeTab(onOpenAdvanced: { page = .advanced })
                            .tabItem { Label(L("nav_me"), systemImage: "person") }
                            .tag(2)
                    }
                case .workout:
                    WorkoutScreen()
                case .summary:
                    SummaryScreen()
                case .advanced:
                    AdvancedSettingsView(onBack: { page = .tabs }, onToast: { showToast($0) })
                }
            }
            if let toast {
                Text(toast)
                    .font(.system(size: 15))
                    .foregroundColor(Theme.onAccent)
                    .padding(.horizontal, 20)
                    .padding(.vertical, 12)
                    .background(Theme.control)
                    .clipShape(RoundedRectangle(cornerRadius: 24, style: .continuous))
                    .padding(.bottom, 24)
                    .transition(.opacity)
            }
        }
        .tint(Theme.accent)
        .preferredColorScheme(.dark)
        .onAppear(perform: styleTabBar)
        .onChange(of: workout.stats.status) { status in
            if status == .finished && page == .workout {
                page = .summary
            } else if status == .idle && page == .summary {
                page = .tabs
                tab = 1
            }
        }
    }

    /// Like the Android MainScreen.enterWorkout: needs a connection first,
    /// finishes a stale workout, then starts and opens the workout page.
    private func enterWorkout() {
        if controller.state.phase != .ready && workout.stats.status == .idle {
            showToast(L("toast_connect_first"))
            page = .tabs
            tab = 0
            return
        }
        if workout.stats.status == .finished {
            workout.reset()
        }
        if workout.stats.status == .idle {
            workout.start()
        }
        page = .workout
    }

    private func showToast(_ message: String) {
        toastWorkItem?.cancel()
        withAnimation { toast = message }
        let item = DispatchWorkItem { withAnimation { toast = nil } }
        toastWorkItem = item
        DispatchQueue.main.asyncAfter(deadline: .now() + 2.0, execute: item)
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
