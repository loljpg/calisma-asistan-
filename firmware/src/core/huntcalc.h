#pragma once
// Tilki avı (yön bulma) ve konum hesapları: bilgisayarda test edilir. Sistem tarafı sys/hunt.h.
//
// Yöntem: kart göğse tutulur, kişi yerinde döner. Vücut (çoğu su) 2,4 GHz'i 5-15 dB söndürür; hedef
// sırtta kalınca sinyal düşer, yüze gelince yükselir. Her açı dilimine (8 × 45°) düşen RSSI'lerin
// ortalaması alınır; dilimlerin birinci harmoniği (cos/sin ağırlıklı toplam) en güçlü yönü verir.
// Bu, tek dilimin gürültüsüne göre çok daha sağlamdır. Derinlik (en güçlü - en zayıf dilim) güveni
// söyler: 6 dB üstü iyi, 3-6 dB zayıf, altı belirsiz (yansıma çok ya da hedef çok yakın).
// Açı iki yerden gelir: telefonun pusulası (DAXEN Gözcü, saat yönünde derece, 0 kuzey) ya da sayaçlı
// dönüş (telefon yoksa: kart her 1,5 sn'de ışık yakar, kişi her ışıkta 45° sağa döner).
// İki ayrı yerden bulunan iki yön haritada kesişir: hedefin tahmini yeri.
#include <cmath>
#include <cstdint>
#include <cstring>

#define HT_BINS 8
#define HT_STEP_MS 1500  // sayaçlı dönüşte bir dilimin süresi

struct FoxHunt {
  float sum[HT_BINS];
  uint16_t cnt[HT_BINS];
  float ema = 0;   // sıcak-soğuk: yumuşatılmış sinyal
  float slow = 0;  // daha yavaş ortalama (ısınıyor mu, soğuyor mu)
  bool emaOk = false;
  FoxHunt() { reset(); }
  void reset() {
    memset(sum, 0, sizeof sum);
    memset(cnt, 0, sizeof cnt);
  }
  static int binOf(float deg) {
    float d = fmodf(deg, 360.f);
    if (d < 0) d += 360.f;
    return ((int)((d + 22.5f) / 45.f)) % HT_BINS;
  }
  void add(float deg, int rssi) {
    if (rssi >= 0 || rssi < -100) return;
    int b = binOf(deg);
    sum[b] += rssi;
    cnt[b]++;
  }
  // sıcak-soğuk: her pakette
  void feed(int rssi) {
    if (rssi >= 0 || rssi < -100) return;
    if (!emaOk) ema = slow = rssi, emaOk = true;
    ema += (rssi - ema) * 0.25f;
    slow += (rssi - slow) * 0.04f;
  }
  int trend() const { return !emaOk ? 0 : ema - slow > 1.5f ? 1 : ema - slow < -1.5f ? -1 : 0; }  // 1 ısınıyor
  float mean(int b) const { return cnt[b] ? sum[b] / cnt[b] : 0; }
  int filled() const {
    int n = 0;
    for (int b = 0; b < HT_BINS; b++) n += cnt[b] >= 2;
    return n;
  }
  // En güçlü yön (derece, saat yönünde) ve derinlik (dB). En az 6 dilim dolu olmalı.
  bool result(float& bearing, float& depth) const {
    if (filled() < 6) return false;
    float m = 0, lo = 1e9, hi = -1e9;
    int k = 0;
    for (int b = 0; b < HT_BINS; b++)
      if (cnt[b] >= 2) m += mean(b), k++;
    m /= k;
    float x = 0, y = 0;
    for (int b = 0; b < HT_BINS; b++) {
      if (cnt[b] < 2) continue;
      float v = mean(b), a = b * 45.f * (float)M_PI / 180.f;
      x += (v - m) * sinf(a), y += (v - m) * cosf(a);  // 0° yukarı, saat yönü
      lo = fminf(lo, v), hi = fmaxf(hi, v);
    }
    if (x == 0 && y == 0) return false;
    bearing = atan2f(x, y) * 180.f / (float)M_PI;
    if (bearing < 0) bearing += 360.f;
    depth = hi - lo;
    return true;
  }
  // 0 belirsiz, 1 zayıf, 2 iyi
  static int quality(float depth) { return depth >= 6 ? 2 : depth >= 3 ? 1 : 0; }
};

// Sıcak-soğuk: ışığın yanıp sönme yarı periyodu (ms). Yakın (güçlü) hızlı, uzak yavaş.
static uint16_t htBlinkMs(float rssi) {
  float t = (rssi + 90.f) / 55.f;  // -90 → 0, -35 → 1
  t = t < 0 ? 0 : t > 1 ? 1 : t;
  return (uint16_t)(700 - 620 * t);  // 700 .. 80 ms
}

// RSSI'den kaba uzaklık (m): log-uzaklık modeli. tx1m: 1 m'deki sinyal, n: ortam üssü (ev içi 2,7..3,5)
static float htMeters(float rssi, float tx1m = -45.f, float n = 3.f) {
  if (rssi >= 0) return 0;
  float d = powf(10.f, (tx1m - rssi) / (10.f * n));
  return d < 0.3f ? 0.3f : d > 40 ? 40 : d;
}

// İki yönün kesişimi. Noktalar harita karesi, yönler saat yönünde derece (0 yukarı).
// false: yönler neredeyse paralel ya da kesişim geride kalıyor.
static bool htCross(float x1, float y1, float b1, float x2, float y2, float b2, float& x, float& y) {
  float a1 = b1 * (float)M_PI / 180.f, a2 = b2 * (float)M_PI / 180.f;
  float dx1 = sinf(a1), dy1 = -cosf(a1), dx2 = sinf(a2), dy2 = -cosf(a2);  // ekranda y aşağı
  float den = dx1 * dy2 - dy1 * dx2;
  if (fabsf(den) < 0.17f) return false;  // ~10°'den dar açı
  float t = ((x2 - x1) * dy2 - (y2 - y1) * dx2) / den;
  float u = ((x2 - x1) * dy1 - (y2 - y1) * dx1) / den;
  if (t < 0 || u < 0) return false;
  x = x1 + t * dx1, y = y1 + t * dy1;
  return true;
}

// Ağırlıklı merkez: düğümlerin yerleri ve duydukları sinyal. Güçlü duyan düğüm ağır basar
// (ağırlık 1/uzaklık²). En az 2 düğüm gerekir. Gerçek üçgenlemeye göre kaba ama ev içi yansımalarda
// RSSI'den uzaklık zaten ±%50 şaşar; bu yöntem o hataya en az duyarlı olanıdır.
static bool htCentroid(const float* nx, const float* ny, const int8_t* rssi, int n, float& x, float& y) {
  float sw = 0, sx = 0, sy = 0;
  int k = 0;
  for (int i = 0; i < n; i++) {
    if (rssi[i] >= 0 || rssi[i] < -100) continue;
    float d = htMeters(rssi[i]);
    float w = 1.f / (d * d);
    sw += w, sx += w * nx[i], sy += w * ny[i], k++;
  }
  if (k < 2 || sw <= 0) return false;
  x = sx / sw, y = sy / sw;
  return true;
}

// Bölge: kartın odasında öğretilen sinyale göre. fpHere: kartın odasında telefonun ölçülen sinyali.
// 0 bilinmiyor, 1 bu oda, 2 yan oda, 3 uzak
static int htZone(int rssi, int fpHere) {
  if (rssi >= 0 || !fpHere) return 0;
  int d = fpHere - rssi;
  return d <= 6 ? 1 : d <= 15 ? 2 : 3;
}
