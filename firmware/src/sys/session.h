#pragma once
// DAXEN VANE sistem katmanı · Oturumlar: Müzik oturumunun yazılımını hazırlar ve açar (docs/oturumlar.md).
// main.cpp'den sırayla eklenir (tek çeviri birimi); kendinden önceki dosyalardaki tanımları kullanır.
//
// Müzik yazılımı (music/music_main.cpp) boştaki güncelleme yuvasında çalışır:
//  1. Yuvada bu sürümün müzik yazılımı varsa (NVS "oturum": sha, lbl, bld) doğrudan oradan açılır (~1 sn).
//  2. Yoksa SD karttaki kopyası (/daxen/sys/oturum-muzik-<model>.bin, sürümü aynıysa) yuvaya yazılır (~15 sn).
//  3. O da yoksa Araçlar çalışırken bu sürümün GitHub sayfasından doğrudan yuvaya iner (sys/fetch.h; ekranı
//     apps/prep.h), sonra SD'ye de kopyalanır: bir dahaki sefere internet gerekmez. İnternet yolu tutmazsa
//     dosya telefondan, kartın kendi sayfasından yüklenir (sys/web.h /yazilim).
// Araçlar kendini güncelleyince yuva yeni Araçlar'la dolar; Müzik kullanılıyorsa yeni sürümü kart boştayken
// kendiliğinden iner (ftPrefetch). Müzik yazılımı kendini hiç "sağlam" işaretlemez: çökerse kart Araçlar'a döner.
#define SS_MU_DIR "/daxen/sys"
// Boştaki yuvaya yazılan oturum: Müzik, Futbol (src/futbol) ya da Klavye (src/klavye). Yuva bir seferde
// birini tutar; NVS "oturum"/"knd" hangisinin yazıldığını söyler.
static uint8_t ssKind = SS_MUSIC;
static int ssIdx(uint8_t k) { return k == SS_FUTBOL ? 1 : k == SS_KLAVYE ? 2 : 0; }
static bool ssIsOther(uint8_t k) { return k == SS_MUSIC || k == SS_FUTBOL || k == SS_KLAVYE; }  // ayrı yazılımı olan
static const char* ssSlug(uint8_t k) {
  static const char* const S[3] = {"muzik", "futbol", "klavye"};
  return S[ssIdx(k)];
}
static String ssFileName(uint8_t k) {
  return (k == SS_TOOLS ? String("firmware-") : String("oturum-") + ssSlug(k) + "-") + FW_VARIANT ".bin";
}
static String ssFile(uint8_t k) { return SS_MU_DIR "/" + ssFileName(k); }
static String ssTmp() { return String(SS_MU_DIR "/oturum-") + ssSlug(ssKind) + ".tmp"; }
static const char* ssMarkPat(uint8_t k) {
  static const char* const P[3] = {"DXMU:", "DXFB:", "DXKL:"};
  return P[ssIdx(k)];
}
static String ssKN() { return SS_NAME[ssKind]; }  // "Müzik" / "Futbol" / "Klavye"

static String ssErr;  // son denemenin sorunu (açılışta ve Müzik ekranında gösterilir)
static bool ssWantMusic = false;  // açılışta Müzik seçildi (henüz açılmadı)
static bool ssWantDl = false;     // açılışta: müzik istendi, yazılımı internetten gelecek
static int ssPrepKind = -1;       // açılış bitince hazırlık ekranı bu oturum için açılır (apps/prep.h)
static volatile bool ssInfoStale = false;  // yuva değişti: ekrandaki durum yeniden hesaplansın
static bool ssClockKnown() { return time(nullptr) > 1700000000; }
static int ssSdCacheB[3] = {-2, -2, -2};  // SD'deki kopyaların sürümü (-2: bakılmadı, -1: yok ya da başka model)
static uint32_t ssSdCacheSize[3] = {0, 0, 0};

static void ssMarkSlot(const esp_partition_t* p) {
  uint8_t sha[32];
  if (esp_partition_get_sha256(p, sha) != ESP_OK) return;
  Lock l;
  prefs.begin("oturum", false);
  prefs.putBytes("sha", sha, 32);
  prefs.putString("lbl", p->label);
  prefs.putInt("bld", FW_BUILD);
  prefs.putUChar("knd", ssKind);
  prefs.end();
}

// Boştaki yuvada bu sürümün istenen oturum yazılımı mı var
static bool ssSlotReady(uint8_t kind) {
  const esp_partition_t* next = esp_ota_get_next_update_partition(nullptr);
  if (!next) return false;
  uint8_t sha[32], saved[32];
  size_t n;
  String lbl;
  int bld;
  uint8_t knd;
  {
    Lock l;
    prefs.begin("oturum", true);
    n = prefs.getBytes("sha", saved, 32);
    lbl = prefs.getString("lbl", "");
    bld = prefs.getInt("bld", -1);
    knd = prefs.getUChar("knd", SS_MUSIC);
    prefs.end();
  }
  return n == 32 && bld == FW_BUILD && knd == kind && lbl == next->label && esp_partition_get_sha256(next, sha) == ESP_OK && !memcmp(sha, saved, 32);
}

