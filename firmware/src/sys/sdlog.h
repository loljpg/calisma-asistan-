#pragma once
// DAXEN VANE sistem katmanı · SD kart: kuyruk, çalışma defteri, plan önbelleği.
// main.cpp'den sırayla eklenir (tek çeviri birimi); kendinden önceki dosyalardaki tanımları kullanır.

// ============================================================================
// SD kart: gönderilecek kayıtlar, çalışma defteri, plan önbelleği
// ============================================================================
// /calisma/kuyruk.txt      buluta henüz gitmemiş olaylar (satır başına bir JSON)
// /calisma/kayit-AAAA-AA.txt  cihazda yapılan her şeyin kalıcı kaydı
// /calisma/plan.json       son alınan plan; açılışta internet beklemeden gösterilir
#define SD_DIR "/calisma"
#define SD_QUEUE SD_DIR "/kuyruk.txt"
#define SD_QUEUE_TMP SD_DIR "/kuyruk.tmp"
#define SD_PLAN SD_DIR "/plan.json"
static const int QUEUE_MAX_SD = 3000, QUEUE_MAX_NVS = 40;
static int sdQueueCount = 0;
static SPIClass sdSPI(VSPI);

// Aynı anda açık dosya sınırı 5: biri varlık paketi (sürekli açık, ui/font.h), dördü günlük, yükleme,
// Lua ve uygulamalar için. Yuvalar SD bağlanırken ayrılır ve hep durur: her biri ~4,1 KB (FAT'ın
// dosya başına 4 KB sektör tamponu; ESP-IDF 4.4, kitaplıktan hesaplandı), hepsi ~27 KB. Dosya açmak ayrıca bellek istemez.
// Müzik oturumunda 3: sürekli açık iki dosya (varlık paketi, çalan şarkı) ve bir geçici (şarkı dizini,
// günlük, notlar, YKS; hepsi arayüz görevinde, sırayla; iç içe açılmaz). Kalan ~8 KB Bluetooth'un ses
// sırasına gider.
// Hız: SD yuvası VSPI'nin kendi bacaklarında (kısa yol): 20 MHz (80/4) denenir, olmazsa 10, sonra 4 MHz.
// Eski müzik modülü aynı kartta 25 MHz'te çalışıyordu.
static bool sdBegin() {
  sdSPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  bool ok = false;
  for (uint32_t hz : {20000000u, 10000000u, 4000000u}) {
    ok = SD.begin(SD_CS, sdSPI, hz, "/sd", DX_SEL(3, 5));
    if (ok) break;
    SD.end();
  }
  if (!ok || SD.cardType() == CARD_NONE) {
    SD.end();
    return false;
  }
  if (!SD.exists(SD_DIR)) SD.mkdir(SD_DIR);
  return true;
}

#ifdef DX_DAXEN
// --- Kuyruk (Araçlar) ---
// Kuyruk dosyası ancak yenisi bütünüyle yazılınca değişir (core/sdyaz.h). Yazılamıyorsa gönderilen satırlar
// dosyada kalır, bellekte atlanır; kart yeniden başlarsa bir kez daha gider, telefon aynı olayı anahtarından tanır.
// SD'ye yazılamayan kayıt NVS'ye düşer ve oradan gönderilir: dolu kart kaydı yutmaz.
#include "../core/sdyaz.h"
static int sdAtla = 0;        // gönderildi ama dosyadan silinemedi: baştaki bu kadar dolu satır atlanır
static bool sdYarim = false;  // dosyanın son satırı yarım (elektrik gitti ya da kart doldu): ek yeni satırda başlar

// Dolu satırları sırayla verir. readStringUntil kullanılmaz: kart çıkınca her satırda bir saniye bekler, hiç bitmez.
struct SdSatir {
  File& f;
  size_t kalan;
  int n = 0, i = 0;
  uint32_t yer = 0;                  // verilen satırın bittiği yer (bayt)
  bool hata = false, yarim = false;  // okunamadı; son satırın sonu yok
  uint8_t b[256];
  explicit SdSatir(File& d) : f(d), kalan(d.size()) {}
  bool sonraki(String* s) {  // s boşsa satır yalnız sayılır
    bool dolu = false;
    if (s) *s = "";
    for (;; yer++) {
      if (i >= n) {
        i = 0, n = kalan ? (int)f.read(b, std::min(sizeof b, kalan)) : 0;
        if (n <= 0) {
          n = 0, hata = kalan > 0;
          yarim |= !hata && dolu;
          return !hata && dolu;
        }
        kalan -= n;
      }
      char c = b[i++];
      if (c == '\n') {
        if (dolu) return yer++, true;
      } else if (c != '\r' && (dolu || c != ' ')) {
        dolu = true;
        if (s) *s += c;
      }
    }
  }
};

