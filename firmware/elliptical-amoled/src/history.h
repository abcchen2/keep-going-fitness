#pragma once

#include <stdint.h>

#include "history_record.h"

// Records kept in the LittleFS "spiffs" partition. Flashing a new app to 0x10000 does not touch it;
// only a full chip erase or `uploadfs` does. The oldest records are dropped beyond this many.
constexpr int kWorkoutHistoryCapacity = 10000;

// Mounts the history partition, recovers an interrupted write and moves records still kept in NVS
// by older firmware into the record file. Call once in setup().
bool historyBegin();
bool saveWorkout(const WorkoutRecord& record);
// Number of records, or -1 when the history cannot be read.
int workoutCount();
// Up to `max` records starting at newest-first index `first`. Returns false on a read error.
bool loadWorkouts(int first, WorkoutRecord* records, int max, int& count);
// Deletes the record at newest-first `index` if it still matches `expected` (guards against a stale list).
bool deleteWorkout(int index, const WorkoutRecord& expected);
void printWorkoutHistory();
void printWorkoutHistoryJson();
