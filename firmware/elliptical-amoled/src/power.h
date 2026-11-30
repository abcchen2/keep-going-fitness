#pragma once

class Power {
 public:
  bool begin();
  int batteryPercent();

 private:
  bool online_ = false;
};
