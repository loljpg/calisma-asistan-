#pragma once
// Müzik oturumu · çalar: SD karttaki MP3'ler → MP3 çözücü (Helix) → halka arabellek → Bluetooth kulaklık
// (klasik Bluetooth, A2DP kaynağı, 44,1 kHz). Kulaklığın tuşları (AVRCP) çal/duraklat, sonraki, önceki.
// Yalnızca müzik oturumunun yazılımında derlenir (DX_MUSIC). Arayüzü apps/player.h.
// Çalma ilk kez eski müzik modülünde (fw-v39–v66) yazıldı; hoparlör kipi kullanıcı isteğiyle çıktı.
#include "BluetoothA2DPSource.h"
#include "MP3DecoderHelix.h"

static void playerOpenBt();  // kulaklık ekranı (apps/player.h)

// ============================================================================
// Şarkı listesi: yollar tek bir bellek parçasında art arda (her biri ayrı String olsa 500 şarkı ~50 KB
// tutardı; böyle ~20 KB)
// ============================================================================
static const int PL_MAX = 600;                  // şarkı sınırı
static const uint32_t PL_BLOB_MAX = 40 * 1024;  // yolların toplam boyu sınırı
static std::vector<char> plBlob;
static std::vector<uint32_t> plOff;
static bool plCapped = false;  // sınır aşıldı, bazı şarkılar listede yok

static int plCount() { return (int)plOff.size(); }
static String plPath(int i) { return i >= 0 && i < plCount() ? String(&plBlob[plOff[i]]) : String(); }
static String plTrackName(int i) {
  String n = baseName(plPath(i));
  int d = n.lastIndexOf('.');
  return d > 0 ? n.substring(0, d) : n;
}
static String plFolderOf(int i) { return baseName(dirName(plPath(i))); }

static void plAdd(const String& p) {
  if (plCount() >= PL_MAX || plBlob.size() + p.length() + 1 > PL_BLOB_MAX) {
    plCapped = true;
    return;
  }
  plOff.push_back(plBlob.size());
  plBlob.insert(plBlob.end(), p.c_str(), p.c_str() + p.length() + 1);
}

static void plScanDir(const String& dir, int depth) {
  File d = SD.open(dir);
  if (!d || !d.isDirectory()) return;
  std::vector<String> sub;
  for (File f = d.openNextFile(); f && !plCapped; f = d.openNextFile()) {
    String n = baseName(f.name());
    if (!n.startsWith(".")) {
      String p = joinPath(dir, n);
      if (f.isDirectory()) {
        if (depth > 0 && n != "System Volume Information" && n != "daxen" && n != "calisma") sub.push_back(p);
      } else if (extOf(n) == "mp3") {
        plAdd(p);
      }
    }
    f.close();
  }
  d.close();
  for (auto& s : sub) plScanDir(s, depth - 1);
}

// Muzik (ya da Müzik, Music, MP3) klasörleri; hiçbiri yoksa kökten iki kat aşağısı. Ada göre sıralanır.
static void plScan() {
  plBlob.clear();
  plOff.clear();
  plCapped = false;
  if (!sdOk) return;
  const char* dirs[] = {"/Muzik", "/Müzik", "/muzik", "/Music", "/music", "/MP3"};
  for (auto d : dirs)
    if (SD.exists(d)) plScanDir(d, 3);
  if (plOff.empty()) plScanDir("/", 2);
  std::vector<String> low(plOff.size());
  for (size_t i = 0; i < plOff.size(); i++) low[i] = trLower(String(&plBlob[plOff[i]]));
  std::vector<int> ord(plOff.size());
  for (size_t i = 0; i < ord.size(); i++) ord[i] = i;
  std::sort(ord.begin(), ord.end(), [&](int a, int b) { return low[a] < low[b]; });
  std::vector<uint32_t> off(ord.size());
  for (size_t i = 0; i < ord.size(); i++) off[i] = plOff[ord[i]];
  plOff.swap(off);
  plBlob.shrink_to_fit();
}

