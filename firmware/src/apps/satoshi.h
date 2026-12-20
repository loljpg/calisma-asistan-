#pragma once
// Satoshi: öğrenme amaçlı Bitcoin solo kazısı (docs/satoshi.md). Hesap core/satcalc.h'de, havuz ve kazı
// görevleri sys/satoshi.h'de. Bu ekran durumu gösterir, ayarları alır ve nasıl çalıştığını anlatır.

enum SatView : uint8_t { SV_MAIN, SV_INFO };
static uint8_t satView = SV_MAIN, satInfoPage = 0;

static const char* const SAT_INFO_T[] = {"1 · Blok başlığı", "2 · Karma", "3 · Hedef ve zorluk", "4 · Havuz ve paylar", "5 · Şans"};
static const char* const SAT_INFO_B[] = {
    "Her Bitcoin bloğunun 80 baytlık bir başlığı var: sürüm, önceki bloğun karması, işlemlerin merkle kökü, zaman, "
    "zorluk (nbits) ve 4 baytlık nonce. Havuz başlığın parçalarını gönderir; kart coinbase işlemini ve merkle kökünü kendisi kurar.",
    "Kart başlığa bir nonce yazar ve iki kez SHA-256 uygular (SHA-256d). Çıkan 256 bitlik sayı rastgele görünür; önceden "
    "tahmin edilemez. Tek yol denemek: kart saniyede on binlerce nonce dener. Ekrandaki hız budur.",
    "Karma, ağın hedefinden küçükse blok bulunmuş olur. Zorluk, bunun ne kadar zor olduğunu söyler: zorluk 1, karmanın "
    "ilk 32 bitinin sıfır olması demek. Bugün ağ zorluğu yüz trilyonlar düzeyinde.",
    "Havuz, ağdan çok daha kolay bir pay zorluğu verir. Bu zorluğu geçen karmalar pay olarak gönderilir; havuz kartın "
    "gerçekten çalıştığını böyle görür. Solo havuzda ödül paylaşılmaz: blok bulursan tamamı girdiğin adrese gider.",
    "Bu hızla bir blok bulmak ortalama milyarlarca yıl sürer; her deneme bağımsızdır, piyango gibi. Asıl kazanç öğrenmek: "
    "'En iyi zorluk' kartın şimdiye kadar ne kadar yaklaştığını gösterir. Kart ısınabilir; durdurmak her zaman serbest.",
};
static const int SAT_INFO_N = 5;

static String satDur(uint32_t ms) {
  uint32_t m = ms / 60000;
  if (m < 60) return String(m) + " dk";
  if (m < 48 * 60) return String(m / 60) + " sa " + String(m % 60) + " dk";
  return String(m / 1440) + " gün";
}

static String satYears(double y) {
  if (y <= 0) return "—";
  if (y >= 1e9) return satShort(y / 1e9, 1) + " milyar yıl";
  if (y >= 1e6) return satShort(y / 1e6, 1) + " milyon yıl";
  return satShort(y, 0) + " yıl";
}

