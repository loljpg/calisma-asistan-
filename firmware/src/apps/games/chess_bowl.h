#pragma once
// "Yeni oyun": kenarda seyreden kahraman topunu tahtaya yuvarlar, taşlar çarpa çarpa devrilir; sonra
// fırıldağıyla üfleyip hepsini tahtadan savurur ve yeni dizilim yukarıdan iner. Yeni oyun aslında sahne
// başlamadan kurulup kaydedilir: burada olan yalnızca görüntüdür, dokununca atlanır. Motor bitince düşünür.
// Tahta satır satır kurulur (tam arabellek yok); her satırın yalnızca değişen aralığı basılır.
// Bellek: ~4 KB + taş resimleri (tür başına 873 bayt), yalnız sahne sürerken; yetmezse sahne atlanır.
struct ChBowlP {
  float x, y, vx, vy, a, va, ta;  // tahta içinde orta; açı, dönme hızı, yatınca duracağı açı
  int8_t pc;
  uint8_t st;  // 0 ayakta, 1 devrildi
};
enum ChBowlPhase : uint8_t { CB_WINDUP, CB_ROLL, CB_REST, CB_BLOW, CB_SET };
static const int CHB_N = 8 * CHP_SQ;  // tahta 232 px
struct ChBowl {
  ChBowlP p[32];
  uint8_t n, ph;
  bool ball, slam;
  uint8_t* img[12];
  float t, bx, by, bvx, bvy, ba;
  uint32_t last;
  uint8_t lo[CHB_N], hi[CHB_N], plo[CHB_N], phi[CHB_N];  // satırın değişen aralığı: bu kare, önceki kare (hi: dahil; lo > hi: yok)
  uint16_t row[CHB_N];
};
static ChBowl* chBow = nullptr;
static uint32_t chBowSeed = 1;
static float chbR(float a, float b) {  // kendi üreteci: oyunun rastgele sırasına dokunmaz
  chBowSeed ^= chBowSeed << 13, chBowSeed ^= chBowSeed >> 17, chBowSeed ^= chBowSeed << 5;
  return a + (b - a) * ((chBowSeed >> 8) & 0xFFFF) / 65535.f;
}

static void chBowlFree() {
  if (!chBow) return;
  for (auto& i : chBow->img) free(i);
  free(chBow);
  chBow = nullptr;
}
static uint8_t* chBowlImg(int k) {  // k: 0..11
  if (chBow->img[k]) return chBow->img[k];
  uint8_t* b = (uint8_t*)malloc(CHP_REC);
  if (!b) return nullptr;
  if (!chPieceLoad(k, b)) {  // varlık paketi yok: iki renkli pul
    memset(b, 0, CHP_REC);
    uint16_t* pal = (uint16_t*)b;
    pal[0] = k < 6 ? grayn(0xE8) : grayn(0x20), pal[1] = k < 6 ? grayn(0x60) : grayn(0x90);
    for (int y = 0; y < CHP_SQ; y++)
      for (int x = 0; x < CHP_SQ; x++) {
        int dx = x - CHP_SQ / 2, dy = y - CHP_SQ / 2;
        if (dx * dx + dy * dy <= 11 * 11) b[32 + y * CHP_SQ + x] = (abs(dx) < 2 && dy < 6 ? 0x10 : 0) | 15;
      }
  }
  return chBow->img[k] = b;
}
static int chbKind(int8_t pc) { return (pc > 0 ? pc : -pc) - 1 + (pc < 0 ? 6 : 0); }

