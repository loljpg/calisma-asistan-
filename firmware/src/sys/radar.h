#pragma once
// DAXEN VANE sistem katmanı · Ağ Radarı: aynı Wi-Fi'deki cihazları bulur, üreticisini ve adını çıkarır.
// Hesaplar ve ayrıştırıcılar core/radarcalc.h'de (bilgisayarda test edilir).
//
// Tarama (kullanıcı Tara'ya basınca; ~20 sn):
//  1. ARP: bağlı olunan /24'ün her adresine "bu adres kimin?" sorusu (100 ms'de 6 adres, iki tur).
//     Yanıt verenler lwIP'nin ARP tablosuna düşer (10 yer); tablo her adımda okunur.
//  2. Her cihaza bir ping (yanıt süresi radarda uzaklık olur), mDNS ters sorgusu (Apple, Windows,
//     yazıcı, Chromecast adını söyler) ve NetBIOS ad sorgusu (Windows); bir de SSDP çoklu yayını
//     (TV, modem, hoparlör kendini tanıtır). Yanıtlar 3 sn toplanır.
// ARP ve ping lwIP'nin kendi görevinde (tcpip_callback; ham PCB, süre ölçümü orada), UDP yanıtları
// bloklamayan soketten servis içinde okunur. Servis 50 ms'de bir, iş yokken hemen döner.
// Bellek: tarama sürerken ~8 KB (cihaz listesi en çok 48, alım tamponu 1 KB); bellek koruması "ağ
// aracı" işi sayar. Bilinen cihazlar /daxen/radar/cihazlar.txt'de (MAC, ilk ve son görülme, verilen ad).
// "Yeni cihaz bildir" açıksa 10 dakikada bir yalnızca ARP turu atılır; bilinmeyen bir MAC görülürse mavi
// ışık yanar ve bildirim çıkar.
// Liste kalıcı (uygulama ya da DAXEN Gözcü açıkken): her tarama sıfırdan başlamaz, görülmeyen cihaz
// "uykuda" olur, 30 dk ses vermezse listeden düşer. Telefonlar uyurken ARP'ye yanıt vermez; o yüzden
// sayı turdan tura oynuyordu.
// Dinleme (karışık kip): liste tutulurken kart, cihazların modeme yolladığı veri paketlerini dinler
// (yalnızca başlık: kimden, ne güçte). Sinyal gücü karta yakınlığı verir; 2 sn'de bir geçmişe yazılır
// (hareket: yaklaşıyor / uzaklaşıyor). Yön ölçülemez. 15 sn'de bir listedeki cihazlara ping atılır ki
// telefon yanıt verirken duyulsun.
// main.cpp'den sırayla eklenir (tek çeviri birimi); kendinden önceki dosyalardaki tanımları kullanır.
#include <lwip/etharp.h>
#include <lwip/tcpip.h>
#include <lwip/raw.h>
#include <lwip/netif.h>
#include <esp_wifi.h>

#define RD_DIR "/daxen/radar"
#define RD_FILE RD_DIR "/cihazlar.txt"
#define RD_MAX 48
#define RD_KNOWN_MAX 96
#define RD_ICMP_ID 0x5244
enum RdPhase : uint8_t { RP_IDLE, RP_ARP, RP_PROBE, RP_COLLECT };

struct RdKnown {
  uint8_t mac[6];
  uint32_t first = 0, last = 0;
  String custom;
};
static OuiIndex agOuiIdx;
static uint32_t agOuiOff = 0;
static bool agOuiTried = false;
static std::vector<RadDev> agList;
static std::vector<RdKnown> agKnownL;
static bool agKnownLoaded = false, agNotifyOn = false, agPrefsRead = false, agAppOpen = false;
static uint8_t agPhase = RP_IDLE;
static bool agLinkHold = false;  // DAXEN Gözcü bağlı (sys/vanelink.h)
static uint32_t agHistAt = 0, agKeepAt = 0;
static int agKeepI = 0;
static bool agHeld() { return agAppOpen || agLinkHold; }
static bool agBgFirst = false;  // arka plan turu, hiç tarama yokken: herkes bilinen sayılır
static bool agBg = false;               // arka plan turu (yalnızca ARP, sonuç listeye girmez)
static std::vector<RdKnown> agBgNew;    // arka plan turunda görülen yeni cihazlar
static int agNext = 1, agPass = 0, agProbeI = 0, agNewCount = 0;
static uint32_t agTailAt = 0, agPhaseAt = 0, agTickAt = 0, agBgAt = 0, agScanUnix = 0, agScanMs = 0;
static uint8_t agNet[4], agSelfIp[4], agGw[4];
static String agErr;
static int agSock = -1;
static std::vector<uint8_t> agBuf;
static String agSsdpRaw;  // SSDP yanıtı satırları
// lwIP görevine verilen iş (agJobBusy iken servis dokunmaz)
struct RdArpEnt {
  uint8_t ip[4], mac[6];
};
static volatile bool agJobBusy = false;
static uint8_t agJobArp[8][4];
static int agJobArpN = 0;
static uint8_t agJobPing[8][4];
static int16_t agJobPingIdx[8];
static int agJobPingN = 0;
static RdArpEnt agArp[ARP_TABLE_SIZE];
static int agTabN = 0;
static struct raw_pcb* agRaw = nullptr;
static volatile uint32_t agSent[RD_MAX];
static volatile int16_t agRtt[RD_MAX];

