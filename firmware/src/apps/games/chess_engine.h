#pragma once
// Satranç motoru ve kuralları. Satranç: DAXEN'e karşı. Bütün kurallar (rok, geçerken alma, terfi, şah, mat, pat, üç kez tekrar,
// 50 hamle, yetersiz taş). Motor: derinleşen alfa-beta (PVS), konum belleği (karma tablosu), boş
// hamle, geç hamle kısaltması, öldürücü ve geçmiş hamle sıralaması, taş alma devamı; değerlendirme
// oyun ortası / oyun sonu ayrı (taş, konum, piyon yapısı, hareketlilik, şah güvenliği). Dört seviye;
// İmkansız'da sen düşünürken de araştırır (tahmin). Analiz: ipucu ve oyunun hamle hamle incelemesi.
// Motor yalnız: millis, rnd, memAsk, Proc (os/kernel.h) kullanır; arayüz chess.h

// ---------------------------------------------------------------------------
// Konum ve kurallar
// ---------------------------------------------------------------------------
enum { CP_P = 1, CP_N, CP_B, CP_R, CP_Q, CP_K };
struct ChPos {
  int8_t b[64];      // + beyaz, - siyah; satır 0 = 8. sıra (üst)
  int8_t side;       // 1 beyaz, -1 siyah
  uint8_t castle;    // 1 beyaz kısa, 2 beyaz uzun, 4 siyah kısa, 8 siyah uzun
  int8_t ep;         // geçerken alma karesi ya da -1
  uint8_t half;      // son piyon hamlesinden ya da taş almadan beri yarım hamle (50 hamle kuralı)
  int8_t ksq[2];     // şahların yeri (beyaz, siyah); tutmazsa aranır
  uint64_t key;      // konumun karması (tekrar ve konum belleği için)
};
struct ChMove {
  uint8_t from, to;
  int8_t promo;  // 0 ya da taş türü
  uint8_t flags; // 1 alma, 2 geçerken, 4 rok
};
// Motorun hamlesi 16 bit: kaynak | hedef << 6 | terfi << 12
#define CM_F(m) ((m) & 63)
#define CM_T(m) (((m) >> 6) & 63)
#define CM_PR(m) ((m) >> 12)
static inline uint16_t chM16(int f, int t, int pr = 0) { return (uint16_t)(f | t << 6 | pr << 12); }
static inline uint16_t chM16(const ChMove& m) { return chM16(m.from, m.to, m.promo); }

