#pragma once
// Telefondan müzik · ekranlar. Çalan ekran müzik oturumunun sahneleriyle aynıdır (music/scenes.h); listeler, kulaklık
// ve pomodoro titremesin diye sekizer satırlık şeritlerle kurulur (music/band.h).
//   Çalan: dokun denetimler · sola/sağa şarkı · yukarı/aşağı sahne · sağ kenar ses · çift dokun duraklat
#include "../music/band.h"
#include "../music/cover.h"
#include "../music/wkdays.h"
#include "../ui/keyboard.h"
#include "bt.h"

static bool akWifiUp();       // net.h
static String akWifiLine();   // "Wi-Fi'ye bağlanıyor: EvAgi"
static void akLeave(uint8_t to);  // akis_main.cpp: 0 Araçlar, 1 Müzik
static void akBright();
static String akDiagLine(int i);  // tanı satırları

enum AkScr : uint8_t { AS_PLAY, AS_LIST, AS_MORE, AS_BT, AS_POMO, AS_SCENES, AS_DIAG };
static uint8_t akScr = AS_PLAY;
static bool akDirty = true;       // ekran baştan
static bool akSoft = false;       // yalnız içerik
static uint32_t akTouchAt = 0;
static bool akEat = false;        // ekran değişti: basılı olan parmak kalkana dek sayılmaz

static void akGo(uint8_t s) {
  akScr = s;
  akDirty = akEat = true;
  svMid = false;
}

// ============================================================================
// Kısa bildirim ve soru kutusu
// ============================================================================
static String akToastS;
static uint32_t akToastUntil = 0;
static const int AK_TY = 204;
static void akToast(const String& s) {
  akToastS = s;
  akToastUntil = millis() + 2200;
  tft.fillRect(0, AK_TY, SCR_W, 36, C_BG);
  panel(10, AK_TY + 2, 300, 32, C_SURF, C_LINE);
  text(fit(s, F_SM, 284), 160, AK_TY + 19, F_SM, C_TEXT, C_SURF, MC_DATUM);
}
struct AkDlg {
  bool on = false;
  String title, body, b[3];
  int n = 0;
  std::function<void(int)> cb;
};
static AkDlg akDlg;
static void akDlgDraw() {
  btnClear();
  panel(14, 34, 292, 172, C_SURF, C_LINE);
  text(fit(akDlg.title, F_MD, 268), 160, 46, F_MD, C_TEXT, C_SURF, TC_DATUM);
  auto ls = wrapText(akDlg.body, F_SM, 268, 4);
  for (size_t i = 0; i < ls.size(); i++) text(ls[i], 160, 74 + i * 19, F_SM, C_TEXT2, C_SURF, TC_DATUM);
  int w = (276 - 8 * (akDlg.n - 1)) / akDlg.n;
  for (int i = 0; i < akDlg.n; i++) button(22 + i * (w + 8), 162, w, 34, akDlg.b[i], i == akDlg.n - 1 ? B_PRIMARY : B_NORMAL, I_NONE, C_SURF);
}
static void akAsk(const String& title, const String& body, std::initializer_list<const char*> bs, std::function<void(int)> cb) {
  akDlg.on = true;
  akDlg.title = title, akDlg.body = body, akDlg.cb = cb, akDlg.n = 0;
  for (auto b : bs)
    if (akDlg.n < 3) akDlg.b[akDlg.n++] = b;
  svMid = false;
  akEat = true;
  akDlgDraw();
}
static void akDlgTap(int x, int y) {
  if (y < 156 || y > 202 || x < 14 || x > 306) return;
  int i = constrain((x - 18) * akDlg.n / 284, 0, akDlg.n - 1);
  akDlg.on = false;
  akDirty = true;
  auto cb = akDlg.cb;
  akDlg.cb = nullptr;
  if (cb) cb(i);
}

// ============================================================================
// Komutlar
// ============================================================================
static uint32_t akAutoAt = 0;  // kulaklık kopunca durdu: dönerse sürsün
static AkMeta akM;             // ekrandaki şarkı (akL.meta'nın kopyası)
static void akPlay(bool on) {
  akWant = on;
  akAutoAt = 0;
  akCmdPush(on ? AO_PLAY : AO_PAUSE);
}
static void akSkip(int d) {
  akWant = true;
  akCmdPush(d > 0 ? AO_NEXT : AO_PREV);
}
static void akVolSet(int v) { akVol = constrain(v, 0, 100); }
static void akVolSave() {
  prefs.begin("muzik", false);
  if (prefs.getInt("ses", -1) != akVol) prefs.putInt("ses", akVol);
  prefs.end();
}
static uint32_t akPos() { return akRing.open && akSoundAt && akRing.gen == akM.gen ? akRing.posMs : akM.posMs; }
static bool akPhone() { return akLinked(millis()); }
// Neden ses yok (öncelik sırasıyla); boşsa sorun yok
static String akTrouble() {
  if (!akWifiUp()) return akWifiLine();
  if (!akL.key) return "Telefonda Müzik Köprüsü'nü aç";
  if (!akPhone()) return String(akL.seenAt ? "Telefon koptu: " : "Telefon bekleniyor: ") + (akL.phone[0] ? akL.phone : "uygulamayı aç");
  if (!akConn()) return akTarget[0] ? String("Kulaklık bekleniyor: ") + akTarget : String("Kulaklık seçilmedi");
  if (akM.note[0]) return akM.note;
  if (akWant && akM.title[0] && (akM.flags & 1) && !akSounding() && akRing.filling) return "Ses doluyor…";
  return "";
}

