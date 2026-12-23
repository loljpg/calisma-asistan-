#pragma once
// Telefondan müzik · Wi-Fi ve ağ görevi. Arduino'nun WiFi sınıfı yerine doğrudan ESP-IDF: arabellek sayıları
// elle seçilir, sınıfın olay görevi ve kuyruğu (~6 KB) yer almaz. Bluetooth ile aynı radyo paylaşıldığı için güç
// tasarrufu (WIFI_PS_MIN_MODEM) açık kalmak zorunda: kapatılırsa ESP-IDF yazılımı durdurur.
#include <esp_coexist.h>
#include <esp_event.h>
#include <esp_netif.h>
#include <esp_wifi.h>
#include <lwip/sockets.h>
#include "link.h"

struct AkWifi {
  std::vector<WifiCred> nets;  // Araçlar'ın kayıtlı ağları, en son bağlanılan önce
  int at = 0;
  volatile uint8_t st = 0;  // 0 bekliyor, 1 bağlanıyor, 2 bağlı (adres alındı)
  volatile uint32_t since = 0;
  volatile uint8_t reason = 0;  // son kopmanın nedeni
  volatile uint32_t drops = 0;
  volatile int8_t rssi = 0;
  volatile uint8_t ch = 0;
  char ssid[33] = "", ip[16] = "";
};
static AkWifi akW;
static int akSock = -1;
static sockaddr_in akPeer, akSender;
static bool akPeerOk = false;
static volatile uint32_t akTxFail = 0;

static void akTx(const uint8_t* b, int n, uint8_t to) {
  if (akSock < 0 || akW.st != 2) return;
  sockaddr_in a;
  if (to == TO_ALL) {
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET, a.sin_port = htons(AK_PORT), a.sin_addr.s_addr = INADDR_BROADCAST;
  } else if (to == TO_SENDER) {
    a = akSender;
  } else if (akPeerOk) {
    a = akPeer;
  } else return;
  if (sendto(akSock, b, n, MSG_DONTWAIT, (sockaddr*)&a, sizeof a) < 0) akTxFail++;
}

static void akWifiEvent(void*, esp_event_base_t base, int32_t id, void* data) {
  if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
    ip_event_got_ip_t* e = (ip_event_got_ip_t*)data;
    esp_ip4addr_ntoa(&e->ip_info.ip, akW.ip, sizeof akW.ip);
    wifi_ap_record_t ap;
    if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK) akW.rssi = ap.rssi, akW.ch = ap.primary;
    akW.st = 2;
    akW.since = millis();
  } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
    akW.reason = ((wifi_event_sta_disconnected_t*)data)->reason;
    if (akW.st == 2) akW.drops++;
    akW.st = 0;
  }
}

static void akWifiTry() {  // sıradaki kayıtlı ağ
  if (akW.nets.empty()) return;
  const WifiCred& c = akW.nets[akW.at % akW.nets.size()];
  wifi_config_t w;
  memset(&w, 0, sizeof w);
  strncpy((char*)w.sta.ssid, c.ssid.c_str(), sizeof w.sta.ssid);
  strncpy((char*)w.sta.password, c.pass.c_str(), sizeof w.sta.password);
  w.sta.scan_method = WIFI_ALL_CHANNEL_SCAN;
  w.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;
  w.sta.threshold.authmode = c.pass.length() ? WIFI_AUTH_WEP : WIFI_AUTH_OPEN;
  w.sta.pmf_cfg.capable = true;
  strncpy(akW.ssid, c.ssid.c_str(), sizeof akW.ssid - 1);
  akW.st = 1;
  akW.since = millis();
  esp_wifi_disconnect();
  esp_wifi_set_config(WIFI_IF_STA, &w);
  esp_wifi_connect();
}
static void akWifiTick(uint32_t now) {
  static uint32_t rs = 0;
  if (akW.st == 2) {
    if (now - rs > 2000) {
      rs = now;
      wifi_ap_record_t ap;
      if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK) akW.rssi = ap.rssi, akW.ch = ap.primary;
    }
    return;
  }
  uint32_t age = now - akW.since;
  if (akW.st == 1 && age < 12000) return;
  if (akW.st == 0 && akW.since && age < 1500) return;
  if (akW.st == 1 || akW.reason) {  // olmadı: aynı ağ iki kez, sonra sıradaki
    static uint8_t fails = 0;
    if (++fails % 2 == 0) akW.at++;
  }
  akW.reason = 0;
  akWifiTry();
}

