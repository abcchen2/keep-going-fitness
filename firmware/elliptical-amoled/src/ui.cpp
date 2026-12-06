#include "ui.h"

#include <math.h>
#include <stdio.h>

#include "fonts.h"
#include "text.h"

namespace {
constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

constexpr uint16_t kBlack = 0x0000;
constexpr uint16_t kWhite = 0xFFFF;
constexpr uint16_t kLime = rgb(0xCC, 0xFF, 0x33);
constexpr uint16_t kLimeMuted = rgb(0x7C, 0x8F, 0x2E);
constexpr uint16_t kLimeNumberMuted = rgb(0x8A, 0x9A, 0x3B);
constexpr uint16_t kCardInk = rgb(0x26, 0x30, 0x0A);
constexpr uint16_t kLightGray = rgb(0xB4, 0xBA, 0xC2);
constexpr uint16_t kMidGray = rgb(0x9A, 0xA0, 0xA8);
constexpr uint16_t kMissing = rgb(0x6B, 0x72, 0x7B);
constexpr uint16_t kCard = rgb(0x18, 0x1A, 0x1D);
constexpr uint16_t kButton = rgb(0x1D, 0x20, 0x24);
constexpr uint16_t kTrack = rgb(0x1C, 0x1F, 0x18);
constexpr uint16_t kRingOff = rgb(0x2A, 0x2E, 0x24);
constexpr uint16_t kOutline = rgb(0x4A, 0x50, 0x58);
constexpr uint16_t kIconGray = rgb(0x4A, 0x50, 0x58);
constexpr uint16_t kBarOff = rgb(0x44, 0x49, 0x4F);
constexpr uint16_t kDivider = rgb(0x2C, 0x30, 0x36);
constexpr uint16_t kDisabled = rgb(0x4A, 0x50, 0x58);
constexpr uint16_t kRed = rgb(0xFF, 0x6B, 0x5E);
constexpr uint16_t kRedBg = rgb(0x2A, 0x15, 0x13);
constexpr uint16_t kRedText = rgb(0xFF, 0xB4, 0xAC);
constexpr uint16_t kHintBg = rgb(0x1A, 0x1F, 0x0D);
// Status bar while the long press is running (35% opacity on black).
constexpr uint16_t kDimGray = rgb(0x3F, 0x41, 0x44);
constexpr uint16_t kDimLime = rgb(0x47, 0x59, 0x12);

constexpr int kLocalUtcOffsetMinutes = 8 * 60;  // Beijing time; records are stored in UTC.

// ---------------------------------------------------------------------------------------------
// Drawing primitives

void ring(Arduino_GFX& gfx, int cx, int cy, float start, float end, int outer, int inner, uint16_t color) {
  if (end <= start) return;
  for (float angle = start; angle < end; angle += 2.0f) {
    const float next = fminf(end, angle + 2.0f);
    const float a = angle * DEG_TO_RAD;
    const float b = next * DEG_TO_RAD;
    const int ox0 = cx + lroundf(cosf(a) * outer), oy0 = cy + lroundf(sinf(a) * outer);
    const int ox1 = cx + lroundf(cosf(b) * outer), oy1 = cy + lroundf(sinf(b) * outer);
    const int ix0 = cx + lroundf(cosf(a) * inner), iy0 = cy + lroundf(sinf(a) * inner);
    const int ix1 = cx + lroundf(cosf(b) * inner), iy1 = cy + lroundf(sinf(b) * inner);
    gfx.fillTriangle(ox0, oy0, ox1, oy1, ix1, iy1, color);
    gfx.fillTriangle(ox0, oy0, ix1, iy1, ix0, iy0, color);
  }
}

void screenRing(Arduino_GFX& gfx, float start, float end, int outer, int inner, uint16_t color) {
  ring(gfx, 233, 233, start, end, outer, inner, color);
}

// Stroked arc with round caps; angles in degrees, 0 = right, clockwise.
void arcStroke(Arduino_GFX& gfx, float cx, float cy, float r, float start, float end, float width, uint16_t color) {
  const int outer = lroundf(r + width / 2), inner = lroundf(r - width / 2);
  ring(gfx, lroundf(cx), lroundf(cy), start, end, outer, inner, color);
  const float rad = width / 2;
  gfx.fillCircle(lroundf(cx + cosf(start * DEG_TO_RAD) * r), lroundf(cy + sinf(start * DEG_TO_RAD) * r), lroundf(rad), color);
  gfx.fillCircle(lroundf(cx + cosf(end * DEG_TO_RAD) * r), lroundf(cy + sinf(end * DEG_TO_RAD) * r), lroundf(rad), color);
}

void thickLine(Arduino_GFX& gfx, float x0, float y0, float x1, float y1, float width, uint16_t color) {
  const float dx = x1 - x0, dy = y1 - y0;
  const float length = sqrtf(dx * dx + dy * dy);
  const int radius = max(1, static_cast<int>(lroundf(width / 2)));
  const int steps = max(1, static_cast<int>(length * 1.5f));
  for (int i = 0; i <= steps; ++i) {
    const float t = static_cast<float>(i) / steps;
    gfx.fillCircle(lroundf(x0 + dx * t), lroundf(y0 + dy * t), radius, color);
  }
}

// Icons are drawn from SVG-like coordinates inside a square view box.
struct Icon {
  float x, y, scale;
  float px(float v) const { return x + v * scale; }
  float py(float v) const { return y + v * scale; }
};

void iconPath(Arduino_GFX& gfx, const Icon& icon, const float* points, int count, float width, uint16_t color) {
  for (int i = 0; i + 1 < count; ++i) {
    thickLine(gfx, icon.px(points[i * 2]), icon.py(points[i * 2 + 1]), icon.px(points[i * 2 + 2]),
              icon.py(points[i * 2 + 3]), width, color);
  }
}

void drawBluetoothIcon(Arduino_GFX& gfx, int x, int y, int height, float width, uint16_t color) {
  const Icon icon{static_cast<float>(x), static_cast<float>(y), height / 24.0f};
  const float points[] = {4, 7, 16, 17, 10, 22, 10, 2, 16, 7, 4, 17};
  iconPath(gfx, icon, points, 6, width, color);
}

void drawBluetoothSlash(Arduino_GFX& gfx, int x, int y, int height, float width) {
  const Icon icon{static_cast<float>(x), static_cast<float>(y), height / 24.0f};
  const float points[] = {2, 2, 18, 22};
  iconPath(gfx, icon, points, 2, width, kRed);
}

void drawClockIcon(Arduino_GFX& gfx, int cx, int cy, int size, float width, uint16_t color) {
  const Icon icon{cx - size / 2.0f, cy - size / 2.0f, size / 24.0f};
  arcStroke(gfx, icon.px(12), icon.py(12), 8.5f * icon.scale, 224, 540, width, color);
  const float corner[] = {3.5f, 4.5f, 3.5f, 9, 8, 9};
  iconPath(gfx, icon, corner, 3, width, color);
  const float hands[] = {12, 7.5f, 12, 12, 15, 14};
  iconPath(gfx, icon, hands, 3, width, color);
}

void drawChevron(Arduino_GFX& gfx, int cx, int cy, int direction, uint16_t color) {
  // direction: 0 left, 1 down, 2 up
  const Icon icon{cx - 14.0f, cy - 14.0f, 28 / 24.0f};
  if (direction == 0) {
    const float p[] = {14.5f, 5, 7.5f, 12, 14.5f, 19};
    iconPath(gfx, icon, p, 3, 3.6f, color);
  } else if (direction == 1) {
    const float p[] = {5, 9.5f, 12, 16.5f, 19, 9.5f};
    iconPath(gfx, icon, p, 3, 3.6f, color);
  } else {
    const float p[] = {5, 14.5f, 12, 7.5f, 19, 14.5f};
    iconPath(gfx, icon, p, 3, 3.6f, color);
  }
}

void drawTrash(Arduino_GFX& gfx, int cx, int cy, uint16_t color) {
  const Icon icon{cx - 14.0f, cy - 14.0f, 28 / 24.0f};
  const float top[] = {4, 7, 20, 7};
  const float body[] = {6, 7, 7, 19, 9, 21, 15, 21, 17, 19, 18, 7};
  const float lid[] = {9, 7, 9, 5, 10, 4, 14, 4, 15, 5, 15, 7};
  const float l1[] = {10, 11, 10, 17};
  const float l2[] = {14, 11, 14, 17};
  iconPath(gfx, icon, top, 2, 2.8f, color);
  iconPath(gfx, icon, body, 6, 2.8f, color);
  iconPath(gfx, icon, lid, 6, 2.8f, color);
  iconPath(gfx, icon, l1, 2, 2.8f, color);
  iconPath(gfx, icon, l2, 2, 2.8f, color);
}

void drawCheck(Arduino_GFX& gfx, int cx, int cy, int size, uint16_t color) {
  const Icon icon{cx - size / 2.0f, cy - size / 2.0f, size / 24.0f};
  const float p[] = {5, 12.5f, 9.5f, 17, 19, 7.5f};
  iconPath(gfx, icon, p, 3, 3.4f, color);
}

void drawRefresh(Arduino_GFX& gfx, int cx, int cy, int size, uint16_t color) {
  const Icon icon{cx - size / 2.0f, cy - size / 2.0f, size / 24.0f};
  arcStroke(gfx, icon.px(12), icon.py(12), 8 * icon.scale, 0, 314, 3.2f, color);
  const float p[] = {20, 4, 20, 9, 15, 9};
  iconPath(gfx, icon, p, 3, 3.2f, color);
}

void drawExclamation(Arduino_GFX& gfx, int cx, int cy, int size, uint16_t color) {
  const Icon icon{cx - size / 2.0f, cy - size / 2.0f, size / 24.0f};
  const float p[] = {12, 5, 12, 14};
  const float width = 3.2f * size / 24.0f;
  iconPath(gfx, icon, p, 2, width, color);
  gfx.fillCircle(lroundf(icon.px(12)), lroundf(icon.py(19)), lroundf(width / 2 + 0.5f), color);
}

void drawSignalBars(Arduino_GFX& gfx, int x, int y, int size, int bars, uint16_t on, uint16_t off) {
  // 30x30 view box: bars at x 1/12/23, heights 10/19/29.
  const float s = size / 30.0f;
  const int heights[] = {10, 19, 29};
  const int lefts[] = {1, 12, 23};
  for (int i = 0; i < 3; ++i) {
    const int top = y + lroundf((30 - heights[i]) * s);
    gfx.fillRoundRect(x + lroundf(lefts[i] * s), top, lroundf(7 * s), lroundf(heights[i] * s), 2, i < bars ? on : off);
  }
}

int signalBars(int rssi) {
  if (rssi >= -60) return 3;
  if (rssi >= -75) return 2;
  return 1;
}

const char* signalTextForLevel(int level) {
  if (level >= 3) return "强";
  if (level == 2) return "中";
  return "弱";
}

int effectiveSignalLevel(const DeviceView& device) {
  if (device.signalLevel >= 1 && device.signalLevel <= 3) return device.signalLevel;
  return signalBars(device.rssi);
}

// Text inside a CSS-like line box: vertically centred on the digits of the font.
int baselineFor(int boxTop, int lineHeight, const EmbeddedFont& font) {
  const TextMetrics digits = measureText("0", font);
  return boxTop + lineHeight / 2 - (digits.top + digits.bottom) / 2;
}

void textCenter(Arduino_GFX& gfx, int cx, int boxTop, int lineHeight, const String& text, const EmbeddedFont& font,
                uint16_t color) {
  const int width = measureText(text, font).width;
  drawText(gfx, cx - width / 2, baselineFor(boxTop, lineHeight, font), text, font, color);
}

void textLeft(Arduino_GFX& gfx, int x, int boxTop, int lineHeight, const String& text, const EmbeddedFont& font,
              uint16_t color) {
  drawText(gfx, x, baselineFor(boxTop, lineHeight, font), text, font, color);
}

void textRight(Arduino_GFX& gfx, int right, int boxTop, int lineHeight, const String& text, const EmbeddedFont& font,
               uint16_t color) {
  drawText(gfx, right - measureText(text, font).width, baselineFor(boxTop, lineHeight, font), text, font, color);
}

int textWidth(const String& text, const EmbeddedFont& font) {
  return measureText(text, font).width;
}

void screenTrack(Arduino_GFX& gfx) {
  screenRing(gfx, 0, 360, 230, 224, kTrack);
}

void roundButton(Arduino_GFX& gfx, int x, int y, int size, uint16_t fill) {
  gfx.fillCircle(x + size / 2, y + size / 2, size / 2, fill);
}

void outlinePill(Arduino_GFX& gfx, int x, int y, int w, int h, uint16_t color) {
  gfx.drawRoundRect(x, y, w, h, h / 2, color);
  gfx.drawRoundRect(x + 1, y + 1, w - 2, h - 2, h / 2 - 1, color);
}

void backButton(Arduino_GFX& gfx, int x, int y, int size) {
  roundButton(gfx, x, y, size, kButton);
  drawChevron(gfx, x + size / 2, y + size / 2, 0, kWhite);
}

void toast(Arduino_GFX& gfx, int x, int y, int w, int h, const String& text, uint16_t fill, uint16_t border,
           uint16_t ink) {
  gfx.fillRoundRect(x, y, w, h, h / 2, border);
  gfx.fillRoundRect(x + 2, y + 2, w - 4, h - 4, h / 2 - 2, fill);
  textCenter(gfx, x + w / 2, y, h, fitText(text, kFont21, w - 28), kFont21, ink);
}

// Value followed by a smaller unit on the same baseline, centred on cx.
void valueWithUnit(Arduino_GFX& gfx, int cx, int baseline, const String& value, const EmbeddedFont& valueFont,
                   uint16_t valueColor, const String& unit, const EmbeddedFont& unitFont, uint16_t unitColor, int gap) {
  const int vw = textWidth(value, valueFont);
  const int uw = unit.length() ? textWidth(unit, unitFont) + gap : 0;
  const int start = cx - (vw + uw) / 2;
  drawText(gfx, start, baseline, value, valueFont, valueColor);
  if (unit.length()) drawText(gfx, start + vw + gap, baseline, unit, unitFont, unitColor);
}

// ---------------------------------------------------------------------------------------------
// Formatting

String formatFixed(float value, int decimals) {
  if (value < 0) return "--";
  char buffer[20];
  snprintf(buffer, sizeof(buffer), decimals == 0 ? "%.0f" : (decimals == 1 ? "%.1f" : "%.2f"), value);
  return String(buffer);
}

String formatInt(int value) {
  return value < 0 ? String("--") : String(value);
}

String formatDistance(float km) {
  if (km < 0) return "--";
  if (km >= 1000) return formatFixed(km, 0);
  if (km >= 100) return formatFixed(km, 1);
  return formatFixed(km, 2);
}

// ---------------------------------------------------------------------------------------------
// Scan screens

void scanTitle(Arduino_GFX& gfx, const String& title, uint16_t color) {
  const int width = textWidth(title, kFont32);
  const int start = 233 - (26 + 12 + width) / 2;
  drawBluetoothIcon(gfx, start, 51, 32, 2.6f, color);
  textLeft(gfx, start + 38, 46, 42, title, kFont32, color);
}

void deviceCard(Arduino_GFX& gfx, const DeviceView& device, int slot, bool recommended) {
  const int y = 100 + slot * 100;
  const uint16_t background = recommended ? kLime : kCard;
  const uint16_t primary = recommended ? kBlack : kWhite;
  const uint16_t secondary = recommended ? kCardInk : kLightGray;
  gfx.fillRoundRect(48, y, 370, 90, 30, background);
  const int textTop = y + (90 - 70) / 2;
  textLeft(gfx, 76, textTop, 40, fitText(device.name, kFont32, 276), kFont32, primary);
  const int level = effectiveSignalLevel(device);
  const String subtitle = String(device.preferred ? "椭圆机" : "蓝牙设备") + " · 信号" + signalTextForLevel(level);
  textLeft(gfx, 76, textTop + 42, 28, subtitle, kFont22, secondary);
  drawSignalBars(gfx, 364, y + 30, 30, level, recommended ? kBlack : kLime,
                 recommended ? rgb(0x8F, 0xB3, 0x24) : kBarOff);
}

int preferredIndices(const ScanView& view, int* out) {
  int count = 0;
  for (int i = 0; i < view.deviceCount && count < 2; ++i) {
    if (view.devices[i].preferred) out[count++] = i;
  }
  return count;
}

void historyButton(Arduino_GFX& gfx) {
  roundButton(gfx, 288, 362, 64, kCard);
  drawClockIcon(gfx, 320, 394, 32, 2.6f, kLime);
}

void rescanPill(Arduino_GFX& gfx) {
  gfx.fillRoundRect(114, 360, 164, 68, 34, kLime);
  const String label = "重新扫描";
  const int width = 26 + 10 + textWidth(label, kFont26);
  const int start = 196 - width / 2;
  drawRefresh(gfx, start + 13, 394, 26, kBlack);
  textLeft(gfx, start + 36, 360, 68, label, kFont26, kBlack);
}

void stopPill(Arduino_GFX& gfx) {
  outlinePill(gfx, 114, 360, 164, 68, kOutline);
  const String label = "停止扫描";
  const int width = 18 + 10 + textWidth(label, kFont26);
  const int start = 196 - width / 2;
  gfx.fillRoundRect(start, 385, 18, 18, 4, kWhite);
  textLeft(gfx, start + 28, 360, 68, label, kFont26, kWhite);
}

void bigNotice(Arduino_GFX& gfx, bool slash, const String& title, const String& line1, const String& line2) {
  drawBluetoothIcon(gfx, 233 - 35, 84, 84, 2.4f, kIconGray);
  if (slash) drawBluetoothSlash(gfx, 233 - 35, 84, 84, 3.0f);
  textCenter(gfx, 233, 184, 40, title, kFont30, kWhite);
  textCenter(gfx, 233, 232, 30, line1, kFont22, kLightGray);
  textCenter(gfx, 233, 262, 30, line2, kFont22, kLightGray);
}

void drawConnecting(Arduino_GFX& gfx, const ScanView& view) {
  screenTrack(gfx);
  arcStroke(gfx, 233, 233, 227, view.spinnerDeg - 120, view.spinnerDeg - 60, 6, kLime);
  roundButton(gfx, 185, 76, 96, kCard);
  drawBluetoothIcon(gfx, 233 - 20, 100, 48, 2.6f, kLime);
  textCenter(gfx, 233, 190, 42, "正在连接", kFont32, kLime);
  textCenter(gfx, 233, 242, 38, fitText(view.target.name, kFont30, 300), kFont30, kWhite);
  const int level = effectiveSignalLevel(view.target);
  const String subtitle = String(view.target.preferred ? "椭圆机" : "蓝牙设备") + " · 信号" + signalTextForLevel(level);
  textCenter(gfx, 233, 284, 28, subtitle, kFont22, kLightGray);
  outlinePill(gfx, 151, 340, 164, 64, kOutline);
  textCenter(gfx, 233, 340, 64, "取消", kFont26, kWhite);
}

void drawConnectFail(Arduino_GFX& gfx) {
  screenTrack(gfx);
  roundButton(gfx, 185, 70, 96, kRedBg);
  drawExclamation(gfx, 233, 118, 48, kRed);
  textCenter(gfx, 233, 184, 42, "连接失败", kFont32, kWhite);
  textCenter(gfx, 233, 234, 30, "请靠近设备后重试", kFont22, kLightGray);
  gfx.fillRoundRect(114, 330, 164, 64, 32, kLime);
  textCenter(gfx, 196, 330, 64, "重试", kFont26, kBlack);
  backButton(gfx, 288, 330, 64);
}

// ---------------------------------------------------------------------------------------------
// Workout

String resistanceLabel(const WorkoutView& view) {
  String label = "阻力 / " + String(view.maxResistance);
  if (view.resistance >= view.maxResistance) label += " · 最大";
  else if (view.resistance >= 0 && view.resistance <= view.minResistance) label += " · 最小";
  return label;
}

void resistanceRing(Arduino_GFX& gfx, const WorkoutView& view, uint16_t lit) {
  const int segments = constrain(view.maxResistance, 1, 40);
  const int active = view.resistance < 0 ? 0 : constrain(view.resistance, 0, segments);
  const float step = 270.0f / segments;
  const float gap = 1.28f;
  for (int i = 0; i < segments; ++i) {
    const float start = 135.0f + i * step + gap / 2;
    screenRing(gfx, start, start + step - gap, 230, 218, i < active ? lit : kRingOff);
  }
}

void batteryIcon(Arduino_GFX& gfx, int x, int centerY, int percent, bool dim) {
  const bool low = percent >= 0 && percent <= 20;
  uint16_t border = low ? kRed : kLime;
  uint16_t ink = low ? kRed : kWhite;
  if (dim) {
    border = low ? rgb(0x59, 0x25, 0x21) : kDimLime;
    ink = low ? rgb(0x59, 0x25, 0x21) : kDimGray;
  }
  const int top = centerY - 15;
  gfx.fillRoundRect(x, top, 54, 30, 8, border);
  gfx.fillRoundRect(x + 3, top + 3, 48, 24, 6, kBlack);
  gfx.fillRoundRect(x + 56, centerY - 6, 4, 12, 2, border);
  const String text = percent >= 0 ? String(percent) : String("--");
  textCenter(gfx, x + 27, top, 30, text, kFont20, ink);
}

void statusBar(Arduino_GFX& gfx, const WorkoutView& view) {
  const bool dim = view.holding;
  String status;
  uint16_t dot = kLime;
  bool pauseIcon = false;
  if (view.reconnecting) {
    status = "连接断开";
    dot = kRed;
  } else if (view.paused) {
    status = "已暂停";
    pauseIcon = true;
  } else if (view.active) {
    status = "运动中";
  } else {
    status = "未开始";
    dot = kMidGray;
  }
  const uint16_t ink = dim ? kDimGray : kLightGray;
  if (dim) dot = dot == kLime ? kDimLime : kDimGray;
  const int statusWidth = textWidth(status, kFont21);
  const int iconWidth = pauseIcon ? 14 : 12;
  const int total = iconWidth + 10 + statusWidth + 12 + 60;
  int x = 233 - total / 2;
  if (pauseIcon) {
    gfx.fillRoundRect(x, 42, 5, 16, 2, ink);
    gfx.fillRoundRect(x + 9, 42, 5, 16, 2, ink);
  } else {
    gfx.fillCircle(x + 6, 50, 6, dot);
  }
  x += iconWidth + 10;
  textLeft(gfx, x, 36, 28, status, kFont21, ink);
  x += statusWidth + 12;
  batteryIcon(gfx, x, 50, view.batteryPercent, dim);
}

String workoutTime(long seconds) {
  return uiFormatDuration(seconds);
}

void drawWorkoutTime(Arduino_GFX& gfx, long seconds, uint16_t color) {
  const String time = workoutTime(seconds);
  if (seconds >= 3600) {
    textCenter(gfx, 233, 70, 70, time, kFont52, color);
  } else {
    textCenter(gfx, 233, 70, 70, time, kFont66, color);
  }
}

void workoutHold(Arduino_GFX& gfx, const WorkoutView& view) {
  screenRing(gfx, 0, 360, 230, 218, kRingOff);
  const float progress = constrain(view.holdProgress, 0.0f, 1.0f);
  if (progress > 0.005f) arcStroke(gfx, 233, 233, 224, -90, -90 + 360 * progress, 12, kLime);
  statusBar(gfx, view);
  drawWorkoutTime(gfx, view.elapsedSeconds, kWhite);
  textCenter(gfx, 233, 184, 30, "继续按住", kFont24, kLightGray);
  textCenter(gfx, 233, 214, 62, "结束运动", kFont52, kWhite);
  textCenter(gfx, 233, 284, 28, "松手则继续运动", kFont22, kMidGray);
}

void workoutDisconnected(Arduino_GFX& gfx, const WorkoutView& view) {
  resistanceRing(gfx, view, kLimeMuted);
  statusBar(gfx, view);
  drawWorkoutTime(gfx, view.elapsedSeconds, kLightGray);
  drawBluetoothIcon(gfx, 233 - 23, 159, 56, 2.2f, kIconGray);
  drawBluetoothSlash(gfx, 233 - 23, 159, 56, 2.6f);
  textCenter(gfx, 233, 226, 38, "正在重新连接", kFont30, kWhite);
  textCenter(gfx, 233, 270, 28, "计时已暂停，重连后继续", kFont22, kLightGray);
  textCenter(gfx, 233, 300, 24, "10 分钟未重连将自动结束并保存", kFont20, kMidGray);
  outlinePill(gfx, 133, 340, 200, 64, kOutline);
  textCenter(gfx, 233, 340, 64, "结束运动", kFont26, kWhite);
}

void metricColumn(Arduino_GFX& gfx, int cx, const String& value, const String& unit, bool missing) {
  textCenter(gfx, cx, 298, 44, value, kFont40, missing ? kMissing : kWhite);
  textCenter(gfx, cx, 342, 20, unit, kFont20, kLightGray);
}
}  // namespace

