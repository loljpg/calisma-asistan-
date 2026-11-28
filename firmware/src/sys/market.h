#pragma once
// DAXEN VANE sistem katmanı · Piyasa verisi (docs/piyasa.md).
// Veri geçitten (gateway/piyasa, Vercel) iki yoldan gelir:
//   - Telefon Bluetooth'la bağlıysa telefon sorar ve yanıtı olduğu gibi yollar ('p' → 'P', sys/ble.h).
//     Kart şifreli bağlantı açmaz; bellek harcamaz.
//   - Telefon yoksa ağ görevi Wi-Fi'den şifreli bağlantıyla sorar (sys/net.h, mkNetPump).
// Son yanıt SD'de /daxen/piyasa.txt'de durur (SD yoksa bellekte); ekran açılınca okunur, kapanınca
// bırakılır. Ekran açıkken 3 dakikada bir sorulur; ekran bu açılışta bir kez açıldıysa arka planda
// 30 dakikada bir de (core/marketcalc.h). Hiç açılmadıysa hiç sorulmaz.

#define MK_URL "https://daxen-piyasa-sn-1cd0.vercel.app/api/piyasa"
#define MK_FILE "/daxen/piyasa.txt"
#define MK_TMP "/daxen/piyasa.tmp"
static const uint32_t MK_PHONE_WAIT = 25000;  // telefonun yanıtı için en çok

static uint32_t mkOkAt = 0, mkTryAt = 0, mkStamp = 0, mkGen = 0;
static volatile uint32_t mkAskAt = 0;  // telefona soruldu, yanıt bekleniyor
static volatile bool mkWant = false, mkIsOpen = false;
static bool mkUsed = false;  // ekran bu açılışta açıldı mı: açılmadıysa arka planda hiç sorulmaz
static uint8_t mkVia = MKV_NONE, mkPhoneMiss = 0;  // telefon art arda yanıt vermediyse Wi-Fi denenir
static String mkErr;
static String mkRam;  // SD yoksa son yanıt burada
static String mkFonCache;

static String mkFonlar() {
  Lock l;
  if (!mkFonCache.length()) {
    prefs.begin("piyasa", true);
    mkFonCache = prefs.getString("fon", "HVT");
    prefs.end();
  }
  return mkFonCache;
}
static void mkSetFonlar(const String& s) {
  char out[64];
  mkFonNormalize(s.c_str(), out, sizeof out);
  {
    Lock l;
    mkFonCache = out;
    prefs.begin("piyasa", false);
    prefs.putString("fon", out);
    prefs.end();
  }
  mkWant = true;
}
static String mkQuery() { return "fon=" + mkFonlar(); }

// Yanıtı saklar (Bluetooth'tan ya da Wi-Fi'den). Doğru biçimde değilse hata olarak yazılır.
static void mkTake(const uint8_t* p, size_t n, uint8_t via) {
  uint32_t stamp = 0;
  MkItem probe;
  bool ok = n > 6 && n < 16000 && mkParse((const char*)p, n, &probe, 1, &stamp) > 0;
  if (!ok) {
    String why;
    if (n > 4 && !memcmp(p, "ERR\t", 4)) why = String((const char*)p + 4).substring(0, std::min<size_t>(n - 4, 60));
    else why = "Geçitten beklenmeyen yanıt";
    Lock l;
    mkErr = why;
    return;
  }
  bool saved = false;
  if (sdOk) {
    if (!SD.exists("/daxen")) SD.mkdir("/daxen");
    File f = SD.open(MK_TMP, FILE_WRITE);
    if (f) {
      saved = f.write(p, n) == n;
      f.close();
      if (saved) {
        SD.remove(MK_FILE);
        saved = SD.rename(MK_TMP, MK_FILE);
      }
    }
  }
  Lock l;
  if (saved) mkRam = String();
  else {
    mkRam = String();
    mkRam.reserve(n + 1);
    for (size_t i = 0; i < n; i++) mkRam += (char)p[i];
  }
  mkOkAt = millis();
  mkStamp = stamp;
  mkVia = via;
  mkErr = "";
  mkGen++;
}

static void mkFail(const String& why) {
  Lock l;
  mkErr = why;
}

// Ekran için: son yanıtı okuyup ayrıştırır. Dönen: kalem sayısı (veri yoksa 0)
static int mkLoad(std::vector<MkItem>& out) {
  out.clear();
  String raw;
  {
    Lock l;
    raw = mkRam;
  }
  if (!raw.length() && sdOk && SD.exists(MK_FILE)) {
    File f = SD.open(MK_FILE, FILE_READ);
    if (f) {
      size_t n = std::min<size_t>(f.size(), 15999);
      raw.reserve(n + 1);
      char buf[257];  // String::concat sondaki NUL'u da kopyalar
      while (raw.length() < n) {
        int k = f.read((uint8_t*)buf, std::min<size_t>(sizeof buf - 1, n - raw.length()));
        if (k <= 0) break;
        buf[k] = 0;
        raw.concat(buf, k);
      }
      f.close();
    }
  }
  if (!raw.length()) return 0;
  int cnt = 0;
  for (const char* p = raw.c_str(); (p = strstr(p, "\nI\t")); p++) cnt++;
  out.resize(std::min(cnt, MK_MAX));
  uint32_t stamp = 0;
  int got = mkParse(raw.c_str(), raw.length(), out.data(), out.size(), &stamp);
  out.resize(std::max(got, 0));
  {
    Lock l;
    if (!mkStamp) mkStamp = stamp;  // açılıştan sonra ilk kez: dosyadaki zaman
  }
  return out.size();
}

static void mkOpen(bool on) {
  mkIsOpen = on;
  if (on) mkWant = mkUsed = true;
}
static void mkRefresh() { mkWant = true; }
static bool mkDueNow() {
  Lock l;
  if (!mkUsed && !mkWant) return false;
  return mkDue(millis(), mkOkAt, mkTryAt, mkIsOpen, mkWant);
}
static void mkMarkTry() {
  Lock l;
  mkTryAt = millis();
  if (!mkTryAt) mkTryAt = 1;
  mkWant = false;
}

static MkStatus mkStatus() {
  Lock l;
  MkStatus s;
  s.okAt = mkOkAt;
  s.stamp = mkStamp;
  s.gen = mkGen;
  s.via = mkVia;
  s.busy = mkAskAt != 0;
  s.err = mkErr;
  return s;
}
