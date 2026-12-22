#pragma once
// Müzik oturumu · sahneler. Her biri tek satırlık bir işlevdir (music/stage.h): bölgenin y. satırının 320
// pikselini, o anki sese (sig) göre üretir. Bölge boyu değişir (tam ekran 240, panel açıkken ~100).

static inline float svClamp(float v, float a, float b) { return v < a ? a : v > b ? b : v; }

// ============================================================================
// Plak: dönen plak, ortasında şarkının kapağı; oluklar şarkının dalgası, iğne şarkının neresindeyse orada.
// Çevresinde tayf halkası.
// ============================================================================
// Kapak: 64×64, parlaklık 4 bit + 16×16 renk (Cb, Cr) = 2560 bayt (svMem). SD'den music/songinfo.h doldurur.
static const int CV_N = 64, CV_LEN = CV_N * CV_N / 2 + 2 * 16 * 16;
static inline uint16_t svCover(const uint8_t* t, int u, int v) {
  int i = v * CV_N + u, y = (i & 1 ? t[i >> 1] & 15 : t[i >> 1] >> 4) * 17;
  int j = (v >> 2) * 16 + (u >> 2), cb = t[2048 + j] - 128, cr = t[2304 + j] - 128;
  int r = y + (cr * 359 >> 8), g = y - (cb * 88 + cr * 183 >> 8), b = y + (cb * 454 >> 8);
  r = r < 0 ? 0 : r > 255 ? 255 : r, g = g < 0 ? 0 : g > 255 ? 255 : g, b = b < 0 ? 0 : b > 255 ? 255 : b;
  return (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | b >> 3);
}
struct ScPlak {
  float cx, cy, R, Rl, ang, ax, ay, nx, ny;
  int16_t cs, sn;
  uint8_t groove[112];
  uint16_t bar[24], pk[24];
  int glow;
};
static ScPlak pk;
static void pkWarp(int x, int y, uint16_t& a, uint16_t& b, uint16_t& c) {
  float dx = x - pk.cx, dy = y - pk.cy;
  a = svAng(dx, dy);
  b = (uint16_t)(sqrtf(dx * dx + dy * dy) * 128);
  c = 0;
}
static void pkFrame(bool fresh) {
  pk.cy = svH / 2.f;
  pk.cx = 160;
  pk.R = std::min(svH * 0.5f - (svH > 160 ? 22 : 9), 104.f);
  pk.Rl = pk.R * 0.36f;
  pk.ang += svDt * sin_.spin * 2 * (float)M_PI * 0.5556f;  // 33⅓ devir/dk
  if (pk.ang > 6.2831853f) pk.ang -= 6.2831853f;
  float z = 32.f / pk.Rl * 256;
  pk.cs = (int16_t)(cosf(pk.ang) * z);
  pk.sn = (int16_t)(sinf(pk.ang) * z);
  int n = (int)pk.R;
  float pos = sin_.pos;
  for (int r = 0; r <= n && r < 112; r++) {  // dıştan içe: şarkının başından sonuna
    float u = svClamp((pk.R - 4 - r) / (pk.R - 6 - pk.Rl), 0, 1);
    int w = sin_.wave && sin_.waveN ? sin_.wave[(int)(u * (sin_.waveN - 1))] : 90 + (svHash(r) & 63);
    int g = 8 + (w * 13 >> 8) + ((r & 1) ? 4 : 0) + (r % 7 == 0 ? -4 : 0);
    if (r > pk.R - 4 || r < pk.Rl + 3) g = 7;
    pk.groove[r] = (uint8_t)(constrain(g, 4, 30) | (u <= pos && r <= pk.R - 4 ? 64 : 0));
  }
  float k = svH > 160 ? 34.f : 26.f;
  for (int b = 0; b < 24; b++) {
    pk.bar[b] = (uint16_t)((pk.R + 5 + sig.band[b] * k) * 128);
    pk.pk[b] = (uint16_t)((pk.R + 6 + sig.peak[b] * k) * 128);
  }
  pk.glow = 20 + (int)(sig.bass * 26 + sig.beat * 14);
  // Palet: 0–63 plak (koyu gri, hafif renkli), 64–127 çalınmış oluklar, 128–191 parlama, 192–255 tayf
  svRamp(0, 63, rgbn(3, 3, 4), rgbn(120, 124, 132));
  svRamp(64, 127, svDim(svC1, 1), mix565(svC1, C_TEXT, 0.45f));
  svRamp(128, 191, C_BG, svDim(svC2, 5));
  svRamp(192, 255, svC1, svC2);
  // İğne kolu: dönme noktası sağ üstte, uç çalınan olukta
  float rn = pk.R - 4 - pos * (pk.R - 6 - pk.Rl), S = pk.R / 98.f;
  pk.ax = pk.cx + pk.R * 1.27f;
  pk.ay = pk.cy - pk.R * 0.70f;
  float th = 0.62f;  // uç hep bu yönde (sağ alt)
  if (!sin_.playing && sin_.spin < 0.05f) rn = pk.R + 9 * S;  // çalmıyor: kol kenarda bekler
  pk.nx = pk.cx + rn * cosf(th);
  pk.ny = pk.cy + rn * sinf(th);
}
static void pkLine(int y, uint16_t* d) {
  svWarp(pkWarp, y);
  const int R7 = (int)(pk.R * 128), L7 = (int)(pk.Rl * 128);
  int dy = y - (int)pk.cy;
  for (int i = 0; i < SV_W / 8; i++) {
    int32_t a = (int32_t)lnA[i] << 3, r = (int32_t)lnB[i] << 3;
    int da = (int16_t)(lnA[i + 1] - lnA[i]), dr = (int16_t)(lnB[i + 1] - lnB[i]);
    int x = i * 8;
    for (int k = 0; k < 8; k++, x++, a += da, r += dr) {
      int rr = r >> 3;
      uint16_t c;
      if (rr < L7) {  // etiket: kapak, plakla döner
        int dx = x - 160;
        int u = 32 + ((dx * pk.cs + dy * pk.sn) >> 8), v = 32 + ((dy * pk.cs - dx * pk.sn) >> 8);
        c = svCover(svMem, u < 0 ? 0 : u > 63 ? 63 : u, v < 0 ? 0 : v > 63 ? 63 : v);
        if (dx * dx + dy * dy < 10) c = C_BG;
        else if (rr > L7 - 128) c = svMix(svPal[6], c, (L7 - rr) >> 2);
      } else if (rr < R7) {
        int g = pk.groove[rr >> 7], v = g & 63, an = (a >> 3) & 0xFFFF;
        int hl = svCs(((an >> 8) - 26) * 2);  // karşılıklı iki parlama; ışık sabit, plak döner
        if (hl > 12000) v += (hl - 12000) * ((hl - 12000) >> 6) >> 17;
        if (v > 63) v = 63;
        c = svPal[(g & 64) + v];
        if (rr > R7 - 128) c = svMix(svPal[128 + (pk.glow >> 1)], c, (R7 - rr) >> 2);
      } else {
        int an = (a >> 3) & 0xFFFF, k48 = an * 48 >> 16, fr = (an * 48) & 0xFFFF, b = k48 < 24 ? k48 : 47 - k48;
        if (fr > 0x3000 && rr > R7 + 5 * 128 && rr < pk.bar[b]) c = svPal[192 + (b * 63) / 23];
        else if (fr > 0x3000 && (unsigned)(rr - pk.pk[b]) < 180) c = svDim(svPal[192 + (b * 63) / 23], 5);
        else {
          int g = pk.glow - ((rr - R7) >> 8) + ((x ^ y) & 1);
          c = svPal[128 + (g < 0 ? 0 : g > 63 ? 63 : g)];
        }
      }
      d[x] = c;
    }
  }
  // Kol: gölge, boru, kafa, ağırlık
  float s = pk.R / 98.f;
  float ex = pk.ax - 10 * s, ey = pk.ay + pk.R * 0.92f;  // dirsek
  svSeg(y, d, pk.ax + 3, pk.ay + 4, ex + 3, ey + 4, 2.4f * s, C_BG);
  svSeg(y, d, pk.ax, pk.ay - 13 * s, pk.ax, pk.ay - 3 * s, 6.5f * s, rgbn(58, 62, 68));
  svSeg(y, d, pk.ax, pk.ay, ex, ey, 2.3f * s, rgbn(150, 156, 164));
  svSeg(y, d, ex, ey, pk.nx, pk.ny, 2.3f * s, rgbn(150, 156, 164));
  svSeg(y, d, pk.nx + (ex - pk.nx) * 0.28f, pk.ny + (ey - pk.ny) * 0.28f, pk.nx, pk.ny, 4.6f * s, rgbn(38, 41, 46));
  svSeg(y, d, pk.nx - 1, pk.ny, pk.nx + 1, pk.ny, 1.6f, svC1);
  svSeg(y, d, pk.ax - 0.5f, pk.ay, pk.ax + 0.5f, pk.ay, 7.5f * s, rgbn(82, 87, 94));
  svSeg(y, d, pk.ax - 0.5f, pk.ay, pk.ax + 0.5f, pk.ay, 3.f * s, rgbn(24, 26, 29));
}

