// Mat Bulmacası üreticisi (bilgisayarda çalışır, kart için değil).
// Kendi kendine oynayan motorun (gürültülü, kısa süreli) oyunlarından, motorun "n hamlede mat" dediği
// konumları toplar; her birini kesin mat aramasıyla (chess_mate.h) doğrular:
//  - en kısa mat tam n hamle (n-1'de yok),
//  - ilk hamle (anahtar) TEK: başka hiçbir hamle n hamlede matı zorlamaz,
//  - savunanın yalnız şahı kalmamış olmalı (sıkıcı konumlar elenir).
//   g++ -O2 -o chess_puzzles tools/chess_puzzles.cpp
//   ./chess_puzzles <tohum> <oyun> > p.txt     satır: dizilim sıra n anahtar(uci)
//   python3 tools/chess_puzzles_h.py p*.txt > src/apps/games/chpuz_data.h
#include <cstdint>
#include <cstring>
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <chrono>
#include <string>
#include <set>
struct Proc {
  volatile bool killReq = false;
};
static uint32_t millis() {
  using namespace std::chrono;
  return (uint32_t)duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}
static uint32_t rnd(uint32_t n) { return n ? (uint32_t)rand() % n : 0; }
enum { MJ_CHESS = 3 };
static bool memAsk(uint8_t, uint32_t, uint32_t, void*) { return true; }
#include "../src/apps/games/chess_mate.h"

static std::string place(const ChPos& p) {
  std::string s;
  for (int r = 0; r < 8; r++) {
    int e = 0;
    for (int c = 0; c < 8; c++) {
      int8_t v = p.b[r * 8 + c];
      if (!v) {
        e++;
        continue;
      }
      if (e) s += (char)('0' + e), e = 0;
      s += "?PNBRQK"[abs(v)] + (v < 0 ? 32 : 0);
    }
    if (e) s += (char)('0' + e);
    if (r < 7) s += '/';
  }
  return s;
}
static std::string uci(uint16_t m) {
  std::string s;
  s += (char)('a' + CM_F(m) % 8);
  s += (char)('8' - CM_F(m) / 8);
  s += (char)('a' + CM_T(m) % 8);
  s += (char)('8' - CM_T(m) / 8);
  if (CM_PR(m)) s += "?pnbrqk"[CM_PR(m)];
  return s;
}
static int legal(const ChPos& p, uint16_t* out) {
  uint16_t mv[256];
  int k = chGen16(p, mv, false), n = 0;
  ChPos q;
  for (int i = 0; i < k; i++) {
    chMake16(p, mv[i], q);
    if (!chInCheck(q, p.side)) out[n++] = mv[i];
  }
  return n;
}
static int material(const ChPos& p, int side, bool& onlyKing) {
  static const int V[7] = {0, 1, 3, 3, 5, 9, 0};
  int s = 0;
  onlyKing = true;
  for (int i = 0; i < 64; i++)
    if (p.b[i] && (p.b[i] > 0) == (side > 0)) {
      s += V[abs(p.b[i])];
      if (abs(p.b[i]) != CP_K) onlyKing = false;
    }
  return s;
}

int main(int argc, char** argv) {
  int seed = argc > 1 ? atoi(argv[1]) : 1, games = argc > 2 ? atoi(argv[2]) : 50;
  srand(seed);
  chCtxEnsure();
  std::set<uint64_t> seen;
  int found[4] = {0, 0, 0, 0};
  for (int g = 0; g < games; g++) {
    ChPos p;
    chInit(p);
    std::vector<uint64_t> hist;
    int open = 4 + (int)rnd(7);
    bool over = false;
    for (int ply = 0; ply < 220 && !over; ply++) {
      uint16_t lm[256];
      int ln = legal(p, lm);
      if (!ln || p.half >= 100) break;
      uint16_t m;
      int sc = 0;
      if (ply < open) m = lm[rnd(ln)];
      else {
        int noise = (int)rnd(120);
        chNodeCap = 0;
        m = chSearchRoot(p, hist.data(), (int)hist.size(), 64, 15 + rnd(30), noise, sc);
        // motor "mat görüyorum" dedi: kesin doğrula
        if (sc >= CH_MATE - 6 && !seen.count(p.key)) {
          seen.insert(p.key);
          ChPos t = p;
          t.castle = 0;  // bulmacada rok ve geçerken alma yok
          t.ep = -1;
          t.half = 0;
          chFix(t);
          bool loneK;
          material(t, -t.side, loneK);
          int nMin = 0;
          chMtCap = 30000000;
          for (int n = 1; n <= 3 && !nMin; n++) {
            chMtNodes = 0;
            chMtStop = false;
            if (chMateIn(t, n)) nMin = n;
            if (chMtStop) break;
          }
          if (nMin && !loneK && !chMtStop) {
            int keys = 0;
            uint16_t key = 0;
            for (int i = 0; i < ln && keys < 2; i++) {
              chMtNodes = 0;
              chMtStop = false;
              if (chMoveMates(t, lm[i], nMin)) {
                keys++;
                key = lm[i];
              }
              if (chMtStop) keys = 9;
            }
            if (keys == 1 && ln > 1) {
              found[nMin]++;
              printf("%s %c %d %s\n", place(t).c_str(), t.side == 1 ? 'w' : 'b', nMin, uci(key).c_str());
              fflush(stdout);
            }
          }
        }
      }
      hist.push_back(p.key);
      ChPos q;
      chMake16(p, m, q);
      p = q;
    }
    fprintf(stderr, "oyun %d: mat1 %d mat2 %d mat3 %d\n", g + 1, found[1], found[2], found[3]);
  }
}
