#pragma once
// Hızlı İşlem: 60 saniyede olabildiğince çok soru. Cevabın basamak sayısı kadar yazınca kendiliğinden
// denetlenir (Tamam'a basmak yok). Türler: toplama-çıkarma, çarpma-bölme, karışık, kesir, üslü-kök,
// yüzde. Her türün rekoru ayrı saklanır.
#include "zeka.h"

static const char* const HZ_MODES[6] = {"Toplama", "Çarpma", "Karışık", "Kesir", "Üslü · Kök", "Yüzde"};
static uint8_t hzMode = 2;
static uint8_t hzState = 0;  // 0 seçim, 1 oynanıyor, 2 sonuç
static String hzQ, hzIn, hzSub;  // soru, yazılan, soru altı not
static long hzAns = 0;
static int hzOk = 0, hzBad = 0;
static uint32_t hzStart = 0, hzFlashAt = 0;
static bool hzFlashGood = false, hzRecord = false;
static const uint32_t HZ_MS = 60000;
static const int HZ_PX = 176, HZ_PY = HDR_H + 34, HZ_CW = 46, HZ_CH = 42;

static int hzR(int a, int b) { return a + (int)rnd(b - a + 1); }
static void hzNext() {
  int m = hzMode == 2 ? (int)rnd(2) : hzMode;
  char b[40];
  hzSub = "";
  switch (m) {
    case 0: {  // toplama / çıkarma
      int a = hzR(12, 99), c = hzR(12, 99);
      if (rnd(2)) {
        snprintf(b, sizeof b, "%d + %d", a, c);
        hzAns = a + c;
      } else {
        if (a < c) std::swap(a, c);
        a += hzR(0, 60);
        snprintf(b, sizeof b, "%d − %d", a, c);
        hzAns = a - c;
      }
      break;
    }
    case 1: {  // çarpma / bölme
      int a = hzR(3, 19), c = hzR(3, 12);
      if (rnd(2)) {
        snprintf(b, sizeof b, "%d × %d", a, c);
        hzAns = a * c;
      } else {
        snprintf(b, sizeof b, "%d ÷ %d", a * c, c);
        hzAns = a;
      }
      break;
    }
    case 3: {  // kesir: paydalar eşitlenir, pay sorulur
      int d1 = hzR(2, 9), k = hzR(2, 4), d2 = d1 * k, n1 = hzR(1, d1 - 1), n2 = hzR(1, d2 - 1);
      if (rnd(2)) {
        snprintf(b, sizeof b, "%d/%d + %d/%d", n1, d1, n2, d2);
        hzAns = n1 * k + n2;
      } else {
        if (n1 * k < n2) n2 = hzR(1, n1 * k);
        snprintf(b, sizeof b, "%d/%d − %d/%d", n1, d1, n2, d2);
        hzAns = n1 * k - n2;
      }
      hzSub = "Sonuç ?/" + String(d2) + " · payı yaz";
      break;
    }
    case 4: {  // üslü ve kök
      int t = (int)rnd(3);
      if (t == 0) {
        int a = hzR(2, 5), e = a == 2 ? hzR(3, 10) : a == 3 ? hzR(2, 6) : hzR(2, 4);
        snprintf(b, sizeof b, "%d^%d", a, e);
        long v = 1;
        for (int i = 0; i < e; i++) v *= a;
        hzAns = v;
      } else if (t == 1) {
        int a = hzR(4, 25);
        snprintf(b, sizeof b, "√%d", a * a);
        hzAns = a;
      } else {
        int a = hzR(11, 25);
        snprintf(b, sizeof b, "%d²", a);
        hzAns = a * a;
      }
      break;
    }
    default: {  // yüzde
      static const int P[] = {5, 10, 15, 20, 25, 30, 40, 50, 75};
      int p = P[rnd(9)], base = hzR(2, 40) * 20;
      if ((p * base) % 100) base = 100 * hzR(1, 9);
      snprintf(b, sizeof b, "%%%d × %d", p, base);
      hzAns = (long)p * base / 100;
      break;
    }
  }
  hzQ = b;
  hzIn = "";
}