static bool akWifiUp() { return akW.st == 2; }
static uint8_t akLinkCh() { return akW.ch; }
static String akWifiLine() {
  if (akW.nets.empty()) return "Kayıtlı Wi-Fi yok: Araçlar → Ayarlar → Wi-Fi";
  return String("Wi-Fi'ye bağlanıyor: ") + akW.ssid;
}

static bool akWifiStart() {
  prefs.begin("wifi", true);
  int n = prefs.getInt("n", 0);
  for (int i = 0; i < n && i < 5; i++) {
    WifiCred c{prefs.getString(("s" + String(i)).c_str(), ""), prefs.getString(("p" + String(i)).c_str(), "")};
    if (c.ssid.length()) akW.nets.push_back(c);
  }
  prefs.end();
  if (akW.nets.empty()) return false;
  if (esp_netif_init() != ESP_OK) return false;
  esp_event_loop_create_default();
  esp_netif_t* nif = esp_netif_create_default_wifi_sta();
  wifi_init_config_t c = WIFI_INIT_CONFIG_DEFAULT();
  c.static_rx_buf_num = 4;    // her biri 1,6 KB, hep ayrılı
  c.dynamic_rx_buf_num = 14;  // gelen paketlerin yolu; yalnız kullanılırken yer alır
  c.tx_buf_type = 1;
  c.static_tx_buf_num = 0;
  c.dynamic_tx_buf_num = 8;
  c.cache_tx_buf_num = 4;  // sıfır olamaz
  c.ampdu_rx_enable = 0;   // sıralama arabelleği istemesin; 200 kbps için gereksiz
  c.ampdu_tx_enable = 0;
  c.nvs_enable = 0;        // Araçlar'ın sürücü kaydına dokunulmaz
  esp_err_t e = esp_wifi_init(&c);
  if (e != ESP_OK) {
    akLog("Wi-Fi başlamadı (%d)", (int)e);
    return false;
  }
  esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, akWifiEvent, nullptr);
  esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, akWifiEvent, nullptr);
  esp_wifi_set_storage(WIFI_STORAGE_RAM);
  esp_wifi_set_mode(WIFI_MODE_STA);
  esp_netif_set_hostname(nif, "daxen-vane");
  esp_wifi_start();
  esp_wifi_set_ps(WIFI_PS_MIN_MODEM);
  akWifiTry();
  return true;
}

alignas(4) static uint8_t akRxBuf[AK_PKT + 16];
static void akNetTask(void*) {
  for (;;) {
    uint32_t now = millis();
    akWifiTick(now);
    if (akW.st != 2) {
      if (akSock >= 0) close(akSock), akSock = -1;
      vTaskDelay(pdMS_TO_TICKS(50));
      continue;
    }
    if (akSock < 0) {
      akSock = socket(AF_INET, SOCK_DGRAM, 0);
      if (akSock < 0) {
        vTaskDelay(pdMS_TO_TICKS(500));
        continue;
      }
      sockaddr_in a;
      memset(&a, 0, sizeof a);
      a.sin_family = AF_INET, a.sin_port = htons(AK_PORT), a.sin_addr.s_addr = INADDR_ANY;
      bind(akSock, (sockaddr*)&a, sizeof a);
      int on = 1;
      setsockopt(akSock, SOL_SOCKET, SO_BROADCAST, &on, sizeof on);
      timeval tv{0, 15000};
      setsockopt(akSock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    }
    socklen_t sl = sizeof akSender;
    int n = recvfrom(akSock, akRxBuf, sizeof akRxBuf, 0, (sockaddr*)&akSender, &sl);
    now = millis();
    if (n > 0 && akRx(akRxBuf, n, now)) akPeer = akSender, akPeerOk = true;
    akL.st.rssi = akW.rssi;
    akNetTick(now);
  }
}

// Radyo iki işe bölünür. Kulaklık ses istemekte gecikiyorsa Bluetooth öne alınır, yoksa eşit
static void akCoexTick(uint32_t now) {
  static uint32_t seen = 0, badAt = 0;
  static int8_t pref = -1;
  if (akHic != seen) seen = akHic, badAt = now;
  int8_t want = badAt && now - badAt < 20000 ? 1 : 0;
  if (akRing.open && akWant && akRing.level() * 4 < akRing.n * 10) want = 0;  // halka boşalıyor: Wi-Fi de pay alsın
  if (want == pref) return;
  pref = want;
  esp_coex_preference_set(want ? ESP_COEX_PREFER_BT : ESP_COEX_PREFER_BALANCE);
}