// ============================================================================
// Pomodoro: çalışma ve mola için ayrılmış iki kaynak; geçişte ses kısılır, yenisi yavaşça açılır
// ============================================================================
static const uint8_t PO_DK[4][2] = {{25, 5}, {50, 10}, {45, 15}, {15, 3}};
struct AkPomo {
  uint8_t set = 0, ph = 0;   // ph: 0 kapalı, 1 çalışma, 2 mola
  bool run = false, hushed = false;
  uint32_t end = 0, left = 0;  // run: bitiş anı; değilse kalan
  int done = 0;
  String name[2];
  uint8_t sw = 0;            // geçiş: 1 kısılıyor, 2 yeni kaynak bekleniyor, 3 açılıyor
  uint32_t swAt = 0;
};
static AkPomo po;
static void poLoad() {
  prefs.begin("akis", true);
  po.set = prefs.getUChar("pdk", 0) % 4;
  po.name[0] = prefs.getString("pt0", ""), po.name[1] = prefs.getString("pt1", "");
  prefs.end();
}
static uint32_t poLen(int ph) { return PO_DK[po.set][ph == 2] * 60000UL; }
static uint32_t poLeft() {
  if (!po.ph) return poLen(1);
  if (!po.run) return po.left;
  int32_t l = (int32_t)(po.end - millis());
  return l > 0 ? l : 0;
}
static void poStop() {
  po.ph = 0, po.run = false, po.sw = 0;
  akFade = 256;
}
static void poToggle() {
  uint32_t ms = millis();
  if (!po.ph) {
    po.ph = 1, po.run = true, po.end = ms + poLen(1), po.done = 0;
    po.hushed = false;
    if (po.name[0].length()) po.sw = 1, po.swAt = ms;
  } else if (po.run) po.left = poLeft(), po.run = false;
  else po.end = ms + po.left, po.run = true;
}
static void poNext() {  // bölüm bitti ya da atlandı
  if (!po.ph) return;
  uint32_t ms = millis();
  po.ph = 3 - po.ph;
  po.run = true;
  po.end = ms + poLen(po.ph);
  po.sw = 1, po.swAt = ms;
}
static void poTick(uint32_t ms) {
  if (po.ph && po.run && (int32_t)(po.end - ms) <= 0) {
    if (po.ph == 1) {
      po.done++;
      if (uint16_t d = wkToday()) wkSlot(d).pomo++, wkDirty = true;
    }
    poNext();
    akToast(po.ph == 2 ? "Mola: " + String(PO_DK[po.set][1]) + " dk" : String("Çalışma başladı"));
  }
  uint32_t t = ms - po.swAt;
  if (po.sw == 1) {
    uint32_t len = akSounding() ? 5000 : 0;
    akFade = t >= len ? 0 : (int32_t)((len - t) * 256 / len);
    if (t < len) return;
    int w = po.ph == 2;
    if (po.name[w].length()) {
      akWant = true;
      akCmd2(AO_GO, w, 0);
      po.hushed = false;
    } else if (w && akWant) {  // mola için bir şey ayrılmamış: sessizlik
      akPlay(false);
      po.hushed = true;
    } else if (!w && po.hushed) {
      akPlay(true);
      po.hushed = false;
    }
    po.sw = 2, po.swAt = ms;
  } else if (po.sw == 2) {
    if (t > 6000 || (t > 700 && akSounding() && !akRing.filling)) po.sw = 3, po.swAt = ms;
  } else if (po.sw == 3) {
    akFade = t >= 3000 ? 256 : (int32_t)(t * 256 / 3000);
    if (t >= 3000) po.sw = 0;
  }
}
// Uyku zamanlayıcısı: son 30 saniyede kısılır, durur
static uint32_t akSleepAt = 0;
static void akSleepTick(uint32_t ms) {
  if (!akSleepAt) return;
  int32_t l = (int32_t)(akSleepAt - ms);
  if (l <= 0) {
    akSleepAt = 0;
    akPlay(false);
    akFade = 256;
  } else if (l < 30000 && !po.sw) akFade = l * 256 / 30000;
}

// ============================================================================
// Çalan ekran
// ============================================================================
static const int PY = 28, PH = 100, PWY = 176, PWH = 20, PCY = 219;  // sahne şeridi, ilerleme, düğmeler
static bool plPanel = true;
static uint8_t plScene = SCN_PLAK;
static bool plAuto = true, plText = true;
static uint32_t plSceneAt = 0, plShownAt = 0, plFlashAt = 0, plTapAt = 0;
static String plFlashS, plInfoLine;
static uint16_t plMeta = 0xFFFF, plCov = 0xFFFF, plCovStage = 0xFFFF;
static int plLine = -2;
static const uint16_t PL_T2 = rgbn(0xAE, 0xB3, 0xB8);
struct PlTouch {
  bool down = false;
  uint8_t zone = 0, kind = 0;  // zone 0 sahne, 1 ilerleme, 2 düğmeler; kind 1 ses, 2 sarma, 3 bitti
  int sx = 0, sy = 0, x = 0, y = 0, v0 = 0;
  uint32_t at = 0;
};
static PlTouch pt;

