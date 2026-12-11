#pragma once
// Oyunlar: oyun listesi. Her oyun ayrı bir uygulamadır; geri gelince listeye dönülür.
#include "games/blokpatlat.h"
#include "games/snake.h"
#include "games/g2048.h"
#include "games/mines.h"
#include "games/sudoku.h"
#include "games/chess.h"
#include "games/smac.h"
#include "games/cardhub.h"  // 21, Pişti, Klondike
// Zeka oyunları
#include "games/zeka.h"     // ortak: rekorlar, sayı tuşları
#include "games/c4.h"       // Dört Taş
#include "games/nim.h"      // Kibrit Oyunu
#include "games/code.h"     // Kod Kırıcı
#include "games/chpuz.h"    // Satranç Bulmacası
#include "games/nono.h"     // Resim Bulmacası
#include "games/kafes.h"    // Hesap Kafesi
#include "games/islem.h"    // Bir İşlem
#include "games/nback.h"    // N-geri
#include "games/hizli.h"    // Hızlı İşlem

struct GameDef {
  const App* app;
  const char* desc;
  const char* bestNs;  // en iyi skorun saklandığı ad alanı (yoksa boş)
  uint8_t page;        // 0 Oyunlar, 1 Zeka
};
static const GameDef GAMES[] = {
    {&APP_SMAC, "Potadan potaya at", "smac", 0},
    {&APP_BLOKPATLAT, "Satırları patlat", "bp", 0},
    {&APP_SNAKE, "Yemi ye, uza", "snake", 0},
    {&APP_2048, "Sayıları birleştir", "g2048", 0},
    {&APP_MINES, "Mayınlardan kaç", "", 0},
    {&APP_SUDOKU, "Üç zorluk", "", 0},
    {&APP_CHESS, "DAXEN'e karşı", "", 0},
    {&APP_KG_HUB, "21, Pişti, Klondike", "", 0},
    {&APP_C4, "DAXEN başlarsa…", "", 1},
    {&APP_NIM, "Son kibriti alma", "", 1},
    {&APP_CODE, "Şifreyi çöz, tutturt", "", 1},
    {&APP_CHPUZ, "1, 2, 3 hamlede mat", "", 1},
    {&APP_NONO, "Sayılarla resmi aç", "", 1},
    {&APP_KAFES, "Kafeslerde işlem", "", 1},
    {&APP_ISLEM, "Altı sayı, bir hedef", "", 1},
    {&APP_NBACK, "Hafızanı zorla", "", 1},
    {&APP_HIZLI, "60 saniye", "", 1},
};
static const int GAME_N = sizeof(GAMES) / sizeof(GAMES[0]);
static const char* const GM_PAGES[2] = {"Oyunlar", "Zeka"};
static uint8_t gmPage = 0;
// İki sütun, beş sıra (sayfa başına en çok 10 oyun)
static const int GM_W = 152, GM_H = 38, GM_GAP = 3;
static void gmCell(int i, int& x, int& y) { x = 6 + (i % 2) * (GM_W + GM_GAP), y = HDR_H + 4 + (i / 2) * (GM_H + GM_GAP); }

static uint32_t gameBest(const char* ns) {
  if (!ns || !*ns) return 0;
  Lock l;
  prefs.begin(ns, true);
  uint32_t b = prefs.getUInt("best", 0);
  prefs.end();
  return b;
}

static void gmHeaderTabs() {  // başlığın sağında sayfa seçimi
  for (int k = 0; k < 2; k++) {
    int x = 170 + k * 70;
    bool on = gmPage == k;
    tft.fillRect(x, 3, 66, HDR_H - 7, on ? C_ACCBG : C_BG);
    if (on) tft.drawRect(x, 3, 66, HDR_H - 7, C_ACC);
    text(GM_PAGES[k], x + 33, 15, F_XS, on ? C_ACC : C_TEXT2, on ? C_ACCBG : C_BG, MC_DATUM);
  }
}

static void gmDraw(bool full) {
  if (full) header("Oyunlar", true, false);
  gmHeaderTabs();
  fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  int k = 0;
  for (int i = 0; i < GAME_N; i++) {
    if (GAMES[i].page != gmPage) continue;
    int x, y;
    gmCell(k++, x, y);
    panel(x, y, GM_W, GM_H, C_SURF, C_LINE);
    drawIcon(GAMES[i].app->icon, x + 8, y + 9, 20, C_TEXT2, C_SURF);
    uint32_t b = gameBest(GAMES[i].bestNs);
    String bs = b ? String(b) : String("");
    int bw = bs.length() ? textW(bs, F_XS) + 6 : 0;
    text(fit(GAMES[i].app->name, F_SM, GM_W - 44 - bw), x + 36, y + 3, F_SM, C_TEXT, C_SURF);
    if (bw) text(bs, x + GM_W - 6, y + 6, F_XS, C_TEXT3, C_SURF, TR_DATUM);
    text(fit(GAMES[i].desc, F_XS, GM_W - 42), x + 36, y + 21, F_XS, C_TEXT2, C_SURF);
  }
}

static void gmSetPage(int p) {
  if (p == gmPage || p < 0 || p > 1) return;
  gmPage = (uint8_t)p;
  gmDraw(false);
}

static void gmTap(int x, int y) {
  if (y < HDR_H) {
    if (x >= 170) gmSetPage((x - 170) / 70);
    return;
  }
  int k = 0;
  for (int i = 0; i < GAME_N; i++) {
    if (GAMES[i].page != gmPage) continue;
    int cx, cy;
    gmCell(k++, cx, cy);
    if (inRect(x, y, cx, cy, GM_W, GM_H)) appOpenChild(GAMES[i].app);
  }
}
static void gmSwipe(int dir) {
  if (dir == SW_LEFT) gmSetPage(gmPage + 1);
  else if (dir == SW_RIGHT) gmSetPage(gmPage - 1);
}

static const App APP_GAMES = {"Oyunlar", "Oyunlar", I_GAMEPAD, nullptr, gmDraw, gmTap, nullptr, gmSwipe, nullptr, nullptr, nullptr, nullptr};
