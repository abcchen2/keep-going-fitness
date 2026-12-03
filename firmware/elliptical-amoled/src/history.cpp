#include "history.h"

#include <Arduino.h>
#include <Preferences.h>

namespace {
constexpr size_t kCapacity = kWorkoutHistoryCapacity;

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
  if (prefs.isKey("sessions3")) return readRecords(prefs, "sessions3", records, count);

  if (prefs.isKey("sessions2")) {
    struct RecordV2 {
      uint32_t seconds;
      float distanceKm;
      int32_t caloriesKcal;
      uint32_t startedAtUtc;
      float avgRpm;
      float avgResistance;
      int16_t avgHeartRate;
      int16_t maxHeartRate;
    };
    static_assert(sizeof(RecordV2) == 28, "sessions2 on-flash layout");
    RecordV2 v2[kCapacity];
    if (!readRecords(prefs, "sessions2", v2, count)) return false;
    for (size_t i = 0; i < count; ++i) {
      records[i] = WorkoutRecord{};
      records[i].startedAtMs = static_cast<uint64_t>(v2[i].startedAtUtc) * 1000ULL;
      records[i].seconds = v2[i].seconds;
      records[i].distanceM = v2[i].distanceKm >= 0 ? v2[i].distanceKm * 1000.0f : -1.0f;
      records[i].caloriesKcal = v2[i].caloriesKcal >= 0 ? static_cast<float>(v2[i].caloriesKcal) : -1.0f;
      records[i].avgRpm = v2[i].avgRpm;
      records[i].avgResistance = v2[i].avgResistance;
      records[i].avgHeartRate = v2[i].avgHeartRate;
      records[i].maxHeartRate = v2[i].maxHeartRate;
    }
    return true;
  }

  struct LegacyRecord {
    uint32_t seconds;
    float distanceKm;
    int32_t caloriesKcal;
  };
  static_assert(sizeof(LegacyRecord) == 12, "sessions1 on-flash layout");
  LegacyRecord legacy[kCapacity];
  if (!readRecords(prefs, "sessions1", legacy, count)) return false;
  for (size_t i = 0; i < count; ++i) {
    records[i] = WorkoutRecord{};
    records[i].seconds = legacy[i].seconds;
    records[i].distanceM = legacy[i].distanceKm >= 0 ? legacy[i].distanceKm * 1000.0f : -1.0f;
    records[i].caloriesKcal = legacy[i].caloriesKcal >= 0 ? static_cast<float>(legacy[i].caloriesKcal) : -1.0f;
  }
  return true;
}
}  // namespace

bool saveWorkout(const WorkoutRecord& record) {
  Preferences prefs;
  WorkoutRecord records[kCapacity];
  size_t count;
  if (!prefs.begin("workouts") || !load(prefs, records, count)) return false;
  count = min(count + 1, kCapacity);
  memmove(records + 1, records, (count - 1) * sizeof(record));
  records[0] = record;
  const size_t bytes = count * sizeof(record);
  return prefs.putBytes("sessions3", records, bytes) == bytes;
}

bool loadWorkouts(WorkoutRecord* records, int& count) {
  count = 0;
  Preferences prefs;
  if (!prefs.begin("workouts", true)) {
    // The namespace does not exist until the first save: that is an empty history, not an error.
    return true;
  }
  size_t loaded = 0;
  const bool ok = load(prefs, records, loaded);
  count = ok ? static_cast<int>(loaded) : 0;
  return ok;
}

bool deleteWorkout(int index, const WorkoutRecord& expected) {
  Preferences prefs;
  WorkoutRecord records[kCapacity];
  size_t count;
  if (!prefs.begin("workouts") || !load(prefs, records, count)) return false;
  if (index < 0 || static_cast<size_t>(index) >= count) return false;
  if (memcmp(&records[index], &expected, sizeof(WorkoutRecord)) != 0) return false;
  memmove(records + index, records + index + 1, (count - index - 1) * sizeof(WorkoutRecord));
  --count;
  if (count == 0) {
    // Remove legacy keys too, otherwise load() would fall back to them.
    for (const char* key : {"sessions3", "sessions2", "sessions1"}) {
      if (prefs.isKey(key) && !prefs.remove(key)) return false;
    }
    return true;
  }
  const size_t bytes = count * sizeof(WorkoutRecord);
  return prefs.putBytes("sessions3", records, bytes) == bytes;
}

void printWorkoutHistory() {
  Preferences prefs;
  WorkoutRecord records[kCapacity];
  size_t count;
  Serial.println("t,sec,m,kcal,rpm,res,hr,hrMax");
  if (!prefs.begin("workouts", true)) return;
  if (!load(prefs, records, count)) {
    Serial.println("[HISTORY] read failed");
    return;
  }
  for (size_t i = 0; i < count; ++i) {
    const auto& r = records[i];
    if (r.startedAtMs) Serial.printf("%llu", static_cast<unsigned long long>(r.startedAtMs));
    Serial.print(',');
    Serial.printf("%lu,", static_cast<unsigned long>(r.seconds));
    if (r.distanceM >= 0) Serial.printf("%.1f", r.distanceM);
    Serial.print(',');
    if (r.caloriesKcal >= 0) Serial.printf("%.1f", r.caloriesKcal);
    Serial.print(',');
    if (r.avgRpm >= 0) Serial.printf("%.2f", r.avgRpm);
    Serial.print(',');
    if (r.avgResistance >= 0) Serial.printf("%.2f", r.avgResistance);
    Serial.print(',');
    if (r.avgHeartRate > 0) Serial.print(r.avgHeartRate);
    Serial.print(',');
    if (r.maxHeartRate > 0) Serial.print(r.maxHeartRate);
    Serial.println();
  }
}

void printWorkoutHistoryJson() {
  Preferences prefs;
  WorkoutRecord records[kCapacity];
  size_t count = 0;
  if (!prefs.begin("workouts", true) || !load(prefs, records, count)) {
    Serial.println("[]");
    return;
  }
  Serial.print('[');
  for (size_t i = 0; i < count; ++i) {
    if (i > 0) Serial.print(',');
    const auto& r = records[i];
    Serial.print("{\"t\":");
    if (r.startedAtMs) {
      Serial.printf("%llu", static_cast<unsigned long long>(r.startedAtMs));
    } else {
      Serial.print("null");
    }
    Serial.printf(",\"sec\":%lu,\"m\":", static_cast<unsigned long>(r.seconds));
    if (r.distanceM >= 0) Serial.printf("%.1f", r.distanceM);
    else Serial.print("null");
    Serial.print(",\"kcal\":");
    if (r.caloriesKcal >= 0) Serial.printf("%.1f", r.caloriesKcal);
    else Serial.print("null");
    Serial.print(",\"rpm\":");
    if (r.avgRpm >= 0) Serial.printf("%.2f", r.avgRpm);
    else Serial.print("null");
    Serial.print(",\"res\":");
    if (r.avgResistance >= 0) Serial.printf("%.2f", r.avgResistance);
    else Serial.print("null");
    Serial.print(",\"hr\":");
    if (r.avgHeartRate > 0) Serial.print(r.avgHeartRate);
    else Serial.print("null");
    Serial.print(",\"hrMax\":");
    if (r.maxHeartRate > 0) Serial.print(r.maxHeartRate);
    else Serial.print("null");
    Serial.print('}');
  }
  Serial.println(']');
}
