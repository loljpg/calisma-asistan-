#pragma once
// Gölge Kılıcı · çizici. Tam ekran ara belleği yok (PSRAM yok): her karede yalnız değişen dikdörtgenler
// satır satır yeniden hesaplanır (arka plan + görseller) ve 8 satırlık bantlar hâlinde ekrana gider.
// Koridor her pikselde hesaplanır: duvar tuğlası, döşeme taşı, tavan kirişi; ışık 4×4 bloklu bir haritadan
// (meşaleler + uzaklık karanlığı) ara değerlenir, Bayer titreşimiyle 32 tona iner. Renkler ekranın bayt
// sırasında tutulur (aktarımda çevirme yok).
#include <math.h>
#include "kl_art.h"
#include "kl_game.h"

static const int KL_HUD = 20, KL_SY0 = KL_HUD, KL_SH = SCR_H - KL_HUD, KL_SW = SCR_W;
static const int KL_HY = KL_SY0 + 98;  // ufuk
static const float KL_FOC = 118.0f, KL_WALLX = 1.7f, KL_CEILH = 2.5f, KL_EYE = 1.0f;
static const int KL_LMW = KL_SW / 4 + 2, KL_LMH = KL_SH / 4 + 2;
static const int KL_BAND = 8;
static const int KL_MAXDR = 48;
static const float KL_TORCH_D[2] = {3.2f, 6.6f};

struct KlRect {
  int16_t x0, y0, x1, y1;  // [x0,x1) × [y0,y1)
  bool empty() const { return x1 <= x0 || y1 <= y0; }
  int area() const { return empty() ? 0 : (x1 - x0) * (y1 - y0); }
};
static inline KlRect klUnion(const KlRect& a, const KlRect& b) {
  if (a.empty()) return b;
  if (b.empty()) return a;
  return KlRect{(int16_t)std::min(a.x0, b.x0), (int16_t)std::min(a.y0, b.y0), (int16_t)std::max(a.x1, b.x1),
                (int16_t)std::max(a.y1, b.y1)};
}
static inline KlRect klClip(KlRect r) {
  r.x0 = std::max<int16_t>(r.x0, 0);
  r.y0 = std::max<int16_t>(r.y0, KL_SY0);
  r.x1 = std::min<int16_t>(r.x1, KL_SW);
  r.y1 = std::min<int16_t>(r.y1, SCR_H);
  return r;
}

enum KlMat : uint8_t { KM_WALL, KM_MORTAR, KM_FLOOR, KM_JOINT, KM_CEIL, KM_BEAM, KM_NMAT };
enum KlDk : uint8_t { DK_FOE, DK_KNIGHT, DK_SHFALL, DK_FLAME, DK_PART, DK_SLASH, DK_BORDER };

struct KlDraw {  // bir çizilebilir: bu karede nerede, neye benziyor
  uint8_t kind;
  uint16_t key;  // kalıcı kimlik (önceki kareyle eşleşme)
  KlRect r;      // ekrandaki kaplama (ok dahil)
  float depth;   // uzaktan yakına çizilir
  uint32_t sig;  // görünüm imzası: değişirse yeniden çizilir
  // görsel
  uint8_t spr;
  int16_t sx, sy, sw, sh;  // görselin hedef dikdörtgeni
  const uint16_t* pal;
  uint8_t dissolve;  // 0 tam, 16 yok (Bayer eşiği)
  // ok (DK_FOE) ya da kombo okları (DK_KNIGHT)
  int8_t adir;
  int16_t ax, ay, asz;
  uint16_t acol;
  // ork kalkanı
  bool shield;
  int16_t hx, hy, hw, hh;
  const uint16_t* hpal;
  uint16_t col;  // kenar/çizgi rengi
};
struct KlPrev {
  uint16_t key;
  KlRect r;
  uint32_t sig;
};
struct KlPart {
  float x, y, vx, vy;
  uint16_t col;
  uint8_t life, size;
  bool grav;
};

struct KlGfx {
  // tablolar
  uint8_t lm[KL_LMH][KL_LMW];       // ışık haritası (4×4 blok merkezleri)
  float rowD[KL_SH];                 // zemin/tavan derinliği (satır)
  float rowHalf[KL_SH];              // zemin/tavan yarı genişliği (px)
  float colD[KL_SW];                 // duvar derinliği (sütun)
  uint16_t lut[KM_NMAT][32];         // malzeme × ton → renk (ekran bayt sırası)
  uint16_t shade[KN_N + 1][8][16];   // düşman paletleri × 8 ışık (+ ork kalkanı)
  uint16_t white[16], red[16];       // vuruş parlaması, şövalye saldırısı
  uint16_t fpal[4][16];              // meşale tutacağı ve üç alev (ekran bayt sırası)
  uint16_t band[KL_SW * KL_BAND];
  int16_t rowL[KL_LMW];              // bu satırın dikey ara değerli ışığı
  KlDraw dr[KL_MAXDR];
  uint8_t drN, order[KL_MAXDR];
  KlPrev prev[KL_MAXDR];
  uint8_t prevN;
  KlRect dirty[24];
  uint8_t dirtyN;
  KlPart part[64];
  uint8_t partN;
  bool full;          // sonraki karede bütün sahne
  uint32_t frame;
  uint32_t lastUs, pixels;  // son karenin süresi ve aktarılan piksel
  // kalkanı düşen orklar: düşen kalkan çizimi
  struct ShFall {
    float x, d;
    uint32_t at;
    bool on;
  } shf[4];
  uint8_t lastSlashFoe;
  uint32_t seenSlash, seenHurt, seenBlock, seenMiss;
};
static KlGfx* KG = nullptr;

static inline uint16_t klSwap(uint16_t c) { return (uint16_t)(c << 8 | c >> 8); }
static inline uint16_t kl565(float r, float g, float b) {
  int R = (int)fminf(255, fmaxf(0, r)), G = (int)fminf(255, fmaxf(0, g)), B = (int)fminf(255, fmaxf(0, b));
  return klSwap(rgbn((uint8_t)R, (uint8_t)G, (uint8_t)B));
}
static const uint8_t KL_BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

