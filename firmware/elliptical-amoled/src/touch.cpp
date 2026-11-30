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
  delay(30);
  digitalWrite(board::kTouchReset, HIGH);
  delay(50);
  delay(1000);

  Wire.begin(board::kI2cSda, board::kI2cScl);
  Wire.setTimeOut(50);
  touch.setPins(board::kTouchReset, board::kTouchInt);
  if (!touch.begin(Wire, board::kTouchAddress, board::kI2cSda, board::kI2cScl)) {
    Serial.println("[TOUCH] CST9217 unavailable at 0x5A");
    return false;
  }

  touch.sleep();
  touch.reset();
  touch.setMaxCoordinates(board::kScreenWidth - 1, board::kScreenHeight - 1);
  touch.setMirrorXY(true, true);
  attachInterrupt(board::kTouchInt, onTouchIrq, FALLING);
  online_ = true;
  Serial.printf("[TOUCH] %s ready; X/Y mirrored\n", touch.getModelName());
  return true;
}

bool Touch::poll(TouchPoint& point) {
  if (!online_ || !touchIrq) return false;
  touchIrq = false;

  int16_t x[5] = {};
  int16_t y[5] = {};
  const uint8_t count = touch.getPoint(x, y, touch.getSupportTouchPoint());
  if (count == 0) {
    pressed_ = false;
    return false;
  }
  if (pressed_) return false;

  pressed_ = true;
  point.x = constrain(x[0], 0, board::kScreenWidth - 1);
  point.y = constrain(y[0], 0, board::kScreenHeight - 1);
  return true;
}
