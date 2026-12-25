#pragma once
// Kahramanın döngüsü: 33 ms'de bir adım, sonra yalnızca değişen yerlerin boyanması.

static bool hStripOn = false;  // bu karede şerit bütünüyle boyandı

static HRect hUnion(const HRect& a, const HRect& b) {
  if (!a.w) return b;
  if (!b.w) return a;
  HRect r;
  r.x = std::min(a.x, b.x), r.y = std::min(a.y, b.y);
  r.w = std::max(a.x + a.w, b.x + b.w) - r.x, r.h = std::max(a.y + a.h, b.y + b.h) - r.y;
  return r;
}
static void hPaintOut(const HRect& r) {  // şerit zaten boyandıysa yalnız dışında kalan
  if (!r.w) return;
  if (!hStripOn || r.y >= ST_FLOOR || r.y + r.h <= ST_Y) return heroPaint(r.x, r.y, r.w, r.h);
  if (r.y < ST_Y) heroPaint(r.x, r.y, r.w, ST_Y - r.y);
  if (r.y + r.h > ST_FLOOR) heroPaint(r.x, ST_FLOOR, r.w, r.y + r.h - ST_FLOOR);
}
static void hMoved(HRect& prev, const HRect& cur) {
  if (!prev.w && !cur.w) return;
  HRect u = hUnion(prev, cur);
  if (prev.w && cur.w && (u.w > prev.w + cur.w + 8 || u.h > SPR_H)) {
    hPaintOut(prev);
    hPaintOut(cur);
  } else hPaintOut(u);
  prev = cur;
}
static HRect hHeroRect() {
  HRect r = {0, 0, 0, 0};
  if (hWhere == HW_NONE || H.hidden) return r;
  int x = (int)H.x, y = (int)H.y;
  if (H.gust) r.x = x - 8, r.y = y - 11, r.w = 17, r.h = 15;
  else if (hWhere == HW_GAME) r.x = x - 24, r.y = y - 36, r.w = 49, r.h = 36;
  else r.x = x - 27, r.y = y - 41, r.w = 55, r.h = H.pose == HP_LEDGE ? 47 : 42;
  return r;
}
static HRect hBallRect() {
  HRect r = {0, 0, 0, 0};
  if (hBall.held == 1 || hWhere == HW_NONE || hWhere == HW_GAME) return r;
  int x, y, b;
  ballAt(x, y, b);
  b++;
  r.x = x - b, r.y = y - b, r.w = 2 * b + 1, r.h = 2 * b + 1;
  return r;
}

// Şerit her karede boyanmalı mı (kar, eşya, ev, süs)
static bool hStripBusy1() {
  if (hWhere != HW_HOME) return false;
  if (hFall != FL_NONE || hDay != HD_DAY || hXmas) return true;
  for (int i = 0; i < HPROP_N; i++)
    if (hProp[i].kind) return true;
  const HeroSet& s = hSet;
  return s.kind && (s.kind == SE_FIRE || s.kind == SE_FLOWERS || s.leave || s.jig || s.grow < SET_GROW || s.a || s.w);
}
static bool hStripBusy() {  // durduktan sonra bir kare daha: son hali kalsın
  static bool was = false;
  bool b = hStripBusy1() || hStripPoke, r = b || was;
  if (hStripPoke) hStripPoke--;
  was = b;
  return r && hWhere == HW_HOME;
}

static void heroFrame() {
  hStripOn = hStripBusy();
  if (hStripOn) heroPaint(0, ST_Y, SCR_W, ST_H);
  hMoved(hPrevHero, hHeroRect());
  hMoved(hPrevBall, hBallRect());
  HRect s = {0, 0, 0, 0};
  if (hShot.t) {
    int r = 3 + hShot.t;
    s.x = (int)hShot.x - r, s.y = (int)hShot.y - r, s.w = s.h = 2 * r + 1;
  }
  hMoved(hPrevShot, s);
  for (int i = 0; i < HBIT_N; i++) {  // parçacıklar: eski ve yeni yerleri
    HeroBit& b = hBit[i];
    if (!b.life && b.lx < 0) continue;
    int x0 = b.lx, y0 = b.ly, x = b.life ? (int)b.x : x0, y = b.life ? (int)b.y : y0;
    HRect r;
    r.x = std::min(x0, x) - 1, r.y = std::min(y0, y) - 5, r.w = abs(x - x0) + 5, r.h = abs(y - y0) + 8;
    b.lx = b.life ? x : -1, b.ly = y;
    hPaintOut(r);
  }
}

