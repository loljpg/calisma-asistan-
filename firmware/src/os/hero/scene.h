#pragma once
// Kahramanın sahnesi: eşyalar (ev, ağaç, kardan adam, parkur engelleri), kar, top, parçacıklar ve hepsini ekrana
// basan boyayıcı. Ekranın hiçbir bölgesi için tam arabellek yoktur: değişen dikdörtgen tuvalde (os/hero.h,
// 16 renk) baştan kurulur, dolu karelere (yazı, kutu) dokunmadan basılır. Zemin tek renk olduğundan geri
// yükleme gerekmez.

static const int ST_Y = 100, ST_H = 34, ST_FLOOR = 134;  // saatin altındaki şerit; zemini YKS kartının üstü
static const int HOUSE_X = 262, HOUSE_W = 46, HOUSE_H = 27;  // iglo / çadır
static const int TREE_X = 34;

enum HeroWhere : uint8_t { HW_NONE, HW_HOME, HW_LAUNCHER, HW_GAME };
enum HeroSeason : uint8_t { HS_WINTER, HS_SPRING, HS_SUMMER, HS_AUTUMN };
enum HeroDayPart : uint8_t { HD_DAY, HD_BUILD, HD_NIGHT, HD_MELT, HD_PARTY };

enum HeroActId : uint8_t {
  A_IDLE, A_WALK, A_PARK, A_KICK, A_TRICK, A_SHOOT, A_TASTE, A_ANGEL, A_SLED, A_SIT, A_WHEEL, A_TEA, A_STARS, A_MAP,
  A_JUGGLE, A_SWIRL, A_ROAM, A_DANCE, A_UMBR, A_GLIDE, A_GROOVE,  // kendi seçtikleri
  A_SETUP, A_HOOP, A_SWINGS, A_FIRE, A_LEAF, A_GARDEN,            // mevsimin nesnesiyle (setlife.h; sırası NEED ile aynı)
  A_CHOICE_N,
  A_STUDY = A_CHOICE_N, A_MAIL, A_HAPPY, A_TICKLE, A_ANGRY, A_KNOCK, A_FETCH, A_THROWB, A_DANGLE, A_FALLING, A_BUILD, A_ENTER, A_SLEEP,
  A_PEEK, A_WAKE, A_PARTY, A_LEVEL, A_GREET, A_COME, A_TOUR, A_ARRIVE, A_LN, A_GAME, A_N
};

// --- Kahraman ---
struct HeroState {
  float x, y, vx, vy;  // ayaklarının ortası, zeminin ilk satırı
  int8_t dir;
  bool ground, tuck, hidden;
  uint8_t pose, face, emote, act, ph;
  uint32_t poseT, actT, phT;  // kare sayacı (33 ms)
  uint32_t faceUntil, emoteUntil;
  float goal;
  int8_t ex, ey;
  uint8_t jumps, stuck;
  bool gust;        // esinti biçiminde
  float ga;         // rüzgâr gülünün açısı
  uint8_t hold;     // elindeki: aşağıdaki HI_*
  uint8_t wind;     // kıyafet (HWINDS sırası)
};
enum HeroItem : uint8_t { HI_NONE, HI_BALL, HI_SNOW, HI_BLOCK, HI_BOOK, HI_TEA, HI_SCOPE, HI_UMBRELLA, HI_WHEEL, HI_MAIL, HI_SWORD, HI_MAP, HI_LAMP, HI_STICK, HI_CAN };
static HeroState H;
static uint8_t hWhere = HW_NONE;
static uint32_t hT = 0;  // kare sayacı
static uint8_t hSeason = HS_WINTER, hDay = HD_DAY;
static float hDayP = 0;       // evin yapılma / erime oranı
static bool hXmas = false;    // yılbaşı süsleri (15 Aralık – 7 Ocak)
static float hWind = 0;       // -1..1: esinti (hava durumundan)
static uint8_t hRainy = 0;    // gerçek havada: 1 yağmur, 2 fırtına, 3 kar
static bool hSunny = false;

// Şapkanın kuyruğu: ipe dizili beş boğum (rüzgâr ve hareketle savrulur)
static const int HT_N = 6;
struct HeroTail {
  float x[HT_N], y[HT_N], px[HT_N], py[HT_N];
  bool ok;
};
static HeroTail hTail;

// --- Top ---
struct HeroBall {
  float x, y, vx, vy, a;
  uint8_t held;   // 0 serbest, 1 kahramanda, 2 parmakta
  uint8_t fly;    // ekrana doğru atış: kaçıncı kare (0: yok)
  float fx, fy, tx, ty;
  uint32_t restAt;
};
static HeroBall hBall;
static const int BALL_R = 4;

