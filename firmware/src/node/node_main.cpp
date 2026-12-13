// DAXEN VANE · Ek düğüm: sıradan bir ESP32 geliştirme kartı (ESP32-DevKit, WROOM-32; ekran gerekmez).
// Kartın bağlı olduğu Wi-Fi'ye bağlanır, kendi yerinden duyduğu Wi-Fi istasyonlarının (modeme giden
// paketler) ve Bluetooth (BLE) cihazlarının sinyalini 2 sn'de bir yerel ağa yayar (UDP 47811). DAXEN
// VANE kartı bunları toplar; Gözcü haritada düğüm yerleriyle birleştirip cihazın konumunu tahmin eder.
// Paket biçimi src/core/nodecalc.h, kurulum docs/dugum.md.
//
// İlk açılış (ya da BOOT 3 sn basılı tutulunca): "DAXEN-Dugum-XXXX" adlı açık bir Wi-Fi yayar; telefonla
// bağlanıp 192.168.4.1'de ağ adını, şifresini ve düğümün adını (ör. Mutfak) yaz. Bilgiler NVS'te kalır.
// Mavi ışık (GPIO2): her raporda kısa çakar; kurulum kipinde yavaş yanıp söner.
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <WebServer.h>
#include <Preferences.h>
#include <esp_wifi.h>
#include <BLEDevice.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>
#include "../core/nodecalc.h"

#define PIN_LED 2
#define PIN_BOOT 0
#define N_MAX 64

struct Seen {
  uint8_t mac[6];
  int16_t r4;  // dBm × 4, yumuşatılmış
  uint32_t at;
  uint8_t kind;
  char name[DN_NAME + 1];
};
static Seen seen[N_MAX];
static int seenN = 0;
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static uint8_t bssid[6];
static Preferences prefs;
static String ssid, pass, nodeName;
static WiFiUDP udp;
static WebServer* web = nullptr;
static bool setupMode = false;
static uint32_t reportAt = 0;

static void put(const uint8_t* mac, int rssi, uint8_t kind, const char* name) {
  uint32_t now = millis();
  portENTER_CRITICAL(&mux);
  int i = 0, old = 0;
  for (; i < seenN; i++) {
    if (seen[i].kind == kind && !memcmp(seen[i].mac, mac, 6)) break;
    if (seen[i].at < seen[old].at) old = i;
  }
  if (i == seenN) {
    if (seenN < N_MAX) seenN++;
    else i = old;
    memcpy(seen[i].mac, mac, 6);
    seen[i].kind = kind;
    seen[i].r4 = rssi * 4;
    seen[i].name[0] = 0;
  } else seen[i].r4 += (rssi * 4 - seen[i].r4) / 3;
  if (name && name[0]) strncpy(seen[i].name, name, DN_NAME), seen[i].name[DN_NAME] = 0;
  seen[i].at = now;
  portEXIT_CRITICAL(&mux);
}

// Karışık kip: modeme giden veri paketlerinin göndereni ve sinyal gücü (kartla aynı yöntem)
static void snCb(void* buf, wifi_promiscuous_pkt_type_t type) {
  if (type != WIFI_PKT_DATA) return;
  auto* p = (const wifi_promiscuous_pkt_t*)buf;
  if (p->rx_ctrl.sig_len < 24) return;
  const uint8_t* h = p->payload;
  if ((h[1] & 3) != 1 || memcmp(h + 4, bssid, 6)) return;
  const uint8_t* src = h + 10;
  if (src[0] & 1) return;
  put(src, p->rx_ctrl.rssi, 0, nullptr);
}

class BleCb : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice d) override {
    uint8_t mac[6];
    memcpy(mac, *d.getAddress().getNative(), 6);
    std::string n = d.haveName() ? d.getName() : std::string();
    put(mac, d.getRSSI(), 1, n.c_str());
  }
};
static BLEScan* scan = nullptr;
static void bleTask(void*) {
  for (;;) {
    scan->start(3, false);  // 3 sn tara, sonuçlar geri çağrıda
    scan->clearResults();
    vTaskDelay(pdMS_TO_TICKS(200));
  }
}

static void report() {
  DnReport r;
  WiFi.macAddress(r.node);
  r.name = nodeName.c_str();
  uint32_t now = millis();
  portENTER_CRITICAL(&mux);
  // en güçlüler önce (pakete en çok 40 sığar)
  int idx[N_MAX], k = 0;
  for (int i = 0; i < seenN; i++)
    if (now - seen[i].at < 8000) idx[k++] = i;
  for (int a = 0; a < k; a++)
    for (int b = a + 1; b < k; b++)
      if (seen[idx[b]].r4 > seen[idx[a]].r4) std::swap(idx[a], idx[b]);
  for (int a = 0; a < k && a < DN_MAX; a++) {
    const Seen& s = seen[idx[a]];
    DnItem it;
    memcpy(it.mac, s.mac, 6);
    it.rssi = (int8_t)(s.r4 / 4);
    it.kind = s.kind;
    it.name = s.name;
    r.items.push_back(it);
  }
  portEXIT_CRITICAL(&mux);
  static uint8_t out[1024];
  int n = dnEncode(r, out, sizeof out);
  if (n <= 0) return;
  udp.beginPacket(IPAddress(255, 255, 255, 255), DN_PORT);
  udp.write(out, n);
  udp.endPacket();
  digitalWrite(PIN_LED, HIGH);
  delay(15);
  digitalWrite(PIN_LED, LOW);
}

