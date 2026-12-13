#pragma once
// Oda Nöbetçisi: sen yokken odaya biri girdi mi? Kamera ya da ek sensör yok: Wi-Fi sinyalinin
// odadaki yansımaları (CSI) ve ışık sensörü. Nöbeti kurunca 15 sn içinde odadan çık; kart 15 sn
// odanın sakin hâlini öğrenir, sonra hareketi ve ışık değişimini zamanıyla yazar, kırmızı ışık yakar.
// Döndüğünde "Sen yokken…" özeti çıkar. Kurulu değilken uygulama açıksa canlı gösterir (yazmaz).
// Sistem tarafı sys/sentry.h, hesaplar core/sentrycalc.h. Ayrıntı: docs/nobetci.md.
#include "../os/shell.h"

static const uint16_t ST_RED = rgbn(0xD0, 0x55, 0x50), ST_AMBER = rgbn(0xC8, 0x96, 0x3C);
static bool nbList = false;  // olay listesi görünümü
static int nbTop = 0;
static uint32_t nbDrawAt = 0;
static int nbLastN = -1;
static bool nbAskSeen = false;  // açılışta "Sen yokken…" özeti (ekran çizildikten sonra)
static void nbSummary();
static void nbDraw(bool full);
static uint32_t nbDeskKey = 0;  // masa modunda son çizilen durum (değişmezse panel yeniden çizilmez)
#define ST_GY (HDR_H + 56)
#define ST_GH 44
#define ST_TY (ST_GY + ST_GH + 6)
#define ST_EY (ST_TY + 24)
#define ST_BY 204

static String nbTime(uint32_t ut, bool withDay) {
  if (!ut) return "--:--";
  time_t t = ut;
  struct tm a, now;
  localtime_r(&t, &a);
  char b[24];
  static const char* const AY[] = {"Oca", "Şub", "Mar", "Nis", "May", "Haz", "Tem", "Ağu", "Eyl", "Eki", "Kas", "Ara"};
  bool today = localNow(now) && now.tm_yday == a.tm_yday && now.tm_year == a.tm_year;
  if (withDay && !today) snprintf(b, sizeof b, "%d %s %02d:%02d", a.tm_mday, AY[a.tm_mon], a.tm_hour, a.tm_min);
  else snprintf(b, sizeof b, "%02d:%02d", a.tm_hour, a.tm_min);
  return b;
}
static String nbEventText(const StEvent& e) {
  if (e.kind == SE_LIGHT) return e.val >= 0 ? "Işık yandı +%" + String((int)e.val) : "Işık karardı -%" + String(-(int)e.val);
  return e.secs ? "Hareket · " + nbDur(e.secs) : "Hareket · sürüyor";
}