// ============================================================================
// Şehir: binaların boyu tayf; pencereler sesle yanar, suya yansır.
// ============================================================================
struct ScCity {
  int hor;          // su çizgisi
  int16_t top[32];  // binaların tepesi
  uint8_t lit[32];
  int n;
  float mx, my, mr;
  float beamA[2];
};
static ScCity ct;  // svMem: [0,320) bina, [320,640) bina içindeki sütun, [640,960) arka plan silueti
static void ctFrame(bool fresh) {
  if (fresh) {
    int x = -4, i = 0;
    while (x < SV_W && i < 32) {
      int w = 9 + svHash(i * 7 + 3) % 9;
      for (int k = 0; k < w; k++)
        if (x + k >= 0 && x + k < SV_W) svMem[x + k] = i, svMem[320 + x + k] = k == w - 1 ? 255 : k;
      x += w;
      i++;
    }
    ct.n = i;
    int h = 20;
    for (int c = 0; c < SV_W; c++) {
      if (c % 11 == 0) h = 10 + svHash(c + 900) % 34;
      svMem[640 + c] = h;
    }
  }
  bool big = svH > 160;
  ct.hor = svH * (big ? 72 : 78) / 100;
  float maxH = ct.hor * 0.80f;
  for (int i = 0; i < ct.n; i++) {
    int b = i * SC_BANDS / ct.n;
    float side = (svHash(i + 40) & 255) / 255.f, v = sig.band[b];
    ct.top[i] = ct.hor - (int)(maxH * (0.10f + 0.22f * side + 0.70f * v * (0.72f + 0.28f * side)));
    ct.lit[i] = (uint8_t)svClamp(18 + v * v * 215, 0, 235);
  }
  ct.mx = 236, ct.my = ct.hor * 0.34f, ct.mr = big ? 27 + sig.beat * 1.5f : 15;
  for (int k = 0; k < 2; k++) ct.beamA[k] = sinf(svT * (0.23f + k * 0.11f) + k * 2) * 0.62f;
  // Palet: 0–63 gökyüzü, 64.. bina
  uint16_t sky1 = svHsv(svHue2 + 0.02f, 0.75f, 0.10f), sky2 = svHsv(svHue1, 0.66f, 0.30f + sig.bass * 0.16f);
  svRamp(0, 63, sky1, sky2);
  svPal[64] = rgbn(8, 9, 12);                              // bina yüzü (iki ton)
  svPal[73] = rgbn(15, 16, 21);
  svPal[65] = rgbn(30, 33, 40);                            // aydınlık kenar
  svPal[66] = mix565(svPal[0], rgbn(12, 13, 18), 0.6f);    // uzak siluet
  svPal[67] = rgbn(20, 22, 26);                            // sönük pencere
  svPal[68] = mix565(rgbn(232, 186, 110), svC1, 0.25f);    // sıcak pencere
  svPal[69] = svC1;
  svPal[70] = mix565(svC1, C_TEXT, 0.4f);
  svPal[71] = mix565(rgbn(214, 210, 200), svC2, 0.25f);    // ay
  svPal[72] = mix565(svPal[71], svPal[20], 0.28f);
}
static void ctSky(int y, int sh, uint16_t* d, int dim) {  // y: 0..hor, sh: yatay kayma (yansıma)
  int g = y * 63 / std::max(1, ct.hor);
  float md = y - ct.my;
  int mhw = fabsf(md) < ct.mr ? (int)sqrtf(ct.mr * ct.mr - md * md) : -1;
  int mx0 = (int)ct.mx - mhw, mx1 = (int)ct.mx + mhw;
  int bx[2], bw[2];
  for (int k = 0; k < 2; k++) {
    float dh = ct.hor - y;
    bx[k] = (int)((k ? 250 : 70) + ct.beamA[k] * dh);
    bw[k] = 2 + (int)(dh * 0.06f);
  }
  uint32_t st = svHash(y * 131 + 7);
  int s1 = st % SV_W, s2 = (st >> 9) % SV_W;
  for (int x = 0; x < SV_W; x++) {
    int q = x + sh;
    if (q < 0) q = 0;
    else if (q >= SV_W) q = SV_W - 1;
    int i = svMem[q], col = svMem[320 + q], top = ct.top[i];
    uint16_t c;
    if (y >= top && col != 255) {
      if (y == top) c = svPal[70];
      else if (col == 0) c = svPal[65];
      else {
        int fy = ct.hor - y, row = fy / 6, in = fy % 6, wc = (col - 1) / 3, wi = (col - 1) % 3;
        c = svPal[svHash(i + 11) & 1 ? 64 : 73];
        if (in >= 2 && in <= 4 && wi < 2 && y > top + 2) {
          uint32_t h = svHash(i * 977 + row * 53 + wc * 11);
          if ((h & 255) < ct.lit[i]) c = svPal[(h >> 9 & 7) < 5 ? 68 : 69];
          else if (h & 0x3000) c = svPal[67];
        }
      }
    } else if (ct.hor - y < svMem[640 + q]) {
      c = svPal[66];
    } else {
      int t = g + (((q ^ y) & 1) << 1);
      if (t > 63) t = 63;
      c = svPal[t];
      if (q >= mx0 && q <= mx1 && mhw >= 0) {
        int cr = (svHash((q >> 2) * 31 + (y >> 2) * 77) & 7) == 0;  // ay lekeleri
        c = cr ? svPal[72] : svPal[71];
      } else {
        if ((q == s1 && y % 3 == 0) || (q == s2 && y % 5 == 0)) c = svMix(c, C_TEXT, 8 + (int)(sig.treb * 24));
        for (int k = 0; k < 2; k++)
          if (abs(q - bx[k]) <= bw[k]) c = svAdd(c, svDim(svPal[63], 2));
      }
    }
    d[x] = dim < 8 ? svDim(c, dim) : c;
  }
}
static void ctLine(int y, uint16_t* d) {
  if (y < ct.hor) return ctSky(y, 0, d, 8);
  int w = y - ct.hor, depth = svH - ct.hor;
  int sy = ct.hor - 1 - w * ct.hor * 7 / (8 * depth);
  int sh = (svSn((int)(w * 23 + svT * 190)) * (2 + w / 5)) >> 15;
  if (w == 0) {
    for (int x = 0; x < SV_W; x++) d[x] = svDim(svC1, 4);
    return;
  }
  ctSky(std::max(0, sy), sh, d, 4);
  uint16_t t = svDim(svPal[40], 2);
  int gl = svSn((int)(w * 41 - svT * 130));  // yatay ışıltı
  if (gl > 22000)
    for (int x = (svHash(w) & 63); x < SV_W; x += 3) d[x] = svAdd(d[x], t);
}

