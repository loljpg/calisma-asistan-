#pragma once
// Müzik oturumu (DX_MUSIC): bu yazılımda olmayan uygulamaların (Lua, Terminal, Infinity, Piyasa, hava,
// telefon, aktarım) öteki dosyaların kullandığı adlarının yerine geçenler. Ekranlarının yerinde
// "Araçlar" (apps/session.h) açılır.

// Lua uygulamaları (apps/lua.h): yok
#define LUA_APPS_DIR "/daxen/uygulamalar"
static bool luaScanned = false;
static void* LS = nullptr;
static bool luaFg = false;
static int luaPid = -1;
static int luaAppCount() { return 0; }
static String luaAppLabel(int) { return ""; }
static uint8_t luaAppIcon(int) { return I_CODE; }
static void luaAppOpen(int) { appOpen(&APP_SESSION); }
static void luaRemoveAsk(int) {}
static void luaInstall(const String&) { alertBox("Araçlar oturumunda", "Lua uygulamaları Araçlar oturumunda yüklenir ve çalışır."); }
// Gizli özellikler Lua ile çalışır (docs/gizli.md): bu oturumda yoklar, hiçbir şey başlamaz
static void gizliAc(const char*) {}
static void gizliDevFirst() {}

// Terminal (apps/terminal.h) ve Infinity (apps/bench.h)
static const App& APP_TERMINAL = APP_SESSION;
static void tlRun(const String&) {}
static bool bnBusy() { return false; }
