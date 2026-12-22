#pragma once
// Gölge Kılıcı: telefonu kılıç gibi savurarak oynanan, birinci şahıs, karanlık fantastik hayatta kalma.
// Telefon (ayrı "Gölge Kılıcı" uygulaması) jiroskop ve ivmeyi aynı Wi-Fi'den UDP ile yollar; tanıma,
// oyun ve çizim burada. Telefon yoksa ekranda kaydırarak (kesme) ve basılı tutarak (kalkan) oynanır.
// Bellek: açılınca ~25 KB ayrılır, kapanınca geri verilir. Açıkken bulut eşitlemesi bekler.
#include "kl_draw.h"
#include "kl_motion.h"
#include "kl_net.h"

enum KlScreen : uint8_t { KW_MENU, KW_CAL, KW_TEST, KW_GAME };
enum KlOverlay : uint8_t { KO_NONE, KO_READY, KO_CARDS, KO_PAUSE, KO_LINK, KO_OVER, KO_PREP, KO_SHOP };

struct KlCtx {
  KlGame g;
  KlMotion m;
  uint8_t scr = KW_MENU;
  uint8_t diff = KDF_NORMAL;  // menüde seçilen zorluk
  bool touch = false;      // dokunmatik kip (telefon yok)
  bool startAfterCal = false;
  uint8_t ov = KO_NONE, ovShown = 0xFF;
  uint8_t pausedFrom = KP_PLAY;
  uint32_t lastMs = 0, lastSend = 0, lastHud = 0, calDoneAt = 0, linkLostAt = 0;
  uint16_t sentEv = 0, ledEv = 0;
  uint32_t lastHello = 0;
  // gösterge önbelleği
  uint8_t hHearts = 99, hMult = 0, hWarn = 0xFF, hMaxH = 0, hSouls = 0xFF, hRing = 0xFE, hSlam = 0xFE;
  uint16_t hFlags = 0xFFFF, hGold = 0xFFFF;
  uint32_t hScore = 0xFFFFFFFF;
  uint16_t hWave = 0xFFFF;
  bool hLink = false;
  // deneme ekranı
  int8_t tDir = KD_NONE;
  uint32_t tAt = 0;
  uint8_t tConf = 0;
  bool tWeak = false, tShield = false, tSlam = false;
  uint32_t tLastDown = 0;  // deneme ekranı: son aşağı kesme (iki aşağı = yer sarsıntısı)
  uint16_t tCount[10] = {0};
  bool tDirty = true;
  // kalibrasyon ekranı
  uint8_t calShownStep = 0xFF, calShownRep = 0;
  bool calRetry = false, calShownRet = false;
  uint8_t calBar = 0xFF;
  // dokunmatik
  int16_t tx0 = 0, ty0 = 0;
  uint32_t tDownAt = 0;
  bool tCap = false, tShieldOn = false, tSwung = false;
  int8_t synDir = KD_NONE;  // dokunmatik: ekrandaki kılıcın yapay savuruşu
  uint8_t shopSeq = 0;      // dokunmatik demirci: alım sırası
  uint8_t cineBar = 0;      // şövalye girişinde üst ve alt siyah şeritlerin yüksekliği
  bool cineText = false;
  uint32_t synAt = 0;
  uint32_t gShieldUntil = 0;  // El Laboratuvarı "kalkan" hareketi: kalkan bu ana dek durur
  // ölçüm
  uint32_t fpsAt = 0, fpsN = 0, fps = 0, frameMax = 0, fmaxShow = 0, usSum = 0, usAvg = 0;
};
static KlCtx* KC = nullptr;
static bool gkActive() { return KC != nullptr; }
static uint32_t klRand(uint32_t n) { return n ? esp_random() % n : 0; }
static uint32_t klNow() { return millis(); }

static uint32_t klBestCache = 0xFFFFFFFF;
static uint32_t klBestScore() {  // ana ekran da okur
  if (klBestCache == 0xFFFFFFFF) {
    Lock l;
    prefs.begin("kilic", true);
    klBestCache = prefs.getUInt("best", 0);
    prefs.end();
  }
  return klBestCache;
}
static void klSaveBest(uint32_t v) {
  klBestCache = v;
  Lock l;
  prefs.begin("kilic", false);
  prefs.putUInt("best", v);
  prefs.end();
}
static void klSaveCal() {
  Lock l;
  prefs.begin("kilic", false);
  prefs.putBytes("cal", &KC->m.cal, sizeof(KlCal));
  prefs.end();
}
static void klSaveSword() {
  Lock l;
  prefs.begin("kilic", false);
  prefs.putUChar("sword", KG->arm->sword);
  prefs.end();
}
static uint8_t klLoadSword() {
  Lock l;
  prefs.begin("kilic", true);
  uint8_t v = prefs.getUChar("sword", 0);
  prefs.end();
  return v % 3;
}
static void klSaveDiff() {
  Lock l;
  prefs.begin("kilic", false);
  prefs.putUChar("diff", KC->diff);
  prefs.end();
}
static uint8_t klLoadDiff() {
  Lock l;
  prefs.begin("kilic", true);
  uint8_t v = prefs.getUChar("diff", KDF_NORMAL);
  prefs.end();
  return v > KDF_NIGHTMARE ? (uint8_t)KDF_NORMAL : v;
}
static void klSaveTone() {
  Lock l;
  prefs.begin("kilic", false);
  prefs.putUChar("tone2", KG->toneLv);
  prefs.end();
}
static uint8_t klLoadTone() {
  Lock l;
  prefs.begin("kilic", true);
  // varsayılan Açık (çizimin kendi renkleri). Eski "tone" kaydı okunmaz: Koyu, ekranın negatif gösterme
  // hatasını (config.h panelInvert) örtmek için varsayılandı.
  uint8_t v = prefs.getUChar("tone2", 2);
  prefs.end();
  return v > 2 ? 2 : v;
}
static const char* const KL_DIFF_NAME[3] = {"Kolay", "Normal", "Kâbus"};
static void klLoadCal() {
  {
    Lock l;
    prefs.begin("kilic", true);
    if (prefs.getBytesLength("cal") == sizeof(KlCal)) prefs.getBytes("cal", &KC->m.cal, sizeof(KlCal));
    prefs.end();
  }
  if (KC->m.migrateCal()) klSaveCal();  // fw-125..129 kalibrasyonu: sağ-sol düzeltmesi, yeniden kalibre gerekmez
}

// ---------------------------------------------------------------------------
// Yardımcı çizimler
// ---------------------------------------------------------------------------
static const uint16_t KL_HUDBG = grayn(0x0b), KL_GOLD = rgbn(255, 206, 64), KL_RED = rgbn(235, 70, 60),
                      KL_BLUE = rgbn(90, 160, 255);
// Görseli olduğu gibi (ölçeksiz) bir zemin rengine bas
static void klBlit(uint8_t id, int x, int y, uint16_t bg, int scale = 1) {
  const KlSprite& s = KL_SPR[id];
  int w = s.w * scale, h = s.h * scale;
  uint16_t* buf = KG->band;
  int rows = std::max(1, (int)(sizeof(KG->band) / 2 / w));
  for (int y0 = 0; y0 < h; y0 += rows) {
    int n = std::min(rows, h - y0);
    for (int k = 0; k < n; k++) {
      uint16_t* r = buf + k * w;
      for (int i = 0; i < w; i++) r[i] = klSwap(bg);
      // ölçekli satır: hedef y = y0+k
      const uint8_t* src = s.px + ((y0 + k) / scale) * ((s.w + 1) >> 1);
      for (int i = 0; i < w; i++) {
        int ix = i / scale;
        uint8_t v = src[ix >> 1];
        v = (ix & 1) ? (v & 15) : (v >> 4);
        if (v) r[i] = klSwap(s.pal[v]);
      }
    }
    tft.setSwapBytes(false);
    tft.pushImage(x, y + y0, w, n, buf);
    tft.setSwapBytes(true);
  }
}
static void klPanel(int x, int y, int w, int h) {
  tft.fillRoundRect(x, y, w, h, 8, grayn(0x0e));
  tft.drawRoundRect(x, y, w, h, 8, rgbn(90, 70, 40));
}
static void klBackMark() {  // tam ekran: sol üstte geri oku
  tft.fillRoundRect(4, 4, 30, 24, 6, grayn(0x0e));
  drawIcon(I_BACK, 8, 5, 22, C_TEXT2, grayn(0x0e));
}
static String klFmt(uint32_t v) {  // 12 340
  String s = String(v), o;
  int n = s.length();
  for (int i = 0; i < n; i++) {
    o += s[i];
    if ((n - 1 - i) % 3 == 0 && i < n - 1) o += ' ';
  }
  return o;
}
static const char* const KL_DIRNAME[10] = {"Sağa", "Sola", "Yukarı", "Aşağı", "Sağ üst", "Sol üst", "Sağ alt", "Sol alt",
                                            "Saat yönü", "Ters yön"};
// Oyundaki ok görseliyle (çaprazlar ve daireler dahil) düz zemine bir ok
static void klArrowIcon(int8_t dir, int x, int y, int sz, uint16_t fill, uint16_t bg) {
  uint16_t* buf = KG->band;
  int rows = std::max(1, (int)(sizeof(KG->band) / 2 / sz));
  for (int y0 = 0; y0 < sz; y0 += rows) {
    int n = std::min(rows, sz - y0);
    for (int k = 0; k < n; k++) {
      uint16_t* r = buf + k * sz;
      for (int i = 0; i < sz; i++) r[i] = klSwap(bg);
      klArrowRow(dir, x, y, sz, fill, y + y0 + k, x, x + sz, r);
    }
    tft.setSwapBytes(false);
    tft.pushImage(x, y + y0, sz, n, buf);
    tft.setSwapBytes(true);
  }
}

