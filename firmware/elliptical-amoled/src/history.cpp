#include "history.h"

#include <Arduino.h>
#include <Preferences.h>

namespace {
constexpr size_t kCapacity = 30;

template <typename Record>
bool readRecords(Preferences& prefs, const char* key, Record* records, size_t& count) {
  count = 0;
  if (!prefs.isKey(key)) return true;
  const size_t bytes = prefs.getBytesLength(key);
  if (!bytes || bytes % sizeof(Record) || bytes > kCapacity * sizeof(Record)) return false;
  if (prefs.getBytes(key, records, bytes) != bytes) return false;
  count = bytes / sizeof(Record);
  return true;
}

bool load(Preferences& prefs, WorkoutRecord* records, size_t& count) {
  if (prefs.isKey("sessions2")) return readRecords(prefs, "sessions2", records, count);
  struct LegacyRecord {
    uint32_t seconds;
    float distanceKm;
    int32_t caloriesKcal;
  };
  static_assert(sizeof(LegacyRecord) == 12, "sessions1 on-flash layout");
  LegacyRecord legacy[kCapacity];
  if (!readRecords(prefs, "sessions1", legacy, count)) return false;
  for (size_t i = 0; i < count; ++i) {
    records[i] = {legacy[i].seconds, legacy[i].distanceKm, legacy[i].caloriesKcal};
  }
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
  return prefs.putBytes("sessions2", records, bytes) == bytes;
}

void printWorkoutHistory() {
  Preferences prefs;
  WorkoutRecord records[kCapacity];
  size_t count;
  Serial.println("active_seconds,distance_km,calories_kcal,started_at_unix_s,avg_rpm,avg_resistance,avg_hr_bpm,max_hr_bpm");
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
    Serial.print(',');
    if (r.startedAtUtc) Serial.print(r.startedAtUtc);
    Serial.print(',');
    if (r.avgRpm >= 0) Serial.print(r.avgRpm, 2);
    Serial.print(',');
    if (r.avgResistance >= 0) Serial.print(r.avgResistance, 2);
    Serial.print(',');
    if (r.avgHeartRate > 0) Serial.print(r.avgHeartRate);
    Serial.print(',');
    if (r.maxHeartRate > 0) Serial.print(r.maxHeartRate);
    Serial.println();
  }
}
