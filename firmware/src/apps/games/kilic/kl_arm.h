#pragma once
// Gölge Kılıcı · ekrandaki kol ve kılıç. Telefonun duruşu (hareket tanımanın izlediği kılıç yönü) bir hedef
// olur; kılıç ve el ona yaylı ve sönümlü (biraz salınan, "bez bebek" gibi) yetişir. Kol omuzdan ele iki
// kemikle (ters kinematik) bağlanır. Her şey 3B'de hesaplanıp ekrana izdüşürülür: kılıç 360° her yöne
// dönebilir (ileri bakınca kısalır, yukarı kalkınca uzar). Görünüş piksel sanatı: kılıç BigWander
// NightBound uzun kılıçlarından (üç seçenek), kol parçaları aynı paletle bu oyun için çizildi; her görsel
// kendi kemiğine eğilip uzatılarak (dönüş + ölçek) satır satır basılır, tam ekran ara belleği gerekmez.
// Güçlendirmeler kılıçta ışıltı ve renk, kaybedilen her kalp kolda bir yara. Kol kalın ve silindir gibi
// gölgeli (ışık sol üstten); kenarlar arka planla karışır. Kılıcın yassı yüzü telefonun kendi ekseni etrafındaki
// dönüşünü izler: yüzü dönünce ön ve arka yüz (açık, koyu) değişir, yandan bakınca incelir, ışığa dönünce parlar.
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <algorithm>

static const float KLA_NEAR = 0.12f;
static const int KLA_BANDS = 28;  // 8 satırlık bant (oyun alanı 220 satır)

// Kalın doğru parçası: satırda, eksene uzaklığı h'den az olan x aralığı (iki doğrusal kısıtın kesişimi)
struct KlSeg {
  float x0, y0, dx, dy, len, nx, ny;
};
static inline KlSeg klSegMake(float ax, float ay, float bx, float by) {
  KlSeg s;
  s.x0 = ax, s.y0 = ay;
  float vx = bx - ax, vy = by - ay, l = sqrtf(vx * vx + vy * vy);
  if (l < 1e-3f) vx = 1, vy = 0, l = 1e-3f;
  s.len = l, s.dx = vx / l, s.dy = vy / l, s.nx = -s.dy, s.ny = s.dx;
  return s;
}
// a·x + b ∈ [lo, hi] aralığını [xa, xb] ile kesiştir
static inline bool klLinClip(float a, float b, float lo, float hi, float& xa, float& xb) {
  if (fabsf(a) < 1e-6f) return b >= lo && b <= hi;
  float p = (lo - b) / a, q = (hi - b) / a;
  if (p > q) std::swap(p, q);
  xa = std::max(xa, p), xb = std::min(xb, q);
  return xa < xb;
}
static inline bool klSegSpan(const KlSeg& s, float h, float yc, float& xa, float& xb) {
  xa = -1e6f, xb = 1e6f;
  float ry = yc - s.y0;
  return klLinClip(s.nx, s.ny * ry - s.nx * s.x0, -h, h, xa, xb) &&
         klLinClip(s.dx, s.dy * ry - s.dx * s.x0, 0, s.len, xa, xb);
}
// Dışbükey çokgen (n ≤ 6): satırdaki x aralığı
struct KlPoly {
  float x[6], y[6];
  uint8_t n;
};
static bool klPolySpan(const KlPoly& p, float yc, float& xa, float& xb) {
  xa = 1e6f, xb = -1e6f;
  for (int i = 0; i < p.n; i++) {
    int j = i + 1 == p.n ? 0 : i + 1;
    float y0 = p.y[i], y1 = p.y[j];
    if ((yc < y0) == (yc < y1)) continue;
    float x = p.x[i] + (yc - y0) * (p.x[j] - p.x[i]) / (y1 - y0);
    xa = std::min(xa, x), xb = std::max(xb, x);
  }
  return xa < xb;
}
static inline bool klCircSpan(float cx, float cy, float r, float yc, float& xa, float& xb) {
  float dy = yc - cy;
  if (dy * dy >= r * r) return false;
  float h = sqrtf(r * r - dy * dy);
  xa = cx - h, xb = cx + h;
  return true;
}

enum KlArmMat : uint8_t { KAM_SLEEVE, KAM_IRON, KAM_GLOVE, KAM_GRIP, KAM_GOLD, KAM_STEEL, KAM_N };
enum : uint8_t { KAF_FLAME = 1, KAF_TIME = 2, KAF_BLOOD = 4, KAF_SOUL = 8, KAF_POTION = 16, KAF_SHIELD = 32, KAF_HOLY = 64,
                 KAF_SHADOW = 128 };
enum : uint8_t { KAP_NONE, KAP_FIRE, KAP_ICE, KAP_BOLT };  // demircideki kılıç yolu
static const uint8_t KLA_BAY[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};

struct KlArmBone {  // ekranda konik kemik: eksen + iki uç yarıçapı
  KlSeg ax;
  KlPoly q;
  float r0, r1;
  bool on;
};
struct KlArm {
  // fizik (3B, metre; x sağ, y yukarı, z ileri; göz başlangıç)
  float b[3] = {0, 0, 1}, bv[3] = {0, 0, 0};          // kılıç yönü ve açısal hızı
  float h[3] = {0.17f, -0.26f, 0.44f}, hv[3] = {0, 0, 0};  // el
  float tgt[3] = {0, 0, 1};                           // hedef kılıç yönü
  float side[3] = {1, 0, 0}, sideTgt[3] = {1, 0, 0};  // kılıcın yassı yüzünün normali (şimdiki, hedef)
  uint32_t lastMs = 0;
  bool on = false, wasOn = false;
  uint8_t fx = 0, wounds = 0, scars = 0;
  uint8_t path = 0, pathLv = 0;  // demirci yolu (alev, buz, şimşek) ve düzeyi
  bool swordFront = true;        // kılıç yumruğun önünde (geriye dönünce arkada; eşikte titremesin)
  float wf = 1;                  // kılıcın görünen eni (yandan bakınca incelir)
  uint8_t face = 0;              // 0 ön yüz, 1 arka yüz
  float glint = 0, glintPos = 0.5f;
  // bu karenin ekran şekilleri
  KlArmBone upper, fore, grip;
  float elbX, elbY, elbR, fistX, fistY, fistR, pomX, pomY, pomR;
  KlPoly guard, blade, glow;
  KlSeg bAx;  // kılıç ekseni (siperden uca)
  float bw0, bw1;
  KlPoly trail[8];
  uint8_t trailA[8], trailN = 0;
  float histT[6][4];  // geçmiş: orta x,y uç x,y
  uint32_t histAt[6];
  uint8_t histN = 0;
  KlSeg wound[6];
  uint8_t woundOn[6];  // 0 yok, 1 yara (ön kol), 2 yara (üst kol), 3 iz (ön), 4 iz (üst)
  int16_t x0, y0, x1, y1;   // kaplama
  int16_t spanCur[KLA_BANDS][2], spanPrev[KLA_BANDS][2];
  uint32_t sig = 0, prevSig = 1;
  uint32_t frame = 0;
  // renk tabloları (ekran bayt sırası)
  uint16_t lut[KAM_N][16];
  uint16_t bladeLut[16], edgeLit, edgeDark, fuller, glowC[4];
  uint16_t lutFx = 0xFFFF;
  uint8_t lutSword = 0xFF;
  uint8_t sword = 0;  // seçili kılıç görseli (0-2)
  uint16_t swPal[3][16];      // ekran bayt sırası: kılıç ön yüz, arka yüz, parıltı (güçlendirmeyle boyanmış)
  uint16_t armPal[3][3][16];  // ön kol, üst kol, yumruk × (koyu, orta, aydınlık)
  float pxG, pxT;     // kılıç görselinin bir pikseli ekranda: siperde, uçta
};