static u8_t agRawRecv(void*, struct raw_pcb*, struct pbuf* p, const ip_addr_t*) {
  uint8_t b[28];
  if (p->tot_len < 28 || pbuf_copy_partial(p, b, 28, 0) != 28) return 0;
  int ihl = (b[0] & 15) * 4;
  if (ihl != 20 || b[9] != 1 || b[20] != 0) return 0;  // yalnızca yankı yanıtı
  uint16_t id = b[24] << 8 | b[25], seq = b[26] << 8 | b[27];
  if (id != RD_ICMP_ID || seq >= RD_MAX) return 0;
  if (agRtt[seq] < 0) agRtt[seq] = (int16_t)std::min<uint32_t>(9999, millis() - agSent[seq]);
  pbuf_free(p);
  return 1;
}

// lwIP görevinde: ARP tablosunu kopyala, ARP sorularını ve pingleri gönder
static void agNetCb(void*) {
  struct netif* nif = netif_default;
  int n = 0;
  for (size_t i = 0; i < ARP_TABLE_SIZE; i++) {
    ip4_addr_t* ip;
    struct netif* nf;
    struct eth_addr* eth;
    if (etharp_get_entry(i, &ip, &nf, &eth) && ip && eth) {
      uint32_t a = ip4_addr_get_u32(ip);
      memcpy(agArp[n].ip, &a, 4);
      memcpy(agArp[n].mac, eth->addr, 6);
      n++;
    }
  }
  agTabN = n;
  if (nif) {
    for (int i = 0; i < agJobArpN; i++) {
      ip4_addr_t a;
      IP4_ADDR(&a, agJobArp[i][0], agJobArp[i][1], agJobArp[i][2], agJobArp[i][3]);
      etharp_request(nif, &a);
    }
    if (agJobPingN && !agRaw) {
      agRaw = raw_new(IP_PROTO_ICMP);
      if (agRaw) raw_recv(agRaw, agRawRecv, nullptr);
    }
    for (int i = 0; agRaw && i < agJobPingN; i++) {
      struct pbuf* p = pbuf_alloc(PBUF_IP, sizeof(struct icmp_echo_hdr) + 8, PBUF_RAM);
      if (!p) break;
      auto* h = (struct icmp_echo_hdr*)p->payload;
      memset(p->payload, 0, p->len);
      ICMPH_TYPE_SET(h, ICMP_ECHO);
      ICMPH_CODE_SET(h, 0);
      h->id = lwip_htons(RD_ICMP_ID);
      h->seqno = lwip_htons((uint16_t)agJobPingIdx[i]);
      h->chksum = inet_chksum(h, p->len);
      ip_addr_t to;
      IP_ADDR4(&to, agJobPing[i][0], agJobPing[i][1], agJobPing[i][2], agJobPing[i][3]);
      agSent[agJobPingIdx[i]] = millis();
      raw_sendto(agRaw, p, &to);
      pbuf_free(p);
    }
  }
  agJobArpN = agJobPingN = 0;
  agJobBusy = false;
}
static void agRawClose(void*) {
  if (agRaw) raw_remove(agRaw);
  agRaw = nullptr;
  agJobBusy = false;
}
static bool agPost(tcpip_callback_fn fn) {
  agJobBusy = true;
  if (tcpip_callback(fn, nullptr) != ERR_OK) {
    agJobBusy = false;
    return false;
  }
  return true;
}

