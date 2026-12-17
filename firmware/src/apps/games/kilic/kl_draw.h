#pragma once
// Gölge Kılıcı · çizici. Tam ekran ara belleği yok (PSRAM yok): her karede yalnız değişen dikdörtgenler
// satır satır yeniden hesaplanır (arka plan + görseller) ve 8 satırlık bantlar hâlinde ekrana gider.
// Koridor her pikselde hesaplanır; bölgeye göre desen ve renk değişir (meşaleli zindan, lanetli orman, buz
// mağarası, volkan). Işık 4×4 bloklu bir haritadan (meşaleler + uzaklık karanlığı) ara değerlenir, Bayer
// titreşimiyle 32 tona iner; uzaklık sisi aynı tabloda dört kademe (titreşimle yumuşak). Düşmanlar her karede
// kendi paletini alır: ışık, sis, bölge tonu ve üç yan gölge (silindir gibi: bir yanı aydınlık, öbürü koyu);
// kenarları arka planla yarı yarıya karışır (keskin değil). Menzile giren düşmanda meşaleler parlar ve
// düşmanın gözleri kızıl yanar. Renkler ekranın bayt sırasında tutulur (aktarımda çevirme yok).
#include <math.h>
#include "kl_art2.h"
#include "kl_game.h"

static const int KL_HUD = 20, KL_SY0 = KL_HUD, KL_SH = SCR_H - KL_HUD, KL_SW = SCR_W;
static const int KL_HY = KL_SY0 + 98;  // ufuk
static const float KL_FOC = 118.0f, KL_WALLX = 1.7f, KL_CEILH = 2.5f, KL_EYE = 1.0f;
static const int KL_LMW = KL_SW / 4 + 2, KL_LMH = KL_SH / 4 + 2;
static const int KL_BAND = 8;
static const int KL_MAXDR = 48;
static const int KL_PPAL = 28;  // karenin palet havuzu (düşman, şövalye, kalkan)
static const float KL_TORCH_D[2] = {3.2f, 6.6f};
static const int KL_MAXDIRTY = 64;
#include "kl_arm.h"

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

// Malzemeler bölgeye göre anlam değiştirir: duvar | duvar ikincil (harç, yaprak, çatlak, lav) | zemin | zemin
// ikincil | tavan | tavan ikincil
enum KlMat : uint8_t { KM_WALL, KM_MORTAR, KM_FLOOR, KM_JOINT, KM_CEIL, KM_BEAM, KM_NMAT };
enum KlDk : uint8_t { DK_FOE, DK_KNIGHT, DK_SHFALL, DK_FLAME, DK_HALO, DK_PART, DK_SLASH, DK_BORDER, DK_ARM, DK_RING,
                      DK_CHAIN };

struct KlDraw {  // bir çizilebilir: bu karede nerede, neye benziyor
  uint8_t kind;
  uint16_t key;  // kalıcı kimlik (önceki kareyle eşleşme)
  KlRect r;      // ekrandaki kaplama (ok dahil)
  float depth;   // uzaktan yakına çizilir
  uint32_t sig;  // görünüm imzası: değişirse yeniden çizilir
  // görsel
  uint8_t spr;
  int16_t sx, sy, sw, sh;  // görselin hedef dikdörtgeni
  const uint16_t* pal;     // tek palet ya da üç yan gölgeli (3 × 16)
  bool pal3;
  uint8_t dissolve;  // 0 tam, 16 yok (Bayer eşiği)
  int8_t lean;       // yürürken yalpalama (tepede piksel kayma)
  int8_t lside;      // ışık hangi yandan (1 sol, -1 sağ)
  float warp;        // yana dönüş: yanlardaki düşmanın oyuncuya bakan yarısı geniş
  float cx, hw;      // gövdenin görseldeki ortası ve yarı eni (0..1)
  uint16_t rim;      // seçkin: mor kenar (0 yok)
  // ok (DK_FOE) ya da kombo okları (DK_KNIGHT)
  int8_t adir;
  int16_t ax, ay, asz;
  uint16_t acol;
  // kalkan (ork, muhafız)
  bool shield;
  uint8_t hspr;
  int16_t hx, hy, hw2, hh;
  const uint16_t* hpal;
  bool hpal3;
  uint16_t col;  // kenar/çizgi rengi
  // yerdeki gölge (elips)
  int16_t gx, gy, grx, gry;
  // gözler (menzilde kızıl yanar)
  uint8_t eyeA;  // 0 yok, parlaklık /16
  float ex[2], ey[2], er;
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
  uint8_t rowFog[KL_SH], colFog[KL_SW];  // sis kademesi × 16 (0..48)
  uint16_t lut[KM_NMAT][4][32];      // malzeme × sis × ton → renk (ekran bayt sırası)
  uint16_t ppal[KL_PPAL][3][16];     // bu karenin düşman paletleri (koyu yan, orta, aydınlık yan)
  uint8_t pN;
  uint8_t svLut[32];                 // yan gölge: gövde ortasına uzaklık → kademe × 16
  uint16_t white[16];                // vuruş parlaması
  uint16_t fpal[4][16];              // meşale tutacağı ve üç alev (bölge rengiyle)
  uint16_t torchC, fogC;             // bölgenin meşale ve sis rengi (ekran bayt sırası değil)
  uint8_t region;
  uint8_t tone[256];  // ton eğrisi (klToneT bunu gösterir)
  uint8_t toneLv;
  uint16_t band[KL_SW * KL_BAND];
  int16_t rowL[KL_LMW];              // bu satırın dikey ara değerli ışığı
  KlDraw dr[KL_MAXDR];
  uint8_t drN, order[KL_MAXDR];
  KlPrev prev[KL_MAXDR];
  uint8_t prevN;
  KlRect dirty[KL_MAXDIRTY];
  uint8_t dirtyN;
  KlArm* arm;         // ekrandaki kol ve kılıç (ayrı küçük blok; kendi kirli bantlarıyla)
  int16_t shx, shy;   // ekran sarsıntısı (piksel)
  int16_t clipTop, clipBot;  // sinematik şeritler: sahne bu satırların arasına çizilir
  KlPart part[64];
  uint8_t partN;
  bool full;          // sonraki karede bütün sahne
  bool flare;         // menzilde düşman var: meşaleler parlıyor
  uint32_t frame;
  uint32_t lastUs, pixels;  // son karenin süresi ve aktarılan piksel
  // kalkanı düşen orklar ve muhafızlar: düşen kalkan çizimi
  struct ShFall {
    float x, d;
    uint32_t at;
    bool on;
    uint8_t spr;
  } shf[4];
  float chain[7][2];  // zincir şimşeğin kırık çizgisi (ekran)
  uint8_t shDown[32];  // kalkanı düşmüş düşmanlar (kimlik biti): düşen kalkan bir kez çizilir
  uint32_t seenSlash, seenHurt, seenBlock, seenMiss, seenWhirl, seenRing, seenSlam, seenFreeze, seenGold;
};
static KlGfx* KG = nullptr;

