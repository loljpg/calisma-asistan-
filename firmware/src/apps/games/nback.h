#pragma once
// N-geri: ekranda sırayla kareler (ve çiftte sayılar) belirir. Şimdiki, n adım önceki ile aynıysa
// ilgili düğmeye basarsın. Tur sonunda isabet %80 ve üstüyse n bir artar, %50'nin altındaysa azalır.
// Bilinen en yorucu çalışan bellek alıştırmalarından. En yüksek n saklanır.
#include "zeka.h"

static const int NB_TRIAL = 2500, NB_SHOW = 600;  // deneme süresi, görünme süresi (ms)
static uint8_t nbN = 2, nbDual = 1;   // n, çift (konum + sayı)
static uint8_t nbState = 0;           // 0 hazır, 1 oynanıyor, 2 tur sonu
static uint8_t nbPos[40], nbNum[40];
static int nbLen = 0, nbIdx = -1;
static bool nbPressP = false, nbPressN = false;
static int nbHit = 0, nbMiss = 0, nbFalse = 0, nbTotal = 0;
static int nbLastPct = 0, nbPrevN = 2;
static uint32_t nbAt = 0;
static const int NB_GX = 12, NB_GY = HDR_H + 18, NB_CS = 62;

static void nbMake() {
  nbLen = 20 + nbN;
  for (int i = 0; i < nbLen; i++) {
    nbPos[i] = (uint8_t)rnd(9);
    nbNum[i] = (uint8_t)(1 + rnd(9));
    if (i >= nbN) {  // ~%30 hedef her kipte
      if (rnd(10) < 3) nbPos[i] = nbPos[i - nbN];
      else if (nbPos[i] == nbPos[i - nbN]) nbPos[i] = (uint8_t)((nbPos[i] + 1 + rnd(8)) % 9);
      if (rnd(10) < 3) nbNum[i] = nbNum[i - nbN];
      else if (nbNum[i] == nbNum[i - nbN]) nbNum[i] = (uint8_t)(1 + (nbNum[i] + rnd(8)) % 9);
    }
  }
}

static void nbDrawGrid(bool lit) {
  for (int i = 0; i < 9; i++) {
    int x = NB_GX + (i % 3) * NB_CS, y = NB_GY + (i / 3) * NB_CS;
    bool on = lit && nbIdx >= 0 && nbPos[nbIdx] == i;
    tft.fillRoundRect(x, y, NB_CS - 6, NB_CS - 6, 6, on ? C_ACC : C_SURF);
    if (on && nbDual) text(String(nbNum[nbIdx]), x + (NB_CS - 6) / 2, y + (NB_CS - 6) / 2 + 1, F_LG, C_BG, C_ACC, MC_DATUM);
  }
}
static void nbDrawButtons() {
  int x = 210, w = 102;
  fillBg(x, HDR_H + 40, w, 160);
  button(x, HDR_H + 44, w, 60, "Konum", nbPressP ? B_ON : B_NORMAL);
  if (nbDual) button(x, HDR_H + 114, w, 60, "Sayı", nbPressN ? B_ON : B_NORMAL);
}
static void nbDrawTop() {
  fillBg(200, HDR_H, SCR_W - 200, 38);
  text(String(nbN) + "-geri", 310, HDR_H + 6, F_MD, C_ACC, C_BG, TR_DATUM);
  if (nbState == 1) text(String(nbIdx + 1) + "/" + String(nbLen), 310, HDR_H + 26, F_XS, C_TEXT3, C_BG, TR_DATUM);
}

static void nbDraw(bool full) {
  if (full) {
    header("N-geri");
    headerAction(0, I_MORE);
    fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  }
  if (nbState == 1) {
    nbDrawTop();
    nbDrawGrid(millis() - nbAt < NB_SHOW);
    nbDrawButtons();
    return;
  }
  fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  if (nbState == 2) {
    text("Tur bitti", 160, HDR_H + 22, F_MD, C_TEXT, C_BG, MC_DATUM);
    String pc = "%" + String(nbLastPct);
    int pw = textW("İsabet ", F_SM) + textW(pc, F_LG), px = 160 - pw / 2;
    text("İsabet ", px, HDR_H + 58, F_SM, C_TEXT2, C_BG, ML_DATUM);
    text(pc, px + textW("İsabet ", F_SM), HDR_H + 56, F_LG, nbLastPct >= 80 ? C_ACC : C_TEXT, C_BG, ML_DATUM);
    String nx = nbN > nbPrevN ? "Harika: " + String(nbN) + "-geri'ye çıktın" : nbN < nbPrevN ? String(nbN) + "-geri'ye indin" : String(nbN) + "-geri'de kaldın";
    text(nx, 160, HDR_H + 90, F_SM, C_TEXT2, C_BG, MC_DATUM);
    text(String(nbHit) + " yakalanan · " + String(nbMiss) + " kaçan · " + String(nbFalse) + " yanlış", 160, HDR_H + 114, F_XS, C_TEXT3,
         C_BG, MC_DATUM);
  } else {
    auto ls = wrapText(String("Kare (") + (nbDual ? "ve sayı" : "") + (nbDual ? ") " : ") ") + String(nbN) +
                           " adım öncekiyle aynıysa düğmesine bas. Her deneme 2,5 sn.",
                       F_SM, 296, 4);
    for (size_t i = 0; i < ls.size(); i++) text(ls[i], 12, HDR_H + 14 + i * 20, F_SM, C_TEXT2, C_BG);
  }
  text("En iyi: " + String(zkGet("nback", nbDual ? "d" : "s", 0)) + "-geri", 12, SCR_H - 66, F_XS, C_TEXT3, C_BG);
  text(nbDual ? "Kip: konum + sayı" : "Kip: yalnız konum", 12, SCR_H - 50, F_XS, C_TEXT3, C_BG);
  button(160, SCR_H - 44, 150, 34, nbState == 2 ? "Sonraki tur" : "Başla", B_PRIMARY);
}

