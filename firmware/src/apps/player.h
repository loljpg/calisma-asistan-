#pragma once
// Müzik (yalnızca müzik oturumu, DX_MUSIC): çalan şarkı, kitaplık, kulaklık seçimi. Çalma arka planda
// sürer: uygulamadan çıkınca da çalar (ana ekranda sağ üstte görünür). Çalar: music/player.h.
#include "../music/player.h"

enum PlScreen : uint8_t { PS_NOW, PS_LIB, PS_BT, PS_JUMP };
static uint8_t plaScr = PS_NOW;
static int plaFirst = 0;
static uint32_t plaSeenGen = 0, plaSeenBt = 0;
static const int PLA_ROW = 32, PLA_ROWS = 6;
static const int PLA_BT_ROW = 26;
// Liste, bağlıyken tanının üç satırına yer açmak için 14 px aşağıda başlar
static bool plaBtDiag() { return plBtConnected() && plDiag.have; }
static int plaBtY() { return HDR_H + (plaBtDiag() ? 112 : 98); }
static int plaBtRows() { return (SCR_H - plaBtY()) / PLA_BT_ROW; }

// Kulaklığa giden yolun hangi adımda olduğu (takılırsa ekranda görünsün)
static String plaBtLine() {
  String n = plTarget.length() ? plTarget : String("kulaklık");
  if (!plBtConnected()) return plTarget.length() ? "Bağlanıyor: " + plTarget : String("Kulaklık seçilmedi · dokun");
  if (plWant && !plAudio) return "Ses akışı açılıyor: " + n;
  if (plPlaying && millis() - plPullAt > 3000) return "Bağlantı tıkandı: " + n;
  return plTarget.length() ? plTarget : String("Kulaklık bağlı");
}

// --- Çalan ---
static void plaDrawInfo() {
  fillBg(0, HDR_H, SCR_W, 88);
  // Kapak yerine plak: oluklu disk, ortada etiket (çalarken vurgu renginde); favoriyse etikette kalp.
  // Dokununca favori (plaTap).
  panel(12, HDR_H + 8, 72, 72, C_SURF, C_LINE);
  int cx = 48, cy = HDR_H + 44;
  tft.fillCircle(cx, cy, 31, C_BG);
  for (int r = 28; r > 14; r -= 3) tft.drawCircle(cx, cy, r, mix565(C_BG, C_LINE, r % 2 ? 0.9f : 0.55f));
  uint16_t lab = plPlaying ? C_ACC : C_TEXT3;
  tft.fillCircle(cx, cy, 12, lab);
  if (plCur >= 0 && plIsFav(plCur)) drawIcon(I_HEART, cx - 8, cy - 8, 16, C_BG, lab);
  else tft.fillCircle(cx, cy, 2, C_BG);
  if (plCur < 0) {
    text(plCount() ? "Bir şarkı seç" : "SD kartta şarkı yok", 96, HDR_H + 12, F_MD, C_TEXT, C_BG);
    text(plCount() ? String(plCount()) + " şarkı · listeye dokun" : String("MP3'leri Muzik klasörüne koy"), 96, HDR_H + 36, F_SM,
         C_TEXT2, C_BG);
  } else {
    auto ts = wrapText(plTitle, F_MD, 212, 2);
    int y = HDR_H + 8;
    for (auto& l : ts) {
      text(l, 96, y, F_MD, C_TEXT, C_BG);
      y += 22;
    }
    String sub = plArtist.length() ? plArtist : plFolder;
    if (sub.length()) text(fit(sub, F_SM, 212), 96, y + 2, F_SM, C_TEXT2, C_BG);
  }
  bool c = plBtConnected();
  String bl = plErr.length() ? plErr : plaBtLine();
  text(fit(bl, F_XS, 212), 96, HDR_H + 68, F_XS, plErr.length() || !c ? C_ACC : C_TEXT3, C_BG);
}

static void plaDrawProgress() {  // çizgiye dokununca sarılır
  fillBg(12, 116, 296, 28);
  uint32_t p = plPosMs(), d = plDurMs;
  int pc = d ? (int)((uint64_t)std::min(p, d) * 100 / d) : 0;
  progress(12, 122, 296, 2, pc, C_ACC);
  if (d) tft.fillCircle(12 + 296 * pc / 100, 123, 4, C_ACC);
  text(fmtMs(p), 12, 130, F_XS, C_TEXT2, C_BG);
  if (d) text(fmtMs(d), 308, 130, F_XS, C_TEXT2, C_BG, TR_DATUM);
  if (plSleepAt || plSleepEnd)
    text(plSleepEnd ? String("Uyku: şarkı bitince") : "Uyku: " + String(plSleepLeftMin()) + " dk", 160, 130, F_XS, C_ACC, C_BG, TC_DATUM);
}

