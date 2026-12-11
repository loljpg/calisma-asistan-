#pragma once
// Bir İşlem: beş tek basamaklı sayı ve bir büyük sayı (10, 25, 50, 75, 100) ile hedefe (101-999)
// dört işlemle ulaş. Sayıya dokun, işleme dokun, ikinci sayıya dokun: sonuç yeni sayı olur.
// Çıkarma ve bölmede sonuç pozitif tam sayı olmalı. 90 saniye. DAXEN oyun başlarken bütün
// yolları ayrı bir süreçte dener; süre bitince en kısa tam (ya da en yakın) çözümünü gösterir.
#include "zeka.h"

struct IsStep {
  int16_t a, b, r;
  char op;  // + - * /
};
static const uint32_t IS_MS = 90000;
static int16_t isNums[6];
static int isTarget = 0;
// Oyuncu
static std::vector<int16_t> isTiles;     // şimdiki sayılar (kullanılanlar çıkar)
static std::vector<IsStep> isSteps;      // yaptığın işlemler
static int isSelA = -1;
static char isOp = 0;
static uint8_t isState = 0;  // 0 başlamadı, 1 oynanıyor, 2 sonuç
static uint32_t isStart = 0;
static int isPoints = 0;
// DAXEN
static volatile bool isSolving = false, isSolved = false, isAbort = false;
static bool isShown = false;  // çözüm ekrana çizildi
static IsStep isBest[5], isCurS[5];
static int isBestN = 0, isBestDiff = 99999, isDepthMax = 1;
static int isPid = -1;

static int isApply(int a, int b, char op) {  // geçersizse -1
  switch (op) {
    case '+': return a + b;
    case '-': return a > b ? a - b : -1;
    case '*': return a * b;
    case '/': return b && a % b == 0 ? a / b : -1;
  }
  return -1;
}
// Derinlik sınırlı arama: en az adımla tam sonuç (yoksa en yakın)
static bool isSearch(const int16_t* v, int n, int depth) {
  if (isAbort) return true;
  for (int i = 0; i < n; i++)
    for (int j = 0; j < n; j++) {
      if (i == j) continue;
      int a = v[i], b = v[j];
      for (int o = 0; o < 4; o++) {
        char op = "+-*/"[o];
        if ((op == '+' || op == '*') && i > j) continue;  // yer değiştirme aynı
        if ((op == '*' || op == '/') && b == 1) continue;  // 1 ile çarpma/bölme boşuna
        int r = isApply(a, b, op);
        if (r <= 0 || r > 30000 || (op == '-' && r == b) || (op == '/' && r == b)) continue;
        isCurS[depth] = IsStep{(int16_t)a, (int16_t)b, (int16_t)r, op};
        int d = abs(r - isTarget);
        if (d < isBestDiff || (d == isBestDiff && depth + 1 < isBestN)) {
          isBestDiff = d;
          isBestN = depth + 1;
          memcpy(isBest, isCurS, sizeof(IsStep) * (depth + 1));
          if (d == 0) return true;
        }
        if (depth + 1 < isDepthMax && n > 2) {
          int16_t w[6];
          int m = 0;
          for (int k = 0; k < n; k++)
            if (k != i && k != j) w[m++] = v[k];
          w[m++] = (int16_t)r;
          if (isSearch(w, m, depth + 1)) return true;
        }
      }
    }
  return false;
}
static void isSolveProc(Proc*) {
  isBestDiff = 99999;
  isBestN = 0;
  for (int i = 0; i < 6; i++) {
    int d = abs(isNums[i] - isTarget);
    if (d < isBestDiff) {
      isBestDiff = d;
      isBestN = 0;
    }
  }
  for (isDepthMax = 1; isDepthMax <= 5; isDepthMax++)  // önce kısa çözümler
    if (isSearch(isNums, 6, 0)) break;
  isSolved = true;
  isSolving = false;
}

static void isNew() {
  for (int i = 0; i < 5; i++) isNums[i] = (int16_t)(1 + rnd(9));
  static const int16_t BIG[5] = {10, 25, 50, 75, 100};
  isNums[5] = BIG[rnd(5)];
  isTarget = 101 + (int)rnd(899);
  isTiles.assign(isNums, isNums + 6);
  isSteps.clear();
  isSelA = -1;
  isOp = 0;
  isState = 1;
  isStart = millis();
  isSolved = false;
  isSolving = true;
  isAbort = false;
  isPid = memAsk(MJ_GAME, 4096, 4096, nullptr) ? kSpawn("işlem", isSolveProc, 4096, true) : -1;
  if (isPid < 0) isSolveProc(nullptr);  // süreç açılamadı: burada (birkaç saniye)
}

