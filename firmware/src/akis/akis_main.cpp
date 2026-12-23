// DAXEN VANE · Telefondan müzik oturumu (docs/akis.md)
//
// Dördüncü yazılım: Araçlar (main.cpp) ve müzik oturumu gibi boştaki güncelleme yuvasına yazılıp açılır
// (sys/session.h, SS_AKIS). Telefondaki yardımcı uygulama (muzik-kopru) sesi aynı Wi-Fi'den buraya yollar, kart
// Bluetooth kulaklığa aktarır. Wi-Fi ile klasik Bluetooth birlikte ancak başka her şey dışarıda kalınca sığar:
// SD kart, MP3 çözücü, uygulamalar yoktur; yazı tipleri flaşın içindedir (fontpack.h).
// Bu yazılım kendini hiç "sağlam" işaretlemez: çökerse ya da elektrik kesilirse kart Araçlar'a döner.
#include <Arduino.h>
#include <Preferences.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <esp_sntp.h>
#include <functional>
#include <vector>
#include <algorithm>

#include "../config.h"
#include "../core/types.h"
static Config cfg;
static Preferences prefs;
static SemaphoreHandle_t mtx;
struct Lock {
  Lock() { xSemaphoreTakeRecursive(mtx, portMAX_DELAY); }
  ~Lock() { xSemaphoreGiveRecursive(mtx); }
};
#include "../core/touch.h"
#include "../core/util.h"
#include "../ui/theme.h"
#include "../ui/icons.h"
#include "../ui/widgets.h"
#include "../ui/keyboard.h"
#include "../music/stage.h"
#include "ui.h"
#include "net.h"

#define STR_(x) #x
#define STR(x) STR_(x)
static const char AK_MARKER[] = "DXAK:" FW_VARIANT ":" STR(FW_BUILD) ";";  // Araçlar dosyayı bundan tanır

extern "C" bool verifyRollbackLater() { return true; }  // hiç "sağlam" işaretlenmez (yukarıda)

static char akLogBuf[6][56];  // son olaylar (Tanı ekranı)
static uint8_t akLogN = 0;
static void akLog(const char* fmt, ...) {
  char b[56];
  va_list a;
  va_start(a, fmt);
  vsnprintf(b, sizeof b, fmt, a);
  va_end(a);
  snprintf(akLogBuf[akLogN % 6], sizeof akLogBuf[0], "%u sn: %s", (unsigned)(millis() / 1000), b);
  akLogN++;
  Serial.println(b);
}

static bool akMetaPhone() { return akPhone(); }
static uint32_t akPend = 0;  // çıkıştan önce telefonun durması beklenir
static uint8_t akTo = 0;
static void akReboot(uint8_t to) {  // os/session.h SS_TOOLS 0, SS_MUSIC 1
  akVolSave();
  wkDirty = true;
  wkSave();
  prefs.begin("akis", false);
  prefs.putUChar("bas", 0);
  prefs.end();
  prefs.begin("oturum", false);
  prefs.putUChar("gec", to);  // Müzik'e Araçlar üzerinden gidilir: hazır değilse o indirir
  prefs.end();
  const esp_partition_t* other = esp_ota_get_next_update_partition(nullptr);
  if (other) esp_ota_set_boot_partition(other);
  delay(200);
  ESP.restart();
}
static void akSplash(const char* s) {
  fillBg(0, 0, SCR_W, SCR_H);
  text("Telefondan müzik", 160, 96, F_LG, C_TEXT, C_BG, MC_DATUM);
  text(s, 160, 132, F_SM, C_TEXT2, C_BG, MC_DATUM);
}
static void akLeave(uint8_t to) {
  akTo = to;
  akPend = millis() | 1;
  akPlay(false);
  akSplash(to ? "Müzik oturumu açılıyor…" : "Araçlar açılıyor…");
}

static uint32_t akHeapMin = 0;
static String akDiagLine(int i) {
  char b[96];
  b[0] = 0;
  switch (i) {
    case 0: snprintf(b, sizeof b, "Boş bellek %u KB, en az %u KB, en büyük parça %u KB", (unsigned)(ESP.getFreeHeap() / 1024), (unsigned)(ESP.getMinFreeHeap() / 1024),
                     (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) / 1024)); break;
    case 1: snprintf(b, sizeof b, "Wi-Fi %s, %d dBm, kanal %d, %u kopma", akW.st == 2 ? akW.ssid : "yok", akW.rssi, akW.ch, (unsigned)akW.drops); break;
    case 2: snprintf(b, sizeof b, "Kulaklık %s, %u gecikme (en çok %u ms), %u tıkanma", akConn() ? "bağlı" : "yok", (unsigned)akHic, (unsigned)akHicMax, (unsigned)akStalls); break;
    case 3: {
      int pk = 0, f = akRing.level(&pk);
      snprintf(b, sizeof b, "Ses payı %d/%d paket (%d komut belleğinde), %d ms", pk, akRing.n, akIramSlots, f * 5805 / 1000);
      break;
    }
    case 4: snprintf(b, sizeof b, "Gelen %u, atlanan %u, boşalan %u, bozuk %u", (unsigned)akL.rxAudio, (unsigned)akRing.skipped, (unsigned)akRing.under, (unsigned)akDec.bad); break;
    case 5: snprintf(b, sizeof b, "Çözme en çok %u us, gönderilemeyen %u", (unsigned)akDecUs, (unsigned)akTxFail); break;
    default:
      if (akLogN > i - 6) return akLogBuf[(akLogN - 1 - (i - 6)) % 6];
  }
  return b;
}

