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
static bool clkSet(time_t utc);  // elle saat ayarı: kartın saati, takılıysa pilli saat de (sys/rtc.h)
static void clkAskSet();          // saat girişi (arayüz, apps/settings.h)
static void sysSetBacklight(int level);
static int sysLight();
static int sysLightPct();  // ortam ışığı %0 (karanlık) - %100 (aydınlık)
static void sysLed(uint8_t r, uint8_t g, uint8_t b);
static void sysLedPulse(uint8_t r, uint8_t g, uint8_t b, uint16_t ms);  // hemen yanar, ms sonra söner
static bool sysLedBusy();  // bir ışık (alarm, Radar…) şu an yanıyor
static void notify(uint8_t icon, const String& msg);  // bildirim çekmecesine ekler (os/notify.h; her görevden)
#ifdef DX_DAXEN
static void heroAddXp(int, const char*) {}  // deneyim yalnız müzik oturumunun kahramanında; kayıt (NVS "kedi") durur
static void dxKapan();                      // Daxen'in kapanma hareketi (os/atolye_is.h)
#else
static void heroAddXp(int xp, const char* why);      // kahramanın deneyimi (os/hero/life.h; her görevden)
#endif
static void sysLedQuiet(bool on);  // oyun: durum ışığı susar
static void sysBeep(uint8_t n);     // hoparlör açıksa n kısa bip (sys/power.h); bekletmez
static void spkTone(uint16_t hz);   // sürekli ses (0: sus); alarm çalarken
static void spkVoice(uint16_t hz);  // Stylophone: dar darbe, tıklamasız frekans değişimi (0: sus)
static void sysCalibrate();
static bool sysWake();  // gece kısıkken ya da kapalıyken ekranı açar; öyleyse true
static void sysScreenOff();  // BOOT kısa basış: yalnızca görüntü kapanır (sys/power.h)
static void sysScreenOn();
static uint32_t sysHeapFree();
static uint32_t sysHeapMin();
static uint32_t sysHeapMaxAlloc();
static String sysChipText();  // ör. "ESP32 rev3 · 240 MHz · 4 MB"
static uint32_t sysSketchSize();  // çalışan yazılımın boyutu
static uint32_t sysSketchFree();  // güncelleme yuvasının boyutu
static void weatherRefresh();
struct GeoHit {
  String name, region;
  float lat = 0, lon = 0;
};
#ifndef DX_MUSIC
static bool weatherSearch(const String& q, std::vector<GeoHit>& out);  // Open-Meteo şehir arama (engelleyici)
#endif
// --- Piyasa (sys/market.h; geçit ve biçim: docs/piyasa.md). Biçimleyiciler kart oyunlarında da. ---
#include "marketcalc.h"
#ifndef DX_MUSIC  // müzik oturumunda Piyasa yok
struct MkStatus {
  uint32_t okAt = 0, stamp = 0, gen = 0;  // son başarılı (millis), verinin hazırlandığı an (unix sn), sürüm
  bool busy = false;  // geçide şu an soruluyor
  String err;         // son denemenin hatası (başarılıysa boş)
};
static void mkOpen(bool on);  // Piyasa ekranı açıldı / kapandı (açıkken daha sık sorulur)
static void mkRefresh();      // hemen sor
static MkStatus mkStatus();
static int mkLoad(std::vector<MkItem>& out);  // son yanıtı okur (SD ya da bellek)
static String mkFonlar();                     // takip edilen fonlar: "HVT,TTE"
static void mkSetFonlar(const String& s);
#endif
static void accountSet(const String& db, const String& key, const String& mail, const String& pass);

// --- Web sunucusu (dosya aktarımı ve hesap sayfası) ---
static bool webStart();
#include "memcalc.h"  // ağır işlerin bellek bütçesi (MJ_*, memDecide)
static bool memAsk(uint8_t job, uint32_t need, uint32_t block, String* why);  // os/membudget.h
static void webStop();
static bool webRunning();
#ifndef DX_MUSIC  // müzik oturumunda aktarım yok
static String webError();  // sunucu açılamadıysa nedeni
static String webStatus();
static int webProgress();  // yükleme sürüyorsa yüzde, yoksa -1
static int webUploadCount();
#endif
static String webCode();
#ifndef DX_MUSIC
// --- Satoshi (sys/satoshi.h) ---
static bool satStart(String* why = nullptr);
static void satStop();
static bool satRunning();
static void satSaveCfg();
#endif

#ifndef DX_MUSIC
// --- Yazılım indirme (sys/fetch.h; saf mantık core/fetchplan.h; ekranı apps/prep.h) ---
#include "fetchplan.h"
static FtJob ftGet();                            // süren ya da son işin durumu
static bool ftActive();
static void ftStart(uint8_t kind, bool quiet);   // oturum yazılımını indirir (kaldığı yerden)
static void ftStop();
static bool ftLowMem();                          // çalışırken bellek yetmedi
static void ftRestartFetch(uint8_t kind);        // yeniden başlatıp açılışta indirir
static bool ftUpBegin(uint32_t total);           // telefondan yükleme (sys/web.h /yazilim)
static bool ftUpPut(const uint8_t* d, size_t n);
static bool ftUpEnd(bool ok, String& msg);
static String ftUpError();
static bool ftUploading();
static String ssFileName(uint8_t kind);          // sürüm sayfasındaki dosya adı (sys/session.h)
#endif

