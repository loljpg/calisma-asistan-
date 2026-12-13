#pragma once
// Ağ Radarı'nın donanımdan bağımsız hesapları (bilgisayarda test edilir): üretici tablosu (OUI),
// mDNS ters sorgusu, NetBIOS ad sorgusu, SSDP yanıtı, cihaz türü tahmini, ekrandaki konum ve
// bilinen cihazlar dosyasının satırları.
//
// Tarama (sys/radar.h): aynı ağdaki /24'ün her adresine ARP sorusu gider; yanıt veren her cihazın
// MAC adresi üretici tablosunda aranır. Sonra her cihaza bir ping (uzaklık: yanıt süresi), mDNS
// (Apple, Windows, yazıcılar, Chromecast adını söyler), NetBIOS (Windows) sorulur; SSDP (TV, modem,
// hoparlör) tek bir çoklu yayınla sorulur. Hepsi yalnızca kullanıcı Tara'ya bastığında (ya da
// "Yeni cihaz bildir" açıksa 10 dakikada bir, yalnızca ARP) yapılır; dışarıya hiçbir şey gitmez.
#include <vector>
#include <cstring>

enum RadKind : uint8_t { RK_UNKNOWN, RK_NET, RK_PHONE, RK_PC, RK_TV, RK_PRINTER, RK_SMART, RK_CONSOLE, RK_CAMERA, RK_SPEAKER, RK_N };
static const char* rkName(uint8_t k) {
  static const char* const T[RK_N] = {"Cihaz", "Modem / ağ", "Telefon", "Bilgisayar", "Televizyon",
                                      "Yazıcı", "Akıllı ev", "Oyun konsolu", "Kamera", "Hoparlör"};
  return k < RK_N ? T[k] : T[0];
}

static const char* rkLower(uint8_t k) {  // "Samsung telefon" gibi
  static const char* const T[RK_N] = {"cihazı", "modem", "telefon", "bilgisayar", "televizyon",
                                      "yazıcı", "akıllı ev cihazı", "oyun konsolu", "kamera", "hoparlör"};
  return k < RK_N ? T[k] : T[0];
}

// --- Üretici tablosu (tools/make_oui.py; varlık paketinde "oui") --------------------------------
// "OUI1" | u8 n | n × (u8 tür, u8 boy, ad) | u32 kayıt sayısı | kayıtlar: 3 bayt OUI + u8 üretici
struct OuiIndex {
  bool ok = false;
  std::vector<uint8_t> head;  // üretici adları ve türleri (yaklaşık 700 B)
  std::vector<uint16_t> at;   // head içinde her üreticinin başı
  uint32_t count = 0, recOff = 0;

  // b: dosyanın başı (en az başlık kadar; 2 KB yeter), total: dosyanın boyu
  bool parse(const uint8_t* b, size_t n, size_t total) {
    ok = false;
    head.clear();
    at.clear();
    if (n < 9 || memcmp(b, "OUI1", 4)) return false;
    size_t p = 5, nv = b[4];
    for (size_t i = 0; i < nv; i++) {
      if (p + 2 > n) return false;
      at.push_back((uint16_t)(p - 5));
      size_t len = b[p + 1];
      p += 2 + len;
      if (p > n) return false;
    }
    if (p + 4 > n) return false;
    count = (uint32_t)b[p] | (uint32_t)b[p + 1] << 8 | (uint32_t)b[p + 2] << 16 | (uint32_t)b[p + 3] << 24;
    recOff = p + 4;
    if (recOff + (size_t)count * 4 != total) return false;
    head.assign(b + 5, b + (p - 0));
    ok = true;
    return true;
  }
  int vendors() const { return (int)at.size(); }
  uint8_t kind(int v) const { return v >= 0 && v < vendors() ? head[at[v]] : RK_UNKNOWN; }
  String name(int v) const {
    if (v < 0 || v >= vendors()) return "";
    const uint8_t* q = &head[at[v]];
    String s;
    for (int i = 0; i < q[1]; i++) s += (char)q[2 + i];
    return s;
  }
  // rd(off, buf, n): dosyadan okur. Bulunamazsa -1.
  template <class R>
  int find(const uint8_t* mac, R rd) const {
    if (!ok || !count) return -1;
    uint32_t key = (uint32_t)mac[0] << 16 | mac[1] << 8 | mac[2];
    int32_t lo = 0, hi = (int32_t)count - 1;
    uint8_t r[4];
    while (lo <= hi) {
      int32_t mid = (lo + hi) / 2;
      if (!rd(recOff + (uint32_t)mid * 4, r, 4)) return -1;
      uint32_t k = (uint32_t)r[0] << 16 | r[1] << 8 | r[2];
      if (k == key) return r[3] < vendors() ? r[3] : -1;
      if (k < key) lo = mid + 1;
      else hi = mid - 1;
    }
    return -1;
  }
};

