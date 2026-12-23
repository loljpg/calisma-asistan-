#pragma once
// Odak sesleri · ortamlar ve lo-fi (synth.h ekler). Hepsi kartta, Bluetooth görevinde üretilir: dosya, ağ ve
// ek bellek yok. 22,05 kHz'de kurulur, arası doğrusal doldurulur (işlemcinin yarısı kadar iş).
//   Kafe    beş konuşan gırtlak (dişli dalga + iki rezonans, hece hece açılıp kapanır), uzak uğultu, fincan
//   Şömine  derin uğultu, küçük çıtırtılar, arada bir patlayan odun
//   Gece    üç cırcır böceği (üçlü ötüş), hafif esinti
//   Fırtına kalın yağmur, yarım dakikada bir uzak gök gürültüsü
//   Tren    tekerlek uğultusu, ray aralarında çift vuruş
//   Lo-fi   hiç bitmeyen, kendini tekrar etmeyen sakin ritim: elektro piyano akorları, bas, davul, plak çıtırtısı
#include <Arduino.h>

static inline float syF(int c) { return syWhite(c) * (1.f / 32768); }  // -1..1
static inline uint32_t syR(uint32_t n) {
  syWhite(0);
  return (syRnd[0] >> 8) % n;
}
static inline float syRf(float a, float b) { return a + (b - a) * (syR(4096) / 4096.f); }
static inline float sySin(float x) {  // x: tur (herhangi); parabol yaklaşımı, hata ~%0,1
  x -= (int)x;
  if (x < 0) x += 1.f;
  float t = 1.f - 2.f * x, y = 4.f * t * (1.f - fabsf(t));
  return 0.225f * (y * fabsf(y) - y) + y;
}
static const float SY_HR = 22050.f;

struct SyVoice {  // kafedeki bir konuşan
  float ph, inc, env, to, l1, b1, l2, b2, k1, k2, base;
  int32_t t;
};
struct SyNote {  // elektro piyano / bas: iki işleçli FM
  float ph, inc, env, dec, amp, idx;
  int32_t wait;
};
struct SyAmb {
  float l0, r0, l1, r1;  // ara doldurma
  bool odd;
  uint8_t kind;          // değişince durum sıfırlanır (türler aynı yeri paylaşır)
  float a[8];            // türün kendi süzgeç ve zarfları
  int32_t t[4];
  uint32_t n;            // geçen örnek (22,05 kHz)
  union {
    SyVoice v[5];
    struct {
      SyNote k[9];       // 0-3 akor, 4 bas, 5-7 ezgi, 8 boş
      float kick, kph, snare, sbp, slo, hat, hx, lpL, lpR, lp2L, lp2R, cr, wob;
      int32_t left;      // sıradaki on altılığa kalan örnek
      uint16_t bar;
      uint8_t step, prog, key, next, pat;
      int8_t mel;
      float beat;        // on altılık (örnek)
    } m;
  };
};
static SyAmb syA;

