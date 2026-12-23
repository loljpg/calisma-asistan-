#pragma once
// DAXEN VANE sistem katmanı · Yazılım indirme: core/fetchplan.h motorunun kart tarafı.
// main.cpp'den sırayla eklenir (tek çeviri birimi; sys/session.h'den sonra); ağ görevinde çalışır.
//
// Eskiden oturum yazılımı yalnızca açılışta, Araçlar'ın ağ döngüsü henüz çalışmazken, tek denemede iniyordu:
// Wi-Fi 23 saniyede bağlanamazsa (kart o an yalnızca sürücünün son ağını deniyordu) ya da bağlantı bir kez
// koparsa iş baştan başlıyordu. Artık Araçlar çalışırken iner: Wi-Fi'yi ağ görevi yönetir, kopan indirme
// kaldığı yerden sürer, yer NVS'de durur (kart kapansa da). Aynı motor Araçlar'ın kendi güncellemesini de
// indirir (sys/net.h checkOta).
//
// Yazma doğrudan boştaki yuvaya: 64 KB'lık blok başında silinir (Update kitaplığı gibi), 4 KB'lık parçalarla
// yazılır. Bitince esp_partition_get_sha256 görüntünün tamamını kendi SHA-256 özetiyle doğrular; özet
// tutmazsa baştan inilir. Yarım görüntü açılış yuvası yapılmaz.

static FtJob ftJ;     // yalnızca işi yürüten görev dokunur
static FtJob ftSnap;  // ekranın gördüğü kopya (Lock)
static volatile bool ftOn = false, ftStopReq = false, ftQuiet = false, ftBusyNow = false, ftUpBusy = false;
static volatile uint8_t ftReq = 0;       // arayüzün isteği: 1 + oturum türü (ftTakeReq)
static volatile bool ftReqQuiet = false;
static volatile bool ftLow = false;      // çalışırken bellek yetmedi: yeniden başlatıp indirmek önerilir
static volatile bool ftOtaReady = false; // Araçlar'ın yeni sürümü yuvada, yeniden başlayınca açılır
static volatile int ftOtaPend = 0;       // açılışta yarım kalan Araçlar güncellemesi (arka planda sürer)
static volatile uint32_t ftNextAt = 0;
static uint32_t ftRoomSince = 0;
static uint8_t ftBadImg = 0;
static void (*ftDraw)(const FtJob& j) = nullptr;  // açılışta: ilerleme doğrudan çizilir

struct FtMark {  // NVS "oturum"/"dl"
  int32_t kind, build;
  uint32_t off, size, addr;  // addr: hangi yuvaya yazılıyordu
};
static uint32_t ftSlotAddr() {
  const esp_partition_t* p = esp_ota_get_next_update_partition(nullptr);
  return p ? p->address : 0;
}
static void ftForget() {
  Lock l;
  prefs.begin("oturum", false);
  if (prefs.isKey("dl")) prefs.remove("dl");
  prefs.end();
}
static void ftPersist(const FtJob& j) {
  FtMark m = {j.kind, j.build, j.off, j.size, ftSlotAddr()};
  Lock l;
  prefs.begin("oturum", false);
  prefs.putBytes("dl", &m, sizeof m);
  prefs.end();
}
static void ftLoad(FtJob& j, uint8_t kind, int build) {
  j = FtJob();
  j.kind = kind;
  j.build = build;
  FtMark m = {};
  size_t n;
  {
    Lock l;
    prefs.begin("oturum", true);
    n = prefs.isKey("dl") ? prefs.getBytes("dl", &m, sizeof m) : 0;
    prefs.end();
  }
  if (n == sizeof m && m.kind == kind && m.build == build && m.addr == ftSlotAddr() && m.off <= m.size && m.off % FT_CHUNK == 0) {
    j.off = m.off;
    j.size = m.size;
  }
}
static void ftShow(const FtJob& j) {
  {
    Lock l;
    ftSnap.kind = j.kind, ftSnap.build = j.build, ftSnap.off = j.off, ftSnap.size = j.size, ftSnap.stage = j.stage;
    ftSnap.fails = j.fails, ftSnap.drops = j.drops, ftSnap.rate = j.rate, ftSnap.sub = j.sub;
    ftSnap.err = j.err;
  }
  if (ftDraw) ftDraw(j);
}
static FtJob ftGet() {
  Lock l;
  return ftSnap;
}
static bool ftActive() { return ftOn || ftUpBusy || ftReq; }
static bool ftLowMem() { return ftLow; }

