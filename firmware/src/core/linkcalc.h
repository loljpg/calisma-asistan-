#pragma once
// DAXEN Gözcü (telefon uygulaması) ile kart arasındaki UDP iletişiminin paketleri. Bilgisayarda test
// edilir; soket işi sys/vanelink.h'de. Telefon uygulaması: vane-gozcu/ (Proto.java aynı biçimi okur).
//
// Port 47810. Her paket "DV" | sürüm (1) | tür ile başlar; sayılar küçük uçlu.
// Telefon → kart:
//   'H' merhaba (sn'de bir; 6 sn gelmezse bağlantı düşer): uygulama sürümü u16
//   'A' nöbet: u8 1 kur / 0 kaldır   'L' odayı yeniden tanı   'T' duyarlılık: u8 0..2   'S' ağı tara
//   'M' harita parçası: harita sürümü u16 | sıra u8 | parça sayısı u8 | boy u16 | veri   → kart 'k' ile onaylar
//   'R' haritayı iste → kart 'm' parçaları yollar (biçim 'M' ile aynı)
//   'C' oda öğret: u8 oda (1..7) → kart telefonun sinyalini 8 sn dinler, 'c' ile yanıtlar
//   'N' cihaza ad ver: MAC 6 | u8 boy | ad
//   'Y' pusula (yön bulurken 10 Hz): derece u16 (0 kuzey, saat yönü)
//   'U' yön bul: işlem u8 (0 bitir, 1 dönerek, 2 telefon pusulasıyla, 3 sıcak-soğuk) | hedef MAC 6
//   'B' Bluetooth (telefonun duyduğu BLE cihazları, sn'de bir): n u8 | n × (adres 6 | sinyal i8 |
//       bayrak u8 (1 yaklaşıyor) | ad boyu u8 | ad (en çok 20))
//   'D' masa modu: u8 1 aç / 0 kapat
// Kart → telefon:
//   'W' hoş geldin: yazılım sürümü u16 | harita sürümü u16 (0: harita yok)
//   'n' nöbetçi (yarım sn'de bir): kip u8 | kurulu u8 | kaynak u8 | hareket u8 | puan×100 i16 |
//       öğrenme % u8 | duyarlılık u8 | kurulmaya kalan sn u8 | olay sayısı u8 | görülmemiş u8 |
//       k u8 + k × (başlangıç u32 | süre u16 | tür u8 | değer i8) (en yenisi sonda, en çok 6) |
//       g u8 + g × puan×20 u8 (son 10 sn, 250 ms'de bir)
//   'd' cihaz sayfası (sn'de bir, sayfa başına en çok 10): toplam u8 | çevrimiçi u8 | ilk sıra u8 | n u8 |
//       n × (MAC 6 | IP 4 | sinyal i8 | bayrak u8 | tür u8 | oda i8 | eğilim i8 | oynama u8 |
//            son görülme sn u16 | ad boyu u8 | ad)
//       bayrak: 1 bu kart, 2 modem, 4 yeni, 8 uykuda, 16 şu an duyuluyor, 32 Bluetooth (sinyal telefona
//       göre), 64 yaklaşıyor
//       oda: 0 bilinmiyor, eksi: "büyük ihtimalle" (iki oda yakın)
//   'k' harita onayı: sürüm u16 | sıra u8 | durum u8 (1 parça alındı, 2 harita tamam ve kaydedildi, 0 hata)
//   'c' oda öğrenildi: oda u8 | sinyal i8 | durum u8 (1 tamam, 0 telefon duyulamadı)
//   'n' paketinin sonunda (fw-v146'dan) bayrak u8: 1 masa modu açık
//   'y' yön bul (yarım sn'de bir, sürerken): hedef MAC 6 | işlem u8 | adım u8 (dönerek: 0..8) |
//       sinyal i8 (0: duyulmuyor) | eğilim i8 (1 ısınıyor, -1 soğuyor) | 8 × dilim ortalaması i8 (0 boş) |
//       yön u16 (0xFFFF: henüz yok) | derinlik dB u8 | paket sayısı u16
//   'e' düğümler (2 sn'de bir, düğüm varken): k u8 | k × (MAC 6 | son görülme sn u8 | ad boyu u8 | ad) |
//       m u8 | m × (MAC 6 | k × sinyal i8 (0 duyulmadı))
#include <cstdint>
#include <cstring>
#include <vector>

#define VL_PORT 47810
#define VL_VER 1
#define VL_CHUNK 480
#define VL_PAGE 10

