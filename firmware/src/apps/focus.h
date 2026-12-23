#pragma once
// Odak sesleri (müzik oturumu): kartın kendi ürettiği ortam sesleri ve hiç bitmeyen lo-fi (dosya, ağ, ek
// bellek yok; music/synth.h, music/ambient.h). Kulaklıktan çalar; uygulamadan çıkınca da sürer (ana ekrandaki
// kartta görünür). İki kullanım: "Tek başına" (şarkı duraklar; süre seçilirse son 30 sn'de azalarak durur) ve
// "Şarkıyla" (çalan şarkının altına karışır, düzeyi az/orta/çok). Kulaklığın çal/duraklat tuşu odak sesini durdurur.
#include "../music/player.h"

static const uint8_t FOC_ORDER[NZ_COUNT] = {NZ_LOFI, NZ_RAIN, NZ_CAFE, NZ_FIRE, NZ_NIGHT, NZ_STORM, NZ_SEA, NZ_TRAIN, NZ_BROWN, NZ_PINK, NZ_WHITE};
static const int FOC_Y = HDR_H + 32, FOC_W = 98, FOC_H = 32, FOC_GAP = 4, FOC_X = 9, FOC_DUR_Y = 209, FOC_MODE_W = 206, FOC_DUR_X = 222;
static const uint8_t FOC_MIN[4] = {0, 25, 50, 90};  // pomodoro, iki pomodoro, uzun oturum
static const char* const FOC_DUR[4] = {"Süresiz", "25 dk", "50 dk", "90 dk"};
static const char* const FOC_LV[3] = {"Az", "Orta", "Çok"};
static const char* const FOC_MODE[2] = {"Tek başına", "Şarkıyla"};
static uint8_t focDur = 0, focMode = 0;
static void playerOpenBt();  // apps/player.h
static bool focLoaded = false;
static uint32_t focShownAt = 0;

static void focLoad() {
  if (focLoaded) return;
  focLoaded = true;
  Lock l;
  prefs.begin("muzik", true);
  syNoise = std::min<uint8_t>(prefs.getUChar("nz", NZ_LOFI), NZ_COUNT - 1);
  focDur = std::min<uint8_t>(prefs.getUChar("nzd", 0), 3);
  focMode = prefs.getUChar("nzm", 0) == 1;
  prefs.end();
}
static void focSave() {
  Lock l;
  prefs.begin("muzik", false);
  prefs.putUChar("nz", syNoise);
  prefs.putUChar("nzd", focDur);
  prefs.putUChar("nzm", focMode);
  prefs.end();
}
static bool focOn() { return syMode == SY_NOISE; }
static void focArmTimer() { syEndAt = FOC_MIN[focDur] ? millis() + FOC_MIN[focDur] * 60000UL : 0; }