// ---------------------------------------------------------------------------
// Gösterge şeridi (üst 20 px)
// ---------------------------------------------------------------------------
// Sol: kalpler (en çok 6), ruh kalkanı, kalkan, büyülerin bekleme halkaları; orta: dalga ya da uyarı;
// sağ: altın, ruh taşı, çarpan, skor
static void klSpellIcon(int cx, uint8_t cd, uint32_t total, uint16_t col) {  // dolan halka: 0 hazır
  tft.fillCircle(cx, 10, 6, KL_HUDBG);
  if (cd == 255) return;
  if (!cd) {
    tft.fillCircle(cx, 10, 6, col);
    tft.drawCircle(cx, 10, 6, rgbn(255, 245, 210));
    return;
  }
  tft.drawCircle(cx, 10, 6, grayn(0x40));
  float f = 1 - fminf(1, cd * 100.0f / fmaxf(1, (float)total));
  int n = (int)(f * 24);
  for (int i = 0; i < n; i++) {  // saat yönünde dolar
    float a = -1.5708f + i * 0.2618f;
    tft.drawLine(cx, 10, cx + (int)lroundf(cosf(a) * 5), 10 + (int)lroundf(sinf(a) * 5), mix565(col, grayn(0x20), 0.45f));
  }
}
static void klHud(bool force) {
  KlGame& g = KC->g;
  bool link = KC->touch || klLinked();
  uint8_t warn = g.phase == KP_PLAY && g.kn.on && g.kn.mode == KM_WINDUP ? (uint8_t)(((g.gt - g.kn.modeAt) / 110) & 1) + 1 : 0;
  uint16_t fl = g.flags();
  uint8_t rc = g.cdTenths(g.shopLv[KSH_RING], g.ringReadyAt), sc2 = g.cdTenths(g.shopLv[KSH_SLAM], g.slamReadyAt);
  // halkalar saniyede bir kademe (her onda birde çizmeyelim)
  uint8_t rk = rc == 255 || !rc ? rc : (uint8_t)(1 + rc / 10), sk = sc2 == 255 || !sc2 ? sc2 : (uint8_t)(1 + sc2 / 10);
  if (!force && g.hearts == KC->hHearts && g.score == KC->hScore && g.effMult() == KC->hMult && g.wave == KC->hWave &&
      fl == KC->hFlags && link == KC->hLink && warn == KC->hWarn && g.maxHearts == KC->hMaxH && g.gold == KC->hGold &&
      g.souls == KC->hSouls && rk == KC->hRing && sk == KC->hSlam)
    return;
  bool all = force || g.hearts != KC->hHearts || fl != KC->hFlags || link != KC->hLink || g.maxHearts != KC->hMaxH;
  int pitch = g.maxHearts > 4 ? 13 : 16;
  int hx = 4 + pitch * g.maxHearts + 2;
  if (all) {
    tft.fillRect(0, 0, 124, KL_HUD - 1, KL_HUDBG);
    tft.drawFastHLine(0, KL_HUD - 1, SCR_W, rgbn(60, 46, 30));
    for (int i = 0; i < g.maxHearts; i++) klBlit(i < g.hearts ? KS_HEART1 : KS_HEART0, 4 + i * pitch, 4, KL_HUDBG);
    int x = hx;
    if (g.soul) tft.fillCircle(x + 4, 10, 4, rgbn(150, 240, 255)), tft.drawCircle(x + 4, 10, 4, C_TEXT), x += 11;
    if (fl & KF_SHIELD) {  // kalkan: küçük mavi arma (yazı yer kaplamasın)
      tft.fillRoundRect(x, 4, 9, 12, 3, KL_BLUE);
      tft.drawFastVLine(x + 4, 6, 8, rgbn(200, 225, 255));
      x += 12;
    }
    // bu dalganın kartı: renkli bir şerit (ad yer kaplamasın)
    uint16_t ec = g.fxFlame ? rgbn(255, 140, 40) : g.fxTime ? rgbn(150, 200, 255) : g.fxBlood ? KL_RED : g.fxPotion ? rgbn(120, 230, 140)
                  : g.fxHaste ? rgbn(255, 230, 90) : g.fxHoly ? rgbn(255, 240, 190) : g.fxShadow ? rgbn(160, 90, 240) : 0;
    if (ec && x < 94) tft.fillRoundRect(x, 6, 4, 9, 2, ec), x += 7;
    KC->hRing = KC->hSlam = 0xFE;
  }
  if (rk != KC->hRing || sk != KC->hSlam) {  // büyüler: alev halkası, yer sarsıntısı
    klSpellIcon(104, rc, g.ringCd(), rgbn(255, 120, 40));
    klSpellIcon(117, sc2, g.slamCd(), rgbn(190, 160, 120));
  }
  // orta: dalga ya da uyarı
  tft.fillRect(124, 1, 66, KL_HUD - 2, KL_HUDBG);
  if (warn) text("KALKAN!", 157, 10, F_SM, warn == 1 ? KL_RED : rgbn(255, 160, 60), KL_HUDBG, MC_DATUM);
  else if (g.wave) {  // 66 piksele sığsın: uzunsa küçük yazı
    String ws = (g.kn.on ? "Şövalye " : "Dalga ") + String(g.wave);
    text(ws, 157, 10, textW(ws, F_SM) <= 62 ? F_SM : F_XS, C_TEXT2, KL_HUDBG, MC_DATUM);
  }
  // sağ: altın, ruh taşı, çarpan ve skor
  tft.fillRect(190, 1, SCR_W - 190 - (KC->touch ? 0 : 11), KL_HUD - 2, KL_HUDBG);
  int rx = SCR_W - (KC->touch ? 4 : 13);
  String sc = klFmt(g.score);
  int sw = textW(sc, F_SM);
  text(sc, rx, 10, F_SM, C_TEXT, KL_HUDBG, MR_DATUM);
  rx -= sw + 4;
  if (g.effMult() > 1) {
    String m = "x" + String(g.effMult());
    text(m, rx, 10, F_SM, KL_GOLD, KL_HUDBG, MR_DATUM);
    rx -= textW(m, F_SM) + 4;
  }
  int gx = 192;
  tft.fillCircle(gx + 4, 10, 4, rgbn(240, 190, 50));
  tft.drawCircle(gx + 4, 10, 4, rgbn(150, 100, 20));
  String gs = String(g.gold);
  text(gs, gx + 10, 10, F_XS, rgbn(255, 214, 90), KL_HUDBG, ML_DATUM);
  gx += 12 + textW(gs, F_XS) + 3;
  if (g.souls && gx + 18 < rx) {
    tft.fillTriangle(gx + 4, 4, gx, 10, gx + 8, 10, rgbn(120, 230, 255));
    tft.fillTriangle(gx, 10, gx + 8, 10, gx + 4, 16, rgbn(60, 170, 220));
    text(String(g.souls), gx + 10, 10, F_XS, rgbn(150, 235, 255), KL_HUDBG, ML_DATUM);
  }
  if (all && !KC->touch) tft.fillCircle(SCR_W - 6, 10, 3, link ? rgbn(80, 200, 110) : KL_RED);
  KC->hHearts = g.hearts;
  KC->hScore = g.score;
  KC->hMult = g.effMult();
  KC->hWave = g.wave;
  KC->hFlags = fl;
  KC->hLink = link;
  KC->hWarn = warn;
  KC->hMaxH = g.maxHearts;
  KC->hGold = g.gold;
  KC->hSouls = g.souls;
  KC->hRing = rk;
  KC->hSlam = sk;
}

