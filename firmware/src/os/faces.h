#pragma once
// Görünüm: ana ekranın saat yüzleri, sağ üstteki kutucuk ve bekleme ekranı.
//   Saat yüzü (cfg.face): 0 dijital, 1 analog (küçük kadran ve rakamlar), 2 ince (yazıyla: "Saat üçü çeyrek geçiyor")
//   Kutucuk (cfg.tile): 0 hava, 1 Piyasa, 2 Oda Nöbetçisi, 3 Ağ Radarı, 4 SD'den resim/GIF, 5 Lua uygulaması
//   Bekleme ekranı (cfg.saver): ana ekranda cfg.saverMin dakika dokunulmazsa; 1 büyük saat, 2 analog,
//   3 kayan yazı, 4 resim/GIF. Dokununca kapanır (o dokunuş başka işe yaramaz).
#include "../ui/gif.h"

#ifndef DX_MUSIC
static int mkLoad(std::vector<MkItem>& out);  // sys/market.h
static void mkRefresh();
static bool phDrawJpg(File& f, int bx, int by, int bw, int bh);  // apps/photos.h
static bool phDrawBmp(File& f, int bx, int by, int bw, int bh);
#endif

// ============================================================================
// İnce saat: Türkçe söylenişiyle, 5 dakikaya yuvarlanır
// ============================================================================
static const char* const SAAT_YALIN[] = {"on iki", "bir", "iki", "üç", "dört", "beş", "altı", "yedi", "sekiz", "dokuz", "on", "on bir"};
static const char* const SAAT_I[] = {"on ikiyi", "biri", "ikiyi", "üçü", "dördü", "beşi", "altıyı", "yediyi", "sekizi", "dokuzu", "onu", "on biri"};
static const char* const SAAT_E[] = {"on ikiye", "bire", "ikiye", "üçe", "dörde", "beşe", "altıya", "yediye", "sekize", "dokuza", "ona", "on bire"};
static const char* const DK_SOZ[] = {"", "beş", "on", "çeyrek", "yirmi", "yirmi beş"};

static void wordClock(int h, int m, String& l1, String& l2) {
  int m5 = (m + 2) / 5 * 5;
  if (m5 == 60) m5 = 0, h++;
  int h12 = h % 12;
  if (m5 == 0) {
    l1 = String("Saat ") + SAAT_YALIN[h12];
    l2 = "tam";
  } else if (m5 == 30) {
    l1 = String("Saat ") + SAAT_YALIN[h12];
    l2 = "buçuk";
  } else if (m5 < 30) {
    l1 = String("Saat ") + SAAT_I[h12];
    l2 = String(DK_SOZ[m5 / 5]) + " geçiyor";
  } else {
    l1 = String("Saat ") + SAAT_E[(h12 + 1) % 12];
    l2 = String(DK_SOZ[(60 - m5) / 5]) + " var";
  }
}

// Kadran: akrep ve yelkovan (kalın, yumuşak kenarlı)
static void dialHands(int cx, int cy, int r, int h, int m, uint16_t hc, uint16_t mc, uint16_t bg) {
  float am = (m / 60.f) * 6.2832f, ah = ((h % 12) / 12.f + m / 720.f) * 6.2832f;
  tft.drawWideLine(cx, cy, cx + sinf(ah) * r * 0.55f, cy - cosf(ah) * r * 0.55f, r > 40 ? 7 : 3, hc, bg);
  tft.drawWideLine(cx, cy, cx + sinf(am) * r * 0.85f, cy - cosf(am) * r * 0.85f, r > 40 ? 4 : 2, mc, bg);
  tft.fillCircle(cx, cy, r > 40 ? 5 : 2, mc);
}
static void dialFace(int cx, int cy, int r, uint16_t col, uint16_t bg) {
  for (int i = 0; i < 60; i++) {
    bool big = i % 5 == 0;
    if (!big && r < 40) continue;
    float a = i * 6.2832f / 60;
    float r0 = r * (big ? 0.82f : 0.9f);
    tft.drawWideLine(cx + sinf(a) * r0, cy - cosf(a) * r0, cx + sinf(a) * r, cy - cosf(a) * r, big ? (r > 40 ? 3 : 2) : 1, big ? col : mix565(bg, col, 0.45f), bg);
  }
}

