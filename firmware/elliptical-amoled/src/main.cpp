#include <Arduino.h>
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
constexpr uint32_t kAutoPauseIdleMs = 60000;
constexpr uint32_t kTickIntervalMs = 1000;
constexpr uint32_t kMaxTickDeltaMs = 2000;

Display display;
Touch touch;
Power power;
bool displayReady = false;
bool otherPage = false;
int otherPageIndex = 0;
String drawnAddresses[2];
bool otherDevicesShown = false;

SessionCounter machineDistance, machineCalories;
float formulaDistanceKm = 0.0f;
float formulaCaloriesKcal = 0.0f;
bool wasInSession = false;
bool workoutActive = false;
bool workoutPaused = false;
bool workoutAutoPaused = false;
bool autoStartSuppressed = false;
uint32_t workoutStartedMs = 0;
uint32_t workoutElapsedBaseMs = 0;
uint32_t idleMs = 0;
uint32_t lastTickMs = 0;
uint64_t startedAtMs = 0;
struct SessionAverages {
  uint64_t rpmWeighted = 0, resistanceWeighted = 0, pedalMs = 0;
  uint64_t heartWeighted = 0, heartMs = 0;
  int16_t maxHeart = -1;
};
SessionAverages averages;

int batteryPercent = -1;
uint32_t lastBatteryMs = 0;
uint32_t lastDrawMs = 0;
uint32_t lastDataLogMs = 0;
bool bootPressed = false;
uint32_t bootPressedAt = 0;

bool inWorkoutSession() {
  return ble.state.connected || ble.state.reconnecting;
}

long elapsedSeconds() {
  const uint32_t elapsedMs = workoutElapsedBaseMs + (workoutActive ? millis() - workoutStartedMs : 0);
  return static_cast<long>(elapsedMs / 1000);
}

int activeResistance() {
  const uint32_t now = millis();
  if (ble.state.resistanceCommandAtMs && now - ble.state.resistanceCommandAtMs < 1800) {
    return ble.state.targetResistance;
  }
  return ble.state.reportedResistance >= 0 ? ble.state.reportedResistance : ble.state.targetResistance;
}

bool isRpmFresh(uint32_t now) {
  return ble.state.connected && ble.state.latest.rpm > 0 && ble.state.rpmUpdatedAtMs != 0 &&
         (now - ble.state.rpmUpdatedAtMs <= kStaleDataMs);
}

float currentDistanceKm() {
  if (machineDistance.moved) return machineDistance.total;
  if (workoutActive || workoutPaused || workoutAutoPaused || formulaDistanceKm > 0.0f) {
    return formulaDistanceKm;
  }
  return -1.0f;
}

float currentCaloriesExact() {
  if (machineCalories.moved) return machineCalories.total;
  if (workoutActive || workoutPaused || workoutAutoPaused || formulaCaloriesKcal > 0.0f) {
    return formulaCaloriesKcal;
  }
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
    if (!workoutPaused && !workoutAutoPaused) startedAtMs = workoutUtcMillis();
    workoutStartedMs = now;
    lastTickMs = now;
  }
  idleMs = 0;
  workoutActive = true;
  workoutPaused = false;
  workoutAutoPaused = false;
  Serial.println("[WORKOUT] start/resume");
}

void commitPause(bool automatic) {
  if (workoutActive) {
    workoutElapsedBaseMs += millis() - workoutStartedMs;
    workoutActive = false;
  }
  if (automatic) {
    workoutAutoPaused = true;
    workoutPaused = false;
    Serial.println("[WORKOUT] auto-pause");
  } else {
    workoutPaused = true;
    workoutAutoPaused = false;
    Serial.println("[WORKOUT] pause");
  }
}

void resetWorkoutData() {
  workoutActive = false;
  workoutPaused = false;
  workoutAutoPaused = false;
  workoutElapsedBaseMs = 0;
  idleMs = 0;
  formulaDistanceKm = 0.0f;
  formulaCaloriesKcal = 0.0f;
  machineDistance = {};
  machineCalories = {};
  averages = {};
  startedAtMs = 0;
}