// Yeni oyun: kol hazır duruşta, yarasız (yığında büyük bir geçici nesne kurmadan)
static void klArmReset(KlArm& A) {
  memset((void*)&A, 0, sizeof A);
  A.b[2] = 1, A.tgt[2] = 1;
  A.h[0] = 0.17f, A.h[1] = -0.26f, A.h[2] = 0.44f;
  A.prevSig = 1;
  A.lutFx = 0xFFFF;
  A.side[0] = A.sideTgt[0] = 1;
  A.swordFront = true;
  A.wf = 1;
}

static inline uint16_t klaSw(uint16_t c) { return (uint16_t)(c << 8 | c >> 8); }
// Ton eğrisi (menüde Ton: Koyu/Orta/Açık): sahne renkleri ekrana gitmeden bu tablodan geçer. Kartın ST7789
// paneli koyu ve orta tonları bilgisayar ekranından çok daha açık gösteriyor (4. tur denemesi: duvarlar beyaz,
// sis açık leylak). Tablo çizicinin belleğinde (KlGfx::tone); yokken renk olduğu gibi kalır.
static const uint8_t* klToneT = nullptr;
static inline uint16_t klaRgbT(float r, float g, float b) {
  int R = (int)fminf(255, fmaxf(0, r)), G = (int)fminf(255, fmaxf(0, g)), B = (int)fminf(255, fmaxf(0, b));
  if (klToneT) R = klToneT[R], G = klToneT[G], B = klToneT[B];
  return rgbn((uint8_t)R, (uint8_t)G, (uint8_t)B);
}
static inline uint16_t klaMix(uint16_t a, uint16_t b, int t) {  // ekran sırası iki renk, t/16
  uint16_t A = klaSw(a), B = klaSw(b);
  int r = ((A >> 11) * (16 - t) + (B >> 11) * t) >> 4, g = (((A >> 5) & 63) * (16 - t) + ((B >> 5) & 63) * t) >> 4,
      bl = ((A & 31) * (16 - t) + (B & 31) * t) >> 4;
  return klaSw((uint16_t)(r << 11 | g << 5 | bl));
}
static inline uint32_t klaHash(uint32_t x) {
  x ^= x >> 16;
  x *= 0x7feb352dU;
  x ^= x >> 15;
  x *= 0x846ca68bU;
  x ^= x >> 16;
  return x;
}