// Yerel yönetilen (rastgele) adres: telefonlar her ağa ayrı, uydurma bir adresle bağlanır
static bool macRandom(const uint8_t* m) { return (m[0] & 0x02) && !(m[0] & 0x01); }

// --- DNS biçimi (mDNS ve NetBIOS ortak) ----------------------------------------------------------
static void dnsHeader(uint8_t* o, uint16_t id, uint16_t flags) {
  memset(o, 0, 12);
  o[0] = id >> 8, o[1] = id & 255, o[2] = flags >> 8, o[3] = flags & 255;
  o[5] = 1;  // bir soru
}
// Sıkıştırmalı adı okur; dönüş: adın ardındaki konum (hata: 0). out: "a.b.c"
static size_t dnsName(const uint8_t* p, size_t n, size_t off, String* out) {
  size_t end = 0;
  int jumps = 0;
  if (out) *out = "";
  while (off < n) {
    uint8_t len = p[off];
    if (len == 0) return end ? end : off + 1;
    if ((len & 0xC0) == 0xC0) {
      if (off + 1 >= n || ++jumps > 16) return 0;
      if (!end) end = off + 2;
      off = ((len & 0x3F) << 8) | p[off + 1];
      continue;
    }
    if (len > 63 || off + 1 + len > n) return 0;
    if (out) {
      if (out->length()) *out += '.';
      for (int i = 0; i < len; i++) *out += (char)p[off + 1 + i];
      if (out->length() > 255) return 0;
    }
    off += 1 + len;
  }
  return 0;
}
static uint16_t be16(const uint8_t* b) { return (uint16_t)(b[0] << 8 | b[1]); }

// mDNS ters sorgusu: "d.c.b.a.in-addr.arpa" PTR. Cihazın 5353'üne tek yayın gönderilir; yanıt
// (eski usul tek yayın) aynı kimlikle bizim kapımıza gelir.
static int mdnsPtrQuery(uint8_t* o, int cap, const uint8_t* ip, uint16_t id) {
  if (cap < 64) return 0;
  dnsHeader(o, id, 0);
  int p = 12;
  for (int i = 3; i >= 0; i--) {
    String s(ip[i]);
    o[p++] = s.length();
    for (size_t k = 0; k < s.length(); k++) o[p++] = s[k];
  }
  const char* tail[] = {"in-addr", "arpa"};
  for (auto t : tail) {
    int l = strlen(t);
    o[p++] = l;
    memcpy(o + p, t, l);
    p += l;
  }
  o[p++] = 0;
  o[p++] = 0, o[p++] = 12;  // PTR
  o[p++] = 0, o[p++] = 1;   // IN
  return p;
}
// Yanıttaki ilk PTR kaydının hedefi, ".local" atılmış ("Sinan-iPhone"). Değilse boş.
static String mdnsPtrAnswer(const uint8_t* p, size_t n, uint16_t id) {
  if (n < 12 || be16(p) != id || !(p[2] & 0x80)) return "";
  int qd = be16(p + 4), an = be16(p + 6);
  size_t off = 12;
  for (int i = 0; i < qd; i++) {
    off = dnsName(p, n, off, nullptr);
    if (!off || off + 4 > n) return "";
    off += 4;
  }
  for (int i = 0; i < an; i++) {
    off = dnsName(p, n, off, nullptr);
    if (!off || off + 10 > n) return "";
    uint16_t type = be16(p + off), rdl = be16(p + off + 8);
    size_t rd = off + 10;
    if (rd + rdl > n) return "";
    if (type == 12) {
      String nm;
      if (!dnsName(p, n, rd, &nm)) return "";
      if (nm.endsWith(".local")) nm = nm.substring(0, nm.length() - 6);
      return nm;
    }
    off = rd + rdl;
  }
  return "";
}

