#pragma once
// Ana ekran, başlatıcı (uygulama ızgarası), dokunma dağıtımı ve sistemin çağırdığı arayüz kancaları.
#include "shell.h"
#include "cat.h"

static int luaAppCount();             // SD karttaki Lua uygulamaları (apps/lua.h)
static String luaAppLabel(int i);
static uint8_t luaAppIcon(int i);
static void luaAppOpen(int i);
static void closeStack();
static void deskNoteOpen(const App* a);  // os/desk.h
static int deskDrawActs(int x);
static void sysMenuOpen();

// ============================================================================
// Ana ekran
// ============================================================================
static const int DOCK_Y = 192, NOW_Y = 134, NOW_H = 52;
#ifndef DX_MUSIC
static const uint8_t DOCK[] = {AID_YKS, AID_NOTES, AID_SETTINGS};
#else
static const uint8_t DOCK[] = {AID_PLAYER, AID_YKS, AID_GAMES};  // Müzik oturumu: çalar, YKS, oyunlar
#endif
static const int DOCK_N = sizeof(DOCK), DOCK_SW = 240 / DOCK_N;  // uygulama yuvaları 0–240, sağda Uygulamalar

static void homeDrawStatus() {
  fillBg(0, 0, SCR_W, 24);
  struct tm t;
  String d = localNow(t) ? String(GUN_ADI[t.tm_wday]) + ", " + String(t.tm_mday) + " " + AY_ADI[t.tm_mon] : clkMissingText();
  text(d, 12, 13, F_SM, timeOk() ? C_TEXT2 : C_ACC, C_BG, ML_DATUM);
  int x = SCR_W - 10;
#ifndef DX_MUSIC
  bool wifi = wifiConnected();
  x -= 16;
  drawIcon(wifi ? I_WIFI : I_WIFI_OFF, x, 4, 16, wifi ? C_TEXT2 : C_TEXT3, C_BG);
#else
  x -= 16;
  drawIcon(I_HEADPHONES, x, 4, 16, plBtConnected() ? C_ACC : C_TEXT3, C_BG);
#endif
  x = deskDrawActs(x);  // arka planda süren işler (sistem alanı)
#ifndef DX_MUSIC
  uint32_t kb = klBestScore();  // Gölge Kılıcı rekoru: kılıç ve sayı
  if (kb) {
    String s = String(kb);
    int w = textW(s, F_XS), left = x - 8 - w - 18;
    if (left > textW(d, F_SM) + 22) {
      drawIcon(I_SWORD, left, 5, 15, rgbn(220, 180, 70), C_BG);
      text(s, x - 8, 13, F_XS, C_TEXT2, C_BG, MR_DATUM);
    }
  }
#endif
}

static void homeDrawClock() {
  bigText(clockStr(), 8, 28, 206, 50, timeOk() ? C_TEXT : C_TEXT3, C_BG, TL_DATUM);  // saat yoksa soluk (dokun: ayarla)
}

