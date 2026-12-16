#pragma once
// Futbol · ekran öğeleri: dikdörtgen, çerçeveli kutu, yazı. Tam ekran ara bellek yok: öğeler bir listeye
// yazılır, her bant çizilirken (fb_draw.h sahasının üstüne) o banda düşen parçaları boyanır.
// Yazı tipi fb_font.h (Türkçe harfli, 2 bit kenar yumuşatmalı). Renkler fbRgb ile (FB_SWAP'a uyar).
#include <string.h>
#include "fb_font.h"

enum : uint8_t { FUI_RECT, FUI_PANEL, FUI_TEXT, FUI_DIM };
enum : uint8_t { FA_L, FA_C, FA_R };
struct FbItem {
  uint8_t kind, align;
  int16_t x, y, w, h;
  uint16_t c, c2;
  const FbFont* f;
  char s[44];
};
static const int FB_UI_MAX = 160;
static FbItem fbUi[FB_UI_MAX];
static int fbUiN = 0;

static void fbUiClear() { fbUiN = 0; }
static FbItem* fbUiAdd(uint8_t kind, int x, int y, int w, int h, uint16_t c, uint16_t c2 = 0) {
  if (fbUiN >= FB_UI_MAX) return nullptr;
  FbItem& it = fbUi[fbUiN++];
  it.kind = kind, it.align = FA_L, it.x = x, it.y = y, it.w = w, it.h = h, it.c = c, it.c2 = c2, it.f = nullptr, it.s[0] = 0;
  return &it;
}
static void fbUiRect(int x, int y, int w, int h, uint16_t c) { fbUiAdd(FUI_RECT, x, y, w, h, c); }
static void fbUiPanel(int x, int y, int w, int h, uint16_t fill, uint16_t border) { fbUiAdd(FUI_PANEL, x, y, w, h, fill, border); }
static void fbUiDim(int x, int y, int w, int h) { fbUiAdd(FUI_DIM, x, y, w, h, 0); }  // altını karart

// UTF-8 → kod noktası (ilerletir)
static uint16_t fbUtf8(const char*& p) {
  uint8_t c = (uint8_t)*p++;
  if (c < 0x80) return c;
  if ((c & 0xE0) == 0xC0 && *p) return (uint16_t)((c & 0x1F) << 6 | ((uint8_t)*p++ & 0x3F));
  if ((c & 0xF0) == 0xE0 && p[0] && p[1]) {
    uint16_t v = (uint16_t)((c & 0x0F) << 12 | ((uint8_t)p[0] & 0x3F) << 6 | ((uint8_t)p[1] & 0x3F));
    p += 2;
    return v;
  }
  return '?';
}
static const FbGlyph* fbGlyph(const FbFont& f, uint16_t cp) {
  int lo = 0, hi = f.n - 1;
  while (lo <= hi) {
    int mid = (lo + hi) / 2;
    if (f.g[mid].cp == cp) return &f.g[mid];
    if (f.g[mid].cp < cp) lo = mid + 1;
    else hi = mid - 1;
  }
  return cp != '?' ? fbGlyph(f, '?') : nullptr;
}
static int fbTextW(const char* s, const FbFont& f) {
  int w = 0;
  while (*s) {
    const FbGlyph* g = fbGlyph(f, fbUtf8(s));
    if (g) w += g->adv;
  }
  return w;
}
static void fbUiText(int x, int y, const char* s, uint16_t c, const FbFont& f, uint8_t align = FA_L) {
  FbItem* it = fbUiAdd(FUI_TEXT, x, y, 0, f.h, c);
  if (!it) return;
  it->f = &f, it->align = align;
  strncpy(it->s, s, sizeof it->s - 1);
  it->s[sizeof it->s - 1] = 0;
  it->w = (int16_t)fbTextW(it->s, f);
  if (align == FA_C) it->x = (int16_t)(x - it->w / 2);
  else if (align == FA_R) it->x = (int16_t)(x - it->w);
}
// Sığmazsa sonu "…" yerine "." ile kısaltılır
static void fbFit(char* s, const FbFont& f, int maxW) {
  if (fbTextW(s, f) <= maxW) return;
  int n = strlen(s);
  while (n > 1) {
    do n--;
    while (n > 0 && ((uint8_t)s[n] & 0xC0) == 0x80);  // UTF-8 ortasında kesme
    s[n] = '.', s[n + 1] = 0;
    if (fbTextW(s, f) <= maxW) return;
  }
}

static inline uint16_t fbBlend4(uint16_t bg, uint16_t fg, int a) {  // a: 0..3
  return a >= 3 ? fg : fbMix(bg, fg, a == 2 ? 11 : 5);
}

static void fbUiRow(int r, uint16_t* row) {
  for (int i = 0; i < fbUiN; i++) {
    const FbItem& it = fbUi[i];
    if (r < it.y || r >= it.y + it.h) continue;
    int x0 = it.x < 0 ? 0 : it.x, x1 = it.x + it.w > FB_SW ? FB_SW : it.x + it.w;
    switch (it.kind) {
      case FUI_RECT:
        for (int x = x0; x < x1; x++) row[x] = it.c;
        break;
      case FUI_DIM:
        for (int x = x0; x < x1; x++) row[x] = fbDarken(row[x], 6);
        break;
      case FUI_PANEL: {
        bool edgeRow = r == it.y || r == it.y + it.h - 1;
        for (int x = x0; x < x1; x++) row[x] = (edgeRow || x == it.x || x == it.x + it.w - 1) ? it.c2 : it.c;
        // köşeler yuvarlak (1 piksel)
        if (edgeRow) {
          if (it.x >= 0) row[it.x] = it.c2 == it.c ? row[it.x] : fbMix(it.c2, it.c, 8);
          if (it.x + it.w - 1 < FB_SW) row[it.x + it.w - 1] = fbMix(it.c2, it.c, 8);
        }
        break;
      }
      case FUI_TEXT: {
        const FbFont& f = *it.f;
        int gy = r - it.y;
        int x = it.x;
        const char* p = it.s;
        while (*p && x < FB_SW) {
          const FbGlyph* g = fbGlyph(f, fbUtf8(p));
          if (!g) continue;
          int bit = (gy * g->w) * 2;
          const uint8_t* bits = f.bits + g->off;
          for (int u = 0; u < g->w; u++, bit += 2) {
            int a = bits[bit >> 3] >> (bit & 7) & 3;
            int px = x + u;
            if (a && px >= 0 && px < FB_SW) row[px] = fbBlend4(row[px], it.c, a);
          }
          x += g->adv;
        }
        break;
      }
    }
  }
}