static void nbDrawTop() {
  Sentry& s = nbGet();
  uint32_t ms = millis();
  fillBg(0, HDR_H, SCR_W, 56);
  String word, sub;
  uint16_t col = C_TEXT;
  if (s.mode == SM_ARMING) {
    word = "Kuruluyor · " + String(s.armLeftSec(ms));
    sub = "Odadan çık; sayaç bitince öğrenmeye başlar";
    col = C_ACC;
  } else if (s.src == SRC_NONE && (s.mode == SM_LEARN || s.mode == SM_WATCH)) {
    word = "Wi-Fi bekleniyor";
    sub = s.armed ? "Nöbet kurulu; bağlantı gelince sürer" : "Wi-Fi'ye bağlı değil";
    col = C_TEXT2;
  } else if (s.mode == SM_LEARN) {
    word = "Öğreniyor";
    sub = "%" + String(s.det.learnPct()) + " · hareket etme, oda ölçülüyor";
    col = C_ACC;
  } else if (s.mode == SM_WATCH) {
    word = s.det.motion ? "Hareket var" : "Sakin";
    col = s.det.motion ? ST_RED : C_TEXT;
    sub = s.armed ? "Nöbette · " + nbTime(s.armedUnix, true) + "'den beri" : "Canlı izleme (nöbet kurulu değil)";
  } else {
    word = "Kapalı";
    sub = "Nöbeti kurunca sen yokken olanları yazar";
    col = C_TEXT2;
  }
  drawIcon(I_SENTRY, 12, HDR_H + 10, 34, s.armed ? (s.det.motion ? ST_RED : C_ACC) : C_TEXT3, C_BG);
  text(fit(word, F_MD, 128), 56, HDR_H + 10, F_MD, col, C_BG);  // F_LG yalnızca rakam taşır
  text(fit(sub, F_XS, 250), 56, HDR_H + 36, F_XS, C_TEXT2, C_BG);
  text(fit(nbSourceText(), F_XS, 120), 308, HDR_H + 6, F_XS, C_TEXT3, C_BG, TR_DATUM);
  String sens = String(nbSensName(nbSensGet())) + " hassasiyet";
  if (s.mode == SM_WATCH) sens = String(nbSensName(nbSensGet())) + " · puan " + String(std::max(0.f, s.det.score), 1) + "/1";
  fillBg(188, HDR_H + 18, 124, 14);
  text(sens, 308, HDR_H + 20, F_XS, s.det.score >= 1 ? ST_RED : C_TEXT3, C_BG, TR_DATUM);
}

// Son 60 sn: hareket puanı (vurgu; eşik üstü kırmızı), eşik çizgisi, ışık (soluk)
static void nbDrawGraph() {
  Sentry& s = nbGet();
  const int X0 = 12, W = 296, Y0 = ST_GY, H = ST_GH;
  fillBg(0, Y0, SCR_W, H + 4);
  tft.drawRect(X0 - 1, Y0, W + 2, H, C_LINE);
  // ölçek: puan 0..2 (×20 → 0..40), eşik (puan 1) ortada
  int thY = Y0 + H - 2 - (H - 4) / 2;
  for (int x = X0; x < X0 + W; x += 6) tft.drawFastHLine(x, thY, 3, C_TEXT3);
  if (s.hN < 2) return;
  for (int i = 1; i < s.hN; i++) {
    int x0 = X0 + (i - 1 + ST_HIST - s.hN) * W / (ST_HIST - 1), x1 = X0 + (i + ST_HIST - s.hN) * W / (ST_HIST - 1);
    int l0 = Y0 + H - 2 - s.hLight[i - 1] * (H - 4) / 100, l1 = Y0 + H - 2 - s.hLight[i] * (H - 4) / 100;
    tft.drawLine(x0, l0, x1, l1, mix565(C_BG, ST_AMBER, 0.35f));
    int a = std::min<int>(40, s.hScore[i - 1]), b = std::min<int>(40, s.hScore[i]);
    int y0 = Y0 + H - 2 - a * (H - 4) / 40, y1 = Y0 + H - 2 - b * (H - 4) / 40;
    tft.drawLine(x0, y0, x1, y1, (a >= 20 || b >= 20) ? ST_RED : C_ACC);
  }
}

// Nöbetin zaman şeridi: kurulduğu andan şimdiye, üstünde olaylar
static void nbDrawStrip() {
  Sentry& s = nbGet();
  const int X0 = 12, W = 296, Y = ST_TY;
  fillBg(0, Y, SCR_W, 22);
  uint32_t now = timeOk() ? (uint32_t)time(nullptr) : 0;
  if (!s.armed || !s.armedUnix || !now || now <= s.armedUnix) {
    text(s.armed ? "Zaman şeridi öğrenme bitince başlar" : "Son 1 dakika · kesikli çizgi: algılama eşiği", 12, Y + 11, F_XS,
         C_TEXT3, C_BG, ML_DATUM);
    return;
  }
  tft.fillRect(X0, Y + 9, W, 4, C_SURF);
  uint32_t span = now - s.armedUnix;
  for (int i = 0; i < s.evN; i++) {
    const StEvent& e = s.ev[i];
    if (e.t < s.armedUnix) continue;
    int x = X0 + (int)((uint64_t)(e.t - s.armedUnix) * (W - 3) / span);
    int w = e.kind == SE_MOTION ? std::max(3, (int)((uint64_t)std::max<uint32_t>(e.secs, 1) * W / span)) : 3;
    tft.fillRect(x, Y + 5, std::min(w, X0 + W - x), 12, e.kind == SE_MOTION ? ST_RED : ST_AMBER);
  }
  text(nbTime(s.armedUnix, false), X0, Y + 21, F_XS, C_TEXT3, C_BG, BL_DATUM);
  text("şimdi", X0 + W, Y + 21, F_XS, C_TEXT3, C_BG, BR_DATUM);
}

