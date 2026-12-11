#pragma once
// Kibrit Oyunu (Nim, "son kibriti alan kaybeder"). Sırada istediğin sıradan istediğin kadar kibrit
// alırsın. DAXEN gizli bir kuralla kusursuz oynar: sayıları ikilik tabanda yazıp her basamakta
// toplamı çift bırakır; sona doğru tek kibritli sıraları tek sayıda bırakır. Kuralı bulan kazanır.
// Her oyunda kazanma yolu sende açıktır; bir hata yaparsan DAXEN bırakmaz.
#include "zeka.h"

static uint8_t nimR[5];        // sıralardaki kibrit
static int nimN = 4;           // sıra sayısı
static int nimSelRow = -1, nimSelFrom = -1;  // seçim: sıra ve ilk kibrit (sağındakiler de)
static bool nimMyTurn = true, nimOver = false, nimWon = false;
static uint8_t nimMode = 0;    // 0 rastgele (sen başlarsın), 1 klasik 1-3-5-7 (DAXEN başlar)
static uint8_t nimHint = 0;    // gösterilen ipucu düzeyi
static int nimLastRow = -1, nimLastN = 0;  // DAXEN'in son hamlesi
static uint32_t nimDaxAt = 0;  // DAXEN'in hamlesi bu ana kadar bekler (düşünüyor gibi)
static const int NIM_Y = HDR_H + 24, NIM_RH = 30, NIM_MW = 18;

static uint8_t nimXor() {
  uint8_t x = 0;
  for (int i = 0; i < nimN; i++) x ^= nimR[i];
  return x;
}
static int nimTotal() {
  int t = 0;
  for (int i = 0; i < nimN; i++) t += nimR[i];
  return t;
}
// Sıradaki oyuncu kazanabilir mi (son kibriti alan kaybeder)
static bool nimWinning(const uint8_t* r, int n) {
  int big = 0, ones = 0;
  uint8_t x = 0;
  for (int i = 0; i < n; i++) {
    x ^= r[i];
    if (r[i] > 1) big++;
    else if (r[i] == 1) ones++;
  }
  if (!big) return ones % 2 == 0;
  return x != 0;
}
// Kazandıran hamle (sıra, alınacak sayı); yoksa false
static bool nimBestMove(const uint8_t* r, int n, int& row, int& take) {
  for (int i = 0; i < n; i++)
    for (int k = 1; k <= r[i]; k++) {
      uint8_t t[5];
      memcpy(t, r, n);
      t[i] -= k;
      bool empty = true;
      for (int j = 0; j < n; j++) empty &= t[j] == 0;
      if (empty) continue;  // son kibriti almak kaybettirir
      if (!nimWinning(t, n)) {
        row = i;
        take = k;
        return true;
      }
    }
  return false;
}

static void nimNew() {
  nimSelRow = nimSelFrom = -1;
  nimOver = nimWon = false;
  nimLastRow = -1;
  if (nimMode == 1) {
    nimN = 4;
    const uint8_t c[4] = {1, 3, 5, 7};
    memcpy(nimR, c, 4);
    nimMyTurn = false;  // 1-3-5-7 başlayan için kaybettirir: DAXEN başlar
    nimDaxAt = millis() + 900;
  } else {
    do {
      nimN = 3 + (int)rnd(3);
      for (int i = 0; i < nimN; i++) nimR[i] = (uint8_t)(1 + rnd(7));
    } while (!nimWinning(nimR, nimN) || nimTotal() < 9);
    nimMyTurn = true;
  }
}

static void nimDrawRows() {
  fillBg(0, NIM_Y - 4, SCR_W, NIM_RH * 5 + 4);
  for (int i = 0; i < nimN; i++) {
    int y = NIM_Y + i * NIM_RH, n = nimR[i];
    int x0 = 160 - n * NIM_MW / 2;
    text(String(n), 14, y + NIM_RH / 2, F_SM, C_TEXT3, C_BG, ML_DATUM);
    for (int k = 0; k < n; k++) {
      int x = x0 + k * NIM_MW + NIM_MW / 2;
      bool sel = i == nimSelRow && k >= nimSelFrom;
      uint16_t stick = sel ? C_ACC : rgbn(0xD8, 0xC0, 0x90), head = sel ? C_ACC : rgbn(0xD0, 0x4A, 0x3A);
      tft.fillRect(x - 1, y + 9, 3, NIM_RH - 12, stick);
      tft.fillCircle(x, y + 8, 3, head);
    }
    if (i == nimLastRow && nimLastN) {  // DAXEN'in aldıkları: soluk iz
      for (int k = 0; k < nimLastN; k++) {
        int x = x0 + (n + k) * NIM_MW + NIM_MW / 2;
        tft.drawRect(x - 1, y + 9, 3, NIM_RH - 12, C_TEXT3);
        tft.drawCircle(x, y + 8, 3, C_TEXT3);
      }
    }
  }
}