// --- Dinleme: istasyon → modem veri paketlerinin göndereni ve sinyal gücü ---
#define AG_SN 48
static portMUX_TYPE agSnMux = portMUX_INITIALIZER_UNLOCKED;
static uint8_t agSnMac[AG_SN][6];
static int16_t agSnRssi4[AG_SN];  // dBm × 4, yumuşatılmış
static uint32_t agSnAt[AG_SN];
static volatile uint8_t agSnN = 0;
static uint8_t agSnBssid[6];
static bool agSnOn = false;
// Yön bulma (sys/hunt.h): hedefin her paketi sıraya (ortalama değil, ham sinyal)
#define AG_HT_Q 64
static volatile bool agHtOn = false;
static uint8_t agHtMac[6];
static int8_t agHtQ[AG_HT_Q];
static volatile uint16_t agHtHead = 0;

static void agSnCb(void* buf, wifi_promiscuous_pkt_type_t type) {
  if (type != WIFI_PKT_DATA) return;
  auto* p = (const wifi_promiscuous_pkt_t*)buf;
  if (p->rx_ctrl.sig_len < 24) return;
  const uint8_t* h = p->payload;
  if ((h[1] & 3) != 1 || memcmp(h + 4, agSnBssid, 6)) return;  // yalnızca bizim modeme giden
  const uint8_t* src = h + 10;
  if (src[0] & 1) return;
  int r4 = (int)p->rx_ctrl.rssi * 4;
  uint32_t now = millis();
  portENTER_CRITICAL(&agSnMux);
  if (agHtOn && !memcmp(src, agHtMac, 6)) agHtQ[agHtHead++ % AG_HT_Q] = (int8_t)p->rx_ctrl.rssi;
  int i = 0, old = 0;
  for (; i < agSnN; i++) {
    if (!memcmp(agSnMac[i], src, 6)) break;
    if (agSnAt[i] < agSnAt[old]) old = i;
  }
  if (i == agSnN) {
    if (agSnN < AG_SN) agSnN++;
    else i = old;
    memcpy(agSnMac[i], src, 6);
    agSnRssi4[i] = r4;
  } else agSnRssi4[i] += (r4 - agSnRssi4[i]) / 3;
  agSnAt[i] = now;
  portEXIT_CRITICAL(&agSnMux);
}
static void agSniff(bool on) {
  if (on == agSnOn) return;
  if (on) {
    if (WiFi.status() != WL_CONNECTED) return;
    const uint8_t* b = WiFi.BSSID();
    if (!b) return;
    memcpy(agSnBssid, b, 6);
    agSnN = 0;
    wifi_promiscuous_filter_t f = {};
    f.filter_mask = WIFI_PROMIS_FILTER_MASK_DATA;
    esp_wifi_set_promiscuous_filter(&f);
    esp_wifi_set_promiscuous_rx_cb(agSnCb);
    nbPromisc = true;  // nöbetçi bu sırada CSI saymaz (başka cihazlara giden paketler de gelir)
    if (esp_wifi_set_promiscuous(true) != ESP_OK) {
      nbPromisc = false;
      return;
    }
  } else {
    esp_wifi_set_promiscuous(false);
    esp_wifi_set_promiscuous_rx_cb(nullptr);
    nbPromisc = false;
    nbCsiReapply();  // dinleme kipinden çıkınca CSI ayarı yeniden; kanal resmi baştan
  }
  agSnOn = on;
}

