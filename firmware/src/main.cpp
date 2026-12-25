// DAXEN VANE — ESP32 Cheap Yellow Display (ESP32-2432S028R) işletim yazılımı
//
// Araçlar oturumu (docs/oturumlar.md): ana ekran (saat, hava, kahraman, YKS kartı) ve uygulamalar (YKS, Notlar,
// Dosyalar, Ayarlar, Hesap makinesi, Saat, Hava durumu, Piyasa, Yapılacaklar, Oyunlar, Fotoğraflar,
// Okuyucu, Çizim, Bilgi kartları, Işık ölçer, Dosya aktarımı, Ağ, Terminal, Görevler, Lua).
// Bluetooth kullanılmaz (kulaklık müzik oturumunda): denetleyicinin belleği açılışta yığına katılır.
// Yazılım tek çeviri birimidir. Bu dosya açılışı ve çekirdeğin servislerini içerir; geri kalanı
// sırayla eklenir:
//   daxen.h   arayüz: core/ (ortak durum, yardımcılar), ui/ (tasarım sistemi), os/ (çekirdek, kabuk),
//             apps/ (uygulamalar)
//   sys/      sistem katmanı: kalıcı ayarlar, SD kart, ağ ve Firebase (docs/firebase.md), web sunucusu,
//             ışıklar, sistem hizmetleri, oturumlar
// Zamanlama os/kernel.h'tedir: 1 kHz zamanlayıcı kesmesi, servisler ve süreçler (Görevler uygulaması).

#include <Arduino.h>
#include <SPI.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <TFT_eSPI.h>
#include <SD.h>
#include <Wire.h>  // DS3231 pilli saat (sys/rtc.h); kitaplık bulucu için burada da
#include <Update.h>
#include <esp_ota_ops.h>
#include <esp_task_wdt.h>
#include <esp_wifi.h>
#include <WebServer.h>
#include <lwip/sockets.h>
#include <sys/time.h>
#include <time.h>
#include <vector>
#include <memory>
#include <algorithm>

#include "config.h"
#include "lua.hpp"  // lib/lua (PlatformIO kitaplık bulucu için burada da)
#include "daxen.h"
#include "core/touch.h"

#define STR_(x) #x
#define STR(x) STR_(x)
// SD karttan güncellemede dosyanın hangi sürüm olduğunu anlamak için yazılıma gömülen işaret.
static const char FW_MARKER[] = "CSFW:" FW_VARIANT ":" STR(FW_BUILD) ";";

// --- Sistem katmanı (sırası önemlidir) ---
#include "sys/libtrim.h"  // kullanılmayan kütüphane parçalarının yerine küçük karşılıklar
#include "sys/store.h"
#include "sys/backup.h"
#include "sys/recovery.h"
#include "sys/sdlog.h"
#include "sys/diag.h"
#include "sys/rtc.h"  // elle saat ayarı, saatin kaynağı, DS3231 pilli saat
#include "sys/ota_roots.h"
#include "sys/google_roots.h"
#include "sys/assets.h"  // varlık paketini indirme
#include "sys/market.h"  // piyasa verisi (Wi-Fi'den)
#include "sys/local.h"   // ağsız ortak işler (iki oturumda da)
#include "sys/net.h"
#include "sys/sdupdate.h"
#include "sys/events.h"
#include "os/calibrate.h"  // dokunmatik ayarı (9 nokta, doğrulama)
#include "sys/web.h"
#include "sys/netdiag.h"
#include "sys/power.h"
#include "sys/sentry.h"  // Oda Nöbetçisi: CSI, ping, ışık (power.h'den sonra: ekran parlaklığını okur)
#include "sys/radar.h"   // Ağ Radarı: ARP taraması, ad sorguları
#include "sys/nodes.h"   // ek ESP32 düğümleri ve Bluetooth listesi
#include "sys/hunt.h"    // tilki avı: dönerek yön bulma, sıcak-soğuk
#include "sys/vanelink.h"  // DAXEN Gözcü telefon bağlantısı ve ev haritası
#include "sys/services.h"
#include "sys/satoshi.h"  // Satoshi: Bitcoin solo kazısı (stratum, kazı görevleri)
#include "sys/session.h"  // oturumlar: Müzik oturumunun yazılımını hazırlar ve açar
#include "sys/fetch.h"    // yazılım indirme: kaldığı yerden süren, tekrar deneyen; telefondan yükleme

