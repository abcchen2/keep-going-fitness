#include "history.h"

#include <Arduino.h>
#include <Preferences.h>

namespace {
constexpr size_t kCapacity = 30;

bool load(Preferences& prefs, WorkoutRecord* records, size_t& count) {
  count = 0;
  if (!prefs.isKey("sessions1")) return true;
  const size_t bytes = prefs.getBytesLength("sessions1");
  if (!bytes || bytes % sizeof(WorkoutRecord) || bytes > kCapacity * sizeof(WorkoutRecord)) return false;
  if (prefs.getBytes("sessions1", records, bytes) != bytes) return false;
  count = bytes / sizeof(WorkoutRecord);
  return true;
}
}

bool saveWorkout(const WorkoutRecord& record) {
  Preferences prefs;
  WorkoutRecord records[kCapacity];
  size_t count;
  if (!prefs.begin("workouts") || !load(prefs, records, count)) return false;
  count = min(count + 1, kCapacity);
  memmove(records + 1, records, (count - 1) * sizeof(record));
  records[0] = record;
  const size_t bytes = count * sizeof(record);
  return prefs.putBytes("sessions1", records, bytes) == bytes;
}

void printWorkoutHistory() {
  Preferences prefs;
  WorkoutRecord records[kCapacity];
  size_t count;
  Serial.println("active_seconds,distance_km,calories_kcal");
  if (!prefs.begin("workouts", true)) return;
  if (!load(prefs, records, count)) {
    Serial.println("[HISTORY] read failed");
    return;
  }
  for (size_t i = 0; i < count; ++i) {
    const auto& r = records[i];
    Serial.printf("%lu,", static_cast<unsigned long>(r.seconds));
    if (r.distanceKm >= 0) Serial.printf("%.3f", r.distanceKm);
    Serial.print(',');
    if (r.caloriesKcal >= 0) Serial.print(r.caloriesKcal);
    Serial.println();
  }
}
