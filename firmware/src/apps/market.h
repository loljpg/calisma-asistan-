#pragma once
// Piyasa: döviz, altın, borsa endeksleri, kripto ve TEFAS fonları, hava durumu gibi tek bakışta.
// Veri sistemden gelir (sys/market.h): telefon bağlıysa telefondan, değilse Wi-Fi'den; kaynaklar
// ve biçim docs/piyasa.md. Ekran açıkken 3 dakikada bir yenilenir, kapanınca bellek bırakılır.
// Fon getirileri geçmişe dönüktür; ekranda yatırım önerisi yoktur.
#include "../os/shell.h"

static const uint16_t MK_UP = rgbn(110, 176, 110), MK_DN = rgbn(214, 92, 80);
static std::vector<MkItem> mkItems;
static uint32_t mkShownGen = 0xFFFFFFFFu, mkStatusAt = 0;
static String mkShownErr;
static uint8_t mkTab = 0, mkFonView = 0, mkScroll = 0;  // sekme; fonlarda: 0 fonlarım, 1 son 1 ay, 2 son 1 yıl
static int8_t mkSel[7] = {};                           // grup başına seçili kalem
static const char* const MK_TABS[5] = {"Döviz", "Altın", "Borsa", "Kripto", "Fonlar"};
static const char* const MK_FONV[3] = {"Fonlarım", "En iyi: 1 ay", "En iyi: 1 yıl"};
static const int MK_TAB_Y = HDR_H + 2, MK_TAB_H = 24, MK_HERO_Y = MK_TAB_Y + MK_TAB_H + 4, MK_HERO_H = 80;
static const int MK_LIST_Y = MK_HERO_Y + MK_HERO_H + 2, MK_ROWS_FON = 4, MK_ROW_FON = 19;

static uint8_t mkGroup() { return mkTab < 4 ? mkTab : (uint8_t)(MG_FONUM + mkFonView); }
static int mkList(int* idx, int cap) {
  int n = 0;
  for (int i = 0; i < (int)mkItems.size() && n < cap; i++)
    if (mkItems[i].group == mkGroup()) idx[n++] = i;
  return n;
}
static const MkItem* mkCur() {
  int idx[MK_MAX], n = mkList(idx, MK_MAX);
  if (!n) return nullptr;
  return &mkItems[idx[constrain(mkSel[mkGroup()], 0, n - 1)]];
}
static uint16_t mkCol(const MkItem& it) {
  if (!(it.flags & MKF_DEG)) return C_TEXT2;
  return it.deg > 0.0049f ? MK_UP : it.deg < -0.0049f ? MK_DN : C_TEXT2;
}
static String mkPctS(float v) {
  char b[20];
  mkFmtPct(v, b, sizeof b);
  return b;
}
static String mkNumS(float v, int dec) {
  char b[24];
  mkFmtNum(v, dec, b, sizeof b);
  return b;
}
static String mkPriceS(const MkItem& it) {
  char b[24];
  mkFmtStr(it.fiyat, b, sizeof b);
  return b;
}
static String mkUnitS(const MkItem& it) { return !strcmp(it.birim, "TL") ? String("₺") : String(it.birim); }
static String mkHM(uint32_t t) {
  time_t tt = t;
  struct tm tm;
  localtime_r(&tt, &tm);
  return fmtHM(tm.tm_hour, tm.tm_min);
}
static String mkDM(uint32_t t) {
  time_t tt = t;
  struct tm tm;
  gmtime_r(&tt, &tm);  // fon fiyatının günü (geçit UTC gece yarısı yollar)
  char b[8];
  snprintf(b, sizeof b, "%02d.%02d", tm.tm_mday, tm.tm_mon + 1);
  return b;
}

