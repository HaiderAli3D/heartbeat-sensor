#pragma once
#include <stdint.h>

// Monospace 4-bit alpha bitmap font.
struct Font {
  uint8_t w;           // glyph cell width (advance), px
  uint8_t h;           // glyph cell height, px
  uint8_t first;       // first character code
  uint8_t count;       // number of glyphs
  uint16_t glyphBytes; // bytes per glyph
  const uint8_t* bits; // packed nibbles, glyph after glyph
};
