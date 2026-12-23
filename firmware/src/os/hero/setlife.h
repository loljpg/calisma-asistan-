#pragma once
// Mevsimin nesnesinin hayatı: ne zaman değişir, dokununca ve top değince ne olur, kahraman onunla ne yapar.

static void hSetPuff(int n) {  // kurulurken, sarsılırken saçılan
  if (hSet.kind == SE_LEAVES)
    for (int i = 0; i < n; i++) hSpark(SET_X + hRf(-12, 12), ST_FLOOR - 3 - hRnd(6), hRf(-1.6f, 1.6f), hRf(-2.2f, -0.6f), 14 + hRnd(12), 0, leafCol(i));
  else if (hSet.kind == SE_FIRE)
    for (int i = 0; i < n; i++) hSpark(SET_X + hRf(-6, 6), ST_FLOOR - 8 - hRnd(6), hRf(-0.7f, 0.7f), hRf(-1.8f, -0.8f), 12 + hRnd(10), 2, i & 1 ? H_WARM : H_RED);
  else hPuff(SET_X + hRf(-6, 6), ST_FLOOR - 2 - hRnd(hSet.kind == SE_SNOWMAN ? 18 : 4), n, hSnowOn() ? H_SNOW : H_GREY);
}
static uint8_t hSetWant() {
  if (hSetForce >= 0) return hSetForce;
  if (hDay != HD_DAY || hMin >= HB0 - 5) return SE_NONE;  // evin yeri açılır
  static const uint8_t L[4][3] = {{SE_SNOWMAN, SE_SWING, SE_HOOP}, {SE_FLOWERS, SE_SWING, SE_HOOP}, {SE_FLOWERS, SE_SWING, SE_HOOP}, {SE_LEAVES, SE_SWING, SE_HOOP}};
  int h = hMin >= 0 ? hMin / 60 : (int)(hT / 108000UL);
  bool longNight = hSeason == HS_WINTER || hSeason == HS_AUTUMN;
  if (hMin >= 0 && (h & 1) && h >= (longNight ? 17 : 19)) return SE_FIRE;
  return L[hSeason & 3][h % 3];
}
static void hSetStart(uint8_t kind, bool ready) {
  bool open = hSet.open;
  memset(&hSet, 0, sizeof hSet);
  hSet.open = open, hSet.kind = kind, hSet.at = hT;
  hSet.lvl = kind == SE_FLOWERS ? 3 : 6;
  if (ready) hSet.grow = SET_GROW;
}
static void hSetTick() {
  HeroSet& s = hSet;
  uint8_t want = hSetWant();
  if (s.jig) s.jig--;
  if (!s.kind) {
    if (want) hSetStart(want, !s.open);  // kart yeni açıldıysa hazır durur; sonrakileri kahraman kurar
    s.open = true;
    return;
  }
  if (s.kind != want) s.leave = true;
  if (s.leave) {
    if (hT & 1) return;
    if (s.grow) s.grow--;
    else s.kind = SE_NONE, s.leave = false;
    return;
  }
  if (s.grow < SET_GROW) {
    if (H.act == A_SETUP) s.at = hT;
    else if (hT - s.at > 1200 && hT % 4 == 0) s.grow++;  // kahramanın işi var: 40 sn sonra kendiliğinden
    return;
  }
  if (s.kind == SE_SWING) {
    s.w += -0.018f * sinf(s.a) - 0.011f * s.w + hWind * 0.0005f * sinf(hT * 0.05f);
    s.w = constrain(s.w, -0.12f, 0.12f);
    s.a = constrain(s.a + s.w, -0.85f, 0.85f);
    if (fabsf(s.a) < 0.02f && fabsf(s.w) < 0.0008f) s.a = s.w = 0;
  } else if (s.kind == SE_FIRE) {
    if (hT % 14 == 0) hSpark(SET_X + hRf(-5, 5), ST_FLOOR - 12 - s.lvl, hRf(-0.3f, 0.3f) + hWind * 0.3f, -0.8f, 18, 2, H_WARM);
    if (hT % 1500 == 0 && s.lvl > 2) s.lvl--;
  } else if ((s.kind == SE_LEAVES && hT % 500 == 0) || (s.kind == SE_FLOWERS && hT % 3600 == 0)) {
    if (s.lvl < 8) s.lvl++;  // yapraklar birikir, çiçekler uzar
  }
}
static void hSetFall() {  // kardan adam yıkıldı; kahraman yeniden yapar
  hPuff(SET_X, ST_FLOOR - 8, 10, H_SNOW), hPuff(SET_X, ST_FLOOR - 16, 8, H_SNOW);
  hSet.grow = 0, hSet.jig = 0, hSet.at = hT;
}
static void hSetBasket() {
  HeroSet& s = hSet;
  s.score = hT - s.scoreAt < 1350 && s.score < 250 ? s.score + 1 : 1;  // 45 saniye içindeki basketler sayılır
  s.scoreAt = hT, s.jig = 16;
  hBall.x = HOOP_X, hBall.vx *= 0.12f, hBall.vy = 1.2f;
  for (int i = 0; i < 6; i++) hSpark(HOOP_X + hRf(-6, 6), HOOP_Y, hRf(-1.2f, 1.2f), hRf(-1.6f, -0.4f), 14, 1, H_WARM);
  if (!H.hidden && !H.gust && H.act != A_KNOCK) hFace(HF_HAPPY, 1500), hEmote(HE_STAR, 1200);
  say(s.score > 1 ? String("Basket ") + String((int)s.score) + "!" : String("Basket!"), 1500);
}
// Topun bir karesi bitti; (x0, y0): kare başındaki yeri
static void hSetBall(float x0, float y0) {
  HeroSet& s = hSet;
  if (!s.kind || s.leave || s.grow < SET_GROW || hWhere != HW_HOME) return;
  float dx = hBall.x - SET_X;
  switch (s.kind) {
    case SE_HOOP: {
      const float bx = SET_X + 14 - BALL_R;  // panyanın önü
      if (hBall.vx > 0 && x0 <= bx && hBall.x > bx && hBall.y < ST_FLOOR - 15) {
        // panyaya çarptığı kareden önce çemberi geçtiyse basket sayılır
        hBall.x = bx, hBall.vx *= -0.4f, s.jig = std::max<uint8_t>(s.jig, 6);
      }
      if (hBall.vy > 0 && y0 < HOOP_Y && hBall.y >= HOOP_Y) {
        float d = (x0 + hBall.x) / 2 - HOOP_X;
        if (fabsf(d) < 7.5f || fabsf(hBall.x - HOOP_X) < 7.f) hSetBasket();
        else if (d < 0 && d > -13) hBall.y = HOOP_Y - 1, hBall.vy *= -0.5f, hBall.vx = -fabsf(hBall.vx) * 0.5f - 0.5f, s.jig = 6;  // çemberden döndü
      }
      break;
    }
    case SE_SNOWMAN:
      if (fabsf(dx) < 9 && hBall.y > ST_FLOOR - 24 && !s.jig) {
        if (fabsf(hBall.vx) > 3) hSetFall(), hBall.vx *= -0.4f;
        else if (fabsf(hBall.vx) > 0.8f) s.jig = 10, hBall.vx *= -0.6f;
      }
      break;
    case SE_SWING: {
      int sx, sy;
      swingSeat(sx, sy);
      if (fabsf(hBall.x - sx) < 8 && fabsf(hBall.y - sy) < 9 && fabsf(hBall.vx) > 1) s.w += hBall.vx * 0.009f, hBall.vx *= 0.6f;
      break;
    }
    case SE_FIRE:
      if (fabsf(dx) < 10 && hBall.y > ST_FLOOR - 12 && hBall.vx * dx < 0) hBall.vx *= -0.7f, hBall.vy = -1.4f, s.jig = 10, hSetPuff(6);
      break;
    case SE_LEAVES:
      if (fabsf(dx) < 13 && hBall.y > ST_FLOOR - 12 && fabsf(hBall.vx) > 1.4f && hT % 3 == 0) {
        hSetPuff(5), s.jig = 4, hBall.vx *= 0.8f;
        if (s.lvl > 1) s.lvl--;
      }
      break;
    case SE_FLOWERS:
      if (fabsf(dx) < 17 && fabsf(hBall.vx) > 1) s.jig = 8;
      break;
  }
}
// Nesneye dokunuldu
static bool hSetPoke(int x, int y) {
  HeroSet& s = hSet;
  if (!s.kind || s.leave || s.grow < SET_GROW || abs(x - SET_X) > 20 || y < ST_Y - 6 || y > ST_FLOOR + 2) return false;
  bool riding = H.act == A_SWINGS && H.ph == 2, free = !hBusy() && !H.gust && !H.hidden && H.act != A_KNOCK && H.act != A_STUDY && H.y == ST_FLOOR && H.ground;
  if (!riding && !H.hidden && abs(x - (int)H.x) <= 11) return false;  // kahramana dokunuldu
  s.taps = hT - s.tapAt < 100 ? s.taps + 1 : 1;
  s.tapAt = hT;
  uint8_t go = A_IDLE;
  switch (s.kind) {
    case SE_SNOWMAN:
      s.jig = 18;
      hSetPuff(4);
      if (s.taps >= 3 && !hShot.t && !hSplat.on) {  // kızdı: kartopunu ekrana atar
        s.taps = 0;
        hShot.t = 1, hShot.x = SET_X - 8, hShot.y = ST_FLOOR - 18;
        hShot.tx = 60 + hRnd(110), hShot.ty = 80 + hRnd(60);
      }
      return true;
    case SE_FIRE:
      if (s.lvl < 8) s.lvl++;
      s.jig = 16;
      hSetPuff(12);
      go = A_FIRE;
      break;
    case SE_HOOP:
      s.jig = 8;
      go = A_HOOP;
      break;
    case SE_SWING:
      s.w += (fabsf(s.w) > 0.004f ? (s.w > 0 ? 1 : -1) : x < SET_X ? 1 : -1) * 0.045f;
      if (riding) hFace(HF_WOW, 1200);
      else go = s.taps > 1 ? A_IDLE : A_SWINGS;
      break;
    case SE_LEAVES:
      s.jig = 6;
      hSetPuff(12);
      if (s.lvl > 1) s.lvl--;
      go = A_LEAF;
      break;
    case SE_FLOWERS:
      s.jig = 10;
      if (s.lvl < 8) s.lvl++;
      for (int i = 0; i < 8; i++) hSpark(SET_X + hRf(-16, 16), ST_Y + 4, 0, 0.6f, 24, 0, H_ICE);
      go = A_GARDEN;
      break;
  }
  if (go && free && H.act != go && H.act != A_THROWB && H.act != A_FETCH) {  // kahraman da koşup gelir
    propsLeave();
    if (go != A_HOOP && hBall.held == 1) ballDrop(-1, 0);
    hAct(go);
  }
  return true;
}

