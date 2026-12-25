#pragma once
// Oturumlar (docs/oturumlar.md): kart açılışta hangi yazılımla çalışacağını sorar.
//   Araçlar: bu sistemin tamamı (main.cpp): Wi-Fi araçları, Piyasa, testler, Lua, hava, telefon.
//   Müzik:   ayrı yazılım (music/music_main.cpp): SD'deki şarkılar Bluetooth kulaklığa, YKS sayacı,
//            oyunlar ve ortak uygulamalar. Klasik Bluetooth yığını Wi-Fi ile birlikte bir yazılım
//            yuvasına sığmadığı için ayrıdır; boştaki güncelleme yuvasından açılır.
// İki yazılım aynı ayarları, SD kartı ve kronometreyi paylaşır. Geçiş hep yeniden başlatmayla olur:
// istenen oturum NVS'ye bir kerelik yazılır, açılışta seçim sorulmadan o açılır.
// Bu dosya iki yazılımda da aynıdır: kalıcı seçimler ve açılıştaki seçim ekranı.

// Futbol (src/futbol) ve Klavye (src/klavye) yalnız Araçlar'dan açılır, "son oturum" sayılmaz. 3: kaldırılan bir
// oturumun NVS'de kalmış olabilecek değeri, yeniden kullanılmaz.
enum Session : uint8_t { SS_TOOLS = 0, SS_MUSIC = 1, SS_FUTBOL = 2, SS_KLAVYE = 4 };
#ifdef DX_MUSIC
static const uint8_t SS_SELF = SS_MUSIC;
#else
static const uint8_t SS_SELF = SS_TOOLS;
#endif
static const char* const SS_NAME[5] = {"Araçlar", "Müzik", "Futbol", "", "Klavye"};
static const uint32_t SS_ASK_MS = 5000;  // açılışta seçim süresi; dokunulmazsa son oturum
static bool getTouch(int& x, int& y);   // core/touch.h
static void ssSwitchTo(uint8_t s);      // istek yazılır, kart yeniden başlar (sys/session.h · music/music_main.cpp)
static String ssOtherInfo();            // öteki oturumun hazırlığı (ör. "Müzik yazılımı hazır")
static String ssBootNote;               // açılışta seçim ekranında gösterilecek not (ör. müzik oturumu kapandı)
static void ssAppOpen();                // öteki oturumun ekranı (apps/session.h)

static uint8_t ssGet(const char* key, uint8_t def) {
  Lock l;
  prefs.begin("oturum", true);
  uint8_t v = prefs.getUChar(key, def);
  prefs.end();
  return v;
}
static void ssPut(const char* key, uint8_t v) {
  Lock l;
  prefs.begin("oturum", false);
  prefs.putUChar(key, v);
  prefs.end();
}
static uint8_t ssLast() { return ssGet("son", SS_TOOLS) == SS_MUSIC ? SS_MUSIC : SS_TOOLS; }
static bool ssAsk() { return ssGet("sor", 1) != 0; }  // açılışta sorulsun mu (Ayarlar → Sistem)
static void ssSetAsk(bool on) { ssPut("sor", on ? 1 : 0); }

// Bir kerelik: bir sonraki açılışta sormadan bu oturum (0xFF: yok). Okununca silinir.
static int ssTakeOnce() {
  uint8_t v = ssGet("gec", 0xFF);
  if (v != 0xFF) ssPut("gec", 0xFF);
  return v == SS_MUSIC ? SS_MUSIC : v == SS_TOOLS ? SS_TOOLS : v == SS_FUTBOL || v == SS_KLAVYE ? v : -1;
}
static void ssSetOnce(uint8_t s) { ssPut("gec", s); }

// --- Açılıştaki seçim ekranı (çekirdek başlamadan, doğrudan çizilir) ---
static const int SS_BX = 20, SS_BW = 280, SS_BH = 58, SS_BY0 = 58, SS_BY1 = 126;
static int ssBoxY(uint8_t s) { return s == SS_MUSIC ? SS_BY0 : SS_BY1; }

