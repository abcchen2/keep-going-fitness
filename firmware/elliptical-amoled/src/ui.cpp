#include "ui.h"

#include <math.h>

#include "fonts.h"
#include "text.h"

namespace {
constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

constexpr uint16_t kBlack = RGB565_BLACK;
constexpr uint16_t kWhite = RGB565_WHITE;
constexpr uint16_t kLime = rgb(0xCC, 0xFF, 0x33);
constexpr uint16_t kLimeDim = rgb(0x8F, 0xB3, 0x24);
constexpr uint16_t kAmber = rgb(0xFF, 0xB7, 0x4D);
constexpr uint16_t kLightGray = rgb(0xB4, 0xBA, 0xC2);
constexpr uint16_t kMidGray = rgb(0x9A, 0xA0, 0xA8);
constexpr uint16_t kCard = rgb(0x18, 0x1A, 0x1D);
constexpr uint16_t kButton = rgb(0x1D, 0x20, 0x24);
constexpr uint16_t kTrack = rgb(0x1C, 0x1F, 0x18);
constexpr uint16_t kRingOff = rgb(0x2A, 0x2E, 0x24);
constexpr uint16_t kOutline = rgb(0x4A, 0x4D, 0x52);
constexpr uint16_t kDisabled = rgb(0x35, 0x38, 0x3B);

void drawArcSpan(Arduino_GFX& gfx, float start, float end, int16_t outer, int16_t inner, uint16_t color) {
  const float sweep = end - start;
  start = fmodf(start, 360.0f);
  if (start < 0) start += 360.0f;
  end = start + sweep;
  for (float angle = start; angle < end; angle += 2.0f) {
    const float next = min(end, angle + 2.0f);
    const float a = angle * DEG_TO_RAD;
    const float b = next * DEG_TO_RAD;
    const int outerStartX = 233 + lroundf(cosf(a) * outer);
    const int outerStartY = 233 + lroundf(sinf(a) * outer);
    const int outerEndX = 233 + lroundf(cosf(b) * outer);
    const int outerEndY = 233 + lroundf(sinf(b) * outer);
    const int innerStartX = 233 + lroundf(cosf(a) * inner);
    const int innerStartY = 233 + lroundf(sinf(a) * inner);
    const int innerEndX = 233 + lroundf(cosf(b) * inner);
    const int innerEndY = 233 + lroundf(sinf(b) * inner);
    gfx.fillTriangle(outerStartX, outerStartY, outerEndX, outerEndY, innerEndX, innerEndY, color);
    gfx.fillTriangle(outerStartX, outerStartY, innerEndX, innerEndY, innerStartX, innerStartY, color);
  }
}

void drawBluetooth(Arduino_GFX& gfx, int x, int y, uint16_t color) {
  const int middle = x + 13;
  gfx.drawLine(middle, y, middle, y + 32, color);
  gfx.drawLine(middle, y, x + 24, y + 8, color);
  gfx.drawLine(x + 24, y + 8, x + 4, y + 25, color);
  gfx.drawLine(middle, y + 32, x + 24, y + 24, color);
  gfx.drawLine(x + 24, y + 24, x + 4, y + 7, color);
  gfx.drawLine(middle + 1, y, middle + 1, y + 32, color);
}

void drawScanTitle(Arduino_GFX& gfx, const String& title) {
  const int textWidth = measureText(title, kFont32).width;
  const int start = 233 - (26 + 12 + textWidth) / 2;
  drawBluetooth(gfx, start, 46, kLime);
  drawTextTop(gfx, start + 38, 50, title, kFont32, kLime);
}

const char* signalText(int rssi) {
  if (rssi >= -60) return "强";
  if (rssi >= -75) return "中";
  return "弱";
}

int signalBars(int rssi) {
  if (rssi >= -60) return 3;
  if (rssi >= -75) return 2;
  return 1;
}

void drawSignal(Arduino_GFX& gfx, int x, int baseline, int rssi, uint16_t active, uint16_t inactive) {
  const int heights[] = {12, 20, 28};
  const int activeBars = signalBars(rssi);
  for (int i = 0; i < 3; ++i) {
    gfx.fillRoundRect(x + i * 11, baseline - heights[i], 7, heights[i], 2,
                      i < activeBars ? active : inactive);
  }
}

int preferredCount(const BleState& state) {
  int count = 0;
  for (int i = 0; i < state.deviceCount; ++i) count += state.devices[i].preferred ? 1 : 0;
  return count;
}

int otherDeviceCount(const BleState& state) {
  return state.deviceCount - min(2, preferredCount(state));
}

int visibleDevices(const BleState& state, bool otherPage, int page, int* output) {
  if (!otherPage) {
    int count = 0;
    for (int i = 0; i < state.deviceCount && count < 2; ++i) {
      if (state.devices[i].preferred) output[count++] = i;
    }
    return count;
  }

  int preferredSkipped = 0;
  int otherPosition = 0;
  int count = 0;
  const int first = page * 2;
  for (int i = 0; i < state.deviceCount; ++i) {
    const bool onPreferredPage = state.devices[i].preferred && preferredSkipped < 2;
    if (state.devices[i].preferred) ++preferredSkipped;
    if (onPreferredPage) continue;
    if (otherPosition >= first && count < 2) output[count++] = i;
    ++otherPosition;
  }
  return count;
}

void drawDeviceCard(Arduino_GFX& gfx, const ScannedDevice& device, int slot, bool recommended) {
  const int y = 100 + slot * 100;
  const uint16_t background = recommended ? kLime : kCard;
  const uint16_t primary = recommended ? kBlack : kWhite;
  const uint16_t secondary = recommended ? kBlack : kLightGray;
  gfx.fillRoundRect(48, y, 370, 90, 30, background);
  drawTextTop(gfx, 72, y + 13, fitText(device.name, kFont32, 270), kFont32, primary);
  const String subtitle = String(device.preferred ? "椭圆机" : "蓝牙设备") + " · 信号" + signalText(device.rssi);
  drawTextTop(gfx, 72, y + 55, subtitle, kFont20, secondary);
  drawSignal(gfx, 366, y + 62, device.rssi, recommended ? kBlack : kLime,
             recommended ? kLimeDim : kDisabled);
}

void drawPillButton(Arduino_GFX& gfx, const String& text, bool scanning, bool back) {
  gfx.drawRoundRect(133, 360, 200, 68, 34, kOutline);
  gfx.drawRoundRect(134, 361, 198, 66, 33, kOutline);
  const TextMetrics metrics = measureText(text, kFont26);
  const int contentWidth = 22 + 12 + metrics.width;
  const int start = 233 - contentWidth / 2;
  const int iconY = 394;
  if (back) {
    gfx.drawLine(start + 18, iconY - 10, start + 4, iconY, kWhite);
    gfx.drawLine(start + 4, iconY, start + 18, iconY + 10, kWhite);
    gfx.drawLine(start + 18, iconY - 9, start + 5, iconY, kWhite);
    gfx.drawLine(start + 5, iconY, start + 18, iconY + 9, kWhite);
  } else if (scanning) {
    gfx.fillRoundRect(start + 3, iconY - 10, 20, 20, 3, kWhite);
  } else {
    gfx.fillArc(start + 13, iconY, 11, 8, 35, 320, kWhite);
    gfx.fillTriangle(start + 20, iconY - 12, start + 25, iconY - 4, start + 16, iconY - 3, kWhite);
  }
  const int top = 360 + (68 - (metrics.bottom - metrics.top)) / 2;
  drawTextTop(gfx, start + 34, top, text, kFont26, kWhite);
}

void drawValueUnit(Arduino_GFX& gfx, int centerX, int top, const String& value,
                   const String& unit, const EmbeddedFont& valueFont) {
  const TextMetrics valueMetrics = measureText(value, valueFont);
  const int totalWidth = valueMetrics.width + 8 + measureText(unit, kFont20).width;
  const int start = centerX - totalWidth / 2;
  const int baseline = top - fontCapTop(valueFont);
  drawText(gfx, start, baseline, value, valueFont, kWhite);
  drawText(gfx, start + valueMetrics.width + 8, baseline, unit, kFont20, kMidGray);
}

String formatTime(long seconds) {
  if (seconds < 0) seconds = 0;
  char buffer[16];
  if (seconds >= 3600) {
    snprintf(buffer, sizeof(buffer), "%02ld:%02ld:%02ld", seconds / 3600, (seconds / 60) % 60, seconds % 60);
  } else {
    snprintf(buffer, sizeof(buffer), "%02ld:%02ld", seconds / 60, seconds % 60);
  }
  return String(buffer);
}

String formatFloat(float value, int decimals) {
  if (value < 0) return "--";
  char buffer[20];
  snprintf(buffer, sizeof(buffer), decimals == 1 ? "%.1f" : "%.2f", value);
  return String(buffer);
}

String formatInt(int value) {
  return value < 0 ? String("--") : String(value);
}

String formatDistance(float value) {
  if (value < 0) return "--";
  char buffer[20];
  if (value >= 1000) {
    snprintf(buffer, sizeof(buffer), "%.0f", value);
  } else if (value >= 100) {
    snprintf(buffer, sizeof(buffer), "%.1f", value);
  } else {
    snprintf(buffer, sizeof(buffer), "%.2f", value);
  }
  return String(buffer);
}

void drawBottomValue(Arduino_GFX& gfx, int centerX, const String& value) {
  if (measureText(value, kFont30).width <= 82) {
    drawNumberCentered(gfx, centerX, 366, value, kFont30, kWhite);
  } else {
    drawNumberCentered(gfx, centerX, 372, value, kFont20, kWhite);
  }
}

void drawResistanceRing(Arduino_GFX& gfx, const WorkoutView& view) {
  const int segments = constrain(view.maxResistance, 1, 40);
  const int active = view.resistance < 0 ? 0 : constrain(view.resistance, 0, segments);
  const float step = 270.0f / segments;
  const float gap = min(1.3f, step * 0.22f);
  for (int i = 0; i < segments; ++i) {
    const float start = 135.0f + i * step + gap / 2;
    drawArcSpan(gfx, start, start + step - gap, 230, 218, i < active ? kLime : kRingOff);
  }
}

void drawStatusBar(Arduino_GFX& gfx, const WorkoutView& view) {
  String status;
  uint16_t dotColor = kMidGray;
  if (view.error.length()) {
    status = view.error;
    dotColor = kAmber;
  } else if (view.reconnecting) {
    status = "断线重连中";
    dotColor = kAmber;
  } else if (view.active) {
    status = "运动中";
    dotColor = kLime;
  } else if (view.autoPaused) {
    status = "自动暂停";
  } else if (view.paused) {
    status = "已暂停";
  } else {
    status = "点中央开始";
  }
  status = fitText(status, kFont21, 138);
  const String battery = view.batteryPercent >= 0 ? String(view.batteryPercent) + "%" : "--%";
  const int statusWidth = measureText(status, kFont21).width;
  const int batteryWidth = measureText(battery, kFont21).width;
  const int totalWidth = 12 + 8 + statusWidth + 28 + batteryWidth;
  int x = 233 - totalWidth / 2;
  gfx.fillCircle(x + 6, 48, 6, dotColor);
  x += 20;
  drawTextTop(gfx, x, 37, status, kFont21, view.reconnecting || view.error.length() ? kAmber : kLightGray);
  x += statusWidth + 28;
  drawTextTop(gfx, x, 37, battery, kFont21, kLightGray);
}
}  // namespace