// ============================================================================
// Başlangıç ve döngü
// ============================================================================
// Güncellemeden sonra yeni yazılım hemen "sağlam" sayılmaz: 45 sn sorunsuz çalışınca işaretlenir.
// Daha önce çökerse ESP32 açılışta bir önceki sürüme döner (kart USB'siz kurtulur).
extern "C" bool verifyRollbackLater() { return true; }

// Ağ görevi açılışta erkenden kurulur ve açılıştaki şifreli işleri (güncelleme denetimi, varlık paketi)
// o yapar; kurulum bitmesini bekler, sonra ağ görevi asıl döngüsüne geçer.
//  - fw-v76'da bu işler çekirdek görevinin 8 KB yığınında açılıyordu: 608 B boş kalmıştı.
//  - fw-v78 ölçümü (ayrı görevde): güncelleme denetimi 6400 B yığın kullandı; ağ görevinin kendi işleri
//    şifreli bağlantı olmadan ~3 KB. 16 KB → 12 KB: ~5 KB pay kalır, 4 KB bellek açılır. Geçici ayrı görev
//    de yok (açılışta 12 KB'lık delik bırakıp belleği parçalıyordu).
static const uint32_t NET_STACK = 12288;
static void (*volatile netBootJob)() = nullptr;
static volatile bool netGo = false;
static void netTaskEntry(void* a) {
  while (!netGo) {
    if (void (*f)() = netBootJob) {
      f();
      netBootJob = nullptr;
    }
    vTaskDelay(pdMS_TO_TICKS(5));
  }
  netTask(a);
}
static void netBootRun(void (*fn)(), const char* what) {
  netBootJob = fn;
  while (netBootJob) delay(10);
  sysLog("bellek", String(what) + ": ağ görevinde yığının " +
                       String(NET_STACK - uxTaskGetStackHighWaterMark(xTaskGetHandle("net"))) + " B'ı kullanıldı (" +
                       String(NET_STACK / 1024) + " KB)");
}

// Açılışta güncelleme denetimi (bulut akışı açılmadan): bellek bol, şifreli bağlantı rahat açılır.
static void bootOtaCheck() {
  bool manual;
  {
    Lock l;
    prefs.begin("cs", false);
    manual = prefs.getBool("otaman", false);
    if (manual) prefs.remove("otaman");
    prefs.end();
  }
  if (FW_BUILD == 0) return;
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < (manual ? 15000UL : 8000UL)) delay(100);
  if (WiFi.status() != WL_CONNECTED) {
    if (manual) setOtaMsg("Wi-Fi yok, güncelleme denetlenemedi");
    return;
  }
  uiSplash("Güncelleme denetleniyor…");
  netPhase = "güncelleme";
  checkOta(manual);
  netPhase = "boşta";
  otaProgress = -1;
}

static void diagBoot() {
  esp_reset_reason_t r = esp_reset_reason();
  const char* t;
  switch (r) {
    case ESP_RST_POWERON: t = "güç verildi"; break;
    case ESP_RST_EXT: t = "RST tuşu"; break;
    case ESP_RST_SW: t = "yazılım (güncelleme)"; break;
    case ESP_RST_PANIC: t = "çökme"; break;
    case ESP_RST_INT_WDT: t = "kesme bekçisi"; break;
    case ESP_RST_TASK_WDT: t = "görev bekçisi"; break;
    case ESP_RST_WDT: t = "bekçi"; break;
    case ESP_RST_BROWNOUT: t = "voltaj düştü"; break;
    case ESP_RST_DEEPSLEEP: t = "uyku"; break;
    default: t = "bilinmiyor"; break;
  }
  bootReason = String("Son açılış: ") + t;
  if (rtcMagic == 0xCA7D1A60 && r != ESP_RST_POWERON) {
    uint32_t m = rtcUpSec / 60;
    bootReason += " · önceki " + (m >= 60 ? String(String(m / 60) + " sa ") : String("")) + String(m % 60) + " dk, en az " +
                  String(rtcMinHeap / 1024) + " KB";
  }
  rtcMagic = 0xCA7D1A60;
  rtcUpSec = 0;
  rtcMinHeap = ESP.getFreeHeap();
}

