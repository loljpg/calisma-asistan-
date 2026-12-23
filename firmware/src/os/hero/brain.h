#pragma once
// Kahramanın davranışları. Ne yapacağını kendi seçer (seçenek yoktur): saat, mevsim, hava, ders, bildirim,
// seviye ve dokunuşlar kararını etkiler; her davranışın bir dinlenme süresi vardır, art arda aynısını yapmaz.
//   09:15–21:55  gezer, oynar, parkur kurar; 5 dakika dokunulmazsa topunu alıp Uygulamalar'a geçer
//   21:55–22:00  evini yapar (kışın iglo, öbür mevsimlerde çadır), 22:00'de girip uyur
//   09:10–09:15  ev erir (çadır toplanır), 09:15'te uyanır

enum HeroActId : uint8_t {
  A_IDLE, A_WALK, A_PARK, A_KICK, A_TRICK, A_SNOWMAN, A_SHOOT, A_TASTE, A_ANGEL, A_SLED, A_SIT, A_WHEEL, A_TEA, A_STARS, A_MAP,
  A_JUGGLE, A_SWIRL, A_ROAM, A_DANCE, A_UMBR, A_GLIDE, A_GROOVE,  // kendi seçtikleri
  A_CHOICE_N,
  A_STUDY = A_CHOICE_N, A_MAIL, A_HAPPY, A_TICKLE, A_ANGRY, A_KNOCK, A_FETCH, A_THROWB, A_DANGLE, A_FALLING, A_BUILD, A_ENTER, A_SLEEP,
  A_PEEK, A_WAKE, A_PARTY, A_LEVEL, A_GREET, A_COME, A_TOUR, A_ARRIVE, A_LN, A_GAME, A_N
};

static uint8_t hAt = HW_HOME;     // yaşadığı ekran (ana ekran ya da başlatıcı)
static bool hAuto = false;        // başlatıcıya kendi geçti (kullanıcı açmadı)
static uint32_t hAutoAt = 0;      // başlatıcıya geçtiği an
static uint32_t hLastAct[A_CHOICE_N];  // en son ne zaman (saniye)
static int hMin = -1;             // günün dakikası (-1: saat yok)
static bool hBallUser = false;    // topu parmak attı
static uint8_t hRally = 0;        // süren paslaşma
static uint32_t hRallyAt = 0, hCatchCool = 0;
static int hTouchX = 160;         // en son dokunulan yer
static uint8_t hTaps = 0;         // art arda dokunuş
static uint32_t hTapAt = 0;
static bool hNightDone = false;   // yılbaşı gecesi kutlandı
static const uint32_t HERO_TOUR_MS = 300000UL;  // 5 dakika dokunulmazsa

static void homeDraw(bool full);
static void heroShow(uint8_t screen);  // loop.h
static void heroGameTick();             // games.h
static void homeEnter(int dir);
static void launcherEnter(int dir);
static void lnGoPage(int p);
static int lnPages();
static int hLnPage();

static bool hSnowOn() { return hSeason == HS_WINTER; }
static uint32_t hSec() { return hT / 30; }
static uint32_t hIdleMs() { return millis() - lastInteract; }

// ============================================================================
// Eşyalar, kar, parçacıklar
// ============================================================================
static HeroProp* propAdd(uint8_t kind, int x, uint32_t lifeMs) {
  for (int i = 0; i < HPROP_N; i++)
    if (!hProp[i].kind) {
      HeroProp& p = hProp[i];
      memset(&p, 0, sizeof p);
      p.kind = kind, p.x = x, p.y = ST_FLOOR, p.until = millis() + lifeMs;
      return &p;
    }
  return nullptr;
}
static HeroProp* propFind(uint8_t kind) {
  for (int i = 0; i < HPROP_N; i++)
    if (hProp[i].kind == kind && !hProp[i].leave) return &hProp[i];
  return nullptr;
}
static void propsLeave(bool all = false) {  // parkur bitti: engeller batar
  for (int i = 0; i < HPROP_N; i++)
    if (hProp[i].kind && (all || (hProp[i].kind != PK_SNOWMAN && hProp[i].kind != PK_ANGEL))) hProp[i].leave = true;
}
static void propsTick() {
  for (int i = 0; i < HPROP_N; i++) {
    HeroProp& p = hProp[i];
    if (!p.kind) continue;
    if ((int32_t)(millis() - p.until) > 0) p.leave = true;
    if (p.leave) {
      if (hT % 2 == 0 && (p.grow ? --p.grow : 0) == 0) p.kind = PK_NONE;
    } else if (p.grow < 8) p.grow++;
    if (p.kind == PK_STAR && !p.got && !H.hidden && fabsf(H.x - p.x) < 9 && H.y - 24 < p.y - 10) {
      p.got = true, p.leave = true;
      for (int k = 0; k < 5; k++) hSpark(p.x, p.y - 14, hRf(-1.5f, 1.5f), hRf(-2, 0), 12, 1, H_WARM);
    }
  }
}

static void flakeNew(HeroFlake& f, bool any) {
  f.x = hRnd(SCR_W) * 16, f.y = (ST_Y + (any ? (int)hRnd(ST_H) : 0)) * 16;
  f.ph = hRnd(256), f.sz = hRnd(3) == 0 ? 2 : 1;
  f.sp = hFall == FL_RAIN ? 60 + hRnd(30) : hFall == FL_SNOW ? 6 + f.sz * 4 + hRnd(6) : 7 + hRnd(6);
}
static void flakesSet() {  // mevsim ve gerçek hava
  uint8_t k = FL_NONE;
  int n = 0;
  if (hSnowOn()) k = FL_SNOW, n = hRainy == 3 ? HFLAKE_N : 30;
  else if (hRainy == 1 || hRainy == 2) k = FL_RAIN, n = hRainy == 2 ? 34 : 22;
  else if (hRainy == 3) k = FL_SNOW, n = 34;
  else if (hSeason == HS_AUTUMN) k = FL_LEAF, n = 6;
  else if (hSeason == HS_SPRING) k = FL_PETAL, n = 6;
  if (k == hFall && n == hFlakeN) return;
  hFall = k, hFlakeN = n;
  for (int i = 0; i < n; i++) flakeNew(hFlake[i], true);
}
static float hBlow = 0;  // rüzgâr gülünün savurduğu kar
static void flakesTick() {
  hBlow *= 0.96f;
  float w = hWind * (hFall == FL_RAIN ? 6 : 9) + hBlow * 16;
  for (int i = 0; i < hFlakeN; i++) {
    HeroFlake& f = hFlake[i];
    f.ph += 5;
    f.y += f.sp;
    f.x += (int)(w + (hFall == FL_RAIN ? 0 : sinf(f.ph * 0.0245f) * (hFall == FL_SNOW ? 5 : 12)));
    if (f.x < 0) f.x += SCR_W * 16;
    if (f.x >= SCR_W * 16) f.x -= SCR_W * 16;
    if ((f.y >> 4) >= ST_FLOOR - 1) {
      if (hFall == FL_SNOW && hSnowOn()) {  // yerde birikir (en çok ~3 piksel)
        int c = (f.x >> 4) / 4;
        if (c >= 0 && c < SCR_W / 4 && hSnowH[c] < 40 + hHash(c, 5) % 14) hSnowH[c]++;
      }
      flakeNew(f, false);
    }
  }
}
static void bitsTick() {
  for (int i = 0; i < HBIT_N; i++) {
    HeroBit& b = hBit[i];
    if (!b.life) continue;
    b.x += b.vx, b.y += b.vy;
    b.vy += b.kind == 3 ? -0.01f : 0.09f;
    b.life--;
  }
}
static void footprints() {  // karda iz
  if (!hSnowOn() || !H.ground || (int)H.y != ST_FLOOR || !H.vx) return;
  int c = (int)H.x / 4;
  for (int i = c - 1; i <= c + 1; i++)
    if (i >= 0 && i < SCR_W / 4 && hSnowH[i] > 17) hSnowH[i] -= 2;
}

