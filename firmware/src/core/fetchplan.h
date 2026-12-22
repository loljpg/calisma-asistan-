#pragma once
// Yazılım indirme motoru (saf mantık; ağ ve flaş işleri FtIo'nun arkasında: sys/fetch.h, testte taklidi).
// Aynı motor oturum yazılımlarını (Müzik, PFE 13) ve Araçlar'ın kendi güncellemesini indirir.
//
//  · İki istek: GitHub'daki sabit adres 302 ile imzalı bir dosya adresi verir (yaklaşık bir saat geçerli);
//    asıl dosya oradan "Range: bytes=N-" ile istenir. Yönlendirmeyi HTTPClient'a bırakmak olmaz: başka
//    sunucuya geçerken eklenen başlıkları (Range) atar.
//  · Kopunca baştan başlamaz: yazılan yer 64 KB'ta bir kalıcı yazılır (NVS); sıradaki deneme, hatta bir sonraki
//    açılış oradan sürer.
//  · Takılan bağlantı FT_STALL_MS'de bırakılır (HTTPUpdate 5,5 dk aynı yüzdede bekliyordu).
//  · Her adımın kendi hata metni var: Wi-Fi, ad çözme (DNS), GitHub, dosya sunucusu, aktarım, denetim.
#include <Arduino.h>

static const uint32_t FT_CHUNK = 4096;        // flaş sektörü: yazma hep sektör başından
static const uint32_t FT_SAVE = 64 * 1024;    // bu kadar baytta bir yer kalıcı yazılır
static const uint32_t FT_STALL_MS = 12000;    // bu sürede hiç bayt gelmezse bağlantı bırakılır
static const int FT_TRIES = 8;                // ilerleme olmadan üst üste deneme

enum FtStage : uint8_t {
  FT_IDLE = 0,
  FT_WIFI,      // bağlantı bekleniyor
  FT_ROOM,      // bellek açılması bekleniyor
  FT_FIND,      // GitHub'a dosyanın yeri soruluyor
  FT_OPEN,      // dosya sunucusuna bağlanılıyor
  FT_DOWN,      // iniyor
  FT_VERIFY,    // özet ve işaret denetleniyor
  FT_COPY,      // SD'ye kopyalanıyor
  FT_READY,
  FT_FAILED
};
enum FtResult : uint8_t { FTR_DONE = 0, FTR_RETRY, FTR_YIELD, FTR_FAIL };

struct FtJob {
  uint8_t kind = 0;    // oturum türü (SS_*)
  int build = 0;       // istenen sürüm
  uint32_t off = 0;    // yazılan (sektör başı)
  uint32_t size = 0;   // toplam; 0: bilinmiyor
  uint8_t stage = FT_IDLE;
  uint8_t fails = 0;   // ilerlemesiz üst üste hata
  uint16_t drops = 0;  // toplam kopma (gösterge)
  uint32_t rate = 0;   // bayt/sn
  uint8_t sub = 0;     // denetim ve kopyalamada yüzde
  String url;          // imzalı adres (süresi dolunca yeniden sorulur)
  String err;          // son hata
};

// Taşıma katmanı. Hepsi ağ görevinden çağrılır.
struct FtIo {
  virtual ~FtIo() {}
  virtual bool online() = 0;
  virtual bool room() = 0;                                // şifreli bağlantıya bellek var mı (yoksa err dolu)
  virtual int find(const FtJob& j, String& url) = 0;      // GitHub: HTTP kodu, 302'de url
  virtual int open(const String& url, uint32_t from, uint32_t& start, uint32_t& total) = 0;  // HTTP kodu
  virtual int read(uint8_t* b, int n) = 0;                // >0 bayt, 0 henüz yok, <0 bağlantı bitti
  virtual void shut() = 0;                                // bağlantıyı kapatır (her denemenin sonunda)
  virtual bool put(uint32_t off, const uint8_t* b, uint32_t n) = 0;  // yuvaya yazar (off sektör başı)
  virtual void save(const FtJob& j) = 0;                  // yeri kalıcı yazar
  virtual bool yield() = 0;                               // ağ görevinin başka acele işi var
  virtual void show(const FtJob& j) = 0;                  // durum değişti
  virtual uint32_t now() = 0;
  virtual void nap(uint32_t ms) = 0;
  String why;  // son işlemin ayrıntısı (TLS hatası, DNS…)
};

static uint32_t ftBackoff(uint8_t fails) {
  static const uint16_t S[] = {1, 2, 4, 8, 15, 20, 30};
  return 1000UL * S[fails == 0 ? 0 : std::min<int>(fails - 1, 6)];
}

