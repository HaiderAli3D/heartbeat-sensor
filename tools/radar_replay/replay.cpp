// Replays a raw radar log through the real Scene filters and reports when a contact is drawn.
// 1. Build the firmware with  -DRADAR_LOG_RAW=1  and save the serial output to a file.
// 2. From the project folder:
//      g++ -O1 -std=c++17 -Isrc -Iinclude tools/radar_replay/replay.cpp src/scene.cpp -o replay.exe
//      replay.exe log.txt
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include "scene.h"
int main(int argc, char** argv) {
  FILE* f = fopen(argv[1], "r");
  char line[512];
  Scene sc; bool started = false;
  int frames = 0, shown = 0, hist[4] = {0, 0, 0, 0}; uint32_t t0 = 0;
  int lastState = -1;
  while (fgets(line, sizeof line, f)) {
    if (strncmp(line, "RAW ", 4)) continue;
    RadarTarget tg[3] = {};
    char* p = line + 4;
    uint32_t t = strtoul(p, &p, 10);
    if (!started) { sc.begin(t); started = true; t0 = t; }
    for (int i = 0; i < 3; i++) {
      p = strstr(p, "| "); if (!p) break; p += 2;
      if (*p == '-' && (p[1] < '0' || p[1] > '9')) continue;
      tg[i].x = (int16_t)strtol(p, &p, 10); p++;
      tg[i].y = (int16_t)strtol(p, &p, 10); p++;
      tg[i].speed = (int16_t)strtol(p, &p, 10); p++;
      tg[i].res = (uint16_t)strtoul(p, &p, 10);
      tg[i].valid = tg[i].y > 0;
    }
    sc.onRadarFrame(tg, t);
    sc.update(t);
    UiState ui; sc.fillUi(ui, t);
    frames++;
    int s = ui.contacts > 0;
    shown += s;
    if (ui.contacts >= 0 && ui.contacts <= 3) hist[ui.contacts]++;
    if (s != lastState) { printf("  t+%5.1fs  %s\n", (t - t0) / 1000.0, s ? "CONTACT SHOWN" : "hidden"); lastState = s; }
  }
  printf("frames %d, contact shown in %d (%.0f%%)\n", frames, shown, 100.0 * shown / frames);
  printf("frames showing 0/1/2/3 dots: %d / %d / %d / %d\n", hist[0], hist[1], hist[2], hist[3]);
}