// Büyük yazı tipi (F_LG) yalnız rakam ve işaretleri taşır; başkası varsa orta boy
static bool hzLgOk(const String& s) {
  static const char* const OK = " 0123456789:.,%+-()^/";
  const char* p = s.c_str();
  while (*p) {
    unsigned char ch = (unsigned char)*p;
    if (ch < 0x80) {
      if (!strchr(OK, ch)) return false;
      p++;
      continue;
    }
    // çok baytlı: yalnız − × ÷ √ izinli
    if (!strncmp(p, "−", 3) || !strncmp(p, "×", 2) || !strncmp(p, "÷", 2) || !strncmp(p, "√", 3)) {
      p += (unsigned char)*p >= 0xE0 ? 3 : 2;
      continue;
    }
    return false;
  }
  return true;
}
static void hzDrawPlay() {
  fillBg(0, HDR_H, HZ_PX - 2, SCR_H - HDR_H);
  uint32_t used = millis() - hzStart, left = used >= HZ_MS ? 0 : HZ_MS - used;
  zkTimeBar(8, HDR_H + 6, HZ_PX - 18, 6, left, HZ_MS);
  text(String((left + 999) / 1000) + " sn", 8, HDR_H + 16, F_XS, C_TEXT3, C_BG);
  text("Doğru " + String(hzOk) + " · " + String(hzBad), HZ_PX - 10, HDR_H + 16, F_XS, C_TEXT3, C_BG, TR_DATUM);
  Font qf = hzLgOk(hzQ) && textW(hzQ, F_LG) <= HZ_PX - 16 ? F_LG : F_MD;
  text(hzQ, 8, HDR_H + 60, qf, C_TEXT, C_BG, ML_DATUM);
  if (hzSub.length()) text(hzSub, 8, HDR_H + 78, F_XS, C_TEXT3, C_BG);
  uint16_t box = C_SURF;
  if (hzFlashAt && millis() - hzFlashAt < 350) box = hzFlashGood ? mix565(C_SURF, rgbn(0x4F, 0xB0, 0x5C), 0.5f) : mix565(C_SURF, rgbn(0xE0, 0x4E, 0x4E), 0.5f);
  panel(8, HDR_H + 96, HZ_PX - 18, 44, box, C_LINE);
  if (hzIn.length()) text(hzIn, 8 + (HZ_PX - 18) / 2, HDR_H + 118, F_LG, C_TEXT, box, MC_DATUM);
  else text("?", 8 + (HZ_PX - 18) / 2, HDR_H + 118, F_MD, C_TEXT3, box, MC_DATUM);
}

static void hzDraw(bool full) {
  if (full) {
    header("Hızlı İşlem");
    fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  }
  if (hzState == 0) {
    fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
    text("Tür seç · 60 saniye", 10, HDR_H + 8, F_XS, C_TEXT3, C_BG);
    for (int i = 0; i < 6; i++) {
      int x = 8 + (i % 2) * 154, y = HDR_H + 26 + (i / 2) * 60;
      panel(x, y, 150, 54, C_SURF, C_LINE);
      text(HZ_MODES[i], x + 10, y + 8, F_SM, C_TEXT, C_SURF);
      char k[4] = {'m', (char)('0' + i), 0};
      uint32_t b = zkGet("hizli", k);
      text(b ? "Rekor " + String(b) : String("Rekor yok"), x + 10, y + 30, F_XS, C_TEXT3, C_SURF);
    }
    return;
  }
  if (hzState == 2) {
    fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
    text(HZ_MODES[hzMode], 160, HDR_H + 24, F_SM, C_TEXT2, C_BG, MC_DATUM);
    text(String(hzOk), 160, HDR_H + 72, F_XL, C_TEXT, C_BG, MC_DATUM);
    text(hzRecord ? "Yeni rekor!" : "doğru", 160, HDR_H + 124, F_SM, hzRecord ? C_ACC : C_TEXT3, C_BG, MC_DATUM);
    char k[4] = {'m', (char)('0' + hzMode), 0};
    text(String(hzBad) + " yanlış · rekor " + String(zkGet("hizli", k)), 160, HDR_H + 146, F_XS, C_TEXT3, C_BG, MC_DATUM);
    button(20, SCR_H - 40, 134, 32, "Türler", B_NORMAL);
    button(166, SCR_H - 40, 134, 32, "Yeniden", B_PRIMARY);
    return;
  }
  hzDrawPlay();
  if (full) zkPadDraw(HZ_PX, HZ_PY, HZ_CW, HZ_CH);
}

