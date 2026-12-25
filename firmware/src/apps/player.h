#pragma once
// Müzik oturumunun kendi alanı (DX_MUSIC). Oturumun ana ekranı burasıdır (os/home.h): Sahne, müzikle canlı.
//   Sahne (music/stageui.h) · Raf: şarkılar (music/shelf.h) · Masa: ses (music/mixui.h) · Kulaklık (burada)
// Çalma arka planda sürer: uygulamalara geçince de çalar. Çalar: music/player.h, sahne motoru: music/stage.h.
#include "../music/player.h"

enum PlScreen : uint8_t { PS_NOW, PS_LIB, PS_BT, PS_MIX, PS_SCENES, PS_HELP };
static uint8_t plaScr = PS_NOW;
static uint32_t plaSeenGen = 0, plaSeenBt = 0;
static void plaGo(uint8_t s);
static const int PLA_BT_ROW = 26;
// Bağlıyken üstte tanının üç satırı ve ses kalitesi durur, liste onların altından başlar
static bool plaBtDiag() { return plBtConnected() && plDiag.have; }
static int plaBtQ() { return HDR_H + (plaBtDiag() ? 91 : 80); }  // ses kalitesi seçicisi
static int plaBtY() { return plBtConnected() ? plaBtQ() + 48 : HDR_H + 98; }
static int plaBtRows() { return (SCR_H - plaBtY()) / PLA_BT_ROW; }

// Kulaklığa giden yolun hangi adımda olduğu (takılırsa ekranda görünsün)
static String plaBtLine() {
  String n = plTarget.length() ? plTarget : String("kulaklık");
  if (!plBtConnected()) return plTarget.length() ? "Bağlanıyor: " + plTarget : String("Kulaklık seçilmedi · dokun");
  if (plWant && !plAudio) return "Ses akışı açılıyor: " + n;
  if (plStalled()) return plShort() ? "Bellek az, ses bekliyor (" + String(plHeap8() / 1024) + " KB)" : "Bağlantı tıkandı: " + n;
  return plTarget.length() ? plTarget : String("Kulaklık bağlı");
}

#include "../music/stageui.h"

