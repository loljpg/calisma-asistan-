// DAXEN VANE · Müzik oturumu (docs/oturumlar.md)
//
// Araçlar yazılımından (main.cpp) ayrı bir yazılım: boştaki güncelleme yuvasına yazılır, oturum seçiminde
// "Müzik" seçilince kart buradan açılır (sys/session.h). Burada Wi-Fi ve telefon bağlantısı yoktur:
// Bluetooth (klasik, A2DP) kulaklığa, bellek çalara ayrılır. Arayüz Araçlar'la aynı koddur (daxen.h,
// DX_MUSIC ile Wi-Fi'li uygulamalar çıkarılmış); ayarlar, notlar, kronometre ve SD kart ortaktır.
// Bu yazılım kendini hiç "sağlam" işaretlemez: çökerse ya da elektrik kesilirse kart Araçlar'a döner,
// oradan (seçim ekranı) yeniden buraya gelinir.

#include <Arduino.h>
#include <SPI.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <TFT_eSPI.h>
#include <SD.h>
#include <Wire.h>  // DS3231 pilli saat (sys/rtc.h); kitaplık bulucu için burada da
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <sys/time.h>
#include <time.h>
#include <vector>
#include <memory>
#include <algorithm>

#include "../config.h"
#include "../daxen.h"
#include "../core/touch.h"

#define STR_(x) #x
#define STR(x) STR_(x)
// Araçlar, SD'deki ve indirdiği dosyanın bu yazılım olduğunu ve sürümünü bu işaretten anlar.
static const char MU_MARKER[] = "DXMU:" FW_VARIANT ":" STR(FW_BUILD) ";";

// --- Sistem katmanı: Araçlar'la ortak dosyalar (ağsız olanlar) ---
#include "../sys/store.h"
#include "../sys/backup.h"
#include "../sys/sdlog.h"
#include "../sys/diag.h"
#include "../sys/rtc.h"  // elle saat ayarı, DS3231 pilli saat (internet yok: saat buradan ya da elle)
#include "../sys/local.h"
#include "../sys/events.h"
#include "../os/calibrate.h"
#include "../sys/power.h"
#include "../sys/services.h"
#include "msys.h"  // ağ, telefon, web sunucusu yok: yerlerine geçenler

extern "C" bool verifyRollbackLater() { return true; }  // hiç "sağlam" işaretlenmez (yukarıda)

// Araçlar'a dön: bir kerelik istek yazılır (Araçlar sormadan açılır), açılış yuvası Araçlar'ınki yapılır.
static void ssSwitchTo(uint8_t s) {
  if (s != SS_TOOLS && s != SS_AKIS) return;  // telefondan müzik Araçlar üzerinden açılır: istek ona bırakılır
  plWant = false;
  plSave();
  wkSave();
  plGuardOk();  // düzgün çıkış (açılış koruması sayacı sıfırlanır)
  ssSetOnce(s);
  sysLog("oturum", String(SS_NAME[s]) + " oturumuna geçiliyor");
  uiSplashDrawn = false;
  uiSplash(String(SS_NAME[s]) + " oturumu açılıyor…");
  const esp_partition_t* other = esp_ota_get_next_update_partition(nullptr);
  if (other) esp_ota_set_boot_partition(other);
  delay(300);
  ESP.restart();
}
static String ssKindInfo(uint8_t s) { return s == SS_AKIS ? String("Araçlar üzerinden açılır, yarım dakika sürer") : "Yazılımı kartta · fw-" + String(FW_BUILD); }

static void diagBoot() {
  esp_reset_reason_t r = esp_reset_reason();
  bootReason = String("Son açılış: ") + (r == ESP_RST_SW ? "oturum geçişi" : r == ESP_RST_POWERON ? "güç verildi" : "diğer");
  rtcMagic = 0xCA7D1A60;
  rtcUpSec = 0;
  rtcMinHeap = ESP.getFreeHeap();
}

static void svcTouch() {  // 10 ms: BOOT tuşu ve dokunmatik
  handleBoot();
  int tx = 0, ty = 0;
  bool t = getTouch(tx, ty);
  shellTouch(t, tx, ty);
}

static void svcMusic() {  // 20 ms: kulaklık tuşları, şarkı bitişi, kaldığın yer
  plTick();
}

static void svcClock() {  // 200 ms: dakika işleri, Pomodoro, tanı
  static int lastMinute = -1;
  static uint32_t lastSec = 0, lastDiag = 0;
  static String lastDay;
  if (millis() - lastDiag > 5000) {
    lastDiag = millis();
    rtcUpSec = millis() / 1000;
    rtcMinHeap = ESP.getMinFreeHeap();
    diagStackTick();
  }
  diagTick();
  rtcTick();
  struct tm tmv;
  int minute = localNow(tmv) ? tmv.tm_hour * 60 + tmv.tm_min : -1;
  String day = todayStr();
  if (day != lastDay) {
    lastDay = day;
    dataDirty = true;
  }
  if (minute != lastMinute) lastMinute = minute;
  uint32_t sec = swElapsedMs() / 1000;
  if (sec != lastSec) {
    lastSec = sec;
    if (swRunning && cfg.pomodoro && sec >= (uint32_t)(pomoCount + 1) * POMODORO_WORK_SEC) {
      pomoCount++;
      pomoBreak = true;
      pomoBreakUntil = millis() + 5UL * 60UL * 1000UL;
      uiToast("Mola zamanı: 5 dakika ara ver");
      sysBeep(2);
    }
    if (pomoBreak && (int32_t)(millis() - pomoBreakUntil) > 0) {
      pomoBreak = false;
      if (swRunning && !pmOn) uiToast("Mola bitti: çalışmaya devam");  // pomodoro müziği açıksa o söyler
    }
  }
  applyRemoteTimer();  // açılışta SD'den geri yüklenen kronometre
  if (dataDirty) {
    dataDirty = false;
    uiDataChanged();
  }
}

