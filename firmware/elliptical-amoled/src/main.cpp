#include <Arduino.h>
#include <Preferences.h>
#include <Wire.h>

#include "ble.h"
#include "board.h"
#include "calorie_model.h"
#include "display.h"
#include "history.h"
#include "power.h"
#include "session_counter.h"
#include "text.h"
#include "touch.h"
#include "ui.h"
#include "workout_clock.h"

namespace {
constexpr uint32_t kStaleDataMs = 5000;
// The last heart rate stays on screen this long without a new valid reading (contact lost, a
// dropped reading); a single 0 from the grips no longer blanks it.
constexpr uint32_t kHeartRateHoldMs = 3000;
constexpr uint32_t kAutoPauseIdleMs = 5000;           // stop pedaling -> pause
constexpr uint32_t kAutoEndMs = 10UL * 60UL * 1000UL;  // paused or disconnected for 10 min -> end and save
constexpr uint32_t kTickIntervalMs = 1000;
constexpr uint32_t kMaxTickDeltaMs = 2000;
constexpr uint32_t kHoldShowMs = 1000;  // long press becomes visible after 1 s
constexpr uint32_t kHoldEndMs = 3000;   // and ends the workout at 3 s
constexpr uint32_t kHintMs = 5000;
constexpr uint32_t kLowBatteryToastMs = 3000;
constexpr int kLowBatteryToastPercent = 10;
constexpr int kTapSlop = 14;

Display display;
Touch touch;
Power power;
bool displayReady = false;

// ----- Screens --------------------------------------------------------------------------------
enum class AppScreen : uint8_t { Scan, Others, History, Detail, Detail2, DeleteConfirm, Done };
AppScreen app = AppScreen::Scan;
AppScreen deleteReturn = AppScreen::Detail;

// Scan / connect
DeviceView connectTarget;
String connectAddress;
bool connectFailed = false;
bool connectCanceled = false;
bool connectAttempt = false;  // a connection attempt is pending or running
int othersIndex[BleState::kMaxDevices];
int othersCount = 0;
int othersScroll = 0;

// History
// The list keeps only a window of records in RAM; it follows the scroll position.
constexpr int kHistoryWindow = 16;
WorkoutRecord historyWindow[kHistoryWindow];
int historyWindowFirst = 0;
int historyWindowLoaded = 0;
int historyCount = 0;
HistoryLoad historyLoad = HistoryLoad::Loading;
bool historyLoadPending = false;
bool resumeScanAfterHistory = false;
int historyScroll = 0;
int selectedRecord = -1;  // newest-first index of the record shown in the detail pages
WorkoutRecord selectedRecordData;
bool deleteFailed = false;

// Workout
DoneView doneView;
SessionCounter machineDistance, machineCalories;
float formulaDistanceKm = 0.0f;
float formulaCaloriesKcal = 0.0f;
bool wasInSession = false;
bool workoutActive = false;
bool workoutPaused = false;      // paused by tapping the time
bool workoutAutoPaused = false;  // paused because pedaling stopped or the link dropped
bool pauseNeedsStop = false;     // after a manual pause, pedaling resumes only after it stopped once
bool autoStartSuppressed = false;
bool wasReconnecting = false;
uint32_t workoutStartedMs = 0;
uint32_t workoutElapsedBaseMs = 0;
uint32_t pausedSinceMs = 0;
uint32_t reconnectSinceMs = 0;
uint32_t idleMs = 0;
uint32_t lastTickMs = 0;
uint64_t startedAtMs = 0;
struct SessionAverages {
  uint64_t rpmWeighted = 0, resistanceWeighted = 0, pedalMs = 0;
  uint64_t heartWeighted = 0, heartMs = 0;
  int16_t maxHeart = -1;
};
SessionAverages averages;

// Overlays
bool holding = false;
float holdProgress = 0;
uint32_t hintUntilMs = 0;
bool hintChecked = false;
uint32_t lowBatteryUntilMs = 0;
bool lowBatteryLatched = false;

// Touch gesture
struct Gesture {
  bool down = false;
  int startX = 0, startY = 0, x = 0, y = 0;
  uint32_t startMs = 0;
  bool moved = false;
  bool timeHold = false;
  bool consumed = false;
  int scrollStart = 0;
  UiScreen screen = UiScreen::Scan;
};
Gesture gesture;

int batteryPercent = -1;
uint32_t lastBatteryMs = 0;
uint32_t lastDrawMs = 0;
uint32_t lastDataLogMs = 0;
bool bootPressed = false;
uint32_t bootPressedAt = 0;

// ----- Workout bookkeeping -------------------------------------------------------------------
bool inWorkoutSession() {
  return ble.state.connected || ble.state.reconnecting;
}

bool hasWorkoutData() {
  return workoutActive || workoutPaused || workoutAutoPaused || workoutElapsedBaseMs > 0;
}

long elapsedSeconds() {
  const uint32_t elapsedMs = workoutElapsedBaseMs + (workoutActive ? millis() - workoutStartedMs : 0);
  return static_cast<long>(elapsedMs / 1000);
}

int activeResistance() {
  const uint32_t now = millis();
  if (ble.state.resistanceCommandAtMs && now - ble.state.resistanceCommandAtMs < 2500) {
    return ble.state.targetResistance;
  }
  return ble.state.reportedResistance >= 0 ? ble.state.reportedResistance : ble.state.targetResistance;
}

bool isRpmFresh(uint32_t now) {
  return ble.state.connected && ble.state.latest.rpm > 0 && ble.state.rpmUpdatedAtMs != 0 &&
         (now - ble.state.rpmUpdatedAtMs <= kStaleDataMs);
}

int freshHeartRate(uint32_t now) {
  const int heart = ble.state.latest.heartRateBpm;
  if (heart <= 0 || ble.state.heartRateUpdatedAtMs == 0 || now - ble.state.heartRateUpdatedAtMs > kHeartRateHoldMs) {
    return -1;
  }
  return heart;
}

float currentDistanceKm() {
  if (machineDistance.moved) return machineDistance.total;
  if (hasWorkoutData() || formulaDistanceKm > 0.0f) return formulaDistanceKm;
  return -1.0f;
}

float currentCaloriesExact() {
  if (machineCalories.moved) return machineCalories.total;
  if (hasWorkoutData() || formulaCaloriesKcal > 0.0f) return formulaCaloriesKcal;
  return -1.0f;
}

int currentCaloriesKcal() {
  const float exact = currentCaloriesExact();
  return exact < 0.0f ? -1 : static_cast<int>(exact + 0.5f);
}

void observeMachineCounters(uint32_t now) {
  const bool counting = workoutActive && ble.state.connected;
  machineDistance.observe(ble.state.latest.distanceKm, counting, 0.015f, now);
  machineCalories.observe(ble.state.latest.caloriesKcal, counting, 0.5f, now);
}

void commitStartOrResume() {
  const uint32_t now = millis();
  observeMachineCounters(now);
  if (!workoutActive) {
    if (!workoutPaused && !workoutAutoPaused && workoutElapsedBaseMs == 0) startedAtMs = workoutUtcMillis();
    workoutStartedMs = now;
    lastTickMs = now;
  }
  idleMs = 0;
  workoutActive = true;
  workoutPaused = false;
  workoutAutoPaused = false;
  pauseNeedsStop = false;
  Serial.println("[WORKOUT] start/resume");
}

void commitPause(bool automatic) {
  if (workoutActive) {
    workoutElapsedBaseMs += millis() - workoutStartedMs;
    workoutActive = false;
  }
  pausedSinceMs = millis();
  if (automatic) {
    workoutAutoPaused = true;
    workoutPaused = false;
    Serial.println("[WORKOUT] auto-pause");
  } else {
    workoutPaused = true;
    workoutAutoPaused = false;
    pauseNeedsStop = true;
    Serial.println("[WORKOUT] pause");
  }
}

void resetWorkoutData() {
  workoutActive = false;
  workoutPaused = false;
  workoutAutoPaused = false;
  pauseNeedsStop = false;
  workoutElapsedBaseMs = 0;
  idleMs = 0;
  formulaDistanceKm = 0.0f;
  formulaCaloriesKcal = 0.0f;
  machineDistance = {};
  machineCalories = {};
  averages = {};
  startedAtMs = 0;
}

SaveResult finishWorkout() {
  const long seconds = elapsedSeconds();
  SaveResult result = SaveResult::TooShort;
  if (hasWorkoutData() && seconds >= 30) {
    WorkoutRecord record{};
    record.startedAtMs = startedAtMs;
    record.seconds = static_cast<uint32_t>(seconds);
    record.distanceM = max(0.0f, currentDistanceKm()) * 1000.0f;
    record.caloriesKcal = max(0.0f, currentCaloriesExact());
    if (averages.pedalMs) {
      record.avgRpm = static_cast<float>(static_cast<double>(averages.rpmWeighted) / averages.pedalMs);
      record.avgResistance = static_cast<float>(static_cast<double>(averages.resistanceWeighted) / averages.pedalMs);
    }
    if (averages.heartMs) {
      // Only the time with a heart-rate reading counts towards the average.
      record.avgHeartRate = static_cast<int16_t>((averages.heartWeighted + averages.heartMs / 2) / averages.heartMs);
      record.maxHeartRate = averages.maxHeart;
    }
    const bool ok = saveWorkout(record);
    result = ok ? SaveResult::Saved : SaveResult::Failed;
    Serial.println(ok ? "[HISTORY] saved (send H for CSV or J for JSON)" : "[HISTORY] save failed");
  }
  autoStartSuppressed = true;
  resetWorkoutData();
  return result;
}

// Ends the session. With workout data the summary screen follows; otherwise back to scanning.
void endWorkout() {
  holding = false;
  const bool hadWorkout = hasWorkoutData();
  doneView.elapsedSeconds = elapsedSeconds();
  doneView.distanceKm = currentDistanceKm();
  doneView.caloriesKcal = currentCaloriesKcal();
  if (ble.state.connected) ble.stopWorkout();
  doneView.saved = finishWorkout();
  ble.disconnect(!hadWorkout);
  app = hadWorkout ? AppScreen::Done : AppScreen::Scan;
  Serial.println("[WORKOUT] ended");
}

void togglePause() {
  if (!ble.state.connected) return;
  hintUntilMs = 0;
  if (workoutActive) {
    ble.pauseWorkout();
    commitPause(false);
  } else {
    ble.startWorkout();
    commitStartOrResume();
  }
}

void tickWorkout() {
  const uint32_t now = millis();
  if (!lastTickMs) {
    lastTickMs = now;
    return;
  }
  if (now - lastTickMs < kTickIntervalMs) return;
  const uint32_t dt = min(now - lastTickMs, kMaxTickDeltaMs);
  lastTickMs = now;

  if (!inWorkoutSession()) return;

  observeMachineCounters(now);
  const bool rpmFresh = isRpmFresh(now);
  const int rpm = rpmFresh ? ble.state.latest.rpm : 0;

  if (ble.state.reconnecting) {
    if (workoutActive) commitPause(true);  // the clock stops while disconnected
    return;
  }

  if (!hasWorkoutData()) {
    if (!rpmFresh) {
      autoStartSuppressed = false;
    } else if (!autoStartSuppressed && ble.state.connected) {
      ble.startWorkout();
      commitStartOrResume();
    }
    return;
  }

  if (workoutPaused) {
    // Manual pause: pedaling continues the workout, but only after the pedals stopped once.
    if (!rpmFresh) {
      pauseNeedsStop = false;
    } else if (!pauseNeedsStop && ble.state.connected) {
      ble.startWorkout();
      commitStartOrResume();
    }
    return;
  }

  if (workoutAutoPaused) {
    if (rpmFresh && ble.state.connected) {
      ble.startWorkout();
      commitStartOrResume();
    }
    return;
  }

  if (workoutActive && ble.state.connected) {
    const float sec = dt / 1000.0f;
    const int resistance = activeResistance();
    if (rpmFresh) {
      averages.rpmWeighted += static_cast<uint64_t>(rpm) * dt;
      averages.resistanceWeighted += static_cast<uint64_t>(resistance) * dt;
      averages.pedalMs += dt;
    }
    const int heart = freshHeartRate(now);
    if (heart > 0) {
      averages.heartWeighted += static_cast<uint64_t>(heart) * dt;
      averages.heartMs += dt;
      if (heart > averages.maxHeart) averages.maxHeart = static_cast<int16_t>(heart);
    }
    formulaDistanceKm += calorie_model::speedKmh(static_cast<float>(rpm), ble.state.machineType) / 3600.0f * sec;
    formulaCaloriesKcal += calorie_model::kcalPerSecond(static_cast<float>(rpm), resistance,
                                                        ble.state.maxResistance) * sec;
    idleMs = rpmFresh ? 0 : (idleMs + dt);
    if (idleMs >= kAutoPauseIdleMs) {
      ble.pauseWorkout();
      commitPause(true);
    }
  }
}

void checkAutoEnd() {
  if (!inWorkoutSession()) return;
  const uint32_t now = millis();
  if (ble.state.reconnecting) {
    if (workoutActive) commitPause(true);  // stop clock immediately on link drop
    if (!wasReconnecting) reconnectSinceMs = now;
    wasReconnecting = true;
    if (now - reconnectSinceMs >= kAutoEndMs) {
      Serial.println("[WORKOUT] no reconnect for 10 minutes");
      endWorkout();
    }
    return;
  }
  if (wasReconnecting) {
    wasReconnecting = false;
    pausedSinceMs = now;  // the pause timer restarts once the link is back
  }
  if ((workoutPaused || workoutAutoPaused) && now - pausedSinceMs >= kAutoEndMs) {
    Serial.println("[WORKOUT] paused for 10 minutes");
    endWorkout();
  }
}

// ----- History ----------------------------------------------------------------------------------
void openHistory() {
  if (ble.state.scanning) {
    ble.stopScan();
    resumeScanAfterHistory = true;
  }
  historyLoad = HistoryLoad::Loading;
  historyLoadPending = true;
  historyScroll = 0;
  app = AppScreen::History;
}

// Makes sure the rows on screen are in the record window; reloads it around them if not.
bool ensureHistoryWindow() {
  const int firstVisible = max(0, historyScroll / kListRowPitch);
  const int lastVisible = min(historyCount - 1, (historyScroll + kListHeight) / kListRowPitch);
  if (historyCount == 0 ||
      (firstVisible >= historyWindowFirst && lastVisible < historyWindowFirst + historyWindowLoaded)) {
    return true;
  }
  // Leave a few rows above the visible ones so a small scroll back up needs no read.
  const int first = max(0, min(firstVisible - 4, historyCount - kHistoryWindow));
  int got = 0;
  if (!loadWorkouts(first, historyWindow, kHistoryWindow, got)) {
    historyWindowLoaded = 0;
    return false;
  }
  historyWindowFirst = first;
  historyWindowLoaded = got;
  return true;
}

void loadHistory() {
  historyLoadPending = false;
  historyWindowLoaded = 0;
  historyCount = workoutCount();
  if (historyCount < 0) {
    historyCount = 0;
    historyLoad = HistoryLoad::Failed;
    return;
  }
  historyScroll = constrain(historyScroll, 0, uiListMaxScroll(historyCount));
  historyLoad = ensureHistoryWindow() ? HistoryLoad::Ready : HistoryLoad::Failed;
}

// Copies list row `row` into selectedRecordData (from the window, or read on its own).
bool selectHistoryRecord(int row) {
  if (row < 0 || row >= historyCount) return false;
  const int slot = row - historyWindowFirst;
  if (slot >= 0 && slot < historyWindowLoaded) {
    selectedRecordData = historyWindow[slot];
  } else {
    int got = 0;
    if (!loadWorkouts(row, &selectedRecordData, 1, got) || got != 1) return false;
  }
  selectedRecord = row;
  return true;
}

void closeHistory() {
  app = AppScreen::Scan;
  if (resumeScanAfterHistory) {
    resumeScanAfterHistory = false;
    connectFailed = false;
    ble.startScan();
  }
}

// ----- Views ------------------------------------------------------------------------------------
DeviceView deviceView(const ScannedDevice& device) {
  DeviceView view;
  view.name = device.name;
  view.rssi = device.rssi;
  view.signalLevel = device.signalLevel;
  view.preferred = device.preferred;
  return view;
}

ScanView buildScanView() {
  ScanView view;
  view.spinnerDeg = fmodf(millis() * 0.24f, 360.0f);
  view.deviceCount = min(ble.state.deviceCount, ScanView::kMaxDevices);
  int preferredCount = 0;
  for (int i = 0; i < view.deviceCount; ++i) {
    view.devices[i] = deviceView(ble.state.devices[i]);
    if (view.devices[i].preferred) ++preferredCount;
  }
  if (ble.state.connecting && !ble.state.reconnecting) {
    view.mode = ScanMode::Connecting;
  } else if (connectFailed) {
    view.mode = ScanMode::ConnectFail;
  } else if (ble.state.status == "蓝牙不可用") {
    view.mode = ScanMode::Unavailable;
  } else if (ble.state.scanning) {
    view.mode = ScanMode::Scanning;
  } else if (!ble.state.scanStoppedByUser && preferredCount == 0) {
    view.mode = ScanMode::Empty;
  } else {
    view.mode = ScanMode::Stopped;
  }
  view.target = connectTarget;
  return view;
}

// Devices that are not among the two elliptical cards on the scan page.
void buildOthers() {
  othersCount = 0;
  int preferredShown = 0;
  for (int i = 0; i < ble.state.deviceCount; ++i) {
    if (ble.state.devices[i].preferred && preferredShown < 2) {
      ++preferredShown;
      continue;
    }
    othersIndex[othersCount++] = i;
  }
}

int preferredBleIndex(int slot) {
  int seen = 0;
  for (int i = 0; i < ble.state.deviceCount; ++i) {
    if (!ble.state.devices[i].preferred) continue;
    if (seen++ == slot) return i;
  }
  return -1;
}

WorkoutView buildWorkoutView() {
  const uint32_t now = millis();
  const bool rpmFresh = isRpmFresh(now);
  const int liveRpm = rpmFresh ? ble.state.latest.rpm : 0;
  const bool hasAnyData = ble.state.lastDataMs != 0;
  const bool hasRpmData = hasAnyData && ble.state.latest.rpm >= 0;

  WorkoutView view;
  view.active = workoutActive;
  view.paused = workoutPaused || workoutAutoPaused;
  view.reconnecting = ble.state.reconnecting;
  view.holding = holding;
  view.holdProgress = holdProgress;
  view.batteryPercent = batteryPercent;
  view.elapsedSeconds = elapsedSeconds();
  view.resistance = activeResistance();
  view.minResistance = ble.state.minResistance;
  view.maxResistance = ble.state.maxResistance;
  view.canSetResistance = ble.state.canSetResistance && ble.state.connected;
  view.rpm = hasRpmData ? liveRpm : -1;
  if (rpmFresh && ble.state.latest.speedKmh >= 0.0f) {
    view.speedKmh = ble.state.latest.speedKmh;
  } else if (hasRpmData) {
    view.speedKmh = (workoutActive || rpmFresh)
                        ? calorie_model::speedKmh(static_cast<float>(liveRpm), ble.state.machineType)
                        : 0.0f;
  } else {
    view.speedKmh = hasAnyData ? ble.state.latest.speedKmh : -1.0f;
  }
  view.heartRate = freshHeartRate(now);
  view.distanceKm = currentDistanceKm();
  view.caloriesKcal = currentCaloriesKcal();
  if (rpmFresh && ble.state.latest.powerWatt >= 0) {
    view.powerWatt = ble.state.latest.powerWatt;
  } else if (rpmFresh) {
    view.powerWatt = calorie_model::estimatePowerWatt(static_cast<float>(liveRpm), view.resistance,
                                                      ble.state.maxResistance, ble.state.machineType,
                                                      ble.state.subType);
  } else if (hasRpmData) {
    view.powerWatt = 0;
  } else {
    view.powerWatt = hasAnyData ? ble.state.latest.powerWatt : -1;
  }

  const String& error = ble.state.lastError;
  if (error.length()) {
    view.toast = WorkoutToast::Error;
    view.toastText = ble.state.lastErrorIsResistance
                         ? "阻力设置失败，已恢复为 " + String(view.resistance) + " 级"
                         : error;
  } else if (lowBatteryUntilMs && static_cast<int32_t>(lowBatteryUntilMs - now) > 0) {
    view.toast = WorkoutToast::Error;
    view.toastText = "电量低，请及时充电";
  } else if (hintUntilMs && static_cast<int32_t>(hintUntilMs - now) > 0) {
    view.toast = WorkoutToast::Hint;
    view.toastText = "点时间暂停，长按 3 秒结束";
  }
  return view;
}

DetailView buildDetailView() {
  DetailView view;
  if (selectedRecord >= 0 && selectedRecord < historyCount) view.record = selectedRecordData;
  view.nowUtcMs = workoutUtcMillis();
  view.deleteFailed = deleteFailed;
  return view;
}

UiScreen currentScreen() {
  if (app == AppScreen::Done) return UiScreen::Done;
  if (inWorkoutSession()) return ble.state.reconnecting ? UiScreen::WorkoutDisconnected : UiScreen::Workout;
  switch (app) {
    case AppScreen::Others: return UiScreen::Others;
    case AppScreen::History: return UiScreen::History;
    case AppScreen::Detail: return UiScreen::Detail;
    case AppScreen::Detail2: return UiScreen::Detail2;
    case AppScreen::DeleteConfirm: return UiScreen::DeleteConfirm;
    default: return UiScreen::Scan;
  }
}

void draw() {
  if (!displayReady) return;
  Arduino_GFX& gfx = display.canvas();
  switch (currentScreen()) {
    case UiScreen::Workout:
    case UiScreen::WorkoutDisconnected:
      uiDrawWorkout(gfx, buildWorkoutView());
      break;
    case UiScreen::Done:
      uiDrawDone(gfx, doneView);
      break;
    case UiScreen::Others: {
      buildOthers();
      OthersView view;
      view.deviceCount = othersCount;
      for (int i = 0; i < othersCount; ++i) view.devices[i] = deviceView(ble.state.devices[othersIndex[i]]);
      view.scroll = othersScroll = constrain(othersScroll, 0, uiListMaxScroll(othersCount));
      uiDrawOthers(gfx, view);
      break;
    }
    case UiScreen::History: {
      if (historyLoad == HistoryLoad::Ready && !ensureHistoryWindow()) historyLoad = HistoryLoad::Failed;
      HistoryView view;
      view.load = historyLoad;
      view.records = historyWindow;
      view.first = historyWindowFirst;
      view.loaded = historyWindowLoaded;
      view.count = historyCount;
      view.scroll = historyScroll;
      view.nowUtcMs = workoutUtcMillis();
      view.spinnerDeg = fmodf(millis() * 0.36f, 360.0f);
      uiDrawHistory(gfx, view);
      break;
    }
    case UiScreen::Detail:
      uiDrawDetail(gfx, buildDetailView());
      break;
    case UiScreen::Detail2:
      uiDrawDetail2(gfx, buildDetailView());
      break;
    case UiScreen::DeleteConfirm:
      uiDrawDeleteConfirm(gfx, buildDetailView());
      break;
    case UiScreen::Scan:
      uiDrawScan(gfx, buildScanView());
      break;
  }
  display.flush();
}

// ----- Input --------------------------------------------------------------------------------------
void connectTo(int bleIndex) {
  if (bleIndex < 0 || bleIndex >= ble.state.deviceCount) return;
  connectTarget = deviceView(ble.state.devices[bleIndex]);
  connectAddress = ble.state.devices[bleIndex].address;
  connectFailed = false;
  connectCanceled = false;
  app = AppScreen::Scan;
  connectAttempt = ble.connectToDevice(bleIndex);
}

void changeResistance(int delta) {
  hintUntilMs = 0;
  if (!ble.state.connected) return;
  const int target = activeResistance() + delta;
  if (target >= ble.state.minResistance && target <= ble.state.maxResistance) ble.setResistance(target);
}

int* scrollFor(UiScreen screen) {
  if (screen == UiScreen::History && historyLoad == HistoryLoad::Ready) return &historyScroll;
  if (screen == UiScreen::Others) return &othersScroll;
  return nullptr;
}

int listCountFor(UiScreen screen) {
  if (screen == UiScreen::History) {
    if (historyLoad == HistoryLoad::Failed) return -1;
    return historyLoad == HistoryLoad::Ready ? historyCount : 0;
  }
  if (screen == UiScreen::Others) {
    buildOthers();
    return othersCount;
  }
  return 0;
}

void handleTap(UiScreen screen, int x, int y) {
  const ScanView scan = buildScanView();
  int* scroll = scrollFor(screen);
  int row = -1;
  const UiAction action = uiHitTest(screen, &scan, scroll ? *scroll : 0, listCountFor(screen), x, y, &row);
  switch (screen) {
    case UiScreen::Scan:
      switch (action) {
        case UiAction::Card0: connectTo(preferredBleIndex(0)); break;
        case UiAction::Card1: connectTo(preferredBleIndex(1)); break;
        case UiAction::OpenOthers:
          buildOthers();
          if (othersCount > 0) {
            othersScroll = 0;
            app = AppScreen::Others;
          }
          break;
        case UiAction::ToggleScan:
          connectFailed = false;
          if (ble.state.scanning) ble.stopScan();
          else ble.startScan();
          break;
        case UiAction::OpenHistory: openHistory(); break;
        case UiAction::CancelConnect:
          connectCanceled = true;
          ble.cancelConnect();
          break;
        case UiAction::RetryConnect: {
          connectFailed = false;
          int index = -1;
          for (int i = 0; i < ble.state.deviceCount; ++i) {
            if (ble.state.devices[i].address == connectAddress) index = i;
          }
          if (index >= 0) connectTo(index);
          else ble.startScan();
          break;
        }
        case UiAction::Back: connectFailed = false; break;
        default: break;
      }
      break;
    case UiScreen::Others:
      if (action == UiAction::Back) app = AppScreen::Scan;
      else if (action == UiAction::ListRow && row >= 0 && row < othersCount) connectTo(othersIndex[row]);
      break;
    case UiScreen::History:
      if (action == UiAction::Back) {
        closeHistory();
      } else if (action == UiAction::Retry) {
        historyLoad = HistoryLoad::Loading;
        historyLoadPending = true;
      } else if (action == UiAction::ListRow && selectHistoryRecord(row)) {
        app = AppScreen::Detail;
      }
      break;
    case UiScreen::Detail:
    case UiScreen::Detail2:
      if (action == UiAction::Back) app = AppScreen::History;
      else if (action == UiAction::NextPage) app = AppScreen::Detail2;
      else if (action == UiAction::PrevPage) app = AppScreen::Detail;
      else if (action == UiAction::Delete) {
        deleteReturn = app;
        deleteFailed = false;
        app = AppScreen::DeleteConfirm;
      }
      break;
    case UiScreen::DeleteConfirm:
      if (action == UiAction::CancelDelete) {
        deleteFailed = false;
        app = deleteReturn;
      } else if (action == UiAction::ConfirmDelete) {
        if (selectedRecord >= 0 && selectedRecord < historyCount &&
            deleteWorkout(selectedRecord, selectedRecordData)) {
          Serial.println("[HISTORY] record deleted");
          deleteFailed = false;
          selectedRecord = -1;
          loadHistory();
          app = AppScreen::History;
        } else {
          Serial.println("[HISTORY] delete failed");
          deleteFailed = true;
        }
      }
      break;
    case UiScreen::Workout:
      if (action == UiAction::Decrease) changeResistance(-1);
      else if (action == UiAction::Increase) changeResistance(1);
      break;
    case UiScreen::WorkoutDisconnected:
      if (action == UiAction::EndWorkout) endWorkout();
      break;
    case UiScreen::Done:
      if (action == UiAction::Finish) {
        app = AppScreen::Scan;
        connectFailed = false;
        ble.startScan();
      }
      break;
  }
}

// Returns true when the screen should be redrawn right away.
bool handleTouch() {
  TouchPoint point;
  const bool down = touch.read(point);
  const uint32_t now = millis();

  if (down && !gesture.down) {
    gesture = Gesture{};
    gesture.down = true;
    gesture.startX = gesture.x = point.x;
    gesture.startY = gesture.y = point.y;
    gesture.startMs = now;
    gesture.screen = currentScreen();
    if (int* scroll = scrollFor(gesture.screen)) gesture.scrollStart = *scroll;
    gesture.timeHold = gesture.screen == UiScreen::Workout && ble.state.connected && uiInTimeArea(point.x, point.y);
    Serial.printf("[TOUCH] down %d,%d\n", point.x, point.y);
    return false;
  }

  if (down && gesture.down) {
    gesture.x = point.x;
    gesture.y = point.y;
    if (abs(gesture.x - gesture.startX) > kTapSlop || abs(gesture.y - gesture.startY) > kTapSlop) gesture.moved = true;
    if (int* scroll = scrollFor(gesture.screen)) {
      if (gesture.moved && gesture.screen == currentScreen()) {
        const int count = listCountFor(gesture.screen);
        *scroll = constrain(gesture.scrollStart - (gesture.y - gesture.startY), 0, uiListMaxScroll(count));
        return true;
      }
    }
    if (gesture.timeHold && !gesture.consumed) {
      const bool outsideTimeHold = gesture.x < 93 || gesture.x > 373 || gesture.y < 40 || gesture.y > 170 ||
                                   abs(gesture.x - gesture.startX) > 36 || abs(gesture.y - gesture.startY) > 36;
      if (outsideTimeHold || currentScreen() != UiScreen::Workout) {
        gesture.timeHold = false;
        holding = false;
        return true;
      }
      const uint32_t held = now - gesture.startMs;
      if (held >= kHoldEndMs) {
        gesture.consumed = true;
        holding = false;
        endWorkout();
        return true;
      }
      if (held >= kHoldShowMs) {
        holding = true;
        hintUntilMs = 0;
        holdProgress = static_cast<float>(held - kHoldShowMs) / (kHoldEndMs - kHoldShowMs);
        return true;
      }
    }
    return false;
  }

  if (!down && gesture.down) {
    gesture.down = false;
    holding = false;
    if (gesture.consumed) return true;
    const uint32_t held = now - gesture.startMs;
    if (gesture.timeHold) {
      if (!gesture.moved && held < kHoldShowMs) togglePause();
      return true;  // released after 1 s: the long press is cancelled and the workout continues
    }
    if (gesture.screen == currentScreen()) {
      if (!gesture.moved) {
        handleTap(gesture.screen, gesture.startX, gesture.startY);
      } else {
        const int dx = gesture.x - gesture.startX;
        const int dy = gesture.y - gesture.startY;
        if (!scrollFor(gesture.screen) && abs(dy) >= 40 && abs(dy) > abs(dx)) {
          if (gesture.screen == UiScreen::Detail && dy < 0) app = AppScreen::Detail2;
          else if (gesture.screen == UiScreen::Detail2 && dy > 0) app = AppScreen::Detail;
        } else if (dx >= 70 && abs(dx) > abs(dy) * 2) {
          if (gesture.screen == UiScreen::Others) app = AppScreen::Scan;
          else if (gesture.screen == UiScreen::History) closeHistory();
          else if (gesture.screen == UiScreen::Detail || gesture.screen == UiScreen::Detail2) {
            app = AppScreen::History;
          } else if (gesture.screen == UiScreen::DeleteConfirm) {
            deleteFailed = false;
            app = deleteReturn;
          }
        }
      }
    }
    return true;
  }
  return false;
}

void handleBootButton() {
  const bool low = digitalRead(board::kBootButton) == LOW;
  if (low && !bootPressed) {
    bootPressed = true;
    bootPressedAt = millis();
    return;
  }
  if (low || !bootPressed) return;

  const uint32_t held = millis() - bootPressedAt;
  bootPressed = false;
  if (held >= 2000) {
    if (inWorkoutSession()) {
      endWorkout();
    } else {
      connectFailed = false;
      resumeScanAfterHistory = false;
      app = AppScreen::Scan;
      ble.startScan();
    }
  } else if (held >= 50) {
    togglePause();
  }
}

void updateOverlays() {
  const uint32_t now = millis();
  if (hintUntilMs && static_cast<int32_t>(hintUntilMs - now) <= 0) hintUntilMs = 0;
  if (lowBatteryUntilMs && static_cast<int32_t>(lowBatteryUntilMs - now) <= 0) lowBatteryUntilMs = 0;
  const bool onWorkout = currentScreen() == UiScreen::Workout;
  if (onWorkout && !hintChecked && ble.state.connected) {
    hintChecked = true;
    Preferences prefs;
    if (prefs.begin("ui")) {
      if (!prefs.getBool("hintShown", false)) {
        hintUntilMs = now + kHintMs;
        prefs.putBool("hintShown", true);
      }
      prefs.end();
    }
  }
  if (batteryPercent > kLowBatteryToastPercent + 2) lowBatteryLatched = false;
  if (onWorkout && !lowBatteryLatched && batteryPercent >= 0 && batteryPercent <= kLowBatteryToastPercent) {
    lowBatteryLatched = true;
    lowBatteryUntilMs = now + kLowBatteryToastMs;
  }
}

void logWorkoutData() {
  const uint32_t now = millis();
  if (!workoutActive || !ble.state.lastDataMs || now - ble.state.lastDataMs > kStaleDataMs ||
      now - lastDataLogMs < 1000) {
    return;
  }
  lastDataLogMs = now;
  const bool rpmFresh = isRpmFresh(now);
  const int liveRpm = rpmFresh ? ble.state.latest.rpm : 0;
  const float speed = (rpmFresh && ble.state.latest.speedKmh >= 0.0f)
                          ? ble.state.latest.speedKmh
                          : calorie_model::speedKmh(static_cast<float>(liveRpm), ble.state.machineType);
  const int res = activeResistance();
  const int powerW = (rpmFresh && ble.state.latest.powerWatt >= 0)
                         ? ble.state.latest.powerWatt
                         : calorie_model::estimatePowerWatt(
                               static_cast<float>(liveRpm), res, ble.state.maxResistance,
                               ble.state.machineType, ble.state.subType);
  Serial.printf("[CSV] %lu,%ld,%d,%.1f,%.3f,%d,%d,%d,%d\n",
                static_cast<unsigned long>(now), elapsedSeconds(), liveRpm, speed,
                max(0.0f, currentDistanceKm()), max(0, currentCaloriesKcal()), powerW, res, freshHeartRate(now));
}

uint32_t drawInterval() {
  if (gesture.down || holding) return 30;
  switch (currentScreen()) {
    case UiScreen::Scan:
      return (ble.state.scanning || ble.state.connecting) ? 50 : 250;
    case UiScreen::History:
      return historyLoad == HistoryLoad::Loading ? 50 : 500;
    case UiScreen::Workout:
    case UiScreen::WorkoutDisconnected:
      return 250;
    default:
      return 500;
  }
}
}  // namespace

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("[BOOT] Elliptical AMOLED firmware");

  Wire.begin(board::kI2cSda, board::kI2cScl);
  Wire.setTimeOut(50);
  initWorkoutClock();
  power.begin();
  batteryPercent = power.batteryPercent();
  displayReady = display.begin();
  touch.begin();
  pinMode(board::kBootButton, INPUT_PULLUP);
  // Mounts the history partition (formats it on the very first boot) and moves old NVS records.
  historyBegin();
  ble.begin();
  ble.startScan();
  draw();
}