static int isClosest() {
  int best = -1, bd = 99999;
  for (int v : isTiles)
    if (abs(v - isTarget) < bd) {
      bd = abs(v - isTarget);
      best = v;
    }
  return best;
}
static String isStepStr(const IsStep& s) {
  const char* o = s.op == '+' ? " + " : s.op == '-' ? " − " : s.op == '*' ? " × " : " ÷ ";
  return String(s.a) + o + String(s.b) + " = " + String(s.r);
}

static const int IS_TY = HDR_H + 52, IS_TW = 46, IS_TH = 40, IS_OY = HDR_H + 100;
static void isDrawTiles() {
  fillBg(0, IS_TY, SCR_W, IS_TH + 2);
  int n = (int)isTiles.size(), x0 = 160 - (n * (IS_TW + 4)) / 2;
  for (int i = 0; i < n; i++) {
    int x = x0 + i * (IS_TW + 4);
    bool sel = i == isSelA;
    panel(x, IS_TY, IS_TW, IS_TH, sel ? C_ACCBG : C_SURF, sel ? C_ACC : C_LINE);
    text(String(isTiles[i]), x + IS_TW / 2, IS_TY + IS_TH / 2 + 1, F_MD, sel ? C_ACC : C_TEXT, sel ? C_ACCBG : C_SURF, MC_DATUM);
  }
}
static void isDrawOps() {
  static const char* const L[4] = {"+", "−", "×", "÷"};
  for (int o = 0; o < 4; o++) {
    int x = 22 + o * 72;
    bool on = isOp == "+-*/"[o];
    button(x, IS_OY, 64, 34, L[o], on ? B_ON : B_NORMAL);
  }
}
static void isDrawSteps() {
  int y = IS_OY + 42;
  fillBg(0, y, SCR_W, SCR_H - y - 38);
  for (size_t i = 0; i < isSteps.size() && i < 3; i++) {
    size_t k = isSteps.size() > 3 ? isSteps.size() - 3 + i : i;
    text(isStepStr(isSteps[k]), 14, y + i * 15, F_XS, C_TEXT2, C_BG);
  }
  int c = isClosest();
  text("En yakın: " + String(c) + (c == isTarget ? " · tam!" : " · fark " + String(abs(c - isTarget))), 310, y, F_XS,
       c == isTarget ? C_ACC : C_TEXT3, C_BG, TR_DATUM);
}
static void isDrawTop() {
  fillBg(0, HDR_H, SCR_W, 50);
  text("Hedef", 14, HDR_H + 8, F_XS, C_TEXT3, C_BG);
  text(String(isTarget), 14, HDR_H + 20, F_LG, C_TEXT, C_BG);
  uint32_t used = millis() - isStart, left = used >= IS_MS ? 0 : IS_MS - used;
  zkTimeBar(150, HDR_H + 22, 158, 6, left, IS_MS);
  text(String((left + 999) / 1000) + " sn", 308, HDR_H + 32, F_XS, C_TEXT3, C_BG, TR_DATUM);
}

static void isDrawResult() {
  fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  int c = isClosest(), d = abs(c - isTarget);
  text("Hedef " + String(isTarget) + " · senin: " + String(c), 12, HDR_H + 8, F_SM, C_TEXT, C_BG);
  text(d == 0 ? "Tam isabet! +10" : "Fark " + String(d) + " · +" + String(std::max(0, 10 - d)), 12, HDR_H + 28, F_SM,
       d == 0 ? C_ACC : C_TEXT2, C_BG);
  text("DAXEN'in çözümü", 12, HDR_H + 56, F_XS, C_TEXT3, C_BG);
  if (!isSolved) text("hesaplıyor…", 12, HDR_H + 72, F_SM, C_TEXT3, C_BG);
  else if (isBestN == 0) text("Sayılardan biri zaten en yakın", 12, HDR_H + 72, F_SM, C_TEXT2, C_BG);
  else {
    for (int i = 0; i < isBestN; i++) text(isStepStr(isBest[i]), 12, HDR_H + 72 + i * 17, F_SM, C_TEXT2, C_BG);
    text(isBestDiff == 0 ? "Tam" : "Fark " + String(isBestDiff), 308, HDR_H + 56, F_XS, isBestDiff == 0 ? C_ACC : C_TEXT3, C_BG, TR_DATUM);
  }
  text("Puan " + String(zkGet("islem", "p")) + " · tam " + String(zkGet("islem", "t")), 12, SCR_H - 30, F_XS, C_TEXT3, C_BG);
  button(190, SCR_H - 40, 120, 32, "Yeni sayılar", B_PRIMARY);
}