#ifdef DX_MUSIC
// Müzik oturumu: hava yerine çalan şarkı (dokununca Müzik)
static void homeDrawWeather() {
  fillBg(214, 26, 106, 70);
  bool c = plBtConnected();
  if (syMode == SY_NOISE) {  // odak sesi çalıyor: şarkının yerine sesin adı
    drawIcon(syNoise == NZ_RAIN ? I_RAIN : I_WAVE, 218, 32, 24, C_ACC, C_BG);
    text("Odak sesi", 310, 34, F_XS, C_TEXT2, C_BG, TR_DATUM);
    text(NZ_NAMES[syNoise], 310, 49, F_XS, C_TEXT, C_BG, TR_DATUM);
  } else if (syMode == SY_STYLO) {
    drawIcon(I_STYLO, 218, 32, 24, C_ACC, C_BG);
    text("Stylophone", 310, 34, F_XS, C_TEXT, C_BG, TR_DATUM);
  } else {
  drawIcon(plPlaying ? I_PLAY : I_HEADPHONES, 218, 32, 24, plPlaying ? C_ACC : c ? C_TEXT2 : C_TEXT3, C_BG);
  if (plCur >= 0) {  // kısa ad (eksiz) iki satıra kadar, altında sanatçı
    auto ls = wrapText(plShortTitle(plTitle), F_XS, 96, 2);
    for (size_t i = 0; i < ls.size(); i++) text(ls[i], 310, 34 + i * 15, F_XS, C_TEXT, C_BG, TR_DATUM);
    if (plArtist.length() && ls.size() < 3) text(fit(plArtist, F_XS, 96), 310, 34 + ls.size() * 15, F_XS, C_TEXT2, C_BG, TR_DATUM);
  }
  }
  if (!c) text("Kulaklık yok", 310, 79, F_XS, C_TEXT3, C_BG, TR_DATUM);
}
#else
static void homeDrawWeather() {
  fillBg(214, 26, 106, 70);
  Weather w;
  {
    Lock l;
    w = weather;
  }
  if (w.valid) {
    drawIcon(weatherIconId(w.code, w.isDay), 218, 32, 28, C_TEXT2, C_BG);
    text(String((int)roundf(w.temp)) + "°", 310, 30, F_LG, C_TEXT, C_BG, TR_DATUM);
    text(fit(weatherText(w.code), F_XS, 96), 310, 64, F_XS, C_TEXT2, C_BG, TR_DATUM);
  } else {
    drawIcon(I_CLOUD, 218, 32, 28, C_TEXT3, C_BG);
    text("–", 310, 30, F_LG, C_TEXT3, C_BG, TR_DATUM);
  }
  text(fit(cfg.wCity, F_XS, 96), 310, 79, F_XS, C_TEXT3, C_BG, TR_DATUM);
}
#endif

static void homeDrawInfo() {
  fillBg(0, 80, 212, 20);
  int exam, streak;
  {
    Lock l;
    exam = view.valid ? view.examDays : -1;
    streak = view.valid ? view.streak : 0;
  }
  int x = 12;
  if (exam >= 0) {
    String s = exam == 0 ? String("Sınav bugün") : "YKS'ye " + String(exam) + " gün";
    text(s, x, 90, F_SM, C_TEXT2, C_BG, ML_DATUM);
    x += textW(s, F_SM) + 14;
  }
  if (streak > 0) {
    drawFlame(x, 82, 16, C_BG);
    text(String(streak), x + 18, 90, F_SM, C_TEXT, C_BG, ML_DATUM);
  }
}

static void homeDrawNow() { yksNowCard(8, NOW_Y, 304, NOW_H); }

static void homeDrawDock() {
  fillBg(0, DOCK_Y, SCR_W, SCR_H - DOCK_Y);
  hline(0, DOCK_Y, SCR_W);
  const App* const* tbl = appTable();
  for (int i = 0; i <= DOCK_N; i++) {
    bool all = i == DOCK_N;
    int cx = all ? 280 : DOCK_SW / 2 + i * DOCK_SW;
    uint8_t icon = all ? I_APPS : tbl[DOCK[i]]->icon;
    const char* lb = all ? "Uygulamalar" : tbl[DOCK[i]]->label;
    drawIcon(icon, cx - 11, DOCK_Y + 6, 22, all ? C_ACC : C_TEXT, C_BG);
    text(lb, cx, DOCK_Y + 36, F_XS, C_TEXT2, C_BG, MC_DATUM);
  }
}

static void homeDraw(bool full) {
  if (full) fillBg(0, 0, SCR_W, SCR_H);
  homeDrawStatus();
  homeDrawClock();
  homeDrawWeather();
  homeDrawInfo();
  homeDrawNow();
  if (full) {
    catDrawAll();
    homeDrawDock();
  }
}