// NetBIOS düğüm durumu sorgusu ("*" adı, NBSTAT): Windows ve Samba bilgisayar adını söyler
static int nbstatQuery(uint8_t* o, int cap, uint16_t id) {
  if (cap < 50) return 0;
  dnsHeader(o, id, 0);
  int p = 12;
  o[p++] = 32;
  for (int i = 0; i < 16; i++) {
    uint8_t c = i == 0 ? '*' : 0;
    o[p++] = 'A' + (c >> 4);
    o[p++] = 'A' + (c & 15);
  }
  o[p++] = 0;
  o[p++] = 0, o[p++] = 0x21;  // NBSTAT
  o[p++] = 0, o[p++] = 1;
  return p;
}
// Yanıttaki iş istasyonu adı (son eki 0x00, grup olmayan ilk ad)
static String nbstatAnswer(const uint8_t* p, size_t n, uint16_t id) {
  if (n < 12 || be16(p) != id || !(p[2] & 0x80) || be16(p + 6) < 1) return "";
  size_t off = dnsName(p, n, 12, nullptr);
  if (!off || off + 10 > n || be16(p + off) != 0x21) return "";
  size_t rd = off + 10, rdl = be16(p + off + 8);
  if (rd + rdl > n || rdl < 1) return "";
  int cnt = p[rd];
  if (rd + 1 + (size_t)cnt * 18 > n) return "";
  for (int i = 0; i < cnt; i++) {
    const uint8_t* e = p + rd + 1 + i * 18;
    uint16_t fl = be16(e + 16);
    if (e[15] != 0x00 || (fl & 0x8000)) continue;
    String s;
    for (int k = 0; k < 15; k++)
      if (e[k] >= 32 && e[k] < 127) s += (char)e[k];
    s.trim();
    if (s.length()) return s;
  }
  return "";
}

// --- SSDP (UPnP) ------------------------------------------------------------------------------
static const char SSDP_MSEARCH[] =
    "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 2\r\nST: ssdp:all\r\n\r\n";
