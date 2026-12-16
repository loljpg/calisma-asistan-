#pragma once
// Sistem çekirdeği ile arayüzün paylaştığı veri yapıları.
#include <Arduino.h>
#include <vector>

struct Item {
  String id, saat, ders, konu, durum;
  int dk = 0;
};

struct View {
  bool valid = false;
  String date;
  std::vector<Item> items;
  int studiedMin = 0, goalMin = 300, streak = 0, examDays = -1;
  long long updatedAt = 0;
};

// Gönderilmiş ama telefonun henüz işlemediği olaylar; ekranda hemen görünsün diye.
struct LocalEvent {
  String type, itemId, date;
  int sec = 0, dk = 0;
  long long at = 0;
};

// Open-Meteo: şimdiki durum, 24 saatlik ve 7 günlük tahmin
struct Weather {
  bool valid = false;
  float temp = 0, feels = 0, wind = 0;
  int code = 0, hum = 0;
  bool isDay = true;
  int days = 0;  // günlük tahmin sayısı (en fazla 7)
  int8_t dMax[7] = {}, dMin[7] = {};
  uint8_t dCode[7] = {}, dRain[7] = {}, dWday[7] = {};
  int hours = 0;  // saatlik tahmin sayısı (en fazla 24)
  int8_t hTemp[24] = {};
  uint8_t hCode[24] = {}, hRain[24] = {};
  uint8_t hHour0 = 0;  // ilk saatlik değerin saati
};

// Telefonla ortak kronometre: users/{uid}/device/timer (telefondaki logic.js sharedTimer ile aynı)
struct SharedTimer {
  bool on = false;
  String itemId, date, ders, konu, by;
  int dk = 0;
  long long startedAt = 0, acc = 0, rev = 0;  // startedAt: duvar saati (ms), duraklatıldıysa 0
};

struct Config {
  String dbUrl, apiKey, email, password;
  bool invert = DEFAULT_INVERT;
  bool calibrated = false, swapXY = false;
  int x1 = 400, x2 = 3480, y1 = 520, y2 = 3520;
  bool pomodoro = false;
  int bright = 255;         // ekran parlaklığı (16-255)
  bool nightDim = true;     // 22:00-07:00 arası ekran kısılır
  bool autoBright = false;  // ışık sensörüne göre parlaklık
  bool ldrInv = false;      // ışık sensörü okuması ters (aydınlıkta yüksek)
  uint8_t speaker = 0;      // SPEAK soketindeki hoparlör: 0 kapalı, 1 kısık, 2 yüksek (sys/power.h)
  String wCity = WEATHER_CITY;
  float wLat = 40.78f, wLon = 30.40f;
  bool lockOn = false;      // ekran kilidi (PIN gerekir)
  String rtok;              // bulut oturumunun yenileme anahtarı (şifre saklanmaz)
  uint16_t worldMask = 0x0141;  // Londra, Tokyo, New York  // Dünya saatleri: seçili şehirler (bit)
  // Görünüm (os/look.h)
  uint8_t theme = 0;        // vurgu rengi (ui/theme.h THEMES)
  uint8_t face = 0;         // ana ekran saati: 0 dijital, 1 analog, 2 ince
  uint8_t saver = 0;        // bekleme ekranı: 0 kapalı, 1 büyük saat, 2 analog, 3 kayan yazı, 4 resim/GIF
  uint8_t saverMin = 3;     // dokunulmadan kaç dakika sonra
  uint8_t tile = 0;         // ana ekranın sağ üstü: 0 hava, 1 Piyasa, 2 Nöbetçi, 3 Radar, 4 resim/GIF, 5 Lua
  uint8_t fx = 0;           // geçişler: hep kapalı (sys/store.h; kartta kasıyordu)
  bool iconColor = true;    // renkli uygulama simgeleri
  bool touchLed = false;    // dokununca LED: kaldırıldı
  bool tourDone = true;     // ilk açılış turu görüldü (yeni kartta false: sys/store.h)
  String saverText = "DAXEN VANE";
  String homeImg;           // SD'deki resim ya da GIF (kutucuk ve bekleme ekranı)
  String lnOrder;           // başlatıcıdaki sıra (uygulama adları, "|" ile)
  String lnFav;             // sık kullanılanlar (uygulama adları, "|" ile)
};

struct WifiNet {
  String ssid;
  int rssi = 0;
  bool secure = true;
  bool known = false;
};

// Kayıtlı Wi-Fi ağları (en fazla 5)
struct WifiCred {
  String ssid, pass;
};
