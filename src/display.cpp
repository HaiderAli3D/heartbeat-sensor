#include "display.h"

#include <Arduino.h>
#include <driver/spi_master.h>
#include <esp_heap_caps.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_vendor.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "config.h"

static esp_lcd_panel_handle_t sPanel = nullptr;
static SemaphoreHandle_t sDone = nullptr;
static uint16_t* sBuf[2] = {nullptr, nullptr};

static bool IRAM_ATTR onColorDone(esp_lcd_panel_io_handle_t, esp_lcd_panel_io_event_data_t*, void*) {
  BaseType_t woken = pdFALSE;
  xSemaphoreGiveFromISR(sDone, &woken);
  return woken == pdTRUE;
}

static bool ok(esp_err_t err, const char* step) {
  if (err != ESP_OK) Serial.printf("[hbs] LCD %s failed: %s\n", step, esp_err_to_name(err));
  return err == ESP_OK;
}

bool Display::begin() {
  const size_t stripBytes = SCREEN_W * STRIP_H * sizeof(uint16_t);
  for (int i = 0; i < 2; i++) {
    sBuf[i] = (uint16_t*)heap_caps_malloc(stripBytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (!sBuf[i]) return false;
  }
  sDone = xSemaphoreCreateCounting(8, 0);

  spi_bus_config_t bus = {};
  bus.mosi_io_num = PIN_LCD_MOSI;
  bus.miso_io_num = -1;
  bus.sclk_io_num = PIN_LCD_SCK;
  bus.quadwp_io_num = -1;
  bus.quadhd_io_num = -1;
  bus.max_transfer_sz = stripBytes + 16;
  if (!ok(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO), "SPI bus")) return false;

  esp_lcd_panel_io_handle_t io = nullptr;
  esp_lcd_panel_io_spi_config_t ioCfg = {};
  ioCfg.cs_gpio_num = PIN_LCD_CS;
  ioCfg.dc_gpio_num = PIN_LCD_DC;
  ioCfg.spi_mode = 0;
  ioCfg.pclk_hz = LCD_SPI_HZ;
  ioCfg.trans_queue_depth = 10;
  ioCfg.on_color_trans_done = onColorDone;
  ioCfg.user_ctx = nullptr;
  ioCfg.lcd_cmd_bits = 8;
  ioCfg.lcd_param_bits = 8;
  if (!ok(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &ioCfg, &io), "panel IO")) return false;

  esp_lcd_panel_dev_config_t pCfg = {};
  pCfg.reset_gpio_num = PIN_LCD_RST;
  pCfg.rgb_ele_order = LCD_BGR ? LCD_RGB_ELEMENT_ORDER_BGR : LCD_RGB_ELEMENT_ORDER_RGB;
  pCfg.bits_per_pixel = 16;
  if (!ok(esp_lcd_new_panel_st7789(io, &pCfg, &sPanel), "ST7789 driver")) return false;

  const bool resetOk = ok(esp_lcd_panel_reset(sPanel), "reset");
  delay(120);  // ST7789: wait 120 ms after a reset before SLPOUT (the driver only waits 20 ms)
  if (!resetOk || !ok(esp_lcd_panel_init(sPanel), "init") ||
      !ok(esp_lcd_panel_invert_color(sPanel, LCD_INVERT_COLORS), "invert") ||
      !ok(esp_lcd_panel_swap_xy(sPanel, LCD_SWAP_XY), "swap_xy") ||
      !ok(esp_lcd_panel_mirror(sPanel, LCD_MIRROR_X, LCD_MIRROR_Y), "mirror") ||
      !ok(esp_lcd_panel_disp_on_off(sPanel, true), "disp_on")) {
    esp_lcd_panel_del(sPanel);
    sPanel = nullptr;  // drawFrame() becomes a no-op instead of waiting on transfers forever
    return false;
  }
  return true;
}

void Display::setBacklight(uint8_t level) {
  static bool attached = false;
  if (!attached) { ledcAttach(PIN_LCD_BL, 5000, 8); attached = true; }
  ledcWrite(PIN_LCD_BL, LCD_BL_ACTIVE_HIGH ? level : 255 - level);
}

void Display::drawFrame(const Renderer& r, const UiState& s) {
  if (!sPanel || !sBuf[0] || !sBuf[1]) return;  // display failed to start
  int inflight = 0;
  for (int y = 0, i = 0; y < SCREEN_H; y += STRIP_H, i++) {
    uint16_t* buf = sBuf[i & 1];
    if (inflight == 2) { xSemaphoreTake(sDone, portMAX_DELAY); inflight--; }
    r.renderStrip(buf, y, STRIP_H, s);
    esp_lcd_panel_draw_bitmap(sPanel, 0, y, SCREEN_W, y + STRIP_H, buf);
    inflight++;
  }
  while (inflight) { xSemaphoreTake(sDone, portMAX_DELAY); inflight--; }
}