// ---------------------------------------------------------------------------
// Işık: uzaklık karanlığı + meşaleler (dünya koordinatı: x yanal, d derinlik, h yükseklik)
// ---------------------------------------------------------------------------
static float klLight(float x, float d, float h) {
  float amb = 92.0f / (1.0f + 0.3f * d * d);  // karanlık koridor: ışık meşalelerden
  float L = amb;
  for (int s = -1; s <= 1; s += 2)
    for (float td : KL_TORCH_D) {
      float dx = x - s * (KL_WALLX - 0.15f), dd = d - td, dh = h - 1.55f;
      L += 235.0f / (1.0f + 2.0f * (dx * dx + dd * dd + dh * dh));
    }
  return fminf(255.0f, L);
}
// Ekran pikselinin dünya konumu: tür (0 duvar, 1 zemin, 2 tavan)
static int klWorld(int x, int y, float& wx, float& wd, float& wh) {
  int dy = y - KL_HY;
  float dx = (float)(x - KL_SW / 2) + 0.5f;
  if (dy > 0 && fabsf(dx) < KL_WALLX * dy / KL_EYE) {
    wd = KL_EYE * KL_FOC / dy;
    wx = dx * wd / KL_FOC;
    wh = 0;
    return 1;
  }
  if (dy < 0 && fabsf(dx) < KL_WALLX * (-dy) / (KL_CEILH - KL_EYE)) {
    wd = (KL_CEILH - KL_EYE) * KL_FOC / (-dy);
    wx = dx * wd / KL_FOC;
    wh = KL_CEILH;
    return 2;
  }
  wd = KL_WALLX * KL_FOC / fmaxf(fabsf(dx), 0.5f);
  wx = dx > 0 ? KL_WALLX : -KL_WALLX;
  wh = KL_EYE - dy * wd / KL_FOC;
  return 0;
}

static void klGfxInit() {
  KlGfx& G = *KG;
  for (int y = 0; y < KL_SH; y++) {
    int dy = y + KL_SY0 - KL_HY;
    if (dy > 0) {
      G.rowD[y] = KL_EYE * KL_FOC / dy;
      G.rowHalf[y] = KL_WALLX * dy / KL_EYE;
    } else if (dy < 0) {
      G.rowD[y] = (KL_CEILH - KL_EYE) * KL_FOC / (-dy);
      G.rowHalf[y] = KL_WALLX * (-dy) / (KL_CEILH - KL_EYE);
    } else {
      G.rowD[y] = 99;
      G.rowHalf[y] = 0;
    }
  }
  for (int x = 0; x < KL_SW; x++) G.colD[x] = KL_WALLX * KL_FOC / fmaxf(fabsf(x - KL_SW / 2 + 0.5f), 0.5f);
  for (int by = 0; by < KL_LMH; by++)
    for (int bx = 0; bx < KL_LMW; bx++) {
      int x = std::min(KL_SW - 1, bx * 4), y = std::min(SCR_H - 1, KL_SY0 + by * 4);  // ara değer noktaları
      float wx, wd, wh;
      klWorld(x, y, wx, wd, wh);
      G.lm[by][bx] = (uint8_t)klLight(wx, wd, wh);
    }
  // malzeme rampaları: koyuda soğuk mavi-gri, aydınlıkta sıcak meşale tonu
  static const float MC[KM_NMAT][3] = {{88, 90, 106},  {30, 30, 38}, {84, 76, 70},
                                       {28, 26, 28},   {44, 40, 46}, {70, 50, 36}};
  for (int m = 0; m < KM_NMAT; m++)
    for (int l = 0; l < 32; l++) {
      float t = l / 31.0f, k = fminf(1.0f, t * 1.55f);
      float r = MC[m][0] * k * 0.88f, g = MC[m][1] * k * 0.92f, b = MC[m][2] * k * 1.05f;
      if (t > 0.55f) {  // meşale ışığı: sıcak
        float w = (t - 0.55f) / 0.45f;
        r += (255 - r) * w * 0.55f * (MC[m][0] / 120.0f) + 60 * w;
        g += (185 - g) * w * 0.45f * (MC[m][1] / 120.0f) + 28 * w;
        b += (110 - b) * w * 0.25f * (MC[m][2] / 120.0f);
      }
      G.lut[m][l] = kl565(r, g, b);
    }
  // düşman paletleri: 8 ışık düzeyi
  static const uint8_t SP[KN_N + 1] = {KS_SKEL0, KS_GOB0, KS_ORC0, KS_BAT0, KS_KNIGHT0, KS_ORCSHIELD};
  for (int k = 0; k <= KN_N; k++) {
    const uint16_t* p = KL_SPR[SP[k]].pal;
    for (int s = 0; s < 8; s++) {
      float f = 0.28f + 0.72f * s / 7.0f, warm = s >= 6 ? (s - 5) * 0.06f : 0;
      for (int i = 0; i < 16; i++) {
        uint16_t c = p[i];
        float r = ((c >> 11) & 31) * 255 / 31.0f, g = ((c >> 5) & 63) * 255 / 63.0f, b = (c & 31) * 255 / 31.0f;
        G.shade[k][s][i] = kl565(r * f * (1 + warm), g * f * (1 + warm * 0.5f), b * f);
      }
    }
  }
  for (int i = 0; i < 16; i++) {
    G.white[i] = klSwap(rgbn(255, 250, 235));
    uint16_t c = KL_SPR[KS_KNIGHT1].pal[i];
    float r = ((c >> 11) & 31) * 255 / 31.0f, g = ((c >> 5) & 63) * 255 / 63.0f, b = (c & 31) * 255 / 31.0f;
    G.red[i] = kl565(r * 0.75f + 70, g * 0.7f, b * 0.65f);  // kızıl parıltı
  }
  static const uint8_t FP[4] = {KS_SCONCE, KS_FLAME0, KS_FLAME1, KS_FLAME2};
  for (int k = 0; k < 4; k++)
    for (int i = 0; i < 16; i++) G.fpal[k][i] = klSwap(KL_SPR[FP[k]].pal[i]);
  G.full = true;
  G.prevN = 0;
  G.partN = 0;
  memset(G.shf, 0, sizeof G.shf);
}

