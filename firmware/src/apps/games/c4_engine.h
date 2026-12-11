#pragma once
// Dört Taş motoru (7 sütun × 6 satır). Kartta da bilgisayarda da aynı kod (Arduino'ya bağlı değil).
// Konum bit tahtası: her sütun 7 bit (6 kare + 1 sınır biti), sütunlar alttan üste. "Kesin çözücü":
// alfa-beta, boş pencereyle ikili arama, konum belleği, kaybettirmeyen hamle süzgeci, tehdit sayısına
// göre sıralama (Pascal Pons'un anlattığı yöntem). Puan: kazanan taraf için (43 - toplam taş)/2 kadar;
// erken kazanç daha yüksek, 0 berabere.
#include <stdint.h>
#include <string.h>

static const int C4_W = 7, C4_H = 6;
static const int C4_MIN = -(C4_W * C4_H) / 2 + 3, C4_MAX = (C4_W * C4_H + 1) / 2 - 3;

static inline uint64_t c4Bottom(int col) { return 1ULL << (col * (C4_H + 1)); }
static inline uint64_t c4Top(int col) { return 1ULL << (C4_H - 1 + col * (C4_H + 1)); }
static inline uint64_t c4Col(int col) { return ((1ULL << C4_H) - 1) << (col * (C4_H + 1)); }
static const uint64_t C4_BOTTOM = 0x0040810204081ULL;              // her sütunun alt biti
static const uint64_t C4_BOARD = C4_BOTTOM * ((1ULL << C4_H) - 1);  // 42 kare

struct C4Pos {
  uint64_t cur;   // sıradaki oyuncunun taşları
  uint64_t mask;  // dolu kareler
  int moves;      // oynanan taş sayısı
};

static inline bool c4CanPlay(const C4Pos& p, int col) { return (p.mask & c4Top(col)) == 0; }
static inline void c4PlayBit(C4Pos& p, uint64_t mv) {
  p.cur ^= p.mask;
  p.mask |= mv;
  p.moves++;
}
static inline void c4Play(C4Pos& p, int col) { c4PlayBit(p, (p.mask + c4Bottom(col)) & c4Col(col)); }
static inline uint64_t c4Key(const C4Pos& p) { return p.cur + p.mask; }  // konumu tek değerle anlatır

