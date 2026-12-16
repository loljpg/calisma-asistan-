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
  char name[256];
  // her oyuncu sayısı ve kamera yakınlığı için maçtan iki kare: futbol_<n>_<z>_<k>.ppm
  for (int n : {11, 7, 5})
    for (int z = 0; z < 3; z++) {
      fbMatchInit(m, 0, 1, 5, 7 + z, n);
      fbCamSetup(z);
      fbPalInit();
      m.in[0].team = 0;  // bir insan (boşta): işaret görünsün
      int shots[] = {300, 1500};
      int k = 0;
      for (int t = 0; t <= 1500; t++) {
        fbStep();
        fbCamUpdate(FB_DT);
        if (m.phase == FBP_HALF) fbContinue();
        m.evN = 0;
        if (k < 2 && t == shots[k]) {
          fbFramePrep();
          snprintf(name, sizeof name, "%s/futbol_%d_%d_%d.ppm", out, n, z, k);
          save(name);
          k++;
        }
      }
    }
  // kale önü ve baraj: 11'e 11, yakın kamera, ceza alanı dışında serbest vuruş
  fbMatchInit(m, 2, 3, 5, 9, 11);
  fbCamSetup(0);
  fbPalInit();
  fbSetRestart(FBP_FREEKICK, 0, fbOppGoalX(0) - fbAtkDir(0) * 22, FB_W / 2 - 6);
  for (int t = 0; t < 80; t++) fbStep(), fbCamUpdate(FB_DT * 4);
  fbFramePrep();
  snprintf(name, sizeof name, "%s/futbol_baraj.ppm", out);
  save(name);
  printf("baraj: %d oyuncu\n", m.wallN);
  return 0;
}