struct VlW {  // paket yazıcı
  uint8_t* o;
  int cap, n = 0;
  bool bad = false;
  VlW(uint8_t* out, int c) : o(out), cap(c) {}
  void u8(int v) {
    if (n < cap) o[n++] = (uint8_t)v;
    else bad = true;
  }
  void u16(int v) { u8(v & 255), u8((v >> 8) & 255); }
  void u32(uint32_t v) { u16(v & 0xFFFF), u16(v >> 16); }
  void bytes(const void* p, int len) {
    for (int i = 0; i < len; i++) u8(((const uint8_t*)p)[i]);
  }
  void head(char t) { u8('D'), u8('V'), u8(VL_VER), u8(t); }
  int len() const { return bad ? 0 : n; }
};
struct VlR {  // paket okuyucu
  const uint8_t* b;
  int n, p = 0;
  bool bad = false;
  VlR(const uint8_t* buf, int len) : b(buf), n(len) {}
  int u8() {
    if (p >= n) {
      bad = true;
      return 0;
    }
    return b[p++];
  }
  int i8() { return (int8_t)u8(); }
  int u16() { int a = u8(); return a | u8() << 8; }
  int i16() { return (int16_t)u16(); }
  uint32_t u32() { uint32_t a = u16(); return a | (uint32_t)u16() << 16; }
  bool take(void* out, int len) {
    if (p + len > n) return bad = true, false;
    memcpy(out, b + p, len);
    p += len;
    return true;
  }
};
// Başlığı denetler; türü döndürür (0: geçersiz)
static char vlType(const uint8_t* b, int n) {
  if (n < 4 || b[0] != 'D' || b[1] != 'V' || b[2] != VL_VER) return 0;
  return (char)b[3];
}

// UTF-8 harfini ortasından bölmeden en çok max bayt
static int vlUtf8Cut(const char* s, int len, int max) {
  if (len <= max) return len;
  int c = max;
  while (c > 0 && ((uint8_t)s[c] & 0xC0) == 0x80) c--;
  return c;
}

// Nöbetçi durumu ('n'); desk: masa modu
static int vlState(const Sentry& s, uint8_t sens, uint32_t ms, uint8_t* o, int cap, bool desk = false) {
  VlW w(o, cap);
  w.head('n');
  w.u8(s.mode), w.u8(s.armed), w.u8(s.src), w.u8(s.det.motion);
  float sc = s.det.score * 100.f;
  w.u16((int16_t)(sc > 32000 ? 32000 : sc < -32000 ? -32000 : sc));
  w.u8(s.det.learnPct()), w.u8(sens);
  int left = 0;
  if (s.mode == SM_ARMING && s.armDelayMs > ms - s.armAt) left = (s.armDelayMs - (ms - s.armAt) + 999) / 1000;
  w.u8(left > 255 ? 255 : left);
  w.u8(s.evN > 255 ? 255 : s.evN), w.u8(s.unseen > 255 ? 255 : s.unseen);
  int k = s.evN < 6 ? s.evN : 6;
  w.u8(k);
  for (int i = s.evN - k; i < s.evN; i++) w.u32(s.ev[i].t), w.u16(s.ev[i].secs), w.u8(s.ev[i].kind), w.u8((uint8_t)s.ev[i].val);
  int g = s.hN < 40 ? s.hN : 40;
  w.u8(g);
  for (int i = s.hN - g; i < s.hN; i++) w.u8(s.hScore[i]);
  w.u8(desk ? 1 : 0);
  return w.len();
}

// Telefondan gelen BLE kaydı ('B')
struct VlBle {
  uint8_t addr[6];
  int8_t rssi;
  uint8_t flags;  // 1 yaklaşıyor
  char name[21];
};
static int vlBleList(const uint8_t* b, int n, VlBle* out, int max) {  // -1: bozuk
  VlR r(b, n);
  int k = r.u8();
  if (r.bad) return -1;
  int got = 0;
  for (int i = 0; i < k; i++) {
    VlBle e;
    memset(&e, 0, sizeof e);
    if (!r.take(e.addr, 6)) return -1;
    e.rssi = (int8_t)r.i8(), e.flags = r.u8();
    int l = r.u8();
    if (r.bad || l > 20 || !r.take(e.name, l)) return -1;
    if (got < max) out[got++] = e;
  }
  return got;
}
static int vlBlePut(const VlBle* e, int k, uint8_t* o, int cap) {  // telefonun yazdığı biçim (test için)
  VlW w(o, cap);
  w.head('B');
  w.u8(k);
  for (int i = 0; i < k; i++) {
    w.bytes(e[i].addr, 6), w.u8((uint8_t)e[i].rssi), w.u8(e[i].flags);
    int l = (int)strnlen(e[i].name, 20);
    l = vlUtf8Cut(e[i].name, l, 20);
    w.u8(l), w.bytes(e[i].name, l);
  }
  return w.len();
}

