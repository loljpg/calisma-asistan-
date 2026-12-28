// YKS uygulaması ve kahramanın gelişimi: ikisi de yalnız müzik oturumunda. Bu sınama onları Araçlar ekranlarında
// koşturur (DX_ESKI, src/config.h); hero_host.cpp içine alır.
#include "core/soru.h"
#include "core/deneme.h"
static void typePin(const char* s) {
  for (; *s; s++) kbm.value += *s;
  kbmFinish(true);
}

// ---------------------------------------------------------------------------
// YKS: soru sayacı, çalışma geçmişi, odak modu (core/soru.h, apps/yks.h)
// ---------------------------------------------------------------------------
static void testSoru() {
  group("soru sayacı ve geçmiş");
  CHECK(sqDayNum(1970, 1, 1) == 0 && sqDayNum(2026, 11, 22) - sqDayNum(2026, 11, 1) == 21);
  CHECK(sqDayOf("2026-11-22") == sqDayNum(2026, 11, 22) && sqDayOf("2026-1x-22") == -1 && sqDayOf("") == -1);
  CHECK(sqWeekday(sqDayNum(2026, 11, 22)) == 6 && sqWeekday(sqDayNum(2026, 11, 23)) == 0);  // pazar, pazartesi
  SoruLog s;
  uint32_t d0 = sqDayNum(2026, 11, 20);
  CHECK(sqAdd(s, d0, 1, 10) == 10 && sqAdd(s, d0, 3, 5) == 5 && s.last[0] == 15 && s.ders[1] == 10);
  CHECK(sqAdd(s, d0, 3, -9) == -5 && s.ders[3] == 0 && s.last[0] == 10);  // sıfırın altına inmez
  sqAdd(s, d0 + 2, 0, 7);  // iki gün sonra
  CHECK(s.last[0] == 7 && s.last[1] == 0 && s.last[2] == 10 && s.ders[1] == 0 && sqSum(s, 3) == 17);
  sqRoll(s, d0 + 2 + SQ_DAYS);
  CHECK(sqSum(s, SQ_DAYS) == 0);
  CHECK(sqDersOf("TYT Matematik") == 1 && sqDersOf("Fizik") == 3 && sqDersOf("Resim") == -1 && sqDersOf("") == -1);
  int32_t day, sec;
  CHECK(histParseSession("{\"type\":\"session\",\"date\":\"2026-11-21\",\"at\":5,\"sec\":1500,\"ders\":\"Fizik\"}", day, sec) &&
        day == sqDayNum(2026, 11, 21) && sec == 1500);
  CHECK(!histParseSession("{\"type\":\"complete\",\"date\":\"2026-11-21\"}", day, sec));
  CHECK(histLevel(0) == 0 && histLevel(10) == 1 && histLevel(60) == 2 && histLevel(120) == 3 && histLevel(300) == 4);
  uint16_t m[10] = {0, 30, 20, 0, 5, 5, 5, 5, 0, 0};
  int cur, best;
  histStreaks(m, 10, cur, best);
  CHECK(cur == 2 && best == 4);  // bugün henüz yok: dünden sayılır
  m[0] = 10;
  histStreaks(m, 10, cur, best);
  CHECK(cur == 3);

  group("YKS soru sekmesi ve odak modu");
  appOpen(&APP_YKS);
  yksSetTab(2);
  sqLoad();
  int before = sq.last[0];
  g_soru.clear();
  sqDers = 4;  // Kimya
  yksSoruTap(220, 120);  // +10
  yksSoruTap(40, 120);   // −1
  CHECK(sq.last[0] == before + 9 && sq.ders[4] >= 9);
  g_ms += 5000;
  yksTick();
  CHECK(g_soru.size() == 1 && g_soru[0].first == "Kimya" && g_soru[0].second == 9);
  {
    SoruLog back;
    prefs.begin("soru", true);
    CHECK(prefs.getBytes("g", &back, sizeof back) == sizeof back && back.last[0] == sq.last[0]);
    prefs.end();
  }
  yksSoruTap(250, 44);  // ders seçici
  CHECK(sqPick);
  yksSoruTap(222, 124 + 28 + 5);  // Biyoloji (satır 1, sütun 2)
  CHECK(!sqPick && sqDers == 5);
  yksSetTab(3);
  yksTap(100, 140);
  CHECK(yksHist);
  CHECK(yksBack() && !yksHist);

  group("YKS: deneme netleri");
  {
    uint8_t d = 0, y = 0;
    CHECK(!dnParseDY("32 5", 40, d, y) && d == 32 && y == 5);
    CHECK(!dnParseDY(" 15/3 ", 20, d, y) && d == 15 && y == 3);
    CHECK(!dnParseDY("12", 20, d, y) && d == 12 && y == 0);
    CHECK(!dnParseDY("", 20, d, y) && d == 0 && y == 0);
    CHECK(dnParseDY("18 3", 20, d, y) && dnParseDY("1 2 3", 40, d, y) && dnParseDY("a", 40, d, y) && dnParseDY("1234", 80, d, y));
    CHECK(dnFmt(294) == "73,5" && dnFmt(-5) == "-1,25" && dnFmt(160) == "40" && dnFmt(3) == "0,75" && dnFmt(0) == "0");
    Deneme e;
    CHECK(dnParseLine("2026-12-02;SOZ;20/2;8/1;5/0;9/2;10/0;11/1;6/0", e) && e.type == 3 && e.d[6] == 6 && e.y[3] == 2);
    CHECK(dnLine(e) == "2026-12-02;SOZ;20/2;8/1;5/0;9/2;10/0;11/1;6/0");
    CHECK(!dnParseLine("2026-12-02;TYT;41/0;1/1;1/1;1/1", e) && !dnParseLine("2026-12-02;XYZ;1/1", e) &&
          !dnParseLine("2026-12-02;TYT;1/1;1/1", e) && !dnParseLine("bozuk", e));
    int sum = 0;
    for (int t = 0; t < DN_NTYPES; t++) sum += dnTotalQs(t);
    CHECK(dnTotalQs(0) == 120 && dnTotalQs(1) == 80 && dnTotalQs(2) == 80 && dnTotalQs(3) == 80 && sum == 440);
  }
  {  // Mağaza'daki Lua uygulamasının kayıtları bir kez aktarılır, Lua dosyası kalır
    SD.remove(DN_FILE);
    for (const char* d : {"/daxen/uygulamalar", "/daxen/uygulamalar/veri", "/daxen/uygulamalar/veri/deneme"}) SD.mkdir(d);
    File f = SD.open(DN_LUA_FILE, FILE_WRITE);
    f.print("2026-11-01;TYT;30,4;12,2;25,5;10,3\n2026-11-08;AYT;20,6;7,2;6,1;8,2\nbozuk\n");
    f.close();
    dnType = 1;
    dnLoad();
    CHECK(SD.exists(DN_FILE) && SD.exists(DN_LUA_FILE) && dnList.size() == 1 && dnTotal4(dnList[0]) == 4 * 41 - 11);
    dnType = 0;
    dnLoad();
    CHECK(dnList.size() == 1 && dnList[0].date == "2026-11-01" && dnTotal4(dnList[0]) == 4 * 77 - 14);
    SD.remove(DN_LUA_FILE);
  }
  SD.remove(DN_FILE);
  dnType = 0;
  yksTap(100, YKS_SUM_Y + 4 * YKS_SUM_ROW + 10);  // Özet → Denemeler
  CHECK(yksDn && dnList.empty());
  yksTap(100, DN_BTN_Y + 10);  // Deneme ekle: testler sırayla
  CHECK(kbm.active && kbm.title.startsWith("TYT · Türkçe"));
  typePin("32 5");
  typePin("50 1");  // Sosyal 20 soru: aşıyor, yeniden sorulur
  CHECK(kbm.active && kbm.title.indexOf("Sosyal") >= 0);
  typePin("15/3");
  typePin("30 6");
  typePin("");  // Fen boş bırakıldı
  CHECK(!kbm.active && dnList.size() == 1 && dnTotal4(dnList[0]) == 294 && dnList[0].date == todayStr());
  CHECK(dnLast.startsWith("TYT 73,5 net"));
  yksTap(100, DN_BTN_Y + 10);
  typePin("35 2");
  typePin("16 2");
  typePin("33 4");
  kbmFinish(false);  // vazgeçildi: kaydedilmez
  CHECK(!kbm.active && dnList.size() == 1);
  yksTap(100, DN_BTN_Y + 10);
  for (const char* v : {"35 2", "16 2", "33 4", "14 2"}) typePin(v);
  CHECK(dnList.size() == 2 && dnTotal4(dnList[1]) == 382);
  shot("yks-denemeler");
  yksTap(12 + 10, DN_CH_Y + DN_CH_H - 4);  // ilk çubuk seçilir
  CHECK(dnSel == 0);
  yksTap(260, DN_BTN_Y + 10);  // Sil
  CHECK(ov.kind == OV_DIALOG);
  {
    auto cb = ov.cb;
    ov = Overlay();
    cb(1);
  }
  CHECK(dnList.size() == 1 && dnTotal4(dnList[0]) == 382 && [] {
          File f = SD.open(DN_FILE);
          String t = f ? f.readString() : String();
          if (f) f.close();
          return t;
        }().indexOf("32/5") < 0);
  {  // bozuk satır atlanır, öteki türler ayrı listelenir
    File f = SD.open(DN_FILE, FILE_APPEND);
    f.println("çöp satır");
    f.println("2026-11-30;SAY;30/5;10/2;9/1;8/3");
    f.close();
  }
  yksTap(12 + 1 * 59 + 20, HDR_H + 14);  // SAY
  CHECK(dnType == 1 && dnList.size() == 1 && dnList[0].line == 2 && dnLast.startsWith("SAY"));
  yksTap(12 + 3 * 59 + 20, HDR_H + 14);  // SÖZ: boş
  CHECK(dnType == 3 && dnList.empty());
  CHECK(yksBack() && !yksDn);
  // odak modu: oyunlar açılmaz, 3 saat sonra biter
  focusSet(true);
  appOpen(&APP_GAMES);
  CHECK(curApp == &APP_YKS);
  g_ms += FOCUS_MS + 1;
  shellTick();
  CHECK(!focusOn);
  appOpen(&APP_GAMES);
  CHECK(curApp == &APP_GAMES);
  appExit();
}