struct SsdpInfo {
  String server, st;
  uint8_t kind = RK_UNKNOWN;
  String product;  // SERVER başlığından kısa ad ("Roku", "Samsung")
};
static String ssdpHeader(const String& r, const char* key) {
  String low = r;
  low.toLowerCase();
  String k = String("\n") + key + ":";
  k.toLowerCase();
  int i = low.indexOf(k);
  if (i < 0) return "";
  int s = i + k.length(), e = r.indexOf('\n', s);
  String v = r.substring(s, e < 0 ? r.length() : e);
  v.trim();
  return v;
}
static uint8_t kindFromText(const String& t0) {
  String t = t0;
  t.toLowerCase();
  auto has = [&](const char* k) { return t.indexOf(k) >= 0; };
  if (has("internetgatewaydevice") || has("wandevice") || has("wanconnection") || has("router") || has("modem")) return RK_NET;
  if (has("printer") || has("epson") || has("brother") || has("canon") || has("laserjet") || has("deskjet")) return RK_PRINTER;
  if (has("sonos") || has("speaker") || has("soundbar") || has("homepod") || has("echo")) return RK_SPEAKER;
  if (has("playstation") || has("xbox") || has("nintendo")) return RK_CONSOLE;
  if (has("camera") || has("ipcam") || has("hikvision") || has("ezviz")) return RK_CAMERA;
  if (has("mediarenderer") || has("dial-multiscreen") || has("dial") || has("tv") || has("webos") || has("tizen") ||
      has("bravia") || has("roku") || has("chromecast") || has("vestel"))
    return RK_TV;
  if (has("iphone") || has("android") || has("galaxy") || has("redmi") || has("ipad") || has("pixel") || has("huawei-") ||
      has("oppo") || has("phone"))
    return RK_PHONE;
  if (has("macbook") || has("imac") || has("mac-mini") || has("desktop-") || has("laptop") || has("windows") || has("-pc") ||
      has("notebook") || has("thinkpad"))
    return RK_PC;
  if (has("esp") || has("tasmota") || has("shelly") || has("tuya") || has("hue") || has("nest") || has("smart"))
    return RK_SMART;
  return RK_UNKNOWN;
}
static bool ssdpParse(const String& r, SsdpInfo& out) {
  if (!r.startsWith("HTTP/1.1 200") && !r.startsWith("NOTIFY")) return false;
  out.server = ssdpHeader(r, "server");
  out.st = ssdpHeader(r, "st");
  out.kind = kindFromText(out.server + " " + out.st);
  out.product = "";
  // "Linux/4.9 UPnP/1.0 Roku/9.4": UPnP dışındaki son belirteç (işletim sistemi değilse)
  String s = out.server;
  int i = s.length();
  while (i > 0) {
    int j = s.lastIndexOf(' ', i - 1);
    String tok = s.substring(j + 1, i);
    i = j < 0 ? 0 : j;
    tok.trim();
    if (!tok.length()) continue;
    int sl = tok.indexOf('/');
    String nm = sl > 0 ? tok.substring(0, sl) : tok;
    String low = nm;
    low.toLowerCase();
    if (low == "upnp" || low == "dlnadoc" || low.startsWith("linux") || low.startsWith("windows") || low == "posix" ||
        low == "unix" || low == "os" || low == "sdlna" || low.startsWith("miniupnp") || low == "libupnp" || low == "portable-sdk-for-upnp-devices" ||
        low.startsWith("rtos") || low.startsWith("freertos"))
      continue;
    out.product = nm.substring(0, 24);
    break;
  }
  return true;
}