// Yön bul durumu ('y')
static int vlHunt(const uint8_t* mac, int op, int step, int rssi, int trend, const int8_t* bins, int bearing, int depth,
                  int pkts, uint8_t* o, int cap) {
  VlW w(o, cap);
  w.head('y');
  w.bytes(mac, 6), w.u8(op), w.u8(step), w.u8((uint8_t)(int8_t)rssi), w.u8((uint8_t)(int8_t)trend);
  for (int i = 0; i < 8; i++) w.u8((uint8_t)bins[i]);
  w.u16(bearing < 0 ? 0xFFFF : bearing % 360), w.u8(depth > 255 ? 255 : depth < 0 ? 0 : depth);
  w.u16(pkts > 65535 ? 65535 : pkts);
  return w.len();
}

// Cihaz sayfasının bir kaydı
struct VlDev {
  uint8_t mac[6], ip[4];
  int8_t rssi, room, trend;
  uint8_t flags, kind, spread;
  uint16_t ago;
  String title;
};
static void vlDevPut(VlW& w, const VlDev& d) {
  w.bytes(d.mac, 6), w.bytes(d.ip, 4);
  w.u8((uint8_t)d.rssi), w.u8(d.flags), w.u8(d.kind), w.u8((uint8_t)d.room), w.u8((uint8_t)d.trend), w.u8(d.spread);
  w.u16(d.ago);
  int l = vlUtf8Cut(d.title.c_str(), d.title.length(), 32);
  w.u8(l);
  w.bytes(d.title.c_str(), l);
}
static bool vlDevGet(VlR& r, VlDev& d) {
  r.take(d.mac, 6), r.take(d.ip, 4);
  d.rssi = r.i8(), d.flags = r.u8(), d.kind = r.u8(), d.room = r.i8(), d.trend = r.i8(), d.spread = r.u8();
  d.ago = r.u16();
  int l = r.u8();
  char t[33] = {0};
  if (l > 32 || !r.take(t, l)) return false;
  d.title = t;
  return !r.bad;
}
static VlDev vlFromRad(const RadDev& x, const String& title, int room, uint32_t ms) {
  VlDev d;
  memcpy(d.mac, x.mac, 6), memcpy(d.ip, x.ip, 4);
  bool heard = x.heardMs && ms - x.heardMs < 5000;
  d.rssi = x.rssi;
  d.flags = (x.self ? 1 : 0) | (x.gateway ? 2 : 0) | (x.isNew ? 4 : 0) | (x.away ? 8 : 0) | (heard ? 16 : 0) |
            (x.ble ? 32 : 0) | (x.ble && (x.bleFlags & 1) ? 64 : 0);
  d.kind = radKind(x);
  d.room = (int8_t)room;
  float sp = 0, tr = 0;
  radMotion(x, sp, tr);
  d.trend = (int8_t)(tr > 99 ? 99 : tr < -99 ? -99 : tr);
  d.spread = (uint8_t)(sp > 99 ? 99 : sp);
  uint32_t ago = x.self || !x.seenMs ? 0 : (ms - x.seenMs) / 1000;
  d.ago = ago > 65535 ? 65535 : ago;
  d.title = title;
  return d;
}

// Harita parçalarını birleştirir (her iki yönde)
struct VlAsm {
  std::vector<uint8_t> buf;
  uint16_t ver = 0;
  uint8_t cnt = 0;
  uint16_t got = 0;  // bit maskesi (en çok 16 parça)
  void clear() {
    buf.clear();
    buf.shrink_to_fit();
    ver = cnt = got = 0;
  }
  // Parça: true dönerse harita tamam (buf)
  bool put(uint16_t v, int idx, int count, const uint8_t* d, int len) {
    if (count < 1 || count > 16 || idx >= count || len > VL_CHUNK) return false;
    if (v != ver || count != cnt) {
      ver = v, cnt = count, got = 0;
      buf.assign((size_t)count * VL_CHUNK, 0);
    }
    if (idx < count - 1 && len != VL_CHUNK) return false;  // yalnızca sonuncusu kısa olabilir
    memcpy(buf.data() + idx * VL_CHUNK, d, len);
    got |= 1u << idx;
    if (idx == count - 1) buf.resize((size_t)idx * VL_CHUNK + len);
    return got == (1u << count) - 1 && buf.size() < (size_t)count * VL_CHUNK + 1 && buf.size() > (size_t)(count - 1) * VL_CHUNK;
  }
};
static int vlChunkCount(int bytes) { return (bytes + VL_CHUNK - 1) / VL_CHUNK; }
// 'M' / 'm' parçası
static int vlChunk(char type, uint16_t ver, const uint8_t* data, int bytes, int idx, uint8_t* o, int cap) {
  int cnt = vlChunkCount(bytes), off = idx * VL_CHUNK, len = bytes - off < VL_CHUNK ? bytes - off : VL_CHUNK;
  if (idx >= cnt) return 0;
  VlW w(o, cap);
  w.head(type);
  w.u16(ver), w.u8(idx), w.u8(cnt), w.u16(len);
  w.bytes(data + off, len);
  return w.len();
}