static String ftUrlOf(uint8_t kind, int build) {
  return "https://github.com/" GITHUB_REPO "/releases/download/fw-v" + String(build) + "/" +
         ssFileName(kind);
}

static bool ftSlotPut(const esp_partition_t* p, uint32_t off, const uint8_t* b, uint32_t n, String& why) {
  if (off == 0 && b[0] != 0xE9) {
    why = "dosya bir ESP32 yazılımı değil";
    return false;
  }
  const uint32_t BLK = 64 * 1024;
  esp_err_t e = ESP_OK;
  if (off % BLK == 0) e = esp_partition_erase_range(p, off, std::min<uint32_t>(BLK, p->size - off));
  if (e == ESP_OK) e = esp_partition_write(p, off, b, n);
  if (e != ESP_OK) why = esp_err_to_name(e);
  return e == ESP_OK;
}

struct FtDev : FtIo {
  const esp_partition_t* part;
  std::unique_ptr<WiFiClientSecure> c;
  std::unique_ptr<HTTPClient> h;
  explicit FtDev(const esp_partition_t* p) : part(p) {}
  ~FtDev() override { shut(); }
  bool online() override { return WiFi.status() == WL_CONNECTED; }
  bool room() override {
    // mbedTLS: 17 KB'lık alım tamponu tek parça, gönderim ve el sıkışmayla birlikte ~42 KB
    uint32_t fr = ESP.getFreeHeap(), mb = ESP.getMaxAllocHeap();
    if (fr >= 50000 && mb >= 24000) return true;
    why = "Bellek yetmiyor (" + String(fr / 1024) + " KB boş, en büyük parça " + String(mb / 1024) + " KB)";
    String run = memRunningNames(memRunning());
    if (run.length()) why += "; açık: " + run;
    return false;
  }
  int get(const String& u, uint32_t from) {
    shut();
    int sl = u.indexOf('/', 8);
    String host = u.substring(8, sl);
    IPAddress ip;
    if (!WiFi.hostByName(host.c_str(), ip)) {
      why = host;
      return -100;
    }
    c.reset(new (std::nothrow) WiFiClientSecure());
    h.reset(new (std::nothrow) HTTPClient());
    if (!c || !h) {
      why = "bellek yetmedi";
      return -1;
    }
    c->setCACertBundle(OTA_ROOTS);
    c->setHandshakeTimeout(40);
    h->setReuse(false);
    h->setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
    h->setConnectTimeout(12000);
    h->setTimeout(15000);
    if (!h->begin(*c, u)) {
      why = "adres okunamadı";
      return -1;
    }
    h->setUserAgent("daxen-vane");
    static const char* const K[] = {"Content-Range"};
    h->collectHeaders((const char**)K, 1);
    if (from) h->addHeader("Range", "bytes=" + String(from) + "-");
    uint32_t t0 = millis();
    int code = h->GET();
    if (code < 0) {
      why = tlsError(*c);
      if (!why.length()) why = HTTPClient::errorToString(code) + " (" + String(code) + ")";
    }
    sysLog("indirme", host + ": " + String(code) + (code < 0 ? " " + why : String("")) + " · " + String(millis() - t0) + " ms · " +
                          String(ESP.getFreeHeap() / 1024) + " KB boş");
    return code;
  }
  int find(const FtJob& j, String& url) override {
    int code = get(ftUrlOf(j.kind, j.build), 0);
    if (code == 301 || code == 302 || code == 303 || code == 307 || code == 308) {
      url = h->getLocation();
      if (!url.startsWith("https://")) url = "";
      code = 302;
    }
    return code;
  }
  int open(const String& url, uint32_t from, uint32_t& start, uint32_t& total) override {
    int code = get(url, from);
    if (code == 200) {
      start = 0;
      total = std::max(0, h->getSize());
    } else if (code == 206 && !ftParseRange(h->header("Content-Range"), start, total)) {
      total = 0;
    }
    return code;
  }
  int read(uint8_t* b, int n) override {
    if (!c) return -1;
    int a = c->available();
    if (a < 0) return -1;
    if (a == 0) return c->connected() ? 0 : -1;
    int r = c->read(b, n);
    return r < 0 ? -1 : r;
  }
  void shut() override {
    if (h) h->end();
    if (c) c->stop();
    h.reset();
    c.reset();
  }
  bool put(uint32_t off, const uint8_t* b, uint32_t n) override { return ftSlotPut(part, off, b, n, why); }
  void save(const FtJob& j) override { ftPersist(j); }
  bool yield() override {
    return ftStopReq || ftUpBusy || wifiScanReq || wifiConnReq || (ftQuiet && millis() - lastInteract < 4000);
  }
  void show(const FtJob& j) override { ftShow(j); }
  uint32_t now() override { return millis(); }
  void nap(uint32_t ms) override { vTaskDelay(std::max<uint32_t>(1, pdMS_TO_TICKS(ms))); }
};

