#pragma once
// Müzik oturumu · çalar: SD karttaki MP3'ler → MP3 çözücü (Helix) → halka arabellek → Bluetooth kulaklık
// (klasik Bluetooth, A2DP kaynağı, 44,1 kHz). Kulaklığın tuşları (AVRCP) çal/duraklat, sonraki, önceki.
// Yalnızca müzik oturumunun yazılımında derlenir (DX_MUSIC). Arayüzü apps/player.h.
// Çalma ilk kez eski müzik modülünde (fw-v39–v66) yazıldı; hoparlör kipi kullanıcı isteğiyle çıktı.
//
// Bellek sırası. fw-v89'da kart Bluetooth başlarken çöküyordu ("görev BTU_TASK, neden 29": Bluedroid
// bellek alamayıp boş göstericiye yazdı). Sebep: son çalınan şarkı kayıtlıyken çaların ~70 KB'ı (arabellek,
// çözücü, görev) Bluetooth'tan önce ayrılıyordu. Şimdi:
//  1. Şarkılar taranır, sıralanır, SD'deki dizine yazılır; taramanın belleği bırakılır.
//  2. Bluetooth (yalnız klasik; BLE'nin denetleyici belleği yığına döner) en çok boş bellekle başlar.
//  3. Çaların belleği kulaklık bağlıyken ilk çalışta, kalana göre ayrılır (arabellek 16, 12 ya da 8 KB);
//     gerekirse glif önbelleği ve ara bellek bırakılır. 18 KB taban kalmıyorsa çalmaz, nedenini ekranda
//     ve günlükte söyler (çökmez). Ayrılan bırakılmaz.
#include "BluetoothA2DPSource.h"
#include "MP3DecoderHelix.h"
#include <esp_bt.h>
#include <new>
#include "../core/memcalc.h"

static void playerOpenBt();  // kulaklık ekranı (apps/player.h)

// ============================================================================
// Şarkı listesi. Yollar açılışta bir kez taranır, sıralanır ve SD'deki dizin dosyasına yazılır; bellekte
// her şarkının dosyadaki yeri (4 bayt) kalır (önce yollar bellekte duruyordu: 600 şarkı ~40 KB). Açık
// dosyanın belleği SD bağlanırken ayrılmıştır (sys/sdlog.h); dizin yalnızca bir yuva tutar, o yüzden
// birkaç şarkılık (1 KB'a kadar) liste bellekte kalır. Dizin yazılamazsa (SD dolu) yollar bellekte kalır.
// ============================================================================
#define PL_IDX_FILE "/daxen/sys/muzik-liste.bin"
static const int PL_MAX = 600;                  // şarkı sınırı
static const uint32_t PL_BLOB_MAX = 40 * 1024;  // taramada yolların toplam boyu sınırı
static const int PL_PATH_MAX = 320;             // tek yolun sınırı (bayt; daha uzunu listeye alınmaz)
static std::vector<uint32_t> plOff;             // sıralı; dizin dosyasındaki (ya da plMem'deki) yer
static char* plMem = nullptr;                   // dizin yazılamadıysa yollar burada
static File plIdx;                              // dizin dosyası (okuma; plIdxMtx ile)
static SemaphoreHandle_t plIdxMtx = nullptr;
static bool plCapped = false;  // sınır aşıldı, bazı şarkılar listede yok
static int plLastIdx = -1;     // taramada bulunan, kayıtlı son şarkının yeri
static uint32_t plMemKeep = 1024;  // yolların toplamı bundan küçükse dizin dosyası açılmaz (testler değiştirir)

static int plCount() { return (int)plOff.size(); }
static String plPath(int i) {
  if (i < 0 || i >= plCount()) return String();
  if (plMem) return String(plMem + plOff[i]);
  char b[PL_PATH_MAX + 1];
  size_t n = 0;
  xSemaphoreTake(plIdxMtx, portMAX_DELAY);
  if (plIdx && plIdx.seek(plOff[i])) n = plIdx.read((uint8_t*)b, PL_PATH_MAX);
  xSemaphoreGive(plIdxMtx);
  b[n] = 0;
  return String(b);
}
static String plTrackName(int i) {
  String n = baseName(plPath(i));
  int d = n.lastIndexOf('.');
  return d > 0 ? n.substring(0, d) : n;
}
static String plFolderOf(int i) { return baseName(dirName(plPath(i))); }

