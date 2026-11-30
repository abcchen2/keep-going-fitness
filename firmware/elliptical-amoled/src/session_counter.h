#pragma once

#include <stdint.h>

// Convert a machine lifetime counter to workout increments in its native unit.
struct SessionCounter {
  float last = -1;
  float total = -1;
  uint32_t changedAt = 0;
  int rejected = 0;
  bool moved = false;

  void observe(float value, bool counting, float maxPerSecond, uint32_t now) {
    if (value < 0) return;
    if (total < 0) total = 0;
    if (last < 0 || !counting) {
      last = value;
      changedAt = now;
      rejected = 0;
      return;
    }
    if (value == last) return;

    const float delta = value >= last ? value - last : value;
    float seconds = (now - changedAt) / 1000.0f;
    if (seconds < 1) seconds = 1;
    if (delta <= maxPerSecond * seconds * 3) {
      total += delta;
      if (delta > 0) moved = true;
      last = value;
      changedAt = now;
      rejected = 0;
      return;
    }
    // Skip isolated garbage frames; if the jump persists (e.g. after reconnect), adopt the new baseline.
    if (++rejected >= 3) {
      last = value;
      changedAt = now;
      rejected = 0;
    }
  }
};