static inline uint16_t klSwap(uint16_t c) { return (uint16_t)(c << 8 | c >> 8); }
static inline uint16_t kl565(float r, float g, float b) { return klSwap(klaRgbT(r, g, b)); }  // ton eğrisinden geçer
static inline void klRgb(uint16_t c, float& r, float& g, float& b) {  // RGB565 (çevrilmemiş) → 0..255
  r = ((c >> 11) & 31) * (255 / 31.0f), g = ((c >> 5) & 63) * (255 / 63.0f), b = (c & 31) * (255 / 31.0f);
}
static const uint8_t KL_BAYER[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

// ---------------------------------------------------------------------------
// Bölgeler: malzeme renkleri, meşale ışığı, sis
// ---------------------------------------------------------------------------
struct KlLook {
  uint8_t m[KM_NMAT][3];
  uint8_t emis;      // kendi ışığı olan malzemeler (lav): bit = KlMat
  uint8_t torch[3];  // meşale ışığının rengi
  uint8_t fog[3];
  float fogK, fogMax;
  uint8_t tint[3];   // düşmanlara hafif bölge tonu
  float tintW;
  uint8_t knight[3];  // şövalyenin bölge rengi
  float knightW;
};
static const KlLook KL_LOOK[KR_N] = {
    // meşaleli zindan: sıcak, kızıl kahve taş; dumanlı karanlık
    {{{112, 74, 58}, {34, 22, 20}, {88, 68, 56}, {30, 22, 20}, {54, 40, 36}, {96, 62, 38}},
     0, {255, 168, 78}, {16, 8, 8}, 0.07f, 0.80f, {255, 210, 170}, 0.06f, {0, 0, 0}, 0},
    // sisli lanetli orman: ağaç gövdeleri, yaprak, yosun; yeşil-mor sis, yeşil ruh ışıkları
    {{{92, 64, 46}, {38, 78, 50}, {64, 88, 46}, {32, 44, 26}, {32, 62, 44}, {84, 50, 96}},
     0, {150, 255, 150}, {22, 20, 34}, 0.17f, 0.80f, {150, 235, 170}, 0.16f, {90, 210, 110}, 0.40f},
    // buz mağarası: camgöbeği bloklar, sarkıtlar; soluk mavi sis, mavi alev
    {{{60, 92, 122}, {22, 40, 68}, {72, 104, 132}, {36, 60, 90}, {44, 72, 104}, {92, 128, 160}},
     0, {170, 220, 255}, {14, 24, 40}, 0.11f, 0.74f, {170, 210, 255}, 0.18f, {150, 210, 255}, 0.42f},
    // volkan: kara bazalt, aralarda akan lav; kızıl pus
    {{{70, 50, 50}, {230, 96, 20}, {76, 54, 48}, {210, 74, 12}, {46, 32, 32}, {120, 40, 22}},
     (1 << KM_MORTAR) | (1 << KM_JOINT), {255, 134, 52}, {40, 10, 6}, 0.09f, 0.80f, {255, 150, 110}, 0.15f,
     {255, 110, 40}, 0.40f},
};
static const char* const KL_KNIGHT_NAME[KR_N] = {"KARA ŞÖVALYE", "ORMAN BEKÇİSİ", "BUZ DEVİ", "KOR LORDU"};
static const char* const KL_REGION_NAME[KR_N] = {"Meşaleli Zindan", "Lanetli Orman", "Buz Mağarası", "Volkan"};

static inline float klFogF(uint8_t rg, float d) { return 1.0f - expf(-KL_LOOK[rg].fogK * fmaxf(0, d - 1.0f)); }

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

// Bölgenin tabloları: malzeme × sis × ışık, meşale alevi, sis kademeleri
static void klSetRegion(uint8_t rg) {
  KlGfx& G = *KG;
  if (rg >= KR_N) rg = 0;
  G.region = rg;
  const KlLook& L = KL_LOOK[rg];
  for (int m = 0; m < KM_NMAT; m++)
    for (int f = 0; f < 4; f++)
      for (int l = 0; l < 32; l++) {
        float t = l / 31.0f, k = fminf(1.0f, t * 1.55f);
        float M0 = L.m[m][0], M1 = L.m[m][1], M2 = L.m[m][2];
        float r, g, b;
        if (L.emis & (1 << m)) {  // lav: ışıktan bağımsız parlar
          float e = 0.72f + 0.28f * t;
          r = M0 * e, g = M1 * e, b = M2 * e;
        } else {
          r = M0 * k * 0.88f, g = M1 * k * 0.92f, b = M2 * k * 1.02f;
          if (t > 0.55f) {  // meşale ışığı: bölgenin renginde
            float w = (t - 0.55f) / 0.45f;
            r += (L.torch[0] - r) * w * 0.55f * (M0 / 120.0f) + 60 * w * L.torch[0] / 255.0f;
            g += (L.torch[1] - g) * w * 0.45f * (M1 / 120.0f) + 34 * w * L.torch[1] / 255.0f;
            b += (L.torch[2] - b) * w * 0.30f * (M2 / 120.0f) + 20 * w * L.torch[2] / 255.0f;
          }
        }
        float fa = L.fogMax * f / 3.0f;
        r += (L.fog[0] - r) * fa, g += (L.fog[1] - g) * fa, b += (L.fog[2] - b) * fa;
        G.lut[m][f][l] = kl565(r, g, b);
      }
  for (int y = 0; y < KL_SH; y++) G.rowFog[y] = (uint8_t)fminf(48, klFogF(rg, G.rowD[y]) * 48.0f);
  for (int x = 0; x < KL_SW; x++) G.colFog[x] = (uint8_t)fminf(48, klFogF(rg, G.colD[x]) * 48.0f);
  // meşale: tutacak aynı; alev bölgenin renginde (orman yeşil ruh ışığı, buz mavi, volkan kızıl)
  static const uint8_t FP[4] = {KS_SCONCE, KS_FLAME0, KS_FLAME1, KS_FLAME2};
  for (int k = 0; k < 4; k++)
    for (int i = 0; i < 16; i++) {
      uint16_t c = KL_SPR[FP[k]].pal[i];
      if (k == 0 || rg == KR_DUNGEON) {
        G.fpal[k][i] = klSwap(c);
        continue;
      }
      float r, g, b;
      klRgb(c, r, g, b);
      if (rg == KR_FOREST) G.fpal[k][i] = kl565(g * 0.55f, r, b * 0.7f + g * 0.25f);
      else if (rg == KR_ICE) G.fpal[k][i] = kl565(b * 0.8f + g * 0.2f, g * 0.95f, r);
      else G.fpal[k][i] = kl565(r, g * 0.7f, b * 0.5f);
    }
  G.torchC = rgbn(L.torch[0], L.torch[1], L.torch[2]);
  G.fogC = rgbn(L.fog[0], L.fog[1], L.fog[2]);
  G.full = true;
}

// Ton: 0 Koyu, 1 Orta, 2 Açık (varsayılan; çizimin kendi renkleri). Değişince bölge tabloları ve kolun paletleri
// yeniden kurulur. Kıvılcım, alev, ışıltı gibi parlak efektler eğriden geçmez.
static const char* const KL_TONE_NAME[3] = {"Koyu", "Orta", "Açık"};
static void klSetTone(uint8_t lv) {
  KlGfx& G = *KG;
  static const float GAM[3] = {1.8f, 1.4f, 1.0f};
  if (lv > 2) lv = 0;
  G.toneLv = lv;
  for (int i = 0; i < 256; i++) G.tone[i] = (uint8_t)(255.0f * powf(i / 255.0f, GAM[lv]) + 0.5f);
  klToneT = G.tone;
  if (G.arm) G.arm->lutFx = 0xFFFF;
  klSetRegion(G.region);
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
  // yan gölge: silindir yüzeyi, ışık sol önden (gövde ortasında orta, sol yanda aydınlık, sağ kenarda koyu)
  for (int i = 0; i < 32; i++) {
    float rel = i / 12.8f - 1.25f, nz = sqrtf(fmaxf(0, 1 - rel * rel));
    float dif = fmaxf(0, -0.55f * rel + 0.835f * nz);
    G.svLut[i] = (uint8_t)fmaxf(0, fminf(40, (dif * 2.0f - 0.15f) * 16));
  }
  for (int i = 0; i < 16; i++) G.white[i] = klSwap(rgbn(255, 250, 235));
  G.clipTop = KL_SY0;
  G.clipBot = SCR_H;
  G.prevN = 0;
  G.partN = 0;
  G.flare = false;
  memset(G.shf, 0, sizeof G.shf);
  memset(G.shDown, 0, sizeof G.shDown);
  G.region = 0;
  klSetTone(G.toneLv);
}

// Bu karenin paleti: görselin kendi renkleri × ışık, bölge tonu, sis; üç yan (koyu, orta, aydınlık).
// tint: özel boya (şövalyenin bölge rengi, buz); 0 ağırlık yok.
static const uint16_t* klPal(const uint16_t* src, float gain, float fogA, const uint8_t* tint, float tw,
                             const uint8_t* tint2 = nullptr, float tw2 = 0) {
  KlGfx& G = *KG;
  uint8_t slot = G.pN < KL_PPAL ? G.pN++ : KL_PPAL - 1;
  const KlLook& L = KL_LOOK[G.region];
  static const float SIDE[3] = {0.58f, 0.94f, 1.24f};
  for (int i = 0; i < 16; i++) {
    float r, g, b;
    klRgb(src[i], r, g, b);
    float lum = (0.3f * r + 0.59f * g + 0.11f * b) / 255.0f;
    if (tw > 0) {
      r += (lum * tint[0] * 1.25f - r) * tw, g += (lum * tint[1] * 1.25f - g) * tw, b += (lum * tint[2] * 1.25f - b) * tw;
    }
    if (tw2 > 0) {
      r += (lum * tint2[0] * 1.3f - r) * tw2, g += (lum * tint2[1] * 1.3f - g) * tw2, b += (lum * tint2[2] * 1.3f - b) * tw2;
    }
    for (int s = 0; s < 3; s++) {
      float k = gain * SIDE[s];
      float R = r * k, Gg = g * k, B = b * k;
      if (s == 2) R += L.torch[0] * 0.10f * gain, Gg += L.torch[1] * 0.07f * gain, B += L.torch[2] * 0.04f * gain;
      R += (L.fog[0] - R) * fogA, Gg += (L.fog[1] - Gg) * fogA, B += (L.fog[2] - B) * fogA;
      G.ppal[slot][s][i] = kl565(R, Gg, B);
    }
  }
  return &G.ppal[slot][0][0];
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
static inline uint16_t klShadePix(uint8_t mat, int L, int tex, uint8_t bay, int fq) {
  int lv = (L + tex * 16 + bay * 8) >> 7;  // ton = ışık/8 → 0..31
  if (lv < 0) lv = 0;
  if (lv > 31) lv = 31;
  int f = (fq + 15 - bay) >> 4;  // sis kademesi (titreşimli)
  if (f > 3) f = 3;
  return KG->lut[mat][f][lv];
}
static void klWallSeg(int y, int dy, int a, int b, int x0, uint16_t* out) {
  KlGfx& G = *KG;
  const uint8_t* bay = KL_BAYER[y & 3];
  const float fdy = (float)dy, kInv = 1.0f / KL_FOC;
  const uint8_t rg = G.region;
  for (int x = a; x < b; x++) {
    float wd = G.colD[x];
    float h = KL_EYE - fdy * wd * kInv;  // yükseklik (m)
    float jw = 0.012f * wd;              // uzakta derz kalınlaşır (kaybolmasın)
    uint8_t mat;
    int tex = 0;
    switch (rg) {
      default: {  // zindan: tuğla, alt kenarı gölgeli
        float hv = h * (1.0f / 0.36f);
        int br = (int)(hv + 64.0f) - 64;
        float fv = hv - br, uu = wd * (1.0f / 0.7f) + (br & 1) * 0.5f;
        int bc = (int)uu;
        float fu = uu - bc;
        if (fv < 0.07f + jw || fu < 0.05f + jw) mat = KM_MORTAR;
        else {
          mat = KM_WALL;
          uint32_t hs = klHash(br, bc);
          tex = (int)(hs % 48) - 24;
          if (fv > 0.86f) tex -= 30;
          if ((hs >> 8) % 11 == 0 && fv < 0.4f) tex -= 22;  // is lekesi
        }
        break;
      }
      case KR_FOREST: {  // ağaç gövdeleri ve aralarında yapraklar
        float uu = wd * (1.0f / 1.15f);
        int bc = (int)uu;
        float fu = uu - bc;
        uint32_t hs = klHash(bc, 7);
        float tw = 0.34f + (hs % 22) / 100.0f;
        if (fu < tw && h < 2.1f + (hs >> 8) % 30 / 100.0f) {
          mat = KM_WALL;
          int st = (int)(fu * 26.0f);
          tex = (st & 1) ? -12 : 6;
          tex += (int)(klHash(bc * 3 + st, (int)(h * 5)) % 18) - 9;
          if (fu < 0.03f + jw || fu > tw - 0.05f - jw) tex -= 28;  // gövdenin kenarı yuvarlak gölge
        } else {
          mat = KM_MORTAR;
          tex = (int)(klHash((int)(uu * 6), (int)(h * 6)) % 60) - 30;
          if (h < 0.3f) tex -= 18;
        }
        break;
      }
      case KR_ICE: {  // büyük buz blokları, ince çatlaklar, çapraz parıltı
        float hv = h * (1.0f / 0.62f);
        int br = (int)(hv + 64.0f) - 64;
        float fv = hv - br, uu = wd * (1.0f / 1.05f) + (br & 1) * 0.37f;
        int bc = (int)uu;
        float fu = uu - bc;
        if (fv < 0.04f + jw * 0.7f || fu < 0.03f + jw * 0.7f) mat = KM_MORTAR;
        else {
          mat = KM_WALL;
          tex = (int)(klHash(br, bc) % 36) - 18;
          if ((((int)((fu + fv) * 5.0f)) & 3) == 0) tex += 16;
          if (fv > 0.9f) tex -= 20;
        }
        break;
      }
      case KR_VOLCANO: {  // bazalt, aralarda akan lav
        float hv = h * (1.0f / 0.45f);
        int br = (int)(hv + 64.0f) - 64;
        float uu = wd * (1.0f / 0.8f) + (klHash(br, 3) % 100) / 100.0f;
        int bc = (int)uu;
        float fv = hv - br, fu = uu - bc;
        if (fv < 0.06f + jw || fu < 0.04f + jw) {
          // derzlerin yalnız bir kısmında lav akar (her yerde olunca ızgara gibi duruyordu); kalanı kara yarık
          bool lava = fv < 0.06f + jw ? klHash(br * 7 + 3, bc) % 3 == 0 : klHash(bc * 9 + 1, br) % 4 == 0;
          mat = lava ? KM_MORTAR : KM_WALL;
          tex = lava ? (int)(klHash(bc, br * 5 + (int)(fu * 9)) % 24) - 12 : -52;
        } else {
          mat = KM_WALL;
          tex = (int)(klHash(br, bc) % 60) - 30;
          if (fv > 0.84f) tex -= 26;
        }
        break;
      }
    }
    out[x - x0] = klShadePix(mat, klLightAt(G.rowL, x), tex, bay[x & 3], G.colFog[x]);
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
    const int fq = G.rowFog[ry];
    const uint8_t rg = G.region;
    float du = rd * (1.0f / KL_FOC);  // bir piksel = du metre (yanal)
    float dx0 = (float)(xa - KL_SW / 2) + 0.5f;
    if (dy > 0) {  // zemin
      float jw = 0.045f * rd;
      if (rg == KR_FOREST) {  // yosun ve toprak: derzsiz, lekeli
        float v = rd * 2.2f;
        int vr = (int)v;
        float uu = dx0 * du * 2.2f + 1000.0f, step = du * 2.2f;
        for (int x = xa; x < xb; x++, uu += step) {
          uint32_t hs = klHash((int)uu, vr);
          uint8_t mat = (hs % 9 == 0) ? KM_JOINT : KM_FLOOR;
          out[x - x0] = klShadePix(mat, klLightAt(G.rowL, x), (int)((hs >> 4) % 44) - 22, bay[x & 3], fq);
        }
      } else {
        float sz = rg == KR_ICE ? 1.4f : rg == KR_VOLCANO ? 0.9f : 0.8f;
        float jwk = rg == KR_ICE ? 0.5f : rg == KR_VOLCANO ? 1.5f : 1.0f;
        float v = rd / sz;
        int vr = (int)v;
        float fv = v - vr, jj = jw * jwk / sz;
        bool jointRow = fv < jj * 0.9f;
        float off = rg == KR_VOLCANO ? (klHash(vr, 11) % 100) / 100.0f : (vr & 1) * 0.5f;
        float uu = dx0 * du / sz + off + 1000.0f, step = du / sz;
        for (int x = xa; x < xb; x++, uu += step) {
          int ur = (int)uu;
          float fu = uu - ur;
          uint8_t mat;
          int tex = 0;
          if (jointRow || fu < jj) {
            mat = KM_JOINT;
            if (rg == KR_VOLCANO && klHash(jointRow ? vr * 5 + 2 : ur * 5 + 4, jointRow ? 21 : vr) % 3) mat = KM_FLOOR, tex = -48;  // lav seyrek
          } else {
            mat = KM_FLOOR;
            tex = (int)(klHash(ur, vr) & 31) - 16;
            if (rg == KR_ICE && (((int)((fu + fv) * 4.0f)) & 3) == 0) tex += 14;  // buzun parıltısı
          }
          out[x - x0] = klShadePix(mat, klLightAt(G.rowL, x), tex, bay[x & 3], fq);
        }
      }
    } else {  // tavan
      float pu0 = dx0 * du;
      if (rg == KR_FOREST) {  // yaprak örtüsü, mor dallar
        float v = rd * 3.0f;
        int vr = (int)v;
        bool branch = v - vr < 0.1f && (klHash(vr, 5) & 1);
        float uu = pu0 * 3.0f + 1000.0f, step = du * 3.0f;
        for (int x = xa; x < xb; x++, uu += step) {
          uint8_t mat = branch ? KM_BEAM : KM_CEIL;
          int tex = (int)(klHash((int)uu, vr) % 64) - 32;
          out[x - x0] = klShadePix(mat, klLightAt(G.rowL, x), tex, bay[x & 3], fq);
        }
      } else if (rg == KR_ICE) {  // sarkıtlar: uzunlamasına parlak şeritler
        float uu = pu0 / 0.3f + 1000.0f, step = du / 0.3f;
        int vr = (int)(rd * 2.0f);
        for (int x = xa; x < xb; x++, uu += step) {
          int ur = (int)uu;
          bool ic = uu - ur < 0.24f + (klHash(ur, 1) % 20) / 100.0f;
          int tex = (int)(klHash(ur, vr) % 30) - 15;
          out[x - x0] = klShadePix(ic ? KM_BEAM : KM_CEIL, klLightAt(G.rowL, x), tex, bay[x & 3], fq);
        }
      } else if (rg == KR_VOLCANO) {  // kaya, kızıl damarlar
        float v = rd * 1.6f;
        int vr = (int)v;
        float uu = pu0 * 1.6f + 1000.0f, step = du * 1.6f;
        for (int x = xa; x < xb; x++, uu += step) {
          int ur = (int)uu;
          uint32_t hs = klHash(ur, vr);
          uint8_t mat = (uu - ur < 0.06f && (hs & 3) == 0) ? KM_BEAM : KM_CEIL;
          out[x - x0] = klShadePix(mat, klLightAt(G.rowL, x), (int)((hs >> 3) % 48) - 24, bay[x & 3], fq);
        }
      } else {  // zindan: kirişler ve tahta çizgileri
        float v = rd / 1.2f;
        bool beam = v - (int)v < 0.16f;
        float pu = pu0 / 0.42f + 1000.0f, step = du / 0.42f, pl = 0.05f * rd;
        for (int x = xa; x < xb; x++, pu += step) {
          uint8_t mat = beam ? KM_BEAM : KM_CEIL;
          int tex = (!beam && pu - (int)pu < pl) ? -40 : 0;
          out[x - x0] = klShadePix(mat, klLightAt(G.rowL, x), tex, bay[x & 3], fq);
        }
      }
    }
  }
  klWallSeg(y, dy, xb, x1, x0, out);
}

// ---------------------------------------------------------------------------
// Görsel satırı (ölçekli, yakın komşu): 4 bit dizin, 0 saydam. Üç yan gölge (pal3), yana dönüş (warp:
// sütun eşlemesi eğilir), yalpalama, kenar yumuşatma (silüetin en dış pikseli arka planla karışır).
// ---------------------------------------------------------------------------
struct KlSprA {
  const KlSprite* sp;
  int dx, dy, dw, dh;
  const uint16_t* pal;
  bool pal3;
  uint8_t dissolve;
  int lean;
  float warp, cx, hw;
  int8_t lside;
  uint16_t rim;
  bool aa;
};
static inline uint8_t klPx(const KlSprite& sp, const uint8_t* row, int i) {
  if (!row || i < 0 || i >= sp.w) return 0;
  uint8_t v = row[i >> 1];
  return (i & 1) ? (v & 15) : (v >> 4);
}
static void klSprRow(const KlSprA& s, int y, int x0, int x1, uint16_t* out) {
  if (y < s.dy || y >= s.dy + s.dh || s.dw <= 0) return;
  const KlSprite& sp = *s.sp;
  int ry = y - s.dy;
  int srow = (int)(((int32_t)ry * sp.h) / s.dh);
  if (srow >= sp.h) srow = sp.h - 1;
  bool firstRow = ry == 0 || (int)(((int32_t)(ry - 1) * sp.h) / s.dh) != srow;
  bool lastRow = ry == s.dh - 1 || (int)(((int32_t)(ry + 1) * sp.h) / s.dh) != srow;
  int stride = (sp.w + 1) >> 1;
  const uint8_t* src = sp.px + srow * stride;
  const uint8_t* up = srow > 0 ? src - stride : nullptr;
  const uint8_t* dn = srow + 1 < sp.h ? src + stride : nullptr;
  int dx = s.dx + (s.lean ? s.lean * (s.dh - ry) / s.dh : 0);
  int a = std::max(x0, dx), b = std::min(x1, dx + s.dw);
  if (a >= b) return;
  const float inv = 1.0f / s.dw, w = s.warp;
  auto col = [&](int x) -> int {
    if (x < dx || x >= dx + s.dw) return -1;
    float t = (x - dx + 0.5f) * inv;
    if (w != 0) t += w * t * (1 - t);
    int ix = (int)(t * sp.w);
    return ix < 0 ? 0 : ix >= sp.w ? sp.w - 1 : ix;
  };
  const uint8_t* bay = KL_BAYER[y & 3];
  // yan gölge: görsel sütunu → kova (gövde ortasına göre, ışığın yanına göre çevrilmiş)
  const float kb = 12.8f / (s.hw * sp.w), cb = 1.25f * 12.8f - s.cx * 12.8f / s.hw;
  const uint8_t* sv = KG->svLut;
  int ixP = col(a - 1), ix = col(a);
  uint8_t vP = ixP < 0 ? 0 : klPx(sp, src, ixP), v = klPx(sp, src, ix);
  for (int x = a; x < b; x++) {
    int ixN = col(x + 1);
    uint8_t vN = ixN < 0 ? 0 : klPx(sp, src, ixN);
    if (v && !(s.dissolve && bay[x & 3] < s.dissolve)) {
      uint16_t c;
      if (s.rim && (!klPx(sp, src, ix - 1) || !klPx(sp, src, ix + 1) || !klPx(sp, up, ix) || !klPx(sp, dn, ix)))
        c = s.rim;
      else if (s.pal3) {
        float rel = (ix + 0.5f) * kb + cb;
        if (s.lside < 0) rel = 2 * 1.25f * 12.8f - rel;
        int bk = (int)rel;
        bk = bk < 0 ? 0 : bk > 31 ? 31 : bk;
        int si = (sv[bk] + bay[x & 3]) >> 4;
        c = s.pal[(si > 2 ? 2 : si) * 16 + v];
      } else
        c = s.pal[v];
      bool edge = s.aa && (!vP || !vN || (firstRow && !klPx(sp, up, ix)) || (lastRow && !klPx(sp, dn, ix)));
      out[x - x0] = edge ? klaMix(out[x - x0], c, 9) : c;
    }
    vP = v, v = vN, ix = ixN;
  }
}
// Yerdeki gölge: arkadakini (zemin ya da uzaktaki düşman) koyulaştıran yumuşak elips
static void klShadowRow(int cx, int cy, int rx, int ry, int y, int x0, int x1, uint16_t* out) {
  if (rx <= 0 || ry <= 0) return;
  float dy = (y + 0.5f - cy) / ry;
  if (dy * dy >= 1) return;
  float h = rx * sqrtf(1 - dy * dy);
  int a = std::max(x0, (int)ceilf(cx - h)), b = std::min(x1, (int)ceilf(cx + h));
  for (int x = a; x < b; x++) {
    float dx = (x + 0.5f - cx) / rx, e = dx * dx + dy * dy;
    uint16_t c = klSwap(out[x - x0]);
    c = e < 0.45f ? (uint16_t)((c >> 1) & 0x7BEF) : (uint16_t)(((c >> 1) & 0x7BEF) + ((c >> 2) & 0x39E7));
    out[x - x0] = klSwap(c);
  }
}
// Işık katma: rengi (çevrilmemiş) k/16 oranında ekle (doyar)
static inline uint16_t klAdd(uint16_t px, uint16_t col, int k) {
  uint16_t p = klSwap(px);
  int r = (p >> 11) + (((col >> 11) * k) >> 4), g = ((p >> 5) & 63) + ((((col >> 5) & 63) * k) >> 4),
      b = (p & 31) + (((col & 31) * k) >> 4);
  return klSwap((uint16_t)((r > 31 ? 31 : r) << 11 | (g > 63 ? 63 : g) << 5 | (b > 31 ? 31 : b)));
}
// Kızıl göz: parlak çekirdek ve çevresinde yumuşak ışıma
static void klEyeRow(const KlDraw& d, int y, int x0, int x1, uint16_t* out) {
  if (!d.eyeA) return;
  float yc = y + 0.5f, r = d.er, R = r * 2.8f;
  static const uint16_t RED = rgbn(255, 40, 24);
  uint16_t hot = klSwap(rgbn(255, 236, 190)), core = klSwap(rgbn(255, 70, 40));
  for (int e = 0; e < 2; e++) {
    float dy = yc - d.ey[e];
    if (fabsf(dy) >= R) continue;
    float h = sqrtf(R * R - dy * dy);
    int a = std::max(x0, (int)ceilf(d.ex[e] - h - 0.5f)), b = std::min(x1, (int)ceilf(d.ex[e] + h - 0.5f));
    for (int x = a; x < b; x++) {
      float dx = x + 0.5f - d.ex[e], rr = dx * dx + dy * dy;
      if (rr < r * r) out[x - x0] = rr < r * r * 0.3f ? hot : core;
      else {
        float k = 1 - sqrtf(rr) / R;
        out[x - x0] = klAdd(out[x - x0], RED, (int)(k * k * d.eyeA * 1.4f));
      }
    }
  }
}
// Meşale ışıması (menzilde düşman varken): sıcak, yumuşak, katmalı
static void klHaloRow(const KlDraw& d, int y, int x0, int x1, uint16_t* out) {
  float cx = d.hx + 0.5f, cy = d.hy + 0.5f, R = d.hw2;
  float dy = y + 0.5f - cy;
  if (fabsf(dy) >= R) return;
  float h = sqrtf(R * R - dy * dy), iR2 = 1.0f / (R * R);
  int a = std::max(x0, (int)ceilf(cx - h - 0.5f)), b = std::min(x1, (int)ceilf(cx + h - 0.5f));
  for (int x = a; x < b; x++) {
    float dx = x + 0.5f - cx, k = 1 - (dx * dx + dy * dy) * iR2;
    out[x - x0] = klAdd(out[x - x0], d.col, (int)(k * k * 9));
  }
}
// Ok: yukarı ok görselini yöne göre döndürerek (ana yönler: kaynak koordinat takası; çaprazlar: 45° döndürme).
// Daireler (şövalye kombosunda): halka ve ucunda ok başı.
static void klCircArrowRow(bool cw, int ax, int ay, int sz, uint16_t fill, int y, int x0, int x1, uint16_t* out) {
  float c = sz * 0.5f, R = sz * 0.40f, w = std::max(1.6f, sz * 0.11f), dy = y + 0.5f - ay - c;
  uint16_t ol = klSwap(rgbn(10, 8, 12)), f = klSwap(fill);
  int a = std::max(x0, ax), b = std::min(x1, ax + sz);
  for (int x = a; x < b; x++) {
    float dx = x + 0.5f - ax - c, r = sqrtf(dx * dx + dy * dy);
    float ang = atan2f(dx, -dy);  // 0 tepe, saat yönünde artar
    if (!cw) ang = -ang;
    if (ang < 0) ang += 6.2832f;
    // halka: tepeden 40° sonra başlar, 330°'de biter; ok başı 330°'den 20° ileri
    bool ring = ang > 0.7f && ang < 5.76f && fabsf(r - R) < w;
    float hd = ang - 5.76f;
    bool head = hd >= 0 && hd < 0.42f && fabsf(r - R) < w * 2.3f * (1 - hd / 0.42f);
    bool edge = !ring && !head && ((ang > 0.62f && ang < 5.8f && fabsf(r - R) < w + 1.1f) ||
                                   (hd >= -0.06f && hd < 0.48f && fabsf(r - R) < w * 2.3f * (1 - hd / 0.48f) + 1.1f));
    if (ring || head) out[x - x0] = f;
    else if (edge) out[x - x0] = ol;
  }
}
static void klArrowRow(int8_t dir, int ax, int ay, int sz, uint16_t fill, int y, int x0, int x1, uint16_t* out) {
  if (y < ay || y >= ay + sz) return;
  if (dir == KD_CW || dir == KD_CCW) {
    klCircArrowRow(dir == KD_CW, ax, ay, sz, fill, y, x0, x1, out);
    return;
  }
  const KlSprite& sp = KL_SPR[KS_ARROW];
  int a = std::max(x0, ax), b = std::min(x1, ax + sz);
  uint16_t ol = klSwap(rgbn(10, 8, 12)), hi = klSwap(mix565(fill, rgbn(255, 255, 255), 0.55f));
  int ry = (y - ay) * sp.h / sz;
  bool diag = dir >= KD_UR && dir <= KD_DL;
  // çapraz: görselin merkezine göre döndür (0,72 ölçekle sığsın); kaynak = R(-açı) · hedef
  static const float CS[4][2] = {{0.7071f, 0.7071f}, {0.7071f, -0.7071f}, {-0.7071f, 0.7071f}, {-0.7071f, -0.7071f}};  // UR UL DR DL: cos, sin (saat yönü açısı)
  float cs = diag ? CS[dir - KD_UR][0] : 0, sn = diag ? CS[dir - KD_UR][1] : 0, sc = sp.w / (sz * 0.74f);
  float dyc = (y + 0.5f - ay - sz * 0.5f) * sc;
  for (int x = a; x < b; x++) {
    int sxp, syp;
    if (diag) {
      float dxc = (x + 0.5f - ax - sz * 0.5f) * sc;
      float fx = dxc * cs + dyc * sn + sp.w * 0.5f, fy = -dxc * sn + dyc * cs + sp.h * 0.5f;
      sxp = (int)floorf(fx), syp = (int)floorf(fy);
      if (sxp < 0 || syp < 0 || sxp >= sp.w || syp >= sp.h) continue;
    } else {
      int rx = (x - ax) * sp.w / sz;
      switch (dir) {  // görsel yukarıyı gösterir
        case KD_UP: sxp = rx, syp = ry; break;
        case KD_DOWN: sxp = sp.w - 1 - rx, syp = sp.h - 1 - ry; break;
        case KD_RIGHT: sxp = ry, syp = sp.h - 1 - rx; break;
        default: sxp = sp.w - 1 - ry, syp = rx; break;  // sol
      }
    }
    uint8_t v = sp.px[syp * ((sp.w + 1) >> 1) + (sxp >> 1)];
    v = (sxp & 1) ? (v & 15) : (v >> 4);
    if (!v) continue;
    out[x - x0] = v == 1 ? ol : v == 3 ? hi : klSwap(fill);
  }
}
// Yerde genişleyen halka (alev halkası, yer sarsıntısı): oyuncunun çevresinde dünya yarıçapı r, kalınlık th
static void klRingRow(const KlDraw& d, int y, int x0, int x1, uint16_t* out) {
  int dy = y - KL_HY;
  if (dy <= 0) return;
  float rd = KG->rowD[y - KL_SY0], r = d.hx / 100.0f, th = d.hy / 100.0f;
  float ro = r + th, ri = r - th;
  if (ro <= rd) return;
  float xo = sqrtf(ro * ro - rd * rd), xi = ri > rd ? sqrtf(ri * ri - rd * rd) : 0;
  float k = KL_FOC / rd;
  bool fire = d.spr == 0;
  uint16_t c1 = klSwap(fire ? rgbn(255, 90, 20) : rgbn(200, 170, 130)), c2 = klSwap(fire ? rgbn(255, 190, 60) : rgbn(250, 245, 230)),
           c3 = klSwap(fire ? rgbn(255, 240, 160) : rgbn(130, 110, 90));
  for (int s = -1; s <= 1; s += 2) {
    float pa = KL_SW / 2 + s * xi * k, pb = KL_SW / 2 + s * xo * k;
    if (pa > pb) std::swap(pa, pb);
    int a = std::max(x0, (int)ceilf(pa - 0.5f)), b = std::min(x1, (int)ceilf(pb - 0.5f));
    for (int x = a; x < b; x++) {
      uint32_t h = klaHash((uint32_t)x * 977u ^ (uint32_t)y * 7919u ^ (KG->frame >> 1) * 104729u);
      if ((h & 15) < d.dissolve) continue;
      out[x - x0] = fire ? ((h >> 4) % 3 == 0 ? c3 : (h >> 6) & 1 ? c2 : c1) : klaMix(out[x - x0], (h >> 4) & 1 ? c2 : c1, (h >> 5) % 3 == 0 ? 6 : 11);
    }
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
static KlDraw& klAddDr(uint8_t kind, uint16_t key, float depth) {
  KlGfx& G = *KG;
  KlDraw& d = G.dr[G.drN < KL_MAXDR ? G.drN++ : KL_MAXDR - 1];
  memset(&d, 0, sizeof d);
  d.kind = kind;
  d.key = key;
  d.depth = depth;
  d.adir = KD_NONE;
  d.lside = 1;
  d.cx = 0.5f, d.hw = 0.4f;
  return d;
}
static inline void klSigMix(uint32_t& s, int v) { s = (s ^ (uint32_t)v) * 16777619u; }
// görselin dünya yüksekliği (gulyabani: 61/64 × 2,35 m; kare kollar yukarıdayken de sığar)
static const float KL_WH[KN_N] = {2.24f, 1.30f, 2.0f, 0.42f, 2.42f * 116.0f / 96.0f, 2.12f, 1.98f, 0.40f};
static const uint8_t KL_FR0[KN_N] = {KS_GHW0, KS_GOB0, KS_ORC0, KS_BAT0, KS_KNIGHT0, KS_GUARD0, KS_ARCH0, KS_BOLT};
static const float KL_GHOUL_CX = 32.0f / 50.0f;  // gulyabani karesinde gövdenin ortası (kırpma 0-50)
static const float KL_CXF[KN_N] = {KL_GHOUL_CX, 0.5f, 0.5f, 0.5f, 0.5f, 0.47f, 0.47f, 0.5f};
static const float KL_HWF[KN_N] = {0.2f, 0.36f, 0.4f, 0.48f, 0.36f, 0.38f, 0.34f, 0.5f};

// Gözlerin ekran konumu (görsel pikseli ×2 tablosundan; yana dönüşün tersiyle)
static void klEyes(KlDraw& d, const KlSprite& sp, uint8_t a) {
  const uint8_t* e = KL_EYES[d.spr];
  if (e[0] == 255 || !a) return;
  d.eyeA = a;
  for (int k = 0; k < 2; k++) {
    float s = (e[k * 2] * 0.5f + 0.5f) / sp.w, t = s;
    if (fabsf(d.warp) > 1e-3f) {  // s = t + w·t·(1-t) çöz
      float w = d.warp, B = 1 + w;
      t = (B - sqrtf(fmaxf(0, B * B - 4 * w * s))) / (2 * w);
    }
    float ys = (e[k * 2 + 1] * 0.5f + 0.5f) / sp.h;
    int ry = (int)(ys * d.sh);
    d.ex[k] = d.sx + t * d.sw + (d.lean ? (float)(d.lean * (d.sh - ry) / d.sh) : 0);
    d.ey[k] = d.sy + ys * d.sh;
  }
  d.er = fmaxf(0.75f, 0.62f * d.sw / sp.w);
}

static void klBuild(const KlGame& g, bool frozen) {
  KlGfx& G = *KG;
  G.drN = 0;
  G.pN = 0;
  uint32_t t = g.gt;
  const uint8_t rg = G.region;
  const KlLook& LK = KL_LOOK[rg];
  // menzilde düşman (ya da saldıran şövalye): meşaleler parlar
  bool flare = false;
  for (const KlFoe& f : g.foe) flare |= g.inRange(f) && f.type != KN_BOLT;
  if (g.kn.on && (g.kn.mode == KM_WINDUP || g.kn.mode == KM_STRIKE)) flare = true;
  if (frozen) flare = G.flare;
  G.flare = flare;
  // meşale alevleri ve ışımaları
  for (int i = 0; i < 4; i++) {
    float td = KL_TORCH_D[i >> 1];
    int side = (i & 1) ? 1 : -1;
    float x = side * (KL_WALLX - 0.12f);
    int cx = klSx(x, td), base = klSy(1.45f, td);
    float sc = KL_FOC / td / 26.0f;  // tutacak 12 px ≈ 0,26 m
    float fs = flare ? 1.35f : 1.0f;
    int sw = std::max(4, (int)(12 * sc * 0.9f)), sh = std::max(5, (int)(14 * sc * 0.9f));
    int fw = std::max(4, (int)(12 * sc * fs)), fh = std::max(6, (int)(18 * sc * fs));
    KlDraw& d = klAddDr(DK_FLAME, (uint16_t)(500 + i), td);
    d.sx = (int16_t)(cx - sw / 2);
    d.sy = (int16_t)base;
    d.sw = (int16_t)sw;
    d.sh = (int16_t)sh;
    d.hx = (int16_t)(cx - fw / 2);
    d.hy = (int16_t)(base - fh + 2);
    d.hw2 = (int16_t)fw;
    d.hh = (int16_t)fh;
    uint32_t fr = frozen ? 0 : (t / (flare ? 70 : 110) + i * 7 + (t / 330) * (i + 1)) % 3;
    d.spr = (uint8_t)(KS_FLAME0 + fr);
    d.sig = fr | (flare ? 8u : 0u) | (uint32_t)rg << 4;
    d.r = klClip(KlRect{(int16_t)std::min(d.sx, d.hx), d.hy, (int16_t)std::max(d.sx + sw, d.hx + fw),
                        (int16_t)(base + sh)});
    if (flare) {  // ışıma: alevin çevresinde, duvarın ve yakındaki her şeyin üstünde
      KlDraw& h = klAddDr(DK_HALO, (uint16_t)(520 + i), td + 0.05f);
      int R = (int)(fh * 1.35f);
      h.hx = (int16_t)cx;
      h.hy = (int16_t)(base - fh / 2);
      h.hw2 = (int16_t)R;
      h.col = G.torchC;
      h.sig = (uint32_t)rg + 1;
      h.r = klClip(KlRect{(int16_t)(cx - R), (int16_t)(h.hy - R), (int16_t)(cx + R + 1), (int16_t)(h.hy + R + 1)});
    }
  }
  // düşmanlar
  for (const KlFoe& f : g.foe) {
    if (!f.used) continue;
    const uint8_t ty = f.type;
    float wh = KL_WH[ty] * (f.elite ? 1.15f : 1.0f);
    float scale = KL_FOC / f.d;
    const KlSprite& sp0 = klSp(KL_FR0[ty]);
    int dh = std::max(3, (int)(wh * scale)), dw = std::max(2, dh * sp0.w / sp0.h);
    if (ty == KN_BAT) dw = std::max(4, (int)(0.62f * scale * (f.elite ? 1.15f : 1.0f))), dh = std::max(3, dw * sp0.h / sp0.w);
    if (ty == KN_BOLT) dw = dh = std::max(5, (int)(0.44f * scale));
    bool air = ty == KN_BAT || ty == KN_BOLT;
    int cx = klSx(f.x, f.d);
    int bot = air ? klSy(f.y, f.d) + dh / 2 : klSy(0, f.d);
    uint8_t fr = 0;
    uint32_t dieT = f.dying ? t - f.dieAt : 0;
    if (ty == KN_BAT) fr = (uint8_t)((uint32_t)(f.ph * 1.6f) & 1);
    else if (ty == KN_SKEL) {
      // Gulyabani: 4 karelik yürüyüş; yaklaşınca kollarını kaldırır, dibe gelince pençe atar; vurulunca
      // irkilir ve yığılır (ölüm kareleri)
      if (f.dying) fr = dieT < 60 ? KS_GHP - KS_GHW0 : (uint8_t)(KS_GHD0 - KS_GHW0 + std::min<uint32_t>(4, (dieT - 60) / 92));
      else if (f.d < KL_REACH + 0.3f) fr = (uint8_t)(KS_GHA1 - KS_GHW0 + ((t / 130) & 1));
      else if (f.d < KL_REACH + 0.85f) fr = KS_GHA0 - KS_GHW0;
      else fr = (uint8_t)((uint32_t)((KL_SPAWN_D - f.d) * 2.6f + f.id) & 3);
    } else if (ty == KN_ARCHER && f.mode == 1 && !f.dying) fr = 2;  // yayı germiş
    else if (ty != KN_BOLT) fr = (uint8_t)((uint32_t)((KL_SPAWN_D - f.d) * 2.2f) & 1);
    int ground = klSy(0, f.d);
    // Yürüyüş: adımda hafif zıplama ve iki yana yalpalama (kağıt gibi kaymasın); goblin zaten zikzaklı
    float walk = (KL_SPAWN_D - f.d) * (ty == KN_ORC || ty == KN_GUARD ? 2.6f : 3.4f) + f.id;
    int lean = 0;
    if (!f.dying && !air) {
      float amp = ty == KN_ORC || ty == KN_GUARD ? 0.035f : ty == KN_GOBLIN ? 0.025f : ty == KN_ARCHER ? 0.02f : 0.015f;
      bot -= (int)(fabsf(sinf(walk)) * amp * scale);
      lean = (int)(sinf(walk) * dw * (ty == KN_GOBLIN ? 0.05f : 0.09f));
    }
    if (f.dying && ty != KN_SKEL) bot += (int)(dieT * dh / 1400);  // çöker (gulyabaninin ölüm kareleri var)
    KlDraw& d = klAddDr(DK_FOE, f.id, f.d);
    d.spr = (uint8_t)(KL_FR0[ty] + fr);
    const KlSprite& sp = klSp(d.spr);
    d.sw = (int16_t)dw;
    d.sh = (int16_t)dh;
    d.cx = KL_CXF[ty];
    d.hw = KL_HWF[ty];
    d.sx = (int16_t)(cx - (int)(dw * d.cx));
    d.sy = (int16_t)(bot - dh);
    d.lean = (int8_t)std::max(-60, std::min(60, lean));
    // yanlardaki düşman oyuncuya döner: yakın yarısı geniş; ışık yakın duvarın meşalelerinden
    d.warp = ty == KN_BOLT ? 0 : fmaxf(-0.3f, fminf(0.3f, -0.9f * f.x / f.d));
    d.warp = roundf(d.warp * 20) / 20;
    d.lside = f.x > 0.25f ? -1 : 1;
    // gölge: ayakların altında (yarasada yerde, uçtuğu yerin altında; uzaklaştıkça küçük ve soluk)
    d.gx = (int16_t)cx;
    d.gy = (int16_t)ground;
    d.grx = (int16_t)(ty == KN_BAT || ty == KN_BOLT ? dw * 0.3f : ty == KN_SKEL ? dw * 0.26f : dw * 0.42f);
    d.gry = (int16_t)std::max(1, (int)(d.grx * (KL_EYE * 0.55f) / (f.d + 0.6f)));
    if (f.dying) d.grx = (int16_t)(d.grx * (1 - std::min<uint32_t>(dieT, 480) / 480.0f));
    uint8_t sh = klShadeAt(f.x, f.d, 1.0f);
    bool flash = !f.dying && t - f.hitAt < 90 && f.hitAt;
    bool inRange = g.inRange(f);
    if (inRange) sh = (uint8_t)std::min(7, sh + 1);  // meşaleler parlıyor
    bool stun = !f.dying && (int32_t)(f.stunUntil - t) > 0;
    bool iced = stun && g.fx.freezeAt && (int32_t)(g.fx.freezeAt - g.fx.slamAt) >= 0;
    float fogA = roundf(klFogF(rg, f.d) * LK.fogMax * 8) / 8;
    static const uint8_t ICE[3] = {150, 215, 255};
    if (flash) d.pal = G.white;
    else {
      float gain = (0.28f + 0.72f * sh / 7.0f) * (ty == KN_SKEL ? 1.5f : 1.0f) * (f.elite ? 1.1f : 1.0f);
      d.pal = klPal(sp.pal, gain, fogA, LK.tint, LK.tintW, ICE, iced ? 0.5f : 0);
      d.pal3 = ty != KN_BOLT;
    }
    if (f.elite && !f.dying) d.rim = klSwap(((t / 160) & 1) ? rgbn(205, 110, 255) : rgbn(150, 70, 230));
    d.dissolve = !f.dying ? 0
                 : ty == KN_SKEL ? (uint8_t)(dieT > 420 ? std::min<uint32_t>(16, (dieT - 420) * 16 / 100 + 1) : 0)
                                 : (uint8_t)std::min<uint32_t>(16, dieT * 16 / 480 + 1);
    // menzildeyken gözler kızıl yanar (titreyen parlaklık)
    if (inRange && !flash) klEyes(d, sp, (uint8_t)(10 + ((t / 90 + f.id) % 3) * 2));
    // ok: menzildeyken altın, değilken soluk; ork kalkanlıyken kızıl aşağı ok
    if (!f.dying) {
      int asz = std::max(11, std::min(30, (int)(scale * 0.24f)));
      if (ty == KN_BOLT) asz = std::max(10, std::min(22, (int)(scale * 0.2f)));
      bool orcSh = ty == KN_ORC && f.shieldUp;
      int8_t dir = orcSh ? (int8_t)KD_DOWN : f.dir;
      uint16_t col = inRange ? rgbn(255, 206, 64) : rgbn(150, 150, 165);
      if (orcSh) col = inRange ? rgbn(255, 90, 60) : rgbn(170, 90, 80);
      if (ty == KN_BOLT) col = inRange ? rgbn(120, 230, 255) : rgbn(110, 150, 175);  // savuştur
      if (ty == KN_GOBLIN && f.flipped && t - f.flipAt < 260 && ((t / 65) & 1)) col = rgbn(255, 255, 255);
      d.adir = dir;
      d.asz = (int16_t)asz;
      d.ax = (int16_t)(cx - asz / 2);
      d.ay = (int16_t)(d.sy - asz - 2);
      d.acol = col;
    }
    if ((ty == KN_ORC || ty == KN_GUARD) && f.shieldUp) {
      d.shield = true;
      d.hspr = ty == KN_ORC ? (uint8_t)KS_ORCSHIELD : (uint8_t)KS_TOWERSHIELD;
      const KlSprite& ss = klSp(d.hspr);
      d.hh = (int16_t)(dh * (ty == KN_ORC ? 0.58f : 0.62f));
      d.hw2 = (int16_t)(d.hh * ss.w / ss.h);
      d.hx = (int16_t)(ty == KN_ORC ? cx - d.hw2 * 0.75f : cx - d.hw2 * 0.5f + dw * 0.06f);
      d.hy = (int16_t)(d.sy + dh * (ty == KN_ORC ? 0.32f : 0.30f));
      if (flash) d.hpal = G.white;
      else {
        float gain = 0.28f + 0.72f * sh / 7.0f;
        d.hpal = klPal(ss.pal, gain, fogA, LK.tint, LK.tintW * 0.5f, ICE, iced ? 0.5f : 0);
        d.hpal3 = true;
      }
    }
    uint32_t s = 2166136261u;
    klSigMix(s, d.spr), klSigMix(s, sh), klSigMix(s, d.dissolve), klSigMix(s, flash), klSigMix(s, d.adir + 1);
    klSigMix(s, d.acol), klSigMix(s, d.shield), klSigMix(s, d.lean), klSigMix(s, d.rim), klSigMix(s, d.eyeA);
    klSigMix(s, (int)(fogA * 8)), klSigMix(s, iced), klSigMix(s, (int)(d.warp * 20)), klSigMix(s, d.lside);
    d.sig = s;
    KlRect r{(int16_t)(d.sx + std::min<int>(0, d.lean)), d.sy, (int16_t)(d.sx + dw + std::max<int>(0, d.lean)), (int16_t)(d.sy + dh)};
    r = klUnion(r, KlRect{(int16_t)(d.gx - d.grx), (int16_t)(d.gy - d.gry), (int16_t)(d.gx + d.grx + 1),
                          (int16_t)(d.gy + d.gry + 1)});
    if (d.adir >= 0) r = klUnion(r, KlRect{d.ax, d.ay, (int16_t)(d.ax + d.asz), (int16_t)(d.ay + d.asz)});
    if (d.shield) r = klUnion(r, KlRect{d.hx, d.hy, (int16_t)(d.hx + d.hw2), (int16_t)(d.hy + d.hh)});
    if (d.eyeA) {
      int R = (int)ceilf(d.er * 2.8f) + 1;
      for (int k = 0; k < 2; k++)
        r = klUnion(r, KlRect{(int16_t)(d.ex[k] - R), (int16_t)(d.ey[k] - R), (int16_t)(d.ex[k] + R + 1), (int16_t)(d.ey[k] + R + 1)});
    }
    d.r = klClip(r);
  }
  // şövalye (bölgenin şövalyesi: rengi ve boyu bölgeye göre)
  if (g.kn.on) {
    const KlKnight& k = g.kn;
    float scale = KL_FOC / k.d;
    const KlSprite& sp = KL_SPR[KS_KNIGHT0];
    float big = rg == KR_ICE ? 1.1f : 1.0f;
    int dh = (int)(KL_WH[KN_KNIGHT] * scale * big), dw = dh * sp.w / sp.h;
    float bob = k.mode == KM_WALK ? fabsf(sinf((KL_SPAWN_D - k.d) * 3.2f)) * 0.04f : 0;
    int cx = klSx(0, k.d), bot = klSy(-bob, k.d);
    uint32_t mt = t - k.modeAt;
    if (k.mode == KM_STAGGER) cx += (int)(sinf(mt * 0.05f) * 4 * (1 - mt / 800.0f));
    KlDraw& d = klAddDr(DK_KNIGHT, 300, k.d);
    d.spr = k.mode == KM_WINDUP ? KS_KNIGHT1 : k.mode == KM_STRIKE ? KS_KNIGHT2 : KS_KNIGHT0;
    d.sw = (int16_t)dw;
    d.sh = (int16_t)dh;
    d.sx = (int16_t)(cx - dw / 2);
    d.sy = (int16_t)(bot - dh);
    d.cx = 0.5f, d.hw = 0.36f;
    d.lean = k.mode == KM_WALK ? (int8_t)(sinf((KL_SPAWN_D - k.d) * 3.2f) * dw * 0.05f) : 0;
    if (k.mode == KM_WINDUP) d.lean = (int8_t)(-dw * 0.04f);  // kılıcı kaldırırken geriye yaslanır
    d.gx = (int16_t)klSx(0, k.d);
    d.gy = (int16_t)klSy(0, k.d);
    d.grx = (int16_t)(dw * 0.4f);
    d.gry = (int16_t)std::max(1, (int)(d.grx * (KL_EYE * 0.55f) / (k.d + 0.6f)));
    if (k.mode == KM_DOWN) d.grx = (int16_t)(d.grx * (1 - std::min<uint32_t>(t - k.modeAt, 1300) / 1300.0f));
    uint8_t sh = klShadeAt(0, k.d, 1.2f);
    bool flash = (t - k.hitAt < 90 && k.hitAt) || (k.mode == KM_STAGGER && mt < 120);
    bool warn = k.mode == KM_WINDUP && ((mt / 110) & 1);
    float fogA = roundf(klFogF(rg, k.d) * LK.fogMax * 8) / 8;
    static const uint8_t WARN[3] = {255, 60, 30};
    if (flash) d.pal = G.white;
    else {
      d.pal = klPal(sp.pal, 0.28f + 0.72f * sh / 7.0f, fogA, LK.knight, LK.knightW, WARN, warn ? 0.55f : 0);
      d.pal3 = true;
    }
    d.dissolve = k.mode == KM_DOWN ? (uint8_t)std::min<uint32_t>(16, mt * 16 / 1300 + 1) : 0;
    if (!flash && (k.mode == KM_SEQ || k.mode == KM_WINDUP || k.mode == KM_STRIKE))
      klEyes(d, sp, (uint8_t)(k.mode == KM_SEQ ? 8 : 14));
    // kombo okları: başın üstünde sıra
    int n = k.seqN, asz = 18, gap = 3, tw = n * asz + (n - 1) * gap;
    d.ax = (int16_t)(KL_SW / 2 - tw / 2);
    d.ay = (int16_t)(d.sy + dh * 20 / 116 - asz - 6);
    if (d.ay < KL_SY0 + 2) d.ay = KL_SY0 + 2;
    d.asz = (int16_t)asz;
    d.adir = (k.mode == KM_SEQ || k.mode == KM_WINDUP || k.mode == KM_STRIKE) ? 1 : KD_NONE;  // 1: oklar görünür
    uint32_t s = 2166136261u;
    klSigMix(s, d.spr), klSigMix(s, sh), klSigMix(s, d.dissolve), klSigMix(s, flash), klSigMix(s, warn);
    klSigMix(s, k.seqI), klSigMix(s, d.adir + 1), klSigMix(s, k.seqN), klSigMix(s, d.lean), klSigMix(s, d.eyeA);
    klSigMix(s, (int)(fogA * 8)), klSigMix(s, rg);
    for (int i = 0; i < k.seqN; i++) klSigMix(s, k.seq[i]);
    d.sig = s;
    KlRect r{(int16_t)(d.sx + std::min<int>(0, d.lean)), d.sy, (int16_t)(d.sx + dw + std::max<int>(0, d.lean)), (int16_t)(d.sy + dh)};
    r = klUnion(r, KlRect{(int16_t)(d.gx - d.grx), (int16_t)(d.gy - d.gry), (int16_t)(d.gx + d.grx + 1),
                          (int16_t)(d.gy + d.gry + 1)});
    if (d.adir >= 0) r = klUnion(r, KlRect{d.ax, d.ay, (int16_t)(d.ax + tw), (int16_t)(d.ay + asz)});
    d.r = klClip(r);
  }
  // düşen kalkanlar
  for (int i = 0; i < 4; i++) {
    auto& s = G.shf[i];
    if (!s.on) continue;
    uint32_t st = t - s.at;
    if (st > 650) {
      s.on = false;
      continue;
    }
    float scale = KL_FOC / s.d;
    const KlSprite& ss = klSp(s.spr);
    int hh = (int)(2.0f * scale * 0.6f), hw = hh * ss.w / ss.h;
    KlDraw& d = klAddDr(DK_SHFALL, (uint16_t)(400 + i), s.d);
    d.spr = s.spr;
    d.sw = (int16_t)hw;
    d.sh = (int16_t)hh;
    d.sx = (int16_t)(klSx(s.x, s.d) - hw * 0.75f - st * scale / 900);
    d.sy = (int16_t)(klSy(1.25f, s.d) + st * st * scale / 400000.0f);
    d.pal = klPal(ss.pal, 0.28f + 0.72f * klShadeAt(s.x, s.d, 0.8f) / 7.0f, 0, LK.tint, 0);
    d.pal3 = true;
    d.dissolve = (uint8_t)std::min<uint32_t>(16, st * 16 / 650);
    d.sig = st / 16;
    d.r = klClip(KlRect{d.sx, d.sy, (int16_t)(d.sx + hw), (int16_t)(d.sy + hh)});
  }
  // yerde genişleyen halkalar: alev halkası, yer sarsıntısı
  for (int k = 0; k < 2; k++) {
    uint32_t at = k ? g.fx.slamAt : g.fx.ringAt, dur = k ? 520 : 650;
    if (!at || t - at >= dur || frozen) continue;
    uint32_t st = t - at;
    float R0 = k ? 5.2f : KL_RING_R[std::max<uint8_t>(1, g.shopLv[KSH_RING])];
    float p = fminf(1, st / (k ? 520.0f : 430.0f)), e = 1 - (1 - p) * (1 - p);
    float r = 0.9f + (R0 - 0.9f) * e, th = k ? 0.10f + 0.12f * p : 0.22f;
    KlDraw& d = klAddDr(DK_RING, (uint16_t)(630 + k), 0.2f);
    d.spr = (uint8_t)k;
    d.hx = (int16_t)(r * 100), d.hy = (int16_t)(th * 100);
    d.dissolve = (uint8_t)(st > dur - 200 ? (st - (dur - 200)) * 16 / 200 : 0);
    d.sig = st / 16 + 1;
    d.r = klClip(KlRect{0, (int16_t)std::max(KL_HY + 1, klSy(0, r + th)), (int16_t)KL_SW, (int16_t)SCR_H});
  }
  // zincir şimşek: iki düşman arasında kırık bir ışık çizgisi
  if (g.fx.chainAt && t - g.fx.chainAt < 240 && !frozen) {
    float ax = (float)klSx(g.fx.chainX0, g.fx.chainD0), ay = (float)klSy(1.1f, g.fx.chainD0);
    float bx = (float)klSx(g.fx.chainX1, g.fx.chainD1), by = (float)klSy(1.1f, g.fx.chainD1);
    uint32_t fr = (t - g.fx.chainAt) / 40;
    float nx = -(by - ay), ny = bx - ax, nl = sqrtf(nx * nx + ny * ny) + 1e-3f;
    nx /= nl, ny /= nl;
    float X0 = 1e6f, Y0 = 1e6f, X1 = -1e6f, Y1 = -1e6f;
    for (int i = 0; i < 7; i++) {
      float u = i / 6.0f, j = (i == 0 || i == 6) ? 0 : ((int)(klaHash(g.fx.chainAt + i * 31 + fr * 977) % 25) - 12);
      G.chain[i][0] = ax + (bx - ax) * u + nx * j, G.chain[i][1] = ay + (by - ay) * u + ny * j;
      X0 = fminf(X0, G.chain[i][0]), X1 = fmaxf(X1, G.chain[i][0]), Y0 = fminf(Y0, G.chain[i][1]), Y1 = fmaxf(Y1, G.chain[i][1]);
    }
    KlDraw& d = klAddDr(DK_CHAIN, 640, -1.5f);
    d.sig = fr + 1;
    d.r = klClip(KlRect{(int16_t)(X0 - 4), (int16_t)(Y0 - 4), (int16_t)(X1 + 5), (int16_t)(Y1 + 5)});
  }
  // kıvılcımlar ve parçalar
  if (G.partN) {
    KlDraw& d = klAddDr(DK_PART, 600, -1);
    KlRect r{32767, 32767, -32767, -32767};
    for (int i = 0; i < G.partN; i++) {
      const KlPart& p = G.part[i];
      r = klUnion(r, KlRect{(int16_t)p.x, (int16_t)p.y, (int16_t)(p.x + p.size), (int16_t)(p.y + p.size)});
    }
    d.r = klClip(r);
    d.sig = G.frame;
  }
  // kesme izi: kesme yönünde (çaprazlar dahil) bir ışık çizgisi; ilk 70 ms çizilir, sonra söner
  if (g.fx.slashAt && t - g.fx.slashAt < 150) {
    uint32_t st = t - g.fx.slashAt;
    float scale = KL_FOC / g.fx.slashD;
    int cx = klSx(g.fx.slashX, g.fx.slashD), cy = klSy(g.fx.slashY, g.fx.slashD);
    float len = scale * 1.1f + 20;
    static const float DV[8][2] = {{1, 0.17f}, {-1, -0.17f}, {0.17f, -1}, {-0.17f, 1}, {0.7f, -0.7f}, {-0.7f, -0.7f}, {0.7f, 0.7f}, {-0.7f, 0.7f}};
    int di = g.fx.slashDir >= 0 && g.fx.slashDir < 8 ? g.fx.slashDir : 0;
    float dx = DV[di][0], dy = DV[di][1];
    float pr = fminf(1.0f, st / 70.0f), fade = st > 70 ? (st - 70) / 80.0f : 0;
    float s0 = -len / 2 + len * fade, s1 = -len / 2 + len * pr;
    KlDraw& d = klAddDr(DK_SLASH, 601, -2);
    d.adir = (int8_t)di;
    d.hx = (int16_t)lroundf(cx + dx * s0), d.hy = (int16_t)lroundf(cy + dy * s0);
    d.hw2 = (int16_t)lroundf(cx + dx * s1), d.hh = (int16_t)lroundf(cy + dy * s1);
    d.sig = st / 10;
    KlRect r{(int16_t)std::min(d.hx, d.hw2), (int16_t)std::min(d.hy, d.hh), (int16_t)std::max(d.hx, d.hw2),
             (int16_t)std::max(d.hy, d.hh)};
    r.x0 -= 4, r.y0 -= 4, r.x1 += 5, r.y1 += 5;
    d.r = klClip(r);
  }
  // kol ve kılıç (düşmanların önünde, kıvılcımların arkasında)
  if (G.arm->on) {
    KlDraw& d = klAddDr(DK_ARM, 620, -0.5f);
    d.r = KlRect{G.arm->x0, G.arm->y0, G.arm->x1, G.arm->y1};
    d.sig = G.arm->sig;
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
      KlDraw& d = klAddDr(DK_BORDER, (uint16_t)(610 + i), -3);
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
    case DK_FOE: {
      klShadowRow(d.gx, d.gy, d.grx, d.gry, y, x0, x1, out);
      KlSprA s{&klSp(d.spr), d.sx, d.sy, d.sw, d.sh, d.pal, d.pal3, d.dissolve, d.lean, d.warp, d.cx, d.hw, d.lside, d.rim, true};
      klSprRow(s, y, x0, x1, out);
      klEyeRow(d, y, x0, x1, out);
      if (d.shield) {
        KlSprA h{&klSp(d.hspr), d.hx, d.hy, d.hw2, d.hh, d.hpal, d.hpal3, 0, 0, 0, 0.5f, 0.45f, d.lside, 0, true};
        klSprRow(h, y, x0, x1, out);
      }
      if (d.adir >= 0) klArrowRow(d.adir, d.ax, d.ay, d.asz, d.acol, y, x0, x1, out);
      break;
    }
    case DK_SHFALL: {
      KlSprA s{&klSp(d.spr), d.sx, d.sy, d.sw, d.sh, d.pal, d.pal3, d.dissolve, 0, 0, 0.5f, 0.45f, 1, 0, true};
      klSprRow(s, y, x0, x1, out);
      break;
    }
    case DK_KNIGHT: {
      klShadowRow(d.gx, d.gy, d.grx, d.gry, y, x0, x1, out);
      KlSprA s{&KL_SPR[d.spr], d.sx, d.sy, d.sw, d.sh, d.pal, d.pal3, d.dissolve, d.lean, 0, d.cx, d.hw, 1, 0, true};
      klSprRow(s, y, x0, x1, out);
      klEyeRow(d, y, x0, x1, out);
      break;
    }
    case DK_FLAME: {
      KlSprA s{&KL_SPR[KS_SCONCE], d.sx, d.sy, d.sw, d.sh, G.fpal[0], false, 0, 0, 0, 0.5f, 0.4f, 1, 0, false};
      klSprRow(s, y, x0, x1, out);
      KlSprA f{&KL_SPR[d.spr], d.hx, d.hy, d.hw2, d.hh, G.fpal[1 + d.spr - KS_FLAME0], false, 0, 0, 0, 0.5f, 0.4f, 1, 0, true};
      klSprRow(f, y, x0, x1, out);
      break;
    }
    case DK_HALO:
      klHaloRow(d, y, x0, x1, out);
      break;
    case DK_RING:
      klRingRow(d, y, x0, x1, out);
      break;
    case DK_CHAIN: {
      float yc = y + 0.5f, a, b;
      uint16_t core = klSwap(rgbn(250, 252, 255)), edge = klSwap(rgbn(120, 200, 255));
      for (int i = 0; i < 6; i++) {
        KlSeg sg = klSegMake(G.chain[i][0], G.chain[i][1], G.chain[i + 1][0], G.chain[i + 1][1]);
        if (!klSegSpan(sg, 2.2f, yc, a, b)) continue;
        int ia = std::max(x0, (int)ceilf(a - 0.5f)), ib = std::min(x1, (int)ceilf(b - 0.5f));
        for (int x = ia; x < ib; x++) {
          float dd = fabsf(sg.nx * (x + 0.5f - sg.x0) + sg.ny * (yc - sg.y0));
          out[x - x0] = dd < 0.9f ? core : klaMix(out[x - x0], edge, 12);
        }
      }
      break;
    }
    case DK_PART:
      for (int i = 0; i < G.partN; i++) {
        const KlPart& p = G.part[i];
        int py = (int)p.y;
        if (y < py || y >= py + p.size) continue;
        int a = std::max(x0, (int)p.x), b = std::min(x1, (int)p.x + p.size);
        for (int x = a; x < b; x++) out[x - x0] = p.col;
      }
      break;
    case DK_SLASH: {  // kalın doğru: çekirdek açık, kenar altın
      KlSeg sg = klSegMake(d.hx, d.hy, d.hw2, d.hh);
      float a, b, yc = y + 0.5f;
      if (!klSegSpan(sg, 2.6f, yc, a, b)) break;
      uint16_t core = klSwap(rgbn(255, 255, 240)), edge = klSwap(rgbn(255, 200, 90));
      int ia = std::max(x0, (int)ceilf(a - 0.5f)), ib = std::min(x1, (int)ceilf(b - 0.5f));
      for (int x = ia; x < ib; x++) {
        float dd = fabsf(sg.nx * (x + 0.5f - sg.x0) + sg.ny * (yc - sg.y0));
        out[x - x0] = dd < 1.1f ? core : dd < 2.0f ? edge : klaMix(out[x - x0], edge, 8);
      }
      break;
    }
    case DK_ARM:
      klArmRow(*G.arm, y, x0, x1, out);
      break;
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
  if (G.dirtyN < KL_MAXDIRTY) G.dirty[G.dirtyN++] = r;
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
        // Yalnız birleşim az fazladan alan getiriyorsa: kolun ince çapraz bantları büyük bir kutuya dönmesin
        KlRect u = klUnion(a, b);
        if (u.area() <= (a.area() + b.area()) * 5 / 4 + 96) {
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
  int top = std::max((int)r.y0, (int)G.clipTop), bot = std::min({(int)r.y1, clipY, (int)G.clipBot});
  int ox = G.shx, oy = G.shy;  // sarsıntı: sahne kayık çizilir (kenarda kalan şerit karanlık)
  for (int y0 = top; y0 < bot; y0 += KL_BAND) {
    int rows = std::min(KL_BAND, bot - y0);
    for (int k = 0; k < rows; k++) {
      int y = y0 + k;
      uint16_t* row = G.band + k * w;
      if (!ox && !oy) {
        klBgRow(y, r.x0, r.x1, row);
        for (int i = 0; i < G.drN; i++) {
          const KlDraw& d = G.dr[G.order[i]];
          if (y < d.r.y0 || y >= d.r.y1 || d.r.x1 <= r.x0 || d.r.x0 >= r.x1) continue;
          klDrawRow(d, y, r.x0, r.x1, row);
          if (d.kind == DK_KNIGHT) klKnightArrows(g, d, y, r.x0, r.x1, row);
        }
        continue;
      }
      int sy = y - oy, sx0 = r.x0 - ox, sx1 = r.x1 - ox;
      int ca = std::max(0, sx0), cb = std::min((int)KL_SW, sx1);
      for (int i = 0; i < w; i++) row[i] = 0;
      if (sy < KL_SY0 || sy >= SCR_H || ca >= cb) continue;
      uint16_t* o = row + (ca - sx0);
      klBgRow(sy, ca, cb, o);
      for (int i = 0; i < G.drN; i++) {
        const KlDraw& d = G.dr[G.order[i]];
        if (sy < d.r.y0 || sy >= d.r.y1 || d.r.x1 <= ca || d.r.x0 >= cb) continue;
        klDrawRow(d, sy, ca, cb, o);
        if (d.kind == DK_KNIGHT) klKnightArrows(g, d, sy, ca, cb, o);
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
    {  // vuruş: kılıç kesme yönünde biraz daha gider (takip), el geri teper
      static const float KV[8][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {0.7f, 0.7f}, {-0.7f, 0.7f}, {0.7f, -0.7f}, {-0.7f, -0.7f}};
      int di = g.fx.slashDir >= 0 && g.fx.slashDir < 8 ? g.fx.slashDir : 0;
      klArmKick(*G.arm, KV[di][0] * 3.5f, KV[di][1] * 3.5f, 0);
      klArmJolt(*G.arm, 0, 0, -0.35f);
    }
    int cx = klSx(g.fx.slashX, g.fx.slashD), cy = klSy(g.fx.slashY, g.fx.slashD);
    klSpawnParts((float)cx, (float)cy, 14, rgbn(255, 230, 120), rgbn(255, 150, 40), 5.0f, false, 2);
    // ölenin parçaları
    for (const KlFoe& f : g.foe)
      if (f.used && f.dying && f.dieAt == g.fx.slashAt) {
        static const uint16_t C1[KN_N] = {rgbn(220, 212, 190), rgbn(110, 170, 70), rgbn(110, 130, 90), rgbn(100, 70, 120),
                                          rgbn(120, 125, 140), rgbn(130, 136, 152), rgbn(90, 124, 72), rgbn(160, 130, 90)};
        int fx = klSx(f.x, f.d), fy = klSy(f.type == KN_BAT || f.type == KN_BOLT ? f.y : 0.9f, f.d);
        klSpawnParts((float)fx, (float)fy, f.type == KN_SKEL ? 12 : 8, C1[f.type], rgbn(60, 56, 50), 4.0f, true,
                     (uint8_t)(f.d < 1.8f ? 3 : 2));
      }
  }
  if (g.fx.blockAt && g.fx.blockAt != G.seenBlock) {
    G.seenBlock = g.fx.blockAt;
    klSpawnParts(KL_SW / 2, KL_SY0 + KL_SH * 0.55f, 18, rgbn(160, 210, 255), rgbn(255, 255, 255), 6.5f, false, 2);
    klArmKick(*G.arm, 0, 4.0f, -2.0f);  // darbe kılıcı geri iter
    klArmJolt(*G.arm, 0, 0.15f, -0.5f);
  }
  if (g.fx.hurtAt && g.fx.hurtAt != G.seenHurt) {  // vuruldu: kol sarsılır
    G.seenHurt = g.fx.hurtAt;
    klArmJolt(*G.arm, -0.4f, -0.9f, -0.6f);
    klArmKick(*G.arm, (esp_random() & 1) ? 3.0f : -3.0f, -2.0f, 0);
  }
  if (g.fx.missAt && g.fx.missAt != G.seenMiss) {  // ıska: kılıç boşa savrulur
    G.seenMiss = g.fx.missAt;
    klArmKick(*G.arm, (esp_random() & 1) ? 2.5f : -2.5f, -1.5f, 0);
  }
  // kalkanı yeni düşen ork ya da muhafız (kesmeyle ya da yer sarsıntısıyla): kalkan yere düşer
  for (const KlFoe& f : g.foe) {
    if (!f.used || (f.type != KN_ORC && f.type != KN_GUARD)) continue;
    uint8_t bit = (uint8_t)(1u << (f.id & 7));
    uint8_t& w = G.shDown[f.id >> 3];
    if (f.shieldUp) {
      w &= (uint8_t)~bit;
      continue;
    }
    if (w & bit) continue;
    w |= bit;
    if (f.dying) continue;
    for (auto& s : G.shf)
      if (!s.on) {
        s = {f.x, f.d, t, true, (uint8_t)(f.type == KN_ORC ? (uint8_t)KS_ORCSHIELD : (uint8_t)KS_TOWERSHIELD)};
        break;
      }
  }
  if (g.fx.goldAt && g.fx.goldAt != G.seenGold) {  // altın: vuruş yerinden yukarı saçılan pullar
    G.seenGold = g.fx.goldAt;
    int cx = klSx(g.fx.slashX, g.fx.slashD), cy = klSy(g.fx.slashY + 0.3f, g.fx.slashD);
    for (int i = 0; i < std::min(4 + g.fx.goldVal / 2, 14) && G.partN < 64; i++) {
      KlPart& p = G.part[G.partN++];
      p.x = (float)cx + (int)(esp_random() % 17) - 8, p.y = (float)cy;
      p.vx = ((int)(esp_random() % 50) - 25) / 10.0f, p.vy = -3.5f - (esp_random() % 30) / 10.0f;
      p.col = klSwap((esp_random() & 1) ? rgbn(255, 214, 60) : rgbn(255, 246, 170));
      p.life = (uint8_t)(12 + esp_random() % 8), p.size = 2, p.grav = true;
    }
  }
  if (g.fx.freezeAt && g.fx.freezeAt != G.seenFreeze) {  // buz: ortada ak kristaller
    G.seenFreeze = g.fx.freezeAt;
    klSpawnParts(KL_SW / 2, KL_SY0 + KL_SH * 0.45f, 22, rgbn(200, 240, 255), rgbn(255, 255, 255), 6.0f, false, 2);
  }
  if (g.fx.ringAt && g.fx.ringAt != G.seenRing) {  // alev halkası: ekranın altından yükselen alevler
    G.seenRing = g.fx.ringAt;
    for (int i = 0; i < 30 && G.partN < 64; i++) {
      KlPart& p = G.part[G.partN++];
      p.x = (float)(esp_random() % KL_SW), p.y = (float)(SCR_H - 6 - esp_random() % 50);
      p.vx = ((int)(esp_random() % 20) - 10) / 10.0f, p.vy = -4.0f - (esp_random() % 40) / 10.0f;
      uint32_t c = esp_random() % 3;
      p.col = klSwap(c == 0 ? rgbn(255, 80, 20) : c == 1 ? rgbn(255, 170, 40) : rgbn(255, 236, 150));
      p.life = (uint8_t)(8 + esp_random() % 10), p.size = 3, p.grav = false;
    }
    klArmJolt(*G.arm, 0, 0.3f, 0);
  }
  if (g.fx.slamAt && g.fx.slamAt != G.seenSlam) {  // yer sarsıntısı: toz ve taş parçaları
    G.seenSlam = g.fx.slamAt;
    klSpawnParts(KL_SW / 2 - 60, SCR_H - 30, 12, rgbn(170, 140, 100), rgbn(90, 76, 60), 6.0f, true, 3);
    klSpawnParts(KL_SW / 2 + 60, SCR_H - 30, 12, rgbn(170, 140, 100), rgbn(220, 210, 190), 6.0f, true, 3);
    klArmKick(*G.arm, 0, -5.0f, 0);
    klArmJolt(*G.arm, 0, -0.6f, 0);
  }
  if (g.fx.whirlAt && g.fx.whirlAt != G.seenWhirl) {  // girdap: ekranın ortasında halka kıvılcım
    G.seenWhirl = g.fx.whirlAt;
    for (int i = 0; i < 24 && G.partN < 64; i++) {
      KlPart& p = G.part[G.partN++];
      float a = i * 0.2618f, r = 38;
      p.x = KL_SW / 2 + cosf(a) * r, p.y = KL_SY0 + KL_SH * 0.42f + sinf(a) * r * 0.6f;
      p.vx = -sinf(a) * 5 + cosf(a) * 2, p.vy = cosf(a) * 3 + sinf(a) * 1.2f;
      p.col = klSwap((i & 1) ? rgbn(200, 230, 255) : rgbn(255, 220, 120));
      p.life = 14, p.size = 2, p.grav = false;
    }
  }
}

// Kol: oyun durumundan güçlendirme, yara ve iz sayısı
static void klArmFromGame(const KlGame& g) {
  KlArm& A = *KG->arm;
  uint8_t fx = (g.fxFlame ? KAF_FLAME : 0) | (g.fxTime ? KAF_TIME : 0) | (g.fxBlood ? KAF_BLOOD : 0) |
               (g.soul ? KAF_SOUL : 0) | (g.fxPotion ? KAF_POTION : 0) | (g.shieldUp() ? KAF_SHIELD : 0) |
               (g.fxHoly ? KAF_HOLY : 0) | (g.fxShadow ? KAF_SHADOW : 0);
  A.fx = fx;
  // demirci yolu: en yüksek düzeyli (eşitse alev, buz, şimşek sırasıyla)
  uint8_t lf = g.shopLv[KSH_FIRE], li = g.shopLv[KSH_ICE], lb = g.shopLv[KSH_BOLT];
  A.path = lf && lf >= li && lf >= lb ? KAP_FIRE : li && li >= lb ? KAP_ICE : lb ? KAP_BOLT : KAP_NONE;
  A.pathLv = A.path == KAP_FIRE ? lf : A.path == KAP_ICE ? li : lb;
  A.wounds = (uint8_t)(g.hearts < g.maxHearts ? std::min(3, g.maxHearts - g.hearts) : 0);
  uint32_t healed = g.hurts > A.wounds ? g.hurts - A.wounds : 0;
  A.scars = (uint8_t)std::min<uint32_t>(3, healed);
}

// Bir kare: oyun durumundan çizilebilirler, değişenler, aktarım. frozen: üstte yazı var, sahne dokunulmaz.
static void klFrame(const KlGame& g, bool frozen) {
  KlGfx& G = *KG;
  uint32_t t0 = micros();
  G.frame++;
  G.pixels = 0;
  KlArm& A = *G.arm;
  if (g.region() != G.region) klSetRegion(g.region());  // yeni bölge: renkler ve desen baştan
  if (!frozen) {
    klFxFromGame(g);
    klStepParts();
    if (A.on) {
      klArmFromGame(g);
      klArmPhysics(A, millis());
      klArmBuild(A, millis());
    }
  } else if (A.on && G.full && !A.sig) {
    klArmFromGame(g);
    klArmBuild(A, millis());
  }
  klBuild(g, frozen);
  int clipY = toastUntil ? 176 : SCR_H;
  // Sarsıntı (şövalyenin adımı ve darbesi, şövalyenin düşüşü): sönerek, her karede baştan çizilir
  {
    int16_t sx = 0, sy = 0;
    uint32_t st = g.gt - g.fx.shakeAt;
    if (g.fx.shakeAt && g.fx.shakeMs && st < g.fx.shakeMs && !frozen) {
      float k = g.fx.shakeAmp * (1 - st / (float)g.fx.shakeMs);
      uint32_t h = klaHash(g.gt / 60 + g.fx.shakeAt);  // ~16 Hz: her değişim tam kare çizdirir
      sx = (int16_t)lroundf(((int)(h & 255) - 128) / 128.0f * k);
      sy = (int16_t)lroundf(((int)((h >> 8) & 255) - 128) / 128.0f * k * 0.7f);
    }
    if (sx != G.shx || sy != G.shy) G.full = true;
    G.shx = sx, G.shy = sy;
  }
  if (frozen && !G.full) {
    G.lastUs = micros() - t0;
    return;
  }
  G.dirtyN = 0;
  if (!G.full) {
    for (int i = 0; i < G.drN; i++) {
      const KlDraw& c = G.dr[i];
      if (c.kind == DK_ARM) continue;  // kolun kendi bantları var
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
      if (G.prev[j].key != 0xFFFF && G.prev[j].key != 620) klDirty(G.prev[j].r);
  }
  // kol: değiştiyse her 8 satırlık bantta (şimdiki ∪ önceki) x aralığı yenilenir
  if (A.on || A.wasOn) {
    if (A.on) klArmSpans(A);
    else
      for (int k = 0; k < KLA_BANDS; k++) A.spanCur[k][0] = A.spanCur[k][1] = 0;
    if (!G.full && (A.sig != A.prevSig || A.on != A.wasOn))
      for (int k = 0; k < KLA_BANDS; k++) {
        const int16_t *c = A.spanCur[k], *p = A.spanPrev[k];
        bool hc = c[1] > c[0], hp = p[1] > p[0];
        if (!hc && !hp) continue;
        int xa = hc && hp ? std::min(c[0], p[0]) : hc ? c[0] : p[0];
        int xb = hc && hp ? std::max(c[1], p[1]) : hc ? c[1] : p[1];
        klDirty(KlRect{(int16_t)xa, (int16_t)(KL_SY0 + k * 8), (int16_t)xb, (int16_t)(KL_SY0 + k * 8 + 8)});
      }
    memcpy(A.spanPrev, A.spanCur, sizeof A.spanCur);
    A.prevSig = A.sig;
    A.wasOn = A.on;
  }
  if (!G.full) klMerge();
  if (G.full) {
    G.dirtyN = 1;
    G.dirty[0] = KlRect{0, G.clipTop, (int16_t)KL_SW, G.clipBot};
    G.full = false;
  }
  tft.startWrite();
  for (int i = 0; i < G.dirtyN; i++) klRenderRect(g, G.dirty[i], clipY);
  tft.endWrite();
  G.prevN = G.drN;
  for (int i = 0; i < G.drN; i++) G.prev[i] = KlPrev{G.dr[i].key, G.dr[i].r, G.dr[i].sig};
  G.lastUs = micros() - t0;
}