// pos'un oyuncusunun bir taş daha koyunca dört yapacağı boş kareler
static inline uint64_t c4WinSpots(uint64_t pos, uint64_t mask) {
  // dikey
  uint64_t r = (pos << 1) & (pos << 2) & (pos << 3);
  // yatay
  uint64_t p = (pos << (C4_H + 1)) & (pos << 2 * (C4_H + 1));
  r |= p & (pos << 3 * (C4_H + 1));
  r |= p & (pos >> (C4_H + 1));
  p = (pos >> (C4_H + 1)) & (pos >> 2 * (C4_H + 1));
  r |= p & (pos << (C4_H + 1));
  r |= p & (pos >> 3 * (C4_H + 1));
  // çapraz 1
  p = (pos << C4_H) & (pos << 2 * C4_H);
  r |= p & (pos << 3 * C4_H);
  r |= p & (pos >> C4_H);
  p = (pos >> C4_H) & (pos >> 2 * C4_H);
  r |= p & (pos << C4_H);
  r |= p & (pos >> 3 * C4_H);
  // çapraz 2
  p = (pos << (C4_H + 2)) & (pos << 2 * (C4_H + 2));
  r |= p & (pos << 3 * (C4_H + 2));
  r |= p & (pos >> (C4_H + 2));
  p = (pos >> (C4_H + 2)) & (pos >> 2 * (C4_H + 2));
  r |= p & (pos << (C4_H + 2));
  r |= p & (pos >> 3 * (C4_H + 2));
  return r & (C4_BOARD ^ mask);
}
static inline uint64_t c4Possible(const C4Pos& p) { return (p.mask + C4_BOTTOM) & C4_BOARD; }
static inline uint64_t c4MyWins(const C4Pos& p) { return c4WinSpots(p.cur, p.mask); }
static inline uint64_t c4OppWins(const C4Pos& p) { return c4WinSpots(p.cur ^ p.mask, p.mask); }
static inline bool c4CanWinNext(const C4Pos& p) { return c4MyWins(p) & c4Possible(p); }
static inline bool c4WinsWith(const C4Pos& p, int col) { return c4MyWins(p) & c4Possible(p) & c4Col(col); }
static inline int c4Pop(uint64_t m) {
  int c = 0;
  for (; m; c++) m &= m - 1;
  return c;
}
// Karşının hemen kazanmasına izin vermeyen hamleler (bit)
static inline uint64_t c4NonLosing(const C4Pos& p) {
  uint64_t poss = c4Possible(p), opp = c4OppWins(p), forced = poss & opp;
  if (forced) {
    if (forced & (forced - 1)) return 0;  // iki yerden tehdit: kaybedildi
    poss = forced;
  }
  return poss & ~(opp >> 1);  // karşının kazanacağı karenin altına oynama
}
static inline int c4MoveScore(const C4Pos& p, uint64_t mv) { return c4Pop(c4WinSpots(p.cur | mv, p.mask)); }
static inline bool c4Won(uint64_t pos) {  // pos'ta dört var mı
  uint64_t m = pos & (pos >> (C4_H + 1));
  if (m & (m >> 2 * (C4_H + 1))) return true;
  m = pos & (pos >> C4_H);
  if (m & (m >> 2 * C4_H)) return true;
  m = pos & (pos >> (C4_H + 2));
  if (m & (m >> 2 * (C4_H + 2))) return true;
  m = pos & (pos >> 1);
  if (m & (m >> 2)) return true;
  return false;
}

// Konum belleği: 32 bit kayıt = anahtarın üst 24 biti + 8 bit değer (değer üst sınırdır)
struct C4Solver {
  uint32_t* tt = nullptr;
  uint32_t ttN = 0;  // 2'nin kuvveti
  uint64_t nodes = 0, nodeCap = 0;
  bool stop = false;
  bool (*stopFn)() = nullptr;  // süre / iptal denetimi (her 4096 düğümde)

  void ttClear() {
    if (tt) memset(tt, 0, ttN * 4);
  }
  inline uint32_t ttGet(uint64_t key) const {
    uint32_t e = tt[key & (ttN - 1)];
    return (e >> 8) == ((uint32_t)(key >> 16) & 0xFFFFFF) ? (e & 0xFF) : 0;
  }
  inline void ttPut(uint64_t key, int v) { tt[key & (ttN - 1)] = ((uint32_t)(key >> 16) & 0xFFFFFF) << 8 | (uint8_t)v; }

  int negamax(const C4Pos& p, int alpha, int beta) {
    nodes++;
    if ((nodes & 4095) == 0 && ((nodeCap && nodes >= nodeCap) || (stopFn && stopFn()))) stop = true;
    if (stop) return 0;
    uint64_t next = c4NonLosing(p);
    if (!next) return -(C4_W * C4_H - p.moves) / 2;
    if (p.moves >= C4_W * C4_H - 2) return 0;
    int mn = -(C4_W * C4_H - 2 - p.moves) / 2;
    if (alpha < mn) {
      alpha = mn;
      if (alpha >= beta) return alpha;
    }
    int mx = (C4_W * C4_H - 1 - p.moves) / 2;
    uint64_t key = c4Key(p);
    if (int v = ttGet(key)) mx = v + C4_MIN - 1;
    if (beta > mx) {
      beta = mx;
      if (alpha >= beta) return beta;
    }
    // Sıralama: ortadan kenara, sonra açtığı tehdit sayısı
    static const int ORDER[7] = {3, 2, 4, 1, 5, 0, 6};
    uint64_t mv[7];
    int sc[7], n = 0;
    for (int i = 0; i < 7; i++) {
      uint64_t m = next & c4Col(ORDER[i]);
      if (!m) continue;
      int s = c4MoveScore(p, m);
      int j = n++;
      while (j && sc[j - 1] < s) {
        mv[j] = mv[j - 1];
        sc[j] = sc[j - 1];
        j--;
      }
      mv[j] = m;
      sc[j] = s;
    }
    for (int i = 0; i < n; i++) {
      C4Pos q = p;
      c4PlayBit(q, mv[i]);
      int s = -negamax(q, -beta, -alpha);
      if (stop) return 0;
      if (s >= beta) return s;
      if (s > alpha) alpha = s;
    }
    ttPut(key, alpha - C4_MIN + 1);
    return alpha;
  }

