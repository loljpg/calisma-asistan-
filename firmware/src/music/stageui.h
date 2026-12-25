#pragma once
// Müzik oturumu · Sahne ekranı: oturumun ana ekranı. Sahne tam ekran çalar; dokununca denetimler gelir.
//   dokun: denetimler · çift dokun: favori · sola/sağa: şarkı · yukarı/aşağı: sahne · sağ kenar: ses
//   plağa basılı tut: iğnenin altında durur, çevirince sarar · başka sahnede basılı tut: sahne listesi
#include "shelf.h"

static const int ST_PY = 28, ST_PH = 100;  // denetimler açıkken sahnenin şeridi
static bool stPanel = true;
static uint8_t stScene = SCN_PLAK;
static bool stAuto = true;  // sahne kendiliğinden değişsin
static bool stTextDirty = true, stPanDirty = true;
static String stFlashTxt;                  // kısa yazı (sahnenin adı)
static uint32_t stFlashAt = 0, stSceneAt = 0, stShownAt = 0;
static uint16_t stCovStage = 0, stCovPanel = 0;
static int stSong = -2;                    // sahnedeki şarkı
static uint32_t stSongAt = 0;
static bool stLrcTried = false;
static int stLrcLine = -2;
static uint32_t stTapAt = 0;               // tek dokunuş, ikincisini bekliyor

enum StZone : uint8_t { SZ_STAGE, SZ_WAVE, SZ_CTRL };
enum StKind : uint8_t { SK_NONE, SK_VOL, SK_DISC, SK_WAVE, SK_DONE };
struct StTouch {
  bool down = false;
  uint8_t zone = SZ_STAGE, kind = SK_NONE;
  int sx = 0, sy = 0, x = 0, y = 0, v0 = 0;
  uint32_t at = 0;
  float ang = 0, scrub = 0;  // plak: parmağın son açısı, sarılan süre (ms)
};
static StTouch stt;

static void stLoad() {
  Lock l;
  prefs.begin("muzik", true);
  stScene = prefs.getUChar("shn", SCN_PLAK) % SCENE_N;
  stAuto = prefs.getBool("sho", true);
  prefs.end();
}
static void stSave() {
  Lock l;
  prefs.begin("muzik", false);
  prefs.putUChar("shn", stScene);
  prefs.putBool("sho", stAuto);
  prefs.end();
}
static void stFlash(const String& s) {
  stFlashTxt = s;
  stFlashAt = millis() | 1;
  stTextDirty = true;
}
static void stSetScene(int k, bool user) {
  stScene = (k + SCENE_N) % SCENE_N;
  svSet(stScene);
  svRegion(stPanel ? ST_PY : 0, stPanel ? ST_PH : SCR_H);
  stSceneAt = millis();
  stLrcLine = -2;
  stTextDirty = true;
  if (user) {
    stAuto = false;
    stFlash(SCENES[stScene].name);
    stSave();
  }
}
static void stNextAuto() {  // kendiliğinden: sıradaki sahne (Gece hariç; Sözler yalnız sözü olan şarkıda)
  int k = stScene;
  for (int i = 0; i < 12; i++) {
    k = esp_random() % SCENE_N;
    if (k != stScene && k != SCN_GECE && (k != SCN_SOZ || lrc)) break;
  }
  stSetScene(k, false);
}

static uint32_t stPos() {  // gösterilen yer (plak çevrilirken hedef)
  int32_t p = (int32_t)plPosMs();
  if (stt.kind == SK_DISC) p += (int32_t)stt.scrub;
  if (stt.kind == SK_WAVE) p = (int32_t)((int64_t)plDurMs * constrain(stt.x - 12, 0, 296) / 296);
  return (uint32_t)constrain(p, (int32_t)0, (int32_t)(plDurMs ? plDurMs : 0x7FFFFFFF));
}

// --- Bağlantı göstergesi: kulaklık simgesinin yanında üç çubuk (plHealth) ---
static uint8_t stHealth = 0;
static const char* const ST_HEALTH[3] = {"bellek az", "kısa kesinti", "ses bekliyor"};
static uint16_t stHealthCol() { return stHealth == 4 ? rgbn(196, 66, 90) : stHealth > 1 ? rgbn(201, 160, 58) : C_TEXT2; }
static void stDrawHealth() {
  fillBg(243, 12, 8, 11);
  int on = stHealth == 0 ? 0 : stHealth == 1 ? 3 : stHealth == 4 ? 1 : 2;
  for (int i = 0; i < on; i++) tft.fillRect(243 + i * 3, 19 - i * 3, 2, 3 + i * 3, stHealthCol());
}

