#pragma once
// Oda Nöbetçisi'nin donanımdan bağımsız hesapları (bilgisayarda test edilir).
//
// Wi-Fi sinyali odadan geçerken duvarlardan, eşyalardan ve insanlardan yansır. Biri yürüdüğünde
// yansımalar değişir ve kartın her pakette ölçtüğü kanal bilgisi (CSI: 52 alt taşıyıcının genliği)
// titrer. Boş odada bu titreme küçük ve düzenlidir; nöbetçi önce odanın sakin hâlini öğrenir
// (taban ve oynama), sonra tabanın çok üstüne çıkan titremeyi "hareket" sayar. CSI gelmezse
// (eski sürücü, ağ değişti) yedek olarak RSSI oynaması kullanılır, ama o çok daha kabadır.
// Işık sensörü ayrıca ani ışık değişimini (lamba yandı, kapı açıldı) yakalar.
//
// Akış: sys/sentry.h her pakette csiJitter ile bir titreme değeri üretir, 250 ms'lik pencerelerin
// ortalamasını Sentry::window'a verir; ışığı her 250 ms Sentry::light'a. Sentry kurulma gecikmesini,
// öğrenmeyi, hareket olaylarını ve ışık olaylarını yönetir; sistem katmanı yalnızca ölçer, kaydeder
// ve ışığı yakar.
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstring>
#include "sirala.h"

// --- CSI genlikleri ----------------------------------------------------------
// ESP32 LLTF tamponu: 64 alt taşıyıcı × (sanal, gerçel) int8. 0..31 pozitif, 32..63 negatif frekans.
// Kullanılanlar 2..26 ve 38..63 (DC ve koruma bantları boş; 1. alt taşıyıcı tamponun ilk 4 baytında,
// ESP32'de bu baytlar donanım yüzünden çoğu pakette bozuk: first_word_invalid).
#define CSI_SUB 51
static int csiAmps(const int8_t* buf, int len, float* out) {
  if (!buf || len < 128) return 0;
  int n = 0;
  for (int i = 0; i < 64; i++) {
    if (!((i >= 2 && i <= 26) || (i >= 38 && i <= 63))) continue;
    float im = buf[2 * i], re = buf[2 * i + 1];
    out[n++] = std::sqrt(im * im + re * re);
  }
  return n;
}

// Ortalamaya bölünmüş genliklerin iki paket arasındaki ortalama mutlak farkı (kazanç değişimi etkilemez).
// prev boşsa (ilk paket) -1. (Eski ölçü; testlerde karşılaştırma için duruyor.)
static float csiJitter(float* prev, bool& havePrev, const float* cur, int n) {
  float sum = 0;
  for (int i = 0; i < n; i++) sum += cur[i];
  if (n <= 0 || sum < 1) return -1;
  float k = n / sum, d = 0;
  for (int i = 0; i < n; i++) {
    float v = cur[i] * k;
    if (havePrev) d += std::fabs(v - prev[i]);
    prev[i] = v;
  }
  bool had = havePrev;
  havePrev = true;
  return had ? d / n : -1;
}

