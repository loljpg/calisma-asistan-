// g++ -O2 -o sina sina.cpp && ./sina golge.bin cikti.bin : üç sahneyi satır satır kurar (320x92, piksel başına 1 bayt)
#include "golge_oku.h"
#include <stdio.h>
static FILE* f;
static bool rd(uint32_t o, void* b, uint32_t n) { return !fseek(f, o, SEEK_SET) && fread(b, 1, n, f) == n; }
int main(int c, char** a) {
  f = fopen(a[1], "rb"); FILE* o = fopen(a[2], "wb"); Golge g; if (!f || !g.ac(rd)) return puts("açılmadı"), 1;
  GolgeYama gun, gece, am, kay, pk, yu; uint16_t i, n; GolgeKare k1, k2, k3; bool ok = g.yama("gun", gun) && g.yama("gece", gece) && g.yama("amblem", am) && g.yama("kaynak", kay) && g.yama("parcak", pk) && g.yama("yuvag", yu);
  ok &= g.hareket("kaynak", i, n) && g.kare(i, k1); ok &= g.hareket("yuru", i, n) && n == 8 && g.kare(i + 3, k2); ok &= g.hareket("aski", i, n) && g.kare(i, k3);
  for (int s = 0; s < 3; s++) for (int y = 0; y < 92; y++) { uint8_t r[320]; memset(r, 1, 320);
    if (s == 0) ok &= g.yamaSatir(gun, 0, y, r) && g.yamaSatir(kay, 0, y, r) && g.yamaSatir(pk, 3, y, r) && g.yamaSatir(am, 2, y, r) && g.kareSatir(k1, 114, false, GT_NORMAL, y, r);
    if (s == 1) ok &= g.yamaSatir(gun, 0, y, r) && g.kareSatir(k2, 200, true, GT_NORMAL, y, r);
    if (s == 2) ok &= g.yamaSatir(gece, 0, y, r) && g.yamaSatir(yu, 0, y, r) && g.kareSatir(k3, 248, false, GT_GECE, y, r);
    fwrite(r, 1, 320, o); }
  fclose(o); printf("%s: %d hareket, %d kare, %d yama\n", ok ? "tamam" : "HATA", g.nHar, g.nKare, g.nYama); return !ok;
}