// --- Kafe ---
static void syCafeSyl(SyVoice& v) {  // yeni hece ya da nefes arası
  static const uint16_t F1[6] = {700, 400, 300, 520, 620, 460}, F2[6] = {1220, 1900, 900, 1650, 1050, 1400};
  if (!v.base) v.base = syR(2) ? syRf(95, 135) : syRf(165, 225);
  uint32_t q = syR(100);
  if (q < 7) v.to = 0, v.t = 9000 + syR(26000);       // karşısını dinler
  else if (q < 26) v.to = 0, v.t = 500 + syR(900);    // sözcük arası
  else {
    v.to = syRf(0.35f, 1.f), v.t = 1500 + syR(2800);
    int k = syR(6);
    v.k1 = 6.2832f * F1[k] / SY_HR, v.k2 = 6.2832f * F2[k] / SY_HR;
  }
  v.inc = v.base * syRf(0.88f, 1.2f) / SY_HR;
}
static void syCafe(float& L, float& R) {
  static const float PAN[5] = {0.15f, 0.85f, 0.5f, 0.3f, 0.72f};
  float l = 0, r = 0;
  for (int i = 0; i < 5; i++) {
    SyVoice& v = syA.v[i];
    if (--v.t <= 0) syCafeSyl(v);
    v.env += (v.to - v.env) * 0.004f;
    v.ph += v.inc;
    if (v.ph >= 1.f) v.ph -= 1.f;
    float x = (1.f - 2.f * v.ph + syF(1) * 0.12f) * v.env;
    v.l1 += v.k1 * v.b1, v.b1 += v.k1 * (x - v.l1 - 0.28f * v.b1);
    v.l2 += v.k2 * v.b2, v.b2 += v.k2 * (x - v.l2 - 0.24f * v.b2);
    float o = v.b1 * 0.5f + v.b2 * 0.22f;
    l += o * (1.f - PAN[i]), r += o * PAN[i];
  }
  float* a = syA.a;
  a[0] += (l - a[0]) * 0.42f, a[1] += (r - a[1]) * 0.42f;                    // uzaktan: tizi kısık
  a[2] += (syF(0) - a[2]) * 0.05f, a[3] += (syF(1) - a[3]) * 0.05f;          // salonun uğultusu
  if (--syA.t[0] <= 0) syA.t[0] = 40000 + syR(110000), a[4] = syRf(0.1f, 0.3f), a[5] = syRf(2300, 3300) / SY_HR, a[6] = 0, a[7] = syRf(0.2f, 0.8f);
  a[4] *= 0.99945f, a[6] += a[5];                                            // fincan
  if (a[6] >= 1.f) a[6] -= 1.f;
  float c = a[4] > 0.002f ? a[4] * (sySin(a[6]) + 0.5f * sySin(a[6] * 1.587f)) : 0;
  L = a[0] * 0.85f + a[2] * 0.5f + c * (1.f - a[7]) * 0.5f;
  R = a[1] * 0.85f + a[3] * 0.5f + c * a[7] * 0.5f;
}
// --- Şömine ---
static void syFire(float& L, float& R) {
  float* a = syA.a;
  float breath = 0.75f + 0.25f * sySin(syA.n * (1.f / (SY_HR * 7)));
  float o[2];
  for (int c = 0; c < 2; c++) {
    float w = syF(c);
    a[c] += (w - a[c]) * 0.05f;
    if (syR(c ? 2100 : 1900) == 7) a[2 + c] = syRf(0.1f, 0.65f);  // çıtırtı: ~10/sn
    if (syR(36000) == 7) a[4 + c] = syRf(0.6f, 1.2f);             // patlayan odun: ~1,5 sn'de bir
    a[2 + c] *= 0.972f, a[4 + c] *= 0.9955f;
    a[6 + c] += (w - a[6 + c]) * 0.3f;
    o[c] = a[c] * 1.5f * breath + (w - a[6 + c]) * a[2 + c] * 0.9f + a[6 + c] * a[4 + c] * 0.8f;
  }
  L = o[0], R = o[1];
}
// --- Gece ---
static void syNight(float& L, float& R) {
  static const float F[3] = {4310.f / SY_HR, 4680.f / SY_HR, 3890.f / SY_HR}, PAN[3] = {0.18f, 0.8f, 0.55f}, VOL[3] = {0.34f, 0.26f, 0.15f};
  static const int32_t PER[3] = {16500, 19800, 27000};
  float* a = syA.a;
  L = R = 0;
  for (int i = 0; i < 3; i++) {
    int32_t t = (int32_t)((syA.n + i * 7000u) % PER[i]), p = t % 900;
    if (t >= 2700) continue;  // üç kısa ötüş
    float e = p < 560 ? sySin(p * (0.5f / 560)) : 0;
    if ((syA.n / PER[i] + i) % 9 == 4) e = 0;  // arada susar
    float s = sySin((float)(t % 22050) * F[i]) * e * VOL[i] * (0.8f + 0.2f * sySin(p * (1.f / 90)));
    L += s * (1.f - PAN[i]), R += s * PAN[i];
  }
  float br = 0.6f + 0.4f * sySin(syA.n * (1.f / (SY_HR * 11)));
  a[0] += (syF(0) - a[0]) * 0.06f, a[1] += (syF(1) - a[1]) * 0.06f;
  L += a[0] * 1.35f * br, R += a[1] * 1.35f * br;
}
// --- Fırtına ---
static void syStorm(float& L, float& R) {
  float* a = syA.a;
  if (--syA.t[0] <= 0) syA.t[0] = 480000 + syR(700000), syA.t[1] = 1, a[6] = syRf(0.6f, 1.f);  // 22–54 sn'de bir gürler
  if (syA.t[1] > 0) {
    syA.t[1]++;
    a[4] += (a[6] - a[4]) * 0.0002f;
    if (syA.t[1] > 20000) syA.t[1] = 0;
  } else a[4] *= 0.999965f;
  float roll = 0.7f + 0.3f * sySin(syA.n * (1.f / 9000)) * sySin(syA.n * (1.f / 5300));
  for (int c = 0; c < 2; c++) {
    float w = syF(c);
    a[c] += (w - a[c]) * 0.42f;       // yağmur: orta tizler
    a[2 + c] += (w - a[2 + c]) * 0.035f;  // gürleme
    if (syR(420) == 3) a[7] = syRf(0.2f, 0.7f);
    a[7] *= 0.985f;
    float o = (a[c] - a[2 + c]) * 0.36f + w * a[7] * 0.16f + a[2 + c] * a[4] * roll * 3.4f + a[2 + c] * 0.4f;
    if (c) R = o;
    else L = o;
  }
}
// --- Tren ---
static void syTrain(float& L, float& R) {
  static const int32_t AT[4] = {0, 3000, 11800, 14800};
  const int32_t PER = 30500;  // ~1,4 sn: iki bojinin çift vuruşu
  float* a = syA.a;
  int32_t t = (int32_t)(syA.n % PER);
  for (int i = 0; i < 4; i++)
    if (t == AT[i]) a[4] = (i & 1 ? 0.7f : 1.f) * syRf(0.8f, 1.f), a[5] = 0;
  a[4] *= 0.9984f, a[5] += 74.f / SY_HR;
  float sway = 0.8f + 0.2f * sySin(syA.n * (1.f / (SY_HR * 5)));
  float thump = sySin(a[5]) * a[4] * a[4] * 0.5f;
  for (int c = 0; c < 2; c++) {
    float w = syF(c);
    a[c] += (w - a[c]) * 0.045f, a[2 + c] += (w - a[2 + c]) * 0.2f;
    float o = a[c] * 1.75f * sway + (a[2 + c] - a[c]) * (0.1f + a[4] * 0.55f) + thump;
    if (c) R = o;
    else L = o;
  }
}