void finishWorkout() {
  const long seconds = elapsedSeconds();
  if ((workoutActive || workoutPaused || workoutAutoPaused) && seconds >= 30) {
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
      record.avgHeartRate = static_cast<int16_t>(averages.heartWeighted / averages.heartMs);
      record.maxHeartRate = averages.maxHeart;
    }
    const bool ok = saveWorkout(record);
    if (!ok) ble.showError("记录保存失败");
    Serial.println(ok ? "[HISTORY] saved (send H for CSV or J for JSON)" : "[HISTORY] save failed");
  }
  autoStartSuppressed = true;
  resetWorkoutData();
}

void leaveWorkout() {
  finishWorkout();
  ble.disconnect();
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

  if (ble.state.reconnecting && workoutActive) {
    commitPause(true);
    return;
  }

  if (!workoutActive && !workoutPaused && !workoutAutoPaused) {
    if (!rpmFresh) {
      autoStartSuppressed = false;
    } else if (!autoStartSuppressed && ble.state.connected) {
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
    const int heart = ble.state.latest.heartRateBpm;
    if (heart > 0 && ble.state.heartRateUpdatedAtMs != 0 &&
        now - ble.state.heartRateUpdatedAtMs <= kStaleDataMs) {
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

void draw() {
  if (!displayReady) return;
  const uint32_t now = millis();
  if (inWorkoutSession()) {
    const bool rpmFresh = isRpmFresh(now);
    const int liveRpm = rpmFresh ? ble.state.latest.rpm : 0;
    const bool hasAnySessionData = workoutActive || workoutPaused || workoutAutoPaused || ble.state.lastDataMs != 0;

    WorkoutView view;
    view.active = workoutActive;
    view.paused = workoutPaused;
    view.autoPaused = workoutAutoPaused;
    view.reconnecting = ble.state.reconnecting;
    view.batteryPercent = batteryPercent;
    view.elapsedSeconds = elapsedSeconds();
    view.resistance = activeResistance();
    view.minResistance = ble.state.minResistance;
    view.maxResistance = ble.state.maxResistance;
    view.canSetResistance = ble.state.canSetResistance;
    view.error = ble.state.lastError;
    view.sample = ble.state.latest;
    view.sample.elapsedSec = view.elapsedSeconds;
    view.sample.rpm = hasAnySessionData ? liveRpm : -1;
    if (workoutActive || rpmFresh) {
      view.sample.speedKmh = (rpmFresh && ble.state.latest.speedKmh >= 0.0f)
                                 ? ble.state.latest.speedKmh
                                 : calorie_model::speedKmh(static_cast<float>(liveRpm), ble.state.machineType);
    } else {
      view.sample.speedKmh = hasAnySessionData ? 0.0f : -1.0f;
    }
    view.sample.distanceKm = currentDistanceKm();
    view.sample.caloriesKcal = currentCaloriesKcal();
    if (rpmFresh && ble.state.latest.powerWatt >= 0) {
      view.sample.powerWatt = ble.state.latest.powerWatt;
    } else if (rpmFresh) {
      view.sample.powerWatt = calorie_model::estimatePowerWatt(
          static_cast<float>(liveRpm), view.resistance, ble.state.maxResistance,
          ble.state.machineType, ble.state.subType);
    } else {
      view.sample.powerWatt = hasAnySessionData ? 0 : -1;
    }
    uiDrawWorkout(display.canvas(), view);
  } else {
    otherPageIndex = constrain(otherPageIndex, 0, uiOtherPageCount(ble.state) - 1);
    for (int slot = 0; slot < 2; ++slot) {
      const int index = uiDeviceIndexAt(ble.state, otherPage, otherPageIndex, slot);
      drawnAddresses[slot] = index >= 0 ? ble.state.devices[index].address : "";
    }
    otherDevicesShown = uiDeviceIndexAt(ble.state, true, 0, 0) >= 0;
    uiDrawScan(display.canvas(), ble.state, otherPage, otherPageIndex);
  }
  display.flush();
}

void toggleWorkout() {
  if (!ble.state.connected) {
    if (!ble.state.reconnecting) ble.startScan();
    return;
  }
  if (workoutActive || workoutAutoPaused) {
    if (!ble.pauseWorkout()) return;
    commitPause(false);
  } else {
    if (!ble.startWorkout()) return;
    commitStartOrResume();
  }
}

void handleTouch(UiAction action) {
  if (inWorkoutSession()) {
    if (ble.state.reconnecting) return;
    switch (action) {
      case UiAction::StartPause:
        toggleWorkout();
        break;
      case UiAction::Decrease: {
        const int base = activeResistance();
        if (base > ble.state.minResistance) ble.setResistance(base - 1);
        break;
      }
      case UiAction::Increase: {
        const int base = activeResistance();
        if (base < ble.state.maxResistance) ble.setResistance(base + 1);
        break;
      }
      default:
        break;
    }
    return;
  }

  switch (action) {
    case UiAction::Card0:
    case UiAction::Card1: {
      const int slot = action == UiAction::Card0 ? 0 : 1;
      for (int i = 0; i < ble.state.deviceCount; ++i) {
        if (ble.state.devices[i].address == drawnAddresses[slot]) {
          ble.connectToDevice(i);
          break;
        }
      }
      break;
    }
    case UiAction::ToggleScan:
      if (ble.state.scanning) {
        ble.stopScan();
      } else {
        otherPage = false;
        otherPageIndex = 0;
        ble.startScan();
      }
      break;
    case UiAction::ToggleView:
      if (!otherPage && !otherDevicesShown) break;
      otherPage = !otherPage;
      otherPageIndex = 0;
      break;
    case UiAction::NextPage: {
      const int pages = uiOtherPageCount(ble.state);
      if (pages > 1) otherPageIndex = (otherPageIndex + 1) % pages;
      break;
    }
    default:
      break;
  }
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
      if (ble.state.connected) ble.stopWorkout();
      leaveWorkout();
    } else {
      ble.startScan();
    }
  } else if (held >= 50) {
    toggleWorkout();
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
  Serial.printf("[CSV] %lu,%ld,%d,%.1f,%.3f,%d,%d,%d\n",
                static_cast<unsigned long>(now), elapsedSeconds(), liveRpm, speed,
                max(0.0f, currentDistanceKm()), max(0, currentCaloriesKcal()), powerW, res);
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
  ble.begin();
  ble.startScan();
  draw();
}

void loop() {
  ble.loop();
  const uint32_t now = millis();
  if (ble.state.connected) observeMachineCounters(now);
  tickWorkout();

  const bool inSession = inWorkoutSession();
  if (inSession != wasInSession) {
    wasInSession = inSession;
    otherPage = false;
    otherPageIndex = 0;
    if (!inSession) {
      finishWorkout();
      autoStartSuppressed = false;
    } else {
      autoStartSuppressed = false;
      Serial.println("[WORKOUT] connected; pedal or tap the resistance value to start");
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

  TouchPoint point;
  if (touch.poll(point)) {
    Serial.printf("[TOUCH] %d,%d\n", point.x, point.y);
    handleTouch(uiHitTest(inSession, otherPage, point.x, point.y));
    draw();
  }
  handleBootButton();
  logWorkoutData();

  const uint32_t loopNow = millis();
  if (loopNow - lastBatteryMs >= 5000) {
    lastBatteryMs = loopNow;
    batteryPercent = power.batteryPercent();
  }
  const uint32_t drawInterval = inSession ? 250 : (ble.state.scanning ? 50 : 250);
  if (loopNow - lastDrawMs >= drawInterval) {
    lastDrawMs = loopNow;
    draw();
  }
  delay(5);
}
