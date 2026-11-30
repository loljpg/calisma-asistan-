#pragma once
// Arayüz ile sistem çekirdeği arasındaki sözleşme.
// Sistem işlevleri main.cpp'de tanımlıdır; arayüz yalnızca bunları çağırır (donanıma dokunmaz).
// Arayüz kancaları (ui...) arayüz dosyalarında tanımlıdır; sistem onları çağırır.
#include "types.h"

// --- Plan ve kronometre ---
static std::vector<Item> displayItems(int& studied, View& snapshot);
static bool planIsToday(const View& v);
static bool hasCreds();
static int queueCount();
static void saveConfig();
static void wifiKnownSave();
#define BACKUP_DIR "/daxen/yedek"
#define BACKUP_FILE BACKUP_DIR "/ayarlar.json"
static bool backupSave(bool secrets, String& msg);  // ayar yedeği (sys/backup.h)
static bool backupLoad(String& msg);
static void gizliAc(const char* file);  // gizli özellikler (apps/lua.h, docs/gizli.md)
static void gizliDevFirst();
static void toggleItem(const Item& it);
static void enqueueSoru(const String& ders, int n);  // sys/events.h
static void postponeItem(const Item& it);
static void startItemTimer(const Item& it);
static void selectForTimer(const Item& it);
static void timerToggleRun();
static void finishTimer();
static void timerReset();
static void setPomodoro(bool on);

// --- Telefon (Bluetooth) ---
static void bleMediaKey(const char* cmd);
static void blePairMode();
static void bleForget();
static String bleStatusText();
static void bleSetOff(bool off);  // kaydeder; yeniden başlayınca geçerli (sys/ble.h)

// --- Wi-Fi ---
static void wifiSetOff(bool off);  // kaydeder; yeniden başlayınca geçerli (sys/local.h)
static void wifiScan();
static void wifiConnect(const String& ssid, const String& pass);
static void wifiForget(const String& ssid);
static void wifiDisconnect();
static bool wifiConnected();
static String wifiSsid();
static String wifiIp();
static int wifiRssi();

// --- Sistem ---
static void sysRequestOta();
static void sysRestart();
static void sysSetBacklight(int level);
static int sysLight();
static int sysLightPct();  // ortam ışığı %0 (karanlık) - %100 (aydınlık)
static void sysLed(uint8_t r, uint8_t g, uint8_t b);
static void sysCalibrate();
static bool sysWake();  // gece kısıkken ekranı açar; kısıktıysa true
static uint32_t sysHeapFree();
static uint32_t sysHeapMin();
static uint32_t sysHeapMaxAlloc();
static String sysChipText();
static uint32_t sysSketchSize();  // çalışan yazılımın boyutu
static uint32_t sysSketchFree();  // güncelleme yuvasının boyutu  // ör. "ESP32 rev3 · 240 MHz · 4 MB"
static void weatherRefresh();
struct GeoHit {
  String name, region;
  float lat = 0, lon = 0;
};
static bool weatherSearch(const String& q, std::vector<GeoHit>& out);  // Open-Meteo şehir arama (engelleyici)
// --- Piyasa (sys/market.h; geçit ve biçim: docs/piyasa.md) ---
#include "marketcalc.h"
enum MkVia : uint8_t { MKV_NONE, MKV_PHONE, MKV_WIFI };
struct MkStatus {
  uint32_t okAt = 0, stamp = 0, gen = 0;  // son başarılı (millis), verinin hazırlandığı an (unix sn), sürüm
  uint8_t via = MKV_NONE;
  bool busy = false;  // telefona soruldu, yanıt bekleniyor
  String err;         // son denemenin hatası (başarılıysa boş)
};
static void mkOpen(bool on);  // Piyasa ekranı açıldı / kapandı (açıkken daha sık sorulur)
static void mkRefresh();      // hemen sor
static MkStatus mkStatus();
static int mkLoad(std::vector<MkItem>& out);  // son yanıtı okur (SD ya da bellek)
static String mkFonlar();                     // takip edilen fonlar: "HVT,TTE"
static void mkSetFonlar(const String& s);
static void accountSet(const String& db, const String& key, const String& mail, const String& pass);

// --- Web sunucusu (dosya aktarımı ve hesap sayfası) ---
static bool webStart();
#include "memcalc.h"  // ağır işlerin bellek bütçesi (MJ_*, memDecide)
static bool memAsk(uint8_t job, uint32_t need, uint32_t block, String* why);  // os/membudget.h
static void webStop();
static bool webRunning();
static String webError();  // sunucu açılamadıysa nedeni
static String webStatus();
static int webProgress();  // yükleme sürüyorsa yüzde, yoksa -1
static int webUploadCount();
static String webCode();

// --- Ağ teşhisi (sys/netdiag.h) ---
static bool ndStart(uint8_t job, const String& host, int arg);  // false: iş sürüyor ya da bellek yok (ndError)
static bool ndBusy();
static void ndCancel();
static String ndError();
static void ndPoll();  // bekleyen işi başlatır, biteni kapatır (saat servisi ve ekranlar çağırır)
static bool netLiveOpen();  // bulutun canlı akışı açık mı
static void ndConnInfo(std::vector<String>& out);  // bağlı ağın ayrıntıları (anında)
static void ndSaved(std::vector<String>& out);     // kayıtlı ağlar

// --- Bluetooth keşfi (sys/blescan.h): yalnızca yayınlar okunur, hiçbir cihaza bağlanılmaz ---
struct BleDev;
static bool bsStart(uint32_t ms, bool report);  // report: bitince bsTakeDone() bir kez true döner
static void bsStop();
static bool bsBusy();
static String bsError();
static int bsCount();
static int bsGet(int first, BleDev* out, int max);  // güç sırasıyla kopyalar, dönüş: kopyalanan
static bool bsFind(const uint8_t* addr, uint8_t type, BleDev& out);
static void bsStats(uint32_t& packets, uint16_t& dropped);
static bool bsTakeDone();
static void bsRelease(bool force);  // ekran kapandı: tarama durur, liste bırakılır (force: Terminal raporu beklese de)
static void bsInfo(std::vector<String>& out);  // kartın Bluetooth durumu
static void bsPoll();

// --- Arayüz kancaları ---
static void uiToast(const String& msg);
static void uiNotif(const Notif& n);
static void uiNotifsChanged();
static void uiMediaChanged(bool full);
static void uiArtChanged();
static void uiTimerChanged();
static void uiPaletteChanged();
static void uiOtaProgress();
static void uiSplash(const String& msg);
static void uiDataChanged();