// ============================================================================
// Bulutsu: birbirini büken renk dalgaları; bas büker, tiz yıldızları parlatır.
// ============================================================================
static float nbP[6];
static void nbWarp(int x, int y, uint16_t& a, uint16_t& b, uint16_t& c) {
  float p = (x - 160) * 0.011f, q = (y - svH * 0.5f) * 0.011f;
  float w = 0.55f + nbP[4];
  float u = p + w * sinf(q * 1.9f + nbP[0]) + 0.3f * sinf(p * 2.7f - nbP[1]);
  float v = q + w * sinf(p * 1.6f + nbP[2]) + 0.3f * sinf(q * 3.1f + nbP[3]);
  a = (uint16_t)(int32_t)(u * 6400 + nbP[5] * 900);
  b = (uint16_t)(int32_t)(v * 7400 - nbP[5] * 700);
  float r2 = u * u * 0.35f + v * v * 0.5f;
  c = (uint16_t)svClamp(8200 - r2 * 3400, 1500, 8192);
}
static void nbFrame(bool) {
  float sp = 0.35f + sig.mid * 0.9f;
  nbP[0] += svDt * sp;
  nbP[1] += svDt * sp * 0.7f;
  nbP[2] += svDt * sp * 0.83f;
  nbP[3] += svDt * sp * 0.57f;
  nbP[4] += (sig.bass * 0.75f + sig.beat * 0.22f - nbP[4]) * std::min(1.f, svDt * 6);
  nbP[5] += svDt * (2 + sig.lvl * 9);
  float v = 0.62f + sig.lvl * 0.45f;
  uint16_t k0 = rgbn(3, 3, 6), a1 = svHsv(svHue1, 0.78f, 0.36f * v), a2 = svHsv(svHue1 + 0.03f, 0.62f, 0.86f * v),
           b1 = svHsv(svHue2, 0.80f, 0.32f * v), b2 = svHsv(svHue2, 0.60f, 0.74f * v);
  svRamp(0, 40, k0, a1);
  svRamp(40, 92, a1, a2);
  svRamp(92, 132, a2, k0);
  svRamp(132, 176, k0, b1);
  svRamp(176, 220, b1, b2);
  svRamp(220, 255, b2, k0);
}
static void nbLine(int y, uint16_t* d) {
  svWarp(nbWarp, y);
  int ph = (int)(nbP[5] * 3);
  for (int i = 0; i < SV_W / 8; i++) {
    int32_t a = (int32_t)lnA[i] << 3, b = (int32_t)lnB[i] << 3, c = (int32_t)lnC[i] << 3;
    int da = (int16_t)(lnA[i + 1] - lnA[i]), db = (int16_t)(lnB[i + 1] - lnB[i]), dc = (int)lnC[i + 1] - (int)lnC[i];
    uint16_t* o = d + i * 8;
    for (int k = 0; k < 8; k++, a += da, b += db, c += dc) {
      int v = (svSn(a >> 11) + svSn(b >> 11) + svSn((a - b) >> 11)) >> 9;  // −192..191
      uint16_t p = svPal[(v + ph) & 255];
      int m = c >> 11;  // 0..32
      o[k] = m >= 32 ? p : svMix(0, p, m);
    }
  }
  for (int s = 0; s < 46; s++) {  // yıldızlar
    uint32_t h = svHash(s * 37 + 5);
    int sy = h % svH, dy = abs(sy - y);
    if (dy > 2) continue;
    int sx = (h >> 10) % SV_W;
    int tw = 16 + (svSn((int)(svT * 60) + (h >> 20)) >> 11);
    float br = (s % 6 ? 0.25f : 0.5f) + sig.treb * 0.9f;
    int k = std::min(32, (int)(tw * br));
    if (dy == 0) {
      d[sx] = svMix(d[sx], C_TEXT, k);
      if (s % 6 == 0 && sx > 1 && sx < SV_W - 2) d[sx - 1] = svMix(d[sx - 1], C_TEXT, k / 2), d[sx + 1] = svMix(d[sx + 1], C_TEXT, k / 2);
    } else if (dy == 1 && s % 6 == 0) {
      d[sx] = svMix(d[sx], C_TEXT, k / 2);
    }
  }
}

