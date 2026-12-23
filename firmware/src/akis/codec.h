#pragma once
// Akış oturumu · ses çözücü (docs/akis.md). Telefondaki kodlayıcının (muzik-kopru, Encoder.java) eşi.
// Neden hazır bir biçim değil: kartta boş bellek az. MP3 24 KB, AAC 60 KB'tan fazla ister; bu çözücünün bütün
// durumu 4,1 KB, işlemci payı MP3'ün üçte biri. 128–264 kbps.
//   Çerçeve 256 × 2 örnek (5,8 ms); 512 örneklik sinüs pencereli MDCT; 21 bant.
//   Bit dizisi (32 bitlik sözcükler, en üst bit önce): niceleme düzeyi 7, orta/yan 1; her kanalda bant yükseklikleri
//   (ilki 6 bit, sonrakiler fark) ve katsayılar (Rice kodu; sessize yakın bantlar dörderli gruplarla).
// Niceleme adımı bant yüksekliğinden hesaplanır (akStep): telefon ve kart aynı tamsayı hesabı yapar.
// Donanımsız başlık: test/host/akis_host.cpp Java kodlayıcının ürettiğini burada çözer.
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "tables.h"

static const int AK_N = 256, AK_BANDS = 21, AK_RATE = 44100;
static const int AK_MAX_WORDS = 64;  // bir çerçeve en çok 256 bayt (352 kbps)
static const uint8_t AK_EDGE[AK_BANDS + 1] = {0, 2, 4, 6, 8, 10, 12, 15, 18, 22, 27, 33, 40, 48, 58, 70, 85, 103, 125, 152, 185, 212};
static const int8_t AK_TILT[AK_BANDS] = {2, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 2, 2, 3, 3, 4, 5, 6, 8};
// Bandın niceleme adımı, 1/4 oktav. e: bandın yüksekliği (yarım oktav), lam: çerçevenin düzeyi (0..127)
static inline int akStep(int lam, int e, int b) { return lam - 40 + AK_TILT[b] + e; }

// Sözcükler komut belleğinde (IRAM) durabilir: yalnız 32 bitlik okuma. volatile: derleyici bayt okumasına çevirmesin
static inline uint32_t akRd(const uint32_t* p) { return *(const volatile uint32_t*)p; }

struct AkBits {
  const uint32_t* w;
  int words, pos = 0;  // bit
  bool over = false;   // veri bitti (bozuk çerçeve)
  AkBits(const uint32_t* p, int n) : w(p), words(n) {}
  uint32_t peek() const {  // sıradaki 32 bit
    int i = pos >> 5, s = pos & 31;
    uint32_t a = i < words ? akRd(w + i) : 0, b = i + 1 < words ? akRd(w + i + 1) : 0;
    return s ? a << s | b >> (32 - s) : a;
  }
  void skip(int n) {
    pos += n;
    if (pos > words * 32) over = true, pos = words * 32;
  }
  uint32_t get(int n) {
    if (!n) return 0;
    uint32_t v = peek() >> (32 - n);
    skip(n);
    return v;
  }
  int zeros(int max) {  // 1'e kadarki sıfırlar (en çok max); 1 de okunur
    uint32_t v = peek();
    int z = v ? __builtin_clz(v) : 32;
    if (z > max) z = max;
    skip(z + 1);
    return z;
  }
  int rice(int k) {
    int q = zeros(24);
    if (q == 24) return (int)get(16);  // kaçış
    return k ? q << k | (int)get(k) : q;
  }
};

struct AkDecoder {
  float ov[2][AK_N / 2];  // önceki pencerenin ikinci yarısı
  float x[2][AK_N];
  float t[AK_N];  // dönüşümün ara yeri (Bluetooth görevinin yığını küçük)
  uint32_t rnd = 1;
  uint32_t bad = 0;  // bozuk çerçeve