// --- Konuşma balonu ---
static void sayEnd() {
  if (!hSay_.on) return;
  hSay_.on = false;
  if (occBits) fillBg(hSay_.x, hSay_.y, hSay_.w, hSay_.h);
}
static bool say(const String& s, int ms = 3500) {
  if (!occBits || hWhere != HW_HOME) return false;
  sayEnd();
  int w = (textW(s, F_XS) + 14) & ~1, h = 18;
  int y = ((int)H.y - 34) & ~1;
  if (y < ST_Y && H.y == ST_FLOOR) y = ST_Y;
  for (int side = 0; side < 2; side++) {
    int d = side ? -H.dir : H.dir;
    int x = (d > 0 ? (int)H.x + 14 : (int)H.x - 14 - w) & ~1;
    if (x < 2 || x + w > SCR_W - 2 || !hFree(x, y, w, h)) continue;
    if (hBall.x > x - 6 && hBall.x < x + w + 6 && hBall.y < y + h + 6 && !hBall.held) hBall.y = std::max<float>(hBall.y, y + h + BALL_R + 1);
    panel(x, y, w, h, C_SURF, C_LINE);
    text(s, x + w / 2, y + h / 2 + 1, F_XS, C_TEXT, C_SURF, MC_DATUM);
    hSay_.on = true, hSay_.x = x, hSay_.y = y, hSay_.w = w, hSay_.h = h, hSay_.until = millis() + ms;
    return true;
  }
  return false;
}

// --- Ekrana kar topu ---
static void unsplat() {  // camı siler: ekranın o parçası yeniden çizilir
  if (!hSplat.on) return;
  hSplat.on = false;
  if (shScreen != SH_HOME) return;
  int x = std::max(0, hSplat.x - SPL_R - 2), y = std::max(0, hSplat.y - SPL_R - 2);
  int w = std::min(SCR_W - x, 2 * SPL_R + 6), h = std::min(SCR_H - y, 2 * SPL_R + 34);
  tft.setViewport(x, y, w, h, false);
  tilePlaceholder = true;  // resim kutucuğu yeniden çözülmez (kar topu ona değmez)
  homeDraw(true);
  tilePlaceholder = false;
  tft.resetViewport();
}
static void splatAt(int x, int y) {
  hSplat.on = true, hSplat.x = x, hSplat.y = y, hSplat.seed = hRnd(200), hSplat.drip = 0, hSplat.at = millis();
  splatShape(splatTft);
}
static void shotTick() {
  if (hShot.t) {
    hShot.t++;
    hShot.x += (hShot.tx - hShot.x) * 0.22f, hShot.y += (hShot.ty - hShot.y) * 0.22f;
    if (hShot.t >= 11) {
      hShot.t = 0;
      splatAt((int)hShot.tx, (int)hShot.ty);
    }
  }
  if (!hSplat.on) return;
  uint32_t age = millis() - hSplat.at;
  if (age > 700 && age < 2600 && hT % 5 == 0 && hSplat.drip < 13) {
    hSplat.drip++;
    splatShape(splatTft);
  }
  if (age > 3200) unsplat();
}

// ============================================================================
// Gün düzeni
// ============================================================================
static const int HB0 = 21 * 60 + 55, HB1 = 22 * 60, HM0 = 9 * 60 + 10, HM1 = 9 * 60 + 15;
// Günün hangi parçası: yalnız saatten hesaplanır (kart ne zaman açılırsa açılsın doğru yerden sürer)
static uint8_t heroDayPart(const struct tm& t, float& p) {
  int s = t.tm_hour * 3600 + t.tm_min * 60 + t.tm_sec, m = s / 60;
  p = 0;
  if (t.tm_mon == 11 && t.tm_mday == 31 && m >= HB1) return HD_PARTY;                 // yılbaşı gecesi uyumaz
  if (t.tm_mon == 0 && t.tm_mday == 1 && m < 10) return HD_PARTY;                     // 00:10'a kadar kutlar
  if (m >= HB1 || m < HM0) return HD_NIGHT;
  if (m >= HB0) {
    p = (s - HB0 * 60) / (float)((HB1 - HB0) * 60);
    return HD_BUILD;
  }
  if (m < HM1) {
    p = (s - HM0 * 60) / (float)((HM1 - HM0) * 60);
    return HD_MELT;
  }
  return HD_DAY;
}
static uint8_t heroSeasonOf(int mon) { return mon == 11 || mon < 2 ? HS_WINTER : mon < 5 ? HS_SPRING : mon < 8 ? HS_SUMMER : HS_AUTUMN; }
static bool heroXmasOf(int mon, int day) { return (mon == 11 && day >= 15) || (mon == 0 && day <= 7); }

static struct tm hNow;
static bool hNowOk = false;
static void hClock() {  // saniyede bir
  static uint32_t at = 0;
  if (at && millis() - at < 1000) return;
  at = millis() | 1;
  hNowOk = localNow(hNow);
  if (hNowOk) {
    hMin = hNow.tm_hour * 60 + hNow.tm_min;
    hDay = heroDayPart(hNow, hDayP);
    hSeason = heroSeasonOf(hNow.tm_mon);
    hXmas = heroXmasOf(hNow.tm_mon, hNow.tm_mday);
  } else {
    hMin = -1, hDay = HD_DAY, hDayP = 0;
  }
  Weather w;
  {
    Lock l;
    w = weather;
  }
  hRainy = 0, hSunny = false;
  float ws = 6;
  if (w.valid) {
    int c = w.code;
    hRainy = (c >= 71 && c <= 77) || c == 85 || c == 86 ? 3 : c >= 95 ? 2 : c >= 51 ? 1 : 0;
    hSunny = c <= 1 && w.isDay;
    ws = w.wind;
  }
  float amp = std::min(1.f, 0.12f + ws / 45.f);
  float dir = hNowOk && (hNow.tm_hour * 7 + hNow.tm_mday) % 2 ? -1.f : 1.f;  // yönü saatte bir değişebilir
  hWind += (dir * amp - hWind) * 0.25f;
  flakesSet();
  // kıyafet: açılmış rüzgârlardan günün rüzgârı
  int n = std::max(1, heroWindFor(hLvl()));
  H.wind = hNowOk ? (uint8_t)((hNow.tm_yday + n - 1) % n) : (uint8_t)(n - 1);
}

// ============================================================================
// Kararlar
// ============================================================================
struct HeroChoice {
  uint8_t act, w, rest, lvl;  // ağırlık, dinlenme (×10 sn), en az seviye
};
static const HeroChoice HCH[] = {
    {A_WALK, 14, 0, 1},    {A_PARK, 26, 4, 1},   {A_KICK, 18, 1, 1},  {A_TRICK, 12, 3, 1},  {A_SNOWMAN, 8, 60, 1}, {A_SHOOT, 7, 30, 1},
    {A_TASTE, 7, 12, 1},   {A_ANGEL, 5, 30, 1},  {A_SLED, 8, 24, 1},  {A_SIT, 7, 9, 1},     {A_WHEEL, 7, 15, 1},   {A_TEA, 5, 60, 1},
    {A_STARS, 10, 30, 1},  {A_MAP, 4, 40, 1},    {A_JUGGLE, 10, 12, 8}, {A_SWIRL, 8, 20, 10}, {A_ROAM, 26, 2, 1},  {A_DANCE, 5, 20, 1},
    {A_UMBR, 12, 20, 1},   {A_GLIDE, 10, 12, 4},   {A_GROOVE, 170, 1, 1},
};
static bool hAllowed(uint8_t a) {
  bool hasHouse = hDay != HD_DAY;
  switch (a) {
    case A_PARK:
    case A_SLED: return !hasHouse && !propFind(PK_SNOWMAN);
    case A_SNOWMAN: return hSnowOn() && !hasHouse && !propFind(PK_SNOWMAN);
    case A_SHOOT:
    case A_TASTE:
    case A_ANGEL: return hSnowOn();
    case A_TEA: return hMin < 0 || hMin < 11 * 60 || (hMin > 16 * 60 && hMin < 18 * 60);
    case A_STARS: return hMin >= 19 * 60 && !hRainy;
    case A_ROAM: return occBits != nullptr;
    case A_UMBR: return hRainy == 1 || hRainy == 2;
    case A_GROOVE: return hMus.on;
    case A_KICK:
    case A_JUGGLE: return !hBall.held && (int)hBall.y > ST_Y;
  }
  return true;
}
static uint8_t heroChoose() {
  if (swRunning && !pomoBreak) return A_STUDY;
  int total = 0;
  uint8_t pick = A_IDLE;
  for (const HeroChoice& c : HCH) {
    if (c.lvl > hLvl() || !hAllowed(c.act)) continue;
    if (hLastAct[c.act] && hSec() - hLastAct[c.act] < c.rest * 10u) continue;
    total += c.w;
    if ((int)hRnd(total) < c.w) pick = c.act;
  }
  if (pick < A_CHOICE_N) hLastAct[pick] = hSec() | 1;
  return pick;
}

