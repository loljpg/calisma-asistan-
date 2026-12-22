#pragma once
// 21 (Blackjack): krupiyeye karşı, sanal çiple. Tek deste, az kalınca yeniden karıştırılır.
// Kurallar: krupiye 17'de durur (yumuşak 17'de de), blackjack 3:2 öder, ilk iki kartta ikiye
// katlanabilir. Bölme ve sigorta yok. Çip bitince kasa yeniden 1.000 verir; gerçek para yoktur.
#include "cardkit.h"

enum BjPhase : uint8_t { BJ_BET, BJ_PLAY, BJ_DEALER, BJ_DONE };
enum BjResult : int8_t { BJR_LOSE = -1, BJR_PUSH = 0, BJR_WIN = 1, BJR_BLACKJACK = 2 };
struct BjState {
  uint8_t deck[52], top = 52;
  uint8_t p[12], np = 0, d[12], nd = 0;
  uint32_t chips = 1000, bet = 50;
  bool doubled = false, refill = false;
  uint8_t phase = BJ_BET;
  int8_t result = 0;
  uint32_t nextAt = 0;
};
static BjState bj;
static const uint32_t BJ_START = 1000, BJ_MIN = 10;

// Elin değeri; soft: bir As 11 sayılıyor
static int bjValue(const uint8_t* c, int n, bool* soft = nullptr) {
  int v = 0, aces = 0;
  for (int i = 0; i < n; i++) {
    int r = kgRank(c[i]);
    v += r == 0 ? 11 : r >= 9 ? 10 : r + 1;
    aces += r == 0;
  }
  while (v > 21 && aces) v -= 10, aces--;
  if (soft) *soft = aces > 0;
  return v;
}
static bool bjNatural(const uint8_t* c, int n) { return n == 2 && bjValue(c, n) == 21; }

static uint8_t bjPull() {
  if (bj.top >= 52) {
    kgDeck(bj.deck);
    kgShuffle(bj.deck, 52);
    bj.top = 0;
  }
  return bj.deck[bj.top++];
}

// Sonuç ve ödeme (bahis dağıtırken düşülmüştü)
static void bjSettle(int8_t r) {
  bj.result = r;
  bj.phase = BJ_DONE;
  uint32_t b = bj.bet * (bj.doubled ? 2 : 1);
  if (r == BJR_BLACKJACK) bj.chips += b + b * 3 / 2;
  else if (r == BJR_WIN) bj.chips += 2 * b;
  else if (r == BJR_PUSH) bj.chips += b;
  kgAdd("bj_el");
  if (r > 0) kgAdd("bj_kaz");
  kgPut("bj_cip", bj.chips);
  if (r) heroCheer(r == BJR_BLACKJACK ? HC_WIN : r > 0 ? HC_GREAT : HC_BAD);
}
static void bjResolve() {
  int pv = bjValue(bj.p, bj.np), dv = bjValue(bj.d, bj.nd);
  if (pv > 21) return bjSettle(BJR_LOSE);
  if (dv > 21 || pv > dv) return bjSettle(BJR_WIN);
  bjSettle(pv == dv ? BJR_PUSH : BJR_LOSE);
}

