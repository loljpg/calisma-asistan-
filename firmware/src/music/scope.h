#pragma once
// Müzik oturumu · kulağın gördüğü: çalan sesten tayf (24 bant), yükseklik, vuruş ve tempo.
//  - scTap: Bluetooth görevinde, her çıkış örneğinde (ucuz): 22 kHz'lik 512 örneklik halka, 512 örnekte bir
//    bas ve toplam enerji (ritim için), sol/sağ yükseklik.
//  - scStep: arayüzde: son 512 örneğin sabit noktalı Fourier dönüşümü → bantlar; ritim halkasından vuruş
//    ve tempo. Sonuçlar gecikme sırasına girer: kulaklık sesi ~0,2 sn sonra verir, görüntü onu bekler.
//  - sig: sahnelerin okuduğu anlık durum (yumuşatılmış).
#include <Arduino.h>
#include <math.h>

static const int SC_N = 512, SC_BANDS = 24, SC_HOPS = 512, SC_DELAY = 24;

// 256 adımlık sinüs (Q15); dönüşüm, pencere ve sahneler kullanır
static int16_t svSin[256];
static void svSinInit() {
  if (svSin[64]) return;
  for (int i = 0; i < 256; i++) svSin[i] = (int16_t)lroundf(32767.f * sinf(i * 2 * (float)M_PI / 256));
}
static inline int svSn(int a) { return svSin[a & 255]; }        // −32767..32767
static inline int svCs(int a) { return svSin[(a + 64) & 255]; }

// --- Bluetooth görevi ---
static int16_t scRing[SC_N];
static volatile uint32_t scW = 0;       // halkaya yazılan örnek
static uint8_t scOn[SC_HOPS];           // ritim: her 11,6 ms'de bir bas enerjisi (log)
static volatile uint32_t scHop = 0;
static volatile float scMsL = 0, scMsR = 0;  // ortalama kare (0..1), yavaş azalır
struct ScTap {
  float lp = 0, eb = 0, el = 0, er = 0, half = 0;
  uint16_t n = 0;
};
static ScTap scT;
static uint8_t scLog(float e) {  // 0..255: −60..0 dB
  float d = 10.f * log10f(e + 1e-9f);
  return (uint8_t)constrain((d + 60.f) * 4.25f, 0.f, 255.f);
}
static inline void scTap(float L, float R) {
  ScTap& t = scT;
  float m = (L + R) * 0.5f;
  if (t.n & 1) {
    uint32_t w = scW;
    scRing[w % SC_N] = (int16_t)((m + t.half) * 0.5f);
    scW = w + 1;
  } else {
    t.half = m;
  }
  t.lp += (m - t.lp) * 0.02f;  // ~140 Hz
  t.eb += t.lp * t.lp;
  t.el += L * L;
  t.er += R * R;
  if (++t.n == 512) {
    const float k = 1.f / (512.f * 32768.f * 32768.f);
    uint32_t h = scHop;
    scOn[h % SC_HOPS] = scLog(t.eb * k * 4);
    scHop = h + 1;
    scMsL = scMsL * 0.6f + t.el * k * 0.4f;
    scMsR = scMsR * 0.6f + t.er * k * 0.4f;
    t.n = 0;
    t.eb = t.el = t.er = 0;
  }
}

// --- Fourier dönüşümü: 256 karmaşık nokta (512 gerçek örnek) ---
static void scFft(float* re, float* im) {
  const int N = 256;
  for (int i = 1, j = 0; i < N; i++) {
    int bit = N >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) std::swap(re[i], re[j]), std::swap(im[i], im[j]);
  }
  for (int len = 2; len <= N; len <<= 1) {
    int half = len / 2, step = 256 / len;
    for (int k = 0; k < half; k++) {
      const float wr = svCs(k * step) * (1.f / 32767), wi = -svSn(k * step) * (1.f / 32767);
      for (int i = k; i < N; i += len) {
        int j = i + half;
        float tr = wr * re[j] - wi * im[j], ti = wr * im[j] + wi * re[j];
        re[j] = re[i] - tr, im[j] = im[i] - ti;
        re[i] += tr, im[i] += ti;
      }
    }
  }
}
// Bantların ilk kutusu (kutu 43 Hz): basta tek tek, tizde genişleyerek; 43 Hz – 10 kHz
static const uint8_t SC_EDGE[SC_BANDS + 1] = {1,  2,  3,  4,  5,  6,  7,  9,  11, 13,  16,  19, 23,
                                              28, 34, 41, 50, 60, 73, 88, 107, 130, 158, 193, 235};

struct ScFrame {
  uint8_t b[SC_BANDS];
  uint8_t l, r, beat;
};
static ScFrame scQ[SC_DELAY];  // gecikme sırası (~23 ms'de bir)
static uint32_t scQn = 0, scQat[SC_DELAY];
static int scDelayMs = 200;  // kulaklığın gecikmesi (Kulaklık ekranından ayarlanır)

