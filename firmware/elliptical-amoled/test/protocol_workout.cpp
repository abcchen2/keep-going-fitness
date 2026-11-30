#include <math.h>

#include "../src/calorie_model.h"
#include "../src/ftms.h"
#include "../src/session_counter.h"

// Return the failing line so the same cases run on desktop without Arduino.
#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (0)

int main() {
  int lo, hi;
  const uint8_t fourLevels[] = {10, 0, 40, 0};
  CHECK(ftms::parseResistanceRange(fourLevels, sizeof(fourLevels), lo, hi));
  CHECK(lo == 1 && hi == 4);
  const uint8_t integerRange[] = {1, 0, 8, 0};
  CHECK(ftms::parseResistanceRange(integerRange, sizeof(integerRange), lo, hi));
  CHECK(lo == 1 && hi == 8);
  uint8_t command[2];
  CHECK(ftms::encodeSetResistance(25, command) == 2);
  CHECK(command[0] == 4 && command[1] == 250);

  ftms::Sample sample;
  const uint8_t missingDistance[] = {5, 0, 255, 255, 255};
  CHECK(ftms::parseCrossTrainerData(missingDistance, sizeof(missingDistance), 0, sample));
  CHECK(sample.distanceKm < 0);
  const uint8_t resistance[] = {0x81, 0, 80, 0};
  CHECK(ftms::parseCrossTrainerData(resistance, sizeof(resistance), 0, sample));
  CHECK(sample.resistanceLevel == 8);
  // 32-level resistance (320 -> 32) and 0x00FF missing sentinel.
  const uint8_t highResistance[] = {0x81, 0, 0x40, 0x01};
  CHECK(ftms::parseCrossTrainerData(highResistance, sizeof(highResistance), 0, sample));
  CHECK(sample.resistanceLevel == 32);
  const uint8_t missingResS16[] = {0x81, 0, 0xFF, 0x00};
  CHECK(ftms::parseCrossTrainerData(missingResS16, sizeof(missingResS16), 0, sample));
  CHECK(sample.resistanceLevel == -1);

  // Indoor Bike Data (0x2AD2): speed (9.40 km/h), cadence (124 * 0.5 = 62 rpm), resistance (10), power (95 W).
  const uint8_t bikePacket[] = {0x64, 0x00, 0xAC, 0x03, 124, 0, 10, 0, 95, 0};
  CHECK(ftms::parseIndoorBikeData(bikePacket, sizeof(bikePacket), 12, sample));
  CHECK(fabsf(sample.speedKmh - 9.4f) < 0.01f);
  CHECK(sample.rpm == 62);
  CHECK(sample.resistanceLevel == 10);
  CHECK(sample.powerWatt == 95);

  SessionCounter calories;
  calories.observe(-1, false, 0.5f, 0);
  CHECK(calories.total < 0 && !calories.moved);
  calories.observe(125, false, 0.5f, 0);
  CHECK(calories.total == 0 && !calories.moved);
  calories.observe(126, true, 0.5f, 1000);
  calories.observe(126, true, 0.5f, 2000);
  CHECK(calories.total == 1 && calories.moved);
  calories.observe(140, false, 0.5f, 3000);
  calories.observe(141, true, 0.5f, 4000);
  CHECK(calories.total == 2);
  calories.observe(0, true, 0.5f, 5000);
  calories.observe(1, true, 0.5f, 6000);
  CHECK(calories.total == 3);
  // Single garbage frame must NOT corrupt baseline for the next normal frame.
  calories.observe(200, true, 0.5f, 7000);
  CHECK(calories.total == 3);
  calories.observe(2, true, 0.5f, 8000);
  CHECK(calories.total == 4);

  // CalorieModel parity with PROTOCOL.md §7 (60 rpm, max 24).
  CHECK(calorie_model::kcalPerSecond(0, 10, 24) == 0.0f);
  CHECK(fabsf(calorie_model::speedKmh(60.0f, calorie_model::kTypeElliptical) - 5.597f) < 0.02f);
  CHECK(fabsf(calorie_model::kcalPerSecond(60.0f, 5, 24) * 60.0f - 5.2f) < 0.2f);
  CHECK(fabsf(calorie_model::kcalPerSecond(60.0f, 10, 24) * 60.0f - 7.9f) < 0.2f);
  CHECK(fabsf(calorie_model::kcalPerSecond(60.0f, 16, 24) * 60.0f - 11.5f) < 0.2f);
  CHECK(calorie_model::estimatePowerWatt(60.0f, 8, 25) > 0);
  return 0;
}
