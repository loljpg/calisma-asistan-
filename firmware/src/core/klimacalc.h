#pragma once
// DAXEN VANE · Klima hesapları (kartsız, bilgisayarda test edilir): marka tablosu, klimanın durumu ve
// kalıcı biçimi, kumandadan öğrenilen ham sinyalin dosya biçimi, marka arama sırası.
// Gönderme ve alma sys/ir.h (IRremoteESP8266), ekran apps/klima.h. Ayrıntı: docs/klima.md.
//
// Protokol numaraları IRremoteESP8266 2.8.6'nın decode_type_t sırasıdır; sys/ir.h static_assert ile
// denetler (kütüphane sürümü değişirse derleme durur).
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

enum KlmProto : int16_t {
  KLMP_NONE = -1,
  KLMP_LG = 10,
  KLMP_COOLIX = 15,
  KLMP_DAIKIN = 16,
  KLMP_KELVINATOR = 18,
  KLMP_MITSUBISHI = 20,
  KLMP_GREE = 24,
  KLMP_TOSHIBA = 32,
  KLMP_FUJITSU = 33,
  KLMP_MIDEA = 34,
  KLMP_HAIER = 38,
  KLMP_HITACHI = 40,
  KLMP_HAIER_YRW02 = 44,
  KLMP_WHIRLPOOL = 45,
  KLMP_SAMSUNG = 46,
  KLMP_ELECTRA = 48,
  KLMP_PANASONIC = 49,
  KLMP_LG2 = 51,
  KLMP_DAIKIN2 = 53,
  KLMP_VESTEL = 54,
  KLMP_TCL = 57,
  KLMP_SHARP = 62,
  KLMP_BOSCH = 120,
};

struct KlmBrand {
  const char* name;  // ekranda (kumandanın üstündeki marka)
  int16_t proto;
  int16_t model;  // -1: kütüphanenin varsayılanı
};

// Arama sırası: Türkiye'deki okul ve dershanelerde sık görülenler başta. Aynı protokolü kullanan
// markalar tek satırda (kütüphanenin belgelerindeki marka listesinden).
static const KlmBrand KLM_BRANDS[] = {
    {"Vestel", KLMP_VESTEL, -1},
    {"Mitsubishi Electric", KLMP_MITSUBISHI, -1},
    {"Daikin · Airfel", KLMP_DAIKIN, -1},
    {"Beko · Midea · Toshiba (Coolix)", KLMP_COOLIX, -1},
    {"Samsung", KLMP_SAMSUNG, -1},
    {"LG", KLMP_LG2, -1},
    {"Gree", KLMP_GREE, -1},
    {"Midea · Trotec · Comfee", KLMP_MIDEA, -1},
    {"Toshiba · Carrier", KLMP_TOSHIBA, -1},
    {"Fujitsu", KLMP_FUJITSU, -1},
    {"Panasonic", KLMP_PANASONIC, -1},
    {"Hitachi", KLMP_HITACHI, -1},
    {"Haier", KLMP_HAIER_YRW02, -1},
    {"AUX · Electra · AEG", KLMP_ELECTRA, -1},
    {"TCL · Daewoo", KLMP_TCL, -1},
    {"Sharp", KLMP_SHARP, -1},
    {"Bosch", KLMP_BOSCH, -1},
    {"Whirlpool", KLMP_WHIRLPOOL, -1},
    {"Kelvinator · Gree (eski)", KLMP_KELVINATOR, -1},
    {"Daikin (ARC4xx)", KLMP_DAIKIN2, -1},
    {"LG (eski kumanda)", KLMP_LG, -1},
    {"Haier (eski kumanda)", KLMP_HAIER, -1},
};
static const int KLM_BRAND_N = sizeof KLM_BRANDS / sizeof KLM_BRANDS[0];

// Protokolün tablodaki ilk satırı (-1: yok)
static int klmBrandOf(int16_t proto) {
  for (int i = 0; i < KLM_BRAND_N; i++)
    if (KLM_BRANDS[i].proto == proto) return i;
  return -1;
}
static bool klmKnown(int16_t proto) { return klmBrandOf(proto) >= 0; }

enum KlmMode : uint8_t { KLMM_AUTO, KLMM_COOL, KLMM_HEAT, KLMM_DRY, KLMM_FAN, KLMM_N };
enum KlmFan : uint8_t { KLMF_AUTO, KLMF_LOW, KLMF_MID, KLMF_HIGH, KLMF_N };
static const char* const KLM_MODE_NAME[KLMM_N] = {"Oto", "Soğuk", "Sıcak", "Nem", "Fan"};
static const char* const KLM_FAN_NAME[KLMF_N] = {"Oto", "1", "2", "3"};
static const int KLM_TMIN = 16, KLM_TMAX = 30;

