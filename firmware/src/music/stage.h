#pragma once
// Müzik oturumu · sahne motoru: ekranın tamamını (ya da bir şeridini) müzikle canlı çizer.
//
// 320×240 bir görüntü 150 KB; müzik oturumunda boş bellek ~30 KB. Bu yüzden görüntü hiç bellekte durmaz:
// ekranın taramasıyla yarışılır. Dörder satır hesaplanır, DMA ile gönderilirken sıradaki dört satır öteki
// ara belleğe hesaplanır (2 × 2,5 KB). Her sahne "y. satırın 320 pikseli nedir" sorusuna cevap veren bir
// işlevdir. Kare, dokunma ve çalar beklemesin diye ~13 ms'lik dilimlerle çizilir (svRun).
//
// Bozucu (warp): açı ve uzaklık gibi pahalı değerler 8×8 piksellik ızgaranın köşelerinde hesaplanır,
// arası doğrusal doldurulur: piksel başına birkaç toplama.
#include "scope.h"
#include "../ui/widgets.h"

static const int SV_W = 320, SV_ROWS = 4;
alignas(4) static uint16_t svBuf[2][SV_W * SV_ROWS];  // DMA; çözümlemenin de geçici yeri (scStep)
static uint16_t svPal[256];
alignas(4) static uint8_t svMem[2592];  // sahnenin kendi verisi (plak kapağı, tayf geçmişi, şehir planı)

static int svY0 = 0, svH = 240;  // çizilen bölge
static float svT = 0, svDt = 0;  // sahne saati (sn), son kareden beri
static uint32_t svFrameN = 0;
static uint16_t svC1 = rgbn(120, 146, 165), svC2 = rgbn(150, 130, 190);  // şarkının iki rengi (kapaktan ya da addan)
static float svHue1 = 0.55f, svHue2 = 0.75f;

struct StageIn {  // çalardan (apps/player.h doldurur)
  float pos = 0;      // 0..1
  float spin = 0;     // plağın dönüş hızı (1: normal)
  float vol = 0;      // 0..1
  bool playing = false;
  const uint8_t* wave = nullptr;  // şarkının dalgası (WV_N bayt) ya da nullptr
  int waveN = 0;
  int hour = -1, minute = 0;
};
static StageIn sin_;

// --- Renk ---
static uint16_t svHsv(float h, float s, float v) {
  h -= floorf(h);
  float f = h * 6, c = v * s, m = v - c, x = c * (1 - fabsf(fmodf(f, 2) - 1));
  float r = m, g = m, b = m;
  switch ((int)f) {
    case 0: r += c, g += x; break;
    case 1: r += x, g += c; break;
    case 2: g += c, b += x; break;
    case 3: g += x, b += c; break;
    case 4: r += x, b += c; break;
    default: r += c, b += x;
  }
  return rgbn((uint8_t)(r * 255), (uint8_t)(g * 255), (uint8_t)(b * 255));
}
static void svRamp(int a, int b, uint16_t c0, uint16_t c1) {  // paletin [a, b] arası
  for (int i = a; i <= b; i++) svPal[i] = mix565(c0, c1, b > a ? (float)(i - a) / (b - a) : 0);
}
static void svTheme(float h1, float h2) {
  svHue1 = h1, svHue2 = h2;
  svC1 = svHsv(h1, 0.62f, 0.80f);
  svC2 = svHsv(h2, 0.58f, 0.74f);
}
static inline uint16_t svDim(uint16_t c, int k) {  // k/8
  return (uint16_t)((((c & 0xF81F) * k >> 3) & 0xF81F) | (((c & 0x07E0) * k >> 3) & 0x07E0));
}
static inline uint16_t svMix(uint16_t a, uint16_t b, int k) {  // a → b, k: 0..32
  uint32_t x = (a | (uint32_t)a << 16) & 0x07E0F81F, y = (b | (uint32_t)b << 16) & 0x07E0F81F;
  x = (x + ((y - x) * k >> 5)) & 0x07E0F81F;
  return (uint16_t)(x | x >> 16);
}
static inline uint32_t svHash(uint32_t a) {
  a *= 2654435761u;
  a ^= a >> 15;
  a *= 2246822519u;
  return a ^ a >> 13;
}
// Doygun toplama (ışık): kanallar taşmaz
static inline uint16_t svAdd(uint16_t a, uint16_t b) {
  uint32_t r = (a & 0xF800u) + (b & 0xF800u), g = (a & 0x07E0u) + (b & 0x07E0u), l = (a & 31u) + (b & 31u);
  return (uint16_t)((r > 0xF800u ? 0xF800u : r) | (g > 0x07E0u ? 0x07E0u : g) | (l > 31u ? 31u : l));
}