// Ana ekranın saati (8, 28, 206×50)
static void faceDraw() {
  struct tm t;
  bool ok = localNow(t);
  uint16_t fg = timeOk() ? C_TEXT : C_TEXT3;
  if (cfg.face == 1 && ok) {
    fillBg(8, 28, 206, 50);
    dialFace(33, 53, 23, C_TEXT2, C_BG);
    dialHands(33, 53, 23, t.tm_hour, t.tm_min, C_TEXT, C_ACC, C_BG);
    text(clockStr(), 66, 53, F_LG, fg, C_BG, ML_DATUM);
  } else if (cfg.face == 2 && ok) {
    fillBg(8, 28, 206, 50);
    String a, b;
    wordClock(t.tm_hour, t.tm_min, a, b);
    text(fit(a, F_MD, 204), 8, 39, F_MD, fg, C_BG, ML_DATUM);
    text(fit(b, F_MD, 204), 8, 63, F_MD, C_ACC, C_BG, ML_DATUM);
  } else {
    bigText(clockStr(), 8, 28, 206, 50, fg, C_BG, TL_DATUM);  // saat yoksa soluk (dokun: ayarla)
  }
}

// ============================================================================
// Kutucuk (214, 26, 106×70)
// ============================================================================
static const int TI_X = 214, TI_Y = 26, TI_W = 106, TI_H = 70;
static const char* const TILE_NAMES[] = {"Hava", "Piyasa", "Oda Nöbetçisi", "Ağ Radarı", "Resim", "Lua uygulaması"};
static GifPlayer tileGif;
static bool tilePlaceholder = false;  // kayarak geçişte resim yerine simge
static uint32_t tileGifNext = 0;
static String tileErr;

static void tileTitle(uint8_t icon, const String& s, uint16_t ic = 0) {
  drawIcon(icon, TI_X + 4, TI_Y + 4, 16, ic ? ic : C_TEXT2, C_BG);
  text(fit(s, F_XS, TI_W - 26), TI_X + 24, TI_Y + 12, F_XS, C_TEXT2, C_BG, ML_DATUM);
}

