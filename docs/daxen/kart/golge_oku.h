#pragma once
// golge.bin okuyucusu (biçim: BICIM.md). Başvuru kodu: bilgisayarda sınandı (sina.cpp), kartta denenmedi.
// Tek ihtiyacı, dosyanın bir yerinden bayt okuyan bir işlev: kartta packRead(taban + off, buf, n) (ui/font.h).
// Bir seferde bir satır kurar: 160 bayt satır + 160 bayt okuma. 320 piksel, piksel başına 1 bayt (palet sırası).
#include <stdint.h>
#include <string.h>

typedef bool (*GolgeOku)(uint32_t off, void* buf, uint32_t n);

struct GolgeKare { uint8_t w, h; int8_t ox; uint8_t oy; uint32_t off; };           // 8 bayt, dosyadaki gibi
struct GolgeYama { char ad[8]; uint16_t x, y, w; uint8_t h, parca; uint32_t off; };  // 20 bayt, dosyadaki gibi
static_assert(sizeof(GolgeKare) == 8 && sizeof(GolgeYama) == 20, "golge.bin yerlesimi");

// Palet tabloları: ek kare harcamadan ışık nabzı, sönük zırh, gece ve şarj
enum GolgeTon : uint8_t { GT_NORMAL, GT_N1, GT_N2, GT_SONUK, GT_GECE, GT_SARJ };
static const uint8_t GOLGE_TON[6][16] = {
    {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15}, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 13, 14},
    {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 12, 12, 13}, {0, 1, 1, 2, 3, 4, 5, 6, 7, 8, 9, 2, 3, 4, 5, 5},
    {0, 1, 1, 1, 1, 2, 3, 4, 5, 5, 6, 1, 2, 2, 3, 3},      {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 13, 14, 15, 15}};

struct Golge {
  GolgeOku oku = nullptr;
  uint8_t nHar = 0, nKare = 0, nYama = 0;
  uint16_t palet[16];  // RGB565, olduğu gibi spr.setPaletteColor'a

  bool ac(GolgeOku f) {
    uint8_t b[8];
    oku = f;
    if (!oku(0, b, 8) || memcmp(b, "DXG1", 4) || b[4] != 1) return false;
    nHar = b[5], nKare = b[6], nYama = b[7];
    return oku(8, palet, 32);
  }
  // Hareketin ilk karesi ve kare sayısı
  bool hareket(const char* ad, uint16_t& ilk, uint16_t& kac) const {
    for (int i = 0; i < nHar; i++) {
      uint8_t e[12];
      if (!oku(40 + i * 12, e, 12)) return false;
      if (!strncmp((const char*)e, ad, 8)) return memcpy(&ilk, e + 8, 2), memcpy(&kac, e + 10, 2), true;
    }
    return false;
  }
  bool kare(uint16_t i, GolgeKare& k) const { return i < nKare && oku(40 + nHar * 12 + i * 8, &k, 8); }
  bool yama(const char* ad, GolgeYama& y) const {
    for (int i = 0; i < nYama; i++)
      if (oku(40 + nHar * 12 + nKare * 8 + i * 20, &y, 20) && !strncmp(y.ad, ad, 8)) return true;
    return false;
  }
  // Şeridin y satırına (0-91) yamanın bölümünü bindirir. satir: 320 bayt
  bool yamaSatir(const GolgeYama& p, int bolum, int y, uint8_t* satir) const {
    if (y < p.y || y >= p.y + p.h) return true;
    uint8_t b[160];
    int s = (p.w + 1) / 2;
    if (!oku(p.off + (uint32_t)(bolum * p.h + y - p.y) * s, b, s)) return false;
    for (int i = 0; i < p.w; i++) satir[p.x + i] = i & 1 ? b[i / 2] & 15 : b[i / 2] >> 4;
    return true;
  }
  // Karakterin karesini bindirir. x: ayak ortası; ters: sağa bakış (aynalı); 0 numara saydamdır
  bool kareSatir(const GolgeKare& k, int x, bool ters, GolgeTon ton, int y, uint8_t* satir) const {
    if (y < k.oy || y >= k.oy + k.h) return true;
    uint8_t b[64];
    int s = (k.w + 1) / 2;
    if (!oku(k.off + (uint32_t)(y - k.oy) * s, b, s)) return false;
    for (int i = 0; i < k.w; i++) {
      uint8_t c = i & 1 ? b[i / 2] & 15 : b[i / 2] >> 4;
      int px = ters ? x - k.ox - 1 - i : x + k.ox + i;
      if (c && px >= 0 && px < 320) satir[px] = GOLGE_TON[ton][c];
    }
    return true;
  }
};
