#pragma once

#include <stdint.h>

struct TouchPoint {
  int16_t x = -1;
  int16_t y = -1;
};

class Touch {
 public:
  bool begin();
  bool poll(TouchPoint& point);

 private:
  bool online_ = false;
  bool pressed_ = false;
  uint32_t lastTouchMs_ = 0;
  uint32_t lastPinCheckMs_ = 0;
};