// Sıralama anahtarı: trLower ile aynı (Türkçe büyük harfler küçüğe, I → ı, İ → i), ama bellek ayırmadan,
// bayt bayt. (Önce her yolun küçük harfli kopyası çıkarılıyordu: tarama sırasında ~40 KB daha.)
struct PlFold {
  const uint8_t* p;
  uint8_t b[4];
  uint8_t n = 0, k = 0;
  explicit PlFold(const char* s) : p((const uint8_t*)s) {}
  int next() {
    if (k == n) {
      if (!*p) return -1;
      uint8_t c = *p;
      int len = utf8Len(c), m = 0;
      while (m < len && p[m]) m++;
      memcpy(b, p, m);
      p += m;
      n = m;
      k = 0;
      if (m == 1) {
        if (c == 'I') {
          b[0] = 0xC4;  // ı
          b[1] = 0xB1;
          n = 2;
        } else if (c >= 'A' && c <= 'Z') {
          b[0] = c + 32;
        }
      } else if (m == 2) {
        switch (b[0] << 8 | b[1]) {
          case 0xC4B0: b[0] = 'i'; n = 1; break;  // İ
          case 0xC387: b[1] = 0xA7; break;        // Ç → ç
          case 0xC49E: b[1] = 0x9F; break;        // Ğ → ğ
          case 0xC396: b[1] = 0xB6; break;        // Ö → ö
          case 0xC59E: b[1] = 0x9F; break;        // Ş → ş
          case 0xC39C: b[1] = 0xBC; break;        // Ü → ü
        }
      }
    }
    return b[k++];
  }
};
static bool plLess(const char* a, const char* b) {
  PlFold x(a), y(b);
  for (;;) {
    int ca = x.next(), cb = y.next();
    if (ca != cb) return ca < cb;
    if (ca < 0) return false;
  }
}

static char* plTmp = nullptr;  // tarama sırasında yollar (tek parça)
static uint32_t plTmpUsed = 0, plTmpCap = 0;

