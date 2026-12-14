#pragma once
// Bilgisayarda çalıştırma: sistem işlevlerinin sahteleri, örnek veri, dokunma ve ekran yardımcıları.
// Önizleme (preview.cpp) ve birim testleri (tests.cpp) ortak kullanır.
#include <Arduino.h>
#include <SD.h>
#include <Preferences.h>
extern uint32_t g_ms;
extern uint16_t g_ldr;
#include "config.h"
#include "daxen.h"

// ---------------------------------------------------------------------------
// Sistem işlevlerinin sahteleri
// ---------------------------------------------------------------------------
static bool g_wifi = true;
static std::vector<Item> sampleItems() {
  std::vector<Item> v;
  const char* r[][5] = {{"08:30", "Matematik", "Türev", "tamam", "40"},     {"09:20", "Fizik", "Elektrik", "tamam", "40"},
                        {"10:10", "Kimya", "Mol kavramı", "bekliyor", "30"}, {"11:00", "Türkçe", "Paragraf", "ertelendi", "30"},
                        {"13:30", "Biyoloji", "Hücre", "bekliyor", "40"},    {"14:20", "Tarih", "Osmanlı", "bekliyor", "30"},
                        {"15:10", "Geometri", "Üçgenler", "bekliyor", "40"}};
  for (auto& x : r) {
    Item it;
    it.id = String(x[0]);
    it.saat = x[0];
    it.ders = x[1];
    it.konu = x[2];
    it.durum = x[3];
    it.dk = atoi(x[4]);
    v.push_back(it);
  }
  return v;
}
static std::vector<Item> displayItems(int& studied, View& snapshot) {
  snapshot = view;
  studied = view.studiedMin;
  return view.items;
}
static bool planIsToday(const View& v) { return v.valid && v.date == todayStr(); }
static bool hasCreds() { return cfg.dbUrl.length() > 0; }
static int queueCount() { return 3; }
static std::vector<std::pair<String, int>> g_soru;  // sıraya konan soru olayları
static void enqueueSoru(const String& ders, int n) { g_soru.push_back({ders, n}); }
static void saveConfig() {}
static void wifiKnownSave() {}
static int g_backups = 0;
static bool backupSave(bool secrets, String& m) {
  g_backups += secrets ? 10 : 1;
  m = "Yedeklendi: " BACKUP_FILE;
  return true;
}
static bool backupLoad(String& m) {
  m = "Geri yüklendi";
  return true;
}
static void toggleItem(const Item& it) {
  for (auto& x : view.items)
    if (x.id == it.id) x.durum = x.durum == "tamam" ? "bekliyor" : "tamam";
  shellRedraw(false);
  uiToast("Tamamlandı");
}
static void postponeItem(const Item&) { uiToast("Ertelendi"); }
static void startItemTimer(const Item& it) {
  swItemId = it.id;
  swDers = it.ders;
  swKonu = it.konu;
  swDk = it.dk;
  swRunning = true;
  swStart = millis();
}
static void selectForTimer(const Item& it) {
  swItemId = it.id;
  swDers = it.ders;
  swKonu = it.konu;
  swDk = it.dk;
}
static void timerToggleRun() {
  if (swRunning) {
    swAccMs = swElapsedMs();
    swRunning = false;
  } else {
    swStart = millis();
    swRunning = true;
  }
  uiTimerChanged();
}
static void finishTimer() { uiToast("25 dk kaydedildi"); }
static void timerReset() {
  swRunning = false;
  swAccMs = 0;
  uiTimerChanged();
}
static void setPomodoro(bool on) { cfg.pomodoro = on; }
static void hostSampleAps() {
  std::vector<WifiAp> aps(3);
  aps[0].ssid = "EvAgi", aps[0].rssi = -54, aps[0].ch = 6, aps[0].auth = 3;
  aps[1].ssid = "Komsu_5G", aps[1].rssi = -71, aps[1].ch = 11, aps[1].auth = 7;
  aps[2].ssid = "", aps[2].rssi = -88, aps[2].ch = 1, aps[2].auth = 0;
  for (int i = 0; i < 3; i++)
    for (int k = 0; k < 6; k++) aps[i].bssid[k] = 0x10 * (i + 1) + k;
  wifiAps = aps;
}
// Tarama anında biter (ağ görevi yok). Ayrıntılı istenmişse (Lua, ağ araçları) erişim noktaları da dolar.
static void wifiScan() {
  if (wifiScanFull) {
    wifiScanFull = false;
    hostSampleAps();
  }
  wifiNets.clear();
  const char* n[] = {"EvAgi_5G", "EvAgi", "TurkTelekom_ZT4K", "Kafe Misafir", "DIRECT-HP Yazıcı", "Komsu"};
  int rs[] = {-48, -52, -67, -71, -80, -88};
  for (int i = 0; i < 6; i++) {
    WifiNet w;
    w.ssid = n[i];
    w.rssi = rs[i];
    w.secure = i != 3;
    w.known = i == 1;
    wifiNets.push_back(w);
  }
}
static void wifiConnect(const String& s, const String&) { printf("[wifi bağlan %s]\n", s.c_str()); }
static void wifiForget(const String&) {}
static void wifiDisconnect() {}
static bool wifiConnected() { return g_wifi; }
static String wifiSsid() { return "EvAgi"; }
static String wifiIp() { return "192.168.1.22"; }
static int wifiRssi() { return -54; }
static void sysRequestOta() {}
static int g_restarts = 0;
static void sysRestart() { g_restarts++; }
static time_t g_clkSet = 0;  // elle ayarlanan son saat (gerçek saate dokunulmaz)
static bool clkSet(time_t utc) {
  g_clkSet = utc;
  clkSrc = CLK_MANUAL;
  return true;
}
static void sysSetBacklight(int) {}
static int sysLight() { return g_ldr; }
static int sysLightPct() { return 100 - g_ldr * 100 / 4095; }
static void sysLed(uint8_t, uint8_t, uint8_t) {}
static uint8_t g_led[3];
static int g_ledPulses = 0;
static void sysLedPulse(uint8_t r, uint8_t g, uint8_t b, uint16_t) { g_led[0] = r, g_led[1] = g, g_led[2] = b, g_ledPulses++; }
static bool sysLedBusy() { return false; }
static void lookApplyPending() {}
static bool g_ledQuiet = false;
static void sysLedQuiet(bool on) { g_ledQuiet = on; }
static int g_beeps = 0, g_tone = 0;  // hoparlör: istenen bip sayısı, çalan ses
static void sysBeep(uint8_t n) {
  if (cfg.speaker) g_beeps += n;
}
static void spkTone(uint16_t hz) { g_tone = cfg.speaker ? hz : 0; }
static void spkVoice(uint16_t hz) { g_tone = cfg.speaker ? hz : 0; }
static void sysCalibrate() {}
static uint32_t g_heapFree = 96 * 1024, g_heapMax = 52 * 1024;  // testler düşük belleği taklit edebilir
static uint32_t sysHeapFree() { return g_heapFree; }
static uint32_t sysHeapMin() { return 61 * 1024; }
static uint32_t sysHeapMaxAlloc() { return g_heapMax; }
static uint32_t sysSketchSize() { return 1858037; }
static uint32_t sysSketchFree() { return 1966080; }
static String sysChipText() { return "ESP32 rev3 · 240 MHz · 4 MB"; }
static void weatherRefresh() {}
static void accountSet(const String& db, const String& key, const String& mail, const String& pass) {
  cfg.dbUrl = db;
  cfg.apiKey = key;
  cfg.email = mail;
  cfg.password = pass;
}
static bool webOn = false;
static bool webStart() { return webOn = true; }
static void webStop() { webOn = false; }
static bool webRunning() { return webOn; }
static String g_webErr;
static String webError() { return g_webErr; }
static String webStatus() { return "Alındı: Sezen Aksu - Gidiyorum.mp3 (3,3 MB)"; }
static int webProgress() { return -1; }
static int webUploadCount() { return 4; }
static String webCode() { return webOn ? "482913" : ""; }
// Ağ teşhisi: bilgisayarda gerçek ağ yok; işler anında biter ve sabit, gerçekçi çıktı üretir
static bool g_ndBusy = false;
static String g_ndErr;
static bool ndBusy() { return g_ndBusy; }
static void ndPoll() {}
static bool netLiveOpen() { return false; }
static void ndCancel() { g_ndBusy = false; }
static String ndError() { return g_ndErr; }
static bool ndStart(uint8_t job, const String& host, int arg) {
  if (!g_wifi && job != ND_SCAN) {
    ndEmit("Wi-Fi'ye bağlı değil");
    return true;
  }
  switch (job) {
    case ND_SCAN: {
      hostSampleAps();
      ndEmit("3 erişim noktası (güçlüden zayıfa):");
      break;
    }
    case ND_PING: {
      PingStats st;
      ndEmit("ping " + host);
      for (int i = 0; i < arg; i++) {
        st.add(i != 2, 3 + i);
        ndEmit(i != 2 ? "  yanıt 192.168.1.1  " + String(3 + i) + " ms" : String("  yanıt yok"));
      }
      ndEmit("  " + st.summary());
      break;
    }
    case ND_TEST:
      ndEmit("Bağlantı testi");
      ndEmit("1) Ağ geçidi 192.168.1.1");
      ndEmit("  3 gönderildi, 3 alındı, %0 kayıp · en az/ort/en çok 2/3/5 ms");
      ndEmit("2) DNS");
      ndEmit("  github.com → 140.82.121.4  38 ms");
      ndEmit("3) İnternet");
      ndEmit("  tcp 140.82.121.4:443  bağlandı 61 ms");
      ndEmit("Sonuç: ağ geçidi var · DNS çalışıyor · internet var");
      break;
    default:
      ndEmit(host + " " + String(arg));
  }
  return true;
}
static void ndConnInfo(std::vector<String>& o) {
  if (!g_wifi) {
    o.push_back("Wi-Fi'ye bağlı değil");
    return;
  }
  o.push_back("Ağ: EvAgi");
  o.push_back("Sinyal: -54 dBm · %92 · iyi");
  o.push_back("BSSID: 10:11:12:13:14:15 · kanal 6");
  o.push_back("Adres: 192.168.1.22 / 255.255.255.0");
  o.push_back("Ağ geçidi: 192.168.1.1");
  o.push_back("DNS: 192.168.1.1");
  o.push_back("Kartın MAC'i: 24:6F:28:AA:BB:CC");
}
static void ndSaved(std::vector<String>& o) { o.push_back("  EvAgi  (şifreli)"); }

