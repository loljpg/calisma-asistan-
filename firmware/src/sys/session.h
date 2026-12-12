#pragma once
// DAXEN VANE sistem katmanı · Oturumlar: Müzik oturumunun yazılımını hazırlar ve açar (docs/oturumlar.md).
// main.cpp'den sırayla eklenir (tek çeviri birimi); kendinden önceki dosyalardaki tanımları kullanır.
//
// Müzik yazılımı (music/music_main.cpp) boştaki güncelleme yuvasında çalışır:
//  1. Yuvada bu sürümün müzik yazılımı varsa (NVS "oturum": sha, lbl, bld) doğrudan oradan açılır (~1 sn).
//  2. Yoksa SD karttaki kopyası (/daxen/sys/oturum-muzik-<model>.bin, sürümü aynıysa) yuvaya yazılır (~15 sn).
//  3. O da yoksa bu sürümün GitHub sayfasından indirilir (Wi-Fi; güncellemeyle aynı yol ve kökler),
//     sonra SD'ye de kopyalanır: bir dahaki sefere internet gerekmez.
// Araçlar kendini güncelleyince yuva yeni Araçlar'la dolar; müzik yazılımı ilk geçişte yeni sürümüyle
// yeniden yazılır. Müzik yazılımı kendini hiç "sağlam" işaretlemez: çökerse kart Araçlar'a döner.
#define SS_MU_DIR "/daxen/sys"
#define SS_MU_FILE SS_MU_DIR "/oturum-muzik-" FW_VARIANT ".bin"
#define SS_MU_TMP SS_MU_DIR "/oturum-muzik.tmp"
#define SS_MU_URL "https://github.com/" GITHUB_REPO "/releases/download/fw-v" STR(FW_BUILD) "/oturum-muzik-" FW_VARIANT ".bin"

static String ssErr;  // son denemenin sorunu (açılışta ve Müzik ekranında gösterilir)
static bool ssWantMusic = false;  // açılışta Müzik seçildi (henüz açılmadı)
static bool ssWantDl = false;     // açılışta: müzik istendi, yazılımı internetten gelecek
static bool ssClockKnown() { return time(nullptr) > 1700000000; }
static bool ssDlOk = false;
static int ssSdCacheB = -2;  // SD'deki kopyanın sürümü (-2: bakılmadı, -1: yok ya da başka model)
static uint32_t ssSdCacheSize = 0;

static void ssMarkSlot(const esp_partition_t* p) {
  uint8_t sha[32];
  if (esp_partition_get_sha256(p, sha) != ESP_OK) return;
  Lock l;
  prefs.begin("oturum", false);
  prefs.putBytes("sha", sha, 32);
  prefs.putString("lbl", p->label);
  prefs.putInt("bld", FW_BUILD);
  prefs.end();
}

// Boştaki yuvada bu sürümün müzik yazılımı mı var
static bool ssSlotReady() {
  const esp_partition_t* next = esp_ota_get_next_update_partition(nullptr);
  if (!next) return false;
  uint8_t sha[32], saved[32];
  size_t n;
  String lbl;
  int bld;
  {
    Lock l;
    prefs.begin("oturum", true);
    n = prefs.getBytes("sha", saved, 32);
    lbl = prefs.getString("lbl", "");
    bld = prefs.getInt("bld", -1);
    prefs.end();
  }
  return n == 32 && bld == FW_BUILD && lbl == next->label && esp_partition_get_sha256(next, sha) == ESP_OK && !memcmp(sha, saved, 32);
}

// SD'deki kopyanın sürümü (-1: yok ya da bu karta değil). Dosya boyu değişmedikçe yeniden taranmaz.
static int ssSdBuild() {
  if (!sdOk || !SD.exists(SS_MU_FILE)) return -1;
  File f = SD.open(SS_MU_FILE, FILE_READ);
  if (!f) return -1;
  uint32_t sz = f.size();
  if (ssSdCacheB != -2 && sz == ssSdCacheSize) {
    f.close();
    return ssSdCacheB;
  }
  String v;
  int b = -1;
  bool ok = sz > 100000 && f.read() == 0xE9 && sdFindMarker(f, v, b, "DXMU:") && v == FW_VARIANT;
  f.close();
  ssSdCacheSize = sz;
  ssSdCacheB = ok ? b : -1;
  return ssSdCacheB;
}