#ifndef DX_MUSIC
struct MkTile {
  char kod[8];
  char fiyat[16];
  float deg;
};
static MkTile mkTile[2];
static int mkTileN = -1;
static uint32_t mkTileAt = 0, mkTileAsk = 0;
static void tileMarket() {
  if (mkTileN < 0 || millis() - mkTileAt > 120000UL) {  // en çok 2 dakikada bir okunur
    mkTileAt = millis();
    std::vector<MkItem> v;
    mkLoad(v);
    mkTileN = 0;
    for (auto& it : v) {
      if (!it.fiyat[0] || mkTileN >= 2) continue;
      memcpy(mkTile[mkTileN].kod, it.kod, sizeof it.kod);
      memcpy(mkTile[mkTileN].fiyat, it.fiyat, sizeof it.fiyat);
      mkTile[mkTileN++].deg = it.deg;
    }
    if (!mkTileAsk || millis() - mkTileAsk > 900000UL) {  // 15 dakikada bir tazelensin
      mkTileAsk = millis() | 1;
      mkRefresh();
    }
  }
  if (!mkTileN) {
    tileTitle(I_CHART, "Piyasa");
    text("Veri yok", TI_X + TI_W - 4, TI_Y + 40, F_XS, C_TEXT3, C_BG, TR_DATUM);
    return;
  }
  for (int i = 0; i < mkTileN; i++) {
    int y = TI_Y + 2 + i * 34;
    const MkTile& m = mkTile[i];
    text(m.kod, TI_X + 4, y + 8, F_XS, C_TEXT2, C_BG, ML_DATUM);
    char d[12];
    snprintf(d, sizeof d, "%+.1f%%", m.deg);
    uint16_t dc = m.deg > 0.05f ? rgbn(110, 176, 110) : m.deg < -0.05f ? rgbn(214, 92, 80) : C_TEXT3;
    text(d, TI_X + TI_W - 4, y + 8, F_XS, dc, C_BG, MR_DATUM);
    String f = m.fiyat;
    int dot = f.indexOf('.');
    if (dot >= 0 && f.length() - dot > 3) f = f.substring(0, dot + 3);  // iki hane yeter
    f.replace(".", ",");
    text(fit(f, F_SM, TI_W - 8), TI_X + TI_W - 4, y + 24, F_SM, C_TEXT, C_BG, MR_DATUM);
  }
}
static void tileSentry() {
  Sentry& s = nbGet();
  bool armed, live;
  int un, ev;
  {
    Lock l;
    armed = s.armed, un = s.unseen, ev = s.evN;
    live = s.motionNow();
  }
  tileTitle(I_SENTRY, "Nöbetçi", armed ? C_ACC : 0);
  text(armed ? (live ? "Hareket var" : "Nöbette") : "Kapalı", TI_X + TI_W - 4, TI_Y + 38, F_SM, armed ? C_TEXT : C_TEXT3, C_BG, MR_DATUM);
  String b = un ? String(un) + " yeni olay" : ev ? String(ev) + " olay" : String("Olay yok");
  text(b, TI_X + TI_W - 4, TI_Y + 60, F_XS, un ? C_ACC : C_TEXT3, C_BG, MR_DATUM);
}
static void tileRadar() {
  int n = agDevCount(), nw = agNewSeen();
  tileTitle(I_RADAR, "Radar", nw ? C_ACC : 0);
  text(n ? String(n) : String("–"), TI_X + TI_W - 4, TI_Y + 38, F_LG, n ? C_TEXT : C_TEXT3, C_BG, MR_DATUM);
  text(nw ? "+" + String(nw) + " yeni" : String("cihaz"), TI_X + TI_W - 4, TI_Y + 62, F_XS, nw ? C_ACC : C_TEXT3, C_BG, MR_DATUM);
}
#endif

static void tileLua() {
#ifndef DX_MUSIC
  LuaTile t;
  {
    Lock l;
    luaTileLoad();
    t = luaTile;
  }
  if (!t.app.length()) {
    tileTitle(I_CODE, "Lua");
    auto ls = wrapText("Bir Lua uygulaması sistem.kutucuk() ile yazar", F_XS, TI_W - 8, 3);
    for (size_t i = 0; i < ls.size(); i++) text(ls[i], TI_X + 4, TI_Y + 26 + i * 14, F_XS, C_TEXT3, C_BG);
    return;
  }
  tileTitle(I_CODE, t.title.length() ? t.title : t.app);
  text(fit(t.l1, F_SM, TI_W - 8), TI_X + TI_W - 4, TI_Y + 38, F_SM, C_TEXT, C_BG, MR_DATUM);
  text(fit(t.l2, F_XS, TI_W - 8), TI_X + TI_W - 4, TI_Y + 60, F_XS, C_TEXT2, C_BG, MR_DATUM);
#endif
}

static bool isGif(const String& p) {
  String e = extOf(p);
  return e == "gif";
}

