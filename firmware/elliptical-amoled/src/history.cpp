#include "history.h"

#include <Arduino.h>
#include <LittleFS.h>
#include <Preferences.h>

#include "history_file.h"

// ----- store:: on LittleFS ----------------------------------------------------------------------
namespace store {
bool exists(const char* path) { return LittleFS.exists(path); }
bool remove(const char* path) { return LittleFS.remove(path); }
bool rename(const char* from, const char* to) { return LittleFS.rename(from, to); }

long size(const char* path) {
  File f = LittleFS.open(path, "r");
  if (!f) return -1;
  const long bytes = static_cast<long>(f.size());
  f.close();
  return bytes;
}

bool read(const char* path, size_t offset, void* data, size_t len) {
  File f = LittleFS.open(path, "r");
  if (!f) return false;
  const bool ok = f.seek(offset) && f.read(static_cast<uint8_t*>(data), len) == len;
  f.close();
  return ok;
}

bool write(const char* path, const void* data, size_t len, bool append) {
  File f = LittleFS.open(path, append ? "a" : "w");
  if (!f) return false;
  const bool ok = f.write(static_cast<const uint8_t*>(data), len) == len;
  f.close();
  return ok;
}
}  // namespace store

namespace {
bool mounted = false;

// ----- Records kept in NVS by older firmware (at most 30, newest first) -------------------------
constexpr size_t kNvsCapacity = 30;
constexpr const char* kNvsKeys[] = {"sessions3", "sessions2", "sessions1"};

template <typename Record>
bool readNvs(Preferences& prefs, const char* key, Record* records, size_t& count) {
  count = 0;
  if (!prefs.isKey(key)) return true;
  const size_t bytes = prefs.getBytesLength(key);
  if (!bytes || bytes % sizeof(Record) || bytes > kNvsCapacity * sizeof(Record)) return false;
  if (prefs.getBytes(key, records, bytes) != bytes) return false;
  count = bytes / sizeof(Record);
  return true;
}

bool loadNvs(Preferences& prefs, WorkoutRecord* records, size_t& count) {
  if (prefs.isKey("sessions3")) return readNvs(prefs, "sessions3", records, count);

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
    RecordV2 v2[kNvsCapacity];
    if (!readNvs(prefs, "sessions2", v2, count)) return false;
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
  LegacyRecord legacy[kNvsCapacity];
  if (!readNvs(prefs, "sessions1", legacy, count)) return false;
  for (size_t i = 0; i < count; ++i) {
    records[i] = WorkoutRecord{};
    records[i].seconds = legacy[i].seconds;
    records[i].distanceM = legacy[i].distanceKm >= 0 ? legacy[i].distanceKm * 1000.0f : -1.0f;
    records[i].caloriesKcal = legacy[i].caloriesKcal >= 0 ? static_cast<float>(legacy[i].caloriesKcal) : -1.0f;
  }
  return true;
}

// True when the newest `count` file records are exactly `records` (newest first).
bool fileStartsWith(const WorkoutRecord* records, size_t count) {
  WorkoutRecord current[kNvsCapacity];
  int got = 0;
  if (!historyfile::read(0, current, static_cast<int>(count), got) || got != static_cast<int>(count)) return false;
  return memcmp(current, records, count * sizeof(WorkoutRecord)) == 0;
}

// Moves NVS records into the record file. Firmware before the LittleFS history kept them there,
// and an older firmware flashed again later would add new ones. NVS is cleared only once the
// file holds them, and a migration interrupted after the copy is not repeated.
void migrateNvs() {
  Preferences prefs;
  if (!prefs.begin("workouts", false)) return;
  WorkoutRecord records[kNvsCapacity];
  size_t count = 0;
  if (!loadNvs(prefs, records, count)) {
    Serial.println("[HISTORY] NVS records unreadable; left in place");
    prefs.end();
    return;
  }
  if (count > 0 && !fileStartsWith(records, count)) {
    for (size_t i = count; i-- > 0;) {  // oldest first
      if (!historyfile::append(records[i], kWorkoutHistoryCapacity)) {
        Serial.println("[HISTORY] NVS migration failed; NVS kept");
        prefs.end();
        return;
      }
    }
    if (!fileStartsWith(records, count)) {
      Serial.println("[HISTORY] NVS migration check failed; NVS kept");
      prefs.end();
      return;
    }
    Serial.printf("[HISTORY] moved %u records from NVS\n", static_cast<unsigned>(count));
  }
  for (const char* key : kNvsKeys) {
    if (prefs.isKey(key)) prefs.remove(key);
  }
  prefs.end();
}

bool ready() {
  if (mounted) return true;
  // formatOnFail: a partition that was never used (or not LittleFS) is formatted on first mount.
  if (!LittleFS.begin(true, "/littlefs", 4, "spiffs")) {
    Serial.println("[HISTORY] LittleFS mount failed");
    return false;
  }
  if (!historyfile::recover()) {
    Serial.println("[HISTORY] record file recovery failed");
    LittleFS.end();
    return false;
  }
  mounted = true;
  migrateNvs();
  const int count = historyfile::count();
  Serial.printf("[HISTORY] %d records, %u of %u KB used\n", count,
                static_cast<unsigned>(LittleFS.usedBytes() / 1024), static_cast<unsigned>(LittleFS.totalBytes() / 1024));
  return true;
}

// Calls `print` for every record, newest first, a page at a time.
template <typename Print>
bool forEachRecord(Print print) {
  if (!ready()) return false;
  const int total = historyfile::count();
  if (total < 0) return false;
  WorkoutRecord page[32];
  for (int first = 0; first < total; first += 32) {
    int got = 0;
    if (!historyfile::read(first, page, 32, got)) return false;
    for (int i = 0; i < got; ++i) print(first + i, page[i]);
  }
  return true;
}
}  // namespace

bool historyBegin() { return ready(); }

bool saveWorkout(const WorkoutRecord& record) {
  return ready() && historyfile::append(record, kWorkoutHistoryCapacity);
}

int workoutCount() { return ready() ? historyfile::count() : -1; }

bool loadWorkouts(int first, WorkoutRecord* records, int max, int& count) {
  count = 0;
  return ready() && historyfile::read(first, records, max, count);
}

bool deleteWorkout(int index, const WorkoutRecord& expected) {
  return ready() && historyfile::remove(index, expected);
}

void printWorkoutHistory() {
  Serial.println("t,sec,m,kcal,rpm,res,hr,hrMax");
  const bool ok = forEachRecord([](int, const WorkoutRecord& r) {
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
  });
  if (!ok) Serial.println("[HISTORY] read failed");
}

void printWorkoutHistoryJson() {
  Serial.print('[');
  forEachRecord([](int index, const WorkoutRecord& r) {
    if (index > 0) Serial.print(',');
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
  });
  Serial.println(']');
}