static void isDraw(bool full) {
  if (full) header("Bir İşlem");
  if (isState == 0) isNew();
  if (isState == 2) {
    isDrawResult();
    return;
  }
  if (full) fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  isDrawTop();
  isDrawTiles();
  isDrawOps();
  isDrawSteps();
  button(12, SCR_H - 36, 96, 30, "Geri al", isSteps.empty() ? B_DISABLED : B_NORMAL);
  button(212, SCR_H - 36, 96, 30, "Bitir", B_PRIMARY);
}

static void isFinish() {
  isState = 2;
  isShown = isSolved;
  int d = abs(isClosest() - isTarget);
  zkPut("islem", "p", zkGet("islem", "p") + std::max(0, 10 - d));
  if (!d) zkPut("islem", "t", zkGet("islem", "t") + 1);
  isDraw(true);
}

static void isTap(int x, int y) {
  if (y < HDR_H) return;
  if (isState == 2) {
    if (y >= SCR_H - 44 && x >= 186) {
      if (isSolving) {  // önceki arama bitsin
        isAbort = true;
        kWait(isPid, 3000);
      }
      isNew();
      isDraw(true);
    }
    return;
  }
  if (y >= SCR_H - 40) {
    if (x < 112 && !isSteps.empty()) {  // geri al: sonucu çıkar, iki sayıyı geri koy
      IsStep s = isSteps.back();
      isSteps.pop_back();
      for (size_t i = isTiles.size(); i-- > 0;)
        if (isTiles[i] == s.r) {
          isTiles.erase(isTiles.begin() + i);
          break;
        }
      isTiles.push_back(s.a);
      isTiles.push_back(s.b);
      isSelA = -1;
      isOp = 0;
      isDraw(false);
    } else if (x >= 208) isFinish();
    return;
  }
  if (y >= IS_OY && y < IS_OY + 36) {
    int o = (x - 22) / 72;
    if (o >= 0 && o < 4 && isSelA >= 0) {
      isOp = "+-*/"[o];
      isDrawOps();
    }
    return;
  }
  if (y >= IS_TY && y < IS_TY + IS_TH) {
    int n = (int)isTiles.size(), x0 = 160 - (n * (IS_TW + 4)) / 2;
    int i = (x - x0) / (IS_TW + 4);
    if (x < x0 || i >= n) return;
    if (isSelA < 0 || !isOp || i == isSelA) {
      isSelA = i == isSelA ? -1 : i;
      isOp = 0;
    } else {
      int a = isTiles[isSelA], b = isTiles[i], r = isApply(a, b, isOp);
      if (r <= 0) {
        toast(isOp == '/' ? "Bölüm tam sayı olmalı" : "Sonuç pozitif olmalı");
        return;
      }
      isSteps.push_back(IsStep{(int16_t)a, (int16_t)b, (int16_t)r, isOp});
      int hi = std::max(isSelA, i), lo = std::min(isSelA, i);
      isTiles.erase(isTiles.begin() + hi);
      isTiles.erase(isTiles.begin() + lo);
      isTiles.push_back((int16_t)r);
      isSelA = -1;
      isOp = 0;
      if (r == isTarget) sysBeep(1);
      isDraw(false);
      return;
    }
    isDrawTiles();
    isDrawOps();
  }
}

static void isTick() {
  static uint32_t last = 0;
  if (isState == 1) {
    if (millis() - isStart >= IS_MS) {
      isFinish();
      return;
    }
    if (millis() - last > 500) {
      last = millis();
      isDrawTop();
    }
  } else if (isState == 2 && isSolved && !isShown) {  // DAXEN sonradan bitirdi
    isShown = true;
    isDrawResult();
  }
}
static void isClose() {
  if (isSolving) {
    isAbort = true;
    kWait(isPid, 3000);
  }
  if (isState == 1) isState = 0;  // yarım kalan oyun: dönünce yeni sayılar
}

static const App APP_ISLEM = {"Bir İşlem", "Bir İşlem", I_CALC, nullptr, isDraw, isTap, nullptr, nullptr, nullptr, isTick, nullptr, isClose};
