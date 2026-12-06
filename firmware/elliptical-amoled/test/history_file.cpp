// Desktop test for the workout record file (src/history_file.cpp) with store:: on stdio.
//   c++ -std=c++17 -Isrc test/history_file.cpp src/history_file.cpp -o /tmp/history_file && /tmp/history_file
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>

#include "history_file.h"

namespace fs = std::filesystem;

namespace {
fs::path root;
std::string at(const char* path) { return (root / (path + 1)).string(); }
int failures = 0;

#define CHECK(cond)                                                     \
  do {                                                                  \
    if (!(cond)) {                                                      \
      std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);       \
      ++failures;                                                       \
    }                                                                   \
  } while (0)

WorkoutRecord rec(uint32_t seconds) {
  WorkoutRecord r;
  r.startedAtMs = 1700000000000ULL + seconds;
  r.seconds = seconds;
  r.distanceM = seconds * 2.0f;
  return r;
}

void reset() {
  fs::remove_all(root);
  fs::create_directories(root);
}

// Newest-first seconds of the whole file, e.g. "5,4,3".
std::string list() {
  const int n = historyfile::count();
  if (n < 0) return "ERR";
  std::string s;
  for (int i = 0; i < n; ++i) {
    WorkoutRecord r;
    int got = 0;
    if (!historyfile::read(i, &r, 1, got) || got != 1) return "ERR";
    s += (i ? "," : "") + std::to_string(r.seconds);
  }
  return s;
}
}  // namespace

namespace store {
bool exists(const char* path) { return fs::exists(at(path)); }
bool remove(const char* path) { return fs::remove(at(path)); }
bool rename(const char* from, const char* to) {
  std::error_code ec;
  fs::rename(at(from), at(to), ec);  // replaces `to`, like LittleFS
  return !ec;
}
long size(const char* path) {
  std::error_code ec;
  const auto n = fs::file_size(at(path), ec);
  return ec ? -1 : static_cast<long>(n);
}
bool read(const char* path, size_t offset, void* data, size_t len) {
  FILE* f = std::fopen(at(path).c_str(), "rb");
  if (!f) return false;
  const bool ok = std::fseek(f, static_cast<long>(offset), SEEK_SET) == 0 && std::fread(data, 1, len, f) == len;
  std::fclose(f);
  return ok;
}
bool write(const char* path, const void* data, size_t len, bool append) {
  FILE* f = std::fopen(at(path).c_str(), append ? "ab" : "wb");
  if (!f) return false;
  const bool ok = std::fwrite(data, 1, len, f) == len;
  std::fclose(f);
  return ok;
}
}  // namespace store

int main() {
  root = fs::temp_directory_path() / "kg_history_file_test";

  // Empty start, append, newest-first reads.
  reset();
  CHECK(historyfile::recover());
  CHECK(historyfile::count() == 0);
  CHECK(store::size(historyfile::kPath) == 8);
  for (uint32_t s = 1; s <= 5; ++s) CHECK(historyfile::append(rec(s), 100));
  CHECK(list() == "5,4,3,2,1");
  {
    WorkoutRecord page[3];
    int got = 0;
    CHECK(historyfile::read(1, page, 3, got) && got == 3);
    CHECK(page[0].seconds == 4 && page[1].seconds == 3 && page[2].seconds == 2);
    CHECK(historyfile::read(4, page, 3, got) && got == 1 && page[0].seconds == 1);
    CHECK(historyfile::read(5, page, 3, got) && got == 0);
    CHECK(page[0].distanceM == 2.0f && page[0].startedAtMs == 1700000000001ULL);
  }

  // Delete by newest-first index, guarded by the expected record.
  CHECK(!historyfile::remove(1, rec(3)));  // stale list: index 1 is 4
  CHECK(list() == "5,4,3,2,1");
  CHECK(historyfile::remove(1, rec(4)));
  CHECK(list() == "5,3,2,1");
  CHECK(historyfile::remove(3, rec(1)));  // oldest
  CHECK(historyfile::remove(0, rec(5)));  // newest
  CHECK(list() == "3,2");
  CHECK(!historyfile::remove(2, rec(2)));  // out of range
  CHECK(!store::exists(historyfile::kTmpPath));

  // Capacity drops the oldest records.
  reset();
  CHECK(historyfile::recover());
  for (uint32_t s = 1; s <= 7; ++s) CHECK(historyfile::append(rec(s), 4));
  CHECK(list() == "7,6,5,4");

  // Rewrites larger than one copy chunk (64 records).
  reset();
  CHECK(historyfile::recover());
  for (uint32_t s = 1; s <= 150; ++s) CHECK(historyfile::append(rec(s), 1000));
  CHECK(historyfile::remove(100, rec(50)));
  CHECK(historyfile::count() == 149);
  {
    WorkoutRecord r;
    int got = 0;
    CHECK(historyfile::read(99, &r, 1, got) && r.seconds == 51);
    CHECK(historyfile::read(100, &r, 1, got) && r.seconds == 49);
    CHECK(historyfile::read(148, &r, 1, got) && r.seconds == 1);
  }
  for (uint32_t s = 151; s <= 160; ++s) CHECK(historyfile::append(rec(s), 140));
  CHECK(historyfile::count() == 140);
  {
    WorkoutRecord r;
    int got = 0;
    CHECK(historyfile::read(0, &r, 1, got) && r.seconds == 160);
    CHECK(historyfile::read(139, &r, 1, got) && r.seconds == 20);
  }

  // Recovery: a leftover temp file next to the record file is an unfinished copy and is dropped.
  reset();
  CHECK(historyfile::recover());
  CHECK(historyfile::append(rec(1), 10) && historyfile::append(rec(2), 10));
  CHECK(store::write(historyfile::kTmpPath, "junk", 4, false));
  CHECK(historyfile::recover());
  CHECK(!store::exists(historyfile::kTmpPath));
  CHECK(list() == "2,1");

  // Recovery: only the temp file left (power lost between remove and rename) is a finished copy.
  fs::copy_file(at(historyfile::kPath), at(historyfile::kTmpPath));
  CHECK(store::remove(historyfile::kPath));
  CHECK(historyfile::recover());
  CHECK(list() == "2,1");

  // Recovery: a trailing partial record is cut off.
  CHECK(store::write(historyfile::kPath, "abc", 3, true));
  CHECK(historyfile::recover());
  CHECK(store::size(historyfile::kPath) == 8 + 2 * 32);
  CHECK(historyfile::append(rec(3), 10));
  CHECK(list() == "3,2,1");

  // Recovery: a file with a foreign header is set aside, not overwritten.
  CHECK(store::write(historyfile::kPath, "NOT A HISTORY FILE", 18, false));
  CHECK(historyfile::count() == -1);
  CHECK(historyfile::recover());
  CHECK(store::exists(historyfile::kBadPath));
  CHECK(historyfile::count() == 0);

  fs::remove_all(root);
  if (failures) {
    std::printf("%d check(s) failed\n", failures);
    return 1;
  }
  std::printf("history_file: all checks passed\n");
  return 0;
}