// ---------------------------------------------------------------------------
// Arka plan satırı
// ---------------------------------------------------------------------------
static inline uint32_t klHash(int a, int b) {
  uint32_t h = (uint32_t)a * 73856093u ^ (uint32_t)b * 19349663u;
  h ^= h >> 13;
  h *= 0x5bd1e995;
  return h ^ (h >> 15);
}
// Satır üç parçada: sol duvar | zemin ya da tavan | sağ duvar. Satıra özgü her şey döngü dışında;
// zemin ve tavan deseni artımlı (piksel başına birkaç toplama), duvar sütun tablosundan.
static inline int klLightAt(const int16_t* rowL, int x) {
  int bx = x >> 2, fx = x & 3;
  return rowL[bx] * (4 - fx) + rowL[bx + 1] * fx;  // ışık × 16
}
static inline uint16_t klShadePix(uint8_t mat, int L, int tex, uint8_t bay) {
  int lv = (L + tex * 16 + bay * 8) >> 7;  // ton = ışık/8 → 0..31
  if (lv < 0) lv = 0;
  if (lv > 31) lv = 31;
  return KG->lut[mat][lv];
}
static void klWallSeg(int y, int dy, int a, int b, int x0, uint16_t* out) {
  KlGfx& G = *KG;
  const uint8_t* bay = KL_BAYER[y & 3];
  const float hv0 = KL_EYE / 0.36f, kInv = 1.0f / (KL_FOC * 0.36f), fdy = (float)dy;
  for (int x = a; x < b; x++) {
    float wd = G.colD[x];
    float hv = hv0 - fdy * wd * kInv;  // tuğla sırası (yükseklik / 0,36)
    int br = (int)(hv + 64.0f) - 64;
    float fv = hv - br;
    float uu = wd * (1.0f / 0.7f) + (br & 1) * 0.5f;
    int bc = (int)uu;
    float fu = uu - bc, jw = 0.012f * wd;
    uint8_t mat;
    int tex = 0;
    if (fv < 0.07f + jw || fu < 0.05f + jw) mat = KM_MORTAR;
    else {
      mat = KM_WALL;
      tex = (int)(klHash(br, bc) % 48) - 24;
      if (fv > 0.86f) tex -= 30;  // tuğlanın alt kenarı gölgeli
    }
    out[x - x0] = klShadePix(mat, klLightAt(G.rowL, x), tex, bay[x & 3]);
  }
}
static void klBgRow(int y, int x0, int x1, uint16_t* out) {
  KlGfx& G = *KG;
  int ry = y - KL_SY0;
  // ışık: dikey ara değer (blok merkezleri 4 piksel aralıklı)
  int by = ry >> 2, fy = ry & 3;
  if (by >= KL_LMH - 1) by = KL_LMH - 2, fy = 3;
  int bx0 = x0 >> 2, bx1 = std::min(KL_LMW - 1, (x1 >> 2) + 1);
  for (int bx = bx0; bx <= bx1; bx++) G.rowL[bx] = (int16_t)(G.lm[by][bx] * (4 - fy) + G.lm[by + 1][bx] * fy);  // ×4
  int dy = y - KL_HY;
  float half = G.rowHalf[ry], rd = G.rowD[ry];
  // zemin/tavan aralığı [xa, xb): |x - 159,5| < half
  int xa = x1, xb = x1;
  if (dy != 0 && half > 0) {
    xa = (int)ceilf(KL_SW / 2 - 0.5f - half + 1e-3f);
    xb = (int)floorf(KL_SW / 2 - 0.5f + half - 1e-3f) + 1;
    xa = std::max(x0, std::min(x1, xa));
    xb = std::max(xa, std::min(x1, xb));
  }
  klWallSeg(y, dy, x0, xa, x0, out);
  if (xb > xa) {
    const uint8_t* bay = KL_BAYER[y & 3];
    float du = rd * (1.0f / KL_FOC);  // bir piksel = du metre (yanal)
    float dx0 = (float)(xa - KL_SW / 2) + 0.5f;
    if (dy > 0) {  // zemin: 0,8'lik taşlar, sıra kaydırmalı
      float v = rd * 1.25f;
      int vr = (int)v;
      float fv = v - vr, jw = 0.045f * rd;
      bool jointRow = fv < jw * 0.9f;
      float uu = dx0 * du * 1.25f + (vr & 1) * 0.5f + 1000.0f, step = du * 1.25f;
      for (int x = xa; x < xb; x++, uu += step) {
        int ur = (int)uu;
        float fu = uu - ur;
        uint8_t mat;
        int tex = 0;
        if (jointRow || fu < jw) mat = KM_JOINT;
        else {
          mat = KM_FLOOR;
          tex = (int)(klHash(ur, vr) & 31) - 16;
        }
        out[x - x0] = klShadePix(mat, klLightAt(G.rowL, x), tex, bay[x & 3]);
      }
    } else {  // tavan: kirişler ve tahta çizgileri
      float v = rd / 1.2f;
      bool beam = v - (int)v < 0.16f;
      float pu = dx0 * du / 0.42f + 1000.0f, step = du / 0.42f, pl = 0.05f * rd;
      for (int x = xa; x < xb; x++, pu += step) {
        uint8_t mat = beam ? KM_BEAM : KM_CEIL;
        int tex = (!beam && pu - (int)pu < pl) ? -40 : 0;
        out[x - x0] = klShadePix(mat, klLightAt(G.rowL, x), tex, bay[x & 3]);
      }
    }
  }
  klWallSeg(y, dy, xb, x1, x0, out);
}