// ---------------------------------------------------------------------------------------------
// Public formatting helpers

String uiFormatDuration(long seconds) {
  if (seconds < 0) seconds = 0;
  char buffer[32];
  if (seconds >= 3600) {
    snprintf(buffer, sizeof(buffer), "%ld:%02ld:%02ld", seconds / 3600, (seconds / 60) % 60, seconds % 60);
  } else {
    snprintf(buffer, sizeof(buffer), "%02ld:%02ld", seconds / 60, seconds % 60);
  }
  return String(buffer);
}

namespace {
void civilFromDays(int64_t z, int& y, unsigned& m, unsigned& d) {
  z += 719468;
  const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = static_cast<unsigned>(z - era * 146097);
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  y = static_cast<int>(yoe) + static_cast<int>(era) * 400;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  d = doy - (153 * mp + 2) / 5 + 1;
  m = mp + (mp < 10 ? 3 : -9);
  y += (m <= 2);
}

int64_t localDay(uint64_t utcMs) {
  const int64_t localSec = static_cast<int64_t>(utcMs / 1000ULL) + kLocalUtcOffsetMinutes * 60LL;
  return localSec / 86400;
}
}  // namespace

String uiFormatRecordDate(uint64_t startedAtMs, uint64_t nowUtcMs, bool* isToday) {
  if (isToday) *isToday = false;
  if (!startedAtMs) return "时间未知";
  const int64_t localSec = static_cast<int64_t>(startedAtMs / 1000ULL) + kLocalUtcOffsetMinutes * 60LL;
  const int64_t day = localSec / 86400;
  const int secOfDay = static_cast<int>(localSec % 86400);
  char clock[8];
  snprintf(clock, sizeof(clock), "%02d:%02d", secOfDay / 3600, (secOfDay / 60) % 60);
  if (nowUtcMs) {
    const int64_t today = localDay(nowUtcMs);
    if (day == today) {
      if (isToday) *isToday = true;
      return String("今天 ") + clock;
    }
    if (day == today - 1) return String("昨天 ") + clock;
  }
  int year;
  unsigned month, date;
  civilFromDays(day, year, month, date);
  return String(month) + "月" + String(date) + "日 " + clock;
}