static String esc(const String& s) {
  String o;
  for (char c : s) {
    if (c == '<') o += "&lt;";
    else if (c == '"') o += "&quot;";
    else if (c == '&') o += "&amp;";
    else o += c;
  }
  return o;
}
static void startSetup() {
  setupMode = true;
  WiFi.mode(WIFI_AP);
  uint8_t m[6];
  WiFi.macAddress(m);
  char ap[24];
  snprintf(ap, sizeof ap, "DAXEN-Dugum-%02X%02X", m[4], m[5]);
  WiFi.softAP(ap);
  web = new WebServer(80);
  web->on("/", []() {
    String h = "<!doctype html><meta charset=utf-8><meta name=viewport content='width=device-width'>"
               "<title>DAXEN düğüm</title><body style='font-family:sans-serif;max-width:420px;margin:24px auto'>"
               "<h2>DAXEN VANE düğümü</h2><p>Kartın bağlı olduğu Wi-Fi'yi yaz.</p><form method=post action=/kaydet>"
               "<p>Ağ adı<br><input name=s style='width:100%' value=\"" + esc(ssid) + "\"></p>"
               "<p>Şifre<br><input name=p type=password style='width:100%'></p>"
               "<p>Düğümün adı (ör. Mutfak)<br><input name=n maxlength=20 style='width:100%' value=\"" + esc(nodeName) + "\"></p>"
               "<p><button style='padding:10px 20px'>Kaydet ve bağlan</button></p></form>";
    web->send(200, "text/html", h);
  });
  web->on("/kaydet", HTTP_POST, []() {
    prefs.putString("s", web->arg("s"));
    prefs.putString("p", web->arg("p"));
    String n = web->arg("n");
    n.trim();
    if (n.length()) prefs.putString("n", n.substring(0, 20));
    web->send(200, "text/html", "<meta charset=utf-8><p>Kaydedildi, düğüm yeniden başlıyor.</p>");
    delay(800);
    ESP.restart();
  });
  web->begin();
}

void setup() {
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_BOOT, INPUT_PULLUP);
  prefs.begin("dugum", false);
  ssid = prefs.getString("s", "");
  pass = prefs.getString("p", "");
  uint8_t m[6];
  WiFi.macAddress(m);
  char def[16];
  snprintf(def, sizeof def, "Düğüm %02X%02X", m[4], m[5]);
  nodeName = prefs.getString("n", def);
  if (!ssid.length()) {
    startSetup();
    return;
  }
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.begin(ssid.c_str(), pass.c_str());
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) delay(200);
  if (WiFi.status() != WL_CONNECTED) {
    startSetup();
    return;
  }
  memcpy(bssid, WiFi.BSSID(), 6);
  udp.begin(DN_PORT + 1);
  wifi_promiscuous_filter_t f = {};
  f.filter_mask = WIFI_PROMIS_FILTER_MASK_DATA;
  esp_wifi_set_promiscuous_filter(&f);
  esp_wifi_set_promiscuous_rx_cb(snCb);
  esp_wifi_set_promiscuous(true);
  BLEDevice::init("");
  scan = BLEDevice::getScan();
  scan->setAdvertisedDeviceCallbacks(new BleCb(), true);
  scan->setActiveScan(false);
  scan->setInterval(160);
  scan->setWindow(80);  // Wi-Fi ile paylaşım: yarı yarıya
  xTaskCreatePinnedToCore(bleTask, "ble", 4096, nullptr, 1, nullptr, 0);
}

void loop() {
  static uint32_t bootAt = 0;
  if (digitalRead(PIN_BOOT) == LOW) {  // 3 sn: kurulum bilgilerini sil
    if (!bootAt) bootAt = millis();
    if (millis() - bootAt > 3000) {
      prefs.remove("s"), prefs.remove("p");
      ESP.restart();
    }
  } else bootAt = 0;
  if (setupMode) {
    web->handleClient();
    digitalWrite(PIN_LED, (millis() / 700) % 2);
    delay(5);
    return;
  }
  if (WiFi.status() != WL_CONNECTED) {
    delay(500);
    if (WiFi.status() != WL_CONNECTED) WiFi.reconnect();
    return;
  }
  const uint8_t* b = WiFi.BSSID();
  if (b && memcmp(b, bssid, 6)) memcpy(bssid, b, 6);
  if (millis() - reportAt >= 2000) {
    reportAt = millis();
    report();
  }
  delay(20);
}