static void ftSub(int pct) {
  ftJ.sub = pct;
  ftShow(ftJ);
}

// Yuvadaki dosya tamam mı: özet, işaret, model, sürüm; oturumsa SD kopyası ve yuva kaydı
static bool ftFinish(const esp_partition_t* p, uint32_t size) {
  ftJ.stage = FT_VERIFY;
  ftJ.sub = 0;
  ftShow(ftJ);
  uint8_t sha[32];
  if (esp_partition_get_sha256(p, sha) != ESP_OK) {
    ftForget();
    ftJ.off = ftJ.size = 0;
    ftJ.err = "İndirilen dosya bozuk (özeti tutmadı)";
    return false;
  }
  if (ftJ.kind == SS_TOOLS) {
    String v;
    int b = -1;
    if (!ssScanSlot(p, size, "CSFW:", v, b, nullptr, ftSub) || v != FW_VARIANT || b != ftJ.build) {
      ftForget();
      ftJ.off = ftJ.size = 0;
      ftJ.err = "İndirilen dosya bu karta uymuyor (" + v + ", " + String(b) + ")";
      return false;
    }
    esp_err_t e = esp_ota_set_boot_partition(p);
    if (e != ESP_OK) {
      ftJ.err = "Yeni sürüm açılış yuvası yapılamadı: " + String(esp_err_to_name(e));
      return false;
    }
    ftForget();
    ftOtaReady = true;
  } else {
    ssKind = ftJ.kind;
    if (sdOk) ftJ.stage = FT_COPY;
    ftShow(ftJ);
    if (!ssCheckAndCache(p, size, ftSub)) {
      ftForget();
      ftJ.off = ftJ.size = 0;
      ftJ.err = ssErr;
      return false;
    }
    ssMarkSlot(p);
    ftForget();
  }
  ftJ.stage = FT_READY;
  ftJ.err = "";
  ssInfoStale = true;
  ftShow(ftJ);
  sysLog("indirme", (ftJ.kind == SS_TOOLS ? "Araçlar fw-v" + String(ftJ.build) : ssKN()) + " yazılımı hazır (" + ftBytes(size) + ", " +
                        String(ftJ.drops) + " kopma)");
  return true;
}