#ifndef DX_MUSIC
// --- Klima (sys/ir.h taklidi): gönderilenler kaydedilir, öğrenmede yakalamalar sıradan verilir ---
static int g_irSends = 0;          // gönderme sayısı (durum + ham + yanıp sönme)
static KlmState g_irLast, g_irPrev;  // son gönderilen durum ve onunla verilen önceki durum
static bool g_irHadPrev = false;
static uint8_t g_irPwr = 255;
static KlmRaw g_irLastRaw;
static int g_irBlinks = 0;
static bool g_irRxOn = false, g_irIdleHigh = true, g_irNoHeap = false;
static std::vector<KlmCapture> g_irQueue;  // irLearnPoll sırayla verir
static bool irSupported(int16_t proto) { return klmKnown(proto); }
static uint8_t irSend(const KlmState& s, const KlmState* prev, uint8_t pwr) {
  if (s.proto < 0) return KLMS_NOBRAND;
  if (!irSupported(s.proto)) return KLMS_UNSUP;
  if (dsState > 0) return KLMS_CLASH;
  g_irSends++, g_irLast = s, g_irPwr = pwr;
  g_irHadPrev = prev != nullptr;
  if (prev) g_irPrev = *prev;
  return KLMS_OK;
}
static uint8_t irSendRaw(const KlmRaw& r, uint8_t pwr) {
  if (dsState > 0) return KLMS_CLASH;
  if (r.us.empty()) return KLMS_UNSUP;
  g_irSends++, g_irLastRaw = r, g_irPwr = pwr;
  return KLMS_OK;
}
static uint8_t irBlink(uint8_t pwr, int) {
  if (dsState > 0) return KLMS_CLASH;
  g_irBlinks++, g_irPwr = pwr;
  return KLMS_OK;
}
static bool irLearnStart() {
  if (g_irNoHeap) return false;
  g_irRxOn = true;
  return true;
}
static void irLearnStop() { g_irRxOn = false; }
static bool irLearnOn() { return g_irRxOn; }
static int irLearnPoll(KlmCapture& c) {
  if (!g_irRxOn || g_irQueue.empty()) return 0;
  c = g_irQueue.front();
  g_irQueue.erase(g_irQueue.begin());
  return 1;
}
static bool irRxIdleHigh() { return g_irIdleHigh; }
#endif
static bool weatherSearch(const String& q, std::vector<GeoHit>& out) {
  out.push_back({"İstanbul", "İstanbul, Türkiye", 41.01f, 28.97f});
  out.push_back({"Istanbul", "Ohio, ABD", 40.f, -83.f});
  return true;
}
static void uiSplash(const String&) {}
static void uiOtaProgress() {}
// Ekran kapatma: kartta sys/power.h (ışık ve panel komutu); burada aynı durum geçişleri
static void sysScreenOff() {
  scrOff = true;
  tft.writecommand(0x28);
}
static void sysScreenOn() {
  if (!scrOff) return;
  scrOff = false;
  tft.writecommand(0x29);
}
static bool sysWake() {
  if (!scrOff) return false;
  sysScreenOn();
  return true;
}