// Kahramanın nesneyle yaptıkları
static void hSetAct(uint32_t t, uint32_t pt) {
  HeroSet& s = hSet;
  static const uint8_t NEED[] = {SE_HOOP, SE_SWING, SE_FIRE, SE_LEAVES, SE_FLOWERS};
  if (H.act == A_SETUP ? !s.kind || s.leave : !hSetUp(NEED[H.act - A_HOOP])) {  // saat değişti ya da toplanıyor
    if (H.y != ST_FLOOR) H.ground = false;
    return hIdle(500);
  }
  switch (H.act) {
    case A_SETUP:  // kurar
      if (H.ph == 0) {
        if (hBall.held == 1 && !t) ballDrop(-1, 0);
        if (hGo(SET_X - 24, 1.7f)) H.dir = 1, hPh(1);
      } else if (H.ph == 1) {
        hPose((pt / 24) & 1 ? HP_PUSH : HP_CROUCH);
        if (pt % (s.kind == SE_SNOWMAN ? 8 : 5) == 0 && s.grow < SET_GROW) s.grow++;
        if (pt % 10 == 0) hSetPuff(3);
        if (s.grow >= SET_GROW) hPh(2);
      } else {
        hPose(HP_CHEER);
        if (!pt) hFace(HF_HAPPY, 1600), hEmote(s.kind == SE_FIRE ? HE_HEART : HE_STAR, 1500);
        if (pt > 45) hIdle(900);
      }
      return;
    case A_HOOP:  // üç atış
      if (H.ph == 0) {
        if (!t) H.jumps = 0;
        if (hBall.held == 1) return hPh(2);
        if (hBall.held || hBall.fly || t > 900) return hIdle(400);
        if (!hBallHere()) {
          if (pt > 90) return hIdle(400);
          H.vx = 0;
          hPose(HP_STAND);
          return;
        }
        if (hGo(hBall.x, 2.2f) || fabsf(hBall.x - H.x) < 8) hPh(1);
      } else if (H.ph == 1) {
        H.vx = 0;
        hPose(HP_CROUCH);
        if (pt > 7) {
          if (fabsf(hBall.x - H.x) < 16 && hBallHere()) ballToHand(), hPh(2);
          else hPh(0);
        }
      } else if (H.ph == 2) {
        if (!pt) H.goal = HOOP_X - 36 - hRnd(70);
        if (hBall.held != 1) return hPh(0);
        if (hGo(H.goal, 1.8f)) H.dir = 1, H.vx = 0, hPh(3);
      } else if (H.ph == 3) {
        if (pt < 12) {
          hPose(HP_HOLD);
          return;
        }
        hPose(HP_SHOOT);
        if (pt == 19) {  // çembere tam inecek hız: düşüşü adım adım hesapla
          float y = ST_FLOOR - 28, vy = -1.3f, vx;
          int n = 0;
          for (float yy = y, v = vy; yy < HOOP_Y && n < 40; n++) v += 0.3f, yy += v;
          hBall.held = 0, H.hold = HI_NONE;
          hBall.x = H.x + 5, hBall.y = y;
          vx = (HOOP_X - hBall.x) / (n - 0.5f);
          if (hRnd(4) == 0) vx += hRnd(2) ? 0.9f : -0.9f;  // bazen kaçırır
          hBall.vx = vx, hBall.vy = vy, hBallUser = false, hBall.restAt = hT;
        }
        if (pt > 34) hPh(4);
      } else {
        if (pt < 26) hPose(s.jig || hT - s.scoreAt < 40 ? HP_CHEER : HP_FACEPALM);
        else if (++H.jumps < 3) hPh(0);
        else hIdle(1200);
      }
      return;
    case A_SWINGS:
      if (H.ph == 0) {
        if (hBall.held == 1 && !t) ballDrop(-1, 0);
        if (hGo(SET_X - 14, 1.6f)) hPh(1);
      } else if (H.ph == 1) {
        hPose(HP_CROUCH), H.dir = 1;
        if (pt > 10) hPh(2), s.w += 0.05f, hFace(HF_HAPPY, 3000);
      } else if (H.ph == 2) {  // biner; hPhys çalışmaz (loop.h)
        int sx, sy;
        swingSeat(sx, sy);
        H.x = sx, H.y = std::min(sy + 5, ST_FLOOR), H.ground = true, H.vx = 0, H.dir = 1;
        hPose(HP_SWING);
        H.poseT = s.w > 0.015f ? 4 : s.w < -0.015f ? 0 : 2;
        if (fabsf(s.a) < 0.25f && fabsf(s.w) < 0.075f) s.w += s.w > 0 ? 0.0018f : -0.0018f;  // bacaklarıyla hız alır
        if (pt == 60) say("Daha yükseğe!", 2200);
        if (pt % 90 == 80) hFace(HF_HAPPY, 1500);
        if (pt > 420 && s.a > 0.1f && s.w > 0) {  // atlar
          H.ground = false, H.vy = -1.6f, H.vx = -1.2f, H.y = std::min(H.y, (float)ST_FLOOR - 1);
          hPose(HP_FALL), hPh(3);
        }
      } else if (H.ground) H.vx = 0, hFace(HF_HAPPY, 1200), hIdle(1300);
      return;
    case A_FIRE:
      if (H.ph == 0) {
        if (hBall.held == 1 && !t) ballDrop(-1, 0);
        if (hGo(SET_X - 24, 1.3f)) H.dir = 1, hPh(s.lvl < 5 ? 1 : 2);
      } else if (H.ph == 1) {  // odun atar
        hPose(pt < 16 ? HP_CARRY : HP_THROW);
        if (pt == 18) s.lvl = std::min(8, s.lvl + 4), s.jig = 14, hSetPuff(10);
        if (pt > 34) hPh(2);
      } else if (H.ph == 2) {  // oturur, lokumunu közler
        hPose(HP_SIT);
        H.hold = HI_STICK, H.dir = 1;
        if (pt % 120 == 60) H.ex = (int)hRnd(3) - 1;
        if (pt > 230) H.ex = 0, hPh(3);
      } else {  // yer
        hPose(HP_DRINK), H.hold = HI_NONE;
        if (pt == 20) hFace(HF_HAPPY, 1800), hEmote(HE_HEART, 1500);
        if (pt > 70) {
          if (hRnd(2)) hPh(2);
          else hIdle(1000);
        }
      }
      return;
    case A_LEAF:  // koşup yığına atlar
      if (H.ph == 0) {
        if (hBall.held == 1 && !t) ballDrop(-1, 0);
        if (hGo(SET_X - 62, 1.8f)) H.dir = 1, hPh(1);
      } else if (H.ph == 1) {
        if (H.ground) {
          hGo(SET_X, 2.3f);
          if (H.x > SET_X - 36) hJump(3.f), H.vx = 2.5f, hPh(2);
        }
      } else if (H.ph == 2) {
        if (hLvl() >= 5 && H.vy > -1 && H.pose == HP_JUMP) hPose(HP_FLIP);
        if (H.x > SET_X) H.vx = 0;
        if (H.ground) {
          H.vx = 0;
          hSetPuff(16), s.jig = 8;
          if (s.lvl > 2) s.lvl -= 2;
          hFace(HF_HAPPY, 2600);
          hPh(3);
        }
      } else {
        hPose((pt / 30) & 1 ? HP_CHEER : HP_SIT);
        if (pt % 30 == 0) H.dir = -H.dir;
        if (pt % 30 == 0 && pt) hSetPuff(8);
        if (pt > 130) hIdle(1000);
      }
      return;
    case A_GARDEN:
      if (H.ph == 0) {
        if (hBall.held == 1 && !t) ballDrop(-1, 0);
        if (hGo(SET_X - 26, 1.1f)) H.dir = 1, hPh(1);
      } else if (H.ph == 1) {  // sular
        hPose(HP_HOLD), H.hold = HI_CAN;
        if (pt > 8 && pt < 70 && pt % 3 == 0) hSpark(H.x + 13, H.y - 9, hRf(0.5f, 1.4f), 0.1f, 10, 0, H_ICE);
        if (pt == 60 && s.lvl < 8) s.lvl++;
        if (pt > 80) hPh(2);
      } else {  // koklar
        hPose(HP_CROUCH), H.hold = HI_NONE;
        if (pt == 20) hFace(HF_HAPPY, 1500), hEmote(HE_HEART, 1400);
        if (pt > 70) hIdle(1000);
      }
      return;
  }
}
