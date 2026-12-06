// Desktop preview of the real firmware UI code (ui.cpp, text.cpp, fonts.h) with sample data.
//   cd firmware/elliptical-amoled
//   c++ -std=c++17 -Itools/preview -Isrc tools/preview/render.cpp src/ui.cpp src/text.cpp -o /tmp/ui_preview
//   mkdir -p preview && /tmp/ui_preview preview
//   python tools/preview/contact_sheet.py preview/workout.png preview workout workout_paused ...
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "ui.h"
#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "CHECK failed at line %d\n", __LINE__); return 1; } } while (0)
uint32_t g_millis = 0;
static Arduino_GFX g;
static const char* g_dir = "preview";
static void save(const char* name) {
  char path[512]; snprintf(path, sizeof path, "%s/%s.ppm", g_dir, name);
  FILE* f = fopen(path, "wb"); fprintf(f, "P6 466 466 255\n");
  for (int i = 0; i < 466 * 466; ++i) { uint16_t c = g.fb[i];
    unsigned char rgb[3] = {(unsigned char)(((c >> 11) & 31) * 255 / 31), (unsigned char)(((c >> 5) & 63) * 255 / 63), (unsigned char)((c & 31) * 255 / 31)};
    fwrite(rgb, 1, 3, f); }
  fclose(f);
}
static DeviceView dev(const char* n, int rssi, bool p) { DeviceView d; d.name = n; d.rssi = rssi; d.preferred = p; return d; }
static WorkoutRecord rec(uint64_t t, uint32_t sec, float m, float kcal, float rpm, float res, int hr, int hrMax) {
  WorkoutRecord r; r.startedAtMs = t; r.seconds = sec; r.distanceM = m; r.caloriesKcal = kcal; r.avgRpm = rpm; r.avgResistance = res; r.avgHeartRate = hr; r.maxHeartRate = hrMax; return r; }