static void plLoadScene() {
  prefs.begin("muzik", true);
  plScene = prefs.getUChar("shn", SCN_PLAK) % SCENE_N;
  plAuto = prefs.getBool("sho", true);
  prefs.end();
}
static void plSaveScene() {
  prefs.begin("muzik", false);
  prefs.putUChar("shn", plScene);
  prefs.putBool("sho", plAuto);
  prefs.end();
}
static void plFlash(const String& s) { plFlashS = s, plFlashAt = millis() | 1, plText = true; }
static void plSetScene(int k, bool user) {
  plScene = (k + SCENE_N) % SCENE_N;
  svSet(plScene);
  plSceneAt = millis();
  plCovStage = 0xFFFF;
  plLine = -2;
  plText = true;
  if (user) {
    plAuto = false;
    plFlash(SCENES[plScene].name);
    plSaveScene();
  }
}
static bool akHasLyr() { return akL.lyr.total && akL.lyr.gen == akM.gen; }
static void plNextAuto() {
  int k = plScene;
  for (int i = 0; i < 12; i++) {
    k = esp_random() % SCENE_N;
    if (k != plScene && k != SCN_GECE && (k != SCN_SOZ || akHasLyr())) break;
  }
  plSetScene(k, false);
}
static String akLyrText(int i) {  // kilit çağıranda
  const uint8_t* p = akL.lyr.at(i);
  if (!p) return "";
  char b[172];
  int n = std::min<int>(p[4], sizeof b - 1);
  memcpy(b, p + 5, n);
  b[n] = 0;
  return String(b);
}
static uint32_t akHeardMs() {  // kulağa gelen yer (kulaklığın gecikmesi düşülmüş)
  uint32_t p = akPos();
  return p > (uint32_t)scDelayMs ? p - scDelayMs : 0;
}
static uint32_t plShownPos() {
  return pt.kind == 2 && akM.durMs ? (uint32_t)((int64_t)akM.durMs * constrain(pt.x - 12, 0, 296) / 296) : akPos();
}
static void plTexts() {
  plText = false;
  bool soz = plScene == SCN_SOZ, gece = plScene == SCN_GECE;
  svTextClear(soz || gece);
  svShadeA = svShadeB = -1;
  int mid = svY0 + svH / 2;
  if (soz && akHasLyr()) {
    String prev, cur, nxt;
    {
      AkNetLock l;
      int k = akL.lyr.find(akHeardMs());
      plLine = k + akL.lyr.first;
      prev = akLyrText(k - 1), cur = akLyrText(k), nxt = akLyrText(k + 1);
    }
    auto ls = wrapText(cur.length() ? cur : String("· · ·"), F_MD, 300, 2);
    int h = ls.size() * 24, y = mid - h / 2 - (plPanel ? 8 : 6);
    for (size_t i = 0; i < ls.size(); i++)
      if (svText(ls[i], F_MD, 160, y + i * 24, 304, C_TEXT2, 1)) svTx[svTxN - 1].hotCol = C_TEXT;
    if (!plPanel) svText(prev, F_SM, 160, y - 40, 300, C_TEXT2, 1);
    svText(nxt, F_SM, 160, y + h + 16, 300, C_TEXT2, 1);
    if (!plPanel) svText(akM.title, F_XS, 160, 222, 300, C_TEXT2, 1);
    return;
  }
  if (soz && akM.title[0]) {
    svText(akM.title, F_MD, 160, mid - 28, 300, C_TEXT, 1);
    svText(akM.artist, F_SM, 160, mid - 2, 300, PL_T2, 1);
    svText(akM.flags & 4 ? "Canlı yayında söz yok" : akL.lyr.gen == akM.gen && akL.lyr.ver ? "Zamanlı sözü bulunamadı" : "Söz aranıyor…", F_XS, 160, mid + 24, 300,
           C_TEXT2, 1);
    return;
  }
  struct tm t;
  bool tm = localNow(t);
  if (gece) {
    if (tm) svText(fmtHM(t.tm_hour, t.tm_min), F_XL, 160, plPanel ? svY0 + 14 : 58, 240, C_TEXT, 1);
    if (plPanel) return;
    String s = tm ? String(GUN_ADI[t.tm_wday]) + ", " + String(t.tm_mday) + " " + AY_ADI[t.tm_mon] : String("Saat bekleniyor");
    if (po.ph) s = String(po.ph == 1 ? "Çalışma" : "Mola") + " · " + String((unsigned)(poLeft() / 60000 + 1)) + " dk kaldı";
    svText(s, F_SM, 160, 128, 300, PL_T2, 1);
    if (akWant) svText(akM.title, F_XS, 160, 222, 280, C_TEXT2, 1);
    return;
  }
  if (plPanel) return;
  if (plFlashAt) svText(plFlashS, F_MD, 160, 10, 200, C_TEXT, 1);
  if (!akM.title[0]) return;
  svShadeA = 200, svShadeB = 240, svShadeK = 3;
  String ti = akM.title, ar = akM.artist;
  int tw = std::min(190, textW(ti, F_MD)), aw = ar.length() ? std::min(296 - 14 - tw, textW(ar, F_SM) + 4) : 0;
  svText(ti, F_MD, 12, 211, 296 - aw - 8, C_TEXT);
  if (aw) svText(ar, F_SM, 308, 213, aw, PL_T2, 2);
}
static void plLyricsTick() {
  if (plScene != SCN_SOZ || !akHasLyr() || !svTxN) return;
  uint32_t p = akHeardMs(), t0, t1;
  {
    AkNetLock l;
    int k = akL.lyr.find(p);
    if (k + akL.lyr.first != plLine) {
      plText = true;
      return;
    }
    if (k < 0) return;
    t0 = akL.lyr.ms(k), t1 = k + 1 < akL.lyr.n ? akL.lyr.ms(k + 1) : t0 + 4000;
  }
  int tot = 0, n = 0;
  while (n < svTxN && svTx[n].hotCol) tot += svTx[n++].w;
  float dur = std::min((float)(t1 - t0) * 0.92f, 700.f + tot * 16.f);
  int hot = (int)(tot * constrain(((int32_t)(p - t0)) / std::max(200.f, dur), 0.f, 1.f));
  for (int i = 0; i < n; i++) {
    svTx[i].hot = (uint16_t)constrain(hot, 0, (int)svTx[i].w);
    hot -= svTx[i].w;
  }
}