void loop() {
  ble.loop();
  const uint32_t now = millis();
  if (ble.state.connected) observeMachineCounters(now);
  tickWorkout();
  checkAutoEnd();

  if (ble.state.connecting && !ble.state.reconnecting) {
    connectAttempt = true;
    if (!connectTarget.name.length() && ble.state.deviceCount > 0) {
      connectTarget = deviceView(ble.state.devices[0]);  // auto-connect to the only device found
      connectAddress = ble.state.devices[0].address;
    }
  }
  // A connection attempt that ended without a link and without the user cancelling it.
  if (connectAttempt && !ble.state.connecting) {
    if (!ble.state.connected && !ble.state.reconnecting) connectFailed = !connectCanceled;
    connectAttempt = false;
    connectCanceled = false;
  }
  if (!ble.state.connecting && !connectFailed && !inWorkoutSession()) connectTarget = DeviceView{};

  const bool inSession = inWorkoutSession();
  if (inSession != wasInSession) {
    wasInSession = inSession;
    holding = false;
    if (!inSession) {
      // The link is gone (ended by the user or after 10 minutes of reconnecting).
      if (hasWorkoutData()) {
        doneView.elapsedSeconds = elapsedSeconds();
        doneView.distanceKm = currentDistanceKm();
        doneView.caloriesKcal = currentCaloriesKcal();
        doneView.saved = finishWorkout();
        app = AppScreen::Done;
      } else {
        finishWorkout();
      }
      autoStartSuppressed = false;
      wasReconnecting = false;
    } else {
      autoStartSuppressed = false;
      connectFailed = false;
      if (app != AppScreen::Done) app = AppScreen::Scan;
      Serial.println("[WORKOUT] connected; pedal or tap the time to start");
    }
  }

  while (Serial.available()) {
    const char input = Serial.read();
    if (input == 'H') {
      printWorkoutHistory();
    } else if (input == 'J') {
      printWorkoutHistoryJson();
    } else {
      handleClockInput(input);
    }
  }

  const bool touched = handleTouch();
  handleBootButton();
  logWorkoutData();

  const uint32_t loopNow = millis();
  if (loopNow - lastBatteryMs >= 5000) {
    lastBatteryMs = loopNow;
    batteryPercent = power.batteryPercent();
  }
  updateOverlays();

  if (historyLoadPending && app == AppScreen::History) {
    draw();  // show the loading state first
    lastDrawMs = millis();
    loadHistory();
  }

  if (touched || loopNow - lastDrawMs >= drawInterval()) {
    lastDrawMs = loopNow;
    draw();
  }
  delay(5);
}
