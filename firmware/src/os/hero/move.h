#pragma once
// Kahramanın ve topun hareketi: yerçekimi, zıplama, kutulara çarpma, esinti yolculuğu (yol bulma).

static const float H_G = 0.36f;

// Zemin: dolu kare, ya da üstüne çıkılabilen eşya
static bool hPropTop(float x, float y0, float y1, float& top) {  // y0→y1 inerken geçilen eşya üstü
  if (hWhere != HW_HOME) return false;
  for (int i = 0; i < HPROP_N; i++) {
    const HeroProp& p = hProp[i];
    int h = propH(p.kind);
    if (!h || p.grow < 7) continue;
    float t = p.y - h;
    if (x >= p.x - propW(p.kind) / 2 && x <= p.x + propW(p.kind) / 2 && y0 <= t + 0.5f && y1 >= t) {
      top = t;
      return true;
    }
  }
  return false;
}
static void hPose(uint8_t p) {
  if (H.pose != p) H.pose = p, H.poseT = 0;
}
static void hFace(uint8_t f, int ms) { H.face = f, H.faceUntil = millis() + ms; }
static void hEmote(uint8_t e, int ms) { H.emote = e, H.emoteUntil = millis() + ms; }
static void hAct(uint8_t a) { H.act = a, H.ph = 0, H.actT = H.phT = 0, H.hold = hBall.held == 1 ? HI_BALL : HI_NONE; }
static void hPh(uint8_t p) { H.ph = p, H.phT = 0; }
static void hJump(float v) {
  H.vy = -v, H.ground = false, H.tuck = false;
  hPose(HP_JUMP);
  if (hWhere == HW_HOME && hSeason == HS_WINTER) hPuff(H.x, H.y, 3, H_SNOW);
}

// Gövdenin bir karelik hareketi
static bool hBlockedX = false;
static void hPhys() {
  hBlockedX = false;
  if (H.vx) {
    float nx = H.x + H.vx;
    if (hFits(nx, H.y, H.tuck)) H.x = nx;
    else if (H.ground && hFits(nx, H.y - 3, H.tuck)) H.x = nx, H.y -= 3;  // küçük basamak
    else hBlockedX = true, H.vx = 0;
  }
  if (H.ground) {
    float top;
    bool onProp = hPropTop(H.x, H.y - 1, H.y + 2, top);
    if (onProp) H.y = top;
    else if (!hSolid(H.x, H.y)) {
      if (hSolid(H.x, H.y + 1)) H.y += 1;
      else if (hSolid(H.x, H.y + 2)) H.y += 2;
      else H.ground = false, H.vy = 0;
    }
    return;
  }
  H.vy = std::min(H.vy + (H.pose == HP_GLIDE ? H_G * 0.18f : H_G), H.pose == HP_GLIDE ? 0.7f : 6.f);
  float left = H.vy;
  while (left != 0) {
    float s = constrain(left, -1.f, 1.f);
    left -= s;
    if (s < 0) {
      if (hFits(H.x, H.y + s, H.tuck)) H.y += s;
      else {
        H.vy = 0;
        break;
      }
    } else {
      float top;
      if (hPropTop(H.x, H.y, H.y + s, top)) {
        H.y = top, H.vy = 0, H.ground = true, H.tuck = false;
        break;
      }
      if (hSolid(H.x, H.y + s)) {
        H.y = (float)(int)(H.y + s);
        while (!hFits(H.x, H.y) && hFits(H.x, H.y - 1, true)) H.y -= 1;
        H.vy = 0, H.ground = true, H.tuck = false;
        break;
      }
      H.y += s;
      if (H.y > SCR_H) {
        H.y = SCR_H, H.vy = 0, H.ground = true, H.tuck = false;
        break;
      }
    }
  }
  if (H.vy > 0.6f && H.pose == HP_JUMP) hPose(HP_FALL);
}