static const int PCX[5] = {30, 92, 160, 228, 290};
static void plTopBar() {
  btnClear();
  fillBg(0, 0, SCR_W, PY);
  drawIcon(I_HOME, 8, 4, 20, C_TEXT2, C_BG);
  drawIcon(I_SEARCH, 46, 4, 20, C_TEXT2, C_BG);
  text("Ara", 69, 15, F_XS, C_TEXT2, C_BG, ML_DATUM);
  drawIcon(I_LIST, 98, 4, 20, C_TEXT2, C_BG);
  text("Radyo", 121, 15, F_XS, C_TEXT2, C_BG, ML_DATUM);
  drawIcon(I_STOPWATCH, 164, 4, 20, po.ph ? svC1 : C_TEXT2, C_BG);
  if (po.ph) text(String((unsigned)((poLeft() + 59999) / 60000)) + "'", 187, 15, F_XS, svC1, C_BG, ML_DATUM);
  drawIcon(I_HEADPHONES, 216, 4, 20, akConn() ? svC1 : C_TEXT3, C_BG);
  drawIcon(I_MORE, 248, 4, 20, akSleepAt ? svC1 : C_TEXT2, C_BG);
  text(clockStr(), 314, 15, F_XS, C_TEXT3, C_BG, MR_DATUM);
}
static void plInfo() {
  fillBg(0, PY + PH, SCR_W, PWY - PY - PH);
  plInfoLine = akTrouble();
  bool bad = plInfoLine.length();
  if (!akM.title[0]) {
    text(bad ? "Telefondan müzik" : "Bir şarkı ara ya da telefonda çal", 14, 133, F_MD, C_TEXT, C_BG);
    text(fit(bad ? plInfoLine : String("Ses Wi-Fi'den karta, karttan kulaklığa gider"), F_XS, 292), 14, 155, F_XS, bad ? C_ACC : C_TEXT2, C_BG);
    return;
  }
  uint8_t* cv = siWork();
  memcpy(cv, akCover, AK_COV);
  uint16_t row[40];
  for (int v = 0; v < 40; v++) {
    for (int u = 0; u < 40; u++) row[u] = svCover(cv, u * 8 / 5, v * 8 / 5);
    tft.pushImage(10, 132 + v, 40, 1, row);
  }
  text(fit(akM.title, F_MD, 250), 60, 130, F_MD, C_TEXT, C_BG);
  String s = bad ? plInfoLine : String(akM.artist[0] ? akM.artist : akM.app);
  text(fit(s, F_XS, bad ? 250 : 164), 60, 155, F_XS, bad ? C_ACC : C_TEXT2, C_BG);
}
static void plTimes() {
  if (!akM.title[0] || plInfoLine.length()) return;  // sorun yazısı bütün satırı alır
  fillBg(226, 153, 94, 16);
  String s = akM.flags & 4 ? String(akSounding() ? "CANLI" : "") : fmtMs(plShownPos());
  if (akM.durMs && !(akM.flags & 4)) s += " / " + fmtMs(akM.durMs);
  text(s, 310, 155, F_XS, pt.kind == 2 ? C_TEXT : C_TEXT3, C_BG, TR_DATUM);
}
static void plBar() {
  int e = akM.durMs ? (int)std::min<uint64_t>(296, (uint64_t)plShownPos() * 296 / akM.durMs) : 0;
  bdPaint(PWY, PWY + PWH, C_BG, [&]() {
    bdRound(12, PWY + 8, 296, 4, 2, C_LINE);
    if (akM.flags & 4) {  // canlı: halkanın doluluğu
      int w = akRing.n ? std::min(296, akRing.level() * 296 / std::max(1, akRing.n * 14)) : 0;
      bdRound(12, PWY + 8, std::max(4, w), 4, 2, svDim(svC1, 4));
      return;
    }
    if (e > 3) bdRound(12, PWY + 8, e, 4, 2, svC1);
    if (akM.durMs && (akM.flags & 2)) bdDisc(12 + e, PWY + 10, pt.kind == 2 ? 7 : 5, C_TEXT);
  });
}
static void plControls() {
  bdPaint(PWY + PWH, SCR_H, C_BG, [&]() { bdDisc(160, PCY - 1, 17, svC1); });
  drawIcon(I_NOTE, PCX[0] - 10, PCY - 11, 20, plScene == SCN_SOZ ? svC1 : C_TEXT3, C_BG);
  drawIcon(I_PREV, PCX[1] - 12, PCY - 13, 24, C_TEXT, C_BG);
  drawIcon(akWant ? I_PAUSE : I_PLAY, PCX[2] - 10 + (akWant ? 0 : 1), PCY - 11, 20, C_BG, svC1);
  drawIcon(I_NEXT, PCX[3] - 12, PCY - 13, 24, C_TEXT, C_BG);
  drawIcon(I_DISPLAY, PCX[4] - 10, PCY - 11, 20, C_TEXT3, C_BG);
}
static void plPanelDraw() {
  plTopBar();
  plInfo();
  plTimes();
  plBar();
  plControls();
}
static void plShow(bool on) {
  if (plPanel != on) plPanel = on, plShownAt = millis();
  svRegion(on ? PY : 0, on ? PH : SCR_H);
  svBar = !on;
  svMid = false;
  plText = true;
  if (on) plPanelDraw();
}
static void plDraw() {
  svSet(plScene);
  svLimit = SCR_H;
  plCovStage = 0xFFFF;
  if (!pt.down) plTapAt = 0;
  svVolA = 0;
  if (!akSounding()) plPanel = true;
  plShow(plPanel);
}
static void plHold(uint32_t ms) {
  if (!pt.down || pt.kind || pt.zone || abs(pt.x - pt.sx) + abs(pt.y - pt.sy) > 12) return;
  if (ms - pt.at > 550) pt.kind = 3, akGo(AS_SCENES);
}
static void plTouch(uint8_t ev, int x, int y) {
  if (ev == TE_DOWN) {
    pt = PlTouch();
    pt.down = true, pt.sx = pt.x = x, pt.sy = pt.y = y, pt.at = millis(), pt.v0 = akVol;
    pt.zone = plPanel && y < PY ? 4 : !plPanel || y < PY + PH ? 0 : y >= PWY - 8 && y < PWY + PWH ? 1 : 2;
    if (pt.zone == 1 && akM.durMs && (akM.flags & 2)) pt.kind = 2, plBar(), plTimes();
    return;
  }
  if (!pt.down) return;
  pt.x = x, pt.y = y;
  int dx = x - pt.sx, dy = y - pt.sy;
  if (ev == TE_MOVE) {
    if (!pt.kind && !pt.zone && pt.sx >= 278 && abs(dy) > 9 && abs(dy) > abs(dx)) pt.kind = 1;
    if (pt.kind == 1) akVolSet(pt.v0 - dy * 100 / (plPanel ? 90 : 170)), svVolA = 1.4f;
    if (pt.kind == 2) plBar(), plTimes();
    return;
  }
  PlTouch t = pt;
  uint32_t to = plShownPos();
  pt.down = false, pt.kind = 0;
  if (t.kind == 1) return svVolA = 1, akVolSave();
  if (t.kind == 2) {
    uint8_t b[4];
    akP32(b, to);
    akCmdPush(AO_SEEK, b, 4);
    return plBar(), plTimes();
  }
  if (t.kind == 3) return;
  if (abs(dx) < 14 && abs(dy) < 14) {
    if (t.zone == 4) {
      if (x < 38) {
        akAsk("Oturumdan çık", "Kart yeniden başlar, telefondaki müzik durur. Müzik: SD karttaki şarkılar.", {"Vazgeç", "Müzik", "Araçlar"}, [](int i) {
          if (i) akLeave(i == 1 ? 1 : 0);
        });
      } else if (x < 156) {
        extern void akListOpen(int kind);
        akListOpen(x < 92 ? 0 : 1);
      } else akGo(x < 208 ? AS_POMO : x < 242 ? AS_BT : AS_MORE);
    } else if (t.zone == 2) {
      if (t.sy < PWY) {
        if (!akConn() && akPhone()) akGo(AS_BT);
      } else if (x < 62) {
        if (plScene == SCN_SOZ) plSetScene(SCN_PLAK, true);
        else plSetScene(SCN_SOZ, true);
        plControls();
      } else if (x < 124) akSkip(-1);
      else if (x < 196) akPlay(!akWant), plControls();
      else if (x < 260) akSkip(1);
      else akGo(AS_SCENES);
    } else if (!t.zone) {
      if (plTapAt && millis() - plTapAt < 420) {
        plTapAt = 0;
        akPlay(!akWant);
        plFlash(akWant ? "Çalıyor" : "Duraklatıldı");
        if (plPanel) plControls();
      } else plTapAt = millis() | 1;
    }
  } else if (abs(dx) > 40 && abs(dx) > abs(dy) * 3 / 2 && !t.zone) akSkip(dx < 0 ? 1 : -1), plFlash(dx < 0 ? "Sıradaki" : "Önceki");
  else if (abs(dy) > 30 && abs(dy) > abs(dx) * 3 / 2 && !t.zone) plSetScene(plScene + (dy < 0 ? 1 : -1), true);
}

