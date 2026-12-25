// DAXEN VANE · Elle yazı klavyesi oturumu (DX_KLAVYE): ayrı yazılım. Kartın ekranına elle çizilen harfler
// tablette ya da telefonda klavye yazısı olur (kart Bluetooth klavyedir). Araçlar boştaki güncelleme yuvasına
// yazar ve oradan açar (src/sys/session.h, ssKind = SS_KLAVYE); çıkınca Araçlar'a döner. Kendini hiç "sağlam"
// işaretlemez: çökerse ya da kapatılıp açılırsa kart Araçlar'la açılır. docs/klavye.md
// Wi-Fi yok. SD kart varsa öğrenilen yazılışlar orada durur; yoksa kart açık kaldıkça.
#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <Preferences.h>
#include <TFT_eSPI.h>
#include <esp_ota_ops.h>
#include <algorithm>
#include <vector>

#include "klavye.h"
#include "../core/touch.h"
#include "kv_ble.h"

#define STR_(x) #x
#define STR(x) STR_(x)
// Sürüm işareti: Araçlar indirdiği/SD'deki dosyanın bu karta ve sürüme ait olduğunu bununla anlar
static const char KL_MARKER[] = "DXKL:" FW_VARIANT ":" STR(FW_BUILD) ";";

extern "C" bool verifyRollbackLater() { return true; }  // hiç "sağlam" işaretlenmez (yukarıda)

static void kvExit() {
  prefs.begin("oturum", false);
  prefs.putUChar("gec", 0);  // SS_TOOLS: Araçlar açılışta sormasın (os/session.h)
  prefs.end();
  fillBg(0, 0, SCR_W, SCR_H);
  text("Araçlar açılıyor…", 160, 120, F_MD, C_TEXT, C_BG, MC_DATUM);
  if (bleSrv && bleConn != BLE_HS_CONN_HANDLE_NONE) bleSrv->disconnect(bleConn);
  const esp_partition_t* other = esp_ota_get_next_update_partition(nullptr);
  if (other) esp_ota_set_boot_partition(other);
  delay(300);
  ESP.restart();
}

// --- Tanıma ayrı görevde (çekirdek 0): ekran ve dokunma beklemez, sonraki vuruşun noktaları kaçmaz ---
static SemaphoreHandle_t recMtx;
static TaskHandle_t recTask = nullptr;
static HwInk recInk;
static int recPrev = 0;
static bool recDigits = false;
static volatile uint32_t recAsked = 0, recDone = 0;
static HwAns recAns;
static volatile uint32_t recMs = 0;
static void recLoop(void*) {
  static HwInk k;
  static HwAns a;
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    xSemaphoreTake(recMtx, portMAX_DELAY);
    k = recInk;
    int prev = recPrev;
    bool dig = recDigits;
    uint32_t id = recAsked;
    xSemaphoreGive(recMtx);
    uint32_t t0 = millis();
    HwTune t;
    t.bar = kvSet.bar / 100.f;
    hwRead(k, KV_BH, prev, dig, kvOwn, kvOwnN, a, t);
    recMs = millis() - t0;
    xSemaphoreTake(recMtx, portMAX_DELAY);
    recAns = a;
    recDone = id;
    xSemaphoreGive(recMtx);
  }
}
static void recAsk(const HwInk& k, int prev, bool digits) {
  xSemaphoreTake(recMtx, portMAX_DELAY);
  recInk = k, recPrev = prev, recDigits = digits;
  recAsked = recAsked + 1;
  xSemaphoreGive(recMtx);
  xTaskNotifyGive(recTask);
}
static bool recGet(HwAns& a, bool wait) {
  uint32_t t0 = millis();
  while (recDone != recAsked) {
    if (!wait || millis() - t0 > 600) return false;
    delay(1);
  }
  xSemaphoreTake(recMtx, portMAX_DELAY);
  a = recAns;
  xSemaphoreGive(recMtx);
  return true;
}

static SPIClass sdSPI(VSPI);
static bool sdUp() {
  sdSPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  for (uint32_t hz : {20000000u, 4000000u}) {
    if (SD.begin(SD_CS, sdSPI, hz, "/sd", 2) && SD.cardType() != CARD_NONE) return true;
    SD.end();
  }
  return false;
}

