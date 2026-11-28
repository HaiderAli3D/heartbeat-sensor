// PC preview: runs the real renderer + scene logic with simulated radar data
// and writes frames as PPM images. Build:
//   g++ -O2 -std=c++17 -Iinclude -Isrc tools/host_preview/preview.cpp src/renderer.cpp src/scene.cpp -o preview
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "renderer.h"
#include "scene.h"

static void writePPM(const std::string& path, const std::vector<uint16_t>& fb) {
  FILE* f = fopen(path.c_str(), "wb");
  fprintf(f, "P6\n%d %d\n255\n", SCREEN_W, SCREEN_H);
  for (uint16_t px : fb) {
    uint16_t c = (uint16_t)((px >> 8) | (px << 8));  // undo byte swap
    uint8_t r = ((c >> 11) & 31) * 255 / 31, g = ((c >> 5) & 63) * 255 / 63, b = (c & 31) * 255 / 31;
    fputc(r, f); fputc(g, f); fputc(b, f);
  }
  fclose(f);
}

static void renderFrame(const Renderer& r, const UiState& s, std::vector<uint16_t>& fb) {
  const int STRIP = 16;
  for (int y = 0; y < SCREEN_H; y += STRIP) r.renderStrip(fb.data() + y * SCREEN_W, y, STRIP, s);
}

int main(int argc, char** argv) {
  const char* outDir = argc > 1 ? argv[1] : ".";
  Renderer r;
  if (!r.begin()) { fprintf(stderr, "alloc failed\n"); return 1; }
  std::vector<uint16_t> fb(SCREEN_W * SCREEN_H);
  char path[512];

  // Splash still
  UiState sp; sp.mode = UI_SPLASH; sp.splashProgress = 65; sp.now = 0;
  renderFrame(r, sp, fb); snprintf(path, sizeof path, "%s/still_splash.ppm", outDir); writePPM(path, fb);

  // No-radar still
  Scene nr; nr.begin(0); nr.update(100);
  UiState ns; nr.fillUi(ns, 100); ns.now = 0;
  renderFrame(r, ns, fb); snprintf(path, sizeof path, "%s/still_noradar.ppm", outDir); writePPM(path, fb);

  // Animated run: two people moving, 6 s at 25 fps
  Scene sc; sc.begin(0); sc.volume = 1;
  int frame = 0;
  for (uint32_t t = 0; t <= 6000; t += 10) {
    if (t % 100 == 0) {  // radar frames at 10 Hz
      float ts = t / 1000.0f;
      RadarTarget tg[3] = {};
      tg[0] = {(int16_t)(-1800 + 600 * ts), (int16_t)(3400 + 150 * sinf(ts)), 0, true};
      tg[1] = {(int16_t)(900 - 60 * ts), (int16_t)(5200 - 450 * ts), 0, true};
      tg[2] = {0, 0, 0, t > 3000};
      if (tg[2].valid) { tg[2].x = 1500; tg[2].y = 1600; }
      sc.onRadarFrame(tg, t);
    }
    uint8_t ev = sc.update(t);
    if (t == 2000) sc.toast("SENSITIVITY: MED", t);
    if (ev) fprintf(stderr, "t=%u ev=%u dist=%u\n", t, ev, sc.contactDistMm());
    if (t % 40 == 0) {
      UiState s; sc.fillUi(s, t);
      renderFrame(r, s, fb);
      snprintf(path, sizeof path, "%s/f_%04d.ppm", outDir, frame++);
      writePPM(path, fb);
    }
  }
  fprintf(stderr, "frames=%d\n", frame);
  return 0;
}