// Tek bağlantılık adım. Dönüş: FTR_DONE'da yuva hazır.
static FtResult ftStep() {
  const esp_partition_t* p = esp_ota_get_next_update_partition(nullptr);
  uint8_t* buf = p ? (uint8_t*)malloc(FT_CHUNK) : nullptr;
  if (!buf) {
    ftJ.err = p ? "Bellek yetmiyor" : "Güncelleme yuvası bulunamadı";
    ftJ.stage = p ? FT_ROOM : FT_FAILED;
    ftShow(ftJ);
    return p ? FTR_YIELD : FTR_FAIL;
  }
  ftBusyNow = true;
  netPhase = "yazılım indirme";
  esp_ota_mark_app_valid_cancel_rollback();  // doğrulanmamış yazılım yuvayı silemez
  FtResult r;
  {
    FtDev io(p);
    r = ftAttempt(io, ftJ, buf, p->size);
  }
  free(buf);
  if (r == FTR_DONE && !ftFinish(p, ftJ.size)) {
    r = ftJ.off == 0 && ++ftBadImg < 3 ? FTR_RETRY : FTR_FAIL;
    if (r == FTR_FAIL) ftJ.stage = FT_FAILED;
    ftShow(ftJ);
  }
  if (r == FTR_RETRY || r == FTR_FAIL) sysLog("indirme", ftJ.err + " · " + ftBytes(ftJ.off) + " · hata " + String(ftJ.fails));
  netPhase = "boşta";
  ftBusyNow = false;
  return r;
}

static void ftOff() {
  ftOn = false;
  netHold &= ~HOLD_FETCH;
  ftRoomSince = 0;
}

// Arayüzden (ya da ağ görevinden): indirme isteği. İşi ağ görevi başlatır (ftTakeReq); ekran hemen durumu görür.
// quiet: arka planda, kullanıcı dokununca bekler
static void ftStart(uint8_t kind, bool quiet) {
  {
    Lock l;
    if (!(ftOn && ftSnap.kind == kind)) {
      ftSnap = FtJob();
      ftSnap.kind = kind;
      ftSnap.stage = WiFi.status() == WL_CONNECTED ? FT_FIND : FT_WIFI;
    }
  }
  ftLow = false;
  ftReqQuiet = quiet;
  ftReq = 1 + kind;
}
static void ftStop() {
  ftReq = 0;
  ftStopReq = true;
  Lock l;
  ftSnap.stage = FT_IDLE;
}
static void ftTakeReq() {
  if (ftStopReq) {
    ftStopReq = false;
    if (ftOn) {
      if (ftJ.off) ftPersist(ftJ);
      sysLog("indirme", "durduruldu: " + ftBytes(ftJ.off));
      ftOff();
      ftJ.stage = FT_IDLE;
      if (!ftReq) ftShow(ftJ);
    }
  }
  uint8_t rq = ftReq;
  if (!rq) return;
  ftReq = 0;
  uint8_t kind = rq - 1;
  if (ftOn && ftJ.kind == kind) {  // zaten iniyor: arka plandaysa öne alınır, bekleme atlanır
    ftQuiet = ftQuiet && ftReqQuiet;
    ftNextAt = millis();
    ftShow(ftJ);
    return;
  }
  if (ftOn && ftJ.off) ftPersist(ftJ);
  ftLoad(ftJ, kind, kind == SS_TOOLS ? (int)ftOtaPend : FW_BUILD);
  ftJ.stage = WiFi.status() == WL_CONNECTED ? FT_FIND : FT_WIFI;
  ftBadImg = 0;
  ftQuiet = ftReqQuiet;
  ftRoomSince = 0;
  ftNextAt = millis();
  ftOn = true;
  ftShow(ftJ);
  sysLog("indirme", String(SS_NAME[kind]) + " fw-v" + String(ftJ.build) + (ftQuiet ? " arka planda" : "") +
                        (ftJ.off ? ", kaldığı yerden: " + ftBytes(ftJ.off) : String(" baştan")));
}