// --- Üretici tablosu ve bilinen cihazlar ---
static void agOuiLoad() {
  if (agOuiIdx.ok || agOuiTried) return;
  agOuiTried = true;
  uint32_t off, len;
  if (!packOk || !packFind("oui", off, len) || len < 16) return;
  size_t n = std::min<uint32_t>(len, 2048);
  std::vector<uint8_t> b(n);
  if (!packRead(off, b.data(), n)) return;
  if (agOuiIdx.parse(b.data(), n, len)) agOuiOff = off;
}
static int agVendor(const uint8_t* mac) {
  return agOuiIdx.find(mac, [](uint32_t o, uint8_t* b, size_t n) { return packRead(agOuiOff + o, b, n); });
}
static void agKnownLoad() {
  if (agKnownLoaded) return;
  agKnownLoaded = true;
  agKnownL.clear();
  if (!sdOk || !SD.exists(RD_FILE)) return;
  File f = SD.open(RD_FILE, FILE_READ);
  while (f && f.available() && (int)agKnownL.size() < RD_KNOWN_MAX) {
    RdKnown k;
    if (radParseKnown(f.readStringUntil('\n'), k.mac, k.first, k.last, k.custom)) agKnownL.push_back(k);
  }
  if (f) f.close();
}
static void agKnownSave() {
  if (!sdOk) return;
  if (!SD.exists("/daxen")) SD.mkdir("/daxen");
  if (!SD.exists(RD_DIR)) SD.mkdir(RD_DIR);
  File f = SD.open(RD_FILE, FILE_WRITE);
  if (!f) return;
  for (auto& k : agKnownL) f.print(radKnownLine(k.mac, k.first, k.last, k.custom) + "\n");
  f.close();
}
static RdKnown* agKnownFind(const uint8_t* mac) {
  for (auto& k : agKnownL)
    if (!memcmp(k.mac, mac, 6)) return &k;
  return nullptr;
}
static void agKnownAdd(const uint8_t* mac, uint32_t ut) {
  if ((int)agKnownL.size() >= RD_KNOWN_MAX) {  // en eski görüleni at
    auto it = std::min_element(agKnownL.begin(), agKnownL.end(), [](const RdKnown& a, const RdKnown& b) {
      if (a.custom.length() != b.custom.length() && (!a.custom.length() || !b.custom.length())) return !a.custom.length();
      return a.last < b.last;
    });
    agKnownL.erase(it);
  }
  RdKnown k;
  memcpy(k.mac, mac, 6);
  k.first = k.last = ut;
  agKnownL.push_back(k);
}

static void agPrefsLoad() {
  if (agPrefsRead) return;
  agPrefsRead = true;
  Lock l;
  prefs.begin("radar", true);
  agNotifyOn = prefs.getBool("bildir", false);
  prefs.end();
}

static void agSockClose() {
  if (agSock >= 0) lwip_close(agSock);
  agSock = -1;
  agBuf.clear();
  agBuf.shrink_to_fit();
}
static void agFinish() {
  agPhase = RP_IDLE;
  agSockClose();
  if (!agJobBusy) agPost(agRawClose);
  uint32_t ut = timeOk() ? (uint32_t)time(nullptr) : 0;
  if (agBg) {
    if (!agBgNew.empty() && agBgFirst) {
      for (auto& k : agBgNew) agKnownAdd(k.mac, ut);
      agKnownSave();
    } else if (!agBgNew.empty()) {
      for (auto& k : agBgNew) agKnownAdd(k.mac, ut);
      agKnownSave();
      agNewCount += agBgNew.size();
      int v = agVendor(agBgNew[0].mac);
      String who = v >= 0 ? agOuiIdx.name(v) : macRandom(agBgNew[0].mac) ? String("gizli adresli bir telefon") : String("bilinmeyen");
      sysLedPulse(0, 60, 255, 1500);
      String msg = agBgNew.size() == 1 ? "Ağa yeni cihaz katıldı: " + who : "Ağa " + String((int)agBgNew.size()) + " yeni cihaz katıldı";
      uiToast(msg);
      notify(I_RADAR, msg);
      sysLog("radar", "yeni cihaz: " + String((int)agBgNew.size()));
    }
    agBgNew.clear();
    agBgNew.shrink_to_fit();
    if (!agHeld()) {
      agKnownL.clear();
      agKnownL.shrink_to_fit();
      agKnownLoaded = false;
    }
    return;
  }
  // sonuçlar: süre, bilinenler dosyası; bu turda yanıt vermeyen ve son 1 dk duyulmayan: uykuda
  uint32_t ms = millis();
  for (size_t i = 0; i < agList.size(); i++) {
    RadDev& d = agList[i];
    if (agRtt[i] >= 0 && !d.self) d.rtt = agRtt[i];
    if (!d.self && !d.seenScan && !(d.heardMs && ms - d.heardMs < 60000)) d.away = true;
    if (!d.seenScan) continue;
    RdKnown* k = agKnownFind(d.mac);
    if (k) k->last = ut;
  }
  agKnownSave();
  agScanUnix = ut;
  int newN = 0, on = 0;
  for (auto& d : agList) newN += d.isNew, on += !d.away && !d.self;
  sysLog("radar", String(on) + " cihaz çevrimiçi, " + String((int)agList.size() - 1 - on) + " uykuda, " + String(newN) + " yeni");
}

