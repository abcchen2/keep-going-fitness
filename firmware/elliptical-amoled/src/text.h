#pragma once

#include <Arduino.h>
#include <Arduino_GFX_Library.h>

struct FontGlyph {
  uint16_t codepoint;
  uint8_t width;
  uint8_t height;
  uint8_t xAdvance;
  int8_t xOffset;
  int8_t yOffset;
  uint32_t bitmapOffset;
};

struct EmbeddedFont {
  const FontGlyph* glyphs;
  const uint8_t* bitmaps;
  uint16_t glyphCount;
};

struct TextMetrics {
  int width = 0;
  int top = 0;
  int bottom = 0;
};

extern const EmbeddedFont kFont20;
extern const EmbeddedFont kFont21;
extern const EmbeddedFont kFont22;
extern const EmbeddedFont kFont24;
extern const EmbeddedFont kFont26;
extern const EmbeddedFont kFont28;
extern const EmbeddedFont kFont30;
extern const EmbeddedFont kFont32;
extern const EmbeddedFont kFont34;
extern const EmbeddedFont kFont40;
extern const EmbeddedFont kFont46;
extern const EmbeddedFont kFont52;
extern const EmbeddedFont kFont56;
extern const EmbeddedFont kFont66;
extern const EmbeddedFont kFont72;
extern const EmbeddedFont kFont128;

TextMetrics measureText(const String& text, const EmbeddedFont& font);
int fontCapTop(const EmbeddedFont& font);
String fitText(const String& text, const EmbeddedFont& font, int maxWidth);
void drawText(Arduino_GFX& gfx, int x, int baseline, const String& text, const EmbeddedFont& font, uint16_t color);
void drawTextTop(Arduino_GFX& gfx, int x, int top, const String& text, const EmbeddedFont& font, uint16_t color);
void drawTextCentered(Arduino_GFX& gfx, int centerX, int top, const String& text, const EmbeddedFont& font, uint16_t color);
void drawNumberCentered(Arduino_GFX& gfx, int centerX, int top, const String& text, const EmbeddedFont& font, uint16_t color);
void drawTextRight(Arduino_GFX& gfx, int rightX, int top, const String& text, const EmbeddedFont& font, uint16_t color);