int uiDeviceIndexAt(const BleState& state, bool otherPage, int page, int slot) {
  int indices[2] = {-1, -1};
  const int count = visibleDevices(state, otherPage, page, indices);
  return slot >= 0 && slot < count ? indices[slot] : -1;
}

int uiOtherPageCount(const BleState& state) {
  return max(1, (otherDeviceCount(state) + 1) / 2);
}

void uiDrawScan(Arduino_GFX& gfx, const BleState& state, bool otherPage, int page) {
  gfx.fillScreen(kBlack);
  drawArcSpan(gfx, 0, 360, 230, 224, kTrack);
  if (state.scanning) {
    const float rotation = fmodf(millis() * 0.24f, 360.0f);
    drawArcSpan(gfx, rotation - 120, rotation - 60, 230, 224, kLime);
  }

  String title;
  if (otherPage) {
    title = "其他设备";
  } else if (state.connecting) {
    title = "正在连接";
  } else if (state.scanning) {
    title = "正在扫描";
  } else if (state.lastError.length()) {
    title = fitText(state.lastError, kFont32, 260);
  } else if (state.status == "连接失败" || state.status == "连接已断开" || state.status == "蓝牙不可用") {
    title = state.status;
  } else if (state.deviceCount == 0) {
    title = "未找到设备";
  } else {
    title = "扫描停止";
  }
  drawScanTitle(gfx, title);

  int indices[2] = {-1, -1};
  const int count = visibleDevices(state, otherPage, page, indices);
  for (int i = 0; i < count; ++i) {
    drawDeviceCard(gfx, state.devices[indices[i]], i, !otherPage && i == 0);
  }
  if (count == 0) {
    const String empty = state.scanning ? "正在寻找蓝牙设备" :
                         (!otherPage && otherDeviceCount(state) > 0 ? "未发现候选椭圆机" : "没有更多设备");
    drawTextCentered(gfx, 233, 190, empty, kFont22, kMidGray);
  }

  if (!otherPage) {
    const int others = otherDeviceCount(state);
    if (others > 0) drawTextCentered(gfx, 233, 313, "其他设备 " + String(others) + " 个 ›", kFont22, kMidGray);
  } else if (page + 1 < uiOtherPageCount(state)) {
    drawTextCentered(gfx, 233, 313, "下一批 ›", kFont22, kMidGray);
  } else if (uiOtherPageCount(state) > 1) {
    drawTextCentered(gfx, 233, 313, "第一批 ›", kFont22, kMidGray);
  } else {
    drawTextCentered(gfx, 233, 313, "没有更多了", kFont22, kMidGray);
  }
  drawPillButton(gfx, otherPage ? "返回优先" : (state.scanning ? "停止扫描" : "重新扫描"),
                 state.scanning, otherPage);
}

