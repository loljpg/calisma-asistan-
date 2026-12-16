// Futbol: maçtan kareler (PPM → PNG). g++ -O2 -std=gnu++17 -I../../src/apps/games/futbol render.cpp
#include <cstdio>
#include <cstdlib>
#include "fb_draw.h"

static uint16_t fb[FB_SW * FB_SH];
static void save(const char* name) {
  for (int y = FB_TOP; y < FB_SH; y += 8) fbRenderBand(y, std::min(8, FB_SH - y), fb + y * FB_SW);
  for (int y = 0; y < FB_TOP; y++)
    for (int x = 0; x < FB_SW; x++) fb[y * FB_SW + x] = fbRgb(16, 18, 24);
  FILE* f = fopen(name, "wb");
  fprintf(f, "P6 %d %d 255\n", FB_SW, FB_SH);
  for (int i = 0; i < FB_SW * FB_SH; i++) {
    uint16_t c = fb[i];
    uint8_t rgb[3] = {(uint8_t)((c >> 11) << 3), (uint8_t)(((c >> 5) & 63) << 2), (uint8_t)((c & 31) << 3)};
    fwrite(rgb, 1, 3, f);
  }
  fclose(f);
}

int main(int argc, char** argv) {
  const char* out = argc > 1 ? argv[1] : ".";
  static FbMatch m;
  fbMatchInit(m, 0, 1, 5, 7);
  fbCamInit();
  fbPalInit();
  if (argc > 2) m.in[0].team = 0;  // bir insan (boşta): işaret görünsün
  char name[256];
  int shots[] = {30, 200, 420, 700, 1100, 1600, 2300, 3000};
  int k = 0;
  for (int t = 0; t <= 3000; t++) {
    fbStep();
    fbCamUpdate(FB_DT);
    for (int i = 0; i < m.evN; i++)
      if (m.ev[i].kind == FBE_GOAL) printf("gol t=%d\n", t);
    m.evN = 0;
    if (k < 8 && t == shots[k]) {
      fbFramePrep();
      snprintf(name, sizeof name, "%s/futbol_%d.ppm", out, k);
      save(name);
      k++;
    }
  }
  // kale önü: kamerayı kaleye götür
  fbCam.x = 12;
  m.b.x = 4, m.b.y = 31, m.b.z = 1.2f;
  fbFramePrep();
  snprintf(name, sizeof name, "%s/futbol_kale.ppm", out);
  save(name);
  return 0;
}