static void plaDrawControls() {
  fillBg(0, 148, SCR_W, 46);
  iconButton(12, 152, 36, I_SHUFFLE, plShuffle ? B_ON : B_NORMAL);
  iconButton(74, 150, 40, I_PREV);
  panel(124, 148, 72, 44, C_ACCBG, C_ACC);
  drawIcon(plWant ? I_PAUSE : I_PLAY, 148, 158, 24, C_TEXT, C_ACCBG);
  iconButton(206, 150, 40, I_NEXT);
  iconButton(272, 152, 36, I_REPEAT, plRepeat ? B_ON : B_NORMAL);
  if (plRepeat == 2) text("1", 302, 154, F_XS, C_ACC, C_ACCBG, TR_DATUM);
}

static void plaDrawVolume() {
  fillBg(0, 198, SCR_W, 42);
  drawIcon(plVol ? I_VOLUME : I_SPEAKER_OFF, 12, 207, 20, C_TEXT2, C_BG);
  iconButton(40, 202, 30, I_MINUS);
  progress(80, 216, 156, 2, plVol, C_TEXT);
  text(String(plVol), 268, 210, F_XS, C_TEXT3, C_BG, TR_DATUM);
  iconButton(278, 202, 30, I_PLUS);
}

static void plaNowActions() {
  headerAction(0, I_HEADPHONES, plBtConnected());
  headerAction(1, I_LIST);
  headerAction(2, I_MOON, plSleepAt || plSleepEnd);  // uyku zamanlayıcısı
  headerAction(3, I_MORE);                          // seçenekler
}

static void plaDrawNow(bool full) {
  if (full) {
    header("Müzik");
    plaNowActions();
    fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  }
  plaDrawInfo();
  plaDrawProgress();
  plaDrawControls();
  plaDrawVolume();
}

// --- Kitaplık (kalp: yalnızca favoriler; oradan seçilince sıradaki ve karışık da favorilerden) ---
static bool plaFavView = false;
static int plaLibN() { return plaFavView ? (int)plFav.size() : plCount(); }
static int plaLibAt(int r) { return plaFavView ? plFav[r] : r; }
static void plaDrawLib(bool full) {
  if (full) {
    header(plaFavView ? "Favoriler · " + String(plFav.size()) : "Kitaplık · " + String(plCount()) + (plCapped ? "+" : "") + " şarkı");
    headerAction(0, I_HEART, plaFavView);
    if (plaLibN() > PLA_ROWS) headerAction(1, I_GRID);  // harfe ya da klasöre atla
  }
  if (!plaLibN()) {
    fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
    if (plaFavView) emptyState(HDR_H, SCR_H - HDR_H, I_HEART, "Favori yok", "Çalan şarkının kapağına dokununca favorilere eklenir.");
    else emptyState(HDR_H, SCR_H - HDR_H, I_NOTE, "SD kartta şarkı yok", "MP3 dosyalarını SD karttaki Muzik klasörüne koy.");
    return;
  }
  int n = plaLibN();
  plaFirst = constrain(plaFirst, 0, std::max(0, n - PLA_ROWS));
  for (int r = 0; r < PLA_ROWS + 1; r++) {
    int i = plaFirst + r, y = HDR_H + r * PLA_ROW;
    int h = std::min(PLA_ROW, SCR_H - y);
    fillBg(0, y, SCR_W, h);
    if (r >= PLA_ROWS || i >= n) continue;
    int t = plaLibAt(i);
    bool on = t == plCur, fav = plIsFav(t);
    if (on) tft.fillRect(0, y + 6, 3, PLA_ROW - 12, C_ACC);
    drawIcon(fav ? I_HEART : I_NOTE, 12, y + 7, 18, on || fav ? C_ACC : C_TEXT3, C_BG);
    text(fit(plTrackName(t), F_SM, 220), 40, y + 9, F_SM, on ? C_TEXT : C_TEXT2, C_BG);
    text(fit(plFolderOf(t), F_XS, 60), 308, y + 11, F_XS, C_TEXT3, C_BG, TR_DATUM);
    hline(40, y + PLA_ROW - 1, 268);
  }
  scrollBar(HDR_H, PLA_ROW * PLA_ROWS, plaFirst, PLA_ROWS, n);
}