// Oda Nöbetçisi ve Ağ Radarı: sistem tarafının sahteleri. Hesaplar gerçek (core/sentrycalc.h,
// core/radarcalc.h); CSI, ARP ve UDP yerine testler ve önizleme değer verir.
static bool g_rdBusy = false;
static bool agBusy() { return g_rdBusy; }
#ifndef DX_MUSIC
static Sentry g_st;
static uint8_t g_stSens = SS_MID;
static bool g_stOpen = false;
static String g_stSrc = "Wi-Fi CSI · 1520 paket";
static Sentry& nbGet() { return g_st; }
static void nbArm(bool on) {
  g_st.det.sens = g_stSens;
  g_st.arm(on, millis());
  if (!on && g_stOpen) g_st.live(true);
}
static void nbLink(bool) {}
static void nbOpen(bool on) {
  g_stOpen = on;
  if (!g_st.armed) g_st.live(on);
}
static void nbSeen() { g_st.unseen = 0; }
static void nbRelearn() { g_st.relearn(); }
static uint8_t nbSensGet() { return g_stSens; }
static void nbSetSens(uint8_t s) { g_stSens = s, g_st.det.sens = s; }
static void nbClear() { g_st.clearEvents(); }
static String nbSourceText() { return g_stSrc; }
static bool g_stLog = false;
static bool nbLogGet() { return g_stLog; }
static void nbLogSet(bool on) { g_stLog = on; }
static uint8_t nbLedMode() { return g_st.armed && g_st.motionNow() ? 1 : g_st.unseen > 0 && !g_stOpen ? 2 : 0; }
static bool g_stDesk = false;
static bool nbDeskGet() { return g_stDesk; }
static void nbDeskSet(bool on) { g_stDesk = on; }

