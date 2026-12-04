#pragma once

#include <stddef.h>
#include <stdint.h>

inline int initialSignalLevel(int rssi) {
  if (rssi >= -60) return 3;
  if (rssi >= -75) return 2;
  return 1;
}

// Smooths BLE RSSI over a 2-second window and applies 3 dBm hysteresis at -60 / -75 dBm.
struct RssiFilter {
  static constexpr uint32_t kWindowMs = 2000;
  static constexpr size_t kMaxSamples = 16;

  struct Sample {
    int8_t rssi = -127;
    uint32_t atMs = 0;
    bool valid = false;
  };

  Sample samples[kMaxSamples] = {};
  int smoothedRssi = -127;
  uint8_t level = 0;

  void add(int rssi, uint32_t nowMs) {
    if (rssi < -127) rssi = -127;
    if (rssi > 0) rssi = 0;

    size_t writeSlot = kMaxSamples;
    size_t oldestSlot = 0;
    for (size_t i = 0; i < kMaxSamples; ++i) {
      if (samples[i].valid && static_cast<uint32_t>(nowMs - samples[i].atMs) > kWindowMs) {
        samples[i].valid = false;
      }
      if (!samples[i].valid && writeSlot == kMaxSamples) {
        writeSlot = i;
      }
      if (samples[i].valid &&
          (!samples[oldestSlot].valid ||
           static_cast<int32_t>(samples[i].atMs - samples[oldestSlot].atMs) < 0)) {
        oldestSlot = i;
      }
    }
    if (writeSlot == kMaxSamples) writeSlot = oldestSlot;
    samples[writeSlot] = Sample{static_cast<int8_t>(rssi), nowMs, true};

    int sum = 0;
    int count = 0;
    for (size_t i = 0; i < kMaxSamples; ++i) {
      if (samples[i].valid) {
        sum += samples[i].rssi;
        ++count;
      }
    }
    if (count > 0) {
      // Round half away from zero for negative dBm averages.
      smoothedRssi = (sum >= 0) ? (sum + count / 2) / count : (sum - count / 2) / count;
    } else {
      smoothedRssi = rssi;
    }

    if (level == 0) {
      level = static_cast<uint8_t>(initialSignalLevel(smoothedRssi));
      return;
    }
    if (level == 3) {
      if (smoothedRssi <= -78) level = 1;
      else if (smoothedRssi <= -63) level = 2;
    } else if (level == 2) {
      if (smoothedRssi >= -60) level = 3;
      else if (smoothedRssi <= -78) level = 1;
    } else {
      if (smoothedRssi >= -60) level = 3;
      else if (smoothedRssi >= -75) level = 2;
    }
  }
};
