#pragma once
// Akış oturumu · telefonla konuşma ve ses halkası (docs/akis.md). Donanımsız başlık: test/host/akis_host.cpp telefondaki
// Java kodunu (muzik-kopru: Wire, Sender) gerçek UDP soketiyle ve paket kaybıyla buna karşı dener.
//
// Neden UDP: kartın TCP penceresi 5,7 KB (hazır kitaplıkta sabit). Kulaklıkla radyoyu paylaşırken gidiş dönüş
// 100–200 ms'yi bulur, o pencere ancak ~250 kbps taşır. Burada pencere ses halkasının kendisi: eksik paketi
// kart söyler, telefon yalnız onu yeniden yollar.
//
// Her paket 8 baytla başlar: 'D' 'M' tür sürüm, u32 anahtar (eşleşmede kartın verdiği). Küçük uçlu.
//   telefon → kart: H merhaba · A ses · M şarkı bilgisi · L sözler · C kapak · S liste · K komut alındı
//   kart → telefon: w karşılama · f durum (hangi paketler geldi) · c komut
// Komutların yükü (AkOp): SEEK u32 ms · FIND istek no, tür, yazı · LIST istek no, tür · PICK istek no, satır ·
//   MARK yer (0 çalışma, 1 mola), istek no, satır: o satırı pomodoroya ayır · GO yer: ayrılanı çal
#include <stdint.h>
#include <string.h>
#include "codec.h"

static const uint16_t AK_PORT = 47833;
static const uint8_t AK_VER = 1;
static const int AK_PAYW = 352;                    // bir ses paketinin yükü: 352 sözcük (1408 bayt)
static const int AK_AHDR = 24;                     // ses paketinin başlığı
static const int AK_PKT = AK_AHDR + AK_PAYW * 4;   // en uzun paket
static const int AK_MAXN = 24;                     // halkada en çok paket

enum AkOp : uint8_t { AO_PLAY = 1, AO_PAUSE, AO_NEXT, AO_PREV, AO_SEEK, AO_FIND, AO_PICK, AO_LIST, AO_UNPAIR, AO_MARK, AO_GO };
enum AkKind : uint8_t { AK_SONG = 0, AK_RADIO = 1, AK_LOCAL = 2 };

static inline uint16_t akU16(const uint8_t* p) { return (uint16_t)(p[0] | p[1] << 8); }
static inline uint32_t akU32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static inline void akP16(uint8_t* p, uint32_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8); }
static inline void akP32(uint8_t* p, uint32_t v) { akP16(p, v), akP16(p + 2, v >> 16); }
static inline void akHead(uint8_t* b, char type, uint32_t key) { b[0] = 'D', b[1] = 'M', b[2] = (uint8_t)type, b[3] = AK_VER, akP32(b + 4, key); }
static inline char akType(const uint8_t* b, int n) { return n >= 8 && b[0] == 'D' && b[1] == 'M' && b[3] == AK_VER ? (char)b[2] : 0; }

// Gelen ses: paketler sıra numarasına göre yerine konur. Yazan ağ görevi, okuyan Bluetooth görevi; sıfırlama ve
// okuma aynı kilitle korunur (çağıranın işi), yerleştirme kilitsizdir: okunan paketin yerine yazılmaz.
struct AkRing {
  struct Slot {
    uint32_t* w = nullptr;           // AK_PAYW sözcük; komut belleğinde olabilir
    volatile uint32_t seq1 = 0;      // sıra + 1 (0: boş)
    uint32_t ms = 0;                 // ilk çerçevenin şarkıdaki yeri
    uint16_t words = 0;
    uint8_t frames = 0, gen = 0, last = 0;
  };
  Slot s[AK_MAXN];
  int n = 0;
  volatile uint32_t base = 0;  // sıradaki okunacak paket
  volatile uint32_t top = 0;   // gelen en yüksek sıra + 1
  volatile uint16_t epoch = 0; // akışın numarası: şarkı atlanınca, yer değişince artar
  volatile bool open = false;
  // okuyucu
  uint8_t fi = 0;
  uint16_t wi = 0;
  volatile bool filling = true;  // ses bitti: yeniden dolana dek beklenir
  volatile uint32_t fillAt = 0;
  volatile uint32_t posMs = 0;
  volatile uint8_t gen = 0;
  volatile uint32_t under = 0, skipped = 0, dup = 0, got = 0;

