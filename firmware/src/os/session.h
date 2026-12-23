#pragma once
// Oturumlar (docs/oturumlar.md): kart açılışta hangi yazılımla çalışacağını sorar.
//   Araçlar: bu sistemin tamamı (main.cpp): Wi-Fi araçları, Piyasa, testler, Lua, hava, telefon.
//   Müzik:   ayrı yazılım (music/music_main.cpp): SD'deki şarkılar Bluetooth kulaklığa, YKS sayacı,
//            oyunlar ve ortak uygulamalar. Klasik Bluetooth yığını Wi-Fi ile birlikte bir yazılım
//            yuvasına sığmadığı için ayrıdır; boştaki güncelleme yuvasından açılır.
//   Telefondan müzik: üçüncü yazılım (akis/akis_main.cpp): telefonun Wi-Fi'den yolladığı ses kulaklığa (docs/akis.md).
// Yazılımlar aynı ayarları, SD kartı ve kronometreyi paylaşır. Geçiş hep yeniden başlatmayla olur:
// istenen oturum NVS'ye bir kerelik yazılır, açılışta seçim sorulmadan o açılır.
// Bu dosya Araçlar ile Müzik'te aynıdır: kalıcı seçimler ve açılıştaki seçim ekranı.

enum Session : uint8_t { SS_TOOLS = 0, SS_MUSIC = 1, SS_FUTBOL = 2, SS_AKIS = 3 };  // Futbol: src/futbol (yalnız oyundan açılır)
#ifdef DX_MUSIC
static const uint8_t SS_SELF = SS_MUSIC;
#else
static const uint8_t SS_SELF = SS_TOOLS;
#endif
static const char* const SS_NAME[4] = {"Araçlar", "Müzik", "Futbol", "Telefondan müzik"};
static const uint32_t SS_ASK_MS = 5000;  // açılışta seçim süresi; dokunulmazsa son oturum
static bool getTouch(int& x, int& y);   // core/touch.h
static void ssSwitchTo(uint8_t s);      // istek yazılır, kart yeniden başlar (sys/session.h · music/music_main.cpp)
static String ssKindInfo(uint8_t s);    // öteki oturumun hazırlığı (ör. "Müzik yazılımı hazır")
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
static uint8_t ssLast() {
  uint8_t v = ssGet("son", SS_TOOLS);
  return v == SS_MUSIC || v == SS_AKIS ? v : (uint8_t)SS_TOOLS;
}
static bool ssAsk() { return ssGet("sor", 1) != 0; }  // açılışta sorulsun mu (Ayarlar → Sistem)
static void ssSetAsk(bool on) { ssPut("sor", on ? 1 : 0); }

// Bir kerelik: bir sonraki açılışta sormadan bu oturum (0xFF: yok). Okununca silinir.
static int ssTakeOnce() {
  uint8_t v = ssGet("gec", 0xFF);
  if (v != 0xFF) ssPut("gec", 0xFF);
  return v <= SS_AKIS ? v : -1;
}
static void ssSetOnce(uint8_t s) { ssPut("gec", s); }

// --- Açılıştaki seçim ekranı (çekirdek başlamadan, doğrudan çizilir) ---
static const int SS_BX = 20, SS_BW = 280, SS_BH = 44, SS_BY = 44, SS_BSTEP = 48;
static const uint8_t SS_ORDER[3] = {SS_MUSIC, SS_AKIS, SS_TOOLS};
static uint8_t ssIcon(uint8_t s) { return s == SS_MUSIC ? I_HEADPHONES : s == SS_AKIS ? I_PHONE : I_TERMINAL; }
static const char* ssSub(uint8_t s) {
  return s == SS_MUSIC ? "SD'deki şarkılar, YKS sayacı, oyunlar" : s == SS_AKIS ? "İstediğin şarkı ve radyo, Wi-Fi'den" : "Wi-Fi, Piyasa, testler, Lua, hava";
}

static void ssDrawBox(int i, bool hi) {
  uint8_t s = SS_ORDER[i];
  int y = SS_BY + i * SS_BSTEP;
  uint16_t bg = hi ? C_ACCBG : C_SURF;
  panel(SS_BX, y, SS_BW, SS_BH, bg, hi ? C_ACC : C_LINE);
  drawIcon(ssIcon(s), SS_BX + 13, y + 10, 24, hi ? C_ACC : C_TEXT, bg);
  text(SS_NAME[s], SS_BX + 50, y + 4, F_MD, C_TEXT, bg);
  text(ssSub(s), SS_BX + 50, y + 26, F_XS, C_TEXT2, bg);
}

// Seçim ekranı: dokunulan oturumu, süre dolarsa varsayılanı döner
static uint8_t ssChoose(uint8_t def, uint32_t ms) {
  fillBg(0, 0, SCR_W, SCR_H);
  text("Hangi oturum?", 160, 12, F_MD, C_TEXT, C_BG, TC_DATUM);
  for (int i = 0; i < 3; i++) ssDrawBox(i, def == SS_ORDER[i]);
  text(ssBootNote.length() ? ssBootNote : String("Oturumlar arası geçiş kartı yeniden başlatır"), 160, 198, F_XS,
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
      int pick = y >= SS_BY && (y - SS_BY) % SS_BSTEP < SS_BH ? (y - SS_BY) / SS_BSTEP : -1;
      if (pick >= 0 && pick < 3) {
        for (int i = 0; i < 3; i++) ssDrawBox(i, i == pick);
        delay(250);
        return SS_ORDER[pick];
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
  if (pick != ssLast() && pick != SS_FUTBOL) ssPut("son", pick);  // Futbol "son oturum" sayılmaz
  return pick;
}

static void ssAskSwitch(uint8_t s) {
  String body = s == SS_MUSIC ? "Kart yeniden başlar ve Müzik oturumu açılır: kulaklık, YKS sayacı, oyunlar. Wi-Fi ve telefon o "
                                "oturumda yok; kronometre ve ayarlar sürer."
                : s == SS_AKIS ? "Kart yeniden başlar. Telefondaki müzik ve internet radyosu Wi-Fi'den karta gelir, kulaklığa çalar. "
                                 "Telefonda Müzik Köprüsü uygulaması açık olmalı."
                              : "Kart yeniden başlar ve Araçlar oturumu açılır. Müzik durur; kronometre ve ayarlar sürer.";
  dialog(s == SS_AKIS ? String("Telefona geçilsin mi?") : String(SS_NAME[s]) + " oturumuna geçilsin mi?", body, {"Vazgeç", "Geç"}, [s](int c) {
    if (c == 1) ssSwitchTo(s);
  });
}