// Baştaki n satırı siler (daha önce silinemeyenlerle birlikte)
static void sdDropLines(int n) {
  int hepsi = n + sdAtla, kalan = 0;
  uint32_t yer = 0;
  if (sdBoy(SD_QUEUE) == SD_YOK && !sdKurtar(SD_QUEUE)) {
    sdQueueCount = sdAtla = 0;
    return;
  }
  bool ok = false;
  if (File in = SD.open(SD_QUEUE, FILE_READ)) {
    SdSatir r(in);
    for (int k = 0; r.sonraki(nullptr); k++)
      if (k < hepsi) yer = r.yer;
      else kalan++;
    in.close();
    ok = !r.hata;
  }
  SdSonuc s = SY_OLMADI;
  if (ok && !kalan) {
    s = SD.remove(SD_QUEUE) ? SY_TAMAM : SY_OLMADI;
    if (s) sdYarim = false;
  } else if (ok) {
    s = sdYaz(SD_QUEUE, [yer](SdYazar& y) {
      File in = SD.open(SD_QUEUE, FILE_READ);
      size_t k = in ? in.size() - yer : 0;
      if (!k || !in.seek(yer)) y.ok = false;
      uint8_t b[256];
      while (k && y.ok) {
        size_t m = in.read(b, std::min(sizeof b, k));
        if (m) y.yaz(b, m), k -= m;
        else y.ok = false;
      }
      if (in) in.close();
    });
  }
  if (s != SY_OLMADI) {
    sdQueueCount = kalan, sdAtla = 0;
    return;
  }
  if (!sdAtla) sysLog("sd", "kuyruk yenilenemedi, gönderilen " + String(hepsi) + " kayıt bellekte işaretli");
  sdAtla = hepsi, sdQueueCount = std::max(0, sdQueueCount - n);
  sdSupheli = true;
}

// Kuyruğun sonuna ekler; dosya yazılan kadar uzamadıysa olmamıştır (dolu kart hatayı kapanışta gizler)
static bool sdEkle(const String& satirlar) {
  int32_t once = sdBoy(SD_QUEUE);
  if (once == SD_YOK) sdYarim = false, once = sdKurtar(SD_QUEUE) ? sdBoy(SD_QUEUE) : 0;
  if (once < 0) return false;
  File f = SD.open(SD_QUEUE, FILE_APPEND);
  if (!f) return false;
  String y = sdYarim ? "\n" + satirlar : satirlar;
  bool ok = f.print(y) == y.length();
  f.close();
  int32_t simdi = sdBoy(SD_QUEUE);
  ok = ok && simdi == once + (int32_t)y.length();
  if (ok) sdYarim = false;
  else if (simdi != once) sdYarim = true;
  return ok;
}

static void queueAppend(const String& line) {
  Lock l;
  if (sdOk) {
    if (sdEkle(line + "\n")) {
      if (++sdQueueCount > QUEUE_MAX_SD) sdDropLines(sdQueueCount - QUEUE_MAX_SD);
      return;
    }
    sdSupheli = true;
  }
  outbox.push_back(line);
  while ((int)outbox.size() > QUEUE_MAX_NVS) outbox.erase(outbox.begin());
  saveOutboxNvs();
}

// nvs verilirse kayıtlar tek yerden gelir (SD'den, orada yoksa NVS'den) ve nereden geldiği yazılır: gönderen
// aynı yerden siler. Verilmezse ikisi birden (ekrana işlemek için).
static std::vector<String> queuePeek(int max, bool* nvs = nullptr) {
  Lock l;
  std::vector<String> out;
  if (sdOk && sdQueueCount > 0) {
    if (sdBoy(SD_QUEUE) == SD_YOK && !sdKurtar(SD_QUEUE)) {
      sdQueueCount = sdAtla = 0;
    } else if (File f = SD.open(SD_QUEUE, FILE_READ)) {
      SdSatir r(f);
      String s;
      for (int atla = sdAtla; (int)out.size() < max && r.sonraki(&s);)
        if (atla) atla--;
        else out.push_back(s);
      f.close();
      if (r.hata) sdSupheli = true;
      else if (out.empty()) sdQueueCount = 0;
    } else {
      sdSupheli = true;
    }
  }
  if (nvs) *nvs = out.empty();
  if (nvs && !out.empty()) return out;
  for (auto& e : outbox) {
    if ((int)out.size() >= max) break;
    out.push_back(e);
  }
  return out;
}

static void queueDrop(int n, bool nvs) {
  Lock l;
  if (!nvs) return sdDropLines(n);
  outbox.erase(outbox.begin(), outbox.begin() + std::min((int)outbox.size(), n));
  saveOutboxNvs();
}