// --- Eşyalar ---
enum HeroPropKind : uint8_t { PK_NONE, PK_LOG, PK_ROCK, PK_ICE, PK_BAR, PK_PLAT, PK_ANGEL, PK_SLED, PK_HEAP, PK_STAR };
struct HeroProp {
  uint8_t kind;
  int16_t x, y;     // orta, alt
  uint8_t grow;     // 0..8: yerden çıkma / batma
  bool leave, got;
  uint32_t until;
};
static const int HPROP_N = 9;
static HeroProp hProp[HPROP_N];
static int propH(uint8_t k) { return k == PK_LOG ? 7 : k == PK_ROCK ? 10 : k == PK_PLAT ? 12 : 0; }
static int propW(uint8_t k) { return k == PK_LOG ? 16 : k == PK_ROCK ? 18 : k == PK_PLAT ? 26 : k == PK_ICE ? 40 : 14; }

// --- Müziğin vuruşu: kendi saatinde akar, duyulan her vuruşta düzeltilir (kaçan vuruşta dans aksamaz) ---
static float hBeatP = 0;   // vuruş sayacı (kesirli)
static float hMusA = 0;    // arkadaki tayfın görünürlüğü (0..1)
static uint32_t hBeatT() { return (uint32_t)(hBeatP * 16); }  // 16 = bir vuruş (pozlar bununla)
#ifdef DX_MUSIC
static void hBeatTick() {
  static uint32_t seen = 0, last = 0;
  uint32_t ms = millis();
  float dt = std::min<uint32_t>(ms - last, 100);
  last = ms;
  hMusA += ((hMus.on ? 1.f : 0.f) - hMusA) * 0.12f;
  if (hMusA < 0.03f && !hMus.on) hMusA = 0;
  if (!hMus.on) return;
  float per = hMus.bpm > 40 ? 60000.f / hMus.bpm : 560.f;
  if (per < 390) per *= 2;  // çok hızlı şarkıda yarı tempo: bacaklar yetişsin
  hBeatP += dt / per;
  if (hBeatP > 1048576.f) hBeatP -= 1048576.f;
  if (hMus.beats != seen) {
    seen = hMus.beats;
    float f = hBeatP - floorf(hBeatP);
    if (hMus.bpm > 40) hBeatP += (f > 0.5f ? 1.f - f : -f) * 0.4f;
  }
}
// Şeridin arkasında çalan sesin tayfı: tek sönük renk, yazıları ve kahramanı bastırmaz
static void drawBands() {
  if (hMusA < 0.03f || !hMus.band || !hcHit(0, ST_Y, SCR_W, ST_H)) return;
  uint16_t c = mix565(C_BG, C_ACC, 0.24f);
  for (int b = 0; b < 24; b++) {
    int h = (int)(constrain(hMus.band[b], 0.f, 1.f) * hMusA * 30);
    if (h > 0) hRect(4 + b * 13, ST_FLOOR - h, 11, h, c);
  }
}
#else
static void hBeatTick() {}
static void drawBands() {}
#endif

// --- Kar, yağmur, yaprak ---
enum HeroFall : uint8_t { FL_NONE, FL_SNOW, FL_RAIN, FL_LEAF, FL_PETAL };
struct HeroFlake {
  int16_t x, y;  // 1/16 piksel
  uint8_t sp, ph, sz;
};
static const int HFLAKE_N = 44;
static HeroFlake hFlake[HFLAKE_N];
static uint8_t hFall = FL_NONE, hFlakeN = 0;
static uint8_t hSnowH[SCR_W / 4];  // yerdeki kar (4 piksellik sütunlar, yükseklik × 16)

// --- Parçacıklar ---
struct HeroBit {
  float x, y, vx, vy;
  uint8_t life, kind;  // 0 toz/kar, 1 yıldız, 2 kıvılcım, 3 nota
  uint16_t c;
  int16_t lx, ly;
};
static const int HBIT_N = 40;
static HeroBit hBit[HBIT_N];
static void hSpark(float x, float y, float vx, float vy, int life, uint8_t kind, uint16_t c) {
  for (int i = 0; i < HBIT_N; i++)
    if (!hBit[i].life && hBit[i].lx < 0) {  // sönmüş ve yeri silinmiş
      HeroBit& b = hBit[i];
      b.x = x, b.y = y, b.vx = vx, b.vy = vy, b.life = life, b.kind = kind, b.c = c, b.lx = (int)x, b.ly = (int)y;
      return;
    }
}
// Kahramanın kendi rastgeleliği: oyunların ve öteki işlerin sayı dizisini değiştirmez
static uint32_t hSeed = 0;
static uint32_t hRnd(uint32_t n) {
  if (!hSeed) hSeed = esp_random() | 1;
  hSeed ^= hSeed << 13, hSeed ^= hSeed >> 17, hSeed ^= hSeed << 5;
  return n ? hSeed % n : 0;
}
static float hRf(float a, float b) { return a + (b - a) * (hRnd(1001) / 1000.f); }
static void hPuff(float x, float y, int n, uint16_t c) {
  for (int i = 0; i < n; i++) hSpark(x + hRf(-4, 4), y - hRf(0, 3), hRf(-1.2f, 1.2f), hRf(-1.6f, -0.3f), 8 + hRnd(8), 0, c);
}

