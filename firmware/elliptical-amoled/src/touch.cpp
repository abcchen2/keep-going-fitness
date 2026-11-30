#include "touch.h"

#include <Arduino.h>
#include <TouchDrvCSTXXX.hpp>
#include <Wire.h>

#include "board.h"

namespace {
TouchDrvCST92xx touch;
volatile bool touchIrq = false;

void IRAM_ATTR onTouchIrq() {
  touchIrq = true;
}
}

bool Touch::begin() {
  pinMode(board::kTouchReset, OUTPUT);
  digitalWrite(board::kTouchReset, LOW);
  delay(20);
  digitalWrite(board::kTouchReset, HIGH);
  delay(50);

  touch.setPins(board::kTouchReset, board::kTouchInt);
  if (!touch.begin(Wire, board::kTouchAddress, board::kI2cSda, board::kI2cScl)) {
    Serial.println("[TOUCH] CST9217 unavailable at 0x5A");
    return false;
  }

  // getAttribute() inside begin() leaves CST9217 in 0xD101 command mode;
  // reset back to normal touch reporting mode without calling sleep() (which sets IRQ to OPEN_DRAIN).
  touch.reset();
  delay(50);
  pinMode(board::kTouchInt, INPUT_PULLUP);
  touch.setMaxCoordinates(board::kScreenWidth - 1, board::kScreenHeight - 1);
  touch.setMirrorXY(true, true);
  touchIrq = false;
  attachInterrupt(board::kTouchInt, onTouchIrq, FALLING);
  online_ = true;
  Serial.printf("[TOUCH] %s ready; X/Y mirrored\n", touch.getModelName());
  return true;
}

bool Touch::poll(TouchPoint& point) {
  if (!online_) return false;
  const uint32_t now = millis();
  if (pressed_ && now - lastTouchMs_ > 150) {
    pressed_ = false;
  }

  bool shouldRead = touchIrq;
  if (!shouldRead && now - lastPinCheckMs_ >= 20) {
    lastPinCheckMs_ = now;
    if (digitalRead(board::kTouchInt) == LOW) shouldRead = true;
  }
  if (!shouldRead) return false;
  touchIrq = false;

  int16_t x[5] = {};
  int16_t y[5] = {};
  const uint8_t count = touch.getPoint(x, y, touch.getSupportTouchPoint());
  if (count == 0) {
    pressed_ = false;
    return false;
  }
  lastTouchMs_ = now;
  if (pressed_) return false;

  pressed_ = true;
  point.x = constrain(x[0], 0, board::kScreenWidth - 1);
  point.y = constrain(y[0], 0, board::kScreenHeight - 1);
  return true;
}
