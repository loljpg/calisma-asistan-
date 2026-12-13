#pragma once
// DAXEN VANE sistem katmanı · Oda Nöbetçisi: Wi-Fi kanal bilgisiyle (CSI) hareket, ışık sensörüyle
// ışık değişimi. Kamera da ek sensör de yok. Hesaplar core/sentrycalc.h'de (bilgisayarda test edilir).
//
// Nöbet kuruluyken ya da uygulama açıkken:
//  - Wi-Fi sürücüsü modemden gelen her paketin CSI'ını verir (nbCsiCb, Wi-Fi görevinde). Yalnızca
//    bağlı olunan erişim noktasının paketleri sayılır; her paket kısa süreli kanal resminden sapmasıyla
//    ölçülür (CsiTrack), 250 ms'lik pencerelerde toplanır. Paket türleri (802.11n / eski) ayrı izlenir,
//    en çok gelen tür kullanılır (CsiPick).
//  - Radar dinlerken (promiscuous) modemin başka cihazlara giden paketlerinin CSI'ı da gelir; onlar
//    ölçüyü bozar. Dinleme açıkken CSI sayılmaz; nöbetçi izlerken Radar yalnızca 12 sn'de 2 sn dinler.
//  - Paket akışı düzenli olsun diye ağ geçidine saniyede 25 küçük ping gider (yanıtları da CSI'dır).
//    Dışarıya, internete hiçbir şey gitmez; ping yalnızca nöbet sürerken.
//  - CSI hiç gelmezse (5 sn) RSSI oynamasına geçilir (kaba, "yedek" yazar).
//  - Işık sensörü 250 ms'de bir okunur; ekran açılıp kapanınca 1,5 sn sayılmaz.
// Bellek: Sentry ~1,5 KB + ping soketi; servis 40 ms'de bir, iş yokken hemen döner.
// Kurulu nöbet NVS'te ("nobetci"): 04:00 bakımı ya da elektrik kesintisinden sonra kendiliğinden
// sürer (gecikmesiz, yeniden öğrenir). Olaylar /daxen/nobetci/olaylar.txt'de (son 24).
// main.cpp'den sırayla eklenir (tek çeviri birimi); kendinden önceki dosyalardaki tanımları kullanır.
#include <esp_wifi.h>
#include <lwip/inet_chksum.h>
#include <lwip/prot/icmp.h>
#include <lwip/etharp.h>
#include <lwip/tcpip.h>

#define ST_DIR "/daxen/nobetci"
#define ST_FILE ST_DIR "/olaylar.txt"