// --- Ekrana kar topu: camda patlar, akar, silinir ---
struct HeroSplat {
  bool on;
  int16_t x, y;
  uint8_t seed, drip;
  uint32_t at;
};
static HeroSplat hSplat;
struct HeroShot {
  uint8_t t;  // uçuş karesi (0: yok)
  float x, y, tx, ty;
};
static HeroShot hShot;
static const int SPL_R = 34;

// ============================================================================
// Engel bilgisi: doluluk haritası (ui/occ.h). Harita yoksa yalnızca şerit boş sayılır
// ============================================================================
static bool hFree(int x, int y, int w, int h) {
  if (occBits) return !occHit(x, y, w, h);
  return x >= 0 && x + w <= SCR_W && y >= ST_Y && y + h <= ST_FLOOR;
}
// (x, y) ayaklarında gövde sığar mı
static bool hFits(float x, float y, bool tuck = false) {
  int h = tuck ? 14 : 22;  // tuck: yerde kayarken, yatarken
  return hFree((int)x - 6, (int)y - h, 13, h);
}
// Ayakların altı dolu mu
static bool hSolid(float x, float y) { return !hFree((int)x - 4, (int)y, 9, 1); }

// ============================================================================
// Eşya çizimi
// ============================================================================
static uint8_t hHash(int a, int b) {
  uint32_t v = a * 73856093u ^ b * 19349663u;
  v ^= v >> 13, v *= 0x5bd1e995u, v ^= v >> 15;
  return v;
}

// İglo: buz tuğlaları alttan üste. p: tuğlaların oranı, melt: erime oranı (çöker, su birikir)
static const int IGLO_ROWS = 6, IGLO_BLOCKS = 27;
static void drawIglo(float p, float melt, bool lit) {
  const int R = HOUSE_W / 2;
  int x0 = HOUSE_X - R;
  if (!hcHit(x0 - 14, ST_FLOOR - HOUSE_H - 2, HOUSE_W + 28, HOUSE_H + 4)) return;
  float sq = 1.f - melt * 0.92f;  // boyu
  int wide = (int)(melt * 8);
  if (melt > 0.05f) hRect(x0 - wide, ST_FLOOR - 1, HOUSE_W + 2 * wide, 1, H_ICE);  // su birikintisi
  int shown = (int)(p * IGLO_BLOCKS + 0.001f), k = 0;
  for (int r = 0; r < IGLO_ROWS; r++) {
    float yy0 = (float)r / IGLO_ROWS, yy1 = (float)(r + 1) / IGLO_ROWS, ym = (yy0 + yy1) / 2;
    int hw = (int)(R * sqrtf(std::max(0.f, 1.f - ym * ym * 0.94f)));
    int yb = ST_FLOOR - (int)(yy0 * (HOUSE_H - 1) * sq), yt = ST_FLOOR - (int)(yy1 * (HOUSE_H - 1) * sq);
    if (yt >= yb) continue;
    int n = r == 0 ? 6 : r == 1 ? 6 : r == 2 ? 5 : r == 3 ? 5 : r == 4 ? 3 : 2;
    int off = r & 1 ? 0 : 3;
    for (int i = 0; i < n; i++, k++) {
      if (k >= shown) continue;
      int a = HOUSE_X - hw + (2 * hw) * i / n + (i ? off - 1 : 0), b = HOUSE_X - hw + (2 * hw) * (i + 1) / n + (i + 1 < n ? off - 1 : 0);
      uint8_t q = hHash(r, i);
      uint16_t c = q % 5 == 0 ? H_SNOWS : H_SNOW;
      if (b > HOUSE_X + hw - 6) c = H_SNOWS;  // sağ yanı gölgede
      hRect(a, yt, b - a - 1, std::max(1, yb - yt - 1), c);
      if (melt > 0.1f && q % 3 == 0) hRect(a + 1 + q % 4, yb - 1, 1, 1 + (int)((hT / 6 + q) % 4), H_ICE);  // damlalar
    }
  }
  if (p > 0.3f && melt < 0.75f) {  // kapı: solda, içi karanlık; geceleri kandil ışığı
    int dh = std::max(2, (int)(11 * sq)), dx = x0 + 6;
    hRect(dx - 1, ST_FLOOR - dh - 1, 13, dh + 1, H_SNOWS);
    hRect(dx + 1, ST_FLOOR - dh, 9, dh, H_DARK);
    hRect(dx + 2, ST_FLOOR - dh - 1, 7, 1, H_DARK);
    if (lit) {
      int f = hHash(hT / 5, 3) % 3;
      hRect(dx + 3, ST_FLOOR - 4 - (f == 0), 5, 4 + (f == 0), mix565(H_DARK, H_WARM, 0.35f));
      hRect(dx + 5, ST_FLOOR - 3, 1, 2, H_WARM);
    }
  }
}
// Çadır (kış dışında): direk, bez, ışık
static void drawTent(float p, float fold, bool lit) {
  float k = std::min(p, 1.f - fold);
  int x0 = HOUSE_X - 21, x1 = HOUSE_X + 21, top = ST_FLOOR - 25;
  if (k <= 0.01f || !hcHit(x0 - 2, top - 3, 46, 30)) return;
  const HeroWind& w = HWINDS[H.wind];
  if (k > 0.1f) hLine(HOUSE_X, ST_FLOOR - 1, HOUSE_X, ST_FLOOR - (int)(27 * std::min(1.f, k * 3)), 1, H_WOOD);
  if (k > 0.35f) {
    float q = std::min(1.f, (k - 0.35f) / 0.6f);
    for (int y = 0; y < (int)(25 * q); y++) {
      int hw = 21 * (25 - y) / 25;
      hRect(HOUSE_X - hw, ST_FLOOR - 1 - y, 2 * hw + 1, 1, (y / 3) & 1 ? w.jk : w.hatA);
      hRect(HOUSE_X + hw - hw / 4, ST_FLOOR - 1 - y, hw / 4, 1, w.jkS);
    }
    if (q >= 1.f)
      for (int y = 0; y < 14; y++) {
        int hw = (14 - y) * 6 / 14;
        hRect(HOUSE_X - 8 - hw, ST_FLOOR - 1 - y, 2 * hw + 1, 1, lit && hHash(hT / 5, 1) % 4 ? mix565(H_DARK, H_WARM, 0.4f) : H_DARK);
      }
  }
}
static void drawHouse() {
  bool lit = hDay == HD_NIGHT || hDay == HD_PARTY;
  float p = hDay == HD_DAY ? 0 : hDay == HD_BUILD ? hDayP : 1, m = hDay == HD_MELT ? hDayP : 0;
  if (hDay == HD_DAY) return;
  if (hSeason == HS_WINTER) drawIglo(p, m, lit);
  else drawTent(p, m, lit);
}