static void plAdd(const String& p) {
  if (p.length() >= (unsigned)PL_PATH_MAX || plCount() >= PL_MAX || plTmpUsed + p.length() + 1 > plTmpCap) {
    plCapped = true;
    return;
  }
  plOff.push_back(plTmpUsed);
  memcpy(plTmp + plTmpUsed, p.c_str(), p.length() + 1);
  plTmpUsed += p.length() + 1;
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

// Muzik (ya da Müzik, Music, MP3) klasörleri; hiçbiri yoksa kökten iki kat aşağısı. Ada göre sıralanır,
// dizine yazılır. last: kayıtlı son şarkının yolu (yeri plLastIdx'e).
static void plScan(const String& last = String()) {
  if (plIdx) plIdx.close();
  free(plMem);
  plMem = nullptr;
  plOff.clear();
  plCapped = false;
  plLastIdx = -1;
  if (!plIdxMtx) plIdxMtx = xSemaphoreCreateMutex();
  if (!sdOk) return;
  plTmpCap = 0;
  for (uint32_t c = PL_BLOB_MAX; c >= 8192 && !plTmp; c /= 2) {
    plTmp = (char*)malloc(c);
    if (plTmp) plTmpCap = c;
  }
  if (!plTmp) return;
  plTmpUsed = 0;
  plOff.reserve(64);
  const char* dirs[] = {"/Muzik", "/Müzik", "/muzik", "/Music", "/music", "/MP3"};
  for (auto d : dirs)
    if (SD.exists(d)) plScanDir(d, 3);
  if (plOff.empty()) plScanDir("/", 2);
  std::sort(plOff.begin(), plOff.end(), [](uint32_t a, uint32_t b) { return plLess(plTmp + a, plTmp + b); });
  if (last.length())
    for (int i = 0; i < plCount(); i++)
      if (!strcmp(plTmp + plOff[i], last.c_str())) plLastIdx = i;
  // Dizin dosyası: yollar sırayla, her biri NUL ile biter
  std::vector<uint32_t> at;
  bool ok = !plOff.empty() && plTmpUsed > plMemKeep;
  if (ok) {
    if (!SD.exists("/daxen")) SD.mkdir("/daxen");
    if (!SD.exists("/daxen/sys")) SD.mkdir("/daxen/sys");
    File f = SD.open(PL_IDX_FILE, FILE_WRITE);
    ok = (bool)f;
    if (ok) {
      at.reserve(plOff.size());
      uint32_t pos = 0;
      for (uint32_t o : plOff) {
        size_t n = strlen(plTmp + o) + 1;
        if (f.write((const uint8_t*)plTmp + o, n) != n) {
          ok = false;
          break;
        }
        at.push_back(pos);
        pos += n;
      }
      f.close();
    }
    if (ok) {
      plIdx = SD.open(PL_IDX_FILE, FILE_READ);
      ok = (bool)plIdx;
    }
  }
  if (ok) {
    plOff.swap(at);
    free(plTmp);
  } else {
    char* m = plOff.empty() ? nullptr : (char*)realloc(plTmp, plTmpUsed);  // küçültme yerinde olur
    if (m) plMem = m;
    else if (plOff.empty()) free(plTmp);
    else plMem = plTmp;
  }
  plTmp = nullptr;
  plOff.shrink_to_fit();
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
    if (fs > end - pos - 10) break;  // bozuk boy (taşma döngüsü olmasın)
    bool isT = !memcmp(fh, "TIT2", 4), isA = !memcmp(fh, "TPE1", 4);
    if ((isT || isA) && fs > 1 && fs < 512) {
      uint8_t buf[512];
      int r = f.read(buf, fs);
      String t = plId3Text(buf, std::max(0, r));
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
// Çalma: çözücü görevi arabelleği doldurur, Bluetooth görevi (plA2dpData) boşaltır. Arabelleğin kuyruğunu
// yalnızca Bluetooth görevi ilerletir; şarkı değişince çözücü onu "dönem" artırarak sıfırlar (kilitli).
// ============================================================================
static uint32_t plRbFrames = 0;  // arabellek (çerçeve: sol + sağ 16 bit); ilk çalışta ayrılır
static int16_t* plRb = nullptr;
static volatile uint32_t plRbHead = 0, plRbTail = 0, plRbEpoch = 0;
static portMUX_TYPE plRbMux = portMUX_INITIALIZER_UNLOCKED;
static inline uint32_t plRbUsed() { return plRbHead - plRbTail; }
static inline uint32_t plRbFree() { return plRbFrames - plRbUsed(); }
static void plRbDrop() {
  portENTER_CRITICAL(&plRbMux);
  plRbTail = plRbHead;
  plRbEpoch = plRbEpoch + 1;
  portEXIT_CRITICAL(&plRbMux);
}

static BluetoothA2DPSource a2dp;
static bool plA2dpOn = false;
static libhelix::MP3DecoderHelix* plMp3 = nullptr;
static TaskHandle_t plDec = nullptr;  // çözücü görevi (ilk çalışta açılır)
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
static volatile uint8_t plDecFail = 0;  // çözücüden: 1 bellek yetmedi, 2 dosya çözülemedi, 3 dosya açılamadı
static volatile uint32_t plFilePos = 0;  // çözücünün okuduğu yer (kaldığın yer)
static uint32_t plRs = 0;

static int plCur = -1;
static bool plCued = false;  // seçili şarkı çözücüye henüz verilmedi (açılışta geri yüklenen)
static uint32_t plCueOff = 0, plCueStart = 0;
static int plVol = 60;  // 0-100
static bool plShuffle = false;
static uint8_t plRepeat = 1;  // 0 kapalı, 1 liste, 2 tek şarkı
static String plTitle, plArtist, plFolder;
static volatile uint32_t plGen = 0;    // şarkı bilgisi değişti (arayüz yeniden çizer)
static volatile uint32_t plBtGen = 0;  // kulaklık listesi ya da bağlantı değişti
static String plErr;                   // çalarken bir sorun (bellek, dosya)
static uint8_t plBadRun = 0;           // art arda çözülemeyen şarkı

static void plPcmOut(int16_t l, int16_t r) {
  while (plRbFree() == 0) {
    if (plFlush || plCmdTrack >= 0) return;
    vTaskDelay(2);
  }
  uint32_t i = (plRbHead % plRbFrames) * 2;
  plRb[i] = l;
  plRb[i + 1] = r;
  __sync_synchronize();  // örnek, baş ilerlemeden yazılmış olsun (öteki çekirdek okuyor)
  plRbHead = plRbHead + 1;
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
  int32_t n = 0;
  if (plPlaying && plRb) {
    portENTER_CRITICAL(&plRbMux);
    uint32_t ep = plRbEpoch, tail = plRbTail, avail = plRbHead - tail;
    portEXIT_CRITICAL(&plRbMux);
    n = std::min<int32_t>(count, (int32_t)std::min<uint32_t>(avail, plRbFrames));
    int32_t g = plVol * plVol * 256 / 10000;
    for (int32_t i = 0; i < n; i++) {
      uint32_t k = ((tail + i) % plRbFrames) * 2;
      f[i].channel1 = (int16_t)((plRb[k] * g) >> 8);
      f[i].channel2 = (int16_t)((plRb[k + 1] * g) >> 8);
    }
    portENTER_CRITICAL(&plRbMux);
    bool same = ep == plRbEpoch;  // okurken şarkı değiştiyse kuyruk yerinde kalır
    if (same) plRbTail = tail + n;
    portEXIT_CRITICAL(&plRbMux);
    if (same) plFrames = plFrames + n;
  }
  for (int32_t i = n; i < count; i++) f[i].channel1 = f[i].channel2 = 0;
  return count;
}

static void plDecoderTask(void*) {
  static uint8_t buf[1024];
  uint32_t dry = 0;  // şarkı başından beri ses çıkmadan okunan
  for (;;) {
    if (plCmdTrack >= 0) {
      int t = plCmdTrack;
      uint32_t off = plCmdOffset;
      plCmdTrack = -1;
      if (plFile) plFile.close();
      plRbDrop();  // eski sesi at
      plFrames = 0;
      plBitrate = 0;
      plDurMs = 0;
      plBaseMs = 0;
      plRs = 0;
      plEnded = false;
      dry = 0;
      plMp3->end();  // iç durum sıfırlanır; aynı boylar hemen geri alınır
      if (!plMp3->begin()) {
        plDecFail = 1;
      } else {
        plFile = SD.open(plPath(t));
        if (!plFile) plDecFail = 3;
      }
      if (plFile) {
        plAudioStart = plCmdStart;
        plFileSize = plFile.size();
        uint32_t at = off > plAudioStart && off < plFileSize ? off : plAudioStart;
        plFile.seek(at);
        plFilePos = at;
        plCmdOffset = off > plAudioStart ? off : 0;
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
    uint32_t h0 = plRbHead;
    plMp3->write(buf, n);
    if (plRbHead != h0) {
      dry = 0;
    } else if ((dry += n) > 64 * 1024) {  // 64 KB okundu, ses çıkmadı: MP3 değil ya da bozuk
      plDecFail = 2;
      plEnded = true;
    }
    vTaskDelay(1);  // çözücü arayüzden önceliklidir: her parçadan sonra arayüz de sırasını alsın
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
static String plTarget;  // seçilen kulaklık (adıyla); arayüz görevinin
static char plTargetC[64] = "";  // Bluetooth görevinin baktığı kopya (plBtMtx altında)
static SemaphoreHandle_t plBtMtx = nullptr;
static volatile uint8_t plAvrc = 0;
static bool plSafe = false;  // güvenli açılış: kayıtlı kulaklığa kendiliğinden bağlanılmaz (plGuardBegin)

static void plSetTarget(const String& name) {
  plTarget = name;
  xSemaphoreTake(plBtMtx, portMAX_DELAY);
  strncpy(plTargetC, name.c_str(), sizeof plTargetC - 1);
  plTargetC[sizeof plTargetC - 1] = 0;
  xSemaphoreGive(plBtMtx);
}

static bool plOnFound(const char* ssid, esp_bd_addr_t, int rssi) {
  if (!ssid || !ssid[0]) return false;
  xSemaphoreTake(plBtMtx, portMAX_DELAY);
  bool have = false;
  for (auto& d : plFound)
    if (d.name == ssid) {
      d.rssi = rssi;
      have = true;
    }
  if (!have && plFound.size() < 12) {
    plFound.push_back({String(ssid), rssi});
    plBtGen++;
  }
  bool pick = plTargetC[0] && !strcmp(ssid, plTargetC);  // true: bu cihaza bağlan
  xSemaphoreGive(plBtMtx);
  return pick;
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
  prefs.putUInt("off", plCued ? plCueOff : plFilePos);  // hiç çalınmadıysa geri yüklenen yer kalır
  prefs.putInt("ses", plVol);
  prefs.putBool("kar", plShuffle);
  prefs.putUChar("tek", plRepeat);
  prefs.putString("kul", plTarget);
  prefs.end();
}

// Açılış koruması. Her açılışta sayaç artar; 60 sn sorunsuz çalışınca ya da düzgün çıkışta sıfırlanır.
// Art arda iki açılış yarıda kaldıysa (çökme, elektrik kesilmesi) bu açılış güvenlidir: kayıtlı kulaklığa
// kendiliğinden bağlanılmaz, son şarkı yüklenmez (kart yine açılır; kulaklık listeden seçilince bağlanır).
static bool plGuardDone = false;
static void plGuardBegin() {
  uint8_t n;
  {
    Lock l;
    prefs.begin("muzik", false);
    n = prefs.getUChar("bas", 0);
    prefs.putUChar("bas", n >= 200 ? 200 : n + 1);
    prefs.end();
  }
  plSafe = n >= 2;
  if (plSafe) {
    plErr = "Önceki açılış yarıda kaldı: kulaklığı listeden seç";
    sysLog("müzik", "art arda " + String(n) + " açılış yarıda kaldı: güvenli açılış (kendiliğinden bağlanma ve son şarkı yok)");
  }
}
static void plGuardOk() {
  if (plGuardDone) return;
  plGuardDone = true;
  Lock l;
  prefs.begin("muzik", false);
  prefs.putUChar("bas", 0);
  prefs.end();
}

static void plBtPick(const String& name) {
  if (plSafe) {
    plSafe = false;
    if (plErr.startsWith("Önceki açılış")) plErr = "";
  }
  if (name == plTarget) {
    plSetTarget(name);  // güvenli açılıştan sonra: artık bulununca bağlanır
    return;
  }
  plSetTarget(name);  // bir sonraki aramada bulununca bağlanır
  plSave();
  if (plBtConnected()) {
    a2dp.clean_last_connection();
    a2dp.disconnect();
  }
  plBtGen++;
}

static void plBtForget() {
  plSetTarget("");
  if (plA2dpOn) {
    a2dp.clean_last_connection();
    a2dp.disconnect();
  }
  plSave();
  plBtGen++;
}

// ============================================================================
// Çalar belleği: kulaklık bağlıyken ilk çalışta bir kez ayrılır, bırakılmaz. Bağlanmadan ayrılmaz:
// bağlanırken Bluetooth ~12 KB daha ister (ölçüm, A2DP kaynağı) ve alamazsa çöker.
// ============================================================================
static const uint32_t PL_DEC_STACK = 5 * 1024;  // çözücü görevi (Helix ~1 KB, FAT'ın uzun ad tamponu 0,5 KB, SD)
static const uint32_t PL_HELIX = 31 * 1024;     // çözücü: ~24 KB iç durum (en büyük parça 8,5 KB) + 2 KB çerçeve + 4,5 KB PCM
static const uint32_t PL_HELIX_BLOCK = 9 * 1024;
static const uint32_t PL_FILE = 1024;           // açık MP3 dosyası (FAT yuvası önceden ayrılı; stdio ve VFS kaydı)
static const uint32_t PL_RB_KB[] = {16, 12, 8};  // arabellek: 16 KB ~93 ms, 12 KB ~70 ms, 8 KB ~46 ms
// Taban (18 KB) çalarken Bluetooth'un anlık ayırmalarına kalır (Araçlar'da Wi-Fi'ninkilere kaldığı gibi)
static uint32_t plNeed(uint32_t rb) { return PL_HELIX + PL_DEC_STACK + PL_FILE + rb + MEM_FLOOR; }

static bool plMemFail(uint32_t need) {
  uint32_t fr = sysHeapFree();
  plErr = "Bellek yetmedi: çalar ~" + String(need / 1024) + " KB istiyor, " + String(fr / 1024) + " KB boş";
  static uint32_t lastLog = 0;
  if (!lastLog || millis() - lastLog > 30000) {
    lastLog = millis();
    sysLog("müzik", plErr + ", en büyük blok " + String(sysHeapMaxAlloc() / 1024) + " KB");
  }
  plGen++;
  return false;
}

// Yetmiyorsa ve bırakınca yetecekse: önce glif önbelleği (harfler SD'den okunur, biraz yavaşlar), sonra
// büyük rakamların ara belleği (rakamlar doğrudan çizilir). Yetmeyecekse hiçbiri bırakılmaz.
static bool plFreeUp(uint32_t need) {
  uint32_t fr = sysHeapFree();
  if (fr >= need) return true;
  uint32_t spb = sprOk ? SPR_W * SPR_H / 2 : 0;
  if (fr + gcBytes() + spb < need) return false;
  uint32_t got = gcRelease();
  if (sysHeapFree() < need && sprOk) {
    spr.deleteSprite();
    sprOk = false;
    got += spb;
  }
  sysLog("bellek", "çalara yer açıldı: " + String(got / 1024) + " KB (glif önbelleği" + String(sprOk ? "" : ", ara bellek") + ")");
  return sysHeapFree() >= need;
}

static bool plArm() {
  if (plDec && plRb) return true;
  if (!plDec) {
    uint32_t need = plNeed(PL_RB_KB[2] * 1024);  // en küçük arabellekle
    if (!plFreeUp(need)) return plMemFail(need);
    if (sysHeapMaxAlloc() < PL_HELIX_BLOCK + 512) return plMemFail(need);
    if (!plMp3) plMp3 = new (std::nothrow) libhelix::MP3DecoderHelix(plOnPcm);
    if (!plMp3) return plMemFail(need);
    plMp3->setMaxPCMSize(1152 * 2 * 2 + 8);  // en büyük çerçeve: 1152 örnek × 2 kanal (varsayılan 5 KB)
    if (!plMp3->begin()) return plMemFail(need);
    // Çözücü arayüzden (çekirdek görevi, öncelik 3) önce gelir: ağır bir ekran ses arabelleğini
    // boşaltmasın. Arabellek doluyken uyur; her parçadan sonra da arayüze sıra verir.
    TaskHandle_t dec = nullptr;
    if (xTaskCreatePinnedToCore(plDecoderTask, "mp3", PL_DEC_STACK, nullptr, K_CORE_PRIO + 1, &dec, 1) != pdPASS || !dec) {
      plMp3->end();
      return plMemFail(need);
    }
    plDec = dec;
    kAdopt("mp3", dec, K_CORE_PRIO + 1, 1, PL_DEC_STACK, "MP3 çözücü (SD → kulaklık)");
  }
  // Arabellek: kalan belleğe göre (açılacak MP3 dosyasına ve tabana yer kalsın). Sığmazsa çözücü ve görev
  // kalır, bir sonraki çalışta yeniden denenir.
  for (uint32_t kb : PL_RB_KB) {
    uint32_t b = kb * 1024;
    if (sysHeapFree() < b + PL_FILE + MEM_FLOOR || sysHeapMaxAlloc() < b + 512) continue;
    plRb = (int16_t*)malloc(b);
    if (plRb) {
      plRbFrames = b / 4;
      break;
    }
  }
  if (!plRb) return plMemFail(PL_RB_KB[2] * 1024 + PL_FILE + MEM_FLOOR);
  sysLog("bellek", "çalar hazır: arabellek " + String(plRbFrames * 4 / 1024) + " KB (" + String(plRbFrames * 1000 / 44100) +
                       " ms), " + String(sysHeapFree() / 1024) + " KB boş, en büyük blok " + String(sysHeapMaxAlloc() / 1024) + " KB");
  return true;
}
static bool plReady() { return plDec && plRb; }

// ============================================================================
// Komutlar (arayüzden ve kulaklık tuşlarından)
// ============================================================================
// Seçili şarkıyı çözücüye verir (çalar belleği yoksa ayırır)
static bool plCue() {
  if (!plBtConnected()) return true;  // kulaklık bağlanınca (plTick)
  if (!plArm()) {
    plWant = false;
    return false;
  }
  if (plErr.startsWith("Bellek yetmedi")) plErr = "";
  plCmdStart = plCueStart;
  plCmdOffset = plCueOff;
  plFlush = true;
  plCmdTrack = plCur;
  plCued = false;
  return true;
}

static void plPlay(int i, uint32_t offset = 0, bool start = true) {
  if (plOff.empty()) return;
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
  if (!plSafe && !plBadRun) plErr = "";  // sorunlu dosyanın uyarısı sıradaki çalana dek kalır
  plCueStart = audio;
  plCueOff = offset;
  plCued = true;
  plWant = start;
  if (!plReady() || !start) {  // çözücü henüz bu şarkıda değil: süre ve konum sıfırdan
    plBaseMs = 0;
    plDurMs = 0;
    plFrames = 0;
  }
  if (start) plCue();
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
    if (plWant && plCued) plCue();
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
// Başlangıç (music_main.cpp sırasıyla çağırır) ve tik (çekirdek servisi, 20 ms)
// ============================================================================
static String plLast;  // kayıtlı son şarkı (yolu ve yeri)
static uint32_t plLastOff = 0;

// Kayıtlı ayarlar (tarama, kayıtlı son şarkının yerini bulmak için yolunu ister)
static void plLoadPrefs() {
  if (!plBtMtx) plBtMtx = xSemaphoreCreateMutex();
  Lock l;
  prefs.begin("muzik", true);
  plLast = prefs.getString("yol", "");
  plLastOff = prefs.getUInt("off", 0);
  plVol = constrain(prefs.getInt("ses", 60), 0, 100);
  plShuffle = prefs.getBool("kar", false);
  plRepeat = prefs.getUChar("tek", 1) % 3;
  String k = prefs.getString("kul", "");
  prefs.end();
  plSetTarget(k);
  if (plSafe) {  // güvenli açılış: kulaklık listeden seçilene kadar bulununca bağlanılmaz
    xSemaphoreTake(plBtMtx, portMAX_DELAY);
    plTargetC[0] = 0;
    xSemaphoreGive(plBtMtx);
  }
}

// Bluetooth: yalnız klasik kipte (BLE'nin denetleyici belleği yığına döner; Arduino ikili kipte açardı).
// Kayıtlıysa kulaklığa kendiliğinden bağlanır, değilse yakındakiler aranır (Kulaklık ekranı).
static bool plBtStart() {
  if (!plBtMtx) plBtMtx = xSemaphoreCreateMutex();
  if (esp_bt_controller_get_status() == ESP_BT_CONTROLLER_STATUS_IDLE) {
    esp_bt_controller_mem_release(ESP_BT_MODE_BLE);
    esp_bt_controller_config_t cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    cfg.mode = ESP_BT_MODE_CLASSIC_BT;
    esp_err_t e = esp_bt_controller_init(&cfg);
    if (e == ESP_OK) e = esp_bt_controller_enable(ESP_BT_MODE_CLASSIC_BT);
    if (e != ESP_OK) {
      plErr = "Bluetooth başlatılamadı (" + String((int)e) + ")";
      sysLog("müzik", plErr);
      return false;
    }
  }
  a2dp.set_local_name("DAXEN VANE");
  a2dp.set_ssid_callback(plOnFound);
  a2dp.set_auto_reconnect(!plSafe);
  a2dp.set_on_connection_state_changed(plOnState);
  a2dp.set_avrc_passthru_command_callback(plOnAvrc);
  a2dp.start(plA2dpData);
  plA2dpOn = true;
  sysLog("müzik", String(plCount()) + " şarkı" + (plCapped ? " (sınıra ulaşıldı)" : "") + (plMem ? " (dizin bellekte)" : "") +
                      ", kulaklık: " + (plTarget.length() ? plTarget : String("seçilmedi")) + (plSafe ? " (güvenli açılış)" : ""));
  sysLog("bellek", "Bluetooth başladı: " + String(sysHeapFree() / 1024) + " KB boş, en büyük blok " +
                       String(sysHeapMaxAlloc() / 1024) + " KB");
  return true;
}

// Kaldığın yer: yalnızca bilgisi (başlık, konum). Çalar belleği kullanıcı çalınca ayrılır.
static void plRestore() {
  if (!plSafe && plLastIdx >= 0) plPlay(plLastIdx, plLastOff, false);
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
  static bool wasConn = false;
  bool conn = plBtConnected();
  if (conn != wasConn) {
    wasConn = conn;
    sysLog("müzik", conn ? "kulaklık bağlandı: " + String(sysHeapFree() / 1024) + " KB boş, en büyük blok " +
                               String(sysHeapMaxAlloc() / 1024) + " KB"
                         : String("kulaklık ayrıldı"));
  }
  // Çözücüden gelen sorun
  uint8_t fail = plDecFail;
  if (fail) {
    plDecFail = 0;
    if (fail == 1) {
      plWant = false;
      plErr = "Bellek yetmedi (MP3 çözücü)";
      sysLog("müzik", plErr + ": " + String(sysHeapFree() / 1024) + " KB boş");
    } else {
      plErr = (fail == 2 ? "Çözülemedi: " : "Açılamadı: ") + plTrackName(plCur);
      sysLog("müzik", plErr);
      if (++plBadRun >= 3) {  // üst üste üç sorunlu dosya: durur (liste boyunca dönmesin)
        plWant = false;
        plEnded = false;
        plErr = "Şarkılar okunamıyor (SD kartı denetle)";
      } else {
        plEnded = true;  // sıradakine geç
      }
    }
    plGen++;
  }
  if (plBadRun && plPlaying && plFrames > 44100) {  // bu şarkı çalıyor: sorunlu dosya dizisi bitti
    plBadRun = 0;
    if (plErr.startsWith("Çözülemedi") || plErr.startsWith("Açılamadı")) plErr = "";
    plGen++;
  }
  if (plWant && plCued && conn && plCmdTrack < 0) plCue();  // çalmak istendi, kulaklık şimdi bağlandı
  // Çalma yalnızca kulaklık bağlıyken ilerler (kopunca durur, bağlanınca sürer)
  bool should = plWant && conn && plCur >= 0 && !plCued && plReady();
  if (should != plPlaying) {
    plPlaying = should;
    plGen++;
  }
  if (plEnded && plCmdTrack < 0 && plRbUsed() == 0) {
    plEnded = false;
    if (plRepeat == 2 && !plBadRun) plPlay(plCur);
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
  if (!plGuardDone && millis() > 60000) plGuardOk();
}
