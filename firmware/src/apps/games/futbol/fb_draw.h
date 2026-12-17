#pragma once
// Futbol · çizim: yandan yayın kamerası (2.5D). Uzak taç çizgisi yukarıda ve küçük, yakın taç çizgisi altta
// ve büyük; kamera topu izleyerek sağa sola kayar. Tam ekran ara belleği yok: ekran 8 satırlık bantlarla
// çizilip gönderilir (fbRenderBand). Renkler RGB565; FB_SWAP tanımlıysa ekranın bayt sırasına çevrilir.
#include <algorithm>
#include "fb_core.h"

static const int FB_SW = 320, FB_SH = 240;
static const int FB_TOP = 18;  // üstteki skor şeridi (uygulama çizer)
static const float FB_SF = 7.6f, FB_SN = 11.2f, FB_K = 0.295f, FB_ZK = 0.95f, FB_PLH = 2.2f;  // oyuncu boyu abartılı

// Kamera yakınlığı: 0 yakın (varsayılan), 1 orta, 2 uzak. Küçük sahada aynı ayarda daha yakın çeker.
enum : uint8_t { FBZ_NEAR, FBZ_MID, FBZ_FAR };
static const char* const FB_ZOOM_NAME[3] = {"Yakın", "Orta", "Uzak"};
static const int FB_VR = 900;  // sanal satır (saha ekrana sığmazsa kamera aşağı yukarı da kayar)
struct FbCam {
  float x = 52.5f, vx = 0;  // x: bu karenin konumu (yay + sarsıntı)
  float xs = 52.5f;          // yayın konumu
  float shake = 0, shT = 0;  // sarsıntı gücü (0 … 1, söner) ve evresi
  float off = 0, voff = 0;  // dikey kayma (sanal satır)
  int o = 0;                // bu karenin tam sayı kayması
  int n = FB_SH;            // sanal satır sayısı
  float zoom = 1;
  float rowY[FB_VR];        // sanal satırın dünya derinliği (y)
  float rowS[FB_VR];        // sanal satırın ölçeği (piksel / metre)
};
static FbCam fbCam;

static inline float fbScaleAt(float y) {
  return fbCam.zoom * (FB_SF + (FB_SN - FB_SF) * fbClamp((y + 6) / (FB_W + 10), 0, 1.2f));
}
static float fbZoomFor(int nOn, int z) {
  static const float Z[3][3] = {{1.7f, 1.35f, 1.0f}, {1.9f, 1.55f, 1.3f}, {2.3f, 2.0f, 1.8f}};
  return Z[nOn <= 5 ? 2 : nOn <= 7 ? 1 : 0][z < 0 ? 0 : z > 2 ? 2 : z];
}

// Satır tablosu: alttan yukarı, her satırda derinlik 1/(K·ölçek) kadar azalır; tribüne dek
static void fbCamSetup(int zoomOpt) {
  fbCam.zoom = fbZoomFor(FM ? FM->nOn : 11, zoomOpt);
  static float tmpY[FB_VR];
  int n = 0;
  float y = FB_W + 3.0f;
  while (n < FB_VR && (n < FB_SH || y > -8.0f)) {
    tmpY[n++] = y;
    y -= 1.0f / (FB_K * fbScaleAt(y));
  }
  fbCam.n = n;
  for (int r = 0; r < n; r++) fbCam.rowY[r] = tmpY[n - 1 - r], fbCam.rowS[r] = fbScaleAt(fbCam.rowY[r]);
  fbCam.x = fbCam.xs = FM ? FM->b.x : FB_L / 2, fbCam.vx = 0, fbCam.shake = 0;
  fbCam.off = (float)(n - FB_SH), fbCam.voff = 0, fbCam.o = n - FB_SH;
}
static void fbCamInit() { fbCamSetup(FBZ_FAR); }

// Dünya → ekran (zemindeki nokta); z yükseklik
static inline float fbVRowOf(float y) {  // derinliğin sanal satırı (kesirli)
  int lo = 0, hi = fbCam.n - 1;
  if (y <= fbCam.rowY[0]) return 0;
  if (y >= fbCam.rowY[hi]) return (float)hi;
  while (hi - lo > 1) {
    int m = (lo + hi) / 2;
    if (fbCam.rowY[m] <= y) lo = m;
    else hi = m;
  }
  return lo + (y - fbCam.rowY[lo]) / (fbCam.rowY[hi] - fbCam.rowY[lo]);
}
static inline float fbRowOf(float y) { return fbVRowOf(y) - fbCam.o; }  // ekran satırı
static inline void fbProject(float x, float y, float z, float& sx, float& sy, float& s) {
  s = fbScaleAt(y);
  sx = FB_SW / 2 + (x - fbCam.x) * s;
  sy = fbRowOf(y) - z * s * FB_ZK;
}