static void homeTap(int x, int y) {
  if (y < 24) {  // durum çubuğu: sistem menüsü; saat yoksa soldaki yazı elle ayarı açar
    if (!timeOk() && x < 190) clkAskSet();
    else sysMenuOpen();
    return;
  }
  if (y < 100) {
#ifdef DX_MUSIC
    if (x >= 214) openApp(syMode == SY_NOISE ? AID_FOCUS : syMode == SY_STYLO ? AID_STYLO : AID_PLAYER);
#else
    if (x >= 214) openApp(AID_WEATHER);
#endif
    else if (x < 210 && !timeOk()) clkAskSet();  // soluk "--:--": saati ayarla
    else if (x < 210) openApp(AID_CLOCK);
    return;
  }
  if (y < NOW_Y - 2) {
    struct tm t;
    if (localNow(t) && t.tm_hour == 3) gizliAc("bilinmeyen.lua");  // The Unknown: gece 3'te kedi
    else catPet(x);
    return;
  }
  if (y < DOCK_Y) {
    openApp(AID_YKS);
    return;
  }
  int i = x >= 240 ? DOCK_N : constrain(x / DOCK_SW, 0, DOCK_N - 1);
  if (i < DOCK_N) {
    appFromHome = true;
    appOpen(appTable()[DOCK[i]], true);
  } else {
    launcherShow();
  }
}

// ============================================================================
// Başlatıcı: 4×3 ızgara, sayfalar (kaydır ya da başlıktaki oklar)
// ============================================================================
static int lnPage = 0;
static const int LN_COLS = 4, LN_ROWS = 3, LN_PER = LN_COLS * LN_ROWS, LN_CW = 80, LN_CH = 69;

#ifndef DX_MUSIC
static int lnAppN() { return AID_PLAYER; }  // tablonun sırası; AID_PLAYER Araçlar'da Müzik ekranının eşi
static const App* lnApp(int i) { return appTable()[i]; }
#else
// Müzik oturumunun başlatıcısı: yalnızca bu oturumda çalışanlar (yerlerine "Araçlar" konanlar bir kez)
static const uint8_t LN_IDS[] = {AID_PLAYER, AID_FOCUS, AID_STYLO,    AID_YKS,     AID_GAMES,
                                 AID_NOTES,  AID_TODO,  AID_CLOCK,    AID_SETTINGS, AID_SESSION};
static int lnAppN() { return sizeof LN_IDS; }
static const App* lnApp(int i) { return appTable()[LN_IDS[i]]; }
#endif
static int lnCount() { return lnAppN() + luaAppCount(); }
static int lnPages() { return std::max(1, (lnCount() + LN_PER - 1) / LN_PER); }

static void lnDrawCell(int k, bool pressed = false) {
  int idx = lnPage * LN_PER + k;
  int cx = (k % LN_COLS) * LN_CW, cy = HDR_H + (k / LN_COLS) * LN_CH;
  uint16_t bg = pressed ? C_PRESS : C_BG;
  tft.fillRect(cx + 2, cy + 2, LN_CW - 4, LN_CH - 4, bg);
  if (idx >= lnCount()) return;
  uint8_t icon;
  String label;
  if (idx < lnAppN()) {
    icon = lnApp(idx)->icon;
    label = lnApp(idx)->label;
  } else {
    icon = luaAppIcon(idx - lnAppN());
    label = luaAppLabel(idx - lnAppN());
  }
  panel(cx + 22, cy + 6, 36, 36, pressed ? C_ACCBG : C_SURF, pressed ? C_ACC : C_LINE);
  drawIcon(icon, cx + 28, cy + 12, 24, C_TEXT, pressed ? C_ACCBG : C_SURF);
  text(fit(label, F_XS, LN_CW - 6), cx + LN_CW / 2, cy + 54, F_XS, C_TEXT2, bg, MC_DATUM);
}

static void lnDrawHeaderPager() {
  int n = lnPages();
  tft.fillRect(200, 0, 70, HDR_H - 1, C_BG);
  if (n <= 1) return;
  for (int i = 0; i < n; i++) tft.fillRect(258 - (n - 1 - i) * 12, 12, 6, 6, i == lnPage ? C_ACC : C_TEXT3);
}