static void svcLight() {  // 50 ms: RGB ışık ve ekran parlaklığı
  updateLeds();
  updateBacklight();
}

void setup() {
  diagBoot();
  gpio_hold_dis((gpio_num_t)PIN_SPK);  // SPEAK soketi sessiz (ses kulaklıktan)
  pinMode(PIN_SPK, OUTPUT);
  digitalWrite(PIN_SPK, LOW);
  Serial.begin(115200);
  Serial.println(MU_MARKER);
  mtx = xSemaphoreCreateRecursiveMutex();
  pinMode(PIN_BOOT, INPUT_PULLUP);
  ledcSetup(1, 5000, 8);
  ledcSetup(2, 5000, 8);
  ledcSetup(3, 5000, 8);
  ledcAttachPin(PIN_LED_R, 1);
  ledcAttachPin(PIN_LED_G, 2);
  ledcAttachPin(PIN_LED_B, 3);
  setLed(0, 0, 0);

  loadConfig();  // Araçlar'la ortak ayarlar (tema, parlaklık, dokunmatik ayarı, PIN)
  themeApply(cfg.theme);
  setenv("TZ", "<+03>-3", 1);  // saat Araçlar'dan sürer (yeniden başlatmada korunur)
  tzset();

  tft.init();
  tft.setRotation(1);
  tft.invertDisplay(panelInvert(cfg.invert));
  tft.setSwapBytes(true);
  fillBg(0, 0, SCR_W, SCR_H);
  ledcSetup(0, 5000, 8);
  ledcAttachPin(PIN_BL, 0);
  sysSetBacklight(cfg.bright);
  tsBegin();
  tft.initDMA();  // sahne DMA ile çizilir (music/stage.h); betimleyicileri Bluetooth'tan önce ayrılır
  svSinInit();

  sdOk = sdBegin();
  packOpen();  // yazı tipleri ve logo SD'deki varlık paketinden
  uiSplash(sdOk ? "Müzik oturumu" : "SD kart yok");
  diagStart();
  rtcBoot();
  sysLog("oturum", "Müzik oturumu açıldı · fw-" + String(FW_BUILD));

  // Araçlar buraya geçerken sormadan açılması için istek bırakır. İstek yoksa (kart doğrudan buradan
  // başladı) açılışta sorulur; Araçlar seçilirse oraya geçilir.
  if (cfg.calibrated) {
    uint8_t s = ssBootPick(SS_MUSIC);
    if (s != SS_MUSIC) ssSwitchTo(s);
  }
  // Sıra bellek için önemli (music/player.h): önce geçici işler (YKS planı, şarkı taraması) yapılıp
  // bırakılır, sonra Bluetooth en çok boş bellekle başlar; çaların belleği ilk çalışta ayrılır.
  plGuardBegin();  // art arda yarıda kalan açılışlardan sonra güvenli açılış
  String cached = loadCachedView();  // YKS planı: son alınan (Araçlar buluttan alır)
  if (cached.length()) {
    JsonDocument d;
    if (!deserializeJson(d, cached)) {
      Lock l;
      parseView(d.as<JsonVariantConst>(), view);
    }
  }
  cached = String();
  sentLoad();
  rebuildLocalEvents();
  pruneLocalEvents();
  timerRestore();

  uiSplashDrawn = false;
  uiSplash("Şarkılar okunuyor…");
  plLoadPrefs();
  mixLoad();
  pmLoad();
  wkLoad();
  plScan(plLast);
  uiSplash("Kulaklık başlatılıyor…");
  plBtStart();
  plRestore();  // kaldığın şarkı: yalnızca bilgisi

  lastInteract = millis();
  noticeBootCheck();
  musicEnter();  // en son açık sekme: ana ekran ya da Sahne
  bootDoneMs = millis();
  sysLog("bellek", "açılış bitti (" + String(bootDoneMs / 100 / 10.0f, 1) + " sn): " + String(sysHeapFree() / 1024) + " KB boş");
  if (cfg.lockOn && authHasPin()) lockActive = true;

  kernelBegin();
  kService("dokunma", 10, svcTouch);
  kService("kabuk", 16, shellTick);
  kService("müzik", 20, svcMusic);
  kService("saat", 200, svcClock);
  kService("ışık", 50, svcLight);
  diagAdoptSystemTasks();
}

void loop() { kernelLoop(); }
