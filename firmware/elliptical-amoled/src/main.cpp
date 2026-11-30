#include <Arduino.h>
#include <Wire.h>

#include "ble.h"
#include "board.h"
#include "display.h"
#include "power.h"
#include "history.h"
#include "text.h"
#include "session_counter.h"
#include "touch.h"
#include "ui.h"

namespace {
Display display;
Touch touch;
Power power;
bool displayReady = false;
bool otherPage = false;
int otherPageIndex = 0;
String drawnAddresses[2];
bool otherDevicesShown = false;
bool stopRequested = false;
bool saveFailed = false;

SessionCounter distance, calories;
bool wasConnected = false;
bool workoutActive = false;
bool workoutPaused = false;
uint32_t workoutStartedMs = 0;
uint32_t workoutElapsedBaseMs = 0;
int batteryPercent = -1;
uint32_t lastBatteryMs = 0;
uint32_t lastDrawMs = 0;
uint32_t lastDataLogMs = 0;
bool bootPressed = false;
uint32_t bootPressedAt = 0;

long elapsedSeconds() {
  const uint32_t elapsedMs = workoutElapsedBaseMs + (workoutActive ? millis() - workoutStartedMs : 0);
  return static_cast<long>(elapsedMs / 1000);
}

void updateCounters() {
  distance.observe(ble.state.latest.distanceKm, workoutActive, 0.015f, millis());
  calories.observe(ble.state.latest.caloriesKcal, workoutActive, 0.5f, millis());
}

void finishWorkout() {
  const long seconds = elapsedSeconds();
  if ((workoutActive || workoutPaused) && seconds >= 30) {
    saveFailed = !saveWorkout({static_cast<uint32_t>(seconds), distance.total,
                               static_cast<int32_t>(calories.total)});
    Serial.println(saveFailed ? "[HISTORY] save failed" : "[HISTORY] saved (send H to list)");
  }
  workoutActive = false;
  workoutPaused = false;
  workoutElapsedBaseMs = 0;
  distance = {};
  calories = {};
}

void leaveWorkout() {
  finishWorkout();
  ble.disconnect();
}

void draw() {
  if (!displayReady) return;
  if (ble.state.connected) {
    WorkoutView view;
    view.active = workoutActive;
    view.paused = workoutPaused;
    view.batteryPercent = batteryPercent;
    view.elapsedSeconds = elapsedSeconds();
    view.resistance = ble.state.reportedResistance >= 0 ? ble.state.reportedResistance : ble.state.targetResistance;
    view.minResistance = ble.state.minResistance;
    view.maxResistance = ble.state.maxResistance;
    view.canSetResistance = ble.state.canSetResistance;
    view.error = ble.state.lastError;
    view.sample = ble.state.latest;
    view.sample.distanceKm = distance.total;
    view.sample.caloriesKcal = static_cast<int>(calories.total);
    view.sample.elapsedSec = view.elapsedSeconds;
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
  if (saveFailed) {
    drawTextCentered(display.canvas(), 233, 85, "记录保存失败", kFont21, RGB565_WHITE);
  }
  display.flush();
}

void commitStartOrResume() {
  updateCounters();
  workoutStartedMs = millis();
  workoutActive = true;
  workoutPaused = false;
  Serial.println("[WORKOUT] start");
}

void commitPause() {
  workoutElapsedBaseMs += millis() - workoutStartedMs;
  workoutActive = false;
  workoutPaused = true;
  Serial.println("[WORKOUT] pause");
}

void startOrResumeWorkout() {
  if (!ble.startWorkout() || ble.workoutCommandPending()) return;
  commitStartOrResume();
}

void toggleWorkout() {
  if (!ble.state.connected) {
    ble.startScan();
    return;
  }
  if (workoutActive) {
    if (!ble.pauseWorkout() || ble.workoutCommandPending()) return;
    commitPause();
  } else {
    startOrResumeWorkout();
  }
}

void processWorkoutEvent() {
  const int event = ble.consumeWorkoutEvent();
  if (event == 1) {
    commitStartOrResume();
  } else if (event == 2) {
    commitPause();
  } else if (event == 3) {
    leaveWorkout();
  }
  if (event != 0) stopRequested = false;
}

void handleTouch(UiAction action) {
  if (stopRequested) return;
  if (ble.state.connected) {
    switch (action) {
      case UiAction::StartPause:
        toggleWorkout();
        break;
      case UiAction::Decrease: {
        const int base = ble.state.reportedResistance >= 0 ? ble.state.reportedResistance : ble.state.targetResistance;
        if (base > ble.state.minResistance) ble.setResistance(base - 1);
        break;
      }
      case UiAction::Increase: {
        const int base = ble.state.reportedResistance >= 0 ? ble.state.reportedResistance : ble.state.targetResistance;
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
    case UiAction::NextPage:
      if (otherPageIndex + 1 < uiOtherPageCount(ble.state)) ++otherPageIndex;
      break;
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
    if (ble.state.connected) {
      if (!ble.stopWorkout()) return;
      if (ble.workoutCommandPending()) {
        stopRequested = true;
      } else {
        leaveWorkout();
      }
    } else {
      ble.startScan();
    }
  } else if (held >= 50) {
    toggleWorkout();
  }
}

void logWorkoutData() {
  const uint32_t now = millis();
  if (!workoutActive || !ble.state.lastDataMs || now - ble.state.lastDataMs > 5000 || now - lastDataLogMs < 1000) return;
  lastDataLogMs = now;
  const ftms::Sample& sample = ble.state.latest;
  Serial.printf("[CSV] %lu,%ld,%d,%.1f,%.3f,%d,%d,%d\n",
                static_cast<unsigned long>(now), elapsedSeconds(), sample.rpm, sample.speedKmh,
                distance.total, static_cast<int>(calories.total), sample.powerWatt,
                ble.state.reportedResistance >= 0 ? ble.state.reportedResistance : ble.state.targetResistance);
}
}

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println("[BOOT] Elliptical AMOLED firmware");

  Wire.begin(board::kI2cSda, board::kI2cScl);
  Wire.setTimeOut(50);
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
  if (ble.state.connected) updateCounters();
  processWorkoutEvent();
  const bool connected = ble.state.connected;
  if (connected != wasConnected) {
    wasConnected = connected;
    otherPage = false;
    otherPageIndex = 0;
    if (!connected) {
      finishWorkout();
      stopRequested = false;
    }
    if (connected) Serial.println("[WORKOUT] connected; tap the resistance value to start");
  }

  if (Serial.available() && Serial.read() == 'H') printWorkoutHistory();

  TouchPoint point;
  if (touch.poll(point)) {
    Serial.printf("[TOUCH] %d,%d\n", point.x, point.y);
    handleTouch(uiHitTest(connected, otherPage, point.x, point.y));
    draw();
  }
  handleBootButton();
  logWorkoutData();

  const uint32_t now = millis();
  if (now - lastBatteryMs >= 5000) {
    lastBatteryMs = now;
    batteryPercent = power.batteryPercent();
  }
  const uint32_t drawInterval = connected ? 250 : (ble.state.scanning ? 50 : 250);
  if (now - lastDrawMs >= drawInterval) {
    lastDrawMs = now;
    draw();
  }
  delay(5);
}
