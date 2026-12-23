#pragma once
// Kahramanın çizimi: gövde parçaları (kafa, gövde, kol, bacak), pozlar, kıyafetler, küçük işaretler.
// Karakter bize ait: başındaki şapka bir rüzgâr tulumudur (hava alanlarındaki çizgili rüzgâr çorabı); kuyruğu
// gerçek rüzgâra göre savrulur. Elindeki rüzgâr gülüyle esintiye dönüşür. Sekiz kıyafeti rüzgâr gülünün
// sekiz yönüdür; XP ile açılır. Kahramanın da kıyafetlerin de hazır adı yoktur (adını isterse kullanıcı verir).
// Bütün parçalar elle çizilmiş küçük kareler ve oranlardır, hazır görüntü yoktur.

// --- Kıyafetler (açıldıkları seviyeye göre) ---
struct HeroWind {
  uint8_t lvl;
  uint8_t dir8;  // rüzgâr gülündeki yönü: 0 kuzey, saat yönünde
  uint16_t hatA, hatB, jk, jkS;
  const char* move;  // onunla açılan hareket
};
static const HeroWind HWINDS[] = {
    {1, 1, rgbn(92, 126, 156), rgbn(196, 202, 208), rgbn(64, 88, 114), rgbn(42, 58, 78), "koşu, zıplama, kartopu"},
    {2, 5, rgbn(172, 98, 66), rgbn(210, 194, 164), rgbn(118, 72, 56), rgbn(80, 48, 38), "çift zıplama"},
    {3, 7, rgbn(104, 92, 138), rgbn(176, 168, 196), rgbn(66, 58, 96), rgbn(44, 38, 66), "kayarak geçme"},
    {4, 0, rgbn(176, 200, 214), rgbn(98, 138, 164), rgbn(88, 118, 140), rgbn(58, 80, 98), "rüzgâr gülüyle süzülme"},
    {5, 4, rgbn(192, 154, 82), rgbn(226, 210, 166), rgbn(126, 98, 56), rgbn(86, 66, 38), "havada takla"},
    {6, 3, rgbn(98, 138, 98), rgbn(196, 208, 178), rgbn(64, 94, 68), rgbn(42, 64, 46), "rüzgâr atılımı"},
    {8, 2, rgbn(188, 108, 122), rgbn(224, 194, 194), rgbn(122, 70, 86), rgbn(82, 46, 58), "top cambazlığı"},
    {10, 6, rgbn(196, 116, 58), rgbn(116, 76, 118), rgbn(98, 62, 104), rgbn(66, 42, 72), "girdap"},
};
static const int HWIND_N = sizeof HWINDS / sizeof HWINDS[0];

// --- Renkler ---
// Ara bellek 16 renkli olduğundan tonlar paylaşılır (kahraman 12, sahneye 4 kalır)
static const uint16_t H_SKIN = rgbn(214, 172, 138), H_SKINS = rgbn(176, 130, 104), H_EYE = rgbn(28, 30, 40), H_WHITE = rgbn(214, 218, 225);
static const uint16_t H_GREY = rgbn(140, 150, 166), H_HAIR = rgbn(106, 82, 66), H_PANT = rgbn(76, 80, 92);
static const uint16_t H_BRIM = H_WHITE, H_BRIMS = H_GREY, H_BOOT = H_HAIR, H_WOOD = H_HAIR, H_SNOW = H_WHITE, H_SNOWS = H_GREY, H_DARK = H_EYE;
static const uint16_t H_ICE = rgbn(104, 136, 160), H_RED = rgbn(172, 58, 54), H_GREEN = rgbn(54, 100, 68), H_WARM = rgbn(222, 168, 84);

