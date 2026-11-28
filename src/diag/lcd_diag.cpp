// =====================================================================
//  Standalone LCD diagnostic (env "lcd-diag"). Not part of the main firmware.
//
//  Runs a repeating, serial-narrated sequence on the pins from config.h:
//    1. Pin self-test: measures each LCD pin's rise/fall time by driving it
//       and reading it back. Clean pins switch in well under 1 us. A pin with
//       a capacitor on it (e.g. GPIO6 = battery ADC on the Waveshare kit) is slow.
//    2. SLOW bit-banged ST7789 init + a RED square at top-left. The clock is
//       slowed to suit the measured SCK rise time, so this works even through
//       a capacitor on SCK.
//    3. FAST bit-bang: full screen GREEN, then BLUE.
//    4. The esp_lcd hardware SPI path, the same as display.cpp: full screen
//       WHITE, with every error code and the GPIO matrix routing printed.
//  Send 'm' over serial to run the multimeter phase (each pin held HIGH 3 s).
// =====================================================================
#include <Arduino.h>
#include <driver/gpio.h>
#include <driver/spi_master.h>
#include <esp_cpu.h>
#include <esp_heap_caps.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_vendor.h>
#include <esp_rom_sys.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <stdio.h>

#include "config.h"

static const int LCD_W = 240, LCD_H = 320;  // native portrait

struct NamedPin { const char* name; int gpio; };
static const NamedPin kPins[] = {
    {"SCK", PIN_LCD_SCK}, {"DIN", PIN_LCD_MOSI}, {"CS", PIN_LCD_CS},
    {"D/C", PIN_LCD_DC},  {"BL", PIN_LCD_BL},
};

static int gHalfUs = 0;  // bit-bang half clock period, 0 = as fast as possible

static gpio_num_t G(int p) { return (gpio_num_t)p; }

static void waitIdleBriefly() { vTaskDelay(1); }  // let the idle task feed the watchdog

// ---------------------------------------------------------------------
//  Pins as plain GPIO outputs
// ---------------------------------------------------------------------
static void pinsToGpio() {
  for (const auto& p : kPins) {
    gpio_reset_pin(G(p.gpio));
    gpio_set_pull_mode(G(p.gpio), GPIO_FLOATING);
    gpio_set_direction(G(p.gpio), GPIO_MODE_INPUT_OUTPUT);  // output, readable back
  }
  gpio_set_level(G(PIN_LCD_CS), 1);
  gpio_set_level(G(PIN_LCD_SCK), 0);
  gpio_set_level(G(PIN_LCD_DC), 1);
  gpio_set_level(G(PIN_LCD_MOSI), 0);
  gpio_set_level(G(PIN_LCD_BL), LCD_BL_ACTIVE_HIGH ? 1 : 0);
}

// ---------------------------------------------------------------------
//  1. Pin self-test: time from writing a level to reading it back
// ---------------------------------------------------------------------
static float edgeUs(int pin, int to) {
  const uint32_t mhz = getCpuFrequencyMhz();
  float best = -1;
  for (int rep = 0; rep < 5; rep++) {
    gpio_set_level(G(pin), !to);
    esp_rom_delay_us(5000);  // let the pin settle fully at the start level
    const uint32_t t0 = esp_cpu_get_cycle_count();
    gpio_set_level(G(pin), to);
    uint32_t dt;
    for (;;) {
      dt = esp_cpu_get_cycle_count() - t0;
      if (gpio_get_level(G(pin)) == to) break;
      if (dt > mhz * 5000) return -1;  // > 5 ms: never got there
    }
    const float us = (float)dt / mhz;
    if (best < 0 || us < best) best = us;
  }
  return best;
}