// Komşu kareler (at, şah) ve kenara uzaklık (8 yön: K, G, B, D, KB, KD, GB, GD)
static const int8_t CH_OFF[8] = {-8, 8, -1, 1, -9, -7, 7, 9};
static const int8_t CH_KNT[64][8] = {
  {10,17,-1,-1,-1,-1,-1,-1}, {11,16,18,-1,-1,-1,-1,-1}, {8,12,17,19,-1,-1,-1,-1}, {9,13,18,20,-1,-1,-1,-1},
  {10,14,19,21,-1,-1,-1,-1}, {11,15,20,22,-1,-1,-1,-1}, {12,21,23,-1,-1,-1,-1,-1}, {13,22,-1,-1,-1,-1,-1,-1},
  {2,18,25,-1,-1,-1,-1,-1}, {3,19,24,26,-1,-1,-1,-1}, {0,4,16,20,25,27,-1,-1}, {1,5,17,21,26,28,-1,-1},
  {2,6,18,22,27,29,-1,-1}, {3,7,19,23,28,30,-1,-1}, {4,20,29,31,-1,-1,-1,-1}, {5,21,30,-1,-1,-1,-1,-1},
  {1,10,26,33,-1,-1,-1,-1}, {0,2,11,27,32,34,-1,-1}, {1,3,8,12,24,28,33,35}, {2,4,9,13,25,29,34,36},
  {3,5,10,14,26,30,35,37}, {4,6,11,15,27,31,36,38}, {5,7,12,28,37,39,-1,-1}, {6,13,29,38,-1,-1,-1,-1},
  {9,18,34,41,-1,-1,-1,-1}, {8,10,19,35,40,42,-1,-1}, {9,11,16,20,32,36,41,43}, {10,12,17,21,33,37,42,44},
  {11,13,18,22,34,38,43,45}, {12,14,19,23,35,39,44,46}, {13,15,20,36,45,47,-1,-1}, {14,21,37,46,-1,-1,-1,-1},
  {17,26,42,49,-1,-1,-1,-1}, {16,18,27,43,48,50,-1,-1}, {17,19,24,28,40,44,49,51}, {18,20,25,29,41,45,50,52},
  {19,21,26,30,42,46,51,53}, {20,22,27,31,43,47,52,54}, {21,23,28,44,53,55,-1,-1}, {22,29,45,54,-1,-1,-1,-1},
  {25,34,50,57,-1,-1,-1,-1}, {24,26,35,51,56,58,-1,-1}, {25,27,32,36,48,52,57,59}, {26,28,33,37,49,53,58,60},
  {27,29,34,38,50,54,59,61}, {28,30,35,39,51,55,60,62}, {29,31,36,52,61,63,-1,-1}, {30,37,53,62,-1,-1,-1,-1},
  {33,42,58,-1,-1,-1,-1,-1}, {32,34,43,59,-1,-1,-1,-1}, {33,35,40,44,56,60,-1,-1}, {34,36,41,45,57,61,-1,-1},
  {35,37,42,46,58,62,-1,-1}, {36,38,43,47,59,63,-1,-1}, {37,39,44,60,-1,-1,-1,-1}, {38,45,61,-1,-1,-1,-1,-1},
  {41,50,-1,-1,-1,-1,-1,-1}, {40,42,51,-1,-1,-1,-1,-1}, {41,43,48,52,-1,-1,-1,-1}, {42,44,49,53,-1,-1,-1,-1},
  {43,45,50,54,-1,-1,-1,-1}, {44,46,51,55,-1,-1,-1,-1}, {45,47,52,-1,-1,-1,-1,-1}, {46,53,-1,-1,-1,-1,-1,-1},
};
static const int8_t CH_KGT[64][8] = {
  {8,1,9,-1,-1,-1,-1,-1}, {9,0,2,8,10,-1,-1,-1}, {10,1,3,9,11,-1,-1,-1}, {11,2,4,10,12,-1,-1,-1},
  {12,3,5,11,13,-1,-1,-1}, {13,4,6,12,14,-1,-1,-1}, {14,5,7,13,15,-1,-1,-1}, {15,6,14,-1,-1,-1,-1,-1},
  {0,16,9,1,17,-1,-1,-1}, {1,17,8,10,0,2,16,18}, {2,18,9,11,1,3,17,19}, {3,19,10,12,2,4,18,20},
  {4,20,11,13,3,5,19,21}, {5,21,12,14,4,6,20,22}, {6,22,13,15,5,7,21,23}, {7,23,14,6,22,-1,-1,-1},
  {8,24,17,9,25,-1,-1,-1}, {9,25,16,18,8,10,24,26}, {10,26,17,19,9,11,25,27}, {11,27,18,20,10,12,26,28},
  {12,28,19,21,11,13,27,29}, {13,29,20,22,12,14,28,30}, {14,30,21,23,13,15,29,31}, {15,31,22,14,30,-1,-1,-1},
  {16,32,25,17,33,-1,-1,-1}, {17,33,24,26,16,18,32,34}, {18,34,25,27,17,19,33,35}, {19,35,26,28,18,20,34,36},
  {20,36,27,29,19,21,35,37}, {21,37,28,30,20,22,36,38}, {22,38,29,31,21,23,37,39}, {23,39,30,22,38,-1,-1,-1},
  {24,40,33,25,41,-1,-1,-1}, {25,41,32,34,24,26,40,42}, {26,42,33,35,25,27,41,43}, {27,43,34,36,26,28,42,44},
  {28,44,35,37,27,29,43,45}, {29,45,36,38,28,30,44,46}, {30,46,37,39,29,31,45,47}, {31,47,38,30,46,-1,-1,-1},
  {32,48,41,33,49,-1,-1,-1}, {33,49,40,42,32,34,48,50}, {34,50,41,43,33,35,49,51}, {35,51,42,44,34,36,50,52},
  {36,52,43,45,35,37,51,53}, {37,53,44,46,36,38,52,54}, {38,54,45,47,37,39,53,55}, {39,55,46,38,54,-1,-1,-1},
  {40,56,49,41,57,-1,-1,-1}, {41,57,48,50,40,42,56,58}, {42,58,49,51,41,43,57,59}, {43,59,50,52,42,44,58,60},
  {44,60,51,53,43,45,59,61}, {45,61,52,54,44,46,60,62}, {46,62,53,55,45,47,61,63}, {47,63,54,46,62,-1,-1,-1},
  {48,57,49,-1,-1,-1,-1,-1}, {49,56,58,48,50,-1,-1,-1}, {50,57,59,49,51,-1,-1,-1}, {51,58,60,50,52,-1,-1,-1},
  {52,59,61,51,53,-1,-1,-1}, {53,60,62,52,54,-1,-1,-1}, {54,61,63,53,55,-1,-1,-1}, {55,62,54,-1,-1,-1,-1,-1},
};
static const int8_t CH_EDGE[64][8] = {
  {0,7,0,7,0,0,0,7}, {0,7,1,6,0,0,1,6}, {0,7,2,5,0,0,2,5}, {0,7,3,4,0,0,3,4},
  {0,7,4,3,0,0,4,3}, {0,7,5,2,0,0,5,2}, {0,7,6,1,0,0,6,1}, {0,7,7,0,0,0,7,0},
  {1,6,0,7,0,1,0,6}, {1,6,1,6,1,1,1,6}, {1,6,2,5,1,1,2,5}, {1,6,3,4,1,1,3,4},
  {1,6,4,3,1,1,4,3}, {1,6,5,2,1,1,5,2}, {1,6,6,1,1,1,6,1}, {1,6,7,0,1,0,6,0},
  {2,5,0,7,0,2,0,5}, {2,5,1,6,1,2,1,5}, {2,5,2,5,2,2,2,5}, {2,5,3,4,2,2,3,4},
  {2,5,4,3,2,2,4,3}, {2,5,5,2,2,2,5,2}, {2,5,6,1,2,1,5,1}, {2,5,7,0,2,0,5,0},
  {3,4,0,7,0,3,0,4}, {3,4,1,6,1,3,1,4}, {3,4,2,5,2,3,2,4}, {3,4,3,4,3,3,3,4},
  {3,4,4,3,3,3,4,3}, {3,4,5,2,3,2,4,2}, {3,4,6,1,3,1,4,1}, {3,4,7,0,3,0,4,0},
  {4,3,0,7,0,4,0,3}, {4,3,1,6,1,4,1,3}, {4,3,2,5,2,4,2,3}, {4,3,3,4,3,4,3,3},
  {4,3,4,3,4,3,3,3}, {4,3,5,2,4,2,3,2}, {4,3,6,1,4,1,3,1}, {4,3,7,0,4,0,3,0},
  {5,2,0,7,0,5,0,2}, {5,2,1,6,1,5,1,2}, {5,2,2,5,2,5,2,2}, {5,2,3,4,3,4,2,2},
  {5,2,4,3,4,3,2,2}, {5,2,5,2,5,2,2,2}, {5,2,6,1,5,1,2,1}, {5,2,7,0,5,0,2,0},
  {6,1,0,7,0,6,0,1}, {6,1,1,6,1,6,1,1}, {6,1,2,5,2,5,1,1}, {6,1,3,4,3,4,1,1},
  {6,1,4,3,4,3,1,1}, {6,1,5,2,5,2,1,1}, {6,1,6,1,6,1,1,1}, {6,1,7,0,6,0,1,0},
  {7,0,0,7,0,7,0,0}, {7,0,1,6,1,6,0,0}, {7,0,2,5,2,5,0,0}, {7,0,3,4,3,4,0,0},
  {7,0,4,3,4,3,0,0}, {7,0,5,2,5,2,0,0}, {7,0,6,1,6,1,0,0}, {7,0,7,0,7,0,0,0},
};

static const char* const CH_LETTER[7] = {"", "", "A", "F", "K", "V", "Ş"};  // Türkçe notasyon: At Fil Kale Vezir Şah

// Karma: (taş, kare), rok hakları, geçerken alma sütunu ve sıra için sabit rastgele sayılar
static inline uint64_t chZf(uint32_t i) {
  uint64_t z = (uint64_t)(i + 1) * 0x9E3779B97F4A7C15ULL;
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
  return z ^ (z >> 31);
}
static uint64_t* chZT = nullptr;  // motor açıkken tablo (hızlı), değilse hesaplanır
static inline uint64_t chZk(uint32_t i) { return chZT ? chZT[i] : chZf(i); }
static inline int chPi(int8_t pc) { return pc > 0 ? pc - 1 : 5 - pc; }  // 0-5 beyaz, 6-11 siyah
#define CHZ_CASTLE 768
#define CHZ_EP 784
#define CHZ_SIDE 792

static uint64_t chHashFull(const ChPos& p) {
  uint64_t k = 0;
  for (int i = 0; i < 64; i++)
    if (p.b[i]) k ^= chZk(chPi(p.b[i]) * 64 + i);
  k ^= chZk(CHZ_CASTLE + p.castle);
  if (p.ep >= 0) k ^= chZk(CHZ_EP + (p.ep & 7));
  if (p.side == -1) k ^= chZk(CHZ_SIDE);
  return k;
}
static int chKing(const ChPos& p, int side) {
  for (int i = 0; i < 64; i++)
    if (p.b[i] == side * CP_K) return i;
  return -1;
}
// Dışarıdan kurulan konumda (FEN, kayıt) şah yerleri ve karma
static void chFix(ChPos& p) {
  p.ksq[0] = (int8_t)chKing(p, 1);
  p.ksq[1] = (int8_t)chKing(p, -1);
  p.key = chHashFull(p);
}

static void chInit(ChPos& p) {
  const int8_t back[8] = {CP_R, CP_N, CP_B, CP_Q, CP_K, CP_B, CP_N, CP_R};
  memset(&p, 0, sizeof p);
  for (int c = 0; c < 8; c++) {
    p.b[c] = -back[c];
    p.b[8 + c] = -CP_P;
    p.b[48 + c] = CP_P;
    p.b[56 + c] = back[c];
  }
  p.side = 1;
  p.castle = 15;
  p.ep = -1;
  chFix(p);
}