// ---------------------------------------------------------------------------
// Görsel satırı (ölçekli, yakın komşu): 4 bit dizin, 0 saydam
// ---------------------------------------------------------------------------
static void klSprRow(const KlSprite& sp, int dx, int dy, int dw, int dh, const uint16_t* pal, int y, int x0, int x1,
                     uint16_t* out, uint8_t dissolve, bool flip = false) {
  if (y < dy || y >= dy + dh || dw <= 0) return;
  int srow = (int)(((int32_t)(y - dy) * sp.h) / dh);
  if (srow >= sp.h) srow = sp.h - 1;
  const uint8_t* src = sp.px + srow * ((sp.w + 1) >> 1);
  int a = std::max(x0, dx), b = std::min(x1, dx + dw);
  if (a >= b) return;
  uint32_t step = ((uint32_t)sp.w << 16) / (uint32_t)dw, sx = (uint32_t)(a - dx) * step + (step >> 1);
  const uint8_t* bay = KL_BAYER[y & 3];
  for (int x = a; x < b; x++, sx += step) {
    int ix = (int)(sx >> 16);
    if (flip) ix = sp.w - 1 - ix;
    uint8_t v = src[ix >> 1];
    v = (ix & 1) ? (v & 15) : (v >> 4);
    if (!v) continue;
    if (dissolve && bay[x & 3] < dissolve) continue;
    out[x - x0] = pal[v];
  }
}
// Ok: yukarı ok görselini yöne göre döndürerek (kaynak koordinat takası)
static void klArrowRow(int8_t dir, int ax, int ay, int sz, uint16_t fill, int y, int x0, int x1, uint16_t* out) {
  if (y < ay || y >= ay + sz) return;
  const KlSprite& sp = KL_SPR[KS_ARROW];
  int a = std::max(x0, ax), b = std::min(x1, ax + sz);
  uint16_t ol = klSwap(rgbn(10, 8, 12)), hi = klSwap(mix565(fill, rgbn(255, 255, 255), 0.55f));
  int ry = (y - ay) * sp.h / sz;
  for (int x = a; x < b; x++) {
    int rx = (x - ax) * sp.w / sz, sxp, syp;
    switch (dir) {  // görsel yukarıyı gösterir
      case KD_UP: sxp = rx, syp = ry; break;
      case KD_DOWN: sxp = sp.w - 1 - rx, syp = sp.h - 1 - ry; break;
      case KD_RIGHT: sxp = ry, syp = sp.h - 1 - rx; break;
      default: sxp = sp.w - 1 - ry, syp = rx; break;  // sol
    }
    uint8_t v = sp.px[syp * ((sp.w + 1) >> 1) + (sxp >> 1)];
    v = (sxp & 1) ? (v & 15) : (v >> 4);
    if (!v) continue;
    out[x - x0] = v == 1 ? ol : v == 3 ? hi : klSwap(fill);
  }
}

// ---------------------------------------------------------------------------
// Bu karenin çizilebilirleri
// ---------------------------------------------------------------------------
static inline int klSx(float x, float d) { return (int)lroundf(KL_SW / 2 + x * KL_FOC / d); }
static inline int klSy(float h, float d) { return (int)lroundf(KL_HY + (KL_EYE - h) * KL_FOC / d); }
static uint8_t klShadeAt(float x, float d, float h) {
  int s = (int)(klLight(x, d, h) / 32.0f);
  return (uint8_t)std::max(0, std::min(7, s));
}
static KlDraw& klAdd(uint8_t kind, uint16_t key, float depth) {
  KlGfx& G = *KG;
  KlDraw& d = G.dr[G.drN < KL_MAXDR ? G.drN++ : KL_MAXDR - 1];
  memset(&d, 0, sizeof d);
  d.kind = kind;
  d.key = key;
  d.depth = depth;
  d.adir = KD_NONE;
  return d;
}
static const float KL_WH[KN_N] = {1.75f, 1.30f, 2.0f, 0.42f, 2.42f * 116.0f / 96.0f};  // görselin dünya yüksekliği
static const uint8_t KL_FR0[KN_N] = {KS_SKEL0, KS_GOB0, KS_ORC0, KS_BAT0, KS_KNIGHT0};

