#pragma once

#include <Arduino_GFX_Library.h>

#include "ble.h"

struct WorkoutView {
  bool active = false;
  bool paused = false;
  bool autoPaused = false;
  bool reconnecting = false;
  int batteryPercent = -1;
  long elapsedSeconds = 0;
  int resistance = 8;
  int minResistance = 1;
  int maxResistance = 25;
  bool canSetResistance = false;
  String error;
  ftms::Sample sample;
};

enum class UiAction : uint8_t {
  None,
  Card0,
  Card1,
  ToggleScan,
  ToggleView,
  NextPage,
  StartPause,
  Decrease,
  Increase,
};

void uiDrawScan(Arduino_GFX& gfx, const BleState& state, bool otherPage, int page);
void uiDrawWorkout(Arduino_GFX& gfx, const WorkoutView& view);
UiAction uiHitTest(bool workout, bool otherPage, int x, int y);
int uiDeviceIndexAt(const BleState& state, bool otherPage, int page, int slot);
int uiOtherPageCount(const BleState& state);