static bool chAttacked(const ChPos& p, int sq, int by) {
  int c = sq & 7;
  if (by == 1) {  // beyaz piyon sq+7 / sq+9'dan vurur
    if (sq < 56) {
      if (c > 0 && p.b[sq + 7] == CP_P) return true;
      if (c < 7 && p.b[sq + 9] == CP_P) return true;
    }
  } else if (sq >= 8) {
    if (c > 0 && p.b[sq - 9] == -CP_P) return true;
    if (c < 7 && p.b[sq - 7] == -CP_P) return true;
  }
  const int8_t* t = CH_KNT[sq];
  for (int k = 0; k < 8 && t[k] >= 0; k++)
    if (p.b[t[k]] == by * CP_N) return true;
  t = CH_KGT[sq];
  for (int k = 0; k < 8 && t[k] >= 0; k++)
    if (p.b[t[k]] == by * CP_K) return true;
  for (int d = 0; d < 8; d++) {
    int n = CH_EDGE[sq][d], o = CH_OFF[d], s = sq;
    int8_t slider = by * (d < 4 ? CP_R : CP_B), queen = by * CP_Q;
    for (int k = 0; k < n; k++) {
      s += o;
      int8_t q = p.b[s];
      if (!q) continue;
      if (q == slider || q == queen) return true;
      break;
    }
  }
  return false;
}

static inline int chKsq(const ChPos& p, int side) {
  int k = p.ksq[side == 1 ? 0 : 1];
  return k >= 0 && k < 64 && p.b[k] == side * CP_K ? k : chKing(p, side);
}
static bool chInCheck(const ChPos& p, int side) {
  int k = chKsq(p, side);
  return k >= 0 && chAttacked(p, k, -side);
}

// Yarı yasal hamleler (şahı açıkta bırakanlar sonra elenir). capsOnly: taş almalar ve vezir terfisi.
static int chGen16(const ChPos& p, uint16_t* out, bool capsOnly) {
  int s = p.side, n = 0;
  for (int i = 0; i < 64; i++) {
    int8_t pc = p.b[i];
    if (pc * s <= 0) continue;
    int t = pc > 0 ? pc : -pc, r = i >> 3, c = i & 7;
    if (t == CP_P) {
      int dir = s == 1 ? -8 : 8, to = i + dir;
      bool promoRank = (to >> 3) == (s == 1 ? 0 : 7);
      if (!p.b[to]) {
        if (promoRank) {
          out[n++] = chM16(i, to, CP_Q);
          if (!capsOnly) {
            out[n++] = chM16(i, to, CP_N);
            out[n++] = chM16(i, to, CP_R);
            out[n++] = chM16(i, to, CP_B);
          }
        } else if (!capsOnly) {
          out[n++] = chM16(i, to);
          if (r == (s == 1 ? 6 : 1) && !p.b[to + dir]) out[n++] = chM16(i, to + dir);
        }
      }
      for (int dc = -1; dc <= 1; dc += 2) {
        int cc = c + dc;
        if (cc < 0 || cc > 7) continue;
        int tt = to + dc;
        if (p.b[tt] * s < 0) {
          if (promoRank) {
            out[n++] = chM16(i, tt, CP_Q);
            if (!capsOnly) {
              out[n++] = chM16(i, tt, CP_N);
              out[n++] = chM16(i, tt, CP_R);
              out[n++] = chM16(i, tt, CP_B);
            }
          } else out[n++] = chM16(i, tt);
        } else if (tt == p.ep) out[n++] = chM16(i, tt);
      }
    } else if (t == CP_N || t == CP_K) {
      const int8_t* tg = t == CP_N ? CH_KNT[i] : CH_KGT[i];
      for (int k = 0; k < 8 && tg[k] >= 0; k++) {
        int to = tg[k];
        int8_t q = p.b[to];
        if (q * s > 0) continue;
        if (q || !capsOnly) out[n++] = chM16(i, to);
      }
      if (t == CP_K && !capsOnly) {  // rok
        int home = s == 1 ? 60 : 4;
        if (i == home && !chAttacked(p, i, -s)) {
          uint8_t ks = s == 1 ? 1 : 4, qs = s == 1 ? 2 : 8;
          if ((p.castle & ks) && !p.b[i + 1] && !p.b[i + 2] && p.b[i + 3] == s * CP_R && !chAttacked(p, i + 1, -s) &&
              !chAttacked(p, i + 2, -s))
            out[n++] = chM16(i, i + 2);
          if ((p.castle & qs) && !p.b[i - 1] && !p.b[i - 2] && !p.b[i - 3] && p.b[i - 4] == s * CP_R && !chAttacked(p, i - 1, -s) &&
              !chAttacked(p, i - 2, -s))
            out[n++] = chM16(i, i - 2);
        }
      }
    } else {
      int d0 = t == CP_B ? 4 : 0, d1 = t == CP_R ? 4 : 8;
      for (int d = d0; d < d1; d++) {
        int nn = CH_EDGE[i][d], o = CH_OFF[d], to = i;
        for (int k = 0; k < nn; k++) {
          to += o;
          int8_t q = p.b[to];
          if (q * s > 0) break;
          if (q) {
            out[n++] = chM16(i, to);
            break;
          }
          if (!capsOnly) out[n++] = chM16(i, to);
        }
      }
    }
  }
  return n;
}

static void chMake16(const ChPos& p, uint16_t m, ChPos& n) {
  n = p;
  int f = CM_F(m), t = CM_T(m), pr = CM_PR(m), s = p.side;
  int8_t pc = p.b[f], cap = p.b[t];
  int ap = pc > 0 ? pc : -pc;
  uint64_t k = p.key;
  k ^= chZk(chPi(pc) * 64 + f);
  if (cap) k ^= chZk(chPi(cap) * 64 + t);
  int8_t np = pr ? (int8_t)(s * pr) : pc;
  n.b[f] = 0;
  n.b[t] = np;
  k ^= chZk(chPi(np) * 64 + t);
  if (ap == CP_P && t == p.ep && !cap && (t & 7) != (f & 7)) {  // geçerken alma
    int cs = t + (s == 1 ? 8 : -8);
    k ^= chZk(chPi(n.b[cs]) * 64 + cs);
    n.b[cs] = 0;
  }
  if (ap == CP_K) {
    n.ksq[s == 1 ? 0 : 1] = (int8_t)t;
    if (t - f == 2 || f - t == 2) {  // rok: kale de oynar
      int rf = t > f ? f + 3 : f - 4, rt = t > f ? f + 1 : f - 1;
      int8_t rk = n.b[rf];
      k ^= chZk(chPi(rk) * 64 + rf) ^ chZk(chPi(rk) * 64 + rt);
      n.b[rt] = rk;
      n.b[rf] = 0;
    }
  }
  if (p.ep >= 0) k ^= chZk(CHZ_EP + (p.ep & 7));
  n.ep = -1;
  if (ap == CP_P && (t - f == 16 || f - t == 16)) {
    n.ep = (int8_t)((t + f) / 2);
    k ^= chZk(CHZ_EP + (n.ep & 7));
  }
  uint8_t cr = p.castle;
  if (ap == CP_K) cr &= s == 1 ? ~3 : ~12;
  if (f == 63 || t == 63) cr &= ~1;
  if (f == 56 || t == 56) cr &= ~2;
  if (f == 7 || t == 7) cr &= ~4;
  if (f == 0 || t == 0) cr &= ~8;
  if (cr != p.castle) k ^= chZk(CHZ_CASTLE + p.castle) ^ chZk(CHZ_CASTLE + cr);
  n.castle = cr;
  n.half = (ap == CP_P || cap) ? 0 : (uint8_t)(p.half < 255 ? p.half + 1 : 255);
  n.side = (int8_t)-s;
  n.key = k ^ chZk(CHZ_SIDE);
}
static void chMake(const ChPos& p, const ChMove& m, ChPos& n) { chMake16(p, chM16(m), n); }