// Yılbaşı ağacı: ışıkları sırayla yanar, tepesinde dört uçlu yıldız (rüzgâr gülü)
static void drawTree() {
  int x = TREE_X, y = ST_FLOOR;
  if (!hXmas || !hcHit(x - 14, y - 32, 36, 32)) return;
  hRect(x - 1, y - 4, 3, 4, H_WOOD);
  for (int s = 0; s < 3; s++) {
    int yb = y - 4 - s * 7, n = 9, w = 11 - s * 3;
    for (int j = 0; j < n; j++) hRect(x - w * (n - j) / n, yb - j, 2 * (w * (n - j) / n) + 1, 1, H_GREEN);
    hRect(x - w, yb, 3, 1, H_SNOW), hRect(x + w - 3, yb, 4, 1, H_SNOW);
  }
  static const int8_t LX[8] = {-7, -2, 4, 8, -4, 2, -2, 1}, LY[8] = {-6, -8, -6, -5, -14, -13, -20, -22};
  for (int i = 0; i < 8; i++) {
    bool on = ((hT / 12) + i) % 3 != 0;
    uint16_t c = i % 3 == 0 ? H_WARM : i % 3 == 1 ? H_RED : C_ACC;
    if (on) hRect(x + LX[i], y + LY[i], 2, 2, c);
  }
  int sy = y - 30, tw = (hT / 10) % 4 == 0;
  hRect(x, sy - 1 - tw, 1, 5 + 2 * tw, H_WARM), hRect(x - 2 - tw, sy + 1, 5 + 2 * tw, 1, H_WARM), hRect(x - 1, sy, 3, 3, H_WARM);
  hRect(x + 12, y - 7, 9, 7, H_RED), hRect(x + 16, y - 7, 1, 7, H_WARM), hRect(x + 12, y - 5, 9, 1, H_WARM), hRect(x + 14, y - 9, 2, 2, H_WARM),
      hRect(x + 17, y - 9, 2, 2, H_WARM);
}