  // Kesin değer (sıradaki oyuncu açısından). stop olursa geçersiz.
  int solve(const C4Pos& p, bool weak = false) {
    if (c4CanWinNext(p)) return (C4_W * C4_H + 1 - p.moves) / 2;
    int mn = -(C4_W * C4_H - p.moves) / 2, mx = (C4_W * C4_H + 1 - p.moves) / 2;
    if (weak) {
      mn = -1;
      mx = 1;
    }
    while (mn < mx) {
      int med = mn + (mx - mn) / 2;
      if (med <= 0 && mn / 2 < med) med = mn / 2;
      else if (med >= 0 && mx / 2 > med) med = mx / 2;
      int r = negamax(p, med, med + 1);
      if (stop) return 0;
      if (r <= med) mx = r;
      else mn = r;
    }
    return mn;
  }
};

// ---------------------------------------------------------------------------
// Derinlik sınırlı arama (erken oyunda kesin çözüm kartın gücünü aşar). Değerlendirme: tehdit
// kareleri (dört yapacak boş kareler); ilk başlayan tek sıralardaki (1, 3, 5), ikinci başlayan çift
// sıralardaki tehditten çok kazanır (oyun sonunda sıra kimde olacak: zugzwang); ortadaki taşlar.
// ---------------------------------------------------------------------------
static const uint64_t C4_ROW_ODD = C4_BOTTOM * 0x15ULL;   // alttan 1., 3., 5. sıra
static const uint64_t C4_ROW_EVEN = C4_BOTTOM * 0x2AULL;  // 2., 4., 6. sıra
static int c4Heur(const C4Pos& p) {
  uint64_t me = c4WinSpots(p.cur, p.mask), op = c4WinSpots(p.cur ^ p.mask, p.mask);
  bool first = (p.moves & 1) == 0;  // sıradaki oyuncu ilk başlayan mı
  uint64_t myGood = first ? C4_ROW_ODD : C4_ROW_EVEN, opGood = first ? C4_ROW_EVEN : C4_ROW_ODD;
  int s = 10 * c4Pop(me & myGood) + 4 * c4Pop(me & ~myGood) - 10 * c4Pop(op & opGood) - 4 * c4Pop(op & ~opGood);
  // Aynı sütunda üst üste iki tehdit (biri doldurunca öbürü kazanır)
  if (me & (me >> 1)) s += 12;
  if (op & (op >> 1)) s -= 12;
  uint64_t mine = p.cur, his = p.cur ^ p.mask;
  s += (c4Pop(mine & c4Col(3)) - c4Pop(his & c4Col(3))) * 3;
  s += (c4Pop(mine & (c4Col(2) | c4Col(4))) - c4Pop(his & (c4Col(2) | c4Col(4))));
  return s;
}