// HTTP kodunun kullanıcıya söylenecek karşılığı. where: "GitHub" ya da "Dosya sunucusu"
static String ftCodeText(const char* where, int code, const String& why) {
  String w = String(where);
  if (code == -100) return "Ad çözülemedi (DNS): " + why + ". Wi-Fi var ama internet yok görünüyor";
  if (code < 0) return w + (why.length() ? ": " + why : ": bağlanılamadı (" + String(code) + ")");
  if (code == 404) return "Bu sürümün dosyası GitHub'da yok (404)";
  if (code == 403 || code == 429) return w + " isteği geri çevirdi (" + String(code) + "); birazdan yeniden";
  if (code >= 500) return w + " şu an yanıt vermiyor (" + String(code) + ")";
  return w + " beklenmeyen yanıt verdi (HTTP " + String(code) + ")";
}

static void ftSet(FtIo& io, FtJob& j, uint8_t st) {
  j.stage = st;
  io.show(j);
}

// Sayılan hata: ilerleme yoksa deneme hakkı azalır
static FtResult ftBad(FtIo& io, FtJob& j, const String& e, bool progressed) {
  io.shut();
  j.err = e;
  j.rate = 0;
  j.drops++;
  j.fails = progressed ? 1 : j.fails + 1;
  if (j.fails >= FT_TRIES) {
    ftSet(io, j, FT_FAILED);
    return FTR_FAIL;
  }
  io.show(j);
  return FTR_RETRY;
}

// Bir bağlantılık iş: yer sorulur (gerekiyorsa), dosya kaldığı yerden istenir, bitene ya da kopana dek yazılır.
// buf: FT_CHUNK bayt; maxSize: yuvanın boyu. Bittiyse FTR_DONE (denetim çağırana kalır).
static FtResult ftAttempt(FtIo& io, FtJob& j, uint8_t* buf, uint32_t maxSize) {
  io.why = "";
  if (!io.online()) {
    ftSet(io, j, FT_WIFI);
    return FTR_YIELD;  // Wi-Fi yokluğu deneme hakkından düşmez
  }
  if (!io.room()) {
    j.err = io.why;
    ftSet(io, j, FT_ROOM);
    return FTR_YIELD;
  }
  if (j.off && j.size && j.off >= j.size) return FTR_DONE;
  if (!j.url.length()) {
    ftSet(io, j, FT_FIND);
    String u;
    int c = io.find(j, u);
    io.shut();
    if (c == 404) {
      j.err = ftCodeText("GitHub", c, "");
      ftSet(io, j, FT_FAILED);
      return FTR_FAIL;
    }
    if (c != 302 || !u.length()) return ftBad(io, j, ftCodeText("GitHub", c, io.why), false);
    j.url = u;
  }
  ftSet(io, j, FT_OPEN);
  uint32_t start = 0, total = 0;
  io.why = "";
  int c = io.open(j.url, j.off, start, total);
  if (c != 200 && c != 206) {
    if (c == 416) j.off = 0, j.size = 0;           // istenen yer dosyada yok: baştan
    if (c > 0) j.url = "";                         // imzalı adresin süresi dolmuş olabilir: yeniden sorulur
    if (c < 0 && j.fails >= 2) j.url = "";
    return ftBad(io, j, ftCodeText("Dosya sunucusu", c, io.why), false);
  }
  if (c == 200) start = 0;                         // sunucu aralığı tanımadı
  if (!total || total > maxSize || total < 100000) {
    j.url = "";
    j.off = j.size = 0;
    return ftBad(io, j, "Dosyanın boyu beklenen gibi değil (" + String(total) + " bayt)", false);
  }
  if (j.size && j.size != total) start = 0, j.off = 0, j.url = "";  // dosya değişmiş
  if (start != j.off) {
    if (start == 0 && c == 200) j.off = 0;
    else {
      j.off = j.size = 0;
      j.url = "";
      return ftBad(io, j, "Sunucu yanlış yerden gönderdi", false);
    }
  }
  j.size = total;
  ftSet(io, j, FT_DOWN);
  const uint32_t from = j.off;
  uint32_t have = 0, last = io.now(), t0 = last, shown = last;
  String why;
  for (;;) {
    uint32_t want = std::min<uint32_t>(FT_CHUNK, j.size - j.off);
    int r = io.read(buf + have, want - have);
    uint32_t ms = io.now();
    if (r > 0) {
      last = ms;
      have += r;
      if (have == want) {
        if (!io.put(j.off, buf, have)) {
          io.shut();
          j.err = "Flaşa yazılamadı: " + io.why;
          ftSet(io, j, FT_FAILED);
          return FTR_FAIL;
        }
        uint32_t was = j.off;
        j.off += have;
        have = 0;
        j.fails = 0;
        if (j.off / FT_SAVE != was / FT_SAVE && j.off < j.size) io.save(j);
        if (j.off >= j.size) {
          io.shut();
          io.save(j);
          j.err = "";
          io.show(j);
          return FTR_DONE;
        }
        if (ms - shown >= 200) {
          shown = ms;
          j.rate = (uint32_t)((uint64_t)(j.off - from) * 1000 / std::max<uint32_t>(1, ms - t0));
          io.show(j);
        }
        io.nap(1);  // boştaki görev çalışsın (görev bekçisi)
        if (io.yield()) {
          io.shut();
          io.save(j);
          return FTR_YIELD;
        }
      }
      continue;
    }
    if (r < 0) {
      why = "Bağlantı yarıda koptu";
      break;
    }
    if (ms - last > FT_STALL_MS) {
      why = "Veri gelmiyor (12 sn)";
      break;
    }
    if (!io.online()) {
      why = "Wi-Fi koptu";
      break;
    }
    io.nap(4);
  }
  io.save(j);
  return ftBad(io, j, why, j.off > from);
}