static void drawProp(const HeroProp& p) {
  if (!p.kind) return;
  int w = propW(p.kind), x = p.x, y = p.y, up = p.grow;  // up 0..8
  if (!hcHit(x - w / 2 - 4, y - 34, w + 8, 36)) return;
  int sink = 8 - up;
  switch (p.kind) {
    case PK_LOG:
      if (sink > 7) return;
      hRect(x - 8, y - 7 + sink, 16, 7 - sink, H_WOOD);
      hRect(x - 8, y - 7 + sink, 16, 1, H_SNOW);
      if (sink < 3) hRect(x + 5, y - 5, 2, 3, H_SKINS), hRect(x - 6, y - 4, 7, 1, H_SKINS);
      break;
    case PK_ROCK:
      for (int j = 0; j < 10 - sink; j++) hRect(x - 4 - j / 2 - (j > 2), y - 10 + sink + j, 8 + j + 2 * (j > 2), 1, j < 2 ? H_SNOW : j < 7 ? H_SNOWS : H_PANT);
      break;
    case PK_ICE:
      hRect(x - w / 2 * up / 8, y - 2, w * up / 8, 2, H_ICE);
      if (up == 8) hRect(x - 12, y - 2, 6, 1, H_SNOW), hRect(x + 5, y - 2, 9, 1, H_SNOW);
      break;
    case PK_BAR: {  // yukarıdan sarkan bayraklı ip: altından kayarak geçilir
      int yy = ST_Y + 1 + (up - 8) * 2;
      hRect(x - 1, ST_Y, 2, std::max(0, yy + 12 - ST_Y), H_WOOD);
      hRect(x - 7, yy + 12, 14, 3, H_RED), hRect(x - 5, yy + 12, 3, 3, H_SNOW), hRect(x + 2, yy + 12, 3, 3, H_SNOW);
      break;
    }
    case PK_PLAT: {  // süzülen buz levhası
      int yy = y - 12 * up / 8 + (int)lroundf(sinf(hT * 0.12f + x) * 0.6f);
      hRect(x - 13, yy, 26, 2, H_SNOW), hRect(x - 11, yy + 2, 22, 1, H_ICE), hRect(x - 6, yy + 3, 12, 1, H_ICE);
      break;
    }
    case PK_ANGEL:
      hRect(x - 10, y - 2, 20, 1, H_SNOWS), hRect(x - 14, y - 1, 28, 1, H_ICE);
      break;
    case PK_SLED:
      hRect(x - 11, y - 5, 22, 2, H_WOOD), hRect(x - 8, y - 3, 1, 2, H_GREY), hRect(x + 7, y - 3, 1, 2, H_GREY);
      hRect(x - 12, y - 1, 25, 1, H_RED), hRect(x + 12, y - 3, 1, 2, H_RED);
      break;
    case PK_HEAP:
      if (hSeason == HS_WINTER) hRect(x - 8, y - 2, 17, 2, H_SNOW), hRect(x - 6, y - 4, 12, 2, H_SNOW), hRect(x - 3, y - 6, 7, 2, H_SNOW), hRect(x + 2, y - 4, 4, 2, H_SNOWS);
      else hRect(x - 7, y - 6, 15, 6, HWINDS[H.wind].jk), hRect(x - 7, y - 6, 15, 1, HWINDS[H.wind].hatA), hRect(x - 3, y - 6, 1, 6, H_WOOD), hRect(x + 3, y - 6, 1, 6, H_WOOD);
      break;
    case PK_STAR:
      if (!p.got) {
        int k = (hT / 4 + x) % 6, r = k < 3 ? 3 : k == 3 ? 2 : 1, yy = y - 14;
        hRect(x, yy - 3, 1, 7, H_WARM), hRect(x - r, yy, 2 * r + 1, 1, H_WARM);
        if (r > 1) hRect(x - 1, yy - 1, 3, 3, H_WARM);
        hRect(x, yy, 1, 1, H_WHITE);
      }
      break;
  }
}

#include "set.h"  // mevsimin nesnesi

static void drawGround() {  // yerdeki kar
  if (hWhere != HW_HOME || hSeason != HS_WINTER || !hcHit(0, ST_FLOOR - 4, SCR_W, 4)) return;
  for (int c = std::max(0, hcX / 4); c < SCR_W / 4 && c * 4 < hcX + hcW; c++) {
    int h = hSnowH[c] >> 4;
    if (!h) continue;
    hRect(c * 4, ST_FLOOR - h, 4, h, H_SNOW);
    if (hHash(c, 7) % 4 == 0) hRect(c * 4 + 1, ST_FLOOR - 1, 2, 1, H_SNOWS);
  }
}

static void drawFlakes() {
  if (hWhere != HW_HOME || !hcHit(0, ST_Y, SCR_W, ST_H)) return;
  for (int i = 0; i < hFlakeN; i++) {
    const HeroFlake& f = hFlake[i];
    int x = f.x >> 4, y = f.y >> 4;
    if (y < ST_Y || y >= ST_FLOOR) continue;
    switch (hFall) {
      case FL_SNOW: hRect(x, y, f.sz, f.sz, f.sz > 1 ? H_SNOW : H_SNOWS); break;
      case FL_RAIN: hRect(x, y, 1, 4, H_ICE); break;
      case FL_LEAF: hRect(x, y, 2 + (f.ph & 32 ? 1 : 0), 2, i & 1 ? H_WARM : HWINDS[1].hatA); break;
      case FL_PETAL: hRect(x, y, 2, 1 + (f.ph & 32 ? 1 : 0), HWINDS[6].hatB); break;
    }
  }
}

