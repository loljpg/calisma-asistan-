#pragma once
// Ana ekran, başlatıcı (uygulama ızgarası), dokunma dağıtımı ve sistemin çağırdığı arayüz kancaları.
#include "shell.h"
#include "fx.h"      // geçişler, dokunma geri bildirimi
#include "notify.h"  // bildirim çekmecesi
#include "faces.h"   // saat yüzleri, kutucuk, bekleme ekranı
#ifdef DX_DAXEN
#include "atolye.h"  // Daxen ve atölyesi (docs/daxen)
#else
#include "hero.h"    // kahraman (docs/kahraman.md)
#endif

static int luaAppCount();             // SD karttaki Lua uygulamaları (apps/lua.h)
static String luaAppLabel(int i);
static uint8_t luaAppIcon(int i);
static void luaAppOpen(int i);
static void closeStack();
static void deskNoteOpen(const App* a);  // os/desk.h
static int deskDrawActs(int x);
static void sysMenuOpen();
static void homeEnter(int dir);
static void homeState();
static void launcherEnter(int dir);

// ============================================================================
// Ana ekran
// ============================================================================
static const int DOCK_Y = 192, NOW_Y = 134, NOW_H = 52;
#ifndef DX_MUSIC
#ifdef DX_DAXEN
static const uint8_t DOCK[] = {AID_NOTES, AID_SETTINGS, AID_DAXEN};
#else
static const uint8_t DOCK[] = {AID_YKS, AID_NOTES, AID_SETTINGS};
#endif
#else
static const uint8_t DOCK[] = {AID_PLAYER, AID_YKS, AID_GAMES};  // Müzik oturumu: çalar, YKS, oyunlar
#endif
static const int DOCK_N = sizeof(DOCK), DOCK_SW = 240 / DOCK_N;  // uygulama yuvaları 0–240, sağda Uygulamalar

static int homeBellX = -1;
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
  homeBellX = -1;
  if (noticeUnread) {  // okunmamış bildirim: zil ve sayı (dokun: çekmece)
    String n = String(noticeUnread);
    int w = textW(n, F_XS);
    x -= w + 22;
    homeBellX = x;
    drawIcon(I_BELL, x, 5, 15, C_ACC, C_BG);
    text(n, x + 17, 13, F_XS, C_ACC, C_BG, ML_DATUM);
  }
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

static void homeDrawClock() {  // os/faces.h: dijital, analog ya da ince
  faceDraw();
  if (cfg.face == 1) occMark(8, 28, 50, 50);  // kadran
}

#ifdef DX_MUSIC
// Müzik oturumu: hava yerine çalan şarkı (dokununca Müzik)
static void homeDrawWeather(bool = true) {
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
static void homeDrawWeather(bool full = true) {
  if (tileDraw(full)) {  // Görünüm → Kutucuk (os/faces.h)
    occMark(TI_X, TI_Y, TI_W, TI_H);
    return;
  }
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

#ifdef DX_DAXEN
// Bilgi satırı: güncelleme, süren odak ya da sıradaki plan
enum : uint8_t { HI_BOS, HI_ODAK, HI_PLAN, HI_ISLEM };
static uint8_t homeInfoKind = HI_BOS;
static void homeDrawInfo() {
  String s = odakLine();
  bool act = s.length() && swRunning;
  homeInfoKind = s.length() ? HI_ODAK : HI_BOS;
  if (!s.length()) {  // sıradaki plan (bir hafta içindeki)
    std::vector<Plan> p = ajListe();
    size_t i = 0;
    while (i < p.size() && p[i].bitti) i++;
    if (i < p.size() && p[i].at < (uint32_t)time(nullptr) + 7 * 86400) s = fit(ajYaz(p[i]), F_SM, 198), homeInfoKind = HI_PLAN;
  }
  if (otaProgress >= 0) s = "Güncelleniyor %" + String((int)otaProgress), act = true, homeInfoKind = HI_ISLEM;
  lineText(s, 12, 81, 200, 18, F_SM, act ? C_ACC : C_TEXT2, C_BG);
}
// Güncelleme sürerken döngü yalnız ilerlemeyi gösterir (main.cpp); ana ekran görünüyorsa atölyede. false: tam ekran sayfa
static bool dxIslemTick() {
  static int son = -1;
  if (!sprOk || !dxVar || !D.var || D.asili || shScreen != SH_HOME || ov.kind || kbm.active || ringOn || saverOn || lockActive) return false;
  if (otaProgress != son) son = otaProgress, homeDrawInfo();
  dxTick();
  return true;
}
static void homeDrawNow() { homeDrawInfo(); }
#else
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
    occMark(x, 82, 16, 16);
    text(String(streak), x + 18, 90, F_SM, C_TEXT, C_BG, ML_DATUM);
  }
}

static void homeDrawNow() { yksNowCard(8, NOW_Y, 304, NOW_H); }
#endif

static void homeDrawDock() {
  fillBg(0, DOCK_Y, SCR_W, SCR_H - DOCK_Y);
  hline(0, DOCK_Y, SCR_W);
  const App* const* tbl = appTable();
  for (int i = 0; i <= DOCK_N; i++) {
    bool all = i == DOCK_N;
    int cx = all ? 280 : DOCK_SW / 2 + i * DOCK_SW;
    uint8_t icon = all ? I_APPS : tbl[DOCK[i]]->icon;
    const char* lb = all ? "Uygulamalar" : tbl[DOCK[i]]->label;
    drawIcon(icon, cx - 11, DOCK_Y + 6, 22, all ? C_ACC : cfg.iconColor ? iconTint(icon) : C_TEXT, C_BG);
    text(lb, cx, DOCK_Y + 36, F_XS, C_TEXT2, C_BG, MC_DATUM);
    int sw = all ? 80 : DOCK_SW, sx = all ? 240 : i * DOCK_SW;
    btnReg(sx + 3, DOCK_Y + 3, sw - 6, SCR_H - DOCK_Y - 5, C_BG, C_BG);  // basılınca kenar vurgu rengi
  }
}