// Ses halkası kulaklık bağlanınca ayrılır: bağlantı ~12 KB ister, önce o alsın
static void akRingTick(uint32_t ms) {
  static uint32_t off = 0;
  bool c = akConn();
  if (c) off = 0;
  if (c && !akTake && ms - akConnAt > 1500) {
    // Bluetooth'un ses sırasına 30 KB pay; yer darsa payı kısıp en azını tamamla (sık kesilirse kalite iner)
    static const uint8_t WANT[3] = {14, 8, 5};
    static const uint8_t KEEP[3] = {30, 22, 15};
    for (int k = 0; k < 3; k++)
      if (akRing.n < WANT[k]) akRingGrow(WANT[k], KEEP[k] * 1024u);
    akLog("ses payı %d paket, %u KB boş", akRing.n, (unsigned)(ESP.getFreeHeap() / 1024));
    akTake = akRing.n >= 5;
    if (!akTake) akToast("Bellek yetmedi: ses başlatılamıyor (Seçenekler → Tanı)");
  }
  if (!c && akTake) {  // kulaklık gitti: telefon durur, dönerse sürer
    akTake = false;
    off = ms | 1;
    if (akWant) {
      akPlay(false);
      akAutoAt = ms | 1;
    }
  }
  if (c && akTake && akAutoAt) {
    bool soon = ms - akAutoAt < 600000;
    akAutoAt = 0;
    if (soon) akPlay(true);
  }
}
static void akKeys() {  // kulaklığın tuşları
  uint8_t k = akKey;
  if (!k) return;
  akKey = 0;
  if (k == 0x44 || k == 0x46 || k == 0x45) akPlay(k == 0x44 ? true : k == 0x46 ? false : !akWant);
  else if (k == 0x4B) akSkip(1);
  else if (k == 0x4C) akSkip(-1);
  else if (k == 0x41 || k == 0x42) akVolSet(akVol + (k == 0x41 ? 5 : -5)), svVolA = 1.4f;
}
static void akSecond(uint32_t ms) {  // saniyede bir
  static uint32_t last = 0, songSec = 0;
  static uint16_t song = 0;
  if (ms - last < 1000) return;
  uint32_t dt = last ? std::min<uint32_t>((ms - last) / 1000, 5) : 1;
  last = ms;
  if (akL.keyNew) {
    akL.keyNew = false;
    prefs.begin("akis", false);
    prefs.putUInt("key", akL.key);
    prefs.end();
  }
  static bool ok = false;
  if (!ok && ms > 60000) {  // bir dakika sorunsuz: açılış koruması sıfırlanır
    ok = true;
    prefs.begin("akis", false);
    prefs.putUChar("bas", 0);
    prefs.end();
  }
  if (akW.ch && akConn()) {
    static uint8_t ch = 0;
    if (ch != akW.ch) ch = akW.ch, akApplyAfh(ch);
  }
  uint16_t day = wkToday();
  bool music = akSounding(), work = po.ph == 1 && po.run;
  if (akM.gen != song) song = akM.gen, songSec = 0;
  if (!day || !(music || work)) return;
  WkDay& d = wkSlot(day);
  if (music) {
    d.listen += dt;
    if (songSec < 45 && (songSec += dt) >= 45) d.songs++;
  }
  if (work) d.work += dt;
  wkDirty = true;
  if (ms - wkSavedAt > 180000) wkSave();
}
static void akLight(uint32_t ms) {  // gece kısık; çalarken uzun süre dokunulmazsa kısılır
  static uint32_t at = 0;
  static int cur = -1;
  if (ms - at < 60) return;
  at = ms;
  struct tm t;
  bool night = cfg.nightDim && localNow(t) && (t.tm_hour >= 22 || t.tm_hour < 7);
  int to = ms - akTouchAt < 15000 ? cfg.bright : night ? 24 : cfg.bright;
  if (cur < 0) cur = to;
  cur += constrain(to - cur, -6, 24);
  ledcWrite(0, cur);
}

static void akTouchTick() {
  static bool was = false;
  static int lx = 0, ly = 0;
  static uint32_t upAt = 0;
  int x = 0, y = 0;
  bool d = getTouch(x, y);
  if (d) {
    upAt = 0;
    if (!was) akUiTouch(TE_DOWN, x, y);
    else if (x != lx || y != ly) akUiTouch(TE_MOVE, x, y);
    was = true, lx = x, ly = y;
  } else if (was) {
    if (!upAt) upAt = millis() | 1;  // tek ölçümlük kopmalar bırakma sayılmaz
    if (millis() - upAt < 25) return;
    was = false, upAt = 0;
    akUiTouch(TE_UP, lx, ly);
  }
}

