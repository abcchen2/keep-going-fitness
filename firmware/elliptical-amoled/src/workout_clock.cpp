#include "workout_clock.h"

#include <Arduino.h>
#include <esp_private/esp_clk.h>
#include <esp_attr.h>

namespace {
constexpr uint32_t kClockMagic = 0x454C4C32;
constexpr uint32_t kEarliestUtc = 1577836800;  // 2020-01-01
RTC_NOINIT_ATTR uint32_t clockMagic;
RTC_NOINIT_ATTR uint32_t baseUtc;
RTC_NOINIT_ATTR uint64_t baseUs;
}

uint32_t workoutUtcSeconds() {
  const uint64_t now = esp_clk_rtc_time();
  if (clockMagic != kClockMagic || baseUtc < kEarliestUtc || now < baseUs) return 0;
  const uint64_t utc = baseUtc + (now - baseUs) / 1000000;
  return utc <= UINT32_MAX ? static_cast<uint32_t>(utc) : 0;
}

void handleClockInput(char input) {
  static int digits = -1;
  static uint64_t value = 0;
  if (input == 'T') {
    digits = 0;
    value = 0;
  } else if (digits >= 0 && digits < 10 && input >= '0' && input <= '9') {
    value = value * 10 + (input - '0');
    ++digits;
  } else if (digits >= 0) {
    if ((input == '\n' || input == '\r') && digits == 10 && value >= kEarliestUtc && value <= UINT32_MAX) {
      clockMagic = 0;
      baseUtc = static_cast<uint32_t>(value);
      baseUs = esp_clk_rtc_time();
      clockMagic = kClockMagic;
      Serial.printf("[CLOCK] UTC set: %lu\n", static_cast<unsigned long>(baseUtc));
    } else {
      Serial.println("[CLOCK] expected T followed by 10 Unix seconds and newline");
    }
    digits = -1;
  }
}