// ============================================================================
// Tünel: son saniyelerin tayfı duvarlarda; ses ortadan sana doğru akar.
// ============================================================================
struct ScTun {
  float z, tw, cx, cy;
  uint8_t hist[32][12];  // derinlik × 12 dilim
  int head;
  float acc;
};
static ScTun tn;
static void tnWarp(int x, int y, uint16_t& a, uint16_t& b, uint16_t& c) {
  float dx = x - tn.cx, dy = (y - tn.cy) * 1.05f, r = sqrtf(dx * dx + dy * dy) + 0.5f;
  a = (uint16_t)(int32_t)(110000.f / (r + 6) + tn.z * 2048);
  b = (uint16_t)(svAng(dx, dy) + (int32_t)(tn.tw * 65536 + 260000.f / (r + 40)));
  c = (uint16_t)svClamp((r - 7) * 230, 0, 14500);
}
static void tnFrame(bool fresh) {
  if (fresh) memset(tn.hist, 40, sizeof tn.hist);
  float sp = 2.2f + sig.lvl * 9 + sig.beat * 5;
  tn.z += svDt * sp;
  if (tn.z > 32) tn.z -= 32;
  int hd = (int)tn.z;
  for (; tn.head != hd; tn.head = (tn.head + 1) & 31)  // yeni halka: şimdiki tayf
    for (int i = 0; i < 12; i++) tn.hist[(tn.head + 1) & 31][i] = (uint8_t)svClamp((sig.band[i * 2] + sig.band[i * 2 + 1]) * 127, 6, 255);
  tn.tw += svDt * (0.03f + 0.05f * sinf(svT * 0.21f));
  float am = svH > 160 ? 1 : 0.4f;
  tn.cx = 160 + 38 * sinf(svT * 0.37f) * am;
  tn.cy = svH * 0.5f + 24 * sinf(svT * 0.29f + 1) * am;
  float v = 0.85f + sig.beat * 0.15f;
  svRamp(0, 127, C_BG, svHsv(svHue1, 0.62f, 0.74f * v));
  svRamp(128, 255, C_BG, svHsv(svHue2, 0.64f, 0.66f * v));
}
static void tnLine(int y, uint16_t* d) {
  svWarp(tnWarp, y);
  int core = (int)(sig.bass * 40 + sig.beat * 70);
  for (int i = 0; i < SV_W / 8; i++) {
    int32_t a = (int32_t)lnA[i] << 3, b = (int32_t)lnB[i] << 3, c = (int32_t)lnC[i] << 3;
    int da = (int16_t)(lnA[i + 1] - lnA[i]), db = (int16_t)(lnB[i + 1] - lnB[i]), dc = (int)lnC[i + 1] - (int)lnC[i];
    uint16_t* o = d + i * 8;
    for (int k = 0; k < 8; k++, a += da, b += db, c += dc) {
      int ring = (a >> 14) & 31, sec = (b >> 3 & 0xFFFF) * 24 >> 16, m = c >> 8;  // m: 0..453
      int fa = (a >> 6) & 255, fb = (b >> 3 & 0xFFFF) * 24 >> 8 & 255;
      int l = tn.hist[ring][sec < 12 ? sec : 23 - sec];
      int v = fa < 34 || fb < 22 ? 10 : 22 + (l * l >> 8) * (256 - (fa >> 1)) * 5 / 1280;  // dilimler arası koyu fuga
      v = v * m >> 9;
      if (m < 60) v += (60 - m) * core >> 7;
      o[k] = svPal[(v > 127 ? 127 : v) + ((ring ^ sec) & 1 ? 128 : 0)];
    }
  }
}