static void chLegal(const ChPos& p, std::vector<ChMove>& out) {
  uint16_t mv[256];
  int n = chGen16(p, mv, false);
  out.clear();
  ChPos q;
  for (int i = 0; i < n; i++) {
    chMake16(p, mv[i], q);
    if (chInCheck(q, p.side)) continue;
    int f = CM_F(mv[i]), t = CM_T(mv[i]), ap = abs(p.b[f]);
    uint8_t fl = p.b[t] ? 1 : 0;
    if (ap == CP_P && t == p.ep && !p.b[t] && (t & 7) != (f & 7)) fl = 3;
    if (ap == CP_K && abs(t - f) == 2) fl = 4;
    out.push_back(ChMove{(uint8_t)f, (uint8_t)t, (int8_t)CM_PR(mv[i]), fl});
  }
}

// Mat için yeterli taş yok mu (yalnız şahlar ya da tek hafif taş)
static bool chInsufficient(const ChPos& p) {
  int minor[2] = {0, 0};
  for (int i = 0; i < 64; i++) {
    int t = abs(p.b[i]);
    if (t == CP_P || t == CP_R || t == CP_Q) return false;
    if (t == CP_N || t == CP_B) minor[p.b[i] < 0]++;
  }
  return minor[0] <= 1 && minor[1] <= 1;
}

// ---------------------------------------------------------------------------
// Değerlendirme: oyun ortası (mg) ve oyun sonu (eg) ayrı hesaplanır, taş miktarına göre karıştırılır
// ---------------------------------------------------------------------------
static const int16_t CH_MGV[7] = {0, 100, 320, 335, 500, 960, 0};
static const int16_t CH_EGV[7] = {0, 125, 300, 320, 545, 1000, 0};
static const int8_t CH_PHASE[7] = {0, 0, 1, 1, 2, 4, 0};
// Konum tabloları (beyaz açısından, satır 0 = 8. sıra); siyah için satırlar aynalanır
static const int8_t CH_PST_MG[6][64] = {
    {0,  0,  0,  0,   0,   0,  0,  0,  35, 40, 40, 45, 45, 40, 40, 35, 10, 12, 20, 30, 30, 20, 12, 10, 4, 6, 10, 24, 24, 10, 6, 4,
     0,  0,  4,  20,  20,  4,  0,  0,  4,  -4, -8, 4,  4,  -8, -4, 4,  4,  8,  8,  -20, -20, 8, 8,  4,  0, 0, 0,  0,  0,  0,  0, 0},
    {-50, -40, -30, -30, -30, -30, -40, -50, -40, -20, 0,   0,   0,   0,   -20, -40, -30, 0,   10,  15,  15,  10,
     0,   -30, -30, 5,   15,  20,  20,  15,  5,   -30, -30, 0,   15,  20,  20,  15,  0,   -30, -30, 5,   10,  15,
     15,  10,  5,   -30, -40, -20, 0,   5,   5,   0,   -20, -40, -50, -40, -30, -30, -30, -30, -40, -50},
    {-20, -10, -10, -10, -10, -10, -10, -20, -10, 0,   0,   0,   0,   0,   0,   -10, -10, 0,   5,   10,  10,  5,
     0,   -10, -10, 5,   5,   10,  10,  5,   5,   -10, -10, 0,   10,  10,  10,  10,  0,   -10, -10, 10,  10,  10,
     10,  10,  10,  -10, -10, 5,   0,   0,   0,   0,   5,   -10, -20, -10, -10, -10, -10, -10, -10, -20},
    {0,  0, 0, 0, 0, 0, 0, 0,  5,  10, 10, 10, 10, 10, 10, 5,  -5, 0, 0, 0, 0, 0, 0, -5, -5, 0, 0, 0, 0, 0, 0, -5,
     -5, 0, 0, 0, 0, 0, 0, -5, -5, 0,  0,  0,  0,  0,  0,  -5, -5, 0, 0, 0, 0, 0, 0, -5, 0,  0, 0, 5, 5, 0, 0, 0},
    {-20, -10, -10, -5, -5, -10, -10, -20, -10, 0,  0,  0, 0, 0, 0,  -10, -10, 0,   5,  5,  5,  5,  0,  -10, -5,  0,  5, 5,
     5,   5,   0,   -5, 0,  0,   5,   5,   5,   5,  0,  -5, -10, 5, 5, 5, 5,   5,   0,   -10, -10, 0, 5,  0,  0,  0,  0,
     -10, -20, -10, -10, -5, -5,  -10, -10, -20},
    {-30, -40, -40, -50, -50, -40, -40, -30, -30, -40, -40, -50, -50, -40, -40, -30, -30, -40, -40, -50, -50, -40,
     -40, -30, -30, -40, -40, -50, -50, -40, -40, -30, -20, -30, -30, -40, -40, -30, -30, -20, -10, -20, -20, -20,
     -20, -20, -20, -10, 20,  20,  0,   0,   0,   0,   20,  20,  20,  30,  10,  0,   0,   10,  30,  20},
};
static const int8_t CH_PST_EG[6][64] = {
    {0,  0,  0,  0,  0,  0,  0,  0,  70, 70, 70, 70, 70, 70, 70, 70, 40, 40, 38, 35, 35, 38, 40, 40, 22, 20, 16, 14, 14, 16, 20, 22,
     10, 8,  6,  4,  4,  6,  8,  10, 4,  2,  0,  0,  0,  0,  2,  4,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0},
    {-40, -30, -20, -18, -18, -20, -30, -40, -30, -14, -4, 0,  0,  -4, -14, -30, -20, -4,  8,   12,  12,  8,
     -4,  -20, -18, 0,   12,  18,  18,  12,  0,   -18, -18, 0, 12, 18, 18, 12,  0,   -18, -20, -4,  8,   12,
     12,  8,   -4,  -20, -30, -14, -4,  0,   0,   -4,  -14, -30, -40, -30, -20, -18, -18, -20, -30, -40},
    {-14, -10, -8, -6, -6, -8, -10, -14, -10, -4, -2, 0, 0, -2, -4, -10, -8, -2, 4, 6, 6, 4, -2, -8, -6, 0, 6, 8, 8, 6, 0, -6,
     -6,  0,   6,  8,  8,  6,  0,   -6,  -8,  -2, 4,  6, 6, 4,  -2, -8,  -10, -4, -2, 0, 0, -2, -4, -10, -14, -10, -8, -6, -6, -8, -10, -14},
    {6, 6, 6, 6, 6, 6, 6, 6, 10, 12, 12, 12, 12, 12, 12, 10, 2, 2, 2, 2, 2, 2, 2, 2, 0, 0, 0, 0, 0, 0, 0, 0,
     0, 0, 0, 0, 0, 0, 0, 0, 0,  0,  0,  0,  0,  0,  0,  0,  -2, -2, 0, 0, 0, 0, -2, -2, -4, -2, 0, 2, 2, 0, -2, -4},
    {-20, -12, -8, -6, -6, -8, -12, -20, -12, -4, 0,  2,  2,  0,  -4, -12, -8,  0,  8, 10, 10, 8, 0,  -8, -6, 2, 10, 14, 14, 10, 2, -6,
     -6,  2,   10, 14, 14, 10, 2,   -6,  -8,  0,  8,  10, 10, 8,  0,  -8,  -12, -4, 0, 2,  2,  0, -4, -12, -20, -12, -8, -6, -6, -8, -12, -20},
    {-50, -40, -30, -20, -20, -30, -40, -50, -30, -20, -10, 0,   0,   -10, -20, -30, -30, -10, 20,  30,  30,  20,
     -10, -30, -30, -10, 30,  40,  40,  30,  -10, -30, -30, -10, 30,  40,  40,  30,  -10, -30, -30, -10, 20,  30,
     30,  20,  -10, -30, -30, -30, 0,   0,   0,   0,   -30, -30, -50, -30, -30, -30, -30, -30, -30, -50},
};
static const int8_t CH_PASS_MG[8] = {0, 5, 10, 18, 32, 55, 90, 0};   // geçer piyon: ilerlediği sıra (0 = başlangıç)
static const int16_t CH_PASS_EG[8] = {0, 10, 20, 38, 65, 110, 170, 0};