static const uint8_t KLA_SWORD[3] = {KS_SWORD0, KS_SWORD1, KS_SWORD2};
static const float KLA_SPX = 0.0206f;  // kılıç görselinin bir pikseli (m): uç-siper 35 piksel ≈ 0,72 m
static void klArmLuts(KlArm& A) {
  uint16_t key = (uint16_t)(A.fx | A.path << 8 | A.pathLv << 10);
  if (A.lutFx == key && A.lutSword == A.sword) return;
  A.lutFx = key;
  A.lutSword = A.sword;
  // Görsel paletleri: koridor karanlık, ön plandaki kol ve kılıç meşale ışığında biraz açılır
  auto lift = [](uint16_t c, float k, float tr, float tg, float tb, float tw) {
    float r = ((c >> 11) & 31) * 255 / 31.0f, g = ((c >> 5) & 63) * 255 / 63.0f, b = (c & 31) * 255 / 31.0f;
    r = r * k * (1 - tw) + tr * tw * (0.35f + r / 255.0f), g = g * k * (1 - tw) + tg * tw * (0.35f + g / 255.0f),
    b = b * k * (1 - tw) + tb * tw * (0.35f + b / 255.0f);
    return klaSw(klaRgbT(r, g, b));
  };
  {
    float tr = 0, tg = 0, tb = 0, tw = 0;
    if (A.fx & KAF_FLAME) tr = 255, tg = 120, tb = 30, tw = 0.42f;
    else if (A.fx & KAF_TIME) tr = 150, tg = 205, tb = 255, tw = 0.40f;
    else if (A.fx & KAF_BLOOD) tr = 230, tg = 40, tb = 40, tw = 0.36f;
    else if (A.fx & KAF_SOUL) tr = 120, tg = 240, tb = 255, tw = 0.30f;
    else if (A.fx & KAF_POTION) tr = 130, tg = 255, tb = 150, tw = 0.22f;
    else if (A.fx & KAF_HOLY) tr = 255, tg = 236, tb = 160, tw = 0.36f;
    else if (A.fx & KAF_SHADOW) tr = 150, tg = 80, tb = 230, tw = 0.36f;
    else if (A.path == KAP_FIRE) tr = 255, tg = 110, tb = 30, tw = 0.16f + 0.08f * A.pathLv;
    else if (A.path == KAP_ICE) tr = 140, tg = 220, tb = 255, tw = 0.16f + 0.08f * A.pathLv;
    else if (A.path == KAP_BOLT) tr = 255, tg = 240, tb = 140, tw = 0.14f + 0.07f * A.pathLv;
    const uint16_t* sp = KL_SPR[KLA_SWORD[A.sword % 3]].pal;
    for (int i = 0; i < 16; i++) {
      // yalnız metal (gri) tonlar boyanır; kabza ve siperin deri/bakırı kalır
      uint16_t c = sp[i];
      int r5 = (c >> 11) & 31, b5 = c & 31;
      bool metal = abs(r5 - b5) <= 2 && r5 >= 8;
      A.swPal[0][i] = lift(c, metal ? 1.55f : 1.3f, tr, tg, tb, metal ? tw : 0);
      A.swPal[1][i] = lift(c, metal ? 0.95f : 1.0f, tr, tg, tb, metal ? tw * 0.7f : 0);  // arka yüz gölgede
      A.swPal[2][i] = metal ? klaMix(A.swPal[0][i], klaSw(rgbn(255, 255, 250)), 10) : A.swPal[0][i];
    }
    static const uint8_t AS[3] = {KS_ARM_FORE, KS_ARM_SLEEVE, KS_ARM_FIST};
    static const float SK[3] = {0.72f, 1.12f, 1.45f};
    for (int k = 0; k < 3; k++)
      for (int s = 0; s < 3; s++)
        for (int i = 0; i < 16; i++) A.armPal[k][s][i] = lift(KL_SPR[AS[k]].pal[i], 1.35f * SK[s], 255, 170, 90, s == 2 ? 0.12f : 0.06f);
  }
  static const uint8_t BASE[KAM_N][3] = {{70, 50, 38}, {78, 84, 98}, {84, 56, 36}, {74, 46, 30}, {200, 156, 60}, {178, 188, 202}};
  for (int m = 0; m < KAM_N; m++)
    for (int i = 0; i < 16; i++) {
      float v = (i + 0.5f) / 8.0f - 1.0f;                    // -1..1 eksenden uzaklık
      float s = sqrtf(fmaxf(0, 1 - v * v)) * 0.72f + 0.28f;  // silindir
      s += 0.30f * fmaxf(0, -v) * (1 - fabsf(v));            // ışık sol üstten
      A.lut[m][i] = klaSw(klaRgbT(BASE[m][0] * s * 1.15f, BASE[m][1] * s * 1.15f, BASE[m][2] * s * 1.15f));
    }
  // kılıç: çelik, güçlendirmeye göre renk
  float tr = 0, tg = 0, tb = 0, tw = 0;
  if (A.fx & KAF_FLAME) tr = 255, tg = 130, tb = 40, tw = 0.45f;
  else if (A.fx & KAF_TIME) tr = 150, tg = 205, tb = 255, tw = 0.35f;
  else if (A.fx & KAF_POTION) tr = 140, tg = 255, tb = 160, tw = 0.18f;
  for (int i = 0; i < 16; i++) {
    float v = (i + 0.5f) / 8.0f - 1.0f;
    float s = v < 0 ? 0.95f - 0.25f * (1 + v) : 0.62f - 0.25f * v;  // iki yüz: sol açık, sağ koyu
    float r = 186 * s, g = 194 * s, bb = 210 * s;
    r = r * (1 - tw) + tr * tw * s * 1.2f, g = g * (1 - tw) + tg * tw * s * 1.2f, bb = bb * (1 - tw) + tb * tw * s * 1.2f;
    A.bladeLut[i] = klaSw(klaRgbT(r, g, bb));
  }
  A.edgeLit = klaSw((A.fx & KAF_BLOOD) ? rgbn(235, 40, 40) : (A.fx & KAF_SOUL) ? rgbn(170, 250, 255) : rgbn(246, 250, 255));
  A.edgeDark = klaSw((A.fx & KAF_BLOOD) ? rgbn(150, 16, 20) : rgbn(130, 138, 152));
  A.fuller = klaSw((A.fx & KAF_BLOOD) ? rgbn(120, 20, 24) : rgbn(92, 100, 116));
  if (A.fx & KAF_FLAME) {
    A.glowC[0] = klaSw(rgbn(255, 70, 10)), A.glowC[1] = klaSw(rgbn(255, 150, 30)), A.glowC[2] = klaSw(rgbn(255, 220, 110));
    A.glowC[3] = klaSw(rgbn(200, 40, 10));
  } else if (A.fx & KAF_SOUL) {
    A.glowC[0] = A.glowC[3] = klaSw(rgbn(60, 200, 240)), A.glowC[1] = klaSw(rgbn(120, 240, 255)), A.glowC[2] = klaSw(rgbn(210, 255, 255));
  } else if (A.fx & KAF_TIME) {
    A.glowC[0] = A.glowC[3] = klaSw(rgbn(90, 140, 230)), A.glowC[1] = klaSw(rgbn(140, 190, 255)), A.glowC[2] = klaSw(rgbn(200, 230, 255));
  } else if (A.fx & KAF_BLOOD) {
    A.glowC[0] = A.glowC[3] = klaSw(rgbn(120, 0, 0)), A.glowC[1] = klaSw(rgbn(180, 20, 20)), A.glowC[2] = klaSw(rgbn(230, 50, 40));
  } else if (A.fx & KAF_HOLY) {
    A.glowC[0] = A.glowC[3] = klaSw(rgbn(230, 190, 80)), A.glowC[1] = klaSw(rgbn(255, 230, 140)), A.glowC[2] = klaSw(rgbn(255, 250, 220));
  } else if (A.fx & KAF_SHADOW) {
    A.glowC[0] = A.glowC[3] = klaSw(rgbn(70, 20, 120)), A.glowC[1] = klaSw(rgbn(130, 60, 210)), A.glowC[2] = klaSw(rgbn(200, 150, 255));
  } else if (!(A.fx & KAF_POTION) && A.path == KAP_FIRE) {
    A.glowC[0] = klaSw(rgbn(255, 70, 10)), A.glowC[1] = klaSw(rgbn(255, 140, 40)), A.glowC[2] = klaSw(rgbn(255, 210, 110)), A.glowC[3] = klaSw(rgbn(180, 40, 10));
  } else if (!(A.fx & KAF_POTION) && A.path == KAP_ICE) {
    A.glowC[0] = A.glowC[3] = klaSw(rgbn(120, 190, 240)), A.glowC[1] = klaSw(rgbn(170, 225, 255)), A.glowC[2] = klaSw(rgbn(235, 250, 255));
  } else if (!(A.fx & KAF_POTION) && A.path == KAP_BOLT) {
    A.glowC[0] = A.glowC[3] = klaSw(rgbn(120, 160, 255)), A.glowC[1] = klaSw(rgbn(255, 245, 160)), A.glowC[2] = klaSw(rgbn(255, 255, 255));
  } else {
    A.glowC[0] = A.glowC[3] = klaSw(rgbn(60, 200, 90)), A.glowC[1] = klaSw(rgbn(120, 255, 140)), A.glowC[2] = klaSw(rgbn(220, 255, 220));
  }
}