int uiListMaxScroll(int count) {
  const int content = count > 0 ? count * kListRowPitch - (kListRowPitch - kListRowHeight) : 0;
  return max(0, content - kListHeight);
}

bool uiInTimeArea(int x, int y) {
  return x >= 113 && x <= 353 && y >= 60 && y <= 150;
}

// ---------------------------------------------------------------------------------------------
// Screens

void uiDrawScan(Arduino_GFX& gfx, const ScanView& view) {
  gfx.fillScreen(kBlack);
  if (view.mode == ScanMode::Connecting) {
    drawConnecting(gfx, view);
    return;
  }
  if (view.mode == ScanMode::ConnectFail) {
    drawConnectFail(gfx);
    return;
  }
  screenTrack(gfx);
  if (view.mode == ScanMode::Empty || view.mode == ScanMode::Unavailable) {
    if (view.mode == ScanMode::Empty) {
      bigNotice(gfx, false, "未找到设备", "请确认椭圆机已开机", "并靠近屏幕");
      if (view.deviceCount > 0) {
        textCenter(gfx, 233, 296, 58, "其他设备 " + String(view.deviceCount) + " 个 ›", kFont22, kMidGray);
      }
    } else {
      bigNotice(gfx, true, "蓝牙不可用", "请重新扫描", "仍不可用请重启设备");
    }
    rescanPill(gfx);
    historyButton(gfx);
    return;
  }

  const bool scanning = view.mode == ScanMode::Scanning;
  if (scanning) arcStroke(gfx, 233, 233, 227, view.spinnerDeg - 120, view.spinnerDeg - 60, 6, kLime);
  scanTitle(gfx, scanning ? "正在扫描" : "已停止扫描", scanning ? kLime : kLightGray);

  int indices[2] = {-1, -1};
  const int count = preferredIndices(view, indices);
  for (int i = 0; i < count; ++i) deviceCard(gfx, view.devices[indices[i]], i, i == 0);
  if (count == 0) {
    textCenter(gfx, 233, 180, 30, scanning ? "正在寻找椭圆机…" : "没有识别到椭圆机", kFont22, kMidGray);
  }
  const int others = view.deviceCount - count;
  if (others > 0) textCenter(gfx, 233, 296, 58, "其他设备 " + String(others) + " 个 ›", kFont22, kMidGray);
  if (scanning) stopPill(gfx);
  else rescanPill(gfx);
  historyButton(gfx);
}

