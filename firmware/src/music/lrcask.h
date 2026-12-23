#pragma once
// Müzik oturumu · sözü olmayan şarkılar için istek (indiren: Araçlar, sys/lyrics.h). Çalan şarkı hemen, kitaplığın
// kalanı arada bir şarkı olarak sorulur; hepsi bitince kitaplık değişene dek bir daha bakılmaz.
#include "../core/lrcjson.h"

static String lrcAskPath(const String& song) {
  char b[12];
  snprintf(b, sizeof b, "/%08x", (unsigned)siKey(song));
  return String(LRC_ASK_DIR) + b;
}
// 0: istek yok, 1: sırada, 2: arandı, bulunamadı
static int lrcAskState(const String& song) {
  if (!sdOk) return 0;
  String a = lrcAskPath(song);
  return SD.exists(a) ? 1 : SD.exists(a + ".yok") ? 2 : 0;
}
static bool lrcHave(const String& song) {
  int dot = song.lastIndexOf('.');
  String stem = song.substring(0, dot);
  return SD.exists(stem + ".lrc") || SD.exists(String(LRC_DIR "/") + baseName(stem) + ".lrc");
}
static void lrcAskWrite(const String& song, const String& artist, const String& title, uint32_t ms) {
  if (!SD.exists("/daxen")) SD.mkdir("/daxen");
  if (!SD.exists(LRC_DIR)) SD.mkdir(LRC_DIR);
  if (!SD.exists(LRC_ASK_DIR)) SD.mkdir(LRC_ASK_DIR);
  File f = SD.open(lrcAskPath(song), FILE_WRITE);
  if (!f) return;
  int dot = song.lastIndexOf('.');
  f.print(baseName(song.substring(0, dot)) + "\n" + artist + "\n" + plShortTitle(title) + "\n" + String(ms) + "\n");
  f.close();
}
// Kitaplık taraması: bir adımda en çok bir şarkının etiketi okunur. true: bitti
static int lrcSweepAt = -1;
static uint32_t lrcLibKey() { return plCount() ? siKey(plPath(0) + plPath(plCount() - 1)) + plCount() * 2654435761u : 0; }
static bool lrcSweepStep() {
  if (lrcSweepAt < 0) {
    Lock l;
    prefs.begin("muzik", true);
    uint32_t k = prefs.getUInt("lrk", 0);
    prefs.end();
    lrcSweepAt = k && k == lrcLibKey() ? plCount() : 0;
  }
  if (lrcSweepAt >= plCount()) return true;
  String p = plPath(lrcSweepAt++);
  if (!lrcHave(p) && !lrcAskState(p)) {
    File f = SD.open(p);
    if (f) {
      String ti, ar;
      PlXing x;
      uint32_t a = plReadId3(f, ti, ar), size = f.size();
      plParseXing(f, a, x);
      f.close();
      uint32_t ms = x.durMs ? x.durMs : x.kbps && size > a ? (uint32_t)((uint64_t)(size - a) * 8 / x.kbps) : 0;
      if (!ti.length()) rfSplit(plTrackName(lrcSweepAt - 1), ti, ar);
      lrcAskWrite(p, ar, ti, ms);
    }
  }
  if (lrcSweepAt < plCount()) return false;
  Lock l;
  prefs.begin("muzik", false);
  prefs.putUInt("lrk", lrcLibKey());
  prefs.end();
  return true;
}
static void lrcSweepTick(uint32_t ms) {
  static uint32_t last = 0;
  static bool over = false;
  uint32_t gap = plPlaying && !scrOff ? 15000 : 3000;  // sahne akarken seyrek
  if (over || !sdOk || !plCount() || ms < 90000 || ms - last < gap) return;
  last = ms;
  over = lrcSweepStep();
}
