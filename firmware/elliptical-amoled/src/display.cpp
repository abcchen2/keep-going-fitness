#include "display.h"

#include <Arduino.h>
#include <esp_heap_caps.h>

#include "board.h"

namespace {
class PsrCanvas : public Arduino_Canvas {
 public:
  PsrCanvas(int16_t width, int16_t height, Arduino_G* output)
      : Arduino_Canvas(width, height, output) {
    _framebuffer = static_cast<uint16_t*>(
        heap_caps_aligned_alloc(16, static_cast<size_t>(width) * height * sizeof(uint16_t), MALLOC_CAP_SPIRAM));
  }
  bool hasBuffer() const { return _framebuffer != nullptr; }
};
}

bool Display::begin() {
  bus_ = new Arduino_ESP32QSPI(board::kLcdCs, board::kLcdSck, board::kLcdD0,
                               board::kLcdD1, board::kLcdD2, board::kLcdD3);
  panel_ = new Arduino_CO5300(bus_, board::kLcdReset, 0, board::kScreenWidth,
                              board::kScreenHeight, board::kLcdColumnOffset, 0, 0, 0);
  if (!panel_->begin()) {
    Serial.println("[DISPLAY] CO5300 initialization failed");
    return false;
  }

  panel_->setBrightness(200);
  auto* psrCanvas = new PsrCanvas(board::kScreenWidth, board::kScreenHeight, panel_);
  canvas_ = psrCanvas;
  if (!psrCanvas->hasBuffer() || !canvas_->begin(GFX_SKIP_OUTPUT_BEGIN)) {
    Serial.println("[DISPLAY] PSRAM framebuffer allocation failed");
    return false;
  }

  canvas_->fillScreen(RGB565_BLACK);
  canvas_->flush();
  Serial.println("[DISPLAY] CO5300 466x466 QSPI ready");
  return true;
}

Arduino_GFX& Display::canvas() {
  return *canvas_;
}

void Display::flush() {
  canvas_->flush();
}