// Topu şeritte değilse çağırır: rüzgâr gülüyle esinti yaratır, top uçup gelir
static bool hBallHere() { return hBall.held != 2 && !hBall.fly && fabsf(hBall.y - (H.y - 4)) < 12; }

static void ballToHand() { hBall.held = 1, hBall.vx = hBall.vy = 0, hBallUser = false, H.hold = HI_BALL; }
static void ballDrop(float vx, float vy) {
  if (hBall.held != 1) return;
  hBall.held = 0;
  if (H.hold == HI_BALL) H.hold = HI_NONE;
  hBall.x = H.x + H.dir * 9, hBall.y = H.y - 10, hBall.vx = vx, hBall.vy = vy;
  if (!bFree(hBall.x, hBall.y)) hBall.x = H.x, hBall.y = H.y - 8;
  hBall.restAt = hT;
}
static void hIdle(int ms) {
  hAct(A_IDLE);
  H.vx = 0, H.hold = hBall.held == 1 ? HI_BALL : HI_NONE;
  H.goal = ms / 33;
  hPose(hBall.held == 1 ? HP_HOLD : HP_STAND);
}
static void parkourBuild() {  // rastgele parkur: engeller zeminden çıkar
  static const uint8_t K[] = {PK_LOG, PK_ROCK, PK_ICE, PK_PLAT, PK_LOG, PK_BAR};
  int x = 62 + hRnd(20), prev = -1;
  while (x < 250) {
    int k = hRnd(hLvl() >= 3 ? 6 : 5);
    if (K[k] == prev) k = (k + 1) % 5;
    if (hXmas && x < TREE_X + 40) x = TREE_X + 42;
    HeroProp* p = propAdd(K[k], x, 40000);
    if (!p) break;
    if (hRnd(2) && K[k] != PK_BAR && K[k] != PK_ICE) {
      HeroProp* s = propAdd(PK_STAR, x, 40000);
      if (s) s->y -= propH(K[k]) + 2;
    }
    prev = K[k];
    x += 52 + hRnd(22);
  }
}
static HeroProp* propAhead(float x, int dir, float dist) {  // önündeki ilk engel
  HeroProp* best = nullptr;
  float bd = dist;
  for (int i = 0; i < HPROP_N; i++) {
    HeroProp& p = hProp[i];
    if (!p.kind || p.kind == PK_STAR || p.kind == PK_ANGEL || p.kind == PK_HEAP || p.leave) continue;
    float d = (p.x - x) * dir;
    if (d > -2 && d < bd) bd = d, best = &p;
  }
  return best;
}

static void heroPlaceStrip(float x) {
  H.x = x, H.y = ST_FLOOR, H.vx = H.vy = 0, H.ground = true, H.tuck = false, H.gust = false, H.hidden = false;
  hTail.ok = false;
}

// Ekran değiştirme davranıştan yapılmaz (boyama sırasında olmasın): istek bırakılır, döngü yapar
static uint8_t hWant = 0;  // 1 başlatıcıya, 2 ana ekrana, 3 sonraki sayfa

// Kutunun, yazının üstünde bir ileri bir geri yürür; kenardan düşmez
static void hPatrol() {
  if (!H.ground) return;
  if (!hSolid(H.x + H.dir * 7, H.y) || !hFits(H.x + H.dir * 3, H.y)) {
    H.dir = -H.dir;
    if (!hSolid(H.x + H.dir * 7, H.y) || !hFits(H.x + H.dir * 3, H.y)) {
      H.vx = 0;
      hPose(HP_STAND);
      return;
    }
  }
  H.vx = 0.6f * H.dir;
  hPose(HP_WALK);
}