void uiDrawOthers(Arduino_GFX& gfx, const OthersView& view) {
  gfx.fillScreen(kBlack);
  screenTrack(gfx);
  for (int i = 0; i < view.deviceCount; ++i) {
    const int y = kListTop + i * kListRowPitch - view.scroll;
    if (y + kListRowHeight < kListTop || y > kListTop + kListHeight) continue;
    const DeviceView& device = view.devices[i];
    const int level = effectiveSignalLevel(device);
    gfx.fillRoundRect(63, y, 340, kListRowHeight, 26, kCard);
    textLeft(gfx, 85, y + 10, 34, fitText(device.name, kFont28, 258), kFont28, kWhite);
    const String subtitle = (device.preferred ? String("椭圆机 · 信号") : String("信号")) + signalTextForLevel(level);
    textLeft(gfx, 85, y + 44, 24, subtitle, kFont20, kLightGray);
    drawSignalBars(gfx, 355, y + 26, 26, level, device.preferred ? kLime : kLightGray, kBarOff);
  }
  gfx.fillRect(40, 0, 386, kListTop, kBlack);
  gfx.fillRect(40, kListTop + kListHeight, 386, 466 - kListTop - kListHeight, kBlack);
  screenTrack(gfx);
  textCenter(gfx, 233, 40, 40, "其他设备", kFont30, kWhite);
  textCenter(gfx, 233, 82, 24, "未识别为椭圆机", kFont20, kMidGray);
  if (view.deviceCount == 0) textCenter(gfx, 233, 200, 30, "没有其他设备", kFont22, kMidGray);
  const int maxScroll = uiListMaxScroll(view.deviceCount);
  if (maxScroll > 0) {
    const int track = 180;
    const int content = kListHeight + maxScroll;
    const int thumb = max(28, track * kListHeight / content);
    const int thumbTop = 150 + (track - thumb) * view.scroll / maxScroll;
    gfx.fillRoundRect(426, 150, 5, track, 2, kTrack);
    gfx.fillRoundRect(426, thumbTop, 5, thumb, 2, kLime);
  }
  backButton(gfx, 205, 380, 56);
}