// Eğri: gün içi kalemde bugünkü değişimin rengi, aylıkta eğimin rengi
static void mkSpark(const MkItem& it, int x, int y, int w, int h, uint16_t bg, bool wide) {
  int n = it.nSpark;
  if (n < 2) return;
  bool month = !strcmp(it.sure, "1A");
  uint16_t c = month ? (it.spark[n - 1] >= it.spark[0] ? MK_UP : MK_DN) : (it.flags & MKF_DEG ? mkCol(it) : C_ACC);
  if (c == C_TEXT2) c = C_ACC;
  auto px = [&](int i) { return x + (w - 1) * i / (n - 1); };
  auto py = [&](int i) { return y + (h - 1) - it.spark[i] * (h - 1) / 63; };
  for (int i = 1; i < n; i++) {
    if (wide) tft.drawWideLine(px(i - 1), py(i - 1), px(i), py(i), 1.6f, c, bg);
    else tft.drawLine(px(i - 1), py(i - 1), px(i), py(i), c);
  }
}

// Durum: verinin yaşı ve yolu ya da son hata (kahramanın sağ altı)
static void mkDrawStatus() {
  MkStatus st = mkStatus();
  mkShownErr = st.err;
  mkStatusAt = millis();
  const int y = MK_HERO_Y + MK_HERO_H - 13;
  tft.fillRect(200, y, SCR_W - 200, 13, C_BG);
  String s;
  if (st.err.length()) s = st.err;
  else if (st.busy) s = "Telefondan isteniyor…";
  else if (st.okAt) {
    uint32_t m = (millis() - st.okAt) / 60000;
    s = (m ? String(m) + " dk önce" : String("şimdi")) + (st.via == MKV_PHONE ? " · telefon" : st.via == MKV_WIFI ? " · Wi-Fi" : "");
  } else if (st.stamp) {
    s = "Son veri " + mkHM(st.stamp);
  }
  text(fit(s, F_XS, 106), 308, y, F_XS, st.err.length() ? C_TEXT2 : C_TEXT3, C_BG, TR_DATUM);
}

// Kalemin altındaki bilgi satırı
static String mkInfo(const MkItem& it) {
  if (it.group == MG_FONUM) {
    String s = it.flags & MKF_R1A ? "1 ay " + mkPctS(it.r1a) : String("");
    if (it.flags & MKF_R1Y) s += String(s.length() ? " · " : "") + "1 yıl " + mkPctS(it.r1y);
    return s;
  }
  if (it.group == MG_KRIPTO && it.tl) return mkNumS(it.tl, 0) + " ₺ karşılığı";
  if (it.flags & MKF_CALC) return "Has altın: ons × dolar";
  String s = it.flags & MKF_FUT ? "Vadeli · " : "";
  if (it.flags & MKF_CLOSED) return s + "Kapalı" + String(it.t ? " · son " + mkHM(it.t) : "");
  if (it.gec) return s + String(it.gec) + " dk gecikmeli" + String(it.t ? " · " + mkHM(it.t) : "");
  return s + (it.t ? mkHM(it.t) : String(""));
}