// --- Kulaklık ---
static void plaDrawBt(bool full) {
  if (full) header("Kulaklık");
  fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  bool c = plBtConnected();
  drawIcon(I_HEADPHONES, 12, HDR_H + 12, 24, c ? C_ACC : C_TEXT3, C_BG);
  text(fit(c ? (plTarget.length() ? plTarget : String("Bağlı")) : (plTarget.length() ? "Bağlanıyor: " + plTarget : String("Bağlı değil")),
           F_MD, 262),
       46, HDR_H + 8, F_MD, C_TEXT, C_BG);
  text(c        ? (plAudio ? "Bağlı · ses paketi " + String(plPktBytes()) + " bayt" + (plaBtDiag() && plDiag.late ? " · bellek az" : "") : String("Bağlı · ses buradan gidiyor"))
       : plSafe ? String("Bu açılışta kendiliğinden bağlanmıyor: listeden seç")
                : String("Kulaklığı eşleşme kipine al, listeden seç"),
       46, HDR_H + 30, F_XS, plSafe && !c ? C_ACC : C_TEXT2, C_BG);
  if (plaBtDiag()) {  // tanı: son tam dakika (takılmanın kaynağı burada görünür)
    bool bad = plDiag.gaps || plDiag.stalls || plDiag.hiccups || plDiag.late;
    String a = "Son dakika: " + String(plDiag.hiccups) + " kısa kesinti · " + String(plDiag.gaps) + " boşluk · " +
               String(plDiag.stalls) + " tıkanma";
    String b = "Bluetooth'a en az " + String(plDiag.btLowKb) + " KB · ara " + String(plDiag.pullMaxMs) + " ms · " +
               String((int)(svFps + 0.5f)) + " kare/sn";
    String d = (plDiag.sizeKb ? "Ön bellek " + String(plDiag.lowKb) + "/" + String(plDiag.sizeKb) + " KB · " : String("Ön bellek yok · ")) +
               "SD " + String(plDiag.rdMs) + " · çözme " + String(plDiag.decMs) + " · ses " + String(plDiag.fxMs) + " ms";
    text(fit(a, F_XS, 296), 12, HDR_H + 47, F_XS, bad ? C_ACC : C_TEXT2, C_BG);
    text(fit(b, F_XS, 296), 12, HDR_H + 61, F_XS, C_TEXT3, C_BG);
    text(fit(d, F_XS, 296), 12, HDR_H + 75, F_XS, C_TEXT3, C_BG);
  } else {
    auto ls = wrapText("Telefona bağlıysa önce telefondan ayır. Seçtiğin kulaklık sonraki açılışlarda kendiliğinden bağlanır.", F_XS, 296, 2);
    for (size_t i = 0; i < ls.size(); i++) text(ls[i], 12, HDR_H + 50 + i * 14, F_XS, C_TEXT3, C_BG);
  }
  if (c) {
    text("Ses kalitesi", 12, plaBtQ() + 11, F_XS, C_TEXT2, C_BG, ML_DATUM);
    segmented(96, plaBtQ(), 212, 22, PL_RATE_NAME, 3, plQual);
  }
  sectionLabel(plaBtY() - 20, "Bulunan cihazlar");
  if (plTarget.length()) text("Unut", 308, plaBtY() - 20, F_XS, C_ACC, C_BG, TR_DATUM);
  std::vector<PlDev> list = plBtList();
  for (int i = 0; i < (int)list.size() && i < plaBtRows(); i++) {
    int y = plaBtY() + i * PLA_BT_ROW;
    bool on = list[i].name == plTarget;
    drawIcon(I_HEADPHONES, 14, y + 5, 16, on ? C_ACC : C_TEXT2, C_BG);
    text(fit(list[i].name, F_SM, 200), 40, y + PLA_BT_ROW / 2, F_SM, C_TEXT, C_BG, ML_DATUM);
    text(on ? (c ? "Bağlı" : "Seçili") : String(list[i].rssi) + " dBm", 308, y + PLA_BT_ROW / 2, F_XS, on ? C_ACC : C_TEXT3, C_BG,
         MR_DATUM);
    hline(40, y + PLA_BT_ROW - 1, 268);
  }
  if (list.empty())
    text(c ? "Bağlıyken yeni cihaz aranmaz" : "Aranıyor…", 160, plaBtY() + 40, F_SM, C_TEXT3, C_BG, MC_DATUM);
}

static void plaDraw(bool full) {
  plaSeenGen = plGen;
  plaSeenBt = plBtGen;
  if (plaScr != PS_NOW) svMid = false, svHeart = 0, plSpinTo = 1;
  switch (plaScr) {
    case PS_NOW: stDraw(); break;
    case PS_LIB: rfDraw(full); break;
    case PS_MIX: mxDraw(full); break;
    case PS_SCENES: scnDraw(); break;
    case PS_HELP: hlpDraw(); break;
    default: plaDrawBt(full);
  }
}
static void plaGo(uint8_t s) {
  if (plaScr == PS_MIX && s != PS_MIX) mxLeave();
  if (s == PS_LIB && plaScr != PS_LIB) {  // rafta çalan şarkının yerinde aç
    rfTab = plFavOnly && !plFav.empty() ? 1 : 0;
    rfShowCurrent();
  }
  plaScr = s;
  plaDraw(true);
}
static void plaPlayed() {  // raftan seçildi
  stPanel = true;
  stShownAt = millis();
  plaGo(PS_NOW);
}
static bool plaBack() {
  if (plaScr == PS_NOW) return false;
  plaGo(PS_NOW);
  return true;
}