// SD'deki resmi kutuya sığdırarak çizer (GIF: ilk kare; oynatma ayrıca). Hata: boş değilse neden
static String imgDraw(const String& path, int bx, int by, int bw, int bh, GifPlayer* gif = nullptr) {
  if (!path.length()) return "Resim seçilmedi";
  if (!sdOk) return "SD kart yok";
  String e = extOf(path);
  if (e == "gif") {
    GifPlayer local;
    GifPlayer& g = gif ? *gif : local;
    String err = gifOpen(g, path, bx, by, bw, bh);
    if (err.length()) return err;
    int d = gifFrame(g);
    if (!gif) gifClose(g);
    return d < 0 ? String("GIF çözülemedi") : String("");
  }
#ifndef DX_MUSIC
  File f = SD.open(path);
  if (!f) return "Dosya açılamadı";
  bool ok = e == "bmp" ? phDrawBmp(f, bx, by, bw, bh) : (e == "jpg" || e == "jpeg") ? phDrawJpg(f, bx, by, bw, bh) : false;
  f.close();
  return ok ? String("") : String("Resim açılamadı");
#else
  return "Bu oturumda yalnızca GIF";
#endif
}

static void tileImage() {
  gifClose(tileGif);
  tileErr = imgDraw(cfg.homeImg, TI_X, TI_Y, TI_W, TI_H, isGif(cfg.homeImg) ? &tileGif : nullptr);
  if (tileErr.length()) {
    gifClose(tileGif);
    fillBg(TI_X, TI_Y, TI_W, TI_H);
    drawIcon(I_PHOTO, TI_X + 4, TI_Y + 4, 16, C_TEXT3, C_BG);
    auto ls = wrapText(tileErr, F_XS, TI_W - 8, 3);
    for (size_t i = 0; i < ls.size(); i++) text(ls[i], TI_X + 4, TI_Y + 26 + i * 14, F_XS, C_TEXT3, C_BG);
  } else {
    tileGifNext = millis() + 100;
  }
}

// GIF kutucuğu: ana ekran açıkken kareler (kabuk döngüsünden)
static void tileTick() {
  if (!tileGif.open || (int32_t)(millis() - tileGifNext) < 0) return;
  int d = gifFrame(tileGif);
  if (d < 0) gifClose(tileGif);
  else tileGifNext = millis() + d;
}
static void tileStop() { gifClose(tileGif); }

// Hava yerine kutucuk; true: çizildi (hava çizilmesin)
static bool tileDraw(bool full) {
  if (!cfg.tile || cfg.tile > 5) return false;
#ifdef DX_MUSIC
  return false;  // müzik oturumunda burada çalan şarkı
#else
  if (cfg.tile == 4) {  // resim: yalnızca baştan çizimde (her dakika yeniden çözmesin)
    if (tilePlaceholder) {  // kayarak geçişte: çözme her şeritte tekrarlanmasın, sonra çizilir
      fillBg(TI_X, TI_Y, TI_W, TI_H);
      drawIcon(I_PHOTO, TI_X + 41, TI_Y + 23, 24, C_LINE, C_BG);
    } else if (full) {
      tileImage();
    }
    return true;
  }
  fillBg(TI_X, TI_Y, TI_W, TI_H);
  switch (cfg.tile) {
    case 1: tileMarket(); break;
    case 2: tileSentry(); break;
    case 3: tileRadar(); break;
    case 5: tileLua(); break;
  }
  return true;
#endif
}

// Kutucuğa dokunuş: ilgili uygulama
#ifndef DX_MUSIC
static void luaOpenByName(const String& name) {
  for (int i = 0, n = luaAppCount(); i < n; i++)
    if (luaAppLabel(i) == name) {
      luaAppOpen(i);
      return;
    }
  toast(name + " bulunamadı (SD kart?)");
}
#endif
static bool tileTap() {
#ifndef DX_MUSIC
  switch (cfg.tile) {
    case 1: openApp(AID_MARKET); return true;
    case 2: openApp(AID_SENTRY); return true;
    case 3: openApp(AID_RADAR); return true;
    case 4:
      if (cfg.homeImg.length()) openFileWith(cfg.homeImg);
      else openApp(AID_SETTINGS);
      return true;
    case 5: {
      String a;
      {
        Lock l;
        a = luaTile.app;
      }
      if (a.length()) luaOpenByName(a);
      return true;
    }
  }
#endif
  return false;
}