int main(int argc, char** argv) {
  bool stress = false;
  for (int i = 1; i < argc; ++i) {
    if (strcmp(argv[i], "--stress") == 0) stress = true;
    else g_dir = argv[i];
  }
  
  const uint64_t now = 1796294400000ULL;  // 2026-12-03 18:40 Beijing time
  ScanView s; s.spinnerDeg = 0;
  s.devices[0] = dev("Mobee-Elliptical", -58, true); s.devices[1] = dev("Mobee-XXXX", -67, true);
  s.devices[2] = dev("Mi Band 8", -80, false); s.devices[3] = dev("HR-Strap-3F2A", -70, false); s.devices[4] = dev("Living Room Speaker Pro Max", -82, false);
  s.deviceCount = 5;
  s.mode = ScanMode::Scanning; uiDrawScan(g, s); save("scan");
  s.mode = ScanMode::Stopped; uiDrawScan(g, s); save("scan_stopped");
  s.mode = ScanMode::Empty; uiDrawScan(g, s); save("scan_empty");
  s.mode = ScanMode::Unavailable; uiDrawScan(g, s); save("scan_unavailable");
  s.target = s.devices[0]; s.mode = ScanMode::Connecting; uiDrawScan(g, s); save("connecting");
  s.mode = ScanMode::ConnectFail; uiDrawScan(g, s); save("connect_fail");
  OthersView o; o.devices[0] = s.devices[2]; o.devices[1] = s.devices[3]; o.devices[2] = s.devices[4]; o.deviceCount = 3; uiDrawOthers(g, o); save("others");

  WorkoutView w; w.active = true; w.batteryPercent = 86; w.elapsedSeconds = 24 * 60 + 36; w.resistance = 8; w.maxResistance = 25;
  w.canSetResistance = true; w.rpm = 62; w.speedKmh = 9.4f; w.heartRate = 128; w.distanceKm = 3.85f; w.caloriesKcal = 128; w.powerWatt = 96;
  uiDrawWorkout(g, w); save("workout");
  WorkoutView h = w; h.toast = WorkoutToast::Hint; h.toastText = "点时间暂停，长按 3 秒结束"; uiDrawWorkout(g, h); save("workout_hint");
  WorkoutView p = w; p.active = false; p.paused = true; p.rpm = 0; p.speedKmh = 0; p.heartRate = 118; p.powerWatt = 0; uiDrawWorkout(g, p); save("workout_paused");
  WorkoutView d = w; d.reconnecting = true; uiDrawWorkout(g, d); save("workout_disconnected");
  WorkoutView hold = w; hold.holding = true; hold.holdProgress = 0.62f; uiDrawWorkout(g, hold); save("workout_hold");
  WorkoutView mx = w; mx.resistance = 25; mx.heartRate = 131; uiDrawWorkout(g, mx); save("workout_max");
  WorkoutView f = w; f.toast = WorkoutToast::Error; f.toastText = "阻力设置失败，已恢复为 8 级"; uiDrawWorkout(g, f); save("workout_fail");
  WorkoutView nd = w; nd.rpm = -1; nd.speedKmh = -1; nd.heartRate = -1; nd.powerWatt = -1; uiDrawWorkout(g, nd); save("workout_nodata");
  WorkoutView lb = w; lb.batteryPercent = 9; lb.toast = WorkoutToast::Error; lb.toastText = "电量低，请及时充电"; uiDrawWorkout(g, lb); save("workout_lowbattery");
  WorkoutView r40 = w; r40.resistance = 18; r40.maxResistance = 40; r40.heartRate = 136; uiDrawWorkout(g, r40); save("workout_40");
  WorkoutView lg = w; lg.elapsedSeconds = 3930; uiDrawWorkout(g, lg); save("workout_long");
  DoneView dn; dn.elapsedSeconds = 1476; dn.distanceKm = 3.85f; dn.caloriesKcal = 128; uiDrawDone(g, dn); save("done");

  static WorkoutRecord list[6] = {
    rec(now - 20 * 60000ULL, 1476, 3850, 128, 62, 7.6f, 128, 152),
    rec(now - 24 * 3600000ULL - 655 * 60000ULL, 2472, 6940, 214, 60, 7, 0, 0),
    rec(now - 2 * 86400000ULL, 3930, 9830, 327, 64, 9, 131, 160),
    rec(now - 4 * 86400000ULL, 3168, 8100, 268, 61, 8, 125, 150),
    rec(now - 6 * 86400000ULL, 1100, 2690, 92, 58, 6, 0, 0),
    rec(0, 900, 2100, 70, 55, 5, 0, 0)};
  HistoryView hv; hv.load = HistoryLoad::Ready; hv.records = list; hv.loaded = 6; hv.count = 6; hv.nowUtcMs = now; uiDrawHistory(g, hv); save("history");
  hv.scroll = 140; uiDrawHistory(g, hv); save("history_scrolled");
  hv.count = 0; uiDrawHistory(g, hv); save("history_empty");
  hv.load = HistoryLoad::Loading; hv.spinnerDeg = 90; uiDrawHistory(g, hv); save("history_loading");
  hv.load = HistoryLoad::Failed; uiDrawHistory(g, hv); save("history_error");
  DetailView dv; dv.record = list[0]; dv.nowUtcMs = now;
  uiDrawDetail(g, dv); save("detail"); uiDrawDetail2(g, dv); save("detail2");
  DetailView dv2 = dv; dv2.record = list[1]; uiDrawDetail2(g, dv2); save("detail2_nohr");
  DetailView dv3 = dv; dv3.record = list[2]; uiDrawDetail(g, dv3); save("detail_long");
  uiDrawDeleteConfirm(g, dv); save("delete");
  dv.deleteFailed = true; uiDrawDeleteConfirm(g, dv); save("delete_fail");

  if (stress) {
    ScanView es = s;
    es.mode = ScanMode::Empty;
    es.devices[0] = s.devices[2]; es.devices[1] = s.devices[3]; es.devices[2] = s.devices[4];
    es.deviceCount = 3;
    uiDrawScan(g, es); save("stress_scan_empty_others");

    OthersView ov;
    ov.devices[0] = dev("Mobee-Spare-Elliptical", -70, true);
    ov.devices[1] = dev("Mi Band 8", -80, false);
    ov.devices[2] = dev("Living Room Speaker Pro Max", -82, false);
    ov.devices[3] = dev("HR-Strap-3F2A", -65, false);
    ov.deviceCount = 4;
    uiDrawOthers(g, ov); save("stress_others");

    WorkoutView sw = w;
    sw.batteryPercent = 100;
    sw.elapsedSeconds = 7199;  // 1:59:59
    sw.resistance = 40;
    sw.maxResistance = 40;
    sw.heartRate = 188;
    sw.distanceKm = 99.99f;
    sw.caloriesKcal = 999;
    sw.powerWatt = 1280;
    uiDrawWorkout(g, sw); save("stress_workout");

    WorkoutRecord sr = rec(now - 2 * 86400000ULL, 7199, 99990.0f, 999.0f, 98.0f, 32.0f, 188, 198);
    DetailView sdv; sdv.record = sr; sdv.nowUtcMs = now;
    uiDrawDetail(g, sdv); save("stress_detail");
    uiDrawDetail2(g, sdv); save("stress_detail2");
    uiDrawDeleteConfirm(g, sdv); save("stress_delete");
  }

  // Hit-test & formatting assertions
  CHECK(uiFormatDuration(0) == "00:00");
  CHECK(uiFormatDuration(1476) == "24:36");
  CHECK(uiFormatDuration(3930) == "1:05:30");
  CHECK(uiFormatDuration(7199) == "1:59:59");
  bool isToday = false;
  CHECK(uiFormatRecordDate(0, now, &isToday) == "时间未知" && !isToday);
  CHECK(uiFormatRecordDate(now - 60000ULL, now, &isToday) == "今天 18:39" && isToday);
  CHECK(uiFormatRecordDate(now - 86400000ULL, now, &isToday) == "昨天 18:40" && !isToday);
  CHECK(uiListMaxScroll(3) == 0);
  CHECK(uiListMaxScroll(4) == 86);

  s.mode = ScanMode::Scanning;
  CHECK(uiHitTest(UiScreen::Scan, &s, 0, 0, 196, 394, nullptr) == UiAction::ToggleScan);
  CHECK(uiHitTest(UiScreen::Scan, &s, 0, 0, 282, 394, nullptr) == UiAction::ToggleScan);
  CHECK(uiHitTest(UiScreen::Scan, &s, 0, 0, 284, 394, nullptr) == UiAction::OpenHistory);
  CHECK(uiHitTest(UiScreen::Scan, &s, 0, 0, 320, 394, nullptr) == UiAction::OpenHistory);
  CHECK(uiHitTest(UiScreen::Scan, &s, 0, 0, 233, 320, nullptr) == UiAction::OpenOthers);
  s.mode = ScanMode::Empty;
  CHECK(uiHitTest(UiScreen::Scan, &s, 0, 0, 233, 320, nullptr) == UiAction::OpenOthers);
  s.mode = ScanMode::ConnectFail;
  CHECK(uiHitTest(UiScreen::Scan, &s, 0, 0, 282, 362, nullptr) == UiAction::RetryConnect);
  CHECK(uiHitTest(UiScreen::Scan, &s, 0, 0, 284, 362, nullptr) == UiAction::Back);
  CHECK(uiHitTest(UiScreen::History, nullptr, 0, -1, 282, 354, nullptr) == UiAction::Retry);
  CHECK(uiHitTest(UiScreen::History, nullptr, 0, -1, 284, 354, nullptr) == UiAction::Back);

  int row = -1;
  CHECK(uiHitTest(UiScreen::History, nullptr, 0, 6, 200, kListTop + 10, &row) == UiAction::ListRow && row == 0);
  CHECK(uiHitTest(UiScreen::Detail, nullptr, 0, 0, 161, 380, nullptr) == UiAction::Back);
  CHECK(uiHitTest(UiScreen::Detail, nullptr, 0, 0, 233, 380, nullptr) == UiAction::NextPage);
  CHECK(uiHitTest(UiScreen::Detail2, nullptr, 0, 0, 233, 380, nullptr) == UiAction::PrevPage);
  CHECK(uiHitTest(UiScreen::Detail, nullptr, 0, 0, 305, 380, nullptr) == UiAction::Delete);
  CHECK(uiHitTest(UiScreen::DeleteConfirm, nullptr, 0, 0, 157, 354, nullptr) == UiAction::CancelDelete);
  CHECK(uiHitTest(UiScreen::DeleteConfirm, nullptr, 0, 0, 309, 354, nullptr) == UiAction::ConfirmDelete);
  return 0;
}
