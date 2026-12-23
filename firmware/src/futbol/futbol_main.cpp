// DAXEN VANE · PFE 13 futbol oturumu (DX_FUTBOL): ayrı yazılım. Araçlar boştaki güncelleme yuvasına yazar ve
// oradan açar (src/sys/session.h, ssKind = SS_FUTBOL); çıkınca Araçlar'a döner. Kendini hiç "sağlam"
// işaretlemez: çökerse ya da kapatılıp açılırsa kart Araçlar'la açılır. docs/futbol.md
// İçinde yalnız gerekenler var: ekran, dokunmatik (Araçlar'ın ayarıyla), Wi-Fi (Araçlar'ın kayıtlı ağları;
// bağlanamazsa kartın kendi Wi-Fi'si) ve oyun (apps/games/futbol). Arayüz kitaplığı ve SD yok.
#include <Arduino.h>
#include <Preferences.h>
#include <TFT_eSPI.h>
#include <WiFi.h>
#include <esp_ota_ops.h>
#include <esp_wifi.h>
#include <vector>
#include <algorithm>

#include "../config.h"
#include "../core/types.h"
static Config cfg;  // yalnız dokunmatik ayarının eski kaydı için (core/touch.h)
#include "../core/touch.h"

#define STR_(x) #x
#define STR(x) STR_(x)
// Sürüm işareti: Araçlar indirdiği/SD'deki dosyanın bu karta ve sürüme ait olduğunu bununla anlar
static const char FB_MARKER[] = "DXFB:" FW_VARIANT ":" STR(FW_BUILD) ";";

extern "C" bool verifyRollbackLater() { return true; }  // hiç "sağlam" işaretlenmez (yukarıda)

#define FB_SWAP 1  // renkler ekranın bayt sırasında üretilir (DMA olduğu gibi yollar)
#include "../apps/games/futbol/fb_app.h"

static TFT_eSPI tft;
static Preferences prefs;
static const int FB_BAND = 16;
static uint16_t* fbBuf[2] = {nullptr, nullptr};

// --- Araçlar'a dönüş ---
static void fbExitToTools() {
  prefs.begin("oturum", false);
  prefs.putUChar("gec", 0);  // SS_TOOLS: Araçlar açılışta sormasın (os/session.h)
  prefs.end();
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawCentreString("Araclar aciliyor...", 160, 112, 2);
  const esp_partition_t* other = esp_ota_get_next_update_partition(nullptr);
  if (other) esp_ota_set_boot_partition(other);
  delay(300);
  ESP.restart();
}

// --- Wi-Fi: önce Araçlar'ın son bağlandığı ağ, sonra kayıtlı ağlar, olmazsa kartın kendi ağı ---
static const char* FB_AP_SSID = "DAXEN-Futbol";
static const char* FB_AP_PASS = "daxenfutbol";
struct Cred {
  String ssid, pass;
};
static std::vector<Cred> fbCreds;
static int fbWifiStep = -1;  // −1: kayıtlı son ağ, 0..n−1: liste, n: kendi ağı
static uint32_t fbWifiAt = 0;
static bool fbApMode = false;

static void fbLoadCreds() {
  prefs.begin("wifi", true);
  int n = prefs.getInt("n", 0);
  for (int i = 0; i < n && i < 5; i++) {
    Cred c{prefs.getString(("s" + String(i)).c_str(), ""), prefs.getString(("p" + String(i)).c_str(), "")};
    if (c.ssid.length()) fbCreds.push_back(c);
  }
  prefs.end();
}
static void fbWifiInfo() {
  if (fbApMode)
    snprintf(FA.netInfo, sizeof FA.netInfo, "Telefonu %s ağına bağla (şifre %s)", FB_AP_SSID, FB_AP_PASS);
  else if (WiFi.status() == WL_CONNECTED)
    snprintf(FA.netInfo, sizeof FA.netInfo, "%s · %s", WiFi.SSID().c_str(), WiFi.localIP().toString().c_str());
  else
    snprintf(FA.netInfo, sizeof FA.netInfo, "Wi-Fi'ye bağlanıyor…");
}
static void fbWifiTick(uint32_t now) {
  static wl_status_t last = WL_IDLE_STATUS;
  if (fbApMode) return;
  wl_status_t st = WiFi.status();
  if (st != last) {
    last = st;
    fbWifiInfo();
    FA.dirty = true;
  }
  if (st == WL_CONNECTED) return;
  if (fbWifiStep >= 0 && now - fbWifiAt < 9000) return;
  if (fbWifiStep < 0 && now - fbWifiAt < 8000 && fbWifiAt) return;
  fbWifiStep++;
  fbWifiAt = now;
  if (fbWifiStep < (int)fbCreds.size()) {
    WiFi.disconnect(false);
    WiFi.begin(fbCreds[fbWifiStep].ssid.c_str(), fbCreds[fbWifiStep].pass.c_str());
  } else {
    // hiçbiri olmadı: kartın kendi Wi-Fi'si (telefon ona bağlanır)
    WiFi.disconnect(true);
    WiFi.mode(WIFI_AP);
    WiFi.softAP(FB_AP_SSID, FB_AP_PASS, 6, 0, 2);
    fbApMode = true;
    fbWifiInfo();
    FA.dirty = true;
  }
}

