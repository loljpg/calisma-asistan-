#pragma once
// Ses üreteci: Stylophone ve odak sesleri (müzik oturumu). Kulaklığa giden ses MP3 yerine burada
// üretilir: Bluetooth görevinde, plA2dpData'dan (music/player.h). Bellek ayırmaz, SD'ye dokunmaz;
// durum birkaç değişken. Çözücü ve ön bellek gerekmez.
//
// Stylophone: kare dalga, yumuşatma (tek kutuplu alçak geçiren), ~6 Hz titreşim (±%1,5), tıklamasız
// zarf (~1 ms vuruş, ~12 ms bırakış). Odak sesleri: beyaz, pembe (Paul Kellet'in ekonomik süzgeci),
// kahverengi (sızıntılı toplayıcı), yağmur (pembe gürültü + rastgele damlalar), dalga (kahverengi
// gürültü × ~12 sn'lik yavaş kabarma). İki kanal ayrı gürültüden: geniş ses.
#include <Arduino.h>

enum : uint8_t { SY_OFF, SY_STYLO, SY_NOISE };
enum : uint8_t { NZ_WHITE, NZ_PINK, NZ_BROWN, NZ_RAIN, NZ_SEA, NZ_COUNT };
static const char* const NZ_NAMES[NZ_COUNT] = {"Beyaz", "Pembe", "Kahverengi", "Yağmur", "Dalga"};
static const char* const NZ_INFO[NZ_COUNT] = {"Düz hışırtı", "Yumuşak hışırtı", "Derin uğultu", "Çisenti ve damla",
                                              "Kabarıp çekilen"};

static volatile uint8_t syMode = SY_OFF;
static volatile uint8_t syNoise = NZ_BROWN;
static volatile uint32_t syInc = 0;   // Stylophone: basılı notanın faz artışı (0: tuşa dokunulmuyor)
static volatile bool syVib = true;    // titreşim
static volatile int32_t syFadeQ = 0;  // odak: 0-256 bitiş azalması (256 tam)

// Bluetooth görevinin durumu
static uint32_t syPhase = 0, syCur = 0, syLfo = 0;
static int32_t syEnv = 0, syLp = 0;
static uint32_t syRnd[2] = {0x9E3779B9u, 0x7F4A7C15u};
struct SyCh {
  int32_t b0, b1, b2, br, hp, drop;
};
static SyCh sySt[2];
static uint32_t sySea = 0;

static inline int32_t syWhite(int c) {  // -32768..32767
  uint32_t x = syRnd[c];
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  syRnd[c] = x;
  return (int32_t)(x >> 16) - 32768;
}
static inline int32_t sySat(int32_t v) { return v > 32767 ? 32767 : v < -32768 ? -32768 : v; }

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

// count çerçeveyi doldurur. gain: 0-256 (ses düzeyi × uyku azalması, music/player.h'den)
static void syFill(Frame* f, int32_t count, int32_t gain) {
  if (syMode == SY_STYLO) {
    uint32_t want = syInc;
    for (int32_t i = 0; i < count; i++) {
      if (want) {
        syCur = want;
        syEnv += (32767 - syEnv) >> 5;
      } else {
        syEnv -= (syEnv >> 9) + (syEnv > 0);
        if (syEnv < 0) syEnv = 0;
      }
      uint32_t inc = syCur;
      if (syVib) {
        syLfo += 584000;  // ~6 Hz (2^32 / 44100 × 6)
        int32_t t = (int32_t)(syLfo >> 16);
        t = (t < 32768 ? t : 65535 - t) - 16384;  // -16384..16383
        inc += (int32_t)((int64_t)(syCur >> 6) * t >> 14);
      }
      syPhase += inc;
      int32_t sq = (syPhase & 0x80000000u) ? 7000 : -7000;
      syLp += (sq - syLp) >> 1;
      int32_t v = (int32_t)((int64_t)syLp * syEnv >> 15) * gain >> 8;
      f[i].channel1 = f[i].channel2 = (int16_t)sySat(v);
    }
    return;
  }
  // Odak sesi: başta ~0,75 sn'de yükselir, sonunda syFadeQ ile azalır
  uint8_t kind = syNoise;
  int32_t g = gain * syFadeQ >> 8;
  for (int32_t i = 0; i < count; i++) {
    if (syEnv < 32767) syEnv++;
    sySea += 8116;  // bir tur ~12 sn: 2^32 / (44100 × 12)
    int32_t e = syEnv;
    int32_t l = (int32_t)((int64_t)syNoiseSample(0, kind) * e >> 15) * g >> 8;
    int32_t r = (int32_t)((int64_t)syNoiseSample(1, kind) * e >> 15) * g >> 8;
    f[i].channel1 = (int16_t)sySat(l);
    f[i].channel2 = (int16_t)sySat(r);
  }
}

// Arayüzden (çekirdek 1). Başlatırken durum sıfırlanır: önceki sesin izi ve tıklama kalmasın.
static void syReset() {
  syPhase = syLfo = 0;
  syEnv = syLp = 0;
  memset(sySt, 0, sizeof sySt);
  sySea = 0;
}
// Notanın faz artışı: f × 2^32 / 44100. midi: 69 = La4 (440 Hz)
static uint32_t syIncForMidi(int midi) {
  float f = 440.0f * powf(2.0f, (midi - 69) / 12.0f);
  return (uint32_t)(f * 97391.548f);
}
static float syFreqForMidi(int midi) { return 440.0f * powf(2.0f, (midi - 69) / 12.0f); }