// Kısa süreli kanal resminden sapma: her paket, son ~0,4 sn'nin yumuşatılmış resmiyle karşılaştırılır.
// Ardışık iki paket (40 ms arayla) arasındaki fark yavaş hareketi (kalkmak, uzakta yürümek) neredeyse
// hiç görmez, paket gürültüsünü ise tam görür; resimden sapma ise hareketin kanalı ne kadar
// "kaydırdığını" ölçer. Kazanç değişimi etkilemez (genlikler ortalamaya bölünür).
// fw-v151: (1) resim süresi paket hızından bağımsız (~0,4 sn; dtMs paket arası), (2) alt taşıyıcılar
// sakin odadaki kendi gürültüleriyle ağırlıklanır (1/std): sönüm noktasına düşen, hep titreyen alt
// taşıyıcı ölçüyü boğmaz. Gürültü yalnız hareket yokken öğrenilir (hold: hareket sürüyor).
#define CSI_WARM 100  // ağırlıklara geçmeden önce paket sayısı
struct CsiTrack {
  float ref[CSI_SUB], var[CSI_SUB];
  bool have = false, weigh = true;  // weigh: sınamada eşit ağırlıkla karşılaştırmak için
  int seen = 0;
  void reset() { have = false, seen = 0; }
  float feed(const float* cur, int n, float dtMs = 40, bool hold = false) {
    if (n != CSI_SUB) return -1;
    float sum = 0;
    for (int i = 0; i < n; i++) sum += cur[i];
    if (sum < 1) return -1;
    float k = n / sum;
    if (!have) {
      for (int i = 0; i < n; i++) ref[i] = cur[i] * k, var[i] = 0;
      have = true;
      seen = 0;
      return -1;
    }
    float a = std::max(0.03f, std::min(0.3f, 0.1f * dtMs / 40.f));
    bool learn = !hold || seen < CSI_WARM;
    float b = seen < CSI_WARM ? 1.f / (seen + 1) : 0.004f;
    float mv = 0;
    if (seen >= CSI_WARM) {
      for (int i = 0; i < n; i++) mv += var[i];
      mv = mv / n * 0.25f + 1e-9f;  // ağırlık tavanı: ortalama gürültünün dörtte biri altı sayılmaz
    }
    float d = 0, ws = 0;
    for (int i = 0; i < n; i++) {
      float v = cur[i] * k, e = v - ref[i];
      float w = weigh && seen >= CSI_WARM ? 1.f / std::sqrt(var[i] + mv) : 1.f;
      d += w * std::fabs(e), ws += w;
      ref[i] += a * e;
      if (learn) var[i] += b * (e * e - var[i]);
    }
    if (seen < 100000) seen++;
    return d / ws;
  }
};

// Hampel süzgeci (son 7 paket): ortancadan 3 × 1,4826 × MAD'den uzak paket, ortancayla değiştirilir.
// Tek paketlik bozulma (başka cihazın yayını, girişim) pencere ortalamasını şişirmez; gerçek hareket
// birkaç paket sürdüğü için ortanca ona kayar ve geçer. ESPectre'de de varsayılan (pencere 7).
struct Hampel7 {
  float w[7];
  int n = 0, at = 0;
  void reset() { n = at = 0; }
  float feed(float x) {
    w[at] = x, at = (at + 1) % 7;
    if (n < 7) n++;
    if (n < 5) return x;
    float s[7], dv[7];
    for (int i = 0; i < n; i++) s[i] = w[i];
    sirala(s, n, [](float a, float b) { return a < b; });
    float med = s[n / 2];
    for (int i = 0; i < n; i++) dv[i] = std::fabs(s[i] - med);
    sirala(dv, n, [](float a, float b) { return a < b; });
    float lim = std::max(3 * 1.4826f * dv[n / 2], 0.25f * med);
    return std::fabs(x - med) > lim ? med : x;
  }
};

// Zamansal tutarlılık: son 32 paketin sapma dizisinin 1 gecikmeli öz ilintisi (−1..1). Gürültü
// paketten pakete bağımsızdır (≈0); hareket birkaç yüz ms süren bir zarf çizer (0,4..0,9). ESPectre
// karşılaştırmalarında en ayırt edici iki özellikten biri. Puanı düşük ama tutarlı yavaş hareketi
// (sürünerek yaklaşmak, sandalyeden kalkmak) yakalamakta kullanılır.
#define COH_N 32
struct Coherence {
  float x[COH_N];
  int n = 0, at = 0;
  void reset() { n = at = 0; }
  void push(float v) {
    x[at] = v, at = (at + 1) % COH_N;
    if (n < COH_N) n++;
  }
  float ac() const {
    if (n < 12) return 0;
    float m = 0;
    for (int i = 0; i < n; i++) m += x[i];
    m /= n;
    float num = 0, den = 0;
    int s = n < COH_N ? 0 : at;  // en eski
    float prev = x[s] - m;
    den += prev * prev;
    for (int k = 1; k < n; k++) {
      float c = x[(s + k) % COH_N] - m;
      num += c * prev, den += c * c, prev = c;
    }
    return den > 1e-12f ? num / den : 0;
  }
};