// ============================================================================
// Bekleme ekranı
// ============================================================================
static bool saverOn = false;
static int saverMinute = -1, saverSec = -1, saverJx = 0, saverJy = 0;
static uint32_t saverNext = 0;
static GifPlayer saverGif;
// kayan yazı
static String mqText;
static int mqCol = 0, mqW = 0, mqX0 = -100000, mqY = 0, mqH = 0;
static const int MQ_K = 4;  // büyütme (ekran 320 = 80 adım)

// Yedi parçalı rakam
static const uint8_t SEG7[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
static void segDigit(int x, int y, int w, int h, int t, int d, uint16_t on, uint16_t off) {
  uint8_t m = d >= 0 && d <= 9 ? SEG7[d] : 0;
  int hh = (h - t) / 2;
  // a b c d e f g
  const int R[7][4] = {{x + t, y, w - 2 * t, t},         {x + w - t, y + t, t, hh - t},    {x + w - t, y + hh + t, t, hh - t},
                       {x + t, y + h - t, w - 2 * t, t}, {x, y + hh + t, t, hh - t},       {x, y + t, t, hh - t},
                       {x + t, y + hh, w - 2 * t, t}};
  for (int s = 0; s < 7; s++) tft.fillRoundRect(R[s][0] + 1, R[s][1] + 1, R[s][2] - 2, R[s][3] - 2, 2, (m >> s) & 1 ? on : off);
}

static void saverBig(const struct tm& t) {
  tft.fillScreen(C_BG);
  const int W = 54, H = 104, T = 12, G = 14, C = 16;
  int total = 4 * W + 3 * G + C;
  int x = (SCR_W - total) / 2 + saverJx, y = 50 + saverJy;
  uint16_t on = C_ACC, off = mix565(C_BG, C_ACC, 0.07f);
  int d[4] = {t.tm_hour / 10, t.tm_hour % 10, t.tm_min / 10, t.tm_min % 10};
  for (int i = 0; i < 4; i++) {
    segDigit(x, y, W, H, T, d[i], on, off);
    x += W + G;
    if (i == 1) {
      tft.fillRoundRect(x - G / 2 + 1, y + H / 3 - 5, 10, 10, 2, on);
      tft.fillRoundRect(x - G / 2 + 1, y + 2 * H / 3 - 5, 10, 10, 2, on);
      x += C;
    }
  }
  String dt = String(GUN_ADI[t.tm_wday]) + ", " + String(t.tm_mday) + " " + AY_ADI[t.tm_mon];
  text(dt, SCR_W / 2 + saverJx, y + H + 22, F_SM, C_TEXT3, C_BG, MC_DATUM);
}

static void saverAnalog(const struct tm& t) {
  tft.fillScreen(C_BG);
  int cx = SCR_W / 2 + saverJx, cy = SCR_H / 2 + saverJy / 4;
  dialFace(cx, cy, 98, C_TEXT2, C_BG);
  dialHands(cx, cy, 98, t.tm_hour, t.tm_min, C_TEXT, C_ACC, C_BG);
  saverSec = -1;
}
static void saverAnalogSec(const struct tm& t) {
  int cx = SCR_W / 2 + saverJx, cy = SCR_H / 2 + saverJy / 4;
  auto dot = [&](int s, uint16_t c) {
    float a = s * 6.2832f / 60;
    tft.fillCircle(cx + sinf(a) * 108, cy - cosf(a) * 108, 3, c);
  };
  if (saverSec >= 0) dot(saverSec, C_BG);
  saverSec = t.tm_sec;
  dot(saverSec, C_ACC);
}

// Kayan yazı: ekranın donanım kaydırması (os/fx.h); her adımda sağ kenara yazının bir sütunu (MQ_K kat) yazılır
static void mqPrepare() {
  mqText = cfg.saverText.length() ? cfg.saverText : String("DAXEN VANE");
  if (timeOk()) mqText += "   " + clockStr();
  mqW = textW(mqText, F_MD);
  mqCol = 0;
  mqX0 = -100000;
}
static void mqColumn(int x) {
  tft.fillRect(x, mqY, MQ_K, mqH * MQ_K, C_BG);
  int c = mqCol;
  if (!sprOk || c >= mqW) return;  // yazılar arası boşluk
  if (c < mqX0 || c >= mqX0 + SPR_W) {  // ara belleğe yazının o bölümü
    mqX0 = c;
    spr.fillRect(0, 0, SPR_W, SPR_H, 0);
    fontDraw<TFT_eSprite, true>(spr, F_MD, mqText, -mqX0, 0, 15, 0, TL_DATUM);
  }
  for (int r = 0; r < mqH && r < SPR_H; r++) {
    uint16_t v = spr.readPixelValue(c - mqX0, r) & 15;
    if (v) tft.fillRect(x, mqY + r * MQ_K, MQ_K, MQ_K, v == 15 ? C_ACC : fontBlend(v * 17, C_ACC, C_BG));
  }
}
static void mqStep() {
  int s = (fxScrollNow + MQ_K) % SCR_W;
  fxScroll(s);
  mqColumn((s - MQ_K + SCR_W) % SCR_W);
  if (++mqCol >= mqW + SCR_W / MQ_K / 2) mqPrepare();  // tur bitti: saat güncellenir
}

static void saverImage() {
  tft.fillScreen(C_BG);
  gifClose(saverGif);
  String err = imgDraw(cfg.homeImg, 0, 0, SCR_W, SCR_H, isGif(cfg.homeImg) ? &saverGif : nullptr);
  if (err.length()) {
    gifClose(saverGif);
    text(err, SCR_W / 2, SCR_H / 2, F_SM, C_TEXT3, C_BG, MC_DATUM);
  }
}

static void saverDraw() {
  struct tm t;
  bool ok = localNow(t);
  switch (cfg.saver) {
    case 2:
      if (ok) {
        saverAnalog(t);
        break;
      }  // saat yoksa yazı
      [[fallthrough]];
    case 3:
      tft.fillScreen(C_BG);
      fxScroll(0);
      mqPrepare();
      mqH = sprOk ? std::min<int>(fontHeight(F_MD), SPR_H) : 0;
      mqY = (SCR_H - mqH * MQ_K) / 2;
      break;
    case 4: saverImage(); break;
    default:
      if (ok) saverBig(t);
      else tft.fillScreen(C_BG);
      break;
  }
}

static void saverStart() {
  saverOn = true;
  tileStop();
  saverMinute = -1;
  saverNext = 0;
  saverDraw();
}
static void saverStop() {
  if (!saverOn) return;
  saverOn = false;
  gifClose(saverGif);
  fxScroll(0);
}

// Kabuk döngüsünden (ana ekran açıkken)
static void saverTick() {
  uint32_t ms = millis();
  if ((int32_t)(ms - saverNext) < 0) return;
  struct tm t;
  bool ok = localNow(t);
  int mode = cfg.saver == 2 && !ok ? 3 : cfg.saver;
  if (mode == 3) {
    saverNext = ms + 28;
    mqStep();
    return;
  }
  if (mode == 4) {
    if (!saverGif.open) {
      saverNext = ms + 1000;
      return;
    }
    int d = gifFrame(saverGif);
    if (d < 0) gifClose(saverGif);
    saverNext = ms + std::max(d, 20);
    return;
  }
  saverNext = ms + 200;
  if (!ok) return;
  int minute = t.tm_hour * 60 + t.tm_min;
  if (minute != saverMinute) {  // her dakika biraz kayar (ekranda iz kalmasın)
    saverMinute = minute;
    saverJx = (int)(esp_random() % 25) - 12;
    saverJy = (int)(esp_random() % 41) - 20;
    saverDraw();
  }
  if (mode == 2 && t.tm_sec != saverSec) saverAnalogSec(t);
}
