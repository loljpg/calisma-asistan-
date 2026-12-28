// DAXEN VANE · müzik oturumunun kahramanı (src/os/hero/) ve YKS'si; Araçlar ekranlarında koşar (DX_ESKI). Kahramanın testleri ve önizlemesi. Saat sahtedir: istenen ana kurulur.
//   hero test      bütün denetimler       hero kare       görüntüler (out/h-*.ppm)
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>
#include <sys/time.h>
#include <signal.h>
#include "fake_clock.h"
#include "host_sys.h"
#include "market_sample.h"

static int g_fail = 0, g_pass = 0;
static std::string g_group;
#define CHECK(cond)                                                                    \
  do {                                                                                 \
    if (cond) g_pass++;                                                                \
    else {                                                                             \
      g_fail++;                                                                        \
      printf("  HATA %s:%d [%s] %s\n", __FILE__, __LINE__, g_group.c_str(), #cond);    \
    }                                                                                  \
  } while (0)
static void group(const char* g) {
  g_group = g;
  printf("· %s\n", g);
}

#include "hero_watch.h"
static void run(int ms, int each = 33) {
  for (int i = 0; i < ms; i += each) {
    g_ms += each;
    shellTick();
  }
}
// Oyuncu dokunmuş gibi (5 dakika sayacı ilerlemesin)
static void awake() { lastInteract = millis(); }
static void act(uint8_t a) {
  H.gust = H.hidden = false;
  if (H.y != ST_FLOOR || !H.ground) heroPlaceStrip(H.x);
  propsLeave();
  hAct(a);
}

static void sheetPoses() {  // bütün pozlar 3 kat büyük
  static const char* N[] = {"STAND", "WALK", "RUN", "JUMP", "FALL", "FLIP", "SLIDE", "SIT", "CROUCH", "WINDUP", "THROW", "HOLD", "CHEER",
                            "DANCE", "LIE", "GLIDE", "WAVE", "PUSH", "LOOKUP", "READ", "DRINK", "SHIVER", "DANGLE", "ANGEL", "CARRY", "STRETCH",
                            "SCOPE", "UMBR", "SWORD", "CLAP", "PALM", "SLEEP", "SWING", "SHOOT", "RUB", "CLIMB", "HANG", "LEDGE"};
  for (int pg = 0; pg * 8 < HP_N; pg++) {
    fillBg(0, 0, 320, 240);
    for (int i = 0; i < 8 && pg * 8 + i < HP_N; i++) {
      int p = pg * 8 + i, x = 40 + (i % 4) * 80, y = 108 + (i / 4) * 118;
      HeroLook k;
      k.w = &HWINDS[p % 8], k.santa = p % 5 == 0, k.face = p % 8, k.ex = 0, k.ey = 0;
      tft.fillRect(x - 38, y, 76, 1, C_LINE);
      heroBody(x, y, 1, p, 4, k, 3);
      text(N[p], x, y + 6, F_XS, C_TEXT3, C_BG, MC_DATUM);
    }
    shot(("h-poz" + std::to_string(pg)).c_str());
  }
}

static void series(const char* n, int k, int ms, bool wake = true) {
  for (int i = 0; i < k; i++) {
    if (wake) awake();
    run(ms);
    shot((std::string("h-") + n + std::to_string(i)).c_str());
  }
}
static void preview(const std::string& only) {
  auto want = [&](const char* n) { return only.empty() || only == n; };
  if (want("poz")) sheetPoses();
  setClock(2025, 12, 23, 12, 0);
  homeShow();
  run(3000);
  if (want("ana")) shot("h-a0-ana");
  hLvlCache = 12;
  struct A { uint8_t a; const char* n; int ms; };
  static const A as[] = {{A_PARK, "parkur", 800}, {A_SHOOT, "kartopu", 1100}, {A_SLED, "kizak", 1300}, {A_ANGEL, "melek", 1400},
                  {A_TEA, "cay", 900}, {A_STARS, "yildiz", 1300}, {A_JUGGLE, "cambaz", 900}, {A_KICK, "vurus", 700},
                  {A_ROAM, "gezi", 700}, {A_GLIDE, "suzul", 330}, {A_UMBR, "semsiye", 900},
                  {A_WHEEL, "gul", 1100}, {A_DANCE, "dans", 700}, {A_TRICK, "numara", 200}, {A_SWIRL, "girdap", 700}, {A_MAP, "harita", 1300}, {A_TASTE, "tane", 900}};
  for (const A& x : as) {
    if (!want(x.n)) continue;
    act(x.a);
    if (x.a == A_KICK || x.a == A_JUGGLE) hBall.held = 0, hBall.x = H.x + 30, hBall.y = 128;
    series(x.n, 8, x.ms);
  }
  if (want("mevsim")) {  // mevsimin nesneleri ve kahramanın onlarla yaptıkları
    struct S { int mo, h; uint8_t kind, act; const char* n; };
    static const S ss[] = {{12, 15, SE_SNOWMAN, A_SETUP, "kardan"}, {12, 14, SE_HOOP, A_HOOP, "pota"}, {12, 16, SE_SWING, A_SWINGS, "salincak"}, {12, 17, SE_FIRE, A_FIRE, "ates"},
                           {10, 12, SE_LEAVES, A_LEAF, "yaprak"}, {4, 12, SE_FLOWERS, A_GARDEN, "cicek"}, {7, 15, SE_FLOWERS, A_GARDEN, "gunebakan"}, {4, 16, SE_SWING, A_SWINGS, "salincak-bahar"}};
    for (const S& s : ss) {
      setClock(2025, s.mo, 20, s.h, 5);
      homeShow();
      heroPlaceStrip(200);
      hBall.held = hBall.fly = 0, hBall.x = 180, hBall.y = ST_FLOOR - BALL_R - 1;
      run(5000);
      CHECK(hSet.kind == s.kind);
      if (s.act == A_SETUP) hSet.grow = 0;
      else hSet.grow = SET_GROW, hSet.leave = false;
      act(s.act);
      series(s.n, 8, s.act == A_HOOP ? 480 : s.act == A_LEAF ? 600 : 1500);
    }
  }
  if (want("gun")) {  // gün düzeni
    setClock(2025, 12, 23, 21, 54, 50);
    series("yap", 8, 40000);
    setClock(2025, 12, 23, 21, 59, 57);
    series("gir", 8, 1000);
    setClock(2025, 12, 24, 9, 9, 50);
    series("erit", 8, 44000);
    setClock(2025, 12, 31, 23, 59, 50);
    series("yil", 8, 2100);
    setClock(2025, 7, 10, 21, 56, 0);
    series("cadir", 8, 32000);
  }
  if (want("tur")) {  // 5 dakika dokunulmadı: Uygulamalar'a geçer
    setClock(2025, 12, 23, 13, 0);
    homeShow();
    awake();
    run(299000);
    for (int i = 0; i < 400 && H.act != A_TOUR; i++) run(100);
    series("tur", 8, 1000, false);
    series("list", 8, 6000, false);
  }
  if (want("oyun")) {  // oyunlarda: seyrederken ve tepki verirken
    static const App* const G[] = {&APP_2048, &APP_SNAKE, &APP_SMAC, &APP_MINES, &APP_SUDOKU, &APP_BLOKPATLAT, &APP_BJ, &APP_PISTI, &APP_KLON};
    int k = 0;
    for (const App* a : G) {
      homeShow(), awake(), run(200);
      appOpen(a);
      awake(), run(3000);
      heroCheer(k % 3 == 0 ? HC_GREAT : k % 3 == 1 ? HC_GOOD : HC_LOSE);
      awake(), run(400);
      shot(("h-oyun" + std::to_string(k++)).c_str());
    }
  }
  if (want("satranc")) {
    homeShow(), awake(), run(200);
    appOpen(&APP_CHESS);
    chLevel = 0, chHuman = 1, chNewGame(), chDraw(true);
    awake(), run(3000);
    static const char* M[] = {"e2e4", "e7e5", "g1f3", "b8c6", "f1c4", "f8c5"};
    for (const char* m : M) {
      chAiCancel();
      int f = (m[0] - 'a') + (8 - (m[1] - '0')) * 8, t = (m[2] - 'a') + (8 - (m[3] - '0')) * 8;
      chLegal(chP, chMoves);
      for (auto& x : chMoves)
        if (x.from == f && x.to == t) {
          uint16_t mm = chM16(x);
          chPlay(mm), chAfterMove(true, mm);
          break;
        }
    }
    chThinkReq = false;
    shot("h-sat-a");
    tap(CH_PX + 30, CH_BTN_Y + 3 * CH_BTN_GAP + 10);
    shot("h-sat-b");
    ov.kind ? ovTap(ov.x + 60, ov.y + 30 + 16) : (void)0;
    for (int i = 0; i < 32; i++) {
      char n[16];
      snprintf(n, sizeof n, "h-dev%02d", i);
      awake(), run(165, 11);
      shot(n);
    }
  }
  if (want("tirman")) {
    cfg.tile = 1;
    homeShow(), awake(), run(500);
    for (int k = 0; k < 40; k++) {
      act(A_CLIMB), awake(), run(66);
      if (H.act == A_CLIMB && H.ph == 0 && hEdge.y == 26 && hEdge.by >= ST_FLOOR) break;
    }
    series("tirman", 24, 700);
  }
  if (want("isik")) {
    act(A_DARK), hLux.dark = 1;
    series("karanlik", 8, 700);
    hLux.dark = 0, act(A_LIGHT);
    series("aydinlik", 8, 400);
  }
  if (want("odul")) {
    hPomoDay = hNow.tm_yday + 1, hPomoN = 8, hPomoShown = 7;
    series("odul", 16, 900);
    hPomoN = hPomoShown = 0;
  }
  if (want("kart")) {
    awake();
    homeShow();
    heroCardOpen();
    shot("h-kart");
    ov = Overlay();
  }
}

static void testDay() {
  group("gün düzeni: saate göre ev, uyku, erime");
  auto at = [](int mo, int d, int h, int m, int s, float& p) {
    struct tm t;
    memset(&t, 0, sizeof t);
    t.tm_mon = mo - 1, t.tm_mday = d, t.tm_hour = h, t.tm_min = m, t.tm_sec = s;
    return heroDayPart(t, p);
  };
  float p;
  CHECK(at(12, 23, 21, 54, 59, p) == HD_DAY);
  CHECK(at(12, 23, 21, 55, 0, p) == HD_BUILD && p == 0);
  CHECK(at(12, 23, 21, 57, 30, p) == HD_BUILD && fabsf(p - 0.5f) < 0.01f);
  CHECK(at(12, 23, 21, 59, 59, p) == HD_BUILD && p > 0.99f);
  CHECK(at(12, 23, 22, 0, 0, p) == HD_NIGHT);
  CHECK(at(12, 24, 0, 0, 0, p) == HD_NIGHT && at(12, 24, 9, 9, 59, p) == HD_NIGHT);
  CHECK(at(12, 24, 9, 10, 0, p) == HD_MELT && p == 0);
  CHECK(at(12, 24, 9, 14, 59, p) == HD_MELT && p > 0.99f);
  CHECK(at(12, 24, 9, 15, 0, p) == HD_DAY);
  CHECK(at(12, 31, 21, 58, 0, p) == HD_BUILD && at(12, 31, 22, 0, 0, p) == HD_PARTY && at(1, 1, 0, 9, 59, p) == HD_PARTY && at(1, 1, 0, 10, 0, p) == HD_NIGHT);
  for (int mo = 1; mo <= 12; mo++) CHECK(heroSeasonOf(mo - 1) == (mo == 12 || mo <= 2 ? HS_WINTER : mo <= 5 ? HS_SPRING : mo <= 8 ? HS_SUMMER : HS_AUTUMN));
  CHECK(!heroXmasOf(11, 14) && heroXmasOf(11, 15) && heroXmasOf(0, 7) && !heroXmasOf(0, 8));

  // 21:55'te başlar, 22:00'de içeride ve uyuyor, 09:10'a kadar öyle; 09:15'ten sonra dışarıda ve ev yok
  setClock(2025, 12, 23, 21, 53);
  homeShow();
  bool ok = watch(118000, "akşam", true);
  CHECK(hDay == HD_DAY && !H.hidden);
  ok &= watch(12000, "yapıyor", true);
  CHECK(hDay == HD_BUILD);
  watch(20000, "yapıyor", true);
  CHECK(H.act == A_BUILD);
  watch(275000, "yapıyor", true);
  CHECK(hDay == HD_NIGHT);
  watch(15000, "giriyor", true);
  CHECK(H.act == A_SLEEP && H.hidden);
  setClock(2025, 12, 24, 3, 30);
  ok &= watch(60000, "gece", true);
  CHECK(H.act == A_SLEEP && H.hidden);
  setClock(2025, 12, 24, 9, 9, 50);
  watch(20000, "eriyor", true);
  CHECK(hDay == HD_MELT && H.act == A_SLEEP);
  watch(285000, "eriyor", true);
  watch(12000, "uyandı", true);
  CHECK(hDay == HD_DAY && !H.hidden && H.act != A_SLEEP);
  CHECK(ok);
  // kart gece açılırsa evin içinde uyuyordur; gündüz dışarıda
  heroPlaceStrip(100);
  setClock(2025, 12, 24, 2, 0);
  run(4000);
  run(20000);
  CHECK(H.hidden && H.act == A_SLEEP);
  // gece eve dokununca bakar, sonra yine uyur
  tap(HOUSE_X, 120);
  run(500);
  CHECK(H.act == A_PEEK && !H.hidden);
  shot("h-gece-bakis");
  run(6000);
  CHECK(H.act == A_SLEEP && H.hidden);
  // yılbaşı gecesi
  setClock(2025, 12, 31, 22, 30);
  watch(20000, "yılbaşı", true);
  CHECK(!H.hidden && hDay == HD_PARTY);
  setClock(2025, 12, 31, 23, 59, 25);
  watch(30000, "geri sayım", true);
  CHECK(H.act == A_PARTY && hSay_.on);
  shot("h-geri-sayim");
  watch(9000, "yeni yıl", true);
  CHECK(H.act == A_PARTY);
  shot("h-yeni-yil");
  setClock(2026, 1, 1, 0, 11);
  watch(30000, "yatıyor", true);
  CHECK(H.act == A_SLEEP);
}

static void testTouchless(int minutes, int mo, int d, const char* tag, int code) {  // hiç dokunulmadan uzun çalışma
  group(tag);
  setClock(2025, mo, d, 13, 0);
  weather.valid = true, weather.code = code, weather.wind = 25;
  hLvlCache = 12;
  hSetForce = -1;
  homeShow();
  std::set<int> acts;
  g_touch = g_smear = 0;
  bool ok = true;
  for (int i = 0; i < minutes * 30; i++) {
    ok &= watch(2000, tag, true);
    acts.insert(H.act);
  }
  CHECK(ok);
  printf("    %d dk, %zu ayrı davranış görüldü, yazıya değen kare %d, iz %d\n", minutes, acts.size(), g_touch, g_smear);
  CHECK(acts.size() > 5);
}

static void fling(float x0, float y0, float vx, float vy, int n) {  // parmakla tutup fırlatma
  shellTouch(true, (int)x0, (int)y0);
  for (int i = 1; i <= n; i++) {
    g_ms += 33;
    shellTouch(true, (int)(x0 + vx * i), (int)(y0 + vy * i));
    shellTick();
  }
  g_ms += 45;
  shellTouch(false, 0, 0);
}
static void ballSetup(float hx, float bx) {
  heroPlaceStrip(hx);
  propsLeave(true);
  hSetForce = SE_NONE, hSet.kind = SE_NONE;  // mevsimin nesnesi araya girmesin (testSet ayrı dener)
  for (int i = 0; i < HPROP_N; i++) hProp[i].kind = PK_NONE;
  hIdle(20000);
  hBall.held = hBall.fly = 0, hBall.x = bx, hBall.y = ST_FLOOR - BALL_R - 1, hBall.vx = hBall.vy = 0, hBallUser = false, hCatchCool = 0;
  awake();
  run(200);
}
static void testBall() {
  group("top: tut, fırlat, yakala, düşür");
  setClock(2025, 12, 23, 14, 0);
  homeShow();
  run(1000);
  int knocked = 0, caught = 0, back = 0;
  for (int k = 0; k < 6; k++) {  // hızlı: yere düşer
    ballSetup(200, 60);
    fling(hBall.x, hBall.y, 16, -1, 5);
    for (int i = 0; i < 60 && H.act != A_KNOCK; i++) awake(), run(33);
    knocked += H.act == A_KNOCK;
    if (k == 0) shot("h-dustu");
    for (int i = 0; i < 120 && H.act == A_KNOCK; i++) awake(), run(33);
    CHECK(H.act != A_KNOCK);
  }
  CHECK(knocked == 6);
  for (int k = 0; k < 6; k++) {  // yavaş: yakalar, bize atar
    ballSetup(150, 80);
    fling(hBall.x, hBall.y, 4, -0.5f, 8);
    bool got = false, fly = false;
    for (int i = 0; i < 400 && !fly; i++) {
      awake(), run(33);
      got |= hBall.held == 1;
      CHECK(H.act != A_KNOCK);
      fly |= hBall.fly > 8;
      if (fly && k == 0) shot("h-bize-atti");
    }
    caught += got, back += fly;
    for (int i = 0; i < 40; i++) awake(), run(33);
  }
  CHECK(caught == 6 && back == 6);
  CHECK(hRally >= 3);
  // kısa dokunuş topu kaçırmaz, sürükleme sayılmaz
  ballSetup(200, 60);
  tap((int)hBall.x, (int)hBall.y);
  CHECK(hBall.held == 0 && shScreen == SH_HOME && !ov.kind);
  // top yazının içine sokulamaz
  ballSetup(200, 60);
  shellTouch(true, 60, 129);
  bool clean = true;
  for (int i = 0; i < 60; i++) {
    g_ms += 33;
    shellTouch(true, 60 + (i % 7), 129 - i * 2);
    awake();
    shellTick();
    clean &= bFree(hBall.x, hBall.y);
  }
  CHECK(clean);
  g_ms += 45;
  shellTouch(false, 0, 0);
  watch(4000, "düşen top", true);
  // kahraman tutulup kaldırılır, bırakınca düşer ve şeride döner
  ballSetup(160, 60);
  shellTouch(true, 160, 118);
  for (int i = 0; i < 20; i++) {
    g_ms += 33;
    shellTouch(true, 160 + i * 4, 118 - i);
    shellTick();
  }
  CHECK(H.act == A_DANGLE);
  shot("h-tutuldu");
  g_ms += 45;
  shellTouch(false, 0, 0);
  watch(15000, "bırakıldı", true);
  CHECK(H.act != A_DANGLE && H.act != A_FALLING);
  // basılı tutma: kimlik kartı
  ballSetup(160, 60);
  hold(160, 120);
  CHECK(ov.kind == OV_PANEL);
  shot("h-kart");
  tap(300, 224);
  CHECK(!ov.kind);
  // elinde / uçarken ekran değişirse top kaybolmaz
  ballSetup(150, 80);
  shellTouch(true, 80, 129);
  for (int i = 0; i < 6; i++) g_ms += 33, shellTouch(true, 80 + i * 6, 129), shellTick();
  CHECK(hBall.held == 2);
  launcherShow();
  homeShow();
  CHECK(hBall.held != 2);
  g_ms += 45;
  shellTouch(false, 0, 0);
  run(500);
}

static bool until(int ms, const std::function<bool()>& f) {
  for (int i = 0; i < ms; i += 33) {
    awake(), run(33);
    if (f()) return true;
  }
  return false;
}
static void testSet() {  // mevsimin nesneleri
  group("mevsimin nesneleri: takvim, kurma, dokunma, top");
  hSetForce = -1, hSet = HeroSet();
  auto at = [](int mo, int h, int mi) {
    setClock(2025, mo, 20, h, mi);
    homeShow();
    awake(), run(2500);
    return hSetWant();
  };
  CHECK(at(12, 14, 40) == SE_HOOP && hSet.kind == SE_HOOP && hSet.grow == SET_GROW);  // kart açılınca hazır durur
  CHECK(at(12, 15, 5) == SE_SNOWMAN && at(12, 16, 5) == SE_SWING && at(12, 17, 5) == SE_FIRE && at(12, 18, 5) == SE_SNOWMAN);
  CHECK(at(4, 12, 5) == SE_FLOWERS && at(4, 17, 5) == SE_HOOP && at(7, 19, 5) == SE_FIRE && at(10, 15, 5) == SE_LEAVES && at(10, 21, 5) == SE_FIRE);
  CHECK(at(12, 21, 51) == SE_NONE && at(12, 3, 0) == SE_NONE);
  // Saat değişince eskisi toplanır, yenisini kahraman kurar; iz kalmaz
  setClock(2025, 12, 20, 14, 58, 30);
  homeShow();
  hSet = HeroSet(), hSetForce = -1;
  heroPlaceStrip(150), hIdle(500);
  awake(), run(3000);
  CHECK(hSet.kind == SE_HOOP);
  g_touch = g_smear = 0;
  bool ok = watch(95000, "nesne değişir", true), built = false;
  CHECK(hSet.kind == SE_SNOWMAN);
  if (H.act != A_SETUP) hSet.grow = 0, heroPlaceStrip(150), hIdle(300);  // uzun bir turdaysa nesne kendiliğinden kurulur: burada kahraman kursun
  for (int i = 0; i < 60 && hSet.grow < SET_GROW; i++) ok &= watch(1000, "kardan adam yapar", true), built |= H.act == A_SETUP;
  CHECK(built && hSetUp(SE_SNOWMAN) && ok);
  // Kardan adam: dokununca sarsılır, üç kez dokununca kartopu atar, hızlı topla yıkılır, yeniden yapılır
  heroPlaceStrip(150), hIdle(20000);
  run(200);
  tap(SET_X, 120);
  CHECK(hSet.jig > 0 && H.act == A_IDLE);
  tap(SET_X, 120), tap(SET_X, 120);
  CHECK(hShot.t > 0);
  CHECK(until(2000, [] { return hSplat.on; }));
  shot("h-kardan-atti");
  CHECK(until(6000, [] { return !hSplat.on; }));
  heroPlaceStrip(60), hIdle(20000);
  hBall.held = hBall.fly = 0, hBall.x = 200, hBall.y = 126, hBall.vx = 7, hBall.vy = -1, hBallUser = false;
  CHECK(until(2000, [] { return hSet.grow < SET_GROW; }));
  shot("h-kardan-yikildi");
  hIdle(300);
  CHECK(until(40000, [] { return hSetUp(SE_SNOWMAN); }));
  // Çalışırken de değişir: kahraman okur, nesne kendi kurulur
  swRunning = true;
  setClock(2025, 12, 20, 17, 0, 5);
  CHECK(until(70000, [] { return hSetUp(SE_FIRE); }));
  CHECK(until(20000, [] { return H.act == A_STUDY && H.hold == HI_BOOK; }));
  hIdle(100);
  CHECK(until(20000, [] { return H.act == A_STUDY && fabsf(H.x - (SET_X - 24)) < 3 && H.hold == HI_BOOK; }));  // ateşin başında
  shot("h-ates-ders");
  swRunning = false;
  // Pota: parmakla atılan top girer, sayılır; kahramanın atışlarının çoğu girer
  hSetForce = SE_HOOP, hSet = HeroSet();
  homeShow(), awake(), run(500);
  CHECK(hSetUp(SE_HOOP));
  auto throwAt = [](float vx, float vy, float y) {
    heroPlaceStrip(40), hIdle(20000);
    hBall.held = hBall.fly = 0, hBall.x = 200, hBall.y = y, hBall.vx = vx, hBall.vy = vy;
    uint32_t s = hSet.scoreAt;
    until(1500, [] { return hBall.vx == 0; });
    return hSet.scoreAt != s;
  };
  int in = 0;
  for (float v = 3; v < 12; v += 0.5f) in += throwAt(v, -1.4f, 108);
  printf("    pota: 18 farklı hızın %d tanesi girdi\n", in);
  CHECK(in >= 3 && in <= 14);  // nişan ister ama imkânsız değil
  CHECK(hSet.score >= 1);
  int made = 0, tries = 0;
  uint32_t s0 = hSet.scoreAt;
  for (int k = 0; k < 12; k++) {
    heroPlaceStrip(180), hBall.held = hBall.fly = 0, hBall.x = 170, hBall.y = 129, hBall.vx = hBall.vy = 0;
    hAct(A_HOOP);
    for (int i = 0; i < 1200 && H.act == A_HOOP; i++) {
      awake(), run(33);
      if (H.ph == 3 && H.phT == 20) tries++;
      if (hSet.scoreAt != s0) s0 = hSet.scoreAt, made++;
    }
    CHECK(H.act != A_HOOP);
  }
  printf("    kahraman: %d atış, %d basket\n", tries, made);
  CHECK(tries >= 24 && made * 100 / tries >= 50 && made < tries);
  // Salıncak: dokununca sallanır ve kahraman biner; üstündeyken dokununca hızlanır; atlayıp iner
  hSetForce = SE_SWING, hSet = HeroSet();
  homeShow(), awake(), run(500);
  heroPlaceStrip(180), hIdle(20000);
  tap(SET_X, 120);
  CHECK(H.act == A_SWINGS && fabsf(hSet.w) > 0.02f);
  CHECK(until(6000, [] { return H.act == A_SWINGS && H.ph == 2; }));
  run(3000);
  shot("h-salincakta");
  float w0 = fabsf(hSet.w);
  tap(SET_X, 118);
  CHECK(H.act == A_SWINGS && H.ph == 2);
  float amp = 0;
  until(4000, [&] { amp = std::max(amp, fabsf(hSet.a)); return false; });
  CHECK(amp > 0.3f && amp <= 0.85f);
  (void)w0;
  CHECK(until(20000, [] { return H.act != A_SWINGS; }) && H.y == ST_FLOOR && H.ground);
  // sallanırken hızlı top düşürür, parmak kaldırabilir; hep şeride döner
  hAct(A_SWINGS), H.ph = 2;
  run(1500);
  hBall.x = H.x - 14, hBall.y = H.y - 10, hBall.vx = 9, hBall.vy = 0, hBallUser = true, hBall.held = hBall.fly = 0, hCatchCool = 0;
  CHECK(until(1000, [] { return H.act == A_KNOCK; }));
  CHECK(until(20000, [] { return H.y == ST_FLOOR && H.ground && !hBusy() && H.act != A_KNOCK; }));
  // Ateş: dokununca harlar, kahraman gelir oturur
  hSetForce = SE_FIRE, hSet = HeroSet();
  homeShow(), awake(), run(500);
  hSet.lvl = 3;
  heroPlaceStrip(150), hIdle(20000);
  tap(SET_X, 124);
  CHECK(hSet.lvl == 4 && H.act == A_FIRE);
  CHECK(until(12000, [] { return H.act == A_FIRE && H.ph == 2 && H.hold == HI_STICK; }) && hSet.lvl == 8);
  // Yaprak yığını, çiçekler
  hSetForce = SE_LEAVES, hSet = HeroSet();
  homeShow(), awake(), run(500);
  heroPlaceStrip(150), hIdle(20000);
  tap(SET_X, 128);
  CHECK(hSet.lvl == 5 && H.act == A_LEAF);
  CHECK(until(12000, [] { return H.act == A_LEAF && H.ph == 3; }) && fabsf(H.x - SET_X) < 20);
  hSetForce = SE_FLOWERS, hSet = HeroSet();
  homeShow(), awake(), run(500);
  heroPlaceStrip(150), hIdle(20000);
  tap(SET_X, 124);
  CHECK(hSet.lvl == 4 && H.act == A_GARDEN);
  // Bütün nesneler bütün mevsimlerde: yazıya değmez, iz bırakmaz
  static const int MO[4] = {12, 4, 7, 10};
  static const uint8_t AC[] = {A_IDLE, A_SETUP, A_FIRE, A_HOOP, A_SWINGS, A_LEAF, A_GARDEN};
  g_touch = g_smear = 0;
  ok = true;
  for (int m : MO)
    for (int k = SE_SNOWMAN; k < SE_N; k++) {
      setClock(2025, m, 25, 15, 1);
      hSetForce = k, hSet = HeroSet();
      homeShow();
      awake(), run(300);
      heroPlaceStrip(150);
      hAct(AC[k]);
      if (AC[k] == A_SETUP) hSet.grow = 0;
      homeDraw(true);
      ok &= watch(16000, "nesne", true);
    }
  CHECK(ok && !g_touch && !g_smear);
  hSetForce = -1, hSet = HeroSet();
}

static void testTour() {
  group("5 dakika dokunulmayınca Uygulamalar");
  setClock(2025, 12, 23, 15, 0);
  homeShow();
  awake();
  hAutoAt = 0;
  bool ok = watch(290000, "ana", false);
  CHECK(shScreen == SH_HOME);
  for (int i = 0; i < 200 && shScreen == SH_HOME; i++) ok &= watch(1000, "gidiyor", false);
  CHECK(shScreen == SH_LAUNCHER && hWhere == HW_LAUNCHER);
  std::set<int> pages;
  int t = 0;
  for (; t < 400 && shScreen == SH_LAUNCHER; t++) {
    ok &= watch(1000, "başlatıcı", false);
    if (shScreen == SH_LAUNCHER) {
      pages.insert(lnPage);
      CHECK(!curApp);
    }
  }
  CHECK(shScreen == SH_HOME && t > 200);
  printf("    başlatıcıda %d sn, %zu sayfa\n", t, pages.size());
  CHECK(pages.size() > 1);
  ok &= watch(30000, "döndü", false);
  CHECK(shScreen == SH_HOME && !H.hidden && hAt == HW_HOME);
  CHECK(ok);
  // gece yaklaşırken gitmez; dokunulunca ana ekrana dönmek kullanıcıya kalır
  setClock(2025, 12, 23, 21, 48);
  homeShow();
  awake();
  watch(330000, "akşam", false);
  CHECK(shScreen == SH_HOME);
}

static void testApps() {
  group("oyunlar dışındaki uygulamalara girmez");
  setClock(2025, 12, 23, 16, 0);
  const App* const* tb = appTable();
  for (int i = 0; i < appTableCount(); i++) {
    if (i == AID_GAMES) continue;
    homeShow();
    run(300);
    openApp(i);
    if (shScreen != SH_APP) continue;
    CHECK(hWhere == HW_NONE && !occOn);
    uint32_t t0 = hT;
    run(700);
    CHECK(hT == t0);
    ov = Overlay();
    if (kbm.active) kbmFinish(false);
  }
  homeShow();
  CHECK(hWhere == HW_HOME && occOn);
}

#include "hero_games.h"
#include "yks_test.h"
#include "hero_sense.h"

int main(int argc, char** argv) {
  setupState();
  std::string mode = argc > 1 ? argv[1] : "test", only = argc > 2 ? argv[2] : "";
  if (mode == "kare") {
    preview(only);
    return 0;
  }
  if (getenv("TOHUM")) hSeed = atoi(getenv("TOHUM")) * 7919 + 1;
  auto want = [&](const char* n) { return only.empty() || only == n; };
  if (want("yks")) testSoru();
  if (want("gelisim")) testLife();
  if (want("gun")) testDay();
  if (want("top")) testBall();
  if (want("nesne")) testSet();
  if (want("parmak")) testChase();
  if (want("tirman")) testClimb();
  if (want("isik")) testLux();
  if (want("odul")) testGift();
  if (want("ag")) testNet();
  if (want("tur")) testTour();
  if (want("uyg")) testApps();
  if (want("tepki")) testMoods();
  if (want("bekle")) testGameIdle();
  if (want("kilic")) testKilicStage();
  if (want("devir")) testChessBowl();
  if (want("sizinti")) testLeaks();
  if (want("ikiz")) testTwins();
  if (want("satikiz")) testChessTwin();
  int mins = getenv("UZUN") ? atoi(getenv("UZUN")) : 10;
  if (want("kis")) testTouchless(mins, 12, 23, "uzun çalışma: kış", 3);
  if (want("yagmur")) testTouchless(mins, 4, 10, "uzun çalışma: ilkbahar, yağmur", 63);
  if (want("yaz")) testTouchless(mins, 7, 10, "uzun çalışma: yaz, açık", 0);
  if (want("guz")) testTouchless(mins, 10, 20, "uzun çalışma: sonbahar", 2);
  printf("%d geçti, %d başarısız\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
