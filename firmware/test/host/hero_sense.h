#pragma once
// Kahramanın çevresiyle ilgisi (src/os/hero/sense.h): parmak, tırmanma, oda ışığı, pomodoro ödülü, yeni Wi-Fi ağı
#include "core/wifiseen.h"

static void senseHome(int h = 14, int mi = 5) {
  setClock(2025, 12, 23, h, mi);
  weather.valid = true, weather.code = 3;
  hSetForce = SE_NONE, hSet = HeroSet();
  homeShow();
  heroPlaceStrip(160), propsLeave(true), hIdle(60000);
  awake(), run(400);
}
// Parmağı basılı tutar; kalkmaz
static void press(int x, int y, int ms = 900) {
  for (int i = 0; i < ms; i += 33) {
    shellTouch(true, x, y);
    g_ms += 33;
    shellTick();
  }
}
static bool lands(const char* tag, int ms = 20000) {  // denetleyerek bekler: şeritte ayakta
  bool ok = true;
  for (int i = 0; i < ms; i += 33) {
    ok &= watch(33, tag, true);
    if (H.y == ST_FLOOR && H.ground && !H.gust) return ok;
  }
  return false;
}
static void lift() {
  g_ms += 45;
  shellTouch(false, 0, 0);
}

static void testChase() {
  group("parmağı kovalar, dokunulmazsa orada uyur");
  senseHome();
  press(60, 120);
  CHECK(H.act == A_CHASE && !ov.kind);
  lift();
  CHECK(shScreen == SH_HOME && !ov.kind);  // bırakınca başka bir şey açılmaz
  CHECK(until(4000, [] { return H.act == A_CHASE && H.ph == 3; }) && fabsf(H.x - 60) < 4 && H.y == ST_FLOOR);
  // Parmak kayınca peşinden gelir
  heroPlaceStrip(160), hIdle(60000);
  press(60, 120);
  for (int i = 0; i < 40; i++) press(60 + i * 5, 120, 33);
  press(260, 120, 3000);
  CHECK(H.act == A_CHASE && H.ph == 3 && fabsf(H.x - 260) < 8);
  lift();
  // Saatin üstü, kutucuğun üstü: yazıya değmeden gider, uyur, dokununca uyanıp döner
  g_touch = g_smear = 0;
  bool ok = true;
  static const int P[][2] = {{150, 40}, {250, 60}, {100, 90}, {30, 60}, {300, 150}, {160, 180}};
  for (auto& p : P) {
    homeShow(), heroPlaceStrip(160), hIdle(60000), run(200);
    press(p[0], p[1]);
    CHECK(H.act == A_CHASE);
    lift();
    CHECK(shScreen == SH_HOME);
    ok &= watch(5000, "parmağa gider", true);
    CHECK(H.act == A_CHASE && H.ph == 3 && H.ground);
    ok &= watch(14000, "uyur", false);
    CHECK(H.act == A_CHASE && H.ph == 5 && H.pose == HP_SLEEP);
    float x = H.x, y = H.y;
    ok &= watch(120000, "uyur", false);
    CHECK(H.ph == 5 && H.x == x && H.y == y && shScreen == SH_HOME);
    if (p[0] == 150) {
      CHECK(H.y < ST_Y);
      shot("h-saatte-uyur");
      tap((int)H.x, (int)H.y - 10);  // üstüne dokununca uygulama açılmaz, uyanır
      CHECK(shScreen == SH_HOME && H.act == A_CHASE && H.ph == 6);
    } else {
      awake();
    }
    ok &= watch(3500, "uyanır", true);
    CHECK(H.act != A_CHASE && lands("döner"));
  }
  CHECK(ok && !g_touch && !g_smear);
  // Kendi üstüne basılı tutunca yine kimlik kartı; dokla ve durum çubuğunda uzun basış eskisi gibi
  senseHome();
  hold((int)H.x, 120);
  CHECK(ov.kind == OV_PANEL);
  tap(300, 224);
  CHECK(!ov.kind && H.act != A_CHASE);
  press(40, 215);
  CHECK(H.act != A_CHASE);
  lift();
  CHECK(shScreen == SH_APP);
  // 20 dakikadan uzun uyumaz; ders başlayınca da kalkar
  senseHome();
  press(150, 40), lift();
  CHECK(until(20000, [] { return H.ph == 3 && H.ground; }));
  run(15000);
  CHECK(H.ph == 5);
  run(21 * 60000);
  CHECK(H.act != A_CHASE);
  senseHome();
  press(150, 40), lift();
  run(20000);
  CHECK(H.act == A_CHASE && H.ph == 5);
  swRunning = true;
  run(15000);
  CHECK(H.act == A_STUDY);
  swRunning = false;
  // Ev yapma saatinde bırakıp gelir; gece çağrılamaz
  senseHome(21, 54);
  press(150, 40), lift();
  run(90000);
  CHECK(hDay == HD_BUILD && H.act == A_BUILD);
  setClock(2025, 12, 24, 2, 0);
  run(25000);
  press(100, 60, 900);
  CHECK(H.act == A_SLEEP || H.act == A_PEEK);
  lift();
  ov = Overlay();
  homeShow();
}