// ---------------------------------------------------------------------------
// Ekranlar
// ---------------------------------------------------------------------------
static void klSceneFrozen() {  // menü ve kalibrasyonda arkada boş koridor (kol yok)
  KG->arm->on = false;
  KC->g.clearField();
  KC->g.phase = KP_MENU;
  KG->full = true;
  KG->partN = 0;
  klFrame(KC->g, true);
}
// Menüde seçili kılıç (yatay, 1×): dokununca sıradaki
static void klSwordChip() {
  klPanel(266, 30, 50, 34);
  const KlSprite& sp = KL_SPR[KLA_SWORD[KG->arm->sword % 3]];
  int ox = 266 + 1, oy = 30 + 3;
  for (int yy = 0; yy < sp.h; yy++)
    for (int xx = 0; xx < sp.w; xx++) {
      uint8_t c = klaTex(sp, xx, yy);
      if (c && yy >= 2) tft.drawPixel(ox + (sp.h - 1 - yy), oy + xx, mix565(sp.pal[c], rgbn(255, 255, 255), 0.25f));
    }
  for (int i = 0; i < 3; i++) tft.fillCircle(281 + i * 10, 56, 2, i == KG->arm->sword ? KL_GOLD : grayn(0x40));
}
static void klMenuStatus();
// Zorluk: üç seçenek (menüde, Rekor'un yanında)
static void klDiffChips() {
  static const uint16_t DC[3] = {rgbn(110, 220, 130), KL_GOLD, KL_RED};
  for (int i = 0; i < 3; i++) {
    int x = 150 + i * 49;
    bool on = KC->diff == i;
    uint16_t bg = on ? mix565(DC[i], grayn(0x0e), 0.72f) : grayn(0x16);
    tft.fillRoundRect(x, 81, 46, 22, 6, bg);
    tft.drawRoundRect(x, 81, 46, 22, 6, on ? DC[i] : grayn(0x30));
    text(KL_DIFF_NAME[i], x + 23, 92, F_XS, on ? DC[i] : C_TEXT3, bg, MC_DATUM);
  }
}
// Ton seçimi (Koyu/Orta/Açık): dokundukça sırayla; sahne hemen yeniden boyanır
static void klToneChip() {
  static const uint16_t TC[3] = {rgbn(150, 110, 230), rgbn(200, 160, 90), rgbn(240, 230, 200)};
  uint8_t lv = KG->toneLv % 3;
  tft.fillRoundRect(48, 30, 44, 34, 6, grayn(0x0e));
  tft.drawRoundRect(48, 30, 44, 34, 6, TC[lv]);
  text("Ton", 70, 40, F_XS, C_TEXT3, grayn(0x0e), MC_DATUM);
  text(KL_TONE_NAME[lv], 70, 54, F_XS, TC[lv], grayn(0x0e), MC_DATUM);
}
static void klMenuDraw() {
  heroStageOff();
  klSceneFrozen();
  tft.fillRect(0, 0, SCR_W, KL_HUD, KL_HUDBG);
  klBackMark();
  klPanel(96, 30, 164, 34);
  text("Gölge Kılıcı", 178, 47, F_MD, KL_GOLD, grayn(0x0e), MC_DATUM);
  klSwordChip();
  klToneChip();
  klPanel(14, 74, 292, 160);
  uint32_t best = klBestScore();
  text("Rekor", 26, 92, F_SM, C_TEXT3, grayn(0x0e), ML_DATUM);
  text(klFmt(best), 30 + textW("Rekor", F_SM), 92, F_SM, KL_GOLD, grayn(0x0e), ML_DATUM);
  klDiffChips();
  bool linked = klLinked();
  klMenuStatus();
  button(24, 148, 272, 36, "Başla", linked ? B_PRIMARY : B_DISABLED, I_PLAY);
  button(24, 192, 86, 34, "Kalibre", linked ? B_NORMAL : B_DISABLED);
  button(117, 192, 86, 34, "Test", linked && KC->m.calOk() ? B_NORMAL : B_DISABLED);
  button(210, 192, 86, 34, "Ekranla", B_NORMAL);
  KC->hLink = linked;
}
static void klMenuStatus() {  // bağlantı satırı (menü açıkken iki saniyede bir tazelenir)
  bool linked = klLinked();
  tft.fillRect(20, 104, 280, 38, grayn(0x0e));
  String st, sub;
  uint16_t dot;
  if (!wifiConnected()) {
    st = "Wi-Fi bağlı değil";
    sub = "Telefonla oynamak için Wi-Fi gerekli";
    dot = KL_RED;
  } else if (linked) {
    st = "Telefon bağlı";
    sub = String(KLL->hz) + " örnek/sn · kayıp %" + String(KLL->lossPct) + (KC->m.calOk() ? "" : " · kalibrasyon gerekli");
    dot = rgbn(80, 200, 110);
  } else if (klOldApp()) {
    st = "Telefon uygulaması eski";
    sub = "Gölge Kılıcı uygulamasını güncelle (açılınca sorar)";
    dot = KL_RED;
  } else {
    st = "Telefon bekleniyor";
    sub = "Telefonda uygulamayı aç (aynı Wi-Fi) · " + wifiIp();
    dot = KL_GOLD;
  }
  tft.fillCircle(30, 115, 4, dot);
  text(st, 40, 115, F_SM, C_TEXT, grayn(0x0e), ML_DATUM);
  text(fit(sub, F_XS, 268), 26, 133, F_XS, C_TEXT3, grayn(0x0e), ML_DATUM);
}

static const char* klCalTitle(uint8_t st) {
  static const char* const T[KCS_DONE] = {"Hazır duruş", "Kalkan duruşu", "Sağa savur", "Sola savur", "Yukarı savur",
                                          "Aşağı savur", "Sağ yukarı savur", "Sol yukarı savur", "Sağ aşağı savur",
                                          "Sol aşağı savur", "Saat yönünde daire", "Ters yönde daire"};
  return st < KCS_DONE ? T[st] : "Hazır!";
}
static const char* klCalHelp(uint8_t st) {
  switch (st) {
    case KCS_READY: return "Telefonu kılıç gibi tut, ucunu ekrana doğrult. Kıpırdatmadan bekle.";
    case KCS_SHIELD: return "Telefonu dik kaldır (kalkan) ve kıpırdatmadan bekle.";
    case KCS_CW: return "Kılıcın ucuyla havada saat yönünde büyükçe bir daire çiz.";
    case KCS_CCW: return "Şimdi saat yönünün tersine bir daire çiz.";
    case KCS_DONE: return "Kesmelerini öğrendim. Oyunda da böyle savur.";
  }
  return "Kılıcı o yöne güçlüce savur (iki kez sorulur).";
}
static void klCalDraw(bool full) {
  KlMotion& m = KC->m;
  uint8_t st = m.calibrating ? m.calStep : KCS_DONE;
  bool ret = m.calibrating && m.calReturn;
  if (full) klSceneFrozen(), tft.fillRect(0, 0, SCR_W, KL_HUD, KL_HUDBG), klBackMark();
  uint8_t rp = m.calibrating ? m.calRep : 0;
  if (!full && st == KC->calShownStep && ret == KC->calShownRet && rp == KC->calShownRep) return;
  KC->calShownStep = st;
  KC->calShownRet = ret;
  KC->calShownRep = rp;
  KC->calBar = 0xFF;
  klPanel(16, 40, 288, 192);
  bool quick = !m.fullCal;
  String step = quick ? String("Hazırlan") : String(std::min<int>(st, KCS_DONE - 1) + 1) + "/12 · " + klCalTitle(st);
  if (st == KCS_DONE) step = "Hazır!";
  if (!quick && st >= KCS_RIGHT && st < KCS_CW) step += rp ? " (2/2)" : " (1/2)";
  text(fit(step, F_MD, 276), 160, 62, F_MD, st == KCS_DONE ? rgbn(110, 220, 130) : KL_GOLD, grayn(0x0e), MC_DATUM);
  if (ret) {  // önce kolu ortaya getir: geri getirmek sıradaki yön sanılmasın
    text("Ortaya getir ve bekle", 160, 96, F_MD, C_TEXT, grayn(0x0e), MC_DATUM);
    text("Kılıcı hazır duruşa getir, kıpırdatma", 160, 120, F_XS, C_TEXT3, grayn(0x0e), MC_DATUM);
  } else {
    auto ls = wrapText(rp && st >= KCS_RIGHT && st < KCS_CW ? "Aynı yöne bir kez daha savur: iki savurma benzerse öğrenirim."
                                                            : klCalHelp(st), F_SM, 260, 3);
    for (size_t i = 0; i < ls.size(); i++) text(ls[i], 160, 92 + i * 19, F_SM, C_TEXT, grayn(0x0e), MC_DATUM);
    if (st >= KCS_RIGHT && st <= KCS_CCW) {
      tft.fillCircle(160, 174, 30, grayn(0x18));
      klArrowIcon((int8_t)(st - KCS_RIGHT), 136, 150, 48, KL_GOLD, grayn(0x18));
    }
  }
  if (KC->calRetry && !ret)
    text(st >= KCS_CW ? "Tam bir daire çiz (ve doğru yöne)" : "Savurmalar tutmadı: baştan, aynı yöne belirgin savur", 160,
         220, F_XS, KL_RED, grayn(0x0e), MC_DATUM);
}
static void klCalBar(int y = 168) {  // sabit durma ya da ortaya gelme ilerlemesi
  KlMotion& m = KC->m;
  if (!m.calibrating) return;
  bool ret = m.calReturn && m.calStep >= KCS_RIGHT;
  if (!ret && m.calStep != KCS_READY && m.calStep != KCS_SHIELD) return;
  uint32_t need = ret ? 300 : m.calStep == KCS_READY ? 700 : 500, el = m.calStill ? m.lastT - m.calStill : 0;
  uint8_t pct = (uint8_t)std::min<uint32_t>(100, el * 100 / need);
  uint8_t near = 0;
  if (ret && !pct) {  // ne kadar yakın: açı küçüldükçe çubuk dolar (yeşil eşik)
    float a = m.centerAng();
    near = (uint8_t)std::max(0.0f, std::min(100.0f, (1.2f - a) / (1.2f - 0.42f) * 100));
  }
  uint8_t key = pct ? pct : (uint8_t)(101 + near / 5);
  if (key == KC->calBar) return;
  KC->calBar = key;
  tft.fillRoundRect(60, y, 200, 12, 6, grayn(0x18));
  if (pct) tft.fillRoundRect(60, y, std::max(12, 200 * pct / 100), 12, 6, ret ? rgbn(110, 220, 130) : KL_GOLD);
  else if (near) tft.fillRoundRect(60, y, std::max(12, 200 * near / 100), 12, 6, near >= 100 ? rgbn(110, 220, 130) : grayn(0x50));
  tft.fillRect(70, y + 16, 180, 14, grayn(0x0e));
  const char* lab = pct ? "Kıpırdama…" : ret ? (near >= 100 ? "Ortada · dur" : "Ortaya yaklaştır") : "Bekleniyor";
  text(lab, 160, y + 23, F_XS, C_TEXT3, grayn(0x0e), MC_DATUM);
}

