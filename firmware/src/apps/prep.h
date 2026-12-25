#pragma once
// Oturum yazılımının hazırlanması (Araçlar'da; Müzik, PFE 13 ve Klavye). İndirme sys/fetch.h'de, ağ görevinde sürer;
// bu ekran adımları, hatayı ve kalan işi gösterir. Çıkınca indirme arka planda devam eder. Hazır olunca
// (ekran açıksa) oturuma kendiliğinden geçilir. İnternet yolu tutmazsa "Telefondan yükle": dosyayı telefon
// indirir, kartın kendi sayfasına (/yazilim) bırakır; SD kartı çıkarmak ya da bilgisayar gerekmez.
#include "../os/shell.h"
#include "../ui/qr.h"

static uint8_t prepKind = 1;     // SS_MUSIC / SS_FUTBOL / SS_KLAVYE
static bool prepPhone = false;   // telefondan yükleme görünümü
static uint32_t prepReadyAt = 0;
static uint32_t prepWebAt = 0;
static const int PREP_ROW = 23, PREP_Y = HDR_H + 6;

static String prepName() { return SS_NAME[prepKind]; }

static void prepButtons(const FtJob& j) {
  fillBg(0, 202, SCR_W, 38);
  bool fail = j.stage == FT_FAILED, off = j.stage == FT_IDLE;
  if (j.stage == FT_READY) {
    button(12, 204, 296, 32, prepName() + " oturumunu aç", B_PRIMARY, I_PLAY);
  } else if (j.stage == FT_WIFI && !wifiConnected()) {
    button(12, 204, 144, 32, "Wi-Fi ayarları", B_PRIMARY, I_WIFI);
    button(164, 204, 144, 32, "Durdur", B_NORMAL, I_NONE);
  } else if (fail || off) {
    button(12, 204, 144, 32, fail && ftLowMem() ? "Başlatıp indir" : off ? "İndir" : "Yeniden dene", B_PRIMARY, I_REFRESH);
    button(164, 204, 144, 32, "Telefondan yükle", B_NORMAL, I_NONE);
  } else {
    button(12, 204, 144, 32, "Durdur", B_NORMAL, I_NONE);
    button(164, 204, 144, 32, "Telefondan yükle", B_NORMAL, I_NONE);
  }
}

// Adım satırları: bitti (dolu nokta ve tik), şimdi (halka), bekliyor (sönük), takıldı (çarpı)
static void prepSteps(const FtJob& j) {
  int cur = j.stage == FT_FAILED ? ftFailStep(j) : ftStepOf(j.stage);
  bool fail = j.stage == FT_FAILED;
  fillBg(0, PREP_Y, SCR_W, 5 * PREP_ROW);
  for (int i = 0; i < 5; i++) {
    int y = PREP_Y + i * PREP_ROW + PREP_ROW / 2;
    bool done = i < cur, now = i == cur;
    uint16_t col = done || now ? C_ACC : C_LINE;
    if (i) tft.drawFastVLine(20, y - PREP_ROW + 7, PREP_ROW - 14, i <= cur ? C_ACC : C_LINE);
    if (now && fail) drawIcon(I_CLOSE, 13, y - 7, 14, C_TEXT, C_BG);
    else if (done) drawIcon(I_CHECK, 13, y - 7, 14, C_ACC, C_BG);
    else tft.drawSmoothCircle(20, y, 5, col, C_BG);
    if (now && !fail) tft.fillSmoothCircle(20, y, 2, C_ACC, C_BG);
    text(FT_STEP[i], 36, y, F_SM, now ? C_TEXT : done ? C_TEXT2 : C_TEXT3, C_BG, ML_DATUM);
  }
  if (cur < 0) return;
  // Sağda: o adımın sayısı
  if (j.stage == FT_DOWN || j.stage == FT_OPEN || (fail && j.off))
    text("%" + String(ftPct(j)), 308, PREP_Y + 2 * PREP_ROW + PREP_ROW / 2, F_MD, C_TEXT, C_BG, MR_DATUM);
  if (j.stage == FT_COPY || j.stage == FT_VERIFY)
    text("%" + String(j.sub), 308, PREP_Y + cur * PREP_ROW + PREP_ROW / 2, F_MD, C_TEXT, C_BG, MR_DATUM);
  if (wifiConnected()) text(fit(wifiSsid(), F_XS, 150), 308, PREP_Y + PREP_ROW / 2, F_XS, C_TEXT3, C_BG, MR_DATUM);
}