struct KlmState {
  int16_t proto = KLMP_NONE;
  int16_t model = -1;
  bool power = false;
  uint8_t mode = KLMM_COOL;
  uint8_t temp = 24;
  uint8_t fan = KLMF_AUTO;
  bool swing = false;  // dikey salınım
  bool turbo = false;
  bool quiet = false;

  void fix() {
    if (mode >= KLMM_N) mode = KLMM_COOL;
    if (fan >= KLMF_N) fan = KLMF_AUTO;
    if (temp < KLM_TMIN) temp = KLM_TMIN;
    if (temp > KLM_TMAX) temp = KLM_TMAX;
    if (turbo && quiet) quiet = false;  // ikisi birden olmaz: sonraki seçilen kalır (klmTurbo/klmQuiet)
  }
  bool same(const KlmState& o) const {
    return proto == o.proto && model == o.model && power == o.power && mode == o.mode && temp == o.temp && fan == o.fan &&
           swing == o.swing && turbo == o.turbo && quiet == o.quiet;
  }
};

// Sıcaklık ayarı: fan kipinde anlamsız (kumandalar da göstermez)
static bool klmTempUsed(const KlmState& s) { return s.mode != KLMM_FAN; }
static void klmTurbo(KlmState& s, bool on) {
  s.turbo = on;
  if (on) s.quiet = false;
}
static void klmQuiet(KlmState& s, bool on) {
  s.quiet = on;
  if (on) s.turbo = false;
}

// Kalıcı biçim (NVS'te tek dize): "k1:proto,model,güç,kip,derece,fan,salınım,turbo,sessiz"
static String klmSave(const KlmState& s) {
  char b[64];
  snprintf(b, sizeof b, "k1:%d,%d,%d,%d,%d,%d,%d,%d,%d", s.proto, s.model, s.power, s.mode, s.temp, s.fan, s.swing, s.turbo,
           s.quiet);
  return b;
}
static bool klmLoad(const String& str, KlmState& out) {
  if (!str.startsWith("k1:")) return false;
  long v[9];
  const char* p = str.c_str() + 3;
  for (int i = 0; i < 9; i++) {
    char* e;
    v[i] = strtol(p, &e, 10);
    if (e == p || (i < 8 ? *e != ',' : *e != 0)) return false;
    p = e + (i < 8);
  }
  KlmState s;
  s.proto = klmKnown(v[0]) ? v[0] : KLMP_NONE;
  s.model = v[1] < -1 || v[1] > 100 ? -1 : v[1];
  s.power = v[2] != 0;
  s.mode = v[3] < 0 ? 255 : v[3];
  s.temp = v[4] < 0 ? 0 : v[4] > 99 ? 99 : v[4];
  s.fan = v[5] < 0 ? 255 : v[5];
  s.swing = v[6] != 0;
  s.turbo = v[7] != 0;
  s.quiet = v[8] != 0;
  s.fix();
  out = s;
  return true;
}

// Kısa özet: "Açık · Soğuk 24° · fan oto"
static String klmSummary(const KlmState& s) {
  if (!s.power) return "Kapalı";
  String t = String("Açık · ") + KLM_MODE_NAME[s.mode < KLMM_N ? s.mode : 0];
  if (klmTempUsed(s)) t += " " + String((int)s.temp) + "°";
  t += String(" · fan ") + (s.fan == KLMF_AUTO ? "oto" : KLM_FAN_NAME[s.fan < KLMF_N ? s.fan : 0]);
  return t;
}

// ---------------------------------------------------------------------------
// Ham sinyal (kumandadan öğrenilmiş tuş). Dosya: /daxen/klima/<ad>.ir
//   # DAXEN klima tuşu
//   khz 38
//   9000 4500 560 1690 …   (µs; işaret, boşluk, işaret … sırayla; satırlara bölünebilir)
// ---------------------------------------------------------------------------
#define KLM_DIR "/daxen/klima"
static const int KLM_RAW_MAX = 1024;  // alıcının ara belleği; Daikin gibi uzun klima sinyalleri ~600 kenar
static const int KLM_RAW_MIN = 12;    // bundan kısası gürültüdür (boşta kalan IO35 ya da ışık)

struct KlmRaw {
  uint16_t khz = 38;
  std::vector<uint16_t> us;
};

static String klmRawText(const KlmRaw& r) {
  String t = "# DAXEN klima tuşu\nkhz " + String((int)r.khz) + "\n";
  for (size_t i = 0; i < r.us.size(); i++) {
    t += String((int)r.us[i]);
    t += (i % 16 == 15 || i + 1 == r.us.size()) ? "\n" : " ";
  }
  return t;
}