static void ssDrawBox(uint8_t s, bool hi) {
  int y = ssBoxY(s);
  uint16_t bg = hi ? C_ACCBG : C_SURF;
  panel(SS_BX, y, SS_BW, SS_BH, bg, hi ? C_ACC : C_LINE);
  drawIcon(s == SS_MUSIC ? I_HEADPHONES : I_SETTINGS, SS_BX + 14, y + 15, 28, hi ? C_ACC : C_TEXT, bg);
  text(SS_NAME[s], SS_BX + 56, y + 10, F_MD, C_TEXT, bg);
  text(s == SS_MUSIC ? "Kulaklık, YKS sayacı, oyunlar" : "Wi-Fi, Piyasa, testler, Lua, hava", SS_BX + 56, y + 34, F_XS, C_TEXT2, bg);
}

// Seçim ekranı: dokunulan oturumu, süre dolarsa varsayılanı döner
static uint8_t ssChoose(uint8_t def, uint32_t ms) {
  fillBg(0, 0, SCR_W, SCR_H);
  text("Hangi oturum?", 160, 20, F_MD, C_TEXT, C_BG, TC_DATUM);
  ssDrawBox(SS_MUSIC, def == SS_MUSIC);
  ssDrawBox(SS_TOOLS, def == SS_TOOLS);
  text(ssBootNote.length() ? ssBootNote : String("Oturumlar arası geçiş kartı yeniden başlatır"), 160, 196, F_XS,
       ssBootNote.length() ? C_ACC : C_TEXT3, C_BG, MC_DATUM);
  uint32_t t0 = millis();
  int lastLeft = -1;
  while (millis() - t0 < ms) {
    uint32_t left = (ms - (millis() - t0) + 999) / 1000;
    if ((int)left != lastLeft) {
      lastLeft = left;
      fillBg(0, 206, SCR_W, 34);
      tft.fillRect(60, 214, 200, 2, C_LINE);
      text(String(left) + " sn içinde dokunmazsan: " + SS_NAME[def], 160, 228, F_XS, C_TEXT2, C_BG, MC_DATUM);
    }
    tft.fillRect(60, 214, 200 * (millis() - t0) / ms, 2, C_ACC);
    int x, y;
    if (getTouch(x, y) && x >= SS_BX && x < SS_BX + SS_BW) {
      int pick = y >= SS_BY0 && y < SS_BY0 + SS_BH ? SS_MUSIC : y >= SS_BY1 && y < SS_BY1 + SS_BH ? SS_TOOLS : -1;
      if (pick >= 0) {
        ssDrawBox(SS_MUSIC, pick == SS_MUSIC);
        ssDrawBox(SS_TOOLS, pick == SS_TOOLS);
        delay(250);
        return pick;
      }
    }
    delay(20);
  }
  return def;
}

// Açılışta hangi oturum: bir kerelik istek > (sorulacaksa) seçim ekranı > varsayılan.
// def: varsayılan (verilmezse son oturum); force: "açılışta sor" kapalı olsa da sor (ör. müzik çöktü).
// Bir kerelik istek "gec": geçişi yapan yazılım yazar (Araçlar müziği açarken, Müzik Araçlar'a dönerken);
// açılan yazılım onu okuyup siler ve sormaz. ssOnceUsed: bu açılışta istek vardı.
static int ssOnceUsed = -1;
static uint8_t ssBootPick(int def = -1, bool force = false) {
  ssOnceUsed = ssTakeOnce();
  uint8_t d = def >= 0 ? (uint8_t)def : ssLast();
  uint8_t pick = ssOnceUsed >= 0 ? (uint8_t)ssOnceUsed : (ssAsk() || force) ? ssChoose(d, SS_ASK_MS) : d;
  if (pick != ssLast() && pick <= SS_MUSIC) ssPut("son", pick);  // Futbol ve Klavye "son oturum" sayılmaz
  return pick;
}

static void ssAskSwitch(uint8_t s) {
  String body = s == SS_MUSIC ? "Kart yeniden başlar ve Müzik oturumu açılır: kulaklık, YKS sayacı, oyunlar. Wi-Fi ve telefon o "
                                "oturumda yok; kronometre ve ayarlar sürer."
                              : "Kart yeniden başlar ve Araçlar oturumu açılır. Müzik durur; kronometre ve ayarlar sürer.";
  dialog(String(SS_NAME[s]) + " oturumuna geçilsin mi?", body, {"Vazgeç", "Geç"}, [s](int c) {
    if (c == 1) ssSwitchTo(s);
  });
}