// --- Cihaz -------------------------------------------------------------------------------------
#define RD_HIST 30  // 2 sn × 30 = 1 dk sinyal geçmişi
struct RadDev {
  uint8_t mac[6] = {0};
  uint8_t ip[4] = {0};
  int16_t rtt = -1;        // ms; -1: ping yanıtı yok
  int16_t vendor = -1;     // üretici tablosundaki sıra
  uint8_t vkind = RK_UNKNOWN, skind = RK_UNKNOWN;  // üreticiden / SSDP'den tür
  bool self = false, gateway = false, isNew = false;
  String host, via;        // mDNS ya da NetBIOS adı, kaynağı
  String product;          // SSDP
  String custom;           // kullanıcının verdiği ad
  uint32_t first = 0, last = 0;  // ut
  // Varlık ve sinyal: kart, cihazın modeme yolladığı paketleri dinler (karışık kip); sinyal gücü
  // karta yakınlığı verir. Yön ölçülemez (tek anten).
  int8_t rssi = 0;           // dBm, yumuşatılmış; 0: hiç duyulmadı
  uint32_t heardMs = 0;      // son duyulduğu an (kart saati)
  uint32_t seenMs = 0;       // son görüldüğü an (ARP yanıtı ya da paket)
  bool seenScan = false;     // bu taramada ARP'ye yanıt verdi
  bool away = false;         // bir süredir ses yok (uykuda ya da ağdan çıktı): soluk gösterilir
  int8_t hist[RD_HIST] = {0};  // 2 sn'de bir sinyal (0: o an duyulmadı), sonuncusu en yeni
  uint8_t histN = 0;
  // Bluetooth (BLE) cihazı: Wi-Fi'de değil; sinyali telefonun (DAXEN Gözcü) ya da düğümlerin duyduğu
  bool ble = false;
  uint8_t bleFlags = 0;  // 1 yaklaşıyor (telefonun hesabı)
  // Ek ESP32 düğümlerinin duyduğu sinyal (sys/nodes.h); 0: duyulmadı
  int8_t nodeR[4] = {0};
  uint32_t nodeMs[4] = {0};
};
static uint8_t radKind(const RadDev& d) {
  if (d.gateway) return RK_NET;
  if (d.self) return RK_SMART;
  uint8_t k = kindFromText(d.custom + " " + d.host);
  if (k) return k;
  if (d.skind) return d.skind;
  if (d.vkind) return d.vkind;
  if (macRandom(d.mac)) return RK_PHONE;
  return RK_UNKNOWN;
}
static String radVendorName(const RadDev& d, const OuiIndex& oui) {
  if (d.vendor >= 0) return oui.name(d.vendor);
  if (macRandom(d.mac)) return "Gizli adres";
  return "";
}
// Ekrandaki ad: kullanıcının adı > cihazın kendi adı > SSDP ürünü > üretici + tür
static String radTitle(const RadDev& d, const OuiIndex& oui) {
  if (d.self) return "DAXEN VANE (bu kart)";
  if (d.custom.length()) return d.custom;
  if (d.host.length()) return d.host;
  if (d.ble) return "Bluetooth cihazı";
  if (d.product.length()) return d.product;
  String v = d.vendor >= 0 ? oui.name(d.vendor) : "";
  uint8_t k = radKind(d);
  if (d.gateway) return v.length() ? v + " modem" : "Modem";
  if (macRandom(d.mac) && !v.length()) return "Telefon (gizli adres)";
  if (v.length()) return v + " " + rkLower(k);
  return k ? String(rkName(k)) : "Bilinmeyen cihaz";
}
static String radIpText(const uint8_t* ip) { return String(ip[0]) + "." + ip[1] + "." + ip[2] + "." + ip[3]; }

