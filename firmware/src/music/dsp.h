#pragma once
// Müzik oturumu · ses masası: çözülen MP3 ile kulaklık arasındaki işlemler. Hepsi Bluetooth görevinde,
// örnek örnek çalışır; SD'ye dokunmaz, beklemez. Donanımdan bağımsızdır (bilgisayarda test edilir).
//
//   çözülen örnek → hız (doğrusal ara değer) → ön kazanç → karaoke → 5 bant ekolayzır → genişlik / rahat
//   dinleme / 8D → süzgeç alanı (XY) → yankı → ses düzeyi → yumuşak sınırlayıcı
//
// Her şey düzken bu zincir çalışmaz (music/player.h eski tam sayı yolunu kullanır). Ayarlar arayüzde
// yazılır, Bluetooth görevi her isteğin başında kendi kopyasını alır (FxCoef; sayaç değiştiyse).
#include <Arduino.h>
#include <math.h>

static const float FX_FS = 44100.f;
static const int EQ_N = 5;
static const float EQ_HZ[EQ_N] = {60, 230, 910, 3600, 12000};
static const char* const EQ_NAME[EQ_N] = {"60", "230", "910", "3,6k", "12k"};
static const int EQ_MAX = 10;  // dB

struct EqPreset {
  const char* name;
  int8_t g[EQ_N];
};
static const EqPreset EQ_PRESETS[] = {
    {"Düz", {0, 0, 0, 0, 0}},    {"Bas", {7, 4, 0, 0, 1}},      {"Vokal", {-3, -1, 4, 4, 1}},
    {"Canlı", {5, 1, -2, 2, 5}}, {"Gece", {-4, 0, 2, 0, -5}},   {"Elektro", {6, 2, -1, 3, 4}},
};
static const int EQ_PRESET_N = sizeof EQ_PRESETS / sizeof EQ_PRESETS[0];

enum : uint8_t { SPD_NORMAL, SPD_SLOW, SPD_CHILL, SPD_FAST, SPD_NIGHT, SPD_COUNT };
static const char* const SPD_NAME[SPD_COUNT] = {"Normal", "Yavaş", "Sakin", "Hızlı", "Nightcore"};
static const float SPD_MUL[SPD_COUNT] = {1.f, 0.82f, 0.92f, 1.1f, 1.25f};

// Arayüzün ayarları (kalıcı: NVS "muzik"/"masa")
struct FxSet {
  int8_t eq[EQ_N] = {0, 0, 0, 0, 0};  // dB
  uint8_t speed = SPD_NORMAL;
  bool orbit = false;    // 8D: ses başın çevresinde döner
  bool karaoke = false;  // ortadaki ses (çoğunlukla vokal) kısılır
  bool relax = false;    // rahat dinleme: kanallar birbirine hafifçe karışır
  bool wide = false;     // geniş sahne
  bool level = true;     // şarkılar benzer yükseklikte (dalga taramasından)
  bool room = false;     // yankı
};

struct Biquad {
  float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
};
struct FxCoef {
  Biquad eq[EQ_N];
  uint8_t eqMask = 0;  // sıfırdan farklı bantlar
  float pre = 1;       // ön kazanç: ekolayzırın yükselttiği kadar geri çekilir + şarkı eşitleme
  bool orbit = false, karaoke = false, relax = false, wide = false, room = false;
  float padX = 0, padQ = 0.7f;  // süzgeç alanı: −1 (yalnız bas) … 0 (kapalı) … +1 (yalnız tiz)
  bool any() const { return eqMask || pre != 1.f || orbit || karaoke || relax || wide || room || padX != 0.f; }
};