static void mkDrawHero() {
  fillBg(0, MK_HERO_Y, SCR_W, MK_HERO_H);
  const MkItem* p = mkCur();
  const int y = MK_HERO_Y;
  if (!p) {
    text(mkTab == 4 && mkFonView == 0 ? "Fon ekle: sağ üstteki liste" : "Bu bölüm alınamadı", 160, y + 34, F_SM, C_TEXT2, C_BG, MC_DATUM);
    mkDrawStatus();
    return;
  }
  const MkItem& it = *p;
  if (it.per[0]) {  // en iyi fonlar: fiyat yok, dönem getirisi büyük
    text(fit(it.ad, F_MD, 186), 12, y, F_MD, C_TEXT, C_BG);
    text(mkPctS(it.deg), 12, y + 22, F_LG, mkCol(it), C_BG);
    text(!strcmp(it.per, "1Y") ? "son 1 yılda" : "son 1 ayda", 12, y + 52, F_XS, C_TEXT2, C_BG);
    text(fit("Geçmiş getiri gösterge değildir", F_XS, 186), 12, y + 67, F_XS, C_TEXT3, C_BG);
    bool y1 = !strcmp(it.per, "1Y");
    String r[4] = {String(it.kod) + (it.tur[0] ? " · " + String(it.tur) : String("")),
                   y1 ? (it.flags & MKF_R1A ? "1 ay " + mkPctS(it.r1a) : String("")) : (it.flags & MKF_R1Y ? "1 yıl " + mkPctS(it.r1y) : String("")),
                   it.risk ? "Risk " + String(it.risk) + "/7" : String(""), "Dokun: takibe al"};
    for (int i = 0; i < 4; i++) text(fit(r[i], F_XS, 110), 308, y + 2 + i * 15, F_XS, i == 3 ? C_ACC : C_TEXT2, C_BG, TR_DATUM);
  } else {
    text(fit(it.ad, F_MD, 172), 12, y, F_MD, C_TEXT, C_BG);
    String pr = it.fiyat[0] ? mkPriceS(it) : String("—");
    text(pr, 12, y + 21, F_LG, C_TEXT, C_BG);
    text(mkUnitS(it), 16 + textW(pr, F_LG), y + 29, F_MD, C_TEXT2, C_BG);
    int x = 12;
    if (it.flags & MKF_DEG) {
      String d = mkPctS(it.deg);
      text(d, x, y + 50, F_MD, mkCol(it), C_BG);
      x += textW(d, F_MD) + 6;
      String when = it.group == MG_FONUM ? "günlük" + (it.t ? " · " + mkDM(it.t) : String("")) : it.group == MG_KRIPTO ? String("24 sa") : String("bugün");
      text(when, x, y + 54, F_XS, C_TEXT3, C_BG);
    }
    text(fit(mkInfo(it), F_XS, 184), 12, y + 67, F_XS, C_TEXT3, C_BG);
    // eğri ve en düşük / en yüksek
    if (it.nSpark >= 2) {
      tft.drawRect(186, y + 2, 122, 46, C_LINE);
      mkSpark(it, 189, y + 5, 116, 40, C_BG, true);
      int dec = it.hi >= 1000 ? 0 : it.dec;  // büyük sayılar iki yana sığsın
      String lo = it.flags & MKF_LOHI ? mkNumS(it.lo, dec) : String(""), hi = it.flags & MKF_LOHI ? mkNumS(it.hi, dec) : String("");
      String per = !strcmp(it.sure, "1A") ? "1 ay" : "1 gün";
      int lw = textW(lo, F_XS), hw = textW(hi, F_XS), pw = textW(per, F_XS);
      text(lo, 186, y + 51, F_XS, C_TEXT3, C_BG);
      text(hi, 308, y + 51, F_XS, C_TEXT3, C_BG, TR_DATUM);
      if (lw + hw + pw + 12 <= 122) text(per, 186 + lw + (122 - lw - hw) / 2, y + 51, F_XS, C_TEXT2, C_BG, TC_DATUM);
    }
  }
  mkDrawStatus();
}

static void mkRow(const MkItem& it, int y, int h, bool sel) {
  uint16_t bg = sel ? C_PRESS : C_BG;
  tft.fillRect(0, y, SCR_W, h - 1, bg);
  hline(12, y + h - 1, SCR_W - 24);
  int cy = y + h / 2 + 1;
  bool top = it.per[0] != 0;
  text(fit(it.ad, F_SM, top ? 236 : 112), 12, cy, F_SM, sel ? C_TEXT : C_TEXT2, bg, ML_DATUM);
  if (!top) {
    mkSpark(it, 130, y + 4, 34, h - 9, bg, false);
    if (it.fiyat[0]) text(fit(mkPriceS(it), F_SM, 92), 262, cy, F_SM, C_TEXT, bg, MR_DATUM);
  }
  if (it.flags & MKF_DEG) text(mkPctS(it.deg), 312, cy, F_XS, mkCol(it), bg, MR_DATUM);
}

static bool mkAddRow(int n) { return mkTab == 4 && mkFonView == 0 && n < MK_FON_MAX; }
static void mkListGeom(int n, int& y0, int& rh, int& rows) {
  if (mkTab == 4) {
    y0 = MK_LIST_Y + 22, rh = MK_ROW_FON, rows = MK_ROWS_FON;
  } else {
    y0 = MK_LIST_Y, rows = std::min(n, 5), rh = rows > 4 ? (SCR_H - MK_LIST_Y) / rows : 24;
  }
}

