#pragma once
// Araçlar'daki "Klavye" girişi: elle yazı klavyesi ayrı bir yazılımda çalışır (src/klavye/klavye_main.cpp;
// Bluetooth yığını Araçlar'a sığmaz). Bu ekran ne olduğunu ve yazılımın hazır olup olmadığını gösterir, geçişi
// başlatır. docs/klavye.md
#include "../os/shell.h"

static void kvaDraw(bool full) {
  if (full) header("Elle yazı klavyesi");
  fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  drawIcon(I_KEYBOARD, 12, HDR_H + 10, 28, C_ACC, C_BG);
  text("Karta çiz, tablette yazılsın", 50, HDR_H + 8, F_MD, C_TEXT, C_BG);
  text(fit(ssKindInfo(SS_KLAVYE), F_XS, 258), 50, HDR_H + 30, F_XS, C_TEXT2, C_BG);
  auto ls = wrapText("Kart Bluetooth klavye olur: ekrana parmakla çizdiğin harf, tablette ya da telefonda o an yazdığın yere "
                     "yazılır. Tablete uygulama kurmak gerekmez; bir kez eşleştirip klavye düzenini Türkçe seçersin. Ayrı bir "
                     "oturumda çalışır, orada Wi-Fi kapalıdır; menüsünden Araçlar'a dönersin.",
                     F_XS, 296, 6);
  for (size_t i = 0; i < ls.size(); i++) text(ls[i], 12, HDR_H + 52 + i * 15, F_XS, C_TEXT2, C_BG);
  button(12, 198, 296, 36, "Klavyeyi aç", B_PRIMARY, I_KEYBOARD);
}

static void kvaTap(int, int y) {
  if (y < 194) return;
  dialog("Klavye açılsın mı?", "Kart yeniden başlar ve elle yazı klavyesi açılır. Klavyeden çıkınca Araçlar geri gelir.", {"Vazgeç", "Aç"},
         [](int c) {
           if (c == 1) ssSwitchTo(SS_KLAVYE);
         });
}

static const App APP_KLAVYE = {"Elle yazı klavyesi", "Klavye", I_KEYBOARD, nullptr, kvaDraw, kvaTap, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