// ============================================================================
// ID3v2 etiketi: başlık ve sanatçı (Türkçe eski kodlama dahil)
// ============================================================================
static String plLatin5(const uint8_t* p, int n) {
  String o;
  for (int i = 0; i < n && p[i]; i++) {
    uint8_t c = p[i];
    if (c < 0x80) o += (char)c;
    else if (c == 0xD0) o += "Ğ";
    else if (c == 0xDD) o += "İ";
    else if (c == 0xDE) o += "Ş";
    else if (c == 0xF0) o += "ğ";
    else if (c == 0xFD) o += "ı";
    else if (c == 0xFE) o += "ş";
    else {
      o += (char)(0xC0 | (c >> 6));
      o += (char)(0x80 | (c & 0x3F));
    }
  }
  return o;
}
static String plUtf16(const uint8_t* p, int n, bool be) {
  String o;
  for (int i = 0; i + 1 < n; i += 2) {
    uint16_t u = be ? (p[i] << 8 | p[i + 1]) : (p[i] | p[i + 1] << 8);
    if (!u) break;
    if (u == 0xFEFF || u == 0xFFFE) continue;
    if (u < 0x80) o += (char)u;
    else if (u < 0x800) {
      o += (char)(0xC0 | (u >> 6));
      o += (char)(0x80 | (u & 0x3F));
    } else {
      o += (char)(0xE0 | (u >> 12));
      o += (char)(0x80 | ((u >> 6) & 0x3F));
      o += (char)(0x80 | (u & 0x3F));
    }
  }
  return o;
}
static String plId3Text(const uint8_t* d, int n) {
  if (n < 2) return "";
  uint8_t enc = d[0];
  d++;
  n--;
  if (enc == 0) return plLatin5(d, n);
  if (enc == 3) {
    String o;
    for (int i = 0; i < n && d[i]; i++) o += (char)d[i];
    return o;
  }
  bool be = enc == 2;
  if (enc == 1 && n >= 2) be = d[0] == 0xFE;
  return plUtf16(d, n, be);
}

// Etiketi okur; sesin başladığı konumu döner
static uint32_t plReadId3(File& f, String& title, String& artist) {
  uint8_t h[10];
  f.seek(0);
  if (f.read(h, 10) != 10 || memcmp(h, "ID3", 3)) {
    f.seek(0);
    return 0;
  }
  uint8_t ver = h[3];
  uint32_t size = ((h[6] & 0x7F) << 21) | ((h[7] & 0x7F) << 14) | ((h[8] & 0x7F) << 7) | (h[9] & 0x7F);
  uint32_t end = 10 + size, pos = 10;
  while (pos + 10 < end && pos < 64 * 1024) {
    uint8_t fh[10];
    f.seek(pos);
    if (f.read(fh, 10) != 10 || !fh[0]) break;
    uint32_t fs = ver >= 4 ? ((fh[4] & 0x7F) << 21) | ((fh[5] & 0x7F) << 14) | ((fh[6] & 0x7F) << 7) | (fh[7] & 0x7F)
                           : ((uint32_t)fh[4] << 24) | (fh[5] << 16) | (fh[6] << 8) | fh[7];
    bool isT = !memcmp(fh, "TIT2", 4), isA = !memcmp(fh, "TPE1", 4);
    if ((isT || isA) && fs > 1 && fs < 512) {
      uint8_t buf[512];
      f.read(buf, fs);
      String t = plId3Text(buf, fs);
      t.trim();
      if (isT) title = t;
      else artist = t;
    }
    pos += 10 + fs;
  }
  f.seek(end);
  return end;
}

// ============================================================================
// Çalma: çözücü görevi arabelleği doldurur, Bluetooth görevi (a2dpData) boşaltır
// ============================================================================
static uint32_t plRbFrames = 0;  // arabellek (çerçeve: sol + sağ 16 bit); ilk çalışta ayrılır
static int16_t* plRb = nullptr;
static volatile uint32_t plRbHead = 0, plRbTail = 0;
static inline uint32_t plRbUsed() { return plRbHead - plRbTail; }
static inline uint32_t plRbFree() { return plRbFrames - plRbUsed(); }

static BluetoothA2DPSource a2dp;
static bool plA2dpOn = false;
static libhelix::MP3DecoderHelix* plMp3 = nullptr;
static File plFile;
static volatile bool plPlaying = false, plWant = false;  // çalıyor / kullanıcı çalmak istiyor
static volatile int plCmdTrack = -1;                       // çözücüye: bu şarkıyı aç
static volatile uint32_t plCmdOffset = 0, plCmdStart = 0;  // nereden; sesin başladığı yer (ID3 sonrası)
static volatile bool plFlush = false;
static volatile uint32_t plFrames = 0;  // kulaklığa giden çerçeve (şarkı başından beri)
static uint32_t plAudioStart = 0, plFileSize = 0;
static volatile uint32_t plBaseMs = 0, plDurMs = 0;
static volatile int plBitrate = 0;
static volatile bool plEnded = false;
static volatile uint32_t plFilePos = 0;  // çözücünün okuduğu yer (kaldığın yer)
static uint32_t plRs = 0;