static void testClimb() {
  group("saatin ve kutucukların üstüne tırmanır");
  g_touch = g_smear = 0;
  bool ok = true;
  int done = 0, strip = 0, clock = 0, tile = 0;
  for (int f = 0; f < 3; f++)
    for (int tl = 0; tl < 4; tl++) {
      cfg.face = f, cfg.tile = tl;
      senseHome();
      refTake(refHome);
      for (int k = 0; k < 8; k++) {
        heroPlaceStrip(40 + k * 30), hIdle(100);
        hAct(A_CLIMB);
        std::set<int> ph;
        int hang = 0;
        ok &= watch(66, "kenar arar", true);
        if (H.act != A_CLIMB) continue;
        strip += hEdge.by >= ST_FLOOR, clock += hEdge.x < 212 && hEdge.y < 80, tile += hEdge.x >= 212 && hEdge.y < 60;
        for (int i = 0; i < 1300 && H.act == A_CLIMB; i++) {
          ok &= watch(33, "tırmanır", true);
          ph.insert(H.ph);
          if (H.ph == 5) CHECK(H.y == hEdge.y && H.ground);
          hang += H.pose == HP_HANG;
        }
        CHECK(H.act != A_CLIMB);
        done += ph.count(5) && ph.count(7) && hang > 60;
        CHECK(lands("iner"));
      }
    }
  printf("    96 denemenin %d tanesinde çıkıp sarktı; yerden %d, saat %d, kutucuk %d\n", done, strip, clock, tile);
  CHECK(ok && !g_touch && !g_smear);
  CHECK(done > 80 && strip > 30 && clock > 15 && tile > 15);
  // Tırmanırken saat, yazı değişirse, parmak tutarsa, ekran değişirse takılıp kalmaz
  cfg.face = 0, cfg.tile = 1;
  for (int stop = 2; stop <= 7; stop++) {
    senseHome();
    hAct(A_CLIMB);
    if (!until(30000, [&] { return H.act == A_CLIMB && H.ph == stop; })) continue;
    if (stop & 1) {
      occMark((int)H.x - 6, (int)H.y - 20, 12, 12);  // üstüne yazı geldi
      run(200);
      homeDraw(true);
    } else {
      launcherShow();
      run(300);
      homeShow();
    }
    CHECK(until(30000, [] { return H.y == ST_FLOOR && H.ground && H.act != A_CLIMB; }));
  }
  cfg.tile = 0;
}