static float pinSelfTest() {
  Serial.println("\n=== 1. PIN SELF-TEST (rise/fall time, read back from the pad) ===");
  Serial.println("    Clean pin: < 1 us. A capacitor on the pin: several us or more.");
  float sckRise = 0;
  for (const auto& p : kPins) {
    const float r = edgeUs(p.gpio, 1), f = edgeUs(p.gpio, 0);
    Serial.printf("    %-4s GPIO%-2d  rise %8.2f us   fall %8.2f us  %s\n", p.name, p.gpio, r, f,
                  (r < 0 || f < 0) ? "<-- STUCK (pin can't reach the level)"
                  : (r > 1.0f || f > 1.0f) ? "<-- SLOW (loaded pin)" : "ok");
    if (p.gpio == PIN_LCD_SCK) sckRise = (r < 0 || f < 0) ? 5000 : (r > f ? r : f);
  }
  // For comparison, also measure GPIO6 and GPIO24 if they aren't LCD pins.
  const int extra[] = {6, 24};
  for (int e : extra) {
    bool used = false;
    for (const auto& p : kPins) used |= (p.gpio == e);
    if (used) continue;
    gpio_reset_pin(G(e));
    gpio_set_pull_mode(G(e), GPIO_FLOATING);
    gpio_set_direction(G(e), GPIO_MODE_INPUT_OUTPUT);
    const float r = edgeUs(e, 1), f = edgeUs(e, 0);
    Serial.printf("    (ref) GPIO%-2d  rise %8.2f us   fall %8.2f us\n", e, r, f);
    gpio_reset_pin(G(e));
  }
  gpio_set_level(G(PIN_LCD_CS), 1);
  gpio_set_level(G(PIN_LCD_SCK), 0);
  gpio_set_level(G(PIN_LCD_DC), 1);
  gpio_set_level(G(PIN_LCD_BL), LCD_BL_ACTIVE_HIGH ? 1 : 0);
  return sckRise;
}

// ---------------------------------------------------------------------
//  Bit-banged ST7789 (SPI mode 0, MSB first)
// ---------------------------------------------------------------------
static inline void half() { if (gHalfUs) esp_rom_delay_us(gHalfUs); }

static void bbByte(uint8_t b) {
  for (int i = 7; i >= 0; i--) {
    gpio_set_level(G(PIN_LCD_MOSI), (b >> i) & 1);
    half();
    gpio_set_level(G(PIN_LCD_SCK), 1);
    half();
    gpio_set_level(G(PIN_LCD_SCK), 0);
  }
}

static void bbBegin(bool data) {
  gpio_set_level(G(PIN_LCD_DC), data ? 1 : 0);
  gpio_set_level(G(PIN_LCD_CS), 0);
  half();
}

static void bbEnd() {
  half();
  gpio_set_level(G(PIN_LCD_CS), 1);
  half();
}

static void bbCmd(uint8_t cmd, const uint8_t* data = nullptr, int n = 0) {
  bbBegin(false);
  bbByte(cmd);
  if (n) {
    half();
    gpio_set_level(G(PIN_LCD_DC), 1);
    for (int i = 0; i < n; i++) bbByte(data[i]);
  }
  bbEnd();
}

static void bbInit() {
  bbCmd(0x01);  delay(150);                       // SWRESET
  bbCmd(0x11);  delay(150);                       // SLPOUT
  { const uint8_t d[] = {0x55}; bbCmd(0x3A, d, 1); delay(10); }  // COLMOD 16 bpp
  { const uint8_t d[] = {0x00}; bbCmd(0x36, d, 1); }             // MADCTL portrait
  bbCmd(LCD_INVERT_COLORS ? 0x21 : 0x20);         // INVON / INVOFF
  bbCmd(0x13);  delay(10);                        // NORON
  bbCmd(0x29);  delay(120);                       // DISPON
}

static void bbFill(int x, int y, int w, int h, uint16_t c) {
  const uint8_t ca[] = {(uint8_t)(x >> 8), (uint8_t)x, (uint8_t)((x + w - 1) >> 8), (uint8_t)(x + w - 1)};
  const uint8_t ra[] = {(uint8_t)(y >> 8), (uint8_t)y, (uint8_t)((y + h - 1) >> 8), (uint8_t)(y + h - 1)};
  bbCmd(0x2A, ca, 4);
  bbCmd(0x2B, ra, 4);
  bbBegin(false);
  bbByte(0x2C);  // RAMWR
  half();
  gpio_set_level(G(PIN_LCD_DC), 1);
  for (int row = 0; row < h; row++) {
    for (int col = 0; col < w; col++) { bbByte(c >> 8); bbByte(c & 0xFF); }
    if (gHalfUs || (row & 31) == 31) waitIdleBriefly();
  }
  bbEnd();
}