// --- Sahnenin üstündeki yazılar ---
static const uint16_t ST_T2 = rgbn(0xAE, 0xB3, 0xB8);  // canlı zeminde ikincil yazı (C_TEXT2 orada soluk kalır)
static void stTexts() {
  stTextDirty = false;
  bool soz = stScene == SCN_SOZ, gece = stScene == SCN_GECE;
  svTextClear(soz || gece);
  svShadeA = svShadeB = -1;
  int mid = svY0 + svH / 2;
  if (stt.kind == SK_DISC) {  // sararken yalnızca süre
    svShadeA = svY0 + svH - 34, svShadeB = svY0 + svH;
    svText(fmtMs(stPos()), F_LG, 160, svY0 + svH - 32, 200, C_TEXT, 1);
    return;
  }
  if (soz && lrc) {
    int k = lrcAt(plPosMs());
    stLrcLine = k;
    String cur = lrcText(k), nxt = lrcText(k + 1);
    auto ls = wrapText(cur.length() ? cur : String("· · ·"), F_MD, 300, 2);
    int h = ls.size() * 24, y = mid - h / 2 - (stPanel ? 8 : 6);
    for (size_t i = 0; i < ls.size(); i++) {
      if (svText(ls[i], F_MD, 160, y + i * 24, 304, C_TEXT2, 1)) svTx[svTxN - 1].hotCol = C_TEXT;
    }
    if (!stPanel && k > 0) svText(lrcText(k - 1), F_SM, 160, y - 40, 300, C_TEXT2, 1);
    svText(nxt, F_SM, 160, y + h + 16, 300, C_TEXT2, 1);
    if (!stPanel) svText(plTitle, F_XS, 160, 222, 300, C_TEXT2, 1);
    return;
  }
  if (soz && plCur >= 0) {
    svText(plTitle, F_MD, 160, mid - 28, 300, C_TEXT, 1);
    svText(plArtist.length() ? plArtist : plFolder, F_SM, 160, mid - 2, 300, ST_T2, 1);
    svText("Söz için: şarkıyla aynı adda .lrc dosyası", F_XS, 160, mid + 24, 300, C_TEXT2, 1);
    return;
  }
  struct tm t;
  bool tm = localNow(t);
  if (gece) {
    if (tm) svText(fmtHM(t.tm_hour, t.tm_min), F_XL, 160, stPanel ? svY0 + 14 : 58, 240, C_TEXT, 1);
    if (stPanel) return;
    String s = tm ? String(GUN_ADI[t.tm_wday]) + ", " + String(t.tm_mday) + " " + AY_ADI[t.tm_mon] : clkMissingText();
    int days = -1;
    {
      Lock l;
      if (view.valid) days = view.examDays;
    }
    if (swRunning) s = (swDers.length() ? swDers : String("Çalışma")) + " · " + String((unsigned)(swElapsedMs() / 60000)) + " dk";
    else if (days > 0) s += " · YKS'ye " + String(days) + " gün";
    svText(s, F_SM, 160, 128, 300, ST_T2, 1);
    if (plWant) svText(plTitle, F_XS, 160, 222, 280, C_TEXT2, 1);
    return;
  }
  if (stPanel) return;
  if (stFlashAt) svText(stFlashTxt, F_MD, 160, 10, 200, C_TEXT, 1);
  else if (stHealth > 1) svText(ST_HEALTH[stHealth - 2], F_XS, 310, 6, 120, stHealthCol(), 2);
  if (plCur < 0) return;
  svShadeA = 200, svShadeB = 240, svShadeK = 3;
  String ar = plArtist.length() ? plArtist : plFolder;
  int tw = std::min(190, textW(plTitle, F_MD)), aw = ar.length() ? std::min(296 - 14 - tw, textW(ar, F_SM) + 4) : 0;
  svText(plTitle, F_MD, 12, 211, 296 - aw - 8, C_TEXT);
  if (aw) svText(ar, F_SM, 308, 213, aw, ST_T2, 2);
}
static void stLyricsTick() {  // sıradaki satır, soldan sağa boyanan söz
  if (stScene != SCN_SOZ || !lrc || svTxN == 0 || stt.kind == SK_DISC) return;
  uint32_t p = plPosMs();
  p = p > (uint32_t)scDelayMs ? p - scDelayMs : 0;  // ses kulağa sonra ulaşır
  int k = lrcAt(p);
  if (k != stLrcLine) {
    stTexts();
    stLrcLine = k;
  }
  if (k < 0) return;
  int32_t t0 = lrc->at[k] * 100 - lrc->shift, t1 = k + 1 < lrc->n ? lrc->at[k + 1] * 100 - lrc->shift : t0 + 4000;
  int tot = 0, n = 0;
  while (n < svTxN && svTx[n].hotCol) tot += svTx[n++].w;
  float dur = std::min((float)(t1 - t0) * 0.92f, 700.f + tot * 16.f);  // uzun aralarda söz başta boyanıp bekler
  int hot = (int)(tot * constrain(((int32_t)p - t0) / std::max(200.f, dur), 0.f, 1.f));
  for (int i = 0; i < n; i++) {
    svTx[i].hot = (uint16_t)constrain(hot, 0, (int)svTx[i].w);
    hot -= svTx[i].w;
  }
}