static const int C4_WIN = 10000;
struct C4Engine {
  struct Ent {
    uint32_t lock;
    int16_t score;
    int8_t depth;
    uint8_t flag;  // alt 2 bit: 1 kesin, 2 alt, 3 üst; üst 3 bit: en iyi sütun + 1
  };
  Ent* tt = nullptr;
  uint32_t ttN = 0;
  uint64_t nodes = 0, nodeCap = 0;
  bool stop = false;
  bool (*stopFn)() = nullptr;
  int depthDone = 0, lastScore = 0;

  int search(const C4Pos& p, int depth, int alpha, int beta, int ply) {
    nodes++;
    if ((nodes & 2047) == 0 && ((nodeCap && nodes >= nodeCap) || (stopFn && stopFn()))) stop = true;
    if (stop) return 0;
    if (c4CanWinNext(p)) return C4_WIN - ply;  // hemen kazanır
    uint64_t next = c4NonLosing(p);
    if (!next) return -(C4_WIN - ply - 1);  // her hamle kaybettirir
    if (p.moves >= C4_W * C4_H - 2) return 0;
    if (depth <= 0) return c4Heur(p);
    uint64_t key = c4Key(p);
    Ent& e = tt[key & (ttN - 1)];
    uint32_t lock = (uint32_t)(key >> 20);
    int ttCol = -1;
    if (e.lock == lock && (e.flag & 3)) {
      ttCol = (e.flag >> 2) - 1;
      if (e.depth >= depth) {
        int f = e.flag & 3, sc = e.score;
        if (f == 1 || (f == 2 && sc >= beta) || (f == 3 && sc <= alpha)) return sc;
      }
    }
    static const int ORDER[7] = {3, 2, 4, 1, 5, 0, 6};
    int cols[7], sc[7], n = 0;
    for (int i = 0; i < 7; i++) {
      int c = ORDER[i];
      uint64_t m = next & c4Col(c);
      if (!m) continue;
      int s = c == ttCol ? 1000 : c4MoveScore(p, m) * 4 + (3 - (c > 3 ? c - 3 : 3 - c));
      int j = n++;
      while (j && sc[j - 1] < s) {
        cols[j] = cols[j - 1];
        sc[j] = sc[j - 1];
        j--;
      }
      cols[j] = c;
      sc[j] = s;
    }
    int a0 = alpha, best = -C4_WIN * 2, bestCol = cols[0];
    for (int i = 0; i < n; i++) {
      C4Pos q = p;
      c4PlayBit(q, next & c4Col(cols[i]));
      int s;
      if (i == 0) s = -search(q, depth - 1, -beta, -alpha, ply + 1);
      else {
        s = -search(q, depth - 1, -alpha - 1, -alpha, ply + 1);
        if (s > alpha && s < beta) s = -search(q, depth - 1, -beta, -alpha, ply + 1);
      }
      if (stop) return 0;
      if (s > best) {
        best = s;
        bestCol = cols[i];
      }
      if (s > alpha) alpha = s;
      if (alpha >= beta) break;
    }
    e.lock = lock;
    e.score = (int16_t)best;
    e.depth = (int8_t)depth;
    e.flag = (uint8_t)((best >= beta ? 2 : best > a0 ? 1 : 3) | (bestCol + 1) << 2);
    return best;
  }