// --- Sahnenin çizilen bölgesi (ekran koordinatı); çizim tuvalde (os/hero.h) ---
static int hcX = 0, hcY = 0, hcW = 0, hcH = 0;
static bool hcHit(int x, int y, int w, int h) { return x < hcX + hcW && x + w > hcX && y < hcY + hcH && y + h > hcY; }
static int hcTop = 0;  // bunun üstüne çizilmez (şeridin nesneleri yazılara taşmasın)
static void hRect(int x, int y, int w, int h, uint16_t c) {
  if (y < hcTop) h -= hcTop - y, y = hcTop;
  if (w <= 0 || h <= 0 || !hcHit(x, y, w, h)) return;
  hcFill(x - hcX, y - hcY, w, h, sprC(c));
}
static void hDisc(int x, int y, int r, uint16_t c) {
  if (!hcHit(x - r, y - r, 2 * r + 1, 2 * r + 1)) return;
  if (r <= 0) return hRect(x, y, 1, 1, c);
  for (int j = -r; j <= r; j++) {
    int w = (int)sqrtf((float)(r * r + r - j * j));
    hRect(x - w, y + j, 2 * w + 1, 1, c);
  }
}
static void hLine(int x0, int y0, int x1, int y1, int t, uint16_t c) {
  int n = std::max(1, std::max(abs(x1 - x0), abs(y1 - y0)));
  for (int i = 0; i <= n; i++) hRect(x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n, t, t, c);
}
// Küçük desen: satırlar, her harf bir renk
static void hPat(int x, int y, const char* const* rows, int n, const char* keys, const uint16_t* cols, bool flip = false) {
  int w = strlen(rows[0]);
  if (!hcHit(x, y, w, n)) return;
  for (int r = 0; r < n; r++)
    for (int c = 0; c < w;) {
      char ch = rows[r][c];
      int e = c + 1;
      while (e < w && rows[r][e] == ch) e++;
      const char* k = ch == '.' ? nullptr : strchr(keys, ch);
      if (k) hRect(flip ? x + w - e : x + c, y + r, e - c, 1, cols[k - keys]);
      c = e;
    }
}

// --- Gövde koordinatları: x öne (sağa) doğru, y zeminde 0, yukarısı eksi. Yön, dönme ve büyütme burada ---
struct HeroRig {
  int x, y;
  int8_t dir;
  uint8_t rot;  // çeyrek dönüş (takla, yere düşme)
  uint8_t k;    // büyütme; >1: doğrudan ekrana (kimlik kartı)
  int fl;       // zemin satırı: altına çizilmez (yatarken kollar)
};
static HeroRig rg;
static const int H_PIV = 11;  // dönme merkezi: yerden yükseklik
static void rp(int x, int y, int w, int h, uint16_t c) {
  if (w <= 0 || h <= 0) return;
  int nx = x, ny = y, nw = w, nh = h, yy = y + H_PIV;
  switch (rg.rot & 3) {
    case 1: nx = -(yy + h), ny = x - H_PIV, nw = h, nh = w; break;
    case 2: nx = -(x + w), ny = -(yy + h) - H_PIV; break;
    case 3: nx = yy, ny = -(x + w) - H_PIV, nw = h, nh = w; break;
  }
  if (rg.dir < 0) nx = -(nx + nw) + 1;
  if (rg.k > 1) tft.fillRect(rg.x + nx * rg.k, rg.y + ny * rg.k, nw * rg.k, nh * rg.k, c);
  else hRect(rg.x + nx, rg.y + ny, nw, std::min(nh, rg.fl - rg.y - ny), c);
}
static void rLine(int x0, int y0, int x1, int y1, uint16_t c) {
  int n = std::max(1, std::max(abs(x1 - x0), abs(y1 - y0)));
  for (int i = 0; i <= n; i++) rp(x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n, 2, 2, c);
}

// --- Pozlar ---
enum HeroPose : uint8_t {
  HP_STAND, HP_WALK, HP_RUN, HP_JUMP, HP_FALL, HP_FLIP, HP_SLIDE, HP_SIT, HP_CROUCH, HP_WINDUP, HP_THROW, HP_HOLD, HP_CHEER,
  HP_DANCE, HP_LIE, HP_GLIDE, HP_WAVE, HP_PUSH, HP_LOOKUP, HP_READ, HP_DRINK, HP_SHIVER, HP_DANGLE, HP_ANGEL, HP_CARRY, HP_STRETCH,
  HP_SCOPE, HP_UMBRELLA, HP_SWORD, HP_CLAP, HP_FACEPALM, HP_SLEEP,
  HP_STEP, HP_POINT, HP_PUMP, HP_ROCK, HP_NOD, HP_SWING, HP_SHOOT  // ilk beşi müziğin vuruşuyla (t: 16 = bir vuruş)
};
static const int HP_N = HP_SHOOT + 1;
enum HeroFace : uint8_t { HF_OPEN, HF_BLINK, HF_HAPPY, HF_SLEEP, HF_HURT, HF_WOW, HF_ANGRY, HF_GLASS };