// --- Denetimler ---
static const int ST_WY = 176, ST_WH = 24, ST_CY = 221;
static const int ST_CX[5] = {30, 92, 160, 228, 290};
static void stTopBar() {
  btnClear();
  fillBg(0, 0, SCR_W, ST_PY);
  drawIcon(I_APPS, 8, 4, 20, C_TEXT2, C_BG);
  drawIcon(I_LIST, 46, 4, 20, C_TEXT2, C_BG);
  text("Raf", 69, 15, F_XS, C_TEXT2, C_BG, ML_DATUM);
  drawIcon(I_MIXER, 98, 4, 20, fxC.c.any() || fxSet.speed ? svC1 : C_TEXT2, C_BG);
  text("Masa", 121, 15, F_XS, C_TEXT2, C_BG, ML_DATUM);
  drawIcon(I_DISPLAY, 158, 4, 20, C_TEXT2, C_BG);
  text("Sahne", 181, 15, F_XS, C_TEXT2, C_BG, ML_DATUM);
  drawIcon(I_HEADPHONES, 222, 4, 20, plBtConnected() ? svC1 : C_TEXT3, C_BG);
  stDrawHealth();
  drawIcon(I_MORE, 252, 4, 20, plSleepAt || plSleepEnd ? svC1 : C_TEXT2, C_BG);
  text(clockStr(), 314, 15, F_XS, C_TEXT3, C_BG, MR_DATUM);
}
static void stDrawInfo() {  // kapak, ad, sanatçı / durum
  fillBg(0, ST_PY + ST_PH, SCR_W, ST_WY - ST_PY - ST_PH);
  stCovPanel = si.coverGen;
  if (plCur < 0) {
    text(!plCount() ? "SD kartta şarkı yok" : "Bir şarkı seç", 14, 133, F_MD, C_TEXT, C_BG);
    text(!plCount() ? String("MP3'leri SD karttaki Muzik klasörüne koy") : String(plCount()) + " şarkı rafta bekliyor", 14, 155, F_XS,
         C_TEXT2, C_BG);
    return;
  }
  uint8_t* t = siWork();
  siCoverTo(t);
  uint16_t row[40];
  for (int v = 0; v < 40; v++) {
    for (int u = 0; u < 40; u++) row[u] = svCover(t, u * 8 / 5, v * 8 / 5);
    tft.pushImage(10, 132 + v, 40, 1, row);
  }
  bool bad = plErr.length() || !plBtConnected() || (plWant && !plAudio) || plStalled();
  text(fit(plTitle, F_MD, 216), 60, 130, F_MD, C_TEXT, C_BG);
  text(fit(bad ? (plErr.length() ? plErr : plaBtLine()) : plArtist.length() ? plArtist : plFolder, F_XS, 160), 60, 155, F_XS,
       bad ? C_ACC : C_TEXT2, C_BG);
  drawIcon(I_HEART, 288, 130, 22, plIsFav(plCur) ? rgbn(196, 66, 90) : C_TEXT3, C_BG);
}
static void stDrawTimes() {
  fillBg(222, 153, 98, 16);
  if (plCur < 0) return;
  String s = fmtMs(stPos());
  if (plDurMs) s += " / " + fmtMs(plDurMs);
  if (plSleepAt) s = "uyku " + String(plSleepLeftMin()) + " · " + s;
  text(s, 310, 155, F_XS, stt.kind == SK_WAVE ? C_TEXT : C_TEXT3, C_BG, TR_DATUM);
}
static void stDrawWave() {  // şarkının dalgası: çalınan yer renkli; dokununca sarılır
  int e = plDurMs ? (int)((uint64_t)stPos() * 296 / plDurMs) : 0;
  bdPaint(ST_WY, ST_WY + ST_WH, C_BG, [&]() {
    for (int i = 0; i < WV_N; i++) {
      int h = i < si.done ? 2 + si.wave[i] * si.wave[i] / 255 * 20 / 255 : 2, x = 12 + i * 2;
      bdRect(x, ST_WY + (ST_WH - h) / 2, 1, h, x - 12 < e ? svC1 : C_LINE);
      if (x - 12 < e) bdRect(x + 1, ST_WY + (ST_WH - h) / 2, 1, h, svC1, 12);
    }
    if (plDurMs) bdRect(12 + e, ST_WY, 1, ST_WH, C_TEXT);
  });
}
static void stDrawControls() {
  bdPaint(ST_WY + ST_WH, SCR_H, C_BG, [&]() { bdDisc(160, ST_CY - 1, 17, svC1); });
  drawIcon(I_SHUFFLE, ST_CX[0] - 10, ST_CY - 11, 20, plShuffle ? svC1 : C_TEXT3, C_BG);
  drawIcon(I_PREV, ST_CX[1] - 12, ST_CY - 13, 24, C_TEXT, C_BG);
  drawIcon(plWant ? I_PAUSE : I_PLAY, ST_CX[2] - 10 + (plWant ? 0 : 1), ST_CY - 11, 20, C_BG, svC1);
  drawIcon(I_NEXT, ST_CX[3] - 12, ST_CY - 13, 24, C_TEXT, C_BG);
  drawIcon(I_REPEAT, ST_CX[4] - 10, ST_CY - 11, 20, plRepeat ? svC1 : C_TEXT3, C_BG);
  if (plRepeat == 2) text("1", ST_CX[4] + 14, ST_CY - 12, F_XS, svC1, C_BG, TC_DATUM);
}
static void stPanelDraw() {
  stPanDirty = false;
  stTopBar();
  stDrawInfo();
  stDrawTimes();
  stDrawWave();
  stDrawControls();
}
static void stShowPanel(bool on) {
  if (stPanel != on) {
    stPanel = on;
    stShownAt = millis();
  }
  svRegion(on ? ST_PY : 0, on ? ST_PH : SCR_H);
  svBar = !on;
  svMid = false;
  stTextDirty = true;
  if (on) stPanelDraw();
}
static void stSongTick(uint32_t ms);
static void stDraw() {  // baştan
  stSongTick(millis());  // şarkının renkleri hazır olsun
  svSet(stScene);
  svLimit = SCR_H;
  stt = StTouch();
  plSpinTo = 1;
  stTapAt = 0;
  svHeart = svVolA = 0;
  if (!plPlaying) stPanel = true;
  stShowPanel(stPanel);
}