// ============================================================================
// Davranışlar (her karede bir kez)
// ============================================================================
static void actTick() {
  const uint32_t t = H.actT, pt = H.phT;
  switch (H.act) {
    case A_IDLE:
      H.vx = 0;
      if (H.ground && H.pose != HP_STAND && H.pose != HP_HOLD && H.pose != HP_SIT) hPose(HP_STAND);
      if (t % 50 == 20) H.ex = (int)hRnd(3) - 1;
      if (t % 97 == 60) H.dir = -H.dir;
      if (!hBall.held && fabsf(hBall.vx) > 0.5f) H.dir = hBall.x > H.x ? 1 : -1, H.ex = 1;  // yuvarlanan topu izler
      if (t < H.goal) return;
      H.ex = 0;
      if (hAt == HW_LAUNCHER) return hAct(A_LN);
      if (H.y != ST_FLOOR) return hAct(A_COME);
      hAct(heroChoose());
      return;
    case A_WALK:
      if (!t) {
        H.goal = 26 + hRnd(SCR_W - 52);
        if (fabsf(H.goal - H.x) < 40) H.goal = H.x > 160 ? 40 + hRnd(60) : 220 + hRnd(60);
      }
      if (hGo(H.goal, 0.9f)) hIdle(1200 + hRnd(3000));
      return;

    // --- Parkur: engeller çıkar, koşup hepsini aşar ---
    case A_PARK:
      if (H.ph == 0) {  // başlangıç çizgisi
        if (!t) H.goal = H.x < 160 ? 20 : 300;
        if (hGo(H.goal, 1.6f)) {
          H.dir = H.x < 160 ? 1 : -1;
          parkourBuild();
          hPh(1);
        }
      } else if (H.ph == 1) {  // ısınma
        hPose(HP_STRETCH);
        if (pt > 34) hPh(2), H.goal = H.dir > 0 ? 298 : 22, H.jumps = 0;
      } else if (H.ph == 2) {
        HeroProp* p = propAhead(H.x, H.dir, 40);
        float d = p ? (p->x - H.x) * H.dir : 99;
        bool slide = p && p->kind == PK_BAR && d < 24;
        if (slide && H.ground) {
          H.vx = 2.4f * H.dir, H.tuck = true;
          hPose(HP_SLIDE);
          if (pt % 3 == 0) hSpark(H.x - H.dir * 8, H.y - 1, -H.dir * 0.6f, -0.6f, 8, 0, H_SNOW);
          if (p && d < 0) p->x -= 0;
        } else if (H.pose == HP_SLIDE && p && p->kind == PK_BAR && d < 24) {
        } else if (p && p->kind == PK_ICE && d < 20 && H.ground) {  // buzda kollar açık kayar
          H.vx = 2.7f * H.dir;
          hPose(HP_FALL);
        } else {
          H.tuck = false;
          float sp = 2.1f;
          if (H.ground) {
            if (hGo(H.goal, sp)) {
              propsLeave();
              hPh(3);
              return;
            }
            if (p && propH(p->kind) && d < 19 + propW(p->kind) / 4 && d > 4) {
              hJump(p->kind == PK_LOG ? 2.9f : 3.3f);
              H.jumps = 0;
            }
          } else {
            H.vx = sp * H.dir;
            if (hLvl() >= 5 && H.vy > -0.4f && H.vy < 0.6f && !H.jumps && hRnd(3) == 0) H.jumps = 1, hPose(HP_FLIP);  // takla
            else if (hLvl() >= 2 && H.vy > 1.2f && !H.jumps && hRnd(6) == 0) H.jumps = 1, H.vy = -2.4f, hPuff(H.x, H.y, 4, H_GREY), hPose(HP_JUMP);
          }
        }
        if (hLvl() >= 6 && H.ground && H.pose == HP_RUN && hRnd(80) == 0 && !p) hPh(4);
        if (pt > 600) propsLeave(), hIdle(500);
      } else if (H.ph == 4) {  // rüzgâr atılımı
        H.vx = 5.f * H.dir;
        hPose(HP_RUN);
        hSpark(H.x - H.dir * 10, H.y - 4 - hRnd(14), -H.dir * 0.8f, 0, 7, 0, HWINDS[H.wind].hatA);
        if (pt > 7 || H.x < 24 || H.x > 296 || propAhead(H.x, H.dir, 46)) hPh(2);
      } else {  // bitiş sevinci
        H.vx = 0;
        hPose(HP_CHEER), H.face = HF_HAPPY;
        if (!pt) hFace(HF_HAPPY, 1500), hEmote(HE_STAR, 1400);
        if (pt > 45) hIdle(1500 + hRnd(2500));
      }
      return;

    // --- Top ---
    case A_KICK:
      if (hBall.held || hBall.fly) return hIdle(800);
      if (H.ph == 0) {
        if (!hBallHere()) return hIdle(400);
        float side = hBall.x > H.x ? -11 : 11;
        if (hGo(hBall.x + side, 2.f) || t > 220) H.dir = hBall.x > H.x ? 1 : -1, hPh(1);
      } else if (H.ph == 1) {
        hPose(HP_THROW);
        if (pt == 3) {
          hBall.vx = H.dir * hRf(2.2f, 4.6f), hBall.vy = -hRf(0.4f, 2.6f);
          hBall.restAt = hT;
          if (++H.jumps > 2 + (t & 1)) hPh(2);
        }
        if (pt > 12) hPh(0);
      } else if (pt > 10) {
        H.jumps = 0;
        hIdle(900 + hRnd(2000));
      }
      return;
    case A_JUGGLE:  // top cambazlığı (8. seviye)
      if (H.ph == 0) {
        if (!hBallHere()) return hIdle(400);
        if (hGo(hBall.x - H.dir * 4, 2.f) || t > 200) hPh(1);
      } else {
        uint32_t k = pt % 22;
        hPose(k < 5 ? HP_CHEER : HP_LOOKUP);
        hBall.held = 0;
        hBall.x = H.x + H.dir * 6 * (((pt / 22) & 1) ? -1 : 1) * (k / 22.f - 0.5f) * 1.6f, hBall.y = H.y - 26 - sinf(k / 22.f * 3.1416f) * 6;
        hBall.vx = hBall.vy = 0, hBall.a += 0.3f, hBall.restAt = hT;
        if (hBall.y - BALL_R < ST_Y) hBall.y = ST_Y + BALL_R;
        if (pt > 200) hBall.vx = H.dir * 1.5f, hFace(HF_HAPPY, 1200), hIdle(1500);
      }
      return;
    case A_FETCH:  // topa gider, alır, bize atar
      if (hBall.held == 2 || hBall.fly) return hIdle(400);
      if (hBall.held == 1) return hAct(A_THROWB);
      if (H.ph == 0) {
        if (!hBallHere()) {
          if (hBall.vx || hBall.vy || hT - hBall.restAt < 20) {
            H.vx = 0;
            hPose(HP_STAND), H.dir = hBall.x > H.x ? 1 : -1;
            return;
          }
          return hPh(3);
        }
        if (hGo(hBall.x, 2.4f) || fabsf(hBall.x - H.x) < 8 || t > 400) hPh(1);
      } else if (H.ph == 1) {
        H.vx = 0;
        hPose(HP_CROUCH);
        if (pt > 8) {
          if (fabsf(hBall.x - H.x) < 16 && hBallHere()) ballToHand(), hAct(A_THROWB);
          else hPh(t > 500 ? 3 : 0);
        }
      } else if (H.ph == 3) {  // top uzakta: rüzgâr gülünü çevirir, top esintiyle gelir
        H.vx = 0;
        H.hold = HI_WHEEL, H.ga += 0.5f;
        hPose(HP_HOLD);
        if (pt > 24) {
          hPuff(hBall.x, hBall.y, 6, H_GREY);
          hBall.x = H.x + H.dir * 14, hBall.y = H.y - 14, hBall.vx = hBall.vy = 0;
          bUnstick();
          hPuff(hBall.x, hBall.y, 6, H_GREY);
          H.hold = HI_NONE;
          hBall.restAt = hT;
          hPh(0), H.actT = 60;
        }
      }
      return;
    case A_THROWB:  // bize atar: top ekrana doğru büyür
      H.vx = 0;
      if (hBall.held != 1) return hIdle(600);
      if (H.ph == 0) {
        hPose(HP_HOLD);
        if (!pt) hFace(HF_HAPPY, 900);
        if (pt > 16) hPh(1);
      } else {
        hPose(pt < 9 ? HP_WINDUP : HP_THROW);
        if (pt == 9) {
          hBall.held = 0, H.hold = HI_NONE;
          hBall.fly = 1, hBall.fx = H.x + H.dir * 8, hBall.fy = H.y - 14;
          hBall.tx = constrain((float)hTouchX, 30.f, 290.f), hBall.ty = H.y == ST_FLOOR ? 114 : H.y - 12;
          if (fabsf(hBall.tx - hBall.fx) > 120) hBall.tx = hBall.fx + (hBall.tx > hBall.fx ? 120 : -120);
          hCatchCool = hT + 40;
          if (hT - hRallyAt < 450) {
            if (hRally < 250) hRally++;
          } else hRally = 1;
          hRallyAt = hT;
          if (hRally >= 3) say(String("Pas ") + String((int)hRally), 1200);
          bool rec = false;
          {
            Lock l;
            heroLifeLoad();
            if (hRally > hl.rally) hl.rally = hRally, rec = hRally >= 5;
          }
          if (hRally % 3 == 0 && hl.rallyDay < 10) hl.rallyDay++, heroAddXp(1, "top");
          else if (rec) {
            Lock l;
            heroLifeSave();
          }
        }
        if (pt > 26) hIdle(1500);
      }
      return;

    case A_TRICK:  // hareketlerini dener
      if (H.ground && pt > 20) {
        if (++H.ph > 3) return hIdle(1500 + hRnd(2000));
        H.phT = 0, H.jumps = 0;
        H.vx = (H.ph & 1 ? 1.2f : 0.f) * (H.x > 160 ? -1 : 1), H.dir = H.vx < 0 ? -1 : H.vx > 0 ? 1 : H.dir;
        hJump(3.2f);
      } else if (!H.ground && !H.jumps && H.vy > -0.5f) {
        H.jumps = 1;
        if (hLvl() >= 5) hPose(HP_FLIP);
        else if (hLvl() >= 2) H.vy = -2.2f, hPuff(H.x, H.y, 4, H_GREY), hPose(HP_JUMP);
      }
      if (H.ground) {
        H.vx = 0;
        if (H.pose != HP_CROUCH) hPose(HP_CROUCH);
      }
      return;
    case A_GLIDE:  // rüzgâr gülüyle süzülür (4. seviye)
      if (!t) H.goal = H.x < 160 ? 1 : -1, H.dir = (int)H.goal;
      if (H.ph == 0) {
        hGo(H.x + H.dir * 30, 2.2f);
        if (pt > 10) hJump(3.8f), hPh(1);
      } else {
        if (!H.ground && H.vy > -0.6f && H.pose != HP_GLIDE) hPose(HP_GLIDE);
        H.ga += 0.8f;
        if (!H.ground) H.vx = H.dir * 1.5f;
        if (H.pose == HP_GLIDE && pt < 40) H.vy = std::min(H.vy, -0.05f);
        if (H.ground || pt > 200) hFace(HF_HAPPY, 900), hIdle(1600);
      }
      return;

    // --- Kar ---
    case A_SNOWMAN: {
      static int px;
      if (!t) {
        px = 90 + hRnd(120);
        if (abs(px - (int)H.x) < 24) px += px > 150 ? -50 : 50;
        H.jumps = 0;
      }
      HeroProp* p = propFind(PK_SNOWMAN);
      if (H.ph == 0) {
        if (hGo(px - 16, 1.4f)) {
          H.dir = 1;
          if (!p) p = propAdd(PK_SNOWMAN, px, 900000UL);
          if (!p) return hIdle(500);
          hPh(1);
        }
      } else if (H.ph == 1) {
        if (!p) return hIdle(900);  // yıkıldı
        hPose((pt / 40) & 1 ? HP_PUSH : HP_CROUCH);
        if (pt % 12 == 0) hSpark(H.x + 10, H.y - 2 - p->stage * 6, hRf(-0.8f, 0.8f), -1, 10, 0, H_SNOW);
        if (pt == 70) p->stage = 1;
        if (pt == 150) p->stage = 2;
        if (pt == 230) p->stage = 3, hPh(2);
      } else {
        hPose(HP_CHEER);
        if (!pt) hFace(HF_HAPPY, 1600), hEmote(HE_HEART, 1500);
        if (pt > 50) hIdle(1500);
      }
      return;
    }
    case A_SHOOT:  // kar topu yapıp ekrana atar
      H.vx = 0;
      if (H.ph == 0) {
        hPose(HP_CROUCH);
        if (pt % 6 == 0) hSpark(H.x + H.dir * 7, H.y - 3, hRf(-1, 1), -1, 9, 0, H_SNOW);
        if (pt > 34) H.hold = HI_SNOW, hPh(1);
      } else if (H.ph == 1) {
        hPose(HP_HOLD), H.ey = 0;
        if (!pt) hFace(HF_HAPPY, 1000);
        if (pt > 26) hPh(2);
      } else {
        hPose(pt < 10 ? HP_WINDUP : HP_THROW);
        if (pt == 10) {
          H.hold = HI_NONE;
          hShot.t = 1, hShot.x = H.x + H.dir * 8, hShot.y = H.y - 14;
          hShot.tx = 50 + hRnd(cfg.tile == 4 ? 110 : 220), hShot.ty = 80 + hRnd(60);
        }
        if (pt == 30) hFace(HF_HAPPY, 1800);
        if (pt > 30) hPose(HP_CLAP);
        if (pt > 80) hIdle(1500);
      }
      return;
    case A_TASTE:  // kar tanesi yakalar
      H.vx = 0;
      hPose(HP_LOOKUP);
      H.ey = -1;
      if (t == 60) hFace(HF_HAPPY, 1500), hEmote(HE_HEART, 1200);
      if (t > 110) H.ey = 0, hIdle(1200);
      return;
    case A_ANGEL:
      H.vx = 0;
      if (t < 110) {
        hPose(HP_ANGEL);
        if (!t) hFace(HF_HAPPY, 3600);
        if (t % 9 == 0) hPuff(H.x + hRf(-10, 10), H.y, 1, H_SNOW);
      } else if (H.ph == 0) {
        propAdd(PK_ANGEL, (int)H.x, 45000);
        hPose(HP_STAND), hPh(1);
      } else if (hGo(H.x < 160 ? 230 : 90, 1.0f) || pt > 40) hIdle(1000);
      return;
    case A_SLED: {
      if (H.ph == 0) {
        if (!t) H.goal = H.x < 160 ? 20 : 300;
        if (hGo(H.goal, 1.6f)) {
          H.dir = H.x < 160 ? 1 : -1;
          propAdd(PK_SLED, (int)H.x + H.dir * 4, 20000);
          hPh(1);
        }
      } else if (H.ph == 1) {
        hPose(HP_CROUCH);
        if (pt > 24) hPh(2), H.vx = 0;
      } else {
        HeroProp* p = propFind(PK_SLED);
        if (!p) return hIdle(1000);
        float v = pt < 20 ? pt * 0.16f : std::max(0.f, 3.2f - (pt - 20) * 0.022f);
        if ((H.dir > 0 && H.x > 292) || (H.dir < 0 && H.x < 28)) v = 0;
        H.x += v * H.dir;
        p->x = (int)H.x;
        hPose(HP_SIT);
        H.y = ST_FLOOR - 5, H.ground = true;
        if (pt == 1) hFace(HF_WOW, 2500);
        if (v > 1 && hT % 2) hSpark(H.x - H.dir * 12, ST_FLOOR - 2, -H.dir * hRf(0.4f, 1.4f), -hRf(0.4f, 1.4f), 9, 0, H_SNOW);
        if (v <= 0 && pt > 20) H.y = ST_FLOOR, p->leave = true, hFace(HF_HAPPY, 1200), hIdle(1400);
      }
      return;
    }
    case A_WHEEL:  // rüzgâr gülünü üfler, kar savrulur
      H.vx = 0;
      H.hold = HI_WHEEL;
      hPose(HP_HOLD);
      H.ga += t < 30 ? 0.05f : t < 130 ? 0.9f : 0.3f;
      if (t > 30 && t < 130) hBlow += (H.dir * 1.6f - hBlow) * 0.1f;
      if (t == 34) hFace(HF_HAPPY, 2600);
      if (t > 150) hIdle(900);
      return;
    case A_SWIRL:  // girdap (10. seviye)
      H.vx = 0;
      hPose(HP_CHEER);
      for (int i = 0; i < 2; i++) {
        float a = t * 0.5f + i * 3.14f, r = 5 + (t % 30) * 0.45f;
        hSpark(H.x + cosf(a) * r, H.y - (t % 30), cosf(a + 1.57f) * 0.6f, -0.3f, 8, 0, i ? H_WHITE : HWINDS[H.wind].hatA);
      }
      if (t % 4 == 0) H.dir = -H.dir;
      if (!hBall.held && fabsf(hBall.x - H.x) < 60 && hBallHere() && t < 80) hBall.vy = -1.6f, hBall.vx += (H.x - hBall.x) * 0.02f;
      if (t > 100) hFace(HF_HAPPY, 1200), hIdle(1500);
      return;

    // --- Sakin işler ---
    case A_SIT:
      H.vx = 0;
      hPose(HP_SIT);
      if (t % 70 == 30) H.ex = (int)hRnd(3) - 1;
      if (t > 240) H.ex = 0, hIdle(700);
      return;
    case A_TEA:
      H.vx = 0;
      H.hold = HI_TEA;
      hPose(HP_DRINK);
      if (t == 100 || t == 190) hFace(HF_HAPPY, 1200);
      if (t > 270) hIdle(900);
      return;
    case A_STARS:
      H.vx = 0;
      H.hold = HI_SCOPE;
      hPose(HP_SCOPE);
      if (t % 26 == 0) hSpark(20 + hRnd(280), ST_Y + 4 + hRnd(10), 0, -0.05f, 20, 1, H_WARM);
      if (t == 120) hEmote(HE_STAR, 1500), hFace(HF_WOW, 1500);
      if (t > 300) hIdle(900);
      return;
    case A_MAP:
      H.vx = 0;
      H.hold = HI_MAP;
      hPose(HP_HOLD);
      if (t == 60) hEmote(HE_ASK, 1200);
      if (t == 110) hEmote(HE_IDEA, 1000);
      if (t > 150) hIdle(300), hLastAct[A_ROAM] = 0;
      return;
    case A_DANCE:
      H.vx = 0;
      hPose(HP_DANCE);
      if (!t) hFace(HF_HAPPY, 4500);
      if (t % 24 == 0) hSpark(H.x + hRf(-12, 12), H.y - 26, hRf(-0.3f, 0.3f), -0.35f, 22, 3, C_ACC);
      if (t > 150) hIdle(1200);
      return;
    case A_GROOVE: {  // müziğin vuruşunda dans: sekiz vuruşta bir figür değişir
      if (!hMus.on) {
        if (H.ground) hIdle(900);
        return;
      }
      static uint32_t seen;
      static uint8_t fig;
      uint32_t bt = hBeatT(), b = bt >> 4;
      bool hit = b != seen;
      if (!t || (hit && b % 8 == 0)) {
        uint8_t f = hRnd(hLvl() >= 5 ? 8 : 7);
        fig = f == fig ? (f + 1) % 7 : f;
        if (!t) H.goal = 32 + hRnd(5) * 8;  // kaç vuruş
        if (hRnd(3) == 0) hFace(HF_HAPPY, 2500);
      }
      seen = b;
      if (H.ground || fig != 3) H.vx = 0;
      switch (fig) {
        case 1: hPose(HP_PUMP); break;
        case 2: hPose(HP_POINT); break;
        case 3:  // her vuruşta sıçrar
          if (H.ground) {
            if (hit) hJump(2.3f);
            else hPose(HP_CROUCH);
          }
          break;
        case 4:  // döne döne
          if (hit) H.dir = -H.dir;
          hPose(HP_STEP);
          break;
        case 5: hPose(HP_ROCK); break;
        case 6:  // geri geri kayar
          if (hit && b % 4 == 0 && (H.x < 60 || H.x > 260)) H.dir = H.x < 60 ? -1 : 1;
          H.vx = -0.7f * H.dir;
          hPose(HP_WALK);
          break;
        case 7:  // takla (5. seviye)
          if (H.ground && hit && b % 4 == 0) hJump(3.f), hPose(HP_FLIP);
          else if (H.ground) hPose(HP_PUMP);
          break;
        default: hPose(HP_STEP);
      }
      if (H.pose >= HP_STEP && H.pose <= HP_NOD) H.poseT = bt;
      if (hit && b % 2 == 0) hSpark(H.x + hRf(-14, 14), H.y - 24, hRf(-0.3f, 0.3f), -0.35f, 22, 3, b & 2 ? C_ACC : H_WARM);
      if (hit && ++H.jumps > H.goal && H.ground) H.jumps = 0, hIdle(700 + hRnd(1200));
      return;
    }
    case A_UMBR:
      H.hold = HI_UMBRELLA;
      if (!t) H.goal = H.x < 160 ? 280 : 40;
      if (hGo(H.goal, 0.7f)) hIdle(1500);
      else hPose(HP_WALK);
      if (t > 420) hIdle(1000);
      return;
    case A_STUDY:  // kronometre çalışıyor: o da sessizce kitabını okur
      H.vx = 0;
      if (swRunning && pomoBreak && hMus.on) return hAct(A_GROOVE);  // mola: ayağa kalkar
      if (!swRunning) {
        H.hold = HI_NONE;
        if (swElapsedMs() > 1500000UL) say("Harika çalıştın!"), hAct(A_LEVEL), H.ph = 2;
        else hIdle(800);
        return;
      }
      H.hold = HI_BOOK, H.face = t % 140 < 5 ? HF_BLINK : HF_GLASS, H.faceUntil = millis() + 500;
      if (hMus.on) {  // okurken ayağı ve başı ritimde
        hPose(HP_NOD), H.poseT = hBeatT();
        if (t % 210 == 100) hSpark(H.x + H.dir * 8, H.y - 26, H.dir * 0.2f, -0.3f, 22, 3, C_ACC);
      } else hPose(HP_READ);
      return;

    // --- Ana ekranın başka yerlerine geziler ---
    case A_ROAM:
      if (H.ph == 0) {
        float x, y;
        if (!hPickSpot(x, y, 60, false) || !hTrip(x, y)) return hIdle(400);
        hPh(1);
      } else if (H.ph == 1) {
        if (hTripTick()) hPh(2), H.goal = 150 + hRnd(200), H.jumps++;
      } else if (H.ph == 2) {
        H.vx = 0;
        if (H.ground) {
          uint32_t k = pt / 50 % 5;
          if (k == 0 || k == 3) hPatrol();
          else {
            hPose(k == 1 ? HP_WAVE : k == 2 ? HP_SIT : HP_LOOKUP);
            if (pt % 50 == 0 && k == 2) H.dir = -H.dir;
          }
        }
        if (pt > H.goal && H.ground) {
          float x, y;
          if (H.jumps < 4 && hRnd(4) && hPickSpot(x, y, 50, false) && hTrip(x, y)) return hPh(1);
          H.jumps = 0;
          hAct(A_COME);
        }
      }
      return;
    case A_COME:  // şeride döner
      if (H.y == ST_FLOOR && H.ground) return hIdle(800);
      if (H.ph == 0) {
        if (!H.ground && pt < 90) return;
        float x, y;
        if (!hPickSpot(x, y, 0, true) || !hTrip(x, y)) {
          heroPlaceStrip(40 + hRnd(240));
          hPuff(H.x, H.y - 8, 8, H_GREY);
          return hIdle(600);
        }
        hPh(1);
      } else if (hTripTick()) hIdle(900);
      return;

    // --- Haberler ---
    case A_MAIL:
      H.vx = 0;
      if (t < 40) {
        hPose(HP_CHEER);
        if (!t) hEmote(HE_BANG, 1300), hFace(HF_WOW, 1300);
      } else {
        H.hold = HI_MAIL;
        hPose(HP_WAVE);
        if (t == 44) say("Yeni haber var");
      }
      if (t > 420 || !noticeUnread) hIdle(800);
      return;
    case A_GREET:
      H.vx = 0;
      hPose(HP_WAVE);
      if (t == 10) say(hl.name.length() ? "Merhaba! Ben " + hl.name : String("Merhaba!"), 4200), hFace(HF_HAPPY, 4000);
      if (t == 150) say("Topu bana atsana", 4200);
      if (t > 290) hIdle(600);
      return;
    case A_LEVEL:  // yeni seviye ya da biten çalışma
      H.vx = 0;
      if (H.ph == 0) {
        if (t % 5 == 0) H.dir = -H.dir;
        hPose(HP_CHEER);
        if (t < 40) hSpark(H.x + hRf(-14, 14), H.y - hRnd(26), 0, -0.6f, 14, 1, hRnd(2) ? H_WARM : HWINDS[H.wind].hatA);
        else hPh(1), heroLvlRefresh();
      } else {
        hPose(HP_DANCE);
        if (!pt) hFace(HF_HAPPY, 3500);
        if (pt % 10 == 0) hSpark(H.x + hRf(-16, 16), H.y - 24, hRf(-0.8f, 0.8f), -0.8f, 18, 1, H_WARM);
        if (pt > 110) hIdle(800);
      }
      return;

    // --- Dokunuşlar ---
    case A_HAPPY:
      H.vx = 0;
      if (H.ph == 1) hPose(HP_WAVE);
      else if (H.ph == 2) {
        if (H.ground && t < 40) hJump(2.6f), hPose(hLvl() >= 5 ? HP_FLIP : HP_JUMP);
      } else hPose(HP_CHEER);
      if (t > 50 && H.ground) hIdle(1500);
      return;
    case A_TICKLE:
      H.vx = 0;
      hPose((t / 6) & 1 ? HP_LIE : HP_SHIVER);
      if (t > 55) hIdle(1200);
      return;
    case A_ANGRY:
      if (t < 30) {
        H.vx = 0;
        hPose(HP_SHIVER);
      } else if (hSnowOn() && t == 30 && H.y == ST_FLOOR) return hAct(A_SHOOT);
      else if (hGo(H.x > 160 ? 30 : 290, 2.2f) || t > 120) hIdle(2500);
      return;
    case A_KNOCK:  // hızlı top: yere düşer, yıldızlar döner, kalkar
      hPose(HP_LIE);
      H.vx *= H.ground ? 0.86f : 0.98f;
      if (fabsf(H.vx) < 0.1f) H.vx = 0;
      if (t == 1) hFace(HF_HURT, 2200);
      if (t > 66 && H.ground) {
        hPose(HP_SHIVER), H.vx = 0;
        if (t == 70) hEmote(hRnd(2) ? HE_SWEAT : HE_ANGRY, 1200);
        if (t > 92) hAct(A_FETCH);
      }
      return;
    case A_DANGLE: return;  // parmakta (heroHeldTick)
    case A_FALLING:
      if (H.pose != HP_LIE && !H.ground) hPose(HP_FALL);
      if (H.ground || t > 200) {
        H.vx = 0;
        if (H.goal > 5.f) return hAct(A_KNOCK);
        hPuff(H.x, H.y, 4, H_GREY);
        hIdle(700);
      }
      return;

    // --- Ev: iglo ya da çadır ---
    case A_BUILD:
      if (hDay != HD_BUILD) return hAct(hDay == HD_NIGHT || hDay == HD_PARTY ? A_ENTER : A_IDLE);
      if (!t) {
        propsLeave(true);
        propAdd(PK_HEAP, 196, 400000UL);
        if (hBall.held == 1) ballDrop(-1.f, 0);
      }
      if (H.ph == 0) {
        if (hGo(188, 1.7f)) H.dir = 1, hPh(1);
      } else if (H.ph == 1) {
        hPose(HP_CROUCH);
        if (pt % 8 == 0) hSpark(H.x + 8, H.y - 3, hRf(-0.8f, 0.8f), -0.9f, 9, 0, H_SNOW);
        if (pt > 45) H.hold = hSnowOn() ? HI_BLOCK : HI_NONE, hPh(2);
      } else if (H.ph == 2) {
        if (hGo(HOUSE_X - 30, 1.0f)) hPh(3);
        else hPose(HP_CARRY);
      } else if (H.ph == 3) {
        hPose(pt < 16 ? HP_CARRY : HP_THROW);
        if (pt == 16) {
          H.hold = HI_NONE;
          hPuff(HOUSE_X - 10, ST_FLOOR - 8 - (int)(hDayP * 14), 4, hSnowOn() ? H_SNOW : H_GREY);
        }
        if (pt > 30) {
          if (hRnd(4) == 0) hPh(4);
          else hPh(0);
        }
      } else {  // terini siler, esner
        hPose(HP_STRETCH);
        if (!pt) hEmote(HE_SWEAT, 1000);
        if (pt > 50) hPh(0);
      }
      return;
    case A_ENTER:  // eve girer
      if (hDay != HD_NIGHT) return hIdle(500);
      if (H.y != ST_FLOOR) return hAct(A_COME);
      if (H.ph == 0) {
        if (!t) propsLeave(true);
        if (hGo(HOUSE_X - 26, 1.2f)) hPh(1), say("İyi geceler", 2600);
      } else if (H.ph == 1) {
        hPose(pt < 30 ? HP_STRETCH : HP_WAVE);
        if (pt == 4) hFace(HF_SLEEP, 1200);
        if (pt > 85) hPh(2);
      } else {
        hGo(HOUSE_X - 10, 0.8f);
        if (pt > 16) {
          if (hBall.held == 1) H.hold = HI_NONE;
          H.hidden = true, H.vx = 0;
          hAct(A_SLEEP);
        }
      }
      return;
    case A_SLEEP:
      H.hidden = true, H.vx = 0, H.x = HOUSE_X - 11, H.y = ST_FLOOR, H.hold = hBall.held == 1 ? HI_BALL : HI_NONE;
      if (t % 40 == 0 && hDay == HD_NIGHT) H.goal = t;  // "z" harfleri heroZ() ile
      if (hDay == HD_DAY || hDay == HD_PARTY || hDay == HD_BUILD) return hAct(A_WAKE);
      if (hDay == HD_MELT && hDayP > 0.8f) return hAct(A_WAKE);
      return;
    case A_PEEK:  // gece dokunulunca kapıdan bakar
      H.hidden = false, H.vx = 0;
      H.x = HOUSE_X - 12, H.y = ST_FLOOR, H.dir = -1;
      hPose(HP_SIT);
      if (t == 1) hEmote(HE_ASK, 1500);
      H.face = t < 60 ? (t / 8) % 3 ? HF_OPEN : HF_BLINK : HF_SLEEP, H.faceUntil = millis() + 300;
      if (t > 110) H.hidden = true, hAct(A_SLEEP);
      return;
    case A_WAKE:
      H.hidden = false, H.vx = 0;
      if (H.ph == 0) {  // erirken içinde uyuyordur; 09:15'te kalkar
        hPose(HP_SLEEP);
        H.face = HF_SLEEP, H.faceUntil = millis() + 300;
        if (hDay != HD_MELT) hPh(1);
      } else if (H.ph == 1) {
        hPose(HP_SHIVER);
        if (!pt) hEmote(HE_BANG, 1000), hFace(HF_WOW, 1000);
        if (pt > 40) hPh(2);
      } else {
        hPose(HP_STRETCH);
        if (pt == 6 && hMin >= 0 && hMin < 11 * 60) say("Günaydın!");
        if (pt > 110) {
          hLastAct[A_TEA] = 0;
          hIdle(1000);
        }
      }
      return;
    case A_PARTY: {  // yılbaşı gecesi
      if (hDay != HD_PARTY) return hIdle(300);
      static int lastS = -1;
      bool eve = hNow.tm_mon == 11;
      int s = eve ? (23 - hNow.tm_hour) * 3600 + (59 - hNow.tm_min) * 60 + 60 - hNow.tm_sec : 0;
      H.vx = 0;
      if (eve && s <= 10) {  // geri sayım
        hPose(HP_CHEER);
        if (s != lastS) lastS = s, say(String(s), 1100), hFace(HF_WOW, 900);
      } else if (!eve && (hNow.tm_min < 3 || t < 900)) {  // havai fişek
        hPose((t / 40) & 1 ? HP_DANCE : HP_CHEER);
        H.face = HF_HAPPY, H.faceUntil = millis() + 500;
        if (lastS != -2) lastS = -2, say("Mutlu yıllar! " + String(hNow.tm_year + 1900), 9000);
        if (t % 11 == 0) {
          float x = 20 + hRnd(280), y = 30 + hRnd(90);
          uint16_t c = hRnd(3) == 0 ? H_WARM : hRnd(2) ? H_RED : C_ACC;
          for (int i = 0; i < 9; i++) hSpark(x, y, cosf(i * 0.698f) * 1.7f, sinf(i * 0.698f) * 1.7f - 0.3f, 16, i & 1, c);
        }
      } else if (eve && s <= 30) {
        hPose(HP_LOOKUP);
      } else if (t > 60) {
        hAct(heroChoose());
        if (H.act == A_IDLE) H.goal = 30;
      } else hPose(HP_STAND);
      return;
    }

    // --- Uygulamalar'a geçiş (5 dakika dokunulmayınca) ---
    case A_TOUR:
      if (H.ph == 0) {  // topunu alır
        if (hBall.held == 1 || hBall.held == 2 || hBall.fly) return hPh(2);
        if (!hBallHere()) {
          if (pt < 30) return;
          hPuff(hBall.x, hBall.y, 5, H_GREY);
          ballToHand();
          return hPh(2);
        }
        if (hGo(hBall.x, 1.6f) || fabsf(hBall.x - H.x) < 8 || pt > 300) hPh(1);
      } else if (H.ph == 1) {
        H.vx = 0;
        hPose(HP_CROUCH);
        if (pt > 8) ballToHand(), hPh(2);
      } else if (H.ph == 2) {
        if (hGo(300, 1.5f)) hPh(3);
      } else if (H.ph == 3) {
        hPose(HP_WAVE);
        if (pt > 34) {
          if (hTrip(312, 214)) hPh(4);
          else hWant = 1;
        }
      } else if (hTripTick()) hWant = 1;
      return;
    case A_ARRIVE:  // başlatıcıdan döndü: sağdan girer
      if (hGo(H.goal, 1.6f)) hIdle(800);
      return;
    case A_LN:  // başlatıcıda: simgelerin arasında gezer, topuyla oynar
      if (hAuto && (hSec() - hAutoAt > 270 || hDay != HD_DAY || swRunning)) {
        hWant = 2;
        return;
      }
      if (H.ph == 0) {
        float x, y;
        if (hAuto && H.jumps && H.jumps % 6 == 0 && lnPages() > 1) {
          H.jumps++;
          hWant = 3;
          return;
        }
        if (hBall.held != 1) {  // topunu yanına alır
          hPuff(hBall.x, hBall.y, 4, H_GREY);
          ballToHand();
        }
        if (!hPickSpot(x, y, 44, false) || !hTrip(x, y)) {
          if (pt > 90 && hAuto) hWant = lnPages() > 1 ? 3 : 2;  // burada yer yok: öteki sayfa
          H.vx = 0;
          return;
        }
        H.hold = HI_NONE, H.jumps++;
        hPh(1);
      } else if (H.ph == 1) {
        if (hTripTick()) H.hold = HI_BALL, hPh(2 + hRnd(3)), H.goal = 110 + hRnd(120);
      } else {
        if (!H.ground) return;
        H.vx = 0;
        if (H.ph == 2) {  // oturur, etrafa bakar
          if (pt / 40 % 3 == 1) hPose(HP_SIT);
          else hPatrol();
        } else if (H.ph == 3) {  // topu iki simge arasında sektirir
          if (hBall.held == 1) hPose(pt < 8 ? HP_WINDUP : HP_THROW);
          if (pt == 8) ballDrop(H.dir * hRf(2.4f, 4.f), -2.2f);
          if (pt > 30) H.dir = hBall.x > H.x ? 1 : -1, hPose(HP_CLAP);
          if (pt == 32) hFace(HF_HAPPY, 1500);
        } else {
          uint32_t k = pt / 45 % 3;
          hPose(k == 0 ? HP_WAVE : k == 1 ? HP_LOOKUP : HP_CHEER);
        }
        if (pt > H.goal) hPh(0);
      }
      return;
  }
}

