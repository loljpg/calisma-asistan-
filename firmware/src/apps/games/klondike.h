#pragma once
// Klondike (Solitaire): tek kart çekilir. Dokunma yeter: karta dokununca gidebileceği en iyi yere
// gider (önce temele, sonra sütunlara). Desteye dokun: kart aç; deste bitince açılanlar geri döner.
// Hepsi açılınca "Bitir" kalanları temele dizer. Geri al: son 12 hamle (yalnızca oyun açıkken).
#include "cardkit.h"

struct KlState {
  uint8_t stock[24], ns = 0;  // kapalı deste (üstü sonda)
  uint8_t waste[24], nw = 0;  // açılanlar
  uint8_t found[4] = {};      // temel i (renk i): dizilen kart sayısı
  uint8_t col[7][19], nc[7] = {}, down[7] = {};
  uint16_t moves = 0;
  bool won = false;
};
static KlState kl;
static std::vector<KlState> klUndo;  // açıkken ayrılır, kapanınca bırakılır
static const int KL_UNDO = 12;
static uint32_t klStart = 0, klWonMs = 0, klAutoAt = 0;
static bool klAuto = false;
static String klMsg;
static uint32_t klMsgUntil = 0;

static void klDeal() {
  uint8_t d[52];
  kgDeck(d);
  kgShuffle(d, 52);
  kl = KlState();
  int k = 0;
  for (int c = 0; c < 7; c++) {
    for (int i = 0; i <= c; i++) kl.col[c][kl.nc[c]++] = d[k++];
    kl.down[c] = c;
  }
  while (k < 52) kl.stock[kl.ns++] = d[k++];
  klUndo.clear();
  klStart = millis();
  klWonMs = 0;
  klAuto = false;
  kgAdd("kl_oyun");
}

static bool klFits(uint8_t c, int col) {
  if (!kl.nc[col]) return kgRank(c) == 12;  // boş sütuna yalnızca papaz
  uint8_t t = kl.col[col][kl.nc[col] - 1];
  return kgRed(c) != kgRed(t) && kgRank(c) + 1 == kgRank(t);
}
static bool klFitsFound(uint8_t c) { return kl.found[kgSuit(c)] == kgRank(c); }
static void klSave() {
  if ((int)klUndo.size() >= KL_UNDO) klUndo.erase(klUndo.begin());
  klUndo.push_back(kl);
}
static void klAfter() {
  kl.moves++;
  for (int c = 0; c < 7; c++)
    if (kl.nc[c] && kl.down[c] >= kl.nc[c]) kl.down[c] = kl.nc[c] - 1;  // en üstteki kapalıysa aç
  bool all = true;
  for (int s = 0; s < 4; s++) all &= kl.found[s] == 13;
  if (all && !kl.won) {
    kl.won = true;
    klAuto = false;
    klWonMs = millis() - klStart;
    kgAdd("kl_kaz");
    heroCheer(HC_WIN);
    uint32_t best = kgGet("kl_en", 0);
    if (!best || klWonMs / 1000 < best) kgPut("kl_en", klWonMs / 1000);
  }
}
// Sütun c'nin k. kartından başlayan diziyi taşı: önce temel (tek kartsa), sonra sütunlar
static bool klMoveFromCol(int c, int k) {
  if (k < kl.down[c] || k >= kl.nc[c]) return false;
  uint8_t card = kl.col[c][k];
  int n = kl.nc[c] - k;
  if (n == 1 && klFitsFound(card)) {
    klSave();
    kl.found[kgSuit(card)]++;
    if (!klAuto) heroCheer(HC_GOOD);
    kl.nc[c]--;
    klAfter();
    return true;
  }
  for (int pass = 0; pass < 2; pass++)  // önce dolu sütunlar, sonra boşlar
    for (int t = 0; t < 7; t++) {
      if (t == c || (pass == 0) != (kl.nc[t] > 0) || !klFits(card, t)) continue;
      if (!kl.nc[t] && k == 0) continue;  // papazı bir boş sütundan ötekine taşımak hamle değil
      klSave();
      memcpy(&kl.col[t][kl.nc[t]], &kl.col[c][k], n);
      kl.nc[t] += n;
      kl.nc[c] = k;
      klAfter();
      return true;
    }
  return false;
}
static bool klMoveWaste() {
  if (!kl.nw) return false;
  uint8_t card = kl.waste[kl.nw - 1];
  if (klFitsFound(card)) {
    klSave();
    kl.found[kgSuit(card)]++;
    if (!klAuto) heroCheer(HC_GOOD);
    kl.nw--;
    klAfter();
    return true;
  }
  for (int pass = 0; pass < 2; pass++)
    for (int t = 0; t < 7; t++) {
      if ((pass == 0) != (kl.nc[t] > 0) || !klFits(card, t)) continue;
      klSave();
      kl.col[t][kl.nc[t]++] = card;
      kl.nw--;
      klAfter();
      return true;
    }
  return false;
}
static bool klMoveFound(int s) {  // temelden sütuna geri (nadiren gerekir)
  if (!kl.found[s]) return false;
  uint8_t card = s * 13 + kl.found[s] - 1;
  for (int t = 0; t < 7; t++)
    if (kl.nc[t] && klFits(card, t)) {
      klSave();
      kl.col[t][kl.nc[t]++] = card;
      kl.found[s]--;
      klAfter();
      return true;
    }
  return false;
}
static void klStock() {
  klSave();
  if (kl.ns) kl.waste[kl.nw++] = kl.stock[--kl.ns];
  else {
    if (!kl.nw) return (void)klUndo.pop_back();
    while (kl.nw) kl.stock[kl.ns++] = kl.waste[--kl.nw];
  }
  klAfter();
}
static bool klCanFinish() {
  if (kl.won || kl.ns || kl.nw) return false;
  for (int c = 0; c < 7; c++)
    if (kl.down[c]) return false;
  return true;
}
// Bitir: en küçük uygun kartı temele taşır. false: yapacak bir şey kalmadı
static bool klFinishStep() {
  int bestC = -1, bestR = 99;
  for (int c = 0; c < 7; c++)
    if (kl.nc[c]) {
      uint8_t t = kl.col[c][kl.nc[c] - 1];
      if (klFitsFound(t) && kgRank(t) < bestR) bestR = kgRank(t), bestC = c;
    }
  return bestC >= 0 && klMoveFromCol(bestC, kl.nc[bestC] - 1);
}

