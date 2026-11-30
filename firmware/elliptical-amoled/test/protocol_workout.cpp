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

  SessionCounter calories;
  calories.observe(-1, false, 0.5f, 0);
  CHECK(calories.total < 0);
  calories.observe(125, false, 0.5f, 0);
  calories.observe(126, true, 0.5f, 1000);
  calories.observe(126, true, 0.5f, 2000);
  CHECK(calories.total == 1);
  calories.observe(140, false, 0.5f, 3000);
  calories.observe(141, true, 0.5f, 4000);
  CHECK(calories.total == 2);
  calories.observe(0, true, 0.5f, 5000);
  calories.observe(1, true, 0.5f, 6000);
  CHECK(calories.total == 3);
  calories.observe(200, true, 0.5f, 7000);
  CHECK(calories.total == 3);
  return 0;
}