// Uyku "z"leri evin üstünden süzülür
static void heroZ() {
  if (H.act != A_SLEEP || hT % 34) return;
  hSpark(HOUSE_X - 6, ST_FLOOR - 20, 0.12f, -0.28f, 26, 4, H_GREY);
}

static void heroStep() {
  hT++, H.poseT++;
  uint32_t ms = millis();
  if (H.faceUntil && (int32_t)(ms - H.faceUntil) > 0) H.face = HF_OPEN, H.faceUntil = 0;
  if (H.face == HF_OPEN && hT % 91 < 3) H.face = HF_BLINK;
  else if (H.face == HF_BLINK && !H.faceUntil && hT % 91 >= 3) H.face = HF_OPEN;
  if (H.emote && (int32_t)(ms - H.emoteUntil) > 0) H.emote = HE_NONE;
  if (hSay_.on && (int32_t)(ms - hSay_.until) > 0) sayEnd();
  hClock();
  if (hWhere == HW_HOME) {
    // saatin gerektirdikleri
    if (hDay == HD_BUILD && !hBusy() && H.act != A_KNOCK && !H.gust && hAt == HW_HOME) {
      if (H.y != ST_FLOOR) {
        if (H.act != A_COME) hAct(A_COME);
      } else hAct(A_BUILD);
    } else if (hDay == HD_NIGHT && !hBusy() && !H.gust && H.act != A_KNOCK && H.act != A_COME && !swRunning) {
      hAct(H.y == ST_FLOOR ? A_ENTER : A_COME);
    } else if (hDay == HD_PARTY && H.act != A_PARTY) {
      bool now = hNow.tm_mon == 0 ? hNow.tm_min < 3 : hNow.tm_hour == 23 && hNow.tm_min == 59 && hNow.tm_sec > 35;  // geri sayım, kutlama
      if (H.act == A_SLEEP) H.hidden = false, hAct(A_PARTY);
      else if (H.y != ST_FLOOR) {
        if (now && !hBusy() && !H.gust && H.act != A_COME) hAct(A_COME);
      } else if (H.act == A_IDLE || (now && !hBusy() && !H.gust && H.act != A_KNOCK && H.act != A_COME)) propsLeave(), hAct(A_PARTY);
    }
    // haberler
    static uint8_t lastUnread = 0;
    if (noticeUnread > lastUnread && H.act == A_IDLE && H.y == ST_FLOOR && !swRunning) hAct(A_MAIL), lastUnread = noticeUnread;
    if (noticeUnread < lastUnread) lastUnread = noticeUnread;
    if (hlLevelUp && !hBusy() && H.y == ST_FLOOR && !H.gust && H.act != A_KNOCK) {
      heroLvlRefresh();
      String w;
      for (int i = 0; i < HWIND_N; i++)
        if (HWINDS[i].lvl == hlLevelUp) w = String("Yeni: ") + HWINDS[i].move;
      hlLevelUp = 0;
      propsLeave();
      hAct(A_LEVEL);
      say(w.length() ? w : "Seviye " + String(hLvl()) + "!", 4200);
    }
    if (!H.gust) hSenseTick();
    if (swRunning && !pomoBreak && H.act < A_CHOICE_N && H.act != A_ROAM && !H.gust && H.ground && H.y == ST_FLOOR && hDay != HD_NIGHT) {
      propsLeave();
      if (hBall.held == 1) ballDrop(0.8f, 0);
      H.hold = HI_NONE;
      hAct(A_STUDY);
    }
    if (H.act < A_CHOICE_N && H.act != A_ROAM && !H.gust && hIdleMs() > HERO_TOUR_MS && occBits && hDay == HD_DAY && hDay != HD_PARTY && !swRunning && !lockActive &&
        (hMin < 0 || hMin < HB0 - 8) && H.y == ST_FLOOR && H.ground && hSec() - hAutoAt > 240 + 60) {
      propsLeave();
      sayEnd();
      H.hold = hBall.held == 1 ? HI_BALL : HI_NONE;
      hAct(A_TOUR);
    }
  }
  if (hWhere != HW_GAME) {
    uint8_t was = H.act, ph = H.ph;
    actTick();
    if (H.act == was) {
      H.actT++;
      if (H.ph == ph) H.phT++;  // yeni evre 0'dan başlar
    }
    heroZ();
  } else {
    heroGameTick();
    H.actT++, H.phT++;
  }
  if (hBlockedX && (H.act == A_KNOCK || H.act == A_FALLING)) H.vx = 0;
  heldTick();
  if (!H.gust && !H.hidden && H.act != A_DANGLE && !(H.act == A_SLED && H.ph == 2) && !(H.act == A_SWINGS && H.ph == 2) && !hClimbing() && hWhere != HW_GAME) {
    hPhys();
    if (H.ground && !hFits(H.x, H.y, H.tuck) && H.act != A_COME) {  // yazı ya da kutu üstüne geldi (saat değişti, balon açıldı)
      float x, y;
      if (hFits(H.x, H.y - 4, H.tuck)) H.y -= 2;
      else if (hPickSpot(x, y, 0, hWhere == HW_HOME)) H.x = x, H.y = y, H.vy = 0, H.ground = true, hTail.ok = false, hPuff(x, y - 8, 6, H_GREY);
    }
    footprints();
    hHitTest();
  } else if (H.act == A_SWINGS) hHitTest();  // salıncaktayken de top değer
  if (hWhere != HW_GAME) hBallPhys();
  if (hBall.fly && ++hBall.fly > 26) {
    hBall.fly = 0, hBall.x = hBall.tx, hBall.y = hBall.ty, hBall.vx = 0, hBall.vy = 0.4f, hBallUser = false;
    hBall.restAt = hT;
    bUnstick();
  }
  if (hBallUser && !hBall.vx && !hBall.vy && hT - hBall.restAt > 10) hBallUser = false;
  propsTick();
  if (hWhere == HW_HOME) flakesTick(), hSetTick();
  bitsTick();
  hTailTick();
  shotTick();
  // elinden giden top yere değmeden kaybolmasın
  if (hWhere == HW_HOME && hAt == HW_HOME && !hBall.held && !hBall.fly && hBall.y < ST_Y && H.act == A_IDLE && !hBall.vx && !hBall.vy && hT - hBall.restAt > 200 && !hBusy())
    hAct(A_FETCH), hPh(3);
}