// ============================================================================
// Ufuk: arkada batan güneş, önünde tayfın son saniyelerinden dağlar; vadiden ileri akar.
// ============================================================================
static const int UF_R = 24, UF_P = 40, UF_C = 160;
struct ScUfuk {
  float ph;       // iki sıra arası ilerleme
  int head;
  int hor;
  int16_t base[UF_R];
  uint16_t hs[UF_R];  // yükseklik ölçeği (Q8)
  int32_t zs[UF_R];   // sütun → tayf noktası (Q12)
};
static ScUfuk uf;  // svMem: [0,960) geçmiş, [960,1120) sütunun sırası, [1120,1440) sıradaki değişim satırı
static inline int ufH(int k, int c) {  // k. sıranın c. sütundaki yüksekliği (piksel)
  int32_t u = (c - UF_C / 2) * uf.zs[k];
  int s = abs(u) >> 12, f = (abs(u) >> 4) & 255;
  if (s >= UF_P - 1) s = UF_P - 2, f = 255;
  const uint8_t* h = svMem + ((uf.head - k + UF_R * 2) % UF_R) * UF_P;
  int v = h[s] * (256 - f) + h[s + 1] * f;
  return (v >> 8) * uf.hs[k] >> 8;
}
static void ufAdvance(int c, int y) {  // en öndeki örten sıra ve bir sonrakinin başladığı satır
  uint8_t* cur = svMem + 960;
  int16_t* nxt = (int16_t*)(svMem + 1120);
  int lim = cur[c] == 255 ? UF_R : cur[c], front = cur[c], best = 9999;
  for (int k = 0; k < lim; k++) {
    int t = uf.base[k] - ufH(k, c);
    if (t <= y) {
      front = k;
      break;  // öndeki daha küçük numaralı; ondan öncekilerin hepsi daha aşağıda başlıyor
    }
    if (t < best) best = t;
  }
  cur[c] = (uint8_t)front;
  nxt[c] = (int16_t)best;
}
static void ufFrame(bool fresh) {
  if (fresh) {
    for (int k = 0; k < UF_R; k++)
      for (int p = 0; p < UF_P; p++) svMem[k * UF_P + p] = p < 4 ? 0 : 20 + (svHash(k * 41 + p) & 31);
  }
  uf.ph += svDt * (3.2f + sig.lvl * 6);
  while (uf.ph >= 1) {
    uf.ph -= 1;
    uf.head = (uf.head + 1) % UF_R;
    uint8_t* h = svMem + uf.head * UF_P;  // en uzak sıraya yazılır (k = 0 en yakın; geçmiş en eskiden en yakına)
    for (int p = 0; p < UF_P; p++) {
      float b = p < 4 ? 0 : sig.band[std::min(SC_BANDS - 1, (p - 4) * SC_BANDS / 34)];
      float rough = 0.75f + (svHash(uf.head * 97 + p * 13 + svFrameN) & 255) * 0.002f;
      h[p] = (uint8_t)svClamp(b * rough * 215 * std::min(1.f, (p - 3) * 0.22f), 0, 255);
    }
  }
  uf.hor = svH * 46 / 100;
  float H = svH - uf.hor;
  for (int k = 0; k < UF_R; k++) {
    float z = 1.0f + (k + 1 - uf.ph) * 0.42f;  // k = 0 en yakın
    uf.base[k] = (int16_t)(uf.hor + H * 1.12f / z);
    uf.hs[k] = (uint16_t)(H * 0.98f / z);
    uf.zs[k] = (int32_t)(z * 0.105f * 4096);
  }
  uint8_t* cur = svMem + 960;
  int16_t* nxt = (int16_t*)(svMem + 1120);
  memset(cur, 255, UF_C);
  for (int c = 0; c < UF_C; c++) nxt[c] = -1;
  uint16_t s0 = svHsv(svHue2 + 0.05f, 0.75f, 0.07f), s1 = svHsv(svHue1 + 0.02f, 0.70f, 0.34f);
  svRamp(0, 63, s0, s1);
  for (int k = 0; k < UF_R; k++) {  // sıra çizgileri: öndekiler parlak
    float f = 1 - (float)k / UF_R;
    svPal[64 + k] = mix565(svDim(s1, 4), svC1, 0.15f + 0.85f * f);
    svPal[96 + k] = mix565(s0, C_BG, f);
  }
  uint16_t t0 = svHsv(svHue1 + 0.10f, 0.55f, 0.92f), t1 = svHsv(svHue1 - 0.04f, 0.72f, 0.78f);
  svRamp(128, 191, t0, t1);
}
static void ufLine(int y, uint16_t* d) {
  float R = (svH > 160 ? 58 : 30) + sig.beat * 3 + sig.bass * 4, sy = uf.hor - R * 0.42f, dy = y - sy;
  int hw = -1;
  if (fabsf(dy) < R && y < uf.hor + 2) {
    hw = (int)sqrtf(R * R - dy * dy);
    float q = (dy + R) / (2 * R);  // güneşin alt yarısında kalınlaşan boşluklar
    if (q > 0.42f && fmodf(q * 11 + svT * 0.35f, 1.f) < (q - 0.36f) * 0.85f) hw = -1;
  }
  uint16_t sun = svPal[128 + (int)svClamp((dy + R) / (2 * R) * 63, 0, 63)];
  int g = std::min(63, y * 63 / std::max(1, uf.hor));
  uint32_t st = svHash(y * 77 + 13);
  uint8_t* cur = svMem + 960;
  int16_t* nxt = (int16_t*)(svMem + 1120);
  for (int c = 0; c < UF_C; c++) {
    if (y >= nxt[c]) ufAdvance(c, y);
    uint16_t a, b;
    if (cur[c] == 255) {
      int x = c * 2;
      if (abs(x - 160) <= hw) a = b = sun;
      else {
        a = svPal[g], b = svPal[std::min(63, g + (y & 1))];
        if ((int)(st % UF_C) == c && y < uf.hor * 3 / 4) a = svMix(a, C_TEXT, 10 + (int)(sig.treb * 20));
      }
    } else {
      int k = cur[c], t = uf.base[k] - ufH(k, c);
      int32_t u = abs((c - UF_C / 2) * uf.zs[k]);
      int e = y - t;
      if (e <= (k < 5 ? 1 : 0)) a = b = svPal[64 + k];
      else {
        a = b = svPal[96 + k];
        int w = uf.zs[k] >> 1;
        if ((u & 0x1FFF) < w && k < 16) a = svMix(a, svPal[64 + k], 12);  // boyuna ızgara
      }
    }
    d[c * 2] = a;
    d[c * 2 + 1] = b;
  }
}

