#pragma once
// Müzik oturumu · Seçenekler, pomodoro müziği, kaynak seçimi, haftalık özet (stageui.h ekler).
static void plaGo(uint8_t s);
static const int OP_Y = 35, OP_H = 37, OP_GAP = 4, OP_W = 150;
static void opTile(int i, const String& a, const String& b, bool on = false) {
  int x = 8 + (i & 1) * (OP_W + 4), y = OP_Y + (i >> 1) * (OP_H + OP_GAP);
  panel(x, y, OP_W, OP_H, C_SURF, on ? C_ACC : C_LINE);
  text(fit(a, F_SM, OP_W - 16), x + 8, y + 3, F_SM, C_TEXT, C_SURF);
  text(fit(b, F_XS, OP_W - 16), x + 8, y + 21, F_XS, on ? C_ACC : C_TEXT2, C_SURF);
}
static int opHit(int x, int y) {
  if (y < OP_Y) return -1;
  int r = (y - OP_Y) / (OP_H + OP_GAP);
  return r < 5 ? r * 2 + (x >= 161) : -1;
}
static void opDraw(bool full) {
  if (full) {
    header("Seçenekler");
    headerAction(0, I_EYE);  // hareketler (dokunma ve kaydırma)
    fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  }
  WkDay w = wkSum(wkToday(), 7);
  opTile(0, "Pomodoro müziği", pmOn ? "açık" : "kapalı", pmOn);
  opTile(1, "Haftam", w.listen + w.work >= 60 ? fmtMin(w.listen / 60) + " müzik" : String("dinleme ve çalışma"));
  opTile(2, "Uyku", plSleepAt ? String(plSleepLeftMin()) + " dk kaldı" : plSleepEnd ? String("şarkı bitince") : String("kapalı"),
         plSleepAt || plSleepEnd);
  opTile(3, "Odak sesleri", syBed ? String("altta: ") + NZ_NAMES[syBed - 1] : String("yağmur, kafe, lo-fi…"), syBed != 0);
  opTile(4, "Bağlanınca çal", plAutoPlay ? "açık" : "kapalı", plAutoPlay);
  opTile(5, "Odakta çal", plFocusPlay ? "açık" : "kapalı", plFocusPlay);
  opTile(6, "Plak gibi dur", plStopFx ? "açık" : "kapalı", plStopFx);
  opTile(7, "Gecikme", String(scDelayMs) + " ms");
  opTile(8, "Kulaklık", plTarget.length() ? plTarget : String("seçilmedi"), plBtConnected());
  opTile(9, "Telefondan müzik", "aklındaki şarkı, radyo");
}

// --- Pomodoro müziği ---
static const char* const PMO_SEC[4] = {"3", "6", "10", "15"};
static const uint8_t PMO_SECS[4] = {3, 6, 10, 15};
static int pmoPick = -1;  // kaynağı seçilen bölüm (0 çalışma, 1 mola); klasör rafta seçilirken de
static uint32_t pmoSeen = 0;
static void pmoClock() {
  fillBg(12, 163, 296, 26);
  uint32_t s = swElapsedMs() / 1000;
  String t = !s && !swRunning ? String("25 dk çalış, 5 dk mola") : fmtClock(s) + (!swRunning ? " · duraklatıldı" : pomoBreak ? " · mola" : " · " + String(pomoCount + 1) + ". tur");
  text(t, 160, 176, F_SM, swRunning ? C_ACC : C_TEXT2, C_BG, MC_DATUM);
}
static void pmoRow(int i, const String& a, const String& b) {
  int y = 66 + i * 32;
  text(a, 12, y + 15, F_SM, C_TEXT, C_BG, ML_DATUM);
  panel(130, y + 2, 178, 26, C_SURF, C_LINE);
  text(fit(b, F_SM, 146), 140, y + 16, F_SM, C_TEXT2, C_SURF, ML_DATUM);
  drawIcon(I_RIGHT, 288, y + 8, 14, C_TEXT3, C_SURF);
}
static void pmoDraw(bool full) {
  if (full) {
    header("Pomodoro müziği");
    fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  }
  text("Sayaçla birlikte çalsın", 12, 49, F_SM, C_TEXT, C_BG, ML_DATUM);
  toggleSw(272, 39, pmOn, C_BG);
  pmoRow(0, "Çalışırken", pmName(0));
  pmoRow(1, "Molada", pmName(1));
  text("Geçiş (sn)", 12, 144, F_SM, C_TEXT, C_BG, ML_DATUM);
  int k = 0;
  for (int i = 0; i < 4; i++)
    if (pmSec >= PMO_SECS[i]) k = i;
  segmented(130, 132, 178, 24, PMO_SEC, 4, k);
  pmoClock();
  bool st = swElapsedMs() > 0;
  button(12, 196, 188, 36, swRunning ? "Duraklat" : st ? "Devam et" : "Çalışmaya başla", B_PRIMARY, swRunning ? I_PAUSE : I_PLAY);
  button(208, 196, 100, 36, "Bitir", st ? B_NORMAL : B_DISABLED);
}
static void pmoTap(int x, int y) {
  if (y < 64) {
    pmOn = !pmOn;
    if (pmOn && !cfg.pomodoro) setPomodoro(true);
    pmSave();
  } else if (y < 130) {
    pmoPick = y < 98 ? 0 : 1;
    return plaGo(PS_PICK);
  } else if (y < 160) {
    if (x < 126) return;
    pmSec = PMO_SECS[segmentedHit(x, 130, 178, 4)];
    pmSave();
  } else if (y >= 194) {
    if (x >= 204) {
      if (swElapsedMs()) finishTimer();
    } else {
      if (!swElapsedMs() && !cfg.pomodoro) setPomodoro(true);
      timerToggleRun();
    }
  }
  if (!toastUntil) pmoDraw(false);
}

