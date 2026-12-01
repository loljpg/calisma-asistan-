#pragma once
// Müzik oturumu (DX_MUSIC) sistem katmanı: bu yazılımda Wi-Fi, web sunucusu ve ağ aracı yok. Arayüzün
// çağırdığı adların yerine geçenler; geri kalan sistem katmanı Araçlar'la aynı dosyalardır
// (music/music_main.cpp). Kulaklık bağlantısı music/player.h'te.

// --- Wi-Fi ---
static void wifiScan() {}
static void wifiConnect(const String&, const String&) {}
static void wifiForget(const String&) {}
static void wifiDisconnect() {}
static bool wifiConnected() { return false; }
static String wifiSsid() { return ""; }
static String wifiIp() { return ""; }
static int wifiRssi() { return 0; }
static bool weatherSearch(const String&, std::vector<GeoHit>&) { return false; }

// --- Web sunucusu, ağ aracı ---
static bool webStart() { return false; }
static void webStop() {}
static bool webRunning() { return false; }
static String webError() { return "Dosya aktarımı Araçlar oturumunda"; }
static String webStatus() { return ""; }
static int webProgress() { return -1; }
static int webUploadCount() { return 0; }
static String webCode() { return ""; }
static bool ndStart(uint8_t, const String&, int) { return false; }
static bool ndBusy() { return false; }
static void ndCancel() {}
static String ndError() { return "Ağ araçları Araçlar oturumunda"; }
static void ndPoll() {}
static bool netLiveOpen() { return false; }
static void ndConnInfo(std::vector<String>&) {}
static void ndSaved(std::vector<String>&) {}

// --- Güncelleme ve yeniden başlatma ---
// Bu yazılım kendini hiç "sağlam" işaretlemez (çökerse kart Araçlar'a döner). Yeniden başlarken
// Araçlar'a bir kerelik "Müzik'e dön" bırakılır: kart Araçlar'dan geçip sormadan buraya döner.
static void sysRequestOta() {
  alertBox("Güncelleme", "Güncellemeler Araçlar oturumunda denetlenir; Müzik yazılımı onunla birlikte güncellenir.");
}
static void sysRestart() {
  uiSplash("Yeniden başlatılıyor…");
  sysLog("açılış", "kullanıcı yeniden başlattı");
  ssSetOnce(SS_MUSIC);
  plSave();
  plGuardOk();
  delay(400);
  ESP.restart();
}
