#pragma once
// DAXEN VANE sistem katmanı · BOOT tuşu, ışıklar, ekran parlaklığı, ışık sensörü.
// main.cpp'den sırayla eklenir (tek çeviri birimi); kendinden önceki dosyalardaki tanımları kullanır.

// ============================================================================
// BOOT tuşu: kısa basış ekranı kapatır / açar (ekrana çift dokunuş da açar: os/home.h), 2 sn Ayarlar, 6 sn Wi-Fi ayarı
// ============================================================================
static void handleBoot() {
  static bool down = false;
  static uint32_t downAt = 0;
  static int stage = 0;
  bool pressed = digitalRead(PIN_BOOT) == LOW;
  if (pressed && !down) {
    down = true;
    downAt = millis();
    stage = 0;
    lastInteract = millis();
  } else if (pressed && down) {
    uint32_t held = millis() - downAt;
    if (stage == 0 && held > 2000) {
      stage = 1;
      sysWake();
      shellBoot(1);
      toast("Bırakma: 6 sn'de Wi-Fi ayarı açılır");
    } else if (stage == 1 && held > 6000) {
      stage = 2;
      shellBoot(2);
    }
  } else if (!pressed && down) {
    down = false;
    if (stage == 0 && millis() - downAt > 40) {
      if (scrOff) sysScreenOn();
      else sysScreenOff();
    }
  }
}

// ============================================================================
// Işıklar ve ekran parlaklığı
// ============================================================================
static void setLed(uint8_t r, uint8_t g, uint8_t b) {
  ledcWrite(1, 255 - r);  // LED'ler LOW'da yanar
  ledcWrite(2, 255 - g);
  ledcWrite(3, 255 - b);
}

static uint32_t ledOverrideUntil = 0;
static uint8_t ledOv[3];
static void sysLed(uint8_t r, uint8_t g, uint8_t b) {
  ledOv[0] = r;
  ledOv[1] = g;
  ledOv[2] = b;
  ledOverrideUntil = millis() + 400;
}
// Oyun: hemen yanar (servis 50 ms'de bir döner, beklemesin), ms sonra söner
static bool ledQuiet = false;  // oyun açık: durum ışığı (bulut, kronometre…) susar
static void sysLedQuiet(bool on) { ledQuiet = on; }
static void sysLedPulse(uint8_t r, uint8_t g, uint8_t b, uint16_t ms) {
  ledOv[0] = r;
  ledOv[1] = g;
  ledOv[2] = b;
  ledOverrideUntil = millis() + ms;
  setLed(r, g, b);
}
static bool sysLedBusy() { return ledQuiet || (int32_t)(ledOverrideUntil - millis()) > 0; }

// ============================================================================
// Hoparlör: SPEAK soketi (IO26 → kart üzerindeki ses yükselteci). Kartla hoparlör gelmez; takılırsa
// Ayarlar → Ekran → Hoparlör'den açılır. Kare dalga, LEDC kanal 4 (zamanlayıcı 2: ekran ışığı ve
// LED'lerinkinden ayrı). Kısık: dar darbe (temel bileşen ~18 dB düşük). Ses yokken uç LOW tutulur
// (yükseltecin girişi boşta vızıldamasın).
// ============================================================================
static bool spkOn = false;
static uint8_t spkBeeps = 0;  // kalan yarım adım (ses, sessizlik, ses, …)
static uint32_t spkNext = 0;
static void spkTone(uint16_t hz) {
  if (hz && cfg.speaker) {
    if (!spkOn) ledcSetup(4, hz, 10);
    ledcWriteTone(4, hz);
    if (!spkOn) ledcAttachPin(PIN_SPK, 4);
    if (cfg.speaker == 1) ledcWrite(4, 40);
    spkOn = true;
  } else if (spkOn) {
    ledcWrite(4, 0);
    ledcDetachPin(PIN_SPK);
    pinMode(PIN_SPK, OUTPUT);
    digitalWrite(PIN_SPK, LOW);
    spkOn = false;
  }
}
// Stylophone: dar darbe (~%12: vızıltılı, asıl çalgıya yakın; kısıkta ~%4). Frekans zamanlayıcı
// sıfırlanmadan değişir: titreşimdeki sık değişimler tıklamasın.
static void spkVoice(uint16_t hz) {
  if (!hz || !cfg.speaker) return spkTone(0);
  if (!spkOn) spkTone(hz);
  else ledcChangeFrequency(4, hz, 10);
  ledcWrite(4, cfg.speaker == 1 ? 40 : 123);
}
static void sysBeep(uint8_t n) {
  if (!cfg.speaker || !n) return;
  spkBeeps = n * 2;
  spkNext = 0;
}
static void spkTick() {  // ışık servisinden (50 ms)
  if (!spkBeeps) return;
  uint32_t ms = millis();
  if (spkNext && (int32_t)(ms - spkNext) < 0) return;
  spkBeeps--;
  spkTone(spkBeeps % 2 ? 2400 : 0);
  spkNext = ms + 200;
}