// Tepe/çukur süzgeci (RBJ); uçlardaki bantlar raf (shelf)
static Biquad fxPeak(float hz, float db, float q) {
  Biquad c;
  float A = powf(10.f, db / 40.f), w = 2 * (float)M_PI * hz / FX_FS, al = sinf(w) / (2 * q), cw = cosf(w), a0 = 1 + al / A;
  c.b0 = (1 + al * A) / a0;
  c.b1 = -2 * cw / a0;
  c.b2 = (1 - al * A) / a0;
  c.a1 = -2 * cw / a0;
  c.a2 = (1 - al / A) / a0;
  return c;
}
static Biquad fxShelf(float hz, float db, bool high) {
  Biquad c;
  float A = powf(10.f, db / 40.f), w = 2 * (float)M_PI * hz / FX_FS, cw = cosf(w), s = high ? -1.f : 1.f;
  float al = sinf(w) / 2 * 1.4142f, k = 2 * sqrtf(A) * al, a0 = (A + 1) + s * (A - 1) * cw + k;
  c.b0 = A * ((A + 1) - s * (A - 1) * cw + k) / a0;
  c.b1 = s * 2 * A * ((A - 1) - s * (A + 1) * cw) / a0;
  c.b2 = A * ((A + 1) - s * (A - 1) * cw - k) / a0;
  c.a1 = -s * 2 * ((A - 1) + s * (A + 1) * cw) / a0;
  c.a2 = ((A + 1) + s * (A - 1) * cw - k) / a0;
  return c;
}
// Bir süzgecin f frekansındaki kazancı (dB): ekolayzır eğrisi ekranda bununla çizilir
static float fxBiquadDb(const Biquad& c, float hz) {
  float w = 2 * (float)M_PI * hz / FX_FS, c1 = cosf(w), s1 = sinf(w), c2 = cosf(2 * w), s2 = sinf(2 * w);
  float nr = c.b0 + c.b1 * c1 + c.b2 * c2, ni = c.b1 * s1 + c.b2 * s2, dr = 1 + c.a1 * c1 + c.a2 * c2, di = c.a1 * s1 + c.a2 * s2;
  return 10.f * log10f((nr * nr + ni * ni + 1e-12f) / (dr * dr + di * di + 1e-12f));
}
static FxCoef fxMake(const FxSet& s, float songGain, float padX, float padY, bool roomOk) {
  FxCoef c;
  int top = 0;
  for (int i = 0; i < EQ_N; i++) {
    int g = constrain((int)s.eq[i], -EQ_MAX, EQ_MAX);
    if (!g) continue;
    top = std::max(top, g);
    c.eqMask |= 1 << i;
    c.eq[i] = i == 0 ? fxShelf(EQ_HZ[i] * 1.6f, g, false) : i == EQ_N - 1 ? fxShelf(EQ_HZ[i] * 0.7f, g, true) : fxPeak(EQ_HZ[i], g, 0.9f);
  }
  c.pre = powf(10.f, -top * 0.6f / 20.f) * (s.level ? songGain : 1.f);  // tamamı değil: kalanı sınırlayıcı yumuşatır
  if (fabsf(c.pre - 1.f) < 0.01f) c.pre = 1.f;
  c.orbit = s.orbit;
  c.karaoke = s.karaoke;
  c.relax = s.relax;
  c.wide = s.wide;
  c.room = s.room && roomOk;
  c.padX = fabsf(padX) < 0.06f ? 0.f : constrain(padX, -1.f, 1.f);
  c.padQ = 1.3f - 1.1f * constrain(padY, 0.f, 1.f);  // yukarı: daha çınlak
  return c;
}

// Yankı (oda): 11 kHz'de dört tarak + iki tüm geçiren. Kısık tizli, uzun kuyruk; 3,6 KB.
static const int RV_C[4] = {347, 389, 431, 467}, RV_A[2] = {113, 37};
static const int RV_LEN = 347 + 389 + 431 + 467 + 113 + 37;
struct Reverb {
  int16_t* mem = nullptr;  // RV_LEN örnek; açılırken ayrılır, kapanınca bırakılır (music/player.h)
  uint16_t c[4] = {0, 0, 0, 0}, a[2] = {0, 0};
  float lp[4] = {0, 0, 0, 0};
  float in = 0, l0 = 0, l1 = 0, r0 = 0, r1 = 0;
  uint8_t ph = 0;
  static inline int16_t sat(float v) { return (int16_t)(v > 32767.f ? 32767.f : v < -32768.f ? -32768.f : v); }
  void step(float x) {  // 11 kHz'de bir
    int16_t* m = mem;
    float o[4];
    for (int k = 0; k < 4; k++) {
      float y = m[c[k]];
      lp[k] += (y - lp[k]) * 0.62f;
      m[c[k]] = sat(x + lp[k] * 0.83f);
      if (++c[k] >= RV_C[k]) c[k] = 0;
      m += RV_C[k];
      o[k] = y;
    }
    float l = o[0] + o[1] + o[2] + o[3], r = o[0] - o[1] + o[2] - o[3];
    for (int k = 0; k < 2; k++) {
      float d = m[a[k]], v = l * 0.5f + d * 0.5f;
      m[a[k]] = sat(v);
      l = (d - v * 0.5f) * 2;
      if (++a[k] >= RV_A[k]) a[k] = 0;
      m += RV_A[k];
    }
    l0 = l1, r0 = r1;
    l1 = l, r1 = r;
  }
  inline void run(float& L, float& R) {
    in += (L + R) * 0.125f;
    if (++ph == 4) {
      ph = 0;
      step(in * 0.42f);
      in = 0;
    }
    float t = ph * 0.25f, wl = l0 + (l1 - l0) * t, wr = r0 + (r1 - r0) * t;
    L = L * 0.82f + wl * 0.30f;
    R = R * 0.82f + wr * 0.30f;
  }
};