static Sentry nbS;
static bool nbLinkHold = false;  // DAXEN Gözcü bağlı: canlı izler
static bool nbDesk = false;      // masa modu: kişi odada, arkasından gelen hareket için uyarı
static bool nbInited = false, nbAppOpen = false, nbCsiOn = false, nbCsiFail = false;
static uint8_t nbSens = SS_MID;
// CSI geri çağrısı (Wi-Fi görevi) ile servis arasında
static portMUX_TYPE nbMux = portMUX_INITIALIZER_UNLOCKED;
static float nbAcc[2] = {0, 0};
static uint16_t nbAccN[2] = {0, 0};
static volatile bool nbPromisc = false;  // Radar dinliyor (sys/radar.h): CSI sayılmaz
static CsiPick nbPick;
static SrcPick nbSrc;
// tanı sayaçları (saniyelik): CSI geri çağrıları, modemden gelen ve kullanılan; ping gönderilen ve yanıtlanan
static volatile uint32_t nbCbAll = 0, nbCbAp = 0;
static uint32_t nbPingTx = 0, nbPingRx = 0, nbRateAt = 0;
static uint16_t nbRateCsi = 0, nbRateCb = 0, nbRatePing = 0, nbRatePingTx = 0;
static uint32_t nbCsiUsed = 0;
static bool nbArpBoost = false;  // CSI seyrek: modeme ARP sorusu da gönder (yanıtları CSI verir)
static uint32_t nbPkts = 0;          // toplam sayılan paket (ekranda)
static volatile bool nbResetPrev = true;
static uint8_t nbBssid[6];
static volatile bool nbBssidOk = false;
static CsiTrack nbTrk[2];  // 0: eski tür paketler, 1: 802.11n
static Hampel7 nbHam[2];    // tek paketlik sıçramalar (geri çağrı görevi)
static Coherence nbCoh[2];  // son 32 paketin tutarlılığı (nbMux altında)
static uint32_t nbTs[2] = {0, 0};  // son paketin modem zaman damgası (µs)
static volatile bool nbHold = false;  // hareket sürüyor: alt taşıyıcı gürültüsü öğrenilmez
static bool nbBurst = false;          // ping yanıtları sağlıklı: tik başına 2 ping (~50/sn)
static float nbCohNow = 0;            // son pencerenin tutarlılığı (tanı satırı)
// servis
static int nbSock = -1;
static uint16_t nbSeq = 0;
static uint32_t nbWinAt = 0, nbPingAt = 0, nbLastCsi = 0, nbBlindUntil = 0;
static int nbBlLast = -2;
static int nbRssiPrev = 0;
static bool nbRssiHave = false;
static bool nbCsiSeen = false;    // bu açılışta en az bir CSI paketi geldi
static bool nbLogOn = false;       // ölçüm kaydı (SD, ayar için)
static uint32_t nbLogAt = 0, nbLogN = 0;
static int nbRetrigSeen = 0;

static void nbCsiCb(void*, wifi_csi_info_t* info) {
  if (!info || !info->buf || nbPromisc) return;
  nbCbAll++;
  if (!nbBssidOk || memcmp(info->mac, nbBssid, 6)) return;
  nbCbAp++;
  float amps[CSI_SUB];
  if (csiAmps(info->buf, info->len, amps) != CSI_SUB) return;
  if (nbResetPrev) {
    for (int i = 0; i < 2; i++) nbTrk[i].reset(), nbHam[i].reset(), nbTs[i] = 0;
    portENTER_CRITICAL(&nbMux);
    nbCoh[0].reset(), nbCoh[1].reset();
    portEXIT_CRITICAL(&nbMux);
    nbResetPrev = false;
  }
  int c = info->rx_ctrl.sig_mode ? 1 : 0;
  uint32_t ts = info->rx_ctrl.timestamp;
  float dt = nbTs[c] ? (ts - nbTs[c]) / 1000.f : 40.f;
  nbTs[c] = ts;
  if (dt <= 0 || dt > 2000) dt = 40;
  float j = nbTrk[c].feed(amps, CSI_SUB, dt, nbHold);
  if (j < 0) return;
  j = nbHam[c].feed(j);
  portENTER_CRITICAL(&nbMux);
  nbAcc[c] += j;
  nbAccN[c]++;
  nbCoh[c].push(j);
  nbPkts++;
  portEXIT_CRITICAL(&nbMux);
}

static bool nbCsiApply() {
  wifi_csi_config_t c = {};
  c.lltf_en = true;
  c.htltf_en = false;
  c.stbc_htltf2_en = false;
  c.ltf_merge_en = true;
  c.channel_filter_en = false;
  c.manu_scale = false;
  c.shift = 0;
  return esp_wifi_set_csi_config(&c) == ESP_OK && esp_wifi_set_csi_rx_cb(nbCsiCb, nullptr) == ESP_OK &&
         esp_wifi_set_csi(true) == ESP_OK;
}
// Radar dinlemeyi kapatınca (sys/radar.h): CSI ayarı yeniden yazılır (bazı sürücülerde dinleme
// kipinden çıkış CSI'ı kapatıyor), kanal resmi baştan kurulur
static void nbCsiReapply() {
  nbResetPrev = true;
  if (nbCsiOn) nbCsiApply();
}
static void nbCsi(bool on) {
  if (on == nbCsiOn || (on && nbCsiFail)) return;
  if (on) {
    memcpy(nbBssid, WiFi.BSSID(), 6);
    nbBssidOk = true;
    nbResetPrev = true;
    nbPick.reset();
    if (!nbCsiApply()) {
      nbCsiFail = true;  // bu yazılımda CSI yok: RSSI ile sürer
      sysLog("nöbetçi", "CSI açılamadı, RSSI kullanılacak");
      return;
    }
  } else {
    esp_wifi_set_csi(false);
    nbBssidOk = false;
  }
  nbCsiOn = on;
  nbCsiSeen = false;
  nbSrc.reset();
  nbLastCsi = millis();  // açılır açılmaz "CSI yok" sayılıp RSSI'ye geçilmesin
}