static void bjDeal() {
  if (bj.chips < bj.bet) bj.bet = std::max<uint32_t>(BJ_MIN, bj.chips / BJ_MIN * BJ_MIN);
  if (bj.chips < bj.bet) return;
  if (52 - bj.top < 15) bj.top = 52;  // yeni el için yeterli kart kalmadı: karıştır
  bj.chips -= bj.bet;
  bj.doubled = bj.refill = false;
  bj.np = bj.nd = 0;
  bj.p[bj.np++] = bjPull();
  bj.d[bj.nd++] = bjPull();
  bj.p[bj.np++] = bjPull();
  bj.d[bj.nd++] = bjPull();
  bj.phase = BJ_PLAY;
  bool pn = bjNatural(bj.p, 2), dn = bjNatural(bj.d, 2);
  if (pn || dn) bjSettle(pn && dn ? BJR_PUSH : pn ? BJR_BLACKJACK : BJR_LOSE);
}
static void bjHit() {
  if (bj.phase != BJ_PLAY || bj.np >= 11) return;
  bj.p[bj.np++] = bjPull();
  if (bjValue(bj.p, bj.np) > 21) bjSettle(BJR_LOSE);
  else if (bjValue(bj.p, bj.np) == 21) bj.phase = BJ_DEALER;
}
static void bjStand() {
  if (bj.phase == BJ_PLAY) bj.phase = BJ_DEALER, bj.nextAt = millis() + 350;
}
static bool bjCanDouble() { return bj.phase == BJ_PLAY && bj.np == 2 && bj.chips >= bj.bet; }
static void bjDouble() {
  if (!bjCanDouble()) return;
  bj.chips -= bj.bet;
  bj.doubled = true;
  bj.p[bj.np++] = bjPull();
  if (bjValue(bj.p, bj.np) > 21) bjSettle(BJR_LOSE);
  else bjStand();
}
// Krupiye: 17'ye ulaşana kadar çeker. true: bir adım attı
static bool bjDealerStep() {
  if (bj.phase != BJ_DEALER) return false;
  if (bjValue(bj.d, bj.nd) < 17 && bj.nd < 11) {
    bj.d[bj.nd++] = bjPull();
    return true;
  }
  bjResolve();
  return true;
}

// --- Ekran ---
static const int BJ_CW = 44, BJ_CH = 62, BJ_BAR = 206;
static void bjHand(const uint8_t* c, int n, int y, bool hideSecond) {
  fillBg(0, y, 244, BJ_CH);
  int step = n > 1 ? std::min(32, (232 - 12 - BJ_CW) / (n - 1)) : 0;
  for (int i = 0; i < n; i++) {
    int x = 12 + i * step;
    if (hideSecond && i == 1) kgBack(x, y, BJ_CW, BJ_CH);
    else kgCard(x, y, BJ_CW, BJ_CH, c[i]);
  }
}
static String bjChips(uint32_t v) {
  char b[16];
  mkFmtNum(v, 0, b, sizeof b);
  return b;
}
static void bjDrawTable() {
  bool hide = bj.phase == BJ_PLAY;
  fillBg(0, HDR_H, SCR_W, BJ_BAR - HDR_H);
  if (bj.nd) {
    String dv = hide ? String(bjValue(bj.d, 1)) + " + ?" : String(bjValue(bj.d, bj.nd));
    text("Krupiye · " + dv, 12, HDR_H + 6, F_SM, C_TEXT2, C_BG);
    bjHand(bj.d, bj.nd, HDR_H + 24, hide);
  }
  if (bj.np) {
    bool soft;
    int pv = bjValue(bj.p, bj.np, &soft);
    text("Sen · " + String(pv) + (soft && pv < 21 ? " (yumuşak)" : ""), 12, HDR_H + 92, F_SM, C_TEXT, C_BG);
    bjHand(bj.p, bj.np, HDR_H + 110, false);
  } else {
    text("Bahsini seç, Dağıt'a dokun", 122, HDR_H + 80, F_MD, C_TEXT2, C_BG, MC_DATUM);
  }
  // sağ sütun: çip ve bahis
  text("Çip", 308, HDR_H + 6, F_XS, C_TEXT3, C_BG, TR_DATUM);
  text(bjChips(bj.chips), 308, HDR_H + 20, F_MD, C_TEXT, C_BG, TR_DATUM);
  if (bj.phase != BJ_BET) {
    text("Bahis", 308, HDR_H + 92, F_XS, C_TEXT3, C_BG, TR_DATUM);
    text(bjChips(bj.bet * (bj.doubled ? 2 : 1)), 308, HDR_H + 106, F_MD, C_ACC, C_BG, TR_DATUM);
  }
  if (bj.refill) text("Kasa 1.000 çip verdi", 308, HDR_H + 40, F_XS, C_TEXT2, C_BG, TR_DATUM);
}
static void bjDrawBar() {
  fillBg(0, BJ_BAR, SCR_W, SCR_H - BJ_BAR);
  hline(0, BJ_BAR, SCR_W);
  const int y = BJ_BAR + 4, h = 28;
  if (bj.phase == BJ_BET) {
    button(12, y, 36, h, "−", bj.bet > BJ_MIN ? B_NORMAL : B_DISABLED);
    text(bjChips(bj.bet) + " çip", 90, y + h / 2 + 1, F_MD, C_TEXT, C_BG, MC_DATUM);
    button(132, y, 36, h, "+", bj.bet + BJ_MIN <= bj.chips ? B_NORMAL : B_DISABLED);
    button(200, y, 108, h, "Dağıt", B_PRIMARY);
  } else if (bj.phase == BJ_PLAY) {
    button(12, y, 92, h, "Kart çek", B_PRIMARY);
    button(110, y, 92, h, "Dur");
    button(208, y, 100, h, "İkiye katla", bjCanDouble() ? B_NORMAL : B_DISABLED);
  } else if (bj.phase == BJ_DEALER) {
    text("Krupiye oynuyor…", 12, y + h / 2 + 1, F_MD, C_TEXT2, C_BG, ML_DATUM);
  } else {
    uint32_t b = bj.bet * (bj.doubled ? 2 : 1);
    String m = bj.result == BJR_BLACKJACK ? "Blackjack! +" + bjChips(b * 3 / 2)
               : bj.result == BJR_WIN    ? "Kazandın +" + bjChips(b)
               : bj.result == BJR_PUSH   ? String("Berabere")
               : bjValue(bj.p, bj.np) > 21 ? "21'i geçtin −" + bjChips(b)
                                           : "Kaybettin −" + bjChips(b);
    text(m, 12, y + h / 2 + 1, F_MD, bj.result > 0 ? KG_WIN : bj.result < 0 ? KG_LOSE : C_TEXT, C_BG, ML_DATUM);
    button(208, y, 100, h, "Yeni el", B_PRIMARY);
  }
}
static void bjDraw(bool full) {
  if (full) header("21");
  bjDrawTable();
  bjDrawBar();
}

