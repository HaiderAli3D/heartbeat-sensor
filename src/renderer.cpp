#include "renderer.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "font_data.h"

#ifdef ESP_PLATFORM
#include <esp_heap_caps.h>
#endif

#include "config.h"

// ---------------------------------------------------------------------
//  Theme (RGB888). Change these to restyle the screen.
// ---------------------------------------------------------------------
struct C3 { float r, g, b; };
static const C3 COL_SCREEN   = {4, 9, 6};
static const C3 COL_PANEL    = {7, 16, 11};
static const C3 COL_FAN_IN   = {16, 46, 30};
static const C3 COL_FAN_OUT  = {8, 24, 15};
static const C3 COL_GRID     = {38, 110, 70};
static const C3 COL_RADIAL   = {30, 84, 54};
static const C3 COL_EDGE     = {70, 190, 120};
static const C3 COL_SELF     = {140, 255, 190};

static const uint32_t RGB_TEXT      = 0x8CFFBE;  // bright mint
static const uint32_t RGB_TEXT_DIM  = 0x3F8C62;
static const uint32_t RGB_WAVE      = 0x9CFFC8;
static const uint32_t RGB_BLIP_CORE = 0xFF5040;
static const uint32_t RGB_BLIP_GLOW = 0xFF2010;
static const uint32_t RGB_WARN      = 0xFFB030;
static const uint32_t RGB_BOX       = 0x030805;

// ---------------------------------------------------------------------
//  RGB565 helpers
// ---------------------------------------------------------------------
static inline uint16_t rgb565(uint32_t rgb) {
  return (uint16_t)(((rgb >> 8) & 0xF800) | ((rgb >> 5) & 0x07E0) | ((rgb >> 3) & 0x001F));
}
static inline uint16_t rgb565f(float r, float g, float b) {
  auto c8 = [](float v) -> uint32_t { return v <= 0 ? 0u : v >= 255 ? 255u : (uint32_t)(v + 0.5f); };
  return rgb565((c8(r) << 16) | (c8(g) << 8) | c8(b));
}
static inline uint16_t swp(uint16_t c) { return (uint16_t)((c >> 8) | (c << 8)); }

// Blend fg over bg (both unswapped RGB565), alpha 0..255.
static inline uint16_t blend(uint16_t bg, uint16_t fg, uint32_t a) {
  uint32_t a5 = (a + 4) >> 3;  // 0..32
  uint32_t b = (bg | ((uint32_t)bg << 16)) & 0x07E0F81Fu;
  uint32_t f = (fg | ((uint32_t)fg << 16)) & 0x07E0F81Fu;
  b += ((f - b) * a5) >> 5;
  b &= 0x07E0F81Fu;
  return (uint16_t)(b | (b >> 16));
}
// Blend onto a byte-swapped destination pixel.
static inline void put(uint16_t* p, uint16_t fg, uint32_t a) {
  if (a == 0) return;
  if (a >= 255) { *p = swp(fg); return; }
  *p = swp(blend(swp(*p), fg, a));
}

static inline float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
static inline C3 mix(C3 a, C3 b, float t) {
  return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t};
}

static uint32_t isqrt32(uint32_t n) {
  uint32_t res = 0, bit = 1u << 30;
  while (bit > n) bit >>= 2;
  while (bit) {
    if (n >= res + bit) { n -= res + bit; res = (res >> 1) + bit; }
    else res >>= 1;
    bit >>= 2;
  }
  return res;
}