// --- Komutlar ---
static void stHeart() {
  if (plCur < 0) return;
  svHeartOn = plFavToggle(plCur);
  svHeart = 1;
  if (stPanel) stDrawInfo(), stDrawTimes();
}
static void stVolume(int v) {
  plSetVol(v);
  svVolA = 1.4f;
}
static void stControl(int x) {
  if (x < 62) plShuffle = !plShuffle;
  else if (x < 124) plSkip(-1);
  else if (x < 196) plToggle();
  else if (x < 260) plSkip(1);
  else plRepeat = (plRepeat + 1) % 3;
  plSave();
  stDrawControls();
}
static void stSwipe(int dir) {
  if (dir == SW_LEFT) plSkip(1);
  else if (dir == SW_RIGHT) plSkip(-1);
  else stSetScene(stScene + (dir == SW_UP ? 1 : -1), true);
}
static bool stOnDisc(int x, int y) {
  float dx = x - pk.cx, dy = y - svY0 - pk.cy;
  return stScene == SCN_PLAK && plCur >= 0 && dx * dx + dy * dy < pk.R * pk.R;
}
static float stAngle(int x, int y) { return atan2f(y - svY0 - pk.cy, x - pk.cx); }  // saat yönü artı

static bool stRaw(uint8_t ev, int x, int y) {
  if (ev == TE_DOWN) {
    if (y < ST_PY) return false;  // üst çubuk ve üst kenardan kaydırma: kabuk
    stt = StTouch();
    stt.down = true;
    stt.sx = stt.x = x, stt.sy = stt.y = y;
    stt.at = millis();
    stt.v0 = plVol;
    stt.zone = !stPanel || y < ST_PY + ST_PH ? SZ_STAGE : y >= ST_WY - 6 && y < ST_WY + ST_WH + 2 ? SZ_WAVE : SZ_CTRL;
    if (stt.zone == SZ_WAVE && plCur >= 0 && plDurMs) {
      stt.kind = SK_WAVE;
      stDrawWave();
      stDrawTimes();
    }
    return true;
  }
  if (!stt.down) return true;
  stt.x = x, stt.y = y;
  int dx = x - stt.sx, dy = y - stt.sy;
  if (ev == TE_MOVE) {
    if (stt.kind == SK_NONE && stt.zone == SZ_STAGE && stt.sx >= 278 && abs(dy) > 9 && abs(dy) > abs(dx)) stt.kind = SK_VOL;
    if (stt.kind == SK_VOL) stVolume(stt.v0 - dy * 100 / (stPanel ? 90 : 170));
    if (stt.kind == SK_WAVE) {
      stDrawWave();
      stDrawTimes();
    }
    if (stt.kind == SK_DISC) {  // plağı çevirmek sarar: bir tur 12 sn
      float a = stAngle(x, y), d = a - stt.ang;
      if (d > (float)M_PI) d -= 2 * (float)M_PI;
      if (d < -(float)M_PI) d += 2 * (float)M_PI;
      stt.ang = a;
      stt.scrub += d / (2 * (float)M_PI) * 12000;
      pk.ang += d;
      stTextDirty = true;
    }
    return true;
  }
  StTouch t = stt;  // bırakıldı
  uint32_t to = stPos();
  stt.down = false;
  stt.kind = SK_NONE;
  if (t.kind == SK_VOL) {
    svVolA = 1;
    plSave();
  } else if (t.kind == SK_WAVE) {
    if (plDurMs) plSeek((float)to / plDurMs);
    stDrawWave();
    stDrawTimes();
  } else if (t.kind == SK_DISC) {
    plSpinTo = 1;
    if (fabsf(t.scrub) > 1200 && plDurMs) plSeek((float)to / plDurMs);
    stTextDirty = true;
  } else if (t.kind == SK_NONE) {
    if (abs(dx) < 14 && abs(dy) < 14) {
      if (t.zone == SZ_CTRL) {
        if (t.sy >= ST_WY + ST_WH) stControl(t.sx);
        else if (t.sx >= 276 && plCur >= 0) stHeart();
        else if (!plBtConnected() || plCur < 0) plaGo(plCur < 0 && plCount() ? PS_LIB : PS_BT);
        else plaGo(PS_LIB);
      } else if (stTapAt && millis() - stTapAt < 420) {  // çift dokunuş
        stTapAt = 0;
        stHeart();
      } else {
        stTapAt = millis() | 1;
      }
    } else if (abs(dx) > 40 && abs(dx) > abs(dy) * 3 / 2) {
      if (dx > 0 && t.sx < 24) appBack();
      else stSwipe(dx < 0 ? SW_LEFT : SW_RIGHT);
    } else if (abs(dy) > 30 && abs(dy) > abs(dx) * 3 / 2) {
      stSwipe(dy < 0 ? SW_UP : SW_DOWN);
    }
  }
  return true;
}
static void stOptions();
static void stTopTap(int x) {
  if (!stPanel) return stShowPanel(true);
  if (x < 38) appBack();
  else if (x < 94) plaGo(PS_LIB);
  else if (x < 152) plaGo(PS_MIX);
  else if (x < 217) plaGo(PS_SCENES);
  else if (x < 247) plaGo(PS_BT);
  else if (x < 282) stOptions();
}

