#pragma once
// Kart doktorunun kabuktaki yanı: ölçüm (shellTick başında) ve Ayarlar → Sistem → "Kendini sına"

static const char* dkEkran() { return shScreen == SH_APP && curApp ? curApp->name : shScreen == SH_HOME ? "Ana ekran" : "Uygulamalar"; }
static void dkTick() {
  static uint32_t son = 0, bas = 0, sure = 0;
  static uint32_t n = 0, uzun = 0, kop = 0;
  static const char* app = nullptr;
  static bool bagli = false, ilk = true;
  uint32_t ms = millis();
  if (ilk) {
    ilk = false, bas = ms;
    zkOlcum = dkOzet;
    if (diagLastCrash.length()) dkCokmeGonder = true;
  }
  if (scrOff) {
    son = 0;
  } else {
    if (son) sure += ms - son, n++, uzun = std::max(uzun, ms - son);
    son = ms;
  }
  bool b = wifiConnected();
  if (bagli && !b && !wifiOff) kop++;
  bagli = b;
  const char* a = dkEkran();
  if (!app) app = a;
  bool degisti = a != app;
  if (!(ms - bas >= 300000UL || (degisti && ms - bas >= 20000UL))) {  // kısa uğranan ekran sonrakine eklenir
    if (degisti) app = a;
    return;
  }
  if (timeOk()) {
    KartOlcum o;
    o.at = time(nullptr), o.up = ms / 60000;
    o.bos = dkKB(sysHeapFree()), o.blok = dkKB(sysHeapMaxAlloc()), o.enaz = dkKB(sysHeapMin());
    o.kare = sure ? std::min<uint32_t>(255, n * 1000 / sure) : 0;
    o.uzun = std::min<uint32_t>(65535, uzun);
    o.rssi = b ? wifiRssi() : 0, o.kop = std::min<uint32_t>(255, kop);
    String ad = scrOff ? String("ekran kapalı") : String(app);
    while (ad.length() >= sizeof o.app) ad = utf8Pop(ad);
    strcpy(o.app, ad.c_str());
    dkEkle(o);
  }
  app = a, bas = ms, sure = n = uzun = kop = 0;
}

// --- Kendini sına ---
enum { SINA_DOKUN, SINA_BELLEK, SINA_SD, SINA_WIFI, SINA_BULUT, SINA_EKRAN, SINA_N };
enum : uint8_t { KS_BEK, KS_IYI, KS_ZAYIF, KS_KOTU, KS_YOK };  // sonuç
struct SinaSatir {
  uint8_t d;
  String t;
};
static SinaSatir sinaS[SINA_N];
static int sinaAdim = 0, sinaNokta = 0, sinaSapma = 0;
static uint32_t sinaAt = 0;
static const char* const SINA_AD[SINA_N] = {"Dokunma", "Bellek", "SD kart", "Wi-Fi", "Bulut", "Ekran"};
static const int16_t SINA_NOKTA[3][2] = {{34, 62}, {286, 118}, {160, 212}};