// Radar üstündeki konum: açı MAC'ten (her taramada aynı yer), yarıçap ping süresinden (0..1000)
static int radAngle(const uint8_t* m) {
  uint32_t h = 2166136261u;
  for (int i = 0; i < 6; i++) h = (h ^ m[i]) * 16777619u;
  return (int)(h % 360);
}
// Radarda merkeze uzaklık (0..1000): sinyal gücünden. Duyulmamış cihaz dış halkada.
// -35 dBm ve üstü (kartın dibi) 120, -90 dBm ve altı 1000.
static int radRadius(const RadDev& d) {
  if (d.self) return 0;
  if (!d.rssi) return 1000;
  int r = std::min(-35, std::max(-90, (int)d.rssi));
  return 120 + (-35 - r) * 880 / 55;
}
// Sinyal gücünden kaba uzaklık (m): 1 m'de -42 dBm, kapalı alan üssü 2,7. Duvarlar ve vücut bunu
// büyütür; yalnızca "yakın / uzak" fikri verir.
static float radMeters(int rssi) {
  if (rssi >= 0) return -1;
  return std::pow(10.f, (-42.f - rssi) / 27.f);
}
static String radMetersText(int rssi) {
  float m = radMeters(rssi);
  if (m < 0) return "";
  if (m < 1.5f) return "~1 m";
  if (m < 10) return "~" + String((int)std::lround(m)) + " m";
  return "10 m+";
}
// Geçmişe bir örnek (2 sn'de bir): duyulmadıysa 0
static void radPushHist(RadDev& d, int8_t v) {
  if (d.histN < RD_HIST) d.hist[d.histN++] = v;
  else {
    memmove(d.hist, d.hist + 1, RD_HIST - 1);
    d.hist[RD_HIST - 1] = v;
  }
}
// Son 8 örnekteki oynama (dB, standart sapma) ve eğilim (son 4'ün ortalaması − önceki 4'ün).
// En az 5 örnek yoksa false.
static bool radMotion(const RadDev& d, float& spread, float& trend) {
  float v[8];
  int n = 0;
  for (int i = d.histN - 1; i >= 0 && n < 8; i--)
    if (d.hist[i]) v[n++] = d.hist[i];  // v[0] en yeni
  if (n < 5) return false;
  float m = 0;
  for (int i = 0; i < n; i++) m += v[i];
  m /= n;
  float q = 0;
  for (int i = 0; i < n; i++) q += (v[i] - m) * (v[i] - m);
  spread = std::sqrt(q / n);
  int h = n / 2;
  float a = 0, b = 0;
  for (int i = 0; i < h; i++) a += v[i];
  for (int i = h; i < n; i++) b += v[i];
  trend = a / h - b / (n - h);
  return true;
}
// "Yaklaşıyor", "uzaklaşıyor", "hareket ediyor" ya da boş
static String radMoveText(const RadDev& d) {
  float sp, tr;
  if (!radMotion(d, sp, tr)) return "";
  if (tr >= 5) return "yaklaşıyor";
  if (tr <= -5) return "uzaklaşıyor";
  if (sp >= 4) return "hareket ediyor";
  return "";
}

// Masa modu için "yaklaşan cihaz": Bluetooth'ta telefonun hesabı, Wi-Fi'de son 8 sn'de sinyal
// en az 6 dB yükselmiş ve şimdi güçlü (yakın) bir cihaz
static bool radApproach(const RadDev& d, uint32_t ms) {
  if (d.self || d.gateway || !d.heardMs || ms - d.heardMs > 4000) return false;
  if (d.ble) return (d.bleFlags & 1) && d.rssi > -75;
  float sp, tr;
  return radMotion(d, sp, tr) && tr >= 6 && d.rssi > -68;
}

// Bilinen cihazlar dosyası: "MAC|ilk|son|ad" (ad isteğe bağlı; | ve satır sonu atılır)
static String radKnownLine(const uint8_t* mac, uint32_t first, uint32_t last, const String& custom) {
  char m[13];
  snprintf(m, sizeof m, "%02X%02X%02X%02X%02X%02X", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  String c = custom;
  c.replace("|", "/");
  c.replace("\n", " ");
  c.replace("\r", " ");
  return String(m) + "|" + String(first) + "|" + String(last) + "|" + c.substring(0, 40);
}
static bool radParseKnown(const String& s, uint8_t* mac, uint32_t& first, uint32_t& last, String& custom) {
  int a = s.indexOf('|'), b = s.indexOf('|', a + 1), c = s.indexOf('|', b + 1);
  if (a != 12 || b < 0 || c < 0) return false;
  for (int i = 0; i < 6; i++) {
    int v = 0;
    for (int k = 0; k < 2; k++) {
      char ch = s[i * 2 + k];
      int d = ch >= '0' && ch <= '9' ? ch - '0' : ch >= 'A' && ch <= 'F' ? ch - 'A' + 10 : ch >= 'a' && ch <= 'f' ? ch - 'a' + 10 : -1;
      if (d < 0) return false;
      v = v * 16 + d;
    }
    mac[i] = v;
  }
  first = (uint32_t)s.substring(a + 1, b).toInt();
  last = (uint32_t)s.substring(b + 1, c).toInt();
  custom = s.substring(c + 1);
  custom.trim();
  return true;
}
