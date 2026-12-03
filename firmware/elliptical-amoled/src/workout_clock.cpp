#include "workout_clock.h"

#include <Arduino.h>
#include <SensorPCF85063.hpp>
#include <Wire.h>
#include <esp_attr.h>
#include <esp_private/esp_clk.h>
#include <esp_system.h>

#include "board.h"

namespace {
constexpr uint32_t kClockMagic = 0x454C4C33;
constexpr uint64_t kEarliestUtcMs = 1577836800000ULL;  // 2020-01-01T00:00:00Z
constexpr uint64_t kLatestUtcMs = 4102444800000ULL;    // 2100-01-01T00:00:00Z

RTC_NOINIT_ATTR uint32_t clockMagic;
RTC_NOINIT_ATTR uint32_t clockMagicInv;
RTC_NOINIT_ATTR uint64_t baseUtcMs;
RTC_NOINIT_ATTR uint64_t baseUs;

SensorPCF85063 hwRtc;
bool hwRtcOnline = false;

bool rtcMemoryValid() {
  const uint64_t now = esp_clk_rtc_time();
  return clockMagic == kClockMagic && clockMagicInv == ~kClockMagic &&
         baseUtcMs >= kEarliestUtcMs && baseUtcMs <= kLatestUtcMs && now >= baseUs;
}

// Howard Hinnant's civil-to-days algorithm (UTC, timezone-independent).
int64_t daysFromCivil(int y, unsigned m, unsigned d) {
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = static_cast<unsigned>(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return static_cast<int64_t>(era) * 146097 + static_cast<int64_t>(doe) - 719468;
}

void civilFromDays(int64_t z, int& y, unsigned& m, unsigned& d) {
  z += 719468;
  const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = static_cast<unsigned>(z - era * 146097);
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  y = static_cast<int>(yoe) + static_cast<int>(era) * 400;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  d = doy - (153 * mp + 2) / 5 + 1;
  m = mp + (mp < 10 ? 3 : -9);
  y += (m <= 2);
}

void storeBaseUtcMs(uint64_t utcMs) {
  clockMagic = 0;
  clockMagicInv = 0;
  baseUtcMs = utcMs;
  baseUs = esp_clk_rtc_time();
  clockMagic = kClockMagic;
  clockMagicInv = ~kClockMagic;
}

void syncHardwareRtc(uint64_t utcMs) {
  if (!hwRtcOnline) return;
  const uint64_t secTotal = utcMs / 1000ULL;
  const int64_t days = static_cast<int64_t>(secTotal / 86400ULL);
  const uint32_t secOfDay = static_cast<uint32_t>(secTotal % 86400ULL);
  int year = 2000;
  unsigned month = 1, day = 1;
  civilFromDays(days, year, month, day);
  if (year < 2000 || year > 2099) return;
  hwRtc.setDateTime(year, month, day, secOfDay / 3600, (secOfDay / 60) % 60, secOfDay % 60);
}
}  // namespace

void initWorkoutClock() {
  if (esp_reset_reason() == ESP_RST_POWERON) {
    clockMagic = 0;
    clockMagicInv = 0;
  }
  hwRtcOnline = hwRtc.begin(Wire, board::kI2cSda, board::kI2cScl);
  if (hwRtcOnline && hwRtc.isClockIntegrityGuaranteed()) {
    const RTC_DateTime dt = hwRtc.getDateTime();
    if (dt.getYear() >= 2020 && dt.getYear() <= 2099 && dt.getMonth() >= 1 && dt.getMonth() <= 12 &&
        dt.getDay() >= 1 && dt.getDay() <= 31) {
      const int64_t days = daysFromCivil(dt.getYear(), dt.getMonth(), dt.getDay());
      const uint64_t utcSec = static_cast<uint64_t>(days) * 86400ULL +
                              static_cast<uint64_t>(dt.getHour()) * 3600ULL +
                              static_cast<uint64_t>(dt.getMinute()) * 60ULL +
                              static_cast<uint64_t>(dt.getSecond());
      const uint64_t utcMs = utcSec * 1000ULL;
      if (utcMs >= kEarliestUtcMs && utcMs <= kLatestUtcMs) {
        storeBaseUtcMs(utcMs);
        Serial.printf("[CLOCK] PCF85063 RTC ready: %llu ms\n", static_cast<unsigned long long>(utcMs));
        return;
      }
    }
  }
  if (rtcMemoryValid()) {
    Serial.printf("[CLOCK] restored from RTC memory: %llu ms\n",
                  static_cast<unsigned long long>(workoutUtcMillis()));
  } else if (hwRtcOnline) {
    Serial.println("[CLOCK] PCF85063 online; send T<unix_s_or_ms> to set UTC");
  }
}

uint64_t workoutUtcMillis() {
  if (!rtcMemoryValid()) return 0;
  const uint64_t now = esp_clk_rtc_time();
  const uint64_t utcMs = baseUtcMs + (now - baseUs) / 1000ULL;
  return utcMs <= kLatestUtcMs ? utcMs : 0;
}

void handleClockInput(char input) {
  static int digits = -1;
  static uint64_t value = 0;
  if (input == 'T') {
    digits = 0;
    value = 0;
  } else if (digits >= 0 && digits < 13 && input >= '0' && input <= '9') {
    value = value * 10 + static_cast<uint64_t>(input - '0');
    ++digits;
  } else if (digits >= 0) {
    uint64_t utcMs = 0;
    if (input == '\n' || input == '\r') {
      if (digits == 10) {
        utcMs = value * 1000ULL;
      } else if (digits == 13) {
        utcMs = value;
      }
    }
    if (utcMs >= kEarliestUtcMs && utcMs <= kLatestUtcMs) {
      storeBaseUtcMs(utcMs);
      syncHardwareRtc(utcMs);
      Serial.printf("[CLOCK] UTC set: %llu ms\n", static_cast<unsigned long long>(utcMs));
    } else {
      Serial.println("[CLOCK] expected T followed by 10-digit Unix seconds or 13-digit ms and newline");
    }
    digits = -1;
  }
}