static void hzStartGame(int m) {
  hzMode = (uint8_t)m;
  hzState = 1;
  hzOk = hzBad = 0;
  hzStart = millis();
  hzFlashAt = 0;
  hzNext();
  hzDraw(true);
}

static void hzKey(int k) {
  String lab = ZK_PAD[k];
  if (lab == "Sil") {
    if (hzIn.length()) hzIn.remove(hzIn.length() - 1);
  } else if (lab == "−") {
    hzIn = hzIn.startsWith("-") ? hzIn.substring(1) : "-" + hzIn;
  } else if (hzIn.length() < 7) hzIn += lab;
  String want = String(hzAns);
  int digits = hzIn.startsWith("-") ? hzIn.length() - 1 : hzIn.length();
  int wantD = want.startsWith("-") ? want.length() - 1 : want.length();
  if (digits >= wantD && digits > 0) {  // cevap boyu tamam: denetle
    hzFlashGood = hzIn == want;
    hzFlashAt = millis();
    if (hzFlashGood) hzOk++;
    else hzBad++;
    hzNext();
  }
  hzDrawPlay();
}

static void hzTap(int x, int y) {
  if (y < HDR_H) return;
  if (hzState == 0) {
    int c = (x - 8) / 154, r = (y - HDR_H - 26) / 60;
    if (c >= 0 && c < 2 && r >= 0 && r < 3 && y >= HDR_H + 26) hzStartGame(r * 2 + c);
    return;
  }
  if (hzState == 2) {
    if (y >= SCR_H - 44) {
      if (x < 160) {
        hzState = 0;
        hzDraw(true);
      } else hzStartGame(hzMode);
    }
    return;
  }
  int k = zkPadHit(x, y, HZ_PX, HZ_PY, HZ_CW, HZ_CH);
  if (k >= 0) hzKey(k);
}

static void hzTick() {
  if (hzState != 1) return;
  static uint32_t last = 0;
  if (millis() - hzStart >= HZ_MS) {
    hzState = 2;
    char k[4] = {'m', (char)('0' + hzMode), 0};
    hzRecord = zkBest("hizli", k, (uint32_t)hzOk);
    sysBeep(1);
    hzDraw(true);
    return;
  }
  if (millis() - last > 250) {
    last = millis();
    uint32_t used = millis() - hzStart, left = HZ_MS - used;
    zkTimeBar(8, HDR_H + 6, HZ_PX - 18, 6, left, HZ_MS);
    fillBg(8, HDR_H + 16, 50, 13);
    text(String((left + 999) / 1000) + " sn", 8, HDR_H + 16, F_XS, C_TEXT3, C_BG);
    if (hzFlashAt && millis() - hzFlashAt > 350 && millis() - hzFlashAt < 650) hzDrawPlay();
  }
}

static bool hzBack() {
  if (hzState != 0) {
    hzState = 0;
    hzDraw(true);
    return true;
  }
  return false;
}

static const App APP_HIZLI = {"Hızlı İşlem", "Hızlı İşlem", I_STOPWATCH, nullptr, hzDraw, hzTap, nullptr, nullptr, nullptr, hzTick, hzBack, nullptr};