static void homeDraw(bool full) {
  if (full) fillBg(0, 0, SCR_W, SCR_H);
  homeDrawStatus();
  homeDrawClock();
  homeDrawWeather(full);
  homeDrawInfo();
  homeDrawNow();
  if (full) {
    homeDrawDock();
#ifdef DX_DAXEN
    dxPaintAll();
#else
    if (shScreen == SH_HOME && fxX1 - fxX0 == SCR_W) heroPaintAll();
#endif
  }
}

#ifdef DX_DAXEN
static void dxPlanlar();  // apps/daxen.h
static void homeInfoTap() { homeInfoKind == HI_PLAN ? dxPlanlar() : openApp(AID_YKS); }
#endif
static void homeTap(int x, int y) {
  if (y < 24) {  // durum çubuğu: sistem menüsü; zil: bildirimler; saat yoksa soldaki yazı elle ayarı açar
    if (homeBellX >= 0 && x >= homeBellX - 8 && x < homeBellX + 36) noticeOpen();
    else if (!timeOk() && x < 190) clkAskSet();
    else sysMenuOpen();
    return;
  }
#ifdef DX_DAXEN
  if (y >= 80 && y < AT_Y && x < 210 && homeInfoKind != HI_BOS) return homeInfoTap();
  if (y >= AT_Y && y < DOCK_Y) return;  // atölye dokunuşlarını kendisi alır (dxTouch)
#endif
  if (y < 100) {
#ifdef DX_MUSIC
    if (x >= 214) openApp(syMode == SY_NOISE ? AID_FOCUS : syMode == SY_STYLO ? AID_STYLO : AID_PLAYER);
#else
    if (x >= 214 && !tileTap()) openApp(AID_WEATHER);
#endif
    else if (x < 210 && !timeOk()) clkAskSet();  // soluk "--:--": saati ayarla
    else if (x < 210) openApp(AID_CLOCK);
    return;
  }
#ifndef DX_DAXEN
  if (y < NOW_Y - 2) {
    struct tm t;
    if (localNow(t) && t.tm_hour == 3) gizliAc("bilinmeyen.lua");  // The Unknown: gece 3'te kahramanın evi
    else {
      heroTap(x, y);
      heroPetXp();
    }
    return;
  }
  if (y < DOCK_Y) {
    openApp(AID_YKS);
    return;
  }
#endif
  int i = x >= 240 ? DOCK_N : constrain(x / DOCK_SW, 0, DOCK_N - 1);
  if (i < DOCK_N) {
    appFromHome = true;
    fxZoom(DOCK_SW / 2 + i * DOCK_SW - 18, DOCK_Y + 2, 36, 44);
    appOpen(appTable()[DOCK[i]], true);
  } else {
    launcherEnter(1);
  }
}

// ============================================================================
// Başlatıcı: 4×3 ızgara, sayfalar (kaydır: parmağı izler), üstte kategoriler. Sık kullanılanlar başta;
// uzun bas: sık kullanılan yap, sola / sağa taşı (Lua uygulamalarında bilgi ve kaldır da). Sıra ve sık
// kullanılanlar uygulama adlarıyla saklanır (cfg.lnOrder, cfg.lnFav; Görünüm → Başlatıcı sırasını sıfırla).
// ============================================================================
static int lnPage = 0, lnTab = 0;
#ifndef DX_MUSIC
static const int LN_TABS = 5, LN_TAB_H = 22;
#else
static const int LN_TABS = 0, LN_TAB_H = 0;  // müzik oturumunda uygulama az: kategori yok
#endif
static const char* const LN_TAB_NAMES[] = {"Tümü", "Çalışma", "Ağ", "Eğlence", "Sistem"};
static const int LN_COLS = 4, LN_ROWS = 3, LN_PER = LN_COLS * LN_ROWS, LN_CW = 80, LN_Y0 = HDR_H + LN_TAB_H,
                 LN_CH = (SCR_H - LN_Y0) / LN_ROWS;

#ifndef DX_MUSIC
static int lnAppN() { return AID_SESSION; }  // tablonun sırası; Oturum ve sonrası başlatıcıda yok (Oturum sistem menüsünde)
static const App* lnApp(int i) { return appTable()[i]; }
#else
// Müzik oturumunun başlatıcısı: yalnızca bu oturumda çalışanlar (yerlerine "Araçlar" konanlar bir kez)
static const uint8_t LN_IDS[] = {AID_PLAYER, AID_FOCUS, AID_STYLO,    AID_YKS,  AID_GAMES,  AID_NOTES,
                                 AID_TODO,   AID_CLOCK, AID_SETTINGS, AID_LOOK, AID_SESSION};
static int lnAppN() { return sizeof LN_IDS; }
static const App* lnApp(int i) { return appTable()[LN_IDS[i]]; }
#endif
static int lnCount() { return lnAppN() + luaAppCount(); }

static String lnKey(int i) { return i < lnAppN() ? String(lnApp(i)->label) : luaAppLabel(i - lnAppN()); }
static uint8_t lnIcon(int i) { return i < lnAppN() ? lnApp(i)->icon : luaAppIcon(i - lnAppN()); }