static void nbScoreTrial() {  // biten denemenin cevapları
  if (nbIdx < nbN) return;
  bool mp = nbPos[nbIdx] == nbPos[nbIdx - nbN], mn = nbNum[nbIdx] == nbNum[nbIdx - nbN];
  for (int k = 0; k < (nbDual ? 2 : 1); k++) {
    bool match = k ? mn : mp, pressed = k ? nbPressN : nbPressP;
    nbTotal++;
    if (match && pressed) nbHit++;
    else if (match) nbMiss++;
    else if (pressed) nbFalse++;
  }
}
static void nbFinish() {
  int targets = nbHit + nbMiss;
  int pct = targets ? std::max(0, (nbHit - nbFalse) * 100 / targets) : 0;
  nbLastPct = pct;
  nbPrevN = nbN;
  if (pct >= 80 && nbN < 9) nbN++;
  else if (pct < 50 && nbN > 1) nbN--;
  if (pct >= 80) zkBest("nback", nbDual ? "d" : "s", nbPrevN);  // en iyi: %80'le geçilen en yüksek n
  nbState = 2;
  nbDraw(true);
}

static void nbBegin() {
  nbMake();
  nbState = 1;
  nbIdx = -1;
  nbHit = nbMiss = nbFalse = nbTotal = 0;
  nbAt = millis() - NB_TRIAL;  // ilk deneme hemen
  nbDraw(true);
}

static void nbTap(int x, int y) {
  if (y < HDR_H) {
    if (headerHit(x, y) == 0 && nbState != 1)
      menu("N-geri", {"Kip: konum + sayı", "Kip: yalnız konum", "1-geri'den başla", "3-geri'den başla"}, [](int c) {
        if (c == 0) nbDual = 1;
        else if (c == 1) nbDual = 0;
        else if (c == 2) nbN = 1;
        else if (c == 3) nbN = 3;
        nbState = 0;
        nbDraw(true);
      });
    return;
  }
  if (nbState != 1) {
    if (y >= SCR_H - 46 && x >= 160) nbBegin();
    return;
  }
  if (x >= 205 && nbIdx >= nbN) {
    if (y < HDR_H + 108) nbPressP = true;
    else if (nbDual) nbPressN = true;
    nbDrawButtons();
  }
}

static void nbTick() {
  if (nbState != 1) return;
  uint32_t ms = millis();
  static bool shown = false;
  if (ms - nbAt >= (uint32_t)NB_TRIAL) {
    if (nbIdx >= 0) nbScoreTrial();
    nbIdx++;
    nbPressP = nbPressN = false;
    if (nbIdx >= nbLen) {
      nbFinish();
      return;
    }
    nbAt = ms;
    shown = true;
    nbDrawTop();
    nbDrawGrid(true);
    nbDrawButtons();
  } else if (shown && ms - nbAt >= (uint32_t)NB_SHOW) {
    shown = false;
    nbDrawGrid(false);
  }
}

static bool nbBack() {
  if (nbState == 1) {
    nbState = 0;
    nbDraw(true);
    return true;
  }
  return false;
}
static void nbOpen() { nbN = (uint8_t)std::max<uint32_t>(1, std::min<uint32_t>(zkGet("nback", "n", 2), 9)); }
static void nbClose() {
  zkPut("nback", "n", nbN);
  nbState = 0;
}

static const App APP_NBACK = {"N-geri", "N-geri", I_EYE, nbOpen, nbDraw, nbTap, nullptr, nullptr, nullptr, nbTick, nbBack, nbClose};