static int plCur = -1;
static int plVol = 60;  // 0-100
static bool plShuffle = false;
static uint8_t plRepeat = 1;  // 0 kapalı, 1 liste, 2 tek şarkı
static String plTitle, plArtist, plFolder;
static volatile uint32_t plGen = 0;    // şarkı bilgisi değişti (arayüz yeniden çizer)
static volatile uint32_t plBtGen = 0;  // kulaklık listesi ya da bağlantı değişti
static String plErr;                   // çalarken bir sorun (bellek, dosya)

static void plPcmOut(int16_t l, int16_t r) {
  while (plRbFree() == 0) {
    if (plFlush || plCmdTrack >= 0) return;
    vTaskDelay(2);
  }
  uint32_t i = (plRbHead % plRbFrames) * 2;
  plRb[i] = l;
  plRb[i + 1] = r;
  plRbHead++;
}

static void plOnPcm(MP3FrameInfo& info, short* pcm, size_t len, void*) {
  int ch = std::max(1, info.nChans);
  int rate = info.samprate > 0 ? info.samprate : 44100;
  if (info.bitrate > 0 && !plBitrate) {
    plBitrate = info.bitrate;
    if (plFileSize > plAudioStart) plDurMs = (uint32_t)((uint64_t)(plFileSize - plAudioStart) * 8000ULL / plBitrate);
    if (plCmdOffset > plAudioStart) plBaseMs = (uint32_t)((uint64_t)(plCmdOffset - plAudioStart) * 8000ULL / plBitrate);
    plGen++;
  }
  size_t frames = len / ch;
  for (size_t k = 0; k < frames; k++) {
    int16_t l = pcm[k * ch], r = ch > 1 ? pcm[k * ch + 1] : l;
    if (rate == 44100) {
      plPcmOut(l, r);
    } else {  // basit hız uydurma (22,05 / 48 kHz dosyalar)
      plRs += 44100;
      while (plRs >= (uint32_t)rate) {
        plPcmOut(l, r);
        plRs -= rate;
      }
    }
    if (plFlush || plCmdTrack >= 0) return;
  }
}

static uint32_t plPosMs() { return plBaseMs + (uint32_t)((uint64_t)plFrames * 1000ULL / 44100ULL); }

// Bluetooth görevinden çağrılır: arabellekten okur, ses düzeyini uygular (kulak için karesel eğri)
static int32_t plA2dpData(Frame* f, int32_t count) {
  uint32_t avail = plPlaying && plRb ? plRbUsed() : 0;
  int32_t n = std::min<int32_t>(count, avail);
  int32_t g = plVol * plVol * 256 / 10000;
  for (int32_t i = 0; i < n; i++) {
    uint32_t k = (plRbTail % plRbFrames) * 2;
    f[i].channel1 = (int16_t)((plRb[k] * g) >> 8);
    f[i].channel2 = (int16_t)((plRb[k + 1] * g) >> 8);
    plRbTail++;
  }
  for (int32_t i = n; i < count; i++) f[i].channel1 = f[i].channel2 = 0;
  if (n > 0) plFrames += n;
  return count;
}

static void plDecoderTask(void*) {
  static uint8_t buf[1024];
  for (;;) {
    if (plCmdTrack >= 0) {
      int t = plCmdTrack;
      uint32_t off = plCmdOffset;
      plCmdTrack = -1;
      if (plFile) plFile.close();
      plMp3->end();
      plRbTail = plRbHead;  // eski sesi at
      plFrames = 0;
      plBitrate = 0;
      plDurMs = 0;
      plBaseMs = 0;
      plRs = 0;
      plEnded = false;
      plFile = SD.open(plPath(t));
      if (plFile) {
        plAudioStart = plCmdStart;
        plFileSize = plFile.size();
        uint32_t at = off > plAudioStart && off < plFileSize ? off : plAudioStart;
        plFile.seek(at);
        plFilePos = at;
        plCmdOffset = off > plAudioStart ? off : 0;
        plMp3->begin();
      }
      plGen++;
      plFlush = false;
    }
    if (!plPlaying || !plFile || plEnded) {
      vTaskDelay(pdMS_TO_TICKS(20));
      continue;
    }
    if (plRbFree() < plRbFrames / 3) {
      vTaskDelay(pdMS_TO_TICKS(4));
      continue;
    }
    int n = plFile.read(buf, sizeof buf);
    if (n <= 0) {
      plEnded = true;  // sıradakini plTick seçer
      continue;
    }
    plFilePos += n;
    plMp3->write(buf, n);
  }
}