void setup() {
  Serial.begin(115200);
  Serial.println(KL_MARKER);
  mtx = xSemaphoreCreateRecursiveMutex();
  recMtx = xSemaphoreCreateMutex();
  pinMode(PIN_BOOT, INPUT_PULLUP);
  for (int p : {PIN_LED_R, PIN_LED_G, PIN_LED_B}) pinMode(p, OUTPUT), digitalWrite(p, HIGH);  // LED'ler sönük
  pinMode(PIN_SPK, OUTPUT), digitalWrite(PIN_SPK, LOW);

  // Araçlar'ın bıraktığı "Klavye'ye geç" isteği silinir (os/session.h ssTakeOnce)
  prefs.begin("oturum", false);
  if (prefs.getUChar("gec", 0xFF) != 0xFF) prefs.putUChar("gec", 0xFF);
  prefs.end();

  // Araçlar'ın ayarları: ekran rengi, parlaklık, tema, dokunmatik ayarı
  prefs.begin("cs", true);
  cfg.invert = prefs.getBool("inv2", DEFAULT_INVERT);
  cfg.calibrated = prefs.getBool("cal", false);
  cfg.swapXY = prefs.getBool("cswap", false);
  cfg.x1 = prefs.getInt("cx1", cfg.x1);
  cfg.x2 = prefs.getInt("cx2", cfg.x2);
  cfg.y1 = prefs.getInt("cy1", cfg.y1);
  cfg.y2 = prefs.getInt("cy2", cfg.y2);
  touchLoadCal(prefs);
  cfg.bright = constrain(prefs.getInt("bri", 255), 60, 255);
  cfg.theme = prefs.getUChar("theme", 0);
  prefs.end();

  tft.init();
  tft.setRotation(1);
  tft.invertDisplay(panelInvert(cfg.invert));
  tft.setSwapBytes(true);
  themeApply(cfg.theme);
  packOpen();
  sprInit();
  fillBg(0, 0, SCR_W, SCR_H);
  ledcSetup(0, 5000, 8);
  ledcAttachPin(PIN_BL, 0);
  ledcWrite(0, cfg.bright);
  tsBegin();
  text("Klavye açılıyor…", 160, 120, F_MD, C_TEXT2, C_BG, MC_DATUM);

  sdOk = sdUp();
  kvLoadSet();
  kvOwnLoad();
  kvSaved = kvOwnAppend;
  kvSetChanged = kvSaveSet;
  xTaskCreatePinnedToCore(recLoop, "tanima", 5120, nullptr, 1, &recTask, 0);
  kvAsk = recAsk, kvGet = recGet, kvOut = kvBleOut;
  kvBleBegin();
  kvUiBegin();
  Serial.printf("klavye: açıldı, SD %d, örnek %d, boş bellek %u\n", (int)sdOk, kvOwnN, (unsigned)ESP.getFreeHeap());
}

void loop() {
  static bool down = false, dim = false, skip = false;
  static int x = 0, y = 0;
  static uint32_t seenAt = 0, bootDownAt = 0, logAt = 0, useAt = 0;
  uint32_t now = millis();
  // Dokunma: basınç bir an düşünce çizgi kopmasın (28 ms beklenir)
  int tx, ty;
  if (getTouch(tx, ty)) {
    x = tx, y = ty, seenAt = now, useAt = now;
    if (!down) {
      down = true;
      if (dim) dim = false, skip = true, ledcWrite(0, cfg.bright);  // ilk dokunuş yalnız ekranı açar
    }
  } else if (down && now - seenAt > 28) down = false;
  if (!down) skip = false;
  if (!dim && now - useAt > 180000) dim = true, ledcWrite(0, 10);  // 3 dk yazılmadı: ekran kısılır
  kvUi(down && !skip, x, y, now);
  kvBleTick(now);
  // BOOT tuşu 2 sn: Araçlar'a dön (dokunmatik ayarsızsa da çıkılabilsin)
  if (digitalRead(PIN_BOOT) == LOW) {
    if (!bootDownAt) bootDownAt = now;
    if (now - bootDownAt > 2000) kvExit();
  } else {
    bootDownAt = 0;
  }
  if (now - logAt > 10000) {
    logAt = now;
    Serial.printf("klavye: bağlı %d, tanıma %u ms, boş bellek %u, en az %u\n", (int)kvLinked(), (unsigned)recMs, (unsigned)ESP.getFreeHeap(),
                  (unsigned)ESP.getMinFreeHeap());
  }
  delay(1);
}
