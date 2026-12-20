#pragma once
// DAXEN VANE · Satoshi: öğrenme amaçlı Bitcoin solo kazısının hesap kısmı (docs/satoshi.md).
// Ağdan ve donanımdan bağımsızdır: bilgisayardaki testler aynı kodu çalıştırır.
//
//  - SHA-256 ve çift SHA-256 (SHA-256d); kazı için "ara durum" (midstate) hızlandırması
//  - Stratum işinden 80 baytlık blok başlığı: coinbase → merkle kökü → başlık
//  - Zorluk: hedef ↔ zorluk, nbits'ten ağ zorluğu, coinbase'den blok yüksekliği
//  - Ödül adresi doğrulama: 1…/3… (Base58Check), bc1q…/bc1p… (Bech32 / Bech32m), yalnızca ana ağ

static const uint32_t SAT_K[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be,
    0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa,
    0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85,
    0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3,
    0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f,
    0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
static const uint32_t SAT_H0[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};

static inline uint32_t satRor(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }
static inline uint32_t satBe32(const uint8_t* p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static inline uint32_t satLe32(const uint8_t* p) { return (uint32_t)p[3] << 24 | (uint32_t)p[2] << 16 | (uint32_t)p[1] << 8 | p[0]; }
static inline void satPutBe32(uint8_t* p, uint32_t v) { p[0] = v >> 24, p[1] = v >> 16, p[2] = v >> 8, p[3] = v; }
static inline void satPutLe32(uint8_t* p, uint32_t v) { p[0] = v, p[1] = v >> 8, p[2] = v >> 16, p[3] = v >> 24; }
static inline uint32_t satBswap(uint32_t v) { return (v >> 24) | ((v >> 8) & 0xff00) | ((v << 8) & 0xff0000) | (v << 24); }

// Bir 64 baytlık bloğu duruma katar (w: 16 büyük-sonlu sözcük; üzerine yazılır)
static void satCompress(uint32_t st[8], uint32_t w[16]) {
  uint32_t a = st[0], b = st[1], c = st[2], d = st[3], e = st[4], f = st[5], g = st[6], h = st[7];
  for (int i = 0; i < 64; i++) {
    uint32_t wi;
    if (i < 16) {
      wi = w[i];
    } else {
      uint32_t w15 = w[(i + 1) & 15], w2 = w[(i + 14) & 15];
      uint32_t s0 = satRor(w15, 7) ^ satRor(w15, 18) ^ (w15 >> 3), s1 = satRor(w2, 17) ^ satRor(w2, 19) ^ (w2 >> 10);
      wi = w[i & 15] = w[i & 15] + s0 + w[(i + 9) & 15] + s1;
    }
    uint32_t t1 = h + (satRor(e, 6) ^ satRor(e, 11) ^ satRor(e, 25)) + ((e & f) ^ (~e & g)) + SAT_K[i] + wi;
    uint32_t t2 = (satRor(a, 2) ^ satRor(a, 13) ^ satRor(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
    h = g, g = f, f = e, e = d + t1, d = c, c = b, b = a, a = t1 + t2;
  }
  st[0] += a, st[1] += b, st[2] += c, st[3] += d, st[4] += e, st[5] += f, st[6] += g, st[7] += h;
}

static void satSha256(const uint8_t* data, size_t n, uint8_t out[32]) {
  uint32_t st[8], w[16];
  memcpy(st, SAT_H0, sizeof st);
  uint8_t blk[64];
  size_t i = 0;
  for (; i + 64 <= n; i += 64) {
    for (int k = 0; k < 16; k++) w[k] = satBe32(data + i + k * 4);
    satCompress(st, w);
  }
  size_t r = n - i;
  memset(blk, 0, 64);
  memcpy(blk, data + i, r);
  blk[r] = 0x80;
  if (r >= 56) {
    for (int k = 0; k < 16; k++) w[k] = satBe32(blk + k * 4);
    satCompress(st, w);
    memset(blk, 0, 64);
  }
  uint64_t bits = (uint64_t)n * 8;
  for (int k = 0; k < 8; k++) blk[63 - k] = bits >> (8 * k);
  for (int k = 0; k < 16; k++) w[k] = satBe32(blk + k * 4);
  satCompress(st, w);
  for (int k = 0; k < 8; k++) satPutBe32(out + k * 4, st[k]);
}

static void satSha256d(const uint8_t* data, size_t n, uint8_t out[32]) {
  uint8_t t[32];
  satSha256(data, n, t);
  satSha256(t, 32, out);
}

// --- Onaltılık ---
static int satHexVal(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}
// Onaltılık metni baytlara çevirir; geçersizse false
static bool satFromHex(const String& s, std::vector<uint8_t>& out) {
  if (s.length() % 2) return false;
  out.resize(s.length() / 2);
  for (size_t i = 0; i < out.size(); i++) {
    int a = satHexVal(s[2 * i]), b = satHexVal(s[2 * i + 1]);
    if (a < 0 || b < 0) return false;
    out[i] = a << 4 | b;
  }
  return true;
}
static String satToHex(const uint8_t* p, size_t n) {
  static const char* H = "0123456789abcdef";
  String s;
  s.reserve(n * 2);
  for (size_t i = 0; i < n; i++) s += H[p[i] >> 4], s += H[p[i] & 15];
  return s;
}
static uint32_t satHex32(const String& s) { return (uint32_t)strtoul(s.c_str(), nullptr, 16); }

// --- Stratum işi (mining.notify) ve kazı işi ---
struct SatJob {
  String id, prevhash, coinb1, coinb2, version, nbits, ntime;
  std::vector<String> branch;  // merkle dalları (onaltılık, 32 bayt)
  bool clean = false;
};

// Bir kazı turunun her şeyi: başlığın ilk 64 baytının ara durumu ve kalan 12 bayt
struct SatWork {
  uint8_t header[80];
  uint32_t mid[8];   // ilk 64 baytın SHA-256 ara durumu
  uint32_t tail[3];  // başlığın 64..75. baytları (büyük-sonlu sözcük: merkle sonu, zaman, nbits)
  String jobId, ex2, ntime;
};

// İşten başlığı kurar. ex1: havuzun extranonce1'i (onaltılık), ex2: bizim extranonce2'miz (onaltılık)
static bool satBuildWork(const SatJob& j, const String& ex1, const String& ex2, SatWork& w) {
  std::vector<uint8_t> cb, prev, b;
  if (!satFromHex(j.coinb1 + ex1 + ex2 + j.coinb2, cb) || !satFromHex(j.prevhash, prev) || prev.size() != 32) return false;
  uint8_t root[64];
  satSha256d(cb.data(), cb.size(), root);
  for (const String& s : j.branch) {
    if (!satFromHex(s, b) || b.size() != 32) return false;
    memcpy(root + 32, b.data(), 32);
    satSha256d(root, 64, root);
  }
  uint8_t* h = w.header;
  satPutLe32(h, satHex32(j.version));
  for (int i = 0; i < 8; i++)  // stratum önceki bloğu 4 baytlık sözcükleri ters sırayla verir
    for (int k = 0; k < 4; k++) h[4 + i * 4 + k] = prev[i * 4 + 3 - k];
  memcpy(h + 36, root, 32);
  satPutLe32(h + 68, satHex32(j.ntime));
  satPutLe32(h + 72, satHex32(j.nbits));
  satPutLe32(h + 76, 0);
  uint32_t wd[16];
  memcpy(w.mid, SAT_H0, sizeof w.mid);
  for (int k = 0; k < 16; k++) wd[k] = satBe32(h + k * 4);
  satCompress(w.mid, wd);
  for (int k = 0; k < 3; k++) w.tail[k] = satBe32(h + 64 + k * 4);
  w.jobId = j.id;
  w.ex2 = ex2;
  w.ntime = j.ntime;
  return true;
}

// Bir nonce'un SHA-256d'si (ara durumdan; yalnızca son 16 bayt ve ikinci SHA hesaplanır).
// out: sonucun 8 sözcüğü (büyük-sonlu); karma baytları = satPutBe32(out[k]).
static void satHashNonce(const SatWork& w, uint32_t nonce, uint32_t out[8]) {
  uint32_t st[8], m[16];
  memcpy(st, w.mid, sizeof st);
  m[0] = w.tail[0], m[1] = w.tail[1], m[2] = w.tail[2], m[3] = satBswap(nonce);
  m[4] = 0x80000000;
  for (int k = 5; k < 15; k++) m[k] = 0;
  m[15] = 640;
  satCompress(st, m);
  for (int k = 0; k < 8; k++) m[k] = st[k];
  m[8] = 0x80000000;
  for (int k = 9; k < 15; k++) m[k] = 0;
  m[15] = 256;
  memcpy(out, SAT_H0, 32);
  satCompress(out, m);
}

// --- Zorluk ---
// Karma, küçük-sonlu 256 bitlik bir sayıdır; en anlamlı sözcükleri sondadır. Zorluk 1'in hedefi
// 0xFFFF·2^208. zorluk = hedef1 / karma; en üst 128 bit yeter (2^160 birimiyle hesaplanır).
static double satHashDiff(const uint32_t out[8]) {
  double v = (double)satBswap(out[7]) * 18446744073709551616.0 + (double)satBswap(out[6]) * 4294967296.0 + (double)satBswap(out[5]) +
             (double)satBswap(out[4]) / 4294967296.0;
  if (v <= 0) return 1e30;  // neredeyse imkânsız
  return 4294901760.0 * 4294967296.0 / v;
}

// nbits ("1a44b9f2" gibi) → ağ zorluğu
static double satNbitsDiff(uint32_t nbits) {
  uint32_t mant = nbits & 0xffffff;
  int ex = nbits >> 24;
  if (!mant) return 0;
  double d = 65535.0 / (double)mant;
  for (int i = ex; i < 0x1d; i++) d *= 256.0;
  for (int i = 0x1d; i < ex; i++) d /= 256.0;
  return d;
}

// coinbase'in ilk parçasından blok yüksekliği (BIP34: girdi betiğinin ilk itişi); bulunamazsa 0
static uint32_t satHeight(const String& coinb1) {
  std::vector<uint8_t> b;
  if (coinb1.length() < 88 || !satFromHex(coinb1.substring(0, std::min<size_t>(coinb1.length() & ~1u, 94)), b)) return 0;
  // sürüm 4 + girdi sayısı 1 + önceki çıktı 36 + betik uzunluğu 1 → betik 42. baytta
  int n = b[42];
  if (n < 1 || n > 4 || (int)b.size() < 43 + n) return 0;
  uint32_t h = 0;
  for (int i = 0; i < n; i++) h |= (uint32_t)b[43 + i] << (8 * i);
  return h;
}

// Gönderilecek extranonce2 (n bayt, onaltılık)
static String satEx2(uint64_t counter, int n) {
  uint8_t b[8] = {0};
  n = constrain(n, 1, 8);
  for (int i = 0; i < n; i++) b[n - 1 - i] = counter >> (8 * i);
  return satToHex(b, n);
}

// Sayıları ekranda kısa göster: 1234 → "1,23 K", 2.5e12 → "2,50 T"
static String satShort(double v, int dec = 2) {
  static const char* U[] = {"", " K", " M", " G", " T", " P", " E"};
  int u = 0;
  while (v >= 1000.0 && u < 6) v /= 1000.0, u++;
  char t[24];
  snprintf(t, sizeof t, "%.*f", u ? dec : (v < 10 && v != (int)v ? dec : 0), v);
  for (char* p = t; *p; p++)
    if (*p == '.') *p = ',';
  return String(t) + U[u];
}

// --- Ödül adresi doğrulama (ana ağ) ---
static bool satBase58Ok(const String& a) {
  static const char* A = "123456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz";
  if (a.length() < 26 || a.length() > 35) return false;
  uint8_t n[25] = {0};
  for (size_t i = 0; i < a.length(); i++) {
    const char* p = strchr(A, a[i]);
    if (!p || !a[i]) return false;
    int carry = p - A;
    for (int k = 24; k >= 0; k--) {
      carry += 58 * n[k];
      n[k] = carry & 0xff;
      carry >>= 8;
    }
    if (carry) return false;
  }
  if (n[0] != 0x00 && n[0] != 0x05) return false;  // P2PKH (1…) ya da P2SH (3…)
  if ((n[0] == 0) != (a[0] == '1')) return false;
  uint8_t h[32];
  satSha256d(n, 21, h);
  return memcmp(h, n + 21, 4) == 0;
}

static uint32_t satBechPoly(const std::vector<uint8_t>& v) {
  static const uint32_t G[5] = {0x3b6a57b2, 0x26508e6d, 0x1ea119fa, 0x3d4233dd, 0x2a1462b3};
  uint32_t c = 1;
  for (uint8_t x : v) {
    uint32_t b = c >> 25;
    c = (c & 0x1ffffff) << 5 ^ x;
    for (int i = 0; i < 5; i++)
      if ((b >> i) & 1) c ^= G[i];
  }
  return c;
}

static bool satBech32Ok(String a) {
  static const char* C = "qpzry9x8gf2tvdw0s3jn54khce6mua7l";
  String lo = a;
  lo.toLowerCase();
  String up = a;
  up.toUpperCase();
  if (a != lo && a != up) return false;  // karışık harf olmaz
  a = lo;
  if (!a.startsWith("bc1") || a.length() < 14 || a.length() > 74) return false;
  std::vector<uint8_t> v = {3, 3, 0, 2, 3};  // "bc" genişletilmiş
  std::vector<uint8_t> data;
  for (size_t i = 3; i < a.length(); i++) {
    const char* p = strchr(C, a[i]);
    if (!p || !a[i]) return false;
    data.push_back(p - C);
  }
  if (data.size() < 7) return false;
  v.insert(v.end(), data.begin(), data.end());
  uint32_t pm = satBechPoly(v);
  int ver = data[0];
  if (ver > 16) return false;
  if (pm != (ver == 0 ? 1u : 0x2bc830a3u)) return false;  // v0 Bech32, v1+ Bech32m
  // 5 bitlik gruplardan program uzunluğu
  size_t bits = (data.size() - 7) * 5, plen = bits / 8;
  if (bits % 8 >= 5) return false;
  if (plen < 2 || plen > 40) return false;
  if (ver == 0 && plen != 20 && plen != 32) return false;
  return true;
}

static bool satAddrOk(const String& a) {
  if (a.startsWith("bc1") || a.startsWith("BC1")) return satBech32Ok(a);
  if (a.startsWith("1") || a.startsWith("3")) return satBase58Ok(a);
  return false;
}

// --- Ekranın okuduğu durum (Lock ile; sys/satoshi.h yazar, apps/satoshi.h okur) ---
enum SatPhase : uint8_t { SAT_OFF, SAT_NOADDR, SAT_NOWIFI, SAT_CONNECTING, SAT_MINING, SAT_ERROR };
struct SatStats {
  uint8_t phase = SAT_OFF;
  String msg;               // son durum / hata
  double rate = 0;          // H/s (son birkaç saniye)
  uint64_t hashes = 0;      // bu çalışmada denenen
  uint32_t shares = 0, accepted = 0, rejected = 0;
  double best = 0;          // bu çalışmanın en iyi zorluğu
  double bestAll = 0;       // tüm zamanların (NVS)
  double poolDiff = 0, netDiff = 0;
  uint32_t height = 0, jobs = 0;
  uint32_t startMs = 0;     // çalışma başladı (millis)
  uint8_t workers = 0;      // çalışan kazı görevi
  bool blockFound = false;  // ağ zorluğunu geçen karma (!)
};
static SatStats satSt;

// Ayarlar (NVS "sat")
struct SatCfg {
  String addr, worker = "daxen", host = "public-pool.io";
  uint16_t port = 21496;
  bool autoStart = false;
};
static SatCfg satCfg;

// Ortalama blok bulma süresi (yıl): ağ zorluğu × 2^32 karma gerekir
static double satYearsPerBlock(double netDiff, double rate) {
  if (rate <= 0 || netDiff <= 0) return 0;
  return netDiff * 4294967296.0 / rate / (365.25 * 86400.0);
}
