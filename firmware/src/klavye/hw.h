#pragma once
// El yazısı tanıma: tek harf ya da rakam (docs/klavye.md). Ekrana, karta bağımlı değil; bilgisayarda da derlenir.
//
// 1. Vuruşlar gövde ve işaret diye ayrılır (hwSplit): nokta, çift nokta, yumuşak g'nin yayı üstte; çengel altta.
// 2. Gövdeden 16×16 ızgarada 4 yönün çizgi yoğunluğu çıkarılır (hwFeat). Vuruşların sırası ve yönü önemsizdir:
//    harfi kim nereden başlayarak yazarsa yazsın aynı sonuç çıkar.
// 3. Küçük bir ağ (hw_model.h; NIST el yazısıyla eğitildi, tools/harf) gövdenin hangi harf olduğunu söyler.
//    Büyük ve küçük harf aynı sınıftır, hangisinin yazılacağını ekrandaki Büyük tuşu belirler.
// 4. İşaretle gövde birleşir: o + üst = ö, s + alt = ş, çizgi + üst = i, çizgi = ı.
// 5. Kullanıcının kendi örnekleri (HwOwn) ağın gizli katmanında en yakın komşuyla karşılaştırılır.
// 6. Kalan kararsızlıkta bir önceki harf yardım eder (kv_dil.h: Türkçede hangi harf hangisinden sonra gelir).
#include <math.h>
#include <stdint.h>
#include <string.h>

static const int HW_MAXP = 320;  // bir harfin en çok noktası
static const int HW_MAXS = 10;   // en çok vuruşu
static const int HW_G = 16, HW_D = 4, HW_FINE = 28;
static const int HW_NF = HW_G * HW_G * HW_D;
static inline int hwClamp(int v, int hi) { return v < 0 ? 0 : v > hi ? hi : v; }

struct HwInk {
  int16_t x[HW_MAXP], y[HW_MAXP];
  uint16_t at[HW_MAXS + 1];  // vuruşun ilk noktası; at[ns] = n
  uint8_t ns;
  uint16_t n;
  void clear() { ns = 0, n = 0, at[0] = 0; }
  bool begin() {
    if (ns >= HW_MAXS || n >= HW_MAXP - 2) return false;
    at[ns] = n, at[++ns] = n;
    return true;
  }
  void add(int px, int py) {
    if (!ns || n >= HW_MAXP) return;
    x[n] = px, y[n] = py, at[ns] = ++n;
  }
};

// Dokunmatiğin titremesi: vuruşun ara noktaları komşularıyla yumuşatılır, uçları yerinde kalır. Benzetimde temiz çizgiyi
// bozmuyor, 2,5 piksel titremede doğruluğu %81'den %86'ya çıkarıyor (bir geçiş; fazlası köşeleri yutuyor).
static void hwSmooth(const HwInk& k, HwInk& o) {
  o = k;
  for (int s = 0; s < k.ns; s++)
    if (k.at[s + 1] - k.at[s] > 3)
      for (int i = k.at[s] + 1; i + 1 < k.at[s + 1]; i++) {
        o.x[i] = (k.x[i - 1] + 2 * k.x[i] + k.x[i + 1] + 2) >> 2;
        o.y[i] = (k.y[i - 1] + 2 * k.y[i] + k.y[i + 1] + 2) >> 2;
      }
}