// ---------------------------------------------------------------------
//  4. esp_lcd path, same calls as display.cpp
// ---------------------------------------------------------------------
static SemaphoreHandle_t sDone;
static bool IRAM_ATTR onDone(esp_lcd_panel_io_handle_t, esp_lcd_panel_io_event_data_t*, void*) {
  BaseType_t woken = pdFALSE;
  xSemaphoreGiveFromISR(sDone, &woken);
  return woken == pdTRUE;
}

#define CHECK(call)                                                          \
  do {                                                                       \
    esp_err_t e_ = (call);                                                   \
    Serial.printf("    %-48s -> %s\n", #call, esp_err_to_name(e_));          \
  } while (0)

static void dumpPins() {
  fflush(stdout);
  uint64_t mask = BIT64(6) | BIT64(24);
  for (const auto& p : kPins) mask |= BIT64(p.gpio);
  gpio_dump_io_configuration(stdout, mask);
  fflush(stdout);
}

static void espLcdTest() {
  Serial.printf("\n=== 4. esp_lcd HARDWARE SPI (same as display.cpp, %d Hz) -> full screen WHITE ===\n",
                (int)LCD_SPI_HZ);
  if (!sDone) sDone = xSemaphoreCreateCounting(8, 0);
  const int W = LCD_SWAP_XY ? LCD_H : LCD_W, H = LCD_SWAP_XY ? LCD_W : LCD_H, STRIP = 16;
  const size_t bytes = W * STRIP * 2;
  uint16_t* buf = (uint16_t*)heap_caps_malloc(bytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  if (!buf) { Serial.println("    out of DMA memory"); return; }
  for (int i = 0; i < W * STRIP; i++) buf[i] = 0xFFFF;

  spi_bus_config_t bus = {};
  bus.mosi_io_num = PIN_LCD_MOSI;
  bus.miso_io_num = -1;
  bus.sclk_io_num = PIN_LCD_SCK;
  bus.quadwp_io_num = -1;
  bus.quadhd_io_num = -1;
  bus.max_transfer_sz = bytes + 16;
  CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));

  esp_lcd_panel_io_handle_t io = nullptr;
  esp_lcd_panel_io_spi_config_t ioCfg = {};
  ioCfg.cs_gpio_num = PIN_LCD_CS;
  ioCfg.dc_gpio_num = PIN_LCD_DC;
  ioCfg.spi_mode = 0;
  ioCfg.pclk_hz = LCD_SPI_HZ;
  ioCfg.trans_queue_depth = 10;
  ioCfg.on_color_trans_done = onDone;
  ioCfg.lcd_cmd_bits = 8;
  ioCfg.lcd_param_bits = 8;
  CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &ioCfg, &io));

  esp_lcd_panel_handle_t panel = nullptr;
  esp_lcd_panel_dev_config_t pCfg = {};
  pCfg.reset_gpio_num = PIN_LCD_RST;
  pCfg.rgb_ele_order = LCD_BGR ? LCD_RGB_ELEMENT_ORDER_BGR : LCD_RGB_ELEMENT_ORDER_RGB;
  pCfg.bits_per_pixel = 16;
  if (io) CHECK(esp_lcd_new_panel_st7789(io, &pCfg, &panel));

  if (panel) {
    CHECK(esp_lcd_panel_reset(panel));
    delay(120);
    CHECK(esp_lcd_panel_init(panel));
    CHECK(esp_lcd_panel_invert_color(panel, LCD_INVERT_COLORS));
    CHECK(esp_lcd_panel_swap_xy(panel, LCD_SWAP_XY));
    CHECK(esp_lcd_panel_mirror(panel, LCD_MIRROR_X, LCD_MIRROR_Y));
    CHECK(esp_lcd_panel_disp_on_off(panel, true));
    Serial.println("    GPIO routing while esp_lcd owns the pins (SCK/DIN/CS should show an SPI2 output signal):");
    dumpPins();
    int sent = 0;
    for (int y = 0; y < H; y += STRIP) {
      if (esp_lcd_panel_draw_bitmap(panel, 0, y, W, y + STRIP, buf) == ESP_OK) {
        if (xSemaphoreTake(sDone, pdMS_TO_TICKS(500)) == pdTRUE) sent++;
      }
    }
    Serial.printf("    %d/%d strips sent and confirmed by DMA\n", sent, (H + STRIP - 1) / STRIP);
    Serial.println("    >>> LOOK NOW: full screen WHITE expected (5 s) <<<");
    delay(5000);
    esp_lcd_panel_del(panel);
  }
  if (io) esp_lcd_panel_io_del(io);
  spi_bus_free(SPI2_HOST);
  heap_caps_free(buf);
  pinsToGpio();
}