static void testLux() {
  group("oda ışığı: ölçek bilmeden karanlığı ve aydınlığı anlar");
  auto feed = [](HeroLux& x, int v, int sec) {
    int e = 0;
    for (int i = 0; i < sec * 2; i++)
      if (int r = x.step(v + (i % 3) - 1)) e = r;
    return e;
  };
  {
    HeroLux x;  // sıradan sensör
    CHECK(feed(x, 90, 60) == 0 && x.dark == 2);
    CHECK(feed(x, 30, 10) == 1 && feed(x, 30, 3600) == 0);
    CHECK(feed(x, 88, 10) == 2 && feed(x, 88, 7200) == 0);
    CHECK(feed(x, 85, 30) == 0 && feed(x, 20, 1) == 0);  // bir saniyelik gölge sayılmaz
    CHECK(feed(x, 88, 10) == 0 && feed(x, 25, 10) == 1);
  }
  {
    HeroLux x;  // gece açılan kart: ışık yanınca anlar
    CHECK(feed(x, 5, 600) == 0 && feed(x, 95, 10) == 2 && feed(x, 5, 10) == 1);
  }
  {
    HeroLux x;  // hiç oynamayan ya da çok az oynayan sensör: hep sessiz
    CHECK(feed(x, 100, 3600) == 0 && feed(x, 88, 600) == 0 && feed(x, 100, 600) == 0 && x.dark == 2);
  }
  {
    HeroLux x;  // yavaş akşam
    int e = 0, n = 0;
    for (int m = 0; m < 90; m++)
      if (int r = feed(x, 95 - m, 60)) e = r, n++;
    CHECK(e == 1 && n == 1);
  }
  group("oda ışığı: esner, kandil yakar; aydınlanınca gözünü ovuşturur");
  auto light = [](int pct) { g_ldr = 4095 - pct * 4095 / 100; };
  light(90);
  senseHome();
  hLux = HeroLux(), hLuxEv = 0;
  CHECK(!until(20000, [] { return H.act == A_DARK || H.act == A_LIGHT; }));
  g_touch = g_smear = 0;
  light(10);
  CHECK(until(8000, [] { return H.act == A_DARK; }));
  bool ok = watch(2500, "esner", true);
  CHECK(until(8000, [] { return propFind(PK_LAMP) != nullptr; }));
  ok &= watch(6000, "kandil", true);
  shot("h-kandil");
  CHECK(until(20000, [] { return H.act != A_DARK; }));
  hAct(A_PARK);  // oyun oynarken kandil yerinde kalır
  ok &= watch(20000, "kandil", true);
  CHECK(propFind(PK_LAMP));
  heroPlaceStrip(160), hIdle(60000);
  light(90);
  bool rub = until(8000, [] { return H.act == A_LIGHT && H.pose == HP_RUB; });
  CHECK(rub);
  if (!rub) printf("    davranış %d evre %d, (%.0f,%.0f) yer %d, gust %d, top %d, dark %d ev %d gün %d\n", H.act, H.ph, H.x, H.y, H.ground, (int)H.gust, hBall.held, hLux.dark, hLuxEv, hDay);
  shot("h-ovusturur");
  ok &= watch(9000, "aydınlandı", true);
  CHECK(!propFind(PK_LAMP) && H.act != A_LIGHT);
  CHECK(ok && !g_touch && !g_smear);
  // Ders çalışırken okumayı bırakmaz, kandil yanına gelir
  heroPlaceStrip(160), hIdle(100), swRunning = true;
  CHECK(until(20000, [] { return H.act == A_STUDY; }));
  light(10);
  CHECK(until(8000, [] { return propFind(PK_LAMP) != nullptr; }) && H.act == A_STUDY);
  light(90);
  until(8000, [] { return false; });
  CHECK(!propFind(PK_LAMP) && H.act == A_STUDY);
  swRunning = false;
  // Gece: evinde uyur; ışık açılınca kapıdan gözünü ovuşturarak bakar, yine uyur
  setClock(2025, 12, 24, 2, 0);
  light(5);
  run(30000);
  CHECK(H.act == A_SLEEP);
  light(95);
  CHECK(until(8000, [] { return H.act == A_PEEK && H.pose == HP_RUB; }));
  CHECK(until(8000, [] { return H.act == A_SLEEP && H.hidden; }));
  light(5);
  CHECK(!until(8000, [] { return H.act != A_SLEEP; }));
  // Başka uygulamadayken karardıysa ana ekrana dönünce fark eder
  setClock(2025, 12, 24, 14, 0);
  light(90);
  senseHome();
  run(70000);
  openApp(AID_NOTES);
  light(10);
  run(90000);
  homeShow();
  CHECK(until(110000, [] { return H.act == A_DARK; }));
  light(90);
  run(70000);
  hLux = HeroLux(), hLuxEv = 0;
}