struct HwBox {
  float x0, y0, x1, y1;
  float w() const { return x1 - x0; }
  float h() const { return y1 - y0; }
  float cy() const { return (y0 + y1) / 2; }
  float size() const { return w() > h() ? w() : h(); }
};
// Maskedeki vuruşların kutusu
static HwBox hwBox(const HwInk& k, uint32_t mask) {
  HwBox b = {1e9f, 1e9f, -1e9f, -1e9f};
  for (int s = 0; s < k.ns; s++)
    if (mask >> s & 1)
      for (int i = k.at[s]; i < k.at[s + 1]; i++) {
        b.x0 = fminf(b.x0, k.x[i]), b.x1 = fmaxf(b.x1, k.x[i]);
        b.y0 = fminf(b.y0, k.y[i]), b.y1 = fmaxf(b.y1, k.y[i]);
      }
  return b;
}
// Bir vuruşun, maskedeki öteki vuruşlara en yakın uzaklığı
static float hwGap(const HwInk& k, int s, uint32_t mask) {
  float best = 1e12f;
  for (int o = 0; o < k.ns; o++) {
    if (o == s || !(mask >> o & 1)) continue;
    for (int i = k.at[s]; i < k.at[s + 1]; i++)
      for (int j = k.at[o]; j < k.at[o + 1]; j++) {
        float dx = k.x[i] - k.x[j], dy = k.y[i] - k.y[j], d = dx * dx + dy * dy;
        if (d < best) best = d;
      }
  }
  return sqrtf(best);
}

enum : uint8_t { HM_NONE = 0, HM_UP = 1, HM_DOWN = 2 };
// Gövdeyi ve işaretleri ayırır; dönen maske gövdedir, up/down üstteki ve alttaki işaretlerin vuruşları
static uint32_t hwSplit(const HwInk& k, uint32_t& up, uint32_t& down) {
  uint32_t all = (1u << k.ns) - 1, body = all;
  up = down = 0;
  if (k.ns < 2) return body;
  float T = hwBox(k, all).size();
  if (T < 1) return body;
  // En büyük vuruş hep gövdedir; küçükler gövdenin tamamen üstündeyse ya da altındaysa işarettir
  int big = 0;
  float bs = -1;
  for (int s = 0; s < k.ns; s++) {
    float z = hwBox(k, 1u << s).size();
    if (z > bs) bs = z, big = s;
  }
  for (int s = 0; s < k.ns; s++)
    if (s != big && hwBox(k, 1u << s).size() < 0.45f * T) body &= ~(1u << s);
  for (int s = 0; s < k.ns; s++) {
    if (body >> s & 1) continue;
    HwBox m = hwBox(k, 1u << s), b = hwBox(k, body);
    float gap = hwGap(k, s, body);
    if (m.y1 <= b.y0 + 0.04f * T && gap > 0.05f * T) up |= 1u << s;
    else if (m.cy() > b.y1 + 0.03f * T && m.y0 > b.y1 - 0.12f * T) down |= 1u << s;
  }
  if (up && down && hwBox(k, all & ~up & ~down).w() < 0.3f * T) up = down = 0;  // kanatlı I: üst ve alt çizgisi işaret değil
  return all & ~up & ~down;
}