static void plaTap(int x, int y) {
  if (plaScr == PS_NOW) return stTopTap(x);  // üst çubuk; gerisi stRaw'da
  if (plaScr == PS_HELP) return plaGo(PS_NOW);
  if (y < HDR_H && x < 36) {
    plaBack();
    return;
  }
  if (plaScr == PS_SCENES) return scnTap(x, y);
  if (plaScr == PS_MIX) return mxTap(x, y);
  if (plaScr == PS_LIB) {
    if (y < HDR_H && x >= 38 && x < 274) {
      rfTab = segmentedHit(x, 38, 236, 3);
      rfShowCurrent();
      rfDraw(true);
    }
    return;
  }
  if (plBtConnected() && inRect(x, y, 90, plaBtQ() - 4, 224, 28)) {
    int q = segmentedHit(x, 96, 212, 3);
    if (q < 0 || q == plQual) return;
    plSetQual(q);
    plaSeenBt = plBtGen;
    plaDrawBt(false);
    toast(q == 0 ? "En iyi ses (328 kbps)" : q == 1 ? "Biraz daha az veri (229 kbps): kesintiye daha dayanıklı" : "En az veri (168 kbps): uzakta ya da ses kesiliyorsa");
    return;
  }
  if (y >= plaBtY() - 24 && y < plaBtY() - 2 && x >= 250 && plTarget.length()) {
    dialog("Kulaklık unutulsun mu?", plTarget + " bir daha kendiliğinden bağlanmaz.", {"Vazgeç", "Unut"}, [](int c) {
      if (c == 1) plBtForget();
    });
    return;
  }
  int i = (y - plaBtY()) / PLA_BT_ROW;
  std::vector<PlDev> list = plBtList();  // ekrandaki sırayla aynı
  if (y >= plaBtY() && i >= 0 && i < (int)list.size() && i < plaBtRows()) {
    plBtPick(list[i].name);
    plaDrawBt(false);
  }
}
static bool plaRaw(uint8_t ev, int x, int y) {
  if (plaScr == PS_NOW || (stt.down && ev != TE_DOWN)) return stRaw(ev, x, y);
  if (plaScr == PS_LIB) return rfRaw(ev, x, y);
  if (plaScr == PS_MIX) return mxRaw(ev, x, y);
  return false;
}
static void plaTick() {
  uint32_t ms = millis();
  if (plPlaying && !svMid) scStep(ms, (float*)svBuf);
  if (scrOff) return;  // ekran kapalı: yalnızca ses
  stSongTick(ms);
  stCalmTick(ms);
  if (plaScr == PS_NOW) {
    if (plaSeenGen != plGen || plaSeenBt != plBtGen) {
      plaSeenGen = plGen, plaSeenBt = plBtGen;
      stPanDirty = stTextDirty = true;
    }
    stTick(ms);
    return;
  }
  static uint32_t last = 0;  // öteki ekranlar da canlı: tayf ilerlesin
  scShow(ms, std::min(0.1f, (ms - last) * 0.001f), plPlaying && plAudio);
  last = ms;
  if (plaScr == PS_LIB) {
    if (plaSeenGen != plGen) plaSeenGen = plGen, rfDirty = true;
    rfTick(ms);
  } else if (plaScr == PS_MIX) {
    mxTick(ms);
  } else if (plaScr == PS_BT && plaSeenBt != plBtGen && !toastUntil) {
    plaSeenBt = plBtGen;
    plaDrawBt(false);
  }
}
static void plaOpen() {
  static bool once = false;
  plaScr = PS_NOW;
  if (once) return;
  once = true;
  stLoad();
  Lock l;
  prefs.begin("muzik", false);
  if (!prefs.getBool("yar", false)) {  // ilk açılış: hareketler
    prefs.putBool("yar", true);
    plaScr = PS_HELP;
  }
  prefs.end();
}
static void plaClose() {
  svMid = false;
  if (plSpinTo != 1) plSpinTo = 1;
  stt = StTouch();
  mxLeave();
  plSave();
}

static const App APP_PLAYER = {"Müzik", "Sahne", I_HEADPHONES, plaOpen, plaDraw, plaTap, nullptr, nullptr, plaRaw, plaTick, plaBack, plaClose, true};

// Ayarlar'dan ya da sistem menüsünden doğrudan
static void playerOpenBt() {
  appOpen(&APP_PLAYER);
  plaGo(PS_BT);
}
static bool plaScrIsBt() { return curApp == &APP_PLAYER && plaScr == PS_BT; }
static void playerOpenLib() {
  appOpen(&APP_PLAYER);
  plaGo(PS_LIB);
}