static inline int chPop8(uint8_t v) {
  int n = 0;
  while (v) {
    v &= v - 1;
    n++;
  }
  return n;
}
static int chSlideMob(const ChPos& p, int sq, int d0, int d1, int s) {
  int m = 0;
  for (int d = d0; d < d1; d++) {
    int nn = CH_EDGE[sq][d], o = CH_OFF[d], to = sq;
    for (int k = 0; k < nn; k++) {
      to += o;
      int8_t q = p.b[to];
      if (q * s > 0) break;
      m++;
      if (q) break;
    }
  }
  return m;
}

// Sıradaki tarafın gözünden santipiyon
static int chEval(const ChPos& p) {
  int mg[2] = {0, 0}, eg[2] = {0, 0}, ph = 0, bish[2] = {0, 0}, heavy[2] = {0, 0}, minors[2] = {0, 0}, npm[2] = {0, 0};
  uint8_t pr[2][8];
  memset(pr, 0, sizeof pr);
  for (int i = 0; i < 64; i++)
    if (p.b[i] == CP_P) pr[0][i & 7] |= 1 << (i >> 3);
    else if (p.b[i] == -CP_P) pr[1][i & 7] |= 1 << (i >> 3);
  for (int i = 0; i < 64; i++) {
    int8_t pc = p.b[i];
    if (!pc) continue;
    int s = pc < 0, t = s ? -pc : pc, m = s ? i ^ 56 : i, sgn = s ? -1 : 1;
    mg[s] += CH_MGV[t] + CH_PST_MG[t - 1][m];
    eg[s] += CH_EGV[t] + CH_PST_EG[t - 1][m];
    ph += CH_PHASE[t];
    int f = i & 7, r = i >> 3;
    switch (t) {
      case CP_P: {
        uint8_t adj = (f > 0 ? pr[s][f - 1] : 0) | (f < 7 ? pr[s][f + 1] : 0);
        if (!adj) {  // yalnız piyon
          mg[s] -= 10;
          eg[s] -= 14;
        }
        uint8_t ahead = s ? (uint8_t)(0xFF << (r + 1)) : (uint8_t)((1 << r) - 1);  // ilerideki sıralar
        uint8_t opp = pr[!s][f] | (f > 0 ? pr[!s][f - 1] : 0) | (f < 7 ? pr[!s][f + 1] : 0);
        if (!(opp & ahead)) {  // geçer piyon
          int adv = s ? r - 1 : 6 - r;
          if (adv < 0) adv = 0;
          int bm = CH_PASS_MG[adv], be = CH_PASS_EG[adv];
          int front = i + (s ? 8 : -8);
          if (front >= 0 && front < 64 && p.b[front]) be = be * 2 / 3;  // önü kapalı
          mg[s] += bm;
          eg[s] += be;
        }
        break;
      }
      case CP_N: {
        int mob = 0;
        const int8_t* tg = CH_KNT[i];
        for (int k = 0; k < 8 && tg[k] >= 0; k++)
          if (p.b[tg[k]] * sgn <= 0) mob++;
        mg[s] += (mob - 4) * 4;
        eg[s] += (mob - 4) * 4;
        minors[s]++;
        npm[s] += 3;
        break;
      }
      case CP_B: {
        int mob = chSlideMob(p, i, 4, 8, sgn);
        mg[s] += (mob - 6) * 5;
        eg[s] += (mob - 6) * 5;
        bish[s]++;
        minors[s]++;
        npm[s] += 3;
        break;
      }
      case CP_R: {
        if (!pr[s][f]) {
          bool open = !pr[!s][f];
          mg[s] += open ? 25 : 12;
          eg[s] += open ? 12 : 6;
        }
        if (r == (s ? 6 : 1)) {  // yedinci sıra
          mg[s] += 15;
          eg[s] += 25;
        }
        int mob = chSlideMob(p, i, 0, 4, sgn);
        mg[s] += (mob - 7) * 2;
        eg[s] += (mob - 7) * 4;
        heavy[s]++;
        npm[s] += 5;
        break;
      }
      case CP_Q: {
        int mob = chSlideMob(p, i, 0, 8, sgn);
        mg[s] += (mob - 13);
        eg[s] += (mob - 13) * 2;
        heavy[s]++;
        npm[s] += 9;
        break;
      }
      case CP_K: {
        // Şah güvenliği (oyun ortası): kanatta duran şahın önündeki piyon kalkanı
        if (r == (s ? 0 : 7) || r == (s ? 1 : 6)) {
          if (f <= 2 || f >= 5) {
            int dir = s ? 1 : -1;
            for (int ff = f - 1; ff <= f + 1; ff++) {
              if (ff < 0 || ff > 7) continue;
              int r1 = r + dir, r2 = r + 2 * dir;
              if (r1 >= 0 && r1 < 8 && (pr[s][ff] >> r1 & 1)) mg[s] += 12;
              else if (r2 >= 0 && r2 < 8 && (pr[s][ff] >> r2 & 1)) mg[s] += 6;
              else if (!pr[s][ff]) mg[s] -= 14;
            }
          }
        }
        break;
      }
    }
  }
  for (int s = 0; s < 2; s++) {
    for (int f = 0; f < 8; f++) {
      int n = chPop8(pr[s][f]);
      if (n > 1) {  // katlı piyon
        mg[s] -= 10 * (n - 1);
        eg[s] -= 20 * (n - 1);
      }
    }
    if (bish[s] >= 2) {
      mg[s] += 30;
      eg[s] += 50;
    }
  }
  mg[p.side == 1 ? 0 : 1] += 10;  // sıra avantajı
  if (ph > 24) ph = 24;
  int score = ((mg[0] - mg[1]) * ph + (eg[0] - eg[1]) * (24 - ph)) / 24;
  // Oyun sonu: piyonsuz taraf az farkla kazanamaz; çok öndeyse karşı şahı köşeye sıkıştırır
  bool pw = false, pb = false;
  for (int f = 0; f < 8; f++) {
    pw |= pr[0][f] != 0;
    pb |= pr[1][f] != 0;
  }
  int strong = score > 0 ? 0 : 1;
  bool strongPawns = strong == 0 ? pw : pb;
  if (!strongPawns) {
    int diff = npm[strong] - npm[!strong];
    if (npm[strong] <= 3) return 0;               // tek hafif taşla mat olmaz
    if (diff <= 3) score /= 4;                   // ör. kale-fil, kale-kale
  }
  if (ph <= 8 && !(strong == 0 ? pb : pw) && abs(score) >= 400) {
    int wk = chKsq(p, strong == 0 ? -1 : 1), sk = chKsq(p, strong == 0 ? 1 : -1);
    if (wk >= 0 && sk >= 0) {
      int wr = wk >> 3, wf = wk & 7, sr = sk >> 3, sf = sk & 7;
      int cd = std::max(3 - wr, wr - 4) + std::max(3 - wf, wf - 4);  // köşeye uzaklık
      int kd = abs(wr - sr) + abs(wf - sf);
      int bonus = cd * 12 + (14 - kd) * 5;
      score += strong == 0 ? bonus : -bonus;
    }
  }
  (void)heavy;
  (void)minors;
  return p.side == 1 ? score : -score;
}

