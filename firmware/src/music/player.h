#pragma once
// Müzik oturumu · çalar: SD karttaki MP3'ler → MP3 çözücü (Helix) → Bluetooth kulaklık (klasik Bluetooth,
// A2DP kaynağı, 44,1 kHz). Kulaklığın tuşları (AVRCP) çal/duraklat, sonraki, önceki, ses.
// Yalnızca müzik oturumunun yazılımında derlenir (DX_MUSIC). Arayüzü apps/player.h.
//
// Bellek, kartta yaşananlara göre:
//  - fw-v89: son şarkı kayıtlıyken çaların ~70 KB'ı Bluetooth'tan önce ayrılıyordu; Bluetooth başlarken
//    çöktü ("görev BTU_TASK, neden 29": Bluedroid bellek alamadı).
//  - fw-v93: sıra düzeldi, çökmedi; ama çalar (çözücü görevi + 16 KB arabellek + kitaplığın tamponları,
//    ~52 KB) Bluetooth'tan sonra sığmadı, çalmadı.
// Şimdi: çözülmüş ses arabelleği yok. Bluetooth ses istedikçe MP3 çerçevesi orada çözülür; sıkıştırılmış veriyi
// SD'den küçük bir okuyucu görev ön belleğe taşır (Bluetooth görevi SD'ye hiç dokunmaz).
// Çalar ~31 KB: Helix'in iç durumu ~24 KB (kulaklık bağlıyken ilk çalışta ayrılır, bırakılmaz) + giriş
// 2,5 KB + çözülmüş çerçeve 4,5 KB (durağan). Sıra: şarkı taraması (belleği bırakılır) → Bluetooth →
// kaldığın şarkının yalnızca bilgisi → ilk çalışta çözücü.
#include "BluetoothA2DPSource.h"
#ifndef HOST
extern "C" void plHxReset(void* h);  // music/hxreset.c: çözücüyü yerinde sıfırlar (bellek bırakmadan)
#include <esp_bt.h>  // klasik Bluetooth gönderim gücü
#endif
#include "MP3DecoderHelix.h"  // Helix'in kendi işlevleri (MP3Decode); sarmalayıcı sınıfı kullanılmıyor
#include "../core/memcalc.h"
#include "dsp.h"    // ses masası: ekolayzır, yankı, 8D, hız…
#include "scope.h"  // tayf, vuruş, tempo (sahne için)
#include "btpaket.h"  // Bluetooth ses paketinin belleği

static void playerOpenBt();   // kulaklık ekranı (apps/player.h)
static void playerOpenLib();  // kitaplık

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
// Dizin dosyası her okumada açılıp kapanır (sürekli açık durmaz): müzik oturumunda SD'de aynı anda açık
// dosya sınırı 3 (sys/sdlog.h), her yuva ~4 KB; o bellek Bluetooth'un ses sırasına gider.
static bool plIdx = false;                      // dizin SD'de hazır (yollar oradan; plIdxMtx ile okunur)
static SemaphoreHandle_t plIdxMtx = nullptr;
static bool plCapped = false;  // sınır aşıldı, bazı şarkılar listede yok
static int plLastIdx = -1;     // taramada bulunan, kayıtlı son şarkının yeri
// Favoriler: SD'de yollar (satır satır), bellekte sıralı liste numaraları (şarkı başına 2 bayt)
#define PL_FAV_FILE "/daxen/sys/muzik-favori.txt"
static std::vector<uint16_t> plFav;
static bool plFavOnly = false;  // sıradaki ve karışık yalnızca favorilerden (kitaplıkta Favoriler'den seçilince)
static uint32_t plMemKeep = 1024;  // yolların toplamı bundan küçükse dizin dosyası açılmaz (testler değiştirir)