// Paket türü seçimi. Modem bize iki tür paket gönderir: 802.11n (HT; ping yanıtlarımız) ve eski tür
// (yayın, çoklu yayın). İkisinin kanal resmi farklı çıkar; karışınca ölçü gürültüye boğulur. Pencerede
// en çok gelen tür kilitlenir, yalnızca o kullanılır; kilitli tür 4 sn hiç gelmezse diğerine geçilir
// (switched: ölçek değişti, yeniden öğrenilmeli).
struct CsiPick {
  int cls = -1;
  uint32_t lastAt = 0;
  bool switched = false;
  void reset() { cls = -1, switched = false; }
  int pick(int n0, int n1, uint32_t ms) {
    switched = false;
    if (cls >= 0) {
      int nc = cls ? n1 : n0;
      if (nc) lastAt = ms;
      else if (n0 + n1 >= 2 && ms - lastAt > 4000) {
        cls = n1 >= n0 ? 1 : 0;
        lastAt = ms;
        switched = true;
      }
      return cls;
    }
    if (n0 + n1 < 2) return -1;
    cls = n1 >= n0 ? 1 : 0;
    lastAt = ms;
    return cls;
  }
};

// Kaynak seçimi (CSI / RSSI). CSI seyrek ya da kesik gelirse eskiden her gelişte CSI'ya, her kesintide
// RSSI'ye geçilip oda yeniden öğreniliyordu; o sırada hareket kaçıyordu. Artık:
//  - CSI'ya geçmek için son 8 pencerenin en az 6'sında CSI paketi olmalı (2 sn düzenli akış),
//  - CSI'dan düşmek için 20 sn hiç paket gelmemeli (açılışta, hiç görülmemişse 6 sn).
// Geçişler seyrek olsun diye RSSI'ye düştükten sonra en az 10 sn orada kalınır.
struct SrcPick {
  uint8_t cur = 0;  // StSrc: 0 yok, 1 CSI, 2 RSSI (enum aşağıda; sayı olarak tutulur)
  uint8_t hist = 0;
  uint32_t lastCsi = 0, since = 0;
  bool seen = false, started = false;
  uint32_t startMs = 0;
  void reset() { cur = 0, hist = 0, seen = false, started = false; }
  int recent() const {
    int c = 0;
    for (int i = 0; i < 8; i++) c += (hist >> i) & 1;
    return c;
  }
  // csiPkts: bu pencerede CSI paketi var; csiOn: CSI açık; rssiOk: RSSI okunabiliyor
  uint8_t pick(bool csiPkts, bool csiOn, bool rssiOk, uint32_t ms) {
    if (!started) started = true, startMs = ms, lastCsi = ms, since = ms;
    hist = (uint8_t)((hist << 1) | (csiPkts ? 1 : 0));
    if (csiPkts) lastCsi = ms, seen = true;
    uint8_t want = cur;
    if (cur == 1) {
      if (!csiOn || ms - lastCsi > (seen ? 20000u : 6000u)) want = rssiOk ? 2 : 0;
    } else if (csiOn && recent() >= 6 && (cur == 0 || ms - since >= 10000)) {
      want = 1;
    } else if (cur == 0 && (!csiOn || ms - startMs >= 6000)) {
      want = rssiOk ? 2 : 0;
    } else if (cur == 2 && !rssiOk) {
      want = 0;
    }
    if (want != cur) cur = want, since = ms;
    return cur;
  }
};

// --- Hareket algılayıcı ---------------------------------------------------------
// Pencere değerleri (titreme) gelir. Öğrenirken tabanı (ortanca) ve oynamayı (MAD × 1.4826) çıkarır.
// Puan = (son üç değerin ortancası, yumuşatılmış − taban) / (k · oynama); k hassasiyete göre. 2 pencere puan ≥ 1 ise
// hareket başlar, 6 pencere puan < 0,6 ise biter; sürerken 1 sn eşik altı ve yeniden üstü yeni harekettir.
// Sakin dönemde taban güncellenir: aşağı hızlı (öğrenirken biri odadaysa), yukarı yavaş.
#define ST_LEARN_N 60  // 250 ms × 60 = 15 sn
enum StSens : uint8_t { SS_HIGH, SS_MID, SS_LOW };
static float nbSensK(uint8_t s) { return s == SS_HIGH ? 2.5f : s == SS_LOW ? 8.f : 5.f; }
static const char* nbSensName(uint8_t s) { return s == SS_HIGH ? "Yüksek" : s == SS_LOW ? "Düşük" : "Orta"; }