  void restart(uint16_t ep, uint32_t now) {
    for (int i = 0; i < n; i++) s[i].seq1 = 0;
    base = top = 0;
    fi = 0, wi = 0;
    epoch = ep;
    filling = true;
    fillAt = now;
    open = true;
  }
  static bool newer(uint16_t a, uint16_t b) { return (int16_t)(a - b) > 0; }
  // 0: yerine kondu, 1: yinelenen, 2: pencerenin dışı, 3: bozuk, 4: yeni akış (önce restart gerekir), 5: eski akış
  int put(const uint8_t* b, int len) {
    if (len < AK_AHDR || !n) return 3;
    uint32_t seq = akU32(b + 8);
    uint16_t ep = akU16(b + 12), words = akU16(b + 20);
    uint8_t frames = b[14];
    if (!frames || words > AK_PAYW || len < AK_AHDR + words * 4 || (frames + 3) / 4 > words) return 3;
    if (!open || newer(ep, epoch)) return 4;
    if (ep != epoch) return 5;
    if (seq < base) return dup++, 1;
    if (seq >= base + n) return 2;
    Slot& t = s[seq % n];
    if (t.seq1 == seq + 1) return dup++, 1;
    int sum = (frames + 3) / 4;
    for (int i = 0; i < frames; i++) sum += b[AK_AHDR + i];
    if (sum > words) return 3;
    const uint32_t* src = (const uint32_t*)(b + AK_AHDR);  // tampon 4'e hizalı
    volatile uint32_t* d = t.w;
    for (int i = 0; i < words; i++) d[i] = src[i];
    t.ms = akU32(b + 16), t.words = words, t.frames = frames, t.gen = b[22], t.last = b[15] & 1;
    __sync_synchronize();
    t.seq1 = seq + 1;
    if (seq + 1 > top) top = seq + 1;
    got++;
    return 0;
  }
  bool have(uint32_t seq) const { return n && s[seq % n].seq1 == seq + 1; }
  int level(int* packets = nullptr) const {  // kesintisiz hazır çerçeve
    int f = 0, k = 0;
    uint32_t b = base;
    for (; k < n && have(b + k); k++) f += s[(b + k) % n].frames;
    if (packets) *packets = k;
    f -= fi;
    return f < 0 ? 0 : f;
  }
  uint32_t bitmap() const {
    uint32_t m = 0, b = base;
    for (int i = 0; i < n && i < 32; i++)
      if (have(b + i)) m |= 1u << i;
    return m;
  }
  // Sıradaki çerçeve: 1 var, 0 yok (sessizlik), -1 paket hiç gelmedi, atlandı (ses sönerek bağlanır)
  int next(const uint32_t*& w, int& words, uint32_t now) {
    if (!open || !n) return 0;
    if (filling) {
      int pk, f = level(&pk);
      bool end = pk && s[(base + pk - 1) % n].last;
      if (!(pk * 4 >= n * 3 || end || (f && now - fillAt > 1500))) return 0;
      filling = false;
    }
    if (!have(base)) {
      if (top <= base) {  // hiçbir şey kalmadı
        bool ended = base && s[(base - 1) % n].last && s[(base - 1) % n].seq1 == base;
        if (!ended) under++;
        filling = true;
        fillAt = now;
        return 0;
      }
      skipped++;
      base = base + 1;
      fi = 0, wi = 0;
      return -1;
    }
    Slot& t = s[base % n];
    if (!fi) wi = (uint16_t)((t.frames + 3) / 4);
    int len = akRd(t.w + (fi >> 2)) >> ((fi & 3) * 8) & 255;
    w = t.w + wi, words = len;
    posMs = t.ms + (uint32_t)fi * 5805u / 1000u;  // 256 örnek: 5,805 ms
    gen = t.gen;
    return 1;
  }
  void advance() {  // çerçeve çözüldü
    Slot& t = s[base % n];
    wi = (uint16_t)(wi + (akRd(t.w + (fi >> 2)) >> ((fi & 3) * 8) & 255));
    if (++fi >= t.frames) {
      fi = 0, wi = 0;
      base = base + 1;
    }
  }
};

