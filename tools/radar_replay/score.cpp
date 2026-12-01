// Scores a raw radar log: for each 1 s pulse where the radar reported a target beyond 0.9 m,
// was a blip beyond 0.9 m actually drawn? Also the average delay to the first blip.
//   g++ -O1 -std=c++17 -Isrc -Iinclude tools/radar_replay/score.cpp src/scene.cpp -o score.exe
//   score.exe tools/radar_replay/desk_24min_log.txt 1      (last arg: sensitivity 0..3)
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "config.h"
#include "scene.h"

int main(int argc, char** argv) {
  FILE* f = fopen(argv[1], "r");
  const int mode = atoi(argv[2]);
  char line[512];
  Scene sc;
  sc.sensIdx = mode;
  bool started = false, rawFar = false, epShown = false;
  uint32_t t0 = 0, simT = 0;
  long epStart = -1, lagSum = 0;
  int rawP = 0, both = 0, lagN = 0, eps = 0;
  auto checkpoint = [&](uint32_t t) {
    UiState ui;
    sc.fillUi(ui, t);
    bool far = false;
    for (int i = 0; i < ui.blipCount; i++) {
      const float dx = ui.blips[i].x - APEX_X, dy = ui.blips[i].y - APEX_Y;
      if (sqrtf(dx * dx + dy * dy) * 6000.0f / FAN_R > 900) far = true;
    }
    if (rawFar) {
      rawP++;
      both += far;
      if (epStart < 0) { epStart = t; epShown = false; eps++; }
      if (far && !epShown) { lagSum += (long)t - epStart; lagN++; epShown = true; }
    } else {
      epStart = -1;
    }
    rawFar = false;
  };
  while (fgets(line, sizeof line, f)) {
    if (strncmp(line, "RAW ", 4)) continue;
    RadarTarget tg[3] = {};
    char* p = line + 4;
    const uint32_t t = strtoul(p, &p, 10);
    if (!started) { sc.begin(t); started = true; t0 = simT = t; }
    for (int i = 0; i < 3; i++) {
      p = strstr(p, "| ");
      if (!p) break;
      p += 2;
      if (*p == '-' && (p[1] < '0' || p[1] > '9')) continue;
      tg[i].x = (int16_t)strtol(p, &p, 10); p++;
      tg[i].y = (int16_t)strtol(p, &p, 10); p++;
      tg[i].speed = (int16_t)strtol(p, &p, 10); p++;
      tg[i].res = (uint16_t)strtoul(p, &p, 10);
      tg[i].valid = tg[i].y > 0;
      if (tg[i].valid && sqrtf((float)tg[i].x * tg[i].x + (float)tg[i].y * tg[i].y) >= 900) rawFar = true;
    }
    for (; simT < t; simT += 10) {
      sc.update(simT);
      if ((simT - t0) % PULSE_PERIOD_MS == 900) checkpoint(simT);
    }
    sc.onRadarFrame(tg, t);
  }
  printf("radar far target in %4d pulses, shown in %4d (%3d%%); %d episodes, %d got a blip, avg delay %.1f s\n",
         rawP, both, rawP ? 100 * both / rawP : 0, eps, lagN, lagN ? lagSum / 1000.0 / lagN : 0.0);
}
