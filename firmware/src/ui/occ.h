#pragma once
// Doluluk haritası: ekranda yazı, kutu ve simge olan yerler (2×2 piksellik kareler, 160×120 bit = 2,4 KB).
// Ana ekranda, başlatıcıda ve oyunlarda gezen kahraman (os/hero/) dolu yerlere hiçbir şey yazmaz, içinden
// geçmez; kutuların üstünde yürür. Haritayı çizim işlevlerinin kendisi doldurur: yazı (ui/font.h), simge
// (ui/icons.h), panel ve fillBg (ui/theme.h). occOn kapalıyken (öteki uygulamalar) hiçbir maliyeti yoktur.
#ifdef DX_DAXEN  // Araçlar: kahraman yok, harita da yok
static void occMark(int, int, int, int) {}
static void occClear(int, int, int, int) {}
static void occHLine(int, int, int, unsigned) {}
#else
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static const int OCC_W = 160, OCC_H = 120, OCC_STRIDE = OCC_W / 8;
static uint8_t* occBits = nullptr;  // yoksa kahraman yalnızca kendi şeridinde gezer
static bool occOn = false;
static uint16_t occGen = 0;  // her değişimde artar

// Zemindeki ince ayırıcı çizgiler: engel değildir, kahramanın arkasında yeniden çizilir
struct OccLine {
  int16_t x, y, w;
  uint16_t c;
};
static const int OCC_LINES = 4;
static OccLine occLine[OCC_LINES];
static uint8_t occLineN = 0;

static void occInit() {
  if (!occBits) occBits = (uint8_t*)calloc(1, OCC_STRIDE * OCC_H);
}

// [cx0,cx1) × [cy0,cy1) kareleri
static void occCells(int cx0, int cy0, int cx1, int cy1, bool v) {
  cx0 = cx0 < 0 ? 0 : cx0, cy0 = cy0 < 0 ? 0 : cy0;
  cx1 = cx1 > OCC_W ? OCC_W : cx1, cy1 = cy1 > OCC_H ? OCC_H : cy1;
  if (cx1 <= cx0 || cy1 <= cy0) return;
  int b0 = cx0 >> 3, b1 = (cx1 - 1) >> 3;
  uint8_t m0 = 0xFF >> (cx0 & 7), m1 = 0xFF << (7 - ((cx1 - 1) & 7));
  if (b0 == b1) m0 &= m1;
  for (int y = cy0; y < cy1; y++) {
    uint8_t* r = occBits + y * OCC_STRIDE;
    if (v) r[b0] |= m0;
    else r[b0] &= ~m0;
    if (b1 > b0) {
      for (int b = b0 + 1; b < b1; b++) r[b] = v ? 0xFF : 0;
      if (v) r[b1] |= m1;
      else r[b1] &= ~m1;
    }
  }
  occGen++;
}
// Dolu: kısmen kaplanan kareler de dolu sayılır
static void occMark(int x, int y, int w, int h) {
  if (!occOn || !occBits || w <= 0 || h <= 0 || x + w <= 0 || y + h <= 0) return;
  occCells(x < 0 ? 0 : x >> 1, y < 0 ? 0 : y >> 1, (x + w + 1) >> 1, (y + h + 1) >> 1, true);
}
// Boş: yalnızca bütünü temizlenen kareler
static void occClear(int x, int y, int w, int h) {
  if (!occOn || !occBits || w <= 0 || h <= 0) return;
  occCells(x < 0 ? 0 : (x + 1) >> 1, y < 0 ? 0 : (y + 1) >> 1, (x + w) >> 1, (y + h) >> 1, false);
  for (int i = 0; i < occLineN;)
    if (occLine[i].y >= y && occLine[i].y < y + h) occLine[i] = occLine[--occLineN];
    else i++;
}
static void occHLine(int x, int y, int w, uint16_t c) {
  if (!occOn || !occBits) return;
  for (int i = 0; i < occLineN; i++)
    if (occLine[i].y == y && occLine[i].x == x) {
      occLine[i].w = w, occLine[i].c = c;
      return;
    }
  if (occLineN < OCC_LINES) {
    OccLine& l = occLine[occLineN++];
    l.x = x, l.y = y, l.w = w, l.c = c;
  } else occMark(x, y, w, 1);
}
static bool occAt(int x, int y) { return (occBits[(y >> 1) * OCC_STRIDE + (x >> 4)] >> (7 - ((x >> 1) & 7))) & 1; }
// Dikdörtgende dolu kare var mı (ekranın dışı da dolu sayılır)
static bool occHit(int x, int y, int w, int h) {
  if (x < 0 || y < 0 || x + w > OCC_W * 2 || y + h > OCC_H * 2) return true;
  int cx0 = x >> 1, cx1 = (x + w - 1) >> 1, cy0 = y >> 1, cy1 = (y + h - 1) >> 1;
  int b0 = cx0 >> 3, b1 = cx1 >> 3;
  uint8_t m0 = 0xFF >> (cx0 & 7), m1 = 0xFF << (7 - (cx1 & 7));
  if (b0 == b1) m0 &= m1;
  for (int cy = cy0; cy <= cy1; cy++) {
    const uint8_t* r = occBits + cy * OCC_STRIDE;
    if (r[b0] & m0) return true;
    if (b1 > b0) {
      for (int b = b0 + 1; b < b1; b++)
        if (r[b]) return true;
      if (r[b1] & m1) return true;
    }
  }
  return false;
}
#endif