// ---- Fizik ----
static inline void klaNorm(float* v) {
  float l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
  if (l > 1e-6f) v[0] /= l, v[1] /= l, v[2] /= l;
}
static void klArmStep(KlArm& A, float dt) {
  const float K = 900, C = 27;  // ω ≈ 30/sn, sönüm 0,45: hedefi biraz aşıp geri gelir
  for (int i = 0; i < 3; i++) {
    A.bv[i] += (K * (A.tgt[i] - A.b[i]) - C * A.bv[i]) * dt;
    A.b[i] += A.bv[i] * dt;
  }
  klaNorm(A.b);
  float rd = A.bv[0] * A.b[0] + A.bv[1] * A.b[1] + A.bv[2] * A.b[2];
  for (int i = 0; i < 3; i++) A.bv[i] -= rd * A.b[i];
  // el kılıcın gittiği yana kayar; biraz ağırdır (gecikir)
  float ht[3] = {0.17f + 0.15f * A.b[0], -0.26f + 0.12f * A.b[1] - 0.02f * (1 - fabsf(A.b[1])), 0.44f + 0.07f * (A.b[2] - 1)};
  if (A.fx & KAF_SHIELD) ht[0] -= 0.06f, ht[2] -= 0.04f;  // kalkanda kol göğse yakın
  const float K2 = 400, C2 = 20;
  for (int i = 0; i < 3; i++) {
    A.hv[i] += (K2 * (ht[i] - A.h[i]) - C2 * A.hv[i]) * dt;
    A.h[i] += A.hv[i] * dt;
  }
}
static void klArmKick(KlArm& A, float x, float y, float z) {
  A.bv[0] += x, A.bv[1] += y, A.bv[2] += z;
}
static void klArmJolt(KlArm& A, float x, float y, float z) {
  A.hv[0] += x, A.hv[1] += y, A.hv[2] += z;
}
static void klArmPhysics(KlArm& A, uint32_t nowMs) {
  uint32_t el = A.lastMs ? nowMs - A.lastMs : 16;
  A.lastMs = nowMs;
  if (el > 50) el = 50;
  while (el >= 4) klArmStep(A, 0.004f), el -= 4;
  if (el) klArmStep(A, el / 1000.0f);
}

// ---- İzdüşüm ve şekiller ----
static inline void klaProj(const float* p, float& sx, float& sy) {
  float z = fmaxf(p[2], KLA_NEAR);
  sx = KL_SW / 2 + KL_FOC * p[0] / z;
  sy = KL_HY - KL_FOC * p[1] / z;
}
static inline float klaPx(float r, float z) { return KL_FOC * r / fmaxf(z, KLA_NEAR); }
// Yakın düzlemin arkasındaki ucu kırp
static bool klaClipSeg(float* a, float* b) {
  if (a[2] < KLA_NEAR && b[2] < KLA_NEAR) return false;
  float* p = a[2] < KLA_NEAR ? a : b[2] < KLA_NEAR ? b : nullptr;
  if (p) {
    float* q = p == a ? b : a;
    float t = (KLA_NEAR - p[2]) / (q[2] - p[2]);
    for (int i = 0; i < 3; i++) p[i] += (q[i] - p[i]) * t;
  }
  return true;
}
static void klaBone(KlArmBone& B, float* a, float* b, float ra, float rb) {
  B.on = klaClipSeg(a, b);
  if (!B.on) return;
  float ax, ay, bx, by;
  klaProj(a, ax, ay);
  klaProj(b, bx, by);
  B.r0 = klaPx(ra, a[2]), B.r1 = klaPx(rb, b[2]);
  B.ax = klSegMake(ax, ay, bx, by);
  float nx = B.ax.nx, ny = B.ax.ny;
  B.q.n = 4;
  B.q.x[0] = ax + nx * B.r0, B.q.y[0] = ay + ny * B.r0;
  B.q.x[1] = bx + nx * B.r1, B.q.y[1] = by + ny * B.r1;
  B.q.x[2] = bx - nx * B.r1, B.q.y[2] = by - ny * B.r1;
  B.q.x[3] = ax - nx * B.r0, B.q.y[3] = ay - ny * B.r0;
}
// Kemik üzerinde yerel (u boyunca 0..1, v enine -1..1) bir nokta → ekran
static void klaOnBone(const KlArmBone& B, float u, float v, float& x, float& y) {
  float r = B.r0 + (B.r1 - B.r0) * u;
  x = B.ax.x0 + B.ax.dx * B.ax.len * u + B.ax.nx * r * v;
  y = B.ax.y0 + B.ax.dy * B.ax.len * u + B.ax.ny * r * v;
}