struct Signal {
  float band[SC_BANDS] = {0};  // 0..1
  float peak[SC_BANDS] = {0};  // tepe izi (yavaş düşer)
  float l = 0, r = 0;          // VU 0..1
  float bass = 0, mid = 0, treb = 0, lvl = 0;
  float beat = 0;   // vuruşta 1, sonra söner
  uint32_t beats = 0;
  float bpm = 0;    // 0: belirsiz
  float slow = 0;   // ~4 sn'lik ortalama yükseklik (bölüm değişimleri)
  bool live = false;
};
static Signal sig;

// --- Ritim: bas enerjisindeki sıçramalar; tempo öz ilintiden ---
struct ScBeat {
  uint32_t hop = 0;    // işlenen son adım
  float mean = 0, last = 0;
  uint32_t lastHop = 0;
  uint32_t bpmHop = 0, from = 0;  // son tempo ölçümü; şarkının başladığı adım
  uint8_t miss = 0;
};
static ScBeat scB;
static int scFlux(uint32_t h) {  // h. adımda enerji artışı (iki adım öncesine göre)
  int d = (int)scOn[h % SC_HOPS] - (int)scOn[(h - 2) % SC_HOPS];
  return d > 0 ? d : 0;
}
static float scConf = 0;  // son tempo ölçümünün belirginliği (tepe / ortalama)
static float scTempo(uint32_t end, uint32_t from, uint8_t* fx) {  // son ~5,8 sn'den BPM; güven yoksa 0
  int n = (int)std::min<uint32_t>(end - from, SC_HOPS - 4);
  if (n < 260) return 0;
  for (int i = 0; i < n; i++) fx[i] = (uint8_t)scFlux(end - 1 - i);
  const float hopMs = 512000.f / 44100.f;
  int best = 0;
  float bv = 0, sum = 0;
  int cnt = 0;
  static float ac[3];
  auto corr = [&](int lag) {
    int32_t s = 0;
    for (int i = 0; i + lag < n; i++) s += (int32_t)fx[i] * fx[i + lag];
    return (float)s / (n - lag);
  };
  for (int lag = 26; lag <= 78; lag++) {  // 66–199 BPM
    float c = corr(lag) + 0.5f * corr(lag * 2);
    float bpm = 60000.f / (lag * hopMs), w = 1.f - 0.25f * fabsf(log2f(bpm / 118.f));  // 118 çevresine hafif eğilim
    c *= w;
    sum += c;
    cnt++;
    if (c > bv) bv = c, best = lag;
  }
  scConf = cnt ? bv * cnt / (sum + 1e-3f) : 0;
  if (!best || scConf < 2.4f || bv < 4) return 0;
  // İnce ayar: iki vuruşluk gecikmenin çevresinde parabol
  int l4 = best * 2, mx = l4;
  float mv = -1;
  for (int l = l4 - 2; l <= l4 + 2; l++) {
    float c = corr(l);
    if (c > mv) mv = c, mx = l;
  }
  ac[0] = corr(mx - 1), ac[1] = mv, ac[2] = corr(mx + 1);
  float den = ac[0] - 2 * ac[1] + ac[2], off = fabsf(den) > 1e-3f ? 0.5f * (ac[0] - ac[2]) / den : 0;
  return 60000.f / ((mx + constrain(off, -0.6f, 0.6f)) / 2 * hopMs);
}

static float scGain = 1;  // kısık şarkılarda da bantlar dolsun (otomatik kazanç)
static void scReset() {
  scB = ScBeat();
  scB.hop = scB.bpmHop = scB.from = scHop;
  sig.bpm = 0;
  sig.beat = 0;
}

