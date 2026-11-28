#pragma once
// Kart oyunları için ortak parçalar: 52'lik deste, karıştırma, kart çizimi (açık, kapalı, boş yuva),
// renk ve sembolleri ilkel şekillerle çizen işlevler, kalıcı istatistikler. Kullananlar: 21
// (blackjack.h), Pişti (pisti.h), Klondike (klondike.h). Kart: renk * 13 + değer (0 = As … 12 = Papaz);
// renk 0 maça, 1 kupa, 2 karo, 3 sinek.
#include "../../os/shell.h"

enum { KG_SPADE, KG_HEART, KG_DIAMOND, KG_CLUB };
static const uint8_t KG_NONE = 0xFF;
static const uint16_t KG_FACE = rgbn(232, 230, 224), KG_RED = rgbn(190, 48, 42), KG_BLACK = rgbn(26, 26, 30);
static const uint16_t KG_WIN = rgbn(110, 176, 110), KG_LOSE = rgbn(214, 92, 80);
static const char* const KG_RANK[13] = {"A", "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K"};

static inline int kgRank(uint8_t c) { return c % 13; }
static inline int kgSuit(uint8_t c) { return c / 13; }
static inline bool kgRed(uint8_t c) { return kgSuit(c) == KG_HEART || kgSuit(c) == KG_DIAMOND; }

static void kgDeck(uint8_t* d) {
  for (int i = 0; i < 52; i++) d[i] = i;
}
static void kgShuffle(uint8_t* d, int n) {
  for (int i = n - 1; i > 0; i--) std::swap(d[i], d[rnd(i + 1)]);
}

// Renk sembolü: (cx, cy) ortası, r yarı boy
static void kgSuitDraw(int s, int cx, int cy, int r, uint16_t col) {
  int h = std::max(1, r / 2);
  switch (s) {
    case KG_HEART:
      tft.fillCircle(cx - h, cy - r / 4, h, col);
      tft.fillCircle(cx + h, cy - r / 4, h, col);
      tft.fillTriangle(cx - r, cy - r / 8, cx + r, cy - r / 8, cx, cy + r, col);
      break;
    case KG_DIAMOND: {
      int w = r * 3 / 4;
      tft.fillTriangle(cx, cy - r, cx - w, cy, cx + w, cy, col);
      tft.fillTriangle(cx, cy + r, cx - w, cy, cx + w, cy, col);
      break;
    }
    case KG_SPADE:
      tft.fillCircle(cx - h, cy + r / 4, h, col);
      tft.fillCircle(cx + h, cy + r / 4, h, col);
      tft.fillTriangle(cx - r, cy + r / 8, cx + r, cy + r / 8, cx, cy - r, col);
      tft.fillTriangle(cx, cy + r / 4, cx - r / 2, cy + r, cx + r / 2, cy + r, col);
      break;
    default: {  // sinek
      int q = std::max(1, r * 9 / 20);
      tft.fillCircle(cx, cy - r / 2, q, col);
      tft.fillCircle(cx - r / 2, cy + r / 6, q, col);
      tft.fillCircle(cx + r / 2, cy + r / 6, q, col);
      tft.fillTriangle(cx, cy, cx - r / 2, cy + r, cx + r / 2, cy + r, col);
      break;
    }
  }
}

// Açık kart. Dar kartta (üst üste dizilenler) yalnızca sol üst köşe okunur: değer ve küçük sembol.
static void kgCard(int x, int y, int w, int h, uint8_t c, bool sel = false) {
  uint16_t col = kgRed(c) ? KG_RED : KG_BLACK;
  tft.fillRoundRect(x, y, w, h, 3, KG_FACE);
  tft.drawRoundRect(x, y, w, h, 3, sel ? C_ACC : C_LINE);
  if (sel) tft.drawRoundRect(x + 1, y + 1, w - 2, h - 2, 2, C_ACC);
  Font f = w >= 40 ? F_MD : F_SM;
  const char* rk = KG_RANK[kgRank(c)];
  text(rk, x + 3, y + 2, f, col, KG_FACE);
  int rw = textW(rk, f);
  kgSuitDraw(kgSuit(c), x + rw + 9, y + (w >= 40 ? 10 : 9), w >= 40 ? 5 : 4, col);
  if (h >= 44) kgSuitDraw(kgSuit(c), x + w / 2, y + h * 3 / 5, std::min(w, h) / 4, col);
}
// Kapalı kart
static void kgBack(int x, int y, int w, int h) {
  tft.fillRoundRect(x, y, w, h, 3, C_SURF2);
  tft.drawRoundRect(x, y, w, h, 3, C_LINE);
  tft.drawRect(x + 3, y + 3, w - 6, h - 6, C_ACC);
  const int iw = w - 9, ih = h - 9;  // çerçevenin içi
  for (int k = 6; k < iw + ih; k += 7) {  // ince çapraz desen
    int x0 = x + 4 + std::max(0, k - ih), y0 = y + 4 + std::min(k, ih);
    int x1 = x + 4 + std::min(k, iw), y1 = y + 4 + std::max(0, k - iw);
    tft.drawLine(x0, y0, x1, y1, C_ACCBG);
  }
}
// Boş yuva (isteğe bağlı ortada yazı)
static void kgSlot(int x, int y, int w, int h, const char* label = "", uint16_t bg = C_BG) {
  tft.fillRoundRect(x, y, w, h, 3, bg);
  tft.drawRoundRect(x, y, w, h, 3, C_LINE);
  if (label[0]) text(label, x + w / 2, y + h / 2 + 1, F_XS, C_TEXT3, bg, MC_DATUM);
}

// Kalıcı istatistikler (ad alanı "kartlar")
static uint32_t kgGet(const char* key, uint32_t def = 0) {
  Lock l;
  prefs.begin("kartlar", true);
  uint32_t v = prefs.getUInt(key, def);
  prefs.end();
  return v;
}
static void kgPut(const char* key, uint32_t v) {
  Lock l;
  prefs.begin("kartlar", false);
  prefs.putUInt(key, v);
  prefs.end();
}
static void kgAdd(const char* key, uint32_t d = 1) { kgPut(key, kgGet(key) + d); }