void uiDrawWorkout(Arduino_GFX& gfx, const WorkoutView& view) {
  gfx.fillScreen(kBlack);
  if (view.holding) {
    workoutHold(gfx, view);
    return;
  }
  if (view.reconnecting) {
    workoutDisconnected(gfx, view);
    return;
  }
  const bool paused = view.paused;
  resistanceRing(gfx, view, paused ? kLimeMuted : kLime);
  statusBar(gfx, view);
  drawWorkoutTime(gfx, view.elapsedSeconds, paused ? kLightGray : kWhite);

  const bool canDecrease = view.canSetResistance && view.resistance > view.minResistance;
  const bool canIncrease = view.canSetResistance && view.resistance >= 0 && view.resistance < view.maxResistance;
  gfx.fillCircle(82, 217, 48, kButton);
  gfx.fillRoundRect(65, 214, 34, 6, 3, canDecrease ? kWhite : kDisabled);
  gfx.fillCircle(384, 217, 48, canIncrease ? kLime : kButton);
  const uint16_t plusInk = canIncrease ? kBlack : kDisabled;
  gfx.fillRoundRect(367, 214, 34, 6, 3, plusInk);
  gfx.fillRoundRect(381, 200, 6, 34, 3, plusInk);

  textCenter(gfx, 233, 146, 128, formatInt(view.resistance), kFont128, paused ? kLimeNumberMuted : kLime);
  if (paused) {
    textCenter(gfx, 233, 270, 26, "踩踏或点时间继续", kFont21, kLime);
  } else {
    textCenter(gfx, 233, 270, 26, resistanceLabel(view), kFont21, kLightGray);
  }

  if (view.toast == WorkoutToast::Error) {
    toast(gfx, 68, 304, 330, 52, view.toastText, kRedBg, kRed, kRedText);
  } else if (view.toast == WorkoutToast::Hint) {
    toast(gfx, 68, 304, 330, 52, view.toastText, kHintBg, kLime, kWhite);
  } else {
    metricColumn(gfx, 113, formatInt(view.rpm), "RPM", view.rpm < 0);
    metricColumn(gfx, 233, formatFixed(view.speedKmh, 1), "km/h", view.speedKmh < 0);
    const bool noHeart = view.heartRate <= 0;
    metricColumn(gfx, 353, noHeart ? String("--") : String(view.heartRate), noHeart ? "手握测心率" : "次/分", noHeart);
    gfx.fillRect(172, 300, 2, 64, kDivider);
    gfx.fillRect(292, 300, 2, 64, kDivider);
  }

  const String values[] = {formatDistance(view.distanceKm), formatInt(view.caloriesKcal), formatInt(view.powerWatt)};
  const bool missing[] = {view.distanceKm < 0, view.caloriesKcal < 0, view.powerWatt < 0};
  const char* units[] = {"公里", "千卡", "瓦"};
  const int centers[] = {151, 233, 315};
  for (int i = 0; i < 3; ++i) {
    const EmbeddedFont& font = textWidth(values[i], kFont30) <= 74 ? kFont30 : kFont24;
    textCenter(gfx, centers[i], 368, 34, values[i], font, missing[i] ? kMissing : kWhite);
    textCenter(gfx, centers[i], 402, 24, units[i], kFont20, kMidGray);
  }
}