// ============================================================================
// Top ile çarpışma, parmakla tutma
// ============================================================================
static float hHeldX = 0, hHeldY = 0;     // parmağın yeri
static float hHv[2] = {0, 0};             // bırakınca hızı
static uint8_t hGrab = 0;                 // 1 top, 2 kahraman (basıldı, henüz çekilmedi)
static bool hGrabMoved = false;
static int hGrabX = 0, hGrabY = 0;

static bool hBusy() {  // bu sırada başka işe geçmez
  return H.act == A_SLEEP || H.act == A_PEEK || H.act == A_WAKE || H.act == A_ENTER || H.act == A_BUILD || H.act == A_DANGLE;
}
static void hHitTest() {
  if (H.hidden || H.gust || hBall.held || hBall.fly || !hBallUser || hWhere == HW_GAME) return;
  if (fabsf(hBall.x - H.x) > 10 || hBall.y < H.y - 27 || hBall.y > H.y + 3) return;
  float v = sqrtf(hBall.vx * hBall.vx + hBall.vy * hBall.vy);
  if (v < 0.6f || hT < hCatchCool || H.act == A_KNOCK) return;
  if (v > 5.2f) {  // hızlı: düşer
    H.dir = hBall.vx > 0 ? -1 : 1;
    H.vx = constrain(hBall.vx * 0.4f, -3.f, 3.f), H.vy = -2.4f, H.ground = false, H.hold = HI_NONE;
    hBall.vx = -hBall.vx * 0.45f, hBall.vy = -fabsf(hBall.vy) * 0.5f - 1.2f;
    for (int i = 0; i < 6; i++) hSpark(hBall.x, hBall.y, hRf(-2, 2), hRf(-2, 0.5f), 10, 1, H_WARM);
    hBallUser = false, hRally = 0;
    propsLeave();
    hAct(A_KNOCK);
  } else if (H.act != A_THROWB && !hBusy()) {  // yavaş: yakalar, bize atar
    ballToHand();
    H.vx = 0;
    propsLeave();
    hAct(A_THROWB);
  }
}
static void heldTick() {
  if (hBall.held == 2) {
    bool hx, hy;
    float dx = constrain(hHeldX - hBall.x, -20.f, 20.f), dy = constrain(hHeldY - hBall.y, -20.f, 20.f), ox = hBall.x, oy = hBall.y;
    bStep(dx, dy, hx, hy);
    hHv[0] = hHv[0] * 0.5f + (hBall.x - ox) * 0.5f, hHv[1] = hHv[1] * 0.5f + (hBall.y - oy) * 0.5f;
    hBall.a += (hBall.x - ox) * 0.2f;
    H.dir = hBall.x > H.x ? 1 : -1;
  } else if (H.act == A_DANGLE) {
    float dx = constrain(hHeldX - H.x, -16.f, 16.f), dy = constrain(hHeldY + 14 - H.y, -16.f, 16.f), ox = H.x, oy = H.y;
    int k = std::max(1, (int)(std::max(fabsf(dx), fabsf(dy)) / 2));
    for (int i = 0; i < k; i++) {
      if (hFits(H.x + dx / k, H.y)) H.x += dx / k;
      if (hFits(H.x, H.y + dy / k)) H.y += dy / k;
    }
    hHv[0] = hHv[0] * 0.5f + (H.x - ox) * 0.5f, hHv[1] = hHv[1] * 0.5f + (H.y - oy) * 0.5f;
    hPose(HP_DANGLE);
    H.ground = false, H.vx = H.vy = 0;
  }
}