static void klArmBuild(KlArm& A, uint32_t nowMs) {
  A.frame++;
  klArmLuts(A);
  // omuz → dirsek → el (iki kemik); dirsek dışa ve aşağı
  const float S[3] = {0.30f, -0.36f, 0.0f}, L1 = 0.30f, L2 = 0.28f;
  float d[3] = {A.h[0] - S[0], A.h[1] - S[1], A.h[2] - S[2]};
  float dl = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
  float dc = fminf(fmaxf(dl, fabsf(L1 - L2) + 0.03f), (L1 + L2) * 0.98f);
  float u[3] = {d[0] / dl, d[1] / dl, d[2] / dl};
  float H[3] = {S[0] + u[0] * dc, S[1] + u[1] * dc, S[2] + u[2] * dc};
  float a = (L1 * L1 - L2 * L2 + dc * dc) / (2 * dc), hh = sqrtf(fmaxf(0, L1 * L1 - a * a));
  float pole[3] = {0.45f, -1.0f, -0.2f};
  float pd = pole[0] * u[0] + pole[1] * u[1] + pole[2] * u[2];
  for (int i = 0; i < 3; i++) pole[i] -= pd * u[i];
  klaNorm(pole);
  float E[3] = {S[0] + u[0] * a + pole[0] * hh, S[1] + u[1] * a + pole[1] * hh, S[2] + u[2] * a + pole[2] * hh};
  float s0[3], s1[3];
  memcpy(s0, S, 12), memcpy(s1, E, 12);
  klaBone(A.upper, s0, s1, 0.084f, 0.072f);  // kalın kol: omuz geniş, bileğe incelir
  memcpy(s0, E, 12), memcpy(s1, H, 12);
  klaBone(A.fore, s0, s1, 0.076f, 0.056f);
  float ez = fmaxf(E[2], KLA_NEAR);
  klaProj(E, A.elbX, A.elbY);
  A.elbR = klaPx(0.072f, ez);
  klaProj(H, A.fistX, A.fistY);
  A.fistR = klaPx(0.06f, H[2]);
  // kılıç: kabza elde, siper önde, uç L ötede
  const float* b = A.b;
  // Yassı yüz: hedefe yumuşakça döner, kılıca dik tutulur. Görünen en: yüzün eninin bakış doğrultusuna
  // dikliği; ön/arka yüz: normalin göze bakıp bakmadığı; parıltı: yüz ışıkla göz arasına dönünce.
  {
    float* n = A.side;
    for (int i = 0; i < 3; i++) n[i] += (A.sideTgt[i] - n[i]) * 0.45f;
    float d = n[0] * b[0] + n[1] * b[1] + n[2] * b[2];
    for (int i = 0; i < 3; i++) n[i] -= d * b[i];
    float l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
    if (l < 1e-3f) {  // kılıç tam yüz doğrultusunda: herhangi bir dik
      n[0] = -b[1], n[1] = b[0], n[2] = 0;
      if (fabsf(b[2]) > 0.9f) n[0] = 1, n[1] = 0, n[2] = -b[0] * b[2];
      klaNorm(n);
    } else
      for (int i = 0; i < 3; i++) n[i] /= l;
    float M[3] = {H[0] + b[0] * 0.4f, H[1] + b[1] * 0.4f, H[2] + b[2] * 0.4f};
    klaNorm(M);
    float w[3] = {b[1] * n[2] - b[2] * n[1], b[2] * n[0] - b[0] * n[2], b[0] * n[1] - b[1] * n[0]};  // yüzün eni
    float wv = w[0] * M[0] + w[1] * M[1] + w[2] * M[2];
    A.wf = fmaxf(0.3f, sqrtf(fmaxf(0, 1 - wv * wv)));
    float nv = -(n[0] * M[0] + n[1] * M[1] + n[2] * M[2]);  // göze bakan yüz
    if (nv > 0.12f) A.face = 0;
    else if (nv < -0.12f) A.face = 1;
    float sg = A.face ? -1.0f : 1.0f;
    // yarı vektör: ışık (sol üst, gözün yanından) + göz
    float Hh[3] = {-0.42f - M[0], 0.62f - M[1], -0.66f - M[2]};
    klaNorm(Hh);
    float sp = sg * (n[0] * Hh[0] + n[1] * Hh[1] + n[2] * Hh[2]);
    float g2 = fmaxf(0, sp);
    g2 *= g2, g2 *= g2, g2 *= g2;
    A.glint = g2;
    A.glintPos = 0.5f + 0.3f * (n[0] * 0.8f - n[1] * 0.6f) * sg;
  }
  float G[3], T[3], P[3];
  for (int i = 0; i < 3; i++) G[i] = H[i] + b[i] * 0.05f, T[i] = H[i] + b[i] * 0.78f, P[i] = H[i] - b[i] * 0.09f;
  klaProj(P, A.pomX, A.pomY);
  A.pomR = klaPx(0.017f, P[2]);
  memcpy(s0, P, 12), memcpy(s1, G, 12);
  klaBone(A.grip, s0, s1, 0.016f, 0.016f);
  float gx, gy, tx, ty;
  memcpy(s0, G, 12), memcpy(s1, T, 12);
  bool bon = klaClipSeg(s0, s1);
  klaProj(s0, gx, gy);
  klaProj(s1, tx, ty);
  A.bAx = klSegMake(gx, gy, tx, ty);
  A.pxG = klaPx(KLA_SPX, s0[2]), A.pxT = klaPx(KLA_SPX, s1[2]);
  A.bw0 = 1.3f * A.pxG * A.wf, A.bw1 = 1.0f * A.pxT * A.wf;  // görseldeki ağzın yarı eni (ışıltı ve kirli alan)
  float nx = A.bAx.nx, ny = A.bAx.ny, L = A.bAx.len, sx = gx + A.bAx.dx * L * 0.86f, sy = gy + A.bAx.dy * L * 0.86f;
  float w86 = A.bw0 + (A.bw1 - A.bw0) * 0.86f;
  A.blade.n = bon ? 5 : 0;
  A.blade.x[0] = gx + nx * A.bw0, A.blade.y[0] = gy + ny * A.bw0;
  A.blade.x[1] = sx + nx * w86, A.blade.y[1] = sy + ny * w86;
  A.blade.x[2] = tx, A.blade.y[2] = ty;
  A.blade.x[3] = sx - nx * w86, A.blade.y[3] = sy - ny * w86;
  A.blade.x[4] = gx - nx * A.bw0, A.blade.y[4] = gy - ny * A.bw0;
  // ışıltı: kılıcın dışa doğru genişletilmişi
  bool glow = ((A.fx & (KAF_FLAME | KAF_SOUL | KAF_TIME | KAF_BLOOD | KAF_POTION | KAF_HOLY | KAF_SHADOW)) || A.path) && bon;
  A.glow.n = glow ? 5 : 0;
  if (glow) {  // kılıcın her yanına g piksel; alev uca doğru uzar ve titrer
    bool flame = (A.fx & KAF_FLAME) || (!(A.fx & ~KAF_SHIELD) && A.path == KAP_FIRE && A.pathLv >= 2);
    float g = flame ? 6.0f : (A.fx & ~KAF_SHIELD) ? 3.0f : 1.5f + 0.6f * A.pathLv, dx = A.bAx.dx, dy = A.bAx.dy;
    float tipX = flame ? 8 + (klaHash(A.frame / 2) & 15) : g + 1;
    float w0 = A.bw0 + g * 0.6f, w1 = w86 + g;
    A.glow.x[0] = gx + nx * w0 + dx * 2, A.glow.y[0] = gy + ny * w0 + dy * 2;
    A.glow.x[1] = sx + nx * w1, A.glow.y[1] = sy + ny * w1;
    A.glow.x[2] = tx + dx * tipX, A.glow.y[2] = ty + dy * tipX;
    A.glow.x[3] = sx - nx * w1, A.glow.y[3] = sy - ny * w1;
    A.glow.x[4] = gx - nx * w0 + dx * 2, A.glow.y[4] = gy - ny * w0 + dy * 2;
  }
  if (A.b[2] > -0.1f) A.swordFront = true;  // eşikte gidip gelmesin
  else if (A.b[2] < -0.32f) A.swordFront = false;
  // siper: kılıca dik
  float gl = 6.5f * A.pxG * A.wf, gt = std::max(2.0f, 2.2f * A.pxG);  // görseldeki siper: ±6 piksel, 3 satır
  float ex = nx * gl, ey = ny * gl, fx = A.bAx.dx * gt, fy = A.bAx.dy * gt;
  A.guard.n = bon ? 4 : 0;
  A.guard.x[0] = gx + ex - fx, A.guard.y[0] = gy + ey - fy;
  A.guard.x[1] = gx + ex + fx, A.guard.y[1] = gy + ey + fy;
  A.guard.x[2] = gx - ex + fx, A.guard.y[2] = gy - ey + fy;
  A.guard.x[3] = gx - ex - fx, A.guard.y[3] = gy - ey - fy;
  // iz: son ~110 ms'deki kılıç (ortadan uca) şeritleri
  float mx = gx + A.bAx.dx * L * 0.35f, my = gy + A.bAx.dy * L * 0.35f;
  if (A.histN && bon) {
    float ddx = tx - A.histT[0][2], ddy = ty - A.histT[0][3];
    if (ddx * ddx + ddy * ddy < 25) A.histN = 0;  // yavaş: iz yok
  }
  if (bon) {
    memmove(A.histT + 1, A.histT, sizeof(A.histT[0]) * 5);
    memmove(A.histAt + 1, A.histAt, sizeof(A.histAt[0]) * 5);
    A.histT[0][0] = mx, A.histT[0][1] = my, A.histT[0][2] = tx, A.histT[0][3] = ty;
    A.histAt[0] = nowMs;
    if (A.histN < 6) A.histN++;
  }
  while (A.histN > 1 && nowMs - A.histAt[A.histN - 1] > 110) A.histN--;
  A.trailN = 0;
  for (int i = 0; i + 1 < A.histN && A.trailN < 8; i++) {
    const float *p = A.histT[i], *q = A.histT[i + 1];
    uint8_t al = (uint8_t)std::max(2, 11 - 3 * i);
    KlPoly& t1 = A.trail[A.trailN];
    t1.n = 3, t1.x[0] = p[0], t1.y[0] = p[1], t1.x[1] = p[2], t1.y[1] = p[3], t1.x[2] = q[2], t1.y[2] = q[3];
    A.trailA[A.trailN++] = al;
    KlPoly& t2 = A.trail[A.trailN];
    t2.n = 3, t2.x[0] = p[0], t2.y[0] = p[1], t2.x[1] = q[2], t2.y[1] = q[3], t2.x[2] = q[0], t2.y[2] = q[1];
    A.trailA[A.trailN++] = (uint8_t)(al * 2 / 3);
  }
  // yaralar (kaybedilen kalp başına) ve izler (iksirle geri gelenler)
  // ön kolun ekranda görünen (bileğe yakın) kısmında; üçüncüsü üst kolda
  static const float WU[3][3] = {{1, 0.80f, 0.05f}, {1, 0.64f, -0.30f}, {2, 0.80f, 0.15f}};  // kemik, u, v
  static const float SU[3][3] = {{1, 0.72f, 0.45f}, {1, 0.56f, 0.30f}, {2, 0.66f, -0.30f}};
  for (int i = 0; i < 6; i++) {
    bool sc = i >= 3;
    const float* w = sc ? SU[i - 3] : WU[i];
    A.woundOn[i] = 0;
    if ((!sc && i >= A.wounds) || (sc && i - 3 >= A.scars)) continue;
    const KlArmBone& B = w[0] == 1 ? A.fore : A.upper;
    if (!B.on) continue;
    float x0, y0, x1, y1;
    klaOnBone(B, w[1] - 0.05f, w[2] - 0.5f, x0, y0);
    klaOnBone(B, w[1] + 0.05f, w[2] + 0.5f, x1, y1);
    A.wound[i] = klSegMake(x0, y0, x1, y1);
    A.woundOn[i] = (uint8_t)((sc ? 3 : 1) + (w[0] == 2));
  }
  // kaplama ve görünüm imzası
  float X0 = 1e6f, Y0 = 1e6f, X1 = -1e6f, Y1 = -1e6f;
  auto addP = [&](const KlPoly& p, float pad) {
    for (int i = 0; i < p.n; i++)
      X0 = fminf(X0, p.x[i] - pad), X1 = fmaxf(X1, p.x[i] + pad), Y0 = fminf(Y0, p.y[i] - pad), Y1 = fmaxf(Y1, p.y[i] + pad);
  };
  auto addC = [&](float x, float y, float r) { X0 = fminf(X0, x - r), X1 = fmaxf(X1, x + r), Y0 = fminf(Y0, y - r), Y1 = fmaxf(Y1, y + r); };
  if (A.upper.on) addP(A.upper.q, 1);
  if (A.fore.on) addP(A.fore.q, 1);
  if (A.grip.on) addP(A.grip.q, 1);
  addC(A.elbX, A.elbY, A.elbR);
  addC(A.fistX, A.fistY, A.fistR * 1.3f);
  addC(A.pomX, A.pomY, A.pomR + 2);
  addP(A.guard, 1);
  addP(A.blade, 1);
  addP(A.glow, 1);
  for (int i = 0; i < A.trailN; i++) addP(A.trail[i], 1);
  A.x0 = (int16_t)std::max(0.0f, floorf(X0)), A.x1 = (int16_t)std::min((float)KL_SW, ceilf(X1) + 1);
  A.y0 = (int16_t)std::max((float)KL_SY0, floorf(Y0)), A.y1 = (int16_t)std::min((float)SCR_H, ceilf(Y1) + 1);
  uint32_t s = 2166136261u;
  auto mixs = [&](int v) { s = (s ^ (uint32_t)v) * 16777619u; };
  mixs((int)lroundf(A.fistX)), mixs((int)lroundf(A.fistY)), mixs((int)lroundf(A.elbX)), mixs((int)lroundf(A.elbY));
  mixs((int)lroundf(tx)), mixs((int)lroundf(ty)), mixs((int)lroundf(gx)), mixs((int)lroundf(gy));
  mixs(A.fx), mixs(A.wounds), mixs(A.scars), mixs(A.trailN), mixs(A.path), mixs(A.pathLv);
  mixs((int)(A.wf * 16)), mixs(A.face), mixs((int)(A.glint * 8)), mixs((int)(A.glintPos * 20));
  if ((A.fx & (KAF_FLAME | KAF_SOUL | KAF_POTION | KAF_HOLY | KAF_SHADOW)) || A.path) mixs((int)(A.frame / 2));  // titreşen ışıltı
  A.sig = s;
}

