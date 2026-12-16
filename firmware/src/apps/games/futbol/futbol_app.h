#pragma once
// Araçlar'daki "Futbol" girişi: maç ayrı bir yazılımda (Futbol oturumu, src/futbol/futbol_main.cpp) döner.
// Araçlar yazılımı flaşa sığmadığı için oyun boştaki güncelleme yuvasından açılır (sys/session.h, ssKind);
// bu ekran ne olduğunu, yazılımın hazır olup olmadığını gösterir ve geçişi başlatır. docs/futbol.md
static String ssKindInfo(uint8_t k);  // sys/session.h

static void fbaDraw(bool full) {
  if (full) header("PFE 13");
  fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  drawIcon(I_BALL, 12, HDR_H + 10, 28, C_ACC, C_BG);
  text("PFE 13 · telefon kumandalı futbol", 50, HDR_H + 8, F_MD, C_TEXT, C_BG);
  text(fit(ssKindInfo(SS_FUTBOL), F_XS, 258), 50, HDR_H + 30, F_XS, C_TEXT2, C_BG);
  auto ls = wrapText("Süper Lig'in 18 takımı; 5'e 5, 7'ye 7 ya da 11'e 11, iki kişilik maç, kadro kurma, kart, ofsayt, penaltı. "
                     "Telefondaki PFE 13 uygulaması kumanda olur: aynı Wi-Fi'de açınca kart kendini bulur. Maç ayrı bir "
                     "oturumda döner; çıkınca kart Araçlar'a döner.",
                     F_XS, 296, 5);
  for (size_t i = 0; i < ls.size(); i++) text(ls[i], 12, HDR_H + 50 + i * 15, F_XS, C_TEXT2, C_BG);
  button(12, 198, 296, 36, "PFE 13'ü aç", B_PRIMARY, I_BALL);
}

static void fbaTap(int, int y) {
  if (y < 194) return;
  dialog("PFE 13 açılsın mı?", "Kart yeniden başlar ve PFE 13 açılır. Maçtan çıkınca Araçlar geri gelir.", {"Vazgeç", "Aç"},
         [](int c) {
           if (c == 1) ssSwitchTo(SS_FUTBOL);
         });
}

static const App APP_FUTBOL = {"PFE 13", "PFE 13", I_BALL, nullptr, fbaDraw, fbaTap, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