// --- Bozucu ızgara: her köşede üç değer (a, b sarmalı 16 bit; c düz) ---
static uint16_t wpA[2][42], wpB[2][42], wpC[2][42];
static uint16_t lnA[42], lnB[42], lnC[42];
static int wpRow = -9;
typedef void (*WarpFn)(int x, int y, uint16_t& a, uint16_t& b, uint16_t& c);
static void svWarpRow(WarpFn fn, int gy, int k) {
  for (int i = 0; i <= SV_W / 8; i++) fn(i * 8, gy * 8, wpA[k][i], wpB[k][i], wpC[k][i]);
}
static void svWarp(WarpFn fn, int y) {  // lnA/B/C: bu satırın köşeleri
  int gy = y >> 3, f = y & 7;
  if (gy == wpRow + 1) {
    memcpy(wpA[0], wpA[1], sizeof wpA[0]);
    memcpy(wpB[0], wpB[1], sizeof wpB[0]);
    memcpy(wpC[0], wpC[1], sizeof wpC[0]);
    svWarpRow(fn, gy + 1, 1);
  } else if (gy != wpRow) {
    svWarpRow(fn, gy, 0);
    svWarpRow(fn, gy + 1, 1);
  }
  wpRow = gy;
  for (int i = 0; i <= SV_W / 8; i++) {
    lnA[i] = (uint16_t)(wpA[0][i] + ((int16_t)(wpA[1][i] - wpA[0][i]) * f >> 3));
    lnB[i] = (uint16_t)(wpB[0][i] + ((int16_t)(wpB[1][i] - wpB[0][i]) * f >> 3));
    lnC[i] = (uint16_t)(wpC[0][i] + ((int)wpC[1][i] - (int)wpC[0][i]) * f / 8);
  }
}
// Açı: 0..65535, sıfır aşağıda, saat yönünün tersi (hızlı yaklaşım, hata < 0,02°)
static uint16_t svAng(float dx, float dy) {
  float ax = fabsf(dx), ay = fabsf(dy), mx = std::max(ax, ay), mn = std::min(ax, ay);
  if (mx < 1e-3f) return 0;
  float a = mn / mx, s = a * a, r = ((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * a + a;
  if (ax > ay) r = 1.57079637f - r;
  if (dy < 0) r = 3.14159274f - r;
  if (dx < 0) r = -r;
  return (uint16_t)(int32_t)(r * 10430.378f);
}

// --- Kalın çizgi parçası: y. satırdaki aralığı, kenarı yumuşak ---
static void svSeg(int y, uint16_t* d, float x0, float y0, float x1, float y1, float hw, uint16_t col) {
  if (y0 > y1) std::swap(x0, x1), std::swap(y0, y1);
  if (y < y0 - hw || y > y1 + hw) return;
  float dx = x1 - x0, dy = y1 - y0, len = sqrtf(dx * dx + dy * dy), a, b;
  if (dy < 0.5f) {
    a = std::min(x0, x1), b = std::max(x0, x1);
  } else {
    float xc = x0 + dx / dy * (y - y0), ex = hw * len / dy;
    a = std::max(xc - ex, std::min(x0, x1) - hw);
    b = std::min(xc + ex, std::max(x0, x1) + hw);
  }
  int ia = (int)floorf(a), ib = (int)floorf(b);
  for (int x = std::max(0, ia); x <= std::min(SV_W - 1, ib); x++) {
    int k = 32;
    if (x == ia) k = (int)(32 * (ia + 1 - a));
    if (x == ib) k = std::min(k, (int)(32 * (b - ib)));
    d[x] = k >= 32 ? col : svMix(d[x], col, k);
  }
}

// ============================================================================
// Yazı maskeleri: hareketli görüntünün üstüne yazı. Yazı bir kez 2 bitlik saydamlık maskesine çizilir
// (RTC belleğinde: genel bellekten yemez), her karede satır satır karıştırılır.
// ============================================================================
static const int SV_MASK = 3520;
RTC_NOINIT_ATTR alignas(4) static uint8_t svMask[SV_MASK];
struct SvText {
  int16_t x = 0, y = 0, w = 0, h = 0;  // ekranda (bölgeye göre değil)
  const uint8_t* m = nullptr;
  uint16_t stride = 0;
  uint16_t col = 0;
  uint16_t hot = 0;   // karaoke: bu genişliğe kadarı hotCol
  uint16_t hotCol = 0;
};
static const int SV_TEXTS = 6;
static SvText svTx[SV_TEXTS];
static int svTxN = 0, svMaskUsed = 0;
static int svMask2 = -1;  // svMem'i kullanmayan sahnede ikinci havuz orası (−1: kapalı)
struct SvMaskG {  // fontDraw'ın çizim yüzeyi (PAL: değer 0..15 saydamlık)
  uint8_t* m = nullptr;
  int w = 0, h = 0, stride = 0;
  void drawPixel(int x, int y, uint16_t a) {
    if (x < 0 || y < 0 || x >= w || y >= h) return;
    uint8_t v = (uint8_t)((a + 2) * 3 / 17);  // 0..15 → 0..3
    uint8_t& b = m[y * stride + (x >> 2)];
    int s = (x & 3) * 2;
    b = (uint8_t)((b & ~(3 << s)) | v << s);
  }
  void drawRect(int, int, int, int, uint16_t) {}
  void setTextFont(int) {}
  void setTextSize(int) {}
  void setTextColor(uint16_t, uint16_t) {}
  void setTextDatum(uint8_t) {}
  void drawString(const String&, int, int) {}
};
static inline void fontPut(SvMaskG& g, int x, int y, uint16_t* px, int n) {
  for (int i = 0; i < n; i++) g.drawPixel(x + i, y, px[i]);
}
static void svTextClear(bool useMem = false) {
  svTxN = svMaskUsed = 0;
  svMask2 = useMem ? 0 : -1;
}
// Ekranda (x, y) köşesine yazı; sığmazsa kısalır, maske yeri yoksa çizilmez. align: 0 sol, 1 orta, 2 sağ
static bool svText(const String& str, Font f, int x, int y, int maxW, uint16_t col, int align = 0) {
  if (svTxN >= SV_TEXTS || !str.length()) return false;
  String s = fit(str, f, maxW);
  int w = std::min(textW(s, f) + 2, 320), h = fontHeight(f);
  if (f == F_XL) h = std::min(h, 56);
  int st = (w + 15) / 16 * 4;
  bool a = svMaskUsed + st * h <= SV_MASK;
  if (!a && (svMask2 < 0 || svMask2 + st * h > (int)sizeof svMem)) return false;
  SvMaskG g;
  g.m = a ? svMask + svMaskUsed : svMem + svMask2, g.w = w, g.h = h, g.stride = st;
  (a ? svMaskUsed : svMask2) += st * h;
  memset(g.m, 0, st * h);
  fontDraw<SvMaskG, true>(g, f, s, 0, 0, 15, 0, TL_DATUM);
  SvText& t = svTx[svTxN++];
  t = SvText();
  t.x = align == 1 ? x - w / 2 : align == 2 ? x - w : x;
  t.y = y, t.w = w, t.h = h;
  t.m = g.m, t.stride = st, t.col = col;
  return true;
}
static void svTextLine(int sy, uint16_t* d) {
  for (int i = 0; i < svTxN; i++) {
    const SvText& t = svTx[i];
    int r = sy - t.y;
    if (r < 0 || r >= t.h) continue;
    const uint32_t* p = (const uint32_t*)(t.m + r * t.stride);  // sözcük sözcük (RTC belleği yavaş)
    for (int x = 0; x < t.w; x += 16) {
      uint32_t v = *p++;
      if (!v) continue;
      for (int k = 0; v; k++, v >>= 2) {
        int a = v & 3, px = t.x + x + k;
        if (!a || px < 0 || px >= SV_W) continue;
        uint16_t c = x + k < t.hot ? t.hotCol : t.col;
        d[px] = a == 3 ? c : svMix(d[px], c, a * 11);
      }
    }
  }
}
// Yazı okunaklı olsun diye arkası kararan şerit: [y0, y1] arası, uçlarda yumuşak
static int svShadeA = -1, svShadeB = -1, svShadeK = 3;
static void svShade(int sy, uint16_t* d) {
  if (svShadeA < 0 || sy < svShadeA - 14 || sy > svShadeB + 14) return;
  int e = sy < svShadeA ? svShadeA - sy : sy > svShadeB ? sy - svShadeB : 0;
  int k = svShadeK + e * (8 - svShadeK) / 14;
  if (k >= 8) return;
  for (int x = 0; x < SV_W; x++) d[x] = svDim(d[x], k);
}

// --- Üst katman: ses göstergesi, kalp, ilerleme çizgisi ---
static float svVolA = 0;             // ses göstergesinin görünürlüğü (0..1)
static float svHeart = 0;            // kalp patlaması (1 → 0)
static bool svHeartOn = true;        // eklendi / çıkarıldı
static bool svBar = false;           // altta ince ilerleme çizgisi
static void svHud(int sy, uint16_t* d) {
  if (svBar && sy >= 237) {
    int e = (int)(sin_.pos * SV_W);
    for (int x = 0; x < SV_W; x++) d[x] = x < e ? svC1 : svDim(d[x], 3);
  }
  int vh = std::min(140, svH - 16), v0 = svY0 + (svH - vh) / 2, v1 = v0 + vh;
  if (svVolA > 0.02f && sy >= v0 && sy < v1) {  // sağda dikey hap
    int k = (int)(std::min(1.f, svVolA) * 28), fill = v1 - 2 - (int)((vh - 4) * sin_.vol);
    int in = sy < v0 + 4 ? v0 + 4 - sy : sy > v1 - 5 ? sy - (v1 - 5) : 0;
    for (int x = 298 + in; x < 312 - in; x++) d[x] = svMix(d[x], sy >= fill ? svC1 : C_SURF, k);
  }
  if (svHeart > 0) {
    float u = 1 - svHeart, s = u < 0.25f ? u * 4 * 1.15f : 1.15f - std::min(0.15f, (u - 0.25f));
    float R = 46 * s;
    int cy = svY0 + svH / 2;
    if (R > 2 && abs(sy - cy) < R * 1.3f) {
      float Y = (cy - sy) / R + 0.12f;
      int k = (int)(32 * std::min(1.f, svHeart * 2.2f));
      for (int x = (int)(160 - R * 1.25f); x < 160 + R * 1.25f; x++) {
        float X = (x - 160) / R, q = X * X + Y * Y - 1;
        float v = q * q * q - X * X * Y * Y * Y;
        if (v < 0) d[x] = svMix(d[x], svHeartOn ? rgbn(214, 66, 92) : C_TEXT3, k);
      }
    }
  }
}

// ============================================================================
// Sahneler
// ============================================================================
struct Scene {
  const char* name;
  void (*frame)(bool fresh);             // kare başı: renkler, sayılar (fresh: sahne yeni açıldı ya da boy değişti)
  void (*line)(int y, uint16_t* d);      // bölgenin y. satırı (0 … svH−1)
};
#include "scenes.h"

static int svScene = 0;
static bool svFresh = true;
static int svNext = 0, svBand = 0;  // karenin sıradaki satırı, sıradaki ara bellek
static bool svMid = false;          // kare yarım (sonraki dilimde sürer)
static uint32_t svStart = 0, svLast = 0, svFpsAt = 0, svFpsN = 0;
static float svFps = 0;
static uint16_t svGapMs = 33;  // kareler arası en az süre
static int svLimit = 240;      // bu satırdan aşağısı çizilmez (bildirim balonu)

static void svRegion(int y0, int h) {
  if (y0 == svY0 && h == svH) return;
  svY0 = y0, svH = h;
  svFresh = true;
  svMid = false;
}
static void svSet(int scene) {
  svScene = (scene % SCENE_N + SCENE_N) % SCENE_N;
  svFresh = true;
  svMid = false;
}
static void svLineAt(int y, uint16_t* d) {
  SCENES[svScene].line(y, d);
  int sy = svY0 + y;
  svShade(sy, d);
  svTextLine(sy, d);
  svHud(sy, d);
}
// Bir dilim çizer (en çok budgetUs). live: çalıyor (değilse sahne yavaş nefes alır).
static bool svRun(uint32_t budgetUs, bool live) {
  uint32_t t0 = micros(), now = millis();
  if (!svMid) {
    if (now - svStart < svGapMs) return false;
    svDt = std::min(0.1f, (now - svLast) * 0.001f);
    svLast = svStart = now;
    svT += svDt;
    scShow(now, svDt, live);
    svVolA = std::max(0.f, svVolA - svDt * (svVolA > 0.98f ? 0.02f : 2.2f));
    if (svHeart > 0) svHeart = std::max(0.f, svHeart - svDt * 0.95f);
    wpRow = -9;
    SCENES[svScene].frame(svFresh);
    svFresh = false;
    svNext = 0;
    svMid = true;
    svFrameN++;
    if (now - svFpsAt >= 2000) {
      svFps = (svFrameN - svFpsN) * 1000.f / (now - svFpsAt);
      svFpsAt = now;
      svFpsN = svFrameN;
    }
  }
  int end = std::min(svH, svLimit - svY0);
  tft.startWrite();
  while (svNext < end) {
    int n = std::min(SV_ROWS, end - svNext);
    uint16_t* b = svBuf[svBand];
    for (int i = 0; i < n; i++) svLineAt(svNext + i, b + i * SV_W);
    tft.pushImageDMA(0, svY0 + svNext, SV_W, n, b);  // öncekinin bitmesini kendisi bekler
    svBand ^= 1;
    svNext += n;
    if (micros() - t0 > budgetUs) break;
  }
  tft.dmaWait();
  tft.endWrite();
  if (svNext >= end) svMid = false;
  return true;
}