// --- Ağ teşhisi (sys/netdiag.h) ---
#ifndef DX_MUSIC  // müzik oturumunda ağ araçları yok
static bool ndStart(uint8_t job, const String& host, int arg);  // false: iş sürüyor ya da bellek yok (ndError)
static void ndCancel();
static String ndError();
static void ndPoll();  // bekleyen işi başlatır, biteni kapatır (saat servisi ve ekranlar çağırır)
#endif
static bool ndBusy();
static bool agBusy();  // Ağ Radarı taraması sürüyor (bellek bütçesinde "ağ aracı")
#ifndef DX_MUSIC
// --- Oda Nöbetçisi (sys/sentry.h; hesaplar core/sentrycalc.h) ---
#include "sentrycalc.h"
static Sentry& nbGet();
static void nbArm(bool on);   // kurar (15 sn gecikmeyle) ya da kaldırır; NVS'e yazılır
static void nbOpen(bool on);  // uygulama açıldı / kapandı (kurulu değilken canlı izler)
static void nbLink(bool on);  // DAXEN Gözcü bağlandı / koptu (canlı izler)
static void nbSeen();         // görülmemiş olaylar görüldü
static void nbRelearn();
static uint8_t nbSensGet();
static void nbSetSens(uint8_t s);
static void nbClear();
static String nbSourceText();
static uint8_t nbLedMode();  // durum ışığı (sys/power.h): 1 hareket, 2 görülmemiş olay
static bool nbLogGet();         // ölçüm kaydı (SD) açık mı
static void nbLogSet(bool on);
static bool nbDeskGet();       // masa modu: arkandan gelen hareket için tam ekran uyarı
static void nbDeskSet(bool on);
// --- Ağ Radarı (sys/radar.h; hesaplar core/radarcalc.h) ---
#include "radarcalc.h"
static bool agScan();  // false: sürüyor ya da bellek / ağ yok (agError)
static void agCancel();
static int agProgress();  // tarama sürmüyorsa -1
static std::vector<RadDev>& agDevices();
static const OuiIndex& agOui();
static String agError();
static uint32_t agLastScan();  // unix
static bool agNotify();
static void agSetNotify(bool on);
static int agDevCount();  // Ağ Radarı listesindeki cihaz sayısı
#ifndef DX_MUSIC
static void lookApplyPending();  // sys/web.h: web panelinden gelen görünümü uygular
#endif
static int agNewSeen();  // arka planda görülen yeni cihaz sayısı (uygulama açılınca sıfırlanır)
static void agOpen(bool on);
static void agLink(bool on);  // DAXEN Gözcü bağlı: liste ve dinleme açık kalır
static int agOnline();  // uykuda olmayan cihaz sayısı (bu kart hariç)
static void agRename(int i, const String& name);
static void agForgetAll();
static bool agApproaching(String& who);  // yaklaşan cihaz (BLE ya da Wi-Fi sinyali hızla yükselen)
// --- Ek ESP32 düğümleri (sys/nodes.h; paket biçimi core/nodecalc.h) ---
#include "nodecalc.h"
struct DnNode {
  uint8_t mac[6];
  uint8_t ip[4];
  char name[21];
  uint32_t ms;  // son rapor (kart saati)
};
static int dnCount();  // son 30 sn'de rapor veren düğüm
static const DnNode* dnNode(int i);  // i < 4; hiç görülmediyse nullptr
// --- Tilki avı: yön bulma (sys/hunt.h; hesaplar core/huntcalc.h) ---
#include "huntcalc.h"
enum HtOp : uint8_t { HT_OFF, HT_TURN, HT_PHONE, HT_HOT };
static bool htStart(const uint8_t* mac, uint8_t op, bool fromPhone = false);
static void htStop();
static uint8_t htOpGet();
static const FoxHunt& htGet();
static int htStepGet();      // dönerek: -1 hazırlık (3 sn), 0..7 dilim, 8 bitti
static int htStepLeftMs();   // bu adımın kalan süresi
static int htRssiNow();      // son 2 sn'de duyulan sinyal (0: yok)
static int htAzimuth();      // telefon pusulası (-1: yok ya da eski)
static uint32_t htPackets();
// --- Ev haritası ve DAXEN Gözcü bağlantısı (sys/vanelink.h; hesaplar core/mapcalc.h, core/linkcalc.h) ---
#include "mapcalc.h"
#include "linkcalc.h"
static const VaneMap* vlMap();  // kayıtlı harita (yoksa ya da okunamadıysa nullptr)
static bool vlLinked();        // telefon uygulaması bağlı
static int vlRoomOf(const RadDev& d);  // cihazın odası (vmRoomFor; şu an duyulmuyorsa 0)
static bool netLiveOpen();  // bulutun canlı akışı açık mı
static void ndConnInfo(std::vector<String>& out);  // bağlı ağın ayrıntıları (anında)
static void ndSaved(std::vector<String>& out);     // kayıtlı ağlar
#endif

// --- Arayüz kancaları ---
static void uiToast(const String& msg);
static void uiTimerChanged();
static void uiOtaProgress();
static void uiSplash(const String& msg);
static void uiDataChanged();