void uiDrawDone(Arduino_GFX& gfx, const DoneView& view) {
  gfx.fillScreen(kBlack);
  screenTrack(gfx);
  const String title = "运动完成";
  const int width = 26 + 8 + textWidth(title, kFont24);
  const int start = 233 - width / 2;
  drawCheck(gfx, start + 13, 53, 26, kLime);
  textLeft(gfx, start + 34, 38, 30, title, kFont24, kLime);
  textCenter(gfx, 233, 72, 80, uiFormatDuration(view.elapsedSeconds),
             view.elapsedSeconds >= 3600 ? kFont56 : kFont72, kWhite);
  textCenter(gfx, 233, 154, 28, "运动时长", kFont22, kLightGray);
  const String distance = formatDistance(view.distanceKm);
  const String calories = formatInt(view.caloriesKcal);
  textCenter(gfx, 143, 190, 60, distance, textWidth(distance, kFont56) <= 164 ? kFont56 : kFont46,
             view.distanceKm < 0 ? kMissing : kWhite);
  textCenter(gfx, 323, 190, 60, calories, textWidth(calories, kFont56) <= 164 ? kFont56 : kFont46,
             view.caloriesKcal < 0 ? kMissing : kWhite);
  textCenter(gfx, 143, 250, 28, "公里", kFont22, kLightGray);
  textCenter(gfx, 323, 250, 28, "千卡", kFont22, kLightGray);
  gfx.fillRect(232, 192, 2, 84, kDivider);
  textCenter(gfx, 233, 292, 24, view.saved == SaveResult::Saved ? "已保存到历史记录" : (view.saved == SaveResult::TooShort ? "不足 30 秒，未保存" : "保存失败"), kFont20, kMidGray);
  gfx.fillRoundRect(133, 346, 200, 64, 32, kLime);
  textCenter(gfx, 233, 346, 64, "完成", kFont28, kBlack);
}

namespace {
void historyHeader(Arduino_GFX& gfx) {
  const String title = "历史记录";
  const int width = 28 + 10 + textWidth(title, kFont30);
  const int start = 233 - width / 2;
  drawClockIcon(gfx, start + 14, 60, 28, 2.4f, kLime);
  textLeft(gfx, start + 38, 40, 40, title, kFont30, kLime);
}

void historyRow(Arduino_GFX& gfx, const WorkoutRecord& record, int y, uint64_t now) {
  gfx.fillRoundRect(63, y, 340, kListRowHeight, 26, kCard);
  bool today = false;
  const String date = uiFormatRecordDate(record.startedAtMs, now, &today);
  textLeft(gfx, 85, y + 7, 24, date, kFont20, today ? kLime : kLightGray);
  const bool long_ = record.seconds >= 3600;
  textLeft(gfx, 85, y + 31, 40, uiFormatDuration(record.seconds), long_ ? kFont28 : kFont34, kWhite);

  const String distance = formatDistance(record.distanceM >= 0 ? record.distanceM / 1000.0f : -1.0f);
  const String unit = "公里";
  const int unitWidth = textWidth(unit, kFont20);
  const int baseline = baselineFor(y + 10, 30, kFont24);
  drawText(gfx, 381 - unitWidth, baseline, unit, kFont20, kLightGray);
  drawText(gfx, 381 - unitWidth - 4 - textWidth(distance, kFont24), baseline, distance, kFont24, kWhite);
  const String kcal = (record.caloriesKcal >= 0 ? String(static_cast<int>(record.caloriesKcal + 0.5f)) : String("--")) +
                      " 千卡";
  textRight(gfx, 381, y + 40, 26, kcal, kFont20, kLightGray);
}

void detailButtons(Arduino_GFX& gfx, bool second) {
  roundButton(gfx, 131, 350, 60, kButton);
  drawChevron(gfx, 161, 380, 0, kWhite);
  roundButton(gfx, 203, 350, 60, kButton);
  drawChevron(gfx, 233, 380, second ? 2 : 1, kLime);
  roundButton(gfx, 275, 350, 60, kButton);
  drawTrash(gfx, 305, 380, kRed);
}

void detailDate(Arduino_GFX& gfx, const WorkoutRecord& record, uint64_t now, int cx, int top, int lineHeight,
                const EmbeddedFont& font) {
  bool today = false;
  const String date = uiFormatRecordDate(record.startedAtMs, now, &today);
  if (today) {
    const String head = "今天";
    const String rest = date.substring(head.length());
    const int width = textWidth(head, font) + textWidth(rest, font);
    const int start = cx - width / 2;
    textLeft(gfx, start, top, lineHeight, head, font, kLime);
    textLeft(gfx, start + textWidth(head, font), top, lineHeight, rest, font, kLightGray);
  } else {
    textCenter(gfx, cx, top, lineHeight, date, font, kLightGray);
  }
}

void statCard(Arduino_GFX& gfx, int x, int y, const String& label, const String& value, const String& unit) {
  gfx.fillRoundRect(x, y, 150, 100, 28, kCard);
  textCenter(gfx, x + 75, y + 14, 26, label, kFont22, kLightGray);
  const bool missing = value == "--";
  const int totalW = textWidth(value, kFont40) + (missing ? 0 : 4 + textWidth(unit, kFont20));
  const EmbeddedFont& valueFont = (!missing && totalW > 130) ? kFont34 : kFont40;
  const int baseline = baselineFor(y + 42, 46, valueFont);
  valueWithUnit(gfx, x + 75, baseline, value, valueFont, missing ? kMissing : kWhite, missing ? String("") : unit,
                kFont20, kMidGray, 4);
}
}  // namespace

