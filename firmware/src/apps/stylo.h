#pragma once
// Stylophone (müzik oturumu): ekrandaki tuş şeridine kalemle ya da parmakla dokunup gezdirerek çalınır,
// 1967'deki cep çalgısı gibi: bir buçuk oktav (La2'den Mi4'e 20 yarım ses; tuşlarda asıl çalgının 1-12
// numaraları, notalar bu numaralarla yazılır), tek ses, vızıltılı dar darbe, isteğe bağlı titreşim.
// Ses kulaklıktan (Bluetooth; ~0,1-0,3 sn gecikmeli) ya da kulaklık yoksa SPEAK soketindeki hoparlörden
// (gecikmesiz; Ayarlar → Ekran → Hoparlör). Ses üreteci music/synth.h. Açılınca çalan şarkı duraklar.
#include "player.h"

static const int STY_KB_Y = 112, STY_KB_H = 124, STY_BK_H = 70, STY_WW = 26, STY_X0 = 4, STY_BW = 9;
static const uint8_t STY_WHITE[12] = {0, 2, 3, 5, 7, 8, 10, 12, 14, 15, 17, 19};  // beyaz tuşların La'dan uzaklığı
static const int8_t STY_BLACK_AFTER[12] = {1, -1, 4, 6, -1, 9, 11, 13, -1, 16, 18, -1};  // beyaz i'den sonraki siyah
static const char* const STY_NAMES[12] = {"La", "La#", "Si", "Do", "Do#", "Re", "Re#", "Mi", "Fa", "Fa#", "Sol", "Sol#"};
static const char* const STY_OCT[3] = {"Pes", "Normal", "İnce"};  // asıl çalgının 1, 2, 3 ayarı

static int8_t styKey = -1;   // basılı tuş (0-19), -1 yok
static uint8_t styOct = 1;   // 1 normal: asıl Stylophone gibi La2 (110 Hz) - Mi4; 0 bir oktav pes, 2 bir oktav ince
static uint8_t styOut = 0;   // 0 yok, 1 kulaklık, 2 hoparlör
static uint32_t styVibAt = 0;
static bool styLoaded = false;

static int styMidi(int k) { return 33 + 12 * styOct + k; }
static String styNoteName(int k) {
  int m = styMidi(k);
  return String(STY_NAMES[(m - 57 + 120) % 12]) + " " + String(m / 12 - 1);
}
// Asıl çalgıdaki numara: beyazlar 1-12, siyahlar "1½" gibi (Stylophone notaları bu numaralarla yazılır)
static String styNum(int k) {
  for (int i = 0; i < 12; i++) {
    if (STY_WHITE[i] == k) return String(i + 1);
    if (STY_BLACK_AFTER[i] == k) return String(i + 1) + "½";
  }
  return "";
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
      if (STY_BLACK_AFTER[i] >= 0 && x >= bx - STY_BW && x <= bx + STY_BW) return STY_BLACK_AFTER[i];
    }
  int i = constrain((x - STY_X0) / STY_WW, 0, 11);
  return STY_WHITE[i];
}
// Sürüklerken tuş sınırında titreyen dokunmatik notayı oynatmasın: yeni tuşun en az 3 px içine girilmeli
static bool styFirm(int k, int x, int y) {
  static const int8_t D[4][2] = {{-3, 0}, {3, 0}, {0, -3}, {0, 3}};
  for (auto& d : D)
    if (styKeyAt(x + d[0], y + d[1]) != k) return false;
  return true;
}
static void styLoad() {
  if (styLoaded) return;
  styLoaded = true;
  Lock l;
  prefs.begin("muzik", true);
  styOct = std::min<uint8_t>(prefs.getUChar("sto", 1), 2);
  syVib = prefs.getUChar("stv", 0);
  prefs.end();
}
static void stySave() {
  Lock l;
  prefs.begin("muzik", false);
  prefs.putUChar("sto", styOct);
  prefs.putUChar("stv", syVib);
  prefs.end();
}