static void satDrawStats() {
  SatStats s;
  {
    Lock l;
    s = satSt;
  }
  fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  if (!satAddrOk(satCfg.addr) && !satRunning()) {
    emptyState(HDR_H, SCR_H - HDR_H - 50, I_BITCOIN, "Ödül adresi yok", "Ödül, bulunursa senin adresine gider");
    button(12, 196, 296, 36, "Adres gir", B_PRIMARY, I_KEYBOARD);
    return;
  }
  bool on = satRunning();
  // Hız
  // Büyük yazı tipinde yalnızca rakam var: birim ayrı
  double rv = on ? s.rate : 0;
  const char* unit = rv >= 1e6 ? "MH/s" : rv >= 1e3 ? "kH/s" : "H/s";
  char rb[16];
  snprintf(rb, sizeof rb, rv >= 1e3 ? "%.1f" : "%.0f", rv >= 1e6 ? rv / 1e6 : rv >= 1e3 ? rv / 1e3 : rv);
  for (char* p = rb; *p; p++)
    if (*p == '.') *p = ',';
  String r = rb;
  text(r, 12, HDR_H + 6, F_LG, on ? C_ACC : C_TEXT3, C_BG);
  text(unit, 12 + textW(r, F_LG) + 6, HDR_H + 14, F_SM, C_TEXT2, C_BG);
  const char* ph[] = {"Durdu", "Adres yok", "Wi-Fi yok", "Bağlanıyor", "Kazıyor", "Sorun"};
  String st = on ? String(ph[s.phase < 6 ? s.phase : 0]) : String("Durdu");
  if (on && s.phase == SAT_MINING) st += " · " + String(s.workers) + " çekirdek";
  text(fit(st, F_SM, 150), 308, HDR_H + 8, F_SM, s.phase == SAT_ERROR ? rgbn(220, 90, 80) : C_TEXT, C_BG, TR_DATUM);
  text(fit(on ? s.msg : satCfg.host, F_XS, 170), 308, HDR_H + 27, F_XS, C_TEXT3, C_BG, TR_DATUM);
  // Değerler
  String v[8][2] = {{"Denenen", satShort((double)s.hashes, 1)},
                    {"Paylar (kabul / ret)", String(s.accepted) + " / " + String(s.rejected)},
                    {"En iyi zorluk", satShort(s.best, 2)},
                    {"Tüm zamanlar", satShort(std::max(s.best, s.bestAll), 2)},
                    {"Havuz zorluğu", s.poolDiff > 0 ? satShort(s.poolDiff, 4) : String("—")},
                    {"Ağ zorluğu", s.netDiff > 0 ? satShort(s.netDiff, 1) : String("—")},
                    {"Blok", s.height ? String(s.height) : String("—")},
                    {"Süre", on ? satDur(millis() - s.startMs) : String("—")}};
  for (int i = 0; i < 8; i++) {
    int x = i % 2 ? 166 : 12, y = HDR_H + 42 + (i / 2) * 32;
    text(v[i][0], x, y, F_XS, C_TEXT3, C_BG);
    text(fit(v[i][1], F_MD, 142), x, y + 13, F_MD, C_TEXT, C_BG);
  }
  hline(12, 206, 296);
  String foot = s.blockFound ? String("Ağ zorluğunu geçen bir karma gönderildi! Havuzun sayfasına bak.")
                             : "Bu hızla bir blok ortalama " + satYears(satYearsPerBlock(s.netDiff, s.rate));
  if (!on) foot = "Başlatmak için oynat düğmesine bas. Nasıl çalıştığı kitap simgesinde.";
  else if (!s.blockFound && s.netDiff <= 0) foot = "Havuzdan iş bekleniyor…";
  text(fit(foot, F_XS, 296), 12, 214, F_XS, s.blockFound ? C_ACC : C_TEXT2, C_BG);
}

static void satDrawInfo() {
  fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  text(SAT_INFO_T[satInfoPage], 12, HDR_H + 8, F_MD, C_ACC, C_BG);
  int y = HDR_H + 38;
  for (const String& l : wrapText(SAT_INFO_B[satInfoPage], F_SM, 296, 8)) {
    text(l, 12, y, F_SM, C_TEXT, C_BG);
    y += 19;
  }
  for (int i = 0; i < SAT_INFO_N; i++) tft.fillCircle(160 - (SAT_INFO_N - 1) * 6 + i * 12, 226, 3, i == satInfoPage ? C_ACC : C_LINE);
}

static void satDraw(bool full) {
  if (full) {
    header(satView == SV_INFO ? "Nasıl çalışıyor" : "Satoshi");
    if (satView == SV_MAIN) {
      headerAction(0, satRunning() ? I_PAUSE : I_PLAY, satRunning());
      headerAction(1, I_SETTINGS);
      headerAction(2, I_BOOK);
    }
  }
  if (satView == SV_INFO) satDrawInfo();
  else satDrawStats();
}

static void satAskAddr() {
  textInput("Bitcoin adresi (bc1…, 1…, 3…)", satCfg.addr, [](const String& v) {
    String a = v;
    a.trim();
    if (!satAddrOk(a)) return alertBox("Geçersiz adres", "Ana ağ Bitcoin adresi olmalı (bc1q…, bc1p…, 1… ya da 3…). Bir harf bile yanlışsa kabul edilmez.");
    bool was = satRunning();
    if (was) satStop();
    {
      Lock l;
      satCfg.addr = a;
    }
    satSaveCfg();
    toast("Adres kaydedildi");
    if (was) satStart();
  }, false, 90);
}

static void satRestartIfRunning() {
  if (!satRunning()) return;
  satStop();
  satStart();
}