struct MotionDet {
  float buf[ST_LEARN_N];
  int n = 0;
  bool learned = false, motion = false;
  float mu = 0, sigma = 0, ema = 0, score = 0;
  int hi = 0, lo = 0, dip = 0, hc = 0;
  float peak = 0;
  float coh = 0;  // son paketlerin zamansal tutarlılığı (Coherence::ac; RSSI'de 0)
  bool retrig = false;  // bu pencerede hareket sürerken yeni bir hareket başladı
  float r[3] = {0, 0, 0};
  uint32_t rn = 0;
  uint8_t sens = SS_MID;
  float minSig = 0.004f;  // oynamanın tabanı (CSI); RSSI tam sayı dB olduğundan 0.6

  void reset() {
    n = 0;
    learned = motion = false;
    hi = lo = dip = hc = 0;
    retrig = false;
    rn = 0;
    score = 0;
  }
  int learnPct() const { return learned ? 100 : n * 100 / ST_LEARN_N; }

  // Bir pencere değeri; dönüş: hareket durumu değiştiyse true
  bool feed(float v) {
    if (!(v >= 0) || !std::isfinite(v)) return false;
    r[rn++ % 3] = v;  // son üç değerin ortancası: tek paketlik sıçrama alarm saymaz
    if (!learned) {
      buf[n++] = v;
      if (n >= ST_LEARN_N) finishLearn();
      return false;
    }
    float m = rn < 3 ? v : std::max(std::min(r[0], r[1]), std::min(std::max(r[0], r[1]), r[2]));
    ema = 0.5f * ema + 0.5f * m;
    score = (ema - mu) / (nbSensK(sens) * sigma);
    bool was = motion;
    retrig = false;
    if (!motion) {
      hi = score >= 1 ? hi + 1 : 0;
      // eşiğe varmayan ama tutarlı (zarf çizen) değişim: yavaş yaklaşan biri. 0,75 sn sürmeli.
      hc = score >= 0.65f && coh >= 0.45f ? hc + 1 : 0;
      if (hi >= 2 || hc >= 3) motion = true, lo = 0, dip = 0, peak = score;
    } else {
      // Yeni hareket: hareket sürerken puan en az 1 sn eşiğin altına inip yeniden çıkarsa ayrı olay
      // sayılır (durup yeniden yürümek). Hareketin bitmesi için 1,5 sn puan < 0,6 yeter.
      if (score < 1) dip++;
      else {
        if (dip >= 4) retrig = true;
        dip = 0;
      }
      if (score > peak) peak = score;
      lo = score < 0.6f ? lo + 1 : 0;
      if (lo >= 6) motion = false, hi = hc = 0;
    }
    if (!motion && score < 0.5f) {  // sakin: taban oda koşullarına uyar (aşağı hızlı, yukarı yavaş)
      float k = v < mu ? 0.03f : 0.003f;
      mu += k * (v - mu);
      float t = std::fabs(v - mu) * 1.25f;  // oynama da kalabalık öğrenmeden çabuk toparlansın
      sigma += (t < sigma ? 0.01f : 0.003f) * (t - sigma);
      floorSigma();
    }
    return motion != was;
  }

 private:
  void floorSigma() { sigma = std::max(sigma, std::max(0.12f * mu, minSig)); }
  void finishLearn() {
    std::vector<float> s(buf, buf + n);
    sirala(s, [](float a, float b) { return a < b; });
    mu = s[n / 2];
    for (auto& x : s) x = std::fabs(x - mu);
    sirala(s, [](float a, float b) { return a < b; });
    sigma = s[n / 2] * 1.4826f;
    floorSigma();
    ema = mu;
    learned = true;
  }
};

// --- Işık değişimi ---------------------------------------------------------------
// Yavaş ortalamadan en az %12 sapma 1 sn sürerse olay (lamba, perde, kapı). Kendi ışığımızın
// yandığı ve ekran parlaklığının değiştiği anlar "kör" sayılır. Olaydan sonra 10 sn susar.
struct LightDet {
  float base = -1;
  int over = 0;
  uint32_t quietUntil = 0;
  int lastDelta = 0;  // son olayın yönü ve büyüklüğü (+ aydınlandı, − karardı)
  void reset() { base = -1, over = 0, quietUntil = 0; }
  bool feed(int pct, uint32_t ms, bool blind) {
    if (blind) {
      over = 0;
      return false;
    }
    if (base < 0) {
      base = pct;
      return false;
    }
    float d = pct - base;
    if (std::fabs(d) >= 12) over++;
    else {
      over = 0;
      base += 0.02f * d;
    }
    if (over >= 4 && (int32_t)(ms - quietUntil) >= 0) {
      lastDelta = (int)std::lround(d);
      base = pct;
      over = 0;
      quietUntil = ms + 10000;
      return true;
    }
    if (over >= 4) base = pct, over = 0;  // susarken: yeni ışık düzeni taban olur
    return false;
  }
};