// Bir satırda bütün şekillerin kapladığı x aralığı (kirli bant hesabı)
static bool klArmRowSpan(const KlArm& A, int y, int& xa, int& xb) {
  float yc = y + 0.5f, a, b, lo = 1e6f, hi = -1e6f;
  auto take = [&](bool ok) {
    if (ok) lo = fminf(lo, a), hi = fmaxf(hi, b);
  };
  if (A.upper.on) take(klPolySpan(A.upper.q, yc, a, b));
  if (A.fore.on) take(klPolySpan(A.fore.q, yc, a, b));
  if (A.grip.on) take(klPolySpan(A.grip.q, yc, a, b));
  take(klCircSpan(A.elbX, A.elbY, A.elbR, yc, a, b));
  take(klCircSpan(A.fistX, A.fistY, A.fistR * 1.3f, yc, a, b));
  take(klCircSpan(A.pomX, A.pomY, A.pomR + 2, yc, a, b));
  if (A.guard.n) take(klPolySpan(A.guard, yc, a, b));
  if (A.glow.n) take(klPolySpan(A.glow, yc, a, b));
  else if (A.blade.n) take(klPolySpan(A.blade, yc, a, b));
  for (int i = 0; i < A.trailN; i++) take(klPolySpan(A.trail[i], yc, a, b));
  if (hi < lo) return false;
  xa = std::max(0, (int)floorf(lo) - 1), xb = std::min(KL_SW, (int)ceilf(hi) + 2);
  return xa < xb;
}
static void klArmSpans(KlArm& A) {
  for (int k = 0; k < KLA_BANDS; k++) A.spanCur[k][0] = A.spanCur[k][1] = 0;
  if (!A.on) return;
  for (int y = A.y0; y < A.y1; y++) {
    int xa, xb, k = (y - KL_SY0) / 8;
    if (k < 0 || k >= KLA_BANDS || !klArmRowSpan(A, y, xa, xb)) continue;
    int16_t* s = A.spanCur[k];
    if (s[0] == s[1]) s[0] = (int16_t)xa, s[1] = (int16_t)xb;
    else s[0] = (int16_t)std::min<int>(s[0], xa), s[1] = (int16_t)std::max<int>(s[1], xb);
  }
}