// SD'deki kopyanın sürümü (-1: yok ya da bu karta değil). Dosya boyu değişmedikçe yeniden taranmaz.
static int ssSdBuild(uint8_t k) {
  int i = ssIdx(k);
  String fn = ssFile(k);
  if (!sdOk || !SD.exists(fn)) return -1;
  File f = SD.open(fn, FILE_READ);
  if (!f) return -1;
  uint32_t sz = f.size();
  if (ssSdCacheB[i] != -2 && sz == ssSdCacheSize[i]) {
    f.close();
    return ssSdCacheB[i];
  }
  String v;
  int b = -1;
  bool ok = sz > 100000 && f.read() == 0xE9 && sdFindMarker(f, v, b, ssMarkPat(k)) && v == FW_VARIANT;
  f.close();
  ssSdCacheSize[i] = sz;
  ssSdCacheB[i] = ok ? b : -1;
  return ssSdCacheB[i];
}

// Oturum ekranındaki durum (yuvanın özeti ~0,3 sn sürer: 10 sn saklanır)
static String ssKindInfo(uint8_t k) {
  static String cache[3];
  static uint32_t at[3] = {0, 0, 0};
  int i = ssIdx(k);
  if (ssErr.length() && k == ssKind) return ssErr;
  if (ssInfoStale) {
    ssInfoStale = false;
    cache[0] = cache[1] = cache[2] = "";
  }
  if (cache[i].length() && millis() - at[i] < 10000) return cache[i];
  at[i] = millis();
  cache[i] = ssSlotReady(k)                ? String(SS_NAME[k]) + " yazılımı hazır"
             : ssSdBuild(k) == FW_BUILD ? String("Geçişte SD karttan yazılacak (~15 sn)")
                                        : String("Henüz kartta yok; önce indirilecek (~") + (k == SS_MUSIC ? "1,5" : "1") + " MB)";
  return cache[i];
}
static String ssOtherInfo() { return ssKindInfo(SS_MUSIC); }
// Oturum yazılımı kartta (yuvada ya da SD'de) hazır mı; değilse önce indirilir
static bool ssHaveLocal(uint8_t k) { return FW_BUILD == 0 || ssSlotReady(k) || ssSdBuild(k) == FW_BUILD; }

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
  ssSetOnce(ssKind);  // oturum yazılımı bir daha sormasın
  esp_err_t e = esp_ota_set_boot_partition(next);
  if (e != ESP_OK) {
    ssTakeOnce();
    ssErr = ssKN() + " yazılımı açılamadı (" + String((int)e) + ")";
    return;
  }
  sysLog("oturum", ssKN() + " oturumuna geçiliyor");
  delay(150);
  ESP.restart();
}

// SD'deki kopyayı yuvaya yazar; başarılıysa yuva işaretlenir
static void ftForget();  // sys/fetch.h: yarım indirmenin yeri (yuva başka şeyle dolunca geçersiz)
static bool ssFlashFromSd() {
  File f = SD.open(ssFile(ssKind), FILE_READ);
  if (!f) {
    ssErr = ssKN() + " yazılımı SD'de açılamadı";
    return false;
  }
  size_t size = f.size();
  esp_ota_mark_app_valid_cancel_rollback();
  ftForget();
  ssProgress(ssKN() + " oturumu hazırlanıyor", 0);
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
    if (pct != lastPct) ssProgress(ssKN() + " oturumu hazırlanıyor", lastPct = pct);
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
  if (ssSlotReady(ssKind)) {
    uiSplash(ssKN() + " oturumu açılıyor…");
    ssBootSlot(next);
    return;
  }
  if (ssSdBuild(ssKind) == FW_BUILD) {
    if (ssFlashFromSd()) ssBootSlot(next);
    return;
  }
  if (FW_BUILD == 0) {
    ssErr = "Yerel derlemede " + ssKN() + " yazılımı indirilemez (SD'ye koy)";
    return;
  }
  ssWantDl = true;
}