// Şimdiki tahtadan başlat (yeni oyun kurulmadan önce çağrılır). false: sahne yok, oyun hemen başlasın
static bool chBowlStart() {
  chBowlFree();
  if (chMode || !heroPlaceNow()) return false;
  int kinds = 0;
  bool seen[12] = {};
  for (int i = 0; i < 64; i++)
    if (chP.b[i] && !seen[chbKind(chP.b[i])]) seen[chbKind(chP.b[i])] = true, kinds++;
  if (sysHeapFree() < sizeof(ChBowl) + 12u * (CHP_REC + 16) + MEM_FLOOR + 4096) return false;
  chBow = (ChBowl*)calloc(1, sizeof(ChBowl));
  if (!chBow) return false;
  ChBowl& b = *chBow;
  for (int i = 0; i < 64 && b.n < 32; i++) {
    if (!chP.b[i]) continue;
    int v = chView(i);
    ChBowlP& p = b.p[b.n++];
    p.x = (v % 8) * CH_SQ + CH_SQ * 0.5f, p.y = (v / 8) * CH_SQ + CH_SQ * 0.5f, p.pc = chP.b[i];
    if (!chBowlImg(chbKind(p.pc))) {
      chBowlFree();
      return false;
    }
  }
  chBowSeed ^= millis() * 2654435761u;
  if (!chBowSeed) chBowSeed = 1;
  b.last = millis();
  for (int y = 0; y < CHB_N; y++) b.plo[y] = 1, b.phi[y] = 0;
  heroCheer(HC_THROW);
  return true;
}

// --- Çizim ---
static void chbSpan(uint8_t* lo, uint8_t* hi, float cx, float cy, int r) {
  int x0 = std::max(0, (int)cx - r), x1 = std::min(CHB_N - 1, (int)cx + r);
  if (x1 < x0) return;
  for (int y = std::max(0, (int)cy - r); y <= std::min(CHB_N - 1, (int)cy + r); y++) {
    if (lo[y] > hi[y]) lo[y] = x0, hi[y] = x1;
    else lo[y] = std::min<int>(lo[y], x0), hi[y] = std::max<int>(hi[y], x1);
  }
}
static bool chbMoving(const ChBowlP& p) { return p.vx || p.vy || p.va; }
static void chbPiece(const ChBowlP& p, int y, int x0, int x1) {
  int r = p.a ? 20 : 15, cx = (int)p.x, cy = (int)p.y;
  if (y < cy - r || y > cy + r) return;
  int a0 = std::max(x0, cx - r), a1 = std::min(x1, cx + r);
  if (a1 < a0) return;
  const uint8_t* b = chBow->img[chbKind(p.pc)];
  if (!b) return;
  const uint16_t* pal = (const uint16_t*)b;
  const uint8_t* px = b + 32;
  uint16_t* row = chBow->row;
  if (!p.a) {
    int v = y - cy + CHP_SQ / 2;
    if (v < 0 || v >= CHP_SQ) return;
    for (int x = a0; x <= a1; x++) {
      int u = x - cx + CHP_SQ / 2;
      if (u < 0 || u >= CHP_SQ) continue;
      uint8_t q = px[v * CHP_SQ + u];
      int al = q & 15;
      if (al) row[x] = al == 15 ? pal[q >> 4] : chBlend(row[x], pal[q >> 4], al + (al >> 3));
    }
    return;
  }
  int32_t c = (int32_t)(cosf(p.a) * 4096), s = (int32_t)(sinf(p.a) * 4096);  // 20.12
  int32_t mid = (CHP_SQ / 2) * 4096 + 2048;
  int32_t u = (a0 - cx) * c + (y - cy) * s + mid, v = -(a0 - cx) * s + (y - cy) * c + mid;
  for (int x = a0; x <= a1; x++, u += c, v -= s) {
    int iu = u >> 12, iv = v >> 12;
    if (iu < 0 || iv < 0 || iu >= CHP_SQ || iv >= CHP_SQ) continue;
    uint8_t q = px[iv * CHP_SQ + iu];
    int al = q & 15;
    if (al) row[x] = al == 15 ? pal[q >> 4] : chBlend(row[x], pal[q >> 4], al + (al >> 3));
  }
}
static const int CHB_BR = 8;  // topun yarıçapı (tahtada büyür)
static void chbLine(int y, int x0, int x1) {
  ChBowl& b = *chBow;
  int r = y / CH_SQ, yy = y % CH_SQ;
  for (int x = x0; x <= x1;) {  // kareler
    int c = x / CH_SQ, e = std::min(x1 + 1, (c + 1) * CH_SQ);
    bool light = (r + c) % 2 == 0;
    uint16_t bg = light ? CH_LIGHT() : CH_DARK(), co = light ? CH_DARK() : CH_LIGHT();
    int sq = chView(r * 8 + c), fg = sq & 7, rg = 15 - (sq >> 3);
    bool f = r == 7 && yy >= CH_SQ - CHP_GH, k = c == 0 && yy < CHP_GH;
    for (; x < e; x++) {
      uint16_t col = bg;
      if (f) col = chGlyphPx(fg, CH_SQ - CHP_GW[fg] - 1, CH_SQ - CHP_GH, x - c * CH_SQ, yy, col, co);
      if (k) col = chGlyphPx(rg, 1, 0, x, yy, col, co);
      b.row[x] = col;
    }
  }
  for (int pass = 1; pass >= 0; pass--)  // devrilenler altta
    for (int i = 0; i < b.n; i++)
      if (b.p[i].st == pass) chbPiece(b.p[i], y, x0, x1);
  if (b.ball) {
    int cx = (int)b.bx, cy = (int)b.by, dy = y - cy;
    if (abs(dy) <= CHB_BR)
      for (int x = std::max(x0, cx - CHB_BR); x <= std::min(x1, cx + CHB_BR); x++) {
        int dx = x - cx, d2 = dx * dx + dy * dy;
        if (d2 > CHB_BR * CHB_BR + 4) continue;
        // yüzünde dönen rüzgâr gülü, sol üstten ışık
        float a = atan2f(dy, dx) + b.ba;
        bool rose = d2 > 2 && d2 < 40 && fabsf(sinf(a * 2)) < 0.34f;
        uint16_t col = d2 > CHB_BR * CHB_BR - 14 ? mix565(C_ACC, grayn(0), 0.45f) : rose ? grayn(0xE8) : C_ACC;
        if (dx + dy < -7 && d2 < 50) col = mix565(col, grayn(0xFF), 0.35f);
        b.row[x] = col;
      }
  }
  tft.pushImage(CH_X + x0, CH_Y + y, x1 - x0 + 1, 1, b.row + x0);
}
static void chBowlPaint(bool all) {
  ChBowl& b = *chBow;
  for (int y = 0; y < CHB_N; y++) b.lo[y] = 1, b.hi[y] = 0;
  for (int i = 0; i < b.n; i++)
    if (all || chbMoving(b.p[i])) chbSpan(b.lo, b.hi, b.p[i].x, b.p[i].y, 21);
  if (b.ball) chbSpan(b.lo, b.hi, b.bx, b.by, CHB_BR + 1);
  tft.startWrite();
  for (int y = 0; y < CHB_N; y++) {
    int x0 = 0, x1 = CHB_N - 1;
    if (!all) {
      bool c = b.lo[y] <= b.hi[y], p = b.plo[y] <= b.phi[y];
      if (!c && !p) continue;
      x0 = !p ? b.lo[y] : !c ? b.plo[y] : std::min(b.lo[y], b.plo[y]);
      x1 = !p ? b.hi[y] : !c ? b.phi[y] : std::max(b.hi[y], b.phi[y]);
    }
    chbLine(y, x0, x1);
    b.plo[y] = b.lo[y], b.phi[y] = b.hi[y];
  }
  tft.endWrite();
}

