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

// --- Web sunucusu, ağ aracı ---
static bool webStart() { return false; }
static void webStop() {}
static bool webRunning() { return false; }
static String webCode() { return ""; }
static bool ndBusy() { return false; }
static bool agBusy() { return false; }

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