// ---------------------------------------------------------------------
//  Strip canvas: clipped drawing into rows [y0, y0+h)
// ---------------------------------------------------------------------
namespace {
struct Strip {
  uint16_t* d;
  int y0, h;
  inline bool rowIn(int y) const { return y >= y0 && y < y0 + h; }
  inline uint16_t* at(int x, int y) const { return d + (y - y0) * SCREEN_W + x; }
};

void fillRect(const Strip& s, int x, int y, int w, int h, uint16_t c, uint32_t a = 255) {
  int ya = y < s.y0 ? s.y0 : y, yb = (y + h) > (s.y0 + s.h) ? (s.y0 + s.h) : (y + h);
  int xa = x < 0 ? 0 : x, xb = (x + w) > SCREEN_W ? SCREEN_W : (x + w);
  for (int yy = ya; yy < yb; yy++)
    for (int xx = xa; xx < xb; xx++) put(s.at(xx, yy), c, a);
}
void rectOutline(const Strip& s, int x, int y, int w, int h, uint16_t c, uint32_t a = 255) {
  fillRect(s, x, y, w, 1, c, a);
  fillRect(s, x, y + h - 1, w, 1, c, a);
  fillRect(s, x, y + 1, 1, h - 2, c, a);
  fillRect(s, x + w - 1, y + 1, 1, h - 2, c, a);
}
enum Align { LEFT, CENTER, RIGHT };
int textWidth(const char* str, const Font& f) { return (int)strlen(str) * f.w; }
void text(const Strip& s, int x, int y, const char* str, const Font& f, uint16_t c,
          uint32_t alpha = 255, Align al = LEFT) {
  if (y >= s.y0 + s.h || y + f.h <= s.y0) return;
  int w = textWidth(str, f);
  if (al == CENTER) x -= w / 2;
  else if (al == RIGHT) x -= w;
  for (const char* p = str; *p; p++, x += f.w) {
    int ch = (uint8_t)*p;
    if (ch < f.first || ch >= f.first + f.count || ch == ' ') continue;
    const uint8_t* g = f.bits + (ch - f.first) * f.glyphBytes;
    for (int gy = 0; gy < f.h; gy++) {
      int yy = y + gy;
      if (!s.rowIn(yy)) continue;
      for (int gx = 0; gx < f.w; gx++) {
        int xx = x + gx;
        if (xx < 0 || xx >= SCREEN_W) continue;
        int i = gy * f.w + gx;
        uint8_t nib = (i & 1) ? (g[i >> 1] & 0x0F) : (g[i >> 1] >> 4);
        if (nib) put(s.at(xx, yy), c, (nib * 17u * alpha) / 255u);
      }
    }
  }
}
}  // namespace

// ---------------------------------------------------------------------
//  Background precompute
// ---------------------------------------------------------------------
uint8_t Renderer::paletteIndex(uint16_t c) {
  uint16_t sc = swp(c);
  for (int i = 0; i < palCount_; i++)
    if (pal_[i] == sc) return (uint8_t)i;
  if (palCount_ < 256) { pal_[palCount_] = sc; return (uint8_t)palCount_++; }
  // Palette full: nearest colour.
  int best = 0; int32_t bestD = INT32_MAX;
  int r = c >> 11, g = (c >> 5) & 63, b = c & 31;
  for (int i = 0; i < 256; i++) {
    uint16_t p = swp(pal_[i]);
    int dr = r - (p >> 11), dg = g - ((p >> 5) & 63), db = b - (p & 31);
    int32_t d = 4 * dr * dr + dg * dg + 4 * db * db;
    if (d < bestD) { bestD = d; best = i; }
  }
  return (uint8_t)best;
}