static void launcherDraw(bool full) {
  if (full) {
    header("Uygulamalar");
    lnDrawHeaderPager();
  }
  fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  for (int k = 0; k < LN_PER; k++) lnDrawCell(k);
}

static void launcherShow() {
  if (curApp && curApp->close) curApp->close();
  closeStack();
  luaScanned = false;  // SD'ye yeni .lua eklenmiş olabilir
  shScreen = SH_LAUNCHER;
  curApp = nullptr;
  lnPage = constrain(lnPage, 0, lnPages() - 1);
  launcherDraw(true);
}

static void launcherTap(int x, int y) {
  if (y < HDR_H) {
    if (x < 40) homeShow();
    else if (x >= 200 && x < 272 && lnPages() > 1) {
      lnPage = (lnPage + 1) % lnPages();
      lnDrawHeaderPager();
      launcherDraw(false);
    }
    return;
  }
  int k = constrain(x / LN_CW, 0, LN_COLS - 1) + constrain((y - HDR_H) / LN_CH, 0, LN_ROWS - 1) * LN_COLS;
  int idx = lnPage * LN_PER + k;
  if (idx >= lnCount()) return;
  lnDrawCell(k, true);
  if (idx < lnAppN()) appOpen(lnApp(idx));
  else luaAppOpen(idx - lnAppN());
}

// Lua uygulamasına uzun basış: aç, bilgi ve günlük (Terminal'de), kaldır
static bool launcherHold(int x, int y) {
  if (y < HDR_H) return false;
  int k = constrain(x / LN_CW, 0, LN_COLS - 1) + constrain((y - HDR_H) / LN_CH, 0, LN_ROWS - 1) * LN_COLS;
  int i = lnPage * LN_PER + k - lnAppN();
  if (i < 0 || i >= luaAppCount()) return false;
  String name = luaAppLabel(i);
  menu(name, {"Aç", "Bilgi ve günlük", "Kaldır"}, [i, name](int c) {
    if (c == 0) luaAppOpen(i);
    else if (c == 1) {
      appOpen(&APP_TERMINAL);
      tlRun("lua info \"" + name + "\"");
    } else if (c == 2) luaRemoveAsk(i);
  });
  return true;
}

static void launcherSwipe(int dir) {
  int n = lnPages();
  if (dir == SW_LEFT && lnPage < n - 1) lnPage++;
  else if (dir == SW_RIGHT && lnPage > 0) lnPage--;
  else if (dir == SW_RIGHT) {
    homeShow();
    return;
  } else return;
  lnDrawHeaderPager();
  launcherDraw(false);
}

// ============================================================================
// Gezinme
// ============================================================================
static void closeStack() {
  for (auto it = appStack.rbegin(); it != appStack.rend(); ++it)
    if ((*it)->close) (*it)->close();
  appStack.clear();
}

static void homeShow() {
  if (curApp && curApp->close) curApp->close();
  closeStack();
  curApp = nullptr;
  shScreen = SH_HOME;
  homeDraw(true);
}

static void appOpen(const App* a, bool fromHome) {
  if (focusOn && a == &APP_GAMES) {  // odak modu (apps/yks.h)
    toast("Odak modunda oyunlar kapalı");
    return;
  }
  deskNoteOpen(a);
  if (curApp && curApp != a && curApp->close) curApp->close();
  closeStack();
  appFromHome = fromHome || shScreen == SH_HOME;
  curApp = a;
  shScreen = SH_APP;
  toastUntil = 0;
  if (a->open) a->open();
  if (curApp == a && shScreen == SH_APP) a->draw(true);  // open() başka bir yere yönlendirmiş olabilir
}

static void openApp(uint8_t id) {
  if (id < appTableCount()) appOpen(appTable()[id]);
}

static void appOpenChild(const App* a) {
  if (shScreen != SH_APP || !curApp) {
    appOpen(a);
    return;
  }
  appStack.push_back(curApp);
  curApp = a;
  toastUntil = 0;
  if (a->open) a->open();
  if (curApp == a && shScreen == SH_APP) a->draw(true);
}

