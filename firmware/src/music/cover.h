#pragma once
// Kapak yaması ve şarkının renkleri: müzik oturumu (music/songinfo.h) ile telefondan müzik (src/akis) ortak kullanır.
#include "stage.h"

static uint32_t siKey(const String& p) {
  uint32_t h = 2166136261u;
  for (unsigned i = 0; i < p.length(); i++) h = (h ^ (uint8_t)p[i]) * 16777619u;
  return h;
}
static void siNameHues(uint32_t key, uint8_t& h1, uint8_t& h2) {
  uint32_t k = svHash(key);
  h1 = k & 255;
  h2 = (uint8_t)(h1 + 60 + (k >> 8 & 63));
}

// --- Kapak: 64×64 yama (svMem düzeni: scenes.h svCover) ---
struct SiArt {  // kapak üretilirken ara toplamlar
  uint8_t* t;   // 2560 bayt
  int w, h, side, ox, oy;
  int16_t cb[256], cr[256];
  uint8_t cn[256];  // en çok 255 örnek (toplam 16 bite sığar)
};
// Yığından yer alınmaz: kareler arasında boş duran çizim ara belleğinin (5 KB) ilk yarısı kapak, sonrası toplamlar
static_assert(CV_LEN + sizeof(SiArt) <= sizeof svBuf, "kapak ara belleğe sığmalı");
static uint8_t* siWork() { return (uint8_t*)svBuf; }
static SiArt& siArt() { return *(SiArt*)((uint8_t*)svBuf + CV_LEN); }
static const uint8_t SI_BAYER[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
static void siPut(SiArt& a, int u, int v, int r, int g, int b) {  // u, v: 0..63
  int y = (77 * r + 150 * g + 29 * b) >> 8;
  int q = (y * 15 * 16 / 255 + SI_BAYER[(v & 3) * 4 + (u & 3)]) >> 4;
  if (q > 15) q = 15;
  int i = v * CV_N + u;
  uint8_t& o = a.t[i >> 1];
  o = i & 1 ? (o & 0xF0) | q : (o & 15) | q << 4;
  int j = (v >> 2) * 16 + (u >> 2);
  if (a.cn[j] == 255) return;
  a.cb[j] += (b - y) * 144 >> 8;
  a.cr[j] += (r - y) * 183 >> 8;
  a.cn[j]++;
}
static void siArtBegin(SiArt& a, uint8_t* t) {
  memset(&a, 0, sizeof a);
  a.t = t;
  memset(t, 0, 2048);
  memset(t + 2048, 128, 512);
}
static void siArtEnd(SiArt& a) {
  for (int j = 0; j < 256; j++) {
    int n = std::max<int>(1, a.cn[j]);
    a.t[2048 + j] = (uint8_t)constrain(128 + a.cb[j] / n, 0, 255);
    a.t[2304 + j] = (uint8_t)constrain(128 + a.cr[j] / n, 0, 255);
  }
}
// Kapaktan iki baskın renk tonu (canlı karelerin ağırlığıyla 12 dilimlik çember)
static void siHues(const uint8_t* t, uint8_t& h1, uint8_t& h2) {
  float w[12] = {0}, sx[12] = {0};
  for (int j = 0; j < 256; j++) {
    int cb = t[2048 + j] - 128, cr = t[2304 + j] - 128, m = abs(cb) + abs(cr);
    if (m < 14) continue;
    uint16_t c = svCover(t, (j & 15) * 4 + 2, (j >> 4) * 4 + 2);
    float r = (c >> 11) / 31.f, g = ((c >> 5) & 63) / 63.f, b = (c & 31) / 31.f, mx = std::max(r, std::max(g, b)), mn = std::min(r, std::min(g, b));
    if (mx - mn < 0.08f) continue;
    float h = mx == r ? (g - b) / (mx - mn) : mx == g ? 2 + (b - r) / (mx - mn) : 4 + (r - g) / (mx - mn);
    h = h / 6;
    if (h < 0) h += 1;
    int k = std::min(11, (int)(h * 12));
    float q = (mx - mn) * (0.3f + mx);
    w[k] += q;
    sx[k] += q * h;
  }
  int a = -1, b = -1;
  for (int k = 0; k < 12; k++)
    if (w[k] > 0 && (a < 0 || w[k] > w[a])) a = k;
  if (a < 0) return;  // siyah beyaz kapak: addan gelen renkler kalır
  for (int k = 0; k < 12; k++) {
    int d = abs(k - a);
    if (std::min(d, 12 - d) >= 2 && w[k] > w[a] * 0.06f && (b < 0 || w[k] > w[b])) b = k;
  }
  h1 = (uint8_t)(sx[a] / w[a] * 255);
  h2 = b >= 0 ? (uint8_t)(sx[b] / w[b] * 255) : (uint8_t)(h1 + 34);
}
// Kapaksız şarkı: addan türeyen desen (her şarkıya hep aynı)
static void siMakeArt(uint8_t* t, uint32_t key, float h1, float h2) {
  SiArt* a = &siArt();
  siArtBegin(*a, t);
  uint32_t k = svHash(key);
  int kind = k % 5;
  float a0 = (k >> 8 & 255) / 40.f, s0 = 1.2f + (k >> 16 & 7) * 0.3f, ca = cosf(a0), sa = sinf(a0);
  uint16_t c0 = svHsv(h1, 0.72f, 0.22f), c1 = svHsv(h1, 0.60f, 0.86f), c2 = svHsv(h2, 0.62f, 0.88f), c3 = rgbn(222, 218, 208);
  for (int v = 0; v < 64; v++)
    for (int u = 0; u < 64; u++) {
      float x = (u - 31.5f) / 32, y = (v - 31.5f) / 32, r = sqrtf(x * x + y * y);
      float rx = x * ca + y * sa, ry = y * ca - x * sa;
      uint16_t c = mix565(c0, c1, svClamp(0.5f - y * 0.5f, 0, 1));
      switch (kind) {
        case 0:  // güneş ve dalgalar
          if (hypotf(x, y + 0.18f) < 0.46f) c = c2;
          if (y > 0.28f + 0.07f * sinf(x * 9 + a0)) c = c0;
          if (y > 0.52f + 0.06f * sinf(x * 7 - a0)) c = svDim(c1, 3);
          break;
        case 1:  // eğik şeritler
          if (sinf(rx * 9 * s0) > 0.1f) c = c2;
          if (fabsf(ry) < 0.16f) c = c3;
          break;
        case 2:  // iç içe halkalar
          c = fmodf(r * 4.5f * s0 + a0, 1.f) < 0.5f ? c1 : c0;
          if (r < 0.2f) c = c2;
          break;
        case 3:  // kesişen daireler
          if (hypotf(x - 0.26f, y) < 0.5f) c = c2;
          if (hypotf(x + 0.26f, y) < 0.5f) c = hypotf(x - 0.26f, y) < 0.5f ? c3 : c1;
          else if (hypotf(x - 0.26f, y) >= 0.5f) c = c0;
          break;
        default:  // üçgenler
          c = fabsf(fmodf(fabsf(rx) * 2.4f, 1.f) - 0.5f) * 2 > fabsf(fmodf(fabsf(ry) * 2.4f, 1.f)) ? c1 : c0;
          if (fabsf(rx) + fabsf(ry) < 0.42f) c = c2;
      }
      siPut(*a, u, v, (c >> 11) * 255 / 31, ((c >> 5) & 63) * 255 / 63, (c & 31) * 255 / 31);
    }
  siArtEnd(*a);
}