struct HeroPoseP {
  int8_t by, lean, hx, hy;             // gövde aşağı/yukarı, eğim, kafa
  int8_t f1x, f1y, f2x, f2y;           // ayaklar (1 arkadaki)
  int8_t h1x, h1y, h2x, h2y;           // eller (omuza göre)
  uint8_t rot;
  int8_t drop;                         // dönünce yere oturması için
};

static HeroPoseP heroPoseOf(uint8_t pose, uint32_t t) {  // t: pozun kaçıncı karesi (33 ms)
  HeroPoseP p;
  memset(&p, 0, sizeof p);
  p.f1x = -3, p.f2x = 2;
  p.h1x = -3, p.h1y = 5, p.h2x = 2, p.h2y = 5;
  auto osc = [&](float per, float amp, float ph) { return (int)lroundf(sinf((t / per + ph) * 6.2832f) * amp); };
  switch (pose) {
    case HP_STAND:
      p.by = (t / 16) & 1;  // nefes
      break;
    case HP_WALK: {
      float a = t / 14.f * 6.2832f;
      p.f1x = lroundf(sinf(a) * 3.4f) - 1, p.f1y = -(int)lroundf(std::max(0.f, cosf(a)) * 1.6f);
      p.f2x = lroundf(-sinf(a) * 3.4f), p.f2y = -(int)lroundf(std::max(0.f, -cosf(a)) * 1.6f);
      p.h1x = -(int)lroundf(sinf(a) * 3) - 2, p.h2x = lroundf(sinf(a) * 3) + 1;
      p.by = fabsf(sinf(a)) > 0.8f ? 1 : 0;
      break;
    }
    case HP_RUN: {
      float a = t / 9.f * 6.2832f;
      p.lean = 1, p.hx = 1;
      p.f1x = lroundf(sinf(a) * 5.4f) - 1, p.f1y = -(int)lroundf(std::max(0.f, cosf(a)) * 3.2f);
      p.f2x = lroundf(-sinf(a) * 5.4f), p.f2y = -(int)lroundf(std::max(0.f, -cosf(a)) * 3.2f);
      p.h1x = -(int)lroundf(sinf(a) * 5) - 1, p.h1y = 3, p.h2x = lroundf(sinf(a) * 5) + 1, p.h2y = 3;
      p.by = -(int)lroundf(fabsf(cosf(a)) * 1.2f);
      break;
    }
    case HP_JUMP:
      p.f1x = -4, p.f1y = -2, p.f2x = 3, p.f2y = -3;
      p.h1x = -5, p.h1y = 1, p.h2x = 4, p.h2y = -4;
      break;
    case HP_FALL:
      p.f1x = -4, p.f1y = -1, p.f2x = 3, p.f2y = 0;
      p.h1x = -5, p.h1y = -3 + (int)(t / 2 % 2), p.h2x = 4, p.h2y = -3 + (int)(t / 2 % 2);
      break;
    case HP_FLIP:
      p.f1x = -2, p.f1y = -3, p.f2x = 2, p.f2y = -4;
      p.h1x = -2, p.h1y = 5, p.h2x = 4, p.h2y = 4, p.by = 1;
      p.rot = (t / 2) & 3;
      break;
    case HP_SLIDE:
      p.rot = 3, p.drop = 5;  // sırt üstü, ayaklar önde
      p.f1x = -2, p.f2x = 3, p.f2y = -1;
      p.h1x = -4, p.h1y = 2, p.h2x = 3, p.h2y = 5;
      break;
    case HP_SIT:
      p.by = 4;
      p.f1x = 4, p.f2x = 6, p.f1y = 0, p.f2y = -(int)((t / 20) & 1);
      p.h1x = -4, p.h1y = 5, p.h2x = 4, p.h2y = 4;
      break;
    case HP_CROUCH:
      p.by = 3, p.hx = 2, p.hy = 1;
      p.f1x = -3, p.f2x = 3;
      p.h1x = 3, p.h1y = 5 - (int)((t / 6) & 1), p.h2x = 6, p.h2y = 5 - (int)((t / 6 + 1) & 1);
      break;
    case HP_WINDUP:
      p.lean = -1, p.hx = -1;
      p.f1x = -4, p.f2x = 3, p.f2y = -2;
      p.h1x = -6, p.h1y = -5, p.h2x = 5, p.h2y = 0;
      break;
    case HP_THROW:
      p.lean = 1, p.hx = 2;
      p.f1x = -5, p.f2x = 4;
      p.h1x = 7, p.h1y = 1, p.h2x = -4, p.h2y = 3;
      break;
    case HP_HOLD:
      p.h1x = 4, p.h1y = 2, p.h2x = 5, p.h2y = 1, p.by = (t / 16) & 1;
      break;
    case HP_CHEER: {
      int j = (t / 5) & 1;
      p.h1x = -5, p.h1y = -6 + j, p.h2x = 5, p.h2y = -7 + j * 2, p.by = -j, p.f1y = -j, p.f2y = -j;
      break;
    }
    case HP_DANCE: {
      int s = osc(14, 2.4f, 0);
      p.lean = s > 0 ? 1 : s < 0 ? -1 : 0, p.hx = s, p.by = ((t / 7) & 1);
      p.f1x = -3 + (s > 0 ? -1 : 0), p.f2x = 2 + (s < 0 ? 1 : 0), p.f1y = s > 0 ? 0 : -1, p.f2y = s > 0 ? -1 : 0;
      p.h1x = -4, p.h1y = s > 0 ? -5 : 2, p.h2x = 4, p.h2y = s > 0 ? 2 : -5;
      break;
    }
    case HP_LIE:
      p.rot = 3, p.drop = 5;
      p.h1x = -4, p.h1y = 0, p.h2x = 4, p.h2y = 1;
      break;
    case HP_GLIDE:
      p.f1x = -4 + osc(18, 1, 0), p.f1y = -1, p.f2x = 1 + osc(18, 1, 0.1f), p.f2y = -2;
      p.h1x = 1, p.h1y = -10, p.h2x = 2, p.h2y = -10;
      break;
    case HP_WAVE:
      p.h2x = 5 + osc(8, 1.6f, 0), p.h2y = -7, p.by = (t / 16) & 1;
      break;
    case HP_PUSH:
      p = heroPoseOf(HP_WALK, t);
      p.lean = 1, p.hx = 1, p.h1x = 5, p.h1y = 2, p.h2x = 6, p.h2y = 1;
      break;
    case HP_LOOKUP:
      p.hy = -1, p.hx = -1, p.h1x = -3, p.h2x = 2, p.by = (t / 16) & 1;
      break;
    case HP_READ:
      p.by = 4, p.f1x = 5, p.f2x = 7, p.h1x = 5, p.h1y = 2, p.h2x = 6, p.h2y = 2, p.hy = (t / 40) % 5 == 4 ? 1 : 0;
      break;
    case HP_DRINK: {
      int k = (t / 30) % 3;
      p.by = 4, p.f1x = 4, p.f2x = 6, p.h2x = k ? 4 : 5, p.h2y = k == 1 ? -2 : 3, p.h1x = -3, p.h1y = 5;
      break;
    }
    case HP_SHIVER:
      p.lean = (t / 2) & 1, p.hx = (t / 2) & 1, p.h1x = 1, p.h1y = 2, p.h2x = 0, p.h2y = 3, p.by = 1;
      break;
    case HP_DANGLE: {
      int s = osc(12, 1.8f, 0);
      p.f1x = -3 + s, p.f1y = 1, p.f2x = 2 + s, p.f2y = 1, p.h1x = -5, p.h1y = -4 + (int)((t / 4) & 1), p.h2x = 5, p.h2y = -4 - (int)((t / 4) & 1);
      break;
    }
    case HP_ANGEL: {
      int s = (t / 8) & 1;
      p.rot = 3, p.drop = 5;
      p.h1x = -6, p.h1y = s ? 4 : -5, p.h2x = 6, p.h2y = s ? 4 : -5, p.f1x = s ? -5 : -3, p.f2x = s ? 4 : 2;
      break;
    }
    case HP_CARRY:
      p = heroPoseOf(HP_WALK, t);
      p.h1x = -2, p.h1y = -11, p.h2x = 3, p.h2y = -11;
      break;
    case HP_STRETCH: {
      int k = (t / 24) & 1;
      p.h1x = k ? -6 : -3, p.h1y = k ? -4 : -9, p.h2x = k ? 6 : 3, p.h2y = k ? -4 : -9, p.hy = k ? 0 : -1;
      break;
    }
    case HP_SCOPE:
      p.h1x = 4, p.h1y = -2, p.h2x = 8, p.h2y = -4, p.hx = -1;
      break;
    case HP_UMBRELLA:
      p.h2x = 4, p.h2y = -3, p.by = (t / 16) & 1;
      break;
    case HP_SWORD: {
      static const int8_t SX[4] = {-4, 3, 7, 5}, SY[4] = {-7, -8, -1, 4};
      int k = std::min<uint32_t>(3, (t / 3) % 7);
      p.h2x = SX[k], p.h2y = SY[k], p.h1x = -4, p.h1y = 3, p.lean = k > 1 ? 1 : 0, p.f1x = -5, p.f2x = 4;
      break;
    }
    case HP_CLAP: {
      int k = (t / 4) & 1;
      p.h1x = k ? 2 : 0, p.h1y = 0, p.h2x = k ? 4 : 7, p.h2y = 0, p.by = k;
      break;
    }
    case HP_FACEPALM:
      p.h2x = 2, p.h2y = -4, p.hy = 1, p.hx = 1;
      break;
    case HP_SLEEP:
      p.by = 4, p.f1x = 4, p.f2x = 6, p.hy = 1 + (int)((t / 30) & 1), p.hx = 1;
      break;
    // --- Vuruşla: vuruşun başında çöker, ortasında doğrulur ---
    case HP_STEP: {  // yana adım
      int k = (t >> 4) & 1 ? 1 : -1, d = (t & 15) < 6;
      p.lean = k, p.hx = k * (d ? 2 : 1), p.by = d;
      p.f1x = k < 0 ? -5 : -1, p.f2x = k < 0 ? 0 : 4, p.f1y = k > 0 && !d ? -1 : 0, p.f2y = k < 0 && !d ? -1 : 0;
      p.h1x = k < 0 ? -5 : -1, p.h1y = 2 + d, p.h2x = k < 0 ? 1 : 5, p.h2y = 2 + d;
      break;
    }
    case HP_POINT: {  // bir vuruşta kol göğe, ötekinde belin yanına
      int k = (t >> 4) & 1, d = (t & 15) < 5;
      p.by = d, p.lean = k ? 0 : 1, p.f1x = -5, p.f2x = 3, p.f2y = k ? 0 : -d;
      p.h2x = k ? -2 : 7, p.h2y = k ? 4 : -8 + d, p.h1x = -5, p.h1y = 3, p.hx = k ? -1 : 1, p.hy = k ? 0 : -1;
      break;
    }
    case HP_PUMP: {  // eller havada, dizler sırayla
      int k = (t >> 4) & 1, d = (t & 15) < 6;
      p.by = d ? 1 : -1, p.h1x = -5, p.h1y = d ? -3 : -8, p.h2x = 5, p.h2y = d ? -3 : -8;
      p.f1y = k && !d ? -3 : 0, p.f2y = !k && !d ? -3 : 0, p.hx = k ? 1 : -1;
      break;
    }
    case HP_ROCK: {  // hayali gitar, kafa sallar
      int d = (t & 15) < 7;
      p.lean = d, p.hx = d ? 3 : 0, p.hy = d ? 2 : -1, p.f1x = -5, p.f2x = 4, p.by = 1;
      p.h1x = 4, p.h1y = 4 + ((t >> 2) & 1) * 2, p.h2x = 7, p.h2y = -1;
      break;
    }
    case HP_NOD:  // kitabını okurken başıyla ritim tutar
      p = heroPoseOf(HP_READ, 0);
      p.hy = (t & 15) < 6 ? 1 : 0, p.f2y = (t & 15) < 5 ? 0 : -1;
      break;
    case HP_SWING:  // salıncakta: eller iplerde (t: 0 geride … 4 önde)
      p.by = 3, p.h1x = -2, p.h1y = -5, p.h2x = 1, p.h2y = -5, p.f1x = (int)t, p.f2x = (int)t + 3, p.f1y = -2, p.f2y = -2 - (t > 2);
      p.lean = t > 2 ? -1 : 0, p.hx = t > 2 ? -1 : 1;
      break;
    case HP_SHOOT:  // basket atışı: çömelir, sıçrar, bileği kırar
      p.by = t < 6 ? 2 : -1, p.h1x = t < 6 ? 3 : 4, p.h1y = t < 6 ? 0 : -8, p.h2x = t < 6 ? 4 : 6, p.h2y = t < 6 ? 0 : t < 9 ? -10 : -8;
      p.hy = t < 6 ? 0 : -1;
      break;
  }
  return p;
}