static void testLife() {
  group("Kahramanın gelişimi");
  {
    CHECK(heroLevel(0) == 1 && heroLevel(49) == 1 && heroLevel(50) == 2 && heroLevel(500) == 5 && heroLevel(2250) == 10);
    uint32_t xp0;
    {
      Lock l;
      heroLifeLoad();
      xp0 = hl.xp;
    }
    size_t n0 = notices.size();
    hlLevelUp = 0;
    heroAddXp((int)(heroNeed(heroLevel(xp0) + 1) - xp0), "test");
    CHECK(hlLevelUp == heroLevel(xp0) + 1 && notices.size() == n0 + 1);
    hlLevelUp = 0;
    int before = hl.xp;
    for (int i = 0; i < 8; i++) heroPetXp();
    CHECK((int)hl.xp - before <= 5);  // günde en çok 5 sevgi XP'si
    heroAddXp(0, "yok");
    heroAddXp(-3, "yok");
    CHECK(hlLevelUp == 0);
    // hazır adı yok; eski sürümün kendiliğinden koyduğu ad silinir, kullanıcının verdiği kalır
    auto reload = [](const char* saved) {
      prefs.begin("kedi", false);
      if (saved) prefs.putString("kad", saved);
      else prefs.remove("kad");
      prefs.end();
      hlLoaded = false;
      heroLifeLoad();
      return hl.name;
    };
    CHECK(reload(nullptr) == "" && reload("Poyraz") == "" && reload("Tosun") == "Tosun");
    auto rename = [](const char* v) {
      heroCardOpen();
      CHECK(ov.kind == OV_PANEL);
      ov.ptap(20, 220);
      CHECK(kbm.active);
      kbm.value = v;
      kbmFinish(true);
      return hl.name;
    };
    CHECK(rename(" Can ") == "Can" && rename("") == "");
    hlLoaded = false;
    heroLifeLoad();
    CHECK(hl.name == "");
    heroAddXp((int)(heroNeed(heroLevel(hl.xp) + 1) - hl.xp), "test");
    CHECK(notices.back().msg.startsWith("Kahramanın "));
    hlLevelUp = 0;
  }
}