// Bütün sahne (ekran baştan çizildikten sonra)
static void heroPaintAll() {
  if (!sprOk || hWhere == HW_NONE) return;
  if (hWhere == HW_HOME) {
    hSay_.on = false;
    heroPaint(0, ST_Y, SCR_W, ST_H);
  }
  hStripOn = hWhere == HW_HOME;
  hPrevHero = hHeroRect(), hPrevBall = hBallRect();
  hPaintOut(hPrevHero);
  hPaintOut(hPrevBall);
}

static void heroInit() {
  static bool done = false;
  if (done) return;
  done = true;
  occInit();
  heroLvlRefresh();
  hPomoLoad();
  memset(&H, 0, sizeof H);
  for (int i = 0; i < HBIT_N; i++) hBit[i].life = 0, hBit[i].lx = -1;
  for (int i = 0; i < SCR_W / 4; i++) hSnowH[i] = 14 + hHash(i / 3, 1) % 22;
  hBall.x = 200, hBall.y = ST_FLOOR - BALL_R - 1;
  heroPlaceStrip(120);
  H.dir = 1;
  hClock();
  if (hDay == HD_NIGHT || hDay == HD_MELT) H.hidden = true, hAct(A_SLEEP);
  else {
    bool met;
    {
      Lock l;
      heroLifeLoad();
      met = hl.met;
      if (!met) hl.met = true, heroLifeSave();
    }
    if (!met) hAct(A_GREET);
    else hIdle(2500);
  }
}