// Kategori: 1 çalışma, 2 ağ, 3 eğlence, 4 sistem (Lua uygulamaları yalnızca "Tümü"nde)
static uint8_t lnCat(int i) {
  if (i >= lnAppN()) return 0;
  const App* a = lnApp(i);
  const App* const* t = appTable();
  auto is = [&](std::initializer_list<uint8_t> ids) {
    for (uint8_t id : ids)
      if (id < appTableCount() && t[id] == a) return true;
    return false;
  };
#ifdef DX_DAXEN
  if (is({AID_DAXEN})) return 1;
#endif
  if (is({AID_YKS, AID_NOTES, AID_TODO, AID_CARDS, AID_READER, AID_CALC, AID_CLOCK, AID_FOCUS, AID_KLAVYE})) return 1;
  if (is({AID_NETWORK, AID_TRANSFER, AID_WEATHER, AID_STORE, AID_MARKET, AID_SENTRY, AID_RADAR, AID_SATOSHI})) return 2;
  if (is({AID_GAMES, AID_DRAW, AID_PHOTOS, AID_PLAYER, AID_STYLO, AID_LIGHT})) return 3;
  return 4;
}

static bool lnIsFav(const String& k) { return ("|" + cfg.lnFav + "|").indexOf("|" + k + "|") >= 0; }
static std::vector<String> lnSplit(const String& s) {
  std::vector<String> v;
  int a = 0;
  while (a < (int)s.length()) {
    int b = s.indexOf('|', a);
    if (b < 0) b = s.length();
    if (b > a) v.push_back(s.substring(a, b));
    a = b + 1;
  }
  return v;
}
static String lnJoin(const std::vector<String>& v) {
  String s;
  for (auto& k : v) s += (s.length() ? "|" : "") + k;
  return s;
}

// Bütün uygulamalar sırayla (kayıtlı sıra, sonra tablodaki), sık kullanılanlar ayrı sıralanmaz
static std::vector<int> lnOrdered() {
  int n = lnCount();
  auto ord = lnSplit(cfg.lnOrder);
  std::vector<std::pair<int, int>> r;
  for (int i = 0; i < n; i++) {
    String k = lnKey(i);
    int rank = 1000 + i;
    for (size_t j = 0; j < ord.size(); j++)
      if (ord[j] == k) {
        rank = j;
        break;
      }
    r.push_back({rank, i});
  }
#ifdef DX_DAXEN
  sirala(r, [](const std::pair<int, int>& a, const std::pair<int, int>& b) { return a.first < b.first; });
#else
  std::stable_sort(r.begin(), r.end());
#endif
  std::vector<int> v;
  for (auto& p : r) v.push_back(p.second);
  return v;
}

// Görünen liste: seçili kategori, sık kullanılanlar başta
static std::vector<int> lnView;
static void lnBuild() {
  auto all = lnOrdered();
  lnView.clear();
  for (int pass = 0; pass < 2; pass++)
    for (int i : all) {
      if (lnTab && lnCat(i) != lnTab) continue;
      if (lnIsFav(lnKey(i)) == (pass == 0)) lnView.push_back(i);
    }
}
static int lnPages() { return std::max(1, ((int)lnView.size() + LN_PER - 1) / LN_PER); }
static int hLnPage() { return lnPage; }  // os/hero/brain.h

static void lnDrawCell(int k, bool pressed = false) {
  int idx = lnPage * LN_PER + k;
  int cx = (k % LN_COLS) * LN_CW, cy = LN_Y0 + (k / LN_COLS) * LN_CH;
  if (!fxVisible(cx, LN_CW)) return;  // kayarak geçişte yalnızca çizilen şerit
  uint16_t bg = pressed ? C_PRESS : C_BG;
  if (pressed) tft.fillRect(cx + 2, cy + 2, LN_CW - 4, LN_CH - 4, bg);
  else fillBg(cx + 2, cy + 2, LN_CW - 4, LN_CH - 4);
  if (idx >= (int)lnView.size()) return;
  int i = lnView[idx];
  uint8_t icon = lnIcon(i);
  String label = lnKey(i);
  int py = cy + (LN_CH - 62) / 2 + 3;
  uint16_t pb = pressed ? C_ACCBG : C_SURF;
  panel(cx + 22, py, 36, 36, pb, pressed ? C_ACC : C_LINE);
  drawIcon(icon, cx + 28, py + 6, 24, cfg.iconColor ? iconTint(icon) : C_TEXT, pb);
  if (lnIsFav(label)) {  // sık kullanılan
    tft.fillCircle(cx + 57, py + 1, 3, C_ACC);
    occMark(cx + 54, py - 2, 7, 7);
  }
  text(fit(label, F_XS, LN_CW - 6), cx + LN_CW / 2, py + 47, F_XS, C_TEXT2, bg, MC_DATUM);
  btnReg(cx + 2, cy + 2, LN_CW - 4, LN_CH - 4, bg, bg);  // basılınca kenar vurgu rengi
}

static void lnDrawHeaderPager() {
  int n = lnPages();
  fillBg(200, 0, 70, HDR_H - 1);
  if (n <= 1) return;
  occMark(258 - (n - 1) * 12, 12, (n - 1) * 12 + 6, 6);
  for (int i = 0; i < n; i++) tft.fillRect(258 - (n - 1 - i) * 12, 12, 6, 6, i == lnPage ? C_ACC : C_TEXT3);
}