// --- Kaynak seçimi: altı liste, klasör, on bir ses ---
static void pkCell(int i, int& x, int& y) { x = 9 + i % 3 * 102, y = 34 + i / 3 * 34; }
static uint8_t pkKind(int i) {  // karenin türü
  static const uint8_t K[7] = {PM_KEEP, PM_QUIET, PM_ALL, PM_FAV, PM_ODAK, PM_MOLA, PM_DIR};
  return i < 7 ? K[i] : PM_NOISE + FOC_ORDER[i - 7];
}
static void pkDraw() {
  header(pmoPick ? "Molada çalsın" : "Çalışırken çalsın");
  fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  static const char* const N[7] = {"Değiştirme", "Sessizlik", "Tümü", "Favoriler", "Odak", "Mola", "Klasör…"};
  static const uint8_t IC[7] = {I_REFRESH, I_SPEAKER_OFF, I_NOTE, I_HEART, I_LIST, I_LIST, I_FOLDER};
  for (int i = 0; i < 18; i++) {
    int x, y;
    pkCell(i, x, y);
    uint8_t k = pkKind(i);
    bool on = pmKind[pmoPick] == k;
    uint16_t bg = on ? C_ACCBG : C_SURF;
    panel(x, y, 98, 30, bg, on ? C_ACC : C_LINE);
    drawIcon(i < 7 ? IC[i] : NZ_ICON[k - PM_NOISE], x + 7, y + 7, 16, on ? C_ACC : C_TEXT2, bg);
    String s = i < 7 ? String(N[i]) : String(NZ_NAMES[k - PM_NOISE]);
    if (k == PM_DIR && on) s = pmDir[pmoPick];
    if (k == PM_ODAK || k == PM_MOLA) s += " " + String((int)plSets[k == PM_ODAK ? 1 : 2].size());
    text(fit(s, F_XS, 66), x + 29, y + 16, F_XS, on ? C_TEXT : C_TEXT2, bg, ML_DATUM);
  }
}
static void pkSet(uint8_t kind, const String& dir = String()) {
  pmKind[pmoPick] = kind;
  if (kind == PM_DIR) pmDir[pmoPick] = dir;
  pmPlace[pmoPick] = PmPlace();
  pmOn = true;
  if (!cfg.pomodoro) setPomodoro(true);
  pmSave();
  pmoPick = -1;
  plaGo(PS_POMO);
  int s = kind == PM_ODAK ? 1 : kind == PM_MOLA ? 2 : kind == PM_FAV ? 0 : -1;
  if (s >= 0 && plSets[s].empty()) toast(String(PL_SET_NAME[s]) + " listesi boş: Raf'ta bir şarkıya basılı tut");
}
static void pkTap(int x, int y) {
  int c = constrain((x - 9) / 102, 0, 2), r = (y - 34) / 34, i = r * 3 + c;
  if (y < 34 || r > 5) return;
  if (pkKind(i) == PM_DIR) {  // klasörü rafta seç
    rfTab = RF_DIRS;
    rfV = rfY = 0;
    return plaGo(PS_LIB);
  }
  pkSet(pkKind(i));
}