// x'e yürür / koşar; varınca true. Önü kapalıysa bir süre sonra o da true (takılıp kalmaz)
static bool hGo(float tx, float sp) {
  float d = tx - H.x;
  if (fabsf(d) <= sp) {
    H.vx = 0;
    if (H.ground) hPose(HP_STAND);
    H.stuck = 0;
    return true;
  }
  H.dir = d > 0 ? 1 : -1;
  H.vx = sp * H.dir;
  if (H.ground) hPose(sp > 1.6f ? HP_RUN : HP_WALK);
  if (hBlockedX && ++H.stuck > 12) {
    H.stuck = 0, H.vx = 0;
    return true;
  }
  return false;
}

// Şapkanın kuyruğu
static void hTailTick() {
  int wx, wy;
  if (H.hidden || H.gust) {
    hTail.ok = false;
    return;
  }
  HeroPoseP p = heroPoseOf(H.pose, H.poseT);
  rg.x = (int)H.x, rg.y = (int)H.y + p.drop, rg.dir = H.dir, rg.rot = p.rot, rg.k = 1;
  rgWorld(p.lean + p.hx - 3, -10 + p.by - 1 + p.hy - H_HEAD_N + 1, wx, wy);
  if (!hTail.ok) {
    for (int i = 0; i < HT_N; i++) hTail.x[i] = hTail.px[i] = wx - H.dir * i * 2.f, hTail.y[i] = hTail.py[i] = wy + i;
    hTail.ok = true;
  }
  float gust = hWind * (0.32f + 0.2f * sinf(hT * 0.17f)) - H.dir * 0.05f;
  for (int i = 1; i < HT_N; i++) {
    float vx = (hTail.x[i] - hTail.px[i]) * 0.82f, vy = (hTail.y[i] - hTail.py[i]) * 0.82f;
    hTail.px[i] = hTail.x[i], hTail.py[i] = hTail.y[i];
    hTail.x[i] += vx + gust, hTail.y[i] += vy + 0.34f - fabsf(hWind) * 0.2f;
  }
  hTail.x[0] = wx, hTail.y[0] = wy;
  for (int it = 0; it < 3; it++)
    for (int i = 1; i < HT_N; i++) {
      float dx = hTail.x[i] - hTail.x[i - 1], dy = hTail.y[i] - hTail.y[i - 1], d = sqrtf(dx * dx + dy * dy);
      const float L = 2.8f;
      if (d < 0.01f) {
        hTail.y[i] += L;
        continue;
      }
      float k = (d - L) / d * (i == 1 ? 1.f : 0.5f);
      hTail.x[i] -= dx * k, hTail.y[i] -= dy * k;
      if (i > 1) hTail.x[i - 1] += dx * k, hTail.y[i - 1] += dy * k;
    }
  for (int i = 1; i < HT_N; i++)  // çok uzağa savrulmasın (boyanan alan sınırlı)
    hTail.x[i] = constrain(hTail.x[i], H.x - 23, H.x + 23), hTail.y[i] = constrain(hTail.y[i], H.y - 36, H.y - 3);
}

