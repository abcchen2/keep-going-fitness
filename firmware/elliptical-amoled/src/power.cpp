#include "power.h"

#include <Arduino.h>
#include <Wire.h>

#define XPOWERS_CHIP_AXP2101
#include <XPowersLib.h>

#include "board.h"

namespace {
XPowersPMU pmu;
}

bool Power::begin() {
  Wire.begin(board::kI2cSda, board::kI2cScl);
  Wire.setTimeOut(50);
  if (!pmu.begin(Wire, AXP2101_SLAVE_ADDRESS, board::kI2cSda, board::kI2cScl)) {
    Serial.println("[PMU] AXP2101 unavailable; battery percentage disabled");
    return false;
  }

  pmu.disableIRQ(XPOWERS_AXP2101_ALL_IRQ);
  pmu.clearIrqStatus();
  pmu.enableBattDetection();
  pmu.enableBattVoltageMeasure();
  pmu.enableSystemVoltageMeasure();
  online_ = true;
  Serial.println("[PMU] AXP2101 ready");
  return true;
}

int Power::batteryPercent() {
  if (!online_ || !pmu.isBatteryConnect()) return -1;
  const int percent = pmu.getBatteryPercent();
  return percent >= 0 && percent <= 100 ? percent : -1;
}