// Yeni örnek varsa bir çözümleme karesi üretir. work: 512 float geçici yer (çizim ara belleğinden).
static bool scStep(uint32_t now, float* work) {
  static uint32_t seen = 0, lastAt = 0;
  uint32_t w = scW;
  if (w - seen < 256 || now - lastAt < 20) return false;
  seen = w;
  lastAt = now;
  float *re = work, *im = work + 256;
  for (int i = 0; i < SC_N; i++) {
    float s = (float)scRing[(w + i) % SC_N] * (65534 - svCs(i >> 1) - svCs((i + 1) >> 1)) * (0.5f / 65534 / 256);  // Hann
    if (i & 1) im[i >> 1] = s;
    else re[i >> 1] = s;
  }
  scFft(re, im);
  ScFrame& f = scQ[scQn % SC_DELAY];
  float top = 0;
  for (int b = 0; b < SC_BANDS; b++) {
    float e = 0;
    for (int k = SC_EDGE[b]; k < SC_EDGE[b + 1]; k++) {
      // Gerçek dönüşümün k. kutusu, çift/tek örnekler karmaşık olarak birlikte dönüştürüldüğü için ayrılır
      float ar = re[k] + re[256 - k], ai = im[k] - im[256 - k], br = im[k] + im[256 - k], bi = re[256 - k] - re[k];
      float c = (svCs(k >> 1) + svCs((k + 1) >> 1)) * (0.5f / 32767), s = (svSn(k >> 1) + svSn((k + 1) >> 1)) * (0.5f / 32767);
      float xr = ar + br * c + bi * s, xi = ai + bi * c - br * s;
      e += xr * xr + xi * xi;
    }
    e = sqrtf(e) * (1.f + b * 0.16f);  // tizler müzikte doğal olarak zayıftır
    float v = (20.f * log10f(e * scGain + 1.f) - 18.f) / 48.f;  // 48 dB'lik pencere
    if (v > top) top = v;
    f.b[b] = (uint8_t)constrain(v * 255.f, 0.f, 255.f);
  }
  // Otomatik kazanç: en yüksek bant ~0,9'da kalsın
  if (top > 0.95f) scGain *= 0.93f;
  else if (top > 0.2f && top < 0.85f) scGain *= 1.006f;
  scGain = constrain(scGain, 0.3f, 12.f);
  auto vu = [](float ms) { return (uint8_t)constrain((10.f * log10f(ms + 1e-7f) + 42.f) * 6.4f, 0.f, 255.f); };
  f.l = vu(scMsL);
  f.r = vu(scMsR);
  // Vuruş
  f.beat = 0;
  uint32_t h = scHop;
  if (h - scB.hop > 60) scB.hop = h - 4;
  for (; scB.hop != h; scB.hop++) {
    int fl = scFlux(scB.hop);
    float thr = scB.mean * 2.2f + 9;
    uint32_t gap = scB.hop - scB.lastHop;
    uint32_t minGap = sig.bpm > 0 ? (uint32_t)(0.62f * 60000.f / sig.bpm / 11.61f) : 22;  // en az 255 ms
    if (fl > thr && scOn[scB.hop % SC_HOPS] > 90 && gap >= minGap) {
      f.beat = 1;
      scB.lastHop = scB.hop;
    }
    scB.mean += (fl - scB.mean) * 0.03f;
  }
  if (h - scB.bpmHop > 160) {  // ~1,9 sn'de bir
    float b = scTempo(h, scB.from + 2, (uint8_t*)work);
    if (b > 0) {
      sig.bpm = sig.bpm > 0 && fabsf(sig.bpm - b) < 6 ? sig.bpm * 0.6f + b * 0.4f : b;
      scB.miss = 0;
    } else if (++scB.miss >= 5) {  // ~10 sn'dir belirgin ritim yok
      sig.bpm = 0;
    }
    scB.bpmHop = h;
  }
  scQat[scQn % SC_DELAY] = now;
  scQn++;
  return true;
}

// Sahne sinyali: gecikmesi dolan kareye yumuşak geçiş. live: ses gerçekten akıyor
static void scShow(uint32_t now, float dt, bool live) {
  static uint32_t shown = 0;
  sig.live = live;
  const ScFrame* f = nullptr;
  if (scQn - shown > SC_DELAY) shown = scQn - SC_DELAY;
  while (live && shown != scQn && (int32_t)(now - scQat[shown % SC_DELAY]) >= scDelayMs) {
    f = &scQ[shown % SC_DELAY];
    shown++;
    if (f->beat) {
      sig.beat = 1;
      sig.beats++;
    }
  }
  static ScFrame cur;
  if (f) cur = *f;
  float up = 1 - expf(-dt * 38), dn = 1 - expf(-dt * 9), t = now * 0.001f;
  for (int b = 0; b < SC_BANDS; b++) {
    float v = live ? cur.b[b] / 255.f : 0.07f + 0.05f * sinf(t * 0.9f + b * 0.5f) + 0.03f * sinf(t * 1.7f - b * 0.31f);
    sig.band[b] += (v - sig.band[b]) * (v > sig.band[b] ? up : dn);
    sig.peak[b] = std::max(sig.band[b], sig.peak[b] - dt * 0.45f);
  }
  auto avg = [](int a, int b) {
    float s = 0;
    for (int i = a; i < b; i++) s += sig.band[i];
    return s / (b - a);
  };
  sig.bass = avg(0, 5);
  sig.mid = avg(6, 15);
  sig.treb = avg(16, SC_BANDS);
  sig.lvl = (sig.bass + sig.mid + sig.treb) / 3;
  sig.slow += (sig.lvl - sig.slow) * std::min(1.f, dt * 0.3f);
  float tl = live ? cur.l / 255.f : 0, tr = live ? cur.r / 255.f : 0;  // VU: ~300 ms'de oturur
  sig.l += (tl - sig.l) * std::min(1.f, dt * 11);
  sig.r += (tr - sig.r) * std::min(1.f, dt * 11);
  sig.beat *= expf(-dt * 5.5f);
  if (!live) sig.beat = 0;
}
