#pragma once
// DAXEN VANE · Küçük QR kod üreticisi: bayt kipi, hata düzeltme L, sürüm 1–6 (en çok 134 bayt).
// Çökme ekranında özet telefonla okunsun diye (os/tour.h). Yöntem ISO/IEC 18004; maske, ceza
// puanı en düşük olan seçilir.

struct Qr {
  int size = 0;              // kenar (modül); 0: üretilemedi
  std::vector<uint8_t> m;    // bit 0: koyu, bit 1: işlev modülü (veri yazılmaz)
  bool dark(int x, int y) const { return m[y * size + x] & 1; }
};

static const uint8_t QR_DATA[7] = {0, 19, 34, 55, 80, 108, 136};  // sürüme göre veri kodu sözcüğü (L)
static const uint8_t QR_EC[7] = {0, 7, 10, 15, 20, 26, 18};       // blok başına hata düzeltme
static const uint8_t QR_BLK[7] = {0, 1, 1, 1, 1, 1, 2};

static uint8_t qrMul(uint8_t x, uint8_t y) {
  int z = 0;
  for (int i = 7; i >= 0; i--) {
    z = (z << 1) ^ ((z >> 7) * 0x11D);
    z ^= ((y >> i) & 1) * x;
  }
  return z;
}

static void qrRs(const uint8_t* data, int n, int deg, uint8_t* out) {
  uint8_t div[32] = {0};
  div[deg - 1] = 1;
  uint8_t root = 1;
  for (int i = 0; i < deg; i++) {
    for (int j = 0; j < deg; j++) {
      div[j] = qrMul(div[j], root);
      if (j + 1 < deg) div[j] ^= div[j + 1];
    }
    root = qrMul(root, 2);
  }
  memset(out, 0, deg);
  for (int k = 0; k < n; k++) {
    uint8_t f = data[k] ^ out[0];
    memmove(out, out + 1, deg - 1);
    out[deg - 1] = 0;
    for (int i = 0; i < deg; i++) out[i] ^= qrMul(div[i], f);
  }
}

static void qrSet(Qr& q, int x, int y, bool d) {
  if (x < 0 || y < 0 || x >= q.size || y >= q.size) return;
  q.m[y * q.size + x] = (d ? 1 : 0) | 2;
}

static void qrFormat(Qr& q, int mask) {
  int data = (1 << 3) | mask;  // L = 01
  int rem = data;
  for (int i = 0; i < 10; i++) rem = (rem << 1) ^ ((rem >> 9) * 0x537);
  int bits = ((data << 10) | rem) ^ 0x5412;
  auto bit = [&](int i) { return ((bits >> i) & 1) != 0; };
  int s = q.size;
  for (int i = 0; i <= 5; i++) qrSet(q, 8, i, bit(i));
  qrSet(q, 8, 7, bit(6));
  qrSet(q, 8, 8, bit(7));
  qrSet(q, 7, 8, bit(8));
  for (int i = 9; i < 15; i++) qrSet(q, 14 - i, 8, bit(i));
  for (int i = 0; i < 8; i++) qrSet(q, s - 1 - i, 8, bit(i));
  for (int i = 8; i < 15; i++) qrSet(q, 8, s - 15 + i, bit(i));
  qrSet(q, 8, s - 8, true);  // her zaman koyu modül
}

static bool qrMaskBit(int mask, int x, int y) {
  switch (mask) {
    case 0: return (x + y) % 2 == 0;
    case 1: return y % 2 == 0;
    case 2: return x % 3 == 0;
    case 3: return (x + y) % 3 == 0;
    case 4: return (x / 3 + y / 2) % 2 == 0;
    case 5: return x * y % 2 + x * y % 3 == 0;
    case 6: return (x * y % 2 + x * y % 3) % 2 == 0;
    default: return ((x + y) % 2 + x * y % 3) % 2 == 0;
  }
}
static void qrApplyMask(Qr& q, int mask) {
  for (int y = 0; y < q.size; y++)
    for (int x = 0; x < q.size; x++)
      if (!(q.m[y * q.size + x] & 2) && qrMaskBit(mask, x, y)) q.m[y * q.size + x] ^= 1;
}

static long qrPenalty(const Qr& q) {
  int s = q.size;
  long p = 0;
  for (int pass = 0; pass < 2; pass++) {  // satırlar, sütunlar
    for (int a = 0; a < s; a++) {
      int run = 0;
      bool last = false;
      uint16_t win = 0;  // son 11 modül (finder benzeri desen arar)
      for (int b = 0; b < s + 4; b++) {
        bool d = b < s && (pass ? q.dark(a, b) : q.dark(b, a));
        if (b < s) {
          if (b && d == last) run++;
          else {
            if (run >= 5) p += 3 + run - 5;
            run = 1;
          }
          last = d;
        }
        win = ((win << 1) | d) & 0x7FF;
        if (b >= 10 && (win == 0x5D0 || win == 0x05D)) p += 40;
      }
      if (run >= 5) p += 3 + run - 5;
    }
  }
  int darkN = 0;
  for (int y = 0; y < s; y++)
    for (int x = 0; x < s; x++) {
      darkN += q.dark(x, y);
      if (x < s - 1 && y < s - 1) {
        bool c = q.dark(x, y);
        if (c == q.dark(x + 1, y) && c == q.dark(x, y + 1) && c == q.dark(x + 1, y + 1)) p += 3;
      }
    }
  long total = (long)s * s;
  long k = (labs(darkN * 20L - total * 10L) + total - 1) / total - 1;
  return p + k * 10;
}

