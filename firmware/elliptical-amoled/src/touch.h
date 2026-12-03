#pragma once

#include <stdint.h>

struct TouchPoint {
  int16_t x = -1;
  int16_t y = -1;
};

class Touch {
 public:
  bool begin();
  // Updates the finger state. Returns true while a finger is on the screen and fills `point`
  // with its latest position. A release is reported once no touch report has arrived for ~120 ms.
  bool read(TouchPoint& point);

 private:
  bool online_ = false;
  bool down_ = false;
  TouchPoint last_;
  uint32_t lastTouchMs_ = 0;
  uint32_t lastPinCheckMs_ = 0;
};