static void ballSprite(int x, int y, int r, float a) {
  hDisc(x, y, r, C_ACC);
  int d = std::max(1, r / 2);  // üstündeki rüzgâr gülü döner
  for (int k = 0; k < 4; k++) hRect(x + (int)lroundf(cosf(a + k * 1.5708f) * d), y + (int)lroundf(sinf(a + k * 1.5708f) * d), 1 + r / 8, 1 + r / 8, H_WHITE);
  hRect(x, y, 1, 1, H_WHITE);
}
static void ballAt(int& x, int& y, int& r) {
  x = (int)hBall.x, y = (int)hBall.y, r = BALL_R;
  if (hBall.fly) {  // ekrana doğru: büyür, camdan döner
    float t = hBall.fly / 26.f, u = t < 0.5f ? t * 2 : 2 - t * 2;
    x = (int)(hBall.fx + (hBall.tx - hBall.fx) * t), y = (int)(hBall.fy + (hBall.ty - hBall.fy) * t - sinf(t * 3.1416f) * 4);
    r = BALL_R + (int)(u * 9);
  }
}
static void drawBall() {
  if (hBall.held == 1 || hWhere == HW_NONE || hWhere == HW_GAME) return;
  int x, y, r;
  ballAt(x, y, r);
  ballSprite(x, y, r, hBall.a);
}

// Eldeki eşya. (x, y): ön el
static void drawItem(int x, int y, int d) {
  switch (H.hold) {
    case HI_BALL: ballSprite(x + d, y - 3, BALL_R, hBall.a); break;
    case HI_SNOW: hDisc(x + d, y - 1, 2 + (H.ph & 1), H_SNOW); break;
    case HI_BLOCK: hRect((int)H.x - 5, y - 6, 10, 6, H_SNOW), hRect((int)H.x - 5, y - 1, 10, 1, H_SNOWS); break;
    case HI_BOOK: hRect(x - 4, y - 3, 4, 5, H_WHITE), hRect(x + 1, y - 3, 4, 5, H_WHITE), hRect(x, y - 3, 1, 6, C_ACC), hRect(x - 4, y + 2, 9, 1, C_ACC);
      hRect(x - 3, y - 2 + (int)(hT / 60 % 3), 2, 1, H_GREY), hRect(x + 2, y - 1, 2, 1, H_GREY);
      break;
    case HI_TEA:  // ince belli bardak
      hRect(x + d - 1, y - 3, 4, 1, H_WHITE), hRect(x + d, y - 2, 2, 2, H_RED), hRect(x + d - 1, y, 4, 1, H_RED), hRect(x + d - 2, y + 1, 6, 1, H_WHITE);
      if ((hT / 10) % 3) hRect(x + d + (int)(hT / 10 % 2), y - 6, 1, 2, H_GREY);
      break;
    case HI_SCOPE: hLine(x - 3 * d, y + 3, x + 7 * d, y - 4, 2, H_WOOD), hLine(x + 5 * d, y - 3, x + 8 * d, y - 5, 3, H_WARM), hLine(x, y + 4, x - 2 * d, ST_FLOOR, 1, H_GREY),
        hLine(x + d, y + 4, x + 4 * d, ST_FLOOR, 1, H_GREY);
      break;
    case HI_UMBRELLA:
      hLine(x + d, y + 2, x + d, y - 15, 1, H_WOOD);
      for (int j = 0; j < 5; j++) {
        int w = 11 - (4 - j) * (4 - j) / 2;
        hRect(x + d - w, y - 19 + j, 2 * w + 1, 1, (j & 1) ? HWINDS[H.wind].hatB : HWINDS[H.wind].hatA);
      }
      break;
    case HI_WHEEL: hLine(x + d, y + 3, x + d, y - 6, 1, H_WOOD), heroPinwheel(x + d, y - 8, 6, H.ga, HWINDS[H.wind].hatA, H_WHITE); break;
    case HI_MAIL: hRect(x - 4, y - 8, 10, 7, H_WHITE), hLine(x - 4, y - 8, x, y - 5, 1, H_GREY), hLine(x + 5, y - 8, x + 1, y - 5, 1, H_GREY); break;
    case HI_SWORD: hLine(x + d, y, x + 8 * d, y - 8, 1, H_WHITE), hLine(x + 2 * d, y, x + 9 * d, y - 7, 1, H_GREY), hLine(x, y - 3, x + 3 * d, y, 1, H_WARM); break;
    case HI_MAP: hRect(x - 5, y - 4, 11, 7, H_WARM), hRect(x - 2, y - 4, 1, 7, H_HAIR), hRect(x + 2, y - 4, 1, 7, H_HAIR), hRect(x - 4, y - 1, 2, 1, H_RED); break;
    case HI_LAMP: hRect(x + d - 1, y - 1, 3, 1, H_GREY), hRect(x + d - 2, y, 5, 5, H_WARM), hRect(x + d, y + 1, 1, 3, H_WHITE), hRect(x + d - 2, y + 5, 5, 1, H_GREY); break;
    case HI_STICK:  // çubukta lokum: közlendikçe kızarır
      hLine(x, y, x + 9 * d, y - 3, 1, H_WOOD), hRect(x + 9 * d - 1, y - 5, 4, 4, H.phT > 150 ? H_SKINS : H_WHITE);
      break;
    case HI_CAN: hRect(x + d - 3, y - 2, 7, 5, C_ACC), hLine(x + 4 * d, y - 1, x + 8 * d, y - 4, 1, C_ACC), hRect(x + d - 2, y - 4, 5, 1, H_GREY); break;
  }
}