static void klBuild(const KlGame& g, bool frozen) {
  KlGfx& G = *KG;
  G.drN = 0;
  uint32_t t = g.gt;
  // meşale alevleri
  for (int i = 0; i < 4; i++) {
    float td = KL_TORCH_D[i >> 1];
    int side = (i & 1) ? 1 : -1;
    float x = side * (KL_WALLX - 0.12f);
    int cx = klSx(x, td), base = klSy(1.45f, td);
    float sc = KL_FOC / td / 26.0f;  // tutacak 12 px ≈ 0,26 m
    int sw = std::max(4, (int)(12 * sc * 0.9f)), sh = std::max(5, (int)(14 * sc * 0.9f));
    int fw = std::max(4, (int)(12 * sc)), fh = std::max(6, (int)(18 * sc));
    KlDraw& d = klAdd(DK_FLAME, (uint16_t)(500 + i), td);
    d.sx = (int16_t)(cx - sw / 2);
    d.sy = (int16_t)base;
    d.sw = (int16_t)sw;
    d.sh = (int16_t)sh;
    d.hx = (int16_t)(cx - fw / 2);
    d.hy = (int16_t)(base - fh + 2);
    d.hw = (int16_t)fw;
    d.hh = (int16_t)fh;
    uint32_t fr = frozen ? 0 : (t / 110 + i * 7 + (t / 330) * (i + 1)) % 3;
    d.spr = (uint8_t)(KS_FLAME0 + fr);
    d.sig = fr;
    d.r = klClip(KlRect{(int16_t)std::min(d.sx, d.hx), d.hy, (int16_t)std::max(d.sx + sw, d.hx + fw),
                        (int16_t)(base + sh)});
  }
  // düşmanlar
  for (const KlFoe& f : g.foe) {
    if (!f.used) continue;
    float wh = KL_WH[f.type];
    float scale = KL_FOC / f.d;
    const KlSprite& sp0 = KL_SPR[KL_FR0[f.type]];
    int dh = std::max(3, (int)(wh * scale)), dw = std::max(2, dh * sp0.w / sp0.h);
    if (f.type == KN_BAT) dw = std::max(4, (int)(0.62f * scale)), dh = std::max(3, dw * sp0.h / sp0.w);
    int cx = klSx(f.x, f.d);
    int bot = f.type == KN_BAT ? klSy(f.y, f.d) + dh / 2 : klSy(0, f.d);
    uint8_t fr = 0;
    if (f.type == KN_BAT) fr = (uint8_t)((uint32_t)(f.ph * 1.6f) & 1);
    else fr = (uint8_t)((uint32_t)((KL_SPAWN_D - f.d) * 2.2f) & 1);
    uint32_t dieT = f.dying ? t - f.dieAt : 0;
    if (f.dying) bot += (int)(dieT * dh / 1400);  // çöker
    KlDraw& d = klAdd(DK_FOE, f.id, f.d);
    d.spr = (uint8_t)(KL_FR0[f.type] + fr);
    d.sw = (int16_t)dw;
    d.sh = (int16_t)dh;
    d.sx = (int16_t)(cx - dw / 2);
    d.sy = (int16_t)(bot - dh);
    uint8_t sh = klShadeAt(f.x, f.d, 1.0f);
    bool flash = !f.dying && t - f.hitAt < 90 && f.hitAt;
    d.pal = flash ? G.white : G.shade[f.type][sh];
    d.dissolve = f.dying ? (uint8_t)std::min<uint32_t>(16, dieT * 16 / 480 + 1) : 0;
    // ok: menzildeyken altın, değilken soluk; ork kalkanlıyken kızıl aşağı ok
    if (!f.dying) {
      bool inR = f.d <= (f.type == KN_BAT ? KL_BAT_CUT_D : KL_CUT_D);
      int asz = std::max(11, std::min(30, (int)(scale * 0.24f)));
      int8_t dir = (f.type == KN_ORC && f.shieldUp) ? (int8_t)KD_DOWN : f.dir;
      uint16_t col = inR ? rgbn(255, 206, 64) : rgbn(150, 150, 165);
      if (f.type == KN_ORC && f.shieldUp) col = inR ? rgbn(255, 90, 60) : rgbn(170, 90, 80);
      if (f.type == KN_GOBLIN && f.flipped && t - f.flipAt < 260 && ((t / 65) & 1)) col = rgbn(255, 255, 255);
      d.adir = dir;
      d.asz = (int16_t)asz;
      d.ax = (int16_t)(cx - asz / 2);
      d.ay = (int16_t)(d.sy - asz - 2);
      d.acol = col;
    }
    if (f.type == KN_ORC && f.shieldUp) {
      const KlSprite& ss = KL_SPR[KS_ORCSHIELD];
      d.shield = true;
      d.hh = (int16_t)(dh * 0.58f);
      d.hw = (int16_t)(d.hh * ss.w / ss.h);
      d.hx = (int16_t)(cx - d.hw * 0.75f);
      d.hy = (int16_t)(d.sy + dh * 0.32f);
      d.hpal = flash ? G.white : G.shade[KN_N][sh];
    }
    d.sig = (uint32_t)d.spr | (uint32_t)sh << 5 | (uint32_t)d.dissolve << 8 | (flash ? 1u << 13 : 0) |
            (uint32_t)(d.adir + 1) << 14 | (uint32_t)(d.acol & 0xFFF) << 17 | (d.shield ? 1u << 31 : 0);
    KlRect r{d.sx, d.sy, (int16_t)(d.sx + dw), (int16_t)(d.sy + dh)};
    if (d.adir >= 0) r = klUnion(r, KlRect{d.ax, d.ay, (int16_t)(d.ax + d.asz), (int16_t)(d.ay + d.asz)});
    if (d.shield) r = klUnion(r, KlRect{d.hx, d.hy, (int16_t)(d.hx + d.hw), (int16_t)(d.hy + d.hh)});
    d.r = klClip(r);
  }
  // şövalye
  if (g.kn.on) {
    const KlKnight& k = g.kn;
    float scale = KL_FOC / k.d;
    const KlSprite& sp = KL_SPR[KS_KNIGHT0];
    int dh = (int)(KL_WH[KN_KNIGHT] * scale), dw = dh * sp.w / sp.h;
    float bob = k.mode == KM_WALK ? fabsf(sinf((KL_SPAWN_D - k.d) * 3.2f)) * 0.04f : 0;
    int cx = klSx(0, k.d), bot = klSy(-bob, k.d);
    uint32_t mt = t - k.modeAt;
    if (k.mode == KM_STAGGER) cx += (int)(sinf(mt * 0.05f) * 4 * (1 - mt / 800.0f));
    KlDraw& d = klAdd(DK_KNIGHT, 300, k.d);
    d.spr = k.mode == KM_WINDUP ? KS_KNIGHT1 : k.mode == KM_STRIKE ? KS_KNIGHT2 : KS_KNIGHT0;
    d.sw = (int16_t)dw;
    d.sh = (int16_t)dh;
    d.sx = (int16_t)(cx - dw / 2);
    d.sy = (int16_t)(bot - dh);
    uint8_t sh = klShadeAt(0, k.d, 1.2f);
    bool flash = (t - k.hitAt < 90 && k.hitAt) || (k.mode == KM_STAGGER && mt < 120);
    bool warn = k.mode == KM_WINDUP && ((mt / 110) & 1);
    d.pal = flash ? G.white : warn ? G.red : G.shade[KN_KNIGHT][sh];
    d.dissolve = k.mode == KM_DOWN ? (uint8_t)std::min<uint32_t>(16, mt * 16 / 1300 + 1) : 0;
    // kombo okları: başın üstünde sıra
    int n = k.seqN, asz = 18, gap = 3, tw = n * asz + (n - 1) * gap;
    d.ax = (int16_t)(KL_SW / 2 - tw / 2);
    d.ay = (int16_t)(d.sy + dh * 20 / 116 - asz - 6);
    if (d.ay < KL_SY0 + 2) d.ay = KL_SY0 + 2;
    d.asz = (int16_t)asz;
    d.adir = (k.mode == KM_SEQ || k.mode == KM_WINDUP || k.mode == KM_STRIKE) ? 1 : KD_NONE;  // 1: oklar görünür
    d.sig = (uint32_t)d.spr | (uint32_t)sh << 5 | (uint32_t)d.dissolve << 8 | (flash ? 1u << 13 : 0) |
            (warn ? 1u << 14 : 0) | (uint32_t)k.seqI << 15 | (uint32_t)(d.adir + 1) << 20 | (uint32_t)k.seqN << 22 |
            (uint32_t)(k.seq[0] & 3) << 26 | (uint32_t)(k.seq[1] & 3) << 28;
    KlRect r{d.sx, d.sy, (int16_t)(d.sx + dw), (int16_t)(d.sy + dh)};
    if (d.adir >= 0) r = klUnion(r, KlRect{d.ax, d.ay, (int16_t)(d.ax + tw), (int16_t)(d.ay + asz)});
    d.r = klClip(r);
  }
  // düşen ork kalkanları
  for (int i = 0; i < 4; i++) {
    auto& s = G.shf[i];
    if (!s.on) continue;
    uint32_t st = t - s.at;
    if (st > 650) {
      s.on = false;
      continue;
    }
    float scale = KL_FOC / s.d;
    const KlSprite& ss = KL_SPR[KS_ORCSHIELD];
    int hh = (int)(2.0f * scale * 0.58f), hw = hh * ss.w / ss.h;
    KlDraw& d = klAdd(DK_SHFALL, (uint16_t)(400 + i), s.d);
    d.spr = KS_ORCSHIELD;
    d.sw = (int16_t)hw;
    d.sh = (int16_t)hh;
    d.sx = (int16_t)(klSx(s.x, s.d) - hw * 0.75f - st * scale / 900);
    d.sy = (int16_t)(klSy(1.25f, s.d) + st * st * scale / 400000.0f);
    d.pal = G.shade[KN_N][klShadeAt(s.x, s.d, 0.8f)];
    d.dissolve = (uint8_t)std::min<uint32_t>(16, st * 16 / 650);
    d.sig = st / 16;
    d.r = klClip(KlRect{d.sx, d.sy, (int16_t)(d.sx + hw), (int16_t)(d.sy + hh)});
  }
  // kıvılcımlar ve parçalar
  if (G.partN) {
    KlDraw& d = klAdd(DK_PART, 600, -1);
    KlRect r{32767, 32767, -32767, -32767};
    for (int i = 0; i < G.partN; i++) {
      const KlPart& p = G.part[i];
      r = klUnion(r, KlRect{(int16_t)p.x, (int16_t)p.y, (int16_t)(p.x + p.size), (int16_t)(p.y + p.size)});
    }
    d.r = klClip(r);
    d.sig = G.frame;
  }
  // kesme izi
  if (g.fx.slashAt && t - g.fx.slashAt < 150) {
    uint32_t st = t - g.fx.slashAt;
    float scale = KL_FOC / g.fx.slashD;
    int cx = klSx(g.fx.slashX, g.fx.slashD), cy = klSy(g.fx.slashY, g.fx.slashD);
    int len = (int)(scale * 1.1f) + 20;
    KlDraw& d = klAdd(DK_SLASH, 601, -2);
    d.adir = g.fx.slashDir;
    // ilerleyiş: 0..1 (ilk 70 ms çizer, sonra söner)
    float pr = fminf(1.0f, st / 70.0f);
    int a = -len / 2, b = a + (int)(len * pr);
    int fade = st > 70 ? (int)((st - 70) * len / 80) : 0;
    bool rev = d.adir == KD_LEFT || d.adir == KD_UP;
    int s0 = a + fade, s1 = b;
    if (rev) {
      int ns0 = -s1, ns1 = -s0;
      s0 = ns0, s1 = ns1;
    }
    bool hor = d.adir == KD_LEFT || d.adir == KD_RIGHT;
    // hafif çapraz: yatay kesme 1/6 eğimli
    d.sx = (int16_t)(cx + (hor ? s0 : 0));
    d.sw = (int16_t)(s1 - s0);
    d.sy = (int16_t)(cy + (hor ? 0 : s0));
    d.sh = (int16_t)(hor ? s1 - s0 : 0);
    d.ax = (int16_t)cx;
    d.ay = (int16_t)cy;
    d.asz = (int16_t)(hor ? s1 - s0 : s1 - s0);
    d.hx = (int16_t)s0;
    d.hy = (int16_t)s1;
    d.sig = st / 10;
    KlRect r = hor ? KlRect{(int16_t)(cx + s0), (int16_t)(cy - 4 + s0 / 6), (int16_t)(cx + s1), (int16_t)(cy + 5 + s1 / 6)}
                   : KlRect{(int16_t)(cx - 4 - s1 / 6), (int16_t)(cy + s0), (int16_t)(cx + 5 - s0 / 6), (int16_t)(cy + s1)};
    if (r.x0 > r.x1) std::swap(r.x0, r.x1);
    if (r.y0 > r.y1) std::swap(r.y0, r.y1);
    r.x0 -= 2, r.y0 -= 2, r.x1 += 2, r.y1 += 2;
    d.r = klClip(r);
  }
  // çerçeve: hasar kızıl, engel mavi, şövalye kılıcı kalkıkken turuncu yanıp söner
  uint16_t bc = 0;
  int bw = 0;
  if (g.fx.hurtAt && t - g.fx.hurtAt < 320) bc = rgbn(220, 30, 30), bw = 6;
  else if (g.fx.blockAt && t - g.fx.blockAt < 260) bc = g.fx.soulBlock ? rgbn(150, 240, 255) : rgbn(70, 150, 255), bw = 5;
  else if (g.kn.on && g.kn.mode == KM_WINDUP && ((t - g.kn.modeAt) / 110) & 1) bc = rgbn(255, 120, 30), bw = 4;
  if (bw) {
    const KlRect R[4] = {{0, (int16_t)KL_SY0, (int16_t)KL_SW, (int16_t)(KL_SY0 + bw)},
                         {0, (int16_t)(SCR_H - bw), (int16_t)KL_SW, (int16_t)SCR_H},
                         {0, (int16_t)KL_SY0, (int16_t)bw, (int16_t)SCR_H},
                         {(int16_t)(KL_SW - bw), (int16_t)KL_SY0, (int16_t)KL_SW, (int16_t)SCR_H}};
    for (int i = 0; i < 4; i++) {
      KlDraw& d = klAdd(DK_BORDER, (uint16_t)(610 + i), -3);
      d.r = R[i];
      d.col = klSwap(bc);
      d.sig = bc;
    }
  }
  // uzaktan yakına sıra
  for (int i = 0; i < G.drN; i++) G.order[i] = (uint8_t)i;
  std::sort(G.order, G.order + G.drN, [&](uint8_t a, uint8_t b) { return G.dr[a].depth > G.dr[b].depth; });
}

