#pragma once
// Öteki oturumlara geçiş ekranı (docs/oturumlar.md). İki yazılımda da aynı dosya:
//   Araçlar'da "Müzik": Müzik ve Telefondan müzik; ne oldukları, yazılımları hazır mı, geçiş.
//   Müzik'te "Araçlar": Telefondan müzik ve Araçlar (Müzik'te açılamayan uygulamalar da bu ekranı açar).
#include "../os/session.h"

static const uint8_t SS_CH[2] = {SS_SELF == SS_MUSIC ? SS_AKIS : SS_MUSIC, SS_SELF == SS_MUSIC ? SS_TOOLS : SS_AKIS};
static const int SSA_Y = HDR_H + 8, SSA_H = 62, SSA_STEP = 68, SSA_ASK_Y = HDR_H + 152;

static String ssaInfo(uint8_t s) {
#ifndef DX_MUSIC
  if (ftActive() && ftGet().kind == s) return "İniyor: " + ftLine(ftGet());
#endif
  return ssKindInfo(s);
}
static void ssaRow(int i) {
  uint8_t s = SS_CH[i];
  int y = SSA_Y + i * SSA_STEP;
  panel(12, y, 296, SSA_H, C_SURF, C_LINE);
  drawIcon(ssIcon(s), 24, y + 18, 26, C_ACC, C_SURF);
  text(SS_NAME[s], 62, y + 5, F_MD, C_TEXT, C_SURF);
  text(fit(ssSub(s), F_XS, 236), 62, y + 27, F_XS, C_TEXT2, C_SURF);
  text(fit(ssaInfo(s), F_XS, 236), 62, y + 43, F_XS, C_TEXT3, C_SURF);
}
static void ssaDraw(bool full) {
  if (full) header("Oturumlar");
  fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  for (int i = 0; i < 2; i++) ssaRow(i);
  text("Açılışta oturumu sor", 12, SSA_ASK_Y + 14, F_SM, C_TEXT, C_BG, ML_DATUM);
  toggleSw(272, SSA_ASK_Y + 6, ssAsk(), C_BG);
  text(ssAsk() ? "5 sn dokunmazsan son kullandığın açılır" : "Hep son kullandığın açılır", 12, SSA_ASK_Y + 34, F_XS, C_TEXT3, C_BG,
       ML_DATUM);
}

static void ssaTap(int x, int y) {
  if (y >= SSA_ASK_Y) {
    ssSetAsk(!ssAsk());
    ssaDraw(false);
  } else if (y >= SSA_Y && (y - SSA_Y) % SSA_STEP < SSA_H && (y - SSA_Y) / SSA_STEP < 2) {
    ssAskSwitch(SS_CH[(y - SSA_Y) / SSA_STEP]);
  }
}

// Araçlar'da: yazılım arka planda iniyorsa durum satırı canlı kalır
static void ssaTick() {
#ifndef DX_MUSIC
  static uint32_t last = 0;
  static bool was = false;
  if (millis() - last < 1000) return;
  last = millis();
  bool on = ftActive();
  if (on || was)
    for (int i = 0; i < 2; i++) ssaRow(i);
  was = on;
#endif
}

static const App APP_SESSION = {SS_SELF == SS_MUSIC ? "Araçlar oturumu" : "Müzik oturumu", SS_SELF == SS_MUSIC ? "Araçlar" : "Müzik",
                                SS_SELF == SS_MUSIC ? (uint8_t)I_TERMINAL : (uint8_t)I_HEADPHONES,
                                nullptr, ssaDraw, ssaTap, nullptr, nullptr, nullptr, ssaTick, nullptr, nullptr};
static void ssAppOpen() { appOpenChild(&APP_SESSION); }
