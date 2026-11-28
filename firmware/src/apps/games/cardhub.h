#pragma once
// Kart oyunları: 21, Pişti ve Klondike'ın ortak girişi (oyun listesinde tek döşeme). Her biri ayrı
// uygulamadır; geri gelince buraya dönülür. İstatistikler NVS'de ("kartlar").
#include "blackjack.h"
#include "pisti.h"
#include "klondike.h"

static const App* const KG_APPS[3] = {&APP_BJ, &APP_PISTI, &APP_KLON};
static const int KG_ROW = 58, KG_Y = HDR_H + 6;

static String kgStatLine(int i) {
  if (i == 0) {
    char b[16];
    mkFmtNum(kgGet("bj_cip", BJ_START), 0, b, sizeof b);
    uint32_t el = kgGet("bj_el"), kaz = kgGet("bj_kaz");
    return String("Çip ") + b + (el ? " · " + String(el) + " el, " + String(kaz) + " kazanç" : String(" · krupiyeye karşı"));
  }
  if (i == 1) {
    uint32_t o = kgGet("ps_oyun"), k = kgGet("ps_kaz");
    return o ? "DAXEN'e karşı · " + String(o) + " oyun, " + String(k) + " zafer" : String("DAXEN'e karşı, 101'e kadar");
  }
  uint32_t o = kgGet("kl_oyun"), k = kgGet("kl_kaz"), en = kgGet("kl_en");
  if (!o) return "Tek kişilik, dokun-taşı";
  String s = String(o) + " oyun, " + String(k) + " bitti";
  if (en) s += " · en iyi " + klTime(en * 1000);
  return s;
}
static void kgHubDraw(bool full) {
  if (full) header("Kart oyunları");
  fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  for (int i = 0; i < 3; i++) listRow(KG_Y + i * KG_ROW, KG_ROW, I_CARDS, KG_APPS[i]->name, kgStatLine(i), "", true);
  text("Çipler sanaldır; gerçek para yok.", 160, SCR_H - 14, F_XS, C_TEXT3, C_BG, MC_DATUM);
}
static void kgHubTap(int x, int y) {
  int i = (y - KG_Y) / KG_ROW;
  if (y >= KG_Y && i >= 0 && i < 3) appOpenChild(KG_APPS[i]);
}

static const App APP_KG_HUB = {"Kart oyunları", "Kartlar", I_CARDS, nullptr, kgHubDraw, kgHubTap, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
