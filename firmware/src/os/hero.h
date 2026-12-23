#pragma once
// DAXEN VANE'in kahramanı: ana ekranda yaşar, başlatıcıda gezer, oyunlarda destekler (docs/kahraman.md).
//   hero/art.h    çizim: gövde, pozlar, kıyafetler      hero/scene.h  eşyalar, kar, boyayıcı
//   hero/life.h   XP, seviye, ruh hali (NVS "kedi")     hero/move.h   fizik, esinti yolculuğu, top
//   hero/brain.h  davranışlar, dokunuşlar               hero/games.h  oyunlarda destek
//   hero/loop.h   döngü                                 hero/card.h   kimlik kartı
#include "../ui/widgets.h"

static void noticeOpen();     // os/notify.h

// ============================================================================
// Kahramanın tuvali: sahnesi burada kurulur (4 bit, 16 renk), sonra ekrana basılır.
// ============================================================================
#ifndef DX_MUSIC
// Araçlar: büyük rakamlarla ortak ara bellek (ui/theme.h)
static const int HC_W = SPR_W, HC_H = SPR_H;
static bool hcOk() { return sprOk; }
static void hcFill(int x, int y, int w, int h, uint8_t c) { spr.fillRect(x, y, w, h, c); }
#ifndef HOST
static const uint8_t* hcMem() { return (const uint8_t*)spr.getPointer(); }
static inline uint8_t hcPx(const uint8_t* m, int i, int j) {
  uint8_t b = m[j * (HC_W >> 1) + (i >> 1)];
  return i & 1 ? b & 15 : b >> 4;
}
#else
static const uint8_t* hcMem() { return nullptr; }
static inline uint8_t hcPx(const uint8_t*, int i, int j) { return spr.readPixelValue(i, j) & 15; }
#endif
#else
// Müzik oturumu: çalar ilk çalışta o ara belleği Bluetooth'a bırakır (music/player.h). Kahraman burada
// Sahne'nin zaten ayrılmış 5 KB'lık DMA ara belleğinde kurulur: ikisi aynı anda ekranda olmaz, çizim aynı
// görevdedir. Fazladan hiç bellek harcanmaz.
static const int HC_W = 256, HC_H = 40;
static_assert(HC_W / 2 * HC_H <= (int)sizeof svBuf, "kahramanın tuvali sahnenin ara belleğine sığmalı");
static bool hcOk() { return true; }
static const uint8_t* hcMem() { return (const uint8_t*)svBuf; }
static void hcFill(int x, int y, int w, int h, uint8_t c) {
  int x1 = std::min(HC_W, x + w), y1 = std::min(HC_H, y + h);
  x = std::max(0, x), y = std::max(0, y);
  if (x1 <= x) return;
  for (; y < y1; y++) {
    uint8_t* r = (uint8_t*)svBuf + y * (HC_W >> 1);
    int i = x;
    if (i & 1) r[i >> 1] = (uint8_t)((r[i >> 1] & 0xF0) | c), i++;
    int n = (x1 - i) >> 1;
    if (n > 0) memset(r + (i >> 1), c << 4 | c, n), i += n * 2;
    if (i < x1) r[i >> 1] = (uint8_t)((r[i >> 1] & 0x0F) | c << 4);
  }
}
static inline uint8_t hcPx(const uint8_t* m, int i, int j) {
  uint8_t b = m[j * (HC_W >> 1) + (i >> 1)];
  return i & 1 ? b & 15 : b >> 4;
}
#endif

// Çalan müziğin vuruşu: müzik oturumunda ana ekran doldurur (os/home.h, music/scope.h), Araçlar'da hep
// sessizdir (sabit olduğundan müzikli davranışların kodu orada yer tutmaz).
struct HeroMusic {
  bool on;            // şu an ses çıkıyor
  uint32_t beats;     // duyulan vuruş sayısı
  uint32_t beatAt;    // son vuruşun anı (ms)
  float bpm;          // 0: belirsiz
  const float* band;  // 24 bantlık tayf (0..1)
};
#ifdef DX_MUSIC
static HeroMusic hMus = {false, 0, 0, 0, nullptr};
#else
static const HeroMusic hMus = {false, 0, 0, 0, nullptr};
#endif
#include "hero/art.h"
#include "hero/scene.h"
#include "hero/life.h"
#include "hero/move.h"
#include "hero/brain.h"
#include "hero/games.h"
#include "hero/loop.h"
#include "hero/card.h"