// ---------------------------------------------------------------------------
// Arama
// ---------------------------------------------------------------------------
#define CH_INF 32000
#define CH_MATE 31000
#define CH_MATED_IN(ply) (-CH_MATE + (ply))
#define CH_ISMATE(s) ((s) > CH_MATE - 300 || (s) < -CH_MATE + 300)
#define CH_MAXPLY 40  // en derin kat (yığın: her kat ~300 bayt; süreç yığını 16 KB)
static int chPlyCap = CH_MAXPLY;  // bu aramanın kat sınırı (küçük yığında daha az)

struct ChTT {
  uint32_t lock;
  int16_t score;
  uint16_t move;
  int8_t depth;
  uint8_t flag;  // 1 kesin, 2 alt sınır, 3 üst sınır
};
// Motor belleği tek blok: başlık + hamle yığını (bütün katlar paylaşır) + tekrar yığını + konum tablosu
struct ChCtx {
  uint32_t ttN;     // konum tablosu kaydı (2'nin kuvveti; 1: tablo yok gibi)
  int mvN, repMax;  // hamle yığını ve tekrar yığını boyu
  uint16_t* mv;
  int16_t* ms;
  uint64_t* rep;    // oyunun konumları + arama yolu
  ChTT* tt;
  int repN;
  uint16_t killer[CH_MAXPLY][2];
  int16_t hist[12][64];
};
static ChCtx* chCtx = nullptr;
static uint32_t chCtxBytes = 0;

static uint32_t chNodes = 0;
static uint32_t chNodeCap = 0;    // 0: yok (bilgisayardaki denemeler sınırlar)
static uint32_t chDeadline = 0;  // 0: süresiz
static bool chStop = false;
static volatile bool chAiAbort = false;
static Proc* volatile chAiProcP = nullptr;
static inline bool chAiStopReq() { return chAiAbort || (chAiProcP && chAiProcP->killReq); }
// Arayüzün okuduğu canlı bilgi
static volatile int chInfoDepth = 0, chInfoScore = 0;
static volatile uint32_t chInfoNodes = 0;
static volatile uint16_t chInfoBest = 0, chInfoReply = 0;

static inline bool chTimeUp() {
  if ((chNodes & 1023) == 0) {
    if (chAiStopReq() || (chDeadline && (int32_t)(millis() - chDeadline) >= 0) || (chNodeCap && chNodes >= chNodeCap)) chStop = true;
  }
  return chStop;
}
static inline int chTTIn(int s, int ply) { return s > CH_MATE - 300 ? s + ply : s < -CH_MATE + 300 ? s - ply : s; }
static inline int chTTOut(int s, int ply) { return s > CH_MATE - 300 ? s - ply : s < -CH_MATE + 300 ? s + ply : s; }

static bool chRep(const ChPos& p) {
  ChCtx& c = *chCtx;
  int lim = std::min((int)p.half, c.repN);
  for (int i = c.repN - 2; i >= c.repN - lim; i -= 2)
    if (c.rep[i] == p.key) return true;
  return false;
}
static bool chHasPieces(const ChPos& p) {  // sıradaki tarafın piyon/şah dışında taşı var mı (boş hamle için)
  for (int i = 0; i < 64; i++) {
    int8_t q = p.b[i] * p.side;
    if (q > CP_P && q < CP_K) return true;
  }
  return false;
}
static inline bool chIsCap(const ChPos& p, uint16_t m) {
  int f = CM_F(m), t = CM_T(m);
  return p.b[t] || (abs(p.b[f]) == CP_P && (t & 7) != (f & 7));
}

static void chScoreMoves(const ChPos& p, int from, int n, uint16_t ttMove, int ply) {
  ChCtx& c = *chCtx;
  for (int i = from; i < from + n; i++) {
    uint16_t m = c.mv[i];
    int f = CM_F(m), t = CM_T(m);
    int sc;
    if (m == ttMove) sc = 30000;
    else if (chIsCap(p, m)) sc = 20000 + (p.b[t] ? abs(p.b[t]) : CP_P) * 16 - abs(p.b[f]) + (CM_PR(m) ? 500 : 0);
    else if (CM_PR(m)) sc = 19000 + CM_PR(m);
    else if (m == c.killer[ply][0]) sc = 18000;
    else if (m == c.killer[ply][1]) sc = 17990;
    else sc = c.hist[chPi(p.b[f])][t];
    c.ms[i] = (int16_t)sc;
  }
}
static inline uint16_t chPick(int i, int end) {
  ChCtx& c = *chCtx;
  int b = i;
  for (int j = i + 1; j < end; j++)
    if (c.ms[j] > c.ms[b]) b = j;
  if (b != i) {
    std::swap(c.mv[i], c.mv[b]);
    std::swap(c.ms[i], c.ms[b]);
  }
  return c.mv[i];
}

static int chQS(const ChPos& p, int alpha, int beta, int ply, int sp) {
  chNodes++;
  if (chTimeUp()) return 0;
  int stand = chEval(p);
  if (ply >= chPlyCap - 1 || sp + 120 > chCtx->mvN) return stand;
  if (stand >= beta) return stand;
  if (stand > alpha) alpha = stand;
  ChCtx& c = *chCtx;
  int n = chGen16(p, c.mv + sp, true);
  for (int i = sp; i < sp + n; i++) {  // MVV-LVA
    uint16_t m = c.mv[i];
    int t = CM_T(m);
    c.ms[i] = (int16_t)((p.b[t] ? abs(p.b[t]) : CP_P) * 16 - abs(p.b[CM_F(m)]) + (CM_PR(m) ? 100 : 0));
  }
  int best = stand;
  ChPos q;
  for (int i = 0; i < n; i++) {
    uint16_t m = chPick(sp + i, sp + n);
    int t = CM_T(m);
    int gain = p.b[t] ? CH_EGV[abs(p.b[t])] : CH_EGV[CP_P];
    if (!CM_PR(m) && stand + gain + 200 <= alpha) continue;  // umutsuz alma
    chMake16(p, m, q);
    if (chInCheck(q, p.side)) continue;
    int s = -chQS(q, -beta, -alpha, ply + 1, sp + n);
    if (chStop) return 0;
    if (s > best) {
      best = s;
      if (s > alpha) {
        alpha = s;
        if (s >= beta) break;
      }
    }
  }
  return best;
}