// --- Atla: harfe (kitaplık ya da favoriler) ya da klasöre (kitaplık, birden çok klasör varsa) ---
static uint8_t plaJumpTab = 0;  // 0 harf, 1 klasör
static int plaJumpFirst = 0;
static const int PLA_J_CW = 38, PLA_J_CH = 40, PLA_J_ROW = 30, PLA_J_ROWS = 5;
static bool plaJumpDirs() { return !plaFavView && plDirAt.size() > 1; }
static int plaJumpY() { return HDR_H + (plaJumpDirs() ? 38 : 14); }
static int plaJumpRow(int letter) {  // görünümde o harfle başlayan ilk şarkı
  for (int r = 0, n = plaLibN(); r < n; r++) {
    int t = plaLibAt(r);
    if (t < (int)plLetter.size() && plLetter[t] == letter) return r;
  }
  return -1;
}
static void plaDrawJump(bool full) {
  if (full) header("Atla");
  if (!plaJumpDirs()) plaJumpTab = 0;
  fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  if (plaJumpDirs()) {
    static const char* const T[] = {"Harf", "Klasör"};
    segmented(12, HDR_H + 6, 296, 26, T, 2, plaJumpTab);
  }
  int y0 = plaJumpY();
  if (plaJumpTab == 0) {
    for (int i = 0; i < PL_ABC_N; i++) {
      int x = 8 + (i % 8) * PLA_J_CW, y = y0 + (i / 8) * PLA_J_CH;
      bool has = plaJumpRow(i) >= 0;
      if (has) tft.fillRoundRect(x + 2, y + 2, PLA_J_CW - 4, PLA_J_CH - 4, 6, C_SURF);
      text(PL_ABC[i], x + PLA_J_CW / 2, y + PLA_J_CH / 2, F_MD, has ? C_TEXT : C_TEXT3, has ? C_SURF : C_BG, MC_DATUM);
    }
    return;
  }
  int n = plDirAt.size();
  plaJumpFirst = constrain(plaJumpFirst, 0, std::max(0, n - PLA_J_ROWS));
  for (int r = 0; r < PLA_J_ROWS && plaJumpFirst + r < n; r++) {
    int k = plaJumpFirst + r, y = y0 + r * PLA_J_ROW;
    bool here = plCur >= 0 && plFolderOf(plCur) == plFolderOf(plDirAt[k]);
    drawIcon(I_FOLDER, 12, y + 6, 18, here ? C_ACC : C_TEXT3, C_BG);
    text(fit(plFolderOf(plDirAt[k]), F_SM, 250), 40, y + PLA_J_ROW / 2, F_SM, C_TEXT, C_BG, ML_DATUM);
    hline(40, y + PLA_J_ROW - 1, 268);
  }
  scrollBar(y0, PLA_J_ROW * PLA_J_ROWS, plaJumpFirst, PLA_J_ROWS, n);
}
static void plaJumpTap(int x, int y) {
  if (plaJumpDirs() && y >= HDR_H && y < HDR_H + 34) {
    plaJumpTab = segmentedHit(x, 12, 296, 2);
    plaJumpFirst = 0;
    plaDrawJump(false);
    return;
  }
  int y0 = plaJumpY();
  if (y < y0) return;
  int row = -1;
  if (plaJumpTab == 0) {
    int c = (x - 8) / PLA_J_CW, r = (y - y0) / PLA_J_CH;
    if (x < 8 || c > 7 || r > 3) return;
    row = plaJumpRow(r * 8 + c);
    if (row < 0) return;  // o harfle şarkı yok
  } else {
    int k = plaJumpFirst + (y - y0) / PLA_J_ROW;
    if ((y - y0) / PLA_J_ROW >= PLA_J_ROWS || k >= (int)plDirAt.size()) return;
    row = plDirAt[k];
  }
  plaFirst = row;
  plaScr = PS_LIB;
  plaDrawLib(true);
}