static void klTestDraw(bool full) {
  if (full) {
    tft.fillScreen(C_BG);
    klBackMark();
    text("Hareket testi", 160, 16, F_MD, KL_GOLD, C_BG, MC_DATUM);
    text("Savur, daire çiz (halka), iki kez aşağı (sarsıntı). Dik: kalkan.", 160, 40, F_XS, C_TEXT3, C_BG, MC_DATUM);
  }
  if (!full && !KC->tDirty) return;
  KC->tDirty = false;
  tft.fillRect(0, 52, SCR_W, SCR_H - 52, C_BG);
  bool fresh = KC->tDir >= 0 && millis() - KC->tAt < 700;
  uint16_t cbg = fresh ? (KC->tWeak ? grayn(0x24) : rgbn(60, 46, 20)) : grayn(0x14);
  tft.fillCircle(70, 118, 46, cbg);
  if (KC->tDir >= 0) klArrowIcon(KC->tDir, 40, 88, 60, fresh ? KL_GOLD : C_TEXT3, cbg);
  String lab = KC->tDir >= 0 ? String(KL_DIRNAME[KC->tDir]) + (KC->tWeak ? " (geri?)" : "") : "Savur";
  if (fresh && KC->tSlam) lab = "Yer sarsıntısı!";
  else if (fresh && (KC->tDir == KD_CW || KC->tDir == KD_CCW)) lab = String(KL_DIRNAME[KC->tDir]) + " · alev halkası";
  text(lab, 70, 180, F_SM, C_TEXT, C_BG, MC_DATUM);
  // şablon benzerlikleri (8 yön) ve sayılar (daireler dahil)
  for (int d = 0; d < 8; d++) {
    int y = 58 + d * 17;
    float c = KC->m.lastCos[d];
    text(KL_DIRNAME[d], 130, y + 6, F_XS, C_TEXT2, C_BG, ML_DATUM);
    tft.fillRect(186, y + 2, 92, 8, grayn(0x18));
    int w = (int)(fmaxf(0, c) * 92);
    if (w) tft.fillRect(186, y + 2, w, 8, d == KC->tDir ? KL_GOLD : grayn(0x50));
    text(String(KC->tCount[d]), 312, y + 6, F_XS, C_TEXT3, C_BG, MR_DATUM);
  }
  text("Daire: saat " + String(KC->tCount[KD_CW]) + " · ters " + String(KC->tCount[KD_CCW]), 130, 200, F_XS, C_TEXT2, C_BG,
       ML_DATUM);
  tft.fillRoundRect(14, 194, 110, 22, 6, KC->tShield ? rgbn(30, 60, 120) : grayn(0x14));
  text(KC->tShield ? "Kalkan kalkık" : "Kalkan aşağıda", 69, 205, F_XS, KC->tShield ? KL_BLUE : C_TEXT3,
       KC->tShield ? rgbn(30, 60, 120) : grayn(0x14), MC_DATUM);
  if (KLL)
    text(String(KLL->hz) + " örnek/sn · kayıp %" + String(KLL->lossPct) + " · güven %" + String(KC->tConf), 160, 230, F_XS,
         C_TEXT3, C_BG, MC_DATUM);
}

// Oyun üstü yazılar (sahne o sırada donar)
static void klCard(int x, int y, int w, uint8_t c, bool sel);
static void klShopDraw();
static void klOverlayDraw() {
  KlGame& g = KC->g;
  switch (KC->ov) {
    case KO_READY: {
      bool boss = g.bossWave(g.wave), fresh = g.wave > 1 && g.wave % 5 == 1;  // yeni bölgenin ilk dalgası
      klPanel(40, fresh ? 78 : 92, 240, fresh ? 90 : 62);
      int y0 = fresh ? 98 : 112;
      if (fresh) {
        text(KL_REGION_NAME[g.region()], 160, y0, F_MD, KL_GOLD, grayn(0x0e), MC_DATUM);
        text("Dalga " + String(g.wave) + " · düşmanlar güçlendi", 160, y0 + 22, F_XS, C_TEXT2, grayn(0x0e), MC_DATUM);
        y0 += 22;
      } else
        text(boss ? String(KL_KNIGHT_NAME[g.region()]) : "Dalga " + String(g.wave), 160, y0, F_MD, boss ? KL_RED : KL_GOLD,
             grayn(0x0e), MC_DATUM);
      String sub = "Okların yönünde kes";
      if (boss) sub = String(g.kn.seqN) + " yönlü kombo · kılıcını kaldırınca kalkan";
      else if (fresh) {
        static const char* const RS[KR_N] = {"", "Goblin ve okçu çok · sis koyu", "Ork ve kalkanlı muhafız çok",
                                             "Yarasa sürüleri ve seçkinler"};
        sub = RS[g.region()];
      } else if (g.wave == 1) sub = "Okların yönünde kes · menzile girenin gözleri yanar";
      else if (g.wave == 3) sub = "Goblin geliyor: oku son anda değişir";
      else if (g.wave == 4) sub = "Okçu: okunu oku yönünde savuştur ya da kalkan";
      else if (g.wave == 6) sub = "Ork: önce aşağı kes, kalkanı düşsün";
      else if (g.wave == 7) sub = "Muhafız: iki vuruş · çapraz oklar başladı";
      else if (g.wave == 8) sub = "Yarasalar: yukarı kes ya da daire çiz";
      else if (g.wave == 2) sub = "Daire çiz: alev halkası (bekleme süreli)";
      else if (g.wave == 12) sub = "Mor parıltılı düşman seçkin: bol altın";
      text(fit(sub, F_XS, 224), 160, y0 + 26, F_XS, C_TEXT2, grayn(0x0e), MC_DATUM);
      break;
    }
    case KO_SHOP:
      klShopDraw();
      break;
    case KO_CARDS:
      KC->hLink = klLinked();
      if (KC->touch || !klLinked()) {
        klPanel(8, 26, 304, 210);
        text("Sandık açıldı", 160, 42, F_MD, KL_GOLD, grayn(0x0e), MC_DATUM);
        for (int i = 0; i < 3; i++) klCard(16, 60 + i * 58, 288, g.offer[i], false);
      } else {
        klPanel(40, 100, 240, 44);  // istendiği gibi yalnız bu yazı: seçim telefonda
        text("Sandık açıldı", 160, 122, F_MD, KL_GOLD, grayn(0x0e), MC_DATUM);
      }
      break;
    case KO_PAUSE:
      klPanel(40, 70, 240, 110);
      text("Duraklatıldı", 160, 92, F_MD, KL_GOLD, grayn(0x0e), MC_DATUM);
      button(56, 116, 100, 40, "Devam", B_PRIMARY, I_PLAY);
      button(164, 116, 100, 40, "Menü", B_NORMAL);
      // son oyun saniyesinin kare hızı: cihazda akıcılığı ölçmek için
      text(String(KC->fps) + " fps · ort " + String((KC->usAvg + 500) / 1000) + " ms · en uzun " +
               String((KC->fmaxShow + 500) / 1000) + " ms",
           160, 166, F_XS, C_TEXT3, grayn(0x0e), MC_DATUM);
      break;
    case KO_LINK: {
      klPanel(24, 62, 272, 132);
      text("Telefon bağlantısı koptu", 160, 84, F_MD, KL_RED, grayn(0x0e), MC_DATUM);
      text("Telefonda uygulamayı aç; aynı Wi-Fi", 160, 106, F_XS, C_TEXT2, grayn(0x0e), MC_DATUM);
      bool ok = klLinked();
      button(40, 132, 112, 44, ok ? "Devam" : "Bekleniyor", ok ? B_PRIMARY : B_DISABLED);
      button(168, 132, 112, 44, "Ekranla oyna", B_NORMAL);
      break;
    }
    case KO_OVER: {
      klPanel(24, 34, 272, 196);
      text("Oyun bitti", 160, 54, F_MD, KL_RED, grayn(0x0e), MC_DATUM);
      text(klFmt(g.score), 160, 84, F_LG, g.newBest ? KL_GOLD : C_TEXT, grayn(0x0e), MC_DATUM);
      text(g.newBest ? "Yeni rekor!" : "Rekor " + klFmt(klBestScore()), 160, 108, F_SM, g.newBest ? KL_GOLD : C_TEXT3,
           grayn(0x0e), MC_DATUM);
      String s1 = "Dalga " + String(g.wave) + " · " + String(g.kills) + " düşman · en çok x" + String(g.bestMult);
      text(fit(s1, F_XS, 250), 160, 130, F_XS, C_TEXT2, grayn(0x0e), MC_DATUM);
      String s2 = String(g.blocks) + " engel · " + String(g.parries) + " savuşturma · " + String(g.misses) + " ıska · " +
                  KL_DIFF_NAME[g.diff % 3];
      text(fit(s2, F_XS, 250), 160, 146, F_XS, C_TEXT3, grayn(0x0e), MC_DATUM);
      button(40, 168, 112, 44, "Yeni oyun", B_PRIMARY);
      button(168, 168, 112, 44, "Menü", B_NORMAL);
      break;
    }
    case KO_PREP: {
      klPanel(30, 72, 260, 112);
      text("Hazırlan", 160, 92, F_MD, KL_GOLD, grayn(0x0e), MC_DATUM);
      text("Telefonu kılıç gibi tut, kıpırdatma", 160, 118, F_XS, C_TEXT2, grayn(0x0e), MC_DATUM);
      KC->calBar = 0xFF;
      break;
    }
    case KO_NONE:
      break;
  }
  KC->ovShown = KC->ov;
  // kahraman yalnız duran ekranlarda görünür (oyun akarken çizime karışmaz)
  if (KC->ov == KO_OVER) occClear(30, 62, 76, 60), heroStage(30, 62, 106, 121, grayn(0x0e));
  else if (KC->ov == KO_PAUSE) occClear(46, 80, 58, 36), heroStage(46, 80, 104, 116, grayn(0x0e));
  else heroStageOff();
}
static const char* const KL_CARD_NAME[KK_N] = {"Alevli kılıç", "Can iksiri", "Zaman büyüsü", "Ruh kalkanı", "Kan bağı",
                                               "Altın kesesi", "Ruh taşı", "Ejder yüreği", "Çeviklik", "Kutsal kılıç",
                                               "Gölge adımı"};
