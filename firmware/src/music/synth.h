#pragma once
// Ses üreteci: Stylophone ve odak sesleri (müzik oturumu). Kulaklığa giden ses MP3 yerine burada
// üretilir: Bluetooth görevinde, plA2dpData'dan (music/player.h). Bellek ayırmaz, SD'ye dokunmaz;
// durum birkaç değişken. Çözücü ve ön bellek gerekmez.
//
// Stylophone: 1967'deki Stylophone'un PUT gevşeme osilatörü dar, vızıltılı bir darbe verir ("eşek arısı");
// küçük hoparlörü pesi kısar, 1-2 kHz çevresini öne çıkarır. Burada: dar darbe (%12, PolyBLEP ile
// örtüşmesiz), hoparlör benzetimi (yüksek geçiren ~280 Hz, ~1,5 kHz tepe, ~5 kHz alçak geçiren), ~5 ms
// vuruş, ~2 ms bırakış, ~7 Hz titreşim (±%2,5; asıl devre ~7 Hz ölçülmüş). Odak sesleri: beyaz, pembe (Paul Kellet'in ekonomik süzgeci),
// kahverengi (sızıntılı toplayıcı), yağmur (pembe gürültü + rastgele damlalar), dalga (kahverengi
// gürültü × ~12 sn'lik yavaş kabarma). İki kanal ayrı gürültüden: geniş ses.
#include <Arduino.h>

enum : uint8_t { SY_OFF, SY_STYLO, SY_NOISE };
enum : uint8_t { NZ_WHITE, NZ_PINK, NZ_BROWN, NZ_RAIN, NZ_SEA, NZ_CAFE, NZ_FIRE, NZ_NIGHT, NZ_STORM, NZ_TRAIN, NZ_LOFI, NZ_COUNT };
static const char* const NZ_NAMES[NZ_COUNT] = {"Beyaz", "Pembe", "Kahverengi", "Yağmur", "Dalga", "Kafe", "Şömine", "Gece", "Fırtına", "Tren", "Lo-fi"};

static volatile uint8_t syMode = SY_OFF;
static volatile uint8_t syNoise = NZ_BROWN;
static volatile uint32_t syInc = 0;   // Stylophone: basılı notanın faz artışı (0: tuşa dokunulmuyor)
static volatile bool syVib = false;   // titreşim (asıl çalgıda düğmeyle açılır)
static volatile int32_t syFadeQ = 0;  // odak: 0-256 bitiş azalması (256 tam)

// Bluetooth görevinin durumu
static uint32_t syCur = 0;  // çalan notanın faz artışı (bırakınca sönüm için)
static int32_t syEnv = 0;   // odak sesi: başlangıç yükselmesi
static uint32_t syRnd[2] = {0x9E3779B9u, 0x7F4A7C15u};
struct SyCh {
  int32_t b0, b1, b2, br, hp, drop;
};
static SyCh sySt[2];
static uint32_t sySea = 0;
struct SyStylo {
  float ph, env, lfo, hp, hpx, lo, bd, lp;
};
static SyStylo syS;
static const float SY_DUTY = 0.12f;  // darbe genişliği
static const float SY_LEVEL = 13000;  // ses düzeyi (RMS ~5500, tepe ~24000; host testi)

// PolyBLEP: darbenin kenarlarındaki örtüşmeyi (vızıltıya karışan yanlış frekansları) giderir
static inline float syBlep(float t, float dt) {
  if (t < dt) {
    t /= dt;
    return t + t - t * t - 1.f;
  }
  if (t > 1.f - dt) {
    t = (t - 1.f) / dt;
    return t * t + t + t + 1.f;
  }
  return 0.f;
}

static inline int32_t syWhite(int c) {  // -32768..32767
  uint32_t x = syRnd[c];
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  syRnd[c] = x;
  return (int32_t)(x >> 16) - 32768;
}
static inline int32_t sySat(int32_t v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : v; }

#include "ambient.h"  // kafe, şömine, gece, fırtına, tren, lo-fi

// Bir kanalın gürültü örneği: türler arası benzer düzey (RMS ~4500; host testinde ölçülür)
static inline int32_t syNoiseSample(int c, uint8_t kind) {
  SyCh& s = sySt[c];
  int32_t w = syWhite(c);
  switch (kind) {
    case NZ_WHITE:
      return w / 4;
    case NZ_PINK:
    case NZ_RAIN: {
      int32_t q = w / 4;  // Kellet: b0 .99765/.0990460, b1 .96300/.2965164, b2 .57000/1.0526913, +.1848 w
      s.b0 = (int32_t)((int64_t)s.b0 * 32691 >> 15) + (q * 3246 >> 15);
      s.b1 = (int32_t)((int64_t)s.b1 * 31556 >> 15) + (q * 9716 >> 15);
      s.b2 = (int32_t)((int64_t)s.b2 * 18678 >> 15) + (q * 34494 >> 15);
      int32_t p = s.b0 + s.b1 + s.b2 + (q * 6056 >> 15);
      if (kind == NZ_PINK) return p * 10 / 31;  // düzey: öbürleriyle aynı (RMS ~4500, host testi)
      // Yağmur: daha ince hışırtı (alçak frekansı kısılmış pembe) + damlalar
      s.hp += (p - s.hp) >> 6;
      int32_t v = (p - s.hp) / 2;
      if ((syRnd[c] & 0x3FF) == 0x155 && s.drop < 2000) s.drop = 6000 + (int32_t)(syRnd[c] >> 20);  // ~43/sn
      if (s.drop) {
        v += (int32_t)((int64_t)w * s.drop >> 15);
        s.drop -= (s.drop >> 7) + 1;
        if (s.drop < 0) s.drop = 0;
      }
      return v * 4 / 5;
    }
    case NZ_BROWN:
    case NZ_SEA: {
      s.br += w >> 6;
      s.br -= s.br >> 7;  // sızıntı: yavaş kayma olmasın
      int32_t v = s.br * 2;
      if (kind == NZ_BROWN) return v;
      // Dalga: ~12 sn'lik üçgen kabarma, %35 ile %130 arası
      uint32_t t = sySea >> 16;
      int32_t tri = (int32_t)(t < 32768 ? t : 65535 - t);  // 0..32767
      int32_t amp = 11469 + (tri * 31130 >> 15);           // 0,35..1,30 (Q15)
      return (int32_t)((int64_t)v * amp >> 15);
    }
  }
  return 0;
}

