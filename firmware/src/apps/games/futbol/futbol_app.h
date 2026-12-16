#pragma once
// Araçlar'daki "Futbol" girişi: maç ayrı bir yazılımda (Futbol oturumu, src/futbol/futbol_main.cpp) döner.
// Araçlar yazılımı flaşa sığmadığı için oyun boştaki güncelleme yuvasından açılır (sys/session.h, ssKind);
// bu ekran ne olduğunu, yazılımın hazır olup olmadığını gösterir ve geçişi başlatır. docs/futbol.md
static String ssKindInfo(uint8_t k);  // sys/session.h

static void fbaDraw(bool full) {
  if (full) header("Futbol");
  fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  drawIcon(I_BALL, 12, HDR_H + 10, 28, C_ACC, C_BG);
  text("11'e 11 maç, telefon kumanda", 50, HDR_H + 8, F_MD, C_TEXT, C_BG);
  text(fit(ssKindInfo(SS_FUTBOL), F_XS, 258), 50, HDR_H + 30, F_XS, C_TEXT2, C_BG);
  auto ls = wrapText("Süper Lig'in 18 takımı, yandan yayın kamerası. Telefondaki DAXEN Futbol uygulaması kumanda olur: "
                     "aynı Wi-Fi'de açınca kart kendini bulur. Maç ayrı bir oturumda döner; çıkınca kart Araçlar'a döner.",
                     F_XS, 296, 5);
  for (size_t i = 0; i < ls.size(); i++) text(ls[i], 12, HDR_H + 50 + i * 15, F_XS, C_TEXT2, C_BG);
  button(12, 198, 296, 36, "Futbol oturumuna geç", B_PRIMARY, I_BALL);
}

static void fbaTap(int, int y) {
  if (y < 194) return;
  dialog("Futbol açılsın mı?", "Kart yeniden başlar ve Futbol oturumu açılır. Maçtan çıkınca Araçlar geri gelir.", {"Vazgeç", "Aç"},
         [](int c) {
           if (c == 1) ssSwitchTo(SS_FUTBOL);
         });
}

static const App APP_FUTBOL = {"Futbol", "Futbol", I_BALL, nullptr, fbaDraw, fbaTap, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
