#pragma once
// Stylophone (müzik oturumu): ekrandaki tuş şeridine kalemle ya da parmakla dokunup gezdirerek çalınır,
// 1967'deki cep çalgısı gibi: bir buçuk oktav (La'dan Mi'ye 20 yarım ses), tek ses, kare dalga, titreşim.
// Ses kulaklıktan (Bluetooth; ~0,1-0,3 sn gecikmeli) ya da kulaklık yoksa SPEAK soketindeki hoparlörden
// (gecikmesiz; Ayarlar → Ekran → Hoparlör). Ses üreteci music/synth.h. Açılınca çalan şarkı duraklar.
#include "player.h"

static const int STY_KB_Y = 112, STY_KB_H = 124, STY_BK_H = 70, STY_WW = 26, STY_X0 = 4;
static const uint8_t STY_WHITE[12] = {0, 2, 3, 5, 7, 8, 10, 12, 14, 15, 17, 19};  // beyaz tuşların La'dan uzaklığı
static const int8_t STY_BLACK_AFTER[12] = {1, -1, 4, 6, -1, 9, 11, 13, -1, 16, 18, -1};  // beyaz i'den sonraki siyah
static const char* const STY_NAMES[12] = {"La", "La#", "Si", "Do", "Do#", "Re", "Re#", "Mi", "Fa", "Fa#", "Sol", "Sol#"};
static const char* const STY_OCT[3] = {"Pes", "Orta", "İnce"};

static int8_t styKey = -1;   // basılı tuş (0-19), -1 yok
static uint8_t styOct = 1;   // 0 pes (La2), 1 orta (La3), 2 ince (La4)
static uint8_t styOut = 0;   // 0 yok, 1 kulaklık, 2 hoparlör
static uint32_t styVibAt = 0;

static int styMidi(int k) { return 45 + 12 * styOct + k; }
static String styNoteName(int k) {
  int m = styMidi(k);
  return String(STY_NAMES[(m - 57 + 120) % 12]) + " " + String(m / 12 - 1);
}
static bool styIsBlack(int k) {
  for (int i = 0; i < 12; i++)
    if (STY_BLACK_AFTER[i] == k) return true;
  return false;
}
// Dokunulan tuş: üst kısımda siyahlar önce, sonra beyazlar
static int styKeyAt(int x, int y) {
  if (y < STY_KB_Y || y >= STY_KB_Y + STY_KB_H) return -1;
  if (y < STY_KB_Y + STY_BK_H)
    for (int i = 0; i < 11; i++) {
      int bx = STY_X0 + (i + 1) * STY_WW;
      if (STY_BLACK_AFTER[i] >= 0 && x >= bx - 9 && x <= bx + 9) return STY_BLACK_AFTER[i];
    }
  int i = constrain((x - STY_X0) / STY_WW, 0, 11);
  return STY_WHITE[i];
}

static uint16_t styWhiteCol() { return mix565(C_SURF, C_TEXT2, 0.55f); }  // metal tuşlar
static void styDrawWhite(int i, bool on) {
  int x = STY_X0 + i * STY_WW;
  uint16_t c = on ? C_ACC : styWhiteCol();
  tft.fillRect(x + 1, STY_KB_Y, STY_WW - 2, STY_KB_H, c);
  text(STY_NAMES[STY_WHITE[i] % 12], x + STY_WW / 2, STY_KB_Y + STY_KB_H - 10, F_XS, C_BG, c, MC_DATUM);
}
static void styDrawBlack(int i, bool on) {
  int bx = STY_X0 + (i + 1) * STY_WW;
  tft.fillRect(bx - 8, STY_KB_Y, 16, STY_BK_H, on ? C_ACC : C_BG);
  tft.drawRect(bx - 8, STY_KB_Y, 16, STY_BK_H, C_LINE);
}
static void styDrawKey(int k, bool on) {
  for (int i = 0; i < 12; i++) {
    if (STY_WHITE[i] == k) {  // beyazın üstündeki siyahlar yeniden
      styDrawWhite(i, on);
      if (i > 0 && STY_BLACK_AFTER[i - 1] >= 0) styDrawBlack(i - 1, STY_BLACK_AFTER[i - 1] == styKey && styKey != k);
      if (STY_BLACK_AFTER[i] >= 0) styDrawBlack(i, STY_BLACK_AFTER[i] == styKey && styKey != k);
      return;
    }
    if (STY_BLACK_AFTER[i] == k) return styDrawBlack(i, on);
  }
}