static void updateLeds() {
  spkTick();
  uint32_t ms = millis();
  if (ledOverrideUntil && (int32_t)(ledOverrideUntil - ms) > 0) {
    setLed(ledOv[0], ledOv[1], ledOv[2]);
    return;
  }
  ledOverrideUntil = 0;
  bool blinkFast = (ms / 250) % 2, blinkSlow = (ms / 700) % 2;
  bool ok;
  {
    Lock l;
    ok = cloudOk;
  }
  if (otaProgress >= 0) setLed(0, 0, blinkFast ? 60 : 0);
  else if (ledQuiet) setLed(0, 0, 0);
#ifndef DX_MUSIC
  else if (nbLedMode() == 1) setLed(blinkFast ? 255 : 0, 0, 0);  // Oda Nöbetçisi: hareket var
#endif
  else if (pomoBreak) setLed(0, 0, blinkSlow ? 50 : 0);
  else if (swRunning) setLed(0, 35, 0);
  else if (upcomingSoon) setLed(0, 0, blinkSlow ? 40 : 0);
  else if (!ok && hasCreds() && ms > 90000 && !DX_SEL(true, false)) setLed(25, 0, 0);  // müzik oturumunda bulut yok
#ifndef DX_MUSIC
  else if (nbLedMode() == 2) setLed((ms / 1400) % 2 ? 60 : 0, 0, 0);  // Oda Nöbetçisi: görülmemiş olay
#endif
  else setLed(0, 0, 0);
}

static bool isNightHour() {
  struct tm t;
  return localNow(t) && (t.tm_hour >= NIGHT_FROM || t.tm_hour < NIGHT_TO);
}

// Işık sensörü (GPIO34). Değer ne kadar yüksekse ortam o kadar karanlık.
static int sysLight() { return analogRead(PIN_LDR); }
static int sysLightPct() {
  int v = constrain(sysLight(), 0, 4095);
  return cfg.ldrInv ? v * 100 / 4095 : 100 - v * 100 / 4095;
}

static int blLevel = -1;
// Ekranı kapatır: ışık söner, panel görüntüyü keser. Kulaklık, müzik, odak sesi, sayaç ve alarm
// çalışmaya devam eder (yalnızca görüntü). BOOT ya da dokunuş açar; açan dokunuş hiçbir şeye basmaz.
static void sysScreenOff() {
  if (scrOff) return;
  scrOff = true;
  blLevel = 0;
  ledcWrite(0, 0);
  tft.writecommand(0x28);  // DISPOFF
  sysLog("ekran", "BOOT: ekran kapandı");
}
static void updateBacklight();
static void sysScreenOn() {
  if (!scrOff) return;
  scrOff = false;
  tft.writecommand(0x29);  // DISPON
  blLevel = -1;
  blDim = false;
  wakeUntil = millis() + 30000;  // gece kısıksa da 30 sn tam parlak
  updateBacklight();
}
static void sysSetBacklight(int level) {
  level = constrain(level, 4, 255);
  if (level != blLevel) {
    blLevel = level;
    ledcWrite(0, level);
  }
}

// Gece kısma (22:00-07:00, dokununca 30 sn açılır) ve ışığa göre parlaklık
static void updateBacklight() {
  if (scrOff) return;  // kapalıyken ışık sönük kalır
  static uint32_t lastLdr = 0;
  static float ldrAvg = -1;
  uint32_t ms = millis();
  int level = cfg.bright;
  if (cfg.autoBright) {
    if (ms - lastLdr > 500 || ldrAvg < 0) {
      lastLdr = ms;
      int v = sysLightPct();
      ldrAvg = ldrAvg < 0 ? v : ldrAvg * 0.85f + v * 0.15f;
    }
    // aydınlıkta seçilen parlaklık, karanlıkta %20'ye kadar iner (sensör az ışıkta da hassas)
    float t = constrain(ldrAvg / 60.f, 0.f, 1.f);
    level = (int)(cfg.bright * (0.2f + 0.8f * t));
  }
  bool dim = cfg.nightDim && isNightHour() && (int32_t)(ms - wakeUntil) > 0;
  blDim = dim;
  if (dim) level = std::min(level, 40);
  sysSetBacklight(level);
}

// Gece kısıkken ilk dokunuş yalnızca ekranı açar.
static bool sysWake() {
  if (scrOff) {
    sysScreenOn();
    return true;
  }
  bool wasDim = blDim;
  wakeUntil = millis() + 30000;
  if (wasDim) {
    blDim = false;
    sysSetBacklight(cfg.bright);
  }
  return wasDim;
}