static void stHoldTick(uint32_t ms) {
  if (!stt.down || stt.kind != SK_NONE || stt.zone != SZ_STAGE || abs(stt.x - stt.sx) + abs(stt.y - stt.sy) > 12) return;
  if (ms - stt.at > 260 && stOnDisc(stt.sx, stt.sy)) {
    stt.kind = SK_DISC;
    stt.ang = stAngle(stt.x, stt.y);
    stt.scrub = 0;
    plSpinTo = 0;  // parmak plağın üstünde: ses pesleşerek durur
    stTextDirty = true;
  } else if (ms - stt.at > 550) {
    stt.kind = SK_DONE;
    plaGo(PS_SCENES);
  }
}

// Ses her şeyden önce: kesinti görülürse sahne yavaşlar (daha az işlem, ekran hattında daha az gürültü),
// 3 dakika sorunsuz geçince bir basamak hızlanır.
static uint8_t stCalm = 0;
static void stCalmTick(uint32_t ms) {
  static uint32_t seen = 0, badAt = 0;
  static uint8_t bad = 0;
  uint32_t n = plHiccups + plGaps + plStalls;  // dakikada bir sıfırlanır
  if (n > seen && plPlaying && ms - stSongAt > 4000) {  // şarkı açılırken olanlar sayılmaz
    bad = ms - badAt < 20000 ? bad + 1 : 1;
    badAt = ms;
    if (bad >= 2 && stCalm < 3) {
      stCalm++;
      bad = 0;
      sysLog("müzik", "ses kesildi: sahne yavaşlatıldı (basamak " + String(stCalm) + ")");
    }
  } else if (stCalm && ms - badAt > 180000) {
    stCalm--;
    badAt = ms;
  }
  seen = n;
}