// ============================================================================
// Hi-fi: iki iğneli gösterge ve bölmeli tayf (eski yükselteçlerin önü)
// ============================================================================
struct ScVu {
  float cy, r;      // iğnelerin dönme noktası, boyu
  int ph;           // gösterge panelinin boyu
  float a[2];
  int lv[24], pkv[24];
  int segs, y1;
};
static ScVu vu;
static void vuWarp(int x, int y, uint16_t& a, uint16_t& b, uint16_t& c) {
  float dx = x - (x < 160 ? 80 : 240), dy = y - vu.cy;
  a = (uint16_t)(svAng(dx, dy) + 32768);  // 32768: aşağı … 0: yukarı
  b = (uint16_t)(sqrtf(dx * dx + dy * dy) * 128);
  c = 0;
}
static void vuFrame(bool) {
  bool big = svH > 160;
  vu.ph = big ? 128 : svH;
  vu.cy = vu.ph * 1.12f;
  vu.r = vu.ph * 0.86f;
  for (int k = 0; k < 2; k++) {
    float v = svClamp(k ? sig.r : sig.l, 0, 1.06f);
    vu.a[k] = -0.80f + v * 1.55f;  // yukarıya göre (sağa artı)
  }
  vu.segs = 11;
  vu.y1 = svH - 8;
  for (int b = 0; b < 24; b++) {
    vu.lv[b] = (int)(sig.band[b] * vu.segs + 0.4f);
    vu.pkv[b] = std::min(vu.segs - 1, (int)(sig.peak[b] * vu.segs));
  }
  // Işıklı yüz: ortası aydınlık
  uint16_t warm = svHsv(svHue1, 0.42f, 0.62f + sig.beat * 0.10f), edge = svHsv(svHue1, 0.70f, 0.13f);
  svRamp(0, 63, edge, warm);
  svPal[64] = rgbn(12, 13, 15);
  svPal[65] = rgbn(168, 44, 38);
  svPal[66] = rgbn(28, 30, 34);
  svPal[67] = rgbn(8, 8, 10);
}
static void vuLine(int y, uint16_t* d) {
  if (y < vu.ph) {
    svWarp(vuWarp, y);
    int m = y < 5 || y >= vu.ph - 6;
    for (int x = 0; x < SV_W; x++) {
      int side = x >= 160, lx = side ? x - 160 : x;
      if (m || lx < 6 || lx >= 154) {
        d[x] = svPal[lx < 6 && lx > 4 ? 66 : 67];
        continue;
      }
      int i = x >> 3, f = x & 7;
      if (i == 19) i = 18, f = 8 + (x & 7);  // iki yüzün arasındaki kutu karışmasın
      if (i == 20) i = 21, f = (x & 7) - 8;
      int an = (int16_t)(lnA[i] + ((int16_t)(lnA[i + 1] - lnA[i]) * f >> 3)), r = lnB[i] + (((int)lnB[i + 1] - lnB[i]) * f >> 3);
      // an: 0 yukarı, artı sola (svAng saat yönünün tersi)
      int t = -an;
      int g = 60 - abs(lx - 80) / 3 - abs(y - vu.ph * 2 / 3) / 3;
      uint16_t c = svPal[g < 0 ? 0 : g];
      int R = (int)(vu.r * 128), lo = -8350, hi = 8350;
      if (t >= lo - 90 && t <= hi + 90) {
        int u = (t - lo) * 20, q = u / (hi - lo), fr = u % (hi - lo);  // 20 bölme
        bool tick = fr < 1300 || fr > hi - lo - 700;
        bool maj = tick && ((q + (fr > 9000)) % 5 == 0);
        bool red = t > 3700;
        if (r > R && r < R + 256) c = svPal[red ? 65 : 64];
        else if (red && r >= R + 256 && r < R + 700) c = svPal[65];
        else if (tick && r >= R + 256 && r < R + (maj ? 1500 : 900)) c = svPal[red ? 65 : 64];
      }
      d[x] = c;
    }
    for (int k = 0; k < 2; k++) {
      float px = k ? 240 : 80, s = sinf(vu.a[k]), c = cosf(vu.a[k]);
      if (y < vu.ph - 6 && y >= 5) {
        uint16_t* o = d;
        svSeg(y, o, px + 2, vu.cy + 3, px + s * (vu.r + 6) + 2, vu.cy - c * (vu.r + 6) + 3, 1.1f, svPal[20]);
        svSeg(y, o, px, vu.cy, px + s * (vu.r + 6), vu.cy - c * (vu.r + 6), 1.0f, rgbn(10, 10, 12));
      }
    }
    return;
  }
  // Bölmeli tayf
  int h = vu.y1 - vu.ph - 6, step = h / vu.segs, yy = vu.y1 - y;
  uint16_t bg = svPal[67];
  for (int x = 0; x < SV_W; x++) d[x] = bg;
  if (yy <= 0 || step < 3) return;
  int seg = yy / step;
  if (seg >= vu.segs || yy % step >= step - 2) return;
  for (int b = 0; b < 24; b++) {
    bool on = seg < vu.lv[b], pkp = seg == vu.pkv[b];
    uint16_t c = on ? (seg > 8 ? svPal[65] : mix565(svC1, svC2, seg / 9.f)) : pkp ? svDim(svC1, 6) : svPal[64];
    for (int x = 7 + b * 13; x < 7 + b * 13 + 10; x++) d[x] = c;
  }
}