// ============================================================================
// Bluetooth kulaklık
// ============================================================================
struct PlDev {
  String name;
  int rssi;
};
static std::vector<PlDev> plFound;
static String plTarget;  // seçilen kulaklık (adıyla)
static SemaphoreHandle_t plBtMtx = nullptr;
static volatile uint8_t plAvrc = 0;

static bool plOnFound(const char* ssid, esp_bd_addr_t, int rssi) {
  String s(ssid);
  if (s.length()) {
    xSemaphoreTake(plBtMtx, portMAX_DELAY);
    bool have = false;
    for (auto& d : plFound)
      if (d.name == s) {
        d.rssi = rssi;
        have = true;
      }
    if (!have && plFound.size() < 12) {
      plFound.push_back({s, rssi});
      plBtGen++;
    }
    xSemaphoreGive(plBtMtx);
  }
  return plTarget.length() && s == plTarget;  // true: bu cihaza bağlan
}
static void plOnState(esp_a2d_connection_state_t, void*) { plBtGen++; }
static void plOnAvrc(uint8_t key, bool released) {
  if (!released) plAvrc = key;
}

static bool plBtConnected() { return plA2dpOn && a2dp.is_connected(); }

// Seçili kulaklık önce, sonra güçlü sinyaller (yakındakiler)
static std::vector<PlDev> plBtList() {
  std::vector<PlDev> list;
  xSemaphoreTake(plBtMtx, portMAX_DELAY);
  list = plFound;
  xSemaphoreGive(plBtMtx);
  std::sort(list.begin(), list.end(), [](const PlDev& a, const PlDev& b) {
    bool sa = a.name == plTarget, sb = b.name == plTarget;
    if (sa != sb) return sa;
    return a.rssi > b.rssi;
  });
  return list;
}

// ============================================================================
// Kalıcı durum (NVS "muzik"; eski modülün "mus" alanı core/migrate.h'te silindi)
// ============================================================================
static void plSave() {
  Lock l;
  prefs.begin("muzik", false);
  if (plCur >= 0) prefs.putString("yol", plPath(plCur));
  prefs.putUInt("off", plFilePos);
  prefs.putInt("ses", plVol);
  prefs.putBool("kar", plShuffle);
  prefs.putUChar("tek", plRepeat);
  prefs.putString("kul", plTarget);
  prefs.end();
}

static void plBtPick(const String& name) {
  if (name == plTarget) return;
  plTarget = name;  // bir sonraki aramada bulununca bağlanır
  plSave();
  if (plBtConnected()) {
    a2dp.clean_last_connection();
    a2dp.disconnect();
  }
  plBtGen++;
}

static void plBtForget() {
  plTarget = "";
  if (plA2dpOn) {
    a2dp.clean_last_connection();
    a2dp.disconnect();
  }
  plSave();
  plBtGen++;
}

// ============================================================================
// Komutlar (arayüzden ve kulaklık tuşlarından)
// ============================================================================
static bool plEnsureBuffers() {
  if (plRb) return true;
  for (uint32_t fr : {8192u, 4096u}) {  // 32 KB (~186 ms), olmazsa 16 KB
    plRb = (int16_t*)malloc(fr * 4);
    if (plRb) {
      plRbFrames = fr;
      return true;
    }
  }
  plErr = "Bellek yetmedi (ses arabelleği)";
  sysLog("müzik", plErr);
  return false;
}

static void plPlay(int i, uint32_t offset = 0, bool start = true) {
  if (plOff.empty() || !plEnsureBuffers()) return;
  plCur = constrain(i, 0, plCount() - 1);
  plFolder = plFolderOf(plCur);
  String ti, ar;
  uint32_t audio = 0;
  File f = SD.open(plPath(plCur));
  if (f) {
    audio = plReadId3(f, ti, ar);
    f.close();
  }
  plTitle = ti.length() ? ti : plTrackName(plCur);
  plArtist = ar;
  if (!ti.length() && !ar.length()) {  // etiket yoksa "Sanatçı - Şarkı.mp3" adından
    int d = plTitle.indexOf(" - ");
    if (d > 0) {
      plArtist = plTitle.substring(0, d);
      plTitle = plTitle.substring(d + 3);
    }
  }
  plErr = "";
  plCmdStart = audio;
  plCmdOffset = offset;
  plFlush = true;
  plCmdTrack = plCur;
  plWant = start;
  plGen++;
}