static const char* const KL_CARD_PLUS[KK_N] = {"Bir kesme yan yana iki düşmanı vurur", "Bir kalp geri gelir",
                                                "Düşmanlar bu dalga yavaşlar", "Sıradaki hasarı kendiliğinden engeller",
                                                "Iska komboyu sıfırlamaz, bir kademe düşürür", "Altın kazanırsın",
                                                "Demircide kılıç yolu için", "Bir kalp yeri daha, kalpler dolar",
                                                "Büyüler hemen hazır, bekleme yarıya iner", "Skor iki kat, kesme yanındakini de vurur",
                                                "Iska komboyu hiç bozmaz"};
static const char* const KL_CARD_MINUS[KK_N] = {"Kalkan daha kısa sürer", "Bu dalga kombo puanı yok",
                                                 "Bu dalga skor yarı yarıya", "Sonraki dalgada bir düşman fazla",
                                                 "En yüksek çarpan x3'te kalır", "Bedeli yok", "Bedeli yok", "Bedeli yok",
                                                 "Kalkan daha kısa sürer", "Bedeli yok", "En yüksek çarpan x3'te kalır"};
static const uint16_t KL_RAR_COL[4] = {rgbn(170, 130, 90), rgbn(190, 200, 215), rgbn(190, 110, 255), rgbn(255, 200, 60)};
static const char* const KL_RAR_NAME[4] = {"sıradan", "nadir", "destansı", "efsanevi"};
static const char* const KL_SHOP_NAME[KSH_N] = {"Zırh", "Alev yolu", "Buz yolu", "Şimşek yolu", "Alev halkası",
                                                "Yer sarsıntısı", "İksir"};
static const char* const KL_SHOP_DESC[KSH_N] = {"+1 kalp yeri", "kesme yanındakileri yakar", "yakındakiler donar",
                                                "şimşek başka düşmana sıçrar", "daire: çevreyi yakar",
                                                "iki kez aşağı: geri savurur", "bir kalp"};
// Demirci: dokunmatikte (ya da telefon yokken) burada alınır; telefon bağlıysa alışveriş telefonda
static void klShopRow(int i) {
  KlGame& g = KC->g;
  int y = 52 + i * 22;
  bool ok = g.canBuy((uint8_t)i), locked = g.pathLocked((uint8_t)i);
  uint8_t lv = g.shopLv[i];
  uint16_t bg = grayn(0x16);
  tft.fillRoundRect(14, y, 292, 20, 5, bg);
  text(KL_SHOP_NAME[i], 20, y + 10, F_XS, locked ? C_TEXT3 : ok ? KL_GOLD : C_TEXT2, bg, ML_DATUM);
  if (i != KSH_POTION)
    for (int k = 0; k < 3; k++) tft.fillCircle(104 + k * 8, y + 10, 2, k < lv ? KL_GOLD : grayn(0x40));
  text(fit(KL_SHOP_DESC[i], F_XS, 116), 132, y + 10, F_XS, C_TEXT3, bg, ML_DATUM);
  String pr;
  if (locked) pr = "kapalı";
  else if (i != KSH_POTION && lv >= 3) pr = "tam";
  else {
    uint8_t l = i == KSH_POTION ? 0 : lv;
    pr = String(KL_SHOP_GOLD[i][l]) + "a";
    if (KL_SHOP_SOUL[i][l]) pr += " " + String(KL_SHOP_SOUL[i][l]) + "r";
  }
  text(pr, 300, y + 10, F_XS, ok ? rgbn(255, 214, 90) : C_TEXT3, bg, MR_DATUM);
}
static void klShopDraw() {
  KlGame& g = KC->g;
  KC->hLink = klLinked();
  String purse = String(g.gold) + " altın · " + String(g.souls) + " ruh taşı";
  if (KC->touch || !klLinked()) {
    klPanel(8, 24, 304, 212);
    text("Demirci", 20, 38, F_MD, KL_GOLD, grayn(0x0e), ML_DATUM);
    text(purse, 300, 38, F_XS, rgbn(255, 214, 90), grayn(0x0e), MR_DATUM);
    for (int i = 0; i < KSH_N; i++) klShopRow(i);
    button(110, 206, 100, 26, "Devam", B_PRIMARY);
  } else {
    klPanel(40, 86, 240, 84);
    text("Demirci", 160, 104, F_MD, KL_GOLD, grayn(0x0e), MC_DATUM);
    text("Alışveriş telefonda · " + purse, 160, 126, F_XS, C_TEXT2, grayn(0x0e), MC_DATUM);
    button(110, 138, 100, 26, "Devam", B_NORMAL);
  }
}
static void klCard(int x, int y, int w, uint8_t c, bool sel) {
  uint16_t bg = sel ? rgbn(60, 46, 20) : grayn(0x16);
  uint8_t rr = KL_CARD_RAR[c % KK_N];
  tft.fillRoundRect(x, y, w, 52, 8, bg);
  tft.drawRoundRect(x, y, w, 52, 8, sel ? KL_GOLD : KL_RAR_COL[rr]);
  tft.fillRoundRect(x + 2, y + 6, 4, 40, 2, KL_RAR_COL[rr]);  // nadirlik şeridi
  text(KL_CARD_NAME[c], x + 10, y + 11, F_SM, KL_GOLD, bg, ML_DATUM);
  text(KL_RAR_NAME[rr], x + w - 10, y + 11, F_XS, KL_RAR_COL[rr], bg, MR_DATUM);
  text(fit(String("+ ") + KL_CARD_PLUS[c], F_XS, w - 16), x + 10, y + 28, F_XS, rgbn(120, 220, 140), bg, ML_DATUM);
  text(fit(String("− ") + KL_CARD_MINUS[c], F_XS, w - 16), x + 10, y + 42, F_XS, rgbn(240, 110, 100), bg, ML_DATUM);
}

// ---------------------------------------------------------------------------
// Akış
// ---------------------------------------------------------------------------
static void klCineReset() {
  KC->cineBar = 0;
  KC->cineText = false;
  KG->clipTop = KL_SY0;
  KG->clipBot = SCR_H;
}
static void klShowMenu() {
  KG->arm->on = false;
  klCineReset();
  KC->scr = KW_MENU;
  KC->ov = KO_NONE;
  KC->m.calibrating = false;
  klMenuDraw();
}
static void klStartCal(bool thenPlay) {
  KC->scr = KW_CAL;
  KC->startAfterCal = thenPlay;
  KC->calRetry = false;
  KC->calShownStep = 0xFF;
  KC->m.reset();
  KC->m.startCal(true);
  KC->calDoneAt = 0;
  klCalDraw(true);
}
static void klBeginGame() {  // asıl oyun başlar (hazırlıktan sonra)
  KlGame& g = KC->g;
  g.best = klBestScore();
  g.diff = KC->diff;
  g.start();
  KC->ov = KO_READY;
  KC->ovShown = 0xFF;
  KG->full = true;
  KG->partN = 0;
  KC->lastMs = millis();
}
static void klPlay(bool touch) {
  KC->touch = touch;
  KC->scr = KW_GAME;
  uint8_t sw = KG->arm->sword;
  klArmReset(*KG->arm);
  KG->arm->sword = sw;
  klCineReset();
  KG->arm->on = true;
  KC->synDir = KD_NONE;
  KC->g.phase = KP_MENU;
  KC->hHearts = 99;
  KG->full = true;
  if (touch) {
    klBeginGame();
    return;
  }
  // kısa hazırlık: duruşu ve jiroskop sapmasını tazele
  KC->m.reset();
  KC->m.startCal(false);
  KC->ov = KO_PREP;
  KC->ovShown = 0xFF;
}
static void klPause(uint8_t why) {
  KlGame& g = KC->g;
  if (g.phase == KP_PLAY || g.phase == KP_READY) KC->pausedFrom = g.phase;
  g.phase = KP_PAUSE;
  g.shield(false);
  KC->ov = why;
  KC->ovShown = 0xFF;
}
static void klResume() {
  KC->g.phase = KC->pausedFrom;
  KC->ov = KC->g.phase == KP_READY ? KO_READY : KO_NONE;
  KC->ovShown = 0xFF;
  KG->full = true;
  KC->lastMs = millis();
}