static bool stSpinning() { return plPlaying || (plStopFx && !plWant && plSpin > 0.03f); }
static void stFeed() {  // sahnenin gördüğü çalar
  sin_.playing = plPlaying;
  sin_.spin = stt.kind == SK_DISC ? plSpin * 0.3f : stSpinning() ? plSpin * SPD_MUL[fxSet.speed] : 0;
  sin_.vol = plVol / 100.f;
  sin_.pos = plDurMs ? std::min(1.f, (float)stPos() / plDurMs) : 0;
  sin_.wave = si.done >= WV_N ? si.wave : nullptr;
  sin_.waveN = WV_N;
}
static void stTick(uint32_t ms) {
  stHoldTick(ms);
  if (stt.kind != SK_DISC && plSpinTo != 1) plSpinTo = 1;  // parmak yoksa fren de yok
  if (plaScr != PS_NOW) return;
  if (stTapAt && ms - stTapAt > 300 && !stt.down) {
    stTapAt = 0;
    stShowPanel(!stPanel);
  }
  if (stPanel && plPlaying && !plErr.length() && !toastUntil && !stt.down && ms - lastInteract > 7000 && ms - stShownAt > 7000) stShowPanel(false);
  if (!stPanel && (plErr.length() || (!plWant && ms - lastInteract > 2500 && stScene != SCN_GECE))) stShowPanel(true);
  if (stFlashAt && ms - stFlashAt > 1500) stFlashAt = 0, stTextDirty = true;
  static uint32_t beats = 0;  // sahne tam vuruşta değişir (kare hızından bağımsız)
  bool hit = sig.beats != beats;
  beats = sig.beats;
  if (stAuto && plPlaying && !stt.down && ms - stSceneAt > 45000 && (hit || ms - stSceneAt > 60000)) stNextAuto();
  uint8_t hp = plHealth();
  if (hp != stHealth) {
    stHealth = hp;
    if (stPanel && !toastUntil) stDrawHealth();
    else stTextDirty = true;
  }
  static int lastMin = -1;
  struct tm t;
  int mn = localNow(t) ? t.tm_hour * 60 + t.tm_min : -1;
  if (mn != lastMin) {
    lastMin = mn;
    stTextDirty = true;
    if (stPanel && !toastUntil) stTopBar();
  }
  if (stPanel && !toastUntil) {
    static uint32_t prog = 0;
    if (stPanDirty) stPanelDraw();
    else if (stCovPanel != si.coverGen) stPanelDraw();
    else if (ms - prog > (si.done < WV_N ? 250 : 500) && stt.kind != SK_WAVE) {
      prog = ms;
      stDrawTimes();
      stDrawWave();
    }
  }
  if (stTextDirty && !svMid) stTexts();
  stLyricsTick();
  svLimit = toastUntil ? toastY : SCR_H;
  stFeed();
  if (!svMid && stScene == SCN_PLAK && (svFresh || stCovStage != si.coverGen) && millis() - svStart >= svGapMs) {
    stCovStage = si.coverGen;
    siCoverTo(svMem);
  }
  bool idle = !stSpinning() && stt.kind == SK_NONE && svHeart <= 0 && svVolA < 0.02f;
  static const uint16_t GAP[4] = {33, 66, 125, 250};
  svGapMs = idle && ms - lastInteract > 60000 ? 200 : GAP[stCalm];  // uzun süre duruyorsa ağır çekim: kart dinlensin
  svRun(13000, plPlaying && plAudio);
}