static void satSettings() {
  menu("Satoshi ayarları",
       {"Ödül adresi", "Havuz: " + satCfg.host, "İşçi adı: " + satCfg.worker, String("Açılışta başlat: ") + (satCfg.autoStart ? "Açık" : "Kapalı"),
        "Telefondan gir"},
       [](int c) {
         if (c == 0) return satAskAddr();
         if (c == 1)
           return menu("Havuz", {"public-pool.io (ücretsiz)", "solo.ckpool.org (%2 pay)", "Elle gir (adres:port)"}, [](int k) {
             if (k == 0) satCfg.host = "public-pool.io", satCfg.port = 21496;
             else if (k == 1) satCfg.host = "solo.ckpool.org", satCfg.port = 3333;
             else if (k == 2)
               return textInput("Havuz (adres:port)", satCfg.host + ":" + String(satCfg.port), [](const String& v) {
                 int c = v.lastIndexOf(':');
                 String h = c > 0 ? v.substring(0, c) : v;
                 int p = c > 0 ? v.substring(c + 1).toInt() : 3333;
                 h.trim();
                 if (!h.length() || p <= 0 || p > 65535) return alertBox("Geçersiz", "Örnek: public-pool.io:21496");
                 satCfg.host = h, satCfg.port = p;
                 satSaveCfg();
                 satRestartIfRunning();
               }, false, 60);
             else return;
             satSaveCfg();
             satRestartIfRunning();
             shellRedraw(true);
           });
         if (c == 2)
           return textInput("İşçi adı (havuz sayfasında görünür)", satCfg.worker, [](const String& v) {
             String w;
             for (size_t i = 0; i < v.length() && w.length() < 16; i++)
               if (isalnum((uint8_t)v[i]) || v[i] == '-' || v[i] == '_') w += v[i];
             satCfg.worker = w.length() ? w : String("daxen");
             satSaveCfg();
             satRestartIfRunning();
           }, false, 16);
         if (c == 3) {
           satCfg.autoStart = !satCfg.autoStart;
           satSaveCfg();
           toast(satCfg.autoStart ? "Kart açılınca kazı kendiliğinden başlar" : "Açılışta başlamaz");
           return;
         }
         if (c == 4) {
           if (!wifiConnected()) return alertBox("Wi-Fi gerekli", "Telefon ve kart aynı Wi-Fi ağında olmalı.");
           if (!webStart()) return alertBox("Bellek açılıyor", "Birkaç saniye sonra yeniden dene.");
           alertBox("Telefondan gir", "Telefonun tarayıcısında http://" + wifiIp() + "/satoshi adresini aç. Giriş kodu: " + webCode());
         }
       });
}

static void satToggle() {
  if (satRunning()) {
    satStop();
    toast("Kazı durdu");
  } else {
    String why;
    if (!satStart(&why)) return alertBox("Başlatılamadı", why);
    toast("Kazı başladı");
  }
  shellRedraw(true);
}

static void satTap(int x, int y) {
  if (y < HDR_H) {
    if (satView != SV_MAIN) return;
    int h = headerHit(x, y);
    if (h == 0) satToggle();
    else if (h == 1) satSettings();
    else if (h == 2) {
      satView = SV_INFO;
      satInfoPage = 0;
      shellRedraw(true);
    }
    return;
  }
  if (satView == SV_INFO) {
    satInfoPage = (satInfoPage + (x < 100 && satInfoPage ? SAT_INFO_N - 1 : 1)) % SAT_INFO_N;
    satDrawInfo();
    return;
  }
  if (!satAddrOk(satCfg.addr) && !satRunning() && y >= 190) satAskAddr();
}

static void satSwipe(int dir) {
  if (satView != SV_INFO) return;
  if (dir == SW_LEFT && satInfoPage + 1 < SAT_INFO_N) satInfoPage++;
  else if (dir == SW_RIGHT && satInfoPage > 0) satInfoPage--;
  else return;
  satDrawInfo();
}

static void satTick() {
  static uint32_t last = 0;
  if (satView != SV_MAIN || millis() - last < 1000) return;
  last = millis();
  satDrawStats();
}

static bool satBack() {
  if (satView != SV_MAIN) {
    satView = SV_MAIN;
    shellRedraw(true);
    return true;
  }
  return false;
}

static void satOpen() { satView = SV_MAIN; }

static const App APP_SATOSHI = {"Satoshi", "Satoshi", I_BITCOIN, satOpen, satDraw, satTap, nullptr, satSwipe, nullptr, satTick, satBack, nullptr};