static void nbDrawEvents() {
  Sentry& s = nbGet();
  fillBg(0, ST_EY, SCR_W, ST_BY - ST_EY);
  if (!s.evN) {
    text("Henüz olay yok", 12, ST_EY + 12, F_SM, C_TEXT3, C_BG, ML_DATUM);
    return;
  }
  for (int k = 0; k < 2 && k < s.evN; k++) {
    const StEvent& e = s.ev[s.evN - 1 - k];
    int y = ST_EY + k * 18;
    tft.fillCircle(17, y + 9, 3, e.kind == SE_MOTION ? ST_RED : ST_AMBER);
    text(nbTime(e.t, false), 28, y + 9, F_SM, C_TEXT, C_BG, ML_DATUM);
    text(fit(nbEventText(e), F_SM, k ? 230 : 160), 76, y + 9, F_SM, C_TEXT2, C_BG, ML_DATUM);
  }
  text("Tümü (" + String(s.evN) + ")", 308, ST_EY + 9, F_XS, C_ACC, C_BG, MR_DATUM);
}

static void nbDrawButtons() {
  Sentry& s = nbGet();
  fillBg(0, ST_BY, SCR_W, SCR_H - ST_BY);
  button(8, ST_BY + 2, 140, 32, s.armed ? "Nöbeti kaldır" : "Nöbeti kur", s.armed ? B_ON : B_PRIMARY, I_SENTRY);
  button(154, ST_BY + 2, 114, 32, "Odayı tanı", (s.mode == SM_WATCH || s.mode == SM_LEARN) ? B_NORMAL : B_DISABLED);
  iconButton(274, ST_BY + 2, 38, I_MORE);
}


