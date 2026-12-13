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

#define ST_DIR "/daxen/nobetci"
#define ST_FILE ST_DIR "/olaylar.txt"

static Sentry nbS;
static bool nbLinkHold = false;  // DAXEN Gözcü bağlı: canlı izler
static bool nbInited = false, nbAppOpen = false, nbCsiOn = false, nbCsiFail = false;
static uint8_t nbSens = SS_MID;
// CSI geri çağrısı (Wi-Fi görevi) ile servis arasında
static portMUX_TYPE nbMux = portMUX_INITIALIZER_UNLOCKED;
static float nbAcc[2] = {0, 0};
static uint16_t nbAccN[2] = {0, 0};
static volatile bool nbPromisc = false;  // Radar dinliyor (sys/radar.h): CSI sayılmaz
static CsiPick nbPick;
static uint32_t nbPkts = 0;          // toplam sayılan paket (ekranda)
static volatile bool nbResetPrev = true;
static uint8_t nbBssid[6];
static volatile bool nbBssidOk = false;
static CsiTrack nbTrk[2];  // 0: eski tür paketler, 1: 802.11n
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
  if (!info || !info->buf || !nbBssidOk || nbPromisc || memcmp(info->mac, nbBssid, 6)) return;
  float amps[CSI_SUB];
  if (csiAmps(info->buf, info->len, amps) != CSI_SUB) return;
  if (nbResetPrev) {
    nbTrk[0].reset();
    nbTrk[1].reset();
    nbResetPrev = false;
  }
  int c = info->rx_ctrl.sig_mode ? 1 : 0;
  float j = nbTrk[c].feed(amps, CSI_SUB);
  if (j < 0) return;
  portENTER_CRITICAL(&nbMux);
  nbAcc[c] += j;
  nbAccN[c]++;
  nbPkts++;
  portEXIT_CRITICAL(&nbMux);
}

static void nbCsi(bool on) {
  if (on == nbCsiOn || (on && nbCsiFail)) return;
  if (on) {
    memcpy(nbBssid, WiFi.BSSID(), 6);
    nbBssidOk = true;
    nbResetPrev = true;
    nbPick.reset();
    wifi_csi_config_t c = {};
    c.lltf_en = true;
    c.htltf_en = false;
    c.stbc_htltf2_en = false;
    c.ltf_merge_en = true;
    c.channel_filter_en = false;
    c.manu_scale = false;
    c.shift = 0;
    if (esp_wifi_set_csi_config(&c) != ESP_OK || esp_wifi_set_csi_rx_cb(nbCsiCb, nullptr) != ESP_OK ||
        esp_wifi_set_csi(true) != ESP_OK) {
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
  for (int i = 0; i < 8 && lwip_recvfrom(nbSock, buf, sizeof buf, MSG_DONTWAIT, nullptr, nullptr) > 0; i++) {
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
  lwip_sendto(nbSock, pkt, sizeof pkt, MSG_DONTWAIT, (struct sockaddr*)&to, sizeof to);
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
  char b[64];
  snprintf(b, sizeof b, "%lu,%d,%.4f,%.2f,%d\n", (unsigned long)ms, src, v, nbS.det.score, nbS.motionNow() ? 1 : 0);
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
    if (f) f.print("ms,kaynak,deger,puan,hareket\n"), f.close();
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
    }
  }
  if (ms - nbWinAt < 250) return;
  nbWinAt = ms;
  float v = -1;
  uint8_t src = SRC_NONE;
  if (on) {
    float a[2];
    uint16_t nn[2];
    portENTER_CRITICAL(&nbMux);
    a[0] = nbAcc[0], a[1] = nbAcc[1], nn[0] = nbAccN[0], nn[1] = nbAccN[1];
    nbAcc[0] = nbAcc[1] = 0, nbAccN[0] = nbAccN[1] = 0;
    portEXIT_CRITICAL(&nbMux);
    int c = nbPick.pick(nn[0], nn[1], ms);
    if (nbPick.switched) {
      nbS.relearn();
      sysLog("nöbetçi", c ? "802.11n paketlerine geçildi, oda yeniden öğreniliyor" : "eski tür paketlere geçildi, oda yeniden öğreniliyor");
    }
    float acc = c >= 0 ? a[c] : 0;
    uint16_t n = c >= 0 ? nn[c] : 0;
    if (n) {
      nbLastCsi = ms;
      nbCsiSeen = true;
      v = acc / n;
      src = SRC_CSI;
    } else if (nbCsiOn && ms - nbLastCsi < (nbCsiSeen ? 20000u : 5000u)) {
      src = SRC_CSI;  // bu pencerede paket yok ama akış sürüyor (kısa kesinti kaynağı değiştirmez)
    } else {
      int r = WiFi.RSSI();
      if (r < 0) {
        v = nbRssiHave ? (float)abs(r - nbRssiPrev) : -1;
        nbRssiPrev = r;
        nbRssiHave = true;
        src = SRC_RSSI;
      }
    }
  } else {
    nbRssiHave = false;
    nbLastCsi = 0;
  }
  uint32_t ut = timeOk() ? (uint32_t)time(nullptr) : 0;
  bool wasMotion = nbS.motionNow();
  int evBefore = nbS.evN;
  nbS.window(v, src, ms, ut);
  if (blLevel != nbBlLast || scrOff) {
    nbBlLast = blLevel;
    nbBlindUntil = ms + 1500;
  }
  nbS.light(sysLightPct(), ms, ut, (int32_t)(nbBlindUntil - ms) > 0);
  if (nbS.motionNow() && !wasMotion && nbS.armed) sysLog("nöbetçi", "hareket algılandı");
  if (nbS.retrigN != nbRetrigSeen) {
    nbRetrigSeen = nbS.retrigN;
    if (nbS.armed) sysLog("nöbetçi", "yeni hareket (öncekinin ardından)");
  }
  if (nbLogOn) nbLogWrite(ms, v, src);
  if (nbS.evN != evBefore && nbS.armed && nbS.ev[nbS.evN - 1].kind == SE_LIGHT) sysLog("nöbetçi", "ışık değişti");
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
  if (nbS.src == SRC_CSI) return "Wi-Fi CSI · " + String(nbPkts) + " paket";
  if (nbS.src == SRC_RSSI) return nbCsiFail ? "RSSI (CSI yok, kaba)" : "RSSI (yedek, kaba)";
  return "bekleniyor";
}
// Durum ışığı (sys/power.h): 1 hareket (hızlı kırmızı), 2 görülmemiş olay (yavaş kırmızı), 0 yok
static uint8_t nbLedMode() {
  if (nbS.armed && nbS.motionNow()) return 1;
  if (nbS.unseen > 0 && !nbViewed()) return 2;
  return 0;
}