// ============================================================================
// Esinti yolculuğu: 4 piksellik ızgarada 8×8'lik geçitlerden en kısa yol
// ============================================================================
static const int HPATH_MAX = 240;
static uint8_t hPathX[HPATH_MAX], hPathY[HPATH_MAX];
static int hPathN = 0, hPathI = 0;
static bool hNodeFree(int gx, int gy) { return gx >= 0 && gy >= 0 && gx <= 78 && gy <= 58 && !occHit(gx * 4, gy * 4, 8, 8); }
static bool hNearNode(float x, float y, int& gx, int& gy) {  // (x, y): 8×8'in ortası
  int cx = ((int)x - 4) / 4, cy = ((int)y - 4) / 4, best = 1 << 30;
  gx = gy = -1;
  for (int j = -4; j <= 4; j++)
    for (int i = -4; i <= 4; i++) {
      if (!hNodeFree(cx + i, cy + j)) continue;
      float dx = (cx + i) * 4 + 4 - x, dy = (cy + j) * 4 + 4 - y;
      int d = (int)(dx * dx + dy * dy);
      if (d < best) best = d, gx = cx + i, gy = cy + j;
    }
  return gx >= 0;
}
static bool hFindPath(float x0, float y0, float x1, float y1) {
  hPathN = hPathI = 0;
  if (!occBits) return false;
  int sx, sy, ex, ey;
  if (!hNearNode(x0, y0, sx, sy) || !hNearNode(x1, y1, ex, ey)) return false;
  const int W = 79, HH = 59;
#ifndef DX_MUSIC
  const int QN = 512;
  uint16_t* q = (uint16_t*)malloc(QN * 2 + W * HH);  // geçici: 5,7 KB
  if (!q) return false;
#else
  const int QN = ((int)sizeof svBuf - W * HH) / 2;  // çalarken bellek Bluetooth'un: sahnenin ara belleği yeter
  uint16_t* q = (uint16_t*)svBuf;
#endif
  uint8_t* m = (uint8_t*)(q + QN);
  memset(m, 255, W * HH);
  int qa = 0, qb = 0, qn = 0;
  static const int8_t DX[4] = {1, -1, 0, 0}, DY[4] = {0, 0, 1, -1};
  // hedeften başlar: izi sürerken yol baştan sona sıralı çıkar
  m[ey * W + ex] = 4;
  q[qb] = ey * W + ex, qb = (qb + 1) % QN, qn++;
  bool ok = false;
  while (qn) {
    int v = q[qa];
    qa = (qa + 1) % QN, qn--;
    int x = v % W, y = v / W;
    if (x == sx && y == sy) {
      ok = true;
      break;
    }
    for (int d = 0; d < 4; d++) {
      int nx = x + DX[d], ny = y + DY[d];
      if (nx < 0 || ny < 0 || nx >= W || ny >= HH || m[ny * W + nx] != 255 || !hNodeFree(nx, ny)) continue;
      if (qn >= QN) break;
      m[ny * W + nx] = d ^ 1;  // geldiği yön (hedefe doğru)
      q[qb] = ny * W + nx, qb = (qb + 1) % QN, qn++;
    }
  }
  if (ok) {
    int x = sx, y = sy;
    while (hPathN < HPATH_MAX) {
      hPathX[hPathN] = x, hPathY[hPathN++] = y;
      uint8_t d = m[y * W + x];
      if (d > 3) break;
      x += DX[d], y += DY[d];
    }
    ok = hPathX[hPathN - 1] == ex && hPathY[hPathN - 1] == ey;
  }
#ifndef DX_MUSIC
  free(q);
#endif
  if (!ok) hPathN = 0;
  return ok;
}

// Ayakta durulabilecek rastgele bir yer: (x, y) ayaklar. far: şimdiki yerden en az bu kadar uzak
static bool hPickSpot(float& ox, float& oy, int far, bool strip) {
  if (!occBits) return false;
  int seen = 0;
  for (int y = 26; y <= SCR_H; y += 2)
    for (int x = 8 + (y & 4); x < SCR_W - 6; x += 8) {
      if (strip != (y == ST_FLOOR && hWhere == HW_HOME)) continue;
      if (occAt(x, y - 2) || (y < SCR_H && !occAt(x, y))) continue;
      if (!hSolid(x, y) || !hFree(x - 7, y - 23, 15, 23)) continue;
      if (hWhere == HW_HOME && y > ST_FLOOR - 26 && y < ST_FLOOR) continue;
      int d = abs(x - (int)H.x) + abs(y - (int)H.y);
      if (d < far) continue;
      if (!hRnd(++seen)) ox = x, oy = y;
    }
  return seen > 0;
}

