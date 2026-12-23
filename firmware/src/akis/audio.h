#pragma once
// Telefondan müzik · ses yolu: Bluetooth görevi ses istedikçe halkadaki çerçeve çözülür (codec.h), düzeyi ayarlanır,
// sahne için dinlenir (music/scope.h). Kulaklık yavaşlarsa halka dolar, telefon bekler; telefon yavaşlarsa halka
// boşalır, ses sönerek susar ve yeniden dolunca sürer.
#include "link.h"

static volatile bool akWant = true;           // çalınsın (duraklatınca halka olduğu yerde bekler)
static int akVol = 60;                        // 0-100 (müzik oturumuyla ortak kayıt)
static volatile int32_t akFade = 256;         // 0-256: pomodoro geçişi
static volatile bool akAudio = false;         // kulaklığa ses akışı açık
static volatile uint32_t akPullAt = 0;        // Bluetooth görevinin son ses istediği an
static volatile uint32_t akSoundAt = 0;       // en son gerçekten ses çalınan an
static volatile uint32_t akHic = 0, akHicMax = 0;  // Bluetooth 150 ms'den uzun ses istemedi (radyo)
static volatile uint32_t akDecUs = 0;         // bir istekteki en uzun işlem
static volatile uint32_t akGaps = 0;          // ses istenirken halka boştu
static int16_t akPcm[AK_N * 2];
static int akPi = 0, akPn = 0;
static float akG = 0;                         // o anki düzey (0..1): değişimler yumuşak
static float akLastL = 0, akLastR = 0;

static float akGainTarget() { return akWant ? (float)akVol * akVol / 10000.f * akFade / 256.f : 0.f; }
static bool akSounding() { return akSoundAt && millis() - akSoundAt < 300; }

static int32_t akPull(Frame* d, int32_t n) {
  uint32_t t0 = micros(), ms = millis();
  if (akPullAt && ms - akPullAt > 150 && akAudio) {
    akHic++;
    if (ms - akPullAt > akHicMax) akHicMax = ms - akPullAt;
  }
  akPullAt = ms;
  float tg = akGainTarget();
  bool lock = xSemaphoreTake(akRingMtx, 0) == pdTRUE;
  for (int32_t i = 0; i < n; i++) {
    if (akPi >= akPn && lock && (akWant || akG > 0.0005f)) {
      const uint32_t* w;
      int len = 0, r = akRing.next(w, len, ms);
      if (r > 0) {
        akDec.frame(w, len, akPcm);
        akRing.advance();
        akPi = 0, akPn = AK_N;
        akSoundAt = ms ? ms : 1;
      } else if (r < 0) {  // hiç gelmeyen paket: önceki pencere sönerek biter
        akDec.frame(nullptr, 0, akPcm);
        akPi = 0, akPn = AK_N;
      }
    }
    float L, R;
    if (akPi < akPn && (akWant || akG > 0.0005f)) {
      akG += (tg - akG) * 0.0015f;  // ~15 ms
      L = akLastL = akPcm[2 * akPi] * akG;
      R = akLastR = akPcm[2 * akPi + 1] * akG;
      akPi++;
      scTap(akPcm[2 * akPi - 2] * 0.8f, akPcm[2 * akPi - 1] * 0.8f);  // sahne ses düzeyinden bağımsız
    } else {  // ses yok: son örnekten yumuşak iniş (tık olmasın)
      L = akLastL *= 0.995f;
      R = akLastR *= 0.995f;
      if (!akWant) akG = 0;
      scTap(0, 0);
    }
    d[i].channel1 = (int16_t)L;
    d[i].channel2 = (int16_t)R;
  }
  if (lock) xSemaphoreGive(akRingMtx);
  uint32_t us = micros() - t0;
  if (us > akDecUs) akDecUs = us;
  return n;
}

// Halkanın yuvaları. Önce komut belleği (IRAM: yalnız 32 bitlik erişim, başka işe yaramıyor), sonra genel bellek;
// Bluetooth ile Wi-Fi'ye keep kadar yer kalır. Dönen: yuva sayısı.
static uint32_t akFree8() {
#ifndef HOST
  return heap_caps_get_free_size(MALLOC_CAP_8BIT);
#else
  return 60000;
#endif
}
static int akIramSlots = 0;
static int akRingGrow(int want, uint32_t keep) {
  int n = akRing.n;
  if (want > AK_MAXN) want = AK_MAXN;
  while (n < want) {
    uint32_t* p = nullptr;
#ifndef HOST
    if (n == akIramSlots) {
      p = (uint32_t*)heap_caps_malloc(AK_PAYW * 4, MALLOC_CAP_EXEC | MALLOC_CAP_32BIT);
      if (p && (uint32_t)p >= 0x400A0000u) heap_caps_free(p), p = nullptr;  // orası genel bellekle ortak: sayılmaz
      if (p) akIramSlots++;
    }
#endif
    if (!p) {
      if (akFree8() < keep + AK_PAYW * 4 + 64) break;
      p = (uint32_t*)malloc(AK_PAYW * 4);
    }
    if (!p) break;
    akRing.s[n].w = p;
    akRing.s[n].seq1 = 0;
    n++;
  }
  return akRing.n = n;  // yalnız akTake kapalıyken çağrılır: halka boş
}