static int queueCount() {
  Lock l;
  return (sdOk ? sdQueueCount : 0) + (int)outbox.size();
}

// Kart takılınca: yarım kalmış yenileme toparlanır, satırlar sayılır, NVS'de kalan kayıtlar SD'ye taşınır.
static void queueMigrate() {
  Lock l;
  sdAtla = sdQueueCount = 0;
  sdYarim = false;
  for (const char* g : {SD_QUEUE ".tmp", SD_QUEUE_TMP}) {  // ikincisi fw-v227'ye kadarki ad
    int32_t b = sdBoy(SD_QUEUE), t = sdBoy(g);
    if (b == SD_YOK && t > 0) SD.rename(g, SD_QUEUE);
    else if (b >= 0 && t >= 0) SD.remove(g);
  }
  if (File f = SD.open(SD_QUEUE, FILE_READ)) {
    SdSatir r(f);
    while (r.sonraki(nullptr)) sdQueueCount++;
    sdYarim = r.yarim;
    f.close();
  }
  if (outbox.empty()) return;
  String s;
  for (auto& e : outbox) s += e + "\n";
  if (!sdEkle(s)) return;  // olmadıysa NVS'de kalır, oradan gönderilir
  sdQueueCount += outbox.size();
  outbox.clear();
  saveOutboxNvs();
}
#else
static int sdCountLines(const char* path) {
  File f = SD.open(path, FILE_READ);
  if (!f) return 0;
  int n = 0;
  uint8_t buf[256];
  size_t r;
  while ((r = f.read(buf, sizeof buf)) > 0)
    for (size_t i = 0; i < r; i++)
      if (buf[i] == '\n') n++;
  f.close();
  return n;
}

// Baştaki n satırı siler.
static void sdDropLines(int n) {
  File in = SD.open(SD_QUEUE, FILE_READ);
  if (!in) {
    sdQueueCount = 0;
    return;
  }
  File out = SD.open(SD_QUEUE_TMP, FILE_WRITE);
  int line = 0, kept = 0;
  while (in.available()) {
    String s = in.readStringUntil('\n');
    s.trim();
    if (!s.length()) continue;
    if (line++ < n) continue;
    if (out) {
      out.print(s);
      out.print('\n');
    }
    kept++;
  }
  in.close();
  if (out) out.close();
  SD.remove(SD_QUEUE);
  if (kept) SD.rename(SD_QUEUE_TMP, SD_QUEUE);
  else SD.remove(SD_QUEUE_TMP);
  sdQueueCount = kept;
}

static void queueAppend(const String& line) {
  Lock l;
  if (sdOk) {
    File f = SD.open(SD_QUEUE, FILE_APPEND);
    if (f && f.print(line + "\n") > 0) {
      f.close();
      if (++sdQueueCount > QUEUE_MAX_SD) sdDropLines(sdQueueCount - QUEUE_MAX_SD);
      return;
    }
    if (f) f.close();
    // Kart çıkarıldı ya da bozuksa bundan sonra NVS. Kart okunuyorsa (dosya yuvası o an dolu olabilir:
    // müzik oturumunda aynı anda 3 dosya) yalnızca bu satır NVS'ye; açılışta SD'ye taşınır (queueMigrate).
    if (!SD.exists(SD_DIR)) sdOk = false;
  }
  outbox.push_back(line);
  while ((int)outbox.size() > QUEUE_MAX_NVS) outbox.erase(outbox.begin());
  saveOutboxNvs();
}

static std::vector<String> queuePeek(int max) {
  Lock l;
  std::vector<String> out;
  if (!sdOk) {
    for (auto& e : outbox) {
      if ((int)out.size() >= max) break;
      out.push_back(e);
    }
    return out;
  }
  if (sdQueueCount <= 0) return out;
  File f = SD.open(SD_QUEUE, FILE_READ);
  while (f && f.available() && (int)out.size() < max) {
    String s = f.readStringUntil('\n');
    s.trim();
    if (s.length()) out.push_back(s);
  }
  if (f) f.close();
  if (out.empty()) sdQueueCount = 0;
  return out;
}

static void queueDrop(int n) {
  Lock l;
  if (sdOk) {
    sdDropLines(n);
    return;
  }
  outbox.erase(outbox.begin(), outbox.begin() + std::min((int)outbox.size(), n));
  saveOutboxNvs();
}

static int queueCount() {
  Lock l;
  return sdOk ? sdQueueCount : (int)outbox.size();
}

// Kart takılıysa NVS'de kalan kayıtlar SD'ye taşınır.
static void queueMigrate() {
  Lock l;
  sdQueueCount = sdCountLines(SD_QUEUE);
  if (outbox.empty()) return;
  File f = SD.open(SD_QUEUE, FILE_APPEND);
  if (!f) return;
  for (auto& e : outbox) {
    f.print(e);
    f.print('\n');
    sdQueueCount++;
  }
  f.close();
  outbox.clear();
  saveOutboxNvs();
}
#endif