// ARP tablosundan gelenleri listeye katar
static void agMerge() {
  uint32_t ut = timeOk() ? (uint32_t)time(nullptr) : 0;
  for (int i = 0; i < agTabN; i++) {
    const RdArpEnt& e = agArp[i];
    if (memcmp(e.ip, agNet, 3)) continue;
    if (agBg) {
      if (!agKnownFind(e.mac) && std::none_of(agBgNew.begin(), agBgNew.end(), [&](const RdKnown& k) { return !memcmp(k.mac, e.mac, 6); })) {
        RdKnown k;
        memcpy(k.mac, e.mac, 6);
        agBgNew.push_back(k);
      }
      continue;
    }
    bool have = false;
    for (auto& d : agList)
      if (!memcmp(d.mac, e.mac, 6)) {
        memcpy(d.ip, e.ip, 4);
        d.seenScan = true, d.away = false, d.seenMs = millis(), d.last = ut;
        have = true;
      }
    if (have || (int)agList.size() >= RD_MAX) continue;
    RadDev d;
    memcpy(d.mac, e.mac, 6);
    memcpy(d.ip, e.ip, 4);
    d.gateway = !memcmp(e.ip, agGw, 4);
    d.vendor = agVendor(e.mac);
    d.vkind = agOuiIdx.kind(d.vendor);
    RdKnown* k = agKnownFind(e.mac);
    if (k) {
      d.custom = k->custom;
      d.first = k->first;
    } else {
      d.isNew = !agKnownL.empty();  // ilk taramada her şey yeni sayılmaz
      agKnownAdd(e.mac, ut);
      d.first = ut;
    }
    d.last = ut;
    d.seenScan = true;
    d.seenMs = millis();
    agList.push_back(d);
  }
}

static bool agStartCommon() {
  if (WiFi.status() != WL_CONNECTED) {
    agErr = "Wi-Fi'ye bağlı değil";
    return false;
  }
  IPAddress me = WiFi.localIP(), gw = WiFi.gatewayIP();
  for (int i = 0; i < 4; i++) agSelfIp[i] = me[i], agGw[i] = gw[i], agNet[i] = me[i];
  agNet[3] = 0;
  agOuiLoad();
  agKnownLoad();
  agNext = 1;
  agPass = 0;
  agTailAt = 0;
  agPhase = RP_ARP;
  agPhaseAt = millis();
  return true;
}

// Kullanıcının istediği tarama
static bool agScan() {
  agErr = "";
  if (agPhase != RP_IDLE) {
    if (!agBg) return false;
    agFinish();  // arka plan turunu kes
  }
  String why;
  if (!memAsk(MJ_NETTOOL, 9 * 1024, 2 * 1024, &why)) {
    agErr = why;
    return false;
  }
  if (agJobBusy) return false;
  agBg = false;
  for (int i = 0; i < RD_MAX; i++) agRtt[i] = -1;
  if (!agStartCommon()) return false;
  for (auto& d : agList) d.seenScan = d.self;  // liste kalır: görülmeyen sonunda "uykuda" olur
  if (agList.empty() || !agList[0].self) {
    RadDev self;
    WiFi.macAddress(self.mac);
    self.self = true;
    self.rtt = 0;
    self.seenScan = true;
    agList.insert(agList.begin(), self);
  }
  memcpy(agList[0].ip, agSelfIp, 4);
  agScanMs = millis();
  sysLog("radar", "tarama başladı");
  return true;
}

static void agProbeStart() {
  agPhase = RP_PROBE;
  agProbeI = 0;
  agPhaseAt = millis();
  agSock = lwip_socket(AF_INET, SOCK_DGRAM, 0);
  if (agSock >= 0) {
    int fl = lwip_fcntl(agSock, F_GETFL, 0);
    lwip_fcntl(agSock, F_SETFL, fl | O_NONBLOCK);
    uint8_t ttl = 2;
    lwip_setsockopt(agSock, IPPROTO_IP, IP_MULTICAST_TTL, &ttl, sizeof ttl);
    agBuf.assign(1024, 0);
    struct sockaddr_in to = {};
    to.sin_family = AF_INET;
    to.sin_port = lwip_htons(1900);
    to.sin_addr.s_addr = inet_addr("239.255.255.250");
    lwip_sendto(agSock, SSDP_MSEARCH, sizeof SSDP_MSEARCH - 1, MSG_DONTWAIT, (struct sockaddr*)&to, sizeof to);
  }
}

