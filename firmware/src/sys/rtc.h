#pragma once
// DAXEN VANE sistem katmanı · Saat: elle ayar, saatin kaynağı ve isteğe bağlı DS3231 pilli saat.
// İki oturumda da aynıdır (Araçlar: main.cpp, Müzik: music/music_main.cpp).
//  - Kartın kendi saati yazılımla yeniden başlarken korunur, elektrik kesilince silinir.
//  - DS3231 takılıysa (CN1 soketi: SDA IO22, SCL IO27, 3,3 V, GND) açılışta saat yoksa ondan okunur;
//    internetten saat gelince (Araçlar) ve elle ayarlanınca ona yazılır. Pilli saat UTC tutar.
//  - I2C sürücüsü yalnızca okuyup yazarken açıktır (Wire.end): takılı değilse ne bellek ne uç harcanır.
// main.cpp'den sırayla eklenir (tek çeviri birimi); kendinden önceki dosyalardaki tanımları kullanır.
#include <Wire.h>
#ifndef DX_MUSIC
#include <esp_sntp.h>
#endif

#define DS_ADDR 0x68
static volatile bool clkNtpNew = false;

// 0x00–0x12 yazmaçları: saat (0–6), alarmlar, denetim (0x0E), durum (0x0F), sıcaklık (0x11–0x12)
static bool dsReadRegs(uint8_t r[19]) {
  if (!Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 100000)) return false;
  Wire.setTimeOut(20);
  bool ok = false;
  Wire.beginTransmission(DS_ADDR);
  Wire.write((uint8_t)0);
  if (Wire.endTransmission(false) == 0 && Wire.requestFrom(DS_ADDR, 19) == 19) {
    for (int i = 0; i < 19; i++) r[i] = Wire.read();
    ok = true;
  }
  Wire.end();
  return ok;
}
static void dsNoteTemp(const uint8_t r[19]) { dsTempQ = (int16_t)((int8_t)r[0x11] * 4 + (r[0x12] >> 6)); }

// Saati yazar; osilatörü pilde de çalışır bırakır (EOSC = 0) ve "durdu" işaretini (OSF) siler.
static bool dsWrite(time_t utc) {
  uint8_t r[19];
  if (!dsReadRegs(r)) return false;
  uint8_t w[7];
  dsEncode(utc, w);
  if (!Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 100000)) return false;
  Wire.setTimeOut(20);
  Wire.beginTransmission(DS_ADDR);
  Wire.write((uint8_t)0);
  Wire.write(w, 7);
  bool ok = Wire.endTransmission() == 0;
  Wire.beginTransmission(DS_ADDR);
  Wire.write((uint8_t)0x0E);
  Wire.write((uint8_t)(r[0x0E] & 0x7F));
  Wire.write((uint8_t)(r[0x0F] & 0x7F));
  ok = Wire.endTransmission() == 0 && ok;
  Wire.end();
  if (ok) {
    dsState = 1;
    dsNoteTemp(r);
  }
  return ok;
}

#ifndef DX_MUSIC
static void clkNtpCb(struct timeval*) { clkNtpNew = true; }  // lwIP görevinde: yalnızca işaret
#endif

// Açılışta, SD ve günlükten sonra, oturum seçiminden önce (Müzik'e saat bekletmeden geçilsin)
static void rtcBoot() {
  if (timeOk()) clkSrc = CLK_KEPT;
#ifndef DX_MUSIC
  sntp_set_time_sync_notification_cb(clkNtpCb);
#endif
  uint8_t r[19];
  if (!dsReadRegs(r)) {
    dsState = 0;
    return;
  }
  dsNoteTemp(r);
  time_t t;
  bool valid = !(r[0x0F] & 0x80) && dsDecode(r, t);
  dsState = valid ? 1 : 2;
  if (!valid) {
    sysLog("saat", "pilli saat takılı ama saati ayarsız (pil bitmiş ya da ilk kez takıldı)");
    return;
  }
  if (!timeOk()) {
    struct timeval tv = {t, 0};
    settimeofday(&tv, nullptr);
    clkSrc = CLK_RTC;
    sysLog("saat", "pilli saatten alındı: " + clkFormat(t));
  } else {
    long d = (long)(time(nullptr) - t);
    if (d > 2 || d < -2) sysLog("saat", "pilli saat " + String(d) + " sn farklı");
  }
}

// Elle ayar (Ayarlar → Sistem → Saat, ya da "saat yok" yazısına dokununca)
static bool clkSet(time_t utc) {
  struct timeval tv = {utc, 0};
  if (settimeofday(&tv, nullptr) != 0) return false;
  clkSrc = CLK_MANUAL;
  bool ds = dsWrite(utc);
  sysLog("saat", "elle ayarlandı: " + clkFormat(utc) + (ds ? ", pilli saate de yazıldı" : ""));
  dataDirty = true;
  return true;
}

// Saat servisinden (200 ms): internetten saat geldiyse pilli saate yazılır; dakikada bir sıcaklık okunur.
static void rtcTick() {
  static uint32_t lastTemp = 0;
  if (clkNtpNew) {
    clkNtpNew = false;
    bool first = clkSrc != CLK_NTP;
    clkSrc = CLK_NTP;
    if (dsState >= 1 && dsWrite(time(nullptr)) && first) sysLog("saat", "internetten alındı, pilli saate yazıldı");
  }
  if (dsState == 1 && millis() - lastTemp > 60000) {
    lastTemp = millis();
    uint8_t r[19];
    if (dsReadRegs(r)) dsNoteTemp(r);
  }
}
