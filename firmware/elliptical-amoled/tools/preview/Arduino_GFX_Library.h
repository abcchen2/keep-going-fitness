#pragma once
#include "Arduino.h"
class Arduino_GFX {
 public:
  static const int W = 466, H = 466;
  uint16_t fb[W * H];
  void px(int x, int y, uint16_t c) { if (x >= 0 && y >= 0 && x < W && y < H) fb[y * W + x] = c; }
  void fillScreen(uint16_t c) { for (auto& p : fb) p = c; }
  void fillRect(int x, int y, int w, int h, uint16_t c) { for (int j = y; j < y + h; ++j) for (int i = x; i < x + w; ++i) px(i, j, c); }
  void drawFastHLine(int x, int y, int w, uint16_t c) { fillRect(x, y, w, 1, c); }
  void drawFastVLine(int x, int y, int h, uint16_t c) { fillRect(x, y, 1, h, c); }
  void fillCircle(int x0, int y0, int r, uint16_t c) {
    for (int y = -r; y <= r; ++y) for (int x = -r; x <= r; ++x) if (x * x + y * y <= r * r + r) px(x0 + x, y0 + y, c);
  }
  bool inRound(int i, int j, int x, int y, int w, int h, int r) {
    if (i < x || j < y || i >= x + w || j >= y + h) return false;
    int cx = i < x + r ? x + r : (i >= x + w - r ? x + w - r - 1 : i);
    int cy = j < y + r ? y + r : (j >= y + h - r ? y + h - r - 1 : j);
    int dx = i - cx, dy = j - cy;
    return dx * dx + dy * dy <= r * r + r;
  }
  void fillRoundRect(int x, int y, int w, int h, int r, uint16_t c) {
    r = std::min(r, std::min(w, h) / 2);
    for (int j = y; j < y + h; ++j) for (int i = x; i < x + w; ++i) if (inRound(i, j, x, y, w, h, r)) px(i, j, c);
  }
  void drawRoundRect(int x, int y, int w, int h, int r, uint16_t c) {
    r = std::min(r, std::min(w, h) / 2);
    for (int j = y; j < y + h; ++j) for (int i = x; i < x + w; ++i)
      if (inRound(i, j, x, y, w, h, r) && !inRound(i, j, x + 1, y + 1, w - 2, h - 2, std::max(0, r - 1))) px(i, j, c);
  }
  void fillTriangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c) {
    int minx = std::min({x0, x1, x2}), maxx = std::max({x0, x1, x2}), miny = std::min({y0, y1, y2}), maxy = std::max({y0, y1, y2});
    auto e = [](int ax, int ay, int bx, int by, int px_, int py_) { return (long)(bx - ax) * (py_ - ay) - (long)(by - ay) * (px_ - ax); };
    long area = e(x0, y0, x1, y1, x2, y2);
    if (area == 0) return;
    for (int y = miny; y <= maxy; ++y) for (int x = minx; x <= maxx; ++x) {
      long w0 = e(x1, y1, x2, y2, x, y), w1 = e(x2, y2, x0, y0, x, y), w2 = e(x0, y0, x1, y1, x, y);
      if ((w0 >= 0 && w1 >= 0 && w2 >= 0) || (w0 <= 0 && w1 <= 0 && w2 <= 0)) px(x, y, c);
    }
  }
  void drawBitmap(int x, int y, const uint8_t* bmp, int w, int h, uint16_t c) {
    int bw = (w + 7) / 8;
    for (int j = 0; j < h; ++j) for (int i = 0; i < w; ++i) if (bmp[j * bw + i / 8] & (0x80 >> (i & 7))) px(x + i, y + j, c);
  }
};