void uiDrawHistory(Arduino_GFX& gfx, const HistoryView& view) {
  gfx.fillScreen(kBlack);
  if (view.load == HistoryLoad::Loading) {
    screenTrack(gfx);
    historyHeader(gfx);
    ring(gfx, 233, 196, 0, 360, 32, 24, kRingOff);
    arcStroke(gfx, 233, 196, 28, view.spinnerDeg - 90, view.spinnerDeg, 8, kLime);
    textCenter(gfx, 233, 252, 32, "正在读取记录…", kFont24, kLightGray);
    backButton(gfx, 205, 380, 56);
    return;
  }
  if (view.load == HistoryLoad::Failed) {
    screenTrack(gfx);
    historyHeader(gfx);
    roundButton(gfx, 193, 140, 80, kRedBg);
    drawExclamation(gfx, 233, 180, 40, kRed);
    textCenter(gfx, 233, 236, 36, "记录读取失败", kFont28, kWhite);
    gfx.fillRoundRect(114, 322, 164, 64, 32, kLime);
    textCenter(gfx, 196, 322, 64, "重试", kFont26, kBlack);
    backButton(gfx, 288, 322, 64);
    return;
  }
  if (view.count == 0) {
    screenTrack(gfx);
    drawClockIcon(gfx, 233, 122, 84, 2.6f, kIconGray);
    textCenter(gfx, 233, 180, 40, "还没有运动记录", kFont30, kWhite);
    textCenter(gfx, 233, 228, 30, "完成一次运动后", kFont22, kLightGray);
    textCenter(gfx, 233, 258, 30, "记录会出现在这里", kFont22, kLightGray);
    backButton(gfx, 205, 340, 56);
    return;
  }

  const int firstVisible = max(0, view.scroll / kListRowPitch);
  for (int i = firstVisible; i < view.count; ++i) {
    const int y = kListTop + i * kListRowPitch - view.scroll;
    if (y > kListTop + kListHeight) break;
    if (y + kListRowHeight < kListTop) continue;
    const int slot = i - view.first;
    if (slot >= 0 && slot < view.loaded) historyRow(gfx, view.records[slot], y, view.nowUtcMs);
  }
  gfx.fillRect(40, 0, 386, kListTop, kBlack);
  gfx.fillRect(40, kListTop + kListHeight, 386, 466 - kListTop - kListHeight, kBlack);
  screenTrack(gfx);
  historyHeader(gfx);
  textCenter(gfx, 233, 82, 24, "最近 " + String(view.count) + " 次", kFont20, kMidGray);

  const int maxScroll = uiListMaxScroll(view.count);
  if (maxScroll > 0) {
    const int track = 180;
    const int content = kListHeight + maxScroll;
    const int thumb = max(28, track * kListHeight / content);
    const int thumbTop = 150 + (track - thumb) * view.scroll / maxScroll;
    gfx.fillRoundRect(426, 150, 5, track, 2, kTrack);
    gfx.fillRoundRect(426, thumbTop, 5, thumb, 2, kLime);
  }
  backButton(gfx, 205, 380, 56);
}

void uiDrawDetail(Arduino_GFX& gfx, const DetailView& view) {
  gfx.fillScreen(kBlack);
  screenTrack(gfx);
  const WorkoutRecord& r = view.record;
  detailDate(gfx, r, view.nowUtcMs, 233, 40, 28, kFont22);
  textCenter(gfx, 233, 74, 80, uiFormatDuration(r.seconds), r.seconds >= 3600 ? kFont56 : kFont72, kWhite);
  textCenter(gfx, 233, 156, 28, "运动时长", kFont22, kLightGray);

  const float km = r.distanceM >= 0 ? r.distanceM / 1000.0f : -1.0f;
  const float speed = (r.distanceM >= 0 && r.seconds > 0) ? r.distanceM / r.seconds * 3.6f : -1.0f;
  const String values[] = {formatDistance(km),
                           r.caloriesKcal >= 0 ? String(static_cast<int>(r.caloriesKcal + 0.5f)) : String("--"),
                           formatFixed(speed, 1)};
  const char* units[] = {"公里", "千卡", "平均 km/h"};
  const int centers[] = {103, 233, 363};
  for (int i = 0; i < 3; ++i) {
    const EmbeddedFont& font = textWidth(values[i], kFont46) <= 116 ? kFont46 : kFont40;
    textCenter(gfx, centers[i], 200, 54, values[i], font, values[i] == "--" ? kMissing : kWhite);
    textCenter(gfx, centers[i], 254, 28, units[i], kFont22, kLightGray);
  }
  gfx.fillRect(167, 202, 2, 78, kDivider);
  gfx.fillRect(297, 202, 2, 78, kDivider);
  detailButtons(gfx, false);
}

