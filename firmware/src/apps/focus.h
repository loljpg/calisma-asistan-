#pragma once
// Odak sesleri (müzik oturumu): ders çalışırken çevredeki sesleri bastıran gürültüler, kartta üretilir
// (dosya yok, bellek yok; music/synth.h). Kulaklıktan çalar; uygulamadan çıkınca da sürer (ana ekranda
// sağ üstte görünür). Süre seçilirse son 30 sn'de azalarak durur. Açılınca çalan şarkı duraklar; şarkı
// başlatılınca odak sesi durur. Kulaklığın çal/duraklat tuşu odak sesini durdurur.
#include "player.h"

static const int FOC_Y = HDR_H + 32, FOC_ROW = 28, FOC_DUR_Y = 207, FOC_DUR_X = 56;
static const uint8_t FOC_MIN[4] = {0, 25, 50, 90};  // pomodoro, iki pomodoro, uzun oturum
static const char* const FOC_DUR[4] = {"Kapalı", "25 dk", "50 dk", "90 dk"};
static uint8_t focDur = 0;
static bool focLoaded = false;
static uint32_t focShownAt = 0;

static void focLoad() {
  if (focLoaded) return;
  focLoaded = true;
  Lock l;
  prefs.begin("muzik", true);
  syNoise = std::min<uint8_t>(prefs.getUChar("nz", NZ_BROWN), NZ_COUNT - 1);
  focDur = std::min<uint8_t>(prefs.getUChar("nzd", 0), 3);
  prefs.end();
}
static void focSave() {
  Lock l;
  prefs.begin("muzik", false);
  prefs.putUChar("nz", syNoise);
  prefs.putUChar("nzd", focDur);
  prefs.end();
}
static bool focOn() { return syMode == SY_NOISE; }
static void focArmTimer() { syEndAt = FOC_MIN[focDur] ? millis() + FOC_MIN[focDur] * 60000UL : 0; }

static String focStatus() {
  if (!plBtConnected()) return "Kulaklık bağla";
  if (!focOn()) return "Bir ses seç";
  String s = String("Çalıyor: ") + NZ_NAMES[syNoise];
  if (syEndAt) s += " · " + String(std::max<int32_t>(1, ((int32_t)(syEndAt - millis()) + 59999) / 60000)) + " dk";
  return s;
}
static void focDrawStatus() {
  fillBg(0, HDR_H, SCR_W, 30);
  String st = fit(focStatus(), F_SM, 196);
  text(st, 12, HDR_H + 15, F_SM, plBtConnected() ? (focOn() ? C_ACC : C_TEXT2) : C_ACC, C_BG, ML_DATUM);
  if (!plBtConnected()) drawIcon(I_RIGHT, 14 + textW(st, F_SM), HDR_H + 8, 14, C_ACC, C_BG);
  // Ses düzeyi (müzikle ortak)
  button(220, HDR_H + 3, 26, 24, "", B_NORMAL, I_MINUS);
  text(String(plVol), 264, HDR_H + 15, F_SM, C_TEXT, C_BG, MC_DATUM);
  button(282, HDR_H + 3, 26, 24, "", B_NORMAL, I_PLUS);
}
static void focDrawRow(int k) {
  int y = FOC_Y + k * FOC_ROW;
  bool on = focOn() && syNoise == k;
  fillBg(0, y, SCR_W, FOC_ROW);
  if (on) tft.fillRect(0, y + 4, 3, FOC_ROW - 8, C_ACC);
  drawIcon(k == NZ_RAIN ? I_RAIN : I_WAVE, 14, y + FOC_ROW / 2 - 9, 18, on ? C_ACC : C_TEXT2, C_BG);
  text(NZ_NAMES[k], 42, y + FOC_ROW / 2, F_SM, on ? C_ACC : C_TEXT, C_BG, ML_DATUM);
  text(NZ_INFO[k], 270, y + FOC_ROW / 2, F_XS, C_TEXT3, C_BG, MR_DATUM);
  drawIcon(on ? I_PAUSE : I_PLAY, 284, y + FOC_ROW / 2 - 8, 16, on ? C_ACC : C_TEXT3, C_BG);
  hline(42, y + FOC_ROW - 1, 266);
}
static void focDrawDur() {
  int y0 = FOC_Y + NZ_COUNT * FOC_ROW;
  fillBg(0, y0, SCR_W, SCR_H - y0);
  text("Süre", 12, FOC_DUR_Y + 14, F_SM, C_TEXT2, C_BG, ML_DATUM);
  segmented(FOC_DUR_X, FOC_DUR_Y, SCR_W - 12 - FOC_DUR_X, 28, FOC_DUR, 4, focDur);
}
static void focDraw(bool full) {
  if (full) {
    header("Odak sesleri");
    fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  }
  focDrawStatus();
  for (int k = 0; k < NZ_COUNT; k++) focDrawRow(k);
  focDrawDur();
  focShownAt = millis();
}
static void focTap(int x, int y) {
  if (y >= HDR_H && y < HDR_H + 30) {
    if (x >= 218 && x < 250) plSetVol(plVol - 5);
    else if (x >= 280) plSetVol(plVol + 5);
    else if (!plBtConnected()) return playerOpenBt();
    plSave();
    focDrawStatus();
    return;
  }
  if (y >= FOC_Y && y < FOC_Y + NZ_COUNT * FOC_ROW) {
    int k = (y - FOC_Y) / FOC_ROW;
    if (focOn() && syNoise == k) {
      syStop();
    } else {
      if (!plBtConnected()) {
        toast("Odak sesleri kulaklıktan çalar: önce kulaklığı bağla");
        return;
      }
      if (!focOn()) syStart(SY_NOISE);
      syNoise = k;
      focArmTimer();
      focSave();
    }
    focDraw(false);
    return;
  }
  if (y >= FOC_DUR_Y - 4 && x >= FOC_DUR_X - 4) {
    focDur = segmentedHit(x, FOC_DUR_X, SCR_W - 12 - FOC_DUR_X, 4);
    if (focOn()) focArmTimer();
    focSave();
    focDrawDur();
    focDrawStatus();
  }
}
static void focTick() {
  static uint32_t gen = 0;
  if (gen != plGen || millis() - focShownAt > 15000) {  // durum değişti ya da kalan süre
    gen = plGen;
    focDraw(false);
  }
}
static void focOpen() { focLoad(); }
static void focClose() {}  // ses arkada sürer
static bool focBack() { return false; }

static const App APP_FOCUS = {"Odak sesleri", "Odak", I_WAVE, focOpen, focDraw, focTap, nullptr, nullptr, nullptr, focTick, focBack, focClose};