  // Derinleşen arama; sütun döner. maxDepth'e ya da sınıra kadar.
  int best(const C4Pos& p, int maxDepth) {
    stop = false;
    nodes = 0;
    depthDone = 0;
    for (int c = 0; c < 7; c++)
      if (c4CanPlay(p, c) && c4WinsWith(p, c)) {
        lastScore = C4_WIN;
        return c;
      }
    uint64_t next = c4NonLosing(p);
    int fallback = -1;
    static const int ORDER[7] = {3, 2, 4, 1, 5, 0, 6};
    for (int i = 0; i < 7 && fallback < 0; i++)
      if (c4CanPlay(p, ORDER[i])) fallback = ORDER[i];
    if (!next) {  // kaybedildi: en geç kaybettireni değil, ilk geçerliyi
      lastScore = -C4_WIN;
      return fallback;
    }
    if (!(next & (next - 1))) {  // tek kaybettirmeyen hamle
      for (int c = 0; c < 7; c++)
        if (next & c4Col(c)) return c;
    }
    int bestCol = fallback;
    for (int i = 0; i < 7; i++)
      if (next & c4Col(ORDER[i])) {
        bestCol = ORDER[i];
        break;
      }
    int empty = C4_W * C4_H - p.moves;
    for (int d = 1; d <= maxDepth && d <= empty; d++) {
      int alpha = -C4_WIN * 2, beta = C4_WIN * 2, iterBest = -C4_WIN * 2, iterCol = -1;
      int order[7], n = 0;  // önceki turun en iyisi önce
      order[n++] = bestCol;
      for (int i = 0; i < 7; i++)
        if (ORDER[i] != bestCol && (next & c4Col(ORDER[i]))) order[n++] = ORDER[i];
      for (int i = 0; i < n; i++) {
        C4Pos q = p;
        c4PlayBit(q, next & c4Col(order[i]));
        int s;
        if (i == 0) s = -search(q, d - 1, -beta, -alpha, 1);
        else {
          s = -search(q, d - 1, -alpha - 1, -alpha, 1);
          if (s > alpha && !stop) s = -search(q, d - 1, -beta, -alpha, 1);
        }
        if (stop) break;
        if (s > iterBest) {
          iterBest = s;
          iterCol = order[i];
        }
        if (s > alpha) alpha = s;
      }
      if (stop) {
        if (iterCol >= 0 && depthDone && iterBest > lastScore && iterCol != bestCol) {  // yarım turda daha iyisi
          bestCol = iterCol;
          lastScore = iterBest;
        }
        break;
      }
      bestCol = iterCol;
      lastScore = iterBest;
      depthDone = d;
      if (iterBest >= C4_WIN - 100 || iterBest <= -C4_WIN + 100) break;  // sonuç belli
    }
    return bestCol;
  }
};

// Kesin çözüm (sınırla) + yetmezse derinlik sınırlı arama. Dönen sütun; exact true ise sonuç kesin
// (score: kesin değer, >0 kazanç). heurPhase: kesin çözüm yetmeyip aramaya geçerken çağrılır (cihaz
// süre sınırını orada uzatır: ilk yarı çözücünün, ikinci yarı aramanın).
static int c4Choose(C4Engine& E, C4Solver& S, const C4Pos& p, uint64_t nodeCap, bool& exact, int& score,
                    void (*heurPhase)() = nullptr) {
  exact = false;
  for (int c = 0; c < 7; c++)
    if (c4CanPlay(p, c) && c4WinsWith(p, c)) {
      exact = true;
      score = (C4_W * C4_H + 1 - p.moves) / 2;
      return c;
    }
  uint64_t next = c4NonLosing(p);
  if (next && (next & (next - 1)) && p.moves >= 10) {
    // Kesin: her kaybettirmeyen hamlenin değeri (ortadan kenara), bütçenin yarısıyla
    static const int ORDER[7] = {3, 2, 4, 1, 5, 0, 6};
    S.nodes = 0;
    S.nodeCap = nodeCap / 2;
    S.stop = false;
    int bestC = -1, bestV = -100;
    for (int i = 0; i < 7 && !S.stop; i++) {
      int c = ORDER[i];
      if (!(next & c4Col(c))) continue;
      C4Pos q = p;
      c4PlayBit(q, next & c4Col(c));
      int v = -S.solve(q);
      if (S.stop) break;
      if (v > bestV) {
        bestV = v;
        bestC = c;
      }
    }
    if (!S.stop && bestC >= 0) {
      exact = true;
      score = bestV;
      return bestC;
    }
  }
  if (heurPhase) heurPhase();
  E.nodeCap = nodeCap;
  int c = E.best(p, 42);
  score = E.lastScore;
  return c;
}
