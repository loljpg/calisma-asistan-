#pragma once
// DAXEN VANE · İlk açılış turu (dokunmatik, Wi-Fi, şehir, tema, ipuçları) ve çökme ekranı (özet +
// telefonla okunacak QR kod). İkisi de uygulama listesinde değil: tur ilk kurulumda (main.cpp) ve
// Görünüm → Tanıtım turu'ndan, çökme ekranı çökmeden sonraki açılışta ve Sistem'den açılır.
#include "../ui/qr.h"

// --- Tanıtım turu ---
static uint8_t tourStep = 0;
static const int TOUR_N = 6;

static void tourDraw(bool full) {
  if (full) header("Tanıtım · " + String(tourStep + 1) + "/" + String(TOUR_N), true, false);
  else btnClear();
  fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  static const char* const TT[TOUR_N] = {"Merhaba, ben DAXEN VANE", "Dokunmatik", "Wi-Fi", "Şehir", "Vurgu rengi", "Birkaç ipucu"};
  String body;
  switch (tourStep) {
    case 0: body = "Birkaç adımda kartını hazırlayalım. İstediğin an Atla'ya basabilirsin; hepsi sonra Ayarlar'da ve Görünüm'de."; break;
    case 1: body = "Dokunduğun yer kaçıyorsa dokunmatiği yeniden ayarla. Kalemle daha doğru olur."; break;
    case 2:
      body = wifiConnected() ? "Bağlısın: " + wifiSsid() + ". Saat, hava, piyasa ve güncellemeler buradan gelir."
                             : String("Saat, hava, piyasa ve güncellemeler için bir Wi-Fi ağı seç.");
      break;
    case 3: body = "Hava durumu ve ana ekran için şehrini seç."; break;
    case 4: body = "Beğendiğin rengi seç. Sonra Görünüm'den değiştirebilirsin."; break;
    default:
      body = "Ekranın üstünden aşağı kaydır: solda bildirimler, sağda sistem menüsü.\n"
#ifdef DX_DAXEN
             "Daxen'e dokun, basılı tut. Başlatıcıda simgeye basılı tut: sık kullan, taşı.";
#else
             "Topu tutup fırlat; kahramana basılı tut: kimlik kartı. Başlatıcıda simgeye basılı tut: sık kullan, taşı.";
#endif
      break;
  }
  text(TT[tourStep], 16, HDR_H + 22, F_MD, C_TEXT, C_BG, ML_DATUM);
  int y = HDR_H + 44;
  for (int a = 0; a <= (int)body.length();) {  // satır satır, her biri sarılır
    int b = body.indexOf('\n', a);
    if (b < 0) b = body.length();
    for (const String& l : wrapText(body.substring(a, b), F_SM, SCR_W - 32, 6)) {
      text(l, 16, y, F_SM, C_TEXT2, C_BG);
      y += 20;
    }
    a = b + 1;
  }
  if (tourStep == 4) {
    for (int i = 0; i < THEME_N; i++) {
      int cx = 28 + i * 38, cy = 168;
      tft.fillCircle(cx, cy, 14, THEMES[i].acc);
      if (i == cfg.theme) tft.drawCircle(cx, cy, 17, C_TEXT);
    }
  }
  const int by = SCR_H - 44;
  bool last = tourStep == TOUR_N - 1;
  button(12, by, 96, 34, last ? "Geri" : "Atla", B_GHOST);
  String act = tourStep == 1 ? "Ayarla" : tourStep == 2 ? (wifiConnected() ? "" : "Ağ seç") : tourStep == 3 ? "Şehir seç" : "";
  if (act.length()) button(116, by, 96, 34, act);
  button(220, by, 88, 34, last ? "Başla" : "İleri", B_PRIMARY);
}

static void tourFinish() {
  cfg.tourDone = true;
  saveConfig();
  appExit();
}

static void tourTap(int x, int y) {
  const int by = SCR_H - 44;
  if (tourStep == 4 && y >= 148 && y < 190) {
    int i = (x - 10) / 38;
    if (i >= 0 && i < THEME_N) {
      cfg.theme = i;
      themeApply(cfg.theme);
      saveConfig();
      tourDraw(true);
    }
    return;
  }
  if (y < by - 4) return;
  bool last = tourStep == TOUR_N - 1;
  if (x < 110) {
    if (last) {
      tourStep--;
      tourDraw(false);
    } else {
      tourFinish();
    }
  } else if (x < 214) {
    if (tourStep == 1)
      dialog("Dokunmatik ayarı", "Ekranda çıkan artıların ortasına sırayla dokun.", {"Vazgeç", "Başla"}, [](int c) {
        if (c == 1) {
          sysCalibrate();
          shellRedraw(true);
        }
      });
    else if (tourStep == 2 && !wifiConnected()) settingsChild(SP_WIFI);
#ifndef DX_MUSIC
    else if (tourStep == 3) wxSearch();
#endif
  } else if (last) {
    tourFinish();
  } else {
    tourStep++;
    tourDraw(false);
  }
}
static void tourSwipe(int dir) {
  if (dir == SW_LEFT && tourStep < TOUR_N - 1) tourStep++;
  else if (dir == SW_RIGHT && tourStep > 0) tourStep--;
  else return;
  tourDraw(false);
}
static void tourOpen() { tourStep = 0; }
static void tourClose() {
  if (!cfg.tourDone) {
    cfg.tourDone = true;  // geri ile çıkıldı: bir daha kendiliğinden açılmaz (Görünüm'den açılır)
    saveConfig();
  }
}
static const App APP_TOUR = {"Tanıtım", "Tanıtım", I_FLAG, tourOpen, tourDraw, tourTap, nullptr, tourSwipe, nullptr, nullptr, nullptr, tourClose};
static void tourStart() { appOpenChild(&APP_TOUR); }

// --- Çökme ekranı ---
static String crashQrText() {
  String s = "DAXEN VANE fw-" + String(FW_BUILD) + " " FW_VARIANT " cokme: " + diagLastCrash;
  s.replace("ö", "o");  // QR'a sığsın, her telefon aynı okusun
  s.replace("ü", "u");
  s.replace("ç", "c");
  s.replace("ş", "s");
  s.replace("ı", "i");
  s.replace("ğ", "g");
  return s.substring(0, 134);
}

static void crashDraw(bool full) {
  if (full) header("Kart yeniden başladı", true, false);
  fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  Qr q;
  qrMake(q, crashQrText());
  const int box = std::min(170, SCR_H - HDR_H - 8);
  int w = q.size ? std::max(1, box / (q.size + 8)) * (q.size + 8) : 0;
  qrDraw(q, SCR_W - 6 - w, HDR_H + (SCR_H - HDR_H - w) / 2, box);
  int tw = SCR_W - w - 26, y = HDR_H + 16;
  for (const String& l : wrapText("Bir hata yüzünden kart yeniden başladı. QR kodu telefonla okut, çıkan yazıyı Claude'a gönder.",
                                  F_SM, tw, 6)) {
    text(l, 10, y, F_SM, C_TEXT, C_BG);
    y += 20;
  }
  y += 6;
  for (const String& l : wrapText(diagLastCrash, F_XS, tw, 3)) {
    text(l, 10, y, F_XS, C_TEXT3, C_BG);
    y += 15;
  }
}
static void crashTap(int, int y) {
  if (y > HDR_H) appExit();
}
static const App APP_CRASH = {"Çökme", "Çökme", I_FLAG, nullptr, crashDraw, crashTap, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
static void crashShow() {
  if (diagLastCrash.length()) appOpenChild(&APP_CRASH);
}