// --- Lo-fi ---
// Akor: kökün gamdaki yeri (yarım ses) ve türü. Dörtlü diziler; her 16 ölçüde dizi, 32 ölçüde ton değişir.
static const int8_t LF_Q[4][4] = {{4, 7, 11, 14}, {3, 7, 10, 14}, {4, 10, 14, 21}, {3, 6, 10, 14}};  // maj9, min9, 13, yarım eksik
static const uint8_t LF_P[6][4][2] = {{{2, 1}, {7, 2}, {0, 0}, {9, 1}}, {{5, 0}, {4, 1}, {9, 1}, {0, 0}}, {{9, 1}, {5, 0}, {0, 0}, {7, 2}},
                                      {{0, 0}, {9, 1}, {2, 1}, {7, 2}}, {{5, 0}, {7, 2}, {4, 1}, {9, 1}}, {{2, 1}, {4, 1}, {5, 0}, {0, 0}}};
static const int8_t LF_PEN[5] = {0, 2, 4, 7, 9};
static void syPluck(SyNote& n, int midi, float amp, float dec, float idx, int wait) {
  n.inc = 440.f * powf(2.f, (midi - 69) / 12.f) / SY_HR;
  n.amp = amp, n.dec = dec, n.idx = idx, n.wait = wait;
  if (!wait) n.env = 1.f, n.wait = 0;
}
static void syLofiStep() {
  auto& m = syA.m;
  const uint8_t s = m.step;
  const uint32_t part = m.bar % 16;                    // 0-15
  const bool drums = m.bar >= 4 && !(part >= 14), full = m.bar >= 8;
  const uint8_t* ch = LF_P[m.prog][m.bar & 3];
  int root = m.key + ch[0];
  if (s == 0 || (s == 10 && syR(100) < 45)) {          // akor; ikincisi daha sessiz
    float v = s ? 0.55f : 1.f;
    for (int i = 0; i < 4; i++) {
      int n = root + LF_Q[ch[1]][i];
      while (n > 74) n -= 12;
      while (n < 57) n += 12;
      syPluck(m.k[i], n, v * syRf(0.8f, 1.f), 0.99994f, 1.1f, i * (180 + syR(260)));
    }
  }
  int bass = root;
  while (bass > 45) bass -= 12;
  while (bass < 33) bass += 12;
  if (s == 0) syPluck(m.k[4], bass, 1.f, 0.99992f, 0.5f, 0);
  else if ((s == 7 || s == 10) && full && syR(100) < 55) syPluck(m.k[4], syR(3) ? bass : bass + 7, 0.8f, 0.9999f, 0.5f, 0);
  if (drums) {
    static const uint16_t KP[3] = {0x0401, 0x0481, 0x2401};  // vuruşların yeri (bit = on altılık)
    if (KP[m.pat] >> s & 1) m.kick = 1.f, m.kph = 0;
    if (s == 4 || s == 12) m.snare = syRf(0.85f, 1.f);
    else if (s == 15 && syR(100) < 18) m.snare = 0.3f;
    if (!(s & 1)) m.hat = s & 2 ? syRf(0.5f, 0.7f) : syRf(0.25f, 0.4f);
    else if (syR(100) < 22) m.hat = 0.2f;
  }
  if (full && part < 14 && (s & 1 ? syR(100) < 9 : syR(100) < 26)) {  // ezgi: beş sesli gamda gezinir, sık sık susar
    m.mel += (int)syR(5) - 2;
    if (m.mel < 0) m.mel = 1;
    if (m.mel > 9) m.mel = 7;
    int n = m.key + LF_PEN[m.mel % 5] + 12 * (m.mel / 5);
    while (n < 67) n += 12;
    syPluck(m.k[5 + m.next % 3], n, syRf(0.45f, 0.75f), 0.99985f, 1.6f, 0), m.next++;
  }
  m.left += (int32_t)(m.beat * (s & 1 ? 0.84f : 1.16f));  // salınım
  if (++m.step >= 16) {
    m.step = 0, m.bar++;
    m.pat = m.bar & 1 ? m.pat : syR(3);
    if (m.bar % 16 == 0) m.prog = (m.prog + 1 + syR(5)) % 6;
    if (m.bar % 32 == 0) m.key = 57 + syR(9);
    if (m.bar >= 32032) m.bar = 32;
  }
}
static void syLofi(float& L, float& R) {
  auto& m = syA.m;
  if (!m.beat) {
    m.beat = SY_HR * 60 / syRf(72, 82) / 4;
    m.key = 57 + syR(9), m.prog = syR(6), m.mel = 5, m.left = 1;
  }
  if (--m.left <= 0) syLofiStep();
  const uint32_t n = syA.n;
  if (!(n & 63)) m.wob = 1.f + 0.0022f * sySin(n * (0.47f / SY_HR)) + 0.0008f * sySin(n * (5.3f / SY_HR));  // yorgun kaset
  float key = 0, bass = 0;
  for (int i = 0; i < 8; i++) {
    SyNote& k = m.k[i];
    if (k.wait > 0 && --k.wait == 0) k.env = 1.f;
    if (k.env < 0.002f) continue;
    k.ph += k.inc * m.wob;
    if (k.ph >= 1.f) k.ph -= 1.f;
    k.env *= k.dec;
    float mo = sySin(k.ph) * k.idx * k.env * 0.16f, y = sySin(k.ph + mo + 1.f) * k.env * k.amp;
    if (i == 4) bass += y;
    else key += y;
  }
  m.kick *= 0.99965f;
  float ke = m.kick * m.kick;
  m.kph += (44.f + 90.f * ke * ke) / SY_HR;
  if (m.kph >= 1.f) m.kph -= 1.f;
  float kick = ke > 0.001f ? sySin(m.kph) * ke : 0;
  float w = syF(0), w2 = syF(1);
  m.snare *= 0.9984f;
  m.slo += 0.42f * m.sbp, m.sbp += 0.42f * (w * m.snare * m.snare - m.slo - 0.8f * m.sbp);
  m.hat *= 0.9965f;
  float hh = (w2 - m.hx) * m.hat * m.hat;
  m.hx += (w2 - m.hx) * 0.6f;
  float duck = 1.f - 0.4f * ke, tr = 0.16f * sySin(n * (4.4f / SY_HR));
  float mid = bass * 0.42f * duck + kick * 0.62f + m.sbp * 0.5f;
  float l = mid + key * 0.17f * duck * (1.f + tr) + hh * 0.2f, r = mid + key * 0.17f * duck * (1.f - tr) + hh * 0.26f;
  m.lpL += (l - m.lpL) * 0.6f, m.lpR += (r - m.lpR) * 0.6f;
  m.lp2L += (m.lpL - m.lp2L) * 0.6f, m.lp2R += (m.lpR - m.lp2R) * 0.6f;
  if (syR(2600) == 5) m.cr = syRf(0.05f, 0.3f);  // plak çıtırtısı
  m.cr *= 0.9f;
  float cr = m.cr * w + w2 * 0.006f;
  L = m.lp2L + cr, R = m.lp2R + cr * 0.8f;
}

// Bir çift örnek (44,1 kHz)
static const float SY_AMB_G[6] = {21500, 32500, 35000, 27500, 29500, 29500};  // düzeyleri eşitler (host testi ölçer)
static void syAmbFrame(uint8_t kind, int32_t& l, int32_t& r) {
  SyAmb& a = syA;
  if (a.kind != kind) memset(&a, 0, sizeof a), a.kind = kind;
  if (a.odd) {
    a.odd = false;
    l = (int32_t)a.l1, r = (int32_t)a.r1;
    return;
  }
  a.odd = true;
  a.l0 = a.l1, a.r0 = a.r1;
  float L, R;
  switch (kind) {
    case NZ_CAFE: syCafe(L, R); break;
    case NZ_FIRE: syFire(L, R); break;
    case NZ_NIGHT: syNight(L, R); break;
    case NZ_STORM: syStorm(L, R); break;
    case NZ_TRAIN: syTrain(L, R); break;
    default: syLofi(L, R);
  }
  a.n++;
  float g = SY_AMB_G[kind - NZ_CAFE];
  a.l1 = L * g, a.r1 = R * g;
  l = (int32_t)((a.l0 + a.l1) * 0.5f), r = (int32_t)((a.r0 + a.r1) * 0.5f);
}
