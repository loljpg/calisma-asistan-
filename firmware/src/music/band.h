#pragma once
// Müzik oturumu · titremeyen canlı ekranlar: ekran sekizer satırlık şeritlerle bellekte (sahnenin 5 KB'lık
// ara belleğinde) kurulur, tek seferde DMA ile gönderilir. Silip yeniden çizmek yok; parmakla kayan liste ve
// canlı ekolayzır böyle. Çizim işlevi her şerit için bir kez çağrılır, şeridin dışında kalanlar atlanır.
#include "stage.h"

static const int BD_H = 8;
struct BandG {  // çizim yüzeyi (yazılar için de: fontDraw<BandG, true>)
  uint16_t* b = svBuf[0];  // 320 × 8, art arda
  int y0 = 0, n = 0;       // şeridin ekrandaki yeri
  int cy0 = 0, cy1 = 240;  // kırpma
  uint16_t col = 0;
  void drawPixel(int x, int y, uint16_t a) {
    if (x < 0 || x >= SV_W || y < y0 || y >= y0 + n || y < cy0 || y >= cy1) return;
    uint16_t& d = b[(y - y0) * SV_W + x];
    d = a >= 15 ? col : svMix(d, col, a * 2 + (a > 7));
  }
  void drawRect(int, int, int, int, uint16_t) {}
  void setTextFont(int) {}
  void setTextSize(int) {}
  void setTextColor(uint16_t, uint16_t) {}
  void setTextDatum(uint8_t) {}
  void drawString(const String&, int, int) {}
};
static BandG bd;
static inline void fontPut(BandG& g, int x, int y, uint16_t* px, int n) {
  if (y < g.y0 || y >= g.y0 + g.n || y < g.cy0 || y >= g.cy1) return;
  for (int i = 0; i < n; i++) g.drawPixel(x + i, y, px[i]);
}
static inline bool bdSees(int y, int h) { return y < bd.y0 + bd.n && y + h > bd.y0 && y < bd.cy1 && y + h > bd.cy0; }
static void bdClip(int a = 0, int b = 240) { bd.cy0 = a, bd.cy1 = b; }
static uint16_t* bdRow(int y) { return bd.b + (y - bd.y0) * SV_W; }

static void bdRect(int x, int y, int w, int h, uint16_t c, int k = 32) {  // k/32 saydamlık
  if (!bdSees(y, h)) return;
  int a = std::max(0, x), e = std::min(SV_W, x + w);
  for (int r = std::max(std::max(y, bd.y0), bd.cy0); r < std::min(std::min(y + h, bd.y0 + bd.n), bd.cy1); r++) {
    uint16_t* d = bdRow(r);
    if (k >= 32)
      for (int i = a; i < e; i++) d[i] = c;
    else
      for (int i = a; i < e; i++) d[i] = svMix(d[i], c, k);
  }
}
static void bdDisc(float cx, float cy, float r, uint16_t c, int k = 32) {  // dolu daire, kenarı yumuşak
  int ya = (int)(cy - r - 1), yb = (int)(cy + r + 2);
  if (!bdSees(ya, yb - ya)) return;
  for (int y = std::max(std::max(ya, bd.y0), bd.cy0); y < std::min(std::min(yb, bd.y0 + bd.n), bd.cy1); y++) {
    uint16_t* d = bdRow(y);
    float dy = y - cy;
    for (int x = std::max(0, (int)(cx - r - 1)); x < std::min(SV_W, (int)(cx + r + 2)); x++) {
      float dx = x - cx, q = r + 0.5f - sqrtf(dx * dx + dy * dy);
      if (q > 0) d[x] = svMix(d[x], c, q >= 1 ? k : (int)(q * k));
    }
  }
}
static void bdRound(int x, int y, int w, int h, int r, uint16_t c, int k = 32) {
  if (!bdSees(y, h)) return;
  bdRect(x, y + r, w, h - 2 * r, c, k);
  for (int i = 0; i < r; i++) {
    int in = (int)(r - sqrtf((float)(r * r - (r - i) * (r - i))) + 0.5f);
    bdRect(x + in, y + i, w - 2 * in, 1, c, k);
    bdRect(x + in, y + h - 1 - i, w - 2 * in, 1, c, k);
  }
}
static void bdSeg(float x0, float y0, float x1, float y1, float hw, uint16_t c) {
  for (int y = std::max(bd.y0, bd.cy0); y < std::min(bd.y0 + bd.n, bd.cy1); y++) svSeg(y, bdRow(y), x0, y0, x1, y1, hw, c);
}
static void bdHeart(float cx, float cy, float R, uint16_t c) {
  for (int y = std::max(bd.y0, bd.cy0); y < std::min(bd.y0 + bd.n, bd.cy1); y++) {
    float Y = (cy - y) / R + 0.12f;
    if (fabsf(Y) > 1.4f) continue;
    uint16_t* d = bdRow(y);
    for (int x = (int)(cx - R * 1.25f); x <= cx + R * 1.25f; x++) {
      float X = (x - cx) / R, q = X * X + Y * Y - 1, v = q * q * q - X * X * Y * Y * Y;
      if (v < 0.06f && x >= 0 && x < SV_W) d[x] = v < -0.06f ? c : svMix(d[x], c, (int)((0.06f - v) * 266));
    }
  }
}
// Yazı: x, y ve hizalama text() gibi; önceden kısaltılmış (fit) olmalı
static void bdText(const String& s, int x, int y, Font f, uint16_t c, uint8_t datum = TL_DATUM) {
  int h = fontHeight(f), top = datum == ML_DATUM || datum == MC_DATUM || datum == MR_DATUM ? y - h / 2 : y;
  if (!s.length() || !bdSees(top - 1, h + 2)) return;
  bd.col = c;
  fontDraw<BandG, true>(bd, f, s, x, y, 15, 0, datum);
}
// [y0, y1) satırlarını kurar ve gönderir
template <class F>
static void bdPaint(int y0, int y1, uint16_t bg, F fn) {
  tft.startWrite();
  bdClip();
  for (int y = y0; y < y1; y += BD_H) {
    bd.y0 = y, bd.n = std::min(BD_H, y1 - y);
    for (int i = 0; i < SV_W * bd.n; i++) bd.b[i] = bg;
    fn();
    tft.pushImageDMA(0, y, SV_W, bd.n, bd.b);
    tft.dmaWait();
  }
  tft.endWrite();
}