static int plNextIndex(int dir) {
  int n = plCount();
  if (!n) return -1;
  if (plShuffle && n > 1) {
    int j;
    do j = rnd(n);
    while (j == plCur);
    return j;
  }
  int j = plCur + dir;
  if (j >= n) return plRepeat == 1 ? 0 : -1;
  if (j < 0) return plRepeat == 1 ? n - 1 : 0;
  return j;
}

static void plToggle() {
  if (plCur < 0) {
    if (plCount()) plPlay(0);
  } else {
    plWant = !plWant;
  }
  plGen++;
}

static void plSkip(int dir) {
  if (plCur < 0) return plToggle();
  if (dir < 0 && plPosMs() > 3000) return plPlay(plCur);
  int j = plNextIndex(dir);
  if (j >= 0) plPlay(j);
}

static void plSetVol(int v) {
  plVol = constrain(v, 0, 100);
  plGen++;
}

// ============================================================================
// Başlangıç ve tik (çekirdek servisi, 20 ms)
// ============================================================================
static void plBegin() {
  plBtMtx = xSemaphoreCreateMutex();
  plScan();
  String last;
  uint32_t off;
  {
    Lock l;
    prefs.begin("muzik", true);
    last = prefs.getString("yol", "");
    off = prefs.getUInt("off", 0);
    plVol = constrain(prefs.getInt("ses", 60), 0, 100);
    plShuffle = prefs.getBool("kar", false);
    plRepeat = prefs.getUChar("tek", 1) % 3;
    plTarget = prefs.getString("kul", "");
    prefs.end();
  }
  plMp3 = new libhelix::MP3DecoderHelix(plOnPcm);
  // Çözücü arayüzden (çekirdek görevi, öncelik 3) önce gelir: ağır bir ekran ses arabelleğini (~186 ms)
  // boşaltmasın. Arabellek doluyken uyur, işlemciyi bırakır.
  TaskHandle_t dec = nullptr;
  xTaskCreatePinnedToCore(plDecoderTask, "mp3", 8192, nullptr, K_CORE_PRIO + 1, &dec, 1);
  if (dec) kAdopt("mp3", dec, K_CORE_PRIO + 1, 1, 8192, "MP3 çözücü (SD → kulaklık)");
  for (int i = 0; i < plCount(); i++)
    if (plPath(i) == last) {
      plPlay(i, off, false);  // kaldığın yer; kullanıcı başlatır
      break;
    }
  // Kulaklık: kayıtlıysa kendiliğinden bağlanır, değilse yakındakiler aranır (Kulaklık ekranı)
  a2dp.set_local_name("DAXEN VANE");
  a2dp.set_ssid_callback(plOnFound);
  a2dp.set_auto_reconnect(true);
  a2dp.set_on_connection_state_changed(plOnState);
  a2dp.set_avrc_passthru_command_callback(plOnAvrc);
  a2dp.start(plA2dpData);
  plA2dpOn = true;
  sysLog("müzik", String(plCount()) + " şarkı" + (plCapped ? " (sınıra ulaşıldı)" : "") + ", kulaklık: " +
                      (plTarget.length() ? plTarget : String("seçilmedi")));
}

static void plTick() {
  uint8_t k = plAvrc;
  if (k) {
    plAvrc = 0;
    if (k == 0x44 || k == 0x46 || k == 0x45) plToggle();  // çal, duraklat, dur
    else if (k == 0x4B) plSkip(1);
    else if (k == 0x4C) plSkip(-1);
    else if (k == 0x41) plSetVol(plVol + 5);
    else if (k == 0x42) plSetVol(plVol - 5);
  }
  // Çalma yalnızca kulaklık bağlıyken ilerler (kopunca durur, bağlanınca sürer)
  bool should = plWant && plBtConnected() && plCur >= 0;
  if (should != plPlaying) {
    plPlaying = should;
    plGen++;
  }
  if (plEnded && plCmdTrack < 0 && plRbUsed() == 0) {
    plEnded = false;
    if (plRepeat == 2) plPlay(plCur);
    else {
      int j = plNextIndex(1);
      if (j >= 0) plPlay(j);
      else plPlay(plCur, 0, false);  // listenin sonu: başa sar, dur
    }
  }
  static uint32_t lastSave = 0;  // kaldığın yer ara ara saklanır (elektrik kesilirse kaybolmasın)
  if (plPlaying && millis() - lastSave > 30000) {
    lastSave = millis();
    plSave();
  }
}