static int chAB(const ChPos& p, int depth, int alpha, int beta, int ply, int sp, bool inCheck, bool nullOk) {
  ChCtx& c = *chCtx;
  bool pv = beta - alpha > 1;
  if (ply && (p.half >= 100 || chRep(p))) return 0;
  if (ply >= chPlyCap - 2 || sp + 256 > c.mvN || c.repN >= c.repMax - 2) return chEval(p);
  if (alpha < CH_MATED_IN(ply)) alpha = CH_MATED_IN(ply);  // mat uzaklığı budaması
  if (beta > CH_MATE - ply - 1) beta = CH_MATE - ply - 1;
  if (alpha >= beta) return alpha;
  if (inCheck) depth++;  // şah çekilen konumda bir kat daha
  if (depth <= 0) return chQS(p, alpha, beta, ply, sp);
  chNodes++;
  if (chTimeUp()) return 0;
  ChTT& e = c.tt[(uint32_t)p.key & (c.ttN - 1)];
  uint32_t lock = (uint32_t)(p.key >> 32);
  uint16_t ttMove = 0;
  if (e.lock == lock && e.flag) {
    ttMove = e.move;
    if (!pv && e.depth >= depth) {
      int s = chTTOut(e.score, ply);
      if (e.flag == 1 || (e.flag == 2 && s >= beta) || (e.flag == 3 && s <= alpha)) return s;
    }
  }
  int stat = 0;
  bool haveStat = false;
  ChPos q;  // çocuk konum (boş hamlede de; yığında tek kopya)
  if (!inCheck && !pv) {
    stat = chEval(p);
    haveStat = true;
    if (depth <= 3 && stat - 110 * depth >= beta && !CH_ISMATE(beta)) return stat;  // ters boşa harcama budaması
    if (nullOk && depth >= 3 && stat >= beta && chHasPieces(p)) {                // boş hamle
      q = p;
      q.side = (int8_t)-p.side;
      q.key ^= chZk(CHZ_SIDE);
      if (p.ep >= 0) {
        q.key ^= chZk(CHZ_EP + (p.ep & 7));
        q.ep = -1;
      }
      q.half = (uint8_t)std::min(255, p.half + 1);
      c.rep[c.repN++] = p.key;
      int R = 2 + depth / 4;
      int s = -chAB(q, depth - 1 - R, -beta, -beta + 1, ply + 1, sp, false, false);
      c.repN--;
      if (chStop) return 0;
      if (s >= beta) return CH_ISMATE(s) ? beta : s;
    }
  }
  int n = chGen16(p, c.mv + sp, false);
  chScoreMoves(p, sp, n, ttMove, ply);
  int best = -CH_INF, legal = 0, a0 = alpha;
  uint16_t bestMove = 0;
  c.rep[c.repN++] = p.key;
  for (int i = 0; i < n; i++) {
    uint16_t m = chPick(sp + i, sp + n);
    chMake16(p, m, q);
    if (chInCheck(q, p.side)) continue;
    legal++;
    bool cap = chIsCap(p, m), promo = CM_PR(m) != 0, quiet = !cap && !promo;
    bool gives = chInCheck(q, q.side);
    if (!pv && !inCheck && quiet && !gives && legal > 1 && best > -CH_MATE + 300) {
      if (depth <= 2 && haveStat && stat + 120 + 90 * depth <= alpha) continue;  // boşa harcama budaması
      if (depth <= 3 && legal > 4 + depth * depth * 2) continue;                   // geç hamle budaması
    }
    int nd = depth - 1, s;
    if (legal == 1) s = -chAB(q, nd, -beta, -alpha, ply + 1, sp + n, gives, true);
    else {
      int r = 0;
      if (depth >= 3 && quiet && !inCheck && !gives && legal > 3 && m != c.killer[ply][0] &&
          m != c.killer[ply][1]) {
        r = 1 + (legal > 8) + (depth >= 7 && !pv);
        if (r > nd - 1) r = std::max(0, nd - 1);
      }
      s = -chAB(q, nd - r, -alpha - 1, -alpha, ply + 1, sp + n, gives, true);
      if (s > alpha && r) s = -chAB(q, nd, -alpha - 1, -alpha, ply + 1, sp + n, gives, true);
      if (s > alpha && s < beta) s = -chAB(q, nd, -beta, -alpha, ply + 1, sp + n, gives, true);
    }
    if (chStop) {
      c.repN--;
      return 0;
    }
    if (s > best) {
      best = s;
      bestMove = m;
      if (s > alpha) {
        alpha = s;
        if (s >= beta) {
          if (quiet) {
            if (c.killer[ply][0] != m) {
              c.killer[ply][1] = c.killer[ply][0];
              c.killer[ply][0] = m;
            }
            int16_t& h = c.hist[chPi(p.b[CM_F(m)])][CM_T(m)];
            h = (int16_t)std::min(16000, h + depth * depth);
          }
          break;
        }
      }
    }
  }
  c.repN--;
  if (!legal) return inCheck ? CH_MATED_IN(ply) : 0;
  e.lock = lock;
  e.score = (int16_t)chTTIn(best, ply);
  e.move = bestMove;
  e.depth = (int8_t)depth;
  e.flag = best >= beta ? 2 : (best > a0 ? 1 : 3);
  return best;
}

// Motor belleği: konum tablosu boyu boş belleğe göre (büyükten küçüğe denenir). Müzik oturumunda
// kulaklığın payı korunur: küçük tablo, kısa yığınlar.
struct ChTier {
  uint32_t tt;
  int mv, rep;
};
#ifdef DX_MUSIC
static const ChTier CH_TIERS[] = {{256, 900, 240}, {1, 700, 200}};
#else
static const ChTier CH_TIERS[] = {{4096, 1400, 360}, {2048, 1400, 360}, {1024, 1400, 360}, {512, 1200, 300}, {256, 900, 240}, {1, 700, 200}};
#endif
static uint64_t* chZMem = nullptr;
static uint32_t chTierBytes(const ChTier& t) {
  return (uint32_t)(sizeof(ChCtx) + 8 + t.rep * 8 + t.tt * sizeof(ChTT) + t.mv * 4);
}
static bool chCtxEnsure() {
  if (chCtx) return true;
  for (const ChTier& t : CH_TIERS) {
    uint32_t bytes = chTierBytes(t);
    if (!memAsk(MJ_CHESS, bytes, bytes, nullptr)) continue;
    uint8_t* mem = (uint8_t*)malloc(bytes);
    if (!mem) continue;
    memset(mem, 0, bytes);
    ChCtx* c = (ChCtx*)mem;
    uint8_t* q = mem + ((sizeof(ChCtx) + 7) & ~7u);
    c->rep = (uint64_t*)q;
    q += t.rep * 8;
    c->tt = (ChTT*)q;
    q += t.tt * sizeof(ChTT);
    c->mv = (uint16_t*)q;
    q += t.mv * 2;
    c->ms = (int16_t*)q;
    c->ttN = t.tt;
    c->mvN = t.mv;
    c->repMax = t.rep;
    chCtx = c;
    chCtxBytes = bytes;
#ifndef DX_MUSIC
    // Karma tablosu (6 KB): sığarsa arama hızlanır, sığmazsa sayılar her seferinde hesaplanır
    if (t.tt >= 1024 && memAsk(MJ_CHESS, 793 * 8, 793 * 8, nullptr)) {
      chZMem = (uint64_t*)malloc(793 * 8);
      if (chZMem) {
        for (uint32_t i = 0; i < 793; i++) chZMem[i] = chZf(i);
        chZT = chZMem;
      }
    }
#endif
    return true;
  }
  return false;
}
static void chCtxFree() {
  chZT = nullptr;
  free(chZMem);
  chZMem = nullptr;
  free(chCtx);
  chCtx = nullptr;
  chCtxBytes = 0;
}