// text: en çok 134 bayt (uzunsa kesilir). Başarısızsa q.size 0.
static void qrMake(Qr& q, const String& text) {
  int n = std::min<int>(text.length(), 134), v = 1;
  while (v < 6 && QR_DATA[v] - 2 < n) v++;
  int dcw = QR_DATA[v], ecw = QR_EC[v], nb = QR_BLK[v], bl = dcw / nb;
  // Veri: kip (0100), uzunluk (8 bit), baytlar, bitiş, dolgu
  std::vector<uint8_t> d(dcw, 0);
  int bitPos = 0;
  auto put = [&](uint32_t val, int len) {
    for (int i = len - 1; i >= 0; i--, bitPos++)
      if ((val >> i) & 1) d[bitPos >> 3] |= 0x80 >> (bitPos & 7);
  };
  put(4, 4);
  put(n, 8);
  for (int i = 0; i < n; i++) put((uint8_t)text[i], 8);
  bitPos = std::min(bitPos + 4, dcw * 8);
  int byteN = (bitPos + 7) / 8;
  for (int i = byteN, k = 0; i < dcw; i++, k++) d[i] = k % 2 ? 0x11 : 0xEC;
  // Bloklar ve hata düzeltme, araya serpiştirilmiş
  std::vector<uint8_t> ec(nb * ecw), all;
  for (int b = 0; b < nb; b++) qrRs(&d[b * bl], bl, ecw, &ec[b * ecw]);
  for (int i = 0; i < bl; i++)
    for (int b = 0; b < nb; b++) all.push_back(d[b * bl + i]);
  for (int i = 0; i < ecw; i++)
    for (int b = 0; b < nb; b++) all.push_back(ec[b * ecw + i]);

  q.size = 17 + 4 * v;
  int s = q.size;
  q.m.assign(s * s, 0);
  for (int i = 0; i < s; i++) {
    qrSet(q, 6, i, i % 2 == 0);
    qrSet(q, i, 6, i % 2 == 0);
  }
  const int fc[3][2] = {{3, 3}, {s - 4, 3}, {3, s - 4}};
  for (auto& c : fc)
    for (int dy = -4; dy <= 4; dy++)
      for (int dx = -4; dx <= 4; dx++) {
        int dist = std::max(abs(dx), abs(dy));
        qrSet(q, c[0] + dx, c[1] + dy, dist != 2 && dist != 4);
      }
  if (v >= 2) {
    int p = 4 * v + 10;
    for (int dy = -2; dy <= 2; dy++)
      for (int dx = -2; dx <= 2; dx++) qrSet(q, p + dx, p + dy, std::max(abs(dx), abs(dy)) != 1);
  }
  qrFormat(q, 0);  // biçim alanlarını işlev olarak ayırır
  size_t i = 0;
  for (int right = s - 1; right >= 1; right -= 2) {
    if (right == 6) right = 5;
    for (int vert = 0; vert < s; vert++)
      for (int j = 0; j < 2; j++) {
        int x = right - j;
        bool up = ((right + 1) & 2) == 0;
        int y = up ? s - 1 - vert : vert;
        if (!(q.m[y * s + x] & 2) && i < all.size() * 8) {
          if ((all[i >> 3] >> (7 - (i & 7))) & 1) q.m[y * s + x] |= 1;
          i++;
        }
      }
  }
  int best = 0;
  long bestP = -1;
  for (int mk = 0; mk < 8; mk++) {
    qrApplyMask(q, mk);
    qrFormat(q, mk);
    long p = qrPenalty(q);
    if (bestP < 0 || p < bestP) {
      bestP = p;
      best = mk;
    }
    qrApplyMask(q, mk);  // geri al (XOR)
  }
  qrApplyMask(q, best);
  qrFormat(q, best);
}

// Ekrana: sol üst (x, y), en çok box piksel kare; 4 modüllük beyaz kenar dahil. Çizilen kenarı döndürür.
static int qrDraw(const Qr& q, int x, int y, int box) {
  if (!q.size) return 0;
  int k = std::max(1, box / (q.size + 8)), w = k * (q.size + 8);
  tft.fillRect(x, y, w, w, TFT_WHITE);
  for (int r = 0; r < q.size; r++)
    for (int c = 0; c < q.size; c++)
      if (q.dark(c, r)) tft.fillRect(x + (c + 4) * k, y + (r + 4) * k, k, k, TFT_BLACK);
  return w;
}
