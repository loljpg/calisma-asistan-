#pragma once
// Odak (Araçlar): kronometre, Pomodoro ve odak modu. Kronometre telefondaki uygulamayla bulut üzerinden ortaktır;
// biten çalışma eskisi gibi buluta ve SD'deki kalıcı kayda yazılır. YKS'nin planı, soru sayacı ve denemeleri
// yalnız müzik oturumunda (apps/yks.h); kayıtlı verileri kartta ve SD'de durur.
//  - Odak modu: telefondan gelen bildirim afişleri ve oyunlar kapanır; 3 saat sonra kendiliğinden biter.
#include "../os/shell.h"
#include "../core/pomo.h"

static const uint32_t FOCUS_MS = 3UL * 3600UL * 1000UL;
static void focusSet(bool on) {
  focusOn = on;
  focusUntil = millis() + FOCUS_MS;
  sysLog("odak", on ? "odak modu açıldı" : "odak modu kapandı");
}

static String odMmSs(uint32_t s) {
  char b[12];
  snprintf(b, sizeof b, "%u:%02u", (unsigned)(s / 60), (unsigned)(s % 60));
  return b;
}
// Ana ekranın bilgi satırı: "Odak 24:10", "Mola 4:10", "Kronometre 0:12:33"; kronometre durmuşsa boş
static String odakLine() {
  uint32_t ms = swElapsedMs(), s = ms / 1000;
  if (!swRunning && !ms) return "";
  String r;
  if (cfg.pomodoro) {
    PomoAn p = pomoAt(s);
    r = String(p.rest ? "Mola " : "Odak ") + odMmSs(p.left);
  } else {
    r = "Kronometre " + fmtClock(s);
  }
  return swRunning ? r : r + " · durdu";
}

static void odDrawDigits() {
  uint32_t sec = swElapsedMs() / 1000;
  PomoAn p = pomoAt(sec);
  bool pomo = cfg.pomodoro;
  bigText(pomo ? odMmSs(p.left) : fmtClock(sec), 28, 76, SPR_W, 50, swRunning ? (pomo && p.rest ? C_ACC : C_TEXT) : C_TEXT2, C_BG, TC_DATUM);
  fillBg(12, 132, 296, 22);
  if (pomo) {
    progress(12, 134, 296, 2, (int)((p.len - p.left) * 100 / p.len), C_ACC);
    text("Toplam " + fmtClock(sec), 12, 141, F_XS, C_TEXT2, C_BG);
    text(String(p.done) + " tur bitti", 308, 141, F_XS, C_TEXT2, C_BG, TR_DATUM);
  } else if (swDk > 0 && sec) {  // telefondan başlatılan oturumun planlanan süresi
    int pct = (int)(sec * 100 / (uint32_t)(swDk * 60));
    progress(12, 134, 296, 2, pct, C_ACC);
    text("Planlanan " + String(swDk) + " dk", 12, 141, F_XS, C_TEXT2, C_BG);
    text("%" + String(pct), 308, 141, F_XS, C_TEXT2, C_BG, TR_DATUM);
  }
}

static String odLabel() {  // telefondan başlatıldıysa oradaki ad
  if (swDers.length() && swElapsedMs()) return swDers + (swKonu.length() ? " · " + swKonu : String(""));
  if (!cfg.pomodoro) return "Serbest çalışma";
  return pomoAt(swElapsedMs() / 1000).rest ? "Mola" : "Pomodoro";
}

static void odDraw(bool full) {
  if (full) header("Odak");
  fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  bool started = swElapsedMs() > 0;
  tft.fillRect(12, 42, 6, 6, swRunning ? C_ACC : C_TEXT3);
  text(swRunning ? "Çalışıyor" : (started ? "Duraklatıldı" : "Hazır"), 24, 39, F_XS, C_TEXT2, C_BG);
  text(fit(odLabel(), F_MD, 296), 12, 52, F_MD, C_TEXT, C_BG);
  odDrawDigits();
  hline(12, 160, 296);
  text("Pomodoro", 12, 178, F_SM, C_TEXT, C_BG, ML_DATUM);  // 25 dk çalış, 5 dk mola
  toggleSw(104, 168, cfg.pomodoro, C_BG);
  text("Odak modu", 172, 178, F_SM, focusOn ? C_ACC : C_TEXT, C_BG, ML_DATUM);
  toggleSw(272, 168, focusOn, C_BG);
  button(12, 198, 140, 36, swRunning ? "Duraklat" : (started ? "Devam et" : "Başlat"), B_PRIMARY, swRunning ? I_PAUSE : I_PLAY);
  button(160, 198, 72, 36, "Bitir", started ? B_NORMAL : B_DISABLED);
  button(240, 198, 68, 36, "Sıfırla", started ? B_NORMAL : B_DISABLED);
}

static void odTap(int x, int y) {
  bool started = swElapsedMs() > 0;
  if (y >= 160 && y < 194) {
    if (x < 160) {
      setPomodoro(!cfg.pomodoro);
      odDraw(false);
    } else {
      focusSet(!focusOn);
      odDraw(false);
      toast(focusOn ? "Odak modu: bildirimler ve oyunlar 3 saat kapalı" : "Odak modu kapandı");
    }
  } else if (y >= 194) {
    if (x < 156) timerToggleRun();
    else if (x < 236) {
      if (started) finishTimer();
    } else if (started) {
      dialog("Kronometre sıfırlansın mı?", "Geçen süre kaydedilmez.", {"Vazgeç", "Sıfırla"}, [](int c) {
        if (c == 1) timerReset();
      });
    }
  }
}

static void odTick() {
  static uint32_t lastSec = 0;
  static bool lastRest = false;
  uint32_t s = swElapsedMs() / 1000;
  if (s == lastSec) return;
  lastSec = s;
  bool rest = cfg.pomodoro && pomoAt(s).rest;
  if (rest != lastRest && !toastUntil) {  // iş ↔ mola: üstteki ad değişir
    lastRest = rest;
    odDraw(false);
  } else {
    odDrawDigits();
  }
}

static const App APP_ODAK = {"Odak", "Odak", I_TARGET, nullptr, odDraw, odTap, nullptr, nullptr, nullptr, odTick, nullptr, nullptr};