static float hTripX, hTripY;  // varınca ayakların yeri
static bool hTripBall = false;
static bool hTrip(float x, float y) {  // esintiye dönüşüp yola çıkar
  if (!hFindPath(H.x, H.y - 8, x, y - 8)) return false;
  hTripX = x, hTripY = y;
  H.gust = true, H.vx = H.vy = 0, H.emote = 0;
  hTripBall = hBall.held == 1;
  hPuff(H.x, H.y - 8, 6, hSanta() ? H_RED : HWINDS[H.wind].hatA);
  return true;
}
// Bir kare; varınca true
static bool hTripTick() {
  H.ga += 0.7f;
  int steps = 1;
  float sp = 3.6f;
  while (steps--) {
    if (hPathI >= hPathN) break;
    float tx = hPathX[hPathI] * 4 + 4, ty = hPathY[hPathI] * 4 + 8;
    float dx = tx - H.x, dy = ty - H.y, d = sqrtf(dx * dx + dy * dy);
    while (d < 5 && hPathI < hPathN - 1) {
      hPathI++;
      tx = hPathX[hPathI] * 4 + 4, ty = hPathY[hPathI] * 4 + 8;
      dx = tx - H.x, dy = ty - H.y, d = sqrtf(dx * dx + dy * dy);
    }
    if (d <= sp) {
      H.x = tx, H.y = ty;
      if (++hPathI >= hPathN) break;
    } else {
      H.x += dx / d * sp, H.y += dy / d * sp;
    }
  }
  if (hT % 2 == 0) hSpark(H.x + hRf(-2, 2), H.y - 4 + hRf(-2, 2), hRf(-0.3f, 0.3f), hRf(-0.3f, 0.3f), 9, 0, hT % 4 ? H_GREY : HWINDS[H.wind].hatA);
  if (hPathI < hPathN) return false;
  H.gust = false;
  H.x = hTripX, H.y = hTripY, H.vy = 0, H.ground = false, H.tuck = false;
  hTail.ok = false;
  hPuff(H.x, H.y - 8, 6, HWINDS[H.wind].hatA);
  hPose(HP_STAND);
  return true;
}

// ============================================================================
// Top
// ============================================================================
static bool bFree(float x, float y) { return hFree((int)x - BALL_R, (int)y - BALL_R, 2 * BALL_R + 1, 2 * BALL_R + 1); }
static bool bUnstick() {  // yazı topun üstüne geldiyse: en yakın boş yer
  if (bFree(hBall.x, hBall.y)) return true;
  for (int r = 2; r < 120; r += 4)
    for (int a = 0; a < 16; a++) {
      float x = hBall.x + cosf(a * 0.3927f) * r, y = hBall.y + sinf(a * 0.3927f) * r;
      if (bFree(x, y)) {
        hBall.x = x, hBall.y = y;
        return true;
      }
    }
  return false;
}
static float bStep(float dx, float dy, bool& hx, bool& hy) {  // kutulara takılarak ilerler; gidilen yol
  float n = std::max(fabsf(dx), fabsf(dy)), gone = 0;
  int k = std::max(1, (int)ceilf(n / 2));
  hx = hy = false;
  for (int i = 0; i < k; i++) {
    if (!hx) {
      if (bFree(hBall.x + dx / k, hBall.y)) hBall.x += dx / k, gone += fabsf(dx / k);
      else hx = true;
    }
    if (!hy) {
      if (bFree(hBall.x, hBall.y + dy / k)) hBall.y += dy / k, gone += fabsf(dy / k);
      else hy = true;
    }
  }
  return gone;
}
static void hBallPhys() {
  if (hBall.held || hBall.fly) return;
  if (!bUnstick()) return;
  hBall.vy = std::min(hBall.vy + 0.3f, 9.f);
  bool hx, hy;
  float vy = hBall.vy;
  bStep(hBall.vx, hBall.vy, hx, hy);
  hBall.a += hBall.vx / BALL_R;
  if (hx) hBall.vx = -hBall.vx * 0.62f;
  if (hy) {
    hBall.vy = fabsf(vy) < 1.1f ? 0 : -vy * 0.58f;
    hBall.vx *= 0.975f;
  } else hBall.vx *= 0.996f;
  if (fabsf(hBall.vx) < 0.05f) hBall.vx = 0;
  // kardan adama hızlı çarparsa yıkar
  for (int i = 0; i < HPROP_N; i++) {
    HeroProp& p = hProp[i];
    if (p.kind == PK_SNOWMAN && !p.leave && p.stage > 0 && fabsf(hBall.x - p.x) < 9 && hBall.y > p.y - 24 && fabsf(hBall.vx) > 3) {
      p.leave = true;
      hPuff(p.x, p.y - 8, 10, H_SNOW), hPuff(p.x, p.y - 16, 6, H_SNOW);
      hBall.vx *= -0.4f;
    }
  }
  if (hBall.vx || hBall.vy) hBall.restAt = hT;
}