// Kamera topu izler (önüne biraz bakar), yumuşak; saha ekrana sığmıyorsa derinlikte de
static inline void fbCamShake(float k) { fbCam.shake = fmaxf(fbCam.shake, k); }
static void fbCamUpdate(float dt) {
  const FbBall& b = FM->b;
  // izlenen: top; gol sevincinde golü atan
  float fx = b.x, fy = b.y, fz = b.z, fvx = b.vx;
  if (FM->phase == FBP_GOAL && FM->celeb >= 0 && FM->phaseT > 0.5f) {
    const FbPl& c = FM->pl[FM->celeb];
    fx = c.x, fy = c.y, fz = 0, fvx = c.vx * 0.5f;
  }
  float lead = fbClamp(fvx * 0.35f, -8, 8) * fmaxf(0.5f, FB_SC);
  float want = fx + lead;
  float halfNear = FB_SW / 2 / (FB_SN * fbCam.zoom);  // yakın kenarda görünen yarım genişlik
  want = fbClamp(want, halfNear - 6 * FB_SC, FB_L - halfNear + 6 * FB_SC);
  float d = want - fbCam.xs;
  fbCam.vx += (d * 6 - fbCam.vx * 4.5f) * dt;
  fbCam.xs += fbCam.vx * dt;
  // sarsıntı (gol, direk): hızlı, sönümlü titreşim
  float jx = 0, jy = 0;
  if (fbCam.shake > 0.01f) {
    fbCam.shT += dt;
    float k = fbCam.shake * fbCam.shake;
    jx = k * 0.9f * sinf(fbCam.shT * 71) / fmaxf(0.6f, fbCam.zoom);
    jy = k * 4.0f * sinf(fbCam.shT * 53 + 1.3f);
    fbCam.shake *= expf(-dt * 3.5f);
  } else
    fbCam.shake = 0, fbCam.shT = 0;
  fbCam.x = fbCam.xs + jx;
  int maxOff = fbCam.n - FB_SH;
  if (maxOff > 0) {
    float wantO = fbClamp(fbVRowOf(fy) - fz * fbScaleAt(fy) * FB_ZK * 0.5f - FB_SH * 0.56f, 0, (float)maxOff);
    float dv = wantO - fbCam.off;
    fbCam.voff += (dv * 6 - fbCam.voff * 4.5f) * dt;
    fbCam.off = fbClamp(fbCam.off + fbCam.voff * dt, 0, (float)maxOff);
  } else
    fbCam.off = 0;
  fbCam.o = (int)fbClamp(fbCam.off + jy + 0.5f, 0, (float)(maxOff > 0 ? maxOff : 0));
}