static String styOutText() {
  if (styOut == 1) return "Kulaklıktan";
  if (styOut == 2) return "Hoparlörden";
  return "Kulaklık bağla";
}
static void styDrawInfo() {
  fillBg(0, HDR_H, SCR_W, 44);
  text(styKey >= 0 ? styNoteName(styKey) : String("—"), 12, HDR_H + 22, F_MD, styKey >= 0 ? C_ACC : C_TEXT3, C_BG, ML_DATUM);
  if (styOut) text(styOutText(), 308, HDR_H + 22, F_XS, C_TEXT2, C_BG, MR_DATUM);
  else {  // dokun: Kulaklık ekranı
    text(styOutText(), 292, HDR_H + 22, F_XS, C_ACC, C_BG, MR_DATUM);
    drawIcon(I_RIGHT, 294, HDR_H + 15, 14, C_ACC, C_BG);
  }
}
static void styDrawControls() {
  fillBg(0, HDR_H + 44, SCR_W, STY_KB_Y - HDR_H - 44);
  segmented(12, HDR_H + 50, 170, 28, STY_OCT, 3, styOct);
  text("Titreşim", 196, HDR_H + 64, F_SM, C_TEXT, C_BG, ML_DATUM);
  toggleSw(272, HDR_H + 52, syVib, C_BG);
}
static void styDraw(bool full) {
  if (full) {
    header("Stylophone");
    fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
    for (int i = 0; i < 12; i++) styDrawWhite(i, STY_WHITE[i] == styKey);
    for (int i = 0; i < 11; i++)
      if (STY_BLACK_AFTER[i] >= 0) styDrawBlack(i, STY_BLACK_AFTER[i] == styKey);
  }
  styDrawInfo();
  styDrawControls();
}

// Ses çıkışı: kulaklık bağlıysa Bluetooth, değilse hoparlör açıksa SPEAK, yoksa sessiz
static void styPickOut() {
  uint8_t o = plBtConnected() ? 1 : cfg.speaker ? 2 : 0;
  if (o == styOut) return;
  if (styOut == 2) spkTone(0);
  if (styOut == 1) syStop();
  styOut = o;
  if (o == 1) syStart(SY_STYLO);
  styDrawInfo();
}
static void styPress(int k) {
  if (k == styKey) return;
  int old = styKey;
  styKey = k;
  if (old >= 0) styDrawKey(old, false);
  if (k >= 0) styDrawKey(k, true);
  if (styOut == 1 && k >= 0 && syMode != SY_STYLO) syStart(SY_STYLO);  // arada şarkı ya da odak sesi başladıysa
  if (styOut == 1) syInc = k >= 0 ? syIncForMidi(styMidi(k)) : 0;
  if (styOut == 2) spkTone(k >= 0 ? (uint16_t)syFreqForMidi(styMidi(k)) : 0);
  styDrawInfo();
}
static bool styRaw(uint8_t ev, int x, int y) {
  if (ev == TE_DOWN && y < STY_KB_Y) return false;  // üstteki düğmeler: dokunma olarak
  if (ev == TE_UP) styPress(-1);
  else styPress(styKeyAt(x, y));
  return true;
}
static void styTap(int x, int y) {
  if (y >= HDR_H && y < HDR_H + 44 && x > 200 && !styOut) {
    playerOpenBt();
    return;
  }
  if (y >= HDR_H + 46 && y < HDR_H + 82) {
    if (x < 190) {
      styOct = segmentedHit(x, 12, 170, 3);
    } else {
      syVib = !syVib;
    }
    styDrawControls();
  }
}
static void styTick() {
  styPickOut();
  // Hoparlörde titreşim: ~6 Hz, ±%1,5 (kulaklıkta synth.h yapar)
  if (styOut == 2 && styKey >= 0 && syVib && millis() - styVibAt >= 20) {
    styVibAt = millis();
    float ph = (millis() % 167) / 167.0f;
    float tri = ph < 0.5f ? ph * 4 - 1 : 3 - ph * 4;
    spkTone((uint16_t)(syFreqForMidi(styMidi(styKey)) * (1 + 0.015f * tri)));
  }
}
static void styOpen() {
  styKey = -1;
  styOut = 0;
  styPickOut();
}
static void styClose() {
  styPress(-1);
  if (styOut == 2) spkTone(0);
  if (styOut == 1 || syMode == SY_STYLO) syStop();
  styOut = 0;
}
static bool styBack() { return false; }

static const App APP_STYLO = {"Stylophone", "Stylophone", I_STYLO, styOpen, styDraw, styTap, nullptr, nullptr, styRaw, styTick, styBack, styClose};
