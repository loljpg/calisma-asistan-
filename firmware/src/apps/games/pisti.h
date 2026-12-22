#pragma once
// Pişti: DAXEN'e karşı, 101'e kadar. Yere oynanan kart üstteki kartla aynıysa ya da vale (J) ise
// yerdeki bütün kartlar alınır. Yerde tek kart varken aynısıyla alınırsa pişti (10), vale ile
// valeyi almak çift pişti (20). El sonunda: kart çoğunluğu 3, karo 10'u 3, sinek 2'si 2, her as ve
// her vale 1. Yerde kalanlar son alana gider. DAXEN gördüğü kartları sayar.
#include "cardkit.h"

enum PsPhase : uint8_t { PS_PLAY, PS_HANDEND, PS_GAMEEND };
struct PsSide {
  uint8_t hand[4] = {}, nh = 0;
  uint8_t cards = 0, pisti = 0, pts = 0;  // bu eldeki alınan kart, pişti sayısı, kart puanı (+pişti)
  int score = 0;                          // oyun toplamı
};
struct PsState {
  uint8_t deck[52] = {}, top = 52;
  uint8_t pile[52] = {}, np = 0, hidden = 0;  // hidden: dipteki kapalı kart sayısı (ilk dağıtım)
  PsSide s[2];                                // 0 sen, 1 DAXEN
  bool seen[52] = {};
  int8_t last = -1;  // son alan
  uint8_t turn = 0, starter = 0, phase = PS_PLAY;
  uint8_t aiCard = KG_NONE;  // DAXEN'in son oynadığı (gösterim)
  uint32_t nextAt = 0, flashUntil = 0;
  String flash;
  int hand[2] = {};  // el sonu: bu elden gelen puan
  bool major[2] = {};
};
static PsState ps;
static const int PS_GOAL = 101;

static int psCardPts(uint8_t c) {
  if (c == 2 * 13 + 9) return 3;  // karo 10
  if (c == 3 * 13 + 1) return 2;  // sinek 2
  int r = kgRank(c);
  return r == 0 || r == 10 ? 1 : 0;
}
static uint8_t psPull() { return ps.top < 52 ? ps.deck[ps.top++] : KG_NONE; }
static void psDealHands() {
  for (int k = 0; k < 2; k++) {
    PsSide& p = ps.s[k];
    p.nh = 0;
    for (int i = 0; i < 4 && ps.top < 52; i++) p.hand[p.nh++] = psPull();
  }
}
static void psNewHand() {
  kgDeck(ps.deck);
  kgShuffle(ps.deck, 52);
  ps.top = 0;
  ps.np = 0;
  memset(ps.seen, 0, sizeof ps.seen);
  for (int i = 0; i < 4; i++) ps.pile[ps.np++] = psPull();
  ps.hidden = 3;
  ps.seen[ps.pile[3]] = true;
  for (auto& p : ps.s) p.cards = p.pisti = p.pts = 0;
  ps.last = -1;
  ps.aiCard = KG_NONE;
  ps.turn = ps.starter;
  ps.phase = PS_PLAY;
  ps.flash = "";
  psDealHands();
  if (ps.turn == 1) ps.nextAt = millis() + 700;
}
static void psNewGame() {
  for (auto& p : ps.s) p.score = 0;
  ps.starter = 0;
  psNewHand();
}

// k oyuncusu elindeki i. kartı oynar
static void psPlay(int k, int i) {
  PsSide& p = ps.s[k];
  if (i < 0 || i >= p.nh) return;
  uint8_t c = p.hand[i];
  for (int j = i; j + 1 < p.nh; j++) p.hand[j] = p.hand[j + 1];
  p.nh--;
  ps.seen[c] = true;
  if (k == 1) ps.aiCard = c;
  bool cap = ps.np > 0 && (kgRank(c) == kgRank(ps.pile[ps.np - 1]) || kgRank(c) == 10);
  if (cap) {
    bool pisti = ps.np == 1 && kgRank(c) == kgRank(ps.pile[0]);
    int pts = psCardPts(c);
    for (int j = 0; j < ps.np; j++) pts += psCardPts(ps.pile[j]), ps.seen[ps.pile[j]] = true;
    if (pisti) {
      int bonus = kgRank(c) == 10 ? 20 : 10;
      pts += bonus;
      p.pisti++;
      ps.flash = (k ? "DAXEN pişti +" : "Pişti! +") + String(bonus);
      heroCheer(k ? HC_BAD : HC_GREAT);
    } else {
      ps.flash = (k ? "DAXEN aldı (" : "Aldın (") + String(ps.np + 1) + ")";
      if (!k && ps.np >= 4) heroCheer(HC_GOOD);
    }
    p.cards += ps.np + 1;
    p.pts += pts;
    ps.np = ps.hidden = 0;
    ps.last = k;
  } else {
    ps.pile[ps.np++] = c;
    ps.flash = "";
  }
  ps.flashUntil = millis() + 1600;
  ps.turn = 1 - k;
  if (!ps.s[0].nh && !ps.s[1].nh) {
    if (ps.top < 52) {
      psDealHands();
    } else {  // el bitti: yerde kalan son alana
      if (ps.np && ps.last >= 0) {
        PsSide& l = ps.s[ps.last];
        l.cards += ps.np;
        for (int j = 0; j < ps.np; j++) l.pts += psCardPts(ps.pile[j]);
        ps.np = ps.hidden = 0;
      }
      for (int q = 0; q < 2; q++) {
        ps.major[q] = ps.s[q].cards > ps.s[1 - q].cards;
        ps.hand[q] = ps.s[q].pts + (ps.major[q] ? 3 : 0);
        ps.s[q].score += ps.hand[q];
      }
      bool over = ps.s[0].score >= PS_GOAL || ps.s[1].score >= PS_GOAL;
      ps.phase = over && ps.s[0].score != ps.s[1].score ? PS_GAMEEND : PS_HANDEND;
      if (ps.phase == PS_GAMEEND) {
        kgAdd("ps_oyun");
        if (ps.s[0].score > ps.s[1].score) kgAdd("ps_kaz");
        heroCheer(ps.s[0].score > ps.s[1].score ? HC_WIN : HC_LOSE);
      }
    }
  }
  if (ps.phase == PS_PLAY && ps.turn == 1) ps.nextAt = millis() + 800;
}