// Çalan şarkı değişti mi; dalga, kapak ve sözler (hangi ekranda olunursa olunsun)
static void stSongTick(uint32_t ms) {
  if (plCur != stSong) {
    stSong = plCur;
    stSongAt = ms;
    stLrcTried = false;
    lrc.reset();
    stLrcLine = -2;
    scReset();
    if (plCur >= 0) siOpen(plCur, plPath(plCur), plCueStart, plCueSize);
    else si.idx = -2;
    stTextDirty = stPanDirty = true;
    if (stAuto && plPlaying && ms - stSceneAt > 20000) stNextAuto();
  }
  if (plCur < 0 || svMid) return;
  if (!stLrcTried && ms - stSongAt > 350) {
    stLrcTried = true;
    if (lrcLoad(plPath(plCur))) {
      stTextDirty = true;
      if (stAuto && plPlaying) stSetScene(SCN_SOZ, false);
    }
  }
  static uint32_t last = 0;
  uint32_t wait = si.stage == 0 ? 120 : 1200;  // önce çaların ön belleği dolsun
  if (si.stage < 4 && ms - stSongAt > wait && ms - last > 60) {
    last = ms;
    siTick(plPath(plCur));
  }
}

// ============================================================================
// Sahne listesi: dokuz sahnenin o anki sesle çizilmiş küçük resimleri
// ============================================================================
static void scnDraw() {
  btnClear();
  fillBg(0, 0, SCR_W, SCR_H);
  drawIcon(I_BACK, 4, 5, 20, C_TEXT, C_BG);
  text("Sahne", 30, 15, F_MD, C_TEXT, C_BG, ML_DATUM);
  text("Kendiliğinden değişsin", 270, 15, F_XS, C_TEXT2, C_BG, MR_DATUM);
  toggleSw(278, 5, stAuto, C_BG);
  float dt = svDt;
  svDt = 0.033f;
  svRegion(0, 3 * 56);
  for (int k = 0; k < SCENE_N; k++) {
    int x0 = 1 + (k % 3) * 107, y0 = 30 + (k / 3) * 70;
    if (k == SCN_PLAK) siCoverTo(svMem);
    SCENES[k].frame(true);
    for (int i = 0; i < 3; i++) SCENES[k].frame(false);
    wpRow = -9;
    for (int r = 0; r < 56; r++) {
      SCENES[k].line(r * 3, svBuf[0]);
      for (int i = 0; i < 104; i++) svBuf[1][i] = svBuf[0][4 + i * 3];
      tft.pushImage(x0 + 1, y0 + r, 104, 1, svBuf[1]);
    }
    bool on = !stAuto && k == stScene;
    text(SCENES[k].name, x0 + 53, y0 + 57, F_XS, on ? C_ACC : C_TEXT2, C_BG, TC_DATUM);
    if (on) tft.drawRect(x0, y0 - 1, 106, 58, C_ACC);
  }
  svDt = dt;
}
static void scnTap(int x, int y) {
  if (y < 30) {
    if (x >= 130) {
      stAuto = !stAuto;
      stSave();
      scnDraw();
    }
    return;
  }
  stScene = constrain((y - 30) / 70, 0, 2) * 3 + constrain(x / 107, 0, 2);
  stAuto = false;
  stSceneAt = millis();
  stSave();
  stPanel = !plPlaying;
  stShownAt = millis();
  plaGo(PS_NOW);
}