void uiDrawDetail2(Arduino_GFX& gfx, const DetailView& view) {
  gfx.fillScreen(kBlack);
  screenTrack(gfx);
  const WorkoutRecord& r = view.record;
  textCenter(gfx, 233, 42, 32, "详细数据", kFont24, kLightGray);
  statCard(gfx, 79, 84, "平均踏频", r.avgRpm >= 0 ? String(static_cast<int>(r.avgRpm + 0.5f)) : String("--"), "RPM");
  statCard(gfx, 237, 84, "平均阻力", formatFixed(r.avgResistance, 1), "级");
  statCard(gfx, 79, 192, "平均心率", r.avgHeartRate > 0 ? String(r.avgHeartRate) : String("--"), "次/分");
  statCard(gfx, 237, 192, "最高心率", r.maxHeartRate > 0 ? String(r.maxHeartRate) : String("--"), "次/分");
  if (r.avgHeartRate <= 0 && r.maxHeartRate <= 0) {
    textCenter(gfx, 233, 298, 24, "本次没有心率数据", kFont20, kMidGray);
  }
  detailButtons(gfx, true);
}

void uiDrawDeleteConfirm(Arduino_GFX& gfx, const DetailView& view) {
  gfx.fillScreen(kBlack);
  screenTrack(gfx);
  const WorkoutRecord& r = view.record;
  textCenter(gfx, 233, 80, 40, "删除这条记录？", kFont30, kWhite);
  gfx.fillRoundRect(83, 140, 300, 88, 28, kCard);
  detailDate(gfx, r, view.nowUtcMs, 233, 154, 24, kFont20);
  const String summary = uiFormatDuration(r.seconds) + " · " +
                         formatDistance(r.distanceM >= 0 ? r.distanceM / 1000.0f : -1.0f) + " 公里";
  const EmbeddedFont& summaryFont = textWidth(summary, kFont28) <= 276 ? kFont28 : kFont24;
  textCenter(gfx, 233, 178, 36, fitText(summary, summaryFont, 276), summaryFont, kWhite);
  if (view.deleteFailed) {
    toast(gfx, 133, 240, 200, 48, "删除失败", kRedBg, kRed, kRedText);
  } else {
    textCenter(gfx, 233, 244, 28, "删除后无法恢复", kFont22, kLightGray);
  }
  gfx.fillRoundRect(87, 322, 140, 64, 32, kButton);
  textCenter(gfx, 157, 322, 64, "取消", kFont26, kWhite);
  gfx.fillRoundRect(239, 322, 140, 64, 32, kRed);
  textCenter(gfx, 309, 322, 64, "删除", kFont26, kBlack);
}

// ---------------------------------------------------------------------------------------------
// Hit testing

namespace {
bool inRect(int x, int y, int left, int top, int w, int h) {
  return x >= left && x < left + w && y >= top && y < top + h;
}

bool inCircle(int x, int y, int left, int top, int size, int slop) {
  const int r = size / 2 + slop;
  const int dx = x - (left + size / 2), dy = y - (top + size / 2);
  return dx * dx + dy * dy <= r * r;
}

int listRowAt(int y, int scroll, int count) {
  if (y < kListTop || y >= kListTop + kListHeight) return -1;
  const int offset = y - kListTop + scroll;
  const int row = offset / kListRowPitch;
  if (offset % kListRowPitch >= kListRowHeight || row >= count) return -1;
  return row;
}
}  // namespace

UiAction uiHitTest(UiScreen screen, const ScanView* scan, int scroll, int listCount, int x, int y, int* row) {
  switch (screen) {
    case UiScreen::Scan: {
      if (!scan) return UiAction::None;
      if (scan->mode == ScanMode::Connecting) {
        return inRect(x, y, 141, 330, 184, 84) ? UiAction::CancelConnect : UiAction::None;
      }
      if (scan->mode == ScanMode::ConnectFail) {
        if (inRect(x, y, 104, 320, 179, 84)) return UiAction::RetryConnect;
        if (inCircle(x, y, 288, 330, 64, 5)) return UiAction::Back;
        return UiAction::None;
      }
      if (inCircle(x, y, 288, 362, 64, 5)) return UiAction::OpenHistory;
      if (inRect(x, y, 104, 354, 179, 82)) return UiAction::ToggleScan;
      if (scan->mode == ScanMode::Scanning || scan->mode == ScanMode::Stopped) {
        if (inRect(x, y, 48, 100, 370, 90)) return UiAction::Card0;
        if (inRect(x, y, 48, 200, 370, 90)) return UiAction::Card1;
        if (inRect(x, y, 103, 296, 260, 58)) return UiAction::OpenOthers;
      } else if (scan->mode == ScanMode::Empty && scan->deviceCount > 0) {
        if (inRect(x, y, 103, 296, 260, 58)) return UiAction::OpenOthers;
      }
      return UiAction::None;
    }
    case UiScreen::Others:
    case UiScreen::History: {
      if (screen == UiScreen::History && listCount < 0) {  // read failed
        if (inRect(x, y, 104, 314, 179, 80)) return UiAction::Retry;
        if (inCircle(x, y, 288, 322, 64, 5)) return UiAction::Back;
        return UiAction::None;
      }
      if (inCircle(x, y, 205, 380, 56, 12)) return UiAction::Back;
      if (screen == UiScreen::History && listCount == 0) {
        if (inCircle(x, y, 205, 340, 56, 12)) return UiAction::Back;
        return UiAction::None;
      }
      if (x >= 63 && x < 403) {
        const int index = listRowAt(y, scroll, listCount);
        if (index >= 0) {
          if (row) *row = index;
          return UiAction::ListRow;
        }
      }
      return UiAction::None;
    }
    case UiScreen::Workout: {
      const int minusX = x - 82, plusX = x - 384, buttonY = y - 217;
      if (minusX * minusX + buttonY * buttonY <= 58 * 58) return UiAction::Decrease;
      if (plusX * plusX + buttonY * buttonY <= 58 * 58) return UiAction::Increase;
      if (uiInTimeArea(x, y)) return UiAction::TimeArea;
      return UiAction::None;
    }
    case UiScreen::WorkoutDisconnected:
      return inRect(x, y, 123, 330, 220, 84) ? UiAction::EndWorkout : UiAction::None;
    case UiScreen::Done:
      return inRect(x, y, 123, 336, 220, 84) ? UiAction::Finish : UiAction::None;
    case UiScreen::Detail:
    case UiScreen::Detail2:
      if (inCircle(x, y, 131, 350, 60, 6)) return UiAction::Back;
      if (inCircle(x, y, 203, 350, 60, 6)) return screen == UiScreen::Detail ? UiAction::NextPage : UiAction::PrevPage;
      if (inCircle(x, y, 275, 350, 60, 6)) return UiAction::Delete;
      return UiAction::None;
    case UiScreen::DeleteConfirm:
      if (inRect(x, y, 81, 314, 152, 80)) return UiAction::CancelDelete;
      if (inRect(x, y, 233, 314, 152, 80)) return UiAction::ConfirmDelete;
      return UiAction::None;
  }
  return UiAction::None;
}
