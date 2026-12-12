#pragma once
// Gölge Kılıcı · hareket tanıma (CYD'de). Telefonun jiroskop ve ivme örneklerinden kesme yönü ve kalkan.
//
// Kesme: açısal hız eşiği aşınca savurma başlar; dönüş vektörü (açısal hızın zamanla toplamı) ~30°'ye
// varınca hemen karar verilir (savurmanın bitmesi beklenmez: gecikme az). Yön, kalibrasyonda senin
// savurmalarından öğrenilen dört şablonla karşılaştırılır (telefonu nasıl tuttuğun önemli değil).
// Savurmadan sonra kolu geri getirmek kesme sayılmasın diye kısa bir süre eşik yükselir.
// Kalkan: telefon kalibrasyondaki "dik" duruşa yakın ve sabitse (kısa bir bekleme).
// Saf hesap: zaman ve örnekler dışarıdan gelir (bilgisayarda yapay savurmalarla sınanır).
#include <math.h>
#include <string.h>
#include "kl_proto.h"

struct KlVec {
  float x, y, z;
};
static inline float klDot(const KlVec& a, const KlVec& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline float klLen(const KlVec& a) { return sqrtf(klDot(a, a)); }
static inline KlVec klNorm(const KlVec& a) {
  float l = klLen(a);
  return l > 1e-6f ? KlVec{a.x / l, a.y / l, a.z / l} : KlVec{0, 0, 0};
}

struct KlCal {
  uint8_t magic;  // 0xC5: geçerli
  KlVec bias;     // jiroskop sapması
  KlVec gReady;   // hazır duruşta yerçekimi yönü (birim)
  KlVec gShield;  // kalkan duruşunda
  KlVec tpl[4];   // kesme şablonları (birim dönüş vektörü), KlDir sırasıyla
};

enum KlMotEv : uint8_t { KM_NONE, KM_SWING, KM_SHIELD_ON, KM_SHIELD_OFF, KM_CAL_STEP, KM_CAL_RETRY };
struct KlMotEvent {
  uint8_t type;
  int8_t dir;    // KM_SWING: yön; KM_CAL_STEP: biten adım
  uint8_t conf;  // güven 0-100
  uint32_t t;
  bool weak;     // KM_SWING: önceki kesmenin hemen ardından ters yön: kolu geri getirmek olabilir (oyun ıska saymaz)
  bool quick;    // KM_SWING: ters yöndeyse bile asıl kesme kadar hızlı (bilerek yapılmış karşı kesme)
};

struct KlMotion {
  // Ayarlar
  float onThr = 3.2f;       // rad/s: savurma başlar (~185°/s)
  float offThr = 1.3f;      // rad/s: savurma biter
  float decideAng = 0.52f;  // rad: bu dönüşte karar (~30°)
  float minAng = 0.32f;     // rad: daha azı savurma sayılmaz
  float shieldCos = 0.89f;  // kalkan duruşuna en çok ~27°
  uint32_t shieldHold = 140, refractory = 170;

  KlCal cal{};
  bool calibrating = false;
  uint8_t calStep = KCS_DONE;

  // Durum
  bool inSwing = false, decided = false;
  KlVec I{0, 0, 0};
  float peak = 0;
  uint32_t swingT0 = 0, lastEnd = 0, belowN = 0;
  int8_t lastDir = KD_NONE;
  float lastPeak = 0;
  bool lastBack = false;
  KlVec lastI{0, 0, 0};
  bool armed = true;  // kalibrasyon: yeni savurma için önce durulmalı
  KlVec g{0, 0, -1};
  bool gInit = false;
  uint32_t stillSince = 0;
  bool shield = false;
  float wMag = 0;
  uint32_t lastT = 0;
  bool haveT = false;
  // Kalibrasyonda ortalamalar
  KlVec accG{0, 0, 0}, accW{0, 0, 0};
  uint32_t accN = 0, calStill = 0;
  // Çıkış kuyruğu
  KlMotEvent q[8];
  uint8_t qn = 0;
  // Son karar (deneme ekranı için)
  float lastCos[4] = {0, 0, 0, 0};

  void push(uint8_t type, int8_t dir, uint8_t conf, uint32_t t, bool weak = false, bool quick = true) {
    if (qn < 8) q[qn++] = KlMotEvent{type, dir, conf, t, weak, quick};
  }
  bool pop(KlMotEvent& e) {
    if (!qn) return false;
    e = q[0];
    memmove(q, q + 1, sizeof(KlMotEvent) * (--qn));
    return true;
  }
  bool calOk() const { return cal.magic == 0xC5; }

  void reset() {
    inSwing = decided = false;
    qn = 0;
    gInit = false;
    stillSince = 0;
    shield = false;
    haveT = false;
    lastDir = KD_NONE;
  }
  void startCal(bool full) {  // full: bütün adımlar; değilse yalnız hazır duruş (sapma)
    calibrating = true;
    calStep = KCS_READY;
    accN = 0;
    calStill = 0;
    accG = accW = KlVec{0, 0, 0};
    if (full) cal.magic = 0;
    fullCal = full;
  }
  bool fullCal = true;

  // Yön: şablonlarla benzerlik. conf: en iyi ile ikinci arasındaki fark
  int8_t classify(const KlVec& v, uint8_t& conf, bool loose) {
    KlVec n = klNorm(v);
    int best = -1, second = -1;
    for (int d = 0; d < 4; d++) {
      lastCos[d] = klDot(n, cal.tpl[d]);
      if (best < 0 || lastCos[d] > lastCos[best]) second = best, best = d;
      else if (second < 0 || lastCos[d] > lastCos[second]) second = d;
    }
    float b = lastCos[best], m = b - lastCos[second];
    conf = (uint8_t)fmaxf(0, fminf(100, m * 100));
    if (b < (loose ? 0.45f : 0.55f) || m < (loose ? 0.08f : 0.12f)) return KD_NONE;
    return (int8_t)best;
  }

  // Bir örnek: t (ms, CYD saatine çevrilmiş, artan), jiroskop rad/s, ivme g
  void sample(uint32_t t, KlVec w, KlVec a) {
    float dt = haveT ? (float)(int32_t)(t - lastT) / 1000.0f : 0.01f;
    if (dt <= 0 || dt > 0.06f) dt = 0.01f;  // boşluk ya da sıra dışı: tek örneklik
    haveT = true;
    lastT = t;
    if (!calibrating) w = KlVec{w.x - cal.bias.x, w.y - cal.bias.y, w.z - cal.bias.z};
    wMag = klLen(w);
    // Yerçekimi: alçak geçiren süzgeç (~80 ms)
    float al = dt / (0.08f + dt);
    if (!gInit) g = a, gInit = true;
    else g = KlVec{g.x + al * (a.x - g.x), g.y + al * (a.y - g.y), g.z + al * (a.z - g.z)};
    if (calibrating) {
      calSample(t, w, dt);
      return;
    }
    swingSample(t, w, dt);
    shieldSample(t);
  }

  void swingSample(uint32_t t, const KlVec& w, float dt) {
    float thr = (t - lastEnd < refractory) ? onThr * 1.6f : onThr;
    if (!inSwing) {
      if (wMag < thr) return;
      inSwing = true;
      decided = false;
      I = KlVec{0, 0, 0};
      peak = 0;
      swingT0 = t;
      belowN = 0;
    }
    I = KlVec{I.x + w.x * dt, I.y + w.y * dt, I.z + w.z * dt};
    if (wMag > peak) peak = wMag;
    float ang = klLen(I);
    if (!decided && ang >= decideAng) {
      uint8_t conf;
      int8_t d = classify(I, conf, false);
      decided = true;
      if (d != KD_NONE) emitSwing(d, conf, t);
      else decided = false;  // belirsiz: biraz daha bekle (savurma bitince gevşek karar)
    }
    if (wMag < offThr) belowN++;
    else belowN = 0;
    if (belowN >= 3 || t - swingT0 > 550) {
      if (!decided && ang >= minAng) {
        uint8_t conf;
        int8_t d = classify(I, conf, true);
        if (d != KD_NONE) emitSwing(d, conf, t);
      }
      inSwing = false;
      lastEnd = t;
    }
  }

  // Ters yöne dönüş (kolu geri getirmek) ancak gerçek bir savurma kadar hızlıysa kesme sayılır
  static int8_t opposite(int8_t d) { return d < 0 ? KD_NONE : (int8_t)(d ^ 1); }
  void emitSwing(int8_t d, uint8_t conf, uint32_t t) {
    // Geri dönüş: önceki kesmenin dönüşüne kabaca ters (sınıflanan yön tam tersi olmasa da)
    bool back = lastDir >= 0 && t - lastEnd < 700 && (d == opposite(lastDir) || klDot(klNorm(I), lastI) < -0.35f);
    if (back && !lastBack && peak < fmaxf(onThr * 1.4f, 0.55f * lastPeak)) {  // açıkça yavaş geri dönüş: hiç sayılmaz
      lastDir = KD_NONE;
      return;
    }
    push(KM_SWING, d, conf, t, back, !back || peak >= 0.85f * lastPeak);
    lastDir = d;
    lastPeak = peak;
    lastBack = back;
    lastI = klNorm(I);
  }

  void shieldSample(uint32_t t) {
    KlVec gn = klNorm(g);
    float cs = klDot(gn, cal.gShield), cr = klDot(gn, cal.gReady);
    bool pose = cs > shieldCos && cs > cr + 0.04f && wMag < 1.6f && !inSwing;
    if (pose) {
      if (!stillSince) stillSince = t ? t : 1;
      if (!shield && t - stillSince >= shieldHold) {
        shield = true;
        push(KM_SHIELD_ON, KD_NONE, 100, t);
      }
    } else {
      stillSince = 0;
      // Kalkan biraz oynayınca hemen düşmesin: duruştan belirgin çıkınca biter
      if (shield && (cs < shieldCos - 0.06f || inSwing)) {
        shield = false;
        push(KM_SHIELD_OFF, KD_NONE, 0, t);
      }
    }
  }

  // ---- Kalibrasyon ----
  void calSample(uint32_t t, const KlVec& w, float dt) {
    if (calStep == KCS_READY || calStep == KCS_SHIELD) {
      bool still = wMag < 0.45f;
      KlVec gn = klNorm(g);
      if (calStep == KCS_SHIELD && klDot(gn, cal.gReady) > 0.82f) still = false;  // hazır duruştan en az ~35° ayrıl
      if (!still) {
        calStill = 0;
        accN = 0;
        accG = accW = KlVec{0, 0, 0};
        return;
      }
      if (!calStill) calStill = t ? t : 1;
      accG = KlVec{accG.x + gn.x, accG.y + gn.y, accG.z + gn.z};
      accW = KlVec{accW.x + w.x, accW.y + w.y, accW.z + w.z};
      accN++;
      uint32_t need = calStep == KCS_READY ? 700 : 500;
      if (t - calStill >= need && accN >= 10) {
        KlVec m = klNorm(accG);
        if (calStep == KCS_READY) {
          cal.gReady = m;
          cal.bias = KlVec{accW.x / accN, accW.y / accN, accW.z / accN};
          push(KM_CAL_STEP, KCS_READY, 100, t);
          if (!fullCal) {
            calibrating = false;
            calStep = KCS_DONE;
            lastEnd = t;
            return;
          }
          calStep = KCS_SHIELD;
        } else {
          cal.gShield = m;
          push(KM_CAL_STEP, KCS_SHIELD, 100, t);
          calStep = KCS_RIGHT;
          armed = false;
        }
        calStill = 0;
        accN = 0;
        accG = accW = KlVec{0, 0, 0};
      }
      return;
    }
    if (calStep >= KCS_RIGHT && calStep <= KCS_DOWN) {
      KlVec wb{w.x - cal.bias.x, w.y - cal.bias.y, w.z - cal.bias.z};
      float m = klLen(wb);
      if (!inSwing && !armed) {  // önceki savurmadan (ya da kalkandan) sonra hazır duruşa dönüp durulmalı
        if (m > 0.7f || klDot(klNorm(g), cal.gReady) < 0.9f) calStill = 0;
        else if (!calStill) calStill = t ? t : 1;
        else if (t - calStill >= 250) armed = true;
        return;
      }
      if (!inSwing) {
        if (m < onThr) return;
        inSwing = true;
        I = KlVec{0, 0, 0};
        swingT0 = t;
        belowN = 0;
      }
      I = KlVec{I.x + wb.x * dt, I.y + wb.y * dt, I.z + wb.z * dt};
      belowN = m < offThr ? belowN + 1 : 0;
      if (belowN >= 3 || t - swingT0 > 600) {
        inSwing = false;
        lastEnd = t;
        armed = false;
        calStill = 0;
        if (klLen(I) < 0.5f) return;  // küçük: sayılmaz, yeniden bekle
        KlVec n = klNorm(I);
        int d = calStep - KCS_RIGHT;
        bool distinct = true;
        for (int k = 0; k < d; k++)
          if (klDot(n, cal.tpl[k]) > 0.55f) distinct = false;
        if (!distinct) {
          push(KM_CAL_RETRY, (int8_t)calStep, 0, t);
          return;
        }
        cal.tpl[d] = n;
        push(KM_CAL_STEP, (int8_t)calStep, 100, t);
        calStep++;
        if (calStep == KCS_DONE) {
          cal.magic = 0xC5;
          calibrating = false;
        }
      }
    }
  }
};