// Çalan şarkının bilgisi, renkleri, kapağı (hangi ekranda olunursa olunsun)
static void akSongTick(uint32_t ms) {
  static uint32_t key = 0;
  static uint16_t lyr = 0;
  if (akL.lyrGen != lyr) lyr = akL.lyrGen, plText = true;
  if (akL.metaGen != plMeta) {
    {
      AkNetLock l;
      plMeta = akL.metaGen;
      akM = akL.meta;
    }
    uint32_t k = siKey(String(akM.title) + "|" + akM.artist);
    if (k != key) {
      key = k;
      uint8_t h1, h2;
      siNameHues(k, h1, h2);
      svTheme(h1 / 255.f, h2 / 255.f);
      scReset();
      plLine = -2;
      if (!(akM.flags & 8) && !svMid) {  // kapağı yok: adından bir kapak
        uint8_t* t = siWork();
        siMakeArt(t, k, h1 / 255.f, h2 / 255.f);
        AkNetLock l;
        memcpy(akCover, t, AK_COV);
        plCovStage = 0xFFFF;
      }
      if (plAuto && akSounding() && ms - plSceneAt > 20000) plNextAuto();
      akDirty = akDirty || akScr == AS_PLAY;
    } else if (akScr == AS_PLAY && plPanel && !akDlg.on && !kbm.active && !svMid && !akToastUntil) plInfo(), plTimes(), plBar();
    if ((akM.flags & 1) && !akWant && ms - akTouchAt > 3000) akWant = true;  // telefondan başlatıldı
    plText = true;
  }
  if (akL.covGen != plCov && !svMid) {
    plCov = akL.covGen;
    if (akM.flags & 8) {
      uint8_t* t = siWork();
      memcpy(t, akCover, AK_COV);
      uint8_t h1, h2;
      siNameHues(key, h1, h2);
      siHues(t, h1, h2);
      svTheme(h1 / 255.f, h2 / 255.f);
      plCovStage = 0xFFFF;
      akDirty = akDirty || akScr == AS_PLAY;
    }
  }
}
static void plTick(uint32_t ms) {
  plHold(ms);
  if (akScr != AS_PLAY) return;
  bool live = akSounding();
  if (plTapAt && ms - plTapAt > 300 && !pt.down) plTapAt = 0, plShow(!plPanel);
  if (plPanel && live && !pt.down && !akToastUntil && ms - akTouchAt > 7000 && ms - plShownAt > 7000 && !akTrouble().length()) plShow(false);
  if (!plPanel && !live && ms - akTouchAt > 2500 && ms - akSoundAt > 4000 && plScene != SCN_GECE) plShow(true);
  if (plFlashAt && ms - plFlashAt > 1500) plFlashAt = 0, plText = true;
  static uint32_t beats = 0;
  bool hit = sig.beats != beats;
  beats = sig.beats;
  if (plAuto && live && !pt.down && ms - plSceneAt > 45000 && (hit || ms - plSceneAt > 60000)) plNextAuto();
  static int lastMin = -1;
  static uint32_t prog = 0;
  struct tm t;
  int mn = localNow(t) ? t.tm_hour * 60 + t.tm_min : -1;
  if (mn != lastMin) {
    lastMin = mn, plText = true;
    if (plPanel && !akToastUntil) plTopBar();
  }
  if (plPanel && !akToastUntil && ms - prog > 500 && pt.kind != 2) {
    prog = ms;
    static bool want = true;
    if (akTrouble() != plInfoLine) plInfo();
    if (want != akWant) want = akWant, plControls();
    plTimes();
    plBar();
  }
  if (plText && !svMid) plTexts();
  plLyricsTick();
  svLimit = akToastUntil ? AK_TY : SCR_H;
  static float spin = 0;
  spin += ((live && akWant ? 1.f : 0.f) - spin) * 0.08f;
  sin_.playing = live, sin_.spin = spin < 0.01f ? 0 : spin, sin_.vol = akVol / 100.f;
  sin_.pos = akM.durMs ? std::min(1.f, (float)plShownPos() / akM.durMs) : 0;
  if (localNow(t)) sin_.hour = t.tm_hour, sin_.minute = t.tm_min;
  if (!svMid && plScene == SCN_PLAK && plCovStage != plCov) {
    plCovStage = plCov;
    memcpy(svMem, akCover, AK_COV);
  }
  svGapMs = !live && ms - akTouchAt > 60000 ? 200 : akHic || akGaps ? 50 : 40;
  svRun(12000, live);
}

// ============================================================================
// Kayan listeler (ses arama, radyo, seçenekler, kulaklık)
// ============================================================================
struct AkScroll {
  float y = 0, v = 0;
  int top = 32, rowH = 38, n = 0;
  bool down = false, moved = false, held = false;
  int sx = 0, sy = 0, ly = 0;
  uint32_t at = 0, lt = 0;
};
static AkScroll ls;
static float lsMax() { return std::max(0, ls.n * ls.rowH - (SCR_H - ls.top)); }
static void lsReset(int top, int rowH) { ls = AkScroll(), ls.top = top, ls.rowH = rowH; }
static int lsRowAt(int y) {
  int r = (int)((y - ls.top + ls.y) / ls.rowH);
  return y >= ls.top && r >= 0 && r < ls.n ? r : -1;
}
// Dönen: dokunulan satır (long: basılı tutuldu), yoksa -1
static int lsTouch(uint8_t ev, int x, int y) {
  if (ev == TE_DOWN) {
    ls.down = true, ls.moved = ls.held = false, ls.sx = x, ls.sy = ls.ly = y, ls.at = ls.lt = millis(), ls.v = 0;
    akSoft = true;
    return -1;
  }
  if (!ls.down) return -1;
  if (ev == TE_MOVE) {
    if (abs(y - ls.sy) > 8) ls.moved = true;
    if (ls.moved && y != ls.ly) {
      uint32_t ms = millis();
      ls.y = constrain(ls.y - (y - ls.ly), 0.f, lsMax());
      ls.v = ls.v * 0.5f + 0.5f * -(y - ls.ly) / std::max<uint32_t>(1, ms - ls.lt);
      ls.ly = y, ls.lt = ms;
      akSoft = true;
    }
    return -1;
  }
  ls.down = false;
  akSoft = true;
  if (ls.moved || ls.held) return -1;
  return lsRowAt(ls.sy);
}
static int lsHeld() {  // 0,55 sn basılı tutulan satır (bir kez)
  if (!ls.down || ls.moved || ls.held || millis() - ls.at < 550) return -1;
  ls.held = true;
  return lsRowAt(ls.sy);
}
static void lsTick() {
  static uint32_t last = 0;
  uint32_t ms = millis(), dt = std::min<uint32_t>(ms - last, 50);
  last = ms;
  if (ls.down || fabsf(ls.v) < 0.02f) return;
  float y = constrain(ls.y + ls.v * dt, 0.f, lsMax());
  if (y != ls.y) ls.y = y, akSoft = true;
  else ls.v = 0;
  ls.v *= 0.94f;
}
// Satırlar: draw(i, y) şeridin içinde çizer
template <class F>
static void lsPaint(F draw) {
  ls.y = constrain(ls.y, 0.f, lsMax());
  bdPaint(ls.top, SCR_H, C_BG, [&]() {
    int y0 = (int)ls.y;
    for (int i = std::max(0, y0 / ls.rowH); i < ls.n; i++) {
      int y = ls.top + i * ls.rowH - y0;
      if (y >= SCR_H) break;
      if (!bdSees(y, ls.rowH)) continue;
      if (ls.down && !ls.moved && lsRowAt(ls.sy) == i) bdRect(0, y, SCR_W, ls.rowH, C_PRESS);
      bdRect(12, y + ls.rowH - 1, SCR_W - 24, 1, C_SURF);
      draw(i, y);
    }
    if (lsMax() > 0) {
      int h = SCR_H - ls.top, bh = std::max(14, h * h / (ls.n * ls.rowH));
      bdRect(SCR_W - 3, ls.top + (int)((h - bh) * ls.y / lsMax()), 2, bh, C_TEXT3);
    }
  });
}
static void akRow2(int y, const String& t, const String& s, const String& v = "", uint16_t col = C_TEXT) {
  int vw = v.length() ? std::min(130, textW(v, F_SM) + 8) : 0;
  bdText(fit(t, F_MD, 292 - vw), 14, y + (s.length() ? 1 : 8), F_MD, col);
  if (s.length()) bdText(fit(s, F_XS, 292 - vw), 14, y + 21, F_XS, C_TEXT2);
  if (vw) bdText(fit(v, F_SM, 130), 304, y + ls.rowH / 2, F_SM, C_TEXT2, MR_DATUM);
}