// --- Nöbetçi --------------------------------------------------------------------
enum StMode : uint8_t { SM_IDLE, SM_ARMING, SM_LEARN, SM_WATCH };
enum StSrc : uint8_t { SRC_NONE, SRC_CSI, SRC_RSSI };
enum StEvKind : uint8_t { SE_MOTION, SE_LIGHT };
struct StEvent {
  uint32_t t = 0;      // başlangıç (ut sn; saat yoksa 0)
  uint16_t secs = 0;   // süre (hareket)
  uint8_t kind = SE_MOTION;
  int8_t val = 0;      // hareket: en yüksek puan ×10 (en çok 99); ışık: değişim yüzdesi
};
#define ST_EV_MAX 24
#define ST_HIST 240  // 250 ms × 240 = 60 sn

struct Sentry {
  MotionDet det;
  LightDet lit;
  uint8_t mode = SM_IDLE;
  bool armed = false;
  uint8_t src = SRC_NONE;
  uint32_t armAt = 0, armedUnix = 0;  // kurma zamanı (ms), nöbetin başladığı an (ut)
  uint32_t armDelayMs = 15000;
  // olaylar
  StEvent ev[ST_EV_MAX];
  int evN = 0, unseen = 0;
  bool evOpen = false;  // son hareket olayı sürüyor
  uint32_t evStartMs = 0;
  int retrigN = 0;      // sürerken yeniden başlayan hareketler (sistem katmanı günlüğe yazar)
  bool dirty = false;   // kaydedilecek olay var (sistem katmanı SD'ye yazar)
  // geçmiş: puan ×20 (0..255) ve ışık yüzdesi, son 60 sn
  uint8_t hScore[ST_HIST], hLight[ST_HIST];
  int hN = 0;

  void addEvent(const StEvent& e) {
    if (evN == ST_EV_MAX) {
      memmove(ev, ev + 1, sizeof(StEvent) * (ST_EV_MAX - 1));
      evN--;
    }
    ev[evN++] = e;
  }
  void clearEvents() {
    evN = unseen = 0;
    evOpen = false;
  }
  // Kurar (gecikmeyle: odadan çıkmaya zaman) ya da kaldırır
  void arm(bool on, uint32_t ms) {
    armed = on;
    if (on) {
      mode = SM_ARMING;
      armAt = ms;
      armedUnix = 0;
    } else {
      closeEvent(ms);
      mode = SM_IDLE;
    }
    det.reset();
  }
  // Açılışta kurulu bulunursa: gecikme yok, hemen öğrenir
  void resume(uint32_t ut) {
    armed = true;
    armedUnix = ut;
    mode = SM_LEARN;
    det.reset();
  }
  // Uygulama açıkken kurulu değilse de canlı gösterir (olay yazmaz)
  void live(bool on) {
    if (armed) return;
    mode = on ? SM_LEARN : SM_IDLE;
    det.reset();
  }
  void relearn() {
    if (mode == SM_WATCH || mode == SM_LEARN) {
      closeEvent(lastMs);
      mode = SM_LEARN;
      det.reset();
    }
  }
  int armLeftSec(uint32_t ms) const {
    if (mode != SM_ARMING) return 0;
    int32_t left = (int32_t)(armAt + armDelayMs - ms);
    return left > 0 ? (left + 999) / 1000 : 0;
  }