static void nbPingClose() {
  if (nbSock >= 0) lwip_close(nbSock);
  nbSock = -1;
}
// Ağ geçidine bir yankı isteği (yanıt beklenmez; gelenler soketten boşaltılır)
static void nbPing() {
  if (nbSock < 0) {
    nbSock = lwip_socket(AF_INET, SOCK_RAW, IPPROTO_ICMP);
    if (nbSock < 0) return;
    int fl = lwip_fcntl(nbSock, F_GETFL, 0);
    lwip_fcntl(nbSock, F_SETFL, fl | O_NONBLOCK);
  }
  uint8_t buf[96];
  for (int i = 0; i < 8; i++) {
    int n = lwip_recvfrom(nbSock, buf, sizeof buf, MSG_DONTWAIT, nullptr, nullptr);
    if (n <= 0) break;
    int hl = (buf[0] & 0x0F) * 4;  // IP başlığı
    if (n >= hl + 8 && buf[hl] == 0 && buf[hl + 4] == 0x5E && buf[hl + 5] == 0x47) nbPingRx++;
  }
  IPAddress gw = WiFi.gatewayIP();
  if (!gw[0]) return;
  uint8_t pkt[sizeof(struct icmp_echo_hdr) + 8] = {0};
  auto* h = (struct icmp_echo_hdr*)pkt;
  ICMPH_TYPE_SET(h, ICMP_ECHO);
  ICMPH_CODE_SET(h, 0);
  h->id = lwip_htons(0x5E47);
  h->seqno = lwip_htons(++nbSeq);
  h->chksum = 0;
  h->chksum = inet_chksum(pkt, sizeof pkt);
  struct sockaddr_in to = {};
  to.sin_family = AF_INET;
  to.sin_addr.s_addr = (uint32_t)gw;
  if (lwip_sendto(nbSock, pkt, sizeof pkt, MSG_DONTWAIT, (struct sockaddr*)&to, sizeof to) > 0) nbPingTx++;
}
// lwIP görevinde: ağ geçidine ARP sorusu (yanıtı modemden bize gelen tekil bir pakettir: CSI verir).
// Bazı modemler pinge saniyede birkaç kez yanıt verir; o zaman ARP de eklenir.
static void nbArpCb(void*) {
  struct netif* nif = netif_default;
  if (!nif) return;
  ip4_addr_t gw;
  ip4_addr_copy(gw, *netif_ip4_gw(nif));
  if (!ip4_addr_isany_val(gw)) etharp_request(nif, &gw);
}

static void nbSave() {
  if (!sdOk) return;
  if (!SD.exists("/daxen")) SD.mkdir("/daxen");
  if (!SD.exists(ST_DIR)) SD.mkdir(ST_DIR);
  File f = SD.open(ST_FILE, FILE_WRITE);
  if (!f) return;
  for (int i = 0; i < nbS.evN; i++) f.print(nbEventLine(nbS.ev[i]) + "\n");
  f.close();
}
static void nbPrefs() {
  Lock l;
  prefs.begin("nobetci", false);
  prefs.putBool("kur", nbS.armed);
  prefs.putUInt("t", nbS.armedUnix);
  prefs.putUChar("hs", nbSens);
  prefs.putUShort("yeni", (uint16_t)nbS.unseen);
  prefs.end();
}