// --- Ses bul: şarkı, radyo, telefondaki müzikler ---
static uint8_t liKind = 0, liReq = 0;
static String liQuery[3];
static uint32_t liAt = 0;   // istek ne zaman gitti
static uint16_t liSeen = 0;
static void liAsk() {  // geçerli sekmenin içeriğini iste
  liReq++;
  if (!liReq) liReq = 1;
  liAt = millis() | 1;
  if (liQuery[liKind].length()) akCmdText(AO_FIND, liReq, liKind, liQuery[liKind].c_str());
  else if (liKind) akCmd2(AO_LIST, liReq, liKind);
  else liAt = 0;
  ls.y = 0;
  akSoft = true;
}
void akListOpen(int kind) {
  liKind = kind;
  akGo(AS_LIST);
  liAsk();
}
static void liSearch() {
  static const char* const T[3] = {"Şarkı ya da sanatçı", "Radyo adı ya da türü", "Telefondaki şarkı"};
  svMid = false;
  kbOpen(T[liKind], liQuery[liKind], [](bool ok, const String& v) {
    akDirty = true;
    if (!ok) return;
    liQuery[liKind] = v;
    liQuery[liKind].trim();
    liAsk();
  }, false, 60, "yaz ve onayla");
}
static void liDraw(bool full) {
  static const char* const TAB[3] = {"Şarkı", "Radyo", "Telefon"};
  if (full) {
    header("Çal", true, true);
    fillBg(0, HDR_H, SCR_W, 66 - HDR_H);
    lsReset(66, 38);
    segmented(8, 33, 226, 28, TAB, 3, liKind);
    button(240, 33, 72, 28, "Ara", B_PRIMARY, I_SEARCH);
  }
  uint8_t req = 0, st = 0, n = 0;
  bool have = akListHead(req, st, n) && req == liReq && liAt;
  ls.n = have && st == 1 ? n : 0;
  String m1, m2;
  if (!akPhone()) m1 = "Telefon bağlı değil", m2 = "Telefonda Müzik Köprüsü'nü aç; ikisi aynı Wi-Fi'de olmalı";
  else if (!liAt) m1 = "Aklındaki şarkıyı ara", m2 = "Telefondaki müzik uygulamasında açılır, sesi buraya gelir";
  else if (!have || st == 0) m1 = millis() - liAt > 9000 ? "Telefon yanıt vermedi" : "Aranıyor…", m2 = liQuery[liKind];
  else if (st == 3) {
    AkRow r;
    akListRow(0, r);
    m1 = "Olmadı", m2 = r.title;
  } else if (!n) m1 = "Bulunamadı", m2 = liKind == 2 ? String("Telefonda bu adda müzik yok") : "Başka bir yazımla dene";
  if (m1.length()) {
    auto w = wrapText(m2, F_SM, 290, 3);
    return bdPaint(ls.top, SCR_H, C_BG, [&]() {
      bdText(fit(m1, F_MD, 300), 160, 130, F_MD, C_TEXT, MC_DATUM);
      for (size_t i = 0; i < w.size(); i++) bdText(w[i], 160, 154 + i * 18, F_SM, C_TEXT2, MC_DATUM);
    });
  }
  lsPaint([&](int i, int y) {
    AkRow r;
    if (akListRow(i, r)) akRow2(y, r.title, r.sub);
  });
}
static void liTouch(uint8_t ev, int x, int y) {
  if (ev == TE_UP && !ls.down && y < ls.top) {
    if (y < HDR_H) return x < 60 ? akGo(AS_PLAY) : void();
    if (x >= 236) return liSearch();
    liKind = segmentedHit(x, 8, 226, 3);
    akDirty = true;
    return liAsk();
  }
  if (ev == TE_DOWN && y < ls.top) return;
  int r = lsTouch(ev, x, y);
  if (r < 0) return;
  akCmd2(AO_PICK, liReq, r);
  akWant = true;
  AkRow row;
  akListRow(r, row);
  akGo(AS_PLAY);
  plFlash(String("Açılıyor: ") + row.title);
}
static void liTick() {
  if (akL.listGen != liSeen) liSeen = akL.listGen, akSoft = true;
  static uint32_t re = 0;
  if (millis() - re > 1000) re = millis(), akSoft = akSoft || !ls.n;
  int r = lsHeld();
  AkRow row;
  if (r < 0 || !akListRow(r, row)) return;
  akAsk("Pomodoroya ayır", String(row.title) + ": hangi bölümde çalsın?", {"Vazgeç", "Mola", "Çalışma"}, [r, row](int i) {
    if (!i) return;
    int w = i == 1;
    akCmd2(AO_MARK, w, liReq, r);
    po.name[w] = row.title;
    prefs.begin("akis", false);
    prefs.putString(w ? "pt1" : "pt0", po.name[w]);
    prefs.end();
  });
}

