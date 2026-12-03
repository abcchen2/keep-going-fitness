#pragma once

#include <stdint.h>

struct WorkoutRecord {
  uint64_t startedAtMs = 0;  // UTC epoch milliseconds; 0 means unknown.
  uint32_t seconds = 0;      // Active workout seconds (pauses excluded).
  float distanceM = -1;      // Distance in meters (< 0 means missing).
  float caloriesKcal = -1;   // Calories in kcal (< 0 means missing).
  float avgRpm = -1;         // Average cadence in rpm (< 0 means missing).
  float avgResistance = -1;  // Average resistance level (< 0 means missing).
  int16_t avgHeartRate = -1; // Average heart rate in bpm (<= 0 means missing).
  int16_t maxHeartRate = -1; // Max heart rate in bpm (<= 0 means missing).
};
static_assert(sizeof(WorkoutRecord) == 32, "sessions3 on-flash layout");

constexpr int kWorkoutHistoryCapacity = 30;

bool saveWorkout(const WorkoutRecord& record);
// Newest first. Returns false when the stored history cannot be read.
bool loadWorkouts(WorkoutRecord* records, int& count);
// Deletes the record at index if it still matches `expected` (guards against a stale list).
bool deleteWorkout(int index, const WorkoutRecord& expected);
void printWorkoutHistory();
void printWorkoutHistoryJson();