static void testGift() {
  group("pomodoro ödülü: nesneyi koyar, ertesi gün sıfırlanır");
  senseHome();
  auto stored = [] {
    Lock l;
    prefs.begin("kedi", true);
    int v = prefs.getUShort("pomo", 0);
    prefs.end();
    return v;
  };
  hPomoN = hPomoShown = 0, hPomoDay = 0;
  g_touch = g_smear = 0;
  bool ok = true;
  swRunning = true;
  homeDraw(true);
  hIdle(100);
  CHECK(until(20000, [] { return H.act == A_STUDY; }));
  for (int k = 1; k <= 8; k++) {
    pomoBreak = true;
    heroPomoDone();
    CHECK(hPomoN == k && stored() == ((hNow.tm_yday + 1) << 6 | k));
    CHECK(until(3000, [] { return H.act == A_GIFT; }));
    for (int i = 0; i < 700 && H.act == A_GIFT; i++) ok &= watch(33, "nesneyi koyar", true);
    CHECK(hPomoShown == k && H.act != A_GIFT);
    ok &= watch(3000, "mola", true);
    pomoBreak = false;
    hIdle(100);
    CHECK(until(30000, [] { return H.act == A_STUDY; }));  // mola bitti: yine okur
  }
  // Yerdeki nesneler gerçekten çizili: şeritte domates kırmızısı ve kupa sarısı (kahraman ve topu önlerinden çekilir)
  heroPlaceStrip(270), hBall.held = 0, hBall.x = 290, hBall.y = ST_FLOOR - BALL_R, hBall.vx = hBall.vy = 0;
  run(500);
  shot("h-oduller");
  int red = 0, gold = 0;
  for (int k = 0; k < 60 && (red <= 15 || gold <= 10); k++) {
    int r = 0, g = 0;
    for (int y = ST_FLOOR - 8; y < ST_FLOOR; y++)
      for (int x = -4; x < 5; x++) r += tft.buf()[y * 320 + giftX(0) + x] == H_RED, g += tft.buf()[y * 320 + giftX(7) + x] == H_WARM;
    red = std::max(red, r), gold = std::max(gold, g);
    run(500);
  }
  CHECK(red > 15 && gold > 10);
  // Başka uygulamadayken bitenler: dönünce sonuncusunu koyar
  swRunning = false;
  openApp(AID_NOTES);
  heroPomoDone(), heroPomoDone();
  homeShow();
  CHECK(until(8000, [] { return H.act == A_GIFT; }) && hPomoShown == 9);
  CHECK(until(20000, [] { return hPomoShown == 10; }));
  // Kart yeniden açılırsa yerinde durur
  hPomoN = hPomoShown = 0, hPomoDay = 0;
  hPomoLoad();
  CHECK(hPomoN == 10 && hPomoShown == 10);
  // Yer dolunca (12) taşmaz
  for (int i = 0; i < 6; i++) heroPomoDone();
  until(60000, [] { return false; });
  CHECK(hPomoN == 16 && hPomoShown == 16);
  ok &= watch(4000, "dolu", true);
  // Ertesi gün
  setClock(2025, 12, 24, 0, 0, 5);
  CHECK(until(30000, [] { return hPomoN == 0 && hPomoShown == 0; }));
  setClock(2025, 12, 24, 10, 0);
  heroPomoDone();
  CHECK(hPomoN == 1 && stored() == ((23 + 335) << 6 | 1));
  CHECK(ok && !g_touch && !g_smear);
  until(60000, [] { return hPomoShown == 1; });
  hPomoN = hPomoShown = 0;
}

static void testNet() {
  group("yeni Wi-Fi ağı: önce öğrenir, sonra bir kez haber verir");
  WifiSeen w;
  CHECK(!w.add("Ev") && !w.add("Komşu") && !w.add("Ev"));
  w.turn++;
  CHECK(!w.add("Kafe") && !w.add("Ev"));
  w.turn++;
  CHECK(!w.add("Ev") && w.add("Telefon") && !w.add("Telefon"));
  for (int k = 0; k < 200; k++) {  // kalabalık yer: tablo taşmaz, evdeki ağ unutulmaz
    w.turn++;
    CHECK(!w.add("Ev"));
    CHECK(w.add(("geçen-" + std::to_string(k)).c_str()) && w.n <= WifiSeen::N);
  }
  senseHome();
  heroPlaceStrip(160), hIdle(60000);
  wifiNewSsid = "Yan daire 5G", wifiNewAt = millis() | 1;
  CHECK(until(1000, [] { return H.act == A_NET; }) && H.dir == 1);
  g_touch = g_smear = 0;
  bool ok = watch(1500, "ağa bakar", true);
  CHECK(hSay_.on && H.pose == HP_LOOKUP && H.ey == -1 && !wifiNewAt);
  shot("h-yeni-ag");
  ok &= watch(9000, "ağa bakar", true);
  CHECK(ok && H.act != A_NET && H.ey == 0);
  hIdle(60000);
  wifiNewAt = millis() | 1;  // 10 dakikada en çok bir kez
  CHECK(!until(5000, [] { return H.act == A_NET; }));
  wifiNewAt = 0;
  // Yalnız ana ekranda dinlenir
  CHECK(wifiWatchOn);
  openApp(AID_NOTES);
  run(100);
  CHECK(!wifiWatchOn);
  homeShow();
  run(100);
  CHECK(wifiWatchOn);
}