static String focStatus() {
  if (!plBtConnected()) return "Kulaklık bağla";
  if (focMode) return syBed ? String("Altta: ") + NZ_NAMES[syBed - 1] : String("Şarkıya karışır");
  if (!focOn()) return "Bir ses seç";
  String s = String("Çalıyor: ") + NZ_NAMES[syNoise];
  if (syEndAt) s += " · " + String(std::max<int32_t>(1, ((int32_t)(syEndAt - millis()) + 59999) / 60000)) + " dk";
  return s;
}
static void focDrawStatus() {
  fillBg(0, HDR_H, SCR_W, 30);
  String st = fit(focStatus(), F_SM, 196);
  bool on = focMode ? syBed != 0 : focOn();
  text(st, 12, HDR_H + 15, F_SM, plBtConnected() ? (on ? C_ACC : C_TEXT2) : C_ACC, C_BG, ML_DATUM);
  if (!plBtConnected()) drawIcon(I_RIGHT, 14 + textW(st, F_SM), HDR_H + 8, 14, C_ACC, C_BG);
  // Ses düzeyi (müzikle ortak)
  button(220, HDR_H + 3, 26, 24, "", B_NORMAL, I_MINUS);
  text(String(plVol), 264, HDR_H + 15, F_SM, C_TEXT, C_BG, MC_DATUM);
  button(282, HDR_H + 3, 26, 24, "", B_NORMAL, I_PLUS);
}
static void focCell(int i, int& x, int& y) { x = FOC_X + i % 3 * (FOC_W + FOC_GAP), y = FOC_Y + i / 3 * (FOC_H + FOC_GAP); }
static void focDrawTile(int i) {
  int x, y, k = FOC_ORDER[i];
  focCell(i, x, y);
  bool on = focMode ? syBed == k + 1 : focOn() && syNoise == k, no = focMode && k == NZ_LOFI;
  uint16_t bg = on ? C_ACCBG : C_SURF;
  panel(x, y, FOC_W, FOC_H, bg, on ? C_ACC : C_LINE);
  drawIcon(NZ_ICON[k], x + 7, y + 8, 16, on ? C_ACC : no ? C_TEXT3 : C_TEXT2, bg);
  text(NZ_NAMES[k], x + 29, y + FOC_H / 2 + 1, F_XS, on ? C_TEXT : no ? C_TEXT3 : C_TEXT2, bg, ML_DATUM);
}
static void focDrawTiles() {
  for (int i = 0; i < NZ_COUNT; i++) focDrawTile(i);
  int x, y;  // son kare: sustur
  focCell(NZ_COUNT, x, y);
  bool any = focMode ? syBed != 0 : focOn();
  panel(x, y, FOC_W, FOC_H, C_BG, C_LINE);
  drawIcon(I_SPEAKER_OFF, x + 7, y + 8, 16, any ? C_TEXT2 : C_TEXT3, C_BG);
  text("Sustur", x + 29, y + FOC_H / 2 + 1, F_XS, any ? C_TEXT2 : C_TEXT3, C_BG, ML_DATUM);
}
static void focDrawDur() {
  fillBg(0, FOC_DUR_Y - 3, SCR_W, SCR_H - FOC_DUR_Y + 3);
  segmented(12, FOC_DUR_Y, FOC_MODE_W, 26, FOC_MODE, 2, focMode);
  button(FOC_DUR_X, FOC_DUR_Y, SCR_W - 12 - FOC_DUR_X, 26, focMode ? FOC_LV[syBedLv] : FOC_DUR[focDur]);
}
static void focDraw(bool full) {
  if (full) {
    header("Odak sesleri");
    fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  }
  focDrawStatus();
  focDrawTiles();
  focDrawDur();
  focShownAt = millis();
}
static void focPick(int k) {  // -1: sustur
  if (focMode) {
    if (k == NZ_LOFI) return toast("Lo-fi başlı başına müzik: tek başına çalar");
    syBedSet(k >= 0 && syBed == k + 1 ? -1 : k);
    if (syBed && !plWant && !syMode) toast("Şarkı çalınca altında duyulur");
    return plSave();
  }
  if (k < 0 || (focOn() && syNoise == k)) return syStop();
  if (!plBtConnected()) return toast("Odak sesleri kulaklıktan çalar: önce kulaklığı bağla");
  if (!focOn()) syStart(SY_NOISE);
  syNoise = k;
  focArmTimer();
  focSave();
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
  if (y >= FOC_Y && y < FOC_Y + 4 * (FOC_H + FOC_GAP)) {
    int c = constrain((x - FOC_X) / (FOC_W + FOC_GAP), 0, 2), i = (y - FOC_Y) / (FOC_H + FOC_GAP) * 3 + c;
    focPick(i < NZ_COUNT ? FOC_ORDER[i] : -1);
    if (!toastUntil) focDraw(false);
    return;
  }
  if (y >= FOC_DUR_Y - 4) {
    if (x < FOC_DUR_X - 2) focMode = segmentedHit(x, 12, FOC_MODE_W, 2);
    else if (focMode) syBedLv = (syBedLv + 1) % 3, plSave();
    else {
      focDur = (focDur + 1) % 4;
      if (focOn()) focArmTimer();
    }
    focSave();
    focDraw(false);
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
