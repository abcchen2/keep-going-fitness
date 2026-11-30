#pragma once

#include <stdint.h>

struct WorkoutRecord {
  uint32_t seconds;
  float distanceKm;
  int32_t caloriesKcal;
};

bool saveWorkout(const WorkoutRecord& record);
void printWorkoutHistory();
