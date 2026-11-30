#include "text.h"

namespace {
uint32_t nextCodePoint(const String& text, size_t& index) {
  const uint8_t first = static_cast<uint8_t>(text[index++]);
  if (first < 0x80) return first;

  int continuation = 0;
  uint32_t codepoint = 0;
  if ((first & 0xE0) == 0xC0) {
    continuation = 1;
    codepoint = first & 0x1F;
  } else if ((first & 0xF0) == 0xE0) {
    continuation = 2;
    codepoint = first & 0x0F;
  } else if ((first & 0xF8) == 0xF0) {
    continuation = 3;
    codepoint = first & 0x07;
  } else {
    return '?';
  }

  for (int i = 0; i < continuation; ++i) {
    if (index >= text.length()) return '?';
    const uint8_t next = static_cast<uint8_t>(text[index]);
    if ((next & 0xC0) != 0x80) return '?';
    ++index;
    codepoint = (codepoint << 6) | (next & 0x3F);
  }
  return codepoint <= 0xFFFF ? codepoint : '?';
}

const FontGlyph* findGlyph(const EmbeddedFont& font, uint16_t codepoint) {
  int low = 0;
  int high = font.glyphCount - 1;
  while (low <= high) {
    const int middle = (low + high) / 2;
    const FontGlyph& glyph = font.glyphs[middle];
    if (glyph.codepoint == codepoint) return &glyph;
    if (glyph.codepoint < codepoint) {
      low = middle + 1;
    } else {
      high = middle - 1;
    }
  }
  if (codepoint == static_cast<uint16_t>('?')) return nullptr;
  return findGlyph(font, static_cast<uint16_t>('?'));
}
}

int fontCapTop(const EmbeddedFont& font) {
  const FontGlyph* zero = findGlyph(font, static_cast<uint16_t>('0'));
  return zero ? zero->yOffset : 0;
}

TextMetrics measureText(const String& text, const EmbeddedFont& font) {
  TextMetrics metrics;
  size_t index = 0;
  bool hasInk = false;
  while (index < text.length()) {
    const FontGlyph* glyph = findGlyph(font, nextCodePoint(text, index));
    if (!glyph) continue;
    metrics.width += glyph->xAdvance;
    if (glyph->width > 0 && glyph->height > 0) {
      const int top = glyph->yOffset;
      const int bottom = top + glyph->height;
      if (!hasInk) {
        metrics.top = top;
        metrics.bottom = bottom;
        hasInk = true;
      } else {
        metrics.top = min(metrics.top, top);
        metrics.bottom = max(metrics.bottom, bottom);
      }
    }
  }
  return metrics;
}

String fitText(const String& text, const EmbeddedFont& font, int maxWidth) {
  if (measureText(text, font).width <= maxWidth) return text;

  size_t index = 0;
  size_t bestBytes = 0;
  while (index < text.length()) {
    nextCodePoint(text, index);
    const String candidate = text.substring(0, index) + "..";
    const int width = measureText(candidate, font).width;
    if (width > maxWidth) break;
    bestBytes = index;
  }
  if (bestBytes == 0) return "..";
  return text.substring(0, bestBytes) + "..";
}

void drawText(Arduino_GFX& gfx, int x, int baseline, const String& text, const EmbeddedFont& font, uint16_t color) {
  size_t index = 0;
  while (index < text.length()) {
    const FontGlyph* glyph = findGlyph(font, nextCodePoint(text, index));
    if (!glyph) continue;
    if (glyph->width > 0 && glyph->height > 0) {
      gfx.drawBitmap(x + glyph->xOffset, baseline + glyph->yOffset,
                     font.bitmaps + glyph->bitmapOffset, glyph->width, glyph->height, color);
    }
    x += glyph->xAdvance;
  }
}

void drawTextTop(Arduino_GFX& gfx, int x, int top, const String& text, const EmbeddedFont& font, uint16_t color) {
  drawText(gfx, x, top - measureText(text, font).top, text, font, color);
}

void drawTextCentered(Arduino_GFX& gfx, int centerX, int top, const String& text, const EmbeddedFont& font, uint16_t color) {
  const TextMetrics metrics = measureText(text, font);
  drawText(gfx, centerX - metrics.width / 2, top - metrics.top, text, font, color);
}

void drawNumberCentered(Arduino_GFX& gfx, int centerX, int top, const String& text, const EmbeddedFont& font, uint16_t color) {
  const TextMetrics metrics = measureText(text, font);
  drawText(gfx, centerX - metrics.width / 2, top - fontCapTop(font), text, font, color);
}

void drawTextRight(Arduino_GFX& gfx, int rightX, int top, const String& text, const EmbeddedFont& font, uint16_t color) {
  const TextMetrics metrics = measureText(text, font);
  drawText(gfx, rightX - metrics.width, top - metrics.top, text, font, color);
}