static void sinaYaz(int i) {
  static const uint8_t IK[SINA_N] = {I_TARGET, I_CHIP, I_SD, I_WIFI, I_CLOUD, I_DISPLAY};
  static const char* const D[] = {"", "iyi", "zayıf", "kötü", "yapılmadı"};
  const SinaSatir& s = sinaS[i];
  bool simdi = i == sinaAdim;
  const int y = HDR_H + 1 + i * 29;
  fillBg(0, y, SCR_W, 28);
  hline(44, y + 28, SCR_W - 44);
  drawIcon(IK[i], 12, y + 4, 20, C_TEXT2, C_BG);
  text(SINA_AD[i], 44, y + 8, F_SM, C_TEXT, C_BG, ML_DATUM);
  text(fit(s.d ? s.t : simdi ? String("sınanıyor…") : String("sırada"), F_XS, 200), 44, y + 21, F_XS, s.d ? C_TEXT2 : C_TEXT3, C_BG, ML_DATUM);
  text(D[s.d], 308, y + 14, F_SM, s.d == KS_KOTU || s.d == KS_ZAYIF ? C_ACC : C_TEXT, C_BG, MR_DATUM);
}
static void sinaDraw(bool full) {
  if (full) header("Kendini sına", true, true);
  if (sinaAdim == SINA_DOKUN) {
    fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
    if (sinaNokta < 3) {
      int x = SINA_NOKTA[sinaNokta][0], y = SINA_NOKTA[sinaNokta][1];
      tft.drawCircle(x, y, 13, C_ACC);
      tft.drawCircle(x, y, 7, C_ACC);
      tft.fillCircle(x, y, 2, C_TEXT);
    }
    text("Dairenin ortasına dokun (" + String(sinaNokta + 1) + "/3)", 160, 150, F_SM, C_TEXT2, C_BG, MC_DATUM);
    return;
  }
  fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  for (int i = 0; i < SINA_N; i++) sinaYaz(i);
  if (sinaAdim >= SINA_N)
    text(cloudOk ? "Raporu telefon uygulamasındaki Ayarlar'dan paylaş" : "Rapor SD kartta: daxen/sys/sina.txt", 160, 222, F_XS, C_TEXT3, C_BG, MC_DATUM);
}
static void sinaOpen() {
  for (auto& s : sinaS) s.d = KS_BEK, s.t = "";
  sinaAdim = SINA_DOKUN, sinaNokta = sinaSapma = 0, sinaAt = millis(), dkBulut = 0;
}
static void sinaBitti(uint8_t d, const String& t) {
  sinaS[sinaAdim].d = d, sinaS[sinaAdim].t = t;
  sinaAdim++, sinaAt = millis();
  if (sinaAdim == SINA_DOKUN + 1 || sinaAdim >= SINA_N) return sinaDraw(false);
  sinaYaz(sinaAdim - 1), sinaYaz(sinaAdim);
}
static void sinaTap(int x, int y) {
  if (sinaAdim != SINA_DOKUN || y < HDR_H) return;
  int dx = x - SINA_NOKTA[sinaNokta][0], dy = y - SINA_NOKTA[sinaNokta][1];
  sinaSapma = std::max(sinaSapma, (int)sqrtf(dx * dx + dy * dy));
  sinaNokta++, sinaAt = millis();
  if (sinaNokta < 3) return sinaDraw(false);
  sinaBitti(sinaSapma <= 14 ? KS_IYI : sinaSapma <= 24 ? KS_ZAYIF : KS_KOTU, "en çok " + String(sinaSapma) + " piksel sapma");
}