// Kurulum portalıyla (eski sürümler) kaydedilmiş ağ kayıtlı ağlar listesine alınır.
static void wifiImportStored() {
  wifi_config_t conf;
  if (esp_wifi_get_config(WIFI_IF_STA, &conf) != ESP_OK || !conf.sta.ssid[0]) return;
  String s = String((const char*)conf.sta.ssid), p = String((const char*)conf.sta.password);
  bool have = false;
  {
    Lock l;
    for (auto& k : wifiKnown)
      if (k.ssid == s) have = true;
  }
  if (!have) wifiRemember(s, p);
}

static void svcTouch();
static void svcData();
static void svcClock();
static void svcLight();

void setup() {
  diagBoot();
  // Görev bekçisi 5 sn → 30 sn. GitHub'ın sertifika zinciri ECC (Sectigo E36 → E46 → USERTrust ECC,
  // P-384): ağ görevi (çekirdek 0, öncelik 1) şifreli bağlantıyı kurarken imzaları ~4-6 sn hiç beklemeden
  // doğruluyor, o sırada çekirdek 0'ın boşta görevi çalışamıyor; 5 sn'yi geçince bekçi kartı yeniden
  // başlatıyordu (12.12.2026 günlüğü: güncelleme denetiminde ve indirmede "görev bekçisi", hep aynı PC,
  // görev net; Wi-Fi geç bağlanıp denetim atlandığında hiç çökmedi). Gerçek kilitlenmeyi yine yakalar.
  esp_task_wdt_init(30, true);
  // SPEAK soketindeki yükseltecin girişi boşta kalıp vızıldamasın (ses çıkışı yok). fw-v40 ve
  // öncesi yeniden başlarken bu pini sıfırda kilitliyordu; kilit burada çözülür.
  gpio_hold_dis((gpio_num_t)PIN_SPK);
  pinMode(PIN_SPK, OUTPUT);
  digitalWrite(PIN_SPK, LOW);
  Serial.begin(115200);
  mtx = xSemaphoreCreateRecursiveMutex();
  pinMode(PIN_BOOT, INPUT_PULLUP);

  ledcSetup(1, 5000, 8);
  ledcSetup(2, 5000, 8);
  ledcSetup(3, 5000, 8);
  ledcAttachPin(PIN_LED_R, 1);
  ledcAttachPin(PIN_LED_G, 2);
  ledcAttachPin(PIN_LED_B, 3);
  setLed(0, 0, 0);

  loadConfig();
  {
    Lock l;
    storeMigrate(prefs);  // bir kerelik ayar geçişleri (core/migrate.h)
  }
  wifiKnownLoad();
  themeApply(cfg.theme);

  tft.init();
  tft.setRotation(1);
  tft.invertDisplay(panelInvert(cfg.invert));
  tft.setSwapBytes(true);  // bütün görüntü dizileri sayısal RGB565
  fillBg(0, 0, SCR_W, SCR_H);
  ledcSetup(0, 5000, 8);
  ledcAttachPin(PIN_BL, 0);
  sysSetBacklight(cfg.bright);

  tsBegin();

  sprInit();  // 4 bit paletli ara bellek (ui/theme.h)

  Serial.println(FW_MARKER);
  sdOk = sdBegin();
  packOpen();  // yazı tipleri ve logo SD'deki varlık paketinden (ui/font.h)
  uiSplash(sdOk ? "SD kart denetleniyor…" : "SD kart yok");
  diagStart();  // günlük (RAM + SD), önceki çökmenin özeti
  rtcBoot();    // elektrik kesildiyse saat pilli saatten (takılıysa); Müzik'e geçiş saat bekler
  if (sdOk) {
    sdTryUpdate();
    queueMigrate();
  }
  // Son alınan plan internet beklemeden gösterilir.
  String cached = loadCachedView();
  if (cached.length()) {
    JsonDocument d;
    if (!deserializeJson(d, cached)) {
      Lock l;
      parseView(d.as<JsonVariantConst>(), view);
    }
  }
  sentLoad();
  rebuildLocalEvents();
  pruneLocalEvents();
  timerRestore();

  // Açılışta 2 sn içinde BOOT: kısa bas → dokunmatik ayarı; 3 sn basılı tut → kurtarma kipi
  // (sys/recovery.h). Art arda 3 çökmeden sonra kurtarma kipi kendiliğinden açılır.
  bool calib = !cfg.calibrated, recovery = rcCountCrash();
  String why = recovery ? "Art arda 3 çökme" : "BOOT basılı tutuldu";
  if (!recovery) {
    uiSplash("BOOT: bas → dokunmatik ayarı · 3 sn tut → kurtarma");
    uint32_t t0 = millis();
    while (millis() - t0 < 2000) {
      if (digitalRead(PIN_BOOT) == LOW) {
        uint32_t d0 = millis();
        while (digitalRead(PIN_BOOT) == LOW && millis() - d0 < 3000) delay(10);
        if (millis() - d0 >= 3000) recovery = true;
        else calib = true;
        break;
      }
      delay(10);
    }
  }
  if (recovery) {
    while (digitalRead(PIN_BOOT) == LOW) delay(10);
    rcRun(why);
    calib = calib || !cfg.calibrated;
  }
  if (calib) runCalibration();

  wifiOff = wifiOffLoad();
  uiSplash(wifiOff ? "Wi-Fi kapalı" : "Wi-Fi'ye bağlanıyor…");
  WiFi.mode(WIFI_STA);
  // Anteni paylaşan Bluetooth yok: Wi-Fi uyku kipine girmez (gecikme ve indirme hızı için; kart
  // prizde ya da powerbankta çalışıyor)
  WiFi.setSleep(false);
  wifiImportStored();
  bool haveWifi;
  {
    Lock l;
    haveWifi = !wifiKnown.empty();
  }
  if (rcSafe) haveWifi = false;  // güvenli başlatma: bu açılışta Wi-Fi yok
  // Wi-Fi kapalı (Ayarlar → Wi-Fi): sürücü bir kez kurulur (TCP/IP yığını hazır olsun), sonra durdurulur;
  // belleği bırakılır. Ağ görevi boşta bekler (sys/net.h), saat ve güncelleme denetimi de olmaz.
  if (wifiOff) {
    haveWifi = false;
    uint32_t before = ESP.getFreeHeap();
    WiFi.mode(WIFI_OFF);
    sysLog("wifi", "Wi-Fi kapalı: " + String(((int32_t)ESP.getFreeHeap() - (int32_t)before) / 1024) + " KB geri alındı");
  }
  // Oturum (docs/oturumlar.md, sys/session.h): Müzik seçildiyse yazılımı yuvada ya da SD'de hazırsa oraya
  // geçilir (saat bilinmiyorsa önce Wi-Fi'den saat alınır); değilse Araçlar açılınca iner (ssPrepKind).
  // Kurtarma kipinden sonra sorulmaz.
  if (!recovery) {
    ssBoot(haveWifi);
    uiSplashDrawn = false;
    uiSplash("Wi-Fi'ye bağlanıyor…");
  }
  if (haveWifi) {
    WiFi.begin();  // son bağlanılan ağ; olmazsa ağ görevi kayıtlı ağlardan görüneni seçer
  }
  configTzTime("<+03>-3", "pool.ntp.org", "time.google.com", "time.cloudflare.com");
  TaskHandle_t netH = nullptr;
  xTaskCreatePinnedToCore(netTaskEntry, "net", NET_STACK, nullptr, 1, &netH, 0);
  ssWaitClockThenLaunch();  // müzik istendi, saat bilinmiyordu: Wi-Fi'den saat, sonra müzik (dönmez)
  if (haveWifi) netBootRun(bootOtaCheck, "güncelleme denetimi");
  // Oturum yazılımı kartta yoksa Araçlar açılınca iner (sys/fetch.h, apps/prep.h). Çalışırken belleği yetmediyse
  // ("hzr") açılışta, bellek boşken indirilir.
  uint8_t bootFetch = ssGet("hzr", 0);
  if (bootFetch) {
    ssPut("hzr", 0);
    ssKind = bootFetch;
    if (haveWifi) netBootRun(ftBootFetchJob, "oturum indirme");
    if (ftJ.stage == FT_READY) ssBootSlot(esp_ota_get_next_update_partition(nullptr));
    ssPrepKind = ssKind;
    uiSplashDrawn = false;
    uiSplash("Araçlar açılıyor…");
  }
  if (haveWifi && !rcSafe && !packOk && sdOk) netBootRun(assetsBoot, "varlık paketi");  // eksikse (sys/assets.h)
  // Bluetooth yok: Arduino denetleyicinin bölgesini açılışta yığına katar (btInUse() false)
  bootDoneMs = millis();
  sysLog("bellek", "açılış bitti (" + String(bootDoneMs / 100 / 10.0f, 1) + " sn): " + String(ESP.getFreeHeap() / 1024) +
                       " KB boş, en büyük blok " + String(ESP.getMaxAllocHeap() / 1024) + " KB");
  netGo = true;  // ağ görevi asıl döngüsüne geçer
  satBoot();     // Satoshi: ayarlar; "açılışta başlat" açıksa kazı
  lastInteract = millis();
  noticeBootCheck();  // yeni sürüm kurulduysa bildirim (os/notify.h)
  homeShow();
  if (cfg.lockOn && authHasPin()) lockActive = true;  // ekran kilidi: açılışta kilitli
  if (ssErr.length()) alertBox(ssKN() + " oturumu açılamadı", ssErr + ". Araçlar oturumu açıldı.");
  else if (ssPrepKind >= 0) prepOpen(ssPrepKind);  // istenen oturum kartta yok: indirilir, sonra açılır
  else if (diagLastCrash.length()) crashShow();  // önceki açılış çöktü: özet ve QR kod (os/tour.h)
  else if (!cfg.tourDone) tourStart();            // ilk kurulum: tanıtım turu (Wi-Fi adımı içinde)
  else if (!haveWifi && !wifiOff) settingsOpenPage(SP_WIFI);

  // Çekirdek: zamanlayıcı kesmesi ve servisler (kayıt sırası öncelik sırasıdır)
  kernelBegin();
  kService("dokunma", 10, svcTouch);
  kService("kabuk", 16, shellTick);
  kService("veri", 50, svcData);
  kService("saat", 200, svcClock);
  kService("ışık", 50, svcLight);
  kService("nöbetçi", 40, nbSvc);
  kService("radar", 50, agSvcAll);  // Radar + düğümler + yön bulma (sys/hunt.h)
  kService("gözcü", 50, vlSvc);
  kAdopt("ağ", netH, 1, 0, NET_STACK, "çoğunlukla ağı bekler");
  diagAdoptSystemTasks();  // Wi-Fi ve TCP/IP görevleri Görevler'de görünsün (sys/diag.h)
}