// Gövdenin özellikleri: HW_G × HW_G ızgarada 4 yönün çizgi yoğunluğu (0..255). f: HW_NF bayt.
// Kalem aynı yerden geri dönerse (n'nin sapı gibi) orası bir kez sayılır: görüntüsü ne ise o.
static void hwFeat(const HwInk& k, uint32_t mask, uint8_t* f) {
  static float acc[HW_NF];
  static uint16_t seen[HW_FINE * HW_FINE];  // ince hücreden son geçişin sırası
  memset(acc, 0, sizeof acc);
  memset(seen, 0, sizeof seen);
  HwBox b = hwBox(k, mask);
  float w = b.w(), h = b.h(), L = fmaxf(fmaxf(w, h), 1.f);
  // Uzun kenar 1; kısa kenar biraz açılır (dar yazan da geniş yazan da aynı yere düşsün)
  float r = fminf(w, h) / L, r2 = sqrtf(sinf(1.5707963f * r));
  float sx = w >= h ? 1 / L : (w > 0 ? r2 / w : 0), sy = h > w ? 1 / L : (h > 0 ? r2 / h : 0);
  if (r < 0.15f) sx = sy = 1 / L;  // düz çizgi: titremesi büyütülmesin
  sx *= 0.94f, sy *= 0.94f;
  float ox = 0.5f - (b.x0 + b.x1) / 2 * sx, oy = 0.5f - (b.y0 + b.y1) / 2 * sy;
  uint16_t clk = 100;
  for (int s = 0; s < k.ns; s++) {
    if (!(mask >> s & 1)) continue;
    clk += 100;
    for (int i = k.at[s] + 1; i < k.at[s + 1]; i++) {
      float x0 = k.x[i - 1] * sx + ox, y0 = k.y[i - 1] * sy + oy, dx = k.x[i] * sx + ox - x0, dy = k.y[i] * sy + oy - y0;
      float len = sqrtf(dx * dx + dy * dy);
      if (len < 1e-5f) continue;
      float th = atan2f(dy, dx) / 3.14159265f * HW_D;  // 0..HW_D: yön, işaretsiz
      if (th < 0) th += HW_D;
      if (th >= HW_D) th -= HW_D;
      int d0 = (int)th % HW_D, d1 = (d0 + 1) % HW_D;
      float dw = th - (int)th;
      int m = (int)(len * 40) + 1;
      float q = len / m;
      for (int t = 0; t < m; t++) {
        float u = (t + 0.5f) / m, px = x0 + dx * u, py = y0 + dy * u;
        clk++;
        uint16_t& sn = seen[hwClamp((int)(py * HW_FINE), HW_FINE - 1) * HW_FINE + hwClamp((int)(px * HW_FINE), HW_FINE - 1)];
        bool again = sn && (uint16_t)(clk - sn) > 8;
        sn = clk;
        if (again) continue;
        float gx = px * (HW_G - 1), gy = py * (HW_G - 1);
        int cx = hwClamp((int)gx, HW_G - 2), cy = hwClamp((int)gy, HW_G - 2);
        float fx = gx - cx, fy = gy - cy;
        for (int c = 0; c < 4; c++) {
          float v = q * (c & 1 ? fx : 1 - fx) * (c & 2 ? fy : 1 - fy);
          float* p = acc + ((cy + (c >> 1)) * HW_G + cx + (c & 1)) * HW_D;
          p[d0] += v * (1 - dw), p[d1] += v * dw;
        }
      }
    }
  }
  for (int i = 0; i < HW_NF; i++) f[i] = (uint8_t)fminf(sqrtf(acc[i] * 24) * 255, 255);
}

// --- Ağ: 16×16×4 → 3×3 evrişim (C1) + havuz → 3×3 evrişim (C2) + havuz → D1 → K sınıf ---
// Ağırlıklar 8 bit, her çıkışın kendi ölçeğiyle (tools/harf)
struct HwNet {
  uint8_t C1, C2, D1, K;
  const int8_t *c1, *c2, *d1, *d2;              // çıkış başına sıralı: c1[C1][36], c2[C2][9·C1], d1[D1][16·C2], d2[K][D1]
  const float *s1, *s2, *s3, *s4;               // çıkış ölçekleri
  const float *b1, *b2, *e1, *e2;               // sabitler
};
static const int HW_C1X = 16, HW_C2X = 48, HW_D1X = 128, HW_KX = 26;  // en büyük boylar