static std::vector<RadDev> g_rd;
static OuiIndex g_oui;
static int g_rdProg = -1, g_rdNew = 0;
static String g_rdErr;
static bool g_rdNotify = false;
static uint32_t g_rdLast = 0;
static void hostOuiLoad() {
  if (g_oui.ok) return;
  uint32_t off, len;
  if (!packFind("oui", off, len)) return;
  std::vector<uint8_t> b(std::min<uint32_t>(len, 2048));
  if (packRead(off, b.data(), b.size())) g_oui.parse(b.data(), b.size(), len);
}
static int hostVendor(const uint8_t* mac) {
  uint32_t off, len;
  if (!packFind("oui", off, len)) return -1;
  return g_oui.find(mac, [off](uint32_t o, uint8_t* b, size_t n) { return packRead(off + o, b, n); });
}
// Örnek ev ağı: bu kart, modem, iPhone, Samsung TV, HP yazıcı, Windows bilgisayar, gizli adresli
// telefon, Xiaomi telefon, Espressif akıllı priz
static void hostSampleRadar() {
  hostOuiLoad();
  struct S {
    uint8_t mac[6];
    uint8_t last;
    int rtt;
    const char* host;
    const char* via;
    const char* product;
    uint8_t skind;
    bool gw, self, isNew;
  };
  const S smp[] = {
      {{0x24, 0x6F, 0x28, 0x11, 0x22, 0x33}, 57, 0, "", "", "", 0, false, true, false},
      {{0x00, 0x0A, 0xEB, 0x10, 0x20, 0x30}, 1, 2, "", "", "", RK_NET, true, false, false},
      {{0x00, 0x03, 0x93, 0xAA, 0xBB, 0x01}, 23, 38, "Sinan-iPhone", "mDNS", "", 0, false, false, false},
      {{0x00, 0x00, 0xF0, 0x42, 0x42, 0x42}, 31, 6, "", "", "Samsung", RK_TV, false, false, false},
      {{0x00, 0x01, 0xE6, 0x55, 0x66, 0x77}, 40, 4, "HP-LaserJet-M110", "mDNS", "", 0, false, false, false},
      {{0x00, 0x02, 0xB3, 0x01, 0x02, 0x03}, 12, 3, "DESKTOP-SINAN", "NetBIOS", "", 0, false, false, false},
      {{0x7A, 0x11, 0x22, 0x33, 0x44, 0x55}, 44, 95, "", "", "", 0, false, false, true},
      {{0x00, 0x9E, 0xC8, 0x0A, 0x0B, 0x0C}, 51, 61, "", "", "", 0, false, false, false},
      {{0x00, 0x4B, 0x12, 0xD0, 0xD1, 0xD2}, 70, -1, "", "", "", 0, false, false, false},
  };
  g_rd.clear();
  for (auto& x : smp) {
    RadDev d;
    memcpy(d.mac, x.mac, 6);
    d.ip[0] = 192, d.ip[1] = 168, d.ip[2] = 1, d.ip[3] = x.last;
    d.rtt = x.rtt;
    d.host = x.host;
    d.via = x.via;
    d.product = x.product;
    d.skind = x.skind;
    d.gateway = x.gw;
    d.self = x.self;
    d.isNew = x.isNew;
    d.vendor = x.self ? -1 : hostVendor(d.mac);
    d.vkind = g_oui.kind(d.vendor);
    d.first = d.last = 1765560000;
    g_rd.push_back(d);
  }
  // sinyal (dinlenen paketlerden): modem -48, iPhone yaklaşıyor, Xiaomi uykuda
  const int8_t rs[] = {0, -48, -62, -55, -70, -58, -80, -74, 0};
  for (size_t i = 0; i < g_rd.size(); i++) {
    RadDev& d = g_rd[i];
    d.rssi = rs[i];
    d.seenMs = millis();
    d.heardMs = d.rssi ? millis() : 0;
    for (int k = 0; k < 12 && d.rssi; k++) radPushHist(d, (int8_t)(d.rssi + (i == 2 ? (k - 11) * 2 : (k % 2))));
  }
  g_rd[7].away = true, g_rd[7].heardMs = 0, g_rd[7].seenMs = millis() - 7 * 60000;
  g_rdLast = 1765560000;
}
// Örnek ev haritası: salon, mutfak, yatak odası, banyo, koridor; kart salonda
static VaneMap g_vm;
static bool g_vmOn = false, g_vlLinked = false;
static void hostSampleMap() {
  g_vm.clear();
  auto room = [](int x0, int y0, int x1, int y1, int r, const char* nm) {
    for (int y = y0; y <= y1; y++)
      for (int x = x0; x <= x1; x++) {
        bool edge = x == x0 || y == y0 || x == x1 || y == y1;
        uint8_t& c = g_vm.cell[y * VM_W + x];
        if (edge) {
          if ((c & 3) != VK_FLOOR) c = VK_WALL;
        } else c = VK_FLOOR | r << 4;
      }
    strncpy(g_vm.name[r - 1], nm, VM_NAME - 1);
  };
  room(2, 2, 18, 14, 1, "Salon");
  room(18, 2, 28, 10, 2, "Mutfak");
  room(2, 14, 14, 25, 3, "Yatak odası");
  room(14, 14, 20, 20, 4, "Banyo");
  room(18, 10, 32, 14, 5, "Koridor");
  // kapılar
  for (auto xy : {std::pair<int, int>{18, 6}, {8, 14}, {17, 14}, {22, 10}, {18, 12}}) g_vm.cell[xy.second * VM_W + xy.first] = VK_FLOOR;
  g_vm.cardX = 6, g_vm.cardY = 5;
  g_vm.fp[0] = -50, g_vm.fp[1] = -63, g_vm.fp[2] = -72, g_vm.fp[3] = -79, g_vm.fp[4] = -58;
  g_vm.ver = 3;
  g_vm.ok = true;
  g_vmOn = true;
}
static const VaneMap* vlMap() { return g_vmOn ? &g_vm : nullptr; }
static bool vlLinked() { return g_vlLinked; }
static int vlRoomOf(const RadDev& d) {
  if (!g_vmOn) return 0;
  if (d.self) return vmCardRoom(g_vm);
  if (!d.heardMs || d.away) return 0;
  return vmRoomFor(g_vm, d.rssi);
}
static void agLink(bool) {}
static int agOnline() {
  int n = 0;
  for (auto& d : g_rd) n += !d.self && !d.away;
  return n;
}
static bool agScan() {
  if (!g_wifi) {
    g_rdErr = "Wi-Fi'ye bağlı değil";
    return false;
  }
  g_rdErr = "";
  hostSampleRadar();
  g_rdProg = 0;
  return true;
}
static void agCancel() { g_rdProg = -1; }
static int agProgress() { return g_rdProg; }
static std::vector<RadDev>& agDevices() { return g_rd; }
static const OuiIndex& agOui() { return g_oui; }
static String agError() { return g_rdErr; }
static uint32_t agLastScan() { return g_rdLast; }
static bool agNotify() { return g_rdNotify; }
static void agSetNotify(bool on) { g_rdNotify = on; }
static int agNewSeen() { return g_rdNew; }
static int agDevCount() { return g_rd.size(); }
static void agOpen(bool on) {
  if (on) g_rdNew = 0, hostOuiLoad();
}
static void agRename(int i, const String& n) {
  if (i >= 0 && i < (int)g_rd.size()) g_rd[i].custom = n;
}
static void agForgetAll() {
  for (auto& d : g_rd) d.custom = "", d.isNew = false;
}
static String g_rdNear;
static bool agApproaching(String& who) {
  who = g_rdNear;
  return g_rdNear.length() > 0;
}
// Ek düğümler
static DnNode g_dn[4];
static int g_dnN = 0;
static int dnCount() { return g_dnN; }
static const DnNode* dnNode(int i) { return i >= 0 && i < g_dnN ? &g_dn[i] : nullptr; }
// Tilki avı: hesaplar gerçek (core/huntcalc.h), sinyal testten
static FoxHunt g_ht;
static uint8_t g_htOp = HT_OFF, g_htMac[6];
static int g_htStep = -1, g_htRssi = 0, g_htAz = -1;
static uint32_t g_htPk = 0;
static bool htStart(const uint8_t* mac, uint8_t op, bool) {
  memcpy(g_htMac, mac, 6);
  g_htOp = op;
  g_ht.reset();
  g_htStep = op == HT_TURN ? -1 : 0;
  return true;
}
static void htStop() { g_htOp = HT_OFF; }
static uint8_t htOpGet() { return g_htOp; }
static const FoxHunt& htGet() { return g_ht; }
static int htStepGet() { return g_htStep; }
static int htStepLeftMs() { return 800; }
static int htRssiNow() { return g_htRssi; }
static int htAzimuth() { return g_htAz; }
static uint32_t htPackets() { return g_htPk; }
#endif