// Bluetooth görevinin zincir durumu
struct FxChain {
  FxCoef c;
  float z[EQ_N][2][2];
  float kLow, xl, xr, sl1, sb1, sl2, sb2;  // karaoke bası, rahat dinleme, süzgeç alanı
  float far_, orb;                          // 8D: uzak kulağın alçak geçireni, açı (0..1)
  float gL, gR, tgL, tgR, dmp, tdmp;        // 8D kazançları (yumuşak)
  float padF, padK, padX, padQ;
  uint16_t slow;
  Reverb rv;
  void reset() {
    Reverb keep = rv;
    FxCoef kc = c;
    memset((void*)this, 0, sizeof *this);
    rv = keep;
    rv.in = rv.l0 = rv.l1 = rv.r0 = rv.r1 = 0;
    c = kc;
    gL = gR = tgL = tgR = 1;
    padQ = 1;
    padF = 0.5f;
  }
  // 64 örnekte bir: yavaş değişenler (8D açısı, süzgeç frekansı)
  void control() {
    if (c.orbit) {
      orb += 64.f / FX_FS / 9.f;  // bir tur 9 sn
      if (orb >= 1) orb -= 1;
      float a = orb * 2 * (float)M_PI, s = sinf(a), b = cosf(a);  // s: sağ/sol, b: ön/arka
      tgR = 0.62f + 0.42f * s;
      tgL = 0.62f - 0.42f * s;
      tdmp = 0.55f - 0.25f * fabsf(s) - (b < 0 ? 0.15f * -b : 0.f);  // yandayken ve arkadayken uzak kulak boğuk
    }
    gL += (tgL - gL) * 0.05f;
    gR += (tgR - gR) * 0.05f;
    dmp += (tdmp - dmp) * 0.05f;
    // Süzgeç: −1..0 alçak geçiren 18 kHz → 150 Hz; 0..1 yüksek geçiren 30 Hz → 6 kHz
    padX += (c.padX - padX) * 0.06f;
    if (c.padX == 0.f && fabsf(padX) < 0.02f) padX = 0;
    padQ += (c.padQ - padQ) * 0.06f;
    if (padX != 0.f) {
      float x = fabsf(padX), hz = padX < 0 ? 18000.f * powf(150.f / 18000.f, x) : 30.f * powf(6000.f / 30.f, x);
      padF = 2 * sinf((float)M_PI * std::min(hz, 7000.f) / FX_FS);
      padK = padQ;
    }
  }
  inline void run(float& L, float& R) {
    if (!(slow++ & 63)) control();
    L *= c.pre;
    R *= c.pre;
    if (c.karaoke) {  // ortadaki ses iki kanalda aynıdır: fark alınınca gider; basın ortası korunur
      float mid = (L + R) * 0.5f, side = (L - R) * 0.75f;
      kLow += (mid - kLow) * 0.022f;  // ~155 Hz
      L = side + kLow;
      R = kLow - side;
    }
    if (c.eqMask)
      for (int i = 0; i < EQ_N; i++) {
        if (!(c.eqMask >> i & 1)) continue;
        const Biquad& q = c.eq[i];
        float* s = z[i][0];
        float y = q.b0 * L + s[0];
        s[0] = q.b1 * L - q.a1 * y + s[1];
        s[1] = q.b2 * L - q.a2 * y;
        L = y;
        s = z[i][1];
        y = q.b0 * R + s[0];
        s[0] = q.b1 * R - q.a1 * y + s[1];
        s[1] = q.b2 * R - q.a2 * y;
        R = y;
      }
    if (c.wide) {
      float m = (L + R) * 0.5f, d = (L - R) * 0.85f;
      L = m + d;
      R = m - d;
    }
    if (c.relax) {  // karşı kanalın ~700 Hz altı, hafifçe (hoparlör dinlemeye yaklaşır)
      xl += (L - xl) * 0.095f;
      xr += (R - xr) * 0.095f;
      float a = L * 0.8f + xr * 0.3f, b = R * 0.8f + xl * 0.3f;
      L = a;
      R = b;
    }
    if (c.orbit) {
      float m = (L + R) * 0.5f, d = (L - R) * 0.25f, k = std::max(0.05f, dmp);
      bool rightNear = gR >= gL;
      far_ += (m - far_) * k;
      float nearS = m, farS = far_;
      L = (rightNear ? farS : nearS) * gL + d;
      R = (rightNear ? nearS : farS) * gR - d;
    }
    if (padX != 0.f) {  // durum değişkenli süzgeç
      float h = L - sl1 - padK * sb1;
      sb1 += padF * h;
      sl1 += padF * sb1;
      float h2 = R - sl2 - padK * sb2;
      sb2 += padF * h2;
      sl2 += padF * sb2;
      if (padX < 0) L = sl1, R = sl2;
      else L = h, R = h2;
    }
    if (c.room && rv.mem) rv.run(L, R);
  }
};

// Yumuşak sınırlayıcı: 0,75'e kadar aynen, üstü 1'e yaklaşarak bükülür (kırpma çıtırtısı olmaz)
static inline int16_t fxLimit(float v) {
  const float T = 24500.f, H = 32700.f - T;
  if (v > T) v = T + (v - T) / (1 + (v - T) / H);
  else if (v < -T) v = -T + (v + T) / (1 - (v + T) / H);
  return (int16_t)v;
}
