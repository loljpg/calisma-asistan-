#pragma once
// Kod Kırıcı: 6 renkten 4'lük şifre (renk tekrar edebilir). İki yön:
//  - Sen çöz: DAXEN şifre tutar; 10 denemen var. Her denemeye siyah (doğru renk, doğru yer) ve
//    beyaz (doğru renk, yanlış yer) işaret döner.
//  - DAXEN çözsün: sen aklında bir şifre tutarsın, DAXEN tahmin eder, sen siyah/beyaz sayısını
//    girersin. Knuth'un yöntemi: her tahmin, en kötü durumda kalan olasılıkları en aza indirir;
//    en çok 5 tahminde bulur. Cevaplar çelişirse söyler.
#include "zeka.h"

static const int CD_N = 1296;  // 6^4
static uint16_t cdColor(int c) {
  static const uint16_t C[6] = {rgbn(0xE0, 0x50, 0x50), rgbn(0xF0, 0xC0, 0x40), rgbn(0x50, 0xB8, 0x60),
                                rgbn(0x50, 0x90, 0xE0), rgbn(0xB0, 0x70, 0xD8), rgbn(0xE8, 0xE8, 0xE8)};
  return C[c];
}
static inline int cdDigit(uint16_t code, int i) {
  for (int k = 0; k < 3 - i; k++) code /= 6;
  return code % 6;
}
static uint8_t cdScore(uint16_t a, uint16_t b) {  // siyah*5 + beyaz
  int ca[6] = {0}, cb[6] = {0}, black = 0;
  for (int i = 3; i >= 0; i--) {
    int x = a % 6, y = b % 6;
    a /= 6;
    b /= 6;
    if (x == y) black++;
    ca[x]++;
    cb[y]++;
  }
  int tot = 0;
  for (int c = 0; c < 6; c++) tot += std::min(ca[c], cb[c]);
  return (uint8_t)(black * 5 + tot - black);
}

static uint8_t cdMode = 0;   // 0 sen çöz, 1 DAXEN çözsün
static uint16_t cdSecret = 0;
static uint16_t cdGuess[10];
static uint8_t cdFb[10];      // siyah*5+beyaz
static int cdRows = 0;        // biten deneme
static int8_t cdCur[4] = {-1, -1, -1, -1};
static bool cdOver = false, cdWon = false;
static uint8_t cdCand[CD_N / 8 + 1];  // DAXEN: hâlâ olası şifreler
static int cdB = 0, cdW = 0;          // girilen geri bildirim
static String cdMsg;

static inline bool cdIn(int c) { return cdCand[c >> 3] >> (c & 7) & 1; }
static int cdCandN() {
  int n = 0;
  for (int c = 0; c < CD_N; c++) n += cdIn(c);
  return n;
}
// Knuth: en kötü durumda en az olasılık bırakan tahmin
static uint16_t cdKnuth() {
  int n = cdCandN();
  if (n == 1)
    for (int c = 0; c < CD_N; c++)
      if (cdIn(c)) return (uint16_t)c;
  if (cdRows == 0) return 0 * 216 + 0 * 36 + 1 * 6 + 1;  // AABB: ilk tahmin (Knuth: 1122)
  int bestG = 0, bestMax = 99999;
  bool bestIn = false;
  uint16_t cnt[25];
  for (int g = 0; g < CD_N; g++) {
    memset(cnt, 0, sizeof cnt);
    int mx = 0;
    for (int c = 0; c < CD_N; c++)
      if (cdIn(c)) {
        int k = ++cnt[cdScore((uint16_t)g, (uint16_t)c)];
        if (k > mx) mx = k;
        if (mx > bestMax) break;
      }
    bool in = cdIn(g);
    if (mx < bestMax || (mx == bestMax && in && !bestIn)) {
      bestMax = mx;
      bestG = g;
      bestIn = in;
    }
  }
  return (uint16_t)bestG;
}

static void cdNew() {
  cdRows = 0;
  cdOver = cdWon = false;
  for (auto& c : cdCur) c = -1;
  cdB = cdW = 0;
  cdMsg = "";
  if (cdMode == 0) cdSecret = (uint16_t)rnd(CD_N);
  else {
    memset(cdCand, 0xFF, sizeof cdCand);
    cdGuess[0] = cdKnuth();
  }
}