// --- Seçenekler ---
static void akWeekLine(String& a, String& b) {
  uint16_t d = wkToday();
  WkDay w = wkSum(d, 7);
  a = "Son 7 gün: " + fmtMin(w.listen / 60) + " müzik";
  b = fmtMin(w.work / 60) + " çalışma, " + String(w.pomo) + " pomodoro";
}
static void moDraw(bool full) {
  if (full) header("Seçenekler", true, true), lsReset(32, 38), ls.n = 9;
  String a, b;
  akWeekLine(a, b);
  lsPaint([&](int i, int y) {
    switch (i) {
      case 0: return akRow2(y, "Kulaklık", "", akConn() ? String(akTarget) : String("bağlı değil"));
      case 1: return akRow2(y, "Pomodoro", "Çalışma ve mola için ayrı müzik", po.ph ? String(po.ph == 1 ? "çalışma" : "mola") : String("kapalı"));
      case 2: return akRow2(y, "Uyku zamanlayıcısı", "", akSleepAt ? String((unsigned)((akSleepAt - millis()) / 60000 + 1)) + " dk" : String("kapalı"));
      case 3: return akRow2(y, "Söz gecikmesi", "Sözler sesten önce geliyorsa artır", String(scDelayMs) + " ms");
      case 4: return akRow2(y, "Telefon", akL.key ? (akPhone() ? "Bağlı; eşleşmeyi silmek için dokun" : "Bağlı değil") : "Eşleşmedi", akL.phone);
      case 5: return akRow2(y, a, b);
      case 6: return akRow2(y, "Tanı", "Ses kesiliyorsa buradaki sayılara bak");
      case 7: return akRow2(y, "Müzik oturumu", "SD karttaki şarkılar");
      default: return akRow2(y, "Araçlar", "Ana ekran, oyunlar, Wi-Fi araçları");
    }
  });
}
static void moTap(int i) {
  switch (i) {
    case 0: return akGo(AS_BT);
    case 1: return akGo(AS_POMO);
    case 2: {
      static const uint8_t M[] = {0, 15, 30, 45, 60};
      static uint8_t k = 0;
      k = (k + 1) % 5;
      akSleepAt = M[k] ? millis() + M[k] * 60000UL : 0;
      akFade = 256;
      akSoft = true;
      return;
    }
    case 3:
      scDelayMs = scDelayMs >= 500 ? 0 : scDelayMs + 50;
      prefs.begin("akis", false);
      prefs.putUShort("gck", scDelayMs);
      prefs.end();
      akSoft = true;
      return;
    case 4:
      if (akL.key)
        akAsk("Eşleşme silinsin mi?", "Telefon yeniden bağlanınca kart izin sorar.", {"Vazgeç", "Sil"}, [](int c) {
          if (c != 1) return;
          AkNetLock l;
          akL.key = 0, akL.seenAt = 0, akL.phone[0] = 0, akL.keyNew = true;
        });
      return;
    case 6: return akGo(AS_DIAG);
    case 7: return akLeave(1);
    case 8: return akLeave(0);
  }
}

// --- Kulaklık ---
static void btDraw(bool full) {
  if (full) header("Kulaklık", true, true), lsReset(56, 34);
  String st = akConn() ? String("Bağlı") + (akAudio ? " · ses akışı açık" : "") : akTarget[0] ? "Aranıyor: açık ve yakında olmalı" : "Kulaklığı eşleştirme kipine al, listeden seç";
  bdPaint(HDR_H, ls.top, C_BG, [&]() { bdText(fit(st, F_XS, 296), 14, 38, F_XS, C_TEXT2); });
  AkDev d[10];
  int n;
  xSemaphoreTake(akBtMtx, portMAX_DELAY);
  n = akDevN;
  memcpy(d, akDev, sizeof d);
  xSemaphoreGive(akBtMtx);
  bool have = false;
  for (int i = 0; i < n; i++) have = have || !strcmp(d[i].name, akTarget);
  if (!have && akTarget[0] && n < 10) snprintf(d[n].name, sizeof d[n].name, "%.39s", akTarget), d[n++].rssi = 0;
  ls.n = n;
  if (!n) return bdPaint(ls.top, SCR_H, C_BG, [&]() { bdText("Aranıyor…", 160, 130, F_MD, C_TEXT2, MC_DATUM); });
  lsPaint([&](int i, int y) {
    bool on = !strcmp(d[i].name, akTarget);
    akRow2(y, d[i].name, "", on ? String(akConn() ? "bağlı" : "seçili") : d[i].rssi ? String(d[i].rssi) + " dBm" : String(""), on ? C_ACC : C_TEXT);
  });
}
static void btTap(int i) {
  String name;
  xSemaphoreTake(akBtMtx, portMAX_DELAY);
  if (i < akDevN) name = akDev[i].name;
  xSemaphoreGive(akBtMtx);
  if (name.length()) akBtPick(name.c_str());
  akSoft = true;
}

// --- Pomodoro ---
static void poDraw(bool full) {
  if (full) {
    header("Pomodoro", true, true);
    fillBg(0, 130, SCR_W, 40);
    button(14, 134, 92, 32, po.run ? "Duraklat" : po.ph ? "Sürdür" : "Başlat", B_PRIMARY);
    button(114, 134, 92, 32, "Atla", po.ph ? B_NORMAL : B_DISABLED);
    button(214, 134, 92, 32, po.ph ? "Bitir" : String(PO_DK[po.set][0]) + " / " + String(PO_DK[po.set][1]), B_NORMAL);
  }
  uint32_t l = poLeft(), tot = poLen(po.ph == 2 ? 2 : 1);
  String t = fmtClock((l + 999) / 1000);
  bdPaint(HDR_H, 130, C_BG, [&]() {
    bdText(po.ph == 2 ? "Mola" : po.ph ? "Çalışma" : "Hazır", 14, 34, F_SM, po.ph ? C_ACC : C_TEXT2);
    if (po.done) bdText(String(po.done) + " bitti", 306, 34, F_SM, C_TEXT2, TR_DATUM);
    bdText(t, 160, 58, F_XL, C_TEXT, TC_DATUM);
    bdRound(14, 120, 292, 4, 2, C_LINE);
    int w = (int)((uint64_t)(tot - std::min(l, tot)) * 292 / tot);
    if (w > 3) bdRound(14, 120, w, 4, 2, C_ACC);
  });
  bdPaint(170, SCR_H, C_BG, [&]() {
    bdText("Çalışırken", 14, 178, F_XS, C_TEXT3), bdText("Molada", 14, 202, F_XS, C_TEXT3);
    bdText(fit(po.name[0].length() ? po.name[0] : String("çalan sürer"), F_SM, 210), 306, 176, F_SM, C_TEXT, TR_DATUM);
    bdText(fit(po.name[1].length() ? po.name[1] : String("sessizlik"), F_SM, 210), 306, 200, F_SM, C_TEXT, TR_DATUM);
    bdText("Değiştirmek için listede bir satıra basılı tut", 160, 222, F_XS, C_TEXT3, TC_DATUM);
  });
}
static void poTap(int x, int y) {
  if (y >= 170 && y < 216) {  // ayrılanı boşalt
    int w = y >= 194;
    if (!po.name[w].length()) return akListOpen(1);
    po.name[w] = "";
    prefs.begin("akis", false);
    prefs.putString(w ? "pt1" : "pt0", "");
    prefs.end();
    akSoft = true;
    return;
  }
  if (y < 130 || y > 170) return;
  if (x < 110) poToggle();
  else if (x < 210) {
    if (po.ph) poNext();
  } else if (po.ph) poStop();
  else {
    po.set = (po.set + 1) % 4;
    prefs.begin("akis", false);
    prefs.putUChar("pdk", po.set);
    prefs.end();
  }
  akDirty = true;
}

