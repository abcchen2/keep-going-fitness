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
    // Target from a quick start or the Sport banner; shown on the workout
    // page (target time under the timer, cadence target bar).
    @State private var targetMinutes = 0
    @State private var targetRpm = 60
    @State private var homeAutoScanned = false
    @State private var toast: String? = nil
    @State private var toastWorkItem: DispatchWorkItem? = nil

    private enum Page { case tabs, workout, summary, advanced }

    var body: some View {
        // Today's calories: finished records from today plus the live session.
        let todayStartMs = Int64(Calendar.current.startOfDay(for: Date()).timeIntervalSince1970 * 1000)
        let sessionActive = workout.stats.status == .running || workout.stats.status == .paused || workout.stats.status == .autoPaused
        let todayKcal = workout.history.filter { $0.startedAt >= todayStartMs }.reduce(0.0) { $0 + $1.calories }
            + (sessionActive ? workout.stats.calories : 0)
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
                            state: controller.state,
                            todayKcal: todayKcal,
                            running: workout.stats.status == .running || workout.stats.status == .autoPaused,
                            runningTime: Format.duration(workout.stats.activeSec),
                            targetMinutes: targetMinutes,
                            onTargetChange: { targetMinutes = $0 },
                            onFreeRide: { enterWorkout() },
                            onGoHome: { tab = 0 },
                            onOpenSettings: { tab = 2 }
                        )
                        .tabItem { Label(L("nav_sport"), systemImage: "bolt") }
                        .tag(1)
                        MeTab(onOpenAdvanced: { page = .advanced })
                            .tabItem { Label(L("nav_me"), systemImage: "person") }
                            .tag(2)
                    }
                case .workout:
                    WorkoutScreen(
                        targetMinutes: targetMinutes,
                        targetRpm: targetRpm,
                        onTargetRpmChange: { targetRpm = $0 }
                    )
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