// false: biçim bozuk, çok kısa ya da çok uzun
static bool klmRawParse(const char* s, KlmRaw& out) {
  KlmRaw r;
  bool head = false;
  while (*s) {
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n' || *s == ',') s++;
    if (!*s) break;
    if (*s == '#') {
      while (*s && *s != '\n') s++;
      continue;
    }
    if (!strncmp(s, "khz", 3)) {
      s += 3;
      long k = strtol(s, (char**)&s, 10);
      if (k < 20 || k > 60) return false;
      r.khz = k;
      head = true;
      continue;
    }
    if (*s < '0' || *s > '9') return false;
    char* e;
    long v = strtol(s, &e, 10);
    if (e == s || v <= 0 || v > 65535) return false;
    if ((int)r.us.size() >= KLM_RAW_MAX) return false;
    r.us.push_back((uint16_t)v);
    s = e;
  }
  if (!head || (int)r.us.size() < KLM_RAW_MIN) return false;
  if (r.us.size() % 2 == 0) r.us.pop_back();  // işaretle bitmeli (sondaki boşluk gönderilmez)
  out = r;
  return true;
}

// Dosya adı için güvenli ad (Türkçe harfler kalır; / \ : * ? " < > | ve baştaki nokta atılır)
static String klmFileName(const String& name) {
  String o;
  for (size_t i = 0; i < name.length(); i++) {
    char c = name[i];
    if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') continue;
    if ((uint8_t)c < 32) continue;
    if (!o.length() && (c == '.' || c == ' ')) continue;
    o += c;
  }
  while (o.length() && o[o.length() - 1] == ' ') o.remove(o.length() - 1);
  if (o.length() > 40) {
    size_t n = 40;
    while (n && ((uint8_t)o[n] & 0xC0) == 0x80) n--;  // UTF-8 harfin ortasından kesme
    o = o.substring(0, n);
    while (o.length() && o[o.length() - 1] == ' ') o.remove(o.length() - 1);
  }
  return o;
}

// ---------------------------------------------------------------------------
// Öğrenilen sinyal (sys/ir.h doldurur)
// ---------------------------------------------------------------------------
struct KlmCapture {
  KlmRaw raw;
  int16_t proto = KLMP_NONE;  // kütüphanenin tanıdığı protokol (klima olmayabilir)
  uint16_t bits = 0;
  bool overflow = false;
  bool isAc = false;  // klima durumu çözüldü (state geçerli)
  KlmState state;
};

// Yakalanan sinyal kullanılabilir mi (gürültü değil)
static bool klmCaptureOk(const KlmCapture& c) { return !c.overflow && (int)c.raw.us.size() >= KLM_RAW_MIN; }

// ---------------------------------------------------------------------------
// Marka arama: her markayla aynı komut gönderilir, klima tepki verince "Çalıştı".
// ---------------------------------------------------------------------------
static const uint32_t KLM_SCAN_STEP_MS = 5000;  // otomatik ilerlemede bir marka için bekleme

struct KlmScan {
  int idx = 0;
  bool autoRun = false;
  bool offTest = false;  // false: "aç 24° soğuk", true: "kapat"
  uint32_t sentAt = 0;
  int sent = 0;  // bu turda gönderilen marka sayısı

  KlmState probe(const KlmState& base) const {
    KlmState s = base;
    s.proto = KLM_BRANDS[idx].proto;
    s.model = KLM_BRANDS[idx].model;
    s.power = !offTest;
    if (!offTest) {
      s.mode = KLMM_COOL;
      s.temp = 24;
      s.fan = KLMF_AUTO;
      s.turbo = s.quiet = false;
    }
    return s;
  }
  void next() { idx = (idx + 1) % KLM_BRAND_N; }
  void prev() { idx = (idx + KLM_BRAND_N - 1) % KLM_BRAND_N; }
  // Otomatikte sıradaki markaya geçme zamanı geldi mi (son markadan sonra durur)
  bool due(uint32_t now) const { return autoRun && sentAt && now - sentAt >= KLM_SCAN_STEP_MS; }
};

// LED gücü: GPIO sürme gücü (direnç yokken akımı pinin iç direnci sınırlar). Docs/klima.md.
enum KlmPower : uint8_t { KLMW_LOW, KLMW_MID, KLMW_HIGH, KLMW_N };
static const char* const KLM_PWR_NAME[KLMW_N] = {"Düşük", "Orta", "Yüksek"};

// Gönderme sonucu
enum KlmSend : uint8_t { KLMS_OK, KLMS_NOBRAND, KLMS_UNSUP, KLMS_CLASH };
static const char* klmSendText(uint8_t r) {
  switch (r) {
    case KLMS_OK: return "Gönderildi";
    case KLMS_NOBRAND: return "Önce markayı seç";
    case KLMS_UNSUP: return "Bu marka bu yazılımda yok";
    default: return "Pilli saat takılı: IO27 onunla ortak";
  }
}