// ============================================================================
// Poyraz DJ: ana ekranın kahramanı kabinde, kulaklığını takmış; vuruşta sallanır, elleri plaklarda, rüzgâr
// tulumu şapkasının ucu ritimle savrulur. Arkada ışıklı duvar.
// ============================================================================
static const int DJ_W = 26, DJ_H = 20;
// O çizgi, H/S şapkanın çizgileri, A kulaklık, G kulaklığın gölgesi, R saç, K ten, Z ten gölgesi, E göz akı,
// B bebek, P yanak, M ağız, T atkı, C ceket, W düğme
static const char* const DJ_ART[DJ_H] = {
    "......OOOOOOOOOO..........",  //
    "....OOHHSSSHHHSSOOO.......",  //
    "...OHHHHSSSHHHHSSSHHOO....",  //
    "..OHHHHHSSSHHHHHSSSHHHSO..",  //
    "..OHHHHHSSSSHHHHSSSHHHSSO.",  //
    ".OHHHHHHSSSSHHHHHSSSHHHSSO",  //
    ".AAAAAAAAAAAAAAAAAAAOHHSSO",  //
    "AAGOOOOOOOOOOOOOOOOGAAOHSO",  //
    "AAAORRRRRRRRRRRRRROAAA.OO.",  //
    "AAAORRKKKKKKKKKKRROAAA....",  //
    "AAAOKKEEKKKKKKEEKKOAAA....",  //
    "AAAOKKEBKKKKKKEBKKOAAA....",  //
    "AAAOKKebKKKKKKebKKOAAA....",  // e, b: göz kapanınca kapağın çizgisi
    ".AAOKPPKKKZZKKKPPKOAA.....",  //
    "...OZKKKKMMMMKKKKZO.......",  //
    "....OZZKKKMMKKKZZO........",  //
    ".....OOZZZZZZZZOO.........",  //
    "....OTTTTTTTTTTTTO........",  //
    "...OCCCTTTTTTTTCCCO.......",  //
    "..OCCCCCCWCCWCCCCCCO......",  //
};
struct ScDj {
  int s, x0, y0, desk;
  float bob, paw[2], spin, tail;
  bool blink;
  float beam[4];
};
static ScDj dj;
static void djFrame(bool) {
  bool big = svH > 160;
  dj.s = big ? 5 : 3;
  dj.desk = svH - (big ? 62 : 24);
  float ph = sig.beat;
  dj.bob += (ph * (big ? 7 : 3) - dj.bob) * std::min(1.f, svDt * 22);
  dj.x0 = 160 - 11 * dj.s + (int)(sinf(svT * 1.1f) * (sig.live ? 3 : 1));
  dj.y0 = dj.desk - DJ_H * dj.s + (int)dj.bob + (big ? 6 : 3);
  dj.paw[0] = sig.beats & 1 ? ph : 0;
  dj.paw[1] = sig.beats & 1 ? 0 : ph;
  dj.tail += ((sinf(svT * 2.3f) * 0.25f - ph * 0.7f) * dj.s - dj.tail) * std::min(1.f, svDt * 12);
  dj.spin += svDt * sin_.spin * 3.5f;
  dj.blink = fmodf(svT, 4.3f) < 0.13f || (!sig.live && fmodf(svT, 6) > 3);
  for (int k = 0; k < 4; k++) dj.beam[k] = sinf(svT * (0.5f + k * 0.13f) + k * 1.7f) * 0.9f + (k - 1.5f) * 0.25f;
  svRamp(0, 63, rgbn(4, 4, 7), svHsv(svHue1, 0.70f, 0.55f));
  svRamp(64, 127, rgbn(4, 4, 7), svHsv(svHue2, 0.66f, 0.55f));
  svPal[128] = rgbn(26, 27, 33);     // çizgi
  svPal[129] = rgbn(214, 172, 138);  // ten
  svPal[130] = rgbn(176, 130, 104);
  svPal[131] = rgbn(74, 50, 38);     // saç
  svPal[132] = svC1;                 // kulaklık
  svPal[133] = rgbn(222, 224, 226);
  svPal[134] = rgbn(28, 30, 40);
  svPal[135] = rgbn(204, 142, 120);  // yanak
  svPal[136] = rgbn(92, 126, 156);   // şapka: Poyraz'ın renkleri
  svPal[137] = rgbn(196, 202, 208);
  svPal[138] = svDim(svC1, 5);
  svPal[139] = svC2;                 // atkı
  svPal[140] = rgbn(64, 88, 114);    // ceket
  svPal[141] = rgbn(120, 62, 58);    // ağız
}
static int djCol(char c) {
  switch (c) {
    case 'O': return 128;
    case 'K': return 129;
    case 'Z': return 130;
    case 'R': return 131;
    case 'A': return 132;
    case 'E': return dj.blink ? 129 : 133;
    case 'e': return dj.blink ? 131 : 133;
    case 'B': return dj.blink ? 129 : 134;
    case 'b': return dj.blink ? 131 : 134;
    case 'P': return 135;
    case 'H': return 136;
    case 'S': return 137;
    case 'G': return 138;
    case 'T': return 139;
    case 'C': return 140;
    case 'W': return 137;
    case 'M': return 141;
    default: return -1;
  }
}
static void djLine(int y, uint16_t* d) {
  if (y < dj.desk) {
    // Işık duvarı: 20 × satır karo; sütunlar tayf
    int th = svH > 160 ? 11 : 8, row = (dj.desk - 1 - y) / th, in = (dj.desk - 1 - y) % th, rows = dj.desk / th;
    for (int t = 0; t < 20; t++) {
      int b = t < 10 ? 9 - t : t - 10;
      float v = sig.band[b * 2] * rows * 1.05f - row;
      int k = v >= 1 ? 40 : v > 0 ? (int)(v * 40) : 3 + (svHash(t * 31 + row * 7 + (int)(svT * 2)) & 3);
      uint16_t c = in == 0 ? svPal[0] : svPal[(row & 1 ? 64 : 0) + k];
      uint16_t* o = d + t * 16;
      for (int x = 1; x < 16; x++) o[x] = c;
      o[0] = svPal[0];
    }
    for (int k = 0; k < 4; k++) {  // sahne ışıkları
      int cx = (int)(40 + k * 80 + dj.beam[k] * y), w = 3 + y / 9;
      uint16_t c = svDim(svPal[(k & 1 ? 127 : 63)], sig.beat > 0.4f ? 3 : 2);
      for (int x = std::max(0, cx - w); x <= std::min(SV_W - 1, cx + w); x++) d[x] = svAdd(d[x], c);
    }
    int r = y - dj.y0;
    if (r >= 0 && r / dj.s < DJ_H) {
      for (int i = 0; i < DJ_W; i++) {
        int q = i >= 21 ? r - (int)((i - 20) * dj.tail) : r;  // şapkanın ucu
        if (q < 0 || q / dj.s >= DJ_H) continue;
        int c = djCol(DJ_ART[q / dj.s][i]);
        if (c < 0) continue;
        for (int x = dj.x0 + i * dj.s, k = 0; k < dj.s; k++, x++)
          if (x >= 0 && x < SV_W) d[x] = svPal[c];
      }
    }
  } else {
    // Kabin: üst yüzeyde iki plak, ortada mikser; önde ışık şeridi
    int w = y - dj.desk, top = svH > 160 ? 30 : 13;
    uint16_t face = w < top ? rgbn(24, 26, 30) : rgbn(13, 14, 17);
    if (w == 0) face = rgbn(70, 74, 82);
    for (int x = 0; x < SV_W; x++) d[x] = face;
    if (w < top) {
      float q = (w - top * 0.5f) / (top * 0.46f);
      if (fabsf(q) < 1)
        for (int k = 0; k < 2; k++) {
          int cx = k ? 246 : 74, hw = (int)((svH > 160 ? 46 : 26) * sqrtf(1 - q * q));
          for (int x = cx - hw; x <= cx + hw; x++) {
            float u = (float)(x - cx) / (svH > 160 ? 46 : 26), rr = u * u + q * q;
            int an = svAng(u, q) >> 8;
            int g = svCs((an + (int)(dj.spin * 40)) * 2);
            d[x] = rr < 0.10f ? svPal[k ? 127 : 63] : g > 27000 ? rgbn(62, 66, 74) : rgbn(8, 8, 10);
          }
        }
      for (int s = 0; s < 5; s++) {  // mikser sürgüleri
        int cx = 140 + s * 10, ky = 3 + (int)((top - 8) * (1 - sig.band[s * 4 + 1]));
        d[cx] = rgbn(60, 64, 70);
        if (w >= ky && w < ky + 4)
          for (int x = cx - 3; x <= cx + 3; x++) d[x] = svC2;
      }
    } else if (svH > 160 && w >= top + 8 && w < top + 22) {  // LED şeridi: kayan tayf
      for (int t = 0; t < 40; t++) {
        int b = abs(t - 20) * 23 / 20, v = (int)(sig.band[b] * 63);
        if ((w - top - 8) % 7 < 5)
          for (int x = t * 8 + 1; x < t * 8 + 7; x++) d[x] = svPal[(w - top - 8 < 7 ? 0 : 64) + v];
      }
    }
  }
  // Eller: vuruşta sırayla kalkıp plağa iner
  int s = dj.s, pw = 5 * s, ph2 = 4 * s;
  for (int k = 0; k < 2; k++) {
    int py = dj.desk - s - (int)(dj.paw[k] * 3 * s), px = k ? 160 + 9 * s : 160 - 14 * s;
    int r = y - py;
    if (r < 0 || r >= ph2) continue;
    int in = r < s || r >= ph2 - s ? s : 0;
    for (int x = px + in; x < px + pw - in; x++) {
      bool edge = r < s || r >= ph2 - s || x < px + s || x >= px + pw - s;
      if (x >= 0 && x < SV_W) d[x] = svPal[edge ? 128 : 129];
    }
  }
}