static void mkDrawList() {
  fillBg(0, MK_LIST_Y, SCR_W, SCR_H - MK_LIST_Y);
  if (mkTab == 4) segmented(8, MK_LIST_Y, SCR_W - 16, 20, MK_FONV, 3, mkFonView);
  int idx[MK_MAX], n = mkList(idx, MK_MAX), y0, rh, rows;
  mkListGeom(n, y0, rh, rows);
  mkScroll = std::min<int>(mkScroll, std::max(0, n + (int)mkAddRow(n) - rows));
  int sel = constrain(mkSel[mkGroup()], 0, std::max(0, n - 1));
  for (int r = 0; r < rows && mkScroll + r < n; r++) mkRow(mkItems[idx[mkScroll + r]], y0 + r * rh, rh, mkScroll + r == sel);
  if (mkAddRow(n) && n - mkScroll < rows) {  // fonlarım: eklemek için satır
    int y = y0 + (n - mkScroll) * rh;
    drawIcon(I_PLUS, 12, y + (rh - 14) / 2, 14, C_ACC, C_BG);
    text("Fon ekle", 32, y + rh / 2 + 1, F_SM, C_TEXT2, C_BG, ML_DATUM);
  }
  if (mkTab == 4) scrollBar(y0, rows * rh, mkScroll, rows, n + mkAddRow(n));
}

static void mkDraw(bool full) {
  if (full) {
    header("Piyasa");
    headerAction(0, I_REFRESH);
    headerAction(1, I_LIST);
  }
  MkStatus st = mkStatus();
  if (st.gen != mkShownGen || mkItems.empty()) {
    mkShownGen = st.gen;
    mkLoad(mkItems);
  }
  if (mkItems.empty()) {
    String l2 = st.err.length() ? st.err
                : st.busy        ? String("Telefondan isteniyor…")
                : wifiConnected() || bleLinked ? String("İsteniyor…")
                                               : String("Telefon ya da Wi-Fi bağlanınca gelir.");
    emptyState(HDR_H, SCR_H - HDR_H, I_CHART, "Piyasa verisi bekleniyor", l2);
    mkShownErr = st.err;
    mkStatusAt = millis();
    return;
  }
  fillBg(0, HDR_H, SCR_W, MK_HERO_Y - HDR_H);
  segmented(8, MK_TAB_Y, SCR_W - 16, MK_TAB_H, MK_TABS, 5, mkTab);
  mkDrawHero();
  mkDrawList();
}

static void mkAddFon() {
  textInput("TEFAS fon kodu", "", [](const String& v) {
    String k = v, cur = mkFonlar();
    k.trim();
    k.toUpperCase();
    if (!mkFonValid(k.c_str())) return toast("Fon kodu 2-5 harf ya da rakam olur (ör. HVT)");
    if (mkFonCount(cur.c_str()) >= MK_FON_MAX) return toast("Liste dolu (en çok 5 fon)");
    mkSetFonlar(cur + "," + k);
    toast(k + " eklendi, birazdan gelir");
  }, false, 5, "ör. HVT");
}

static void mkEditFonlar() {
  String cur = mkFonlar();
  std::vector<String> codes, opts;
  for (int s = 0; s < (int)cur.length();) {
    int e = cur.indexOf(',', s);
    if (e < 0) e = cur.length();
    if (e > s) codes.push_back(cur.substring(s, e));
    s = e + 1;
  }
  bool full = (int)codes.size() >= MK_FON_MAX;
  opts.push_back(full ? String("Liste dolu (en çok 5)") : String("Fon ekle…"));
  for (auto& c : codes) opts.push_back(c + ": listeden çıkar");
  menu("Takip ettiğin fonlar", opts, [codes, full, cur](int c) {
    if (c == 0 && !full) {
      mkAddFon();
    } else if (c >= 1 && c <= (int)codes.size()) {
      char out[64];
      mkFonRemove(cur.c_str(), codes[c - 1].c_str(), out, sizeof out);
      mkSetFonlar(out);
      toast(codes[c - 1] + " çıkarıldı");
    }
  });
}