// Müzik ekranındaki durum (yuvanın özeti ~0,3 sn sürer: 10 sn saklanır)
static String ssOtherInfo() {
  static String cache;
  static uint32_t at = 0;
  if (ssErr.length()) return ssErr;
  if (cache.length() && millis() - at < 10000) return cache;
  at = millis();
  cache = ssSlotReady()                ? String("Müzik yazılımı hazır")
          : ssSdBuild() == FW_BUILD ? String("Geçişte SD karttan yazılacak (~15 sn)")
                                     : String("İlk geçişte indirilecek (~1,7 MB, Wi-Fi gerekir)");
  return cache;
}

static void ssProgress(const String& title, int pct) {
  static int last = -2;
  if (pct < 0 || last < 0 || pct < last) {
    splashLogo();
    text(title, 160, 172, F_SM, C_TEXT, C_BG, MC_DATUM);
    text("Kapatma", 160, 222, F_XS, C_TEXT3, C_BG, MC_DATUM);
  }
  last = pct;
  progress(60, 190, 200, 2, std::max(0, pct), C_ACC);
  fillBg(60, 198, 200, 16);
  if (pct >= 0) text("%" + String(pct), 160, 205, F_XS, C_TEXT2, C_BG, MC_DATUM);
}

// Ev ağının Wi-Fi kanalı müzik oturumuna bırakılır: orada Wi-Fi yok, Bluetooth bu kanalın frekanslarından
// kaçınır (music/player.h, plApplyAfh). Değişmediyse yazılmaz (flash yıpranmasın).
static void ssNoteWifiCh() {
  if (WiFi.status() != WL_CONNECTED) return;
  uint8_t ch = WiFi.channel();
  if (ch < 1 || ch > 14) return;
  Lock l;
  prefs.begin("muzik", false);
  if (prefs.getUChar("wch", 0) != ch) prefs.putUChar("wch", ch);
  prefs.end();
}

// Yuvadaki müzik yazılımından başlar (dönmez). Önce bu yazılım "sağlam" işaretlenir: müzik çökerse
// ya da kapanırsa kart buraya döner.
static void ssBootSlot(const esp_partition_t* next) {
  ssNoteWifiCh();
  esp_ota_mark_app_valid_cancel_rollback();
  ssSetOnce(SS_MUSIC);  // müzik yazılımı bir daha sormasın
  esp_err_t e = esp_ota_set_boot_partition(next);
  if (e != ESP_OK) {
    ssTakeOnce();
    ssErr = "Müzik yazılımı açılamadı (" + String((int)e) + ")";
    return;
  }
  sysLog("oturum", "Müzik oturumuna geçiliyor");
  delay(150);
  ESP.restart();
}

// SD'deki kopyayı yuvaya yazar; başarılıysa yuva işaretlenir
static bool ssFlashFromSd() {
  File f = SD.open(SS_MU_FILE, FILE_READ);
  if (!f) {
    ssErr = "Müzik yazılımı SD'de açılamadı";
    return false;
  }
  size_t size = f.size();
  esp_ota_mark_app_valid_cancel_rollback();
  ssProgress("Müzik oturumu hazırlanıyor", 0);
  if (!Update.begin(size)) {
    f.close();
    ssErr = "Yuvaya yazılamadı: " + String(Update.errorString());
    return false;
  }
  static uint8_t buf[2048];
  size_t done = 0;
  int lastPct = -1;
  while (done < size) {
    int r = f.read(buf, sizeof buf);
    if (r <= 0 || Update.write(buf, r) != (size_t)r) break;
    done += r;
    int pct = done * 100 / size;
    if (pct != lastPct) ssProgress("Müzik oturumu hazırlanıyor", lastPct = pct);
  }
  f.close();
  if (done != size || !Update.end(true)) {
    ssErr = "Yazma yarıda kaldı: " + String(Update.errorString());
    Update.abort();
    return false;
  }
  ssMarkSlot(esp_ota_get_next_update_partition(nullptr));
  return true;
}