#include "core/touch.h"
#include "os/calibrate.h"
#ifndef DX_MUSIC
#include "sys/market.h"  // gerçek kod: SD sahte kökte, ağ yok
#endif
static int g_wifiSetOff = -1;
static void wifiSetOff(bool off) { g_wifiSetOff = off; }
// Oturum geçişi (gerçeği: sys/session.h, music/music_main.cpp): istek yazılır, "yeniden başlar"
static int g_ssSwitch = -1;
static void ssSwitchTo(uint8_t s) {
  ssSetOnce(s);
  g_ssSwitch = s;
  sysRestart();
}
static String g_ssInfo = "Müzik yazılımı hazır";
static String ssOtherInfo() { return g_ssInfo; }

// ---------------------------------------------------------------------------
// Çıktı ve dokunma
// ---------------------------------------------------------------------------
extern bool g_ms_hook;
extern std::string g_sdroot, g_outdir;

// --- Önizleme SD yardımcıları (DAXEN_SD altında) ---
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>
static void sdMkdirs(const char* vp) {
  std::string p = g_sdroot;
  std::string v = vp;
  size_t i = 1;
  while (i <= v.size()) {
    size_t j = v.find('/', i);
    if (j == std::string::npos) j = v.size();
    p = g_sdroot + v.substr(0, j);
    mkdir(p.c_str(), 0755);
    i = j + 1;
  }
}
static void sdWrite(const char* vp, const char* text) {
  FILE* f = fopen((g_sdroot + vp).c_str(), "wb");
  if (!f) return;
  fputs(text, f);
  fclose(f);
}
static void sdRemoveTreeAbs(const std::string& p) {
  DIR* d = opendir(p.c_str());
  if (!d) {
    unlink(p.c_str());
    return;
  }
  while (dirent* e = readdir(d)) {
    std::string n = e->d_name;
    if (n == "." || n == "..") continue;
    sdRemoveTreeAbs(p + "/" + n);
  }
  closedir(d);
  rmdir(p.c_str());
}
static void sdRemoveTree(const char* vp) {
  if (g_sdroot.size() < 2 || !vp || vp[0] != '/' || !vp[1]) return;  // kök asla silinmez
  sdRemoveTreeAbs(g_sdroot + vp);
}