static RadDev* agByIp(uint32_t a, int* idx = nullptr) {
  uint8_t ip[4];
  memcpy(ip, &a, 4);
  for (size_t i = 0; i < agList.size(); i++)
    if (!memcmp(agList[i].ip, ip, 4)) {
      if (idx) *idx = i;
      return &agList[i];
    }
  return nullptr;
}

static void agRecv() {
  if (agSock < 0 || agBuf.empty()) return;
  for (int k = 0; k < 8; k++) {
    struct sockaddr_in src = {};
    socklen_t sl = sizeof src;
    int n = lwip_recvfrom(agSock, agBuf.data(), agBuf.size() - 1, MSG_DONTWAIT, (struct sockaddr*)&src, &sl);
    if (n <= 0) return;
    int idx = -1;
    RadDev* d = agByIp(src.sin_addr.s_addr, &idx);
    if (!d) continue;
    uint16_t port = lwip_ntohs(src.sin_port);
    if (port == 5353 && !d->host.length()) {
      String h = mdnsPtrAnswer(agBuf.data(), n, 0x4D00 + idx);
      if (h.length()) d->host = h.substring(0, 40), d->via = "mDNS";
    } else if (port == 137 && !d->host.length()) {
      String h = nbstatAnswer(agBuf.data(), n, 0x4E00 + idx);
      if (h.length()) d->host = h, d->via = "NetBIOS";
    } else if (port == 1900) {
      agBuf[n] = 0;
      SsdpInfo si;
      if (ssdpParse(String((const char*)agBuf.data()), si)) {
        if (si.kind && !d->skind) d->skind = si.kind;
        if (si.product.length() && !d->product.length()) d->product = si.product;
      }
    }
  }
}

static void agSendProbe(int i) {
  RadDev& d = agList[i];
  if (d.self || agSock < 0) return;
  uint8_t q[64];
  struct sockaddr_in to = {};
  to.sin_family = AF_INET;
  memcpy(&to.sin_addr.s_addr, d.ip, 4);
  int n = mdnsPtrQuery(q, sizeof q, d.ip, 0x4D00 + i);
  to.sin_port = lwip_htons(5353);
  if (n) lwip_sendto(agSock, q, n, MSG_DONTWAIT, (struct sockaddr*)&to, sizeof to);
  n = nbstatQuery(q, sizeof q, 0x4E00 + i);
  to.sin_port = lwip_htons(137);
  if (n) lwip_sendto(agSock, q, n, MSG_DONTWAIT, (struct sockaddr*)&to, sizeof to);
}

