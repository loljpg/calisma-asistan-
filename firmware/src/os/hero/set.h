#pragma once
// Mevsimin nesnesi: şeridin sağ yanında duran, saatte bir değişen, dokunulan ve topla oynanan büyük eşya.
//   kış      kardan adam, salıncak, pota        akşam (17:00'den sonra saat başı değişerek) kamp ateşi
//   ilkbahar çiçekler, salıncak, pota           19:00'dan sonra kamp ateşi
//   yaz      pota, salıncak, günebakanlar       19:00'dan sonra kamp ateşi
//   sonbahar yaprak yığını, pota, salıncak      17:00'den sonra kamp ateşi
// Kahraman kendi kurar, kendi kullanır (os/hero/setlife.h). Burada durumu ve çizimi vardır.

static const int SET_X = 288, SET_GROW = 24;
enum HeroSetKind : uint8_t { SE_NONE, SE_SNOWMAN, SE_FIRE, SE_HOOP, SE_SWING, SE_LEAVES, SE_FLOWERS, SE_N };
struct HeroSet {
  uint8_t kind, grow;  // grow: 0..SET_GROW, kurulma oranı
  bool leave, open;    // toplanıyor; açılıştaki ilk nesne kuruldu
  uint8_t lvl;         // ateşin odunu, yığının ve çiçeklerin boyu (0..8)
  uint8_t jig;         // sarsıntı: dokununca, top değince (kare sayar)
  uint8_t taps, score;
  float a, w;          // salıncağın açısı, hızı
  uint32_t at, tapAt, scoreAt;  // kare
};
static HeroSet hSet;
static int8_t hSetForce = -1;  // sınama: hangi nesne (-1: saate göre)
static bool hSetUp(uint8_t kind) { return hSet.kind == kind && !hSet.leave && hSet.grow >= SET_GROW; }
static int hEdgeR() { return hSet.kind ? SET_X - 30 : 298; }  // parkurun, kızağın sağ ucu

static const int SW_L = 23, HOOP_X = SET_X + 6, HOOP_Y = ST_FLOOR - 21;  // salıncağın ipi; çemberin ortası
static void swingSeat(int& x, int& y) { x = SET_X - 2 + (int)lroundf(sinf(hSet.a) * SW_L), y = ST_FLOOR - 31 + (int)lroundf(cosf(hSet.a) * SW_L); }
static uint16_t leafCol(int i) { return i % 4 == 0 ? H_RED : i % 4 == 1 ? H_HAIR : i % 4 == 2 ? H_WARM : HWINDS[1].hatA; }
static uint16_t flowerCol(int i) { return i % 3 == 0 ? H_RED : i % 3 == 1 ? HWINDS[6].hatB : H_WARM; }