static void lnDrawTabs() {
  if (!LN_TABS) return;
  fillBg(0, HDR_H, SCR_W, LN_TAB_H);
  int w = SCR_W / std::max(1, LN_TABS);
  for (int t = 0; t < LN_TABS; t++) {
    bool on = t == lnTab;
    text(LN_TAB_NAMES[t], t * w + w / 2, HDR_H + LN_TAB_H / 2 - 1, F_XS, on ? C_ACC : C_TEXT3, C_BG, MC_DATUM);
    if (on) {
      tft.fillRect(t * w + 14, HDR_H + LN_TAB_H - 3, w - 28, 2, C_ACC);
      occMark(t * w + 14, HDR_H + LN_TAB_H - 3, w - 28, 2);
    }
  }
  hline(0, HDR_H + LN_TAB_H - 1, SCR_W);
}

static void launcherDraw(bool full) {
  lnBuild();
  lnPage = constrain(lnPage, 0, lnPages() - 1);
  if (full) {
    header("Uygulamalar");
    lnDrawHeaderPager();
    lnDrawTabs();
  }
  fillBg(0, LN_Y0, SCR_W, SCR_H - LN_Y0);
  for (int k = 0; k < LN_PER; k++) lnDrawCell(k);
  if (lnView.empty()) text("Bu kategoride uygulama yok", SCR_W / 2, LN_Y0 + 80, F_SM, C_TEXT3, C_BG, MC_DATUM);
}

// Kayarak geçişlerin çizicileri (os/fx.h)
static int lnPaintPage = 0;
static void fxpLauncher() { launcherDraw(true); }
static void fxpLnPage() {
  int p = lnPage;
  lnPage = lnPaintPage;
  launcherDraw(true);
  lnPage = p;
}
static void fxpHome() {
  tilePlaceholder = true;  // resim kutucuğu kaydırma bitince çizilir
  homeDraw(true);
  tilePlaceholder = false;
}

#ifdef DX_DAXEN  // Araçlar: kahraman ve haritası yok; atölye yalnız ana ekranda
enum : uint8_t { HW_NONE, HW_HOME, HW_LAUNCHER };
static void heroShow(uint8_t w) { dxShow(w == HW_HOME); }
static void heroOccRebuild() {}
static void heroPaintAll() {}
#else
// Kayarak geçişten sonra doluluk haritası: ekran baştan "çizilir" ama hiçbir piksel basılmaz (boş pencere)
static void heroOccRebuild() {
  if (!occBits || !occOn) return;
  memset(occBits, 0, OCC_STRIDE * OCC_H);
  occLineN = 0;
  tft.setViewport(0, 0, 0, 0, false);
  if (shScreen == SH_LAUNCHER) launcherDraw(true);
  else if (shScreen == SH_HOME) fxpHome();
  tft.resetViewport();
}
#endif

static void launcherState() {
  if (curApp && curApp->close) curApp->close();
  closeStack();
  saverStop();
  tileStop();
  luaScanned = false;  // SD'ye yeni .lua eklenmiş olabilir
  shScreen = SH_LAUNCHER;
  curApp = nullptr;
  btnClear();
  heroShow(HW_LAUNCHER);
}
// dir: 0 hemen, 1 sağdan kayarak (ana ekrandan), -1 soldan (uygulamadan dönüş)
static void launcherEnter(int dir) {
  launcherState();
  lnBuild();
  lnPage = constrain(lnPage, 0, lnPages() - 1);
  if (dir && cfg.fx) {
    fxSlide(dir, fxpLauncher);
    heroOccRebuild();
  } else launcherDraw(true);
}
static void launcherShow() { launcherEnter(0); }

static void lnGoPage(int p) {
  if (p == lnPage || p < 0 || p >= lnPages()) return;
  int dir = p > lnPage ? 1 : -1;
  lnPage = p;
  btnClear();
  fxSlide(dir, fxpLauncher);
  if (cfg.fx) heroOccRebuild();
}

static void launcherTap(int x, int y) {
  if (y < HDR_H) {
    if (x < 40) homeEnter(-1);
    else if (x >= 200 && x < 272 && lnPages() > 1) lnGoPage((lnPage + 1) % lnPages());
    return;
  }
  if (y < LN_Y0) {  // kategori
    int t = constrain(x / (SCR_W / std::max(1, LN_TABS)), 0, LN_TABS - 1);
    if (t != lnTab) {
      lnTab = t;
      lnPage = 0;
      launcherDraw(true);
    }
    return;
  }
  int k = constrain(x / LN_CW, 0, LN_COLS - 1) + constrain((y - LN_Y0) / LN_CH, 0, LN_ROWS - 1) * LN_COLS;
  int idx = lnPage * LN_PER + k;
  if (idx >= (int)lnView.size()) return;
  int i = lnView[idx];
  lnDrawCell(k, true);
  fxZoom((k % LN_COLS) * LN_CW + 22, LN_Y0 + (k / LN_COLS) * LN_CH + 4, 36, 36);
  if (i < lnAppN()) appOpen(lnApp(i));
  else luaAppOpen(i - lnAppN());
}

// Sırada bir yana taşır (aynı kümede: sık kullanılanlar ya da ötekiler)
static void lnMove(int i, int step) {
  int at = -1;
  for (size_t j = 0; j < lnView.size(); j++)
    if (lnView[j] == i) at = j;
  int to = at + step;
  if (at < 0 || to < 0 || to >= (int)lnView.size() || lnIsFav(lnKey(lnView[to])) != lnIsFav(lnKey(i))) return;
  int other = lnView[to];
  auto all = lnOrdered();
  std::vector<String> keys;
  for (int a : all) keys.push_back(lnKey(a));
  int pa = -1, pb = -1;
  for (size_t j = 0; j < all.size(); j++) {
    if (all[j] == i) pa = j;
    if (all[j] == other) pb = j;
  }
  if (pa < 0 || pb < 0) return;
  std::swap(keys[pa], keys[pb]);
  cfg.lnOrder = lnJoin(keys);
  saveConfig();
  if (to / LN_PER != lnPage) lnPage = to / LN_PER;
}
static void lnToggleFav(const String& k) {
  auto v = lnSplit(cfg.lnFav);
  bool had = false;
  for (size_t j = 0; j < v.size(); j++)
    if (v[j] == k) {
      v.erase(v.begin() + j);
      had = true;
      break;
    }
  if (!had) v.push_back(k);
  cfg.lnFav = lnJoin(v);
  saveConfig();
  toast(had ? k + " sık kullanılanlardan çıktı" : k + " sık kullanılanlarda (başta)");
}