// --- Masa modu: masanda otururken arkandan gelen hareket. Tam ekran, uzaktan okunur: yeşil "Arkan
// temiz", kırmızı "Arkanda hareket!"; kırmızıda durum ışığı hızlı yanıp söner. Açılınca oda 15 sn
// sen normal çalışırken öğrenilir (yazmak, kıpırdamak taban olur). Altta yaklaşan cihaz (Bluetooth
// telefondan, Wi-Fi sinyali hızla güçlenen) ve CSI durumu.
#define DK_PY (HDR_H + 6)
#define DK_PH 112
static const uint16_t DK_GREEN = rgbn(0x2E, 0x8B, 0x57), DK_WHITE = rgbn(0xF2, 0xF2, 0xF2), DK_DARK = grayn(0x00);
static uint16_t nbDeskBg(uint8_t st) {
  return st == 3 ? ST_RED : st == 4 ? ST_AMBER : st == 2 ? DK_GREEN : st == 1 ? mix565(C_BG, ST_AMBER, 0.55f) : C_SURF;
}
static void nbDeskDraw(bool full) {
  Sentry& s = nbGet();
  if (full) {
    header("Masa modu");
    fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
    nbDeskKey = 0;
  }
  uint8_t st;  // 0 bekliyor, 1 öğreniyor, 2 temiz, 3 hareket, 4 ön uyarı (puan yükseliyor, henüz hareket değil)
  static bool pre = false;
  if (s.src == SRC_NONE || (s.mode != SM_LEARN && s.mode != SM_WATCH)) st = 0;
  else if (s.mode == SM_LEARN) st = 1;
  else st = s.det.motion ? 3 : 2;
  pre = st == 2 && s.det.score >= (pre ? 0.45f : 0.6f);
  if (pre) st = 4;
  uint32_t key = st | (st == 1 ? s.det.learnPct() << 4 : 0) | 0x80000000u;
  if (key != nbDeskKey) {
    nbDeskKey = key;
    uint16_t bg = nbDeskBg(st);
    String big = st == 3 ? "Arkanda hareket!" : st == 4 ? "Bir şey kıpırdıyor" : st == 2 ? "Arkan temiz"
                 : st == 1 ? "Öğreniyor %" + String(s.det.learnPct()) : "Wi-Fi bekleniyor";
    String sub = st == 3 ? "Biri yaklaşıyor ya da odada yürüyor" : st == 4 ? "Kanal oynuyor, henüz kesin değil"
                 : st == 2 ? "Odada senden başka hareket yok"
                 : st == 1 ? "Masanda normal çalış, kalkma" : "Kart Wi-Fi'ye bağlanınca başlar";
    tft.fillRoundRect(8, DK_PY, SCR_W - 16, DK_PH, 10, bg);
    drawIcon(st == 3 ? I_PULSE : I_SENTRY, 24, DK_PY + 20, 40, DK_WHITE, bg);
    text(fit(big, F_MD, 216), 80, DK_PY + 26, F_MD, DK_WHITE, bg);
    text(fit(sub, F_XS, 216), 80, DK_PY + 52, F_XS, DK_WHITE, bg);
  }
  // puan çubuğu (panelin içinde, her seferinde)
  uint16_t bg = nbDeskBg(st);
  const int BX = 24, BY = DK_PY + DK_PH - 26, BW = SCR_W - 48, BH = 10;
  float sc = st >= 2 ? std::max(0.f, std::min(2.f, s.det.score)) : 0;
  tft.fillRect(BX, BY, BW, BH, mix565(bg, DK_DARK, 0.35f));
  tft.fillRect(BX, BY, (int)(BW * sc / 2), BH, DK_WHITE);
  tft.drawFastVLine(BX + BW / 2, BY - 3, BH + 6, DK_WHITE);
  // alt satırlar
  const int LY = DK_PY + DK_PH + 8;
  fillBg(0, LY, SCR_W, 46);
  String who;
  if (agApproaching(who)) {
    tft.fillCircle(16, LY + 8, 4, ST_RED);
    text(fit("Yaklaşan: " + who, F_SM, 284), 26, LY + 8, F_SM, ST_RED, C_BG, ML_DATUM);
  } else {
    text(vlLinked() ? "Yaklaşan cihaz yok (Wi-Fi + Bluetooth)" : "Bluetooth için DAXEN Gözcü'yü aç", 12, LY + 8, F_XS,
         C_TEXT3, C_BG, ML_DATUM);
  }
  text(fit(nbSourceText() + " · " + nbSensName(nbSensGet()), F_XS, 296), 12, LY + 28, F_XS, C_TEXT3, C_BG, ML_DATUM);
  if (full) {
    fillBg(0, ST_BY, SCR_W, SCR_H - ST_BY);
    button(8, ST_BY + 2, 150, 32, "Yeniden öğren", B_NORMAL, I_REFRESH);
    button(164, ST_BY + 2, 148, 32, "Kapat", B_NORMAL, I_CLOSE);
  }
}
static void nbDeskTap(int x, int y) {
  if (y < ST_BY) return;
  if (x < 160) {
    nbRelearn();
    toast("Masanda normal çalış: 15 sn öğreniyor");
    nbDeskDraw(false);
  } else {
    nbDeskSet(false);
    nbDraw(true);
  }
}
static void nbDeskOpen() {
  if (!wifiConnected()) {
    toast("Önce Wi-Fi'ye bağlan");
    return;
  }
  nbDeskSet(true);
  nbDeskDraw(true);
  alertBox("Masa modu",
           "15 sn masanda normal çalış: kart senin küçük hareketlerini öğrenir. Sonra arkandan biri gelirse ekran "
           "kırmızı olur, ışık yanıp söner. En iyi yer: kart masanın önünde, modem ile senin arandaki çizgi "
           "sırtının arkasından geçsin (modem 3-8 m uzakta). Gözcü bağlıysa telefon titrer.");
}

