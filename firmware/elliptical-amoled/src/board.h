#pragma once

#include <stdint.h>

namespace board {
constexpr int kScreenWidth = 466;
constexpr int kScreenHeight = 466;
constexpr int kLcdCs = 12;
constexpr int kLcdSck = 38;
constexpr int kLcdD0 = 4;
constexpr int kLcdD1 = 5;
constexpr int kLcdD2 = 6;
constexpr int kLcdD3 = 7;
constexpr int kLcdReset = 1;
constexpr int kLcdColumnOffset = 6;
constexpr int kI2cSda = 15;
constexpr int kI2cScl = 14;
constexpr int kTouchAddress = 0x5A;
constexpr int kTouchInt = 11;
constexpr int kTouchReset = 2;
constexpr int kBootButton = 0;
}  // namespace board