static bool hSanta() { return hXmas && H.wind < HWIND_N; }
static HeroLook hLookNow() {
  HeroLook k;
  k.w = &HWINDS[H.wind], k.santa = hSanta(), k.face = H.face, k.ex = H.ex, k.ey = H.ey;
  return k;
}
static void drawTail() {
  if (!hTail.ok) return;
  const HeroWind& w = HWINDS[H.wind];
  bool santa = hSanta();
  for (int i = 1; i < HT_N; i++) {
    int r = i < 2 ? 3 : i < 4 ? 2 : 1;
    uint16_t c = santa ? H_RED : i & 1 ? w.hatA : w.hatB;
    int x0 = (int)hTail.x[i - 1], y0 = (int)hTail.y[i - 1], x1 = (int)hTail.x[i], y1 = (int)hTail.y[i];
    hDisc((x0 + x1) / 2, (y0 + y1) / 2, r, c);
    hDisc(x1, y1, r, c);
  }
  hDisc((int)hTail.x[HT_N - 1], (int)hTail.y[HT_N - 1], 2, H_WHITE);
}
static void drawHero() {
  if (hWhere == HW_NONE || H.hidden) return;
  int x = (int)H.x, y = (int)H.y;
  if (!hcHit(x - 28, y - 42, 56, 48)) return;
  if (H.gust) {  // esinti: dönen rüzgâr gülü ve arkasında çizgiler
    heroPinwheel(x, y - 4, 4, H.ga, hSanta() ? H_RED : HWINDS[H.wind].hatA, H_WHITE);
    return;
  }
  drawTail();
  HeroLook k = hLookNow();
  heroBody(x, y, H.dir, H.pose, H.poseT, k);
  int hx, hy;
  rgWorld(rgHx, rgHy, hx, hy);
  if (H.hold) drawItem(hx, hy, H.dir);
  if (H.pose == HP_GLIDE) heroPinwheel(hx, hy - 6, 6, H.ga, HWINDS[H.wind].hatA, H_WHITE);
  if (H.pose == HP_LIE && H.act) {  // dönen yıldızlar
    for (int i = 0; i < 3; i++) {
      float a = hT * 0.25f + i * 2.1f;
      hRect(x - H.dir * 14 + (int)(cosf(a) * 7), y - 14 + (int)(sinf(a) * 2.5f), 2, 2, H_WARM);
    }
  }
  if (H.emote) heroEmote(H.emote, x + H.dir * 2, y - 34 - (int)((hT / 8) & 1));
}

static void drawBits() {
  for (int i = 0; i < HBIT_N; i++) {
    const HeroBit& b = hBit[i];
    if (!b.life) continue;
    int x = (int)b.x, y = (int)b.y;
    if (b.kind == 1) hRect(x, y - 1, 1, 3, b.c), hRect(x - 1, y, 3, 1, b.c);
    else if (b.kind == 3) hRect(x, y - 4, 1, 5, b.c), hRect(x - 1, y, 2, 1, b.c), hRect(x, y - 4, 3, 1, b.c);
    else hRect(x, y, b.life > 5 ? 2 : 1, b.life > 5 ? 2 : 1, b.c);
  }
}