static void drawSet() {
  const HeroSet& s = hSet;
  if (!s.kind || !hcHit(SET_X - 34, ST_Y, 66, ST_H)) return;
  hcTop = ST_Y;
  const float k = s.grow / (float)SET_GROW;
  const int x = SET_X, sh = s.jig ? ((s.jig >> 1) & 1 ? 1 : -1) : 0;
  const int y = ST_FLOOR + (int)((1 - k) * 35);  // yerden çıkar
  switch (s.kind) {
    case SE_SNOWMAN: {  // üç top: kurulurken üst üste biner
      const int f = ST_FLOOR, st = s.grow / 8;
      if (st > 0) hDisc(x, f - 5, 6, H_SNOW), hRect(x + 3, f - 8, 2, 6, H_SNOWS);
      if (st > 1) hDisc(x + sh, f - 14, 4, H_SNOW), hRect(x + 2 + sh, f - 16, 1, 4, H_SNOWS);
      if (st > 2) {
        int hx = x + sh * 2, hy = f - 21, hop = s.jig > 10 ? (s.jig - 10) / 2 : 0;  // sarsılınca şapkası hoplar
        hDisc(hx, hy, 3, H_SNOW);
        hRect(hx - 2, hy - 1, 1, 1, H_EYE), hRect(hx, hy - 1, 1, 1, H_EYE), hRect(hx - 4, hy, 4, 1, H_WARM);
        hRect(hx - 3, hy - 3 - hop, 7, 1, HWINDS[H.wind].jkS), hRect(hx - 2, hy - 6 - hop, 5, 3, HWINDS[H.wind].hatA);
        hLine(x - 4 + sh, f - 15, x - 9 + sh, f - 18 - (s.jig ? 3 : 0), 1, H_WOOD), hLine(x + 4 + sh, f - 15, x + 9 + sh, f - 19 - (s.jig ? 3 : 0), 1, H_WOOD);
        hRect(x - 1 + sh, f - 14, 1, 1, H_EYE), hRect(x - 1 + sh, f - 11, 1, 1, H_EYE);
      }
      break;
    }
    case SE_FIRE: {  // taşlar, odunlar, sütun sütun alev; müzikte basla kabarır
      hRect(x - 31, ST_FLOOR - (int)(4 * k), 13, 4, H_WOOD), hRect(x - 19, ST_FLOOR - (int)(3 * k), 1, 2, H_SKINS);  // oturulan kütük
      for (int i = 0; i < 4; i++) hRect(x - 11 + i * 6, ST_FLOOR - 2, 4, 2, i & 1 ? H_PANT : H_GREY);
      hLine(x - 7, ST_FLOOR - 3, x + 5, ST_FLOOR - 6, 2, H_WOOD), hLine(x + 6, ST_FLOOR - 3, x - 6, ST_FLOOR - 6, 2, H_WOOD);
      if (k < 0.5f) break;
      float big = 5 + s.lvl * 1.5f + s.jig * 0.4f;
      if (hMus.on && hMus.band) big += (hMus.band[1] + hMus.band[3]) * 4;
      big *= (k - 0.5f) * 2;
      for (int i = -3; i <= 3; i++) {
        int n = (int)(big * (1.f - abs(i) * 0.24f) * (0.72f + (hHash(hT / 3, i + 9) & 63) / 160.f));
        int bx = x + i * 2, by = ST_FLOOR - 3, lean = (int)(hWind * 2);
        if (n < 1) continue;
        hRect(bx, by - n, 2, n, H_RED);
        hRect(bx + (lean && n > 8 ? lean : 0), by - n - 2, 1, 2, H_RED);
        if (abs(i) < 3) hRect(bx, by - n * 2 / 3, 2, n * 2 / 3, H_WARM);
        if (abs(i) < 2) hRect(bx, by - n / 3, 2, n / 3, H_WHITE);
      }
      break;
    }
    case SE_HOOP: {
      hRect(x + 19, y - 34, 2, 34, H_GREY), hRect(x + 16, y - 27, 3, 2, H_GREY);
      hRect(x + 14, y - 34, 2, 17, H_WHITE), hRect(x + 14, y - 27, 2, 5, H_RED);
      if (hSeason == HS_WINTER) hRect(x + 12, y - 34, 9, 2, H_SNOW);
      int ry = y - 21 + (s.jig > 4 ? 1 : 0), sw = s.jig ? sh : 0;
      hRect(x - 2, ry, 16, 2, H_RED);
      for (int i = 0; i < 4; i++) hLine(x - 1 + i * 4, ry + 2, x + 1 + i * 3 + sw, ry + 8 + (s.jig > 8 ? 2 : 0), 1, H_GREY);
      hRect(x + sw, ry + 5, 11, 1, H_GREY);
      break;
    }
    case SE_SWING: {  // ağacın dalında salıncak; yaprağı mevsime göre
      uint16_t c = hSeason == HS_WINTER ? H_SNOW : hSeason == HS_SPRING ? HWINDS[6].hatB : hSeason == HS_SUMMER ? H_GREEN : H_WARM;
      hRect(x + 22, y - 34, 4, 34, H_WOOD), hRect(x + 21, y - 2, 6, 2, H_WOOD), hRect(x - 8, y - 33, 32, 2, H_WOOD);
      if (hSeason == HS_WINTER) hRect(x - 8, y - 34, 32, 1, c), hRect(x + 25, y - 34, 1, 20, c);
      else hDisc(x + 27, y - 31, 5, c), hDisc(x + 17, y - 35, 5, c), hDisc(x + 6, y - 36, 4, c), hDisc(x - 6, y - 36, 4, c);
      int sx, sy;
      swingSeat(sx, sy);
      sy += y - ST_FLOOR;
      hLine(x - 2, y - 31, sx, sy, 1, H_GREY);
      hRect(sx - 5, sy, 11, 2, H_HAIR);
      break;
    }
    case SE_LEAVES: {  // tepecik: satır satır, renkleri karışık
      int n = (int)((3 + s.lvl) * k);
      for (int j = 0; j < n; j++) {
        int w = 15 * (n - j) / n + 2;
        for (int i = -w; i < w; i += 3) hRect(x + i + sh, ST_FLOOR - 1 - j, 3, 1, leafCol(hHash(i + 40, j)));
      }
      break;
    }
    case SE_FLOWERS:
      for (int i = 0; i < 5; i++) {
        bool sun = hSeason == HS_SUMMER;  // yazın günebakan
        int n = (int)((4 + s.lvl * (sun ? 2.2f : 1.5f) - (hHash(i, 3) & 3)) * k), bx = x - 14 + i * 7;
        int sw = (int)lroundf(sinf(hT * 0.06f + i) * (0.6f + fabsf(hWind)) + hWind) + (s.jig ? sh : 0);
        if (n < 2) continue;
        hLine(bx, ST_FLOOR - 1, bx + sw, ST_FLOOR - n, 1, H_GREEN);
        hRect(bx - 2 + (i & 1) * 3, ST_FLOOR - n / 2, 2, 1, H_GREEN);
        int r = s.lvl > 5 ? 2 : 1;
        hDisc(bx + sw, ST_FLOOR - n - r, r, sun ? H_WARM : flowerCol(i));
        hRect(bx + sw, ST_FLOOR - n - r, 1, 1, sun ? H_HAIR : H_WHITE);
      }
      if (s.grow >= SET_GROW) {  // kelebek
        int bx = x + (int)(sinf(hT * 0.031f) * 20), by = ST_FLOOR - 20 + (int)(sinf(hT * 0.083f) * 7), f = (hT / 4) & 1;
        hRect(bx - 1 - f, by - f, 2, 2, C_ACC), hRect(bx + 1, by - f, 1 + f, 2, C_ACC), hRect(bx, by, 1, 2, H_HAIR);
      }
      break;
  }
  hcTop = 0;
}