// ============================================================================
// Çekirdek servisleri (os/kernel.h zamanlar)
// ============================================================================
static void svcTouch() {  // 10 ms: BOOT tuşu ve dokunmatik
  handleBoot();
  int tx = 0, ty = 0;
  bool t = getTouch(tx, ty);
  shellTouch(t, tx, ty);
}

static void svcData() {  // 50 ms: buluttan gelen kronometre, plan ve el hareketleri
  applyRemoteTimer();
  applyRemoteGestures();
  if (dataDirty) {
    dataDirty = false;
    uiDataChanged();
  }
}

static void svcClock() {  // 200 ms: dakika işleri, Pomodoro, bakım, tanı
  static int lastMinute = -1;
  static uint32_t lastSec = 0;
  static String lastDay;
  static uint32_t lastDiag = 0;
  static bool markedValid = false;

  if (millis() - lastDiag > 5000) {
    lastDiag = millis();
    rtcUpSec = millis() / 1000;
    rtcMinHeap = ESP.getMinFreeHeap();
    diagStackTick();  // yığını azalan görev günlüğe (sys/diag.h)
  }
  diagTick();
  rtcTick();         // internetten gelen saat pilli saate (sys/rtc.h)
  termSerialPoll();  // USB seri porttan terminal komutları (apps/terminal.h)
  ndPoll();          // ağ aracı: bekleyen işi başlat, biteni kapat (sys/netdiag.h)
  webIdleTick();     // 10 dk kullanılmayan web sunucusu kapatılır (sys/web.h)
  if (!markedValid && millis() > 45000) {
    markedValid = true;
    rcHealthy();
    esp_ota_mark_app_valid_cancel_rollback();
    sysLog("güncelleme", "45 sn sorunsuz: yazılım sağlam işaretlendi");
  }

  struct tm tmv;
  int minute = localNow(tmv) ? tmv.tm_hour * 60 + tmv.tm_min : -1;
  String day = todayStr();
  if (day != lastDay) {
    lastDay = day;
    dataDirty = true;
  }
  if (minute != lastMinute) {
    lastMinute = minute;
    // Gece bakımı: 04:00–04:30 arası, 20 saatten uzun açıksa ve kimse kullanmıyorsa yeniden başlar.
    // Açılışta güncelleme denetlenir, bellek de tazelenir. Kronometre ve kayıtlar korunur.
    if (minute >= 240 && minute < 270 && millis() > 20UL * 3600UL * 1000UL && !swRunning && swElapsedMs() == 0 &&
        millis() - lastInteract > 10UL * 60UL * 1000UL && !kbm.active) {
      esp_ota_mark_app_valid_cancel_rollback();
      sysLog("açılış", "gece bakımı: yeniden başlatılıyor");
      ESP.restart();
    }
    // Yaklaşan oturum (2 dk içinde) LED ile haber verilir.
    upcomingSoon = false;
    int studied;
    View v;
    std::vector<Item> items = displayItems(studied, v);
    if (planIsToday(v) && minute >= 0 && !swRunning) {
      for (auto& it : items) {
        int s = toMin(it.saat);
        if (it.durum != "tamam" && s - minute >= 0 && s - minute <= 2) upcomingSoon = true;
      }
    }
  }
  uint32_t sec = swElapsedMs() / 1000;
  if (sec != lastSec) {
    lastSec = sec;
    if (swRunning && cfg.pomodoro) {
      if (sec >= (uint32_t)(pomoCount + 1) * POMODORO_WORK_SEC) {
        pomoCount++;
        heroPomoDone();  // ana ekrana küçük bir nesne
        pomoBreak = true;
        pomoBreakUntil = millis() + 5UL * 60UL * 1000UL;
        uiToast("Mola zamanı: 5 dakika ara ver");
        sysBeep(2);
      }
    }
    if (pomoBreak && (int32_t)(millis() - pomoBreakUntil) > 0) pomoBreak = false;
  }
}

static void svcLight() {  // 50 ms: RGB ışık ve ekran parlaklığı
  updateLeds();
  updateBacklight();
}

void loop() {
  if (otaProgress >= 0) {  // SD'den güncelleme sürerken yalnızca ilerleme
    uiOtaProgress();
    updateLeds();
    delay(50);
    return;
  }
  kernelLoop();
}