// Olaylar: LED ve telefon (durum paketi her yeni olayda hemen gider)
static void klLedFor(const KlEv& e) {
  switch (e.code) {
    case KE_KILL:
    case KE_BOSS_STEP: sysLedPulse(255, 170, 50, 70); break;
    case KE_SHIELD_BREAK: sysLedPulse(255, 110, 30, 100); break;
    case KE_HURT: sysLedPulse(255, 0, 0, 360); break;
    case KE_BLOCK: e.val ? sysLedPulse(120, 230, 255, 240) : sysLedPulse(30, 100, 255, 220); break;
    case KE_COMBO: sysLedPulse(200, 60, 255, 170); break;
    case KE_BOSS_WARN: sysLedPulse(255, 80, 0, 200); break;
    case KE_BOSS_DOWN: sysLedPulse(255, 220, 120, 500); break;
    case KE_OVER: sysLedPulse(160, 0, 0, 700); break;
    case KE_CUT: sysLedPulse(120, 100, 60, 50); break;
    case KE_RING: sysLedPulse(255, 90, 10, 380); break;
    case KE_SLAM: sysLedPulse(180, 140, 90, 320); break;
    case KE_PARRY: sysLedPulse(140, 220, 255, 90); break;
    case KE_FREEZE: sysLedPulse(150, 220, 255, 200); break;
    case KE_CHAIN: sysLedPulse(230, 230, 255, 120); break;
    case KE_ELITE: sysLedPulse(170, 80, 255, 160); break;
    case KE_REGION: sysLedPulse(255, 200, 120, 500); break;
  }
}
static void klEvents() {
  KlGame& g = KC->g;
  bool fresh = false;
  for (int i = 0; i < g.evN; i++) {
    const KlEv& e = g.ev[i];
    if ((int16_t)(e.seq - KC->ledEv) <= 0) continue;
    KC->ledEv = e.seq;
    klLedFor(e);
    fresh = true;
  }
  uint32_t now = millis();
  if (KLL && KLL->peerPort && (fresh || now - KC->lastSend >= 100)) {
    KC->lastSend = now;
    uint8_t ph = KC->scr == KW_MENU ? KP_MENU : KC->scr == KW_CAL ? KP_CAL : KC->scr == KW_TEST ? KP_TEST : g.phase;
    if (KC->scr == KW_GAME && KC->ov == KO_PREP) ph = KP_CAL;
    uint8_t cs = KC->m.calibrating ? KC->m.calStep : KCS_DONE;
    if (g.phase == KP_SHOP && KC->scr == KW_GAME) ph = KP_SHOP;
    klSendState(g, ph, cs, KC->m.calibrating && KC->m.calReturn ? KF_CALRET : 0, KC->m.calibrating ? KC->m.calRep : 0);
  }
}

// Hareket olayları
static void klMotionEvent(const KlMotEvent& e) {
  KlGame& g = KC->g;
  switch (KC->scr) {
    case KW_CAL:
      if (e.type == KM_CAL_STEP) {
        KC->calRetry = false;
        g.event(KE_CAL_OK, (uint8_t)e.dir);
        if (KC->m.calOk() && !KC->m.calibrating) {
          klSaveCal();
          KC->calDoneAt = millis();
        }
        klCalDraw(false);
      } else if (e.type == KM_CAL_REP) {  // adımın ilk savurması alındı: bir daha
        KC->calRetry = false;
        g.event(KE_CAL_OK, (uint8_t)e.dir);
        klCalDraw(false);
      } else if (e.type == KM_CAL_RETRY) {
        KC->calRetry = true;
        g.event(KE_CAL_RETRY, (uint8_t)e.dir);
        KC->calShownStep = 0xFF;
        klCalDraw(false);
      }
      break;
    case KW_TEST:
      if (e.type == KM_SWING) {
        uint32_t nw = millis();
        KC->tSlam = e.dir == KD_DOWN && !e.weak && KC->tLastDown && nw - KC->tLastDown < 650;
        if (e.dir == KD_DOWN && !e.weak) KC->tLastDown = KC->tSlam ? 0 : nw;
        if (KC->tSlam) g.event(KE_SLAM, 0);
        KC->tDir = e.dir;
        KC->tAt = nw;
        KC->tConf = e.conf;
        KC->tWeak = e.weak;
        if (!e.weak) KC->tCount[e.dir]++;
        g.event(KE_CUT, (uint8_t)KN_SKEL);
      } else if (e.type == KM_CIRCLE) {
        KC->tDir = e.dir;
        KC->tAt = millis();
        KC->tConf = 100;
        KC->tWeak = false;
        KC->tSlam = false;
        KC->tCount[e.dir]++;
        g.event(KE_WHIRL, 0);
      } else if (e.type == KM_SHIELD_ON || e.type == KM_SHIELD_OFF) {
        KC->tShield = e.type == KM_SHIELD_ON;
        if (KC->tShield) g.event(KE_SHIELD_UP);
      }
      KC->tDirty = true;
      break;
    case KW_GAME:
      if (KC->ov == KO_PREP) {
        if (e.type == KM_CAL_STEP) klBeginGame();
        break;
      }
      if (e.type == KM_SWING) g.swing(e.dir, e.weak, e.quick, e.cosq);
      else if (e.type == KM_CIRCLE) g.circle(e.dir);
      else if (e.type == KM_SHIELD_ON) g.shield(true);
      else if (e.type == KM_SHIELD_OFF) g.shield(false);
      break;
  }
}
static void klPumpMotion() {
  KlSample s;
  int n = 0;
  while (n < 120 && klNextSample(s)) {
    n++;
    KlVec w{s.g[0] / 1000.0f, s.g[1] / 1000.0f, s.g[2] / 1000.0f}, a{s.a[0] / 1000.0f, s.a[1] / 1000.0f, s.a[2] / 1000.0f};
    if (KC->scr == KW_MENU) continue;  // menüde örnekler atılır
    KC->m.sample(s.t, w, a);
    KlMotEvent e;
    while (KC->m.pop(e)) klMotionEvent(e);
  }
}

// Şövalye girişi: sinema şeritleri açılır (sahne aralarına çizilir), adı ve kaçıncı gelişi yazılır
static void klCineBars(const KlGame& g) {
  uint8_t bar = 0;
  if (g.cinematic()) {
    uint32_t el = g.gt + KL_CINE_MS - g.readyUntil, left = g.readyUntil - g.gt;
    bar = (uint8_t)std::min<uint32_t>(26, std::min(el, left) / 11);
  }
  if (bar == KC->cineBar) return;
  if (bar < KC->cineBar) KG->full = true;  // şerit çekiliyor: açılan yer sahneyle dolsun
  KC->cineBar = bar;
  KC->cineText = false;
  KG->clipTop = (int16_t)(KL_SY0 + bar);
  KG->clipBot = (int16_t)(SCR_H - bar);
  if (bar) {
    tft.fillRect(0, KL_SY0, SCR_W, bar, TFT_BLACK);
    tft.fillRect(0, SCR_H - bar, SCR_W, bar, TFT_BLACK);
  }
}
static void klCineText(const KlGame& g, bool full) {
  if (KC->cineBar < 26 || (KC->cineText && !full)) return;
  KC->cineText = true;
  text(KL_KNIGHT_NAME[g.kn.region % KR_N], 160, SCR_H - 13, F_MD, KL_GOLD, TFT_BLACK, MC_DATUM);
  String sub = String(g.kn.appear) + ". geliş · " + String(g.kn.hpMax) + " can" +
               (g.kn.appear >= 3 ? " · daire ister" : g.kn.appear >= 2 ? " · çapraz ister" : "");
  text(sub, 160, KL_SY0 + 13, F_XS, C_TEXT2, TFT_BLACK, MC_DATUM);
}

// Ekrandaki kılıcın hedefi: telefonla oynarken telefonun duruşu (son açısal hızla birkaç ms ileri kestirilir:
// paketler arası boşluk ve kare gecikmesi dolar, dönüş kesik kesik görünmez); kılıcın yassı yüzü de telefonun
// kendi ekseni etrafındaki dönüşünü izler. Ekranla oynarken kaydırmanın yapay savuruşu.
static void klArmTarget(uint32_t now) {
  KlArm& A = *KG->arm;
  float t[3] = {0.03f * sinf(now * 0.0013f), 0.03f * sinf(now * 0.0021f), 1};  // hafif nefes
  float sd[3] = {1, 0, 0};
  bool haveSide = false;
  if (!KC->touch && KC->m.tracking && KC->m.calOk()) {
    float ahead = 14.0f;  // kare gecikmesi
    if (KLL && KLL->lastSampleAt) ahead += (float)std::min<uint32_t>(40, now - KLL->lastSampleAt);
    KlVec b = KC->m.predict(KC->m.blade(), ahead);
    if (klLen(b) > 0.5f) t[0] = b.x, t[1] = b.y, t[2] = b.z;
    KlVec r = KC->m.predict(KC->m.bladeSide(), ahead);
    if (klLen(r) > 0.5f) sd[0] = r.x, sd[1] = r.y, sd[2] = r.z, haveSide = true;
  } else if (KC->touch) {
    static const float DV[8][3] = {{0.9f, 0, 0.45f}, {-0.9f, 0, 0.45f}, {0, 0.92f, 0.4f}, {0, -0.8f, 0.6f},
                                   {0.65f, 0.65f, 0.4f}, {-0.65f, 0.65f, 0.4f}, {0.65f, -0.55f, 0.5f}, {-0.65f, -0.55f, 0.5f}};
    if (KC->tShieldOn) t[0] = 0.05f, t[1] = 0.95f, t[2] = 0.3f;
    if (KC->synDir >= 0 && KC->synDir < 8) {
      if (now - KC->synAt < 150) memcpy(t, DV[KC->synDir], sizeof t);
      else KC->synDir = KD_NONE;
    }
    // yapay yüz: savururken bilek döner (kılıcın ağzı kesme yönüne), dururken yassı yüzü hafif görünür
    float roll = KC->synDir >= 0 ? 1.2f * (1 - (now - KC->synAt) / 150.0f) : 0.35f * sinf(now * 0.0009f);
    sd[0] = cosf(roll), sd[1] = 0, sd[2] = -sinf(roll);
    haveSide = true;
  }
  float l = sqrtf(t[0] * t[0] + t[1] * t[1] + t[2] * t[2]);
  for (int i = 0; i < 3; i++) A.tgt[i] = t[i] / l;
  if (haveSide) memcpy(A.sideTgt, sd, sizeof sd);
}