static bool sinaSd(String& t, uint8_t& d) {  // 16 KB yazar, okur, karşılaştırır, siler; atölyenin karesi kadar tek okuma
  static const char* const F = "/daxen/sys/sina.tmp";
  if (!sdOk) return d = KS_YOK, t = "kart takılı değil", true;
  if (!SD.exists("/daxen")) SD.mkdir("/daxen");
  if (!SD.exists("/daxen/sys")) SD.mkdir("/daxen/sys");
  uint8_t b[512];
  auto dolu = [&](int i) {
    for (int k = 0; k < 512; k++) b[k] = (uint8_t)(i * 31 + k * 7);
  };
  uint32_t t0 = millis();
  File f = SD.open(F, FILE_WRITE);
  bool ok = (bool)f;
  for (int i = 0; ok && i < 32; i++) dolu(i), ok = f.write(b, 512) == 512;
  if (f) f.close();
  uint32_t t1 = millis();
  f = ok ? SD.open(F) : File();
  ok = ok && f;
  for (int i = 0; ok && i < 32; i++) {
    uint8_t o[512];
    ok = f.read(o, 512) == 512;
    dolu(i);
    ok = ok && !memcmp(o, b, 512);
  }
  if (f) f.close();
  uint32_t t2 = millis();
  SD.remove(F);
  if (!ok) return d = KS_KOTU, t = "yazılan geri okunamadı", true;
  uint32_t off, len, kare = 0;
  if (packOk && packFind("golge", off, len)) {
    std::vector<uint8_t> k(2048);
    uint32_t m0 = micros();
    for (int i = 0; i < 5; i++) packRead(off + (len / 6) * i, k.data(), k.size());
    kare = (micros() - m0) / 500;  // ms'nin onda biri
  }
  uint32_t kb = 16000 / std::max<uint32_t>(1, t1 - t0), ko = 16000 / std::max<uint32_t>(1, t2 - t1);
  d = kare > 100 || kb < 40 ? KS_ZAYIF : KS_IYI;
  t = "yaz " + String(kb) + ", oku " + String(ko) + " KB/sn" + (kare ? ", kare " + String(kare / 10) + "," + String(kare % 10) + " ms" : String());
  return true;
}
static void sinaRaporla() {
  static const char* const D[] = {"-", "iyi", "zayıf", "kötü", "yapılmadı"};
  String s = "Kart raporu · fw-" + String(FW_BUILD) + " " FW_VARIANT " · " + (timeOk() ? ajSaat(time(nullptr)) : String("saat yok")) + "\n";
  for (int i = 0; i < SINA_N; i++) s += String(SINA_AD[i]) + ": " + D[sinaS[i].d] + (sinaS[i].t.length() ? ", " + sinaS[i].t : String()) + "\n";
  s += bootReason + "\n";
  if (diagLastCrash.length()) s += "Çökme: " + diagLastCrash + "\n";
  s += "Özet: " + dkOzet() + "\n";
  if (sdOk) {
    File f = SD.open("/daxen/sys/sina.txt", FILE_WRITE);
    if (f) f.print(s), f.close();
  }
  Lock l;
  dkRapor = s;
  dkSinaGonder = true;
}
static void sinaTick() {
  uint32_t ms = millis();
  if (sinaAdim >= SINA_N || ov.kind || ms - sinaAt < (sinaAdim == SINA_DOKUN ? 20000u : 250u)) return;
  uint8_t d = KS_IYI;
  String t;
  switch (sinaAdim) {
    case SINA_DOKUN: return sinaBitti(KS_YOK, sinaNokta ? "yarım kaldı" : "dokunulmadı");
    case SINA_BELLEK: {
      int blok = sysHeapMaxAlloc() / 1024;
      bool saglam = true;
#ifndef HOST
      saglam = heap_caps_check_integrity_all(false);
#endif
      d = !saglam || blok < 30 ? KS_KOTU : blok < 38 ? KS_ZAYIF : KS_IYI;  // şifreli bağlantı tek parça ~38 KB ister
      t = saglam ? "boş " + String(sysHeapFree() / 1024) + ", en büyük parça " + String(blok) + " KB" : String("bellek bozulmuş");
      break;
    }
    case SINA_SD: sinaSd(t, d); break;
    case SINA_WIFI: {
      if (!wifiConnected()) {
        d = KS_YOK, t = wifiOff ? "Wi-Fi kapalı" : "bağlı değil";
        break;
      }
      int r = wifiRssi();
      d = r >= -70 ? KS_IYI : r >= -80 ? KS_ZAYIF : KS_KOTU;
      t = String(r) + " dBm";
      break;
    }
    case SINA_BULUT:
      if (!wifiConnected() || !cfg.dbUrl.length() || !cfg.email.length()) {
        d = KS_YOK, t = wifiConnected() ? "bulut hesabı yok" : "internet yok";
        break;
      }
      if (!dkBulut) dkBulut = 1;
      if (dkBulut == 1 && ms - sinaAt < 20000) return;  // ağ görevini bekle
      d = dkBulut != 2 || dkBulutMs < 0 ? KS_KOTU : dkBulutMs > 5000 ? KS_ZAYIF : KS_IYI;
      t = dkBulut != 2 ? "20 saniyede yanıt yok" : dkBulutMs < 0 ? "yanıt yok (" + String(-dkBulutMs) + ")" : String((int)dkBulutMs) + " ms";
      dkBulut = 0;
      break;
    case SINA_EKRAN: {
      uint32_t m0 = micros();
      for (int i = 0; i < 4; i++) tft.fillRect(0, HDR_H, SCR_W, SCR_H - HDR_H, C_BG);
      uint32_t tam = (micros() - m0) / 4 * 240 / (SCR_H - HDR_H) / 100;  // tam ekran, ms'nin onda biri
      uint32_t ort = dxSureN ? dxSureTop / dxSureN / 1000 : 0, enc = dxSureMax / 1000;
      d = tam > 400 || enc > 60 ? KS_ZAYIF : KS_IYI;
      t = "tam ekran " + String(tam / 10) + " ms" + (dxSureN ? ", Daxen " + String(ort) + "/" + String(enc) + " ms" : String());
      break;
    }
  }
  sinaBitti(d, t);
  if (sinaAdim >= SINA_N) sinaRaporla(), sinaDraw(false);
}
static const App APP_SINA = {"Kendini sına", "Kendini sına", I_PULSE, sinaOpen, sinaDraw, sinaTap, nullptr, nullptr, nullptr, sinaTick, nullptr, nullptr};
static void sinaAc() { appOpenChild(&APP_SINA); }