// --- Hareket ---
static void chbKnock(ChBowlP& p, float vx, float vy) {
  if (!p.st) {
    p.st = 1;
    float d = vx > 0 || (vx == 0 && chbR(0, 1) < 0.5f) ? 1 : -1;
    p.ta = d * chbR(1.15f, 2.0f), p.a = d * 0.02f, p.va = d * chbR(6, 11);
  }
  p.vx += vx, p.vy += vy;
}
static void chbStep(float dt) {
  ChBowl& b = *chBow;
  if (b.ball && b.ph == CB_ROLL) {
    int best = -1;
    float bd = 1e9f;
    for (int i = 0; i < b.n; i++) {
      if (b.p[i].st) continue;
      float dx = b.p[i].x - b.bx, dy = b.p[i].y - b.by, d = sqrtf(dx * dx + dy * dy);
      d -= (dx * b.bvx + dy * b.bvy) / 420.f * 0.6f;  // gittiği yöndekiler önce
      if (d < bd) bd = d, best = i;
    }
    if (best >= 0) {  // hedefe kıvrılır
      float dx = b.p[best].x - b.bx, dy = b.p[best].y - b.by, d = std::max(1.f, sqrtf(dx * dx + dy * dy));
      float k = std::min(1.f, dt * 14);
      b.bvx += (dx / d * 420 - b.bvx) * k, b.bvy += (dy / d * 420 - b.bvy) * k;
      float v = std::max(1.f, sqrtf(b.bvx * b.bvx + b.bvy * b.bvy)) / 420.f;
      b.bvx /= v, b.bvy /= v;
    }
    b.bx += b.bvx * dt, b.by += b.bvy * dt;
    b.ba += dt * 16;
    if (b.bx < CHB_BR) b.bx = CHB_BR, b.bvx = fabsf(b.bvx);
    if (b.by < CHB_BR) b.by = CHB_BR, b.bvy = fabsf(b.bvy);
    if (b.by > CHB_N - 1 - CHB_BR) b.by = CHB_N - 1 - CHB_BR, b.bvy = -fabsf(b.bvy);
    if (b.bx > CHB_N - 1 - CHB_BR && b.bvx > 0) b.bx = CHB_N - 1 - CHB_BR, b.bvx = -fabsf(b.bvx);
    for (int i = 0; i < b.n; i++) {
      ChBowlP& p = b.p[i];
      float dx = p.x - b.bx, dy = p.y - b.by, d2 = dx * dx + dy * dy;
      if (d2 > 17 * 17) continue;
      float d = std::max(1.f, sqrtf(d2));
      if (!p.st) {
        chbKnock(p, b.bvx * 0.42f + dx / d * 90, b.bvy * 0.42f + dy / d * 90);
        float sx = chbR(-0.5f, 0.5f), vx = b.bvx - b.bvy * sx, vy = b.bvy + b.bvx * sx;  // sekerek yön değiştirir
        b.bvx = vx, b.bvy = vy;
      } else p.vx += dx / d * 700 * dt, p.vy += dy / d * 700 * dt;
    }
  }
  if (b.ph == CB_BLOW && b.ball) b.bx += 420 * dt, b.by += (110 - b.by) * std::min(1.f, dt * 6), b.ba += dt * 12;  // kahramana döner
  for (int i = 0; i < b.n; i++) {
    ChBowlP& p = b.p[i];
    if (!p.st) continue;
    if (b.ph == CB_BLOW) {  // sağdan esen rüzgâr: önce sağdakiler havalanır
      if (b.t * 900 > CHB_N - p.x) p.vx -= 1500 * dt, p.vy += chbR(-160, 160) * dt * 8, p.va += -26 * dt, p.a += p.va * dt;
      p.x += p.vx * dt, p.y += p.vy * dt;
      continue;
    }
    if (!chbMoving(p)) continue;
    p.x += p.vx * dt, p.y += p.vy * dt;
    if (p.x < 12) p.x = 12, p.vx = fabsf(p.vx) * 0.5f;
    if (p.x > CHB_N - 12) p.x = CHB_N - 12, p.vx = -fabsf(p.vx) * 0.5f;
    if (p.y < 12) p.y = 12, p.vy = fabsf(p.vy) * 0.5f;
    if (p.y > CHB_N - 12) p.y = CHB_N - 12, p.vy = -fabsf(p.vy) * 0.5f;
    float f = 1 - std::min(1.f, dt * 3.2f);
    p.vx *= f, p.vy *= f;
    p.va += (p.ta - p.a) * 150 * dt, p.va *= 1 - std::min(1.f, dt * 9), p.a += p.va * dt;  // yatarken yaylanır
    if (p.vx * p.vx + p.vy * p.vy < 36 && fabsf(p.va) < 0.4f && fabsf(p.a - p.ta) < 0.05f) p.vx = p.vy = p.va = 0;
    float v2 = p.vx * p.vx + p.vy * p.vy;
    if (v2 > 45 * 45)  // yanındakini de devirir
      for (int j = 0; j < b.n; j++) {
        ChBowlP& q = b.p[j];
        if (j == i || q.st) continue;
        float dx = q.x - p.x, dy = q.y - p.y;
        if (dx * dx + dy * dy < 19 * 19 && dx * p.vx + dy * p.vy > 0) chbKnock(q, p.vx * 0.7f, p.vy * 0.7f), p.vx *= 0.6f, p.vy *= 0.6f;
      }
  }
}
static bool chbStanding() {
  for (int i = 0; i < chBow->n; i++)
    if (!chBow->p[i].st) return true;
  return false;
}
static void chbGo(uint8_t ph) { chBow->ph = ph, chBow->t = 0; }