static void klDrawRow(const KlDraw& d, int y, int x0, int x1, uint16_t* out) {
  KlGfx& G = *KG;
  switch (d.kind) {
    case DK_FOE:
      klSprRow(KL_SPR[d.spr], d.sx, d.sy, d.sw, d.sh, d.pal, y, x0, x1, out, d.dissolve);
      if (d.shield) klSprRow(KL_SPR[KS_ORCSHIELD], d.hx, d.hy, d.hw, d.hh, d.hpal, y, x0, x1, out, 0);
      if (d.adir >= 0) klArrowRow(d.adir, d.ax, d.ay, d.asz, d.acol, y, x0, x1, out);
      break;
    case DK_SHFALL:
      klSprRow(KL_SPR[d.spr], d.sx, d.sy, d.sw, d.sh, d.pal, y, x0, x1, out, d.dissolve);
      break;
    case DK_KNIGHT:
      klSprRow(KL_SPR[d.spr], d.sx, d.sy, d.sw, d.sh, d.pal, y, x0, x1, out, d.dissolve);
      break;
    case DK_FLAME:
      klSprRow(KL_SPR[KS_SCONCE], d.sx, d.sy, d.sw, d.sh, G.fpal[0], y, x0, x1, out, 0);
      klSprRow(KL_SPR[d.spr], d.hx, d.hy, d.hw, d.hh, G.fpal[1 + d.spr - KS_FLAME0], y, x0, x1, out, 0);
      break;
    case DK_PART:
      for (int i = 0; i < G.partN; i++) {
        const KlPart& p = G.part[i];
        int py = (int)p.y;
        if (y < py || y >= py + p.size) continue;
        int a = std::max(x0, (int)p.x), b = std::min(x1, (int)p.x + p.size);
        for (int x = a; x < b; x++) out[x - x0] = p.col;
      }
      break;
    case DK_SLASH: {
      bool hor = d.adir == KD_LEFT || d.adir == KD_RIGHT;
      uint16_t core = klSwap(rgbn(255, 255, 240)), edge = klSwap(rgbn(255, 200, 90));
      if (hor) {  // y = cy + s/6 eğimli çizgi, kalınlık 3
        for (int x = std::max(x0, d.ax + d.hx); x < std::min(x1, d.ax + d.hy); x++) {
          int s = x - d.ax, ly = d.ay + s / 6, dd = y - ly;
          if (dd >= -2 && dd <= 2) out[x - x0] = (dd >= -1 && dd <= 0) ? core : edge;
        }
      } else {
        int s = y - d.ay;
        if (s < d.hx || s >= d.hy) break;
        int lx = d.ax - s / 6;
        for (int x = std::max(x0, lx - 2); x < std::min(x1, lx + 3); x++) out[x - x0] = (x == lx || x == lx + 1) ? core : edge;
      }
      break;
    }
    case DK_BORDER: {
      int a = std::max(x0, (int)d.r.x0), b = std::min(x1, (int)d.r.x1);
      if (y >= d.r.y0 && y < d.r.y1)
        for (int x = a; x < b; x++) out[x - x0] = d.col;
      break;
    }
  }
}
// Şövalyenin kombo okları (ayrı: dissolve ve palet bağımsız)
static void klKnightArrows(const KlGame& g, const KlDraw& d, int y, int x0, int x1, uint16_t* out) {
  if (d.kind != DK_KNIGHT || d.adir < 0) return;
  const KlKnight& k = g.kn;
  for (int i = 0; i < k.seqN; i++) {
    int ax = d.ax + i * (d.asz + 3);
    uint16_t col = i < k.seqI ? rgbn(90, 200, 110) : i == k.seqI ? rgbn(255, 206, 64) : rgbn(190, 190, 205);
    klArrowRow(k.seq[i], ax, d.ay, d.asz, col, y, x0, x1, out);
  }
}