// Araçlar güncellenince boştaki yuva yeni yazılımla dolar ve müzik yazılımı gider. Müzik'i kullanan biri için
// yeni sürümünki kart boştayken kendiliğinden iner: sonraki geçiş indirme beklemez.
static void ftPrefetch() {
  static uint8_t tries = 0;
  static uint32_t nextAt = 120000;
  static int8_t need = -1;
  if (FW_BUILD == 0 || tries >= 3 || (int32_t)(millis() - nextAt) < 0 || netHold || millis() - lastInteract < 45000 || ftUpBusy) return;
  nextAt = millis() + 60000;
  if (ftOtaPend && !ftOtaReady) {
    tries++;
    nextAt = millis() + 900000;
    ftStart(SS_TOOLS, true);
    return;
  }
  if (ftOtaReady || !sdOk || satRunning() || ESP.getFreeHeap() < 60000) return;
  if (need < 0) {
    bool used[2];  // müzik, telefondan müzik
    {
      Lock l;
      prefs.begin("muzik", true);
      used[0] = prefs.isKey("yol") || prefs.isKey("kul");
      prefs.end();
      prefs.begin("akis", true);
      used[1] = prefs.isKey("key");
      prefs.end();
    }
    need = 0;
    uint8_t first = ssLast() == SS_AKIS ? 1 : 0;
    bool keep = ssSlotReady(SS_FUTBOL);  // yuvadakinin SD'de kopyası yoksa üstüne yazılmaz
    for (int i = 0; i < 2; i++) keep = keep || (ssSlotReady(i ? SS_AKIS : SS_MUSIC) && ssSdBuild(i ? SS_AKIS : SS_MUSIC) != FW_BUILD);
    for (int i = 0; i < 2 && !need && !keep; i++) {
      uint8_t k = first ^ i;
      if (used[k] && ssSdBuild(k ? SS_AKIS : SS_MUSIC) != FW_BUILD) need = k ? SS_AKIS : SS_MUSIC;
    }
  }
  if (!need) return;
  tries++;
  uint8_t kind = need;
  need = -1;
  nextAt = millis() + 900000;
  ftStart(kind, true);
}

// Ağ görevinin döngüsünden, Wi-Fi bağlıyken. true: iş sürüyor, bulut ve ötekiler bu turda bekler
static bool ftPump() {
  if (ftUpBusy) return true;
  ftTakeReq();
  if (!ftOn) {
    ftPrefetch();
    return false;
  }
  if (ftQuiet && millis() - lastInteract < 15000) {
    netHold &= ~HOLD_FETCH;
    return false;
  }
  netHold |= HOLD_FETCH;
  if ((int32_t)(millis() - ftNextAt) < 0) return true;
  liveClose();
  FtResult r = ftStep();
  switch (r) {
    case FTR_DONE:
      if (ftJ.kind == SS_TOOLS) notify(I_UPDATE, "fw-v" + String(ftJ.build) + " indi: yeniden başlatınca kurulur");
      ftOff();
      break;
    case FTR_FAIL: ftOff(); break;
    case FTR_RETRY:
      ftNextAt = millis() + ftBackoff(ftJ.fails);
      if (ftQuiet && ftJ.fails >= 4) ftOff();  // arka planda ısrar etmez; yer duruyor
      break;
    case FTR_YIELD:
      ftNextAt = millis() + (ftJ.stage == FT_ROOM ? 1500 : 200);
      if (ftJ.stage != FT_ROOM) {
        ftRoomSince = 0;
      } else if (!ftRoomSince) {
        ftRoomSince = millis();
      } else if (millis() - ftRoomSince > 20000) {
        ftLow = true;
        ftJ.stage = FT_FAILED;
        ftShow(ftJ);
        sysLog("indirme", ftJ.err);
        ftOff();
      }
      break;
  }
  return true;
}
// Wi-Fi yokken: ekran bunu görsün (bağlanmayı ağ görevi sürdürür)
static void ftOffline() {
  if (ftUpBusy) return;
  ftTakeReq();
  if (!ftOn || ftJ.stage == FT_WIFI) return;
  ftJ.stage = FT_WIFI;
  ftShow(ftJ);
}