void setup() {
  Serial.begin(115200);
  Serial.println(AK_MARKER);
  mtx = xSemaphoreCreateRecursiveMutex();
  akNetMtx = xSemaphoreCreateMutex();
  akRingMtx = xSemaphoreCreateMutex();
  akBtMtx = xSemaphoreCreateMutex();
  pinMode(PIN_BOOT, INPUT_PULLUP);
  for (int p : {PIN_LED_R, PIN_LED_G, PIN_LED_B}) pinMode(p, OUTPUT), digitalWrite(p, HIGH);
  gpio_hold_dis((gpio_num_t)PIN_SPK);
  pinMode(PIN_SPK, OUTPUT);
  digitalWrite(PIN_SPK, LOW);

  prefs.begin("oturum", false);  // tek seferlik geçiş isteği tüketildi: çökerse Araçlar burayı yeniden açmasın
  if (prefs.getUChar("gec", 0xFF) != 0xFF) prefs.putUChar("gec", 0xFF);
  prefs.end();
  prefs.begin("cs", true);  // Araçlar'ın ekran, parlaklık, dokunmatik, renk ayarları
  cfg.invert = prefs.getBool("inv2", DEFAULT_INVERT);
  cfg.calibrated = prefs.getBool("cal", false);
  cfg.swapXY = prefs.getBool("cswap", false);
  cfg.x1 = prefs.getInt("cx1", cfg.x1);
  cfg.x2 = prefs.getInt("cx2", cfg.x2);
  cfg.y1 = prefs.getInt("cy1", cfg.y1);
  cfg.y2 = prefs.getInt("cy2", cfg.y2);
  touchLoadCal(prefs);
  cfg.bright = constrain(prefs.getInt("bri", 255), 16, 255);
  cfg.nightDim = prefs.getBool("ndim", true);
  cfg.theme = prefs.getUChar("theme", 0);
  prefs.end();
  themeApply(cfg.theme);
  setenv("TZ", "<+03>-3", 1);
  tzset();

  tft.init();
  tft.setRotation(1);
  tft.invertDisplay(panelInvert(cfg.invert));
  tft.setSwapBytes(true);
  tft.initDMA();
  ledcSetup(0, 5000, 8);
  ledcAttachPin(PIN_BL, 0);
  ledcWrite(0, cfg.bright);
  tsBegin();
  svSinInit();
  akSplash("Wi-Fi…");

  prefs.begin("akis", false);
  uint8_t bas = prefs.getUChar("bas", 0);
  prefs.putUChar("bas", bas < 250 ? bas + 1 : bas);
  akSafe = bas >= 2;  // iki açılış yarıda kaldıysa kulaklığa kendiliğinden bağlanılmaz
  akL.key = prefs.getUInt("key", 0);
  scDelayMs = prefs.getUShort("gck", 200);
  prefs.end();
  prefs.begin("muzik", true);
  akVol = constrain(prefs.getInt("ses", 60), 0, 100);
  String kul = prefs.getString("kul", "");
  prefs.end();
  akSetTarget(kul.c_str(), !akSafe);
  akRingGrow(akIramSlots, 0);
  poLoad();
  plLoadScene();
  wkLoadDays();
  uint32_t h0 = ESP.getFreeHeap();
  bool wifi = akWifiStart();
  uint32_t h1 = ESP.getFreeHeap();
  // Bluetooth başlamadan ağa bağlanmayı dene: radyo tek başınayken hızlı ve sorunsuz
  uint32_t t0 = millis();
  if (wifi) xTaskCreatePinnedToCore(akNetTask, "ag", 3584, nullptr, 6, nullptr, 1);
  while (wifi && akW.st != 2 && millis() - t0 < 9000) delay(20);
  sntp_setoperatingmode(SNTP_OPMODE_POLL);
  sntp_setservername(0, (char*)"pool.ntp.org");
  sntp_init();
  akSplash("Kulaklık…");
  akBtStart();
  akLog("bellek: başta %u, Wi-Fi %u, BT %u KB", (unsigned)(h0 / 1024), (unsigned)(h1 / 1024), (unsigned)(ESP.getFreeHeap() / 1024));
  if (akSafe) akToast("Güvenli açılış: kulaklığı listeden seç");
  akGo(akTarget[0] && !akSafe ? AS_PLAY : AS_BT);
}

void loop() {
  uint32_t ms = millis();
  if (akPend) {  // çıkış: telefona "dur" gitti mi
    if (ms - akPend > 1500 || (!akL.qn && ms - akPend > 300) || !akMetaPhone()) akReboot(akTo);
    delay(5);
    return;
  }
  akTouchTick();
  static uint32_t boot = 0;  // BOOT 1,5 sn: Araçlar (dokunmatik ayarsız da olsa çıkılabilsin)
  if (digitalRead(PIN_BOOT) == LOW) {
    if (!boot) boot = ms | 1;
    if (ms - boot > 1500) akLeave(0);
  } else boot = 0;
  akBtTick(ms);
  akRingTick(ms);
  akCoexTick(ms);
  akKeys();
  akSecond(ms);
  akLight(ms);
  if (!akPend) akUiTick(ms);
  delay(1);
}