static int chWinPct(int cp);
// Kökten derinleşen arama. hist: oyunun bu konuma kadarki karmaları (tekrar için). Dönen: en iyi hamle.
static uint16_t chSearchRoot(const ChPos& root0, const uint64_t* hist, int histN, int maxDepth, uint32_t ms, int noise, int& outScore,
                             bool keepGoing = false) {
  ChCtx& c = *chCtx;
  ChPos root = root0;
  chFix(root);
  uint16_t rm[256];
  int16_t rs[256];
  int rn = 0;
  {
    uint16_t* mv = c.mv;  // hamle yığınının başı geçici
    int n = chGen16(root, mv, false);
    ChPos q;
    for (int i = 0; i < n; i++) {
      chMake16(root, mv[i], q);
      if (!chInCheck(q, root.side)) rm[rn++] = mv[i];
    }
  }
  outScore = 0;
  chInfoDepth = 0;
  chInfoNodes = 0;
  if (!rn) return 0;
  c.repN = 0;
  int from = std::max(0, histN - (c.repMax - chPlyCap - 8));
  for (int i = from; i < histN; i++) c.rep[c.repN++] = hist[i];
  memset(c.killer, 0, sizeof c.killer);
  for (auto& row : c.hist)
    for (auto& h : row) h /= 4;
  chNodes = 0;
  chStop = false;
  uint32_t t0 = millis();
  chDeadline = ms ? t0 + ms : 0;
  if (chDeadline == 0 && ms) chDeadline = 1;
  // Konum belleğindeki hamle öne
  ChTT& e = c.tt[(uint32_t)root.key & (c.ttN - 1)];
  if (e.lock == (uint32_t)(root.key >> 32) && e.move)
    for (int i = 1; i < rn; i++)
      if (rm[i] == e.move) {
        std::swap(rm[0], rm[i]);
        break;
      }
  for (int i = 0; i < rn; i++) rs[i] = -CH_INF;
  uint16_t best = rm[0];
  int bestScore = -CH_INF;
  c.rep[c.repN++] = root.key;
  bool rootCheck = chInCheck(root, root.side);
  for (int d = 1; d <= maxDepth; d++) {
    int alpha = -CH_INF, beta = CH_INF;
    if (d >= 5 && !noise && !CH_ISMATE(bestScore)) {
      alpha = bestScore - 40;
      beta = bestScore + 40;
    }
    int iterBest = -CH_INF;
    uint16_t iterMove = 0;
    for (;;) {
      iterBest = -CH_INF;
      iterMove = 0;
      int a = alpha;
      ChPos q;
      for (int i = 0; i < rn; i++) {
        uint16_t m = rm[i];
        chMake16(root, m, q);
        bool gives = chInCheck(q, q.side);
        int s;
        if (noise) s = -chAB(q, d - 1, -CH_INF, CH_INF, 1, 0, gives, true);
        else if (i == 0) s = -chAB(q, d - 1, -beta, -a, 1, 0, gives, true);
        else {
          s = -chAB(q, d - 1, -a - 1, -a, 1, 0, gives, true);
          if (s > a && s < beta && !chStop) s = -chAB(q, d - 1, -beta, -a, 1, 0, gives, true);
        }
        if (chStop) break;
        if (noise && !CH_ISMATE(s)) s += (int)rnd(noise * 2 + 1) - noise;
        rs[i] = (int16_t)std::max(-CH_INF, std::min(CH_INF, s));
        if (s > iterBest) {
          iterBest = s;
          iterMove = m;
          if (!noise && s > a) a = s;
        }
        if (!noise && s >= beta) break;
      }
      if (chStop || noise) break;
      if ((iterBest <= alpha && alpha > -CH_INF) || (iterBest >= beta && beta < CH_INF)) {  // pencere dışı: tam pencereyle yeniden
        alpha = -CH_INF;
        beta = CH_INF;
        continue;
      }
      break;
    }
    if (chStop) {
      if (iterMove && (iterMove == best || iterBest > bestScore)) {
        best = iterMove;
        bestScore = iterBest;
      }
      break;
    }
    best = iterMove;
    bestScore = iterBest;
    // Sıradaki tur için kök hamleleri puana göre diz (en iyisi başta)
    for (int i = 1; i < rn; i++) {
      uint16_t m = rm[i];
      int16_t s = rs[i];
      int j = i - 1;
      while (j >= 0 && rs[j] < s) {
        rm[j + 1] = rm[j];
        rs[j + 1] = rs[j];
        j--;
      }
      rm[j + 1] = m;
      rs[j + 1] = s;
    }
    for (int i = 0; i < rn; i++)
      if (rm[i] == best && i) {
        std::swap(rm[0], rm[i]);
        std::swap(rs[0], rs[i]);
      }
    e.lock = (uint32_t)(root.key >> 32);
    e.move = best;
    e.score = (int16_t)bestScore;
    e.depth = (int8_t)d;
    e.flag = 1;
    // Beklenen karşılık: en iyi hamleden sonraki konumun bellekteki hamlesi
    {
      ChPos q;
      chMake16(root, best, q);
      ChTT& r = c.tt[(uint32_t)q.key & (c.ttN - 1)];
      chInfoReply = r.lock == (uint32_t)(q.key >> 32) ? r.move : 0;
    }
    chInfoDepth = d;
    chInfoScore = bestScore;
    chInfoBest = best;
    chInfoNodes = chNodes;
    if (keepGoing) continue;
    if (CH_ISMATE(bestScore) && d >= CH_MATE - abs(bestScore) + 1) break;  // mat bulundu
    if (rn == 1 && d >= 2) break;                                          // tek yasal hamle
    if (ms && millis() - t0 > ms * 45 / 100) break;                        // sıradaki tur yetişmez
  }
  c.repN--;
  chInfoNodes = chNodes;
  (void)rootCheck;
  outScore = bestScore;
  return best;
}

// Bilgisayardaki denemeler ve önizleme için: düğüm sınırlı tek arama
static uint16_t chQuickBest(const ChPos& p, int depth, uint32_t cap, int& sc) {
  if (!chCtxEnsure()) return 0;
  chNodeCap = cap;
  uint16_t m = chSearchRoot(p, nullptr, 0, depth, 0, 0, sc);
  chNodeCap = 0;
  return m;
}