static void nimDrawBar() {
  int y = SCR_H - 30;
  fillBg(0, y - 2, SCR_W, 32);
  String st;
  uint16_t col = C_TEXT2;
  if (nimOver) {
    st = nimWon ? "Kazandın!" : "Son kibrit sende kaldı";
    col = nimWon ? rgbn(0x4F, 0xB0, 0x5C) : rgbn(0xE0, 0x4E, 0x4E);
  } else if (!nimMyTurn) st = "DAXEN düşünüyor…";
  else if (nimSelRow >= 0) st = String(nimR[nimSelRow] - nimSelFrom) + " kibrit seçildi";
  else st = "Bir sıradan kibrit seç";
  text(fit(st, F_SM, 200), 10, y + 13, F_SM, col, C_BG, ML_DATUM);
  if (nimOver) button(214, y, 98, 28, "Yeni oyun", B_PRIMARY);
  else if (nimSelRow >= 0 && nimMyTurn) button(232, y, 80, 28, "Al", B_PRIMARY);
}

static void nimDraw(bool full) {
  if (full) {
    header("Kibrit Oyunu");
    headerAction(0, I_MORE);
    headerAction(1, I_SEARCH);  // ipucu
    fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  }
  fillBg(0, HDR_H, SCR_W, 22);
  uint32_t w = zkGet("nim", "w"), l = zkGet("nim", "l");
  text("Son kibriti alan kaybeder", 10, HDR_H + 4, F_XS, C_TEXT3, C_BG);
  text(String(w) + " – " + String(l), 310, HDR_H + 4, F_XS, C_TEXT3, C_BG, TR_DATUM);
  nimDrawRows();
  nimDrawBar();
}

static void nimEnd(bool won) {
  nimOver = true;
  nimWon = won;
  zkPut("nim", won ? "w" : "l", zkGet("nim", won ? "w" : "l") + 1);
}

static void nimDaxMove() {
  int row = 0, take = 1;
  if (!nimBestMove(nimR, nimN, row, take)) {
    // Kaybedilmiş durum: tek kibrit al (en kalabalık sıradan), açık vermemek için
    int best = -1;
    for (int i = 0; i < nimN; i++)
      if (nimR[i] && (best < 0 || nimR[i] > nimR[best])) best = i;
    row = best;
    take = 1;
    if (nimTotal() > 1 && nimR[row] == 1) {  // son kibriti almamak için
      for (int i = 0; i < nimN; i++)
        if (nimR[i] && i != row) row = i;
    }
  }
  nimR[row] -= take;
  nimLastRow = row;
  nimLastN = take;
  nimMyTurn = true;
  if (nimTotal() == 0) nimEnd(true);  // DAXEN son kibriti aldı
}

static void nimHintShow() {
  static const char* const H[3] = {
      "İpucu 1/3: Kazanmak için hamlenden sonra DAXEN'e \"dengeli\" bir durum bırakmalısın.",
      "İpucu 2/3: Sayıları ikilik tabanda (1, 2, 4) parçalara ayır. Her parçadan çift sayıda kalsın.",
      "İpucu 3/3: Sonda yalnız tek kibritli sıralar kalacaksa onları TEK sayıda bırak.",
  };
  dialog("Gizli kural", H[std::min<int>(nimHint, 2)], {"Tamam"}, [](int) {});
  if (nimHint < 2) nimHint++;
}

static void nimTap(int x, int y) {
  if (y < HDR_H) {
    int h = headerHit(x, y);
    if (h == 0)
      menu("Yeni oyun", {"Rastgele (sen başlarsın)", "Klasik 1-3-5-7 (DAXEN başlar)"}, [](int c) {
        if (c >= 0) {
          nimMode = (uint8_t)c;
          nimNew();
        }
        nimDraw(true);
      });
    else if (h == 1) nimHintShow();
    return;
  }
  if (y >= SCR_H - 32) {
    if (nimOver && x >= 214) {
      nimNew();
      nimDraw(false);
    } else if (!nimOver && nimSelRow >= 0 && nimMyTurn && x >= 232) {
      nimR[nimSelRow] = (uint8_t)nimSelFrom;
      nimSelRow = nimSelFrom = -1;
      nimLastRow = -1;
      if (nimTotal() == 0) nimEnd(false);  // son kibriti sen aldın
      else {
        nimMyTurn = false;
        nimDaxAt = millis() + 700;
      }
      nimDraw(false);
    }
    return;
  }
  if (!nimMyTurn || nimOver) return;
  int i = (y - NIM_Y) / NIM_RH;
  if (y < NIM_Y || i >= nimN || !nimR[i]) {
    nimSelRow = -1;
    nimDrawRows();
    nimDrawBar();
    return;
  }
  int n = nimR[i], x0 = 160 - n * NIM_MW / 2;
  int k = constrain((x - x0) / NIM_MW, 0, n - 1);
  nimSelRow = i;
  nimSelFrom = k;
  nimDrawRows();
  nimDrawBar();
}

static void nimTick() {
  if (!nimMyTurn && !nimOver && (int32_t)(millis() - nimDaxAt) >= 0) {
    nimDaxMove();
    nimDraw(false);
  }
}

static void nimOpen() {
  if (nimTotal() == 0 || nimOver) nimNew();
}

static const App APP_NIM = {"Kibrit Oyunu", "Kibrit", I_MATCH, nimOpen, nimDraw, nimTap, nullptr, nullptr, nullptr, nimTick, nullptr, nullptr};