// Yuvada pat işaretini arar (model ve sürüm v, b'ye); out verilirse okuduğunu oraya da yazar (SD kopyası).
// Yazılamazsa *out kapatılır. İşaret bulunduysa ve yuva sonuna dek okunduysa true.
static bool ssScanSlot(const esp_partition_t* p, uint32_t size, const char* pat, String& v, int& b, File* out, void (*prog)(int pct)) {
  const uint32_t N = 2048;
  std::unique_ptr<uint8_t, void (*)(void*)> buf((uint8_t*)malloc(N), free);
  if (!buf) return false;
  FwMark mk(pat);
  bool found = false;
  int last = -1;
  for (uint32_t off = 0; off < size; off += N) {
    uint32_t n = std::min<uint32_t>(N, size - off);
    if (esp_partition_read(p, off, buf.get(), n) != ESP_OK) return false;
    if (out && *out && out->write(buf.get(), n) != n) out->close();
    if (!found) found = mk.feed(buf.get(), n);
    if (found && !(out && *out)) break;
    int pct = (int)((uint64_t)off * 100 / size);
    if (prog && pct / 4 != last) {
      last = pct / 4;
      prog(pct);
    }
    if (off % (32 * 1024) == 0) vTaskDelay(1);
  }
  v = mk.variant;
  b = mk.build;
  return found;
}

// Yuvaya yazılan yazılım istenen oturumun bu sürümü mü; doğruysa SD'ye de kopyalanır (sonraki
// geçişler internetsiz). İşaret yoksa yuva bozuk sayılır.
static bool ssCheckAndCache(const esp_partition_t* p, uint32_t size, void (*prog)(int pct)) {
  bool copy = sdOk && size > 100000 && size <= p->size;
  File out;
  if (copy) {
    if (!SD.exists("/daxen")) SD.mkdir("/daxen");
    if (!SD.exists(SS_MU_DIR)) SD.mkdir(SS_MU_DIR);
    out = SD.open(ssTmp(), FILE_WRITE);
    copy = (bool)out;
  }
  String v;
  int b = -1;
  bool found = ssScanSlot(p, size, ssMarkPat(ssKind), v, b, copy ? &out : nullptr, prog);
  copy = copy && (bool)out;
  if (out) out.close();
  bool ok = found && v == FW_VARIANT && b == FW_BUILD;
  if (copy && ok) {
    String fn = ssFile(ssKind);
    if (SD.exists(fn)) SD.remove(fn);
    SD.rename(ssTmp(), fn);
    ssSdCacheB[ssIdx(ssKind)] = -2;
  } else if (sdOk && SD.exists(ssTmp())) {
    SD.remove(ssTmp());
    if (ok) sysLog("oturum", "SD karta kopyalanamadı (yer yok?); yazılım yuvada hazır");
  }
  if (!ok) ssErr = found ? "İndirilen dosya bu karta uymuyor (" + v + ", " + String(b) + ")" : "İndirilen dosya okunamadı";
  return ok;
}

// Müzik açılamadı: sebep günlüğe ve ekrana; bir sonraki açılış Araçlar'la (seçim ekranının varsayılanı)
static void ssGiveUp() {
  ssWantDl = false;
  if (!ssErr.length()) ssErr = ssKN() + " oturumu açılamadı";
  sysLog("oturum", ssErr);
  ssPut("son", SS_TOOLS);
}

// Müzik istendi: yuvadan ya da SD'den açmayı dener (dönmezse indirmek gerekir ya da bir sorun var)
static void ssAfterWifi() {
  if (!ssWantMusic) return;
  ssWantMusic = false;
  ssLaunchLocal();
  if (!ssWantDl) return ssGiveUp();
  ssPrepKind = ssKind;  // kartta yok: Araçlar açılır, hazırlık ekranında iner (sys/fetch.h)
  ssPut("son", SS_TOOLS);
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

// Çalışırken oturuma geçiş. Yazılım yuvada hazırsa doğrudan oradan açılır; SD'deyse istek yazılır, kart yeniden
// başlar ve açılışta yuvaya yazılır (ssLaunchLocal); kartta yoksa hazırlık ekranı indirir, sonra geçer.
static void ssSwitchTo(uint8_t s) {
  if (!ssIsOther(s)) return;
  ssErr = "";
  bool slot = !ftActive() && ssSlotReady(s);
  if (!slot && !ssHaveLocal(s)) {
    prepOpen(s);
    return;
  }
  ssKind = s;
  if (slot && (s != SS_MUSIC || ssClockKnown())) {
    uiSplashDrawn = false;
    uiSplash(ssKN() + " oturumu açılıyor…");
    ssBootSlot(esp_ota_get_next_update_partition(nullptr));  // dönerse açılamadı
    alertBox(ssKN() + " açılamadı", ssErr);
    return;
  }
  ssSetOnce(s);
  ssNoteWifiCh();
  sysLog("oturum", ssKN() + " oturumu istendi, yeniden başlatılıyor");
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
  if (!ssIsOther(pick)) return;
  ssKind = pick;
  ssWantMusic = true;
  // Futbolun ve klavyenin saate ihtiyacı yok: beklemeden açılır
  if (pick != SS_MUSIC || ssClockKnown() || !haveWifi) ssAfterWifi();
}