// ---- Satır çizimi ----
static inline void klaRange(float a, float b, int x0, int x1, int& ia, int& ib) {
  ia = std::max(x0, (int)ceilf(a - 0.5f)), ib = std::min(x1, (int)ceilf(b - 0.5f));
}
static inline uint8_t klaTex(const KlSprite& sp, int x, int y) {
  if ((unsigned)x >= sp.w || (unsigned)y >= sp.h) return 0;
  uint8_t v = sp.px[y * ((sp.w + 1) >> 1) + (x >> 1)];
  return (x & 1) ? (v & 15) : (v >> 4);
}
// Kemik görseli: görselin dikey ekseni kemiğe (baştan sona), eni kemiğin yarıçapına oturur
// Silindir gölgesi: enine konum v (-1..1) ve kemiğin ekrandaki enine yönü → kademe × 16 (ışık sol üst önden)
static const uint8_t KLA_NZ[17] = {0, 31, 44, 53, 59, 63, 66, 69, 70, 69, 66, 63, 59, 53, 44, 31, 0};  // √(1-v²) × 70
static inline int klaCyl(float v, float lat) {
  int i = (int)((v + 1) * 8 + 0.5f);
  i = i < 0 ? 0 : i > 16 ? 16 : i;
  float dif = v * lat + KLA_NZ[i] * (0.62f / 70.0f);
  return (int)((dif * 2.1f - 0.1f) * 16);
}
static void klaBoneSpr(const KlArmBone& B, const KlSprite& sp, const uint16_t* pal3, float half, int y, int x0, int x1,
                       uint16_t* out) {
  float a, b, yc = y + 0.5f;
  if (!B.on || !klPolySpan(B.q, yc, a, b)) return;
  int ia = std::max(x0, (int)ceilf(a - 0.5f)), ib = std::min(x1, (int)ceilf(b - 0.5f));
  const KlSeg& s = B.ax;
  float ry = yc - s.y0;
  float lat = -0.5f * s.nx - 0.6f * s.ny;  // enine yönün ışığa bakışı
  const uint8_t* bay = KLA_BAY[y & 3];
  for (int x = ia; x < ib; x++) {
    float px = x + 0.5f - s.x0;
    float t = (s.dx * px + s.dy * ry) / s.len;
    float r = B.r0 + (B.r1 - B.r0) * fminf(1, fmaxf(0, t));
    float v = (s.nx * px + s.ny * ry) / r;  // -1..1 enine
    uint8_t c = klaTex(sp, (int)floorf(sp.w * 0.5f + v * half), (int)floorf(t * sp.h));
    if (!c) continue;
    int si = (klaCyl(v, lat) + bay[x & 3]) >> 4;
    uint16_t col = pal3[(si < 0 ? 0 : si > 2 ? 2 : si) * 16 + c];
    out[x - x0] = (x == ia || x == ib - 1) ? klaMix(out[x - x0], col, 9) : col;  // kenar yumuşak
  }
}
// Yumruk: kılıcın ekrandaki doğrultusuna döndürülmüş (görselin üstü uca bakar)
static void klaFistRow(const KlArm& A, float yc, int x0, int x1, uint16_t* out) {
  float a, b, R = A.fistR * 1.25f;
  if (!klCircSpan(A.fistX, A.fistY, R, yc, a, b)) return;
  const KlSprite& sp = KL_SPR[KS_ARM_FIST];
  float sc = fmaxf(0.5f, 2 * A.fistR / 13.0f), dx = A.bAx.dx, dy = A.bAx.dy;
  int ia = std::max(x0, (int)ceilf(a - 0.5f)), ib = std::min(x1, (int)ceilf(b - 0.5f));
  float ry = yc - A.fistY;
  for (int x = ia; x < ib; x++) {
    float rx = x + 0.5f - A.fistX;
    float along = rx * dx + ry * dy, across = -rx * dy + ry * dx;
    uint8_t c = klaTex(sp, (int)floorf(8 + across / sc), (int)floorf(8.4f - along / sc));
    if (!c) continue;
    float rr = (rx * rx + ry * ry) / (R * R), dl = (-0.5f * rx - 0.6f * ry) / R;  // küre: sol üst aydınlık
    int si = (int)((0.55f + dl * 0.9f - rr * 0.35f) * 2.6f * 16 + KLA_BAY[(int)yc & 3][x & 3]) >> 4;
    out[x - x0] = A.armPal[2][si < 0 ? 0 : si > 2 ? 2 : si][c];
  }
}
// Kılıç: görselin satırı eksen boyunca (uç 3, siper 38, topuz 47), sütunu eksene dik (merkez 8)
static void klaSwordRow(const KlArm& A, float yc, int x0, int x1, uint16_t* out) {
  const KlSprite& sp = KL_SPR[KLA_SWORD[A.sword % 3]];
  const KlSeg& s = A.bAx;
  float pdx = A.pomX - s.x0, pdy = A.pomY - s.y0, Lp = fmaxf(1.0f, sqrtf(pdx * pdx + pdy * pdy));
  float a, b, lo = 1e6f, hi = -1e6f;
  if (A.blade.n && klPolySpan(A.blade, yc, a, b)) lo = fminf(lo, a), hi = fmaxf(hi, b);
  if (A.guard.n && klPolySpan(A.guard, yc, a, b)) lo = fminf(lo, a), hi = fmaxf(hi, b);
  if (A.grip.on && klPolySpan(A.grip.q, yc, a, b)) lo = fminf(lo, a), hi = fmaxf(hi, b);
  if (klCircSpan(A.pomX, A.pomY, A.pomR + 2, yc, a, b)) lo = fminf(lo, a), hi = fmaxf(hi, b);
  if (hi < lo) return;
  int ia = std::max(x0, (int)ceilf(lo - 1.5f)), ib = std::min(x1, (int)ceilf(hi + 1.5f));
  float ry = yc - s.y0;
  const uint16_t* pal = A.swPal[A.face];
  bool gl = A.glint > 0.15f;
  float gw = 0.05f + 0.05f * A.glint;
  for (int x = ia; x < ib; x++) {
    float px = x + 0.5f - s.x0;
    float along = s.dx * px + s.dy * ry, across = s.nx * px + s.ny * ry;
    float v, sc, t = -1;
    if (along >= 0) {
      t = along / s.len;
      v = 38.0f - t * 35.0f;
      sc = (A.pxG + (A.pxT - A.pxG) * fminf(1, t)) * (v < 35.5f ? A.wf : 1.0f);  // ağız yandan incelir
    } else {
      v = 38.0f + (-along) / Lp * 9.5f;
      sc = A.pxG;
    }
    int iu = (int)floorf(8 + across / fmaxf(0.3f, sc)), iv = (int)floorf(v);
    uint8_t c = klaTex(sp, iu, iv);
    if (!c) continue;
    uint16_t col = (gl && t >= 0 && fabsf(t - A.glintPos) < gw) ? A.swPal[2][c] : pal[c];
    bool edge = !klaTex(sp, iu - 1, iv) || !klaTex(sp, iu + 1, iv);
    out[x - x0] = edge ? klaMix(out[x - x0], col, 10) : col;
  }
}
static void klArmRow(const KlArm& A, int y, int x0, int x1, uint16_t* out) {
  if (!A.on || y < A.y0 || y >= A.y1 || x1 <= A.x0 || x0 >= A.x1) return;
  float yc = y + 0.5f, a, b;
  int ia, ib;
  // iz (arkada, yarı saydam)
  uint16_t tc = klaSw((A.fx & KAF_FLAME) ? rgbn(255, 170, 70) : (A.fx & KAF_BLOOD) ? rgbn(240, 80, 70)
                     : (A.fx & KAF_SOUL) ? rgbn(150, 245, 255) : (A.fx & KAF_TIME) ? rgbn(170, 210, 255)
                     : (A.fx & KAF_POTION) ? rgbn(160, 255, 170) : rgbn(225, 232, 245));
  for (int i = 0; i < A.trailN; i++) {
    if (!klPolySpan(A.trail[i], yc, a, b)) continue;
    klaRange(a, b, x0, x1, ia, ib);
    for (int x = ia; x < ib; x++) out[x - x0] = klaMix(out[x - x0], tc, A.trailA[i]);
  }
  klaBoneSpr(A.upper, KL_SPR[KS_ARM_SLEEVE], &A.armPal[1][0][0], 7.2f, y, x0, x1, out);
  klaBoneSpr(A.fore, KL_SPR[KS_ARM_FORE], &A.armPal[0][0][0], 7.0f, y, x0, x1, out);
  // yaralar ve izler: yalnız kendi kemiğinin üstünde
  for (int i = 0; i < 6; i++) {
    uint8_t k = A.woundOn[i];
    if (!k) continue;
    const KlArmBone& B = (k == 2 || k == 4) ? A.upper : A.fore;
    float ba, bb;
    bool sc = k >= 3;
    if (!klPolySpan(B.q, yc, ba, bb) || !klSegSpan(A.wound[i], sc ? 1.0f : 2.2f, yc, a, b)) continue;
    klaRange(fmaxf(a, ba + 1), fminf(b, bb - 1), x0, x1, ia, ib);
    const KlSeg& s = A.wound[i];
    for (int x = ia; x < ib; x++) {
      float dd = fabsf(s.nx * (x + 0.5f - s.x0) + s.ny * (yc - s.y0));
      out[x - x0] = sc ? klaSw(rgbn(206, 160, 146)) : dd < 0.9f ? klaSw(rgbn(60, 0, 4)) : dd < 1.6f ? klaSw(rgbn(190, 20, 22)) : klaSw(rgbn(120, 30, 30));
    }
  }
  bool swordFront = A.swordFront;  // kılıç geriye (omza) dönükse yumruk önde kalır
  if (!swordFront) klaSwordRow(A, yc, x0, x1, out);
  klaFistRow(A, yc, x0, x1, out);
  // ışıltı (kılıcın çevresi)
  if (A.glow.n && klPolySpan(A.glow, yc, a, b)) {
    klaRange(a, b, x0, x1, ia, ib);
    bool flame = (A.fx & KAF_FLAME) || (!(A.fx & ~KAF_SHIELD) && A.path == KAP_FIRE && A.pathLv >= 2);
    bool spark = ((A.fx & KAF_POTION) && !(A.fx & (KAF_FLAME | KAF_SOUL | KAF_TIME | KAF_BLOOD | KAF_HOLY | KAF_SHADOW))) ||
                 (!(A.fx & ~KAF_SHIELD) && A.path == KAP_BOLT);
    uint32_t fr = A.frame / (flame ? 2 : 3);
    int pulse = 7 + (int)((A.frame >> 2) & 3);
    for (int x = ia; x < ib; x++) {
      uint32_t hsh = klaHash((uint32_t)x * 73856093u ^ (uint32_t)y * 19349663u ^ fr * 83492791u);
      if (flame) {
        if ((hsh & 7) == 0) continue;  // alev boşlukları
        out[x - x0] = A.glowC[(hsh >> 3) % 3];
      } else if (spark) {
        if ((hsh & 31) == 0) out[x - x0] = A.glowC[(hsh >> 5) & 1 ? 2 : 1];
      } else
        out[x - x0] = klaMix(out[x - x0], A.glowC[1], pulse);
    }
  }
  if (swordFront) klaSwordRow(A, yc, x0, x1, out);
}
