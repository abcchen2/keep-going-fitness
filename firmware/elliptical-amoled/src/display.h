#pragma once

#include <Arduino_GFX_Library.h>

class Display {
 public:
  bool begin();
  Arduino_GFX& canvas();
  void flush();

 private:
  Arduino_ESP32QSPI* bus_ = nullptr;
  Arduino_CO5300* panel_ = nullptr;
  Arduino_Canvas* canvas_ = nullptr;
};