// --- Kulaklık ---
static void plaDrawBt(bool full) {
  if (full) header("Kulaklık");
  fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  bool c = plBtConnected();
  drawIcon(I_HEADPHONES, 12, HDR_H + 12, 24, c ? C_ACC : C_TEXT3, C_BG);
  text(fit(c ? (plTarget.length() ? plTarget : String("Bağlı")) : (plTarget.length() ? "Bağlanıyor: " + plTarget : String("Bağlı değil")),
           F_MD, 262),
       46, HDR_H + 8, F_MD, C_TEXT, C_BG);
  text(c        ? "Bağlı · ses buradan gidiyor"
       : plSafe ? "Bu açılışta kendiliğinden bağlanmıyor: listeden seç"
                : "Kulaklığı eşleşme kipine al, listeden seç",
       46, HDR_H + 30, F_XS, plSafe && !c ? C_ACC : C_TEXT2, C_BG);
  if (plaBtDiag()) {  // tanı: son tam dakika (takılmanın kaynağı burada görünür)
    bool bad = plDiag.gaps || plDiag.stalls || plDiag.hiccups;
    String a = "Son dakika: " + String(plDiag.hiccups) + " kısa kesinti · " + String(plDiag.gaps) + " boşluk · " +
               String(plDiag.stalls) + " tıkanma";
    String b = "Bluetooth'a en az " + String(plDiag.btLowKb) + " KB · en uzun ara " + String(plDiag.pullMaxMs) + " ms";
    String d = (plDiag.sizeKb ? "Ön bellek " + String(plDiag.sizeKb) + " KB (en az " + String(plDiag.lowKb) + ") · " : String("Ön bellek yok · ")) +
               "SD " + String(plDiag.rdMs) + " · çözme " + String(plDiag.decMs) + " ms";
    text(fit(a, F_XS, 296), 12, HDR_H + 47, F_XS, bad ? C_ACC : C_TEXT2, C_BG);
    text(fit(b, F_XS, 296), 12, HDR_H + 61, F_XS, C_TEXT3, C_BG);
    text(fit(d, F_XS, 296), 12, HDR_H + 75, F_XS, C_TEXT3, C_BG);
  } else {
    auto ls = wrapText("Telefona bağlıysa önce telefondan ayır. Seçtiğin kulaklık sonraki açılışlarda kendiliğinden bağlanır.", F_XS, 296, 2);
    for (size_t i = 0; i < ls.size(); i++) text(ls[i], 12, HDR_H + 50 + i * 14, F_XS, C_TEXT3, C_BG);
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
  if (plaScr == PS_NOW) plaDrawNow(full);
  else if (plaScr == PS_LIB) plaDrawLib(full);
  else if (plaScr == PS_JUMP) plaDrawJump(full);
  else plaDrawBt(full);
}

static void plaGo(uint8_t s) {
  plaScr = s;
  plaDraw(true);
}

static void plaSleepMenu() {
  int cur = plSleepEnd ? 5 : 0;
  menu(plSleepAt ? "Uyku · " + String(plSleepLeftMin()) + " dk kaldı" : String("Uyku zamanlayıcısı"),
       {"Kapalı", "15 dk", "30 dk", "45 dk", "60 dk", "Şarkı bitince"}, [](int c) {
         static const int M[] = {0, 15, 30, 45, 60, -1};
         if (c < 0 || c > 5) return;
         plSleepSet(M[c]);
         toast(c == 0 ? String("Uyku zamanlayıcısı kapalı") : c == 5 ? String("Bu şarkı bitince duracak") : String(M[c]) + " dk sonra duracak");
         plaDraw(true);
       }, cur);
}

static void plaOptions() {
  bool fav = plCur >= 0 && plIsFav(plCur);
  std::vector<String> o = {plCur < 0 ? String("Favori (önce şarkı seç)") : fav ? String("Favorilerden çıkar") : String("Favorilere ekle"),
                           String("Bağlanınca çal · ") + (plAutoPlay ? "açık" : "kapalı"),
                           String("Odakta çal · ") + (plFocusPlay ? "açık" : "kapalı")};
  menu("Seçenekler", o, [](int c) {
    if (c == 0 && plCur >= 0) toast(plFavToggle(plCur) ? "Favorilere eklendi" : "Favorilerden çıkarıldı");
    else if (c == 1) {
      plAutoPlay = !plAutoPlay;
      toast(plAutoPlay ? "Kulaklık bağlanınca kaldığın yerden çalar" : "Bağlanınca çalma kapalı");
    } else if (c == 2) {
      plFocusPlay = !plFocusPlay;
      toast(plFocusPlay ? "YKS odak modu başlayınca çalar, bitince durur" : "Odak modunda çalma kapalı");
    }
    plSave();
    plaDraw(true);
  });
}

static void plaTap(int x, int y) {
  if (y < HDR_H) {
    int h = headerHit(x, y);
    if (plaScr == PS_NOW && h == 0) plaGo(PS_BT);
    else if (plaScr == PS_NOW && h == 1) {
      int k = plCur;
      if (plaFavView && plCur >= 0) k = (int)(std::lower_bound(plFav.begin(), plFav.end(), (uint16_t)plCur) - plFav.begin());
      if (k >= 0) plaFirst = std::max(0, k - 2);
      plaGo(PS_LIB);
    } else if (plaScr == PS_NOW && h == 2) plaSleepMenu();
    else if (plaScr == PS_NOW && h == 3) plaOptions();
    else if (plaScr == PS_LIB && h == 0) {
      plaFavView = !plaFavView;
      plaFirst = 0;
      plaGo(PS_LIB);
    } else if (plaScr == PS_LIB && h == 1 && plaLibN() > PLA_ROWS) {
      plaJumpFirst = 0;
      plaGo(PS_JUMP);
    }
    return;
  }
  if (plaScr == PS_NOW) {
    if (x < 90 && y < HDR_H + 84 && plCur >= 0) {  // kapak: favori
      toast(plFavToggle(plCur) ? "Favorilere eklendi" : "Favorilerden çıkarıldı");
      plaDrawInfo();
      return;
    }
    if (y >= 112 && y < 146 && plCur >= 0) {  // ilerleme çizgisi: sar
      if (plDurMs) {
        plSeek((x - 12) / 296.f);
        plaDrawProgress();
      }
      return;
    }
    if (y >= 146 && y < 196) {
      if (x < 60) plShuffle = !plShuffle;
      else if (x < 120) plSkip(-1);
      else if (x < 200) plToggle();
      else if (x < 260) plSkip(1);
      else plRepeat = (plRepeat + 1) % 3;
      plSave();
      plaDrawControls();
    } else if (y >= 198) {
      if (x < 76) plSetVol(plVol - 5);
      else if (x >= 270) plSetVol(plVol + 5);
      else plSetVol((x - 80) * 100 / 156);
      plaDrawVolume();
    } else if (y < 120 && plCur < 0 && plCount()) {
      plaGo(PS_LIB);
    } else if (y >= HDR_H + 60 && y < HDR_H + 84 && !plBtConnected()) {
      plaGo(PS_BT);
    }
  } else if (plaScr == PS_JUMP) {
    plaJumpTap(x, y);
  } else if (plaScr == PS_LIB) {
    int r = (y - HDR_H) / PLA_ROW, i = plaFirst + r;
    if (r < PLA_ROWS && i < plaLibN()) {
      plFavOnly = plaFavView;  // favorilerden seçildiyse sıradaki de favorilerden
      plPlay(plaLibAt(i));
      plSave();
      plaGo(PS_NOW);
    }
  } else {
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
}

static void plaSwipe(int dir) {
  if (plaScr == PS_LIB && (dir == SW_UP || dir == SW_DOWN)) {
    plaFirst = constrain(plaFirst + (dir == SW_UP ? PLA_ROWS - 1 : -(PLA_ROWS - 1)), 0, std::max(0, plaLibN() - PLA_ROWS));
    plaDrawLib(false);
  } else if (plaScr == PS_JUMP && plaJumpTab == 1 && (dir == SW_UP || dir == SW_DOWN)) {
    plaJumpFirst += dir == SW_UP ? PLA_J_ROWS - 1 : -(PLA_J_ROWS - 1);
    plaDrawJump(false);
  } else if (plaScr == PS_NOW && dir == SW_LEFT) {
    plSkip(1);
  } else if (plaScr == PS_NOW && dir == SW_RIGHT) {
    plSkip(-1);
  }
}

static void plaTick() {
  if (plaSeenBt != plBtGen) {
    plaSeenBt = plBtGen;
    if (plaScr == PS_BT) plaDrawBt(false);
    else if (plaScr == PS_NOW) {
      plaNowActions();
      plaDrawInfo();
    }
  }
  if (plaSeenGen != plGen) {
    plaSeenGen = plGen;
    if (plaScr == PS_NOW) plaDrawNow(false);
  }
  static uint32_t lastProg = 0;
  if (plaScr == PS_NOW && (plPlaying || plSleepAt) && millis() - lastProg > 1000) {
    lastProg = millis();
    plaDrawProgress();
  }
}

static bool plaBack() {
  if (plaScr == PS_NOW) return false;
  plaGo(plaScr == PS_JUMP ? PS_LIB : PS_NOW);
  return true;
}

static void plaOpen() {
  plaScr = PS_NOW;
  plaFavView = plFavOnly;
}
static void plaClose() { plSave(); }

static const App APP_PLAYER = {"Müzik", "Müzik", I_HEADPHONES, plaOpen, plaDraw, plaTap, nullptr, plaSwipe, nullptr, plaTick, plaBack, plaClose};

// Ayarlar'dan ya da ana ekrandan doğrudan kulaklık ekranı
static void playerOpenBt() {
  appOpen(&APP_PLAYER);
  plaGo(PS_BT);
}
static bool plaScrIsBt() { return curApp == &APP_PLAYER && plaScr == PS_BT; }
static void playerOpenLib() {
  appOpen(&APP_PLAYER);
  plaGo(PS_LIB);
}