static void shot(const char* name) {
  char path[256];
  snprintf(path, sizeof path, "%s/%s.ppm", g_outdir.c_str(), name);
  FILE* f = fopen(path, "wb");
  fprintf(f, "P6 320 240 255\n");
  uint16_t* b = tft.buf();
  for (int i = 0; i < 320 * 240; i++) {
    uint16_t c = b[i];
    uint8_t px[3] = {(uint8_t)(((c >> 11) & 31) * 255 / 31), (uint8_t)(((c >> 5) & 63) * 255 / 63), (uint8_t)((c & 31) * 255 / 31)};
    fwrite(px, 1, 3, f);
  }
  fclose(f);
}
static void step(int ms) {
  for (int i = 0; i < ms; i += 20) {
    g_ms += 20;
    shellTick();
  }
}
static void tap(int x, int y) {
  shellTouch(true, x, y);
  g_ms += 30;
  shellTouch(true, x, y);
  g_ms += 60;
  shellTouch(false, 0, 0);
  g_ms += 50;
  shellTouch(false, 0, 0);
}
static void hold(int x, int y) {
  shellTouch(true, x, y);
  for (int i = 0; i < 40; i++) {
    g_ms += 20;
    shellTouch(true, x, y);
  }
  g_ms += 60;
  shellTouch(false, 0, 0);
  g_ms += 50;
  shellTouch(false, 0, 0);
}
static void drag(int x0, int y0, int x1, int y1) {
  shellTouch(true, x0, y0);
  for (int i = 1; i <= 10; i++) {
    g_ms += 20;
    shellTouch(true, x0 + (x1 - x0) * i / 10, y0 + (y1 - y0) * i / 10);
  }
  g_ms += 60;
  shellTouch(false, 0, 0);
  g_ms += 50;
  shellTouch(false, 0, 0);
}

