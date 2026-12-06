#pragma once

// Workout history as one record file: an 8-byte header, then 32-byte WorkoutRecords, oldest first.
// Indices in this API are newest first (0 = latest workout), like the history list.
// Plain C++ on top of the store:: primitives so it can be tested on a desktop.

#include <stddef.h>
#include <stdint.h>

#include "history_record.h"

// File primitives: LittleFS on the board (history.cpp), stdio in the desktop test.
namespace store {
bool exists(const char* path);
bool remove(const char* path);
bool rename(const char* from, const char* to);
long size(const char* path);  // -1 when the file cannot be opened
bool read(const char* path, size_t offset, void* data, size_t len);
bool write(const char* path, const void* data, size_t len, bool append);  // creates the file
}  // namespace store

namespace historyfile {
constexpr const char* kPath = "/workouts.bin";
constexpr const char* kTmpPath = "/workouts.tmp";
constexpr const char* kBadPath = "/workouts.bad";

// Finishes or drops an interrupted rewrite, sets aside a file with a broken header and creates an
// empty file when there is none. Call once after mounting.
bool recover();
// Number of records, or -1 when the file cannot be read.
int count();
// Up to `max` records starting at newest-first index `first`, newest first.
bool read(int first, WorkoutRecord* out, int max, int& got);
// Appends a record; drops the oldest ones first when `capacity` would be exceeded.
bool append(const WorkoutRecord& record, int capacity);
// Deletes the record at `index` if it still matches `expected` (guards against a stale list).
bool remove(int index, const WorkoutRecord& expected);
}  // namespace historyfile
