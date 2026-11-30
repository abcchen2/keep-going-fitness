#pragma once

#include <math.h>
#include <stdint.h>

// Speed, power, and calorie formulas shared with the Android App (workout/CalorieModel.kt).
namespace calorie_model {

constexpr int kTypeRowing = 9;
constexpr int kTypeBike = 10;
constexpr int kTypeElliptical = 11;
constexpr int kTypeTreadmill = 12;
constexpr float kMaxKcalPerMin = 20.0f;

inline float speedKmh(float rpm, int machineType = kTypeElliptical) {
  if (rpm <= 0.0f) return 0.0f;
  float kmh = rpm / 2.68f;
  if (machineType < 0 || machineType == kTypeElliptical) kmh /= 4.0f;
  return kmh;
}

inline int estimatePowerWatt(float rpm, int resistance, int maxResistance,
                             int machineType = kTypeElliptical, int subType = -1) {
  if (rpm <= 0.0f) return 0;
  const int maxLevel = maxResistance < 1 ? 1 : maxResistance;
  const int res = resistance < 1 ? 1 : (resistance > maxLevel ? maxLevel : resistance);
  const double e1 = exp(rpm / 100.0);
  const double e2 = exp((res * 32.0 / maxLevel) / 10.0);
  double power = 39.94501450202982 +
                 -67.52588516 * e1 +
                 -39.15593086 * e2 +
                 27.55487038 * e1 * e1 +
                 38.79652081 * e1 * e2 +
                 -0.30231185 * e2 * e2;
  if (power < 0.0) power = 0.0;
  if (machineType == kTypeElliptical && subType == 17) power *= 1.5;
  if (power > 2000.0) power = 2000.0;
  return static_cast<int>(power + 0.5);
}

inline float kcalPerSecond(float rpm, int resistance, int maxResistance) {
  if (rpm <= 0.0f) return 0.0f;
  static const uint16_t kNewTable[97] = {
      71,  71,  71,  40,  41,  42,  43,  44,  45,  47,  48,  49,  50,  51,  52,  54,  55,
      56,  58,  60,  63,  67,  68,  69,  71,  72,  73,  74,  76,  79,  82,  84,  86,  89,
      91,  94,  97,  99,  101, 104, 106, 108, 111, 113, 116, 119, 121, 123, 126, 128, 130,
      132, 134, 136, 138, 140, 142, 145, 147, 149, 152, 154, 157, 160, 162, 164, 167, 169,
      172, 175, 177, 180, 183, 185, 188, 191, 193, 195, 198, 201, 204, 207, 210, 213, 216,
      219, 222, 226, 229, 232, 235, 239, 243, 247, 251, 255, 260,
  };
  const int maxLevel = maxResistance < 1 ? 1 : maxResistance;
  const int res = resistance < 1 ? 1 : (resistance > maxLevel ? maxLevel : resistance);
  int index = (96 / maxLevel) * res;
  if (index < 0) index = 0;
  if (index > 96) index = 96;

  const double kcalPerHour =
      (kNewTable[index] / 1000.0) * rpm * 60.0 +
      (0.058264444 * rpm * rpm - 4.3285 * rpm) + 125.303 +
      (12.0 * (res - 1) / 7.0) * (rpm / 20.0 - 1.8);
  double rate = kcalPerHour / 3600.0;
  if (rate < 0.0) rate = 0.0;
  const double ceiling = kMaxKcalPerMin / 60.0;
  if (rate > ceiling) rate = ceiling;
  return static_cast<float>(rate);
}

}  // namespace calorie_model
