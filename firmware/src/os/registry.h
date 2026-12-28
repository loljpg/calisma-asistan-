#pragma once
// Uygulama listesi (AppId sırasıyla aynı) ve dosya açma yönlendirmesi.
#include "home.h"

#ifdef DX_DAXEN
#define APP_YKS APP_ODAK  // AID_YKS'nin yeri: Odak
#endif
#ifndef DX_MUSIC
static const App* const APP_TABLE[AID_COUNT] = {
    &APP_YKS,    &APP_NOTES,   &APP_FILES,  &APP_SETTINGS, &APP_TERMINAL, &APP_NETWORK, &APP_SYSINFO, &APP_TASKS,
    &APP_TRANSFER, &APP_CALC,  &APP_CLOCK,  &APP_WEATHER,  &APP_TODO,     &APP_GAMES,   &APP_PHOTOS,  &APP_READER,
    &APP_DRAW,   &APP_CARDS,   &APP_LIGHT,  &APP_STORE,    &APP_MARKET,  &APP_SENTRY,  &APP_RADAR,  &APP_SATOSHI,
    &APP_LOOK,   &APP_KLAVYE,
#ifdef DX_DAXEN
    &APP_DAXEN,
#endif
    &APP_SESSION, &APP_SESSION, &APP_SESSION, &APP_SESSION,  // Stylophone, Odak sesleri: müzik oturumunda (kulaklık)
};
#else
// Müzik oturumu: yalnızca dinlerken gerekenler (çalar, YKS, notlar, yapılacaklar, saat, oyunlar, ayarlar).
// Ötekilerin yerinde "Araçlar" ekranı (oraya geçişi önerir). Kimlikler iki oturumda aynı.
static const App* const APP_TABLE[AID_COUNT] = {
    &APP_YKS,     &APP_NOTES,   &APP_SESSION, &APP_SETTINGS, &APP_SESSION, &APP_SESSION, &APP_SYSINFO, &APP_SESSION,
    &APP_SESSION, &APP_SESSION, &APP_CLOCK,   &APP_SESSION,  &APP_TODO,    &APP_GAMES,   &APP_SESSION, &APP_SESSION,
    &APP_SESSION, &APP_SESSION, &APP_SESSION, &APP_SESSION,  &APP_SESSION, &APP_SESSION, &APP_SESSION, &APP_SESSION,
    &APP_LOOK,    &APP_SESSION, &APP_SESSION, &APP_PLAYER,  &APP_STYLO,   &APP_FOCUS,  // Nöbetçi, Radar, Satoshi, Klavye: Araçlar'da
};
#endif
static const App* const* appTable() { return APP_TABLE; }
static int appTableCount() { return AID_COUNT; }

#ifndef DX_MUSIC
// Dosyayı türüne göre uygun uygulamada açar (Dosyalar'dan, Notlar'dan)
static void openFileWith(const String& path) {
  String e = extOf(path);
  if (e == "jpg" || e == "jpeg" || e == "bmp" || e == "cizim") {
    phOpenPath = path;
    appOpenChild(&APP_PHOTOS);
  } else if (e == "lua" && !path.startsWith(LUA_APPS_DIR "/")) {  // başka klasördeki Lua dosyası: oku ya da yükle
    menu(baseName(path), {"Oku", "Uygulama olarak yükle"}, [path](int c) {
      if (c == 1) luaInstall(path);
      else if (c == 0) {
        rdOpenPath = path;
        appOpenChild(&APP_READER);
      }
    });
  } else if (e == "txt" || e == "md" || e == "csv" || e == "log" || e == "json" || e == "ini" || e == "lua") {
    if (path.startsWith(NOTES_DIR "/") && e == "txt") {
      appOpenChild(&APP_NOTES);
      edOpen(path);
    } else {
      rdOpenPath = path;
      appOpenChild(&APP_READER);
    }
  } else if (e == "el") {
    appOpenChild(&APP_NOTES);
    hwOpen(path);
  } else if (e == "bin") {
    alertBox("Yazılım dosyası", "firmware-" FW_VARIANT ".bin adıyla SD kartın köküne koyarsan açılışta yüklenir.");
  } else {
    toast("Bu dosya türü açılamıyor");
  }
}

static void openInReader(const String& path) {
  rdOpenPath = path;
  appOpenChild(&APP_READER);
}
#else
// Müzik oturumunda dosya gezgini ve okuyucu yok: notlar kendi dosyalarını açar
static void openInReader(const String&) {
  alertBox("Araçlar oturumunda", "Okuyucu Araçlar oturumunda; bu oturum yalnızca müzik dinlerken gerekenleri taşır.");
}
static void openFileWith(const String& path) { openInReader(path); }
#endif