  // 250 ms'de bir: o pencerenin titreme ortalaması (v < 0: paket yok), kaynağı, ut saat
  void window(float v, uint8_t source, uint32_t ms, uint32_t ut, float coh = 0) {
    det.coh = source == SRC_CSI ? coh : 0;
    lastMs = ms;
    if (mode == SM_ARMING && (int32_t)(ms - armAt - armDelayMs) >= 0) {
      mode = SM_LEARN;
      armedUnix = ut;
      det.reset();
    }
    if (source != src) {  // kaynak değişti (CSI ↔ RSSI, ağ koptu): ölçek farklı, yeniden öğren
      src = source;
      det.minSig = source == SRC_RSSI ? 0.6f : 0.004f;
      if (mode == SM_WATCH) mode = SM_LEARN;
      closeEvent(ms);
      det.reset();
    }
    float sc = 0;
    if ((mode == SM_LEARN || mode == SM_WATCH) && source != SRC_NONE && v >= 0) {
      bool ch = det.feed(v);
      if (mode == SM_LEARN && det.learned) mode = SM_WATCH;
      if (mode == SM_WATCH) {
        sc = det.score;
        if (ch) {
          if (det.motion) openEvent(ms, ut);
          else closeEvent(ms);
        } else if (det.retrig) {  // durup yeniden hareket: önceki olay kapanır, yenisi açılır
          closeEvent(ms);
          openEvent(ms, ut);
          retrigN++;
        }
        if (evOpen) {
          StEvent& e = ev[evN - 1];
          int pk = std::min(99, (int)std::lround(std::max(0.f, sc) * 10));
          if (pk > e.val) e.val = pk;
          if (ms - evStartMs >= 600000) closeEvent(ms);  // 10 dk'dan uzun hareket: olayı böl
        }
      }
    }
    pushHist(sc);
  }
  // 250 ms'de bir: ışık yüzdesi; blind: kendi ışığımız ya da ekran parlaklığı değişti
  bool light(int pct, uint32_t ms, uint32_t ut, bool blind) {
    if (hN > 0) hLight[hN - 1] = (uint8_t)constrainI(pct, 0, 100);
    if (mode == SM_IDLE || mode == SM_ARMING) {
      lit.reset();
      return false;
    }
    bool e = lit.feed(pct, ms, blind);
    if (e && armed && mode == SM_WATCH) {
      StEvent x;
      x.t = ut;
      x.kind = SE_LIGHT;
      x.val = (int8_t)constrainI(lit.lastDelta, -100, 100);
      addEvent(x);
      unseen++;
      dirty = true;
    }
    return e;
  }
  bool motionNow() const { return mode == SM_WATCH && det.motion; }

 private:
  uint32_t lastMs = 0;
  static int constrainI(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
  void pushHist(float sc) {
    uint8_t s = (uint8_t)constrainI((int)std::lround(std::max(0.f, sc) * 20), 0, 255);
    if (hN == ST_HIST) {
      memmove(hScore, hScore + 1, ST_HIST - 1);
      memmove(hLight, hLight + 1, ST_HIST - 1);
      hN--;
    }
    hScore[hN] = s;
    hLight[hN] = hN ? hLight[hN - 1] : 0;
    hN++;
  }
  void openEvent(uint32_t ms, uint32_t ut) {
    if (!armed) return;  // canlı izleme: yalnızca ekranda
    StEvent e;
    e.t = ut;
    e.kind = SE_MOTION;
    addEvent(e);
    evOpen = true;
    evStartMs = ms;
    unseen++;
  }
  void closeEvent(uint32_t ms) {
    if (!evOpen) return;
    evOpen = false;
    if (evN) ev[evN - 1].secs = (uint16_t)std::min<uint32_t>(65535, (ms - evStartMs) / 1000 + 1);
    dirty = true;
  }
};

// Olayın kayıt satırı ve çözümü: "ut|tür|süre|değer"
static String nbEventLine(const StEvent& e) {
  return String(e.t) + "|" + String((int)e.kind) + "|" + String((int)e.secs) + "|" + String((int)e.val);
}
static bool nbParseEvent(const String& s, StEvent& e) {
  int a = s.indexOf('|'), b = s.indexOf('|', a + 1), c = s.indexOf('|', b + 1);
  if (a <= 0 || b < 0 || c < 0) return false;
  long t = s.substring(0, a).toInt(), k = s.substring(a + 1, b).toInt(), d = s.substring(b + 1, c).toInt(),
       v = s.substring(c + 1).toInt();
  if (t < 0 || k < 0 || k > 1 || d < 0 || d > 65535 || v < -100 || v > 100) return false;
  e.t = (uint32_t)t;
  e.kind = (uint8_t)k;
  e.secs = (uint16_t)d;
  e.val = (int8_t)v;
  return true;
}

// "3 dk 20 sn" gibi kısa süre
static String nbDur(uint32_t s) {
  if (s < 60) return String(s) + " sn";
  if (s < 3600) return String(s / 60) + " dk" + (s % 60 ? " " + String(s % 60) + " sn" : String(""));
  return String(s / 3600) + " sa " + String(s / 60 % 60) + " dk";
}
