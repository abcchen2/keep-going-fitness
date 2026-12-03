#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <type_traits>

#define PROGMEM
#define DEG_TO_RAD 0.017453292519943295f
extern uint32_t g_millis;
inline uint32_t millis() { return g_millis; }

template <class T, class U> auto min(T a, U b) -> typename std::common_type<T, U>::type { return a < b ? a : b; }
template <class T, class U> auto max(T a, U b) -> typename std::common_type<T, U>::type { return a > b ? a : b; }
template <class T, class L, class H> T constrain(T v, L lo, H hi) { return v < lo ? (T)lo : (v > hi ? (T)hi : v); }

class String {
 public:
  String() {}
  String(const char* s) : s_(s ? s : "") {}
  String(const std::string& s) : s_(s) {}
  String(char c) : s_(1, c) {}
  String(int v) : s_(std::to_string(v)) {}
  String(long v) : s_(std::to_string(v)) {}
  String(unsigned v) : s_(std::to_string(v)) {}
  String(unsigned long v) : s_(std::to_string(v)) {}
  size_t length() const { return s_.size(); }
  char operator[](size_t i) const { return i < s_.size() ? s_[i] : 0; }
  String substring(size_t a) const { return a >= s_.size() ? String() : String(s_.substr(a)); }
  String substring(size_t a, size_t b) const { return String(s_.substr(a, b - a)); }
  const char* c_str() const { return s_.c_str(); }
  int indexOf(const char* t) const { auto p = s_.find(t); return p == std::string::npos ? -1 : (int)p; }
  String& operator+=(const String& o) { s_ += o.s_; return *this; }
  friend String operator+(const String& a, const String& b) { return String(a.s_ + b.s_); }
  friend String operator+(const String& a, const char* b) { return String(a.s_ + b); }
  friend String operator+(const char* a, const String& b) { return String(std::string(a) + b.s_); }
  bool operator==(const String& o) const { return s_ == o.s_; }
  bool operator==(const char* o) const { return s_ == o; }
  bool operator!=(const String& o) const { return s_ != o.s_; }
 private:
  std::string s_;
};
