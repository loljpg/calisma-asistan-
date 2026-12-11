#pragma once
// Kesin mat arama (Mat Bulmacası): "sıradaki taraf en çok n hamlede mat eder mi". Değerlendirme yok,
// yalnız kurallar: saldıranın bir hamlesi, savunanın bütün cevaplarına karşı matı sürdürmeli. Pat mat
// sayılmaz. Bulmaca üretici (tools/chess_puzzles.cpp) de bunu kullanır; cihazda en çok n = 2 aranır.
#include "chess_engine.h"

static const int CH_MAXMV = 256;  // sahte-yasal hamle üst sınırı (chLegal ile aynı)

static uint32_t chMtNodes = 0, chMtCap = 0;
static bool chMtStop = false;

static bool chHasLegal(const ChPos& p) {
  uint16_t mv[CH_MAXMV];
  int k = chGen16(p, mv, false);
  ChPos q;
  for (int i = 0; i < k; i++) {
    chMake16(p, mv[i], q);
    if (!chInCheck(q, p.side)) return true;
  }
  return false;
}
static bool chMated(const ChPos& p) { return chInCheck(p, p.side) && !chHasLegal(p); }

static bool chMateIn(const ChPos& p, int n);
// Savunan oynar: her cevaptan sonra saldıran n hamlede mat ediyor mu (cevap yoksa: matsa evet, patsa hayır)
static bool chDefendAll(const ChPos& q, int n) {
  uint16_t mv[CH_MAXMV];
  int k = chGen16(q, mv, false);
  ChPos r;
  bool any = false;
  for (int i = 0; i < k; i++) {
    chMake16(q, mv[i], r);
    if (chInCheck(r, q.side)) continue;
    any = true;
    if (!chMateIn(r, n)) return false;
    if (chMtStop) return false;
  }
  return any || chInCheck(q, q.side);
}
// Saldıran oynar: önce şah çeken hamleler (matların çoğu onlarla)
static bool chMateIn(const ChPos& p, int n) {
  if (chMtStop || n <= 0) return false;
  if (chMtCap && ++chMtNodes > chMtCap) {
    chMtStop = true;
    return false;
  }
  uint16_t mv[CH_MAXMV];
  int k = chGen16(p, mv, false);
  ChPos q;
  for (int pass = 0; pass < 2; pass++)
    for (int i = 0; i < k; i++) {
      chMake16(p, mv[i], q);
      if (chInCheck(q, p.side)) continue;
      bool chk = chInCheck(q, q.side);
      if (chk != (pass == 0)) continue;
      if (n == 1) {
        if (chk && !chHasLegal(q)) return true;
        continue;
      }
      if (chDefendAll(q, n - 1)) return true;
      if (chMtStop) return false;
    }
  return false;
}
// Saldıranın m hamlesi n hamlede (bu hamle dahil) matı zorlar mı
static bool chMoveMates(const ChPos& p, uint16_t m, int n) {
  ChPos q;
  chMake16(p, m, q);
  if (chInCheck(q, p.side)) return false;
  if (n == 1) return chMated(q);
  if (!chHasLegal(q)) return chInCheck(q, q.side);
  return chDefendAll(q, n - 1);
}

// Bulmaca konumu: FEN'in taş dizilimi kısmı ("r1bqk2r/…") ve sıra. Rok ve geçerken alma yok.
static bool chFromPlace(const char* s, int8_t side, ChPos& p) {
  memset(&p, 0, sizeof p);
  p.ep = -1;
  p.side = side;
  int sq = 0;
  for (; *s && *s != ' ' && sq <= 64; s++) {
    if (*s == '/') continue;
    if (*s >= '1' && *s <= '8') {
      sq += *s - '0';
      continue;
    }
    int t = 0;
    switch (*s | 0x20) {
      case 'p': t = CP_P; break;
      case 'n': t = CP_N; break;
      case 'b': t = CP_B; break;
      case 'r': t = CP_R; break;
      case 'q': t = CP_Q; break;
      case 'k': t = CP_K; break;
      default: return false;
    }
    if (sq >= 64) return false;
    p.b[sq++] = (int8_t)(*s >= 'a' ? -t : t);
  }
  if (sq != 64) return false;
  chFix(p);
  return p.ksq[0] >= 0 && p.ksq[1] >= 0;
}
