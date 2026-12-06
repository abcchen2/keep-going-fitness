#pragma once

#include <Arduino.h>
#include <Arduino_GFX_Library.h>

#include "history.h"

// Plain view models: the UI draws only from these, so it can also be rendered on a desktop for previews.

struct DeviceView {
  String name;
  int rssi = -127;
  uint8_t signalLevel = 0;  // 0 = derive from rssi; 1..3 = smoothed level with hysteresis
  bool preferred = false;
};

enum class ScanMode : uint8_t {
  Scanning,     // 正在扫描
  Stopped,      // 已停止扫描
  Empty,        // 未找到设备
  Unavailable,  // 蓝牙不可用
  Connecting,   // 正在连接
  ConnectFail,  // 连接失败
};

struct ScanView {
  ScanMode mode = ScanMode::Scanning;
  static constexpr int kMaxDevices = 16;
  DeviceView devices[kMaxDevices];
  int deviceCount = 0;
  DeviceView target;   // device shown on the connecting / connect-failed screens
  float spinnerDeg = 0;
};

struct OthersView {
  static constexpr int kMaxDevices = 16;
  DeviceView devices[kMaxDevices];
  int deviceCount = 0;
  int scroll = 0;
};

enum class WorkoutToast : uint8_t { None, Error, Hint };

struct WorkoutView {
  bool active = false;
  bool paused = false;        // manual or automatic pause
  bool reconnecting = false;
  bool holding = false;       // long-press-to-end in progress
  float holdProgress = 0;     // 0..1 once the hold is visible
  int batteryPercent = -1;
  long elapsedSeconds = 0;
  int resistance = 8;
  int minResistance = 1;
  int maxResistance = 25;
  bool canSetResistance = false;
  int rpm = -1;
  float speedKmh = -1;
  int heartRate = -1;
  float distanceKm = -1;
  int caloriesKcal = -1;
  int powerWatt = -1;
  WorkoutToast toast = WorkoutToast::None;
  String toastText;
};

enum class SaveResult : uint8_t { Saved, TooShort, Failed };

struct DoneView {
  long elapsedSeconds = 0;
  float distanceKm = -1;
  int caloriesKcal = -1;
  SaveResult saved = SaveResult::Saved;
};

enum class HistoryLoad : uint8_t { Loading, Ready, Failed };

struct HistoryView {
  HistoryLoad load = HistoryLoad::Loading;
  // A window of the list: records[0 .. loaded) are list rows first .. first + loaded (newest first).
  const WorkoutRecord* records = nullptr;
  int first = 0;
  int loaded = 0;
  int count = 0;  // total records
  int scroll = 0;
  uint64_t nowUtcMs = 0;  // 0 when the clock is not set
  float spinnerDeg = 0;
};

struct DetailView {
  WorkoutRecord record;
  uint64_t nowUtcMs = 0;
  bool deleteFailed = false;
};

enum class UiAction : uint8_t {
  None,
  // Scan
  Card0,
  Card1,
  OpenOthers,
  ToggleScan,
  OpenHistory,
  CancelConnect,
  RetryConnect,
  Back,
  // Lists (history rows, other devices)
  ListRow,
  // Workout
  Decrease,
  Increase,
  TimeArea,
  EndWorkout,
  // History / detail
  Retry,
  NextPage,
  PrevPage,
  Delete,
  ConfirmDelete,
  CancelDelete,
  Finish,
};

enum class UiScreen : uint8_t {
  Scan,
  Others,
  Workout,
  WorkoutDisconnected,
  Done,
  History,
  Detail,
  Detail2,
  DeleteConfirm,
};

constexpr int kListTop = 116;
constexpr int kListHeight = 250;
constexpr int kListRowHeight = 78;
constexpr int kListRowPitch = 86;

void uiDrawScan(Arduino_GFX& gfx, const ScanView& view);
void uiDrawOthers(Arduino_GFX& gfx, const OthersView& view);
void uiDrawWorkout(Arduino_GFX& gfx, const WorkoutView& view);
void uiDrawDone(Arduino_GFX& gfx, const DoneView& view);
void uiDrawHistory(Arduino_GFX& gfx, const HistoryView& view);
void uiDrawDetail(Arduino_GFX& gfx, const DetailView& view);
void uiDrawDetail2(Arduino_GFX& gfx, const DetailView& view);
void uiDrawDeleteConfirm(Arduino_GFX& gfx, const DetailView& view);

// Returns the action under (x, y). For ListRow, *row receives the row index (scroll applied).
UiAction uiHitTest(UiScreen screen, const ScanView* scan, int scroll, int listCount, int x, int y, int* row);
bool uiInTimeArea(int x, int y);
int uiListMaxScroll(int count);

// Formatting shared with the serial log and tests.
String uiFormatDuration(long seconds);
String uiFormatRecordDate(uint64_t startedAtMs, uint64_t nowUtcMs, bool* isToday);