void Renderer::buildBackground(void (*progress)(int pct)) {
  const float PI_F = 3.14159265f;
  const float fov = RADAR_FOV_DEG * PI_F / 180.0f;
  const float R = (float)FAN_R;
  const float radials[3] = {-30.0f * PI_F / 180.0f, 0.0f, 30.0f * PI_F / 180.0f};
  float rc[3], rs[3];
  for (int i = 0; i < 3; i++) { rc[i] = cosf(radials[i]); rs[i] = sinf(radials[i]); }
  const float ec = cosf(fov), es = sinf(fov);

  // Small cache so the linear palette search stays fast.
  uint16_t lastC = 0xFFFF; uint8_t lastI = 0;

  for (int y = 0; y < SCREEN_H; y++) {
    if (progress && (y % 12) == 0) progress(y * 100 / SCREEN_H);
    const float scan = (y & 1) ? 0.84f : 1.0f;
    for (int x = 0; x < SCREEN_W; x++) {
      const float cx = x + 0.5f, cy = y + 0.5f;
      const float dx = cx - APEX_X, dy = APEX_Y - cy;
      const float r = sqrtf(dx * dx + dy * dy);
      const float th = atan2f(dx, dy);  // 0 = straight ahead
      const float ath = fabsf(th);

      // Outside the fan: dark screen with a soft vignette.
      float vx = (cx - SCREEN_W / 2.0f) / (SCREEN_W / 2.0f), vy = (cy - SCREEN_H / 2.0f) / (SCREEN_H / 2.0f);
      float vig = 1.0f - 0.35f * clamp01((vx * vx + vy * vy) * 0.5f);
      C3 col = {COL_SCREEN.r * vig, COL_SCREEN.g * vig, COL_SCREEN.b * vig};
      if (y < STATUS_H) col = COL_PANEL;
      if (y == STATUS_H) col = mix(COL_PANEL, COL_GRID, 0.55f);

      // Fan coverage with anti-aliased edges.
      float inFan = 0.0f;
      if (dy > -1.0f) {
        float radCov = clamp01(R + 0.5f - r);
        float angCov = clamp01((fov - ath) * r + 0.5f);
        inFan = radCov * angCov;
      }
      if (inFan > 0.0f) {
        C3 fan = mix(COL_FAN_IN, COL_FAN_OUT, clamp01(r / R));
        col = mix(col, fan, inFan);
        // Dotted range rings at 1/4, 2/4, 3/4.
        for (int k = 1; k <= 3; k++) {
          float d = fabsf(r - R * k / 4.0f);
          float cov = clamp01(1.0f - d / 0.9f);
          if (cov > 0) {
            float arc = r * (th + PI_F);
            float dash = fmodf(arc, 6.0f) < 3.0f ? 1.0f : 0.15f;
            col = mix(col, COL_GRID, cov * dash * inFan);
          }
        }
        // Dashed bearing lines at -30, 0, +30 degrees.
        for (int i = 0; i < 3; i++) {
          float along = dx * rs[i] + dy * rc[i];
          if (along < 14.0f || along > R) continue;
          float perp = fabsf(dx * rc[i] - dy * rs[i]);
          float cov = clamp01(1.0f - perp / 0.75f);
          if (cov > 0) {
            float dash = fmodf(along, 8.0f) < 4.0f ? 0.85f : 0.2f;
            col = mix(col, COL_RADIAL, cov * dash);
          }
        }
      }
      // Solid outer arc.
      if (ath <= fov + 0.01f && dy > 0) {
        float cov = clamp01(1.3f - fabsf(r - R));
        col = mix(col, COL_EDGE, cov);
      }
      // Side edges of the fan.
      for (int side = -1; side <= 1; side += 2) {
        float sn = es * side;
        float along = dx * sn + dy * ec;
        if (along < 0 || along > R + 0.5f) continue;
        float perp = fabsf(dx * ec - dy * sn);
        col = mix(col, COL_EDGE, clamp01(1.2f - perp));
      }
      // Bearing ticks every 10 degrees just inside the outer arc.
      if (r > R - 7 && r < R && dy > 0) {
        for (int deg = -60; deg <= 60; deg += 10) {
          float t = deg * PI_F / 180.0f;
          float perp = fabsf(dx * cosf(t) - dy * sinf(t));
          if (perp < 1.0f) col = mix(col, COL_EDGE, clamp01(1.0f - perp) * 0.9f);
        }
      }
      // "You" marker: small upward chevron at the apex.
      {
        float px = cx - APEX_X, py = cy - APEX_Y;  // py negative = up
        if (py >= -11 && py <= 3) {
          float half = (py + 11) * 0.55f;          // widens downward
          float inner = (py + 5) * 0.55f;          // notch
          float ax = fabsf(px);
          if (ax <= half && !(py > -5 && ax < inner)) col = COL_SELF;
        }
      }

      col.r *= scan; col.g *= scan; col.b *= scan;
      uint16_t c = rgb565f(col.r, col.g, col.b);
      uint8_t idx;
      if (c == lastC) idx = lastI;
      else { idx = paletteIndex(c); lastC = c; lastI = idx; }
      bgIdx_[y * SCREEN_W + x] = idx;

      bool inside = dy > 0 && r <= R && ath <= fov;
      radius_[y * SCREEN_W + x] = inside ? (uint8_t)(r + 0.5f) : 255;
    }
  }
}