// Ölçüm kaydı: her pencere bir satır (ms, kaynak, değer, puan, hareket). Eşikleri gerçek odaya göre
// ayarlamak için; en çok 1 saat (14 400 satır), sonra kendiliğinden kapanır.
#define ST_LOG ST_DIR "/olcum.csv"
static void nbLogWrite(uint32_t ms, float v, uint8_t src) {
  if (!sdOk || nbLogN >= 14400) {
    nbLogOn = false;
    return;
  }
  File f = SD.open(ST_LOG, FILE_APPEND);
  if (!f) return;
  char b[80];
  snprintf(b, sizeof b, "%lu,%d,%.4f,%.2f,%d,%.2f,%u\n", (unsigned long)ms, src, v, nbS.det.score, nbS.motionNow() ? 1 : 0,
           nbCohNow, nbRateCsi);
  f.print(b);
  f.close();
  nbLogN++;
}
static bool nbLogGet() { return nbLogOn; }
static void nbLogSet(bool on) {
  if (on && sdOk) {
    if (!SD.exists("/daxen")) SD.mkdir("/daxen");
    if (!SD.exists(ST_DIR)) SD.mkdir(ST_DIR);
    File f = SD.open(ST_LOG, FILE_WRITE);
    if (f) f.print("ms,kaynak,deger,puan,hareket,uyum,csi_sn\n"), f.close();
    nbLogN = 0;
  }
  nbLogOn = on && sdOk;
}

static void nbInit() {
  nbInited = true;
  bool armed;
  uint32_t t;
  {
    Lock l;
    prefs.begin("nobetci", true);
    armed = prefs.getBool("kur", false);
    t = prefs.getUInt("t", 0);
    nbSens = prefs.getUChar("hs", SS_MID);
    nbS.unseen = prefs.getUShort("yeni", 0);
    prefs.end();
  }
  if (nbSens > SS_LOW) nbSens = SS_MID;
  nbS.det.sens = nbSens;
  if (sdOk && SD.exists(ST_FILE)) {
    File f = SD.open(ST_FILE, FILE_READ);
    while (f && f.available()) {
      String s = f.readStringUntil('\n');
      StEvent e;
      if (nbParseEvent(s, e)) nbS.addEvent(e);
    }
    if (f) f.close();
  }
  nbS.unseen = std::min(nbS.unseen, nbS.evN);
  if (armed) {
    nbS.resume(t);
    sysLog("nöbetçi", "açılışta kurulu bulundu, nöbet sürüyor");
  }
}

static bool nbViewed() { return nbAppOpen || nbLinkHold; }
// Nöbetçi CSI ile izliyor ya da öğreniyor: Radar dinlemeyi kısa aralıklara indirir (sys/radar.h)
static bool nbWantsQuiet() { return nbCsiOn && !nbCsiFail && (nbS.mode == SM_LEARN || nbS.mode == SM_WATCH); }
static bool nbActive() { return nbS.armed || nbViewed(); }