// ---------------------------------------------------------------------------
// Uygulama kancaları
// ---------------------------------------------------------------------------
static uint32_t gkRetryUntil = 0;  // bulut bağlantısı kapanıp bellek boşalana dek yeniden dene
static bool gkAlloc() {
  // ~25 KB: çizici tabloları ve bant (en büyük parça) + oyun + bağlantı (+ UDP görevi)
  if (!memAsk(MJ_GAME, sizeof(KlGfx) + sizeof(KlArm) + sizeof(KlCtx) + sizeof(KlLink) + 6144, sizeof(KlGfx), nullptr))
    return false;
  KC = new (std::nothrow) KlCtx();
  KG = KC ? new (std::nothrow) KlGfx() : nullptr;
  KlArm* arm = KG ? new (std::nothrow) KlArm() : nullptr;
  if (!KC || !KG || !arm) {
    delete arm;
    delete KC;
    delete KG;
    KC = nullptr;
    KG = nullptr;
    return false;
  }
  KG->arm = arm;
  arm->sword = klLoadSword();
  KC->diff = klLoadDiff();
  KG->toneLv = klLoadTone();
  KC->g.rand = klRand;
  KC->g.nowMs = klNow;
  klLoadCal();
  KC->g.best = klBestScore();
  klGfxInit();
  if (wifiConnected()) klNetOpen();
  sysLedQuiet(true);
  KC->lastMs = millis();
  return true;
}
static void gkOpen() {
  heroGameOpen();
  heroStageOff();
  if (KC) return;
  netHold |= HOLD_GAME;  // önce bulut bırakır (canlı bağlantının belleği), sonra ayırırız
  gkRetryUntil = 0;
  if (!gkAlloc()) gkRetryUntil = millis() + 5000;
}
static void gkClose() {
  gkRetryUntil = 0;
  if (KC && KC->g.score > klBestScore()) klSaveBest(KC->g.score);
  klNetClose();
  if (KG) delete KG->arm;
  klToneT = nullptr;  // tablo çiziciyle gider
  delete KG;
  KG = nullptr;
  delete KC;
  KC = nullptr;
  netHold &= ~HOLD_GAME;
  sysLedQuiet(false);
}

static void gkDraw(bool full) {
  if (!KC) {
    tft.fillScreen(C_BG);
    klBackMark();
    if (gkRetryUntil) {
      text("Hazırlanıyor…", 160, 120, F_SM, C_TEXT2, C_BG, MC_DATUM);
      return;
    }
    text("Gölge Kılıcı için bellek yetmedi", 160, 110, F_SM, C_TEXT, C_BG, MC_DATUM);
    text("Açık uygulamaları kapatıp yeniden dene", 160, 134, F_XS, C_TEXT3, C_BG, MC_DATUM);
    return;
  }
  switch (KC->scr) {
    case KW_MENU: klMenuDraw(); break;
    case KW_CAL: klCalDraw(true); break;
    case KW_TEST: klTestDraw(true); break;
    case KW_GAME:
      KG->full = true;
      klFrame(KC->g, KC->ov != KO_NONE);
      klHud(true);
      KC->ovShown = 0xFF;
      if (KC->ov) klOverlayDraw();
      break;
  }
}

static void gkTap(int x, int y) {
  if (!KC) {
    if (x < 44 && y < 40) appExit();
    return;
  }
  KlGame& g = KC->g;
  bool corner = x < 44 && y < 36;
  switch (KC->scr) {
    case KW_MENU:
      if (corner) {
        appExit();
        return;
      }
      if (x >= 148 && y >= 78 && y < 106) {  // zorluk
        KC->diff = (uint8_t)std::min(2, (x - 150) / 49);
        klSaveDiff();
        klDiffChips();
        return;
      }
      if (x >= 46 && x < 94 && y >= 28 && y < 68) {  // ton
        klSetTone((uint8_t)((KG->toneLv + 1) % 3));
        klSaveTone();
        klMenuDraw();
        return;
      }
      if (x >= 264 && y >= 28 && y < 68) {  // kılıç seçimi (üç görsel)
        KG->arm->sword = (uint8_t)((KG->arm->sword + 1) % 3);
        klSaveSword();
        klSwordChip();
        return;
      }
      if (y >= 148 && y < 186) {
        if (!klLinked()) return;
        if (!KC->m.calOk()) klStartCal(true);
        else klPlay(false);
      } else if (y >= 192 && y < 228) {
        if (x < 112) {
          if (klLinked()) klStartCal(false);
        } else if (x < 206) {
          if (klLinked() && KC->m.calOk()) {
            KC->scr = KW_TEST;
            KC->m.reset();
            KC->tDirty = true;
            klTestDraw(true);
          }
        } else klPlay(true);
      }
      return;
    case KW_CAL:
    case KW_TEST:
      if (corner) {
        if (KC->scr == KW_CAL && !KC->m.calOk()) klLoadCal();  // yarım kalan kalibrasyon eskiyi bozmasın
        KC->m.calibrating = false;
        klShowMenu();
      }
      return;
    case KW_GAME:
      break;
  }
  // oyun
  switch (KC->ov) {
    case KO_PAUSE:
      if (y >= 116 && y < 156) {
        if (x < 160) klResume();
        else {
          if (g.score > klBestScore()) klSaveBest(g.score);
          klShowMenu();
        }
      }
      return;
    case KO_LINK:
      if (y >= 132 && y < 176) {
        if (x < 160 && klLinked()) klResume();
        else if (x >= 160) {
          KC->touch = true;
          klResume();
        }
      }
      return;
    case KO_OVER:
      if (y >= 168 && y < 212) {
        if (x < 160) klPlay(KC->touch);
        else klShowMenu();
      }
      return;
    case KO_CARDS:
      KC->hLink = klLinked();
      if (KC->touch || !klLinked()) {
        for (int i = 0; i < 3; i++)
          if (y >= 60 + i * 58 && y < 112 + i * 58) {
            klCard(16, 60 + i * 58, 288, g.offer[i], true);
            g.pick(g.offerId, (uint8_t)i);
          }
      }
      return;
    case KO_SHOP:
      KC->hLink = klLinked();
      if (KC->touch || !klLinked()) {
        if (y >= 204 && y < 234 && x >= 100 && x < 220) g.shopDone(g.offerId);
        else
          for (int i = 0; i < KSH_N; i++)
            if (y >= 52 + i * 22 && y < 72 + i * 22 && g.buy(g.offerId, ++KC->shopSeq, (uint8_t)i)) {
              KC->ovShown = 0xFF;  // fiyatlar ve kalpler değişti
              KC->hHearts = 99;
            }
      } else if (y >= 136 && y < 166 && x >= 100 && x < 220)
        g.shopDone(g.offerId);
      return;
    case KO_PREP:
      if (y < KL_HUD + 20) {
        KC->m.calibrating = false;
        klShowMenu();
      }
      return;
    default:
      break;
  }
  if (y < KL_HUD) klPause(KO_PAUSE);  // gösterge şeridine dokun: duraklat
}