static void appExit() {
  if (curApp && curApp->close) curApp->close();
  if (!appStack.empty()) {
    curApp = appStack.back();
    appStack.pop_back();
    curApp->draw(true);
    return;
  }
  curApp = nullptr;
  if (appFromHome) homeShow();
  else launcherShow();
}

static void appBack() {
  if (curApp && curApp->back && curApp->back()) return;
  appExit();
}

// ============================================================================
// Ekranı yeniden çiz
// ============================================================================
static void shellRedraw(bool full) {
  if (ringOn) {
    ringDraw();
    return;
  }
  if (kbm.active) {
    if (full) kbmDraw();
    return;
  }
  switch (shScreen) {
    case SH_HOME: homeDraw(full); break;
    case SH_LAUNCHER: launcherDraw(full); break;
    case SH_APP:
      if (curApp) curApp->draw(full);
      break;
  }
  if (ov.kind) ovDraw();
}

// ============================================================================
// Dokunma: basma/sürükleme/bırakma → dokunuş, uzun basış, kaydırma
// ============================================================================

struct Gesture {
  bool down = false, swallow = false, raw = false, held = false, holdTried = false, kb = false;
  int sx = 0, sy = 0, lx = 0, ly = 0;
  uint32_t at = 0, lastSeen = 0;
};
static Gesture gs;

static void gestureUp() {
  int dx = gs.lx - gs.sx, dy = gs.ly - gs.sy;
  int adx = abs(dx), ady = abs(dy);
  if (gs.held) return;
  if (adx < 14 && ady < 14) {
    // dokunuş
    if (ov.kind) {
      ovTap(gs.sx, gs.sy);
      return;
    }
    if (toastUntil) {
      toastUntil = 0;
      shellRedraw(true);
    }
    switch (shScreen) {
      case SH_HOME: homeTap(gs.sx, gs.sy); break;
      case SH_LAUNCHER: launcherTap(gs.sx, gs.sy); break;
      case SH_APP:
        if (gs.sy < HDR_H && gs.sx < 36 && !(curApp && curApp->full)) appBack();
        else if (curApp && curApp->tap) curApp->tap(gs.sx, gs.sy);
        break;
    }
    return;
  }
  int dir = -1;
  if (adx > 40 && adx > ady * 3 / 2) dir = dx < 0 ? SW_LEFT : SW_RIGHT;
  else if (ady > 30 && ady > adx * 3 / 2) dir = dy < 0 ? SW_UP : SW_DOWN;
  if (ov.kind == OV_PANEL && dir == SW_UP) {  // sistem menüsü yukarı kaydırınca kapanır
    ov = Overlay();
    shellRedraw(true);
    return;
  }
  if (ov.kind || dir < 0) return;
  if (dir == SW_DOWN && gs.sy < HDR_H) {  // üst kenardan aşağı: sistem menüsü
    sysMenuOpen();
    return;
  }
  if (shScreen == SH_APP && dir == SW_RIGHT && gs.sx < 24) {  // soldan kaydırma: geri
    appBack();
    return;
  }
  switch (shScreen) {
    case SH_HOME:
      if (dir == SW_LEFT || dir == SW_UP) launcherShow();
      break;
    case SH_LAUNCHER: launcherSwipe(dir); break;
    case SH_APP:
      if (curApp && curApp->swipe) curApp->swipe(dir);
      break;
  }
}

