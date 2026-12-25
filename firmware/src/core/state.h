#pragma once
// Ortak durum. İki görev (ağ: çekirdek 0, arayüz: çekirdek 1) arasında paylaşılanlar kilitle korunur.
#include <Preferences.h>
#include "types.h"

static SemaphoreHandle_t mtx;
struct Lock {
  Lock() { xSemaphoreTakeRecursive(mtx, portMAX_DELAY); }
  ~Lock() { xSemaphoreGiveRecursive(mtx); }
};

static Config cfg;
static View view;
static std::vector<LocalEvent> localEvents;
static std::vector<String> outbox;
static Weather weather;
static String netMsg = "Başlatılıyor";
static bool cloudOk = false;
static String otaMsg;

static volatile bool dataDirty = true;
static volatile bool netBusy = false;
static volatile bool wantView = false;
static volatile bool credsChanged = false;
static volatile int otaProgress = -1;
static volatile bool wantTimer = false;
static volatile bool liveOn = false;  // canlı akış açık ve veri geliyor
static volatile bool wantWeather = false;

static SharedTimer outTimer, remoteTimer;
static bool outTimerPending = false, remoteTimerDirty = false;
static long long timerRevSeen = 0;
// El Laboratuvarı (telefon kamerasıyla el/yüz hareketi): ağ görevi users/{uid}/device/gesture'dan alır,
// arayüz görevi sırayla uygular (os/home.h shellRemoteGesture)
struct RemoteGesture {
  char g[16];
  float x, y;  // tikla / imlec: ekran oranı (0 … 1); yoksa −1
};
static RemoteGesture gestQ[4];
static uint8_t gestN = 0;
static long long gestRevSeen = 0;
// El Laboratuvarı eşleştirmesi (docs/firebase.md "device/elab"). Lock ile.
static String elabSid;             // eşleşmiş oturum (NVS "elab"/"sid"); boşsa eşleşme yok
static char elabCode[11] = "";      // QR'daki tek kullanımlık kod; boşsa kod yok
static uint32_t elabCodeUntil = 0;  // kodun bitişi (millis)
static uint8_t elabCodeFails = 0;   // yanlış kod denemesi
static String elabTok;              // kartın güncel kimlik belgesi (bulut girişinden)
static String elabUid;              // bulut hesabının uid'i
static long long elabTokExp = 0;    // belgenin bitişi (epoch ms; 0: saat bilinmiyor)
static bool elabPubWant = false, elabDelWant = false;  // ağ görevi device/elab'ı yazsın / silsin
static uint32_t elabPairedAt = 0;   // son eşleşme (millis; ekran "bağlandı" der)

static bool sdOk = false;
static volatile bool assetsFresh = false;  // varlık paketi yeni indi: ekran baştan çizilsin (sys/assets.h)
// Odak modu (apps/yks.h): oyunlar kapalı; focusUntil'de biter
static bool focusOn = false;
static uint32_t focusUntil = 0;
static uint32_t shotAt = 0;  // ekran görüntüsü bu anda alınır (os/home.h, shellTick)
static Preferences prefs;

static volatile bool fbFlushing = false;  // kuyruk şu an buluta gönderiliyor
static bool wifiOff = false;  // Ayarlar → Wi-Fi kapalı: açılışta bağlanmaz, sürücünün belleği bırakılır (sys/local.h)

// Yeniden başlama tanısı: RTC belleği yazılım sıfırlamalarında ve çökmelerde silinmez.
RTC_NOINIT_ATTR uint32_t rtcMagic, rtcUpSec, rtcMinHeap;
static String bootReason;
static uint8_t clkSrc = 0;       // saatin kaynağı (core/clockcalc.h, CLK_*)
static uint32_t bootDoneMs = 0;  // açılışın ana ekrana kadar sürdüğü süre (ms)
static int16_t dsTempQ = -32768;  // pilli saatin sıcaklık ölçümü, çeyrek °C (±3 °C); yoksa -32768
static int8_t dsState = -1;      // DS3231 pilli saat: -1 bakılmadı, 0 yok, 1 var, 2 var ama saati ayarsız (pil?)
static const char* volatile netPhase = "boşta";
// Bulut bağlantısını geçici durduran kullanıcı işleri (bit: 1 ağ aracı, 2 web sunucusu, 4 kıyas testi,
// 8 Gölge Kılıcı, 16 yazılım indirme).
// Canlı akışın açık TLS bağlantısı on binlerce bayt tutar; kullanıcının başlattığı iş için bırakılır, iş
// bitince döner.
enum : uint8_t { HOLD_NETTOOL = 1, HOLD_WEB = 2, HOLD_BENCH = 4, HOLD_GAME = 8, HOLD_FETCH = 16 };
static volatile uint8_t netHold = 0;  // ağ görevi o an ne yapıyor (bellek günlüğü için)
static String diagLastCrash;  // önceki çökmenin özeti (açılışta çekirdek dökümünden)

// Hava durumu
static int weatherHttp = 0;
static uint32_t weatherAt = 0;

// Kronometre (YKS)
static bool swRunning = false;
static uint32_t swStart = 0, swAccMs = 0;
static String swItemId, swDers, swKonu;
static int swDk = 0;
static int pomoCount = 0;
static bool pomoBreak = false;
static uint32_t pomoBreakUntil = 0;
static uint32_t swElapsedMs() { return swAccMs + (swRunning ? millis() - swStart : 0); }

// Ekran ışığı ve etkileşim
static uint32_t wakeUntil = 0;
static bool blDim = false;
static bool scrOff = false;  // BOOT kısa basış: ekran kapalı (ses, Bluetooth, sayaçlar sürer)
static uint32_t lastInteract = 0;  // son dokunuş ya da BOOT
static bool upcomingSoon = false;

// Wi-Fi (Ayarlar → Wi-Fi). Tarama ve bağlanma ağ görevinde yapılır.
static std::vector<WifiNet> wifiNets;
static std::vector<WifiCred> wifiKnown;
static volatile bool wifiScanReq = false, wifiScanBusy = false, wifiConnReq = false;
static volatile uint32_t wifiScanAt = 0;  // son taramanın bittiği an
static String wifiConnSsid, wifiConnPass;
static volatile uint32_t wifiConnStart = 0;  // kullanıcının istediği bağlantı denemesi başladı
static String wifiLastError;
#ifndef DX_MUSIC
static volatile bool wifiWatchOn = false;   // ana ekran açık: ağ görevi arada bir tek kanal dinler (sys/net.h wifiWatch)
static String wifiNewSsid;                  // çevrede ilk kez görülen ağ
static volatile uint32_t wifiNewAt = 0;     // görüldüğü an (0: yok)
#endif

// Lua uygulamasının ana ekran kutucuğu (apps/lua.h sistem.kutucuk; ana ekran os/faces.h çizer)
struct LuaTile {
  String app, title, l1, l2;
};
static volatile bool luaTileFresh = false;
static volatile bool lookPend = false;  // web panelinden görünüm geldi (sys/web.h bırakır, kabuk uygular)