// Açılışta (ağ görevinde, bellek boşken): iş bitene, hakkı bitene ya da idleMs boyunca ilerlemeyene dek sürer
static bool ftBootRun(uint8_t kind, int build, uint32_t idleMs, void (*draw)(const FtJob&)) {
  ftLoad(ftJ, kind, build);
  ftBadImg = 0;
  ftQuiet = false;
  ftStopReq = false;
  ftDraw = draw;
  if (ftJ.off) sysLog("indirme", "kaldığı yerden: " + ftBytes(ftJ.off));
  uint32_t lastOff = ftJ.off, lastAt = millis(), kick = millis();
  bool ok = false;
  for (;;) {
    FtResult r = ftStep();
    if (r == FTR_DONE) {
      ok = true;
      break;
    }
    if (r == FTR_FAIL) break;
    if (ftJ.off != lastOff) lastOff = ftJ.off, lastAt = millis();
    if (millis() - lastAt > idleMs) break;
    if (WiFi.status() != WL_CONNECTED && millis() - kick > 8000) {
      kick = millis();
      WiFi.reconnect();
    }
    delay(r == FTR_RETRY ? std::min<uint32_t>(ftBackoff(ftJ.fails), 5000) : 300);
  }
  ftDraw = nullptr;
  return ok;
}

// Araçlar'ın kendi güncellemesi (sys/net.h checkOta). Yarım kalırsa yeri durur, açılıştan sonra arka planda sürer
static bool ftOtaRun(int build, String& err) {
  ftOtaPend = build;
  if (ftBootRun(SS_TOOLS, build, 45000, [](const FtJob& j) {
        otaProgress = j.stage == FT_VERIFY ? 100 : ftPct(j);
        uiOtaProgress();
      }))
    return true;
  err = ftJ.err.length() ? ftJ.err : ftLine(ftJ);
  if (ftJ.off) err += " · " + ftBytes(ftJ.off) + " indi, oradan sürecek";
  return false;
}

// Bellek yetmediğinde: kart yeniden başlar, oturum yazılımını açılışta (bellek boşken) indirir
static void ftRestartFetch(uint8_t kind) {
  ssPut("hzr", kind);
  sysRestart();
}
static void ftBootFetchJob() {
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) delay(100);
  ftBootRun(ssKind, FW_BUILD, 60000, [](const FtJob& j) {
    ssProgress(ssKN() + (j.stage == FT_COPY ? " oturumu SD karta kaydediliyor" : j.stage == FT_VERIFY ? " oturumu denetleniyor" : " oturumu indiriliyor"),
               j.stage == FT_COPY || j.stage == FT_VERIFY ? j.sub : ftPct(j));
  });
}