static int plCount() { return (int)plOff.size(); }
static String plPath(int i) {
  if (i < 0 || i >= plCount()) return String();
  if (plMem) return String(plMem + plOff[i]);
  char b[PL_PATH_MAX + 1];
  size_t n = 0;
  xSemaphoreTake(plIdxMtx, portMAX_DELAY);
  if (plIdx) {
    File f = SD.open(PL_IDX_FILE, FILE_READ);
    if (f && f.seek(plOff[i])) n = f.read((uint8_t*)b, PL_PATH_MAX);
    if (f) f.close();
  }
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
// Kısa ad (ana ekran): sondaki "(Prod. by …)", "(feat. …)", "[Official Video]" gibi ekler atılır
static String plShortTitle(const String& t) {
  String s = t;
  for (;;) {
    s.trim();
    int n = s.length();
    if (n < 2 || (s[n - 1] != ')' && s[n - 1] != ']')) break;
    int o = s.lastIndexOf(s[n - 1] == ')' ? '(' : '[');
    if (o <= 0) break;
    s = s.substring(0, o);
  }
  s.trim();
  return s.length() ? s : t;
}

// Kitaplıkta atlama: her şarkının ilk harfi (1 bayt) ve klasörlerin ilk şarkısı. Taramada, yollar hâlâ
// bellekteyken çıkarılır (sonradan SD'deki dizinden tek tek okumak gerekmesin).
static const char* const PL_ABC[] = {"A", "B", "C", "Ç", "D", "E", "F", "G", "H", "I", "İ", "J", "K", "L", "M", "N",
                                     "O", "Ö", "P", "Q", "R", "S", "Ş", "T", "U", "Ü", "V", "W", "X", "Y", "Z", "#"};
static const int PL_ABC_N = 32, PL_DIRS_MAX = 40;
static std::vector<uint8_t> plLetter;    // şarkı başına PL_ABC sırası
static std::vector<uint16_t> plDirAt;    // her klasörün listedeki ilk şarkısı (ada göre sıralı yollarda)
static uint8_t plLetterOf(const char* name) {
  const uint8_t* p = (const uint8_t*)name;
  uint8_t c = p[0];
  if (c >= 'a' && c <= 'z') c -= 32;
  if (c >= 'A' && c <= 'Z') {
    if (c == 'I' && p[0] == 'i') return 10;  // i → İ (Türkçe)
    static const uint8_t AT[26] = {0, 1, 2, 4, 5, 6, 7, 8, 9, 11, 12, 13, 14, 15, 16, 18, 19, 20, 21, 23, 24, 26, 27, 28, 29, 30};
    return AT[c - 'A'];
  }
  if (c == 0xC3 || c == 0xC4 || c == 0xC5) {
    switch (c << 8 | p[1]) {
      case 0xC387: case 0xC3A7: return 3;   // Ç ç
      case 0xC49E: case 0xC49F: return 7;   // Ğ ğ → G
      case 0xC4B0: return 10;               // İ
      case 0xC4B1: return 9;                // ı → I
      case 0xC396: case 0xC3B6: return 17;  // Ö ö
      case 0xC59E: case 0xC59F: return 22;  // Ş ş
      case 0xC39C: case 0xC3BC: return 25;  // Ü ü
    }
  }
  return 31;
}
static void plIndexJumps(const char* blob) {
  int n = plCount();
  plLetter.clear();
  plDirAt.clear();
  plLetter.reserve(n);
  for (int i = 0; i < n; i++) {
    const char* p = blob + plOff[i];
    const char* sl = strrchr(p, '/');
    plLetter.push_back(plLetterOf(sl ? sl + 1 : p));
    size_t dl = sl ? sl - p : 0;
    bool known = false;  // bu klasör daha önce görüldü mü (üst klasörün şarkıları alt klasörün iki yanına düşebilir)
    for (uint16_t k : plDirAt) {
      const char* q = blob + plOff[k];
      const char* qs = strrchr(q, '/');
      if ((size_t)(qs ? qs - q : 0) == dl && !strncmp(p, q, dl)) {
        known = true;
        break;
      }
    }
    if (!known && plDirAt.size() < (size_t)PL_DIRS_MAX) plDirAt.push_back(i);
  }
}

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
  plIdx = false;
  free(plMem);
  plMem = nullptr;
  plOff.clear();
  plLetter.clear();
  plDirAt.clear();
  plCapped = false;
  plLastIdx = -1;
  plFav.clear();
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
  plIndexJumps(plTmp);
  // Favoriler: yollar hâlâ bellekteyken eşlenir (SD'den tek tek aramak gerekmesin)
  plFav.clear();
  {
    File ff = SD.open(PL_FAV_FILE, FILE_READ);
    if (ff) {
      std::vector<String> favs;
      while (ff.available() && favs.size() < 300) {
        String l = ff.readStringUntil('\n');
        l.trim();
        if (l.length()) favs.push_back(l);
      }
      ff.close();
      for (int i = 0; i < plCount() && !favs.empty(); i++)
        for (size_t k = 0; k < favs.size(); k++)
          if (favs[k] == plTmp + plOff[i]) {
            plFav.push_back(i);
            favs.erase(favs.begin() + k);
            break;
          }
    }
  }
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
      plIdx = SD.exists(PL_IDX_FILE);
      ok = plIdx;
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
// Değişken bit hızlı (VBR) dosyalar: ilk çerçevedeki Xing/Info ya da VBRI etiketi toplam çerçeve sayısını
// (doğru süre) ve Xing'te 100 noktalı yer tablosunu (doğru sarma) verir. Etiket yoksa süre ilk çerçevenin
// bit hızından tahmin edilir (sabit bit hızlı dosyalarda doğrudur).
// ============================================================================
struct PlXing {
  uint32_t frames = 0, bytes = 0, durMs = 0;
  uint8_t toc[100];
  bool hasToc = false;
};
static PlXing plX;  // seçili şarkının
static uint32_t plBe32(const uint8_t* p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static bool plParseXing(File& f, uint32_t start, PlXing& x) {
  x = PlXing();
  uint8_t b[512];
  f.seek(start);
  int n = (int)f.read(b, sizeof b);
  for (int i = 0; i + 4 <= n && i < 256; i++) {
    if (b[i] != 0xFF || (b[i + 1] & 0xE0) != 0xE0) continue;
    int ver = (b[i + 1] >> 3) & 3, layer = (b[i + 1] >> 1) & 3, bri = b[i + 2] >> 4, sri = (b[i + 2] >> 2) & 3;
    if (ver == 1 || layer != 1 || bri == 0 || bri == 15 || sri == 3) continue;  // Layer III çerçeve başı değil
    static const uint16_t RATES[3] = {44100, 48000, 32000};
    uint32_t rate = RATES[sri] >> (ver == 3 ? 0 : ver == 2 ? 1 : 2);
    uint32_t spf = ver == 3 ? 1152 : 576;
    bool mono = (b[i + 3] >> 6) == 3;
    int side = ver == 3 ? (mono ? 17 : 32) : (mono ? 9 : 17);
    int t = i + 4 + side;
    if (t + 8 <= n && (!memcmp(b + t, "Xing", 4) || !memcmp(b + t, "Info", 4))) {
      uint32_t fl = plBe32(b + t + 4);
      int q = t + 8;
      if ((fl & 1) && q + 4 <= n) x.frames = plBe32(b + q), q += 4;
      if ((fl & 2) && q + 4 <= n) x.bytes = plBe32(b + q), q += 4;
      if ((fl & 4) && q + 100 <= n) memcpy(x.toc, b + q, 100), x.hasToc = true;
    } else if (i + 36 + 18 <= n && !memcmp(b + i + 36, "VBRI", 4)) {
      x.bytes = plBe32(b + i + 36 + 10);
      x.frames = plBe32(b + i + 36 + 14);
    }
    if (x.frames) x.durMs = (uint32_t)((uint64_t)x.frames * spf * 1000ULL / rate);
    return x.durMs > 0;
  }
  return false;
}

// ============================================================================
// Çalma. Bluetooth görevi ses istedikçe (plA2dpData, ~30 ms'de bir) gereken MP3 çerçeveleri SD'den
// okunup çözülür (çerçeve başına ~5 ms, 26 ms'lik ses). Arayüz şarkıyı plDecMtx altında açar ya da
// değiştirir; Bluetooth görevi kilidi o an alamazsa sessizlik verir (beklemez).
// ============================================================================
// Kitaplığın (ESP32-A2DP 1.8.12) bir açığı kapatılır. Kulaklık kendisi bağlanırsa (açılınca son
// kaynağına bağlanır) ve kitaplık o sırada kulaklık arıyorsa, durum makinesi bağlantıyı yok sayıyordu:
// arama 12,8 sn'de bir yeniden başlıyor, radyo arama ile ses arasında bölünüyordu. fw-v95'te kartta ilk
// şarkı ~2 sn'de bir takıldı, 2:02'de kesildi; sonraki şarkı temizdi. Şimdi bağlanınca arama durur,
// durum "bağlı"ya geçer (ses akışını kitaplık açar), bağlıyken arama sonucu ve yeniden arama yok sayılır.
#ifndef HOST
class PlSource : public BluetoothA2DPSource {
 public:
  bool plLinked() const { return connection_state == ESP_A2D_CONNECTION_STATE_CONNECTED; }

 protected:
  void app_gap_callback(esp_bt_gap_cb_event_t ev, esp_bt_gap_cb_param_t* p) override {
    if (plLinked()) {
      if (ev == ESP_BT_GAP_DISC_RES_EVT) return;
      if (ev == ESP_BT_GAP_DISC_STATE_CHANGED_EVT && p->disc_st_chg.state == ESP_BT_GAP_DISCOVERY_STOPPED) {
        discovery_active = false;  // kitaplık burada aramayı yeniden başlatırdı
        return;
      }
    }
    BluetoothA2DPSource::app_gap_callback(ev, p);
  }
  void bt_app_av_sm_hdlr(uint16_t event, void* param) override {
    auto* a = (esp_a2d_cb_param_t*)param;
    bool lost = s_a2d_state == APP_AV_STATE_DISCOVERING || s_a2d_state == APP_AV_STATE_DISCOVERED ||
                s_a2d_state == APP_AV_STATE_UNCONNECTED;
    BluetoothA2DPSource::bt_app_av_sm_hdlr(event, param);
    if (lost && event == ESP_A2D_CONNECTION_STATE_EVT && a && a->conn_stat.state == ESP_A2D_CONNECTION_STATE_CONNECTED) {
      s_a2d_state = APP_AV_STATE_CONNECTED;
      s_media_state = 0;  // boşta: bir sonraki kalp atışında (10 sn içinde) ses akışı istenir
      memcpy(peer_bd_addr, a->conn_stat.remote_bda, ESP_BD_ADDR_LEN);
      set_last_connection(peer_bd_addr);  // sonraki açılışta doğrudan buna bağlanır
      if (discovery_active) esp_bt_gap_cancel_discovery();
    }
  }
};
static PlSource a2dp;
#else
static BluetoothA2DPSource a2dp;
#endif
static bool plA2dpOn = false;
static HMP3Decoder plHx = nullptr;  // Helix (~24 KB): ilk çalışta ayrılır, bırakılmaz
static SemaphoreHandle_t plDecMtx = nullptr;
static File plFile;
static uint8_t plIn[2560];  // MP3 girişi: en büyük çerçeve 1441 B + bir okuma
static uint8_t* plInPtr = plIn;
static int plInLen = 0;
static bool plInEof = false;
static int16_t plPcm[1152 * 2];  // çözülmüş çerçeve: en çok 1152 örnek × 2 kanal
static int plPcmN = 0, plPcmCh = 2;  // çerçevedeki örnek (kanal başına), kanal
static uint32_t plPcmPos = 0, plPcmStep = 65536;  // 16.16: çerçevede okunan yer, adım (kaynak hızı / 44,1 kHz)
static uint32_t plDry = 0;     // son sesten beri sessiz geçen bayt (MP3 değilse 64 KB'ta bırakılır)
static uint32_t plFileRd = 0;  // dosyadan okunan son yer
static volatile bool plPlaying = false, plWant = false;  // çalıyor / kullanıcı çalmak istiyor
static volatile uint32_t plFrames = 0;  // kulaklığa giden çerçeve (şarkı başından beri)
static uint32_t plAudioStart = 0, plFileSize = 0, plStartOff = 0;
static volatile uint32_t plBaseMs = 0, plDurMs = 0;
static volatile int plBitrate = 0;
static volatile bool plEnded = false;
static volatile uint8_t plDecFail = 0;   // 1 bellek yetmedi, 2 dosya çözülemedi, 3 dosya açılamadı
static volatile uint32_t plFilePos = 0;  // kaldığın yer (dosyada)
static volatile int32_t plFade = 256;    // 0-256: uyku zamanlayıcısının son 30 sn'sinde ses azalır
static bool plBaseFixed = false;         // başlangıç konumu sarmadan biliniyor (bit hızından hesaplanmaz)
static volatile bool plAudio = false;     // A2DP ses akışı açık (kulaklık ses kabul ediyor)
static volatile uint32_t plPullAt = 0;    // Bluetooth görevinin son ses istediği an
static uint32_t plConnAt = 0;             // kulaklığın bağlandığı an (arayüz görevi)

static int plCur = -1;
static bool plCued = false;  // seçili şarkı henüz açılmadı (açılışta geri yüklenen ya da kulaklık bekleniyor)
static uint32_t plCueOff = 0, plCueStart = 0, plCueSize = 0;
static int32_t plCueMs = -1;  // sarmada istenen konum (ms); -1: kaldığın yerden hesaplanır
static bool plAutoPlay = false;   // kulaklık bağlanınca kaldığın yerden çal
static bool plFocusPlay = false;  // YKS odak modu başlayınca çal, bitince dur
static int plVol = 60;  // 0-100
static bool plShuffle = false;
static uint8_t plRepeat = 1;  // 0 kapalı, 1 liste, 2 tek şarkı
static String plTitle, plArtist, plFolder;
static volatile uint32_t plGen = 0;    // şarkı bilgisi değişti (arayüz yeniden çizer)
static volatile uint32_t plBtGen = 0;  // kulaklık listesi ya da bağlantı değişti
static String plErr;                   // çalarken bir sorun (bellek, dosya)
static uint8_t plBadRun = 0;           // art arda çözülemeyen şarkı

static volatile uint32_t plPosFr = 0;  // şarkıda ilerlenen yer, 44,1 kHz örneği (hız ayarı plFrames'ten ayırır)
static uint32_t plPosMs() { return plBaseMs + (uint32_t)((uint64_t)plPosFr * 1000ULL / 44100ULL); }

// ============================================================================
// Ses masası (music/dsp.h) ve plağın hızı. Arayüz fxSet'i değiştirip fxApply çağırır; Bluetooth görevi
// yeni katsayıları isteğin başında alır. Plak: duraklatınca yavaşlayarak durur, sürdürünce hızlanır; parmakla
// tutulunca frenlenir (apps/player.h).
// ============================================================================
static FxSet fxSet;
static FxCoef fxBox[2];                 // arayüzün yazdığı iki kopya
static volatile uint8_t fxBoxI = 0;
static volatile uint32_t fxGen = 1;
static FxChain fxC;                     // Bluetooth görevinin
static float fxPadX = 0, fxPadY = 0;    // süzgeç alanı (kalıcı değil)
static float fxSongGain = 1;            // eşitleme (music/songinfo.h)
static volatile float plSpinTo = 1;     // plağın istenen hızı (fren: 0)
static volatile float plSpin = 0;       // plağın o anki hızı
static bool plHist = false;             // ara değer için önceki örnek var (şarkı açılınca sıfırlanır)
static bool plStopFx = true;            // duraklatınca plak gibi yavaşlayarak dur
static volatile uint32_t plFxMaxUs = 0; // tanı: bir istekteki en uzun işlem (çözme dahil)
static bool fxRoomOk() { return fxC.rv.mem != nullptr; }
static void fxApply() {
  uint8_t n = fxBoxI ^ 1;
  fxBox[n] = fxMake(fxSet, fxSongGain, fxPadX, fxPadY, fxRoomOk());
  __sync_synchronize();
  fxBoxI = n;
  fxGen = fxGen + 1;
}

// ============================================================================
// MP3 ön belleği. Okuyucu görev SD'den doldurur, Bluetooth görevi oradan çözer: SD bir an gecikirse
// (ekran harf okurken, not kaydedilirken) ses beklemez. Sıkıştırılmış veri tutulur: 12 KB, 128 kbps'te
// ~750 ms (aynı boyda çözülmüş ses ~70 ms ederdi). Ön belleğe yer yoksa çalmaz ("Bellek dar"): SD'yi Bluetooth
// görevinde okumak, kart bir an gecikince sesi kesiyordu.
// ============================================================================
static uint8_t* plMq = nullptr;
static uint32_t plMqSize = 0;
static volatile uint32_t plMqHead = 0, plMqTail = 0;  // yazılan / okunan bayt (sürekli artar)
static volatile bool plMqEof = false;
static SemaphoreHandle_t plRdMtx = nullptr;  // dosya: okuyucu görev ile şarkı açan arayüz arasında
static TaskHandle_t plRd = nullptr;
// Tanı (Kulaklık ekranı ve günlük): son dakikanın boşlukları, en uzun SD okuması ve çözme
static volatile uint32_t plGaps = 0, plRdMaxMs = 0, plDecMaxUs = 0, plMqLow = 0;
static uint32_t plBtLow = UINT32_MAX, plStalls = 0;  // çalarken en az ayrılabilir bellek; tıkanma sayısı
// Kısa kesinti: Bluetooth görevi normalde ~30 ms'de bir ses ister; 150 ms'den uzun ara kulaklıkta
// duyulabilir takılmadır (radyo aksaması ya da ses sırası doldu). 3 sn'yi aşan "tıkanma" ayrıca sayılır.
static volatile uint32_t plHiccups = 0, plPullMaxMs = 0, plHicAt = 0;  // plHicAt: son kısa kesinti (ms)
struct PlDiag {
  uint32_t gaps, rdMs, decMs, lowKb, sizeKb, btLowKb, stalls, hiccups, pullMaxMs;
  uint32_t fxMs;  // bir istekteki en uzun işlem (çözme + ses masası)
  bool have;
  uint32_t late;  // bellek az olduğu için ertelenen ses paketi (btpaket.c)
};
static PlDiag plDiag = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, false, 0};  // son tam dakika
static bool plaScrIsBt();                        // apps/player.h
static void mixTick();                           // music/mixer.h

// Tıkanma: akış açık, çalınıyor, ama Bluetooth görevi 3 sn'dir ses istemiyor. Nedeni ikiden biri: ses paketine
// bellek kalmadı (plShort) ya da sıra dolu, kulaklık paketleri almıyor (radyo).
// Fark işaretli karşılaştırılır: saat okunduktan sonra öteki çekirdek yeni anı yazarsa eksi çıkar (işaretsiz
// olsa dev bir sayı olur, akış yok yere askıya alınırdı).
static int32_t plPullAge() { return (int32_t)(millis() - plPullAt); }
static bool plStalled() { return plPlaying && plAudio && plPullAge() > 3000; }
static uint32_t plPktBytes() { return bpUsed ? bpUsed : BP_BLOCK; }  // bir ses paketinin bellekte tuttuğu yer
static bool plShort() { return bpLow && (int32_t)(millis() - bpLowAt) < 1000; }

// Okuyucunun bir adımı: yer varsa SD'den en çok 2 KB. Okunan bayt (0: yer yok, dosya yok ya da bitti)
static int plReadOnce() {
  int got = 0;
  xSemaphoreTake(plRdMtx, portMAX_DELAY);
  uint32_t used = plMqHead - plMqTail, fr = plMqSize - used;
  if (plMq && plFile && !plMqEof && fr >= 1024) {
    uint32_t h = plMqHead % plMqSize, n = std::min<uint32_t>(std::min<uint32_t>(fr, plMqSize - h), 2048);
    uint32_t t0 = millis();
    got = (int)plFile.read(plMq + h, n);
    uint32_t dt = millis() - t0;
    if (dt > plRdMaxMs) plRdMaxMs = dt;
    if (got > 0) {
      __sync_synchronize();  // veri, baş ilerlemeden yazılmış olsun (öteki çekirdek okuyor)
      plMqHead = plMqHead + got;
      plFileRd += got;
    }
    if (got < (int)n) plMqEof = true;  // kısa okuma: dosyanın sonu (ya da okuma hatası)
  }
  xSemaphoreGive(plRdMtx);
  return got > 0 ? got : 0;
}
static void plReaderTask(void*) {
  for (;;) vTaskDelay(plReadOnce() ? 1 : pdMS_TO_TICKS(10));
}

// Bluetooth görevinden: çözücü girişine en çok n bayt. 0: şimdilik yok (eof ayrıca)
static int plSrcRead(uint8_t* dst, int n, bool& eof) {
  eof = false;
  if (!plMq) return 0;
  uint32_t used = plMqHead - plMqTail;
  if (used < plMqLow) plMqLow = used;
  if (!used) {
    eof = plMqEof;
    return 0;
  }
  uint32_t k = std::min<uint32_t>(used, (uint32_t)n), t = plMqTail % plMqSize, a = std::min<uint32_t>(k, plMqSize - t);
  memcpy(dst, plMq + t, a);
  if (k > a) memcpy(dst + a, plMq, k - a);
  plMqTail = plMqTail + k;
  return (int)k;
}

// Bir MP3 çerçevesi çözer (Bluetooth görevinde, kilit altında). false: bu turda ses yok (dosya bitti,
// ön bellek boşaldı, bozuk veri ya da çözülemeyen dosya)
static bool plDecodeNext() {
  for (int tries = 0; tries < 8; tries++) {
    bool starved = false;  // ön bellek boş, dosya bitmedi (SD gecikti)
    if (plInLen < 1600 && !plInEof) {  // girişte en az bir çerçeve dursun
      if (plInLen > 0 && plInPtr != plIn) memmove(plIn, plInPtr, plInLen);
      plInPtr = plIn;
      bool eof;
      int r = plSrcRead(plIn + plInLen, sizeof plIn - plInLen, eof);
      plInLen += r;
      if (eof) plInEof = true;
      else if (!r) starved = true;
    }
    if (plDry > 64 * 1024) {  // 64 KB okundu, ses çıkmadı: MP3 değil ya da bozuk
      plDecFail = 2;
      plEnded = true;
      return false;
    }
    if (plInLen <= 0) {
      if (plInEof) plEnded = true;
      else if (plBitrate) plGaps = plGaps + 1;  // şarkının başındaki ilk dolum sayılmaz
      return false;
    }
    int s = MP3FindSyncWord(plInPtr, plInLen);
    if (s < 0) {  // eşleşme yok: son bayt kalır (eşleşmenin ilk baytı olabilir)
      int drop = plInEof ? plInLen : plInLen - 1;
      if (drop <= 0) drop = plInLen;
      plInPtr += drop;
      plInLen -= drop;
      plDry += drop;
      continue;
    }
    plInPtr += s;
    plInLen -= s;
    plDry += s;
    unsigned char* p = plInPtr;
    int left = plInLen;
    uint32_t t0 = micros();
    int err = MP3Decode(plHx, &p, &left, plPcm, 0);
    uint32_t dt = micros() - t0;
    if (dt > plDecMaxUs) plDecMaxUs = dt;
    int used = plInLen - left;
    if (err == ERR_MP3_INDATA_UNDERFLOW) {  // yarım çerçeve
      if (plInEof) {  // dosyanın sonu: şarkı bitti
        plInLen = 0;
        continue;
      }
      if (plInLen < 1600) {
        if (starved) {  // veri gelmedi: bu tur sessizlik
          if (plBitrate) plGaps = plGaps + 1;
          return false;
        }
        continue;  // veri gelsin
      }
    }
    if (used > 0) {
      plInPtr = p;
      plInLen = left;
    } else if (err != ERR_MP3_NONE) {  // ilerlemedi: bir bayt atla
      plInPtr++;
      plInLen--;
      used = 1;
    }
    if (err == ERR_MP3_NONE) {
      MP3FrameInfo fi;
      MP3GetLastFrameInfo(plHx, &fi);
      plPcmCh = fi.nChans > 1 ? 2 : 1;
      plPcmN = fi.outputSamps / plPcmCh;
      uint32_t rate = fi.samprate > 0 ? fi.samprate : 44100;
      plPcmStep = (uint32_t)(((uint64_t)rate << 16) / 44100);  // 22,05/32/48 kHz: basit hız uydurma
      plDry = 0;
      if (fi.bitrate > 0 && !plBitrate) {
        plBitrate = fi.bitrate;
        if (!plDurMs && plFileSize > plAudioStart) plDurMs = (uint32_t)((uint64_t)(plFileSize - plAudioStart) * 8000ULL / plBitrate);
        if (!plBaseFixed && plStartOff > plAudioStart)
          plBaseMs = (uint32_t)((uint64_t)(plStartOff - plAudioStart) * 8000ULL / plBitrate);
        plGen++;
      }
      if (plPcmN > 0) return true;
    } else {
      plDry += used;  // biriktirme (ilk çerçeveler) ya da bozuk çerçeve
    }
  }
  return false;
}

#include "synth.h"  // Stylophone ve odak sesleri: çalarken MP3'ün yerine
static void syStop();  // aşağıda (MP3 çalınca ses üreteci durur)

// Bluetooth görevinden: istenen çerçeveleri verir, ses düzeyini uygular (kulak için karesel eğri)
// count örnek üretir (kilit altında). Hız 1 ve masa düzken örnekler aynen geçer.
static int32_t plMix(Frame* f, int32_t count) {
  static uint32_t seen = 0;
  static float hl = 0, hr = 0, rest = 0;  // önceki çerçevenin son örneği; konumun kesri
  uint32_t t0 = micros();
  if (seen != fxGen) {
    seen = fxGen;
    bool was = fxC.c.any();
    fxC.c = fxBox[fxBoxI];
    if (!was) fxC.reset();
  }
  const float gain = (plVol * plVol * 256 / 10000 * plFade >> 8) / 256.f;
  const float speed = SPD_MUL[fxSet.speed < SPD_COUNT ? fxSet.speed : 0], to = plPlaying ? plSpinTo : 0.f;
  const bool fx = fxC.c.any() || fxC.padX != 0.f;
  float spin = plSpin, adv = 0;
  uint32_t step = (uint32_t)(plPcmStep * speed * spin);
  int32_t n = 0;
  while (n < count) {
    if (!(n & 31) && spin != to) {  // plağın hızı ~0,35 sn'de oturur; yavaşlarken ses de pesleşir
      float d = to - spin;
      spin += d * 0.0045f + (d > 0 ? 0.0012f : -0.0012f);
      if ((d > 0) == (spin > to)) spin = to;
      if (spin <= 0.03f && to == 0.f) {
        spin = 0;
        break;
      }
      step = (uint32_t)(plPcmStep * speed * spin);
    }
    uint32_t k = plPcmPos >> 16;
    if (k >= (uint32_t)plPcmN) {
      if (plPcmN > 0) {
        const int16_t* e = plPcm + (plPcmN - 1) * plPcmCh;
        hl = e[0], hr = e[plPcmCh - 1];
      }
      plPcmPos -= (uint32_t)plPcmN << 16;
      plPcmN = 0;
      if (!plDecodeNext()) break;
      step = (uint32_t)(plPcmStep * speed * spin);  // kaynağın hızı ilk çerçevede belli olur
      continue;
    }
    const int16_t* s = plPcm + k * plPcmCh;
    float L = s[0], R = s[plPcmCh - 1];
    if (!plHist) hl = L, hr = R, plHist = true;
    uint32_t fr = plPcmPos & 0xFFFF;
    if (fr || step != 65536) {  // önceki örnekle arası (hız ayarında ve 48 kHz dosyalarda cızırtı olmaz)
      float t = fr * (1.f / 65536), a = k ? s[-plPcmCh] : hl, b = k ? s[-1] : hr;
      L = a + (L - a) * t;
      R = b + (R - b) * t;
    }
    if (fx) fxC.run(L, R);
    scTap(L, R);
    float g = spin < 0.25f ? gain * spin * 4 : gain;
    f[n].channel1 = fxLimit(L * g);
    f[n].channel2 = fxLimit(R * g);
    n++;
    plPcmPos += step;
    adv += step;
  }
  plSpin = plEnded ? 0.f : spin;
  float fwd = adv / plPcmStep + rest;
  plPosFr = plPosFr + (uint32_t)fwd;
  rest = fwd - (uint32_t)fwd;
  plFilePos = plFileRd - (plMqHead - plMqTail) - plInLen;
  uint32_t dt = micros() - t0;
  if (dt > plFxMaxUs) plFxMaxUs = dt;
  return n;
}

static int32_t plA2dpData(Frame* f, int32_t count) {
  int32_t n = 0;
  uint32_t now = millis(), gap = now - plPullAt;
  if (plPlaying && plFrames > 44100 && gap < 3000) {  // çalarken (tıkanma ayrıca sayılır)
    if (gap > plPullMaxMs) plPullMaxMs = gap;
    if (gap > 150) plHiccups = plHiccups + 1, plHicAt = now;
  }
  plPullAt = now;
  if (syMode != SY_OFF) {  // Stylophone ya da odak sesi (music/synth.h); MP3 bu sırada duraklatılmıştır
    syFill(f, count, (plVol * plVol * 256 / 10000) * plFade >> 8);
    return count;
  }
  // Duraklatınca plak döndükçe ses sürer (en çok ~0,5 sn); bağlantı koptuysa ya da şarkı bittiyse hemen durur
  bool run = plPlaying || (plStopFx && plSpin > 0.03f && !plWant);
  if (run && plDecMtx && xSemaphoreTake(plDecMtx, 0) == pdTRUE) {
    if (plHx && plFile && !plEnded) n = plMix(f, count);
    xSemaphoreGive(plDecMtx);
  } else if (!run) {
    plSpin = 0;
  }
  for (int32_t i = n; i < count; i++) f[i].channel1 = f[i].channel2 = 0;
  plFrames = plFrames + n;
  return count;
}

// Şarkıyı açar (arayüzden). Helix her şarkıda sıfırlanır (öncekinin izi kalmasın): aynı boylar hemen
// geri alınır. false: plDecFail'de nedeni
static bool plOpenTrack(const String& path, uint32_t start, uint32_t off, int32_t atMs = -1) {
  if (plRdMtx) xSemaphoreTake(plRdMtx, portMAX_DELAY);
  xSemaphoreTake(plDecMtx, portMAX_DELAY);
  if (plFile) plFile.close();
#ifndef HOST
  if (plHx) plHxReset(plHx);  // yerinde: bırakılan parçalar Bluetooth'un ses paketleri arasına dağılmasın
  else plHx = MP3InitDecoder();
#else
  if (plHx) MP3FreeDecoder(plHx);  // sahte çözücü: her şarkıda yeniden ayrılır (sayaçla denetlenir)
  plHx = MP3InitDecoder();
#endif
  if (plHx) plFile = SD.open(path);
  plInPtr = plIn;
  plInLen = 0;
  plInEof = false;
  plPcmN = 0;
  plPcmPos = 0;
  plDry = 0;
  plBitrate = 0;
  plDurMs = plX.durMs;  // VBR etiketi varsa doğru süre; yoksa ilk çerçevede bit hızından
  plBaseMs = 0;
  plBaseFixed = false;
  plFrames = 0;
  plPosFr = 0;
  plHist = false;
  plSpin = 1;  // yeni şarkı hemen tam hızda (kalkış yalnız duraklatmadan sonra)
  plEnded = false;
  plMqHead = plMqTail = 0;
  plMqEof = false;
  if (plFile) {
    plAudioStart = start;
    plFileSize = plFile.size();
    uint32_t at = off > start && off < plFileSize ? off : start;
    plFile.seek(at);
    plFileRd = at;
    plFilePos = at;
    plStartOff = at > start ? at : 0;
    if (atMs >= 0 && plStartOff) {  // sarma: konum biliniyor
      plBaseMs = atMs;
      plBaseFixed = true;
    } else if (plStartOff && plX.durMs) {  // VBR: ortalama bit hızıyla
      uint32_t bytes = plX.bytes ? plX.bytes : plFileSize - start;
      plBaseMs = bytes ? (uint32_t)((uint64_t)(plStartOff - start) * plX.durMs / bytes) : 0;
      plBaseFixed = true;
    }
    if (plMq) {  // ilk 4 KB hemen: şarkı ön bellek dolmayı beklemeden başlasın
      int want = (int)std::min<uint32_t>(4096, plMqSize), got = (int)plFile.read(plMq, want);
      if (got > 0) {
        plMqHead = got;
        plFileRd += got;
      }
      if (got < want) plMqEof = true;
    }
  }
  bool ok = plHx && plFile;
  xSemaphoreGive(plDecMtx);
  if (plRdMtx) xSemaphoreGive(plRdMtx);
  if (!ok) plDecFail = plHx ? 3 : 1;
  plGen++;
  return ok;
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
  bool pick = plTargetC[0] && !strcmp(ssid, plTargetC) && !a2dp.is_connected();  // true: bu cihaza bağlan
  xSemaphoreGive(plBtMtx);
  return pick;
}
// Kulaklık aranmadan bağlandıysa (eşleşme kipinde kendisi bağlandı ya da son bağlantıya doğrudan
// bağlanıldı) aramada hiç bulunmaz; bağlıyken de arama yapılmaz. Liste boş kalmasın: seçili kulaklık eklenir.
static void plOnState(esp_a2d_connection_state_t st, void*) {
  if (st == ESP_A2D_CONNECTION_STATE_CONNECTED) {
    xSemaphoreTake(plBtMtx, portMAX_DELAY);
    bool have = !plTargetC[0];
    for (auto& d : plFound)
      if (d.name == plTargetC) have = true;
    if (!have && plFound.size() < 12) plFound.push_back({String(plTargetC), 0});
    xSemaphoreGive(plBtMtx);
  }
  plBtGen++;
}
static void plOnAudio(esp_a2d_audio_state_t st, void*) {
  // Süre akış açılınca başlar: önce çalmaya basılıp akış sonra açılınca eski an yüzünden daha ilk pakette
  // "tıkandı" denip yeni açılan akış askıya alınıyordu.
  if (st == ESP_A2D_AUDIO_STATE_STARTED) plPullAt = millis();
  plAudio = st == ESP_A2D_AUDIO_STATE_STARTED;
  plBtGen++;
}
static void plOnAvrc(uint8_t key, bool released) {
  if (!released) plAvrc = key;
}

static bool plBtConnected() { return plA2dpOn && a2dp.is_connected(); }

// Ses kalitesi: SBC'nin bit hızı (btpaket.c). Düşük hızda paketler küçülür ve seyrekleşir: radyonun yeniden
// göndermeye vakti kalır, aynı bellek daha uzun bir aksamayı karşılar. 229 kbps A2DP belgesinin "orta" düzeyi (bit
// havuzu 35), 168 kbps'te havuz 24. Akış açılırken okunur; çalarken değişirse akış bir kez kapanıp açılır.
static const uint16_t PL_RATE[3] = {0, 229, 168};
static const char* const PL_RATE_NAME[3] = {"Yüksek", "Dengeli", "Sağlam"};
static bool plRestart = false;  // akış yeni ayarla yeniden açılsın (plTick)

// Bağlantının sağlığı (Sahne'nin üst çubuğu): 0 akış yok, 1 iyi, 2 bellek az, 3 kısa kesinti, 4 tıkandı.
// Sorun geçince 10 sn daha görünür.
static uint32_t plLowAt = 0;  // Bluetooth'a kalan bellek en son ne zaman dardı
static bool plRecent(uint32_t at) { return at && (int32_t)(millis() - at) < 10000; }
static uint8_t plHealth() {
  if (!plBtConnected() || !plAudio) return 0;
  if (plStalled()) return 4;
  if (plRecent(plLowAt) || (bpLow && plRecent(bpLowAt))) return 2;
  return plRecent(plHicAt) ? 3 : 1;
}

// Evdeki Wi-Fi ağının frekansları (kanal merkezi ±11 MHz) Bluetooth'un 79 kanalından "kötü" işaretlenir
// (AFH, uyarlanır frekans atlama): müzik oturumunda kartın Wi-Fi'si kapalı ama ev ağı yayında; Bluetooth
// o kanallara atlayınca paketler bozulur, yeniden gönderilir, ses sırası şişer. Telefonlar bunu Wi-Fi
// açıkken kendileri yapar (Bluetooth'a Wi-Fi'nin kanalını söyler). Kanal Araçlar'dan gelir
// (sys/session.h, NVS "muzik"/"wch"). Bluetooth kanalı n: 2402 + n MHz; Wi-Fi kanalı c: 2407 + 5c MHz
// (14: 2484). Harita HCI düzeninde: n. kanal n/8. baytın n%8. biti; 79. bit ayrılmış (0).
static uint8_t plWifiCh = 0;
static int plAfhMap(uint8_t wch, uint8_t m[10]) {
  memset(m, 0xFF, 9);
  m[9] = 0x7F;
  if (wch < 1 || wch > 14) return 0;
  int fc = wch == 14 ? 2484 : 2407 + 5 * wch, bad = 0;
  for (int n = 0; n < 79; n++) {
    int f = 2402 + n;
    if (f >= fc - 11 && f <= fc + 11) {
      m[n / 8] &= (uint8_t)~(1u << (n % 8));
      bad++;
    }
  }
  return bad;  // en çok 23; geriye en az 56 kanal kalır (standart en az 20 ister)
}
static void plApplyAfh() {
  uint8_t m[10];
  int bad = plAfhMap(plWifiCh, m);
  if (!bad) return;
  int e = esp_bt_gap_set_afh_channels(m);
  static bool logged = false;
  if (!logged || e) {
    logged = true;
    sysLog("müzik", "Bluetooth, Wi-Fi kanalı " + String(plWifiCh) + " frekanslarından kaçınıyor (" + String(bad) + " kanal)" +
                        (e ? " — olmadı: " + String(e) : String("")));
  }
}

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
static const uint32_t PL_SAVE_MS = 120000;  // çalarken kaldığın yer en çok bu sıklıkta yazılır
static int plSavedCur = -1;                 // kayıttaki şarkı ve yer
static uint32_t plSavedOff = 0;
static uint32_t plSaveOff() { return plCued ? plCueOff : plFilePos; }  // hiç çalınmadıysa geri yüklenen yer kalır
// Yalnız kaldığın yer, yalnız değiştiyse. Flaşa yazarken iki çekirdek de durur (sayfa silinirse ~40 ms): çalarken
// seyrek olsun. true: yazıldı
static bool plSavePos() {
  uint32_t off = plSaveOff();
  if (plCur < 0 || (plCur == plSavedCur && off == plSavedOff)) return false;
  String p = plCur != plSavedCur ? plPath(plCur) : String();
  Lock l;
  prefs.begin("muzik", false);
  if (p.length()) prefs.putString("yol", p);
  prefs.putUInt("off", off);
  prefs.end();
  plSavedCur = plCur, plSavedOff = off;
  return true;
}
static uint8_t plQual = 0;  // ses kalitesi (PL_RATE sırası)
static void plSave() {
  Lock l;
  prefs.begin("muzik", false);
  if (plCur >= 0) prefs.putString("yol", plPath(plCur));
  plSavedCur = plCur, plSavedOff = plSaveOff();
  prefs.putUInt("off", plSavedOff);
  prefs.putUChar("kal", plQual);
  prefs.putInt("ses", plVol);
  prefs.putBool("kar", plShuffle);
  prefs.putUChar("tek", plRepeat);
  prefs.putString("kul", plTarget);
  prefs.putBool("otc", plAutoPlay);
  prefs.putBool("odk", plFocusPlay);
  prefs.putBool("fav", plFavOnly);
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
// Çalar belleği: kulaklık bağlıyken ilk çalışta ayrılır, bırakılmaz. Bağlanmadan ayrılmaz: bağlanırken
// Bluetooth ~12 KB daha ister (başka bir projede ölçülen) ve alamazsa çöker.
//
// Bluetooth'un payı: çalarken ses paketleri aynı bellekten ayrılır ve kulaklık yavaş aldıkça 27 pakete kadar
// sıraya girer. Kitaplık her pakete 4 KB ayırıyordu; btpaket.c ile ~1 KB. Boş kalan her KB radyodaki kısa bir
// aksamaya ~15-20 ms dayanıklılık. Bu yüzden ilk çalışta isteğe bağlı bellek (glif önbelleği, büyük rakamların
// ara belleği) bırakılır ve ön bellek Bluetooth'a pay bırakacak boyda seçilir.
// ============================================================================
static const uint32_t PL_HELIX = 24 * 1024;  // Helix'in iç durumu (8 parça; en büyüğü 8,5 KB)
static const uint32_t PL_HELIX_BLOCK = 9 * 1024;
static const uint32_t PL_PLAY_MIN = 6 * 1024;  // hepsinden sonra kalmalı: BP_FLOOR + en az iki ses paketi
static const uint32_t PL_RD_STACK = 3584;      // okuyucu görev (SD ve FAT ~1,5 KB)
static const uint32_t PL_PF_MIN = 4 * 1024;    // en küçük ön bellek
static const uint32_t PL_NEED = PL_HELIX + PL_PF_MIN + PL_RD_STACK + 512 + PL_PLAY_MIN;  // çalmak için ayrılabilir bellek

// Ayrılabilir bellek: ESP.getFreeHeap komut belleğini (IRAM, yalnız 32 bit; ~12 KB) de sayar, çalar ondan
// ayıramaz. Taban (18 KB) her zamanki gibi getFreeHeap ile denetlenir.
static uint32_t plHeap8() {
#ifndef HOST
  return heap_caps_get_free_size(MALLOC_CAP_8BIT);
#else
  return sysHeapFree();
#endif
}
static uint32_t plHeap8Max() {
#ifndef HOST
  return heap_caps_get_largest_free_block(MALLOC_CAP_8BIT);
#else
  return sysHeapMaxAlloc();
#endif
}
static String plMemText() {
  return String(sysHeapFree() / 1024) + " KB boş (ayrılabilir " + String(plHeap8() / 1024) + " KB, en büyük blok " +
         String(plHeap8Max() / 1024) + " KB)";
}

static bool plMemFail() {
  uint32_t have = plHx ? PL_HELIX : 0;  // çözücü ayrıldıysa onun yeri de sayılır
  plErr = "Bellek dar: " + String((plHeap8() + have) / 1024) + " KB var, " + String(PL_NEED / 1024) + " KB gerek";
  static uint32_t lastLog = 0;
  if (!lastLog || millis() - lastLog > 30000) {
    lastLog = millis();
    sysLog("müzik", "bellek dar, çalınamadı: " + plMemText());
  }
  plGen++;
  return false;
}

static bool plFits() {
  return plHeap8() >= PL_NEED && plHeap8Max() >= PL_HELIX_BLOCK + 256 && sysHeapFree() >= PL_HELIX + MEM_FLOOR;
}

// Ön belleğin boyu, Bluetooth'a kalacak paya göre. Taban (BP_FLOOR) düşülünce ~1 KB'lık paketlerden 20 KB'a ~16,
// 14 KB'a ~10, 6 KB'a ~3 sığar. (fw-v193'te paket 4 KB'tı: 28 KB'a 7, 16 KB'a 4 paket sığıyordu; ön bellek çoğu
// zaman hiç ayrılamıyor, SD Bluetooth görevinde okunuyordu.)
struct PlPrefetch {
  uint8_t kb, keep;
};
static const PlPrefetch PL_PF[] = {{12, 20}, {8, 14}, {PL_PF_MIN / 1024, PL_PLAY_MIN / 1024}};
static const uint32_t PL_BT_MIN = 14 * 1024;  // isteğe bağlı işler (yankı) bunun altına indirmez
// İlk çalışta isteğe bağlı bellek bırakılır: glif önbelleği (harfler SD'den okunur; arayüz görevinde,
// ön bellek sayesinde sesi bekletmez) ve büyük rakamların ara belleği (rakamlar doğrudan çizilir).
// Çözücü sığsa da bırakılır: kalan her KB Bluetooth'un ses sırasına gider. Bırakınca da çözücü
// sığmayacaksa hiçbirine dokunulmaz.
static bool plMakeRoom() {
  uint32_t spb = sprOk ? SPR_W * SPR_H / 2 : 0, rel = gcBytes() + spb;
  if (plHeap8() + rel < PL_NEED || sysHeapFree() + rel < PL_HELIX + MEM_FLOOR) return false;
  if (rel) {
    gcRelease();
    if (sprOk) {
      spr.deleteSprite();
      sprOk = false;
    }
    sysLog("bellek", "çalara ve Bluetooth'a yer açıldı: " + String(rel / 1024) + " KB (glif önbelleği" +
                         String(spb ? ", ara bellek" : "") + ")");
  }
  return plFits();
}

static bool plArm() {
  if (plHx) return true;
  if (!plMakeRoom()) return plMemFail();
  xSemaphoreTake(plDecMtx, portMAX_DELAY);
  plHx = MP3InitDecoder();
  xSemaphoreGive(plDecMtx);
  if (!plHx) return plMemFail();
  sysLog("bellek", "çalar hazır: " + plMemText());
  return true;
}
static bool plReady() { return plHx != nullptr; }

// Ön bellek ve okuyucu görev: çözücüden sonra, Bluetooth'a pay kalacak en büyük boyda (PL_PF). false: yer yok
static bool plArmPrefetch() {
  if (plRd) return true;
  for (const PlPrefetch& o : PL_PF) {
    uint32_t kb = o.kb, b = kb * 1024, keep = o.keep * 1024u;
    if (plHeap8() < b + PL_RD_STACK + keep || plHeap8Max() < b + 256 || sysHeapFree() < b + PL_RD_STACK + MEM_FLOOR) continue;
    uint8_t* m = (uint8_t*)malloc(b);
    if (!m) continue;
    if (!plRdMtx) plRdMtx = xSemaphoreCreateMutex();
    xSemaphoreTake(plRdMtx, portMAX_DELAY);
    xSemaphoreTake(plDecMtx, portMAX_DELAY);
    plMq = m;
    plMqSize = b;
    plMqHead = plMqTail = 0;
    plMqEof = true;  // şarkı açılınca dolmaya başlar
    xSemaphoreGive(plDecMtx);
    xSemaphoreGive(plRdMtx);
    TaskHandle_t t = nullptr;
    if (xTaskCreatePinnedToCore(plReaderTask, "mp3-oku", PL_RD_STACK, nullptr, K_CORE_PRIO + 1, &t, 1) != pdPASS || !t) {
      xSemaphoreTake(plDecMtx, portMAX_DELAY);
      plMq = nullptr;
      plMqSize = 0;
      xSemaphoreGive(plDecMtx);
      free(m);
      break;
    }
    plRd = t;
    kAdopt("mp3-oku", t, K_CORE_PRIO + 1, 1, PL_RD_STACK, "MP3 ön belleği (SD → çözücü)");
    sysLog("bellek", "ön bellek " + String(kb) + " KB: " + plMemText());
    return true;
  }
  return plMemFail();
}

// ============================================================================
// Komutlar (arayüzden ve kulaklık tuşlarından)
// ============================================================================
// Seçili şarkıyı açar (çalar belleği yoksa ayırır). Kulaklık bağlı değilse bağlanınca (plTick).
static bool plCue() {
  if (!plBtConnected()) return true;
  if (!plArm() || !plArmPrefetch()) {
    plWant = false;
    return false;
  }
  if (plErr.startsWith("Bellek dar")) plErr = "";
  plCued = false;
  plOpenTrack(plPath(plCur), plCueStart, plCueOff, plCueMs);  // açılamazsa nedeni plTick'te (plDecFail)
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
    plParseXing(f, audio, plX);
    plCueSize = f.size();
    f.close();
  } else {
    plX = PlXing();
    plCueSize = 0;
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
  plCueMs = -1;
  plCued = true;
  plWant = start;
  plBaseMs = 0;
  plDurMs = plX.durMs;  // VBR etiketi varsa süre hemen; yoksa şarkı açılınca
  plFrames = 0;
  plPosFr = 0;
  if (offset > audio && plX.durMs) {  // kaldığın yer, çalmadan önce de doğru görünsün
    uint32_t bytes = plX.bytes ? plX.bytes : 0;
    if (bytes) plBaseMs = (uint32_t)((uint64_t)(offset - audio) * plX.durMs / bytes);
  }
  if (start && syMode) syStop();
  if (start) plCue();
  plGen++;
}

// Şarkı içinde sarma (0-1). Xing tablosu varsa ona göre, yoksa ortalama bit hızıyla.
static void plSeek(float frac) {
  if (plCur < 0 || !plDurMs) return;
  frac = constrain(frac, 0.f, 0.995f);
  uint32_t ms = (uint32_t)(frac * plDurMs);
  uint32_t start = plCued ? plCueStart : plAudioStart;
  uint32_t total = plX.bytes ? plX.bytes : (plFileSize > start ? plFileSize - start : 0);
  if (!total) {
    File f = SD.open(plPath(plCur));
    if (f) {
      total = f.size() > start ? f.size() - start : 0;
      f.close();
    }
  }
  float pos = frac;
  if (plX.hasToc) {  // 100 noktalı tablo: yüzde → dosyadaki yer (0-256)
    float p = frac * 100;
    int a = std::min(99, (int)p);
    float fa = plX.toc[a], fb = a < 99 ? plX.toc[a + 1] : 256.f;
    pos = (fa + (fb - fa) * (p - a)) / 256.f;
  }
  uint32_t off = start + (uint32_t)(pos * total);
  plCueOff = off;
  plCueMs = (int32_t)ms;
  if (plCued) {
    plBaseMs = ms;  // açılmadı: konum görünsün, çalınca oradan
    plGen++;
    return;
  }
  plOpenTrack(plPath(plCur), start, off, (int32_t)ms);
}

static bool plIsFav(int i) { return std::binary_search(plFav.begin(), plFav.end(), (uint16_t)i); }
static void plFavSave() {
  if (!sdOk) return;
  String all;  // yollar önce toplanır: dizin okunurken başka dosya açık kalmasın (aynı anda 3 dosya sınırı)
  for (uint16_t i : plFav) all += plPath(i) + "\n";
  File f = SD.open(PL_FAV_FILE, FILE_WRITE);
  if (!f) return;
  f.print(all);
  f.close();
}
static bool plFavToggle(int i) {  // true: şimdi favori
  if (i < 0 || i >= plCount()) return false;
  auto it = std::lower_bound(plFav.begin(), plFav.end(), (uint16_t)i);
  bool on = !(it != plFav.end() && *it == i);
  if (on) plFav.insert(it, (uint16_t)i);
  else plFav.erase(it);
  if (plFav.empty()) plFavOnly = false;
  plFavSave();
  plGen++;
  return on;
}

// Uyku zamanlayıcısı: süre dolunca son 30 sn'de ses azalır ve durur; ya da şarkı bitince durur
static uint32_t plSleepAt = 0;   // millis; 0: kapalı
static bool plSleepEnd = false;  // bu şarkı bitince dur
static void plSleepSet(int minutes) {  // 0 kapalı, -1 şarkı bitince
  plSleepAt = minutes > 0 ? millis() + (uint32_t)minutes * 60000UL : 0;
  if (plSleepAt == 0 && minutes > 0) plSleepAt = 1;
  plSleepEnd = minutes < 0;
  plFade = 256;
  plGen++;
}
static int plSleepLeftMin() {
  if (!plSleepAt) return 0;
  int32_t ms = (int32_t)(plSleepAt - millis());
  return ms <= 0 ? 0 : (ms + 59999) / 60000;
}

static int plNextIndex(int dir) {
  if (plFavOnly && !plFav.empty()) {  // favorilerden
    int n = (int)plFav.size();
    if (plShuffle && n > 1) {
      int j;
      do j = plFav[rnd(n)];
      while (j == plCur);
      return j;
    }
    int k = (int)(std::lower_bound(plFav.begin(), plFav.end(), (uint16_t)std::max(0, plCur)) - plFav.begin());
    bool here = k < n && plFav[k] == plCur;
    int j = dir > 0 ? (here ? k + 1 : k) : k - 1;
    if (j >= n) return plRepeat == 1 ? plFav[0] : -1;
    if (j < 0) return plRepeat == 1 ? plFav[n - 1] : plFav[0];
    return plFav[j];
  }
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

// Ses üreteci (Stylophone, odak sesi) ile MP3 aynı anda çalmaz: biri başlayınca öteki durur
static uint32_t syEndAt = 0;  // odak sesinin bitişi (millis); 0: süresiz
static void syStop() {
  syMode = SY_OFF;
  syInc = 0;
  syEndAt = 0;
  plGen++;
}
static void syStart(uint8_t mode) {
  if (plWant) {
    plWant = false;
    plSave();
  }
  syMode = SY_OFF;  // önce durdur: sıfırlanırken Bluetooth görevi eski durumu okumasın
  syReset();
  syInc = 0;
  syFadeQ = 256;
  syMode = mode;
  plGen++;
}

static void plToggle() {
  if (plCur < 0) {
    if (plCount()) plPlay(0);
  } else {
    plWant = !plWant;
    if (plWant && syMode) syStop();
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

static void plSetQual(int q) {
  plQual = constrain(q, 0, 2);
  bpRate = PL_RATE[plQual];
  plRestart = plBtConnected();
  plSave();
  plGen++;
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
  plAutoPlay = prefs.getBool("otc", false);
  plFocusPlay = prefs.getBool("odk", false);
  plFavOnly = prefs.getBool("fav", false);
  plWifiCh = prefs.getUChar("wch", 0);
  plQual = prefs.getUChar("kal", 0) % 3;
  bpRate = PL_RATE[plQual];
  String k = prefs.getString("kul", "");
  prefs.end();
  plSetTarget(k);
  if (plSafe) {  // güvenli açılış: kulaklık listeden seçilene kadar bulununca bağlanılmaz
    xSemaphoreTake(plBtMtx, portMAX_DELAY);
    plTargetC[0] = 0;
    xSemaphoreGive(plBtMtx);
  }
}

// Bluetooth: Arduino'nun başlattığı gibi (ikili kip; fw-v89'da kulaklık bu kipte bağlandı). fw-v93'teki
// "yalnız klasik kip" denemesi geri alındı: kazancı ~5 KB'tı, kartta doğrulanmadı.
// Kayıtlıysa kulaklığa kendiliğinden bağlanır, değilse yakındakiler aranır (Kulaklık ekranı).
static bool plBtStart() {
  if (!plBtMtx) plBtMtx = xSemaphoreCreateMutex();
  if (!plDecMtx) plDecMtx = xSemaphoreCreateMutex();
#ifndef HOST
  // Denetleyici kitaplıktan önce, onunla aynı yoldan (Arduino btStart, ikili kip) açılır; radyo başlamadan
  // klasik Bluetooth gönderim gücünün üst sınırı +9 dBm'e çıkar (varsayılan daha düşük): kulaklık
  // uzaklaşınca ya da araya beden girince kopma ve takılma azalır.
  if (btStart()) esp_bredr_tx_power_set(ESP_PWR_LVL_N0, ESP_PWR_LVL_P9);
#endif
  a2dp.set_local_name("DAXEN VANE");
  a2dp.set_ssid_callback(plOnFound);
  a2dp.set_auto_reconnect(!plSafe);
  a2dp.set_on_connection_state_changed(plOnState);
  a2dp.set_on_audio_state_changed(plOnAudio);
  a2dp.set_avrc_passthru_command_callback(plOnAvrc);
  a2dp.start(plA2dpData);
  plA2dpOn = true;
  plApplyAfh();  // bağlanmadan önce: kulaklıkla kurulan bağlantı baştan bu haritayla
  sysLog("müzik", String(plCount()) + " şarkı" + (plCapped ? " (sınıra ulaşıldı)" : "") + (plMem ? " (dizin bellekte)" : "") +
                      ", kulaklık: " + (plTarget.length() ? plTarget : String("seçilmedi")) + (plSafe ? " (güvenli açılış)" : ""));
  sysLog("bellek", "Bluetooth başladı: " + plMemText());
  return true;
}

// Kaldığın yer: yalnızca bilgisi (başlık, konum). Çalar belleği kullanıcı çalınca ayrılır.
static void plRestore() {
  if (plFav.empty()) plFavOnly = false;
  if (plSafe || plLastIdx < 0) return;
  plPlay(plLastIdx, plLastOff, false);
  plSavedCur = plCur, plSavedOff = plSaveOff();  // kayıttan geldi
}

static void plTick() {
  uint8_t k = plAvrc;
  if (k) {
    plAvrc = 0;
    if ((k == 0x44 || k == 0x46 || k == 0x45) && syMode == SY_NOISE) syStop();  // odak sesi: durdur
    else if (k == 0x44 || k == 0x46 || k == 0x45) plToggle();                    // çal, duraklat, dur
    else if (k == 0x4B) plSkip(1);
    else if (k == 0x4C) plSkip(-1);
    else if (k == 0x41) plSetVol(plVol + 5);
    else if (k == 0x42) plSetVol(plVol - 5);
  }
  static bool wasConn = false, wasAudio = false;
  static uint32_t lastNudge = 0;
  bool conn = plBtConnected();
  if (conn != wasConn) {
    wasConn = conn;
    plConnAt = millis();
    sysLog("müzik", conn ? "kulaklık bağlandı: " + plMemText() : String("kulaklık ayrıldı"));
    if (conn) plApplyAfh();  // bağlantıya da (denetleyici yeniden kurmuş olabilir)
    if (conn && plAutoPlay && !plWant && plCount()) plToggle();  // bağlanınca kaldığın yerden
  }
  // YKS odak modu: başlayınca çal, bitince dur (Seçenekler'den açılır)
  static bool wasFocus = false;
  if (focusOn != wasFocus) {
    wasFocus = focusOn;
    if (plFocusPlay && focusOn && !plWant && plCount()) plToggle();
    else if (plFocusPlay && !focusOn && plWant) {
      plWant = false;
      plSave();
      plGen++;
    }
  }
  // Uyku zamanlayıcısı: son 30 sn'de ses azalır, süre dolunca durur
  if (plSleepAt) {
    int32_t left = (int32_t)(plSleepAt - millis());
    if (left <= 0) {
      plSleepAt = 0;
      plFade = 256;
      if (plWant || syMode) {
        plWant = false;
        if (syMode) syStop();
        plSave();
        sysLog("müzik", "uyku zamanlayıcısı: durdu");
      }
      plGen++;
    } else {
      plFade = left < 30000 ? left * 256 / 30000 : 256;
    }
  }
  bool au = conn && plAudio;
  if (au != wasAudio) {
    wasAudio = au;
    sysLog("müzik", au ? String("ses akışı açıldı") : String("ses akışı kapandı"));
    plGen++;
  }
  // Kütüphane ses akışını bağlandıktan sonraki ilk "kalp atışında" (10 sn içinde) açar. 15 sn'de açılmadıysa
  // ve çalmak isteniyorsa akış yeniden istenir (bazı kulaklıklar ilk isteği geri çevirir ya da akışı askıya alır).
  if (plPlaying) {  // Bluetooth'un payı: çalarken en az ne kadar ayrılabilir bellek kaldı (tanı)
    uint32_t h = plHeap8();
    if (h < plBtLow) plBtLow = h;
    if (h < BP_FLOOR + 3 * plPktBytes() && plFrames > 44100) plLowAt = millis() | 1;  // üç paketlik yer kalmadı
  }
  static bool wasStall = false;
  bool stall = conn && plStalled();
  if (stall != wasStall) {
    wasStall = stall;
    if (stall) {
      plStalls++;
      sysLog("müzik", String("ses akışı tıkandı (") + (plShort() ? "ses paketine bellek kalmadı" : "kulaklık almıyor") + "): " +
                          plMemText() + ", ses paketi " + String(plPktBytes()) + " bayt");
    }
    plGen++;
  }
  // Tıkanma 5 sn sürerse akış askıya alınıp yeniden başlatılır: yığın sıradaki paketleri atar, bloklar
  // geri gelir (kısa bir sessizlik, sonra sürer). En çok 20 sn'de bir.
  static uint32_t flushAt = 0, lastFlush = 0;
  if (stall && !flushAt && plPullAge() > 5000 && (!lastFlush || millis() - lastFlush > 20000)) {
    flushAt = lastFlush = millis();
    esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_SUSPEND);
    sysLog("müzik", "tıkanma sürüyor: ses akışı yeniden başlatılıyor");
  }
  if (!conn) plRestart = false;
  if (plRestart && !flushAt && plAudio) {  // ses kalitesi değişti: kodlayıcı akış açılırken ayarlanır
    plRestart = false;
    flushAt = millis();
    esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_SUSPEND);
    sysLog("müzik", String("ses kalitesi: ") + PL_RATE_NAME[plQual]);
  }
  if (flushAt && (!plAudio || millis() - flushAt > 2000)) {
    flushAt = 0;
    lastNudge = millis();  // aşağıdaki "yeniden iste" aynı anda ikinci kez istemesin
    esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_START);
  }
  // Odak sesi süresi: son 30 sn'de azalır, dolunca durur
  if (syMode == SY_NOISE && syEndAt) {
    int32_t left = (int32_t)(syEndAt - millis());
    if (left <= 0) {
      syStop();
      sysLog("müzik", "odak sesi: süre doldu");
    } else {
      syFadeQ = left < 30000 ? left * 256 / 30000 : 256;
    }
  }
  if (conn && (plWant || syMode) && !plAudio && millis() - plConnAt > 15000 && millis() - lastNudge > 10000) {
    lastNudge = millis();
    esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_START);
    sysLog("müzik", "ses akışı açılmadı, yeniden istendi");
  }
  // Çözücüden gelen sorun
  uint8_t fail = plDecFail;
  if (fail) {
    plDecFail = 0;
    if (fail == 1) {
      plWant = false;
      plErr = "Bellek dar (MP3 çözücü)";
      sysLog("müzik", plErr + ": " + plMemText());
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
  if (plWant && plCued && conn) plCue();  // çalmak istendi, kulaklık şimdi bağlandı
  // Çalma yalnızca kulaklık bağlıyken ilerler (kopunca durur, bağlanınca sürer)
  bool should = plWant && conn && plCur >= 0 && !plCued && plReady();
  if (should != plPlaying) {
    plPlaying = should;
    plGen++;
  }
  if (plEnded && plWant) {  // şarkı bitti ya da açılamadı/çözülemedi: sıradaki
    plEnded = false;
    if (plSleepEnd && !plBadRun) {  // uyku: "şarkı bitince"; sıradaki hazır bekler
      plSleepEnd = false;
      int j = plNextIndex(1);
      plPlay(j >= 0 ? j : plCur, 0, false);
      plSave();
      sysLog("müzik", "uyku zamanlayıcısı: şarkı bitince durdu");
    } else if (plRepeat == 2 && !plBadRun) plPlay(plCur);
    else {
      int j = plNextIndex(1);
      if (j >= 0) plPlay(j);
      else plPlay(plCur, 0, false);  // listenin sonu: başa sar, dur
    }
  }
  static uint32_t lowSeen = 0;
  static uint32_t lastDiag = 0;  // dakikalık tanı: Kulaklık ekranında görünür, sorun varsa günlüğe
  if (millis() - lastDiag >= 60000) {
    lastDiag = millis();
    plDiag = {plGaps,   plRdMaxMs, plDecMaxUs / 1000, plMq ? plMqLow / 1024 : 0, plMqSize / 1024,
              plBtLow == UINT32_MAX ? 0 : plBtLow / 1024, plStalls, plHiccups, plPullMaxMs, plFxMaxUs / 1000, true, bpLow - lowSeen};
    lowSeen = bpLow;
    plFxMaxUs = 0;
    if (plPlaying && (plGaps || plStalls || plHiccups || plDiag.late))
      sysLog("müzik", "son dakikada " + String(plGaps) + " ses boşluğu, " + String(plHiccups) + " kısa kesinti (en uzun " +
                          String(plPullMaxMs) + " ms), " + String(plStalls) + " tıkanma; ön bellek " +
                          String(plMqSize / 1024) + " KB (en az " + String(plDiag.lowKb) + " KB doluydu), SD en uzun " +
                          String(plRdMaxMs) + " ms, çözme en uzun " + String(plDiag.decMs) + " ms, Bluetooth'a en az " +
                          String(plDiag.btLowKb) + " KB kaldı, ses paketi " + String(plPktBytes()) + " bayt, bellekten ertelenen " +
                          String(plDiag.late));
    plGaps = 0;
    plStalls = 0;
    plHiccups = 0;
    plPullMaxMs = 0;
    plBtLow = UINT32_MAX;
    plRdMaxMs = 0;
    plDecMaxUs = 0;
    plMqLow = plMqSize;
    if (plaScrIsBt()) plBtGen++;
  }
  // Kaldığın yer saklanır (elektrik kesilirse kaybolmasın): çalarken 2 dakikada bir, yeni şarkının 10. saniyesinde ve
  // durunca (plağın yavaşlaması bittikten sonra).
  static uint32_t lastSave = 0, idleAt = 0;
  if (plPlaying) {
    idleAt = 0;
    if (millis() - lastSave > PL_SAVE_MS || (plCur != plSavedCur && plFrames > 441000)) {
      lastSave = millis();
      plSavePos();
    }
  } else {
    lastSave = millis();
    if (!idleAt) idleAt = millis() | 1;
    else if (idleAt != 1 && (int32_t)(millis() - idleAt) > 2000) {
      idleAt = 1;  // bir kez
      plSavePos();
    }
  }
  mixTick();
  if (!plGuardDone && millis() > 60000) plGuardOk();
}