static inline void syFrame(uint8_t kind, int32_t& l, int32_t& r) {
  if (kind >= NZ_CAFE) return syAmbFrame(kind, l, r);
  sySea += 8116;  // bir tur ~12 sn: 2^32 / (44100 × 12)
  l = syNoiseSample(0, kind), r = syNoiseSample(1, kind);
}
// Şarkının altına serilen ortam sesi: syBed 0 yok, yoksa tür + 1. Şarkının çerçevelerine eklenir.
static volatile uint8_t syBed = 0, syBedLv = 1;  // düzey: 0 az, 1 orta, 2 çok
static void syBedMix(Frame* f, int32_t n, int32_t gain) {
  static const uint8_t LV[3] = {45, 85, 140};
  uint8_t kind = syBed - 1;
  int32_t g = gain * LV[syBedLv % 3] >> 8;
  for (int32_t i = 0; i < n; i++) {
    int32_t l, r;
    syFrame(kind, l, r);
    if (syEnv < 32767) syEnv++;
    f[i].channel1 = (int16_t)sySat(f[i].channel1 + ((int32_t)((int64_t)l * syEnv >> 15) * g >> 8));
    f[i].channel2 = (int16_t)sySat(f[i].channel2 + ((int32_t)((int64_t)r * syEnv >> 15) * g >> 8));
  }
}

// count çerçeveyi doldurur. gain: 0-256 (ses düzeyi × uyku azalması, music/player.h'den)
static void syFill(Frame* f, int32_t count, int32_t gain) {
  if (syMode == SY_STYLO) {
    uint32_t want = syInc;
    bool vib = syVib;
    SyStylo s = syS;
    if (want) syCur = want;
    float dt0 = syCur * 2.3283064e-10f;  // faz artışı / 2^32: frekans / 44100
    float k = SY_LEVEL * gain / 256;
    for (int32_t i = 0; i < count; i++) {
      if (want) s.env += (1.f - s.env) * 0.015f;  // vuruş ~5 ms
      else s.env -= s.env * 0.025f;              // bırakış ~2 ms
      float dt = dt0;
      s.lfo += 7.f / 44100;  // titreşim ~7 Hz, sinüse yakın
      if (s.lfo >= 1.f) s.lfo -= 1.f;
      if (vib) {
        float x = s.lfo * 2 - 1;
        dt *= 1.f + 0.025f * 4 * x * (1.f - fabsf(x));
      }
      s.ph += dt;
      if (s.ph >= 1.f) s.ph -= 1.f;
      float y = s.ph < SY_DUTY ? 1.f : -1.f;  // dar darbe
      y += syBlep(s.ph, dt);
      float t2 = s.ph - SY_DUTY;
      if (t2 < 0) t2 += 1.f;
      y -= syBlep(t2, dt);
      // Küçük hoparlör: pes kısılır (~280 Hz), ~1,5 kHz öne çıkar (SVF bant geçiren, Q 2), tiz yumuşar
      s.hp = 0.961f * (s.hp + y - s.hpx);
      s.hpx = y;
      s.lo += 0.2129f * s.bd;
      float hi = s.hp - s.lo - 0.5f * s.bd;
      s.bd += 0.2129f * hi;
      float o = s.hp + 0.6f * s.bd;
      s.lp += (o - s.lp) * 0.5f;
      int32_t v = (int32_t)(s.lp * s.env * k);
      f[i].channel1 = f[i].channel2 = (int16_t)sySat(v);
    }
    syS = s;
    return;
  }
  // Odak sesi: başta ~0,75 sn'de yükselir, sonunda syFadeQ ile azalır
  uint8_t kind = syNoise;
  int32_t g = gain * syFadeQ >> 8;
  for (int32_t i = 0; i < count; i++) {
    if (syEnv < 32767) syEnv++;
    int32_t e = syEnv, l, r;
    syFrame(kind, l, r);
    if (kind == NZ_LOFI) scTap((float)l, (float)r);  // sahne ve kahraman bu ritmi de duyar
    l = (int32_t)((int64_t)l * e >> 15) * g >> 8;
    r = (int32_t)((int64_t)r * e >> 15) * g >> 8;
    f[i].channel1 = (int16_t)sySat(l);
    f[i].channel2 = (int16_t)sySat(r);
  }
}

// Arayüzden (çekirdek 1). Başlatırken durum sıfırlanır: önceki sesin izi ve tıklama kalmasın.
static void syReset() {
  syEnv = 0;
  syCur = 0;
  memset(sySt, 0, sizeof sySt);
  memset(&syS, 0, sizeof syS);
  memset(&syA, 0, sizeof syA);
  sySea = 0;
}
// Notanın faz artışı: f × 2^32 / 44100. midi: 69 = La4 (440 Hz)
static uint32_t syIncForMidi(int midi) {
  float f = 440.0f * powf(2.0f, (midi - 69) / 12.0f);
  return (uint32_t)(f * 97391.548f);
}
static float syFreqForMidi(int midi) { return 440.0f * powf(2.0f, (midi - 69) / 12.0f); }