static void prepStatus(const FtJob& j) {
  int y = PREP_Y + 5 * PREP_ROW + 4;
  fillBg(0, y, SCR_W, 202 - y);
  bool fail = j.stage == FT_FAILED;
  if (!fail && j.stage != FT_IDLE) {
    int pct = j.stage == FT_READY ? 100 : j.stage == FT_COPY || j.stage == FT_VERIFY ? j.sub : ftPct(j);
    progress(12, y + 1, 296, 3, pct, C_ACC);
  }
  String s = j.stage == FT_IDLE ? "Durduruldu." + (j.off ? " " + ftBytes(j.off) + " kartta; oradan sürer." : String("")) : ftLine(j);
  // Yeniden denenen hata da görünsün: kullanıcı neyin tutmadığını okuyabilsin
  if (j.stage <= FT_OPEN && j.err.length() && j.fails) s += "\nSon sorun: " + j.err;
  if (fail && j.off) s += ". " + ftBytes(j.off) + " kartta duruyor, oradan sürecek";
  auto ls = wrapText(s, F_XS, 296, fail ? 3 : 2);
  for (size_t i = 0; i < ls.size(); i++) text(ls[i], 12, y + (fail ? 0 : 8) + i * 15, F_XS, fail ? C_TEXT : C_TEXT2, C_BG);
}

static void prepPhoneDraw() {
  fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  if (!wifiConnected()) {
    emptyState(HDR_H, 150, I_WIFI_OFF, "Wi-Fi'ye bağlı değil", "Kart ve telefon aynı Wi-Fi ağında olmalı.");
    button(60, 196, 200, 36, "Wi-Fi ayarları", B_PRIMARY, I_WIFI);
    return;
  }
  if (!webRunning() && !webStart()) {
    if (!prepWebAt) prepWebAt = millis();
    bool waiting = millis() - prepWebAt < 10000;
    emptyState(HDR_H, SCR_H - HDR_H, I_TRANSFER, waiting ? "Sayfa açılıyor…" : "Sayfa açılamadı",
               waiting ? "Bulut bağlantısı duraklatılıyor." : (webError().length() ? webError() : String("Bellek yetmedi.")));
    return;
  }
  prepWebAt = 0;
  String code = webCode();
  static Qr q;
  qrMake(q, "http://" + wifiIp() + "/giris?k=" + code + "&r=/yazilim");
  int w = qrDraw(q, 8, HDR_H + 6, 140);
  int x = w + 20, tw = SCR_W - x - 8, y = HDR_H + 8;
  static const char* const T[3] = {"Telefonun aynı Wi-Fi'de olsun, kameradan bu kodu okut.", "Açılan sayfadaki düğmeyle dosyayı telefona indir.",
                                   "Aynı sayfada dosyayı seçip karta gönder."};
  for (int i = 0; i < 3; i++) {
    text(String(i + 1), x, y, F_SM, C_ACC, C_BG);
    auto ls = wrapText(T[i], F_XS, tw - 14, 3);
    for (size_t k = 0; k < ls.size(); k++) text(ls[k], x + 14, y + 1 + k * 14, F_XS, C_TEXT2, C_BG);
    y += std::max<int>(ls.size() * 14 + 6, 22);
  }
  text("Elle: http://" + wifiIp() + "/yazilim · kod " + code, 12, 180, F_XS, C_TEXT3, C_BG);
}
static void prepPhoneStatus(const FtJob& j) {
  fillBg(0, 196, SCR_W, 44);
  bool up = j.stage == FT_DOWN || j.stage == FT_VERIFY || j.stage == FT_COPY;
  if (up) {
    progress(12, 200, 296, 3, j.stage == FT_DOWN ? ftPct(j) : j.sub, C_ACC);
    text(fit(j.stage == FT_DOWN ? "Telefondan geliyor: " + ftLine(j) : ftLine(j), F_XS, 296), 12, 210, F_XS, C_TEXT2, C_BG);
  } else if (j.stage == FT_FAILED) {
    auto ls = wrapText(j.err, F_XS, 296, 2);
    for (size_t i = 0; i < ls.size(); i++) text(ls[i], 12, 200 + i * 15, F_XS, C_TEXT, C_BG);
  } else if (j.stage == FT_READY) {
    button(12, 200, 296, 36, prepName() + " oturumunu aç", B_PRIMARY, I_PLAY);
  } else {
    text("Dosya bekleniyor…", 12, 206, F_XS, C_TEXT3, C_BG);
  }
}

