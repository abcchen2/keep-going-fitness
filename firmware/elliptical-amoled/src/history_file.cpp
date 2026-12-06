#include "history_file.h"

#include <string.h>

namespace historyfile {
namespace {

struct Header {
  char magic[4];
  uint16_t version;
  uint16_t recordSize;
};
static_assert(sizeof(Header) == 8, "record file header layout");

constexpr Header kHeader = {{'K', 'G', 'W', 'H'}, 1, sizeof(WorkoutRecord)};
constexpr size_t kRecord = sizeof(WorkoutRecord);
// Records copied per step when the file is rewritten (2 KB of stack).
constexpr int kChunk = 64;

size_t offsetOf(int fileIndex) { return sizeof(Header) + static_cast<size_t>(fileIndex) * kRecord; }

bool headerOk(const char* path) {
  Header h;
  if (!store::read(path, 0, &h, sizeof(h))) return false;
  return memcmp(h.magic, kHeader.magic, 4) == 0 && h.version == kHeader.version && h.recordSize == kHeader.recordSize;
}

// Whole records in the file at `path` (a trailing partial record is ignored), or -1.
int recordsIn(const char* path) {
  const long bytes = store::size(path);
  if (bytes < static_cast<long>(sizeof(Header))) return -1;
  return static_cast<int>((bytes - sizeof(Header)) / kRecord);
}

// Moves the finished temporary file over the record file. LittleFS renames atomically; the
// remove-then-rename fallback is covered by recover() if power fails in between.
bool replaceWithTmp() {
  if (store::rename(kTmpPath, kPath)) return true;
  return store::remove(kPath) && store::rename(kTmpPath, kPath);
}

// Rewrites the file keeping the first `keep` records (oldest first) except [dropFrom, dropTo).
bool rewrite(int keep, int dropFrom, int dropTo) {
  if (store::exists(kTmpPath) && !store::remove(kTmpPath)) return false;
  if (!store::write(kTmpPath, &kHeader, sizeof(kHeader), false)) return false;
  WorkoutRecord chunk[kChunk];
  int i = 0;
  while (i < keep) {
    if (i >= dropFrom && i < dropTo) {
      i = dropTo;
      continue;
    }
    int n = keep - i;
    if (n > kChunk) n = kChunk;
    if (i < dropFrom && i + n > dropFrom) n = dropFrom - i;
    if (!store::read(kPath, offsetOf(i), chunk, n * kRecord)) return false;
    if (!store::write(kTmpPath, chunk, n * kRecord, true)) return false;
    i += n;
  }
  if (recordsIn(kTmpPath) != keep - (dropTo - dropFrom)) return false;
  return replaceWithTmp();
}

}  // namespace

bool recover() {
  if (store::exists(kTmpPath)) {
    // A rewrite was interrupted. If the record file is still there the temporary copy may be
    // incomplete, so the old file wins; otherwise the copy was finished and only the rename is left.
    if (store::exists(kPath)) {
      if (!store::remove(kTmpPath)) return false;
    } else if (!store::rename(kTmpPath, kPath)) {
      return false;
    }
  }
  if (!store::exists(kPath)) return store::write(kPath, &kHeader, sizeof(kHeader), false);
  if (!headerOk(kPath)) {
    // Not ours or damaged: keep it aside for inspection and start an empty history.
    if (store::exists(kBadPath)) store::remove(kBadPath);
    if (!store::rename(kPath, kBadPath)) return false;
    return store::write(kPath, &kHeader, sizeof(kHeader), false);
  }
  const int n = recordsIn(kPath);
  if (n < 0) return false;
  // A trailing partial record would shift every later append; cut it off.
  if (store::size(kPath) != static_cast<long>(offsetOf(n))) return rewrite(n, 0, 0);
  return true;
}

int count() {
  if (!headerOk(kPath)) return -1;
  return recordsIn(kPath);
}

bool read(int first, WorkoutRecord* out, int max, int& got) {
  got = 0;
  const int n = count();
  if (n < 0 || first < 0 || max < 0) return false;
  if (first >= n || max == 0) return true;
  int want = n - first;
  if (want > max) want = max;
  // Newest-first indices [first, first + want) are file indices [n - first - want, n - first).
  const int lo = n - first - want;
  if (!store::read(kPath, offsetOf(lo), out, want * kRecord)) return false;
  for (int a = 0, b = want - 1; a < b; ++a, --b) {
    const WorkoutRecord t = out[a];
    out[a] = out[b];
    out[b] = t;
  }
  got = want;
  return true;
}

bool append(const WorkoutRecord& record, int capacity) {
  const int n = count();
  if (n < 0 || capacity < 1) return false;
  if (n >= capacity && !rewrite(n, 0, n - capacity + 1)) return false;
  return store::write(kPath, &record, kRecord, true);
}

bool remove(int index, const WorkoutRecord& expected) {
  const int n = count();
  if (n < 0 || index < 0 || index >= n) return false;
  const int fileIndex = n - 1 - index;
  WorkoutRecord current;
  if (!store::read(kPath, offsetOf(fileIndex), &current, kRecord)) return false;
  if (memcmp(&current, &expected, kRecord) != 0) return false;
  return rewrite(n, fileIndex, fileIndex + 1);
}

}  // namespace historyfile