// Kafa: yüz, saç, şapkanın bandı (13×11; ayakta çenesi y = -11)
static const char* const H_HEAD[] = {
    "...HHHHHHH...",
    "..HHHHHHHHH..",
    ".HhhhhhhhhhH.",
    "BBBBBBBBBBBBB",
    "bBBBBBBBBBBBb",
    ".RRSSSSSSSSS.",
    ".RSSSSSSSSSS.",
    ".sSSSSSSSSSS.",
    ".sSSSSSSSSSS.",
    "..sSSSSSSSS..",
    "...ssSSSSs...",
};
static const int H_HEAD_N = 11;

struct HeroLook {  // o anki görünüş
  const HeroWind* w;
  bool santa;     // yılbaşı şapkası
  uint8_t face;
  int8_t ex, ey;  // bakış
};

// Uçlar: ellerin ve başın gövde koordinatındaki yeri (taşınan şeyler ve şapka kuyruğu için)
static int rgHx, rgHy, rgTx, rgTy;  // ön el, şapkanın arkası

static void heroHead(int x, int y, const HeroLook& k) {  // x: orta, y: çene
  uint16_t hatA = k.santa ? H_RED : k.w->hatA, hatB = k.santa ? H_RED : k.w->hatB;
  int top = y - H_HEAD_N, left = x - 6;
  for (int r = 0; r < H_HEAD_N; r++)
    for (int c = 0; c < 13;) {
      char ch = H_HEAD[r][c];
      int e = c + 1;
      while (e < 13 && H_HEAD[r][e] == ch) e++;
      uint16_t col = 0;
      switch (ch) {
        case 'H': col = hatA; break;
        case 'h': col = hatB; break;
        case 'B': col = H_BRIM; break;
        case 'b': col = H_BRIMS; break;
        case 'R': col = H_HAIR; break;
        case 'S': col = H_SKIN; break;
        case 's': col = H_SKINS; break;
      }
      if (ch != '.') rp(left + c, top + r, e - c, 1, col);
      c = e;
    }
  int ex = left + 5 + k.ex, ey = top + 5 + k.ey;  // gözler
  switch (k.face) {
    case HF_BLINK:
    case HF_SLEEP:
      rp(ex, ey + 2, 2, 1, H_SKINS), rp(ex + 4, ey + 2, 2, 1, H_SKINS);
      break;
    case HF_HAPPY:
      rp(ex - 1, ey + 2, 1, 1, H_EYE), rp(ex, ey + 1, 2, 1, H_EYE), rp(ex + 2, ey + 2, 1, 1, H_EYE);
      rp(ex + 3, ey + 2, 1, 1, H_EYE), rp(ex + 4, ey + 1, 2, 1, H_EYE), rp(ex + 6, ey + 2, 1, 1, H_EYE);
      rp(ex + 1, ey + 4, 3, 1, H_EYE);
      break;
    case HF_HURT:
      rp(ex, ey, 1, 1, H_EYE), rp(ex + 1, ey + 1, 1, 1, H_EYE), rp(ex, ey + 2, 1, 1, H_EYE);
      rp(ex + 5, ey, 1, 1, H_EYE), rp(ex + 4, ey + 1, 1, 1, H_EYE), rp(ex + 5, ey + 2, 1, 1, H_EYE);
      rp(ex + 2, ey + 4, 2, 1, H_EYE);
      break;
    case HF_WOW:
      rp(ex, ey, 2, 3, H_EYE), rp(ex + 4, ey, 2, 3, H_EYE), rp(ex, ey, 1, 1, H_WHITE), rp(ex + 4, ey, 1, 1, H_WHITE);
      rp(ex + 2, ey + 4, 2, 2, H_EYE);
      break;
    case HF_ANGRY:
      rp(ex, ey + 1, 2, 2, H_EYE), rp(ex + 4, ey + 1, 2, 2, H_EYE), rp(ex - 1, ey, 2, 1, H_HAIR), rp(ex + 5, ey, 2, 1, H_HAIR);
      rp(ex + 1, ey + 4, 3, 1, H_SKINS);
      break;
    default:
      rp(ex, ey, 2, 3, H_EYE), rp(ex + 4, ey, 2, 3, H_EYE), rp(ex, ey, 1, 1, H_WHITE), rp(ex + 4, ey, 1, 1, H_WHITE);
      rp(ex + 2, ey + 4, 2, 1, H_SKINS);
      if (k.face == HF_GLASS) {
        rp(ex - 1, ey - 1, 4, 1, H_HAIR), rp(ex + 3, ey - 1, 4, 1, H_HAIR), rp(ex - 1, ey + 3, 4, 1, H_HAIR), rp(ex + 3, ey + 3, 4, 1, H_HAIR);
        rp(ex + 2, ey, 1, 3, H_HAIR), rp(ex + 6, ey, 1, 3, H_HAIR), rp(ex - 2, ey, 1, 1, H_HAIR);
      }
      break;
  }
  rp(left + 3, top + 8, 1, 1, H_SKINS), rp(left + 11, top + 8, 1, 1, H_SKINS);
}