static void shellTouch(bool t, int x, int y) {
  uint32_t ms = millis();
  if (t) {
    gs.lastSeen = ms;
    lastInteract = ms;
  }
  // Kapalı ekran (BOOT ile uyutuldu) çift dokunuşla açılır: tek dokunuş cepte ya da elde istemeden açmasın.
  // Kapalıyken her dokunuş parmak kalkana dek yutulur; iki dokunuşun başları arası en çok 500 ms.
  static bool offSwallow = false;
  static uint32_t offTapAt = 0;
  if (t && scrOff && !offSwallow) {
    offSwallow = true;
    if (offTapAt && ms - offTapAt < 500) {
      offTapAt = 0;
      sysScreenOn();
    } else {
      offTapAt = ms ? ms : 1;
    }
  }
  if (offSwallow) {
    if (!t && ms - gs.lastSeen > 40) offSwallow = false;
    return;
  }
  if (ringOn) {  // alarm çalıyor: yalnızca Ertele / Kapat
    static bool rdown = false;
    if (t && !rdown) {
      rdown = true;
      gs.sx = x;
      gs.sy = y;
    } else if (!t && rdown && ms - gs.lastSeen > 40) {
      rdown = false;
      ringTap(gs.sx, gs.sy);
    }
    return;
  }
  if (lockActive && !kbm.active) {  // kilitli: dokunuş yalnızca PIN'i sorar (bırakınca)
    static bool ldown = false;
    if (t) ldown = true;
    else if (ldown && ms - gs.lastSeen > 40) {
      ldown = false;
      lockAsk();
    }
    return;
  }

  if (t && !gs.down) {
    gs = Gesture();
    gs.down = true;
    gs.sx = gs.lx = x;
    gs.sy = gs.ly = y;
    gs.at = gs.lastSeen = ms;
    gs.swallow = sysWake();
    if (gs.swallow) return;
    if (kbm.active) {
      gs.kb = true;
      kbmTouch(TE_DOWN, x, y);
      return;
    }
    if (!ov.kind && shScreen == SH_APP && curApp && curApp->raw && (curApp->full || !(y < HDR_H && x < 36))) gs.raw = curApp->raw(TE_DOWN, x, y);
    return;
  }
  if (!gs.down) return;
  if (t) {
    if (gs.swallow) return;
    // dokunmatik titremesini yumuşat
    int nx = (gs.lx + x) / 2, ny = (gs.ly + y) / 2;
    if (abs(nx - gs.lx) + abs(ny - gs.ly) >= 2) {
      gs.lx = nx;
      gs.ly = ny;
      if (gs.kb) kbmTouch(TE_MOVE, nx, ny);
      else if (gs.raw && curApp && curApp->raw) curApp->raw(TE_MOVE, nx, ny);
    }
    if (!gs.kb && !gs.raw && !gs.holdTried && !ov.kind && ms - gs.at > LONG_PRESS_MS && abs(gs.lx - gs.sx) < 14 &&
        abs(gs.ly - gs.sy) < 14) {
      gs.holdTried = true;  // uzun basış kullanılırsa bırakınca ayrıca dokunuş sayılmaz
      if (shScreen == SH_APP && curApp && curApp->hold && (curApp->full || !(gs.sy < HDR_H && gs.sx < 36))) gs.held = curApp->hold(gs.sx, gs.sy);
      else if (shScreen == SH_LAUNCHER) gs.held = launcherHold(gs.sx, gs.sy);
    }
    return;
  }
  if (ms - gs.lastSeen <= 40) return;  // kısa kesintiler bırakma sayılmaz
  gs.down = false;
  if (gs.swallow) return;
  if (gs.kb) {
    kbmTouch(TE_UP, gs.lx, gs.ly);
    return;
  }
  if (gs.raw) {
    if (curApp && curApp->raw) curApp->raw(TE_UP, gs.lx, gs.ly);
    return;
  }
  gestureUp();
}

// BOOT tuşu: 2 sn Ayarlar, 6 sn Wi-Fi (kısa basış ekranı kapatır: sys/power.h)
static void settingsOpenPage(uint8_t p);
static void shellBoot(int stage) {
  if (kbm.active) kbmFinish(false);
  ov = Overlay();
  if (lockActive) {  // kilitliyken BOOT yalnızca PIN'i sorar
    homeShow();
    lockAsk();
    return;
  }
  if (stage == 0) homeShow();
  else if (stage == 1) {
    appFromHome = true;
    settingsOpenPage(0);
  } else {
    appFromHome = true;
#ifndef DX_MUSIC
    settingsOpenPage(1);
#else
    playerOpenBt();  // müzik oturumunda Wi-Fi yok: kulaklık seçimi
#endif
  }
}