// İnternete gerek kalmadan açmayı dener (yuva ya da SD). Açılırsa dönmez; dönerse indirmek gerekir
// (ssWantDl) ya da bir sorun vardır (ssErr).
static void ssLaunchLocal() {
  const esp_partition_t* next = esp_ota_get_next_update_partition(nullptr);
  if (!next) {
    ssErr = "Güncelleme yuvası bulunamadı";
    return;
  }
  if (ssSlotReady()) {
    uiSplash("Müzik oturumu açılıyor…");
    ssBootSlot(next);
    return;
  }
  if (ssSdBuild() == FW_BUILD) {
    if (ssFlashFromSd()) ssBootSlot(next);
    return;
  }
  if (FW_BUILD == 0) {
    ssErr = "Yerel derlemede müzik yazılımı indirilemez (SD'ye koy)";
    return;
  }
  ssWantDl = true;
}

// Yuvaya yazılan yazılım müzik oturumunun bu sürümü mü; doğruysa SD'ye de kopyalanır (sonraki
// geçişler internetsiz). İşaret yoksa yuva bozuk sayılır.
static bool ssCheckAndCache(const esp_partition_t* p, uint32_t size) {
  bool copy = sdOk && size > 100000 && size <= p->size;
  if (size < 100000 || size > p->size) size = p->size;  // boyu bilinmiyorsa yuvanın tamamı taranır (kopyasız)
  File out;
  if (copy) {
    if (!SD.exists("/daxen")) SD.mkdir("/daxen");
    if (!SD.exists(SS_MU_DIR)) SD.mkdir(SS_MU_DIR);
    out = SD.open(SS_MU_TMP, FILE_WRITE);
    copy = (bool)out;
  }
  static uint8_t buf[2048];
  FwMark mk("DXMU:");
  bool found = false, readOk = true;
  for (uint32_t off = 0; off < size; off += sizeof buf) {
    uint32_t n = std::min<uint32_t>(sizeof buf, size - off);
    if (esp_partition_read(p, off, buf, n) != ESP_OK) {
      readOk = false;
      break;
    }
    if (copy && out.write(buf, n) != n) copy = false;
    if (!found) found = mk.feed(buf, n);
    if (off % (64 * 1024) == 0)
      ssProgress(copy ? "Müzik oturumu SD karta kaydediliyor" : "Müzik oturumu denetleniyor", (int)((uint64_t)off * 100 / size));
  }
  found = found && readOk;
  String v = mk.variant;
  int b = mk.build;
  if (out) out.close();
  bool ok = found && v == FW_VARIANT && b == FW_BUILD;
  if (copy && ok) {
    if (SD.exists(SS_MU_FILE)) SD.remove(SS_MU_FILE);
    SD.rename(SS_MU_TMP, SS_MU_FILE);
    ssSdCacheB = -2;
  } else if (sdOk && SD.exists(SS_MU_TMP)) {
    SD.remove(SS_MU_TMP);
  }
  if (!ok) ssErr = found ? "İndirilen dosya bu karta uymuyor (" + v + ", " + String(b) + ")" : "İndirilen dosya okunamadı";
  return ok;
}

// Ağ görevinde çalışır (main.cpp netBootRun; şifreli bağlantıya yığın orada yeter): bu sürümün müzik
// yazılımını güncellemeyle aynı yoldan (GitHub, sys/ota_roots.h kökleri) doğrudan yuvaya indirir.
static volatile uint32_t ssDlTotal = 0;
static void ssDownloadJob() {
  ssDlOk = false;
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) delay(100);
  if (WiFi.status() != WL_CONNECTED) {
    ssErr = "Müzik yazılımı indirilemedi: Wi-Fi yok";
    return;
  }
  const esp_partition_t* next = esp_ota_get_next_update_partition(nullptr);
  if (!next) {
    ssErr = "Güncelleme yuvası bulunamadı";
    return;
  }
  sysLog("oturum", "müzik yazılımı indiriliyor: fw-v" + String(FW_BUILD));
  netPhase = "müzik oturumu";
  esp_ota_mark_app_valid_cancel_rollback();
  ssProgress("Müzik oturumu indiriliyor", 0);
  ssDlTotal = 0;
  WiFiClientSecure dl;
  dl.setCACertBundle(OTA_ROOTS);
  httpUpdate.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
  httpUpdate.rebootOnUpdate(false);
  httpUpdate.onProgress([](int cur, int total) {
    static int last = -1;
    if (total > 0) ssDlTotal = total;
    int pct = total > 0 ? (int)((long long)cur * 100 / total) : 0;
    if (pct != last) ssProgress("Müzik oturumu indiriliyor", last = pct);
    vTaskDelay(1);  // 4 KB'ta bir: çekirdek 0'ın boşta görevi çalışsın (görev bekçisi; sys/net.h checkOta)
  });
  t_httpUpdate_return r = httpUpdate.update(dl, SS_MU_URL);
  netPhase = "boşta";
  if (r != HTTP_UPDATE_OK) {
    ssErr = "Müzik yazılımı indirilemedi: " + httpUpdate.getLastErrorString();
    sysLog("oturum", ssErr);
    esp_ota_set_boot_partition(esp_ota_get_running_partition());
    return;
  }
  // httpUpdate yuvayı açılış yuvası yaptı; dosya doğru değilse geri alınır
  if (!ssCheckAndCache(next, ssDlTotal)) {
    sysLog("oturum", ssErr);
    esp_ota_set_boot_partition(esp_ota_get_running_partition());
    return;
  }
  ssMarkSlot(next);
  ssDlOk = true;
}