// --- Telefondan yükleme (sys/web.h /yazilim): dosyayı telefon indirir, kart yerel ağdan alır ---
static uint8_t* ftUpBuf = nullptr;
static uint32_t ftUpHave = 0;
static String ftUpErr;
static String ftUpError() { return ftUpErr; }
static bool ftUploading() { return ftUpBusy; }
static bool ftUpBegin(uint32_t total) {
  const esp_partition_t* p = esp_ota_get_next_update_partition(nullptr);
  ftUpErr = "";
  if (!p || total < 100000 || total > p->size) {
    ftUpErr = "Dosyanın boyu yazılım dosyası gibi değil";
    return false;
  }
  ftUpBusy = true;  // süren indirme bu parçadan sonra bırakır
  for (int i = 0; i < 4500 && ftBusyNow; i++) delay(10);
  if (!ftUpBuf) ftUpBuf = (uint8_t*)malloc(FT_CHUNK);
  if (ftBusyNow || !ftUpBuf) {
    ftUpErr = ftUpBuf ? "Kart şu an indirme yapıyor, birazdan yeniden dene" : "Bellek yetmedi";
    free(ftUpBuf);
    ftUpBuf = nullptr;
    ftUpBusy = false;
    return false;
  }
  esp_ota_mark_app_valid_cancel_rollback();
  ftForget();
  uint8_t kind = ftJ.kind == SS_TOOLS ? (uint8_t)SS_MUSIC : ftJ.kind;
  ftJ = FtJob();
  ftJ.kind = kind;
  ftJ.size = total;
  ftJ.stage = FT_DOWN;
  ftUpHave = 0;
  ftShow(ftJ);
  sysLog("indirme", "telefondan yazılım yükleniyor: " + ftBytes(total));
  return true;
}
static bool ftUpPut(const uint8_t* d, size_t n) {
  if (!ftUpBuf || ftUpErr.length()) return false;
  const esp_partition_t* p = esp_ota_get_next_update_partition(nullptr);
  while (n) {
    uint32_t want = std::min<uint32_t>(FT_CHUNK, ftJ.size - ftJ.off), k = std::min<uint32_t>(want - ftUpHave, n);
    if (!k) break;  // bildirilenden uzun: fazlası atılır (özet denetimi yakalar)
    memcpy(ftUpBuf + ftUpHave, d, k);
    ftUpHave += k;
    d += k;
    n -= k;
    if (ftUpHave == want) {
      String why;
      if (!ftSlotPut(p, ftJ.off, ftUpBuf, want, why)) {
        ftUpErr = "Yuvaya yazılamadı: " + why;
        return false;
      }
      uint32_t was = ftJ.off;
      ftJ.off += want;
      ftUpHave = 0;
      if (ftJ.off / 32768 != was / 32768) ftShow(ftJ);
    }
  }
  return true;
}
// Yükleme bitti (ok) ya da koptu: dosyanın türü içindeki işaretten anlaşılır. Sonuç metni döner.
static bool ftUpEnd(bool ok, String& msg) {
  free(ftUpBuf);
  ftUpBuf = nullptr;
  const esp_partition_t* p = esp_ota_get_next_update_partition(nullptr);
  bool good = false;
  if (!ftUpErr.length() && (!ok || ftJ.off != ftJ.size)) ftUpErr = "Yükleme yarıda kesildi";
  if (!ftUpErr.length()) {
    ftJ.stage = FT_VERIFY;
    ftShow(ftJ);
    String v;
    int b = -1;
    static const char* const PAT[4] = {"CSFW:", "DXMU:", "DXFB:", "DXAK:"};  // Session sırasıyla
    int k = -1;
    for (int i = 0; i < 4 && k < 0; i++)
      if (ssScanSlot(p, ftJ.size, PAT[i], v, b, nullptr, nullptr)) k = i;
    if (k < 0) ftUpErr = "Bu bir DAXEN VANE yazılımı değil";
    else if (v != FW_VARIANT) ftUpErr = "Bu dosya başka bir kart modeli için (" + v + "); gereken: " FW_VARIANT;
    else if (k == SS_TOOLS && b <= FW_BUILD) ftUpErr = "Bu sürüm (fw-v" + String(b) + ") yeni değil; kartta fw-v" + String(FW_BUILD) + " var";
    else if (k != SS_TOOLS && b != FW_BUILD) ftUpErr = "Bu dosya fw-v" + String(b) + " için; gereken: fw-v" + String(FW_BUILD);
    else {
      ftJ.kind = k;
      ftJ.build = b;
      good = ftFinish(p, ftJ.size);
      if (!good) ftUpErr = ftJ.err;
    }
  }
  if (!good) {
    ftJ.stage = FT_FAILED;
    ftJ.err = ftUpErr;
    ftShow(ftJ);
  }
  msg = !good ? ftUpErr
        : ftJ.kind == SS_TOOLS ? "Yüklendi: fw-v" + String(ftJ.build) + ". Kartı yeniden başlatınca açılır."
                               : String(SS_NAME[ftJ.kind]) + " oturumu hazır. Karttan açabilirsin.";
  sysLog("indirme", "telefondan: " + msg);
  ftOff();
  ftUpBusy = false;
  return good;
}