static void nbSvc() {
  if (!nbInited) nbInit();
  uint32_t ms = millis();
  bool on = nbActive() && WiFi.status() == WL_CONNECTED;
  if (!on) {
    if (nbCsiOn) nbCsi(false);
    nbPingClose();
    if (!nbActive()) return;
  } else {
    nbCsi(true);
    if (ms - nbPingAt >= 40) {
      nbPingAt = ms;
      nbPing();
      if (nbBurst) nbPing();
      if (nbArpBoost) tcpip_callback(nbArpCb, nullptr);
    }
  }
  if (ms - nbWinAt < 250) return;
  nbWinAt = ms;
  float v = -1;
  uint8_t src = SRC_NONE;
  if (on) {
    float a[2];
    uint16_t nn[2];
    static Coherence co[2];
    portENTER_CRITICAL(&nbMux);
    a[0] = nbAcc[0], a[1] = nbAcc[1], nn[0] = nbAccN[0], nn[1] = nbAccN[1];
    nbAcc[0] = nbAcc[1] = 0, nbAccN[0] = nbAccN[1] = 0;
    co[0] = nbCoh[0], co[1] = nbCoh[1];
    portEXIT_CRITICAL(&nbMux);
    int c = nbPick.pick(nn[0], nn[1], ms);
    nbCohNow = c >= 0 ? co[c].ac() : 0;
    if (nbPick.switched) {
      nbS.relearn();
      sysLog("nöbetçi", c ? "802.11n paketlerine geçildi, oda yeniden öğreniliyor" : "eski tür paketlere geçildi, oda yeniden öğreniliyor");
    }
    float acc = c >= 0 ? a[c] : 0;
    uint16_t n = c >= 0 ? nn[c] : 0;
    nbCsiUsed += n;
    // modem değiştiyse (ağ örgüsü, tekrarlayıcı) yeni BSSID'nin paketleri sayılsın
    const uint8_t* b = WiFi.BSSID();
    if (b && memcmp(b, nbBssid, 6)) memcpy(nbBssid, b, 6), nbResetPrev = true;
    int r = WiFi.RSSI();
    uint8_t want = nbSrc.pick(n > 0, nbCsiOn, r < 0, ms);
    if (n) nbLastCsi = ms, nbCsiSeen = true;
    if (want == SRC_CSI) {
      if (n) v = acc / n;  // paket yoksa pencere atlanır (kısa kesinti kaynağı değiştirmez)
      src = SRC_CSI;
    } else if (want == SRC_RSSI) {
      v = nbRssiHave ? (float)abs(r - nbRssiPrev) : -1;
      nbRssiPrev = r;
      nbRssiHave = true;
      src = SRC_RSSI;
    }
  } else {
    nbRssiHave = false;
    nbLastCsi = 0;
  }
  if (ms - nbRateAt >= 1000) {  // saniyelik tanı: CSI ve ping hızları; CSI seyrekse ARP eklenir
    float k = 1000.f / std::max<uint32_t>(1, ms - nbRateAt);
    nbRateAt = ms;
    nbRateCsi = (uint16_t)std::lround(nbCsiUsed * k);
    nbRateCb = (uint16_t)std::lround(nbCbAp * k);
    nbRatePing = (uint16_t)std::lround(nbPingRx * k);
    nbRatePingTx = (uint16_t)std::lround(nbPingTx * k);
    nbCsiUsed = 0, nbCbAp = 0, nbCbAll = 0, nbPingRx = 0, nbPingTx = 0;
    // ping yanıtları sağlıklıysa hız ikiye: daha çok CSI paketi = pencere ortalamasında ~1,4 kat az gürültü
    if (!on || nbRatePingTx < 10) nbBurst = false;
    else if (!nbBurst && nbRatePing * 10 >= nbRatePingTx * 9) nbBurst = true;
    else if (nbBurst && nbRatePing * 10 < nbRatePingTx * 7) nbBurst = false;
    bool boost = on && nbCsiOn && nbRateCsi < 12;
    if (boost != nbArpBoost) {
      nbArpBoost = boost;
      if (boost) sysLog("nöbetçi", "CSI seyrek (" + String(nbRateCsi) + "/sn, ping yanıtı " + String(nbRatePing) + "/sn): ARP de gönderiliyor");
    }
  }
  uint32_t ut = timeOk() ? (uint32_t)time(nullptr) : 0;
  bool wasMotion = nbS.motionNow();
  int evBefore = nbS.evN;
  nbS.window(v, src, ms, ut, nbCohNow);
  nbHold = nbS.motionNow();
  if (blLevel != nbBlLast || scrOff) {
    nbBlLast = blLevel;
    nbBlindUntil = ms + 1500;
  }
  nbS.light(sysLightPct(), ms, ut, (int32_t)(nbBlindUntil - ms) > 0);
  if (nbS.motionNow() && !wasMotion && nbS.armed) {
    sysLog("nöbetçi", "hareket algılandı");
    notify(I_SENTRY, "Nöbetçi: odada hareket algılandı");
  }
  if (nbS.retrigN != nbRetrigSeen) {
    nbRetrigSeen = nbS.retrigN;
    if (nbS.armed) sysLog("nöbetçi", "yeni hareket (öncekinin ardından)");
  }
  if (nbLogOn) nbLogWrite(ms, v, src);
  if (nbS.evN != evBefore && nbS.armed && nbS.ev[nbS.evN - 1].kind == SE_LIGHT) {
    sysLog("nöbetçi", "ışık değişti");
    notify(I_SENTRY, "Nöbetçi: odanın ışığı değişti");
  }
  if (nbS.dirty) {
    nbS.dirty = false;
    nbSave();
    nbPrefs();
  }
}