static float hwDot(const int8_t* w, const float* x, int n) {
  float a = 0, b = 0;
  int i = 0;
  for (; i + 3 < n; i += 4) {
    a += w[i] * x[i] + w[i + 1] * x[i + 1];
    b += w[i + 2] * x[i + 2] + w[i + 3] * x[i + 3];
  }
  for (; i < n; i++) a += w[i] * x[i];
  return a + b;
}
// 3×3 evrişim, ReLU, 2×2 en büyük havuz. in: n×n×ci, out: n/2×n/2×co. win: 9·ci
static void hwConv(const float* in, int n, int ci, const int8_t* w, const float* sc, const float* bias, int co, float* out, float* win) {
  for (int i = 0; i < n / 2 * (n / 2) * co; i++) out[i] = 0;
  for (int y = 0; y < n; y++)
    for (int x = 0; x < n; x++) {
      float* q = win;
      for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++, q += ci) {
          int yy = y + dy, xx = x + dx;
          if (yy < 0 || xx < 0 || yy >= n || xx >= n) memset(q, 0, ci * sizeof(float));
          else memcpy(q, in + (yy * n + xx) * ci, ci * sizeof(float));
        }
      float* o = out + (y / 2 * (n / 2) + x / 2) * co;
      for (int c = 0; c < co; c++) {
        float v = hwDot(w + c * 9 * ci, win, 9 * ci) * sc[c] + bias[c];
        if (v > o[c]) o[c] = v;
      }
    }
}
// f: hwFeat; hid: D1 değerlik gizli katman; pr: K olasılık
static void hwRun(const HwNet& m, const uint8_t* f, float* hid, float* pr) {
  static float a0[HW_NF], a1[8 * 8 * HW_C1X], a2[4 * 4 * HW_C2X], win[9 * HW_C1X];
  for (int i = 0; i < HW_NF; i++) a0[i] = f[i] / 255.f;
  hwConv(a0, HW_G, HW_D, m.c1, m.s1, m.b1, m.C1, a1, win);
  hwConv(a1, 8, m.C1, m.c2, m.s2, m.b2, m.C2, a2, win);
  int nf = 16 * m.C2;
  for (int i = 0; i < m.D1; i++) {
    float v = hwDot(m.d1 + i * nf, a2, nf) * m.s3[i] + m.e1[i];
    hid[i] = v > 0 ? v : 0;
  }
  float mx = -1e9f, sum = 0;
  for (int k = 0; k < m.K; k++) pr[k] = hwDot(m.d2 + k * m.D1, hid, m.D1) * m.s4[k] + m.e2[k], mx = fmaxf(mx, pr[k]);
  for (int k = 0; k < m.K; k++) sum += pr[k] = expf(pr[k] - mx);
  for (int k = 0; k < m.K; k++) pr[k] /= sum;
}
#include "hw_model.h"

// --- Harfler ---
static const int HW_NL = 32;  // küçük harfler; rakam kipinde 0..9
static const uint16_t HW_ABC[HW_NL] = {'a', 'b', 'c', 0xE7, 'd', 'e', 'f', 'g', 0x11F, 'h', 0x131, 'i', 'j', 'k', 'l', 'm',
                                       'n', 'o', 0xF6, 'p', 'q', 'r', 's', 0x15F, 't', 'u', 0xFC, 'v', 'w', 'x', 'y', 'z'};
static int hwIdx(uint16_t c) {
  for (int i = 0; i < HW_NL; i++)
    if (HW_ABC[i] == c) return i;
  return -1;
}
#include "kv_dil.h"  // KV_BI[önceki][harf]: bigram ağırlığı

// Kullanıcının kendi örnekleri: gizli katmanın yönü (birim uzunlukta, 8 bit) ve harfi
static const int HW_OWN_MAX = 180, HW_OWN_PER = 5;  // toplam ve harf başına
struct HwOwn {
  uint16_t ch;   // harf (küçük) ya da rakam; 0: boş
  uint8_t mark;  // HM_UP / HM_DOWN: gövdeden ayrılan işaretler
  uint8_t age;   // sıra (en eskisinin üstüne yazılır)
  int8_t v[HW_D1X];
};
static void hwUnit(const float* hid, int n, int8_t* v) {
  float s = 1e-9f;
  for (int i = 0; i < n; i++) s += hid[i] * hid[i];
  s = 127 / sqrtf(s);
  for (int i = 0; i < HW_D1X; i++) v[i] = i < n ? (int8_t)lroundf(hid[i] * s) : 0;
}
static float hwCos(const int8_t* a, const int8_t* b) {
  int32_t s = 0;
  for (int i = 0; i < HW_D1X; i++) s += a[i] * b[i];
  return s / (127.f * 127.f);
}