// Dokunmatik kip: kaydır = kesme, basılı tut = kalkan
static bool gkRaw(uint8_t ev, int x, int y) {
  if (!KC || KC->scr != KW_GAME || !KC->touch || KC->ov != KO_NONE) return false;
  KlGame& g = KC->g;
  if (ev == TE_DOWN) {
    if (y < KL_HUD) return false;  // duraklat dokunuşu
    KC->tCap = true;
    KC->tx0 = (int16_t)x;
    KC->ty0 = (int16_t)y;
    KC->tDownAt = millis();
    KC->tSwung = false;
    return true;
  }
  if (!KC->tCap) return false;
  if (ev == TE_MOVE) {
    int dx = x - KC->tx0, dy = y - KC->ty0;
    if (dx * dx + dy * dy >= 22 * 22) {
      // 8 yön: kaydırma açısına en yakın; benzerlikler açı farkının kosinüsü (hoşgörü oyunda)
      static const float DA[8] = {0, 180, 90, 270, 45, 135, 315, 225};  // derece, saat tersine, yukarı 90
      float ang = atan2f((float)-dy, (float)dx) * 57.2958f;
      int8_t cosq[8], d = 0;
      float bestC = -2;
      for (int k = 0; k < 8; k++) {
        float c = cosf((ang - DA[k]) / 57.2958f);
        cosq[k] = (int8_t)lroundf(c * 100);
        if (c > bestC) bestC = c, d = (int8_t)k;
      }
      if (g.wave < 7) d = abs(dx) > abs(dy) ? (dx > 0 ? KD_RIGHT : KD_LEFT) : (dy < 0 ? KD_UP : KD_DOWN);
      if (KC->tShieldOn) g.shield(false), KC->tShieldOn = false;
      KC->synDir = d;
      KC->synAt = millis();
      g.swing(d, false, true, cosq);
      KC->tSwung = true;
      KC->tx0 = (int16_t)x;  // aynı dokunuşta zikzak: her 22 px yeni kesme
      KC->ty0 = (int16_t)y;
      KC->tDownAt = millis();
    }
  } else if (ev == TE_UP) {
    KC->tCap = false;
    if (KC->tShieldOn) g.shield(false);
    KC->tShieldOn = false;
  }
  return true;
}
// El Laboratuvarı (telefon kamerası, Firebase üzerinden): "kes_<yön>" kesme, "kalkan" kısa kalkan,
// "daire_saat"/"daire_ters" daire. Oyun ekranında ve oyun akarken; true: hareket oyunda kullanıldı.
static bool klGesture(const char* name) {
  if (!KC || KC->scr != KW_GAME || KC->ov != KO_NONE) return false;
  KlGame& g = KC->g;
  if (!strncmp(name, "kes_", 4)) {
    static const char* const N[8] = {"sag", "sol", "yukari", "asagi", "sag_yukari", "sol_yukari", "sag_asagi", "sol_asagi"};
    const char* d = name + 4;
    int8_t dir = KD_NONE;
    for (int k = 0; k < 8; k++)
      if (!strcmp(d, N[k])) dir = (int8_t)k;
    if (dir < 0) return false;
    if (g.wave < 7 && dir >= 4) dir = (dir == KD_UR || dir == KD_DR) ? KD_RIGHT : KD_LEFT;  // çaprazlar sonra açılır
    if (KC->gShieldUntil) g.shield(false), KC->gShieldUntil = 0;
    KC->synDir = dir;
    KC->synAt = millis();
    g.swing(dir, false, true, nullptr);
    return true;
  }
  if (!strcmp(name, "kalkan")) {
    g.shield(true);
    KC->gShieldUntil = millis() + 900;
    return true;
  }
  if (!strcmp(name, "daire_saat") || !strcmp(name, "daire_ters")) {
    g.circle(name[6] == 's' ? KD_CW : KD_CCW);
    return true;
  }
  return false;
}

static void klTouchHold() {  // basılı ve kıpırdamıyorsa kalkan
  if (!KC->touch || !KC->tCap || KC->tShieldOn) return;
  if (millis() - KC->tDownAt >= 160) {
    KC->tShieldOn = true;
    KC->g.shield(true);
  }
}

static void gkTick() {
  if (!KC) {
    static uint32_t lastTry = 0;
    if (gkRetryUntil && millis() - lastTry > 250) {
      lastTry = millis();
      if (gkAlloc()) gkRetryUntil = 0, gkDraw(true);
      else if ((int32_t)(millis() - gkRetryUntil) > 0) gkRetryUntil = 0, gkDraw(true);
    }
    return;
  }
  uint32_t now = millis();
  uint32_t dt = now - KC->lastMs;
  KC->lastMs = now;
  KlGame& g = KC->g;
  // bağlantı
  klNetPoll();
  if (KLL) {
    klRateTick();
    if (KLL->helloNew) {
      KLL->helloNew = false;
      klSendWelcome(klBestScore());
    }
  }
  klPumpMotion();
  if (KC->scr != KW_MENU) {
    lastInteract = now;  // oynarken ekran kilitlenmez, gece kısılmaz
    wakeUntil = now + 30000;
  }
  switch (KC->scr) {
    case KW_MENU:
      if (!KLL && wifiConnected() && now - KC->lastHud > 2000) klNetOpen();  // Wi-Fi sonradan bağlandı
      if (klLinked() != KC->hLink) klMenuDraw();  // düğmeler de değişir
      else if (now - KC->lastHud > 2000) {
        KC->lastHud = now;
        klMenuStatus();
      }
      break;
    case KW_CAL:
      if (KC->m.calibrating && KC->m.calReturn != KC->calShownRet) klCalDraw(false);
      klCalBar();
      if (KC->calDoneAt && now - KC->calDoneAt > 1300) {
        KC->calDoneAt = 0;
        if (KC->startAfterCal) klPlay(false);
        else klShowMenu();
      }
      break;
    case KW_TEST:
      if (KC->tDir >= 0 && now - KC->tAt > 700 && now - KC->tAt < 800) KC->tDirty = true;
      klTestDraw(false);
      break;
    case KW_GAME: {
      if (KC->touch) klTouchHold();
      if (KC->gShieldUntil && (int32_t)(now - KC->gShieldUntil) >= 0) g.shield(false), KC->gShieldUntil = 0;
      // telefon koptu: oyun durur
      if (!KC->touch && (g.phase == KP_PLAY || g.phase == KP_READY) && KC->ov != KO_PREP) {
        if (!klLinked()) {
          if (!KC->linkLostAt) KC->linkLostAt = now;
          if (now - KC->linkLostAt > 1200) klPause(KO_LINK);
        } else KC->linkLostAt = 0;
      }
      if (KC->ov == KO_LINK && KC->ovShown == KO_LINK && klLinked() != KC->hLink) {
        KC->hLink = klLinked();
        klOverlayDraw();
      }
      // kart seçimi ve demirci telefondan
      if (g.phase == KP_CARDS && KLL && KLL->choiceId == g.offerId && KLL->choiceIdx >= 0) {
        g.pick((uint8_t)KLL->choiceId, (uint8_t)KLL->choiceIdx);
        KLL->choiceIdx = -1;
      }
      if (g.phase == KP_SHOP && KLL) {
        if (KLL->buySeq >= 0 && KLL->buyId == g.offerId) {
          if (g.buy((uint8_t)KLL->buyId, (uint8_t)KLL->buySeq, (uint8_t)KLL->buyItem)) KC->ovShown = 0xFF, KC->hHearts = 99;
          KLL->buySeq = -1;
        }
        if (KLL->shopDoneId == g.offerId) {
          KLL->shopDoneId = -1;
          g.shopDone(g.offerId);
        }
      }
      klArmTarget(now);
      uint8_t ph0 = g.phase;
      g.update(dt);
      // evre değişince üst yazı
      uint8_t want = KC->ov;
      if (KC->ov != KO_PAUSE && KC->ov != KO_LINK && KC->ov != KO_PREP) {
        want = g.phase == KP_READY ? KO_READY : g.phase == KP_CARDS ? KO_CARDS : g.phase == KP_SHOP ? KO_SHOP
               : g.phase == KP_OVER ? KO_OVER : KO_NONE;
        if (g.cinematic()) want = KO_NONE;  // şövalye girişi: sahne canlı, yazı şeritlerde
      }
      if (g.phase == KP_OVER && ph0 != KP_OVER) {
        if (g.newBest) klSaveBest(g.score);
        heroCheer(g.newBest ? HC_WIN : HC_LOSE);
        heroAddXp(std::min<int>(40, 5 + g.score / 200), "Gölge Kılıcı");  // kahraman da savaştan pay alır
      }
      if (want != KC->ov) {
        if (want == KO_NONE || KC->ov != KO_NONE) KG->full = true;  // yazı kalktı ya da değişti: sahne baştan
        KC->ov = want;
        KC->ovShown = 0xFF;
      }
      bool frozen = KC->ov != KO_NONE;
      if (KC->ov != KO_OVER && KC->ov != KO_PAUSE) heroStageOff();
      klCineBars(g);
      bool wasFull = KG->full;
      klFrame(g, frozen);
      klHud(wasFull);
      klCineText(g, wasFull);
      if (KC->ov && (KC->ovShown != KC->ov || wasFull)) klOverlayDraw();
      if (KC->ov == KO_PREP) klCalBar(144);
      if ((KC->ov == KO_CARDS || KC->ov == KO_SHOP) && KC->ovShown == KC->ov && !KC->touch && klLinked() != KC->hLink) {
        KC->hLink = klLinked();  // telefon gitti ya da geldi: kartlar CYD'de ya da telefonda
        KG->full = true;
        KC->ovShown = 0xFF;
      }
      // kare hızı
      KC->fpsN++;
      KC->usSum += KG->lastUs;
      if (KG->lastUs > KC->frameMax) KC->frameMax = KG->lastUs;
      if (now - KC->fpsAt >= 1000) {
        if (KC->ov != KO_PAUSE) {  // duraklatma ekranı son oyun saniyesini gösterir
          KC->fps = KC->fpsN;
          KC->fmaxShow = KC->frameMax;
          KC->usAvg = KC->fpsN ? KC->usSum / KC->fpsN : 0;
        }
        KC->fpsN = 0;
        KC->usSum = 0;
        KC->frameMax = 0;
        KC->fpsAt = now;
      }
      break;
    }
  }
  klEvents();
}

static bool gkBack() {
  if (!KC) return false;
  if (KC->scr == KW_GAME) {
    if (KC->ov == KO_NONE || KC->ov == KO_READY) {
      klPause(KO_PAUSE);
      return true;
    }
    klShowMenu();
    return true;
  }
  if (KC->scr != KW_MENU) {
    klShowMenu();
    return true;
  }
  return false;
}

static const App APP_KILIC = {"Gölge Kılıcı", "Gölge Kılıcı", I_SWORD, gkOpen, gkDraw, gkTap, nullptr, nullptr,
                              gkRaw, gkTick, gkBack, gkClose, true};