// Liste tutulurken (uygulama ya da Gözcü açık): dinleme, 2 sn'de bir sinyal geçmişi, uykuya geçen,
// 30 dk'dır duyulmayanı atma, 15 sn'de bir ping, 5 dk'da bir yeniden tarama (kullanıcı bir kez taradıysa)
static void agHeldTick(uint32_t ms) {
  bool want = agHeld() && WiFi.status() == WL_CONNECTED;
  if (want && agSnOn) {
    const uint8_t* b = WiFi.BSSID();
    if (b && memcmp(b, agSnBssid, 6)) agSniff(false);  // başka modeme geçti
  }
  // Nöbetçi izlerken dinleme 12 sn'de 2 sn (dinlerken CSI kullanılamaz); yoksa sürekli
  // Yön bulurken sürekli (hedefin her paketi gerekir)
  agSniff(want && (agHtOn || !nbWantsQuiet() || ms % 12000 < 2000));
  if (!want || ms - agHistAt < 2000) return;
  agHistAt = ms;
  uint8_t mac[AG_SN][6];
  int16_t r4[AG_SN];
  uint32_t at[AG_SN];
  int n;
  portENTER_CRITICAL(&agSnMux);
  n = agSnN;
  memcpy(mac, agSnMac, n * 6);
  memcpy(r4, agSnRssi4, n * 2);
  memcpy(at, agSnAt, n * 4);
  portEXIT_CRITICAL(&agSnMux);
  uint32_t ut = timeOk() ? (uint32_t)time(nullptr) : 0;
  bool idle = agPhase == RP_IDLE && !agJobBusy;
  for (int i = 0; i < n; i++) {
    if (ms - at[i] > 600000) continue;
    RadDev* d = nullptr;
    for (auto& x : agList)
      if (!memcmp(x.mac, mac[i], 6)) d = &x;
    if (!d) {  // ARP'de görülmemiş ama konuşan cihaz (IP'si henüz yok)
      if (ms - at[i] > 10000 || (int)agList.size() >= RD_MAX || agList.empty()) continue;
      RadDev nd;
      memcpy(nd.mac, mac[i], 6);
      nd.vendor = agVendor(nd.mac);
      nd.vkind = agOuiIdx.kind(nd.vendor);
      RdKnown* k = agKnownFind(nd.mac);
      if (k) nd.custom = k->custom, nd.first = k->first;
      else {
        nd.isNew = !agKnownL.empty();
        agKnownAdd(nd.mac, ut);
        nd.first = ut;
      }
      nd.last = ut;
      agRtt[agList.size()] = -1;
      agList.push_back(nd);
      d = &agList.back();
    }
    if (at[i] != d->heardMs) {
      d->rssi = (int8_t)std::max(-100, std::min(-1, r4[i] / 4));
      d->heardMs = at[i];
      d->seenMs = std::max(d->seenMs, at[i]);
      d->away = false;
      d->last = ut;
    }
  }
  for (size_t i = 0; i < agList.size(); i++) {
    RadDev& d = agList[i];
    if (d.self) continue;
    if (idle && agRtt[i] >= 0) d.rtt = agRtt[i], d.seenMs = ms, d.away = false, agRtt[i] = -1;
    radPushHist(d, d.heardMs && ms - d.heardMs < 2500 ? d.rssi : 0);
    if (!d.away && d.seenMs && ms - d.seenMs > 180000) d.away = true;
  }
  if (!idle) return;
  size_t before = agList.size();  // 30 dk sessiz: listeden düşer (adı verilmişse bilinenler dosyasında kalır)
  // (Bluetooth cihazı 2 dk duyulmazsa düşer: adresleri sık değişir)
  agList.erase(std::remove_if(agList.begin(), agList.end(),
                              [ms](const RadDev& d) { return !d.self && ms - d.seenMs > (d.ble ? 120000u : 1800000u); }),
               agList.end());
  if (agList.size() != before)
    for (int i = 0; i < RD_MAX; i++) agRtt[i] = -1;
  if (agScanMs && ms - agScanMs > 300000) {  // 5 dk'da bir sessiz tarama
    agScanMs = ms;
    if (agScan()) return;
  }
  if (ms - agKeepAt >= 15000) {  // uyuyan telefonu dürt: ping yanıtlarken paketi duyulur
    agKeepAt = ms;
    int k = 0;
    for (size_t c = 0; c < agList.size() && k < 8; c++) {
      int i = (agKeepI + c) % agList.size();
      if (agList[i].self || !agList[i].ip[0]) continue;
      memcpy(agJobPing[k], agList[i].ip, 4);
      agJobPingIdx[k] = i;
      agRtt[i] = -1;
      k++;
    }
    agKeepI = (agKeepI + 8) % std::max<size_t>(1, agList.size());
    agJobPingN = k;
    if (k) agPost(agNetCb);
  }
}
// Kimse tutmuyorsa: dinleme durur, liste ve bellek geri verilir
static void agRelease() {
  if (agHeld()) return;
  agSniff(false);
  if (agPhase != RP_IDLE && !agBg) agFinish();
  else if (agRaw && !agJobBusy) agPost(agRawClose);
  agList.clear();
  agList.shrink_to_fit();
  agScanMs = 0;
  if (agPhase == RP_IDLE) {
    agKnownL.clear();
    agKnownL.shrink_to_fit();
    agKnownLoaded = false;
  }
}