// Kabuktan (ana ekran, başlatıcı): true dönerse bu dokunuş kahramanındır (sürükleme)
static bool heroTouch(uint8_t ev, int x, int y) {
  if (ev == TE_DOWN) {
    hGrab = 0, hGrabMoved = false;
    if (hSplat.on) unsplat();
    if (hWhere != HW_HOME && hWhere != HW_LAUNCHER) return false;
    hTouchX = x;
    int r = hWhere == HW_HOME ? 15 : 9;
    if (!hBall.held && !hBall.fly && abs(x - (int)hBall.x) <= r && abs(y - (int)hBall.y) <= r) hGrab = 1;
    else if (!H.hidden && !H.gust && hWhere == HW_HOME && abs(x - (int)H.x) <= 13 && y > H.y - 32 && y < H.y + 5) hGrab = 2;
    if (!hGrab) return false;
    hGrabX = x, hGrabY = y, hHeldX = x, hHeldY = y;
    return true;
  }
  if (!hGrab) return false;
  if (ev == TE_MOVE) {
    hHeldX = x, hHeldY = y;
    if (!hGrabMoved && abs(x - hGrabX) + abs(y - hGrabY) > 10) {
      hGrabMoved = true;
      hHv[0] = hHv[1] = 0;
      if (hGrab == 1) {
        if (hBall.held || hBall.fly) hGrab = 0;
        else hBall.held = 2, hBallUser = false;
        if (!hBusy() && H.act != A_KNOCK && hAt == HW_HOME && H.y == ST_FLOOR && !H.gust) {  // topu bekler
          propsLeave();
          hIdle(9000);
          hEmote(HE_BANG, 700);
        }
      } else if (H.act == A_KNOCK || hBusy() || H.gust || H.hidden) hGrab = 0;
      else {
        if (hBall.held == 1) ballDrop(0, 0);
        H.hold = HI_NONE;
        propsLeave();
        hAct(A_DANGLE), hFace(HF_WOW, 1200);
      }
    }
    return true;
  }
  // bırakıldı
  uint8_t g = hGrab;
  hGrab = 0;
  if (!hGrabMoved) return false;  // çekilmedi: sıradan dokunuş
  if (g == 1 && hBall.held == 2) {
    hBall.held = 0, hBallUser = true, hBall.restAt = hT;
    hBall.vx = constrain(hHv[0] * 0.75f, -12.f, 12.f), hBall.vy = constrain(hHv[1] * 0.75f, -9.f, 9.f);
    if (!hBusy() && !H.hidden && hAt == HW_HOME && !H.gust && H.act != A_KNOCK && !(fabsf(hBall.x - H.x) < 9)) {
      if (H.y == ST_FLOOR) hAct(A_FETCH);
    }
  } else if (g == 2 && H.act == A_DANGLE) {
    H.vx = constrain(hHv[0] * 0.6f, -6.f, 6.f), H.vy = constrain(hHv[1] * 0.6f, -6.f, 6.f);
    H.goal = fabsf(H.vx) + fabsf(H.vy);
    hAct(A_FALLING);
  }
  return true;
}