// Gönderilmiş ama telefonun planına henüz yansımamış olaylar. Kart yeniden başlarsa ekranda
// kaybolmasınlar diye saklanır; telefonun planı bunları gösterince silinir.
static std::vector<String> sentLines;
#define SD_SENT SD_DIR "/gonderilen.txt"

static long long lineAt(const String& line) {
  int i = line.indexOf("\"at\":");
  return i < 0 ? 0 : atoll(line.c_str() + i + 5);
}

static void sentSave() {
  Lock l;
  String s;
  for (auto& e : sentLines) {
    s += e;
    s += '\n';
  }
  if (sdOk) {
    File f = SD.open(SD_SENT, FILE_WRITE);
    if (f) {
      f.print(s);
      f.close();
    }
    return;
  }
  prefs.begin("cs", false);
  if (s.length()) prefs.putBytes("sent", s.c_str(), s.length());
  else prefs.remove("sent");
  prefs.end();
}

static void sentLoad() {
  Lock l;
  String s;
  if (sdOk) {
    File f = SD.open(SD_SENT, FILE_READ);
    if (f) {
      s = f.readString();
      f.close();
    }
  } else {
    prefs.begin("cs", true);
    size_t n = prefs.getBytesLength("sent");
    if (n) {
      std::unique_ptr<char[]> b(new char[n + 1]);
      prefs.getBytes("sent", b.get(), n);
      b[n] = 0;
      s = b.get();
    }
    prefs.end();
  }
  sentLines.clear();
  int start = 0;
  while (start < (int)s.length()) {
    int nl = s.indexOf('\n', start);
    if (nl < 0) nl = s.length();
    String line = s.substring(start, nl);
    line.trim();
    if (line.length()) sentLines.push_back(line);
    start = nl + 1;
  }
}

#ifdef DX_DAXEN
// Kuyruğun başındaki olaylar gönderildi: kuyruktan çıkar, "gönderildi" listesine al.
static void queueDropSent(const std::vector<String>& giden, bool nvs) {
  {
    Lock l;
    for (auto& h : giden) sentLines.push_back(h);
    while (sentLines.size() > 40) sentLines.erase(sentLines.begin());
  }
  queueDrop(giden.size(), nvs);
  sentSave();
}
#else
// Kuyruğun başındaki n olay gönderildi: kuyruktan çıkar, "gönderildi" listesine al.
static void queueDropSent(int n) {
  std::vector<String> head = queuePeek(n);
  {
    Lock l;
    for (auto& h : head) sentLines.push_back(h);
    while (sentLines.size() > 40) sentLines.erase(sentLines.begin());
  }
  queueDrop(n);
  sentSave();
}
#endif

static void sentPrune(long long updatedAt, const String& date) {
  bool changed = false;
  {
    Lock l;
    String tag = "\"date\":\"" + date + "\"";
    size_t before = sentLines.size();
    sentLines.erase(std::remove_if(sentLines.begin(), sentLines.end(),
                                   [&](const String& x) { return lineAt(x) <= updatedAt || x.indexOf(tag) < 0; }),
                    sentLines.end());
    changed = sentLines.size() != before;
  }
  if (changed) sentSave();
}

static void sdLog(const String& line, const String& date) {
  Lock l;
  if (!sdOk || date.length() < 7) return;
  File f = SD.open(String(SD_DIR "/kayit-") + date.substring(0, 7) + ".txt", FILE_APPEND);
  if (!f) return;
  f.print(line);
  f.print('\n');
  f.close();
}

static void cacheView(const String& raw) {
  Lock l;
  if (sdOk) {
    File f = SD.open(SD_PLAN, FILE_WRITE);
    if (f) {
      f.print(raw);
      f.close();
    }
    return;
  }
  if (raw.length() > 3800) return;
  prefs.begin("cs", false);
  prefs.putBytes("view", raw.c_str(), raw.length());
  prefs.end();
}

static String loadCachedView() {
  Lock l;
  String raw;
  if (sdOk) {
    File f = SD.open(SD_PLAN, FILE_READ);
    if (f) {
      raw = f.readString();
      f.close();
    }
    if (raw.length()) return raw;
  }
  prefs.begin("cs", true);
  size_t n = prefs.getBytesLength("view");
  if (n) {
    std::unique_ptr<char[]> buf(new char[n + 1]);
    prefs.getBytes("view", buf.get(), n);
    buf[n] = 0;
    raw = buf.get();
  }
  prefs.end();
  return raw;
}