// ---------------------------------------------------------------------------
// Kirli dikdörtgenler ve aktarım
// ---------------------------------------------------------------------------
static void klDirty(KlRect r) {
  KlGfx& G = *KG;
  r = klClip(r);
  if (r.empty()) return;
  if (G.dirtyN < 24) G.dirty[G.dirtyN++] = r;
  else G.full = true;
}
static void klMerge() {
  KlGfx& G = *KG;
  bool again = true;
  while (again) {
    again = false;
    for (int i = 0; i < G.dirtyN && !again; i++)
      for (int j = i + 1; j < G.dirtyN; j++) {
        const KlRect &a = G.dirty[i], &b = G.dirty[j];
        bool near = a.x0 <= b.x1 + 6 && b.x0 <= a.x1 + 6 && a.y0 <= b.y1 + 6 && b.y0 <= a.y1 + 6;
        KlRect u = klUnion(a, b);
        if (near || u.area() <= (a.area() + b.area()) * 5 / 4) {
          G.dirty[i] = u;
          G.dirty[j] = G.dirty[--G.dirtyN];
          again = true;
          break;
        }
      }
  }
  int total = 0;
  for (int i = 0; i < G.dirtyN; i++) total += G.dirty[i].area();
  if (total > KL_SW * KL_SH * 55 / 100) G.full = true;
}
static void klRenderRect(const KlGame& g, const KlRect& r, int clipY) {
  KlGfx& G = *KG;
  int w = r.x1 - r.x0;
  if (w <= 0) return;
  for (int y0 = r.y0; y0 < r.y1 && y0 < clipY; y0 += KL_BAND) {
    int rows = std::min(KL_BAND, std::min((int)r.y1, clipY) - y0);
    for (int k = 0; k < rows; k++) {
      int y = y0 + k;
      uint16_t* row = G.band + k * w;
      klBgRow(y, r.x0, r.x1, row);
      for (int i = 0; i < G.drN; i++) {
        const KlDraw& d = G.dr[G.order[i]];
        if (y < d.r.y0 || y >= d.r.y1 || d.r.x1 <= r.x0 || d.r.x0 >= r.x1) continue;
        klDrawRow(d, y, r.x0, r.x1, row);
        if (d.kind == DK_KNIGHT) klKnightArrows(g, d, y, r.x0, r.x1, row);
      }
    }
    tft.setSwapBytes(false);
    tft.pushImage(r.x0, y0, w, rows, G.band);
    tft.setSwapBytes(true);
    G.pixels += w * rows;
  }
}