static void nbDrawList(bool full) {
  Sentry& s = nbGet();
  if (full) {
    header("Olaylar");
    fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  }
  const int RH = 34, Y0 = HDR_H, VIS = (SCR_H - Y0) / RH;
  if (!s.evN) {
    emptyState(Y0, SCR_H - Y0, I_SENTRY, "Kayıtlı olay yok", "Nöbet sürerken hareket ve ışık değişimi buraya yazılır");
    return;
  }
  nbTop = constrain(nbTop, 0, std::max(0, s.evN - VIS));
  for (int k = 0; k < VIS; k++) {
    int i = s.evN - 1 - (nbTop + k);
    int y = Y0 + k * RH;
    if (i < 0) {
      fillBg(0, y, SCR_W, RH);
      continue;
    }
    const StEvent& e = s.ev[i];
    listRow(y, RH, e.kind == SE_MOTION ? I_PULSE : I_LIGHT, nbEventText(e), "", nbTime(e.t, true), false, false,
            e.kind == SE_MOTION ? ST_RED : C_TEXT);
  }
  scrollBar(Y0, SCR_H - Y0, nbTop, VIS, s.evN);
}

static void nbDraw(bool full) {
  if (nbDeskGet()) {
    nbDeskDraw(full);
    return;
  }
  if (nbList) {
    nbDrawList(full);
    return;
  }
  if (full) {
    header("Oda Nöbetçisi");
    fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  }
  nbDrawTop();
  nbDrawGraph();
  nbDrawStrip();
  nbDrawEvents();
  nbDrawButtons();
  nbLastN = nbGet().evN;
  if (full && nbAskSeen) {
    nbAskSeen = false;
    nbSummary();
  }
}

static void nbTick() {
  if (nbList || shellOverlayActive()) return;
  uint32_t ms = millis();
  if (ms - nbDrawAt < 250) return;
  nbDrawAt = ms;
  if (nbDeskGet()) {
    if (!(toastUntil && (int32_t)(toastUntil - ms) > 0)) nbDeskDraw(false);
    return;
  }
  nbDrawTop();
  nbDrawGraph();
  if (toastUntil && (int32_t)(toastUntil - ms) > 0) return;  // alttaki bildirim balonu silinmesin
  if (nbGet().evN != nbLastN || (ms / 1000) % 10 == 0) {  // olay geldi ya da şeridin "şimdi"si kaydı
    nbDrawStrip();
    nbDrawEvents();
    nbDrawButtons();
    nbLastN = nbGet().evN;
    nbSeen();  // ekrandayken görülmüş sayılır
  }
}

