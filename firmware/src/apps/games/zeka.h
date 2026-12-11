#pragma once
// Zeka oyunları için ortak parçalar: rekorlar (NVS) ve ekrandaki sayı tuşları.
#include "../../os/shell.h"

static uint32_t zkGet(const char* ns, const char* key, uint32_t def = 0) {
  Lock l;
  prefs.begin(ns, true);
  uint32_t v = prefs.getUInt(key, def);
  prefs.end();
  return v;
}
static void zkPut(const char* ns, const char* key, uint32_t v) {
  Lock l;
  prefs.begin(ns, false);
  prefs.putUInt(key, v);
  prefs.end();
}
// Rekor: büyük olan kalır; yeni rekorsa true
static bool zkBest(const char* ns, const char* key, uint32_t v) {
  if (v <= zkGet(ns, key)) return false;
  zkPut(ns, key, v);
  return true;
}

// Sayı tuşları: 3 sütun × 4 sıra. ZK_PAD[] etiketleri; dokunulan tuşun sırası ya da -1.
static const char* const ZK_PAD[12] = {"7", "8", "9", "4", "5", "6", "1", "2", "3", "−", "0", "Sil"};
static void zkPadDraw(int x, int y, int cw, int ch, const char* const* keys = ZK_PAD, int n = 12, int dim = -1) {
  for (int i = 0; i < n; i++) {
    int kx = x + (i % 3) * cw, ky = y + (i / 3) * ch;
    if (!keys[i][0]) {
      fillBg(kx, ky, cw - 3, ch - 3);
      continue;
    }
    bool off = i == dim;
    panel(kx, ky, cw - 3, ch - 3, off ? C_SURF2 : C_SURF, C_LINE);
    text(keys[i], kx + (cw - 3) / 2, ky + (ch - 3) / 2 + 1, F_MD, off ? C_TEXT3 : C_TEXT, off ? C_SURF2 : C_SURF, MC_DATUM);
  }
}
static int zkPadHit(int tx, int ty, int x, int y, int cw, int ch, int n = 12) {
  if (tx < x || ty < y) return -1;
  int c = (tx - x) / cw, r = (ty - y) / ch;
  if (c > 2) return -1;
  int i = r * 3 + c;
  return i < n ? i : -1;
}

// Süre çubuğu (kalan / toplam)
static void zkTimeBar(int x, int y, int w, int h, uint32_t left, uint32_t total) {
  int f = total ? (int)((uint64_t)w * left / total) : 0;
  tft.fillRect(x, y, f, h, left * 5 < total ? rgbn(0xE0, 0x60, 0x50) : C_ACC);
  tft.fillRect(x + f, y, w - f, h, C_SURF);
}