// Ekran değişti (os/home.h): kahraman yalnızca yaşadığı ekranda ve oyunlarda görünür
static void heroShow(uint8_t screen) {
  heroInit();
  hGrab = 0;
#ifndef DX_MUSIC
  wifiWatchOn = false;
#endif
  hSplat.on = false, hShot.t = 0, hSay_.on = false;
  hPrevHero.w = hPrevBall.w = hPrevShot.w = 0;
  hPX0 = hPY0 = 0, hPX1 = SCR_W, hPY1 = SCR_H, hgBg = C_BG;
  for (int i = 0; i < HBIT_N; i++) hBit[i].life = 0, hBit[i].lx = -1;
  if (hWhere == HW_GAME || H.act == A_GAME) heroPlaceStrip(H.goal > 20 && H.goal < 300 ? H.goal : 60), H.hold = hBall.held == 1 ? HI_BALL : HI_NONE, hIdle(1500);
  if (hBall.held == 2) hBall.held = 0;
  occOn = screen == HW_HOME || screen == HW_LAUNCHER || screen == HW_GAME;
  if (screen == HW_HOME) {
    if (hAt == HW_LAUNCHER) {  // başlatıcıdan döndü: sağdan girer
      hAt = HW_HOME, hAuto = false, hAutoAt = hSec();
      heroPlaceStrip(306);
      hAct(A_ARRIVE), H.goal = 170 + hRnd(80);
      H.hold = hBall.held == 1 ? HI_BALL : HI_NONE;
    } else if (H.gust || H.y != ST_FLOOR || !H.ground) {
      heroPlaceStrip(constrain(H.x, 24.f, 296.f));
      if (!hBusy()) hIdle(1000);
    }
    if (H.act == A_SLED) H.y = ST_FLOOR, propsLeave(), hIdle(500);
    if (!hBall.held && !hBall.fly && (hBall.y < ST_Y || hBall.y > ST_FLOOR)) hBall.x = constrain(hBall.x, 12.f, 308.f), hBall.y = ST_FLOOR - BALL_R - 1, hBall.vx = hBall.vy = 0;
    if (hBall.fly) hBall.fly = 0, hBall.x = constrain(hBall.tx, 12.f, 308.f), hBall.y = ST_FLOOR - BALL_R - 1;
    hWhere = HW_HOME;
  } else if (screen == HW_LAUNCHER) {
    hWhere = hAt == HW_LAUNCHER ? HW_LAUNCHER : HW_NONE;
  } else {
    if (hAt == HW_LAUNCHER) hAt = HW_HOME, hAuto = false, heroPlaceStrip(200), hIdle(1000);  // başka bir uygulama açıldı
    hWhere = screen == HW_GAME ? HW_GAME : HW_NONE;
  }
}
// Başlatıcıya yerleşir (ekran çizildikten sonra)
static void heroArrive() {
  hAt = hWhere = HW_LAUNCHER;
  hAutoAt = hSec();
  float x, y;
  H.gust = H.hidden = false;
  if (hPickSpot(x, y, 0, false)) H.x = x, H.y = y;
  else H.x = 160, H.y = SCR_H;
  H.vx = H.vy = 0, H.ground = true, H.tuck = false, hTail.ok = false;
  H.jumps = 0;
  if (hBall.held != 1) ballToHand();
  H.hold = HI_BALL;
  hAct(A_LN), hPh(4), H.goal = 80;
  hPuff(H.x, H.y - 8, 8, H_GREY);
}

// Kabuk döngüsünden (ana ekran, başlatıcı, oyunlar)
static void heroTick() {
  static uint32_t last = 0;
#ifndef DX_MUSIC
  wifiWatchOn = sprOk && !scrOff && hWhere == HW_HOME && !nbGet().armed;  // nöbetçi dinlerken kanal değiştirilmez
#endif
  if (!sprOk || scrOff) return;
  heroInit();
  uint32_t ms = millis();
  hLuxTick(ms);
  if (hWhere == HW_NONE) {
    if (shScreen == SH_LAUNCHER && !lockActive && hDay == HD_DAY && occBits && hIdleMs() > HERO_TOUR_MS && !swRunning) {  // başlatıcı açık kaldı: yanına gelir
      hAuto = true;
      heroArrive();
    }
    if (ms - last > 1000) last = ms, hClock();
    return;
  }
  if (hWhere == HW_GAME && hgFixed && hgX1 <= hgX0) return;  // oyunun bu ekranında yeri yok
  uint32_t every = H.act == A_SLEEP && !hSay_.on ? 66 : 33;
  if (ms - last < every) return;
  last = ms - last > 200 ? ms : last + every;
  heroStep();
  heroFrame();
  uint8_t w = hWant;
  hWant = 0;
  if (w == 1) {
    hAuto = true;
    hAt = HW_LAUNCHER;
    launcherEnter(1);
    heroArrive();
  } else if (w == 2) {
    homeEnter(-1);
  } else if (w == 3) {
    int p = hLnPage() + 1;
    lnGoPage(p >= lnPages() ? 0 : p);
    float x, y;
    if (hPickSpot(x, y, 0, false)) H.x = x, H.y = y, H.ground = true, hTail.ok = false;
    hAct(A_LN), hPh(4), H.goal = 60;
  }
}
// Oyun yerini baştan çizdiyse (skor, durum satırı) kahraman bir kare bile kaybolmasın
static void heroRefresh() {
  if (hWhere == HW_GAME && sprOk && !H.hidden) hPaintOut(hHeroRect());
}