// Kartın durumu ('f'): telefon neyi yeniden yollayacağını, ne kadar yer olduğunu buradan bilir
struct AkStatus {
  uint8_t flags = 0;  // 1 kulaklık bağlı, 2 kulaklığa ses akıyor, 4 çalınsın, 8 halka doluyor
  int8_t rssi = 0;
  uint8_t vol = 0, metaVer = 0, lyrVer = 0, cover = 0, heapKb = 0;
  uint16_t fw = 0;
};
static const int AK_FLEN = 36;
static int akStatus(uint8_t* b, uint32_t key, const AkRing& r, const AkStatus& st) {
  akHead(b, 'f', key);
  akP32(b + 8, r.base);
  akP16(b + 12, r.epoch);
  b[14] = (uint8_t)r.n;
  b[15] = st.flags;
  akP32(b + 16, r.bitmap());
  akP16(b + 20, (uint32_t)r.level());
  akP16(b + 22, r.under);
  akP16(b + 24, r.skipped);
  b[26] = (uint8_t)st.rssi, b[27] = st.vol, b[28] = st.metaVer, b[29] = st.lyrVer, b[30] = st.cover, b[31] = st.heapKb;
  akP16(b + 32, st.fw);
  b[34] = r.open ? 1 : 0, b[35] = 0;
  return AK_FLEN;
}

// Uzunluk baytlı yazı okur (en çok cap-1 bayt; UTF-8 karakterinin ortasında kesmez)
static const uint8_t* akStr(const uint8_t* p, const uint8_t* e, char* out, int cap) {
  out[0] = 0;
  if (p >= e) return e;
  int k = *p++, m = k < cap - 1 ? k : cap - 1;
  if (k > e - p) return e;
  while (m > 0 && m < k && (p[m] & 0xC0) == 0x80) m--;
  memcpy(out, p, m);
  out[m] = 0;
  for (int i = 0; i < m; i++)
    if ((uint8_t)out[i] < 32) out[i] = ' ';
  return p + k;
}
struct AkMeta {
  uint8_t ver = 0, flags = 0, gen = 0, src = 0;  // flags: 1 çalıyor, 2 yer değiştirilebilir, 4 canlı yayın, 8 kapağı var
  uint32_t durMs = 0, posMs = 0;
  char title[92] = "", artist[64] = "", app[28] = "", note[112] = "";
};
static bool akMeta(const uint8_t* b, int n, AkMeta& m) {
  if (n < 21) return false;
  m.ver = b[8], m.flags = b[9], m.gen = b[10], m.src = b[11];
  m.durMs = akU32(b + 12), m.posMs = akU32(b + 16);
  const uint8_t *p = b + 20, *e = b + n;
  p = akStr(p, e, m.title, sizeof m.title);
  p = akStr(p, e, m.artist, sizeof m.artist);
  p = akStr(p, e, m.app, sizeof m.app);
  akStr(p, e, m.note, sizeof m.note);
  return true;
}

// Söz penceresi ('L'): telefon şarkının o anki çevresinden ~1 KB yollar, yaklaştıkça yenisini
static const int AK_LYR = 1016;
struct AkLyrics {
  uint8_t gen = 0, ver = 0, n = 0;
  uint16_t first = 0, total = 0;
  uint8_t d[AK_LYR];
  int len = 0;
  bool load(const uint8_t* b, int k) {
    if (k < 16 || k - 16 > AK_LYR) return false;
    const uint8_t *p = b + 16, *e = b + k;
    for (int i = 0; i < b[14]; i++) {
      if (e - p < 5 || e - p < 5 + p[4]) return false;
      p += 5 + p[4];
    }
    gen = b[8], ver = b[9], first = akU16(b + 10), total = akU16(b + 12), n = b[14];
    len = k - 16;
    memcpy(d, b + 16, len);
    return true;
  }
  const uint8_t* at(int i) const {
    if (i < 0 || i >= n) return nullptr;
    const uint8_t* p = d;
    while (i--) p += 5 + p[4];
    return p;
  }
  int find(uint32_t ms) const {  // o anda söylenen satır (penceredeki yeri; -1: henüz yok)
    int k = -1;
    const uint8_t* p = d;
    for (int i = 0; i < n && akU32(p) <= ms; i++, p += 5 + p[4]) k = i;
    return k;
  }
  uint32_t ms(int i) const { return at(i) ? akU32(at(i)) : 0; }
};