static const int CD_RY = HDR_H + 4, CD_RH = 20, CD_PX = 214;
static void cdPeg(int x, int y, int r, int c) {
  if (c < 0) tft.drawCircle(x, y, r, C_LINE);
  else tft.fillCircle(x, y, r, cdColor(c));
}
static void cdDrawRows() {
  fillBg(0, HDR_H, CD_PX - 4, SCR_H - HDR_H);
  int shown = cdMode == 0 ? 10 : std::min(10, cdRows + 1);
  for (int r = 0; r < shown; r++) {
    int y = CD_RY + r * CD_RH + CD_RH / 2;
    bool cur = r == cdRows && !cdOver;
    if (cur) tft.fillRect(2, y - CD_RH / 2 + 1, CD_PX - 8, CD_RH - 2, C_SURF);
    text(String(r + 1), 18, y, F_XS, C_TEXT3, cur ? C_SURF : C_BG, MR_DATUM);
    for (int i = 0; i < 4; i++) {
      int c = -1;
      if (r < cdRows || (cdMode == 1 && r == cdRows)) c = cdDigit(cdGuess[r], i);
      else if (cur) c = cdCur[i];
      cdPeg(36 + i * 24, y, 8, c);
    }
    if (r < cdRows) {  // geri bildirim: 2×2 küçük işaret
      int b = cdFb[r] / 5, w = cdFb[r] % 5;
      for (int k = 0; k < 4; k++) {
        int px = 140 + (k % 2) * 10, py = y - 4 + (k / 2) * 8;
        if (k < b) tft.fillCircle(px, py, 3, grayn(0x08)), tft.drawCircle(px, py, 3, C_TEXT2);
        else if (k < b + w) tft.fillCircle(px, py, 3, C_TEXT);
        else tft.drawCircle(px, py, 2, C_LINE);
      }
      text(String(b) + "·" + String(w), 196, y, F_XS, C_TEXT3, C_BG, MR_DATUM);
    }
  }
  if (cdMode == 1 && !cdOver) {  // DAXEN'in elindeki olasılıklar
    int n = cdCandN();
    text(String(n) + (n == 1 ? " olasılık kaldı" : " olasılık"), 10, SCR_H - 12, F_XS, C_TEXT3, C_BG, ML_DATUM);
  }
  if (cdOver && cdMode == 0) {  // şifre
    int y = SCR_H - 12;
    text("Şifre:", 10, y, F_XS, C_TEXT3, C_BG, ML_DATUM);
    for (int i = 0; i < 4; i++) cdPeg(62 + i * 20, y, 7, cdDigit(cdSecret, i));
  }
}
static void cdDrawPanel() {
  fillBg(CD_PX - 4, HDR_H, SCR_W - CD_PX + 4, SCR_H - HDR_H);
  int x = CD_PX, w = SCR_W - CD_PX - 6;
  if (cdOver || cdMsg.length()) {
    String m = cdMsg.length() ? cdMsg : (cdWon ? (cdMode ? "DAXEN buldu!" : "Çözdün!") : "Bulamadın");
    auto ls = wrapText(m, F_SM, w, 4);
    for (size_t i = 0; i < ls.size(); i++) text(ls[i], x, HDR_H + 8 + i * 18, F_SM, cdWon ? C_ACC : C_TEXT, C_BG);
    button(x, SCR_H - 36, w, 30, "Yeni oyun", B_PRIMARY);
    return;
  }
  if (cdMode == 0) {
    for (int c = 0; c < 6; c++) {
      int cx = x + 22 + (c % 2) * 50, cy = HDR_H + 26 + (c / 2) * 44;
      tft.fillCircle(cx, cy, 17, cdColor(c));
    }
    bool full = cdCur[3] >= 0;
    button(x, SCR_H - 72, w, 30, "Sil", cdCur[0] >= 0 ? B_NORMAL : B_DISABLED);
    button(x, SCR_H - 36, w, 30, "Dene", full ? B_PRIMARY : B_DISABLED);
  } else {
    text("Siyah", x, HDR_H + 8, F_XS, C_TEXT2, C_BG);
    text("doğru yer", x, HDR_H + 22, F_XS, C_TEXT3, C_BG);
    button(x, HDR_H + 38, 28, 28, "−", B_NORMAL);
    text(String(cdB), x + w / 2, HDR_H + 52, F_LG, C_TEXT, C_BG, MC_DATUM);
    button(x + w - 28, HDR_H + 38, 28, 28, "+", B_NORMAL);
    text("Beyaz", x, HDR_H + 78, F_XS, C_TEXT2, C_BG);
    text("yanlış yer", x, HDR_H + 92, F_XS, C_TEXT3, C_BG);
    button(x, HDR_H + 108, 28, 28, "−", B_NORMAL);
    text(String(cdW), x + w / 2, HDR_H + 122, F_LG, C_TEXT, C_BG, MC_DATUM);
    button(x + w - 28, HDR_H + 108, 28, 28, "+", B_NORMAL);
    button(x, SCR_H - 36, w, 30, "Tamam", B_PRIMARY);
  }
}

static void cdDraw(bool full) {
  if (full) {
    header(cdMode ? "Kod Kırıcı · DAXEN" : "Kod Kırıcı");
    headerAction(0, I_MORE);
    fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  }
  cdDrawRows();
  cdDrawPanel();
}