// Uzun basış: sık kullanılan, taşı; Lua uygulamasında bilgi ve günlük (Terminal'de), kaldır
static bool launcherHold(int x, int y) {
  if (y < LN_Y0) return false;
  int k = constrain(x / LN_CW, 0, LN_COLS - 1) + constrain((y - LN_Y0) / LN_CH, 0, LN_ROWS - 1) * LN_COLS;
  int idx = lnPage * LN_PER + k;
  if (idx >= (int)lnView.size()) return false;
  int i = lnView[idx];
  String name = lnKey(i);
  bool lua = i >= lnAppN();
  std::vector<String> opts = {lnIsFav(name) ? "Sık kullanılanlardan çıkar" : "Sık kullanılanlara ekle", "Sola taşı", "Sağa taşı"};
  if (lua) {
    opts.push_back("Bilgi ve günlük");
    opts.push_back("Kaldır");
  }
  menu(name, opts, [i, name, lua](int c) {
    if (c == 0) lnToggleFav(name);
    else if (c == 1 || c == 2) {
      lnMove(i, c == 1 ? -1 : 1);
      launcherDraw(true);
    } else if (lua && c == 3) {
      appOpen(&APP_TERMINAL);
      tlRun("lua info \"" + name + "\"");
    } else if (lua && c == 4) {
      luaRemoveAsk(i - lnAppN());
    }
    if (c == 0 && shScreen == SH_LAUNCHER) launcherDraw(true);
  });
  return true;
}

static void launcherSwipe(int dir) {
  int n = lnPages();
  if (dir == SW_LEFT && lnPage < n - 1) lnGoPage(lnPage + 1);
  else if (dir == SW_RIGHT && lnPage > 0) lnGoPage(lnPage - 1);
  else if (dir == SW_RIGHT) homeEnter(-1);
  else if (LN_TABS && (dir == SW_UP || dir == SW_DOWN)) {  // yukarı / aşağı: kategori değiştir
    lnTab = (lnTab + (dir == SW_UP ? 1 : LN_TABS - 1)) % std::max(1, LN_TABS);
    lnPage = 0;
    launcherDraw(true);
  }
}

// --- Parmağı izleyen sayfa geçişi (başlatıcı) ---
struct LnDrag {
  bool on = false, tried = false;
  int dir = 0, drawn = 0, target = 0;  // target: sayfa, -1: ana ekran
};
static LnDrag lnDrag;
static void lnDragPaint(bool target, int a, int b) {  // [a, b): bellekteki sütunlar
  if (b <= a) return;
  if (!target) fxPaint(fxpLauncher, a, b);
  else if (lnDrag.target < 0) fxPaint(fxpHome, a, b);
  else {
    lnPaintPage = lnDrag.target;
    fxPaint(fxpLnPage, a, b);
  }
}
// drawn sütun yeni ekranı göstersin (16'nın katı); eksilirse eski ekran geri çizilir
static void lnDragTo(int want) {
  want = constrain(want / 16 * 16, 0, SCR_W);
  int d = lnDrag.drawn, dir = lnDrag.dir;
  if (want == d) return;
  bool tgt = want > d;
  int lo = std::min(want, d), hi = std::max(want, d);
  if (dir > 0) lnDragPaint(tgt, lo, hi);
  else lnDragPaint(tgt, SCR_W - hi, SCR_W - lo);
  lnDrag.drawn = want;
  fxShow(dir, want);
}
// Sürüklerken (kabuk dokunma döngüsünden); true: sürükleme bunun
static bool lnDragMove(int dx, int dy) {
  if (!lnDrag.on) {
    if (lnDrag.tried || !cfg.fx || abs(dx) < 16 || abs(dx) < abs(dy) * 3 / 2) return false;
    lnDrag.tried = true;
    int dir = dx < 0 ? 1 : -1;
    int target;
    if (dir > 0) {
      if (lnPage >= lnPages() - 1) return false;
      target = lnPage + 1;
    } else {
      target = lnPage > 0 ? lnPage - 1 : -1;
    }
    lnDrag.on = true;
    lnDrag.dir = dir;
    lnDrag.target = target;
    lnDrag.drawn = 0;
    fxPressUp();
  }
  lnDragTo(dx * -lnDrag.dir > 0 ? abs(dx) : 0);
  return true;
}
// Bırakınca: yarıdan çoksa ya da 70 pikselden uzunsa geçer, değilse geri döner
static void lnDragEnd(int dx) {
  LnDrag d = lnDrag;
  lnDrag = LnDrag();
  if (!d.on) return;
  int moved = dx * -d.dir;
  if (moved > 70 || d.drawn >= SCR_W / 2) {
    lnDrag = d;
    void (*paint)() = d.target < 0 ? fxpHome : fxpLnPage;
    lnPaintPage = d.target;
    fxSlide(d.dir, paint, d.drawn);
    lnDrag = LnDrag();
    if (d.target < 0) {
      homeState();
      if (cfg.tile == 4) tileImage();  // resim kutucuğu kaydırırken çizilmedi
    } else {
      lnPage = d.target;  // ekran zaten çizili
      btnClear();
    }
    heroOccRebuild();
    heroPaintAll();
  } else {
    lnDrag = d;
    for (int w = d.drawn; w > 0;) {
      w = std::max(0, w - 32);
      lnDragTo(w);
    }
    lnDrag = LnDrag();
    fxScroll(0);
    heroOccRebuild();
  }
}