static void setupState() {
  setenv("TZ", "<+03>-3", 1);
  tzset();
  mtx = xSemaphoreCreateRecursiveMutex();
  tft.init();
  tft.setRotation(1);
  tft.setSwapBytes(true);
  sprInit();
  themeApply();
  sdOk = true;
  packOpen();  // run.sh geçici SD'ye varlık paketini koyar
  cfg.dbUrl = "https://calisma-asistani-default-rtdb.europe-west1.firebasedatabase.app";
  cfg.apiKey = "AIzaSyB-örnekanahtar1234";
  cfg.email = "ornek@posta.com";
  cfg.password = "gizli";
  view.valid = true;
  view.date = todayStr();
  view.items = sampleItems();
  view.studiedMin = 125;
  view.goalMin = 300;
  view.streak = 12;
  view.examDays = 205;
  weather.valid = true;
  weather.temp = 9.4f;
  weather.code = 2;
  weather.isDay = false;
  netMsg = "Bulut bağlı (canlı)";
  cloudOk = true;
  bootReason = "Son açılış: yazılım (güncelleme) · önceki 21 sa 4 dk, en az 58 KB";
  wifiKnown.push_back({"EvAgi", "x"});
}

// Lua uygulamasını açar; izin penceresi çıkarsa "İzin ver"e basılmış sayılır
static void luaOpenOk(int i) {
  luaAppOpen(i);
  if (ov.kind == OV_DIALOG && ov.cb) {
    auto cb = ov.cb;
    ov = Overlay();
    cb(1);
  }
}
