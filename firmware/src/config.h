#pragma once
#include <Arduino.h>

// ---------- Sürüm ----------
#ifndef FW_BUILD
#define FW_BUILD 0  // GitHub Actions derlerken çalıştırma numarasını yazar
#endif

#ifdef FW_VARIANT_ST7789
#define FW_VARIANT "cyd_st7789"
#define DEFAULT_INVERT false  // iki USB'li kartta doğru renkler ters çevirmeden geliyor
#else
#define FW_VARIANT "cyd"
#define DEFAULT_INVERT false
#endif

#define GITHUB_REPO "loljpg/calisma-asistan-"

// ---------- Oturum ----------
// DX_MUSIC: müzik oturumunun yazılımı (music/music_main.cpp, docs/oturumlar.md). DX_SEL(m, a): müzik
// oturumunda m, Araçlar'da a.
#ifdef DX_MUSIC
#define DX_SEL(m, a) (m)
#else
#define DX_SEL(m, a) (a)
#endif

// ---------- Hava durumu (Sakarya) ----------
#define WEATHER_CITY "Sakarya"
#define WEATHER_LAT "40.78"
#define WEATHER_LON "30.40"

// ---------- CYD pinleri ----------
#define PIN_BL 21          // ekran arka ışığı
#define PIN_LED_R 4        // RGB LED (LOW = yanar)
#define PIN_LED_G 16
#define PIN_LED_B 17
#define PIN_LDR 34         // ışık sensörü
#define PIN_SPK 26         // SPEAK soketi (kart üzerindeki yükselteç); hoparlör takılıysa bip (sys/power.h), yoksa LOW tutulur
#define PIN_BOOT 0         // BOOT butonu
#define PIN_I2C_SDA 22     // CN1 soketi: isteğe bağlı I2C hattı (DS3231 pilli saat, sys/rtc.h)
#define PIN_I2C_SCL 27
// Klima eklentisi (apps/klima.h, docs/klima.md): IR LED CN1'deki IO27'ye (pilli saatin SCL'si: ikisi birden
// takılmaz), IR alıcı P3'teki IO35'e (yalnız giriş; alıcının kendi çekme direnci var).
#define PIN_IR_TX 27
#define PIN_IR_RX 35
#define IR_RX_TIMER 2      // alıcının zaman aşımı sayacı; 3'ü çekirdek kullanıyor (os/kernel.h)

#define TOUCH_IRQ 36
#define TOUCH_MOSI 32
#define TOUCH_MISO 39
#define TOUCH_CLK 25
#define TOUCH_CS 33        // dokunmatik yazılımsal SPI ile okunur; VSPI SD kartın

#define SD_SCK 18          // SD kart yuvası (VSPI)
#define SD_MISO 19
#define SD_MOSI 23
#define SD_CS 5

// ---------- Ekran ----------
#define SCREEN_W 320
#define SCREEN_H 240

// RGB565 (kırparak; tasarım renkleri için ui/theme.h rgbn yuvarlar)
#define RGB(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))

// DAXEN VANE renkleri ui/theme.h'de (tek yerden yönetilir).
#define NIGHT_FROM 22  // otomatik temada gece başlangıcı (saat)
#define NIGHT_TO 7

// ---------- Zamanlama ----------
#define VIEW_EVERY_MS 30000UL
#define STATUS_EVERY_MS 60000UL
#define WEATHER_EVERY_MS (15UL * 60UL * 1000UL)
#define POMODORO_WORK_SEC (25 * 60)
#define TIMER_POLL_MS 10000UL      // canlı bağlantı yokken ortak kronometre bu aralıkla okunur
#define VIEW_POLL_LIVE_MS (5UL * 60UL * 1000UL)  // canlı bağlantı varken plan yine de ara sıra okunur
#define LONG_PRESS_MS 650

// ---------- Bluetooth (docs/bluetooth.md) ----------
