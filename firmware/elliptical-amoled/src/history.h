#pragma once

#include <stdint.h>

struct WorkoutRecord {
  uint32_t seconds;
  float distanceKm;
  int32_t caloriesKcal;
  uint32_t startedAtUtc = 0;  // Unix seconds; zero means unknown.
  float avgRpm = -1;
  float avgResistance = -1;
  int16_t avgHeartRate = -1;
  int16_t maxHeartRate = -1;
};
static_assert(sizeof(WorkoutRecord) == 28, "sessions2 on-flash layout");

bool saveWorkout(const WorkoutRecord& record);
void printWorkoutHistory();