// Prefer fast internal RAM; fall back to anything (PSRAM) if it is short.
static uint8_t* allocMap(size_t n) {
#ifdef ESP_PLATFORM
  void* p = heap_caps_malloc(n, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (p) return (uint8_t*)p;
#endif
  return (uint8_t*)malloc(n);
}

bool Renderer::begin(void (*progress)(int pct)) {
  if (!bgIdx_) bgIdx_ = allocMap(SCREEN_W * SCREEN_H);
  if (!radius_) radius_ = allocMap(SCREEN_W * SCREEN_H);
  if (!bgIdx_ || !radius_) return false;
  palCount_ = 0;
  buildBackground(progress);
  if (progress) progress(100);
  // Wave tail brightness profile: sharp bright front, soft fading glow behind.
  for (int u = 0; u < WAVE_TAIL + 4; u++) {
    float a;
    if (u <= 2) a = 235.0f;
    else {
      float t = 1.0f - (float)(u - 2) / (float)(WAVE_TAIL - 2);
      a = t > 0 ? 95.0f * t * t : 0.0f;
    }
    tail_[u] = (uint8_t)a;
  }
  return true;
}

// ---------------------------------------------------------------------
//  Per-frame drawing
// ---------------------------------------------------------------------
static void rangeLabel(char* out, uint16_t rangeMm, int k, bool unit) {
  int dm = rangeMm / 100 * k / 4;  // decimetres
  if (dm % 10 == 0) snprintf(out, 8, unit ? "%dm" : "%d", dm / 10);
  else snprintf(out, 8, unit ? "%d.%dm" : "%d.%d", dm / 10, dm % 10);
}

void Renderer::renderStrip(uint16_t* dst, int y0, int h, const UiState& st) const {
  Strip s{dst, y0, h};
  const uint16_t cText = rgb565(RGB_TEXT), cDim = rgb565(RGB_TEXT_DIM), cWarn = rgb565(RGB_WARN);
  const uint16_t cWave = rgb565(RGB_WAVE), cCore = rgb565(RGB_BLIP_CORE), cGlow = rgb565(RGB_BLIP_GLOW);
  const uint16_t cBox = rgb565(RGB_BOX);
  const bool blink = (st.now / 400) & 1;

  // ---- Splash screen -------------------------------------------------
  if (st.mode == UI_SPLASH) {
    uint16_t bg = swp(rgb565f(COL_SCREEN.r, COL_SCREEN.g, COL_SCREEN.b));
    for (int i = 0; i < SCREEN_W * h; i++) dst[i] = bg;
    text(s, SCREEN_W / 2, 78, "HEARTBEAT SENSOR", FONT_LARGE, cText, 255, CENTER);
    text(s, SCREEN_W / 2, 106, "24 GHZ MMWAVE TRACKER", FONT_SMALL, cDim, 255, CENTER);
    const int bw = 180, bx = (SCREEN_W - bw) / 2, by = 140;
    rectOutline(s, bx, by, bw, 10, cDim);
    fillRect(s, bx + 2, by + 2, (bw - 4) * st.splashProgress / 100, 6, cText);
    text(s, SCREEN_W / 2, 158, "INITIALISING", FONT_SMALL, cDim, blink ? 255 : 120, CENTER);
    return;
  }

  // ---- Static background (palette expand) ----------------------------
  const uint8_t* src = bgIdx_ + y0 * SCREEN_W;
  for (int i = 0; i < SCREEN_W * h; i++) dst[i] = pal_[src[i]];

  // ---- Scan wave -----------------------------------------------------
  if (st.waveR >= 0 && st.radarOk) {
    const int rw = st.waveR;
    const int rOut = rw + 1, rIn = rw - WAVE_TAIL;
    for (int y = y0; y < y0 + h; y++) {
      int dy = APEX_Y - y;
      if (dy <= 0) continue;
      int32_t outer2 = (int32_t)rOut * rOut - (int32_t)dy * dy;
      if (outer2 < 0) continue;
      int xmax = (int)isqrt32((uint32_t)outer2);
      int32_t inner2 = rIn > 0 ? (int32_t)rIn * rIn - (int32_t)dy * dy : -1;
      int xmin = inner2 > 0 ? (int)isqrt32((uint32_t)inner2) : 0;
      for (int side = -1; side <= 1; side += 2) {
        for (int ox = xmin; ox <= xmax; ox++) {
          if (side < 0 && ox == 0) continue;  // centre column drawn once
          int x = APEX_X + side * ox;
          if (x < 0 || x >= SCREEN_W) continue;
          uint8_t r = radius_[y * SCREEN_W + x];
          if (r == 255) continue;
          int u = rw - r;
          uint32_t a;
          if (u < 0) a = (u >= -1) ? 110 : 0;
          else if (u < WAVE_TAIL) a = tail_[u];
          else continue;
          put(s.at(x, y), cWave, a);
        }
      }
    }
  }

  // ---- Contacts (blips) ----------------------------------------------
  const int G = 17, G2 = G * G;
  for (int b = 0; b < st.blipCount; b++) {
    const Blip& bl = st.blips[b];
    if (!bl.a) continue;
    if (bl.y + G < y0 || bl.y - G >= y0 + h) continue;
    for (int y = bl.y - G; y <= bl.y + G; y++) {
      if (!s.rowIn(y)) continue;
      int dy = y - bl.y;
      for (int x = bl.x - G; x <= bl.x + G; x++) {
        if (x < 0 || x >= SCREEN_W) continue;
        int dx = x - bl.x, d2 = dx * dx + dy * dy;
        if (d2 > G2) continue;
        uint16_t* p = s.at(x, y);
        if (d2 <= 13) put(p, cCore, bl.a);
        else if (d2 <= 25) put(p, cCore, (bl.a * 170u) >> 8);
        else {
          uint32_t t = 256 - (uint32_t)(d2 * 256 / G2);
          uint32_t ga = (((t * t) >> 8) * bl.a) >> 8;
          put(p, cGlow, (ga * 150u) >> 8);
        }
      }
    }
  }

  // ---- Range labels along the centre line ----------------------------
  char buf[24];
  const uint16_t rangeMm = RANGE_MM[st.rangeIdx < 3 ? st.rangeIdx : 0];
  for (int k = 1; k <= 4; k++) {
    rangeLabel(buf, rangeMm, k, k == 4);
    int ry = APEX_Y - FAN_R * k / 4;
    text(s, APEX_X + 5, ry + 2, buf, FONT_SMALL, cDim, 230);
  }

  // ---- Status bar ----------------------------------------------------
  if (y0 < STATUS_H + 1) {
    text(s, 10, 3, "RANGE", FONT_SMALL, cDim);
    rangeLabel(buf, rangeMm, 4, true);
    for (char* p = buf; *p; p++) if (*p == 'm') *p = 'M';
    text(s, 10, 17, buf, FONT_LARGE, cText);

    text(s, SCREEN_W / 2, 3, "CONTACTS", FONT_SMALL, cDim, 255, CENTER);
    if (st.contacts < 0 || !st.radarOk) snprintf(buf, sizeof buf, "--");
    else snprintf(buf, sizeof buf, "%02d", st.contacts);
    text(s, SCREEN_W / 2, 17, buf, FONT_LARGE, (st.contacts > 0 && st.radarOk) ? cCore : cText, 255, CENTER);

    text(s, SCREEN_W - 10, 3, "SOUND", FONT_SMALL, cDim, 255, RIGHT);
    static const char* const VOL[3] = {"OFF", "LOW", "HIGH"};
    text(s, SCREEN_W - 10, 17, VOL[st.volume < 3 ? st.volume : 1], FONT_LARGE, st.volume ? cText : cDim, 255, RIGHT);
  }

  // ---- No radar warning ----------------------------------------------
  if (!st.radarOk) {
    const int bw = 176, bh = 50, bx = (SCREEN_W - bw) / 2, by = 112;
    fillRect(s, bx, by, bw, bh, cBox, 220);
    rectOutline(s, bx, by, bw, bh, cWarn, blink ? 255 : 110);
    text(s, SCREEN_W / 2, by + 5, "NO RADAR", FONT_LARGE, cWarn, blink ? 255 : 140, CENTER);
    text(s, SCREEN_W / 2, by + 31, "CHECK RADAR WIRING", FONT_SMALL, cDim, 255, CENTER);
  }

  // ---- Toast ---------------------------------------------------------
  if (st.toast && st.toastA) {
    int tw = textWidth(st.toast, FONT_SMALL) + 16;
    int tx = (SCREEN_W - tw) / 2, ty = 192;
    fillRect(s, tx, ty, tw, 20, cBox, (st.toastA * 230u) >> 8);
    rectOutline(s, tx, ty, tw, 20, cDim, st.toastA);
    text(s, SCREEN_W / 2, ty + 3, st.toast, FONT_SMALL, cText, st.toastA, CENTER);
  }
}