struct HwTune {
  float split = 0.90f, all = 0.10f;  // "işaret ayrı" ve "hepsi gövde" varsayımlarının ağırlığı
  float bi = 0.6f;                   // bigramın üssü
  float ownBi = 0.9f;                // öğretilmiş yazılışa benzeyen harfte dil ağırlığı bu kadar azalır (seyrek j, q da çıksın)
  float rare = 0.35f;                // Türkçe alfabede olmayan q, w, x: çizim çok açık değilse yazılmaz
  float ownT = 0.25f, ownW = 0.92f;  // kendi örneklerinin yarıçapı ve en çok ağırlığı
  float bar = 0.62f;                 // düz çizginin kutuya oranı: bundan kısa ı, uzun l (kullanıcıya göre kayar)
};
struct HwAns {
  uint8_t n;         // aday sayısı
  uint16_t ch[8];    // en olasıdan başlayarak
  float p[8];
  uint8_t mark;      // seçilen varsayımın işaretleri
  float bar;         // işaretsiz düz çizgiyse boyunun kutuya oranı; değilse 0
  int8_t v[HW_D1X];  // öğrenmek için (harf düzeltilirse bu saklanır)
};

// Gövde neredeyse düz bir çizgi mi (ı, l, i'nin gövdesi)
static bool hwBar(const HwInk& k, uint32_t mask) {
  HwBox b = hwBox(k, mask);
  return b.h() > 8 && b.w() < 0.22f * b.h();
}