// --- çizim: 16 satırlık bantlar, iki ara bellek; biri giderken öbürü çizilir ---
static void fbPushFrame(uint32_t now) {
  fbAppPrep(now);
  tft.startWrite();
  int k = 0;
  for (int y = 0; y < FB_SH; y += FB_BAND, k ^= 1) {
    int h = std::min(FB_BAND, FB_SH - y);
    fbAppBand(y, h, fbBuf[k]);
    tft.pushImageDMA(0, y, FB_SW, h, fbBuf[k]);  // önceki bandın bitmesini kendisi bekler
  }
  tft.dmaWait();
  tft.endWrite();
}

void setup() {
  Serial.begin(115200);
  Serial.println(FB_MARKER);
  pinMode(PIN_BOOT, INPUT_PULLUP);
  for (int p : {PIN_LED_R, PIN_LED_G, PIN_LED_B}) pinMode(p, OUTPUT), digitalWrite(p, HIGH);  // LED'ler sönük
  pinMode(PIN_SPK, OUTPUT), digitalWrite(PIN_SPK, LOW);

  // Araçlar'ın bıraktığı "Futbol'a geç" isteği silinir: kart kapanıp açılırsa ya da bu yazılım çökerse
  // Araçlar futbolu yeniden açmasın (os/session.h ssTakeOnce)
  prefs.begin("oturum", false);
  if (prefs.getUChar("gec", 0xFF) != 0xFF) prefs.putUChar("gec", 0xFF);
  prefs.end();

  // Araçlar'ın ayarları: ekran rengi, parlaklık, dokunmatik ayarı
  prefs.begin("cs", true);
  cfg.invert = prefs.getBool("inv2", DEFAULT_INVERT);
  cfg.calibrated = prefs.getBool("cal", false);
  cfg.swapXY = prefs.getBool("cswap", false);
  cfg.x1 = prefs.getInt("cx1", cfg.x1);
  cfg.x2 = prefs.getInt("cx2", cfg.x2);
  cfg.y1 = prefs.getInt("cy1", cfg.y1);
  cfg.y2 = prefs.getInt("cy2", cfg.y2);
  touchLoadCal(prefs);
  int bright = constrain(prefs.getInt("bri", 255), 16, 255);
  prefs.end();

  tft.init();
  tft.setRotation(1);
  tft.invertDisplay(panelInvert(cfg.invert));
  tft.setSwapBytes(false);  // FB_SWAP: renkler zaten ekran sırasında
  tft.initDMA();
  tft.fillScreen(TFT_BLACK);
  ledcSetup(0, 5000, 8);
  ledcAttachPin(PIN_BL, 0);
  ledcWrite(0, std::max(bright, 60));
  tsBegin();

  for (auto& b : fbBuf) b = (uint16_t*)heap_caps_malloc(FB_SW * FB_BAND * 2, MALLOC_CAP_DMA);
  if (!fbBuf[0] || !fbBuf[1]) fbExitToTools();

  // PFE 13 kayıtları (ayarlar, kadrolar, telefondan değiştirilen adlar) kendi NVS alanında: "pfe"
  fbStoreSave = [](const char* key, const void* d, size_t n) -> bool {
    Preferences p;
    if (!p.begin("pfe", false)) return false;
    bool ok = n ? p.putBytes(key, d, n) == n : (p.remove(key), true);
    p.end();
    return ok;
  };
  fbStoreLoad = [](const char* key, void* d, size_t n) -> size_t {
    Preferences p;
    if (!p.begin("pfe", true)) return 0;
    size_t got = p.isKey(key) && p.getBytesLength(key) <= n ? p.getBytes(key, d, n) : 0;
    p.end();
    return got;
  };
  fbAppInit();
  fbLoadCreds();
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);  // güç tasarrufu kapalı: kumanda gecikmesi düşük kalsın
  WiFi.begin();          // Araçlar'ın son bağlandığı ağ (Wi-Fi sürücüsünün kaydı)
  fbWifiAt = millis();
  fbWifiInfo();
  fbNetOpen();
}

void loop() {
  static bool wasDown = false;
  static uint32_t bootDownAt = 0, fpsAt = 0, frames = 0;
  uint32_t now = millis();
  fbWifiTick(now);
  // dokunuş: yalnız basış anı
  int x, y;
  bool down = getTouch(x, y);
  if (down && !wasDown) fbAppTap(x, y, now);
  wasDown = down;
  // BOOT tuşu 2 sn: Araçlar'a dön (dokunmatik ayarsızsa da çıkılabilsin)
  if (digitalRead(PIN_BOOT) == LOW) {
    if (!bootDownAt) bootDownAt = now;
    if (now - bootDownAt > 2000) fbExitToTools();
  } else {
    bootDownAt = 0;
  }
  if (fbAppFrame(now)) {
    fbPushFrame(now);
    frames++;
  }
  if (FA.wantExit) fbExitToTools();
  if (now - fpsAt >= 5000) {
    if (FA.screen == FA_MATCH) FA.fps = frames * 1000.0f / (now - fpsAt);  // maçta ölçülen (duraklatmada gösterilir)
    Serial.printf("futbol: %.1f kare/sn, boş bellek %u\n", FA.fps, (unsigned)ESP.getFreeHeap());
    fpsAt = now, frames = 0;
  }
  if (FA.screen != FA_MATCH) delay(15);
  else delay(1);  // Wi-Fi görevleri nefes alsın
}