// Şeride dokunuldu
static void heroTap(int x, int y) {
  uint32_t ms = millis();
  hTouchX = x;
  if (hDay == HD_NIGHT && (H.hidden || H.act == A_PEEK)) {
    if (x > HOUSE_X - 40 && H.act == A_SLEEP) hAct(A_PEEK);
    return;
  }
  if (H.act == A_MAIL && abs(x - (int)H.x) < 30) {
    hIdle(500);
    noticeOpen();
    return;
  }
  if (hBusy() || H.gust || H.hidden || H.act == A_KNOCK) return;
  if (!hBall.held && !hBall.fly && abs(x - (int)hBall.x) < 13 && abs(y - (int)hBall.y) < 13) {  // topa vuruş
    hBall.vx = hBall.x >= x ? 3.2f : -3.2f, hBall.vy = -2.6f, hBallUser = false;
    propsLeave();
    if (H.y == ST_FLOOR) hAct(A_FETCH);
    return;
  }
  if (H.y != ST_FLOOR) return;
  H.dir = x >= H.x ? 1 : -1;
  if (abs(x - (int)H.x) > 26) {  // yanına çağırdı
    propsLeave();
    if (hBall.held == 1) ballDrop(H.dir, 0);
    H.hold = HI_NONE;
    hAct(A_ARRIVE), H.goal = constrain(x, 22, 298);
    hEmote(HE_BANG, 600);
    return;
  }
  hTaps = ms - hTapAt < 2500 ? hTaps + 1 : 1;
  hTapAt = ms;
  propsLeave();
  H.hold = hBall.held == 1 ? HI_BALL : HI_NONE;
  if (hTaps >= 8) {
    hTaps = 0;
    hFace(HF_ANGRY, 2600), hEmote(HE_ANGRY, 1400);
    hAct(A_ANGRY);
  } else if (hTaps >= 4) {
    hFace(HF_HAPPY, 1800);
    if (H.act != A_TICKLE) hAct(A_TICKLE);
  } else {
    hAct(A_HAPPY);
    H.ph = hRnd(3);
    hFace(HF_HAPPY, 1700), hEmote(hTaps == 2 ? HE_NOTE : HE_HEART, 1500);
  }
}
