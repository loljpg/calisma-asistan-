#pragma once
// Gölge Kılıcı · hareket tanıma (CYD'de). Telefonun jiroskop ve ivme örneklerinden:
//  - yön izleme: telefonun hazır duruşa göre duruşu (dördey, yerçekimiyle düzeltilir; yatay sapma
//    sakinken yavaşça ortalanır). Ekrandaki kol ve kılıç bunu izler.
//  - kesme: açısal hız eşiği aşınca savurma başlar; dönüş ~30°'ye varınca hemen karar verilir.
//    Yön, kalibrasyonda senin savurmalarından öğrenilen 8 şablona benzerlikle bulunur; benzerlikler
//    olayla gider (oyun ana yönü komşu çaprazdan ayırırken hoşgörülü olabilsin).
//  - daire (girdap): kılıcın ucu bir tur dönünce, yönü kalibrasyondan.
//  - kalkan: telefon kalibrasyondaki "dik" duruşa yakın ve sakinse.
// Kolu geri getirmek kesme sayılmasın diye ters ve yavaş dönüşler işaretlenir ya da atılır.
// Kalibrasyonda her savurmadan sonra kol ortaya (hazır duruşa, dönüş açısıyla ölçülür) gelip durmadan
// sıradaki yön istenmez: sağa savurup geri getirmek "sola" sayılmaz. Kalibrasyon bir kez yapılır, hassastır:
// her yön iki kez savrulur (ikisi birbirine benzemeli; şablon ortalamaları), hazır duruşta 1,2 sn beklenir.
// Oyunda telefon kıpırdamadan durdukça jiroskop sapması yavaşça tazelenir (uzun oyunda kayma olmasın).
// Örnek hızı ~200/sn; süreler örnek sayısıyla değil zamanla ölçülür.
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
static inline KlVec klCross(const KlVec& a, const KlVec& b) {
  return KlVec{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
static inline KlVec klSub(const KlVec& a, const KlVec& b) { return KlVec{a.x - b.x, a.y - b.y, a.z - b.z}; }
static inline KlVec klScale(const KlVec& a, float s) { return KlVec{a.x * s, a.y * s, a.z * s}; }

// Dördey (w + xi + yj + zk): telefonun (cihaz çerçevesi) hazır duruş çerçevesine göre dönüşü
struct KlQuat {
  float w = 1, x = 0, y = 0, z = 0;
  KlVec rotate(const KlVec& v) const {  // q v q*
    KlVec u{x, y, z};
    KlVec t = klScale(klCross(u, v), 2);
    KlVec c = klCross(u, t);
    return KlVec{v.x + w * t.x + c.x, v.y + w * t.y + c.y, v.z + w * t.z + c.z};
  }
  KlVec unrotate(const KlVec& v) const {  // q* v q
    KlQuat c;
    c.w = w, c.x = -x, c.y = -y, c.z = -z;
    return c.rotate(v);
  }
  void integrate(const KlVec& wb, float dt) {  // cihaz çerçevesinde açısal hız
    float hx = wb.x * dt * 0.5f, hy = wb.y * dt * 0.5f, hz = wb.z * dt * 0.5f;
    float nw = w - x * hx - y * hy - z * hz, nx = x + w * hx + y * hz - z * hy, ny = y + w * hy - x * hz + z * hx,
          nz = z + w * hz + x * hy - y * hx;
    float n = sqrtf(nw * nw + nx * nx + ny * ny + nz * nz);
    w = nw / n, x = nx / n, y = ny / n, z = nz / n;
  }
  float angle() const { return 2 * acosf(fminf(1.0f, fabsf(w))); }
  // hazır (dünya) çerçevesinde bir eksen etrafında döndür (sapmayı ortalamak için)
  void preRotate(const KlVec& axis, float a) {
    float s = sinf(a / 2), c = cosf(a / 2);
    float qw = c, qx = axis.x * s, qy = axis.y * s, qz = axis.z * s;
    float nw = qw * w - qx * x - qy * y - qz * z, nx = qw * x + qx * w + qy * z - qz * y,
          ny = qw * y - qx * z + qy * w + qz * x, nz = qw * z + qx * y - qy * x + qz * w;
    w = nw, x = nx, y = ny, z = nz;
  }
};

struct KlCal {
  uint8_t magic;  // 0xC7: geçerli (0xC6: çerçevesi çevrilir; 0xC5: eski 4 yönlü, yeniden yapılmalı)
  KlVec bias;     // jiroskop sapması
  KlVec gReady;   // hazır duruşta yukarı yönü (ivmeölçer, birim)
  KlVec gShield;  // kalkan duruşunda
  KlVec tpl[KL_NLIN];  // kesme şablonları (birim dönüş vektörü), KlDir sırasıyla
  KlVec r, u, f;  // oyuncu çerçevesi (cihaz çerçevesinde): sağ, yukarı, ileri (kılıç)
  int8_t cwSign;  // daire açısının işareti saat yönünde
};
static const uint8_t KL_CAL_MAGIC = 0xC7;  // 0xC6: sağ-sol aynalı çerçeve (migrateCal çevirir)

enum KlMotEv : uint8_t { KM_NONE, KM_SWING, KM_SHIELD_ON, KM_SHIELD_OFF, KM_CAL_STEP, KM_CAL_RETRY, KM_CIRCLE,
                         KM_CAL_REP };  // KM_CAL_REP: adımın ilk savurması alındı, bir daha
struct KlMotEvent {
  uint8_t type;
  int8_t dir;    // KM_SWING/KM_CIRCLE: yön; KM_CAL_STEP: biten adım
  uint8_t conf;  // güven 0-100
  uint32_t t;
  bool weak;     // KM_SWING: önceki kesmenin hemen ardından ters yön: kolu geri getirmek olabilir (oyun ıska saymaz)
  bool quick;    // KM_SWING: ters yöndeyse bile asıl kesme kadar hızlı (bilerek yapılmış karşı kesme)
  int8_t cosq[KL_NLIN];  // şablon benzerlikleri × 100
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
  bool calibrating = false, fullCal = true;
  uint8_t calStep = KCS_DONE;
  bool calReturn = false;  // kalibrasyon: ortaya getir ve bekle
  uint8_t calRep = 0;      // savurma adımında kaçıncı tekrar (0, 1)
  KlVec calFirst{0, 0, 0};  // adımın ilk savurması

  // Yön izleme
  KlQuat q;
  bool tracking = false;  // hazır duruş alındı
  bool recenter = true;   // oyunda: sakinken yatay sapma ortalanır

  // Savurma durumu
  bool inSwing = false, decided = false;
  KlVec I{0, 0, 0};
  float peak = 0;
  uint32_t swingT0 = 0, lastEnd = 0, belowSince = 0;
  int8_t lastDir = KD_NONE;
  float lastPeak = 0;
  bool lastBack = false;
  KlVec lastI{0, 0, 0};
  // Daire
  float circSum = 0, circLastAng = 0, cvx = 0, cvy = 0;  // ucun hızı (süzülmüş)
  bool circOn = false;
  uint32_t circT0 = 0, circQuiet = 0, lastCircle = 0;
  // Yerçekimi ve kalkan
  KlVec g{0, 0, 1};
  bool gInit = false;
  uint32_t stillSince = 0;
  bool shield = false;
  float wMag = 0;
  KlVec lastW{0, 0, 0};  // son açısal hız, hazır duruş çerçevesinde (ekrandaki kılıcı ileri kestirmek için)
  uint32_t biasStill = 0;  // sapma tazeleme: ne zamandır kıpırtısız
  uint32_t lastT = 0;
  bool haveT = false;
  // Kalibrasyonda ortalamalar
  KlVec accG{0, 0, 0}, accW{0, 0, 0};
  uint32_t accN = 0, calStill = 0;
  // Çıkış kuyruğu
  KlMotEvent q_[8];
  uint8_t qn = 0;
  float lastCos[KL_NLIN] = {0};

  void push(uint8_t type, int8_t dir, uint8_t conf, uint32_t t, bool weak = false, bool quick = true) {
    if (qn >= 8) return;
    KlMotEvent& e = q_[qn++];
    e.type = type, e.dir = dir, e.conf = conf, e.t = t, e.weak = weak, e.quick = quick;
    for (int i = 0; i < KL_NLIN; i++) e.cosq[i] = (int8_t)lroundf(fmaxf(-1, fminf(1, lastCos[i])) * 100);
  }
  bool pop(KlMotEvent& e) {
    if (!qn) return false;
    e = q_[0];
    memmove(q_, q_ + 1, sizeof(KlMotEvent) * (--qn));
    return true;
  }
  bool calOk() const { return cal.magic == KL_CAL_MAGIC; }

  void reset() {
    inSwing = decided = false;
    qn = 0;
    gInit = false;
    stillSince = 0;
    shield = false;
    haveT = false;
    lastDir = KD_NONE;
    circOn = false;
    circSum = 0;
    cvx = cvy = 0;
    belowSince = 0;
    if (calOk() && !tracking) {  // kayıtlı kalibrasyonla (hazırlıksız) başlanırsa: şimdiki duruş hazır duruş sayılır,
      q = KlQuat();              // eğim ivmeölçerle, yatay sapma sakinken kendiliğinden düzelir
      tracking = true;
    }
  }
  void startCal(bool full) {  // full: bütün adımlar; değilse yalnız hazır duruş (sapma ve duruş)
    calibrating = true;
    calStep = KCS_READY;
    calReturn = false;
    calRep = 0;
    accN = 0;
    calStill = 0;
    accG = accW = KlVec{0, 0, 0};
    if (full) cal.magic = 0;
    fullCal = full;
    tracking = false;
    q = KlQuat();
  }

  // Oyuncu çerçevesinde kılıcın (ileri ekseninin) yönü: x sağ, y yukarı, z ileri
  KlVec blade() const {
    KlVec b = q.rotate(cal.f);
    return KlVec{klDot(b, cal.r), klDot(b, cal.u), klDot(b, cal.f)};
  }
  // Kılıcın yüzünün normali (hazır duruşta sağa bakar; telefon kılıç ekseni etrafında dönünce döner)
  KlVec bladeSide() const {
    KlVec b = q.rotate(cal.r);
    return KlVec{klDot(b, cal.r), klDot(b, cal.u), klDot(b, cal.f)};
  }
  // ms sonrası için kestirim: son açısal hızla döndür (paketler arası boşluk ve kare gecikmesi dolsun)
  KlVec predict(const KlVec& v, float ms) const {
    float s = fminf(ms, 45.0f) / 1000.0f;
    KlVec w{klDot(lastW, cal.r), klDot(lastW, cal.u), klDot(lastW, cal.f)};
    KlVec c = klCross(w, v);
    return klNorm(KlVec{v.x + c.x * s, v.y + c.y * s, v.z + c.z * s});
  }

  int8_t classify(const KlVec& v, uint8_t& conf, bool loose) {
    KlVec n = klNorm(v);
    int best = -1, second = -1;
    for (int d = 0; d < KL_NLIN; d++) {
      lastCos[d] = klDot(n, cal.tpl[d]);
      if (best < 0 || lastCos[d] > lastCos[best]) second = best, best = d;
      else if (second < 0 || lastCos[d] > lastCos[second]) second = d;
    }
    float b = lastCos[best], m = b - lastCos[second];
    conf = (uint8_t)fmaxf(0, fminf(100, m * 200));
    // 8 yönde komşular 45°: fark küçük olabilir; ana yönü komşu çaprazdan oyun ayırır
    if (b < (loose ? 0.45f : 0.55f) || m < (loose ? 0.0f : 0.04f)) return KD_NONE;
    return (int8_t)best;
  }

  // Bir örnek: t (ms, artan), jiroskop rad/s, ivme g
  void sample(uint32_t t, KlVec w, KlVec a) {
    float dt = haveT ? (float)(int32_t)(t - lastT) / 1000.0f : 0.01f;
    if (dt <= 0 || dt > 0.06f) dt = 0.01f;  // boşluk ya da sıra dışı: tek örneklik
    haveT = true;
    lastT = t;
    KlVec wb = calibrating && calStep == KCS_READY ? w : klSub(w, cal.bias);
    wMag = klLen(wb);
    float al = dt / (0.08f + dt);  // yerçekimi: alçak geçiren süzgeç (~80 ms)
    if (!gInit) g = a, gInit = true;
    else g = KlVec{g.x + al * (a.x - g.x), g.y + al * (a.y - g.y), g.z + al * (a.z - g.z)};
    if (tracking) track(wb, a, dt);
    // Dönüş hızı hazır duruş çerçevesinde: kol hazır duruştan uzaktayken de yönler doğru kalsın
    KlVec ww = tracking ? q.rotate(wb) : wb;
    lastW = ww;
    if (!calibrating && calOk()) biasTrack(t, w, a);
    if (calibrating) {
      calSample(t, ww, dt);
      return;
    }
    swingSample(t, ww, dt);
    circleSample(t, ww, dt);
    shieldSample(t);
  }

  // Duruş izleme: jiroskop + ivmeölçerle eğim düzeltmesi (Mahony, yalnız ivme ~1 g iken)
  void track(KlVec wb, const KlVec& a, float dt) {
    float an = klLen(a);
    if (an > 0.85f && an < 1.15f) {
      KlVec meas = klScale(a, 1 / an);
      KlVec pred = q.unrotate(cal.gReady);  // yukarı, cihaz çerçevesinde beklenen
      KlVec e = klCross(meas, pred);
      float kp = wMag < 1.0f ? 2.0f : 0.5f;
      wb = KlVec{wb.x + kp * e.x, wb.y + kp * e.y, wb.z + kp * e.z};
    }
    q.integrate(wb, dt);
    if (recenter && !calibrating && wMag < 1.2f && calOk()) {  // sakinken yatay sapma yavaşça sıfıra
      KlVec b = blade();
      float yaw = atan2f(b.x, b.z);
      if (fabsf(b.y) < 0.9f) q.preRotate(cal.u, yaw * fminf(1.0f, 0.6f * dt));  // yukarı etrafında artı: uç sola
    }
  }

  // Kıpırtısız (ivme 1 g, dönüş çok az) 0,8 sn: jiroskop sapması yavaşça ölçülene doğru
  void biasTrack(uint32_t t, const KlVec& raw, const KlVec& a) {
    float an = klLen(a);
    if (wMag > 0.12f || fabsf(an - 1) > 0.04f) {
      biasStill = 0;
      return;
    }
    if (!biasStill) biasStill = t ? t : 1;
    if (t - biasStill < 800) return;
    const float k = 0.01f;
    cal.bias = KlVec{cal.bias.x + (raw.x - cal.bias.x) * k, cal.bias.y + (raw.y - cal.bias.y) * k,
                     cal.bias.z + (raw.z - cal.bias.z) * k};
  }
  bool below(uint32_t t, float m) {  // dönüş ~25 ms boyunca eşiğin altında
    if (m >= offThr) {
      belowSince = 0;
      return false;
    }
    if (!belowSince) belowSince = t ? t : 1;
    return t - belowSince >= 25;
  }

  // Ters yöne dönüş (kolu geri getirmek) ancak gerçek bir savurma kadar hızlıysa kesme sayılır
  void emitSwing(int8_t d, uint8_t conf, uint32_t t) {
    if (t - lastCircle < 300) return;  // dairenin kuyruğu
    bool back = lastDir >= 0 && t - lastEnd < 700 && (d == klOpposite(lastDir) || klDot(klNorm(I), lastI) < -0.35f);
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

  void swingSample(uint32_t t, const KlVec& w, float dt) {
    float thr = (t - lastEnd < refractory) ? onThr * 1.6f : onThr;
    if (!inSwing) {
      if (wMag < thr) return;
      inSwing = true;
      decided = false;
      I = KlVec{0, 0, 0};
      peak = 0;
      swingT0 = t;
      belowSince = 0;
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
    if (below(t, wMag) || t - swingT0 > 550) {
      if (!decided && ang >= minAng) {
        uint8_t conf;
        int8_t d = classify(I, conf, true);
        if (d != KD_NONE) emitSwing(d, conf, t);
      }
      inSwing = false;
      lastEnd = t;
    }
  }

  // Kılıç ucunun ekrandaki hız yönü (oyuncu çerçevesinde; dairede bir tur döner). w: hazır duruş çerçevesinde
  float tipAngle(const KlVec& w, float& speed) const {
    float vx = -klDot(w, cal.u), vy = klDot(w, cal.r);  // ucun hızı = w × ileri: sağa (-yaw), yukarı (+pitch)
    speed = sqrtf(vx * vx + vy * vy);
    return atan2f(vy, vx);
  }
  // Daire: ucun hız yönü süzülür (~20 ms), her açıda akıcı döner; kısa yavaşlamalar sayımı bozmaz
  void circleSample(uint32_t t, const KlVec& w, float dt) {
    float vx = -klDot(w, cal.u), vy = klDot(w, cal.r);
    float k = dt / (0.02f + dt);
    cvx += (vx - cvx) * k, cvy += (vy - cvy) * k;
    float sp = sqrtf(cvx * cvx + cvy * cvy), ang = atan2f(cvy, cvx);
    if (sp < 1.9f) {
      if (circOn && !circQuiet) circQuiet = t ? t : 1;
      if (circOn && t - circQuiet > 220) circOn = false;
      return;
    }
    bool resumed = circQuiet != 0;
    circQuiet = 0;
    if (resumed && circOn) {  // kısa duraklamadan dönüş: eski açıya göre sıçrama sayılmasın
      circLastAng = ang;
      return;
    }
    if (!circOn) {
      circOn = true;
      circSum = 0;
      circLastAng = ang;
      circT0 = t;
      return;
    }
    float d = ang - circLastAng;
    if (d > (float)M_PI) d -= 2 * (float)M_PI;
    if (d < -(float)M_PI) d += 2 * (float)M_PI;
    circLastAng = ang;
    if (fabsf(d) > fmaxf(1.2f, 30.0f * dt)) {  // ani ters dönüş: daire değil
      circSum = 0;
      circT0 = t;
      return;
    }
    if (fabsf(circSum) < 0.25f) circT0 = t;  // dönüş henüz başlamadı: süre şimdi başlasın
    circSum += d;
    if (t - circT0 > 1700) {  // yavaş: baştan say
      circSum = 0;
      circT0 = t;
    }
    if (fabsf(circSum) >= 1.6f * (float)M_PI) {
      bool cw = (circSum > 0) == (cal.cwSign > 0);
      push(KM_CIRCLE, cw ? KD_CW : KD_CCW, 100, t);
      lastCircle = t;
      circOn = false;
      circSum = 0;
      lastDir = KD_NONE;  // sonraki düz kesme geri dönüş sayılmasın
    }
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
  // Oyuncu çerçevesi: yukarı = hazır duruşta ivmeölçer; sağ = yukarı savurmanın dönüş ekseni (aşağınınkinin
  // tersi, yukarıya dik); ileri = yukarı × sağ. Telefonun jiroskobu sağ el kuralıyla döner: sağ eksen etrafında
  // artı dönüş ucu kaldırır. (fw-125..129'da sağ ters alınmıştı: ekrandaki kılıç sağ-sol aynalı dönüyordu;
  // yapay telefon da aynı yanlışla sol elli bir dünyadaydı.)
  void makeFrame() {
    KlVec u = klNorm(cal.gReady);
    KlVec r = klSub(cal.tpl[KD_UP], cal.tpl[KD_DOWN]);
    r = klNorm(klSub(r, klScale(u, klDot(r, u))));
    cal.u = u;
    cal.r = r;
    cal.f = klNorm(klCross(u, r));
  }
  // Eski (0xC6) kalibrasyon: şablonlar doğru, çerçeve ve daire yönü yeni kurala çevrilir (yeniden kalibre gerekmez)
  bool migrateCal() {
    if (cal.magic != 0xC6) return false;
    makeFrame();
    cal.cwSign = (int8_t)-cal.cwSign;  // sağ eksen döndü: ucun ekran açısı aynalandı
    cal.magic = KL_CAL_MAGIC;
    return true;
  }
  // Ortada mı: hazır duruştan dönüş açısı (çerçeve belli olunca kılıcın doğrultusu da yeter: bilek bükükse
  // de olur) ~24°'den az ve sakin
  float centerAng() const {
    float a = q.angle();
    if (calStep > KCS_DOWN || !calibrating) {
      KlVec b = blade();
      a = fminf(a, acosf(fmaxf(-1.0f, fminf(1.0f, b.z))));
    }
    return a;
  }
  bool atCenter() const { return centerAng() < 0.42f && wMag < 0.7f; }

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
      uint32_t need = calStep == KCS_READY ? (fullCal ? 1200 : 700) : 600;
      if (t - calStill >= need && accN >= 10) {
        KlVec m = klNorm(accG);
        if (calStep == KCS_READY) {
          cal.gReady = m;
          cal.bias = KlVec{accW.x / accN, accW.y / accN, accW.z / accN};
          q = KlQuat();  // hazır duruş: izleme buradan başlar
          tracking = true;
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
          calReturn = true;  // kalkandan ortaya dön
        }
        calStill = 0;
        accN = 0;
        accG = accW = KlVec{0, 0, 0};
      }
      return;
    }
    if (calStep < KCS_RIGHT || calStep > KCS_CCW) return;
    if (calReturn) {  // ortaya gelip durana dek sıradaki istenmez
      if (!atCenter()) calStill = 0;
      else if (!calStill) calStill = t ? t : 1;
      else if (t - calStill >= 300) {
        calReturn = false;
        calStill = 0;
        inSwing = false;
        circOn = false;
        circSum = 0;
      }
      return;
    }
    if (calStep >= KCS_CW) {  // daire: ucun hız yönünün toplam dönüşü
      float sp;
      float ang = tipAngle(w, sp);
      if (sp < 2.0f) {
        if (circOn && fabsf(circSum) > 0.5f && !circQuiet) circQuiet = t ? t : 1;
        if (circOn && circQuiet && t - circQuiet > 250) {  // durdu: yeterince döndü mü
          if (fabsf(circSum) >= 1.5f * (float)M_PI) finishCircle(t);
          else push(KM_CAL_RETRY, (int8_t)calStep, 0, t), calReturn = true;
          circOn = false;
          circSum = 0;
        }
        return;
      }
      circQuiet = 0;
      if (!circOn) {
        circOn = true;
        circSum = 0;
        circLastAng = ang;
        return;
      }
      float d = ang - circLastAng;
      if (d > (float)M_PI) d -= 2 * (float)M_PI;
      if (d < -(float)M_PI) d += 2 * (float)M_PI;
      circLastAng = ang;
      if (fabsf(d) < 1.2f) circSum += d;
      if (fabsf(circSum) >= 1.9f * (float)M_PI) {
        finishCircle(t);
        circOn = false;
        circSum = 0;
      }
      return;
    }
    // düz savurma
    float m = wMag;
    if (!inSwing) {
      if (m < onThr) return;
      inSwing = true;
      I = KlVec{0, 0, 0};
      swingT0 = t;
      belowSince = 0;
    }
    I = KlVec{I.x + w.x * dt, I.y + w.y * dt, I.z + w.z * dt};
    if (below(t, m) || t - swingT0 > 600) {
      inSwing = false;
      lastEnd = t;
      calReturn = true;  // her durumda önce ortaya
      calStill = 0;
      if (klLen(I) < 0.5f) {  // küçük: sayılmaz
        push(KM_CAL_RETRY, (int8_t)calStep, 0, t);
        return;
      }
      KlVec n = klNorm(I);
      int d = calStep - KCS_RIGHT;
      bool distinct = true;
      for (int k = 0; k < d; k++)
        if (klDot(n, cal.tpl[k]) > 0.88f) distinct = false;  // başka bir yönle neredeyse aynı (≤ ~28°)
      if (d == KD_LEFT && klDot(n, cal.tpl[KD_RIGHT]) > -0.2f) distinct = false;  // sol, sağın tersi olmalı
      if (d == KD_DOWN && klDot(n, cal.tpl[KD_UP]) > -0.2f) distinct = false;
      if (!distinct) {
        push(KM_CAL_RETRY, (int8_t)calStep, 0, t);
        return;
      }
      if (!calRep) {  // ilk savurma: bir daha iste
        calFirst = n;
        calRep = 1;
        push(KM_CAL_REP, (int8_t)calStep, 100, t);
        return;
      }
      if (klDot(n, calFirst) < 0.80f) {  // iki savurma birbirine benzemedi (~37°'den çok): ikisi de baştan
        calRep = 0;
        push(KM_CAL_RETRY, (int8_t)calStep, 0, t);
        return;
      }
      cal.tpl[d] = klNorm(KlVec{n.x + calFirst.x, n.y + calFirst.y, n.z + calFirst.z});
      calRep = 0;
      if (d == KD_DOWN) makeFrame();  // izleme ve daire için çerçeve artık belli
      push(KM_CAL_STEP, (int8_t)calStep, 100, t);
      calStep++;
    }
  }
  void finishCircle(uint32_t t) {
    // saat yönü adımında toplamın işareti kaydedilir; tersinde tersi beklenir
    float s = circSum;
    if (calStep == KCS_CW) {
      cal.cwSign = s > 0 ? 1 : -1;
    } else if ((s > 0) == (cal.cwSign > 0)) {
      push(KM_CAL_RETRY, (int8_t)calStep, 0, t);  // aynı yöne çizdi
      calReturn = true;
      return;
    }
    push(KM_CAL_STEP, (int8_t)calStep, 100, t);
    calStep++;
    calReturn = true;
    if (calStep == KCS_DONE) {
      cal.magic = KL_CAL_MAGIC;
      calibrating = false;
      calReturn = false;
      lastCircle = t;
    }
  }
};