// Bitir: bellek bırakılır, gerçek tahta çizilir (draw), motor düşünmeye başlayabilir
static void chBowlEnd(bool draw) {
  if (!chBow) return;
  chBowlFree();
  if (draw) chDrawBoard();
}
// Sahnenin bir karesi. false: bitti
static bool chBowlTick() {
  ChBowl& b = *chBow;
  uint32_t now = millis();
  if (now - b.last < 22) return true;
  float dt = std::min<uint32_t>(66, now - b.last) / 1000.f;
  b.last = now;
  int n = std::max(1, (int)ceilf(dt / 0.012f));
  for (int i = 0; i < n; i++) chbStep(dt / n);
  b.t += dt;
  switch (b.ph) {
    case CB_WINDUP:
      if (b.t < 0.52f) return true;
      b.ball = true, b.bx = CHB_N + 4, b.by = 110, b.bvx = -400, b.bvy = -40;
      chbGo(CB_ROLL);
      break;
    case CB_ROLL:
      if (chbStanding() && b.t < 2.4f) break;
      if (chbStanding() && !b.slam) {  // inat edenler: top ortaya vurur, dalga hepsini devirir
        b.slam = true;
        for (int i = 0; i < b.n; i++)
          if (!b.p[i].st) {
            float dx = b.p[i].x - b.bx, dy = b.p[i].y - b.by, d = std::max(1.f, sqrtf(dx * dx + dy * dy));
            chbKnock(b.p[i], dx / d * 170, dy / d * 170);
          }
      }
      chbGo(CB_REST);
      break;
    case CB_REST:
      if (b.t < 0.55f) break;
      heroCheer(HC_BLOW);
      chbGo(CB_BLOW);
      break;
    case CB_BLOW: {
      if (b.ball && b.bx > CHB_N + CHB_BR + 2) b.ball = false, heroCheer(HC_CATCH);
      bool any = false;
      for (int i = 0; i < b.n; i++) any |= b.p[i].x > -22;
      if (any && b.t < 1.3f) break;
      b.n = 0, b.ball = false;
      chBowlPaint(true);
      for (int i = 0; i < 64 && b.n < 32; i++) {  // yeni dizilim
        if (!chP.b[i]) continue;
        if (!chBowlImg(chbKind(chP.b[i]))) return false;
        int v = chView(i);
        ChBowlP& p = b.p[b.n++];
        memset(&p, 0, sizeof p);
        p.pc = chP.b[i], p.x = (v % 8) * CH_SQ + CH_SQ * 0.5f, p.ta = (v / 8) * CH_SQ + CH_SQ * 0.5f, p.y = p.ta - CHB_N - 20;
      }
      chbGo(CB_SET);
      break;
    }
    case CB_SET: {  // sütun sütun iner, hafifçe seker
      bool any = false;
      for (int i = 0; i < b.n; i++) {
        ChBowlP& p = b.p[i];
        float t = (b.t - p.x / CHB_N * 0.22f - (p.ta < CHB_N / 2 ? 0.12f : 0)) / 0.34f;
        if (t >= 1.35f) {
          p.y = p.ta, p.vy = p.vy ? 0 : 0;
          continue;
        }
        any = true;
        float d = CHB_N + 20;
        p.vy = 1;  // boyanacak
        p.y = t <= 0 ? p.ta - d : t < 1 ? p.ta - d * (1 - t * t) : p.ta - 5 * sinf((t - 1) / 0.35f * 3.1416f);
      }
      if (!any) return false;
      break;
    }
  }
  chBowlPaint(false);
  return true;
}