// ============================================================================
// Gezinme
// ============================================================================
static void closeStack() {
  for (auto it = appStack.rbegin(); it != appStack.rend(); ++it)
    if ((*it)->close) (*it)->close();
  appStack.clear();
}

static void homeState() {
  if (curApp && curApp->close) curApp->close();
  closeStack();
  curApp = nullptr;
  shScreen = SH_HOME;
  btnClear();
  heroShow(HW_HOME);
}
// dir: 0 hemen, -1 soldan kayarak (başlatıcıdan, uygulamadan dönüş)
static void homeEnter(int dir) {
  saverStop();
  homeState();
#ifdef DX_MUSIC
  appOpen(&APP_PLAYER);  // müzik oturumunun ana ekranı Sahne
  appFromHome = false;   // geri: uygulamalar
  return;
#endif
  if (dir && cfg.fx) {
    fxSlide(dir, fxpHome);
    if (cfg.tile == 4) tileImage();
    heroPaintAll();
  } else {
    homeDraw(true);
  }
}
static void homeShow() { homeEnter(0); }

static void appOpen(const App* a, bool fromHome) {
  if (focusOn && a == &APP_GAMES) {  // odak modu (apps/yks.h)
    toast("Odak modunda oyunlar kapalı");
    return;
  }
  deskNoteOpen(a);
  saverStop();
  tileStop();
  btnClear();
  if (curApp && curApp != a && curApp->close) curApp->close();
  closeStack();
  appFromHome = fromHome || shScreen == SH_HOME;
  curApp = a;
  shScreen = SH_APP;
  toastUntil = 0;
  heroShow(HW_NONE);  // uygulamalara girmez; oyunlar açılırken çağırır (heroGameOpen)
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
  btnClear();
  heroShow(HW_NONE);
  if (a->open) a->open();
  if (curApp == a && shScreen == SH_APP) a->draw(true);
}