void uiDrawWorkout(Arduino_GFX& gfx, const WorkoutView& view) {
  gfx.fillScreen(kBlack);
  drawResistanceRing(gfx, view);
  drawStatusBar(gfx, view);
  drawNumberCentered(gfx, 233, 70, formatTime(view.elapsedSeconds), kFont66, kWhite);

  const bool canDecrease = !view.reconnecting && view.canSetResistance && view.resistance > view.minResistance;
  const bool canIncrease = !view.reconnecting && view.canSetResistance && view.resistance >= 0 &&
                           view.resistance < view.maxResistance;
  gfx.fillCircle(82, 217, 48, canDecrease ? kButton : kCard);
  gfx.fillRoundRect(64, 215, 36, 4, 2, canDecrease ? kWhite : kDisabled);
  gfx.fillCircle(384, 217, 48, canIncrease ? kLime : kCard);
  gfx.fillRoundRect(366, 215, 36, 4, 2, canIncrease ? kBlack : kDisabled);
  gfx.fillRoundRect(382, 199, 4, 36, 2, canIncrease ? kBlack : kDisabled);

  drawNumberCentered(gfx, 233, 146, formatInt(view.resistance), kFont128, kLime);
  drawTextCentered(gfx, 233, 270, "阻力 / " + String(view.maxResistance), kFont22, kLightGray);

  drawValueUnit(gfx, 143, 302, formatInt(view.sample.rpm), "RPM", kFont46);
  drawValueUnit(gfx, 323, 302, formatFloat(view.sample.speedKmh, 1), "km/h", kFont46);
  gfx.drawLine(233, 303, 233, 352, kOutline);

  drawBottomValue(gfx, 151, formatDistance(view.sample.distanceKm));
  drawBottomValue(gfx, 233, formatInt(view.sample.caloriesKcal));
  drawBottomValue(gfx, 315, formatInt(view.sample.powerWatt));
  drawTextCentered(gfx, 151, 405, "公里", kFont20, kMidGray);
  drawTextCentered(gfx, 233, 405, "千卡", kFont20, kMidGray);
  drawTextCentered(gfx, 315, 405, "瓦", kFont20, kMidGray);
}

UiAction uiHitTest(bool workout, bool otherPage, int x, int y) {
  if (workout) {
    const int minusX = x - 82;
    const int plusX = x - 384;
    const int buttonY = y - 217;
    if (minusX * minusX + buttonY * buttonY <= 58 * 58) return UiAction::Decrease;
    if (plusX * plusX + buttonY * buttonY <= 58 * 58) return UiAction::Increase;
    if (x >= 140 && x <= 326 && y >= 140 && y <= 270) return UiAction::StartPause;
    return UiAction::None;
  }
  if (x >= 48 && x <= 418 && y >= 100 && y <= 190) return UiAction::Card0;
  if (x >= 48 && x <= 418 && y >= 200 && y <= 290) return UiAction::Card1;
  if (x >= 103 && x <= 363 && y >= 296 && y <= 354) {
    return otherPage ? UiAction::NextPage : UiAction::ToggleView;
  }
  if (x >= 133 && x <= 333 && y >= 360 && y <= 428) {
    return otherPage ? UiAction::ToggleView : UiAction::ToggleScan;
  }
  return UiAction::None;
}