static void cdEndStats() {
  if (cdMode == 0 && cdWon) {
    zkPut("kod", "w", zkGet("kod", "w") + 1);
    zkBest("kod", "b", (uint32_t)(11 - cdRows));  // az denemede çözüm büyük sayı
  }
}

static void cdTap(int x, int y) {
  if (y < HDR_H) {
    if (headerHit(x, y) == 0)
      menu("Kod Kırıcı", {"Sen çöz (DAXEN şifre tutar)", "DAXEN çözsün (sen tutarsın)"}, [](int c) {
        if (c >= 0) {
          cdMode = (uint8_t)c;
          cdNew();
        }
        cdDraw(true);
      });
    return;
  }
  int w = SCR_W - CD_PX - 6;
  if (cdOver || cdMsg.length()) {
    if (x >= CD_PX && y >= SCR_H - 40) {
      cdNew();
      cdDraw(false);
    }
    return;
  }
  if (cdMode == 0) {
    if (x < CD_PX) {  // satırdaki bir yere dokun: o rengi sil
      int i = (x - 24) / 24;
      if (i >= 0 && i < 4 && y >= CD_RY + cdRows * CD_RH && y < CD_RY + (cdRows + 1) * CD_RH) {
        for (int k = i; k < 3; k++) cdCur[k] = cdCur[k + 1];
        cdCur[3] = -1;
        cdDraw(false);
      }
      return;
    }
    if (y >= SCR_H - 40) {  // Dene
      if (cdCur[3] < 0) return;
      uint16_t g = 0;
      for (int i = 0; i < 4; i++) g = g * 6 + cdCur[i];
      cdGuess[cdRows] = g;
      cdFb[cdRows] = cdScore(g, cdSecret);
      cdRows++;
      for (auto& c : cdCur) c = -1;
      if (cdFb[cdRows - 1] == 20) cdOver = cdWon = true;
      else if (cdRows >= 10) cdOver = true;
      if (cdOver) cdEndStats();
      cdDraw(false);
      return;
    }
    if (y >= SCR_H - 76) {  // Sil: son rengi
      for (int i = 3; i >= 0; i--)
        if (cdCur[i] >= 0) {
          cdCur[i] = -1;
          break;
        }
      cdDraw(false);
      return;
    }
    int c = (x - CD_PX) / 50 + ((y - HDR_H - 4) / 44) * 2;
    if (x - CD_PX < 100 && y >= HDR_H + 4 && c >= 0 && c < 6)
      for (int i = 0; i < 4; i++)
        if (cdCur[i] < 0) {
          cdCur[i] = (int8_t)c;
          cdDraw(false);
          break;
        }
    return;
  }
  // DAXEN çözsün: geri bildirim gir
  if (x < CD_PX) return;
  int bx = CD_PX;
  if (y >= HDR_H + 38 && y < HDR_H + 68) {
    if (x < bx + 34) cdB = std::max(0, cdB - 1);
    else if (x > bx + w - 34) cdB = std::min(4, cdB + 1);
    if (cdB + cdW > 4) cdW = 4 - cdB;
  } else if (y >= HDR_H + 108 && y < HDR_H + 138) {
    if (x < bx + 34) cdW = std::max(0, cdW - 1);
    else if (x > bx + w - 34) cdW = std::min(4 - cdB, cdW + 1);
  } else if (y >= SCR_H - 40) {
    if (cdB == 3 && cdW == 1) {
      toast("3 siyah 1 beyaz olamaz");
      return;
    }
    uint8_t fb = (uint8_t)(cdB * 5 + cdW);
    cdFb[cdRows] = fb;
    uint16_t g = cdGuess[cdRows];
    cdRows++;
    if (fb == 20) {
      cdOver = cdWon = true;
      cdMsg = "DAXEN " + String(cdRows) + " tahminde buldu!";
    } else {
      for (int c = 0; c < CD_N; c++)
        if (cdIn(c) && cdScore(g, (uint16_t)c) != fb) cdCand[c >> 3] &= ~(1 << (c & 7));
      int n = cdCandN();
      if (n == 0) {
        cdOver = true;
        cdMsg = "Böyle bir şifre yok: bir yerde yanlış saydın";
      } else if (cdRows >= 10) {
        cdOver = true;
        cdMsg = "10 tahmin doldu";
      } else cdGuess[cdRows] = cdKnuth();
    }
    cdB = cdW = 0;
    cdDraw(false);
    return;
  }
  cdDrawPanel();
}

static void cdOpen() {
  if (!cdRows && cdCur[0] < 0) cdNew();
}

static const App APP_CODE = {"Kod Kırıcı", "Kod Kırıcı", I_LOCK, cdOpen, cdDraw, cdTap, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