static int ftPct(const FtJob& j) { return j.size ? (int)((uint64_t)j.off * 100 / j.size) : 0; }

// Hazırlık ekranındaki adımlar (sırayla) ve bir aşamanın hangi adıma düştüğü
static const char* const FT_STEP[5] = {"Wi-Fi", "GitHub", "İndirme", "Denetim", "SD kopyası"};
static int ftStepOf(uint8_t stage) {
  switch (stage) {
    case FT_WIFI: return 0;
    case FT_ROOM:
    case FT_FIND: return 1;
    case FT_OPEN:
    case FT_DOWN: return 2;
    case FT_VERIFY: return 3;
    case FT_COPY: return 4;
    case FT_READY: return 5;
  }
  return -1;
}
// Hata hangi adımda: metnin başından (FT_FAILED aşaması adımı taşımaz)
static int ftFailStep(const FtJob& j) {
  if (j.err.startsWith("Ad çöz") || j.err.startsWith("GitHub") || j.err.startsWith("Bu sürüm") || j.err.startsWith("Bellek")) return 1;
  if (j.err.startsWith("Wi-Fi")) return 0;
  if (j.err.startsWith("İndirilen")) return 3;
  return 2;
}

static String ftBytes(uint32_t b) {
  if (b < 1024 * 1024) return String(b / 1024) + " KB";
  String s = String(b / 1048576.0f, 2);
  s.replace(".", ",");
  return s + " MB";
}

// Tek satırlık durum
static String ftLine(const FtJob& j) {
  switch (j.stage) {
    case FT_WIFI: return j.off ? "Wi-Fi bekleniyor · " + ftBytes(j.off) + " indi, oradan sürecek" : String("Wi-Fi bağlantısı bekleniyor");
    case FT_ROOM: return "Bellek açılıyor…";
    case FT_FIND: return j.fails ? String("GitHub'a yeniden bağlanılıyor (") + (j.fails + 1) + ". deneme)" : String("GitHub'a bağlanılıyor…");
    case FT_OPEN: return j.off ? "Kaldığı yerden sürüyor: " + ftBytes(j.off) : String("Dosya sunucusuna bağlanılıyor…");
    case FT_DOWN: {
      String s = ftBytes(j.off) + " / " + ftBytes(j.size);
      if (j.rate > 1024) {
        s += " · " + String(j.rate / 1024) + " KB/sn";
        uint32_t left = (j.size - j.off) / j.rate;
        if (left > 1) s += " · " + String(left) + " sn";
      }
      return s;
    }
    case FT_VERIFY: return "Dosya denetleniyor…";
    case FT_COPY: return "SD karta kopyalanıyor (bir dahaki sefere internet gerekmez)";
    case FT_READY: return "Hazır";
    case FT_FAILED: return j.err;
  }
  return "";
}

// "Content-Range: bytes 1000-1999/5000" → başlangıç ve toplam
static bool ftParseRange(const String& h, uint32_t& start, uint32_t& total) {
  int sp = h.indexOf("bytes "), dash = h.indexOf('-'), sl = h.indexOf('/');
  if (sp < 0 || dash < sp || sl < dash) return false;
  start = strtoul(h.c_str() + sp + 6, nullptr, 10);
  total = strtoul(h.c_str() + sl + 1, nullptr, 10);
  return total > 0;
}