// --- Arayüzün çağırdıkları (core/sysapi.h) ---
static Sentry& nbGet() { return nbS; }
static void nbArm(bool on) {
  nbS.det.sens = nbSens;
  nbS.arm(on, millis());
  if (!on && nbViewed()) nbS.live(true);
  nbPrefs();
  sysLog("nöbetçi", on ? "nöbet kuruldu" : "nöbet kaldırıldı");
}
static void nbView() {
  if (nbViewed()) {
    if (!nbInited) nbInit();
    if (!nbS.armed && nbS.mode == SM_IDLE) nbS.live(true);  // zaten izliyorsa yeniden öğrenmez
  } else if (!nbS.armed) {
    nbS.live(false);
  }
}
static void nbOpen(bool on) {
  nbAppOpen = on;
  nbView();
}
static void nbLink(bool on) {
  if (on == nbLinkHold) return;
  nbLinkHold = on;
  nbView();
}
static void nbSeen() {
  if (!nbS.unseen) return;
  nbS.unseen = 0;
  nbPrefs();
}
static void nbRelearn() {
  nbResetPrev = true;
  nbS.relearn();
}
static uint8_t nbSensGet() { return nbSens; }
static bool nbDeskGet() { return nbDesk; }
// Masa modu: açılınca oda yeniden öğrenilir. Kişi masasında normal çalışırken (yazarken, kıpırdarken)
// öğrenildiği için kendi küçük hareketleri taban olur; arkadan gelen biri bunun üstüne çıkar.
static void nbDeskSet(bool on) {
  if (on == nbDesk) return;
  nbDesk = on;
  if (on && !nbS.armed) {
    if (!nbInited) nbInit();
    nbS.live(true);
    nbRelearn();
  }
  sysLog("nöbetçi", on ? "masa modu açıldı" : "masa modu kapandı");
}
static void nbSetSens(uint8_t s) {
  nbSens = s > SS_LOW ? SS_MID : s;
  nbS.det.sens = nbSens;
  nbPrefs();
}
static void nbClear() {
  nbS.clearEvents();
  nbSave();
  nbPrefs();
}
static String nbSourceText() {
  if (WiFi.status() != WL_CONNECTED) return "Wi-Fi yok";
  if (nbS.src == SRC_CSI) return "Wi-Fi CSI · " + String(nbRateCsi) + "/sn · uyum " + String(nbCohNow, 2);
  if (nbS.src == SRC_RSSI)
    return nbCsiFail ? "RSSI (CSI yok, kaba)" : "RSSI (yedek) · CSI " + String(nbRateCsi) + "/sn · ping " + String(nbRatePing) + "/sn";
  return "bekleniyor";
}
// Durum ışığı (sys/power.h): 1 hareket (hızlı kırmızı), 2 görülmemiş olay (yavaş kırmızı), 0 yok
static uint8_t nbLedMode() {
  if ((nbS.armed || (nbDesk && nbViewed())) && nbS.motionNow()) return 1;
  if (nbS.unseen > 0 && !nbViewed()) return 2;
  return 0;
}