// DAXEN'in seçimi: alabiliyorsa alır (pişti önce), değerli yığını valeyle alır; alamıyorsa
// rakibin eşleyemeyeceği (çoğu görülmüş) ve değersiz kartı atar, valeyi saklar.
static int psAiPick() {
  const PsSide& a = ps.s[1];
  if (!a.nh) return -1;
  int top = ps.np ? kgRank(ps.pile[ps.np - 1]) : -1;
  int pilePts = 0;
  for (int j = 0; j < ps.np; j++) pilePts += psCardPts(ps.pile[j]);
  int best = -1, bestScore = -1000;
  for (int i = 0; i < a.nh; i++) {
    int r = kgRank(a.hand[i]), sc;
    if (ps.np && r == top) {
      sc = 100 + (ps.np == 1 ? 50 : 0) + pilePts * 5 + ps.np;  // eşle
    } else if (ps.np && r == 10) {  // vale: yığın değerliyse ya da büyükse
      sc = ps.np == 1 && top != 10 ? -15 : -20 + ps.np * 3 + pilePts * 8;
      if (ps.np >= 5 || pilePts >= 2) sc += 30;
    } else {
      int known = 0;  // bu değerden rakipte olamayacak kartlar: görülenler ve DAXEN'in elindekiler
      for (int s = 0; s < 4; s++) known += ps.seen[s * 13 + r];
      for (int j = 0; j < a.nh; j++) known += kgRank(a.hand[j]) == r && !ps.seen[a.hand[j]];
      int unseen = std::max(0, 4 - known);
      sc = -unseen * 3 - psCardPts(a.hand[i]) * 8 - (r == 10 ? 40 : 0);
      if (ps.np == 0) sc -= unseen * 2;  // boş yere atılan kart pişti verebilir
    }
    if (sc > bestScore) bestScore = sc, best = i;
  }
  return best;
}

// --- Ekran ---
static const int PS_HW = 54, PS_HH = 66, PS_HY = SCR_H - PS_HH - 4, PS_PX = 133, PS_PY = HDR_H + 52, PS_CW = 44, PS_CH = 60;
static int psHandX(int i) { return 160 - (4 * PS_HW + 3 * 8) / 2 + i * (PS_HW + 8); }