// ============================================================================
// Gece: kutup ışıkları, tepeler, büyük saat (maske; apps/player.h yazar). Çalışırken göz yormaz.
// ============================================================================
static float gcP[3];
static uint8_t gcA[41], gcB[41];
static void gcFrame(bool) {
  for (int k = 0; k < 3; k++) gcP[k] += svDt * (0.10f + 0.05f * k + sig.mid * 0.25f);
  for (int i = 0; i <= 40; i++) {  // perdelerin alt kenarı
    float x = i * 0.2f;
    gcA[i] = (uint8_t)svClamp(svH * (0.42f + 0.10f * sinf(x * 0.9f + gcP[0] * 3) + 0.05f * sinf(x * 2.3f - gcP[1] * 4) + 0.10f * sig.bass), 4, 250);
    gcB[i] = (uint8_t)svClamp(svH * (0.30f + 0.09f * sinf(x * 1.3f - gcP[2] * 3) + 0.04f * sinf(x * 3.1f + gcP[0] * 5) + 0.10f * sig.mid), 4, 250);
  }
  float v = 0.30f + sig.lvl * 0.42f;
  svRamp(0, 63, 0, svHsv(svHue1, 0.70f, v));
  svRamp(64, 127, 0, svHsv(svHue2, 0.70f, v * 0.9f));
  svRamp(128, 191, rgbn(4, 5, 9), rgbn(10, 12, 20));
}
static void gcLine(int y, uint16_t* d) {
  uint16_t base = svPal[128 + y * 63 / svH];
  uint32_t st = svHash(y * 19 + 3);
  for (int i = 0; i < 40; i++) {
    for (int k = 0; k < 8; k++) {
      int x = i * 8 + k;
      int ea = gcA[i] + ((gcA[i + 1] - gcA[i]) * k >> 3), eb = gcB[i] + ((gcB[i + 1] - gcB[i]) * k >> 3);
      uint16_t c = base;
      int da = ea - y, db = eb - y;
      int ray = (svSn(x * 3 + (int)(gcP[1] * 150)) >> 12) + (svSn(x * 7 - (int)(gcP[0] * 210)) >> 13);  // −11..11
      if (da >= 0 && da < 90) c = svAdd(c, svPal[std::max(0, (63 - da * 63 / 90) * (20 + ray) >> 5)]);
      else if (da < 0 && da > -8) c = svAdd(c, svPal[std::max(0, (8 + da) * 5)]);
      if (db >= 0 && db < 70) c = svAdd(c, svPal[64 + std::max(0, (56 - db * 56 / 70) * (18 - ray) >> 5)]);
      d[x] = c;
    }
  }
  if (y < svH * 2 / 3 && y % 3 == 0) {
    int sx = st % SV_W;
    d[sx] = svMix(d[sx], C_TEXT, 12 + (svSn((int)(svT * 40) + (st >> 12)) >> 12));
  }
  int hy = svH * 80 / 100;  // tepeler
  if (y > hy - 24) {
    for (int x = 0; x < SV_W; x++) {
      int h1 = hy - 8 + (svSn(x * 2 / 3 + 40) >> 12) + (svSn(x * 2 + 9) >> 14), h2 = hy + 12 + (svSn(x / 2 + 150) >> 12);
      if (y >= h2) d[x] = rgbn(3, 3, 5);
      else if (y >= h1) d[x] = y == h1 ? rgbn(26, 30, 40) : rgbn(8, 9, 14);
    }
  }
}

// ============================================================================
// Söz: sakin renk geçişi; sözler maskeyle üstüne yazılır (apps/player.h)
// ============================================================================
static void szWarp(int x, int y, uint16_t& a, uint16_t& b, uint16_t& c) {
  float p = x * 0.006f, q = y * 0.009f;
  float v = 0.5f + 0.25f * sinf(p * 2.1f + nbP[0]) + 0.25f * sinf(q * 2.3f - nbP[1] + p);
  float w = 0.5f + 0.25f * sinf(q * 1.7f + nbP[2]) + 0.25f * sinf(p * 2.9f - nbP[3]);
  a = (uint16_t)(v * 8000);
  b = (uint16_t)(w * 8000);
  c = 0;
}
static void szFrame(bool) {
  for (int k = 0; k < 4; k++) nbP[k] += svDt * (0.25f + 0.09f * k + sig.lvl * 0.4f);
  float v = 0.17f + sig.bass * 0.11f + sig.beat * 0.03f;  // koyu: söz okunaklı kalsın
  svRamp(0, 63, rgbn(4, 4, 6), svHsv(svHue1, 0.72f, v));
  svRamp(64, 127, rgbn(2, 2, 3), svHsv(svHue2, 0.70f, v * 0.85f));
}
static void szLine(int y, uint16_t* d) {
  svWarp(szWarp, y);
  static const uint8_t DI[4] = {0, 5, 7, 2};  // 2×2 düzenli serpme: koyu geçişte bant olmasın (renk 5-6 bit)
  for (int i = 0; i < SV_W / 8; i++) {
    int32_t a = (int32_t)lnA[i] << 3, b = (int32_t)lnB[i] << 3;
    int da = (int)lnA[i + 1] - (int)lnA[i], db = (int)lnB[i + 1] - (int)lnB[i];
    uint16_t* o = d + i * 8;
    for (int k = 0; k < 8; k++, a += da, b += db) {
      int t = DI[(k & 1) | (y & 1) << 1];
      o[k] = svAdd(svPal[std::min(63, ((a >> 7) + t) >> 3)], svPal[64 + std::min(63, ((b >> 7) + t) >> 3)]);
    }
  }
}

enum : uint8_t { SCN_PLAK, SCN_SEHIR, SCN_BULUT, SCN_TUNEL, SCN_UFUK, SCN_VU, SCN_DJ, SCN_GECE, SCN_SOZ, SCENE_N };
static const Scene SCENES[SCENE_N] = {
    {"Plak", pkFrame, pkLine},      {"Şehir", ctFrame, ctLine}, {"Bulutsu", nbFrame, nbLine}, {"Tünel", tnFrame, tnLine},
    {"Ufuk", ufFrame, ufLine},      {"Hi-fi", vuFrame, vuLine}, {"Poyraz DJ", djFrame, djLine}, {"Gece", gcFrame, gcLine},
    {"Sözler", szFrame, szLine},
};