// --- Sahne listesi ---
static void scDrawAll() {
  btnClear();
  fillBg(0, 0, SCR_W, SCR_H);
  drawIcon(I_BACK, 4, 5, 20, C_TEXT, C_BG);
  text("Sahne", 30, 15, F_MD, C_TEXT, C_BG, ML_DATUM);
  text("Kendiliğinden değişsin", 270, 15, F_XS, C_TEXT2, C_BG, MR_DATUM);
  toggleSw(278, 5, plAuto, C_BG);
  float dt = svDt;
  svDt = 0.033f;
  svRegion(0, 3 * 56);
  for (int k = 0; k < SCENE_N; k++) {
    int x0 = 1 + (k % 3) * 107, y0 = 30 + (k / 3) * 70;
    if (k == SCN_PLAK) memcpy(svMem, akCover, AK_COV);
    SCENES[k].frame(true);
    for (int i = 0; i < 3; i++) SCENES[k].frame(false);
    wpRow = -9;
    for (int r = 0; r < 56; r++) {
      SCENES[k].line(r * 3, svBuf[0]);
      for (int i = 0; i < 104; i++) svBuf[1][i] = svBuf[0][4 + i * 3];
      tft.pushImage(x0 + 1, y0 + r, 104, 1, svBuf[1]);
    }
    bool on = !plAuto && k == plScene;
    text(SCENES[k].name, x0 + 53, y0 + 57, F_XS, on ? C_ACC : C_TEXT2, C_BG, TC_DATUM);
    if (on) tft.drawRect(x0, y0 - 1, 106, 58, C_ACC);
  }
  svDt = dt;
}
static void scTapAt(int x, int y) {
  if (y < 30) {
    if (x < 60) return akGo(AS_PLAY);
    if (x >= 130) plAuto = !plAuto, plSaveScene(), akDirty = true;
    return;
  }
  plSetScene(constrain((y - 30) / 70, 0, 2) * 3 + constrain(x / 107, 0, 2), true);
  plPanel = !akSounding();
  akGo(AS_PLAY);
}

static void diDraw(bool full) {
  if (full) header("Tanı", true, true);
  bdPaint(HDR_H, SCR_H, C_BG, [&]() {
    for (int i = 0; i < 12; i++) bdText(fit(akDiagLine(i), F_XS, 300), 12, 36 + i * 17, F_XS, i < 6 ? C_TEXT : C_TEXT2);
  });
}

// ============================================================================
// Dağıtım: dokunma ve çizim (ana döngüden)
// ============================================================================
static void akUiTouch(uint8_t ev, int x, int y) {
  akTouchAt = millis();
  if (kbm.active) return kbmTouch(ev, x, y);
  if (ev == TE_DOWN) akEat = false;
  if (akEat) {
    pt.down = ls.down = false;
    return;
  }
  if (akDlg.on) return ev == TE_UP ? akDlgTap(x, y) : void();
  switch (akScr) {
    case AS_PLAY: return plTouch(ev, x, y);
    case AS_LIST: return liTouch(ev, x, y);
    case AS_MORE: case AS_BT: {
      if (y < HDR_H && !ls.down) return ev == TE_UP && x < 60 ? akGo(AS_PLAY) : void();
      int r = lsTouch(ev, x, y);
      if (r >= 0) akScr == AS_MORE ? moTap(r) : btTap(r);
      return;
    }
    default:
      if (ev != TE_UP) return;
      if (y < HDR_H && x < 60) return akGo(akScr == AS_DIAG ? AS_MORE : AS_PLAY);
      if (akScr == AS_POMO) poTap(x, y);
      if (akScr == AS_SCENES) scTapAt(x, y);
  }
}
static void akUiTick(uint32_t ms) {
  if (!svMid) scStep(ms, (float*)svBuf);
  akSongTick(ms);
  poTick(ms);
  akSleepTick(ms);
  if (akToastUntil && (int32_t)(ms - akToastUntil) > 0) akToastUntil = 0, akDirty = true;
  if (akL.ask == AA_WAIT && ms - akL.askAt > 8000) {  // telefon vazgeçti
    akL.ask = AA_NONE;
    if (akDlg.on && akDlg.title.startsWith("Telefon")) akDlg.on = false, akDirty = true;
  }
  if (akL.ask == AA_WAIT && !akDlg.on && !kbm.active)
    akAsk("Telefon bağlansın mı?", String(akL.askName) + " bu karta ses yollamak istiyor.", {"Reddet", "Bağla"}, [](int i) { akAskAnswer(i == 1, millis()); });
  if (kbm.active) return kbmTick();
  if (akDlg.on) return;
  if (akDirty) {
    akDirty = akSoft = false;
    switch (akScr) {
      case AS_PLAY: plDraw(); break;
      case AS_LIST: liDraw(true); break;
      case AS_MORE: moDraw(true); break;
      case AS_BT: btDraw(true); break;
      case AS_POMO: poDraw(true); break;
      case AS_SCENES: scDrawAll(); break;
      case AS_DIAG: diDraw(true); break;
    }
  }
  static uint32_t each = 0;
  static uint16_t bt = 0;
  bool sec = ms - each > 1000;
  if (sec) each = ms;
  if (akToastUntil && akScr != AS_PLAY) return;
  switch (akScr) {
    case AS_PLAY: return plTick(ms);
    case AS_LIST: lsTick(), liTick(); break;
    case AS_MORE: lsTick(), akSoft = akSoft || (sec && !ls.down); break;
    case AS_BT: lsTick(), akSoft = akSoft || sec || bt != (uint16_t)akBtGen, bt = (uint16_t)akBtGen; break;
    case AS_POMO: case AS_DIAG: akSoft = akSoft || sec; break;
  }
  if (!akSoft || akDlg.on || akDirty) return;
  akSoft = false;
  switch (akScr) {
    case AS_LIST: return liDraw(false);
    case AS_MORE: return moDraw(false);
    case AS_BT: return btDraw(false);
    case AS_POMO: return poDraw(false);
    case AS_DIAG: return diDraw(false);
  }
}