// ---------------------------------------------------------------------
//  5. Multimeter phase
// ---------------------------------------------------------------------
static void multimeterPhase() {
  Serial.println("\n=== 5. MULTIMETER: each pin HIGH (3.3 V) for 3 s, all others LOW ===");
  Serial.println("    Black probe on GND, red probe on the pin AT THE LCD CONNECTOR.");
  for (const auto& p : kPins) {
    for (const auto& q : kPins) gpio_set_level(G(q.gpio), 0);
    gpio_set_level(G(p.gpio), 1);
    Serial.printf("    now HIGH: LCD %-4s (GPIO%d)  -> expect ~3.3 V there, 0 V on the others\n", p.name, p.gpio);
    delay(3000);
  }
  pinsToGpio();
}

// ---------------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  delay(1500);
  Serial.println("\n\n##### LCD DIAGNOSTIC #####");
  Serial.printf("chip rev v%d.%d, CPU %u MHz, PSRAM %u bytes\n", ESP.getChipRevision() / 100,
                ESP.getChipRevision() % 100, (unsigned)getCpuFrequencyMhz(), (unsigned)ESP.getPsramSize());
  Serial.printf("pins: SCK=%d DIN=%d CS=%d DC=%d BL=%d RST=%d\n", PIN_LCD_SCK, PIN_LCD_MOSI, PIN_LCD_CS,
                PIN_LCD_DC, PIN_LCD_BL, PIN_LCD_RST);
  pinsToGpio();
}

void loop() {
  static int cycle = 0;
  Serial.printf("\n################ CYCLE %d ################\n", ++cycle);

  const float sckUs = pinSelfTest();

  // 2. SLOW: half period = 4x the SCK edge time (min 5 us, max 400 us)
  int h = (int)(sckUs * 4.0f + 0.5f);
  gHalfUs = h < 5 ? 5 : (h > 400 ? 400 : h);
  const int sq = gHalfUs > 100 ? 40 : 80;
  Serial.printf("\n=== 2. SLOW BIT-BANG (%d us half-period) -> %dx%d RED square at TOP-LEFT (portrait) ===\n",
                gHalfUs, sq, sq);
  Serial.println("    (black screen first, then the square appears; red may look cyan if inversion is off)");
  bbInit();
  bbFill(0, 0, LCD_W, 8, 0x0000);  // tiny strip so a 'noise' screen is still distinguishable
  bbFill(0, 0, sq, sq, 0xF800);
  Serial.println("    >>> LOOK NOW: RED square expected (5 s) <<<");
  delay(5000);

  // 3. FAST
  gHalfUs = 0;
  Serial.println("\n=== 3. FAST BIT-BANG -> full screen GREEN, then BLUE ===");
  bbInit();
  bbFill(0, 0, LCD_W, LCD_H, 0x07E0);
  Serial.println("    >>> LOOK NOW: GREEN expected (3 s) <<<");
  delay(3000);
  bbFill(0, 0, LCD_W, LCD_H, 0x001F);
  Serial.println("    >>> LOOK NOW: BLUE expected (3 s) <<<");
  delay(3000);

  // 4. esp_lcd
  espLcdTest();

  // Blank the panel so the next cycle starts from a known state.
  gHalfUs = 5;
  bbCmd(0x28);  // DISPOFF
  bbCmd(0x10);  // SLPIN
  gHalfUs = 0;

  Serial.println("\n(send 'm' within 4 s for the multimeter phase)");
  const uint32_t t0 = millis();
  while (millis() - t0 < 4000) {
    if (Serial.available() && Serial.read() == 'm') { multimeterPhase(); break; }
    delay(20);
  }
}