// Görsel izlerden kıvılcım ve parça üret (oyun olaylarına bakarak)
static void klSpawnParts(float x, float y, int n, uint16_t c1, uint16_t c2, float sp, bool grav, uint8_t size) {
  KlGfx& G = *KG;
  for (int i = 0; i < n && G.partN < 64; i++) {
    KlPart& p = G.part[G.partN++];
    float a = (float)(esp_random() % 628) / 100.0f, v = sp * (0.4f + (esp_random() % 60) / 100.0f);
    p.x = x;
    p.y = y;
    p.vx = cosf(a) * v;
    p.vy = sinf(a) * v - (grav ? sp * 0.6f : 0);
    p.col = klSwap((esp_random() & 1) ? c1 : c2);
    p.life = (uint8_t)(10 + esp_random() % 10);
    p.size = size;
    p.grav = grav;
  }
}
static void klStepParts() {
  KlGfx& G = *KG;
  int n = 0;
  for (int i = 0; i < G.partN; i++) {
    KlPart p = G.part[i];
    if (!p.life) continue;
    p.life--;
    p.x += p.vx;
    p.y += p.vy;
    if (p.grav) p.vy += 0.45f;
    p.vx *= 0.92f;
    if (p.x < -4 || p.x > KL_SW + 4 || p.y > SCR_H || p.y < KL_SY0 - 4) continue;
    G.part[n++] = p;
  }
  G.partN = (uint8_t)n;
}
static void klFxFromGame(const KlGame& g) {
  KlGfx& G = *KG;
  uint32_t t = g.gt;
  if (g.fx.slashAt && g.fx.slashAt != G.seenSlash) {
    G.seenSlash = g.fx.slashAt;
    int cx = klSx(g.fx.slashX, g.fx.slashD), cy = klSy(g.fx.slashY, g.fx.slashD);
    klSpawnParts((float)cx, (float)cy, 14, rgbn(255, 230, 120), rgbn(255, 150, 40), 5.0f, false, 2);
    // ölenin parçaları
    for (const KlFoe& f : g.foe)
      if (f.used && f.dying && f.dieAt == g.fx.slashAt) {
        static const uint16_t C1[KN_N] = {rgbn(220, 212, 190), rgbn(110, 170, 70), rgbn(110, 130, 90), rgbn(100, 70, 120),
                                          rgbn(120, 125, 140)};
        int fx = klSx(f.x, f.d), fy = klSy(f.type == KN_BAT ? f.y : 0.9f, f.d);
        klSpawnParts((float)fx, (float)fy, f.type == KN_SKEL ? 12 : 8, C1[f.type], rgbn(60, 56, 50), 4.0f, true,
                     (uint8_t)(f.d < 1.8f ? 3 : 2));
      }
    // kalkanı yeni düşen ork
    for (const KlFoe& f : g.foe)
      if (f.used && f.type == KN_ORC && !f.shieldUp && f.hitAt == g.fx.slashAt && !f.dying)
        for (auto& s : G.shf)
          if (!s.on) {
            s = {f.x, f.d, g.fx.slashAt, true};
            break;
          }
  }
  if (g.fx.blockAt && g.fx.blockAt != G.seenBlock) {
    G.seenBlock = g.fx.blockAt;
    klSpawnParts(KL_SW / 2, KL_SY0 + KL_SH * 0.55f, 18, rgbn(160, 210, 255), rgbn(255, 255, 255), 6.5f, false, 2);
  }
}

// Bir kare: oyun durumundan çizilebilirler, değişenler, aktarım. frozen: üstte yazı var, sahne dokunulmaz.
static void klFrame(const KlGame& g, bool frozen) {
  KlGfx& G = *KG;
  uint32_t t0 = micros();
  G.frame++;
  G.pixels = 0;
  if (!frozen) {
    klFxFromGame(g);
    klStepParts();
  }
  klBuild(g, frozen);
  int clipY = toastUntil ? 176 : SCR_H;
  if (frozen && !G.full) {
    G.lastUs = micros() - t0;
    return;
  }
  G.dirtyN = 0;
  if (!G.full) {
    for (int i = 0; i < G.drN; i++) {
      const KlDraw& c = G.dr[i];
      int p = -1;
      for (int j = 0; j < G.prevN; j++)
        if (G.prev[j].key == c.key) {
          p = j;
          break;
        }
      if (p < 0) klDirty(c.r);
      else {
        const KlPrev& q = G.prev[p];
        if (q.sig != c.sig || memcmp(&q.r, &c.r, sizeof(KlRect))) klDirty(klUnion(q.r, c.r));
        G.prev[p].key = 0xFFFF;  // eşleşti
      }
    }
    for (int j = 0; j < G.prevN; j++)
      if (G.prev[j].key != 0xFFFF) klDirty(G.prev[j].r);
    klMerge();
  }
  if (G.full) {
    G.dirtyN = 1;
    G.dirty[0] = KlRect{0, (int16_t)KL_SY0, (int16_t)KL_SW, (int16_t)SCR_H};
    G.full = false;
  }
  tft.startWrite();
  for (int i = 0; i < G.dirtyN; i++) klRenderRect(g, G.dirty[i], clipY);
  tft.endWrite();
  G.prevN = G.drN;
  for (int i = 0; i < G.drN; i++) G.prev[i] = KlPrev{G.dr[i].key, G.dr[i].r, G.dr[i].sig};
  G.lastUs = micros() - t0;
}