// Müzik açılamadı: sebep günlüğe ve ekrana; bir sonraki açılış Araçlar'la (seçim ekranının varsayılanı)
static void ssGiveUp() {
  ssWantDl = false;
  if (!ssErr.length()) ssErr = "Müzik oturumu açılamadı";
  sysLog("oturum", ssErr);
  ssPut("son", SS_TOOLS);
}

// Müzik istendi: yuvadan ya da SD'den açmayı dener (dönmezse indirmek gerekir ya da bir sorun var)
static void ssAfterWifi() {
  if (!ssWantMusic) return;
  ssWantMusic = false;
  ssLaunchLocal();
  if (!ssWantDl) ssGiveUp();
}

// Açılışta Wi-Fi başladıktan sonra: saat bekleniyorsa en çok 10 sn beklenir, sonra müzik açılır
static void ssWaitClockThenLaunch() {
  if (!ssWantMusic) return;
  uiSplash("Saat alınıyor (müzik oturumu için)…");
  uint32_t t0 = millis();
  while (!ssClockKnown() && millis() - t0 < 10000) delay(100);
  sysLog("oturum", ssClockKnown() ? "saat alındı" : "saat alınamadı, müzik oturumu saatsiz açılıyor");
  ssAfterWifi();
}

// Çalışırken Müzik'e geçiş: istek yazılır, yeniden başlanır; açılışta ssLaunchLocal/ssDownloadJob açar.
static void ssSwitchTo(uint8_t s) {
  if (s != SS_MUSIC) return;
  ssErr = "";
  ssSetOnce(SS_MUSIC);
  ssNoteWifiCh();
  sysLog("oturum", "Müzik oturumu istendi, yeniden başlatılıyor");
  sysRestart();
}

// Açılışta (dokunmatik ayarından sonra, Wi-Fi'den önce): hangi oturum? Müzik oturumu çökerek kapandıysa
// (yazılım kendini hiç "sağlam" işaretlemez, kart buraya döner) seçim ekranı Araçlar'ı önerir.
// Müzik seçildiyse ve kartın saati biliniyorsa hemen geçilir; saat bilinmiyorsa (elektrik kesildi) önce
// Wi-Fi'den saat alınır (main.cpp, ssAfterWifi): müzik oturumunda internet yok, saat oradan sürer.
static void ssBoot(bool haveWifi) {
  esp_reset_reason_t r = esp_reset_reason();
  bool crashed = ssLast() == SS_MUSIC && (r == ESP_RST_PANIC || r == ESP_RST_INT_WDT || r == ESP_RST_TASK_WDT || r == ESP_RST_WDT ||
                                          r == ESP_RST_BROWNOUT);
  if (crashed) {
    ssBootNote = r == ESP_RST_BROWNOUT ? "Müzik oturumunda voltaj düştü" : "Müzik oturumu beklenmedik şekilde kapandı";
    sysLog("oturum", ssBootNote);
  }
  uint8_t pick = ssBootPick(crashed ? SS_TOOLS : -1, crashed);
  ssBootNote = "";
  // Müzik'ten dönüldü: bu yazılım geçişten önce sağlamdı (ssBootSlot işaretledi); geçiş açılış kaydını
  // yeniden yazdığı için hemen yeniden işaretlenir (45 sn beklemeden)
  if (ssOnceUsed == SS_TOOLS) esp_ota_mark_app_valid_cancel_rollback();
  if (pick != SS_MUSIC) return;
  ssWantMusic = true;
  if (ssClockKnown() || !haveWifi) ssAfterWifi();
}