// --- Ekran ---
static const int KL_W = 42, KL_H = 56, KL_TOP = HDR_H + 4, KL_TAB = KL_TOP + KL_H + 6;
static int klX(int c) { return 3 + c * 45; }
// Sütun yerleşimi: kapalılar sık, açıklar okunacak kadar aralıklı; uzun sütun sığacak kadar sıkışır
static void klOffsets(int c, int& dOff, int& uOff) {
  int up = kl.nc[c] - kl.down[c];
  dOff = 6;
  int avail = SCR_H - 2 - KL_TAB - KL_H - kl.down[c] * dOff;
  uOff = up > 1 ? std::min(17, avail / (up - 1)) : 17;
  if (uOff < 10 && kl.down[c]) {
    dOff = 3;
    avail = SCR_H - 2 - KL_TAB - KL_H - kl.down[c] * dOff;
    uOff = up > 1 ? std::min(17, avail / (up - 1)) : 17;
  }
}
static int klCardY(int c, int k) {
  int d, u;
  klOffsets(c, d, u);
  return KL_TAB + std::min(k, (int)kl.down[c]) * d + std::max(0, k - kl.down[c]) * u;
}
static void klDrawCol(int c) {
  int x = klX(c);
  fillBg(x, KL_TAB, c == 6 ? SCR_W - x : 45, SCR_H - KL_TAB);  // sağdaki aralık da
  if (!kl.nc[c]) return kgSlot(x, KL_TAB, KL_W, KL_H, "K");
  for (int k = 0; k < kl.nc[c]; k++) {
    int y = klCardY(c, k);
    if (k < kl.down[c]) kgBack(x, y, KL_W, KL_H);
    else kgCard(x, y, KL_W, KL_H, kl.col[c][k]);
  }
}
static String klTime(uint32_t ms) {
  uint32_t s = ms / 1000;
  char b[12];
  snprintf(b, sizeof b, "%u:%02u", (unsigned)(s / 60), (unsigned)(s % 60));
  return b;
}
static void klDrawTop() {
  fillBg(0, KL_TOP, SCR_W, KL_TAB - KL_TOP);
  if (kl.ns) kgBack(klX(0), KL_TOP, KL_W, KL_H);
  else {
    kgSlot(klX(0), KL_TOP, KL_W, KL_H);
    if (kl.nw) drawIcon(I_REPEAT, klX(0) + 11, KL_TOP + 18, 20, C_TEXT3, C_BG);  // açılanlar desteye döner
  }
  if (kl.nw) kgCard(klX(1), KL_TOP, KL_W, KL_H, kl.waste[kl.nw - 1]);
  else kgSlot(klX(1), KL_TOP, KL_W, KL_H);
  for (int s = 0; s < 4; s++) {
    int x = klX(3 + s);
    if (kl.found[s]) kgCard(x, KL_TOP, KL_W, KL_H, s * 13 + kl.found[s] - 1);
    else {
      kgSlot(x, KL_TOP, KL_W, KL_H);
      kgSuitDraw(s, x + KL_W / 2, KL_TOP + KL_H / 2, 7, C_LINE);
    }
  }
  // orta: hamle ve süre ya da kısa ileti
  int cx = klX(2) + KL_W / 2;
  if (klMsg.length() && (int32_t)(klMsgUntil - millis()) > 0) {
    auto ls = wrapText(klMsg, F_XS, 44, 3);
    for (size_t i = 0; i < ls.size(); i++) text(ls[i], cx, KL_TOP + 8 + i * 14, F_XS, C_TEXT2, C_BG, TC_DATUM);
  } else {
    text(String(kl.moves), cx, KL_TOP + 6, F_MD, C_TEXT, C_BG, TC_DATUM);
    text("hamle", cx, KL_TOP + 26, F_XS, C_TEXT3, C_BG, TC_DATUM);
    if (klCanFinish() && !klAuto) button(klX(2) - 2, KL_TOP + KL_H - 18, KL_W + 4, 20, "Bitir", B_PRIMARY);
    else text(klTime(kl.won ? klWonMs : millis() - klStart), cx, KL_TOP + 40, F_XS, C_TEXT2, C_BG, TC_DATUM);
  }
}
static void klDrawWin() {
  panel(40, KL_TAB + 20, 240, 96, C_SURF, C_ACC);
  text("Bitti!", 160, KL_TAB + 34, F_MD, KG_WIN, C_SURF, TC_DATUM);
  text(String(kl.moves) + " hamle · " + klTime(klWonMs), 160, KL_TAB + 60, F_SM, C_TEXT, C_SURF, TC_DATUM);
  uint32_t best = kgGet("kl_en", 0), wins = kgGet("kl_kaz", 0);
  text("En iyi " + klTime(best * 1000) + " · " + String(wins) + ". zafer", 160, KL_TAB + 82, F_XS, C_TEXT2, C_SURF, TC_DATUM);
  text("Yeni oyun: sağ üstte", 160, KL_TAB + 98, F_XS, C_TEXT3, C_SURF, TC_DATUM);
}
static void klDraw(bool full) {
  if (full) {
    header("Klondike");
    headerAction(0, I_REFRESH);
    headerAction(1, I_UNDO, false);
  }
  fillBg(0, HDR_H, SCR_W, KL_TOP - HDR_H);
  fillBg(0, KL_TAB, 3, SCR_H - KL_TAB);
  klDrawTop();
  for (int c = 0; c < 7; c++) klDrawCol(c);
  if (kl.won) klDrawWin();
}
static void klSay(const String& m) {
  klMsg = m;
  klMsgUntil = millis() + 1500;
}

