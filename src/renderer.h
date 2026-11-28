// Draws the sensor screen one horizontal strip at a time, so the whole
// frame never has to sit in RAM. Platform independent (also builds on a PC
// for previews: see tools/host_preview).
#pragma once
#include <stdint.h>
#include "ui_state.h"

class Renderer {
 public:
  // Allocates about 154 KB (background + radius maps) and precomputes the
  // static background. Returns false if memory could not be allocated.
  // progress (optional) is called with 0..100 while the background builds.
  bool begin(void (*progress)(int pct) = nullptr);

  // Renders rows [y0, y0 + h) into dst (SCREEN_W * h pixels).
  // Pixels are RGB565 in big-endian byte order, ready to send to the LCD.
  void renderStrip(uint16_t* dst, int y0, int h, const UiState& s) const;

 private:
  uint8_t* bgIdx_ = nullptr;   // palette index per pixel
  uint8_t* radius_ = nullptr;  // distance from apex in px, 255 = outside fan
  uint16_t pal_[256];          // byte-swapped RGB565
  int palCount_ = 0;
  uint8_t tail_[WAVE_TAIL + 4];

  uint8_t paletteIndex(uint16_t c);
  void buildBackground(void (*progress)(int pct));
};