static void psDrawTop() {
  fillBg(0, HDR_H, SCR_W, PS_PY - HDR_H - 2);
  const PsSide& a = ps.s[1];
  for (int i = 0; i < a.nh; i++) kgBack(12 + i * 18, HDR_H + 6, 26, 36);
  text("DAXEN", 96, HDR_H + 8, F_SM, C_TEXT, C_BG);
  text(String(a.cards) + " kart" + (a.pisti ? " · " + String(a.pisti) + " pişti" : ""), 96, HDR_H + 28, F_XS, C_TEXT3, C_BG);
  text(String(a.score), 308, HDR_H + 6, F_MD, C_TEXT, C_BG, TR_DATUM);
  text("puan", 308, HDR_H + 28, F_XS, C_TEXT3, C_BG, TR_DATUM);
  if (ps.aiCard != KG_NONE && ps.phase == PS_PLAY) {
    text("oynadı", 238, HDR_H + 28, F_XS, C_TEXT3, C_BG, TR_DATUM);
    kgCard(242, HDR_H + 4, 26, 38, ps.aiCard);
  }
}
static void psDrawMid() {
  fillBg(0, PS_PY - 2, SCR_W, PS_HY - PS_PY);
  // deste
  int left = 52 - ps.top;
  if (left) {
    kgBack(12, PS_PY, PS_CW, PS_CH);
    text(String(left), 34, PS_PY + PS_CH + 2, F_XS, C_TEXT3, C_BG, TC_DATUM);
  }
  // yer
  if (ps.np) {
    for (int j = std::max(0, ps.np - 3); j < ps.np - 1; j++) {
      int off = (ps.np - 1 - j) * 3;
      if (j < ps.hidden) kgBack(PS_PX - off, PS_PY - off, PS_CW, PS_CH);
      else kgCard(PS_PX - off, PS_PY - off, PS_CW, PS_CH, ps.pile[j]);
    }
    kgCard(PS_PX, PS_PY, PS_CW, PS_CH, ps.pile[ps.np - 1]);
    text(String(ps.np) + " kart", PS_PX + PS_CW / 2, PS_PY + PS_CH + 2, F_XS, C_TEXT3, C_BG, TC_DATUM);
  } else {
    kgSlot(PS_PX, PS_PY, PS_CW, PS_CH, "boş");
  }
  // sağ: senin durumun ve kısa ileti
  const PsSide& m = ps.s[0];
  text("Sen " + String(m.score), 308, PS_PY, F_MD, C_TEXT, C_BG, TR_DATUM);
  text(String(m.cards) + " kart" + (m.pisti ? " · " + String(m.pisti) + " pişti" : ""), 308, PS_PY + 22, F_XS, C_TEXT3, C_BG, TR_DATUM);
  if (ps.flash.length() && (int32_t)(ps.flashUntil - millis()) > 0)
    text(fit(ps.flash, F_SM, 124), 308, PS_PY + 42, F_SM, ps.flash.indexOf("DAXEN") >= 0 ? KG_LOSE : KG_WIN, C_BG, TR_DATUM);
  else if (ps.phase == PS_PLAY)
    text(ps.turn == 0 ? "Sıra sende" : "DAXEN düşünüyor…", 308, PS_PY + 42, F_SM, C_TEXT2, C_BG, TR_DATUM);
}
static void psDrawHand() {
  fillBg(0, PS_HY - 2, SCR_W, SCR_H - PS_HY + 2);
  const PsSide& m = ps.s[0];
  for (int i = 0; i < m.nh; i++) kgCard(psHandX(i), PS_HY, PS_HW, PS_HH, m.hand[i]);
}
static void psDrawEnd() {
  fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  bool game = ps.phase == PS_GAMEEND;
  String t = game ? (ps.s[0].score > ps.s[1].score ? "Kazandın!" : "DAXEN kazandı") : "El bitti";
  text(t, 160, HDR_H + 14, F_MD, game ? (ps.s[0].score > ps.s[1].score ? KG_WIN : KG_LOSE) : C_TEXT, C_BG, TC_DATUM);
  const char* who[2] = {"Sen", "DAXEN"};
  for (int k = 0; k < 2; k++) {
    int y = HDR_H + 50 + k * 50;
    const PsSide& p = ps.s[k];
    panel(20, y, 280, 42, C_SURF, C_LINE);
    text(who[k], 32, y + 6, F_MD, C_TEXT, C_SURF);
    text(String(p.cards) + " kart" + (ps.major[k] ? " (+3)" : "") + " · " + String(p.pisti) + " pişti", 32, y + 26, F_XS, C_TEXT2, C_SURF);
    text("+" + String(ps.hand[k]), 230, y + 21, F_MD, C_TEXT2, C_SURF, MR_DATUM);
    text(String(p.score), 290, y + 21, F_MD, C_TEXT, C_SURF, MR_DATUM);
  }
  text(game ? "Oyun 101'e kadar sürdü" : "101'e ulaşan kazanır", 160, HDR_H + 156, F_XS, C_TEXT3, C_BG, TC_DATUM);
  button(90, SCR_H - 40, 140, 32, game ? "Yeni oyun" : "Sonraki el", B_PRIMARY);
}
static void psDraw(bool full) {
  if (full) header("Pişti");
  if (ps.phase != PS_PLAY) return psDrawEnd();
  psDrawTop();
  psDrawMid();
  psDrawHand();
}

static void psTap(int x, int y) {
  if (ps.phase != PS_PLAY) {
    if (y >= SCR_H - 44) {
      if (ps.phase == PS_GAMEEND) psNewGame(), heroCheer(HC_START);
      else {
        ps.starter = 1 - ps.starter;
        psNewHand();
      }
      psDraw(false);
    }
    return;
  }
  if (ps.turn != 0 || y < PS_HY) return;
  for (int i = 0; i < ps.s[0].nh; i++)
    if (inRect(x, y, psHandX(i), PS_HY, PS_HW, PS_HH)) {
      psPlay(0, i);
      psDraw(false);
      return;
    }
}

static void psTick() {
  if (shellOverlayActive()) return;
  if (ps.phase == PS_PLAY && ps.turn == 1 && (int32_t)(millis() - ps.nextAt) >= 0) {
    psPlay(1, psAiPick());
    psDraw(false);
    return;
  }
  if (ps.flash.length() && (int32_t)(millis() - ps.flashUntil) >= 0 && ps.phase == PS_PLAY) {
    ps.flash = "";
    psDrawMid();
  }
}

static void psOpen() {
  heroGameOpen();
  psNewGame();
}

static const App APP_PISTI = {"Pişti", "Pişti", I_CARDS, psOpen, psDraw, psTap, nullptr, nullptr, nullptr, psTick, nullptr, nullptr};
