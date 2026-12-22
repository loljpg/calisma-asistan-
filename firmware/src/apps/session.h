#pragma once
// Öteki oturuma geçiş ekranı (docs/oturumlar.md). İki yazılımda da aynı dosya:
//   Araçlar'da "Müzik": müzik oturumunun ne olduğu, yazılımının hazır olup olmadığı, geçiş.
//   Müzik'te "Araçlar": Wi-Fi'li işlerin hepsi orada; Müzik'te açılamayan uygulamalar da bu ekranı açar.
#include "../os/session.h"

static const uint8_t SS_OTHER = SS_SELF == SS_MUSIC ? SS_TOOLS : SS_MUSIC;
static const int SSA_ASK_Y = HDR_H + 114;

static void ssaDraw(bool full) {
  if (full) header(String(SS_NAME[SS_OTHER]) + " oturumu");
  fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  bool toMusic = SS_OTHER == SS_MUSIC;
  drawIcon(toMusic ? I_HEADPHONES : I_TERMINAL, 12, HDR_H + 10, 28, C_ACC, C_BG);
  text(toMusic ? "Kulaklıkla müzik" : "Wi-Fi'li araçlar", 50, HDR_H + 8, F_MD, C_TEXT, C_BG);
  text(fit(ssOtherInfo(), F_XS, 258), 50, HDR_H + 30, F_XS, C_TEXT2, C_BG);
  auto ls = wrapText(toMusic ? "SD karttaki şarkılar Bluetooth kulaklığa çalar. YKS sayacı, oyunlar, notlar ve ortak uygulamalar da "
                               "orada. Wi-Fi ve telefon o oturumda kapalı; kronometre ve ayarlar aynı."
                             : "Wi-Fi, Piyasa, hava durumu, telefon bağlantısı, ağ araçları, Lua uygulamaları, "
                               "Terminal ve dosya aktarımı bu oturumda.",
                     F_XS, 296, 4);
  for (size_t i = 0; i < ls.size(); i++) text(ls[i], 12, HDR_H + 50 + i * 15, F_XS, C_TEXT2, C_BG);
  hline(12, SSA_ASK_Y, 296);
  text("Açılışta oturumu sor", 12, SSA_ASK_Y + 16, F_SM, C_TEXT, C_BG, ML_DATUM);
  toggleSw(272, SSA_ASK_Y + 8, ssAsk(), C_BG);
  text(ssAsk() ? "5 sn dokunmazsan son kullandığın açılır" : "Hep son kullandığın açılır", 12, SSA_ASK_Y + 36, F_XS, C_TEXT3, C_BG,
       ML_DATUM);
  button(12, 198, 296, 36, String(SS_NAME[SS_OTHER]) + " oturumuna geç", B_PRIMARY, toMusic ? I_HEADPHONES : I_TERMINAL);
}

static void ssaTap(int x, int y) {
  if (y >= SSA_ASK_Y && y < SSA_ASK_Y + 48) {
    ssSetAsk(!ssAsk());
    ssaDraw(false);
  } else if (y >= 194) {
    ssAskSwitch(SS_OTHER);
  }
}

// Araçlar'da: yazılım arka planda iniyorsa durum satırı canlı kalır
static void ssaTick() {
#ifndef DX_MUSIC
  static uint32_t last = 0;
  static bool was = false;
  if (millis() - last < 1000) return;
  last = millis();
  bool on = ftActive() && ftGet().kind == SS_MUSIC;
  if (on || was) {
    fillBg(50, HDR_H + 28, SCR_W - 50, 18);
    text(fit(on ? "İniyor: " + ftLine(ftGet()) : ssOtherInfo(), F_XS, 258), 50, HDR_H + 30, F_XS, C_TEXT2, C_BG);
  }
  was = on;
#endif
}

static const App APP_SESSION = {SS_SELF == SS_MUSIC ? "Araçlar oturumu" : "Müzik oturumu", SS_SELF == SS_MUSIC ? "Araçlar" : "Müzik",
                                SS_SELF == SS_MUSIC ? (uint8_t)I_TERMINAL : (uint8_t)I_HEADPHONES,
                                nullptr, ssaDraw, ssaTap, nullptr, nullptr, nullptr, ssaTick, nullptr, nullptr};
static void ssAppOpen() { appOpenChild(&APP_SESSION); }
