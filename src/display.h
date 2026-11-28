// ST7789 LCD over SPI using ESP-IDF's esp_lcd driver, with DMA and two
// strip buffers so the next strip renders while the previous one is sent.
#pragma once
#include <stdint.h>
#include "renderer.h"

class Display {
 public:
  bool begin();
  void setBacklight(uint8_t level);  // 0..255
  // Renders and sends one full frame using the renderer.
  void drawFrame(const Renderer& r, const UiState& s);

  static const int STRIP_H = 16;  // 320 x 16 px = 10 KB per buffer
};