static void mkTap(int x, int y) {
  int h = headerHit(x, y);
  if (h == 0) {
    mkRefresh();
    toast("Yenileniyor…");
    return;
  }
  if (h == 1) return mkEditFonlar();
  if (y < HDR_H || mkItems.empty()) return;
  if (y < MK_HERO_Y) {
    int t = segmentedHit(x, 8, SCR_W - 16, 5);
    if (t != mkTab) {
      mkTab = t;
      mkScroll = 0;
      mkDraw(false);
    }
    return;
  }
  if (y < MK_LIST_Y) {  // kahraman: en iyi fonu takibe al, takip edileni çıkar
    const MkItem* p = mkCur();
    if (!p || (p->group != MG_FONUM && !p->per[0])) return;
    String kod = p->kod;
    bool mine = p->group == MG_FONUM;
    menu(kod, {mine ? String("Listemden çıkar") : String("Fonlarıma ekle")}, [kod, mine](int c) {
      if (c != 0) return;
      String cur = mkFonlar();
      if (mine) {
        char out[64];
        mkFonRemove(cur.c_str(), kod.c_str(), out, sizeof out);
        mkSetFonlar(out);
      } else if (mkFonCount(cur.c_str()) >= MK_FON_MAX) {
        return toast("Liste dolu (en çok 5 fon)");
      } else {
        mkSetFonlar(cur + "," + kod);
      }
      toast(mine ? kod + " çıkarıldı" : kod + " eklendi, birazdan gelir");
    });
    return;
  }
  if (mkTab == 4 && y < MK_LIST_Y + 22) {
    int v = segmentedHit(x, 8, SCR_W - 16, 3);
    if (v != mkFonView) {
      mkFonView = v;
      mkScroll = 0;
      mkDraw(false);
    }
    return;
  }
  int idx[MK_MAX], n = mkList(idx, MK_MAX), y0, rh, rows;
  mkListGeom(n, y0, rh, rows);
  int r = (y - y0) / std::max(1, rh);
  if (y < y0 || r >= rows) return;
  if (mkScroll + r == n && mkAddRow(n)) return mkAddFon();
  if (mkScroll + r >= n) return;
  mkSel[mkGroup()] = mkScroll + r;
  mkDrawHero();
  mkDrawList();
}

static void mkSwipe(int dir) {
  if (mkItems.empty()) return;
  if (dir == SW_LEFT || dir == SW_RIGHT) {
    mkTab = (mkTab + (dir == SW_LEFT ? 1 : 4)) % 5;
    mkScroll = 0;
  } else {
    int idx[MK_MAX], n = mkList(idx, MK_MAX), y0, rh, rows;
    mkListGeom(n, y0, rh, rows);
    int s = mkScroll + (dir == SW_UP ? rows : -rows);
    mkScroll = constrain(s, 0, std::max(0, n + (int)mkAddRow(n) - rows));
  }
  mkDraw(false);
}

static void mkTick() {
  if (shellOverlayActive() || toastUntil || millis() - mkStatusAt < 1000) return;
  MkStatus st = mkStatus();
  if (st.gen != mkShownGen) return mkDraw(false);
  if (st.err != mkShownErr || millis() - mkStatusAt > 30000) {
    if (mkItems.empty()) mkDraw(false);
    else mkDrawStatus();
  }
}

static void mkAppOpen() {
  mkOpen(true);
  mkShownGen = 0xFFFFFFFFu;
}
static void mkAppClose() {
  mkOpen(false);
  std::vector<MkItem>().swap(mkItems);  // bellek bırakılır
}

static const App APP_MARKET = {"Piyasa", "Piyasa", I_CHART, mkAppOpen, mkDraw, mkTap, nullptr, mkSwipe, nullptr, mkTick, nullptr, mkAppClose};