// Bütün gövde. Eller: rgHx/rgHy, şapka kuyruğunun başladığı yer: rgTx/rgTy (gövde koordinatı)
static void heroBody(int x, int y, int8_t dir, uint8_t pose, uint32_t t, const HeroLook& k, int scale = 1) {
  HeroPoseP p = heroPoseOf(pose, t);
  rg.x = x, rg.y = y + p.drop * scale, rg.dir = dir, rg.rot = p.rot, rg.k = scale, rg.fl = y;
  const HeroWind& w = *k.w;
  int hip = -5 + p.by, sh = -10 + p.by, L = p.lean;
  // arkadaki kol ve bacak
  rLine(-3 + L, sh, -3 + L + p.h1x, sh + p.h1y, w.jkS);
  rp(-4 + L + p.h1x, sh + p.h1y, 3, 3, H_BRIMS);
  rLine(-3, hip, p.f1x, -3 + p.f1y, w.jkS);
  rp(p.f1x - 1, -2 + p.f1y, 4, 2, H_BOOT);
  // gövde
  rp(-3 + L, sh - 1, 7, 7, w.jk);
  rp(-4 + L, sh, 1, 5, w.jkS), rp(3 + L, sh, 1, 5, w.jk);
  rp(-3 + L, sh + 5, 7, 1, w.jkS);
  rp(1 + L, sh + 1, 1, 3, k.santa ? H_WHITE : w.hatB), rp(L, sh + 2, 3, 1, k.santa ? H_WHITE : w.hatB);  // göğsünde dört uçlu rüzgâr gülü
  // öndeki bacak
  rLine(1, hip, p.f2x, -3 + p.f2y, H_PANT);
  rp(p.f2x - 1, -2 + p.f2y, 4, 2, H_BOOT);
  heroHead(L + p.hx, sh - 1 + p.hy, k);
  // öndeki kol
  rLine(2 + L, sh, 2 + L + p.h2x, sh + p.h2y, w.jk);
  rgHx = 2 + L + p.h2x, rgHy = sh + p.h2y;
  rp(rgHx - 1, rgHy, 3, 3, H_BRIM);
  rgTx = L + p.hx - 3, rgTy = sh - 1 + p.hy - H_HEAD_N;
}
// Gövde koordinatından ekrana (yön ve dönmeyle)
static void rgWorld(int x, int y, int& wx, int& wy) {
  int nx = x, ny = y, yy = y + H_PIV;
  switch (rg.rot & 3) {
    case 1: nx = -yy, ny = x - H_PIV; break;
    case 2: nx = -x, ny = -yy - H_PIV; break;
    case 3: nx = yy, ny = -x - H_PIV; break;
  }
  wx = rg.x + (rg.dir < 0 ? -nx : nx) * rg.k, wy = rg.y + ny * rg.k;
}