// Her döngüde
static void shellTick() {
  uint32_t ms = millis();
  clockBgTick();
  if (focusOn && (int32_t)(ms - focusUntil) >= 0) {
    focusOn = false;
    toast("Odak modu bitti");
  }
#ifndef DX_MUSIC
  if (shotAt && (int32_t)(ms - shotAt) >= 0 && !ov.kind && !kbm.active) {
    shotAt = 0;
    String p = phScreenshot();
    toast(p == "-" ? String("Bu kartın ekranı okunamıyor") : p.length() ? "Ekran görüntüsü: Fotoğraflar → " + baseName(p) : String("Kaydedilemedi (SD kart?)"));
  }
#endif
  if (assetsFresh) {  // varlık paketi indi: yazı tipleriyle baştan çiz
    assetsFresh = false;
    luaScanned = false;
    shellRedraw(true);
    toast("Yazı tipleri ve dosyalar indi");
  }
  if (cfg.lockOn && !lockActive && !ringOn && ms - lastInteract > 300000UL) lockNow();  // 5 dk dokunulmadı
  if (ringOn) return;
  if (kbm.active) {
    kbmTick();
    return;
  }
  if (toastUntil && (int32_t)(ms - toastUntil) > 0) {
    toastUntil = 0;
    shellRedraw(true);
  }
  if (ov.kind) return;
  static int lastMinute = -1;
  static uint32_t lastSec = 0, lastCat = 0;
  struct tm t;
  int minute = localNow(t) ? t.tm_hour * 60 + t.tm_min : -1;
  bool minuteChanged = minute != lastMinute;
  lastMinute = minute;
  if (shScreen == SH_HOME) {
    if (minuteChanged && !toastUntil) {
      homeDrawStatus();
      homeDrawClock();
      homeDrawNow();
    }
    uint32_t s = swElapsedMs() / 1000;
    if (swRunning && s != lastSec && !toastUntil) {
      lastSec = s;
      yksNowCard(8, NOW_Y, 304, NOW_H, true);
    }
    bool night = t.tm_hour >= NIGHT_FROM || t.tm_hour < NIGHT_TO;
    if (minute < 0) night = false;
    uint32_t every = cat.st == CAT_SLEEP ? 700 : 70;
    if (ms - lastCat >= every) {
      lastCat = ms;
      catUpdate(night);
      catFlush();
    }
  } else if (shScreen == SH_APP && curApp) {
    if (minuteChanged && !toastUntil && !ov.kind && curApp->draw && !curApp->full) {
      // başlıktaki saat
      if (minute >= 0) text(clockStr(), 312, 15, F_XS, C_TEXT3, C_BG, MR_DATUM);
    }
    if (curApp->tick) curApp->tick();
  }
}

// ============================================================================
// Sistemin çağırdığı kancalar
// ============================================================================
static void uiToast(const String& msg) {
  if (kbm.active || ringOn) return;
  toast(msg);
}
static bool shellOverlayActive() { return ov.kind || kbm.active || ringOn || otaProgress >= 0; }
static void uiTimerChanged() {
  if (kbm.active || ov.kind) return;
  if (shScreen == SH_HOME) homeDrawNow();
  else if (shScreen == SH_APP && curApp == appTable()[AID_YKS]) curApp->draw(true);
}
static void uiDataChanged() {
  if (kbm.active || ov.kind || toastUntil) return;
  if (shScreen == SH_HOME) homeDraw(false);
  else if (shScreen == SH_APP && curApp && !curApp->raw && curApp->draw) {
    if (curApp == appTable()[AID_YKS] || curApp == appTable()[AID_SETTINGS] || curApp == appTable()[AID_WEATHER]) curApp->draw(false);
  }
}

#include "desk.h"