static void prepDraw(bool full) {
  if (full) header(prepName() + (prepPhone ? ": telefondan" : " hazırlanıyor"));
  FtJob j = ftGet();
  if (prepPhone) {
    prepPhoneDraw();
    if (webRunning()) prepPhoneStatus(j);
    return;
  }
  fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  prepSteps(j);
  prepStatus(j);
  prepButtons(j);
}

static void prepPhoneSet(bool on) {
  prepPhone = on;
  prepWebAt = 0;
  if (!on) webStop();
  prepDraw(true);
}

static void prepTap(int x, int y) {
  if (y < 194) return;
  FtJob j = ftGet();
  if (j.stage == FT_READY) {
    ssSwitchTo(prepKind);
    return;
  }
  if (prepPhone) {
    if (!wifiConnected()) settingsChild(SP_WIFI);
    return;
  }
  bool left = x < 160, idle = j.stage == FT_FAILED || j.stage == FT_IDLE;
  if (j.stage == FT_WIFI && !wifiConnected()) {
    if (left) settingsChild(SP_WIFI);
    else ftStop();
  } else if (!left) {
    prepPhoneSet(true);
    return;
  } else if (!idle) {
    ftStop();
  } else if (ftLowMem()) {
    ftRestartFetch(prepKind);
    return;
  } else {
    ftStart(prepKind, false);
  }
  prepDraw(false);
}

static void prepTick() {
  static uint32_t last = 0;
  static uint8_t lastStage = 0xFF;
  static String lastSig;
  if (millis() - last < 250) return;
  last = millis();
  FtJob j = ftGet();
  if (j.stage != FT_READY || j.kind != prepKind) {
    prepReadyAt = 0;
  } else if (!prepReadyAt) {
    prepReadyAt = millis();
  } else if (millis() - prepReadyAt > 1500) {  // "Hazır" görülsün, sonra geç
    prepReadyAt = 0;
    ssSwitchTo(prepKind);
    return;
  }
  if (prepPhone) {
    static bool was = false;
    bool run = webRunning() && wifiConnected();
    if (run != was || (prepWebAt && millis() - prepWebAt < 11000)) {
      was = run;
      prepDraw(false);
      return;
    }
    if (!run) return;
  }
  String sig = String(j.stage) + "|" + String(j.off) + "|" + String(j.sub) + "|" + String(j.fails) + "|" + j.err + "|" + String(wifiConnected());
  if (sig == lastSig) return;
  lastSig = sig;
  if (prepPhone) {
    prepPhoneStatus(j);
  } else {
    prepSteps(j);
    prepStatus(j);
    if (j.stage != lastStage) prepButtons(j);
  }
  lastStage = j.stage;
}

static bool prepBack() {
  if (!prepPhone) return false;
  prepPhoneSet(false);
  return true;
}
static void prepClose() {
  if (prepPhone) webStop();
  prepPhone = false;
}

static const App APP_PREP = {"Hazırlanıyor", "Hazırlık", I_DOWN, nullptr, prepDraw, prepTap, nullptr, nullptr, nullptr, prepTick, prepBack, prepClose};

static void prepOpen(uint8_t kind) {
  prepKind = kind;
  prepPhone = false;
  prepReadyAt = 0;
  ftStart(kind, false);
  appOpenChild(&APP_PREP);
}