// Rüzgâr gülü (fırıldak): dört kanat, a: açı
static void heroPinwheel(int cx, int cy, int r, float a, uint16_t c1, uint16_t c2) {
  for (int k = 0; k < 4; k++) {
    float b = a + k * 1.5708f;
    int tx = cx + lroundf(cosf(b) * r), ty = cy + lroundf(sinf(b) * r);
    int mx = cx + lroundf(cosf(b + 0.7f) * r * 0.62f), my = cy + lroundf(sinf(b + 0.7f) * r * 0.62f);
    uint16_t c = k & 1 ? c2 : c1;
    hLine(cx, cy, tx, ty, 1, c);
    hLine(cx, cy, mx, my, 1, c);
    hLine(mx, my, tx, ty, 1, c);
  }
  hRect(cx, cy, 1, 1, H_WHITE);
}

// --- Küçük işaretler (başın üstünde) ---
enum HeroEmote : uint8_t { HE_NONE, HE_BANG, HE_ASK, HE_HEART, HE_STAR, HE_NOTE, HE_Z, HE_SWEAT, HE_MAIL, HE_ANGRY, HE_IDEA };
static const char* const EM_PAT[][7] = {
    {".......", ".......", ".......", ".......", ".......", ".......", "......."},
    {"..WW...", "..WW...", "..WW...", "..WW...", ".......", "..WW...", "..WW..."},
    {".WWWW..", "WW..WW.", "....WW.", "...WW..", "..WW...", ".......", "..WW..."},
    {".RR.RR.", "RWRRRRR", "RRRRRRR", "RRRRRRR", ".RRRRR.", "..RRR..", "...R..."},
    {"...Y...", "...Y...", ".YYYYY.", "YYYYYYY", ".YYYYY.", "...Y...", "...Y..."},
    {"..AAAAA", "..A...A", "..A...A", "..A...A", ".AA..AA", "AAA.AAA", ".A...A."},
    {"WWWW...", "...W...", "..W....", ".W.WWW.", "WWWWW..", "...W...", "..WWW.."},
    {"..B....", "..B....", ".BBB...", ".BBB...", "BWBBB..", "BBBBB..", ".BBB..."},
    {"WWWWWWW", "WbWWWbW", "WWbWbWW", "WWWbWWW", "WWWWWWW", "WWWWWWW", "......."},
    {".R...R.", ".RR.RR.", "RR...RR", ".......", "RR...RR", ".RR.RR.", ".R...R."},
    {"..YYY..", ".YYYYY.", ".YWYYY.", ".YYYYY.", "..YYY..", "..bbb..", "..bbb.."},
};
static void heroEmote(uint8_t e, int x, int y) {
  if (!e) return;
  const uint16_t cols[] = {H_WHITE, H_RED, H_WARM, C_ACC, H_ICE, H_BRIMS};
  hPat(x - 3, y, EM_PAT[e], 7, "WRYABb", cols);
}