static void klTap(int x, int y) {
  int h = headerHit(x, y);
  if (h == 0) {
    if (kl.won || !kl.moves) return klDeal(), heroCheer(HC_START), klDraw(false);
    menu("Yeni oyun?", {"Yeni oyun", "Vazgeç"}, [](int c) {
      if (c == 0) klDeal(), heroCheer(HC_START);
      klDraw(true);
    });
    return;
  }
  if (h == 1) {
    if (klUndo.empty()) return klSay("Geri alınacak hamle yok"), klDrawTop();
    kl = klUndo.back();
    klUndo.pop_back();
    klAuto = false;
    return klDraw(false);
  }
  if (y < HDR_H || kl.won || klAuto) return;
  bool moved = false;
  int c = constrain((x - 3) / 45, 0, 6);
  if (y < KL_TAB - 2) {
    if (c == 0) klStock(), moved = true;
    else if (c == 1) moved = klMoveWaste();
    else if (c == 2 && klCanFinish() && y >= KL_TOP + KL_H - 22) klAuto = true, klAutoAt = millis(), moved = true;
    else if (c >= 3) moved = klMoveFound(c - 3);
    if (!moved && (c == 1 || c >= 3) && (c == 1 ? kl.nw : kl.found[c - 3])) klSay("Yer yok");
  } else {
    for (int k = kl.nc[c] - 1; k >= 0; k--)  // en üstte görünen kart önce
      if (y >= klCardY(c, k)) {
        if (k < kl.down[c]) break;
        moved = klMoveFromCol(c, k);
        if (!moved) klSay("Yer yok");
        break;
      }
  }
  klDraw(false);
}

static void klTick() {
  if (shellOverlayActive()) return;
  static uint32_t lastSec = 0;
  if (klAuto && (int32_t)(millis() - klAutoAt) >= 0) {
    klAutoAt = millis() + 90;
    if (!klFinishStep()) klAuto = false;
    klDraw(false);
    return;
  }
  if (klMsg.length() && (int32_t)(klMsgUntil - millis()) <= 0) {  // kısa ileti süresi doldu
    klMsg = "";
    klDrawTop();
  }
  if (!kl.won && !klCanFinish() && millis() - lastSec >= 1000) {  // süre
    lastSec = millis();
    klDrawTop();
  }
}

static void klOpen() {
  heroGameOpen();
  klUndo.reserve(KL_UNDO);
  if (!kl.nc[0] && !kl.ns && !kl.nw && !kl.found[0]) klDeal();  // yarım oyun açık kalırken sürer
}
static void klClose() { std::vector<KlState>().swap(klUndo); }

static const App APP_KLON = {"Klondike", "Klondike", I_CARDS, klOpen, klDraw, klTap, nullptr, nullptr, nullptr, klTick, nullptr, klClose};