// ---------------------------------------------------------------------------------------------------------
// Renkler
// ---------------------------------------------------------------------------------------------------------
// Ton: bütün renkler bir γ eğrisinden ve doygunluk çarpanından geçer: 0 Doğal (varsayılan, renkler olduğu gibi),
// 1 Canlı (doygun), 2 Koyu. fbSetTone'dan sonra renkler yeniden kurulmalı (fbPalInit, fbAppColors). Kurulmadan
// önce renkler olduğu gibi kalır. (Kartta soluk/beyazımsı görüntünün asıl nedeni ekranın negatif göstermesiydi:
// config.h panelInvert.)
static const char* const FB_TONE_NAME[3] = {"Doğal", "Canlı", "Koyu"};
static uint8_t fbToneT[256];
static int fbToneSat = 16;  // doygunluk, /16
static bool fbToneOn = false;
static void fbSetTone(uint8_t lv) {
  static const float GAM[3] = {1.0f, 1.12f, 1.45f};
  static const int SAT[3] = {16, 21, 17};
  if (lv > 2) lv = 0;
  for (int i = 0; i < 256; i++) fbToneT[i] = (uint8_t)(255.0f * powf(i / 255.0f, GAM[lv]) + 0.5f);
  fbToneSat = SAT[lv];
  fbToneOn = true;
}
static inline uint16_t fbRgb(int r, int g, int b) {
  r = r < 0 ? 0 : r > 255 ? 255 : r, g = g < 0 ? 0 : g > 255 ? 255 : g, b = b < 0 ? 0 : b > 255 ? 255 : b;
  if (fbToneOn) {
    int l = (r * 77 + g * 150 + b * 29) >> 8;  // doygunluk: parlaklıktan uzaklaştır
    r = l + ((r - l) * fbToneSat >> 4), g = l + ((g - l) * fbToneSat >> 4), b = l + ((b - l) * fbToneSat >> 4);
    r = r < 0 ? 0 : r > 255 ? 255 : r, g = g < 0 ? 0 : g > 255 ? 255 : g, b = b < 0 ? 0 : b > 255 ? 255 : b;
    r = fbToneT[r], g = fbToneT[g], b = fbToneT[b];
  }
  uint16_t c = (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
#ifdef FB_SWAP
  c = (uint16_t)(c >> 8 | c << 8);
#endif
  return c;
}
static inline uint16_t fbRgbA(const uint8_t* c, float k = 1) { return fbRgb((int)(c[0] * k), (int)(c[1] * k), (int)(c[2] * k)); }
static inline uint16_t fbUnswap(uint16_t c) {
#ifdef FB_SWAP
  return (uint16_t)(c >> 8 | c << 8);
#else
  return c;
#endif
}
static inline uint16_t fbDarken(uint16_t c, int k) {  // k/16 parlaklık
  uint16_t u = fbUnswap(c);
  int r = ((u >> 11) & 31) * k >> 4, g = ((u >> 5) & 63) * k >> 4, b = (u & 31) * k >> 4;
  uint16_t o = (uint16_t)(r << 11 | g << 5 | b);
#ifdef FB_SWAP
  o = (uint16_t)(o >> 8 | o << 8);
#endif
  return o;
}
static inline uint16_t fbMix(uint16_t a, uint16_t b, int k) {  // a→b, k/16
  uint16_t x = fbUnswap(a), y = fbUnswap(b);
  int r = (((x >> 11) & 31) * (16 - k) + ((y >> 11) & 31) * k) >> 4;
  int g = (((x >> 5) & 63) * (16 - k) + ((y >> 5) & 63) * k) >> 4;
  int bb = ((x & 31) * (16 - k) + (y & 31) * k) >> 4;
  uint16_t o = (uint16_t)(r << 11 | g << 5 | bb);
#ifdef FB_SWAP
  o = (uint16_t)(o >> 8 | o << 8);
#endif
  return o;
}

struct FbPal {  // takım başına hazır renkler
  uint16_t c1, c2, shorts, socks, gk, c1d, c2d;
};
static FbPal fbPal[2];
static const uint8_t FB_SKIN[5][3] = {{246, 206, 176}, {226, 176, 132}, {196, 140, 96}, {150, 98, 62}, {96, 62, 40}};
static const uint8_t FB_HAIR[5][3] = {{28, 22, 20}, {92, 60, 34}, {222, 186, 110}, {170, 80, 34}, {60, 50, 46}};
static uint16_t fbSkin[5], fbHair[5], fbBoot, fbWhite, fbLine, fbBallC, fbBallD, fbShadowK;
static uint16_t fbGrass[2][32];  // iki şerit × 32 derinlik tonu
static uint16_t fbStand[8], fbAd[5], fbHumC[2], fbCurEdge, fbPowC[3];  // tribün, reklam panosu, imleç (1. ve 2. kumanda)
static const uint8_t FB_AD[5][3] = {{20, 60, 160}, {200, 30, 40}, {20, 20, 24}, {240, 200, 30}, {30, 140, 70}};

static void fbPalInit() {
  for (int t = 0; t < 2; t++) {
    const FbTeamDef& d = FB_TEAMS[FM->teamDef[t]];
    fbPal[t].c1 = fbRgbA(d.c1), fbPal[t].c2 = fbRgbA(d.c2);
    fbPal[t].c1d = fbRgbA(d.c1, 0.72f), fbPal[t].c2d = fbRgbA(d.c2, 0.72f);
    fbPal[t].shorts = fbRgbA(d.shorts), fbPal[t].socks = fbRgbA(d.socks), fbPal[t].gk = fbRgbA(d.gk);
  }
  for (int i = 0; i < 5; i++) fbSkin[i] = fbRgbA(FB_SKIN[i]), fbHair[i] = fbRgbA(FB_HAIR[i]);
  fbBoot = fbRgb(24, 24, 28);
  fbWhite = fbRgb(250, 250, 250);
  fbLine = fbRgb(226, 236, 226);
  fbBallC = fbRgb(250, 250, 246);
  fbBallD = fbRgb(40, 40, 48);
  for (int k = 0; k < 8; k++)
    fbStand[k] = k == 0 ? fbRgb(200, 40, 40) : k == 1 ? fbRgb(230, 200, 60) : k == 2 ? fbRgb(230, 230, 230) : fbRgb(36 + k * 3, 38 + k * 3, 48 + k * 3);
  for (int k = 0; k < 5; k++) fbAd[k] = fbRgbA(FB_AD[k]);
  fbHumC[0] = fbRgb(40, 200, 255), fbHumC[1] = fbRgb(255, 120, 30);
  fbPowC[0] = fbRgb(80, 220, 90), fbPowC[1] = fbRgb(250, 210, 40), fbPowC[2] = fbRgb(240, 60, 40);  // güç: az, orta, tam  // 1: camgöbeği, 2: turuncu
  fbCurEdge = fbRgb(8, 10, 12);
  for (int k = 0; k < 32; k++) {
    float f = 0.70f + 0.30f * k / 31.0f;  // uzak koyu, yakın açık
    fbGrass[0][k] = fbRgb((int)(46 * f), (int)(122 * f), (int)(52 * f));
    fbGrass[1][k] = fbRgb((int)(56 * f), (int)(138 * f), (int)(60 * f));
  }
}

// ---------------------------------------------------------------------------------------------------------
// Oyuncu görselleri: 8 × 16 sanal piksel, sağa bakan; sola bakarken aynalanır
// h saç, s ten, A forma (desene göre), a kol (kol rengi), P şort, K çorap, B krampon, . boş
// ---------------------------------------------------------------------------------------------------------
static const char* const FB_SPR[7][16] = {
    {"..hhh...", ".hhhhh..", ".hssss..", "..sss...", "..AAA...", ".aAAAa..", ".aAAAa..", ".sAAAs..", "..AAA...", "..PPP...",
     "..PPP...", "..s.s...", "..K.K...", "..K.K...", "..K.K...", "..BBBB.."},  // duruş
    {"..hhh...", ".hhhhh..", ".hssss..", "..sss...", "..AAA...", ".aAAAa..", "aAAAAs..", "s.AAA...", "..AAA...", "..PPP...",
     ".PP.PP..", ".s...s..", "K....K..", "K.....K.", "B.....KB", "........"},  // koşu 1
    {"..hhh...", ".hhhhh..", ".hssss..", "..sss...", "..AAA...", ".aAAAa..", ".aAAAa..", ".sAAAs..", "..AAA...", "..PPP...",
     "..PPP...", "..ss....", "..KK....", "...K....", "...K....", "...BB..."},  // koşu 2 (bacaklar birlikte)
    {"..hhh...", ".hhhhh..", ".hssss..", "..sss...", "..AAA...", ".aAAAa..", "sAAAAa..", "..AAA.s.", "..AAA...", "..PPP...",
     ".PP.PP..", "s....s..", "K.....K.", ".K....K.", ".BK...B.", "........"},  // koşu 3
    {"..hhh...", ".hhhhh..", ".hssss..", "..sss...", "..AAA...", ".aAAAa..", ".aAAAa..", ".sAAAs..", "..AAA...", "..PPP...",
     "..PPP...", "...ss...", "...KK...", "...K....", "...K....", "..BB...."},  // koşu 4
    {"........", "........", "........", "........", "........", "........", "........", "........", ".hhh....", "hsssAAa.",
     ".sAAAAAs", "..AAAPPP", "....PPsK", ".....sKK", "......KB", ".......B"},  // kayma
    {"........", "........", "........", "........", "........", "........", "........", "........", "........", "........",
     "........", "........", "hhs.....", "hssAAAPP", "..AAAAPPsKKB", "........"},  // yerde
};

// Bir sanal pikselin rengi (0: boş)
static inline uint16_t fbSprPix(const FbPl& p, int frame, int u, int v, bool gk) {
  char ch = FB_SPR[frame][v][u];
  if (ch == '.' || ch == 0) return 0;
  const FbPal& P = fbPal[p.team];
  switch (ch) {
    case 'h': return p.hair == 4 ? fbSkin[p.skin] : fbHair[p.hair];
    case 's': return fbSkin[p.skin];
    case 'P': return gk ? fbBoot : P.shorts;
    case 'K': return gk ? P.gk : P.socks;
    case 'B': return fbBoot;
    case 'a': {
      if (gk) return P.gk;
      uint8_t pt = FB_TEAMS[FM->teamDef[p.team]].pattern;
      return pt == FPT_SLEEVES ? P.c2 : P.c1;
    }
    case 'A': {
      if (gk) return P.gk;
      uint8_t pt = FB_TEAMS[FM->teamDef[p.team]].pattern;
      switch (pt) {
        case FPT_STRIPES: return (u & 1) ? P.c2 : P.c1;
        case FPT_HALVES: return u < 4 ? P.c1 : P.c2;
        case FPT_HOOPS: return (v & 1) ? P.c2 : P.c1;
        default: return P.c1;
      }
    }
  }
  return 0;
}

// ---------------------------------------------------------------------------------------------------------
// Bant çizimi
// ---------------------------------------------------------------------------------------------------------
struct FbObj {
  float depth;
  int16_t kind;  // 0 oyuncu, 1 top, 2 kale
  int16_t idx;
  int16_t x0, y0, x1, y1;  // ekran kutusu
};
static FbObj fbObjs[2 * FB_NP + 4];
static int fbObjN = 0;
static float fbPlSX[2 * FB_NP], fbPlSY[2 * FB_NP], fbPlS[2 * FB_NP];
static float fbBallSX, fbBallSY, fbBallS, fbBallGY;
static int fbFrameN = 0;  // çizilen kare sayısı (imleç oynaması)
static int fbFlashT = 0;  // tribünde flaş olasılığı (/1024; top kaleye yakınken ve golde artar)
static bool fbCrowdJump = false;  // golde tribün kıpır kıpır

// Kare başı: nesnelerin ekran yerleri ve derinlik sırası
static void fbFramePrep() {
  fbObjN = 0;
  fbFrameN++;
  {  // tribün canlılığı: top ceza sahası çevresindeyse flaşlar, golde coşku
    const FbBall& b = FM->b;
    float dg = fminf(fbLen(b.x, b.y - FB_W / 2), fbLen(FB_L - b.x, b.y - FB_W / 2));
    float h = fbClamp(1.1f - dg / (0.3f * FB_L), 0, 1);
    if (b.shotT > 0) h = fmaxf(h, 0.8f);
    fbCrowdJump = FM->phase == FBP_GOAL;
    if (fbCrowdJump) h = 1.6f;
    fbFlashT = (int)(h * h * 5);
  }
  for (int i = 0; i < 2 * FB_NP; i++) {
    const FbPl& p = FM->pl[i];
    if (!p.on) {
      fbPlS[i] = 0, fbPlSY[i] = -1000;
      continue;
    }
    float sx, sy, s;
    fbProject(p.x, p.y, 0, sx, sy, s);
    fbPlSX[i] = sx, fbPlSY[i] = sy, fbPlS[i] = s;
    int h = (int)(FB_PLH * s * FB_ZK) + 1, w = h / 2 + 2;
    if (p.slide > 0 || p.stun > 0.3f) w = h + 2;
    fbObjs[fbObjN++] = FbObj{p.y, 0, (int16_t)i, (int16_t)(sx - w), (int16_t)(sy - h - 6), (int16_t)(sx + w), (int16_t)(sy + 3)};
  }
  const FbBall& b = FM->b;
  fbProject(b.x, b.y, b.z, fbBallSX, fbBallSY, fbBallS);
  float gx, gy, gs;
  fbProject(b.x, b.y, 0, gx, gy, gs);
  fbBallGY = gy;
  fbObjs[fbObjN++] = FbObj{b.y + 0.01f, 1, 0, (int16_t)(fbBallSX - 4), (int16_t)(fbBallSY - 4), (int16_t)(fbBallSX + 4), (int16_t)(gy + 3)};
  for (int g = 0; g < 2; g++) {
    float gxw = g ? FB_L : 0, ox = (g ? 1 : -1) * FB_GOAL_H * 0.82f;
    float ax, ay, as, bx, by, bs;
    fbProject(gxw + ox, FB_W / 2 - FB_GOAL_W / 2, FB_GOAL_H, ax, ay, as);
    fbProject(gxw, FB_W / 2 + FB_GOAL_W / 2, 0, bx, by, bs);
    float cx, cy, cs;
    fbProject(gxw + ox, FB_W / 2 + FB_GOAL_W / 2, 0, cx, cy, cs);
    float dx, dy, ds;
    fbProject(gxw, FB_W / 2 - FB_GOAL_W / 2, FB_GOAL_H, dx, dy, ds);
    int x0 = (int)fminf(fminf(ax, bx), fminf(cx, dx)) - 2, x1 = (int)fmaxf(fmaxf(ax, bx), fmaxf(cx, dx)) + 2;
    int y0 = (int)fminf(ay, dy) - 2, y1 = (int)fmaxf(by, cy) + 2;
    if (x1 < 0 || x0 >= FB_SW) continue;
    fbObjs[fbObjN++] = FbObj{FB_W / 2, 2, (int16_t)g, (int16_t)x0, (int16_t)y0, (int16_t)x1, (int16_t)y1};
  }
  // derinlik sırası (uzaktan yakına)
  for (int a = 1; a < fbObjN; a++)
    for (int c = a; c > 0 && fbObjs[c].depth < fbObjs[c - 1].depth; c--) {
      FbObj t = fbObjs[c];
      fbObjs[c] = fbObjs[c - 1], fbObjs[c - 1] = t;
    }
}

static inline void fbPut(uint16_t* row, int x, uint16_t c) {
  if ((unsigned)x < (unsigned)FB_SW) row[x] = c;
}
static inline void fbHSpan(uint16_t* row, int a, int b, uint16_t c) {
  if (a < 0) a = 0;
  if (b > FB_SW) b = FB_SW;
  for (int x = a; x < b; x++) row[x] = c;
}

// Zemin satırı: çim şeritleri, çizgiler, saha dışı, reklam panoları, tribün
static void fbGroundRow(int r, uint16_t* row) {
  int v = r + fbCam.o;
  if (v < 0) v = 0;
  if (v >= fbCam.n) v = fbCam.n - 1;
  float y = fbCam.rowY[v], s = fbCam.rowS[v];
  float yN = v + 1 < fbCam.n ? fbCam.rowY[v + 1] : y + 0.2f;  // satırın kapladığı derinlik [y, yN)
  float cx = fbCam.x;
  auto sxOf = [&](float wx) { return (int)floorf(FB_SW / 2 + (wx - cx) * s); };
  if (y < -5.2f) {  // tribün: koyu, kalabalık noktaları
    uint32_t h0 = (uint32_t)(r * 2654435761u);
    float wx0 = cx - FB_SW / 2 / s;
    for (int x = 0; x < FB_SW; x++) {
      int wx = (int)((wx0 + x / s) * 3.0f);
      uint32_t h = (uint32_t)(wx * 2246822519u) ^ h0;
      h ^= h >> 15;
      if (fbCrowdJump) h ^= (uint32_t)((fbFrameN >> 2) * 40503u) >> (h & 7);  // seyirci zıplıyor
      int k = (int)(h & 7);
      uint32_t f = (h * 2654435761u) ^ (uint32_t)(fbFrameN / 3) * 2246822519u;
      row[x] = (int)((f >> 22) & 1023) < fbFlashT ? (uint16_t)0xFFFF : fbStand[k];  // fotoğraf flaşı
    }
    return;
  }
  if (y < -3.0f) {  // reklam panoları: 8 m'lik bloklar
    float wx0 = cx - FB_SW / 2 / s;
    for (int x = 0; x < FB_SW; x++) {
      float wx = wx0 + x / s;
      int blk = (int)floorf(wx / 8.0f);
      int kind = ((blk * 7) % 5 + 5) % 5;
      float fr = wx / 8.0f - blk;
      bool letter = fr > 0.15f && fr < 0.85f && y > -4.6f && y < -3.6f && ((int)(fr * 16) % 3 != 0);
      row[x] = letter ? fbWhite : fbAd[kind];
    }
    return;
  }
  // çim: dünya x'e göre şeritler (5,25 m)
  int shade = (int)fbClamp((y + 3) / (FB_W + 6) * 31, 0, 31);
  float wx0 = cx - FB_SW / 2 / s;
  float stripe = FB_L / roundf(FB_L / 5.25f / 2) / 2;  // çift sayıda şerit
  int x = 0;
  while (x < FB_SW) {
    float wx = wx0 + x / s;
    int k = (int)floorf(wx / stripe);
    float edge = (k + 1) * stripe;
    int xe = (int)ceilf((edge - wx0) * s);
    if (xe <= x) xe = x + 1;
    uint16_t c = fbGrass[k & 1][shade];
    fbHSpan(row, x, xe, c);
    x = xe;
  }
  // saha dışı biraz koyu
  bool outY = y < 0 || y > FB_W;
  if (outY) {
    for (int i = 0; i < FB_SW; i++) row[i] = fbDarken(row[i], 13);
  } else {
    int a = sxOf(0), b = sxOf(FB_L);
    if (a > 0) for (int i = 0; i < std::min(a, FB_SW); i++) row[i] = fbDarken(row[i], 13);
    if (b < FB_SW) for (int i = std::max(0, b); i < FB_SW; i++) row[i] = fbDarken(row[i], 13);
  }
  uint16_t L = fbLine;
  auto onLine = [&](float ly) { return ly >= y && ly < yN; };
  // yatay çizgiler (derinlik sabit): taç çizgileri, ceza alanları, kale alanları
  if (onLine(0) || onLine(FB_W)) fbHSpan(row, sxOf(0), sxOf(FB_L) + 1, L);
  const float boxW = FB_BOX_W / 2, smallW = FB_SIX_W / 2, BL = FB_BOX_L, SL = FB_SIX_L;
  if (onLine(FB_W / 2 - boxW) || onLine(FB_W / 2 + boxW)) {
    fbHSpan(row, sxOf(0), sxOf(BL) + 1, L);
    fbHSpan(row, sxOf(FB_L - BL), sxOf(FB_L) + 1, L);
  }
  if (onLine(FB_W / 2 - smallW) || onLine(FB_W / 2 + smallW)) {
    fbHSpan(row, sxOf(0), sxOf(SL) + 1, L);
    fbHSpan(row, sxOf(FB_L - SL), sxOf(FB_L) + 1, L);
  }
  if (y < -0.1f || y > FB_W + 0.1f) return;
  // dikey çizgiler (x sabit), 1-2 piksel
  auto vline = [&](float wx) {
    int px = sxOf(wx);
    fbPut(row, px, L);
    if (s > 7.2f) fbPut(row, px + 1, L);
    if (s > 16.0f) fbPut(row, px + 2, L);
  };
  vline(0), vline(FB_L), vline(FB_L / 2);
  if (fabsf(y - FB_W / 2) <= boxW) vline(BL), vline(FB_L - BL);
  if (fabsf(y - FB_W / 2) <= smallW) vline(SL), vline(FB_L - SL);
  // daireler: orta yuvarlak, ceza yayları; satırın üst ve alt derinliğinde kesişim arası doldurulur
  auto circle = [&](float ccx, float ccy, float rad, float clipLo, float clipHi) {
    float d0 = y - ccy, d1 = yN - ccy;
    if (fminf(fabsf(d0), fabsf(d1)) > rad && d0 * d1 > 0) return;
    float h0 = fabsf(d0) < rad ? sqrtf(rad * rad - d0 * d0) : 0, h1 = fabsf(d1) < rad ? sqrtf(rad * rad - d1 * d1) : 0;
    float lo = fminf(h0, h1), hi = fmaxf(h0, h1);
    for (int sg = -1; sg <= 1; sg += 2) {
      float xa = fmaxf(clipLo, fminf(ccx + sg * lo, ccx + sg * hi)), xb = fminf(clipHi, fmaxf(ccx + sg * lo, ccx + sg * hi));
      if (xb < xa) continue;
      fbHSpan(row, sxOf(xa), sxOf(xb) + 1, L);
    }
  };
  circle(FB_L / 2, FB_W / 2, FB_CIRC, -1, FB_L + 1);
  if (FB_SPOT + FB_CIRC > BL) {  // ceza yayları: ceza alanının dışında kalan kısım
    circle(FB_SPOT, FB_W / 2, FB_CIRC, BL, FB_L);
    circle(FB_L - FB_SPOT, FB_W / 2, FB_CIRC, 0, FB_L - BL);
  }
  // nokta: santra ve penaltı
  if (onLine(FB_W / 2)) {
    fbPut(row, sxOf(FB_L / 2), L), fbPut(row, sxOf(FB_L / 2) + 1, L);
    fbPut(row, sxOf(FB_SPOT), L), fbPut(row, sxOf(FB_L - FB_SPOT), L);
  }
}

// Gölgeler: oyuncu ve top altında koyu elips
static void fbShadows(int r, uint16_t* row) {
  for (int i = 0; i < 2 * FB_NP; i++) {
    if (!FM->pl[i].on) continue;
    float sy = fbPlSY[i], s = fbPlS[i];
    float ry = s * 0.12f + 0.6f, rx = s * 0.42f;
    float dy = (r + 0.5f - sy) / ry;
    if (dy * dy >= 1) continue;
    float hw = rx * sqrtf(1 - dy * dy);
    int a = (int)(fbPlSX[i] - hw + 0.5f), b = (int)(fbPlSX[i] + hw + 0.5f);
    for (int x = std::max(0, a); x < std::min(FB_SW, b); x++) row[x] = fbDarken(row[x], 9);
  }
  // top gölgesi: yükseldikçe küçük ve soluk
  const FbBall& bl = FM->b;
  float rr = fbBallS * 0.22f + 0.6f;
  float dy = (r + 0.5f - fbBallGY) / (rr * 0.5f);
  if (dy * dy < 1) {
    float hw = rr * sqrtf(1 - dy * dy) * fmaxf(0.5f, 1 - bl.z * 0.08f);
    int k = (int)fminf(14, 9 + bl.z * 0.8f);
    for (int x = std::max(0, (int)(fbBallSX - hw)); x < std::min(FB_SW, (int)(fbBallSX + hw + 1)); x++) row[x] = fbDarken(row[x], k);
  }
}

// Oyuncu: ölçeklenmiş görsel (en yakın komşu)
static void fbDrawPlayerRow(int i, int r, uint16_t* row) {
  const FbPl& p = FM->pl[i];
  float s = fbPlS[i];
  bool down = p.slide > 0 || p.stun > 0.3f;
  int frame;
  if (p.slide > 0) frame = 5;
  else if (p.stun > 0.3f) frame = 6;
  else if (fbLen(p.vx, p.vy) < 0.6f) frame = 0;
  else frame = 1 + ((int)(p.anim * 1.4f) & 3);
  int H = (int)(FB_PLH * s * FB_ZK + 0.5f);
  if (H < 8) H = 8;
  int W = (H + 1) / 2;
  int baseY = (int)(fbPlSY[i] + 0.5f), topY = baseY - H;
  if (r < topY || r >= baseY) return;
  int v = (r - topY) * 16 / H;
  bool left = cosf(p.dir) < -0.05f;
  bool gk = p.slot == 0;
  int x0 = (int)(fbPlSX[i] - W / 2.0f + 0.5f);
  if (down) x0 = (int)(fbPlSX[i] - W + 0.5f);
  int ww = down ? 2 * W : W;
  int cols = down && frame == 6 ? 12 : 8;
  for (int x = 0; x < ww; x++) {
    int u = x * (down ? cols : 8) / ww;
    if (u >= cols) continue;
    int uu = left ? cols - 1 - u : u;
    if (cols == 8 || frame != 6) {
      if (uu >= 8) continue;
    } else if (uu >= (int)strlen(FB_SPR[frame][v])) continue;
    uint16_t c = fbSprPix(p, frame, uu, v, gk);
    if (c) fbPut(row, x0 + x, c);
  }
}

// Kontrol edilen oyuncunun başının üstünde büyük, koyu kenarlı aşağı ok (1. kumanda camgöbeği, 2. turuncu);
// hafifçe yukarı aşağı oynar. Bütün oyuncuların üstüne çizilir.
static void fbCursorGeom(int i, int& cx, int& apex, int& th) {
  float s = fbPlS[i];
  int H = (int)(FB_PLH * s * FB_ZK + 0.5f);
  if (H < 8) H = 8;
  th = std::max(6, std::min(12, H / 2));
  int bob = (fbFrameN / 6) % 4;
  bob = bob == 3 ? 1 : bob;  // 0 1 2 1
  cx = (int)(fbPlSX[i] + 0.5f);
  apex = (int)(fbPlSY[i] + 0.5f) - H - 2 - bob;  // okun ucu (alt) bu satırda
}
static void fbCursorRow(int r, uint16_t* row) {
  for (int c = 0; c < 2; c++) {
    int i = FM->ctrl[c];
    if (i < 0 || !FM->pl[i].on || FM->pl[i].human != c) continue;
    int cx, apex, th;
    fbCursorGeom(i, cx, apex, th);
    int top = apex - th;
    // güç göstergesi (vuruş tuşu basılıyken): okun üstünde, dolan çubuk; şutta kırmızıya döner
    bool shot;
    float pw = fbHeldPow(c, shot);
    if (pw >= 0 && r >= top - 8 && r < top - 3) {
      int hw = 14, x0 = cx - hw;
      if (r == top - 8 || r == top - 4) fbHSpan(row, x0 - 1, cx + hw + 1, fbCurEdge);
      else {
        fbPut(row, x0 - 1, fbCurEdge), fbPut(row, cx + hw, fbCurEdge);
        int fw = (int)(pw * 2 * hw + 0.5f);
        uint16_t col = fbPowC[pw < 0.5f ? 0 : (pw < 0.85f || !shot) ? 1 : 2];
        if (fw > 0) fbHSpan(row, x0, x0 + fw, col);
        fbHSpan(row, x0 + fw, cx + hw, fbCurEdge);
      }
      continue;
    }
    if (r < top - 1 || r > apex) continue;
    if (r == top - 1) {  // üst kenar
      fbHSpan(row, cx - th, cx + th + 1, fbCurEdge);
      continue;
    }
    int k = r - top;              // 0 (geniş) … th (uç)
    int hw = th - k;              // yarı genişlik
    fbHSpan(row, cx - hw - 1, cx + hw + 2, fbCurEdge);
    if (hw > 0 && r < apex) fbHSpan(row, cx - hw + (k == 0 ? 0 : 0), cx + hw + 1, fbHumC[c]);
  }
}

static void fbDrawBallRow(int r, uint16_t* row) {
  float rad = fmaxf(1.6f, fbBallS * 0.26f);
  float dy = r + 0.5f - fbBallSY;
  if (fabsf(dy) >= rad) return;
  float hw = sqrtf(rad * rad - dy * dy);
  int a = (int)(fbBallSX - hw + 0.5f), b = (int)(fbBallSX + hw + 0.5f);
  if (b <= a) b = a + 1;
  for (int x = a; x < b; x++) {
    // dönen desen: topun x'ine göre
    int ph = (int)(FM->b.x * 3 + FM->b.y * 2);
    bool dark = ((x + ph) & 3) == 0 && fabsf(dy) < rad * 0.5f;
    fbPut(row, x, dark ? fbBallD : fbBallC);
  }
}

// Kale: direkler, üst direk, ağ
static void fbDrawGoalRow(int g, int r, uint16_t* row) {
  float gx = g ? FB_L : 0, back = (g ? 1 : -1) * FB_GOAL_H * 0.82f;
  float y0 = FB_W / 2 - FB_GOAL_W / 2, y1 = FB_W / 2 + FB_GOAL_W / 2;
  uint16_t net = fbRgb(214, 220, 214), post = fbWhite;
  // ağ: arka düzlem (x = gx+back) ve tavan; dikdörtgen kafes
  for (int plane = 0; plane < 2; plane++) {
    float px = plane == 0 ? gx + back : gx;
    (void)px;
  }
  // arka ağ: y0..y1, z 0..H at x = gx+back
  {
    float ax, ay, as, bx, by, bs;
    fbProject(gx + back, y0, FB_GOAL_H * 0.8f, ax, ay, as);
    fbProject(gx + back, y1, 0, bx, by, bs);
    // satır r arka ağın içinde mi: derinlik doğrusal ara değer
    if (r >= ay && r <= by) {
      float t = (r - ay) / fmaxf(1, by - ay);
      float yy = y0 + (y1 - y0) * t;
      float s = fbScaleAt(yy);
      float sxc = FB_SW / 2 + (gx + back - fbCam.x) * s;
      float sxg = FB_SW / 2 + (gx - fbCam.x) * s;
      int a = (int)fminf(sxc, sxg), b = (int)fmaxf(sxc, sxg);
      for (int x = a; x <= b; x++)
        if (((x + r) % 3) == 0 || x == a || x == b) fbPut(row, x, net);
    }
  }
  // direkler: dikey çizgi
  for (int k = 0; k < 2; k++) {
    float yy = k ? y1 : y0;
    float sx, sy, s, tx, ty, ts;
    fbProject(gx, yy, 0, sx, sy, s);
    fbProject(gx, yy, FB_GOAL_H, tx, ty, ts);
    if (r >= (int)ty && r <= (int)sy) {
      int px = (int)(sx + 0.5f);
      fbPut(row, px, post);
      if (s > 7) fbPut(row, px + 1, post);
    }
  }
  // üst direk: iki direk tepesi arası (satıra göre ara değer)
  {
    float ax, ay, as, bx, by, bs;
    fbProject(gx, y0, FB_GOAL_H, ax, ay, as);
    fbProject(gx, y1, FB_GOAL_H, bx, by, bs);
    if (r >= (int)fminf(ay, by) && r <= (int)fmaxf(ay, by) + 1) {
      float t = fabsf(by - ay) < 1 ? 0.5f : (r - ay) / (by - ay);
      t = fbClamp(t, 0, 1);
      float x = ax + (bx - ax) * t;
      fbHSpan(row, (int)x - 1, (int)x + 2, post);
    }
  }
}

// Küçük harita (PES'teki gibi alt ortada): sahanın kuşbakışı, oyuncular nokta
static const int FB_MAP_W = 64, FB_MAP_H = 40, FB_MAP_X = (FB_SW - FB_MAP_W) / 2, FB_MAP_Y = FB_SH - FB_MAP_H - 3;
static bool fbShowMap = true;
static void fbMapRow(int r, uint16_t* row) {
  if (!fbShowMap || r < FB_MAP_Y || r >= FB_MAP_Y + FB_MAP_H) return;
  int my = r - FB_MAP_Y;
  for (int x = 0; x < FB_MAP_W; x++) {
    uint16_t& c = row[FB_MAP_X + x];
    bool edge = my == 0 || my == FB_MAP_H - 1 || x == 0 || x == FB_MAP_W - 1 || x == FB_MAP_W / 2;
    c = edge ? fbMix(c, fbWhite, 9) : fbDarken(c, 7);
  }
  // görünen bölge
  float hv = FB_SW / 2 / (FB_SN * fbCam.zoom);
  float vx0 = (fbCam.x - hv) / FB_L * FB_MAP_W, vx1 = (fbCam.x + hv) / FB_L * FB_MAP_W;
  if (my == 1 || my == FB_MAP_H - 2)
    for (int x = std::max(1, (int)vx0); x < std::min(FB_MAP_W - 1, (int)vx1); x++) row[FB_MAP_X + x] = fbMix(row[FB_MAP_X + x], fbWhite, 6);
  for (int i = 0; i < 2 * FB_NP; i++) {
    const FbPl& p = FM->pl[i];
    if (!p.on) continue;
    int px = (int)(p.x / FB_L * (FB_MAP_W - 2)) + 1, py = (int)(p.y / FB_W * (FB_MAP_H - 2)) + 1;
    if (py == my || py + 1 == my) {
      uint16_t c = p.human >= 0 ? fbHumC[p.human & 1] : fbPal[p.team].c1;
      fbPut(row, FB_MAP_X + px, c), fbPut(row, FB_MAP_X + px + 1, c);
    }
  }
  int bx = (int)(FM->b.x / FB_L * (FB_MAP_W - 2)) + 1, by = (int)(FM->b.y / FB_W * (FB_MAP_H - 2)) + 1;
  if (by == my || by + 1 == my) fbPut(row, FB_MAP_X + bx, fbWhite), fbPut(row, FB_MAP_X + bx + 1, fbWhite);
}

// [y0, y0+h) satırlarını buf'a çizer (buf: FB_SW × h)
static void fbRenderBand(int y0, int h, uint16_t* buf) {
  for (int k = 0; k < h; k++) {
    int r = y0 + k;
    uint16_t* row = buf + k * FB_SW;
    fbGroundRow(r, row);
    fbShadows(r, row);
    for (int o = 0; o < fbObjN; o++) {
      const FbObj& ob = fbObjs[o];
      if (r < ob.y0 || r > ob.y1 || ob.x1 < 0 || ob.x0 >= FB_SW) continue;
      if (ob.kind == 0) fbDrawPlayerRow(ob.idx, r, row);
      else if (ob.kind == 1) fbDrawBallRow(r, row);
      else fbDrawGoalRow(ob.idx, r, row);
    }
    fbCursorRow(r, row);
    fbMapRow(r, row);
  }
}