// --- Haftam ---
static int wkSel = -1;  // -1 hafta, 0..6 o gün (0 en eski)
static const uint16_t WK_WORK = rgbn(178, 134, 78);
static const int WK_BY = 164, WK_BH = 74;  // çubukların tabanı ve boyu
static void wkDrawAll(bool full) {
  if (full) header("Haftam");
  uint16_t today = wkToday();
  fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  if (!today) return emptyState(HDR_H, SCR_H - HDR_H, I_CLOCK, "Saat ayarlı değil", "Araçlar oturumu saati Wi-Fi'den alınca sayılmaya başlar.");
  uint16_t a = wkSel < 0 ? today - 6 : today - 6 + wkSel, b = wkSel < 0 ? today : a;
  WkDay s = wkSum(b, b - a + 1), old = wkSum(today - 7, 7);
  struct tm tmv;
  localNow(tmv);
  // Üç sayı
  const String V[3] = {fmtMin(s.listen / 60), fmtMin(s.work / 60), String(s.pomo)};
  const String L[3] = {"müzik", "çalışma", "pomodoro"};
  static const int X[3] = {12, 132, 252};
  for (int i = 0; i < 3; i++) {
    if (i < 2) tft.fillRect(X[i], 40, 8, 8, i ? WK_WORK : C_ACC);
    text(L[i], X[i] + (i < 2 ? 13 : 0), 44, F_XS, C_TEXT2, C_BG, ML_DATUM);
    text(fit(V[i], F_MD, 110), X[i], 52, F_MD, C_TEXT, C_BG);
  }
  String sub;
  if (wkSel >= 0) {
    sub = String(GUN_ADI[(tmv.tm_wday + 1 + wkSel) % 7]) + " · " + String(s.songs) + " şarkı";
    if (s.amb >= 15) sub += " · odak sesi " + fmtMin(s.amb / 15);
  } else if (old.listen + old.work >= 600) {
    sub = "Önceki hafta " + fmtMin(old.listen / 60) + " müzik, " + fmtMin(old.work / 60) + " çalışma";
  } else {
    sub = String(s.songs) + " şarkı dinlendi" + (s.amb >= 15 ? " · odak sesi " + fmtMin(s.amb / 15) : String());
  }
  text(fit(sub, F_XS, 296), 12, 73, F_XS, C_TEXT3, C_BG);
  // Yedi gün: müzik ve çalışma yan yana
  uint32_t top = 1800;
  for (int i = 0; i < 7; i++)
    if (const WkDay* d = wkDay(today - 6 + i)) top = std::max(top, std::max(d->listen, d->work));
  for (int i = 0; i < 7; i++) {
    int x = 12 + i * 42 + 9;
    const WkDay* d = wkDay(today - 6 + i);
    int hl = d ? (int)((uint64_t)d->listen * (WK_BH - 4) / top) : 0, hw = d ? (int)((uint64_t)d->work * (WK_BH - 4) / top) : 0;
    bool dim = wkSel >= 0 && wkSel != i;
    if (hl) tft.fillRect(x, WK_BY - hl, 11, hl, dim ? mix565(C_BG, C_ACC, 0.4f) : C_ACC);
    if (hw) tft.fillRect(x + 13, WK_BY - hw, 11, hw, dim ? mix565(C_BG, WK_WORK, 0.4f) : WK_WORK);
    text(GUN_KISA[(tmv.tm_wday + 1 + i) % 7], x + 12, WK_BY + 11, F_XS, wkSel == i ? C_ACC : i == 6 ? C_TEXT : C_TEXT3, C_BG, MC_DATUM);
  }
  hline(12, WK_BY, 296);
  // En çok dinlenenler
  WkTop t[3];
  int n = wkTop(a, b, t, 3, svBuf, sizeof svBuf);
  if (!n) text("En çok dinlediklerin burada görünecek", 12, 200, F_XS, C_TEXT3, C_BG);
  for (int i = 0; i < n; i++) {
    int y = 185 + i * 18;
    String nm = baseName(t[i].path), ti, ar;
    int dot = nm.lastIndexOf('.');
    if (dot > 0) nm = nm.substring(0, dot);
    rfSplit(nm, ti, ar);
    ti = plShortTitle(ti);
    if (ar.length()) ti += " · " + ar;
    text(String(i + 1), 12, y, F_XS, C_TEXT3, C_BG);
    text(fit(ti, F_XS, 230), 28, y, F_XS, C_TEXT, C_BG);
    text(String(t[i].n) + " kez", 308, y, F_XS, C_TEXT2, C_BG, TR_DATUM);
  }
}
static void wkTap(int x, int y) {
  if (y < 82 || y > WK_BY + 20) {
    if (wkSel < 0) return;
    wkSel = -1;
  } else {
    int i = constrain((x - 12) / 42, 0, 6);
    wkSel = wkSel == i ? -1 : i;
  }
  wkDrawAll(false);
}
static void moTick(uint32_t ms) {  // pomodoro ekranı canlı
  if (plaScr != PS_POMO || toastUntil || ms - pmoSeen < 1000) return;
  pmoSeen = ms;
  static bool run = false, br = false;
  if (run != swRunning || br != pomoBreak) run = swRunning, br = pomoBreak, pmoDraw(false);
  else if (swRunning) pmoClock();
}