// Camdaki kar topu (yazıların da üstünde): merkez ve çevresindeki lekeler; alttaki lekelerden damlalar akar
static void splatSat(int i, int& x, int& y, int& r) {
  float a = i * 0.698f + hSplat.seed * 0.1f;
  int d = 12 + hHash(i, hSplat.seed) % 12;
  r = 3 + hHash(i, hSplat.seed + 9) % 5;
  x = hSplat.x + (int)(cosf(a) * d), y = hSplat.y + (int)(sinf(a) * d);
}
template <class F>
static void splatShape(F disc) {
  int x, y, r;
  disc(hSplat.x, hSplat.y, 14, H_SNOW);
  for (int i = 0; i < 9; i++) {
    splatSat(i, x, y, r);
    disc(x, y, r, H_SNOW), disc((x + hSplat.x) / 2, (y + hSplat.y) / 2, r, H_SNOW);
    disc(hSplat.x + (x - hSplat.x) * 13 / 10, hSplat.y + (y - hSplat.y) * 13 / 10, 1, H_SNOW);  // sıçrayan taneler
  }
  disc(hSplat.x + 3, hSplat.y + 4, 8, H_SNOWS), disc(hSplat.x, hSplat.y, 10, H_SNOW);
  for (int i = 0; i < 9; i++) {  // damlalar
    splatSat(i, x, y, r);
    if (y < hSplat.y || !hSplat.drip) continue;
    int n = std::min<int>(24, hSplat.drip * (2 + hHash(i, hSplat.seed) % 4) / 2);
    for (int k = 0; k <= n; k += 2) disc(x, y + k, 1, H_SNOW);
    disc(x, y + n, 2, H_SNOW);
  }
}
static void drawSplat() {
  if (hSplat.on && hcHit(hSplat.x - SPL_R, hSplat.y - SPL_R, 2 * SPL_R, 2 * SPL_R + 28)) splatShape(hDisc);
}
static void splatTft(int x, int y, int r, uint16_t c) { tft.fillCircle(x, y, r, c); }

// Konuşma balonu: boş bir yere yazılır; yazısı doluluk haritasına girdiğinden kar arkasından yağar
struct HeroSay {
  bool on;
  int16_t x, y, w, h;
  uint32_t until;
};
static HeroSay hSay_;

// Önceki karenin boyanan yerleri
struct HRect {
  int16_t x, y, w, h;
};
static HRect hPrevHero = {0, 0, 0, 0}, hPrevBall = {0, 0, 0, 0}, hPrevShot = {0, 0, 0, 0};

// ============================================================================
// Boyayıcı
// ============================================================================
// Dikdörtgeni ara bellekte kurar, dolu kareleri atlayarak basar (en çok HC_W × HC_H)
static int hPX0 = 0, hPY0 = 0, hPX1 = SCR_W, hPY1 = SCR_H;  // yalnızca bunun içine boyanır (oyunda ayrılan yer)
static uint16_t hgBg = C_BG;                                 // oradaki zemin rengi
static void heroPaint1(int x, int y, int w, int h) {
  hcX = x, hcY = y, hcW = w, hcH = h;
  sprPalBegin();
  hcFill(0, 0, w, h, sprC(hgBg));
  if (hWhere != HW_NONE && !H.hidden && hcHit((int)H.x - 28, (int)H.y - 42, 56, 48)) {  // önce kahramanın renkleri
    const HeroWind& k = HWINDS[H.wind];
    const uint16_t c[] = {H_SKIN, H_SKINS, H_EYE, H_WHITE, H_GREY, H_HAIR, H_PANT, k.jk, k.jkS, hSanta() ? H_RED : k.hatA, C_ACC};
    for (uint16_t v : c) sprC(v);
  }
  if (occBits)
    for (int i = 0; i < occLineN; i++) hRect(occLine[i].x, occLine[i].y, occLine[i].w, 1, occLine[i].c);
  if (hWhere == HW_HOME) {
    drawBands();
    drawTree();
    drawHouse();
    drawGround();
    if (hSet.kind != SE_LEAVES || H.act != A_LEAF) drawSet();
    for (int i = 0; i < HPROP_N; i++) drawProp(hProp[i]);
  }
  bool front = hBall.fly;
  if (!front) drawBall();
  drawHero();
  if (hWhere == HW_HOME && hSet.kind == SE_LEAVES && H.act == A_LEAF) drawSet();  // yığının içinde
  if (front) drawBall();
  drawFlakes();
  drawBits();
  if (hShot.t) hDisc((int)hShot.x, (int)hShot.y, 2 + hShot.t, H_SNOW);
  drawSplat();
  // bas
  uint16_t row[HC_W];
  const uint8_t* mem = hcMem();
  tft.startWrite();
  for (int j = 0; j < h; j++) {
    for (int i = 0; i < w; i++) row[i] = sprPal[hcPx(mem, i, j)];
    if (!occBits || !occHit(x, y + j, w, 1)) {
      tft.pushImage(x, y + j, w, 1, row);
      continue;
    }
    for (int i = 0; i < w;) {
      while (i < w && occAt(x + i, y + j)) i++;
      int a = i;
      while (i < w && !occAt(x + i, y + j)) i++;
      if (i > a) tft.pushImage(x + a, y + j, i - a, 1, row + a);
    }
  }
  tft.endWrite();
}
static void heroPaint(int x, int y, int w, int h) {
  if (!hcOk()) return;
  int x1 = std::min<int>(hPX1, x + w), y1 = std::min<int>(hPY1, y + h);
  x = std::max(hPX0, x), y = std::max(hPY0, y);
  for (int yy = y; yy < y1; yy += HC_H)
    for (int xx = x; xx < x1; xx += HC_W) heroPaint1(xx, yy, std::min(HC_W, x1 - xx), std::min(HC_H, y1 - yy));
}
