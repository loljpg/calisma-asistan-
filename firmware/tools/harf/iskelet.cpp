// Elle yazı klavyesinin eğitim verisi: NIST resmi (28x28) → iskelet → çizgiler → hwSplit + hwFeat. Özellikler
// kartla aynı kodla (src/klavye/hw.h) çıkar; eğitimle kart arasında fark olmaz. hazirla.py derler ve kullanır.
#include "../../src/klavye/hw.h"
#include <algorithm>
#include <vector>
#include <cmath>
using namespace std;
static const int N = 112;
static void thin(vector<uint8_t>& a) {
  bool ch = true;
  auto P = [&](int x, int y) { return a[y * N + x]; };
  while (ch) {
    ch = false;
    for (int it = 0; it < 2; it++) {
      vector<int> del;
      for (int y = 1; y < N - 1; y++) for (int x = 1; x < N - 1; x++) {
        if (!P(x, y)) continue;
        int p[8] = {P(x, y - 1), P(x + 1, y - 1), P(x + 1, y), P(x + 1, y + 1), P(x, y + 1), P(x - 1, y + 1), P(x - 1, y), P(x - 1, y - 1)};
        int b = 0, t = 0;
        for (int i = 0; i < 8; i++) b += p[i], t += !p[i] && p[(i + 1) % 8];
        if (b < 2 || b > 6 || t != 1) continue;
        if (it == 0 ? (p[0] && p[2] && p[4]) || (p[2] && p[4] && p[6]) : (p[0] && p[2] && p[6]) || (p[0] && p[4] && p[6])) continue;
        del.push_back(y * N + x);
      }
      for (int i : del) a[i] = 0, ch = true;
    }
  }
}
struct Pt { float x, y; };
static void trace(vector<uint8_t>& a, vector<vector<Pt>>& out) {
  static const int DX[8] = {1, 0, -1, 0, 1, 1, -1, -1}, DY[8] = {0, 1, 0, -1, 1, -1, 1, -1};
  auto deg = [&](int i) { int c = 0, x = i % N, y = i / N; for (int k = 0; k < 8; k++) c += a[(y + DY[k]) * N + x + DX[k]]; return c; };
  vector<uint8_t> used(N * N, 0);
  auto walk = [&](int s) {
    vector<Pt> v;
    int c = s;
    float vx = 0, vy = 0;
    while (true) {
      used[c] = 1;
      int x = c % N, y = c / N;
      v.push_back({(float)x, (float)y});
      int best = -1; float bs = -9;
      for (int k = 0; k < 8; k++) {
        int n = (y + DY[k]) * N + x + DX[k];
        if (!a[n] || used[n]) continue;
        float l = hypotf(DX[k], DY[k]), s = (vx * DX[k] + vy * DY[k]) / l + (k < 4 ? 0.05f : 0);
        if (s > bs) bs = s, best = n;
      }
      if (best < 0) break;
      float dx = best % N - x, dy = best / N - y, l = hypotf(dx, dy);
      vx = vx * 0.7f + dx / l * 0.3f, vy = vy * 0.7f + dy / l * 0.3f;
      c = best;
    }
    out.push_back(v);
  };
  for (int pass = 0; pass < 2; pass++)
    for (int i = N; i < N * N - N; i++) if (a[i] && !used[i] && (pass || deg(i) == 1)) walk(i);
}
extern "C" int prep(const uint8_t* img, uint8_t* feat, int raw) {
  vector<uint8_t> a(N * N, 0);
  int bx0 = 28, by0 = 28, bx1 = -1, by1 = -1, mxv = 0;
  for (int i = 0; i < 784; i++) if (img[i] > 70) bx0 = min(bx0, i % 28), bx1 = max(bx1, i % 28), by0 = min(by0, i / 28), by1 = max(by1, i / 28), mxv = max<int>(mxv, img[i]);
  if (bx1 < 0) return -1;
  float side = max(max(bx1 - bx0, by1 - by0) + 2.f, 6.f), z = side / 104.f, ccx = (bx0 + bx1) / 2.f, ccy = (by0 + by1) / 2.f;
  auto G = [&](int x, int y) { return x < 0 || y < 0 || x > 27 || y > 27 ? 0.f : (float)img[y * 28 + x]; };
  auto cub = [](float t, float* w) { float a = -0.5f, t2 = t * t, t3 = t2 * t; w[0] = a * (t3 - 2 * t2 + t), w[1] = (a + 2) * t3 - (a + 3) * t2 + 1, w[2] = -(a + 2) * t3 + (2 * a + 3) * t2 - a * t, w[3] = a * (t2 - t3); };
  int area = 0;
  for (int y = 1; y < N - 1; y++) for (int x = 1; x < N - 1; x++) {
    float sx = ccx + (x - N / 2) * z, sy = ccy + (y - N / 2) * z, wx[4], wy[4], v = 0;
    int ix = (int)floorf(sx), iy = (int)floorf(sy);
    cub(sx - ix, wx), cub(sy - iy, wy);
    for (int q = 0; q < 4; q++) for (int p = 0; p < 4; p++) v += G(ix - 1 + p, iy - 1 + q) * wx[p] * wy[q];
    area += a[y * N + x] = v > mxv * 0.5f;
  }
  thin(a);
  vector<vector<Pt>> st;
  int sk = 0;
  for (auto v : a) sk += v;
  trace(a, st);
  float wd = sk ? (float)area / sk : 8;
  // bileşenler: birbirine değen parçalar aynı bileşen; 3 pikselden kısa saçaklar atılır
  static HwInk k;
  k.clear();
  sort(st.begin(), st.end(), [](const vector<Pt>& p, const vector<Pt>& q) { return p.size() > q.size(); });
  for (auto& v : st) {
    bool touch = false;
    for (auto& o : st) if (&o != &v) for (auto& p : o) for (auto& q : {v.front(), v.back()}) touch |= fabsf(p.x - q.x) <= 1.5f && fabsf(p.y - q.y) <= 1.5f;
    if (v.size() < 0.55f * wd + 3 && touch) continue;
    vector<Pt> s = v;
    for (int it = 0; it < 6; it++) { auto t = s; for (size_t i = 1; i + 1 < s.size(); i++) t[i] = {(s[i - 1].x + 2 * s[i].x + s[i + 1].x) / 4, (s[i - 1].y + 2 * s[i].y + s[i + 1].y) / 4}; s = t; }
    if (!k.begin()) break;
    for (size_t i = 0; i < s.size(); i += (i + 4 < s.size() ? 4 : 1)) k.add((int)lroundf(s[i].x * 4), (int)lroundf(s[i].y * 4));
  }
  if (!k.n) return -1;
  if (raw > 1) {  // bozma: dönme, yatıklık, en/boy, titreme, hafif bükülme
    uint32_t r = raw * 2654435761u;
    auto R = [&](float a, float b) { r ^= r << 13, r ^= r >> 17, r ^= r << 5; return a + (b - a) * (r % 10001) / 10000.f; };
    for (int i = 0; i < 4; i++) R(0, 1);
    float th = R(-0.2f, 0.2f), sh = R(-0.3f, 0.3f), as = R(0.8f, 1.25f), bx = R(-0.0006f, 0.0006f), by = R(-0.0006f, 0.0006f), nz = R(0, 5);
    for (int i = 0; i < k.n; i++) {
      float x = k.x[i] - 224, y = k.y[i] - 224;
      x += sh * y, x *= as;
      x += bx * y * y, y += by * x * x;
      float u = x * cosf(th) - y * sinf(th), v = x * sinf(th) + y * cosf(th);
      k.x[i] = (int)lroundf(u * 2 + 700 + R(-nz, nz)), k.y[i] = (int)lroundf(v * 2 + 700 + R(-nz, nz));
    }
    raw = 0;
  }
  uint32_t up, down, body = hwSplit(k, up, down);
  hwFeat(k, raw ? (1u << k.ns) - 1 : body, feat);
  return up ? 1 : down ? 2 : 0;
}
// Çizgilerden (biçimler ya da kart): pts = x,y ; at = vuruş başları
extern "C" int inkfeat(const int16_t* pts, const int* at, int ns, uint8_t* feat, int raw) {
  static HwInk k;
  k.clear();
  for (int s = 0; s < ns; s++) { if (!k.begin()) break; for (int i = at[s]; i < at[s + 1]; i++) k.add(pts[2 * i], pts[2 * i + 1]); }
  uint32_t up, down, body = hwSplit(k, up, down);
  hwFeat(k, raw ? (1u << k.ns) - 1 : body, feat);
  return up ? 1 : down ? 2 : 0;
}
extern "C" int nfeat() { return HW_NF; }
extern "C" int prepmany(const uint8_t* img, int n, uint8_t* feat, int8_t* mk, int aug) { for (int i = 0; i < n; i++) mk[i] = prep(img + 784 * i, feat + HW_NF * i, aug ? aug + i * 7 : 0); return 0; }