static void nbMenu() {
  menu("Oda Nöbetçisi", {"Masa modu (arkamı kolla)", "Hassasiyet: " + String(nbSensName(nbSensGet())), "Olayları temizle",
                         "Nasıl çalışır?", String("Ölçüm kaydı: ") + (nbLogGet() ? "açık" : "kapalı")}, [](int c) {
    if (c == 0) {
      nbDeskOpen();
      return;
    }
    c--;
    if (c == 0) {
      menu("Hassasiyet", {"Yüksek (küçük hareketler)", "Orta", "Düşük (evcil hayvan, perde)"},
           [](int k) {
             if (k < 0) return;
             nbSetSens((uint8_t)k);
             nbDraw(true);
           },
           nbSensGet());
    } else if (c == 1) {
      dialog("Olayları temizle", "Kayıtlı bütün olaylar silinsin mi?", {"Vazgeç", "Sil"}, [](int k) {
        if (k != 1) return;
        nbClear();
        nbDraw(true);
      });
    } else if (c == 2) {
      alertBox("Nasıl çalışır?",
               "Modemden gelen Wi-Fi sinyali odadaki insanlardan yansır. Biri yürüyünce kartın ölçtüğü sinyal "
               "titrer. Kart önce boş odayı 15 sn öğrenir, sonra fazlasını hareket sayar. Işık sensörü lamba ve "
               "kapı değişimini yakalar. Kart odada, modemle arasında kalan yerde en iyi çalışır.");
    } else if (c == 3) {
      nbLogSet(!nbLogGet());
      toast(nbLogGet() ? "Ölçümler SD'ye yazılıyor (/daxen/nobetci/olcum.csv, en çok 1 saat)" : "Ölçüm kaydı kapandı");
    }
  });
}

static void nbTap(int x, int y) {
  Sentry& s = nbGet();
  if (nbDeskGet()) {
    nbDeskTap(x, y);
    return;
  }
  if (nbList) return;
  if (y >= ST_EY && y < ST_BY && s.evN) {
    nbList = true;
    nbTop = 0;
    nbDraw(true);
    return;
  }
  if (y < ST_BY) return;
  if (x < 151) {
    if (s.armed) nbArm(false);
    else {
      if (!wifiConnected()) {
        toast("Önce Wi-Fi'ye bağlan");
        return;
      }
      nbArm(true);
      toast("15 sn içinde odadan çık");
    }
    nbDraw(true);
  } else if (x < 270) {
    if (s.mode == SM_WATCH || s.mode == SM_LEARN) {
      nbRelearn();
      toast("Oda yeniden öğreniliyor, hareket etme");
      nbDraw(true);
    }
  } else {
    nbMenu();
  }
}

static void nbSwipe(int dir) {
  if (!nbList) return;
  if (dir == SW_UP) nbTop += 5;
  else if (dir == SW_DOWN) nbTop -= 5;
  else return;
  nbDrawList(false);
}

static bool nbBack() {
  if (nbDeskGet()) {
    nbDeskSet(false);
    nbDraw(true);
    return true;
  }
  if (!nbList) return false;
  nbList = false;
  nbDraw(true);
  return true;
}

static void nbSummary() {
  Sentry& s = nbGet();
  if (s.unseen <= 0) return;
  int mo = 0, li = 0;
  uint32_t first = 0;
  for (int i = std::max(0, s.evN - s.unseen); i < s.evN; i++) {
    (s.ev[i].kind == SE_MOTION ? mo : li)++;
    if (!first) first = s.ev[i].t;
  }
  String m;
  if (mo) m += String(mo) + " hareket";
  if (li) m += String(m.length() ? ", " : "") + String(li) + " ışık değişimi";
  m += " oldu. İlki " + nbTime(first, true) + ".";
  nbSeen();
  dialog("Sen yokken…", m, {"Tamam", "Olayları gör"}, [](int c) {
    if (c != 1) return;
    nbList = true;
    nbTop = 0;
    nbDraw(true);
  });
}

static void nbOpenApp() {
  nbList = false;
  nbTop = 0;
  nbOpen(true);
  nbAskSeen = nbGet().unseen > 0;
}
static void nbCloseApp() {
  if (!vlLinked()) nbDeskSet(false);  // Gözcü açıksa telefonda sürer
  nbOpen(false);
}

static const App APP_SENTRY = {"Oda Nöbetçisi", "Nöbetçi", I_SENTRY, nbOpenApp, nbDraw, nbTap, nullptr, nbSwipe, nullptr, nbTick, nbBack, nbCloseApp};