// boxH: yazma kutusunun yüksekliği (piksel); prev: önceki harfin KV_BI satırı (0: sözcük başı); digits: rakam kipi
static void hwRead(const HwInk& raw, float boxH, int prev, bool digits, const HwOwn* own, int nOwn, HwAns& a, const HwTune& t = HwTune()) {
  static uint8_t f[HW_NF];
  static float hid[HW_D1X], pr[HW_KX];
  float sc[2][HW_NL], near[HW_NL];  // near: harfin kendi örneklerine yakınlığı (0..1)
  int8_t uv[2][HW_D1X];
  uint8_t mk[2] = {0, 0};
  const HwNet& net = digits ? HW_RAKAM : HW_HARF;
  int K = digits ? 10 : HW_NL;
  static HwInk k;
  a.n = 0, a.bar = 0;
  if (!raw.ns || !raw.n) return;
  hwSmooth(raw, k);
  for (int i = 0; i < HW_NL; i++) near[i] = 0;
  uint32_t up = 0, down = 0, all = (1u << k.ns) - 1, body = digits ? all : hwSplit(k, up, down);
  int nh = up || down ? 2 : 1;
  if (!digits && nh == 1 && hwBar(k, all)) a.bar = hwBox(k, all).h() / boxH;
  for (int h = 0; h < nh; h++) {
    uint32_t m = h == 0 ? body : all;
    mk[h] = h == 0 ? (up ? HM_UP : 0) | (down ? HM_DOWN : 0) : 0;
    hwFeat(k, m, f);
    hwRun(net, f, hid, pr);
    hwUnit(hid, net.D1, uv[h]);
    float* s = sc[h];
    if (digits) {
      for (int i = 0; i < K; i++) s[i] = pr[i];
    } else {
      auto P = [&](char c) { return pr[c - 'a']; };
      memset(s, 0, sizeof sc[h]);
      bool bar = hwBar(k, m);
      if (!mk[h]) {
        for (int c = 0; c < 26; c++) s[hwIdx('a' + c)] = pr[c];
        s[hwIdx('i')] = 0.12f * P('i') + 0.02f * P('l');  // noktasını unutan olur
        s[hwIdx(0x131)] = P('i');
        if (bar) {  // düz çizgi: kısa ı, uzun l
          float r = 1 / (1 + expf((t.bar - hwBox(k, m).h() / boxH) / 0.05f)), q = P('i') + P('l') + 0.5f * P('j');
          r = fminf(fmaxf(r, 0.015f), 0.985f);
          s[hwIdx('l')] = q * r, s[hwIdx(0x131)] = q * (1 - r) * 0.88f, s[hwIdx('i')] = q * (1 - r) * 0.12f;
        }
      } else if (mk[h] & HM_UP) {
        s[hwIdx(0xF6)] = P('o') + 0.5f * P('d') * 0.2f + 0.3f * P('a') + 0.3f * P('q');
        s[hwIdx(0xFC)] = P('u') + 0.8f * P('v') + 0.3f * P('w') + 0.2f * P('y') + 0.3f * P('n');
        s[hwIdx(0x11F)] = P('g') + 0.7f * P('q') + 0.5f * P('y') + 0.3f * P('s') + 0.2f * P('j');
        s[hwIdx('i')] = P('i') + P('l') + 0.4f * (P('c') + P('t') + P('r') + P('v') + P('e')) + (bar ? P('j') : 0.1f * P('j'));
        s[hwIdx('j')] = bar ? 0 : P('j') + 0.2f * P('y') + 0.2f * P('i');
      } else {
        s[hwIdx(0x15F)] = P('s') + 0.6f * P('j') + 0.4f * P('z') + 0.4f * P('g');
        s[hwIdx(0xE7)] = P('c') + 0.6f * P('e') + 0.5f * P('l') + 0.4f * P('i') + 0.3f * P('r');
      }
    }
    float w = nh == 1 ? 1 : h == 0 ? t.split : t.all;
    // Kendi örnekleri: aynı işaretli, en yakın olanı. Ne kadar yakınsa ağın sözü o kadar azalır
    float best[HW_NL], mx = 0;
    for (int i = 0; i < K; i++) best[i] = 0;
    for (int j = 0; j < nOwn; j++) {
      const HwOwn& o = own[j];
      if (!o.ch || o.mark != mk[h]) continue;
      int i = digits ? (o.ch >= '0' && o.ch <= '9' ? o.ch - '0' : -1) : hwIdx(o.ch);
      if (i < 0) continue;
      float b = expf(-(1 - hwCos(uv[h], o.v)) / t.ownT);
      if (b > best[i]) best[i] = b;
      if (b > near[i]) near[i] = b;
      if (b > mx) mx = b;
    }
    mx *= t.ownW;
    for (int i = 0; i < K; i++) s[i] = (1 - mx) * w * s[i] + mx * (h ? 0.5f : 1.f) * best[i];
  }
  // İki varsayımın iyisi, sonra önceki harf
  float fin[HW_NL];
  uint8_t from[HW_NL];
  for (int i = 0; i < K; i++) {
    fin[i] = sc[0][i], from[i] = 0;
    if (nh > 1 && sc[1][i] > fin[i]) fin[i] = sc[1][i], from[i] = 1;
    if (digits) continue;
    float g = KV_BI[prev][i] / KV_BI_1, lang = t.bi * (1 - t.ownBi * near[i]);
    fin[i] = (fin[i] + 0.0005f) * powf(g, lang);
    if (HW_ABC[i] == 'q' || HW_ABC[i] == 'w' || HW_ABC[i] == 'x') fin[i] *= powf(t.rare, 1 - t.ownBi * near[i]);
  }
  float tot = 1e-9f;
  for (int i = 0; i < K; i++) tot += fin[i];
  uint32_t used = 0;
  for (int r = 0; r < 8 && r < K; r++) {
    int b = -1;
    for (int i = 0; i < K; i++)
      if (!(used >> i & 1) && (b < 0 || fin[i] > fin[b])) b = i;
    used |= 1u << b;
    a.ch[r] = digits ? '0' + b : HW_ABC[b], a.p[r] = fin[b] / tot, a.n = r + 1;
    if (r == 0) a.mark = mk[from[b]], memcpy(a.v, uv[from[b]], HW_D1X);
  }
}