static void agSvc() {
  uint32_t ms = millis();
  if (agHeld()) agHeldTick(ms);
  if (agPhase == RP_IDLE) {
    agPrefsLoad();
    if (agNotifyOn && !agHeld() && WiFi.status() == WL_CONNECTED && ms > 120000 && ms - agBgAt >= 600000 && !ndBusy()) {
      agBgAt = ms;
      agBg = true;
      agBgNew.clear();
      if (!agStartCommon()) agPhase = RP_IDLE;
      agBgFirst = agKnownL.empty();
    }
    return;
  }
  if (WiFi.status() != WL_CONNECTED) {
    agErr = "Wi-Fi bağlantısı koptu";
    agFinish();
    return;
  }
  if (ms - agTickAt < 100 || agJobBusy) return;
  agTickAt = ms;
  agMerge();  // önceki adımın tablosu
  agRecv();
  if (agPhase == RP_ARP) {
    for (int k = 0; k < 6 && agNext <= 254; agNext++) {
      if (agNext == agSelfIp[3]) continue;
      memcpy(agJobArp[k], agNet, 3);
      agJobArp[k][3] = agNext;
      k++;
      agJobArpN = k;
    }
    if (agNext > 254 && !agJobArpN) {
      if (agPass == 0) {  // ikinci tur: uyuyan telefonlar ilkini kaçırabilir
        agPass = 1;
        agNext = 1;
      } else {  // son yanıtlar için kısa bekleme, sonra sonraki adım
        if (!agTailAt) agTailAt = ms;
        if (ms - agTailAt >= 1200) {
          if (agBg) {
            agFinish();
            return;
          }
          agProbeStart();
        }
      }
    }
    agPost(agNetCb);
  } else if (agPhase == RP_PROBE) {
    int k = 0;
    while (k < 4 && agProbeI < (int)agList.size()) {
      int i = agProbeI++;
      if (agList[i].self) continue;
      memcpy(agJobPing[k], agList[i].ip, 4);
      agJobPingIdx[k] = i;
      agSendProbe(i);
      k++;
    }
    agJobPingN = k;
    if (agProbeI >= (int)agList.size()) {
      agPhase = RP_COLLECT;
      agPhaseAt = ms;
    }
    agPost(agNetCb);
  } else if (agPhase == RP_COLLECT) {
    if (ms - agPhaseAt >= 3000) agFinish();
    else agPost(agNetCb);
  }
}

// --- Arayüzün çağırdıkları (core/sysapi.h) ---
static bool agBusy() { return agPhase != RP_IDLE && !agBg; }
static int agProgress() {
  if (!agBusy()) return -1;
  if (agPhase == RP_ARP) return std::min(70, (agPass * 254 + std::min(agNext, 254)) * 70 / 508);
  if (agPhase == RP_PROBE) return 70 + (agList.empty() ? 0 : agProbeI * 10 / (int)agList.size());
  return 80 + std::min<uint32_t>(19, (millis() - agPhaseAt) * 20 / 3000);
}
static std::vector<RadDev>& agDevices() {
  for (size_t i = 0; i < agList.size() && i < RD_MAX; i++)  // tarama sürerken gelen ping yanıtları
    if (agRtt[i] >= 0 && !agList[i].self) agList[i].rtt = agRtt[i];
  return agList;
}
static const OuiIndex& agOui() { return agOuiIdx; }
static String agError() { return agErr; }
static uint32_t agLastScan() { return agScanUnix; }
static bool agNotify() {
  agPrefsLoad();
  return agNotifyOn;
}
static void agSetNotify(bool on) {
  agNotifyOn = on;
  agBgAt = millis();
  Lock l;
  prefs.begin("radar", false);
  prefs.putBool("bildir", on);
  prefs.end();
}
static int agNewSeen() { return agNewCount; }
static int agDevCount() {
  Lock l;
  return agList.size();
}
static void agOpen(bool on) {
  agAppOpen = on;
  if (on) {
    agNewCount = 0;
    agOuiLoad();
    agKnownLoad();
  } else agRelease();  // Gözcü bağlı değilse tarama durur, bellek geri verilir
}
// DAXEN Gözcü bağlanınca / kopunca (sys/vanelink.h)
static void agLink(bool on) {
  if (on == agLinkHold) return;
  agLinkHold = on;
  if (on) {
    agOuiLoad();
    agKnownLoad();
  } else agRelease();
}
static int agOnline() {
  int n = 0;
  for (auto& d : agList) n += !d.self && !d.away;
  return n;
}
static void agCancel() {
  if (agPhase != RP_IDLE && !agBg) {
    agErr = "Durduruldu";
    agFinish();
  }
}
static void agRename(int i, const String& name) {
  if (i < 0 || i >= (int)agList.size() || agList[i].self) return;
  String n = name;
  n.trim();
  agList[i].custom = n.substring(0, 40);
  RdKnown* k = agKnownFind(agList[i].mac);
  if (!k) {
    agKnownAdd(agList[i].mac, agList[i].last);
    k = &agKnownL.back();
  }
  k->custom = agList[i].custom;
  agKnownSave();
}
static void agForgetAll() {
  agKnownL.clear();
  if (sdOk && SD.exists(RD_FILE)) SD.remove(RD_FILE);
  for (auto& d : agList) d.isNew = false, d.custom = "";
}