static uint16_t styWhiteCol() { return mix565(C_SURF, C_TEXT2, 0.55f); }  // metal tuşlar
static void styDrawWhite(int i, bool on) {
  int x = STY_X0 + i * STY_WW;
  uint16_t c = on ? C_ACC : styWhiteCol();
  tft.fillRect(x + 1, STY_KB_Y, STY_WW - 2, STY_KB_H, c);
  text(String(i + 1), x + STY_WW / 2, STY_KB_Y + STY_KB_H - 12, F_SM, C_BG, c, MC_DATUM);  // asıl çalgının numarası
  text(STY_NAMES[STY_WHITE[i] % 12], x + STY_WW / 2, STY_KB_Y + STY_KB_H - 30, F_XS, mix565(c, C_BG, 0.45f), c, MC_DATUM);
}
static void styDrawBlack(int i, bool on) {
  int bx = STY_X0 + (i + 1) * STY_WW;
  uint16_t c = on ? C_ACC : C_BG;
  tft.fillRect(bx - STY_BW, STY_KB_Y, 2 * STY_BW + 1, STY_BK_H, c);
  tft.drawRect(bx - STY_BW, STY_KB_Y, 2 * STY_BW + 1, STY_BK_H, C_LINE);
  text("½", bx + 1, STY_KB_Y + STY_BK_H - 10, F_XS, on ? C_BG : C_TEXT3, c, MC_DATUM);  // soldakinin buçuğu: 7 → 7½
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
  if (styKey >= 0) {  // numara ve nota: "7½  Sol# 3"
    String n = styNum(styKey);
    text(n, 12, HDR_H + 22, F_MD, C_ACC, C_BG, ML_DATUM);
    text(styNoteName(styKey), 22 + textW(n, F_MD), HDR_H + 24, F_SM, C_TEXT2, C_BG, ML_DATUM);
  } else {
    text("—", 12, HDR_H + 22, F_MD, C_TEXT3, C_BG, ML_DATUM);
  }
  if (styOut) text(styOutText(), 308, HDR_H + 22, F_XS, C_TEXT2, C_BG, MR_DATUM);
  else {  // dokun: Kulaklık ekranı
    text(styOutText(), 292, HDR_H + 22, F_XS, C_ACC, C_BG, MR_DATUM);
    drawIcon(I_RIGHT, 294, HDR_H + 15, 14, C_ACC, C_BG);
  }
}
static void styDrawControls() {
  fillBg(0, HDR_H + 44, SCR_W, STY_KB_Y - HDR_H - 44);
  segmented(12, HDR_H + 50, 186, 28, STY_OCT, 3, styOct);
  text("Titreşim", 206, HDR_H + 64, F_XS, C_TEXT, C_BG, ML_DATUM);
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
  if (styOut == 2) spkVoice(k >= 0 ? (uint16_t)syFreqForMidi(styMidi(k)) : 0);
  styDrawInfo();
}
static bool styRaw(uint8_t ev, int x, int y) {
  if (ev == TE_DOWN && y < STY_KB_Y) return false;  // üstteki düğmeler: dokunma olarak
  if (ev == TE_UP) {
    styPress(-1);
    return true;
  }
  int k = styKeyAt(x, y);
  if (ev == TE_MOVE && styKey >= 0 && k != styKey && !styFirm(k, x, y)) return true;  // sınırda: eski tuş sürer
  styPress(k);
  return true;
}
static void styTap(int x, int y) {
  if (y >= HDR_H && y < HDR_H + 44 && x > 200 && !styOut) {
    playerOpenBt();
    return;
  }
  if (y >= HDR_H + 46 && y < HDR_H + 82) {
    if (x < 202) {
      styOct = segmentedHit(x, 12, 186, 3);
    } else {
      syVib = !syVib;
    }
    stySave();
    styDrawControls();
  }
}
static void styTick() {
  styPickOut();
  // Hoparlörde titreşim: ~7 Hz, ±%2,5 (kulaklıkta synth.h yapar)
  if (styOut == 2 && styKey >= 0 && syVib && millis() - styVibAt >= 15) {
    styVibAt = millis();
    float x = (millis() % 143) / 71.5f - 1;
    spkVoice((uint16_t)(syFreqForMidi(styMidi(styKey)) * (1 + 0.025f * 4 * x * (1 - fabsf(x)))));
  }
}
static void styOpen() {
  styLoad();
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