static void bjNewRound() {
  bj.phase = BJ_BET;
  bj.np = bj.nd = 0;
  if (bj.chips < BJ_MIN) {
    bj.chips = BJ_START;
    bj.refill = true;
    kgPut("bj_cip", bj.chips);
  }
  bj.bet = std::min(bj.bet, bj.chips / BJ_MIN * BJ_MIN);
}

static void bjTap(int x, int y) {
  if (y < BJ_BAR) return;
  uint8_t before = bj.phase;
  if (bj.phase == BJ_BET) {
    if (x < 50) bj.bet = std::max(BJ_MIN, bj.bet - (bj.bet > 100 ? 50 : BJ_MIN));
    else if (x >= 130 && x < 170) bj.bet = std::min(bj.chips / BJ_MIN * BJ_MIN, bj.bet + (bj.bet >= 100 ? 50 : BJ_MIN));
    else if (x >= 200) bjDeal();
    else return;
  } else if (bj.phase == BJ_PLAY) {
    if (x < 106) bjHit();
    else if (x < 206) bjStand();
    else bjDouble();
  } else if (bj.phase == BJ_DONE && x >= 200) {
    bjNewRound();
  } else {
    return;
  }
  if (bj.phase == BJ_DEALER && before != BJ_DEALER) bj.nextAt = millis() + 350;
  bjDraw(false);
}

static void bjTick() {
  if (bj.phase != BJ_DEALER || (int32_t)(millis() - bj.nextAt) < 0 || shellOverlayActive()) return;
  bjDealerStep();
  bj.nextAt = millis() + 450;
  bjDraw(false);
}

static void bjOpen() {
  heroGameOpen();
  bj.chips = kgGet("bj_cip", BJ_START);
  bj.top = 52;
  bjNewRound();
}
static void bjClose() {
  if (bj.phase == BJ_PLAY || bj.phase == BJ_DEALER) {  // yarım el: bahis geri (kaçış ödüllendirilmez, cezalandırılmaz)
    bj.chips += bj.bet * (bj.doubled ? 2 : 1);
    kgPut("bj_cip", bj.chips);
  }
  bj.phase = BJ_BET;
  bj.np = bj.nd = 0;
}

static const App APP_BJ = {"21", "21", I_CARDS, bjOpen, bjDraw, bjTap, nullptr, nullptr, nullptr, bjTick, nullptr, bjClose};