static void appExit() {
  if (curApp && curApp->close) curApp->close();
  btnClear();
  heroShow(HW_NONE);
  if (!appStack.empty()) {
    curApp = appStack.back();
    appStack.pop_back();
    curApp->draw(true);
    return;
  }
  curApp = nullptr;
  if (appFromHome) homeEnter(-1);
  else launcherEnter(-1);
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
  if (saverOn) {
    if (full) saverDraw();
    return;
  }
  if (full) btnClear();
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

#ifdef DX_DAXEN
#define HERO_TOUCH(ev, x, y) (shScreen == SH_HOME && dxTouch(ev, x, y))
static bool hGrabMoved = false;
#else
#define HERO_TOUCH(ev, x, y) heroTouch(ev, x, y)
#endif
struct Gesture {
  bool down = false, swallow = false, raw = false, held = false, holdTried = false, kb = false, hero = false;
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
  if (dir == SW_DOWN && gs.sy < HDR_H) {  // üst kenardan aşağı: solda bildirimler, sağda sistem menüsü
    if (gs.sx < 100) noticeOpen();
    else sysMenuOpen();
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
    lnDrag = LnDrag();
    gs.swallow = sysWake();
    if (gs.swallow) return;
    if (saverOn) {  // bekleme ekranı: dokunuş yalnızca ana ekranı geri getirir
      saverStop();
      homeDraw(true);
      gs.swallow = true;
      return;
    }
    if (kbm.active) {
      gs.kb = true;
      kbmTouch(TE_DOWN, x, y);
      return;
    }
    if (!ov.kind && shScreen == SH_APP && curApp && curApp->raw && (curApp->full || !(y < HDR_H && x < 36))) gs.raw = curApp->raw(TE_DOWN, x, y);
    if (!ov.kind && (shScreen == SH_HOME || shScreen == SH_LAUNCHER)) gs.hero = HERO_TOUCH(TE_DOWN, x, y);  // topu ya da kahramanı tutar
    if (!gs.raw && !gs.hero && !(shScreen == SH_APP && curApp && curApp->full)) {  // dokunma geri bildirimi (os/fx.h)
      fxPressDown(x, y);
    }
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
      else if (gs.hero) {
        HERO_TOUCH(TE_MOVE, nx, ny);
        if (hGrabMoved) gs.held = gs.holdTried = true;  // çekiliyor: ne dokunuş ne uzun basış
      }
      else {
#ifndef DX_DAXEN
        if (gs.held && shScreen == SH_HOME) heroChaseMove(nx, ny);  // parmağı kovalar
#endif
        if (abs(nx - gs.sx) > 14 || abs(ny - gs.sy) > 14) fxPressUp();
        if (shScreen == SH_LAUNCHER && !ov.kind && !gs.held && lnDragMove(nx - gs.sx, ny - gs.sy)) gs.held = true;
      }
    }
    if (!gs.kb && !gs.raw && !gs.holdTried && !ov.kind && ms - gs.at > LONG_PRESS_MS && abs(gs.lx - gs.sx) < 14 &&
        abs(gs.ly - gs.sy) < 14) {
      gs.holdTried = true;  // uzun basış kullanılırsa bırakınca ayrıca dokunuş sayılmaz
      if (shScreen == SH_APP && curApp && curApp->hold && (curApp->full || !(gs.sy < HDR_H && gs.sx < 36))) gs.held = curApp->hold(gs.sx, gs.sy);
      else if (shScreen == SH_LAUNCHER) gs.held = launcherHold(gs.sx, gs.sy);
#ifndef DX_DAXEN
      else if (shScreen == SH_HOME && !heroAt(gs.sx, gs.sy) && gs.sy >= 24 && gs.sy < DOCK_Y && heroChase(gs.lx, gs.ly))
        gs.held = true;  // kahraman parmağa koşar (os/hero/sense.h)
      else if (shScreen == SH_HOME && (heroAt(gs.sx, gs.sy) || (gs.sy >= 100 && gs.sy < NOW_Y - 2))) {  // kahramana basılı tut: kimlik kartı
        heroCardOpen();
        gs.held = true;
      }
#endif
      if (gs.held) fxPressUp();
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
  fxPressUp();
  if (gs.hero && HERO_TOUCH(TE_UP, gs.lx, gs.ly)) return;
  if (lnDrag.on) {
    lnDragEnd(gs.lx - gs.sx);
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
#ifdef DX_DAXEN
static void dkTick();  // os/doktor.h: kare aralığı, bellek, bağlantı ölçümü
#endif
static void shellTick() {
  uint32_t ms = millis();
#ifdef DX_DAXEN
  dkTick();
#endif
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
  noticeTick();
#ifdef DX_DAXEN
  zkTick();  // Daxen'in cevabı, plan hatırlatma (os/soz.h)
  ajTick();
#endif
#ifndef DX_MUSIC
#ifndef DX_DAXEN
  heroSentryTick(nbGet().armed);
#endif
  if (lookPend && !ov.kind && !kbm.active) lookApplyPending();
#endif
  if (saverOn) {
    if (ringOn || lockActive || ov.kind || kbm.active || shScreen != SH_HOME) {
      saverStop();
      if (!ringOn) shellRedraw(true);
    } else {
      saverTick();
      return;
    }
  }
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
  static uint32_t lastSec = 0;
  struct tm t;
  int minute = localNow(t) ? t.tm_hour * 60 + t.tm_min : -1;
  bool minuteChanged = minute != lastMinute;
  lastMinute = minute;
  if (shScreen == SH_HOME) {
    if (cfg.saver && !lockActive && !toastUntil && ms - lastInteract > cfg.saverMin * 60000UL) {  // bekleme ekranı
      saverStart();
      return;
    }
    if (luaTileFresh) {
      luaTileFresh = false;
      if (cfg.tile == 5 && !toastUntil) homeDrawWeather(false);
    }
    tileTick();
    static uint16_t lastUnread = 0xFFFF;
    if (noticeUnread != lastUnread && !toastUntil) {
      lastUnread = noticeUnread;
      homeDrawStatus();
    }
    if (minuteChanged && !toastUntil) {
      homeDrawStatus();
      homeDrawClock();
      homeDrawNow();
    }
    uint32_t s = swElapsedMs() / 1000;
    if (swRunning && s != lastSec && !toastUntil) {
      lastSec = s;
#ifdef DX_DAXEN
      homeDrawInfo();
    }
    dxTick();
#else
      yksNowCard(8, NOW_Y, 304, NOW_H, true);
    }
    heroTick();
#endif
  } else if (shScreen == SH_LAUNCHER) {
    if (!lnDrag.on) {
      if (minuteChanged && minute >= 0 && !toastUntil) {  // başlıktaki saat
        fillBg(272, 0, 48, HDR_H - 1);
        text(clockStr(), 312, 15, F_XS, C_TEXT3, C_BG, MR_DATUM);
      }
#ifndef DX_DAXEN
      heroTick();
#endif
    }
  } else if (shScreen == SH_APP && curApp) {
    if (minuteChanged && !toastUntil && !ov.kind && curApp->draw && !curApp->full) {
      // başlıktaki saat
      if (minute >= 0 && hdrClock) {
        fillBg(276, 0, 44, HDR_H - 1);
        text(clockStr(), 312, 15, F_XS, C_TEXT3, C_BG, MR_DATUM);
      }
    }
    if (curApp->tick) curApp->tick();
#ifndef DX_DAXEN
    if (hWhere == HW_GAME && !ov.kind && shScreen == SH_APP) heroTick();  // oyunlarda kenardan destekler
#endif
  }
}

// ============================================================================
// Sistemin çağırdığı kancalar
// ============================================================================
static void uiToast(const String& msg) {
  if (kbm.active || ringOn || saverOn) return;
  toast(msg);
}
static bool shellOverlayActive() { return ov.kind || kbm.active || ringOn || otaProgress >= 0; }
static void uiTimerChanged() {
  if (kbm.active || ov.kind || saverOn) return;
  if (shScreen == SH_HOME) homeDrawNow();
  else if (shScreen == SH_APP && curApp == appTable()[AID_YKS]) curApp->draw(true);
}
static void uiDataChanged() {
  if (kbm.active || ov.kind || toastUntil || saverOn) return;
  if (shScreen == SH_HOME) homeDraw(false);
  else if (shScreen == SH_APP && curApp && !curApp->raw && curApp->draw) {
    if (curApp == appTable()[AID_YKS] || curApp == appTable()[AID_SETTINGS] || curApp == appTable()[AID_WEATHER]) curApp->draw(false);
  }
}

// ============================================================================
// El Laboratuvarı: telefon kamerasıyla el ve yüz hareketleri (Firebase device/gesture, sys/net.h)
// ============================================================================
// Yön savurma: kaydırma (ekranın ortasından; ana ekran → başlatıcı, sayfalar, uygulamaların kaydırması).
// tikla: dokunuş (x, y ekran oranı); imlec: konum saklanır, "onay" orada dokunur. yumruk: geri, zafer: ana
// ekran, onay: iletişim kutusunda asıl seçenek, rock: Oyunlar, agiz_ac: bildirimler, goz_kirp2: ekranı
// kapat/aç, gulumse ve öbürleri: ekranı uyandırır. Gölge Kılıcı oynanırken kes_<yön>, kalkan ve daire oyuna
// gider. Kilitliyken, alarm çalarken ve klavye açıkken yalnız ekran uyanır (PIN atlanmaz).
// Ağ görevinden: sıra (rev) eskiyse ya da anlık görüntüdeyse yalnız sıra alınır; saat biliniyorsa 15 sn'den
// eski hareket atlanır; kuyruk doluysa fazlası atılır
static void gestPush(const char* g, long long rev, long long at, bool snapshot, float x, float y) {
  Lock l;
  if (snapshot) {
    if (rev > gestRevSeen) gestRevSeen = rev;
    return;
  }
  if (rev <= gestRevSeen || !g || !g[0]) return;
  gestRevSeen = rev;
  if (timeOk() && at > 0 && llabs(nowMs() - at) > 15000) return;
  if (gestN >= sizeof gestQ / sizeof gestQ[0]) return;
  RemoteGesture& q = gestQ[gestN++];
  strlcpy(q.g, g, sizeof q.g);
  q.x = x, q.y = y;
}
static float gestCurX = -1, gestCurY = -1;
static uint32_t gestCurAt = 0;
static void gestSwipe(int dir) {
  static const int DX[4] = {-90, 90, 0, 0}, DY[4] = {0, 0, -80, 80};
  gs = Gesture();
  gs.sx = 160, gs.sy = 130, gs.lx = 160 + DX[dir], gs.ly = 130 + DY[dir];
  gestureUp();
}
static void gestTap(int x, int y) {
  gs = Gesture();
  gs.sx = gs.lx = constrain(x, 0, SCR_W - 1), gs.sy = gs.ly = constrain(y, 0, SCR_H - 1);
  gestureUp();
}
static void shellRemoteGesture(const RemoteGesture& q) {
  String g = q.g;
  lastInteract = millis();
  if (g == "goz_kirp2") {
    if (scrOff) sysScreenOn();
    else sysScreenOff();
    return;
  }
  if (scrOff) {  // kapalı ekranı ilk hareket yalnız açar
    sysScreenOn();
    return;
  }
  if (saverOn) {
    saverStop();
    shellRedraw(true);
    return;
  }
  if (lockActive || ringOn || kbm.active || gs.down) return;
  if (g == "imlec") {
    gestCurX = q.x, gestCurY = q.y, gestCurAt = millis();
    return;
  }
#ifndef DX_MUSIC
  if (shScreen == SH_APP && curApp == &APP_KILIC && klGesture(q.g)) return;
#endif
  static const char* const DIRN[4] = {"sol", "sag", "yukari", "asagi"};
  for (int d = 0; d < 4; d++)
    if (g == DIRN[d] || g == String("kes_") + DIRN[d]) {
      gestSwipe(d);
      return;
    }
  if (g == "tikla") {
    if (q.x >= 0 && q.y >= 0) gestTap((int)(q.x * SCR_W), (int)(q.y * SCR_H));
  } else if (g == "onay") {
    if (ov.kind == OV_DIALOG && ov.primary >= 0 && ov.primary < (int)ov.opts.size()) {
      auto cb = ov.cb;
      int c = ov.primary;
      ov = Overlay();
      shellRedraw(true);
      if (cb) cb(c);
    } else if (!ov.kind && gestCurAt && millis() - gestCurAt < 3000 && gestCurX >= 0) {
      gestTap((int)(gestCurX * SCR_W), (int)(gestCurY * SCR_H));
    }
  } else if (g == "yumruk") {
    if (ov.kind == OV_DIALOG) return;  // iletişim kutusu yalnız seçimle kapanır
    if (ov.kind) {
      auto cb = ov.cb;
      bool menu = ov.kind != OV_PANEL;
      ov = Overlay();
      shellRedraw(true);
      if (menu && cb) cb(-1);
    } else if (shScreen == SH_APP) appBack();
    else if (shScreen == SH_LAUNCHER) homeShow();
  } else if (g == "zafer") {
    if (ov.kind == OV_DIALOG) return;
    if (ov.kind) ov = Overlay();
    if (shScreen == SH_APP) {
      while (shScreen == SH_APP && curApp) {  // iç içe açılanlar da kapanır
        appStack.clear();
        appExit();
      }
    }
    if (shScreen != SH_HOME) homeShow();
    else shellRedraw(true);
  } else if (g == "rock") {
    if (!ov.kind) openApp(AID_GAMES);
  } else if (g == "agiz_ac") {
    if (!ov.kind) noticeOpen();
  } else if (g == "daire_saat" || g == "daire_ters") {
    if (shScreen == SH_LAUNCHER && !ov.kind) launcherSwipe(g == "daire_saat" ? SW_LEFT : SW_RIGHT);
  } else if (g == "gulumse") {
    uiToast("Merhaba! :)");
  }
  // avuc: site kronometreyi kendisi duraklatır/sürdürür (device/timer); kalkan ve öbür kes_ yönleri
  // oyun dışında yok sayılır
}
static void applyRemoteGestures() {
  RemoteGesture q[4];
  int n;
  {
    Lock l;
    n = gestN;
    for (int i = 0; i < n; i++) q[i] = gestQ[i];
    gestN = 0;
  }
  for (int i = 0; i < n; i++) shellRemoteGesture(q[i]);
}

#include "desk.h"
#include "look.h"  // Görünüm uygulaması
#include "tour.h"  // ilk açılış turu, çökme ekranı