  void reset() {
    memset(ov, 0, sizeof ov);
    memset(x, 0, sizeof x);
  }
  static float pow2q(int q) {  // 2^(q/4)
    static const float F[4] = {1.f, 1.18920712f, 1.41421356f, 1.68179283f};
    return ldexpf(F[q & 3], q >> 2);
  }
  bool channel(AkBits& b, int lam, float* c) {
    uint8_t e[AK_BANDS];
    int v = (int)b.get(6);
    for (int i = 0; i < AK_BANDS; i++) {
      if (i) {
        int d = b.zeros(24);
        if (d) v += b.get(1) ? -d : d;
      }
      if (v < 0 || v > 63) return false;
      e[i] = (uint8_t)v;
    }
    for (int i = 0; i < AK_BANDS; i++) {
      int a = AK_EDGE[i], z = AK_EDGE[i + 1];
      if (!e[i]) {
        for (; a < z; a++) c[a] = 0;
        continue;
      }
      int q = akStep(lam, e[i], i), d = 2 * e[i] - q;
      if (d <= -4) {  // adımın çok altında: kendi yüksekliğinde hışırtı
        float g = pow2q(2 * e[i] - 2);
        for (; a < z; a++) {
          rnd = rnd * 1664525u + 1013904223u;
          c[a] = rnd & 0x80000000u ? g : -g;
        }
        continue;
      }
      float s = pow2q(q);
      int k = d >= 6 ? (d - 2) >> 2 : 0;
      for (int g = 0; a < z; a++, g++) {
        if (d <= 2 && !(g & 3) && !b.get(1)) {  // dördü de sıfır
          for (int j = 0; j < 4 && a < z; j++) c[a++] = 0;
          a--, g += 3;
          continue;
        }
        int m = b.rice(k);
        c[a] = !m ? 0.f : b.get(1) ? -(m - 0.05f) * s : (m - 0.05f) * s;
      }
      if (b.over) return false;
    }
    for (int i = AK_EDGE[AK_BANDS]; i < AK_N; i++) c[i] = 0;
    return true;
  }
  static void fft(float* t) {  // 128 nokta, karmaşık, yerinde
    for (int i = 1, j = 0; i < 128; i++) {
      int m = 64;
      for (; j & m; m >>= 1) j ^= m;
      j |= m;
      if (i < j) {
        float a = t[2 * i], b = t[2 * i + 1];
        t[2 * i] = t[2 * j], t[2 * i + 1] = t[2 * j + 1];
        t[2 * j] = a, t[2 * j + 1] = b;
      }
    }
    for (int i = 0; i < 256; i += 4) {  // ilk tur çarpansız
      float a = t[i], b = t[i + 1], c = t[i + 2], d = t[i + 3];
      t[i] = a + c, t[i + 1] = b + d, t[i + 2] = a - c, t[i + 3] = b - d;
    }
    for (int len = 4; len <= 128; len <<= 1) {
      int half = len >> 1, st = 128 / len;
      for (int k = 0; k < half; k++) {
        float wr = AK_FFT[2 * k * st], wi = AK_FFT[2 * k * st + 1];
        for (int i = k; i < 128; i += len) {
          float *p = t + 2 * i, *q = p + len;
          float r = q[0] * wr + q[1] * wi, s = q[1] * wr - q[0] * wi;
          q[0] = p[0] - r, q[1] = p[1] - s;
          p[0] += r, p[1] += s;
        }
      }
    }
  }
  void dct4(float* x) {  // 256 nokta, kendi tersi
    for (int n = 0; n < 128; n++) {
      float a = x[2 * n], b = x[AK_N - 1 - 2 * n], c = AK_TW[2 * n], s = AK_TW[2 * n + 1];
      t[2 * n] = a * c + b * s, t[2 * n + 1] = b * c - a * s;
    }
    fft(t);
    const float g = 0.08838835f;  // sqrt(2/256)
    for (int n = 0; n < 128; n++) {
      float a = t[2 * n] * g, b = t[2 * n + 1] * g, c = AK_TW[2 * n], s = AK_TW[2 * n + 1];
      x[2 * n] = a * c + b * s;
      x[AK_N - 1 - 2 * n] = a * s - b * c;
    }
  }
  static inline int16_t clip(float v) { return v > 32767.f ? 32767 : v < -32768.f ? -32768 : (int16_t)lrintf(v); }
  // Bir çerçeve: 256 × 2 örnek (sol, sağ). false: bozuk; önceki pencere sönerek biter, ses çıkar
  bool frame(const uint32_t* w, int words, int16_t* pcm) {
    AkBits b(w, words);
    int lam = (int)b.get(7);
    bool ms = b.get(1);
    bool ok = channel(b, lam, x[0]) && channel(b, lam, x[1]);
    if (!ok) {
      bad++;
      memset(x, 0, sizeof x);
    } else if (ms) {
      for (int i = 0; i < AK_EDGE[AK_BANDS]; i++) {
        float m = x[0][i], s = x[1][i];
        x[0][i] = m + s, x[1][i] = m - s;
      }
    }
    const int H = AK_N / 2;
    for (int c = 0; c < 2; c++) {
      float *y = x[c], *o = ov[c];
      dct4(y);
      // Açılım: (q, -q ters) penceresinin ilk yarısı + öncekinin ikinci yarısı (-p ters, -p)
      for (int i = 0; i < H; i++) {
        float q0 = y[H + i];
        pcm[2 * i + c] = clip(q0 * AK_WIN[i] - o[H - 1 - i] * AK_WIN[AK_N - 1 - i]);
        pcm[2 * (AK_N - 1 - i) + c] = clip(-q0 * AK_WIN[AK_N - 1 - i] - o[H - 1 - i] * AK_WIN[i]);
      }
      memcpy(o, y, H * sizeof(float));
    }
    return ok;
  }
};