// ============================================================================
// Hareketler (ilk açılışta bir kez, sonra seçeneklerden)
// ============================================================================
static void hlpDraw() {
  static const char* const G[][2] = {{"Dokun", "denetimler"},
                                     {"Çift dokun", "favorilere ekle"},
                                     {"Sola · sağa kaydır", "sonraki · önceki şarkı"},
                                     {"Yukarı · aşağı kaydır", "başka sahne"},
                                     {"Sağ kenarda kaydır", "ses"},
                                     {"Plağa basılı tut", "durdur; çevirince sarar"},
                                     {"Başka sahnede basılı tut", "sahne listesi"}};
  btnClear();
  fillBg(0, 0, SCR_W, SCR_H);
  text("Bu ekran bir sahne", 160, 10, F_MD, C_TEXT, C_BG, TC_DATUM);
  for (int i = 0; i < 7; i++) {
    int y = 38 + i * 23;
    text(G[i][0], 14, y, F_SM, C_TEXT, C_BG);
    text(G[i][1], 306, y + 2, F_XS, C_TEXT2, C_BG, TR_DATUM);
    hline(14, y + 20, 292, C_SURF);
  }
  button(90, 203, 140, 32, "Tamam", B_PRIMARY);
}

static void stSleepMenu() {
  int cur = plSleepEnd ? 5 : 0;
  menu(plSleepAt ? "Uyku · " + String(plSleepLeftMin()) + " dk kaldı" : String("Uyku zamanlayıcısı"),
       {"Kapalı", "15 dk", "30 dk", "45 dk", "60 dk", "Şarkı bitince"}, [](int c) {
         static const int M[] = {0, 15, 30, 45, 60, -1};
         if (c < 0 || c > 5) return;
         plSleepSet(M[c]);
         toast(c == 0 ? String("Uyku zamanlayıcısı kapalı") : c == 5 ? String("Bu şarkı bitince duracak") : String(M[c]) + " dk sonra duracak");
       }, cur);
}
static void stDelayMenu() {  // kulaklık sesi geç çalar; sahne o kadar bekler
  menu("Görüntü sesten önde ise artır", {"0 ms", "100 ms", "200 ms", "300 ms", "400 ms", "500 ms"}, [](int c) {
    if (c < 0 || c > 5) return;
    scDelayMs = c * 100;
    mixSave();
  }, scDelayMs / 100);
}
static void stOptions() {
  std::vector<String> o = {plSleepAt ? "Uyku · " + String(plSleepLeftMin()) + " dk" : plSleepEnd ? String("Uyku · şarkı bitince") : String("Uyku zamanlayıcısı"),
                           String("Bağlanınca çal · ") + (plAutoPlay ? "açık" : "kapalı"),
                           String("Odakta çal · ") + (plFocusPlay ? "açık" : "kapalı"),
                           String("Plak gibi dur · ") + (plStopFx ? "açık" : "kapalı"),
                           "Gecikme · " + String(scDelayMs) + " ms", String("Dokunma hareketleri")};
  menu("Seçenekler", o, [](int c) {
    if (c == 0) return stSleepMenu();
    if (c == 1) {
      plAutoPlay = !plAutoPlay;
      toast(plAutoPlay ? "Kulaklık bağlanınca kaldığın yerden çalar" : "Bağlanınca çalma kapalı");
    } else if (c == 2) {
      plFocusPlay = !plFocusPlay;
      toast(plFocusPlay ? "YKS odak modu başlayınca çalar, bitince durur" : "Odak modunda çalma kapalı");
    } else if (c == 3) {
      plStopFx = !plStopFx;
      mixSave();
      toast(plStopFx ? "Duraklatınca plak gibi yavaşlayarak durur" : "Duraklatınca hemen susar");
    } else if (c == 4) {
      return stDelayMenu();
    } else if (c == 5) {
      return plaGo(PS_HELP);
    }
    if (c >= 0) plSave();
  });
}
