#pragma once
// Haftalık dinleme ve çalışma (music/muopt.h ekranı çizer). Müzik oturumunda geçen süre sayılır: çalan müzik,
// odak sesi, çalışma sayacı (molasız), biten pomodorolar. Son 14 gün NVS'te 224 bayt durur. Dinlenen
// şarkılar SD'de bir günlüğe yazılır (gün, yol); "en çok dinlenenler" oradan sayılır (bellek: sahnenin
// çizim tamponu, ek yer ayrılmaz).
#define WK_LOG "/daxen/muzik-gunluk.tsv"
#include "wkdays.h"

static void wkLoad() {
  wkLoadDays();
  // Günlük büyüdüyse son yarısı kalır (açılışta, Bluetooth'tan önce)
  if (!sdOk) return;
  File f = SD.open(WK_LOG, FILE_READ);
  if (!f) return;
  uint32_t n = f.size();
  if (n > 128 * 1024UL) {
    File o = SD.open(WK_LOG ".yeni", FILE_WRITE);
    if (o) {
      uint8_t b[512];
      f.seek(n - 64 * 1024UL);
      while (f.available() && f.read() != '\n') {
      }
      int k;
      while ((k = f.read(b, sizeof b)) > 0) o.write(b, k);
      o.close();
      f.close();
      SD.remove(WK_LOG);
      SD.rename(WK_LOG ".yeni", WK_LOG);
      return;
    }
  }
  f.close();
}
static void wkLogSong(uint16_t day, int track) {
  if (!sdOk) return;
  String p = plPath(track);
  File f = SD.open(WK_LOG, FILE_APPEND);
  if (!f) return;
  f.print(String(day) + "\t" + p + "\n");
  f.close();
}
static void wkTick(uint32_t ms) {  // saniyede bir işler
  static uint32_t last = 0, songSec = 0, pos = 0;
  static int song = -1, pomo = 0;
  static bool logged = false;
  if (ms - last < 1000) return;
  uint32_t dt = last ? std::min<uint32_t>((ms - last) / 1000, 5) : 1;
  last = ms;
  uint16_t day = wkToday();
  if (!day) return;
  bool music = plPlaying && plAudio, amb = syMode == SY_NOISE && plAudio, work = swRunning && !pomoBreak;
  if (pomoCount > pomo && swRunning && pomoBreak) wkSlot(day).pomo++, wkDirty = true;
  pomo = pomoCount;
  if (music) {
    uint32_t p = plPosMs();
    if (plCur != song || p + 5000 < pos) song = plCur, songSec = 0, logged = false;
    pos = p;
    songSec += dt;
    if (!logged && songSec >= 45) {
      logged = true;
      wkSlot(day).songs++;
      wkLogSong(day, plCur);
    }
  }
  if (music || amb || work) {
    WkDay& d = wkSlot(day);
    if (music) d.listen += dt;
    static uint32_t ambSec = 0;
    if (amb && (ambSec += dt) >= 4) d.amb += ambSec / 4, ambSec %= 4;
    if (work) d.work += dt;
    wkDirty = true;
  }
  if (wkDirty && ms - wkSavedAt > 180000) wkSave();
}

struct WkTop {
  String path;
  int n = 0;
};
// [a, b] günlerinin en çok dinlenenleri. Tablo: yolun özeti, günlükteki yeri (20 bit) ve sayısı (12 bit).
static int wkTop(uint16_t a, uint16_t b, WkTop* out, int want, void* mem, size_t memLen) {
  struct Row {
    uint32_t h, at;
  };
  Row* t = (Row*)mem;
  int cap = (int)(memLen / sizeof(Row)), n = 0, got = 0;
  File f = SD.open(WK_LOG, FILE_READ);
  if (!f) return 0;
  uint8_t buf[256];
  uint32_t pos = 0, line = 0, day = 0, h = 2166136261u;
  bool inPath = false;
  int k;
  while ((k = f.read(buf, sizeof buf)) > 0)
    for (int i = 0; i < k; i++, pos++) {
      uint8_t c = buf[i];
      if (c == '\n') {
        if (inPath && day >= a && day <= b) {
          int j = 0;
          while (j < n && t[j].h != h) j++;
          if (j == n && n < cap) t[n].h = h, t[n++].at = (line & 0xFFFFF) << 12;
          if (j < n && (t[j].at & 0xFFF) < 0xFFF) t[j].at++;
        }
        day = 0, inPath = false, h = 2166136261u;
      } else if (inPath) {
        h = (h ^ c) * 16777619u;
      } else if (c == '\t') {
        inPath = true, line = pos + 1;
      } else if (c >= '0' && c <= '9') {
        day = day * 10 + (c - '0');
      }
    }
  while (got < want) {
    int best = -1;
    for (int j = 0; j < n; j++)
      if ((t[j].at & 0xFFF) && (best < 0 || (t[j].at & 0xFFF) > (t[best].at & 0xFFF))) best = j;
    if (best < 0) break;
    f.seek(t[best].at >> 12);
    out[got].path = f.readStringUntil('\n');
    out[got++].n = t[best].at & 0xFFF;
    t[best].at &= ~0xFFFu;
  }
  f.close();
  return got;
}
