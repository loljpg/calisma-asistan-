#include <array>
#include <set>
// DAXEN VANE · birim testleri (bilgisayarda, gerçek yazılım koduyla).
// ./run.sh test bunları AddressSanitizer ve UndefinedBehaviorSanitizer ile derleyip çalıştırır.
#include "host_sys.h"
#include "core/calib.h"
#include "sys/ota_roots.h"
#include "market_sample.h"
#include "core/lrcjson.h"

#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>


static int g_fail = 0, g_pass = 0;
static std::string g_group;
#define CHECK(cond)                                                                          \
  do {                                                                                       \
    if (cond) g_pass++;                                                                      \
    else {                                                                                   \
      g_fail++;                                                                              \
      printf("  HATA %s:%d [%s] %s\n", __FILE__, __LINE__, g_group.c_str(), #cond);       \
    }                                                                                        \
  } while (0)
#define CHECK_NEAR(a, b, eps) CHECK(std::fabs((double)(a) - (double)(b)) <= (eps))

static void group(const char* g) {
  g_group = g;
  printf("· %s\n", g);
}

// ---------------------------------------------------------------------------
// Dokunmatik kalibrasyonu
// ---------------------------------------------------------------------------
static void testCalib() {
  group("dokunmatik kalibrasyonu");
  const int PX[9] = {24, 160, 296, 24, 160, 296, 24, 160, 296};
  const int PY[9] = {26, 26, 26, 120, 120, 120, 214, 214, 214};
  // Gerçek bir panele benzer ters dönüşüm: eksenler yer değiştirmiş, biri ters, 2° dönük
  auto rawOf = [](float x, float y, int& rx, int& ry, bool swap) {
    float ang = 2.0f * (float)M_PI / 180.f;
    float u = 3700 - x * 10.9f, v = 300 + y * 14.2f;  // ölçek ve ters eksen
    float ur = u * cosf(ang) - v * sinf(ang) + 60, vr = u * sinf(ang) + v * cosf(ang) - 40;
    rx = lroundf(swap ? vr : ur);
    ry = lroundf(swap ? ur : vr);
  };
  for (int swap = 0; swap < 2; swap++) {
    int rx[9], ry[9];
    for (int i = 0; i < 9; i++) rawOf(PX[i], PY[i], rx[i], ry[i], swap);
    TouchCal k;
    CalFit fit;
    CHECK(calSolve(rx, ry, PX, PY, 9, k, &fit));
    CHECK(fit.rms < 0.2f);
    // ayarda kullanılmayan noktalar da doğru eşlenmeli
    const int tx[4] = {92, 228, 5, 315}, ty[4] = {74, 168, 5, 235};
    for (int i = 0; i < 4; i++) {
      int a, b;
      rawOf(tx[i], ty[i], a, b, swap);
      float x, y;
      calApply(k, a, b, x, y);
      CHECK_NEAR(x, tx[i], 0.6);
      CHECK_NEAR(y, ty[i], 0.6);
    }
    // eski biçime dönüş ve geri: kabaca aynı eşleme (dönüklük kaybolur, birkaç piksel)
    bool sw;
    int x1, x2, y1, y2;
    calToLegacy(k, sw, x1, x2, y1, y2);
    CHECK(sw == (swap != 0));
    TouchCal L = calFromLegacy(sw, x1, x2, y1, y2);
    float x, y;
    calApply(L, rx[4], ry[4], x, y);
    CHECK_NEAR(x, 160, 6);
    CHECK_NEAR(y, 120, 6);
  }
  // gürültülü ölçüm: ±6 ham birim (~0,5 px) gürültüyle bile sapma 1 pikselin altında
  {
    int rx[9], ry[9];
    unsigned seed = 7;
    for (int i = 0; i < 9; i++) {
      rawOf(PX[i], PY[i], rx[i], ry[i], false);
      seed = seed * 1103515245 + 12345;
      rx[i] += (int)((seed >> 16) % 13) - 6;
      seed = seed * 1103515245 + 12345;
      ry[i] += (int)((seed >> 16) % 13) - 6;
    }
    TouchCal k;
    CalFit fit;
    CHECK(calSolve(rx, ry, PX, PY, 9, k, &fit));
    CHECK(fit.rms < 1.0f);
  }
  // hepsi aynı yere basılırsa çözüm reddedilir
  {
    int rx[9], ry[9];
    for (int i = 0; i < 9; i++) rx[i] = 2000, ry[i] = 2000 + (i & 1);
    TouchCal k;
    CHECK(!calSolve(rx, ry, PX, PY, 9, k));
  }
  // eski kayıt (varsayılan değerler) köşeleri doğru eşler
  {
    TouchCal L = calFromLegacy(false, 400, 3480, 520, 3520);
    float x, y;
    calApply(L, 400, 520, x, y);
    CHECK_NEAR(x, 20, 0.01);
    CHECK_NEAR(y, 20, 0.01);
    calApply(L, 3480, 3520, x, y);
    CHECK_NEAR(x, 300, 0.01);
    CHECK_NEAR(y, 220, 0.01);
  }
  int v[5] = {9, 1, 5, 1000, 4};
  CHECK(calMedian(v, 5) == 5);
}

// ---------------------------------------------------------------------------
// Satranç: perft (yasal hamle ağacının yaprak sayısı, bilinen değerler)
// ---------------------------------------------------------------------------
static uint64_t perft(const ChPos& p, int d) {
  std::vector<ChMove> mv;
  chLegal(p, mv);
  if (d == 1) return mv.size();
  uint64_t n = 0;
  for (auto& m : mv) {
    ChPos q;
    chMake(p, m, q);
    n += perft(q, d - 1);
  }
  return n;
}

// FEN'den konum (yalnızca testler için)
static bool fenPos(const char* fen, ChPos& p) {
  memset(&p, 0, sizeof p);
  p.ep = -1;
  int sq = 0;
  const char* s = fen;
  for (; *s && *s != ' '; s++) {
    if (*s == '/') continue;
    if (isdigit((unsigned char)*s)) {
      sq += *s - '0';
      continue;
    }
    int t = 0;
    switch (tolower(*s)) {
      case 'p': t = CP_P; break;
      case 'n': t = CP_N; break;
      case 'b': t = CP_B; break;
      case 'r': t = CP_R; break;
      case 'q': t = CP_Q; break;
      case 'k': t = CP_K; break;
      default: return false;
    }
    if (sq >= 64) return false;
    p.b[sq++] = isupper((unsigned char)*s) ? t : -t;
  }
  if (sq != 64 || *s != ' ') return false;
  s++;
  p.side = *s == 'w' ? 1 : -1;
  s += 2;
  for (; *s && *s != ' '; s++) {
    if (*s == 'K') p.castle |= 1;
    if (*s == 'Q') p.castle |= 2;
    if (*s == 'k') p.castle |= 4;
    if (*s == 'q') p.castle |= 8;
  }
  if (*s == ' ') s++;
  if (*s && *s != '-') p.ep = (8 - (s[1] - '0')) * 8 + (s[0] - 'a');
  return true;
}

static void testChess() {
  group("satranç kuralları (perft)");
  ChPos p;
  chInit(p);
  CHECK(perft(p, 1) == 20);
  CHECK(perft(p, 2) == 400);
  CHECK(perft(p, 3) == 8902);
  CHECK(perft(p, 4) == 197281);
  // "Kiwipete": rok, geçerken alma, terfi, açmaz hepsi bir arada
  ChPos k;
  CHECK(fenPos("r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", k));
  CHECK(perft(k, 1) == 48);
  CHECK(perft(k, 2) == 2039);
  CHECK(perft(k, 3) == 97862);
  // Konum 3: geçerken almayla açılan şah
  ChPos t;
  CHECK(fenPos("8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", t));
  CHECK(perft(t, 1) == 14);
  CHECK(perft(t, 2) == 191);
  CHECK(perft(t, 3) == 2812);
  CHECK(perft(t, 4) == 43238);
  // Konum 4: terfiler ve rok hakları
  ChPos f;
  CHECK(fenPos("r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", f));
  CHECK(perft(f, 1) == 6);
  CHECK(perft(f, 2) == 264);
  CHECK(perft(f, 3) == 9467);
  // motor: matı bir hamlede görür (Qh5xf7#)
  ChPos m;
  CHECK(fenPos("r1bqkb1r/pppp1ppp/2n2n2/4p2Q/2B1P3/8/PPPP1PPP/RNB1K1NR w KQkq - 4 4", m));
  int sc = 0;
  uint16_t best = chQuickBest(m, 3, 60000, sc);
  CHECK(CM_F(best) == 31 && CM_T(best) == 13 && sc > CH_MATE - 10);  // h5 → f7, mat
}

static void chTapSq(int sq) {
  int x, y;
  chSqCenter(sq, x, y);
  tap(x, y);
}
static int chSqOf(const char* n) { return (8 - (n[1] - '0')) * 8 + (n[0] - 'a'); }
static uint16_t chMv(const char* f, const char* t, int pr = 0) { return chM16(chSqOf(f), chSqOf(t), pr); }

static void testChessEngine() {
  group("satranç motoru: karma, notasyon, tekrar, mat");
  // Rastgele oyunlarda artımlı karma ve şah yeri baştan hesaplananla aynı
  srand(7);
  bool keyOk = true, kOk = true;
  for (int g = 0; g < 20; g++) {
    ChPos p;
    chInit(p);
    for (int i = 0; i < 120; i++) {
      std::vector<ChMove> lg;
      chLegal(p, lg);
      if (lg.empty()) break;
      ChPos n;
      chMake(p, lg[rand() % lg.size()], n);
      keyOk &= n.key == chHashFull(n);
      kOk &= n.ksq[0] == chKing(n, 1) && n.ksq[1] == chKing(n, -1);
      p = n;
    }
  }
  CHECK(keyOk && kOk);
  ChPos p;
  chInit(p);
  CHECK(chSan(p, chMv("e2", "e4")) == "e4" && chSan(p, chMv("g1", "f3")) == "Af3");
  CHECK(fenPos("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1", p));
  chFix(p);
  CHECK(chSan(p, chMv("e1", "g1")) == "O-O" && chSan(p, chMv("e1", "c1")) == "O-O-O");
  CHECK(chSan(p, chMv("a1", "d1")) == "Kd1" && chSan(p, chMv("a1", "a8")) == "Kxa8+");  // h1'in yolunu şah kesiyor
  CHECK(fenPos("4k3/8/8/8/8/8/R6R/4K3 w - - 0 1", p));
  chFix(p);
  CHECK(chSan(p, chMv("a2", "d2")) == "Kad2" && chSan(p, chMv("h2", "h8")) == "Kh8+");
  CHECK(fenPos("4k3/P7/8/8/8/8/8/4K3 w - - 0 1", p));
  chFix(p);
  CHECK(chSan(p, chMv("a7", "a8", CP_Q)) == "a8=V+");
  CHECK(fenPos("6k1/5ppp/8/8/8/8/8/R5K1 w - - 0 1", p));  // arka sıra matı
  chFix(p);
  CHECK(chSan(p, chMv("a1", "a8")) == "Ka8#");
  int sc = 0;
  uint16_t m = chQuickBest(p, 6, 50000, sc);
  CHECK(m == chMv("a1", "a8") && sc > CH_MATE - 5);
  // İki hamlede mat (Vh5-f7 değil: önce şah çekip sonra mat)
  CHECK(fenPos("r1b1kb1r/pppp1ppp/5q2/4n3/3KP3/2N3PN/PPP4P/R1BQ1B1R b kq - 0 1", p));
  chFix(p);
  m = chQuickBest(p, 8, 200000, sc);
  CHECK(sc > CH_MATE - 10);  // mat buldu
  // Pat ve yetersiz taş
  CHECK(fenPos("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1", p));
  chFix(p);
  std::vector<ChMove> lg;
  chLegal(p, lg);
  CHECK(lg.empty() && !chInCheck(p, p.side));
  CHECK(fenPos("8/8/4k3/8/8/2N5/8/4K3 w - - 0 1", p));
  CHECK(chInsufficient(p) && chEval(p) == 0);
  // Değerlendirme simetrik: renkleri değiştirilmiş konumda aynı değer
  CHECK(fenPos("r1bqkbnr/pppp1ppp/2n5/4p3/2B1P3/5N2/PPPP1PPP/RNBQK2R b KQkq - 3 3", p));
  ChPos mir;
  memset(&mir, 0, sizeof mir);
  for (int i = 0; i < 64; i++) mir.b[i ^ 56] = (int8_t)-p.b[i];
  mir.side = (int8_t)-p.side;
  mir.ep = -1;
  chFix(p);
  chFix(mir);
  CHECK(chEval(p) == chEval(mir));
  CHECK(chScoreStr(123) == "+1,2" && chScoreStr(-50) == "-0,5" && chScoreStr(CH_MATE - 3) == "+M2");
  CHECK(chWinPct(0) == 50 && chWinPct(300) > 70 && chWinPct(-300) < 30);
}

static void testChessUi() {
  group("satranç: büyük tahta, sürükleme, geri alma, ipucu, analiz, kayıt");
  homeShow();
  openApp(AID_GAMES);
  appOpenChild(&APP_CHESS);
  chLevel = 1;
  chHuman = 1;
  chNewGame();
  chDraw(true);
  step(40);
  CHECK(curApp == &APP_CHESS && APP_CHESS.full && chMvs.empty());
  chTapSq(chSqOf("a8"));  // sol üst kare: eskiden "geri" bölgesiydi; tam ekranda tahtanın karesi
  CHECK(curApp == &APP_CHESS && chSel == -1);
  chTapSq(chSqOf("e2"));
  CHECK(chSel == chSqOf("e2"));
  chTapSq(chSqOf("e4"));  // bas-oyna
  CHECK(chMvs.size() >= 1 && chMvs[0] == chMv("e2", "e4"));
  step(60);  // DAXEN yanıt verir (bilgisayarda süreç hemen biter)
  CHECK(chMvs.size() == 2 && chP.side == 1 && !chAiBusy);
  int x0, y0, x1, y1;
  chSqCenter(chSqOf("d2"), x0, y0);
  chSqCenter(chSqOf("d4"), x1, y1);
  drag(x0, y0, x1, y1);  // sürükle-bırak
  CHECK(chMvs.size() >= 3 && chMvs[2] == chMv("d2", "d4"));
  step(60);
  CHECK(chMvs.size() == 4 && chEvalOk);
  shot("a6-satranc-oyun");
  tap(CH_PX + 30, CH_BTN_Y + 10);  // Geri al: senin ve DAXEN'in son hamlesi
  CHECK(chMvs.size() == 2 && chP.side == 1);
  tap(CH_PX + 30, CH_BTN_Y + CH_BTN_GAP + 10);  // İpucu
  step(40);
  std::vector<ChMove> lg;
  chLegal(chP, lg);
  bool hintLegal = false;
  for (auto& m : lg) hintLegal |= chM16(m) == chHint;
  CHECK(chHint && hintLegal);
  shot("a7-satranc-ipucu");
  // Kayıt: kapatıp açınca hamleler ve geri alma yerinde
  uint64_t key = chP.key;
  size_t n = chMvs.size();
  chSave();
  chLoaded = false;
  chP = ChPos();
  chLoad();
  CHECK(chP.key == key && chMvs.size() == n && chKeyHist.size() == n);
  // Seviye seçimi
  tap(CH_PX + 50, 14);
  CHECK(ov.kind == OV_MENU && ov.opts.size() == 4 && ov.opts[3] == "İmkansız");
  {
    auto cb = ov.cb;
    ov = Overlay();
    cb(3);
  }
  CHECK(chLevel == 3);
  chLevel = 2;
  // Bir hata yapıp analiz: vezir boşa
  chNewGame();
  chThinkReq = false;
  for (const char* mv : {"e2e4", "e7e5", "d1h5", "b8c6", "h5f7", "e8f7", "g1f3", "d7d6"}) {
    char a[3] = {mv[0], mv[1], 0}, b[3] = {mv[2], mv[3], 0};
    CHECK(chPlay(chMv(a, b)));
  }
  chDraw(true);
  tap(CH_PX + 30, CH_BTN_Y + 2 * CH_BTN_GAP + 10);  // Analiz
  step(400);
  CHECK(chMode == 2 && chAnDone == (int)chMvs.size() + 1);
  // Vxf7 büyük hata olarak bulunur ve ilk o gösterilir
  CHECK(chAnPly == 4 && chAnLoss(4) > 22 && chArrow1 == chMv("h5", "f7") && chArrow2 && chArrow2 != chArrow1);
  shot("a8-satranc-analiz");
  tap(CH_PX + CH_PW - 10, CH_BTN_Y + 2 * CH_BTN_GAP + 10);  // sonraki hamle
  CHECK(chAnPly == 5);
  chTapSq(chSqOf("a1"));  // tahtanın solu: önceki
  CHECK(chAnPly == 4);
  tap(CH_PX + 30, CH_BTN_Y + 3 * CH_BTN_GAP + 10);  // Oyuna dön
  CHECK(chMode == 0 && chShowPos == nullptr);
  // Görünüm: İmkansız düşünürken (derinlik, konum sayısı) ve şah
  chNewGame();
  chThinkReq = false;
  for (const char* mv : {"e2e4", "e7e5", "f1c4", "b8c6", "d1h5", "g8f6"}) {
    char a[3] = {mv[0], mv[1], 0}, b[3] = {mv[2], mv[3], 0};
    chPlay(chMv(a, b));
  }
  chLevel = 3;
  chDraw(true);
  chPlay(chMv("h5", "f7"));  // mat
  chLastFrom = chSqOf("h5");
  chLastTo = chSqOf("f7");
  chEvalW = CH_MATE;
  chEvalOk = true;
  chDraw(true);
  CHECK(chOver && chMsg == "Mat! Kazandın");
  shot("a9-satranc-mat");
  chUndo();
  chDraw(true);
  chAiBusy = true;
  chJob = CJ_MOVE;
  chInfoDepth = 9;
  chInfoNodes = 1400000;
  chP.side = -1;
  chDrawPanel();
  shot("a10-satranc-dusunuyor");
  chAiBusy = false;
  chJob = CJ_NONE;
  chLevel = 2;
  // Tekrar: atlar gidip gelince üçüncüde berabere
  chNewGame();
  chThinkReq = false;
  for (int r = 0; r < 2; r++)
    for (const char* mv : {"g1f3", "g8f6", "f3g1", "f6g8"}) {
      char a[3] = {mv[0], mv[1], 0}, b[3] = {mv[2], mv[3], 0};
      chPlay(chMv(a, b));
    }
  chUpdateStatus();
  CHECK(chOver && chMsg == "Berabere: üç kez tekrar");
  // Önceki sürümün kaydından (yalnız konum) devam
  {
    uint8_t pack[70];
    ChPos q;
    chInit(q);
    memcpy(pack, q.b, 64);
    pack[64] = 0;
    pack[65] = 15;
    pack[66] = 0xFF;
    pack[67] = 2;
    pack[68] = 1;
    pack[69] = 0xC5;
    Preferences pr;
    pr.begin("chess", false);
    pr.remove("g");
    pr.putBytes("p", pack, sizeof pack);
    pr.end();
  }
  chLoaded = false;
  chLoad();
  CHECK(chP.side == -1 && chLevel == 2 && chMvs.empty() && chStart.side == -1);
  chNewGame();
  chDraw(true);
  tap(CH_PX + 4, 12);  // ‹: oyunlar listesine
  CHECK(curApp == &APP_GAMES && chCtx == nullptr);
  homeShow();
}

// ---------------------------------------------------------------------------
// Hesap makinesi
// ---------------------------------------------------------------------------
static void testCalc() {
  group("hesap makinesi");
  struct C {
    const char* e;
    double v;
  } ok[] = {
      {"2+3×4", 14},      {"(2+3)×4", 20},   {"2^10", 1024},     {"10÷4", 2.5},      {"−3+5", 2},
      {"√16", 4},         {"2π", 2 * M_PI},  {"sin(30)", 0.5},   {"cos(60)", 0.5},   {"2(3+4)", 14},
      {"1,5+1,5", 3},     {"(3", 3},         {"-2^2", -4},       {"3-2-1", 0},       {"2^3^2", 512},
  };
  calcDeg = true;
  for (auto& c : ok) {
    double r = 0;
    bool good = calcEval(c.e, r);
    if (!good || std::fabs(r - c.v) > 1e-9) printf("    %s → %s %.12g (beklenen %.12g)\n", c.e, good ? "=" : "hata", r, c.v);
    CHECK(good && std::fabs(r - c.v) <= 1e-9);
  }
  const char* bad[] = {"2+", "1÷0", "√(-1)", "×2", ")"};  // açık kalan parantez kendiliğinden kapanır
  for (auto e : bad) {
    double r;
    bool good = calcEval(e, r);
    if (good) printf("    %s hata vermeliydi (= %g)\n", e, r);
    CHECK(!good);
  }
  CHECK(calcFmt(2.5) == "2,5");
  CHECK(calcFmt(1.0 / 3) == "0,3333333333" || calcFmt(1.0 / 3).startsWith("0,333333"));
}

// ---------------------------------------------------------------------------
// Türkçe metin yardımcıları
// ---------------------------------------------------------------------------
static void testText() {
  group("Türkçe metin");
  CHECK(trUpper("istanbul ılık") == "İSTANBUL ILIK");
  CHECK(trLower("IŞIK İzmir") == "ışık izmir");
  CHECK(utf8Count("çğıöşü") == 6);
  CHECK(safeName("a/b\\c:d") != "a/b\\c:d");
  CHECK(baseName("/Muzik/Sezen Aksu/Firuze.mp3") == "Firuze.mp3");
  CHECK(dirName("/Muzik/Sezen Aksu/Firuze.mp3") == "/Muzik/Sezen Aksu");
  CHECK(extOf("Şarkı.MP3") == "mp3");
  CHECK(joinPath("/", "a") == "/a");
  CHECK(joinPath("/x", "a") == "/x/a");
  CHECK(fmtMs(65000) == "1:05");
}

// ---------------------------------------------------------------------------
// Sudoku: üretilen bulmacanın tek çözümü olmalı ve çözüm geçerli olmalı
// ---------------------------------------------------------------------------
static void testSudoku() {
  group("sudoku üretici");
  for (int level = 0; level < 3; level++) {
    sdkNew(level);
    uint8_t g[81];
    memcpy(g, sdkGiven, 81);
    CHECK(sdkSolve(g, 2, false) == 1);
    bool valid = true;
    for (int i = 0; i < 81; i++) {
      int v = sdkSol[i];
      if (v < 1 || v > 9) valid = false;
      uint8_t t = sdkSol[i];
      sdkSol[i] = 0;
      if (!sdkOk(sdkSol, i, t)) valid = false;
      sdkSol[i] = t;
      if (sdkGiven[i] && sdkGiven[i] != sdkSol[i]) valid = false;
    }
    CHECK(valid);
  }
}

// ---------------------------------------------------------------------------
// Lua: arabirim ve kum havuzu
// ---------------------------------------------------------------------------
static void testLua() {
  group("Lua uygulamaları");
  luaScanned = false;
  int n = luaAppCount();
  CHECK(n >= 5);  // örnekler yazıldı
  // geçici bir uygulama: arabirimin her parçası, kum havuzu dışına çıkma denemesi hata vermeli
  FILE* f = fopen((g_sdroot + "/daxen/uygulamalar/test_api.lua").c_str(), "w");
  fputs(
      "-- ad: Test\n"
      "local ok = true\n"
      "function baslat()\n"
      "  assert(ekran.en == 320 and ekran.boy == 240)\n"
      "  assert(dosya.yaz('a.txt', 'merhaba'))\n"
      "  assert(dosya.oku('a.txt') == 'merhaba')\n"
      "  dosya.ekle('a.txt', '!')\n"
      "  assert(dosya.oku('a.txt') == 'merhaba!')\n"
      "  ayar.kaydet('k', 42)\n"
      "  assert(ayar.al('k') == '42')\n"
      "  assert(not pcall(dosya.oku, '../sir.txt'))\n"
      "  assert(not pcall(dosya.oku, 'x/y'))\n"
      "  assert(io == nil and os == nil and dofile == nil and loadfile == nil)\n"
      "  assert(math.floor(7 / 2) == 3 and 7 // 2 == 3)\n"
      "  ekran.yazi('x', 10.5, 40.5)\n"  // ondalıklı koordinat hata vermez
      "  sistem.bildir('tamam')\n"
      "end\n"
      "function ciz() ekran.temizle() end\n",
      f);
  fclose(f);
  luaScanned = false;
  int idx = -1;
  for (int i = 0; i < luaAppCount(); i++)
    if (luaAppLabel(i) == "Test") idx = i;
  CHECK(idx >= 0);
  if (idx >= 0) {
    luaAppOpen(idx);
    CHECK(ov.kind == OV_DIALOG && ov.msg.indexOf("eski uygulama") >= 0);  // ilk açılışta izin sorulur
    ov.cb(1);
    ov = Overlay();
    shellTick();
    CHECK(!luaHasError());
    if (luaHasError()) printf("    Lua hatası: %s\n", luaErr.c_str());
    appExit();
  }
  // söz dizimi hatası: dosya adı ve satır numarası gösterilir
  f = fopen((g_sdroot + "/daxen/uygulamalar/test_hata.lua").c_str(), "w");
  fputs("-- ad: Hata\nfunction ciz()\n  ekran.temizle(\nend\n", f);
  fclose(f);
  luaScanned = false;
  for (int i = 0; i < luaAppCount(); i++)
    if (luaAppLabel(i) == "Hata") idx = i;
  luaOpenOk(idx);
  shellTick();
  CHECK(luaHasError());
  CHECK(luaErr.indexOf("test_hata.lua:") >= 0);
  appExit();
  remove((g_sdroot + "/daxen/uygulamalar/test_hata.lua").c_str());

  group("Lua manifesti ve izinler");
  CHECK(luaParsePerms("ekran, Dosya ,bluetooth,uçak") == (LP_EKRAN | LP_DOSYA) && luaParsePerms("") == 0);  // bilinmeyen izin yok sayılır
  CHECK(luaPermText(LP_EKRAN | LP_LED | LP_WIFI) == "ekran, led, wifi" && luaPermText(0) == "hiçbiri");
  LuaAppInfo m;
  for (const char* l : {"-- ad: Radar", "-- surum: 2.0.1", "-- izin: ekran, wifi", "-- arkaplan: hayır", "-- bir not: yok"}) luaParseHeader(m, l);
  CHECK(m.name == "Radar" && m.ver == "2.0.1" && m.perm == (LP_EKRAN | LP_WIFI) && m.manifest && !m.bg);
  CHECK(LuaAppInfo().perm == LP_ESKI && !LuaAppInfo().manifest);
  // yalnız ekran izni olan uygulama: led ve dosya hata verir, günlüğe yazılır; load yalnız metin
  auto writeApp = [](const char* name, const char* body) {
    FILE* w = fopen((g_sdroot + "/daxen/uygulamalar/" + name).c_str(), "w");
    fputs(body, w);
    fclose(w);
  };
  writeApp("test_izin.lua",
           "-- ad: İzin\n-- izin: ekran\n"
           "function baslat()\n"
           "  local ok, e = pcall(sistem.led, 1, 2, 3)\n"
           "  assert(not ok and e:find('izin yok: led'))\n"
           "  ok, e = pcall(dosya.yaz, 'a.txt', 'x')\n"
           "  assert(not ok and e:find('izin yok: dosya'))\n"
           "  assert(not pcall(wifi.durum) and not pcall(wifi.tara) and bluetooth == nil)\n"
           "  assert(load('return 1 + 1')() == 2)\n"
           "  local f, err = load(string.dump(function() return 1 end))\n"
           "  assert(f == nil and err:find('binary'))\n"
           "  sistem.gunluk('merhaba günlük')\n"
           "  sistem.led(0, 0, 0)\n"
           "end\n");
  luaScanned = false;
  int ti = -1;
  for (int i = 0; i < luaAppCount(); i++)
    if (luaAppLabel(i) == "İzin") ti = i;
  CHECK(ti >= 0);
  luaAppOpen(ti);
  CHECK(ov.kind == OV_DIALOG && ov.msg.indexOf("ekran") >= 0 && ov.msg.indexOf("eski") < 0);
  ov = Overlay();  // vazgeçildi: uygulama açılmaz, onay kaydedilmez
  CHECK(curApp != &APP_LUA && luaApproval(luaApps[ti].path) == 0);
  luaOpenOk(ti);
  shellTick();
  CHECK(luaHasError() && luaErr.indexOf("izin yok: led") >= 0);
  appExit();
  std::vector<String> lg;
  tlLogTail(luaDataDirOf(luaApps[ti].path) + "/gunluk.txt", 5, lg);
  CHECK(lg.size() == 2 && lg[0].indexOf("uygulama: merhaba günlük") >= 0 && lg[1].indexOf("hata: ") >= 0 && lg[1].indexOf("izin yok: led") >= 0);
  luaAppOpen(ti);  // onaylı ve değişmedi: pencere yok
  CHECK(ov.kind == OV_NONE && curApp == &APP_LUA);
  appExit();
  writeApp("test_izin.lua", "-- ad: İzin\n-- izin: ekran, led\nfunction baslat() sistem.led(0, 0, 0) end\n");
  luaScanned = false;
  luaAppCount();
  luaAppOpen(ti);  // dosya değişti: yeniden sorulur
  CHECK(ov.kind == OV_DIALOG && ov.msg.startsWith("Uygulama değişmiş"));
  ov.cb(1);
  ov = Overlay();
  shellTick();
  CHECK(!luaHasError());
  appExit();
  // wifi okuma ve çevredeki erişim noktaları
  writeApp("test_radar.lua",
           "-- ad: Radar\n-- izin: ekran, wifi\n"
           "function baslat()\n"
           "  local w = wifi.durum()\n"
           "  assert(w.bagli and w.ag == 'EvAgi' and w.sinyal < 0)\n"
           "  assert(wifi.tara() and not wifi.suruyor())\n"
           "  local c = wifi.aglar()\n"
           "  assert(#c == 3 and c[1].ad == 'EvAgi' and c[1].sinyal == -54 and c[1].kanal == 6)\n"
           "  assert(c[3].ad == '' and c[2].adres == '20:21:22:23:24:25')\n"
           "end\n");
  luaScanned = false;
  for (int i = 0; i < luaAppCount(); i++)
    if (luaAppLabel(i) == "Radar") ti = i;
  luaOpenOk(ti);
  shellTick();
  CHECK(!luaHasError());
  if (luaHasError()) printf("    Lua hatası: %s\n", luaErr.c_str());
  appExit();

  group("Lua yönetimi (terminal)");
  CmdOut lo = termExec("lua list");
  bool seen = false;
  for (auto& l : lo.lines) seen |= l == "Radar · ekran, wifi · onaylı";
  CHECK(seen);
  lo = termExec("lua info radar");
  CHECK(lo.lines[0] == "Ad: Radar" && lo.lines[3] == "İzinler: ekran, wifi" && lo.lines[4] == "Onay: verildi");
  CHECK(termExec("lua info yok").lines[0].startsWith("Böyle bir Lua"));
  CHECK(termExec("lua log izin 1").lines.size() == 1);
  CHECK(termExec("lua remove radar").lines[0] == "Bu komut geliştirici yetkisi ister (açmak için: dev)");
  // kaldırma: onay penceresi, dosya silinir, veri klasörü kalır
  luaScanned = false;
  luaAppCount();
  for (int i = 0; i < luaAppCount(); i++)
    if (luaAppLabel(i) == "İzin") ti = i;
  String ip = luaApps[ti].path;
  luaRemoveAsk(ti);
  CHECK(ov.kind == OV_DIALOG);
  ov.cb(1);
  ov = Overlay();
  CHECK(!SD.exists(ip) && SD.exists(luaDataDirOf(ip) + "/gunluk.txt") && luaApproval(ip) == 0);
  // başka klasördeki .lua dosyası yüklenir
  FILE* w = fopen((g_sdroot + "/indirilen.lua").c_str(), "w");
  fputs("-- ad: İndirilen\n", w);
  fclose(w);
  openFileWith("/indirilen.lua");
  CHECK(ov.kind == OV_MENU && ov.opts.size() == 2);
  ov.cb(1);
  ov = Overlay();
  CHECK(SD.exists(LUA_APPS_DIR "/indirilen.lua"));
  remove((g_sdroot + "/indirilen.lua").c_str());
  remove((g_sdroot + "/daxen/uygulamalar/indirilen.lua").c_str());
  remove((g_sdroot + "/daxen/uygulamalar/test_radar.lua").c_str());
  remove((g_sdroot + "/daxen/uygulamalar/test_api.lua").c_str());

  group("küçük sscanf (kütüphane yerine)");
  unsigned ma = 9, mi = 9, pa = 9;
  CHECK(miniScan("1.2.0", "%u.%u.%u", &ma, &mi, &pa) == 3 && ma == 1 && mi == 2 && pa == 0);  // eş yaşam sürümü
  CHECK(miniScan("v12.30.7x", "v%u.%u.%u", &ma, &mi, &pa) == 3 && ma == 12 && mi == 30 && pa == 7);
  CHECK(miniScan("1.x.0", "%u.%u.%u", &ma, &mi, &pa) == 1);
  uint8_t hb[3] = {0};
  CHECK(miniScan("a1:0B:ff", "%2hhx:%2hhx:%2hhx", &hb[0], &hb[1], &hb[2]) == 3 && hb[0] == 0xa1 && hb[1] == 0x0b && hb[2] == 0xff);
  int sd = 0;
  unsigned short hs = 0;
  CHECK(miniScan("  -42 ve 65535", "%d ve %hu", &sd, &hs) == 2 && sd == -42 && hs == 65535);
  CHECK(miniScan("", "%u", &ma) == 0 && miniScan("12345", "%3u", &ma) == 1 && ma == 123);
  // saat dilimi çözümlemesi (tzset'in biçimleri): C kütüphanesinin sscanf'iyle aynı sonuç
  struct TzCase {
    const char* fmt;
    const char* in;
  } tz[] = {{"%10[-+0-9A-Za-z]%n", "+03>-3"},  {"%10[-+0-9A-Za-z]%n", "MESZ+0330>"}, {"%10[A-Za-z]%n", "CET-1CEST"},
            {"%10[A-Za-z]%n", "ABCDEFGHIJKLM5"}, {"%10[A-Za-z]%n", "5X"},           {"%hu%n:%hu%n:%hu%n", "3"},
            {"%hu%n:%hu%n:%hu%n", "3:30"},       {"%hu%n:%hu%n:%hu%n", "10:05:59,M3"}, {"M%hu%n.%hu%n.%hu%n", "M3.5.0/3"},
            {"M%hu%n.%hu%n.%hu%n", "J60"},        {"/%hu%n:%hu%n:%hu%n", "/3,M10"},     {"%hu%n:%hu%n:%hu%n", ""}};
  bool same = true;
  for (auto& c : tz) {
    char b1[16] = {0}, b2[16] = {0};
    int n1 = -9, n2 = -9, m1 = -9, m2 = -9, k1 = -9, k2 = -9;
    unsigned short h1[3] = {0}, h2[3] = {0};
    int r1, r2;
    if (c.fmt[1] == '1') {  // %10[…]%n
      r1 = miniScan(c.in, c.fmt, b1, &n1);
      r2 = sscanf(c.in, c.fmt, b2, &n2);
    } else {
      r1 = miniScan(c.in, c.fmt, &h1[0], &n1, &h1[1], &m1, &h1[2], &k1);
      r2 = sscanf(c.in, c.fmt, &h2[0], &n2, &h2[1], &m2, &h2[2], &k2);
    }
    bool ok = (r1 == r2 || (r1 == 0 && r2 == -1)) && !strcmp(b1, b2) && !memcmp(h1, h2, sizeof h1) && n1 == n2 && m1 == m2 && k1 == k2;
    if (!ok) printf("    fark: \"%s\" \"%s\": %d/%d %s/%s n %d/%d\n", c.fmt, c.in, r1, r2, b1, b2, n1, n2);
    same &= ok;
  }
  CHECK(same);

  group("varlık paketi ve yazı tipleri");
  CHECK(crc32Upd(0, (const uint8_t*)"123456789", 9) == 0xCBF43926u);
  CHECK(crc32Upd(crc32Upd(0, (const uint8_t*)"1234", 4), (const uint8_t*)"56789", 5) == 0xCBF43926u);
  CHECK(packOk);
  {
    uint32_t off, len;
    CHECK(packFind("f/sm", off, len) && len > 1000 && off % 4 == 0);
    CHECK(packFind("gizli/vane.lua", off, len) || packFind("logo/l", off, len));
    CHECK(!packFind("yok/boyle", off, len));
    CHECK(packCopy("lua/zar.lua", "/zar-kopya.lua") && SD.open("/zar-kopya.lua").size() > 50);
    SD.remove("/zar-kopya.lua");
  }
  // genişlikler TFT_eSPI'nin .vlw ile ölçtüğüyle aynı (yerleşim değişmesin)
  {
    static const char* const VLW[5] = {"F_XS", "F_SM", "F_MD", "F_LG", "F_XL"};
    const Font fs[5] = {F_XS, F_SM, F_MD, F_LG, F_XL};
    const char* words[] = {"Merhaba", "çğıöşüÇĞİÖŞÜ", "0123456789:", "DAXEN", "Ağ/Bluetooth", "%42", "12:05"};
    std::string dir = std::string(__FILE__);
    dir = dir.substr(0, dir.rfind('/')) + "/../../assets/fonts/";
    bool same = true;
    for (int i = 0; i < 5; i++) {
      FILE* fp = fopen((dir + VLW[i] + ".vlw").c_str(), "rb");
      CHECK(fp != nullptr);
      if (!fp) continue;
      std::vector<uint8_t> v(1 << 20);
      v.resize(fread(v.data(), 1, v.size(), fp));
      fclose(fp);
      TFT_eSPI t(320, 240);
      t.loadFont(v.data());
      for (const char* w : words) {
        if (i == 3 && (w[0] < '0' || w[0] > '9') && w[0] != '%') continue;  // F_LG yalnız rakam
        if (i == 4 && (w[0] < '0' || w[0] > '9')) continue;                // F_XL yalnız rakam
        int a = t.textWidth(w), b = fontWidth(fs[i], w);
        if (a != b) printf("    %s \"%s\": vlw %d, paket %d\n", VLW[i], w, a, b);
        same &= a == b;
      }
    }
    CHECK(same);
    printf("    satır yükseklikleri: %d %d %d %d %d\n", fontHeight(F_XS), fontHeight(F_SM), fontHeight(F_MD), fontHeight(F_LG), fontHeight(F_XL));
    CHECK(fontHeight(F_MD) > fontHeight(F_SM) && fontHeight(F_XL) > 40);
  }
  // glif önbelleği: açıkken aynı çizim, SD'den okuma yok; dolunca baştan dolar; kapanınca bellek geri
  {
    auto snap = [](std::vector<uint16_t>& v) {
      v.clear();
      for (int y = 0; y < 60; y++)
        for (int x = 0; x < 200; x++) v.push_back(tft.readPixel(x, y));
    };
    const char* sm = "12,34 ms ×1,7e+03 %44";
    std::vector<uint16_t> a1, a2, a3;
    tft.fillRect(0, 0, 320, 240, 0);
    text(sm, 4, 4, F_SM, C_TEXT, 0), text(sm, 4, 30, F_XS, C_ACC, 0);
    snap(a1);
    // glif önbelleği hep açık: ikinci çizim SD'ye inmez, görüntü aynı kalır
    CHECK(gcInit() && gcCap == 16 * 1024);
    gcClear();
    uint32_t m0 = gcMiss, h0 = gcHits;
    tft.fillRect(0, 0, 320, 240, 0);
    text(sm, 4, 4, F_SM, C_TEXT, 0), text(sm, 4, 30, F_XS, C_ACC, 0);
    snap(a2);
    uint32_t m1 = gcMiss;
    tft.fillRect(0, 0, 320, 240, 0);
    text(sm, 4, 4, F_SM, C_TEXT, 0), text(sm, 4, 30, F_XS, C_ACC, 0);  // hepsi önbellekten
    snap(a3);
    CHECK(m1 - m0 > 20 && gcMiss == m1 && gcHits - h0 >= m1 - m0 && a1 == a2 && a2 == a3);
    // halka defalarca dolup taşar: eski kayıtlar geçersiz sayılır, çizim yine doğru (küçük halkayla)
    uint32_t cap0 = gcCap;
    gcCap = 3000;
    gcClear();
    for (int i = 0; i < 6; i++) {
      text("abcçdefgğhıijklmnoöprsştuüvyzABCÇDEFGĞHIİJKLMNOÖPRSŞTUÜVYZ", 0, 100, F_MD, C_TEXT, 0);
      text("0123456789", 0, 140, F_XL, C_TEXT, 0);
    }
    CHECK(gcTotal > 4 * gcCap);
    tft.fillRect(0, 0, 320, 240, 0);
    text(sm, 4, 4, F_SM, C_TEXT, 0), text(sm, 4, 30, F_XS, C_ACC, 0);
    snap(a3);
    CHECK(a1 == a3);
    gcCap = cap0;
    gcClear();
  }
  // paket yoksa ya da bozuksa: yerleşik yazı (yalnız ASCII), çizim çökmez
  {
    std::vector<uint8_t> keep;
    {
      File f = SD.open(ASSET_PATH);
      keep.resize(f.size());
      f.read(keep.data(), keep.size());
    }
    std::vector<uint8_t> bad = keep;
    bad[0] = 'X';
    File w = SD.open(ASSET_PATH, FILE_WRITE);
    w.write(bad.data(), bad.size());
    w.close();
    CHECK(!packOpen() && !packOk);
    CHECK(fontAscii("Çığ öşü İz") == "Cig osu Iz");
    CHECK(fontWidth(F_MD, "çay") == 3 * 6 * 2 && fontWidth(F_SM, "ab") == 12);
    tft.fillRect(0, 0, 320, 240, 0);
    text("Ağ ayarı", 10, 10, F_MD, C_TEXT, C_BG);
    DRAW_LOGO(LOGO_L, 40, 60);
    int ink = 0;
    for (int y = 0; y < 40; y++)
      for (int x = 0; x < 120; x++) ink += tft.readPixel(x, y) != 0;
    CHECK(ink > 20);  // yerleşik yazıyla bir şey çizildi
    uint32_t off, len;
    CHECK(!packFind("f/sm", off, len) && !packCopy("lua/zar.lua", "/zar-kopya.lua"));
    w = SD.open(ASSET_PATH, FILE_WRITE);
    w.write(keep.data(), keep.size() - 4);  // eksik dosya
    w.close();
    CHECK(!packOpen());
    w = SD.open(ASSET_PATH, FILE_WRITE);
    w.write(keep.data(), keep.size());
    w.close();
    CHECK(packOpen() && fontWidth(F_MD, "çay") != 36);
  }
  // örnekler SD'de, rehber yeni sürüm
  File g = SD.open(LUA_APPS_DIR "/REHBER.txt");
  CHECK(g && g.readString().indexOf("-- izin:") >= 0);
}

// ---------------------------------------------------------------------------
// Çekirdek: süreç tablosu
// ---------------------------------------------------------------------------
static int g_svcRuns = 0;
static void testKernel() {
  group("çekirdek");
  int before = 0;
  for (auto& p : kProcs)
    if (p.used) before++;
  int pid = kService("test", 10, []() { g_svcRuns++; });
  CHECK(pid > 0);
  Proc* p = kFind(pid);
  CHECK(p && p->kind == PK_SERVICE && p->period == 10);
  int t = kSpawn("test-görev", [](Proc* pr) { kAddBusy(pr, 1500); }, 4096, true);
  CHECK(t > 0 && !kAlive(t));  // önizlemede eşzamanlı çalışır ve biter
  kSetPeriod("test", 4);  // geçici hızlandırma, 0 ile kayıttaki değere döner
  CHECK(p->period == 4 && p->period0 == 10);
  kSetPeriod("test", 0);
  CHECK(p->period == 10);
  kKill(pid);                  // servisler sonlandırılamaz
  CHECK(!kFind(pid)->killReq);
  p->used = false;  // temizlik
  int after = 0;
  for (auto& q : kProcs)
    if (q.used) after++;
  CHECK(after <= before + 1);
}

// ---------------------------------------------------------------------------
// Kalıcı ayar geçişleri (core/migrate.h)
// ---------------------------------------------------------------------------
static void testMigrate() {
  group("ayar geçişleri");
  Preferences p;
  // Müzik yazılımının bıraktığı kayıtlar ve korunması gereken bir kullanıcı ayarı
  p.begin("mus", false);
  p.putInt("vol", 12);
  p.putString("hp", "00:11:22:33:44:55");
  p.end();
  p.begin("mus2", false);
  p.putString("lbl", "app1");
  p.end();
  p.begin("cs", false);
  p.remove("mig");
  p.putBool("getmus", true);
  p.putBool("mdl", true);
  p.putBool("inv2", true);
  p.putString("btok", "abc");
  p.putBool("bleoff", true);
  p.end();
  CHECK(storeMigrate(p) == STORE_MIG && STORE_MIG == 2);
  p.begin("mus", true);
  CHECK(!p.isKey("vol") && !p.isKey("hp"));
  p.end();
  p.begin("mus2", true);
  CHECK(!p.isKey("lbl"));
  p.end();
  p.begin("cs", true);
  CHECK(!p.isKey("getmus") && !p.isKey("mdl") && !p.isKey("btok") && !p.isKey("bleoff"));
  CHECK(p.getBool("inv2", false));  // kullanıcı ayarı kalır
  CHECK(p.getInt("mig", 0) == STORE_MIG);
  p.end();
  // İkinci açılışta hiçbir şey silinmez
  p.begin("mus", false);
  p.putInt("vol", 3);
  p.end();
  CHECK(storeMigrate(p) == STORE_MIG);
  p.begin("mus", true);
  CHECK(p.getInt("vol", 0) == 3);
  p.end();
}

// ---------------------------------------------------------------------------
// Sistem günlüğü halkası (core/log.h)
// ---------------------------------------------------------------------------
static void testLog() {
  group("günlük halkası");
  LogRing r;
  CHECK(logTail(r, 10).empty());
  logPut(r, "1 a: bir");
  logPut(r, "2 a: iki\nyarım");  // satır içi yeni satır boşluk olur
  auto t = logTail(r, 10);
  CHECK(t.size() == 2 && t[0] == "1 a: bir" && t[1] == "2 a: iki yarım");
  CHECK(logTail(r, 1).size() == 1 && logTail(r, 1)[0] == "2 a: iki yarım");
  // Halka defalarca dolar: dönen her satır tam olmalı, en sonuncusu en yenisi
  char line[64];
  for (int i = 0; i < 500; i++) {
    snprintf(line, sizeof line, "%5d test: satır %d son", i, i);
    logPut(r, line);
  }
  t = logTail(r, 1000);
  bool whole = !t.empty();
  for (auto& x : t) whole = whole && x.startsWith("  ") && x.indexOf("test: satır") > 0 && x.endsWith(" son");
  CHECK(whole);
  CHECK(t.back() == "  499 test: satır 499 son");
  CHECK(t.size() > 40 && t.size() < LOG_RING / 20);
  // Uzun satır kısaltılır
  String uzun;
  for (int i = 0; i < 300; i++) uzun += 'x';
  logPut(r, uzun.c_str());
  CHECK(logTail(r, 1)[0].length() == LOG_LINE_MAX);
  CHECK(r.used == LOG_RING && r.lines == 503);
}

// ---------------------------------------------------------------------------
// Güncelleme kök paketi (sys/ota_roots.h): kartın ikili aramasıyla her kök bulunmalı
// ---------------------------------------------------------------------------
static void testOtaRoots() {
  group("güncelleme kök paketi");
  const uint8_t* b = OTA_ROOTS;
  size_t n = (b[0] << 8) | b[1];
  CHECK(n == OTA_ROOTS_N && n >= 6);
  std::vector<const uint8_t*> crts;  // esp_crt_bundle_init ile aynı ayrıştırma
  const uint8_t* cur = b + 2;
  for (size_t i = 0; i < n; i++) {
    crts.push_back(cur);
    size_t nl = cur[0] << 8 | cur[1], kl = cur[2] << 8 | cur[3];
    cur += 4 + nl + kl;
  }
  CHECK((size_t)(cur - b) == sizeof(OTA_ROOTS));  // artık bayt yok
  bool sorted = true, found = true;
  for (size_t i = 0; i + 1 < n; i++) {
    size_t a = crts[i][0] << 8 | crts[i][1], c = crts[i + 1][0] << 8 | crts[i + 1][1];
    int r = memcmp(crts[i] + 4, crts[i + 1] + 4, std::min(a, c));
    sorted = sorted && (r < 0 || (r == 0 && a < c));
  }
  for (size_t k = 0; k < n; k++) {  // esp_crt_verify_callback'teki ikili arama
    const uint8_t* issuer = crts[k] + 4;
    int start = 0, end = (int)n - 1, middle = (end - start) / 2;
    bool hit = false;
    while (start <= end) {
      size_t nl = crts[middle][0] << 8 | crts[middle][1];
      int cmp = memcmp(issuer, crts[middle] + 4, nl);
      if (cmp == 0) {
        hit = (size_t)middle == k;
        break;
      }
      if (cmp < 0) end = middle - 1;
      else start = middle + 1;
      middle = (start + end) / 2;
    }
    found = found && hit;
  }
  CHECK(sorted);
  CHECK(found);
}

// ---------------------------------------------------------------------------
// Komut yorumlayıcısı (core/cmd.h) ve terminal komutları (apps/terminal.h)
// ---------------------------------------------------------------------------
static int g_cmdHits = 0;
static void cDummy(const std::vector<String>& a, CmdOut& o) {
  g_cmdHits++;
  o.add("arg=" + String((int)a.size()));
}
static void testCmd() {
  group("komut yorumlayıcısı");
  std::vector<String> w;
  String err;
  CHECK(cmdSplit("  wifi   ping  \"bir iki\"  ", w, err) && w.size() == 3 && w[2] == "bir iki");
  CHECK(cmdSplit("", w, err) && w.empty());
  CHECK(!cmdSplit("a \"kapanmadı", w, err));
  CHECK(!cmdSplit(String("x") + (char)7, w, err));
  String uzun;
  for (int i = 0; i < CMD_LINE_MAX + 1; i++) uzun += 'a';
  CHECK(!cmdSplit(uzun, w, err));
  CHECK(!cmdSplit("a b c d e f g h i", w, err));  // en fazla 2 + 6 kelime
  static const Cmd T[] = {
      {"say", nullptr, CL_USER, 0, 2, cDummy, "[a] [b]", ""},
      {"grup", "bir", CL_USER, 1, 1, cDummy, "<x>", ""},
      {"gizli", nullptr, CL_DEV, 0, 0, cDummy, "", ""},
  };
  CmdOut o;
  cmdRun(T, 3, "SAY 1 2", CL_USER, o);
  CHECK(g_cmdHits == 1 && o.lines.size() == 1 && o.lines[0] == "arg=2");
  o = CmdOut();
  cmdRun(T, 3, "say 1 2 3", CL_USER, o);  // fazla argüman
  CHECK(g_cmdHits == 1 && o.lines[0].startsWith("Kullanım: say"));
  o = CmdOut();
  cmdRun(T, 3, "grup", CL_USER, o);  // alt komut yok
  CHECK(g_cmdHits == 1 && o.lines.size() == 2 && o.lines[1].indexOf("grup bir") >= 0);
  o = CmdOut();
  cmdRun(T, 3, "grup bir x", CL_USER, o);
  CHECK(g_cmdHits == 2);
  o = CmdOut();
  cmdRun(T, 3, "gizli", CL_USER, o);  // yetki yetmez
  CHECK(g_cmdHits == 2 && o.lines[0].indexOf("geliştirici") >= 0);
  o = CmdOut();
  cmdRun(T, 3, "rm -rf /", CL_USER, o);  // tabloda yok: hiçbir şey çalışmaz
  CHECK(g_cmdHits == 2 && o.lines[0].startsWith("Bilinmeyen komut: rm"));
  CmdHistory h;
  for (int i = 0; i < 20; i++) h.push("k" + String(i));
  h.push("k19");
  CHECK(h.items.size() == 16 && h.items.front() == "k4" && h.items.back() == "k19");

  group("terminal komutları");
  CmdOut m = termExec("memory");
  CHECK(m.lines.size() == 5 && m.lines[0].startsWith("Boş: ") && m.lines[3].startsWith("Bulut canlı akışı"));
  CHECK(termExec("clear").clear);
  sysLog("test", "bir");
  sysLog("test", "iki");
  CmdOut lg = termExec("logs 2");
  CHECK(lg.lines.size() == 2 && lg.lines[1].endsWith("test: iki"));
  CmdOut hp = termExec("help");
  CHECK(hp.lines.size() > 10);
  CmdOut ts = termExec("tasks");
  CHECK(ts.lines.size() >= 2);
  CHECK(termExec("version").lines[0].startsWith("Yazılım: fw-"));
  CHECK(termExec("app launch yokboyle").lines[0].startsWith("Böyle bir uygulama yok"));
}

// ---------------------------------------------------------------------------
// Ağ teşhisi hesapları (core/netcalc.h) ve terminalin ağ komutları
// ---------------------------------------------------------------------------
static std::vector<uint8_t> ipPkt(uint8_t icmpType, uint16_t id, uint16_t seq, bool inner) {
  std::vector<uint8_t> p(20, 0);
  p[0] = 0x45;
  p[9] = 1;
  std::vector<uint8_t> ic = {icmpType, 0, 0, 0, 0, 0, 0, 0};
  if (!inner) {
    ic[4] = id >> 8, ic[5] = id & 255, ic[6] = seq >> 8, ic[7] = seq & 255;
  } else {  // içinde bizim IP başlığımız ve yankı isteğimiz
    std::vector<uint8_t> ip2(20, 0);
    ip2[0] = 0x45;
    ip2[9] = 1;
    ic.insert(ic.end(), ip2.begin(), ip2.end());
    std::vector<uint8_t> echo = {8, 0, 0, 0, (uint8_t)(id >> 8), (uint8_t)(id & 255), (uint8_t)(seq >> 8), (uint8_t)(seq & 255)};
    ic.insert(ic.end(), echo.begin(), echo.end());
  }
  p.insert(p.end(), ic.begin(), ic.end());
  return p;
}

static void testNet() {
  group("ağ hesapları");
  CHECK(rssiQuality(-40) == 100 && rssiQuality(-100) == 0 && rssiQuality(-75) == 50);
  CHECK(String(authText(3)) == "WPA2" && String(authText(0)) == "açık" && String(authText(99)) == "bilinmiyor");
  uint8_t m[6] = {0x24, 0x6f, 0x28, 0xaa, 0xbb, 0x0c};
  CHECK(macText(m) == "24:6F:28:AA:BB:0C");
  PingStats st;
  st.add(true, 4);
  st.add(false, 0);
  st.add(true, 10);
  st.add(true, 7);
  CHECK(st.lossPct() == 25 && st.minMs == 4 && st.maxMs == 10);
  CHECK(st.summary() == "4 gönderildi, 3 alındı, %25 kayıp · en az/ort/en çok 4/7/10 ms");
  CHECK(PingStats().summary() == "0 gönderildi, 0 alındı, %0 kayıp");
  auto e = ipPkt(0, 0x1234, 7, false);
  CHECK(icmpMatch(e.data(), e.size(), 0x1234, 7) == 0);
  CHECK(icmpMatch(e.data(), e.size(), 0x1234, 8) == -1);  // başka sıra
  auto t = ipPkt(11, 0xbeef, 3, true);
  CHECK(icmpMatch(t.data(), t.size(), 0xbeef, 3) == 11);
  CHECK(icmpMatch(t.data(), t.size(), 0xbeee, 3) == -1);  // başkasının isteği
  auto u = ipPkt(3, 0xbeef, 3, true);
  CHECK(icmpMatch(u.data(), u.size(), 0xbeef, 3) == 3);
  CHECK(icmpMatch(t.data(), 30, 0xbeef, 3) == -1);  // kısa paket
  auto q = ipPkt(8, 1, 1, false);
  CHECK(icmpMatch(q.data(), q.size(), 1, 1) == -1);  // istek, yanıt değil

  group("uygulama listesi sırası");
  const App* const* at = appTable();
  CHECK(at[AID_YKS] == &APP_YKS && at[AID_NOTES] == &APP_NOTES && at[AID_FILES] == &APP_FILES && at[AID_SETTINGS] == &APP_SETTINGS);
  CHECK(at[AID_TERMINAL] == &APP_TERMINAL && at[AID_NETWORK] == &APP_NETWORK && at[AID_SYSINFO] == &APP_SYSINFO && at[AID_TASKS] == &APP_TASKS);
  CHECK(at[AID_TRANSFER] == &APP_TRANSFER && at[AID_CALC] == &APP_CALC && at[AID_PLAYER] == &APP_SESSION);
  CHECK(at[AID_CLOCK] == &APP_CLOCK && at[AID_WEATHER] == &APP_WEATHER && at[AID_TODO] == &APP_TODO && at[AID_GAMES] == &APP_GAMES);
  CHECK(at[AID_PHOTOS] == &APP_PHOTOS && at[AID_READER] == &APP_READER && at[AID_DRAW] == &APP_DRAW && at[AID_CARDS] == &APP_CARDS);
  CHECK(at[AID_LIGHT] == &APP_LIGHT && at[AID_STORE] == &APP_STORE && at[AID_MARKET] == &APP_MARKET && at[AID_SENTRY] == &APP_SENTRY && at[AID_RADAR] == &APP_RADAR && at[AID_SATOSHI] == &APP_SATOSHI && at[AID_SESSION] == &APP_SESSION && appTableCount() == 29);
  CHECK(at[AID_STYLO] == &APP_SESSION && at[AID_FOCUS] == &APP_SESSION);  // müzik uygulamaları Araçlar'da oturum geçişi

  group("terminal ağ komutları");
  ndConsented = false;
  ov = Overlay();
  CmdOut o = termExec("wifi ping 192.168.1.1 3");
  CHECK(o.lines.size() == 1 && o.lines[0].indexOf("onay") >= 0 && ov.kind == OV_DIALOG);  // önce onay
  ov = Overlay();
  ndConsented = true;
  std::vector<String> drop;
  ndDrain(drop);
  o = termExec("wifi ping 192.168.1.1 3");
  std::vector<String> l;
  ndDrain(l);
  CHECK(o.lines.empty() && l.size() == 5 && l.back().indexOf("%33 kayıp") >= 0);
  CHECK(termExec("wifi tcp github.com 70000").lines[0].startsWith("Port"));
  CHECK(termExec("wifi status").lines.size() == 7);
  CHECK(termExec("wifi ip").lines.size() == 3);
  CHECK(termExec("stop").lines[0] == "Süren ağ işi yok");
  ndDrain(drop);
}

// ---------------------------------------------------------------------------
// El Laboratuvarı: Firebase device/gesture → kabuk (sys/net.h takeGesture, os/home.h shellRemoteGesture)
// ---------------------------------------------------------------------------
static void gest(const char* g, long long rev, float x = -1, float y = -1) {
  gestPush(g, rev, 0, false, x, y);
  applyRemoteGestures();
}
static String satHashHex(const uint8_t h[32]) {  // ekranda/kaşiflerde görülen sıra (ters)
  uint8_t r[32];
  for (int i = 0; i < 32; i++) r[i] = h[31 - i];
  return satToHex(r, 32);
}

// --- Yazılım indirme motoru (core/fetchplan.h): kopan, takılan, yanıltan sunucuya karşı ----------------
struct FakeNet : FtIo {
  std::vector<uint8_t> file, slot;
  uint32_t t = 0;
  bool up = true, roomy = true;
  int findCode = 302, openCode = 0;     // openCode 0: normal
  bool ignoreRange = false, wrongStart = false;
  uint32_t dropAfter = 0;               // her bağlantı bu kadar bayttan sonra kopar (0: kopmaz)
  uint32_t stallAt = 0;                 // bu yerde veri kesilir (bağlantı açık kalır)
  int finds = 0, opens = 0, saves = 0, urlGood = 1000000;  // urlGood: imzalı adres bu kadar açılıştan sonra 403
  uint32_t pos = 0, sent = 0, savedOff = 0;
  bool wantYield = false, putFail = false, shutOk = true;
  std::vector<int> stages;
  std::vector<uint32_t> froms;
  bool online() override { return up; }
  bool room() override {
    if (!roomy) why = "Bellek yetmiyor (30 KB boş)";
    return roomy;
  }
  int find(const FtJob& j, String& url) override {
    finds++;
    if (findCode == 302) url = "https://dosya.sunucusu/imzali?" + String(finds);
    if (findCode < 0) why = findCode == -100 ? "github.com" : "SSL - Connection reset";
    return findCode;
  }
  int open(const String&, uint32_t from, uint32_t& start, uint32_t& total) override {
    opens++;
    froms.push_back(from);
    if (opens > urlGood) {
      urlGood = 1000000;
      return 403;
    }
    if (openCode) return openCode;
    sent = 0;
    if (from && !ignoreRange) {
      pos = start = wrongStart ? from - 10 : from;
      total = file.size();
      return 206;
    }
    pos = start = 0;
    total = file.size();
    return 200;
  }
  int read(uint8_t* b, int n) override {
    if (stallAt && pos >= stallAt) return 0;
    if (dropAfter && sent >= dropAfter) return -1;
    if (pos >= file.size()) return -1;
    int k = std::min<int>({n, 1360, (int)(file.size() - pos)});
    memcpy(b, &file[pos], k);
    pos += k;
    sent += k;
    t += 3;
    return k;
  }
  void shut() override {}
  bool put(uint32_t off, const uint8_t* b, uint32_t n) override {
    if (putFail) {
      why = "ESP_ERR_FLASH_OP_FAIL";
      return false;
    }
    shutOk &= off % FT_CHUNK == 0 && n && n <= FT_CHUNK;
    if (slot.size() < off + n) slot.resize(off + n);
    memcpy(&slot[off], b, n);
    return true;
  }
  void save(const FtJob& j) override {
    saves++;
    savedOff = j.off;
  }
  bool yield() override { return wantYield; }
  void show(const FtJob& j) override {
    if (stages.empty() || stages.back() != j.stage) stages.push_back(j.stage);
  }
  uint32_t now() override { return t; }
  void nap(uint32_t ms) override { t += ms; }
};

static void testFetch() {
  group("İndirme motoru: düz iniş");
  std::vector<uint8_t> want(1000016);
  for (size_t i = 0; i < want.size(); i++) want[i] = (uint8_t)(i * 31 + (i >> 9));
  static uint8_t buf[FT_CHUNK];
  const uint32_t MAX = 1966080;
  auto run = [&](FakeNet& n, FtJob& j, int maxSteps) {
    FtResult r = FTR_RETRY;
    int s = 0;
    for (; s < maxSteps && (r == FTR_RETRY || r == FTR_YIELD); s++) {
      r = ftAttempt(n, j, buf, MAX);
      n.t += ftBackoff(j.fails);
    }
    return r;
  };
  {
    FakeNet n;
    n.file = want;
    FtJob j;
    CHECK(run(n, j, 1) == FTR_DONE && n.slot == want && n.shutOk && j.off == want.size() && ftPct(j) == 100 && j.drops == 0);
    CHECK((n.stages == std::vector<int>{FT_FIND, FT_OPEN, FT_DOWN}) && n.finds == 1 && n.opens == 1);
    CHECK(n.saves == 1000016 / 65536 + 1);  // 64 KB'ta bir ve bitince
  }
  group("İndirme motoru: her 150 KB'ta kopan bağlantı");
  {
    FakeNet n;
    n.file = want;
    n.dropAfter = 150000;
    FtJob j;
    CHECK(run(n, j, 20) == FTR_DONE && n.slot == want && n.shutOk && j.drops == 6 && n.finds == 1);  // adres bir kez soruldu
    CHECK(n.froms.size() == 7 && n.froms[0] == 0 && n.froms[1] == 147456 && n.froms[1] % FT_CHUNK == 0);  // kaldığı yerden
    CHECK(j.fails == 0 && !j.err.length());
  }
  group("İndirme motoru: veri kesilince 12 sn'de bırakır, kart kapanınca oradan");
  {
    FakeNet n;
    n.file = want;
    n.stallAt = 300000;
    FtJob j;
    uint32_t t0 = n.t;
    CHECK(ftAttempt(n, j, buf, MAX) == FTR_RETRY && j.err == "Veri gelmiyor (12 sn)" && j.fails == 1);
    CHECK(n.t - t0 < 16000 && n.savedOff == 299008 / FT_CHUNK * FT_CHUNK);
    FtJob k;  // kart yeniden başladı: yer NVS'den
    const uint32_t at = n.savedOff;
    k.off = at;
    k.size = want.size();
    n.stallAt = 0;
    CHECK(run(n, k, 3) == FTR_DONE && n.slot == want && n.froms.back() == at);
  }
  group("İndirme motoru: imzalı adresin süresi dolarsa yeniden sorar");
  {
    FakeNet n;
    n.file = want;
    n.dropAfter = 400000;
    n.urlGood = 1;
    FtJob j;
    CHECK(run(n, j, 20) == FTR_DONE && n.slot == want && n.finds == 2);
  }
  group("İndirme motoru: hatalar ve metinleri");
  {
    FakeNet n;
    n.file = want;
    n.up = false;
    FtJob j;
    for (int i = 0; i < 50; i++) CHECK(ftAttempt(n, j, buf, MAX) == FTR_YIELD);
    CHECK(j.stage == FT_WIFI && j.fails == 0 && ftLine(j) == "Wi-Fi bağlantısı bekleniyor");  // Wi-Fi yokluğu hak yemez
    n.up = true;
    n.roomy = false;
    CHECK(ftAttempt(n, j, buf, MAX) == FTR_YIELD && j.stage == FT_ROOM && j.err.startsWith("Bellek yetmiyor"));
    n.roomy = true;
    n.findCode = 404;
    CHECK(ftAttempt(n, j, buf, MAX) == FTR_FAIL && j.err == "Bu sürümün dosyası GitHub'da yok (404)" && ftFailStep(j) == 1);
    n.findCode = -100;
    j = FtJob();
    CHECK(ftAttempt(n, j, buf, MAX) == FTR_RETRY && j.err.startsWith("Ad çözülemedi (DNS): github.com"));
    n.findCode = -1;
    j = FtJob();
    CHECK(run(n, j, 100) == FTR_FAIL && j.fails == FT_TRIES && j.err == "GitHub: SSL - Connection reset" && j.stage == FT_FAILED);
    n.findCode = 302;
    n.putFail = true;
    j = FtJob();
    CHECK(run(n, j, 3) == FTR_FAIL && j.err == "Flaşa yazılamadı: ESP_ERR_FLASH_OP_FAIL" && ftFailStep(j) == 2);
  }
  group("İndirme motoru: sunucu aralığı tanımazsa, yanlış yerden verirse, dosya büyükse");
  {
    FakeNet n;
    n.file = want;
    n.ignoreRange = true;
    FtJob j;
    j.off = 409600;
    j.size = want.size();
    n.slot.assign(409600, 0);
    CHECK(run(n, j, 3) == FTR_DONE && n.slot == want);  // 200 geldi: baştan
    FakeNet w;
    w.file = want;
    w.wrongStart = true;
    j = FtJob();
    j.off = 409600;
    j.size = want.size();
    CHECK(ftAttempt(w, j, buf, MAX) == FTR_RETRY && j.off == 0);
    CHECK(run(w, j, 3) == FTR_DONE && w.slot == want);
    j = FtJob();
    CHECK(ftAttempt(w, j, buf, 500000) == FTR_RETRY && j.err.startsWith("Dosyanın boyu"));
  }
  group("İndirme motoru: ağ görevinin acele işi olunca yol verir");
  {
    FakeNet n;
    n.file = want;
    n.wantYield = true;
    FtJob j;
    int s = 0;
    while (ftAttempt(n, j, buf, MAX) == FTR_YIELD) s++;
    CHECK(s == 244 && n.slot == want && j.drops == 0);
    uint32_t a = 0, b = 0;
    CHECK(ftParseRange("bytes 1000000-1000099/1542624", a, b) && a == 1000000 && b == 1542624);
    CHECK(!ftParseRange("bytes */1542624", a, b) && !ftParseRange("", a, b));
  }
}

static void testPrep() {
  group("Oturum hazırlama ekranı");
  g_wifi = true;
  g_ft = FtJob();
  g_ftStarts = 0;
  homeShow();
  prepOpen(SS_MUSIC);
  CHECK(curApp == &APP_PREP && g_ftStarts == 1);
  shot("28c-hazirlik-github");
  g_ft.stage = FT_DOWN;
  g_ft.size = 1542624;
  g_ft.off = 663552;
  g_ft.rate = 118 * 1024;
  g_ft.drops = 1;
  step(300);
  shot("28d-hazirlik-iniyor");
  g_ft.stage = FT_WIFI;
  g_wifi = false;
  step(300);
  shot("28e-hazirlik-wifi-koptu");
  g_wifi = true;
  g_ft.stage = FT_FAILED;
  g_ft.fails = 8;
  g_ft.err = "GitHub: X509 - Certificate verification failed, e.g. CRL, CA or signature check failed";
  step(300);
  shot("28f-hazirlik-hata");
  tap(60, 220);  // yeniden dene
  CHECK(g_ftStarts == 2 && g_ft.stage == FT_FIND);
  g_ft.stage = FT_FAILED;
  g_ftLow = true;
  tap(60, 220);  // bellek yetmediyse: yeniden başlatıp açılışta indir
  CHECK(g_ftRestart == SS_MUSIC);
  g_ftLow = false;
  tap(240, 220);  // telefondan yükle
  CHECK(prepPhone && webRunning());
  g_ft.stage = FT_IDLE;
  step(300);
  shot("28g-hazirlik-telefondan");
  g_ft.stage = FT_DOWN;
  step(300);
  shot("28h-hazirlik-telefondan-geliyor");
  appBack();
  CHECK(curApp == &APP_PREP && !prepPhone && !webRunning());
  g_ft.stage = FT_COPY;
  g_ft.off = g_ft.size;
  g_ft.sub = 60;
  step(300);
  shot("28i-hazirlik-sd");
  g_ft.stage = FT_READY;
  g_ft.err = "";
  g_ssSwitch = -1;
  step(300);
  shot("28j-hazirlik-hazir");
  CHECK(g_ssSwitch == -1);
  step(2000);  // ekran açıkken hazır oldu: kendiliğinden geçer
  CHECK(g_ssSwitch == SS_MUSIC);
  ssTakeOnce();
  homeShow();
  g_ft = FtJob();
}

static void testSatoshi() {
  group("Satoshi (SHA-256d, stratum, adres)");
  uint8_t h[32];
  satSha256((const uint8_t*)"abc", 3, h);
  CHECK(satToHex(h, 32) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  std::vector<uint8_t> g;
  CHECK(satFromHex("0100000000000000000000000000000000000000000000000000000000000000000000003ba3edfd7a7b12b27ac72c3e67768f617fc81bc3888a51323a9fb8aa4b1e5e4a29ab5f49ffff001d1dac2b7c", g));
  satSha256d(g.data(), g.size(), h);
  CHECK(satHashHex(h) == "000000000019d6689c085ae165831e934ff763ae46a2a6c172b3f1b60a8ce26f");  // ilk blok
  // Blok 125552'yi stratum işi gibi kur: merkle kökünü coinbase'siz vermek için dal yok, coinbase = kök değil;
  // bunun yerine başlığı doğrudan sına (ara durum yolu genel SHA-256d ile aynı sonucu vermeli)
  SatJob j;
  j.version = "00000001";
  j.prevhash = "ab02cd818b9e567ee21793cddef299feb29ad444a41b85b8000008a300000000";
  j.ntime = "4dd7f5c7";  // 1305998791
  j.nbits = "1a44b9f2";
  j.coinb1 = "01000000010000000000000000000000000000000000000000000000000000000000000000ffffffff2003e8e10c";
  j.coinb2 = "ffffffff0100f2052a010000001976a914000000000000000000000000000000000000000088ac00000000";
  j.branch = {"1111111111111111111111111111111111111111111111111111111111111111", "2222222222222222222222222222222222222222222222222222222222222222"};
  SatWork w;
  CHECK(satBuildWork(j, "a1b2c3d4", "00000001", w));
  CHECK(satToHex(w.header + 36, 32) == "5ced5befe07735776e7c49294d3e623ea4258fd9ac1a6cd7b7b5c3d8c5ed26d6");  // merkle (Python ile)
  CHECK(satToHex(w.header + 4, 32) == "81cd02ab7e569e8bcd9317e2fe99f2de44d49ab2b8851ba4a308000000000000");  // önceki blok, iç sıra
  // Gerçek blok 125552: merkle kökünü yerine koyup ara durumu yeniden hesapla, bilinen nonce'u dene
  std::vector<uint8_t> mk;
  satFromHex("e320b6c2fffc8d750423db8b1eb942ae710e951ed797f7affc8892b0f1fc122b", mk);
  memcpy(w.header + 36, mk.data(), 32);
  uint32_t wd[16];
  memcpy(w.mid, SAT_H0, 32);
  for (int k = 0; k < 16; k++) wd[k] = satBe32(w.header + k * 4);
  satCompress(w.mid, wd);
  for (int k = 0; k < 3; k++) w.tail[k] = satBe32(w.header + 64 + k * 4);
  uint32_t out[8];
  satHashNonce(w, 2504433986u, out);
  for (int k = 0; k < 8; k++) satPutBe32(h + k * 4, out[k]);
  CHECK(satHashHex(h) == "00000000000000001e8d6829a8a21adc5d38d0a473b144b6765798e61f98bd1d");
  satPutLe32(w.header + 76, 2504433986u);
  uint8_t h2[32];
  satSha256d(w.header, 80, h2);
  CHECK(memcmp(h, h2, 32) == 0);
  double d = satHashDiff(out);
  CHECK(d > 3.59e10 && d < 3.61e10);  // 0x1e8d68… ≈ 36 milyar zorluk (Python: 3,60e10)
  double nd = satNbitsDiff(0x1a44b9f2);
  CHECK(nd > 244000 && nd < 245200);  // o günün ağ zorluğu ≈ 244 112
  CHECK(fabs(satNbitsDiff(0x1d00ffff) - 1.0) < 1e-9);
  satHashNonce(w, 2504433987u, out);
  CHECK(satHashDiff(out) < 1);  // komşu nonce: sıradan bir karma
  uint32_t one[8] = {0, 0, 0, 0, 0, 0, satBswap(0xFFFF0000u), 0};
  CHECK(fabs(satHashDiff(one) - 1.0) < 1e-6);
  CHECK(satHeight(j.coinb1) == 844264);
  CHECK(satEx2(1, 4) == "00000001" && satEx2(0x1234, 8) == "0000000000001234");
  CHECK(satShort(38400) == "38,40 K" && satShort(2.5e12) == "2,50 T" && satShort(7) == "7");
  CHECK(satYearsPerBlock(1e14, 40000) > 1e10);
  // Adresler (Python başvuru kodlayıcısıyla üretildi)
  CHECK(satAddrOk("1A1zP1eP5QGefi2DMPTfTL5SLmv7DivfNa"));
  CHECK(!satAddrOk("1A1zP1eP5QGefi2DMPTfTL5SLmv7DivfNb"));
  CHECK(satAddrOk("112D2adLM3UKy4Z4giRbReR6gjWuvHUqB") && satAddrOk("31h38a54tFMrR8kzBnP2241MFD2EUHtGha"));
  CHECK(satAddrOk("bc1qqqqsyqcyq5rqwzqfpg9scrgwpugpzysn4v0345"));
  CHECK(satAddrOk("BC1QQQQSYQCYQ5RQWZQFPG9SCRGWPUGPZYSN4V0345"));
  CHECK(!satAddrOk("bc1qqqqsyqcyq5rqwzqfpg9scrgwpugpzysn4v0346"));
  CHECK(!satAddrOk("bc1qqqqsyqcyq5rqwzqfpg9scrgwpugpzysN4v0345"));  // karışık harf
  CHECK(satAddrOk("bc1pqqqsyqcyq5rqwzqfpg9scrgwpugpzysnzs23v9ccrydpk8qarc0sg5tmnz"));
  CHECK(!satAddrOk("bc1pqqqsyqcyq5rqwzqfpg9scrgwpugpzysnzs23v9ccrydpk8qarc0sagmhkq"));  // v1 Bech32 olmaz
  CHECK(!satAddrOk("tb1qqqqsyqcyq5rqwzqfpg9scrgwpugpzysn4v0345") && !satAddrOk("") && !satAddrOk("merhaba"));
  // Ekran: adres yokken başlamaz, adresle başlar; i sayfası geri ile kapanır
  homeShow();
  satCfg.addr = "";
  openApp(AID_SATOSHI);
  CHECK(curApp == &APP_SATOSHI);
  satToggle();
  CHECK(!satRunning() && ov.kind == OV_DIALOG);
  ov = Overlay();
  satCfg.addr = "bc1qqqqsyqcyq5rqwzqfpg9scrgwpugpzysn4v0345";
  satToggle();
  CHECK(satRunning());
  satTap(hdrActX(2) + 10, 10);
  CHECK(satView == SV_INFO);
  satSwipe(SW_LEFT);
  CHECK(satInfoPage == 1);
  CHECK(satBack() && satView == SV_MAIN);
  satToggle();
  CHECK(!satRunning());
  satCfg.addr = "";
  homeShow();
}

static void testElab() {
  group("El Laboratuvarı eşleştirmesi");
  elabUnpair();
  elabTok = "";
  elabUid = "";
  String why;
  CHECK(elabClaim("X", &why) == "" && why.indexOf("Kod yok") >= 0);
  String c = elabNewCode();
  CHECK(c.length() == 10 && elabCodeLeft() > 0);
  CHECK(elabClaim(c, &why) == "" && why.indexOf("buluta") >= 0);  // bulut yokken kod harcanmaz
  CHECK(elabCodeLeft() > 0);
  elabTok = "eyJhbGciOi.eyJ1c2VyIn0.c2ln";
  elabUid = "uid123";
  elabTokExp = 1795580000000LL;
  cfg.dbUrl = "https://ornek-default-rtdb.europe-west1.firebasedatabase.app";
  cfg.apiKey = "AIzaTEST";
  cfg.password = "gizli-sifre";
  cfg.rtok = "YENILEME";
  CHECK(elabClaim(c + "X", &why) == "" && why == "Kod yanlış.");
  String sid = elabClaim(c, &why);
  CHECK(sid.length() == 16 && elabPaired() && elabPubWant);
  CHECK(elabCodeLeft() == 0 && elabClaim(c, &why) == "");  // tek kullanımlık
  String u = elabRedirectUrl(sid);
  CHECK(u.startsWith("https://el-laboratuvari.vercel.app/#daxen=1&db=https%3A%2F%2Fornek"));
  CHECK(u.indexOf("&u=uid123&s=" + sid + "&exp=1795580000000&t=eyJhbGciOi.eyJ1c2VyIn0.c2ln") > 0);
  CHECK(u.indexOf("gizli") < 0 && u.indexOf("YENILEME") < 0);  // şifre ve yenileme anahtarı yok
  String c2 = elabNewCode();
  CHECK(elabClaim(c2, &why) != sid);  // yeni eşleşme yeni kimlik: eski tablet bırakılır
  String c3 = elabNewCode();
  for (int i = 0; i < 5; i++) elabClaim("YANLIS", &why);
  CHECK(elabClaim(c3, &why) == "");  // 5 yanlışta kod silinir
  elabNewCode();
  elabCodeUntil = millis() - 1;  // süresi doldu
  CHECK(elabCodeLeft() == 0);
  elabUnpair();
  CHECK(!elabPaired() && elabDelWant);
  elabDelWant = false;
  cfg.password = "";
  cfg.rtok = "";
}

static void testGesture() {
  group("el hareketleri (El Laboratuvarı)");
  ov = Overlay();
  homeShow();
  gestN = 0, gestRevSeen = 0;
  // akış açılınca gelen anlık görüntüdeki eski hareket uygulanmaz
  gestPush("rock", 500, 0, true, -1, -1);
  applyRemoteGestures();
  CHECK(gestRevSeen == 500 && shScreen == SH_HOME);
  gest("sol", 400);  // eski sıra
  CHECK(shScreen == SH_HOME);
  gest("sol", 501);  // ana ekrandan sola: başlatıcı
  CHECK(shScreen == SH_LAUNCHER);
  gest("yumruk", 502);  // geri
  CHECK(shScreen == SH_HOME);
  gest("rock", 503);
  CHECK(shScreen == SH_APP && curApp == &APP_GAMES);
  gest("yumruk", 504);
  CHECK(shScreen != SH_APP);
  openApp(AID_CALC);
  openApp(AID_CLOCK);
  gest("zafer", 505);  // ana ekran
  CHECK(shScreen == SH_HOME && !curApp);
  gest("rock", 505);  // aynı sıra iki kez gelmez
  CHECK(shScreen == SH_HOME);
  // iletişim kutusu: onay asıl seçeneği seçer, yumruk kapatmaz
  int got = -9;
  ov = Overlay();
  ov.kind = OV_DIALOG, ov.opts = {"Vazgeç", "Tamam"}, ov.primary = 1, ov.cb = [&](int c) { got = c; };
  gest("yumruk", 506);
  CHECK(ov.kind == OV_DIALOG && got == -9);
  gest("onay", 507);
  CHECK(!ov.kind && got == 1);
  // tıkla: ekranın sol üst köşesi uygulamada geri
  openApp(AID_CALC);
  gest("tikla", 508, 0.03f, 0.03f);
  CHECK(shScreen != SH_APP);
  // kilitliyken hiçbir şey açılmaz
  homeShow();
  lockActive = true;
  gest("rock", 509);
  CHECK(shScreen == SH_HOME);
  lockActive = false;
  // Gölge Kılıcı açık değilken oyun hareketi kabul edilmez
  CHECK(!klGesture("kes_sag"));
  gest("kes_sol", 510);  // oyun dışında sola kaydırma
  CHECK(shScreen == SH_LAUNCHER);
  homeShow();
  gestPush("rock", 600, nowMs() - 60000, false, -1, -1);  // bir dakika önceki hareket (saat biliniyorsa atlanır)
  applyRemoteGestures();
  CHECK(timeOk() ? shScreen == SH_HOME : shScreen == SH_APP);
  homeShow();
  ov = Overlay();
}

// ---------------------------------------------------------------------------
// Güvenlik: PIN, bekleme, geliştirici seviyesi, ekran kilidi (core/auth.h, os/authui.h)
// ---------------------------------------------------------------------------
static void typePin(const char* v, bool ok = true) {  // açık klavyeye yazıp onaylar
  kbm.value = v;
  kbmFinish(ok);
}

static void testAuth() {
  group("PIN hesapları");
  CHECK(authPinValid("1234") && authPinValid("12345678") && !authPinValid("123") && !authPinValid("123456789") && !authPinValid("12a4"));
  CHECK(authDelayMs(4) == 0 && authDelayMs(5) == 30000 && authDelayMs(6) == 60000 && authDelayMs(9) == 480000 && authDelayMs(10) == 900000 &&
        authDelayMs(200) == 900000);
  uint8_t h[32];
  mbedtls_sha256_ret((const uint8_t*)"abc", 3, h, 0);
  CHECK(h[0] == 0xba && h[1] == 0x78 && h[31] == 0xad);  // FIPS 180-2 örneği
  uint8_t s1[16] = {1}, s2[16] = {2}, a[32], b[32];
  authHash(s1, "1234", a);
  authHash(s2, "1234", b);
  CHECK(!authSame(a, b, 32));  // aynı PIN, farklı tuz: farklı özet

  group("PIN saklama ve bekleme");
  authClearPin();
  CHECK(!authHasPin() && authCheck("0000") == 1);  // PIN yokken her şey açık
  CHECK(!authSetPin("12") && authSetPin("2468") && authHasPin());
  {
    prefs.begin("cs", true);
    uint8_t buf[64] = {0};
    size_t n = prefs.getBytes("pinh", buf, 64);
    prefs.end();
    CHECK(n == 32 && memmem(buf, n, "2468", 4) == nullptr);  // düz PIN yok
  }
  CHECK(authCheck("1357") == 0 && authCheck("2468") == 1 && authFails == 0);
  for (int i = 0; i < 5; i++) authCheck("0000");
  CHECK(authFails == 5 && authWaitSec() == 30 && authCheck("2468") == -1);  // bekleme sürerken denenmez
  authLoaded = false;
  authWaitUntil = 0;
  authLoad();  // yeniden başlatma bekletmeyi sıfırlamaz
  CHECK(authWaitSec() == 30);
  g_ms += 31000;
  CHECK(authCheck("2468") == 1 && authFails == 0 && !authWaitSec());

  group("geliştirici seviyesi");
  CHECK(authLevel() == CL_USER);
  CHECK(termExec("lua stop").lines[0].indexOf("geliştirici yetkisi") >= 0);
  CmdOut d = termExec("dev");
  CHECK(d.lines[0].startsWith("PIN'i kartın ekranında") && kbm.active && kbm.password);
  typePin("1111");
  CHECK(authLevel() == CL_USER);
  termExec("dev");
  typePin("2468");
  CHECK(authLevel() == CL_DEV && authDevLeftMin() == 10);
  CHECK(termExec("lua stop").lines[0] == "Çalışan Lua uygulaması yok");
  CHECK(termExec("dev").lines[0].startsWith("Geliştirici seviyesi açık (10 dk"));
  g_ms += 601000;
  CHECK(authLevel() == CL_USER);  // 10 dk sonra kendiliğinden kapanır
  authDevOn();
  CHECK(termExec("dev off").lines[0] == "Geliştirici seviyesi kapandı" && authLevel() == CL_USER);
  CHECK(termExec("backup").lines[0].startsWith("Yedeklendi") && g_backups == 1);
  CHECK(termExec("restore").lines[0].indexOf("geliştirici") >= 0);

  group("ekran kilidi");
  ov = Overlay();
  homeShow();
  cfg.lockOn = true;
  lastInteract = g_ms;
  shellTick();
  CHECK(!lockActive);
  g_ms += 301000;
  openApp(AID_CALC);
  lastInteract = g_ms - 301000;
  shellTick();  // 5 dk dokunulmadı: kilitlenir, ana ekrana döner
  CHECK(lockActive && shScreen == SH_HOME);
  tap(160, 120);  // dokunuş yalnızca PIN'i sorar
  CHECK(kbm.active && shScreen == SH_HOME);
  typePin("9999");
  CHECK(lockActive);
  tap(160, 10);  // durum çubuğu da sistem menüsünü açmaz
  CHECK(ov.kind == OV_NONE && kbm.active);
  typePin("", false);  // vazgeçildi: kilit sürer
  CHECK(lockActive && !kbm.active);
  shellBoot(1);  // BOOT ile Ayarlar açılmaz
  CHECK(curApp != &APP_SETTINGS && kbm.active);
  typePin("2468");
  CHECK(!lockActive);
  cfg.lockOn = false;

  group("Ayarlar → Güvenlik");
  authClearPin();
  settingsOpenPage(SP_SECURITY);
  tap(160, SEC_Y + 10);  // PIN yok: yeni PIN iki kez
  CHECK(kbm.active && kbm.title.startsWith("Yeni PIN"));
  typePin("1357");
  CHECK(kbm.active && kbm.title.indexOf("tekrar") >= 0);
  typePin("1358");
  CHECK(!authHasPin());  // aynı değil
  tap(160, SEC_Y + 10);
  typePin("1357");
  typePin("1357");
  CHECK(authHasPin());
  tap(160, SEC_Y + SEC_ROW + 10);  // ekran kilidi: PIN ister
  CHECK(kbm.active);
  typePin("1357");
  CHECK(cfg.lockOn);
  tap(160, SEC_Y + SEC_ROW * 3 + 10);  // yedek: şifresiz mi şifreli mi
  CHECK(ov.kind == OV_DIALOG && ov.opts.size() == 3);
  ov.cb(2);  // şifreli: önce PIN
  ov = Overlay();
  CHECK(kbm.active);
  typePin("1357");
  CHECK(g_backups == 11);
  tap(160, SEC_Y + 10);  // PIN'i kaldır: kilit de kapanır
  CHECK(ov.kind == OV_MENU);
  ov.cb(1);
  ov = Overlay();
  typePin("1357");
  CHECK(!authHasPin() && !cfg.lockOn);
  appExit();
  homeShow();
}

// ---------------------------------------------------------------------------
// Gizli özellikler: beş ekran gerçek Lua ile çalışır, hata vermez; tetikler (docs/gizli.md)
// ---------------------------------------------------------------------------
// ---------------------------------------------------------------------------
// Bellek bütçesi (core/memcalc.h, os/membudget.h)
// ---------------------------------------------------------------------------
static void testMem() {
  group("bellek bütçesi");
  const uint32_t K = 1024;
  CHECK(memDecide(60 * K, 40 * K, 20 * K, 14 * K, 0, MJ_LUA) == MV_OK);
  CHECK(memDecide(39 * K, 40 * K, 20 * K, 14 * K, 0, MJ_LUA) == MV_LOW);       // 20 + 18 taban + 2 pay = 40
  CHECK(memDecide(40 * K, 40 * K, 20 * K, 14 * K, 0, MJ_LUA) == MV_OK);
  CHECK(memDecide(80 * K, 14 * K, 20 * K, 14 * K, 0, MJ_LUA) == MV_FRAG);      // yığın tek parça sığmıyor
  uint8_t three = 1 << MJ_WEB | 1 << MJ_NETTOOL | 1 << MJ_CHESS;
  CHECK(memDecide(200 * K, 100 * K, 1 * K, 1 * K, three, MJ_LUA) == MV_BUSY);  // en çok 3 ağır iş
  CHECK(memDecide(200 * K, 100 * K, 1 * K, 1 * K, three, MJ_WEB) == MV_OK);    // kendisi sayılmaz
  CHECK(memDecide(200 * K, 100 * K, 1 * K, 1 * K, 1 << MJ_WEB | 1 << MJ_CHESS, MJ_LUA) == MV_OK);
  CHECK(memDecide(200 * K, 100 * K, 1 * K, 1 * K, three, MJ_BENCH) == MV_BUSY);
  // memAsk: açık işler adlarıyla söylenir
  webOn = g_ndBusy = true;
  chAiBusy = true;
  String why;
  CHECK(!memAsk(MJ_LUA, 10 * K, 10 * K, &why) && why.indexOf("web sunucusu") >= 0 && why.indexOf("ağ aracı") >= 0 &&
        why.indexOf("satranç motoru") >= 0);
  // Lua uygulaması açılmaz, nedeni ekranda
  luaStopProc();
  luaSetError("");
  {
    Lock l;
    luaErr = "";
  }
  luaCur = -1;
  luaExtra.path = LUA_APPS_DIR "/merhaba.lua";
  luaExtra.name = "Merhaba";
  luaCur = -2;
  luaOpenFn();
  String e;
  {
    Lock l;
    e = luaErr;
  }
  CHECK(!LS && e.startsWith("Aynı anda en çok 3"));
  webOn = g_ndBusy = chAiBusy = false;
  CHECK(memAsk(MJ_LUA, LUA_STACK + 16 * K, LUA_STACK, &why));  // önizlemede 96 KB boş, en büyük blok 52 KB
  CHECK(!memAsk(MJ_LUA, 80 * K, LUA_STACK, &why) && why.startsWith("Bellek yetersiz: 100 KB gerekiyor, 96 KB boş"));
  CHECK(!memAsk(MJ_WEB, 10 * K, 60 * K, &why) && why.startsWith("Bellek parçalı"));
  luaCur = -1;
}

// ---------------------------------------------------------------------------
// Çizim (core/drawcalc.h, apps/draw.h)
// ---------------------------------------------------------------------------
static void testDraw() {
  group("çizim hesapları");
  {
    int16_t line[22];
    for (int i = 0; i <= 10; i++) line[2 * i] = i * 10, line[2 * i + 1] = (i % 2) ? 0 : 0;
    line[7] = 0;
    CHECK(drSimplify(line, 11, 0.6f) == 2 && line[2] == 100);
    int16_t corner[] = {0, 0, 10, 0, 20, 0, 20, 10, 20, 20};
    CHECK(drSimplify(corner, 5, 0.6f) == 3 && corner[2] == 20 && corner[3] == 0);
    int bx = 100, by = 5;
    drSnap45(0, 0, bx, by);
    CHECK(bx == 100 && by == 0);
    bx = 70, by = 66;
    drSnap45(0, 0, bx, by);
    CHECK(bx == by && bx > 60);
    bx = 70, by = 40;  // 30°: dokunulmaz
    drSnap45(0, 0, bx, by);
    CHECK(bx == 70 && by == 40);
    CHECK(drGridSnap(29, 20, 0) == 20 && drGridSnap(31, 20, 30) == 30 && drGridSnap(-11, 20, 0) == -20 && drGridSnap(41, 20, 30) == 50);
    int16_t tp[2 * 20];
    const char* t = "Çizim · ğüş";
    drTextPack(tp, 5, 40, 1, t, strlen(t));
    char out[DR_TEXT_MAX + 1];
    CHECK(drTextUnpack(tp, drTextPts(strlen(t)), out) == (int)strlen(t) && !strcmp(out, t) && tp[0] == 5 && tp[3] == 1);
    CHECK(drTextUnpack(tp, 2, out) == 0);  // nokta sayısı yazıya yetmiyor: bozuk sayılır
    CHECK(drSegDist(5, 5, 0, 0, 10, 0) == 5.f && drSegDist(-3, 4, 0, 0, 10, 0) == 5.f);
  }

  group("çizim düzenleyici");
  appOpen(&APP_DRAW);
  SD.remove(DRAW_DIR "/Test.cizim");
  drEdit(DRAW_DIR "/Test.cizim");
  CHECK(drEditing && drDoc.it.empty());
  drTool = DT_PEN, drSize = 4, drColor = 6, drMirror = false;
  drRaw(TE_DOWN, 20, 100);
  for (int i = 1; i <= 40; i++) drRaw(TE_MOVE, 20 + i * 5, 100);
  drRaw(TE_UP, 220, 100);
  CHECK(drDoc.it.size() == 1 && drDoc.it[0].n <= 3 && drDoc.it[0].col == DR_COLS[6]);  // düz çizgi seyreltildi
  CHECK(tft.readPixel(120, 100) == DR_COLS[6]);
  drUndo();
  CHECK(drDoc.it[0].hid && tft.readPixel(120, 100) == drDoc.paper);
  drRedo();
  CHECK(!drDoc.it[0].hid && tft.readPixel(120, 100) == DR_COLS[6] && drOpPos == 1);
  // dikdörtgen + ayna: iki öğe, tek adım
  drMirror = true;
  drTool = DT_RECTF;
  drRaw(TE_DOWN, 20, 150);
  g_ms += 50;
  drRaw(TE_MOVE, 50, 170);
  g_ms += 50;
  drRaw(TE_UP, 60, 180);
  drMirror = false;
  CHECK(drDoc.it.size() == 3 && drDoc.it[2].kind == DK_RECTF && drDoc.pts[drDoc.it[2].start * 2] == SCR_W - 1 - 20);
  CHECK(tft.readPixel(40, 165) == DR_COLS[6] && tft.readPixel(SCR_W - 1 - 40, 165) == DR_COLS[6]);
  drUndo();
  CHECK(drDoc.it[1].hid && drDoc.it[2].hid);
  drRedo();
  // silgi: dokunulan öğe gider, geri alınınca döner
  drTool = DT_ERASER;
  drRaw(TE_DOWN, 40, 165);
  drRaw(TE_UP, 40, 165);
  CHECK(drDoc.it[1].hid && !drDoc.it[2].hid && tft.readPixel(40, 165) == drDoc.paper);
  drUndo();
  CHECK(!drDoc.it[1].hid);
  // yeni iş yinelenebilecekleri siler (geri alınmış dikdörtgenler gizli kalır)
  drUndo();
  int before = drOpPos;
  drTool = DT_LINE;
  drRaw(TE_DOWN, 100, 200);
  g_ms += 50;
  drRaw(TE_UP, 160, 203);  // 45°'ye yaslanır: yatay
  CHECK((int)drOps.size() == before + 1 && drOpPos == (int)drOps.size() && drDoc.it[1].hid && drDoc.it.back().kind == DK_LINE &&
        drDoc.pts[drDoc.it.back().start * 2 + 3] == 200);
  drColor = 0;
  drSize = 12;
  drAddText(30, 60, "Ölçü 1:2");
  CHECK(drDoc.it.back().kind == DK_TEXT && drDoc.it.back().w == 2);
  // damlalık
  drTool = DT_PICK;
  drDrawTool = DT_PEN;
  drColor = 0;
  tap(120, 100);
  CHECK(drColor == 6 && drTool == DT_PEN);
  // kaydet, yeniden aç
  drDoc.flags |= DRF_GRID;
  drDoc.paper = DR_PAPERS[2];
  drDirty = true;
  int visible = 0;
  for (auto& it : drDoc.it) visible += !it.hid;
  CHECK(drSave());
  DrDoc d;
  CHECK(drLoad(DRAW_DIR "/Test.cizim", d) && (int)d.it.size() == visible && d.paper == DR_PAPERS[2] && (d.flags & DRF_GRID));
  CHECK(d.it.back().kind == DK_TEXT && d.it[0].kind == DK_PEN);
  // resim olarak kaydet
  String out;
  CHECK(drExport(d, "Test", out) && out == DR_EXPORT_DIR "/Test.bmp");
  {
    File f = SD.open(out);
    CHECK(f && f.size() == 54 + 320 * 3 * 210);
    uint8_t px[3];
    f.seek(54 + (209 - (100 - DR_CY)) * 960 + 120 * 3);  // aşağıdan yukarı: (120, 100)
    f.read(px, 3);
    uint16_t c = DR_COLS[6];
    CHECK(px[2] >> 3 == (c >> 11) && px[1] >> 2 == ((c >> 5) & 63) && px[0] >> 3 == (c & 31));
    f.close();
    SD.remove(out);
  }
  // sayfa sınırı
  drCompact();
  CHECK(drOps.empty() && drOpPos == 0);
  CHECK(!drRoom(DR_MAXPTS));
  // temizle + geri al
  std::vector<uint16_t> ids;
  for (size_t i = 0; i < drDoc.it.size(); i++) drDoc.it[i].hid = true, ids.push_back(i);
  drPushOp(false, ids);
  drUndo();
  int vis2 = 0;
  for (auto& it : drDoc.it) vis2 += !it.hid;
  CHECK(vis2 == visible);
  drBack();
  CHECK(!drEditing && SD.exists(DRAW_DIR "/Test.cizim"));
  // eski (sürüm 2) dosya açılır
  {
    File f = SD.open(DRAW_DIR "/Eski.cizim", FILE_WRITE);
    uint8_t h[7] = {'D', 'X', 'E', 'L', 2, 1, 0};
    f.write(h, 7);
    uint8_t s0[5] = {3, 2, 0, 0x1F, 0};
    f.write(s0, 5);
    int16_t pp[4] = {10, 50, 60, 90};
    f.write((uint8_t*)pp, 8);
    f.close();
    DrDoc e;
    CHECK(drLoad(DRAW_DIR "/Eski.cizim", e) && e.it.size() == 1 && e.it[0].kind == DK_PEN && e.it[0].col == 0x1F && e.it[0].n == 2 &&
          e.paper == C_BG);
    SD.remove(DRAW_DIR "/Eski.cizim");
  }
  SD.remove(DRAW_DIR "/Test.cizim");
  appExit();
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

// ---------------------------------------------------------------------------
// Mağaza (apps/store.h) ve mağazadaki Lua uygulamaları (firmware/lua/magaza)
// ---------------------------------------------------------------------------
static int luaIndexOf(const char* name) {
  luaScanned = false;
  for (int i = 0; i < luaAppCount(); i++)
    if (luaAppLabel(i) == name) return i;
  return -1;
}
static void luaRunFrames(int n, int tapEvery = 0, int tx = 160, int ty = 120) {
  for (int i = 0; i < n; i++) {
    g_ms += 40;
    if (tapEvery && i % tapEvery == tapEvery - 1) tap(tx, ty);
    shellTick();
  }
}
static String sdRead(const char* vp) {
  File f = SD.open(vp);
  String s = f ? f.readString() : String();
  if (f) f.close();
  return s;
}
static void testStore() {
  group("mağaza");
  appOpen(&APP_STORE);
  CHECK(stApps.size() >= 3);
  int pong = -1;
  for (size_t i = 0; i < stApps.size(); i++) {
    CHECK(stApps[i].state == 0 && stApps[i].desc.length() > 10 && stApps[i].perm & LP_EKRAN);
    if (stApps[i].name == "Pong") pong = i;
  }
  CHECK(pong >= 0);
  for (size_t r = 0; r < stApps.size() && r < (size_t)ST_ROWS; r++) stTap(270, HDR_H + r * ST_ROW + 20);  // Kur
  for (size_t r = 0; r < stApps.size() && r < (size_t)ST_ROWS; r++) CHECK(stApps[r].state == 1 && SD.exists(stPath(stApps[r])));
  {  // kurulu dosya paketinkinden farklıysa güncelleme görünür
    File f = SD.open(stPath(stApps[pong]), FILE_APPEND);
    f.print("-- yerel değişiklik\n");
    f.close();
    stState(stApps[pong]);
    CHECK(stApps[pong].state == 2);
    stTap(270, HDR_H + pong * ST_ROW + 20);
    CHECK(stApps[pong].state == 1);
  }
  appExit();

  group("mağaza uygulamaları");
  const char* names[] = {"Pong", "Nefes", "Deneme", "Mayın Tarlası"};
  for (const char* nm : names) {
    int i = luaIndexOf(nm);
    CHECK(i >= 0);
    if (i < 0) continue;
    luaAppOpen(i);
    CHECK(ov.kind == OV_DIALOG);  // izinler sorulur
    if (ov.cb) ov.cb(1);
    ov = Overlay();
    luaRunFrames(10);
    if (!strcmp(nm, "Deneme")) {
      tap(150, 88);   // Türkçe: doğru kutusu
      luaRunFrames(2);
      tap(118, 204);  // 3
      luaRunFrames(2);
      tap(222, 204);  // 5
      luaRunFrames(2);
      tap(274, 230);  // tamam
      luaRunFrames(2);
      tap(200, 88);   // Türkçe: yanlış kutusu
      luaRunFrames(2);
      tap(66, 204);   // 2
      luaRunFrames(2);
      tap(274, 230);
      luaRunFrames(2);
      tap(220, 45);   // Kaydet
      luaRunFrames(4);
      String k = sdRead(LUA_APPS_DIR "/veri/deneme/denemeler.txt");
      CHECK(k.indexOf(";TYT;35,2;0,0;0,0;0,0") > 0);
      if (k.indexOf(";TYT;35,2") < 0) printf("    kayıt: %s\n", k.c_str());
      tap(280, 45);   // Geçmiş
      luaRunFrames(4);
    } else if (!strcmp(nm, "Mayın Tarlası")) {
      for (int t = 0; t < 30; t++) {  // rastgele hücreler: açılır, biter ya da kazanılır; hata olmamalı
        tap(28 + 11 + (t * 7 % 12) * 22, 30 + 28 + 11 + (t * 5 % 8) * 22);
        luaRunFrames(3);
      }
      tap(270, 40);  // Bayrak / Yeni oyun
      luaRunFrames(3);
    } else {
      luaRunFrames(250, 60, 30, 150);
    }
    CHECK(!luaHasError());
    if (luaHasError()) printf("    %s: %s\n", nm, luaErr.c_str());
    appExit();
  }
}

static void testShot() {
  group("ekran görüntüsü");
  homeShow();
  tft.fillRect(0, 0, 10, 10, 0xF800);  // sol üst kırmızı
  String p = phScreenshot();
  CHECK(p.startsWith("/daxen/foto/ekran-") && SD.exists(p));
  {
    File f = SD.open(p);
    CHECK(f.size() == 54 + 320 * 3 * 240);
    uint8_t px[3];
    f.seek(54 + 239 * 960);  // aşağıdan yukarı: en üst satır en sonda
    f.read(px, 3);
    CHECK(px[2] == 0xFF && px[1] == 0 && px[0] == 0);
    f.close();
  }
  SD.remove(p);
  tft.fillRect(0, 0, 320, 240, 0x1234);  // okunamayan ekran gibi: hepsi aynı renk
  CHECK(phScreenshot() == "-");
  homeShow();
  // Terminal komutu: biraz sonra alınır
  CmdOut o = termExec("screenshot");
  CHECK(shotAt != 0 && o.lines[0].indexOf("ekran görüntüsü") >= 0);
  g_ms += 400;
  shellTick();
  CHECK(shotAt == 0);
  int n = 0;
  File d = SD.open("/daxen/foto");
  for (File f = d.openNextFile(); f; f = d.openNextFile()) n += String(f.name()).indexOf("ekran-") >= 0;
  CHECK(n == 1);
}

// Smaç: bir atışı baştan sona oynatır (dokun, sürükle, bırak; potaya girene ya da düşene kadar)
static void smShot(int dx, int dy) {
  smRaw(TE_DOWN, 160, 150);
  smRaw(TE_MOVE, 160 + dx / 2, 150 + dy / 2);
  smRaw(TE_UP, 160 + dx, 150 + dy);
  for (int i = 0; i < 400 && smSt != SM_READY && smSt != SM_OVER; i++) {
    g_ms += 16;
    smTick();
  }
}
static void testSmac() {
  group("Smaç");
  appOpen(&APP_GAMES);
  appOpenChild(&APP_SMAC);
  CHECK(smLoaded && smSt == SM_READY && smH[smCur].used && smH[smNext].used && smH[smNext].y < smH[smCur].y);
  // kısa sürükleme atış değildir
  smRaw(TE_DOWN, 160, 150);
  smRaw(TE_UP, 163, 154);
  CHECK(smSt == SM_READY);
  // aşağı doğru nişan atış değildir
  smRaw(TE_DOWN, 160, 150);
  smRaw(TE_MOVE, 160, 100);
  CHECK(smNDots == 0);
  smRaw(TE_UP, 160, 100);
  CHECK(smSt == SM_READY);
  // nişan: noktalar ve pota dönüşü
  smRaw(TE_DOWN, 160, 150);
  smRaw(TE_MOVE, 190, 200);
  CHECK(smSt == SM_AIM && smNDots > 5 && smH[smCur].ang < -0.1f);
  smRaw(TE_UP, 160, 151);  // geri bırakınca iptal
  CHECK(smSt == SM_READY && smH[smCur].ang == 0);
  // potaya giren bir atış bulunur (sıradaki pota sağda)
  int found = 0;
  for (int dx = -80; dx <= 0 && !found; dx += 4)
    for (int dy = 20; dy <= 90 && !found; dy += 4) {
      smNew();
      smShot(dx, dy);
      if (smScore >= 1) found = 1;
    }
  CHECK(found && smSt == SM_READY && smH[smCur].used && smH[smNext].used);
  CHECK(smSY(smH[smCur].y) > 180 && smSY(smH[smCur].y) < 192);  // kamera kaydı
  int used = 0;
  for (auto& h : smH) used += h.used;
  CHECK(used == 2);  // ekrandan çıkan eski pota bırakıldı
  // ıska: top aşağı düşer, oyun biter, en iyi skor kaydedilir
  uint32_t sc = smScore;
  smRaw(TE_DOWN, 160, 150);
  smRaw(TE_MOVE, 100, 160);
  smRaw(TE_UP, 60, 155);  // sağa doğru yatık, zayıf: duvara çarpıp düşer ya da geri gelir
  for (int i = 0; i < 400 && smSt != SM_OVER && smSt != SM_READY; i++) {
    g_ms += 16;
    smTick();
  }
  if (smSt == SM_READY) {  // geri potaya düştüyse bir daha: bu kez kesin aşağı
    smSt = SM_FLY;
    smVx = 0, smVy = 300;
    smBy = smH[smCur].y + 40;
    for (int i = 0; i < 100 && smSt != SM_OVER; i++) {
      g_ms += 16;
      smTick();
    }
  }
  CHECK(smSt == SM_OVER && smScore == sc && smBest >= sc);
  {
    prefs.begin("smac", true);
    CHECK(prefs.getUInt("best", 0) == smBest);
    prefs.end();
  }
  smRaw(TE_DOWN, 160, 155);  // Yeniden
  CHECK(smSt == SM_READY && smScore == 0);
  appExit();
}

static void testGizli() {
  group("gizli özellikler");
  homeShow();
  const char* files[] = {"vane.lua", "uyanis.lua", "hayalet.lua", "radar.lua", "bilinmeyen.lua"};
  const char* names[] = {"Project VANE", "Developer Awakening", "Ghost Protocol", "Dark Radar", "The Unknown"};
  for (int k = 0; k < 5; k++) {
    gizliAc(files[k]);
    bool open = curApp == &APP_LUA && luaRunName == names[k] && SD.exists(String(LUA_GIZLI_DIR "/") + files[k]);
    for (int i = 0; i < 300 && open; i++) {  // 12 sn: yağmur, yazılar, radar turları
      g_ms += 40;
      shellTick();
    }
    if (!open) printf("    açılmadı: %s (app %s, ad %s, pid %d %d)\n", files[k], curApp ? curApp->label : "-", luaRunName.c_str(), (int)kAlive(luaPid), luaPid);
    CHECK(open && !luaHasError());
    if (luaHasError()) printf("    %s: %s\n", files[k], luaErr.c_str());
    if (k == 3) CHECK(luaRunPerm == (LP_EKRAN | LP_WIFI));
    appExit();
  }
  // tetikler: terminalin gizli komutları yardımda görünmez
  CmdOut h = termExec("help");
  bool listed = false;
  for (auto& l : h.lines) listed |= l.indexOf("ghost") >= 0 || l.indexOf("radar") >= 0 || l.indexOf("awaken") >= 0;
  CHECK(!listed);
  homeShow();
  termExec("ghost");
  CHECK(curApp == &APP_LUA && luaRunName == "Ghost Protocol");
  appExit();
  CHECK(termExec("awaken").lines[0].indexOf("geliştirici") >= 0);
  // Project VANE: Sistem sayfasında logoya beş dokunuş
  settingsOpenPage(SP_SYSTEM);
  for (int i = 0; i < 4; i++) tap(40, HDR_H + 20);
  CHECK(curApp == &APP_SETTINGS);
  tap(40, HDR_H + 20);
  CHECK(curApp == &APP_LUA && luaRunName == "Project VANE");
  appExit();
  // Dark Radar: Ağ'da Wi-Fi sekmesinin adına uzun basış
  openApp(AID_NETWORK);
  CHECK(curApp->hold && !curApp->hold(80, HDR_H + 12) && curApp == &APP_NETWORK);
  CHECK(curApp->hold(234, HDR_H + 12) && curApp == &APP_LUA && luaRunName == "Dark Radar");
  appExit();
  appExit();
  // Developer Awakening: geliştirici seviyesi ilk kez açılınca bir kez
  prefs.begin("cs", false);
  prefs.remove("gzdev");
  prefs.end();
  authSetPin("2468");
  homeShow();
  termExec("dev");
  typePin("2468");
  CHECK(curApp == &APP_LUA && luaRunName == "Developer Awakening");
  appExit();
  authDevOff();
  termExec("dev");
  typePin("2468");
  CHECK(curApp != &APP_LUA);
  authClearPin();
  homeShow();
  CHECK(!termExec("ghost").lines.empty());
  appExit();
  homeShow();
}

static void testDesk() {
  group("masaüstü: sistem menüsü ve hızlı geçiş");
  homeShow();
  openApp(AID_CALC);
  openApp(AID_CLOCK);
  openApp(AID_CALC);
  CHECK(deskRecent[0] == &APP_CALC && deskRecent[1] == &APP_CLOCK);
  drag(160, 10, 160, 150);  // başlıktan aşağı: menü açılır, uygulama kapanmaz
  CHECK(ov.kind == OV_PANEL && curApp == &APP_CALC);
  shot("16b-sistem-menusu");
  drag(160, 150, 160, 20);  // yukarı: kapanır
  CHECK(ov.kind == OV_NONE && curApp == &APP_CALC);
  drag(160, 120, 160, 220);  // ortadan aşağı kaydırma menüyü açmaz
  CHECK(ov.kind == OV_NONE);
  sysMenuOpen();
  tap(6 + 78 + 30, SM_APP_Y + 30);  // ikinci son kullanılan: Saat
  CHECK(ov.kind == OV_NONE && curApp == &APP_CLOCK);
  sysMenuOpen();
  tap(6 + 78 * 2 + 30, SM_TILE_Y + 20);  // SD kutucuğu: Ayarlar → Depolama
  CHECK(ov.kind == OV_NONE && curApp == &APP_SETTINGS);
  sysMenuOpen();
  cfg.bright = 128;
  int br = cfg.bright;
  tap(300, SM_BRI_Y + 10);  // parlaklık sağa: menü açık kalır
  CHECK(ov.kind == OV_PANEL && cfg.bright > br);
  tap(260, SM_BTN_Y + 15);  // yeniden başlat: önce onay
  CHECK(ov.kind == OV_DIALOG);
  ov = Overlay();
  homeShow();
  tap(100, 10);  // ana ekranın durum çubuğu
  CHECK(ov.kind == OV_PANEL);
  ov = Overlay();
  homeShow();

  group("BOOT: ekranı kapatma (ses ve Bluetooth sürer), çift dokunuşla açma");
  openApp(AID_CALC);
  sysScreenOff();
  CHECK(scrOff && tft.lastCmd == 0x28);
  tap(10, 10);  // kapalıyken tek dokunuş: açmaz (istemeden uyanmasın), geri düğmesine de basmaz
  CHECK(scrOff && curApp == &APP_CALC);
  g_ms += 1000;
  tap(10, 10);  // geç gelen ikinci dokunuş yeni bir ilk dokunuş sayılır
  CHECK(scrOff && curApp == &APP_CALC);
  g_ms += 1000;
  tap(10, 10);
  tap(10, 10);  // çift dokunuş: yalnızca açar
  CHECK(!scrOff && tft.lastCmd == 0x29 && curApp == &APP_CALC);
  tap(10, 10);  // açıkken: geri
  CHECK(curApp != &APP_CALC);
  sysScreenOff();
  drag(160, 10, 160, 150);  // kapalıyken kaydırma menü açmaz, ekranı da açmaz
  CHECK(scrOff && ov.kind == OV_NONE);
  g_ms += 1000;
  tap(160, 150), tap(160, 150);
  CHECK(!scrOff && ov.kind == OV_NONE);
  homeShow();
}

static void testSession() {
  group("Oturumlar: yazılım işareti");
  {
    FwMark a("CSFW:");
    const char* p1 = "xx\xe9" "CSF";
    const char* p2 = "W:cyd_st7789:87;yy";
    CHECK(!a.feed((const uint8_t*)p1, strlen(p1)));
    CHECK(a.feed((const uint8_t*)p2, strlen(p2)) && a.variant == "cyd_st7789" && a.build == 87);  // sınırda bölünmüş
    FwMark m("DXMU:");
    const char* q = "CSFW:cyd:90; DXMU:cyd:abc; DXMU:cyd:91;";
    CHECK(m.feed((const uint8_t*)q, strlen(q)) && m.variant == "cyd" && m.build == 91);  // sayısız sürüm atlanır
    FwMark n("DXMU:");
    const char* r = "DXMU:cyd:91 CSFW:cyd:90;";
    CHECK(!n.feed((const uint8_t*)r, strlen(r)));  // ';' olmadan kesilen işaret sayılmaz
  }
  group("Oturumlar: seçim ve geçiş");
  ssPut("son", SS_TOOLS);
  ssSetAsk(false);
  CHECK(ssBootPick() == SS_TOOLS && ssOnceUsed < 0);  // sorulmaz: son oturum
  ssSetOnce(SS_MUSIC);
  CHECK(ssBootPick() == SS_MUSIC && ssOnceUsed == SS_MUSIC && ssLast() == SS_MUSIC);  // bir kerelik istek
  CHECK(ssTakeOnce() == -1);                                                          // okununca silindi
  ssSetAsk(true);
  uint32_t t0 = g_ms;
  CHECK(ssBootPick() == SS_MUSIC && g_ms - t0 >= SS_ASK_MS);  // dokunulmadı: süre dolunca son oturum
  shot("29-oturum-secimi");
  ssBootNote = "Müzik oturumu beklenmedik şekilde kapandı";
  CHECK(ssBootPick(SS_TOOLS, true) == SS_TOOLS && ssLast() == SS_TOOLS);  // çöktü: Araçlar önerilir
  shot("29b-oturum-secimi-cokme");
  ssBootNote = "";
  ssSetAsk(false);
  CHECK(ssBootPick(SS_TOOLS, true) == SS_TOOLS && g_ms - t0 >= 2 * SS_ASK_MS);  // sor kapalı olsa da sorulur
  ssSetAsk(true);
  // Araçlar'daki "Müzik" ekranı: açılışta sor anahtarı, geçiş onayı
  openApp(AID_SESSION);
  shot("28-muzik-oturumu");
  CHECK(curApp == &APP_SESSION && !strcmp(APP_SESSION.label, "Müzik"));
  tap(160, SSA_ASK_Y + 14);
  CHECK(!ssAsk());
  tap(160, SSA_ASK_Y + 14);
  CHECK(ssAsk());
  int r0 = g_restarts;
  g_ssSwitch = -1;
  tap(160, SSA_Y + 20);
  CHECK(ov.kind == OV_DIALOG);
  auto cb = ov.cb;
  ov = Overlay();
  cb(0);  // vazgeç
  CHECK(g_ssSwitch == -1 && g_restarts == r0);
  tap(160, SSA_Y + SSA_STEP + 20);  // ikinci satır: telefondan müzik
  shot("28b-telefondan-muzik");
  cb = ov.cb;
  ov = Overlay();
  cb(1);
  CHECK(g_ssSwitch == SS_AKIS && ssTakeOnce() == SS_AKIS);
  ssSetOnce(SS_AKIS);
  CHECK(ssBootPick() == SS_AKIS && ssLast() == SS_AKIS);  // o da "son oturum" olur
  r0 = g_restarts;
  tap(160, SSA_Y + 20);
  cb = ov.cb;
  ov = Overlay();
  cb(1);
  CHECK(g_ssSwitch == SS_MUSIC && g_restarts == r0 + 1 && ssTakeOnce() == SS_MUSIC);
  homeShow();

  group("Wi-Fi'yi kapatma");
  settingsOpenPage(SP_WIFI);
  int r1 = g_restarts;
  tap(hdrActX(1) + 14, 14);  // güç simgesi
  CHECK(ov.kind == OV_DIALOG);
  cb = ov.cb;
  ov = Overlay();
  cb(1);
  CHECK(g_wifiSetOff == 1 && g_restarts == r1 + 1);
  wifiOff = true;  // yeniden başlamış say
  settingsOpenPage(SP_WIFI);
  shot("27-wifi-kapali");
  CHECK(setMainValue(0) == "Kapalı");
  tap(160, 214);
  cb = ov.cb;
  ov = Overlay();
  cb(1);
  CHECK(g_wifiSetOff == 0 && g_restarts == r1 + 2);
  wifiOff = false;
  homeShow();
}

static void testMarket() {
  group("Piyasa: ayrıştırma ve biçim");
  static MkItem it[MK_MAX];
  uint32_t stamp = 0;
  int errs = -1;
  int n = mkParse(MK_SAMPLE, strlen(MK_SAMPLE), it, MK_MAX, &stamp, &errs);
  CHECK(n == 24 && stamp == 1795890901u && errs == 0);
  CHECK(!strcmp(it[0].kod, "USDTRY") && it[0].group == MG_DOVIZ && !strcmp(it[0].fiyat, "50.745") && it[0].dec == 3);
  CHECK((it[0].flags & MKF_DEG) && (it[0].flags & MKF_CLOSED) && (it[0].flags & MKF_LOHI) && it[0].nSpark == 32);
  CHECK(it[0].spark[0] == mkSparkVal('o') && it[0].spark[31] == mkSparkVal('J') && it[0].t == 1795817341u);
  CHECK_NEAR(it[0].lo, 50.727, 1e-3);
  CHECK(it[4].group == MG_ALTIN && (it[4].flags & MKF_CALC) && !(it[4].flags & MKF_CLOSED) && it[4].nSpark == 15);
  CHECK(!strcmp(it[7].ad, "BIST 100") && it[7].gec == 15 && !it[7].birim[0]);
  CHECK(it[12].group == MG_KRIPTO && it[12].tl == 3017264u && it[12].deg < 0);
  const MkItem& h = it[15];
  CHECK(!strcmp(h.kod, "HVT") && h.group == MG_FONUM && !strcmp(h.sure, "1A") && h.rank == 1 && h.rankOf == 86);
  CHECK((h.flags & MKF_R1A) && (h.flags & MKF_R1Y) && (h.flags & MKF_RYB) && h.risk == 1 && !strcmp(h.tur, "Para piyasası"));
  CHECK_NEAR(h.r1y, 50.49, 1e-3);
  CHECK(it[16].group == MG_TOP1A && !strcmp(it[16].per, "1A") && !it[16].fiyat[0] && it[16].nSpark == 0);
  CHECK(it[19].group == MG_TOP1Y && !strcmp(it[19].per, "1Y") && it[19].risk == 7);
  // bozuk girdi: başlık yanlış, bilinmeyen grup atlanır, uzun alanlar UTF-8 harf ortasından kesilmez
  CHECK(mkParse("merhaba", 7, it, MK_MAX) == -1);
  const char* odd = "DXP\t1\t5\nG\tyeni\tYeni\nI\tX\tx\nG\tdoviz\tD\nI\tA\tŞŞŞŞŞŞŞŞŞŞŞŞŞŞŞŞŞŞŞŞ\t1.5\nE\tyahoo\tHTTP 429\n";
  CHECK(mkParse(odd, strlen(odd), it, MK_MAX, &stamp, &errs) == 1 && errs == 1 && !strcmp(it[0].kod, "A"));
  CHECK(strlen(it[0].ad) == 30 && (strlen(it[0].ad) % 2) == 0 && !(it[0].flags & MKF_DEG));
  CHECK(mkParse(MK_SAMPLE, strlen(MK_SAMPLE), it, 3) == 3);
  char b[32];
  mkFmtStr("59459.34", b, sizeof b);
  CHECK(!strcmp(b, "59.459,34"));
  mkFmtStr("5.2313", b, sizeof b);
  CHECK(!strcmp(b, "5,2313"));
  mkFmtStr("-1234567.5", b, sizeof b);
  CHECK(!strcmp(b, "-1.234.567,5"));
  mkFmtStr("123", b, sizeof b);
  CHECK(!strcmp(b, "123"));
  mkFmtStr("1234", b, sizeof b);
  CHECK(!strcmp(b, "1.234"));
  mkFmtNum(3017264, 0, b, sizeof b);
  CHECK(!strcmp(b, "3.017.264"));
  mkFmtPct(2.18f, b, sizeof b);
  CHECK(!strcmp(b, "+%2,18"));
  mkFmtPct(-0.64f, b, sizeof b);
  CHECK(!strcmp(b, "\xE2\x88\x92%0,64"));
  mkFmtPct(0.001f, b, sizeof b);
  CHECK(!strcmp(b, "%0,00"));
  mkFmtPct(111.19f, b, sizeof b);
  CHECK(!strcmp(b, "+%111,2"));

  group("Piyasa: ne zaman sorulur, fon listesi");
  CHECK(mkDue(1000, 0, 0, false, false));                       // hiç sorulmadı
  CHECK(!mkDue(60000, 0, 1000, false, false) && mkDue(122000, 0, 1000, false, false));  // olmadıysa 2 dk sonra
  CHECK(mkDue(32000, 0, 1000, true, false));                    // ekran açıkken 30 sn sonra
  CHECK(!mkDue(1000 + 20 * 60000, 1000, 1000, false, false) && mkDue(1000 + 30 * 60000, 1000, 1000, false, false));
  CHECK(!mkDue(1000 + 2 * 60000, 1000, 1000, true, false) && mkDue(1000 + 3 * 60000, 1000, 1000, true, false));
  CHECK(mkDue(9000, 5000, 1000, true, true) && !mkDue(9000, 5000, 6000, true, true));  // yenile: en sık 5 sn
  char fl[64];
  mkFonNormalize("hvt, tte;HVT,x,ABCDEF,A1,b2,c3,d4,e5", fl, sizeof fl);
  CHECK(!strcmp(fl, "HVT,TTE,A1,B2,C3") && mkFonCount(fl) == 5);
  mkFonRemove(fl, "TTE", fl, sizeof fl);
  CHECK(!strcmp(fl, "HVT,A1,B2,C3") && mkFonCount("") == 0);
  CHECK(mkFonValid("HVT") && !mkFonValid("H") && !mkFonValid("hvt") && !mkFonValid("HVT-1"));

  group("Piyasa: saklama ve ekran");
  sdRemoveTree("/daxen/piyasa.txt");
  MkStatus st0 = mkStatus();
  mkTake((const uint8_t*)"ERR\tKaynak yanıt vermedi", 25);
  CHECK(mkStatus().err == "Kaynak yanıt vermedi" && mkStatus().gen == st0.gen);
  mkTake((const uint8_t*)"<html>", 6);
  CHECK(mkStatus().err.length() && mkStatus().gen == st0.gen);
  g_ms += 1000;
  mkTake((const uint8_t*)MK_SAMPLE, strlen(MK_SAMPLE));
  MkStatus st = mkStatus();
  CHECK(st.gen == st0.gen + 1 && !st.err.length() && !st.busy && st.stamp == 1795890901u && SD.exists(MK_FILE));
  {
    std::vector<MkItem> v;
    CHECK(mkLoad(v) == 24 && v[15].group == MG_FONUM);
  }
  // SD yoksa bellekte tutulur
  sdOk = false;
  mkTake((const uint8_t*)MK_SAMPLE, strlen(MK_SAMPLE));
  {
    std::vector<MkItem> v;
    CHECK(mkLoad(v) == 24 && mkRam.length() == strlen(MK_SAMPLE));
  }
  sdOk = true;
  mkTake((const uint8_t*)MK_SAMPLE, strlen(MK_SAMPLE));
  CHECK(!mkRam.length());
  // fon listesi kalıcı, değişince hemen sorulur
  mkWant = false;
  mkSetFonlar("hvt,tte");
  CHECK(mkFonlar() == "HVT,TTE" && mkWant && mkQuery() == "fon=HVT,TTE");
  mkFonCache = "";
  CHECK(mkFonlar() == "HVT,TTE");
  mkSetFonlar("HVT");
  // ekran: açılınca istenir, sekmeler, seçim, kaydırma; kapanınca bellek bırakılır
  mkWant = false;
  openApp(AID_MARKET);
  CHECK(mkIsOpen && mkWant && mkItems.size() == 24);
  CHECK(mkCur() && !strcmp(mkCur()->kod, "USDTRY"));
  tap(160, MK_LIST_Y + 24 + 12);  // ikinci satır
  CHECK(!strcmp(mkCur()->kod, "EURTRY"));
  tap(8 + 304 * 2 / 5 + 20, MK_TAB_Y + 10);  // Borsa
  CHECK(mkTab == 2 && !strcmp(mkCur()->kod, "XU100"));
  tap(160, MK_LIST_Y + 4 * 20 + 8);  // beşinci satır (beş kalem: 20 piksel)
  CHECK(!strcmp(mkCur()->kod, "DAX"));
  mkSwipe(SW_LEFT);
  CHECK(mkTab == 3 && !strcmp(mkCur()->kod, "BTC"));
  mkSwipe(SW_LEFT);
  CHECK(mkTab == 4 && mkFonView == 0 && !strcmp(mkCur()->kod, "HVT"));
  tap(160, MK_LIST_Y + 10);  // "En iyi: 1 ay" (üçte ikinci)
  CHECK(mkFonView == 1 && !strcmp(mkCur()->kod, "SPR"));
  tap(8 + 304 * 5 / 6, MK_LIST_Y + 10);
  CHECK(mkFonView == 2 && !strcmp(mkCur()->kod, "AES"));
  mkSwipe(SW_UP);  // beş fon, dört satır: kayar
  CHECK(mkScroll == 1);
  tap(160, MK_LIST_Y + 22 + 3 * MK_ROW_FON + 5);  // son görünen satır = beşinci fon
  CHECK(!strcmp(mkCur()->kod, "BIH"));
  tap(100, MK_HERO_Y + 30);  // kahraman: takibe al menüsü
  CHECK(ov.kind == OV_MENU && ov.opts.size() == 1);
  {
    auto cb = ov.cb;
    ov = Overlay();
    cb(0);
  }
  CHECK(mkFonlar() == "HVT,BIH");
  mkSwipe(SW_RIGHT);
  mkSwipe(SW_RIGHT);
  CHECK(mkTab == 2);
  // yeni veri gelince ekran kendini yeniler
  mkTake((const uint8_t*)MK_SAMPLE, strlen(MK_SAMPLE));
  step(3000);  // önce balon kapanır
  CHECK(mkShownGen == mkStatus().gen);
  appExit();
  CHECK(!mkIsOpen && mkItems.empty() && mkItems.capacity() == 0);
  mkSetFonlar("HVT");

  appExit();
}

static void testCards() {
  group("Kart oyunları: 21");
  auto C = [](int suit, int rank) { return (uint8_t)(suit * 13 + rank); };
  uint8_t h1[] = {C(0, 0), C(1, 12)};
  bool soft = false;
  CHECK(bjValue(h1, 2, &soft) == 21 && soft && bjNatural(h1, 2));
  uint8_t h2[] = {C(0, 0), C(1, 0), C(2, 8)};
  CHECK(bjValue(h2, 3, &soft) == 21 && soft && !bjNatural(h2, 3));
  uint8_t h3[] = {C(0, 9), C(1, 8), C(2, 4)};
  CHECK(bjValue(h3, 3, &soft) == 24 && !soft);
  uint8_t h4[] = {C(0, 0), C(1, 5), C(2, 9)};
  CHECK(bjValue(h4, 3, &soft) == 17 && !soft);  // As 1 sayılır
  bj = BjState();
  bj.chips = 1000, bj.bet = 50, bj.top = 52;
  bjDeal();
  CHECK(bj.np == 2 && bj.nd == 2 && (bj.phase == BJ_PLAY || bj.phase == BJ_DONE));
  // elle kurulan eller: ödemeler
  auto setHands = [&](std::initializer_list<uint8_t> p, std::initializer_list<uint8_t> d) {
    bj.np = bj.nd = 0;
    for (uint8_t c : p) bj.p[bj.np++] = c;
    for (uint8_t c : d) bj.d[bj.nd++] = c;
    bj.doubled = false;
  };
  bj.chips = 950, bj.bet = 50, bj.phase = BJ_PLAY;
  setHands({C(0, 9), C(1, 8)}, {C(2, 9), C(3, 6)});  // 19'a 17
  bjStand();
  CHECK(bj.phase == BJ_DEALER);
  CHECK(bjDealerStep() && bj.phase == BJ_DONE && bj.result == BJR_WIN && bj.chips == 1050);  // 17'de durdu
  bj.chips = 950, bj.phase = BJ_PLAY;
  setHands({C(0, 9), C(1, 7)}, {C(2, 9), C(3, 7)});  // 18'e 18
  bjStand();
  bjDealerStep();
  CHECK(bj.result == BJR_PUSH && bj.chips == 1000);
  bj.chips = 950, bj.phase = BJ_PLAY;
  setHands({C(0, 9), C(1, 9)}, {C(2, 0), C(3, 5)});  // yumuşak 17'de de durur: 20'ye 17
  bjStand();
  bjDealerStep();
  CHECK(bj.nd == 2 && bj.result == BJR_WIN);
  // ikiye katlama: bahis iki kat, tek kart, kazanınca iki katı
  bj.chips = 950, bj.phase = BJ_PLAY;
  setHands({C(0, 4), C(1, 5)}, {C(2, 9), C(3, 7)});
  kgDeck(bj.deck);
  bj.top = 9;  // sıradaki kart: maça 10
  CHECK(bjCanDouble());
  bjDouble();
  CHECK(bj.doubled && bj.np == 3 && bj.chips == 900 && bj.phase == BJ_DEALER);
  bjDealerStep();
  CHECK(bj.result == BJR_WIN && bj.chips == 1100);
  // 21'i geçince kaybeder; çip bitince kasa yeniden verir
  bj.chips = 0, bj.bet = 10, bj.phase = BJ_PLAY;
  setHands({C(0, 9), C(1, 9)}, {C(2, 9), C(3, 7)});
  bj.top = 12;  // maça papaz
  bjHit();
  CHECK(bj.phase == BJ_DONE && bj.result == BJR_LOSE && bj.chips == 0);
  bjNewRound();
  CHECK(bj.chips == BJ_START && bj.refill && bj.phase == BJ_BET && kgGet("bj_cip") == BJ_START);
  // ekran: oyun listesi → kart oyunları → 21
  openApp(AID_GAMES);
  appOpenChild(&APP_KG_HUB);
  tap(160, KG_Y + 20);
  CHECK(curApp == &APP_BJ && bj.phase == BJ_BET);
  uint32_t before = bj.chips;
  tap(250, BJ_BAR + 20);  // Dağıt
  CHECK(bj.np == 2 && (bj.phase == BJ_DONE || bj.chips == before - bj.bet));  // blackjack çıkarsa el hemen biter
  while (bj.phase == BJ_PLAY) tap(150, BJ_BAR + 20);  // Dur
  for (int i = 0; i < 20 && bj.phase == BJ_DEALER; i++) step(500);
  CHECK(bj.phase == BJ_DONE);
  // yarım elden çıkınca bahis geri
  tap(250, BJ_BAR + 20);
  tap(250, BJ_BAR + 20);
  if (bj.phase == BJ_PLAY) {
    uint32_t c = bj.chips + bj.bet;
    appExit();
    CHECK(bj.chips == c && kgGet("bj_cip") == c);
  } else {
    appExit();
  }
  CHECK(curApp == &APP_KG_HUB);

  group("Kart oyunları: Pişti");
  CHECK(psCardPts(C(2, 9)) == 3 && psCardPts(C(3, 1)) == 2 && psCardPts(C(1, 0)) == 1 && psCardPts(C(0, 10)) == 1 && psCardPts(C(0, 9)) == 0);
  ps = PsState();
  ps.top = 52;
  ps.s[0].nh = 2, ps.s[0].hand[0] = C(1, 4), ps.s[0].hand[1] = C(0, 10);
  ps.s[1].nh = 2, ps.s[1].hand[0] = C(2, 10), ps.s[1].hand[1] = C(3, 2);
  ps.np = 1, ps.pile[0] = C(0, 4), ps.hidden = 0;
  psPlay(0, 0);  // beşliye beşli: pişti
  CHECK(ps.np == 0 && ps.s[0].pisti == 1 && ps.s[0].pts == 10 && ps.s[0].cards == 2 && ps.last == 0 && ps.turn == 1);
  psPlay(1, 1);  // DAXEN üçlü atar (boş yere)
  CHECK(ps.np == 1 && ps.s[1].cards == 0);
  psPlay(0, 0);  // vale ile tek kartı alır: pişti değil
  CHECK(ps.np == 0 && ps.s[0].pisti == 1 && ps.s[0].cards == 4 && ps.s[0].pts == 11);
  ps.np = 1, ps.pile[0] = C(1, 10);
  psPlay(1, 0);  // valeye vale: çift pişti; eller bitti, deste yok: el sonu
  CHECK(ps.s[1].pisti == 1 && ps.s[1].pts == 20 + 2 && ps.phase != PS_PLAY);
  CHECK(ps.major[0] && ps.hand[0] == 11 + 3 && ps.hand[1] == 22);
  // DAXEN alabildiğini alır, valeyi boşa harcamaz
  ps = PsState();
  ps.top = 52;
  ps.np = 3, ps.pile[0] = C(0, 2), ps.pile[1] = C(1, 3), ps.pile[2] = C(2, 6);
  ps.s[1].nh = 3, ps.s[1].hand[0] = C(3, 10), ps.s[1].hand[1] = C(0, 6), ps.s[1].hand[2] = C(1, 8);
  CHECK(psAiPick() == 1);
  ps.np = 4, ps.pile[3] = C(0, 3);
  CHECK(psAiPick() == 0);  // dört kartlık yığını valeyle alır
  ps.np = 3;
  ps.pile[2] = C(2, 5);
  CHECK(psAiPick() == 1 || psAiPick() == 2);  // eşleyemiyor: valeyi saklar, değersiz kartı atar
  // bütün bir el: 52 kart dağılır, kart puanları 13 eder
  for (int g = 0; g < 30; g++) {
    ps = PsState();
    psNewGame();
    int guard = 0;
    while (ps.phase == PS_PLAY && guard++ < 200) {
      if (ps.turn == 0) psPlay(0, rnd(ps.s[0].nh));
      else psPlay(1, psAiPick());
    }
    int cardPts = ps.s[0].pts + ps.s[1].pts - 10 * (ps.s[0].pisti + ps.s[1].pisti);
    bool okCards = ps.s[0].cards + ps.s[1].cards == 52;
    if (!(ps.phase != PS_PLAY && okCards && cardPts >= 13 && cardPts <= 13 + 10 * (ps.s[0].pisti + ps.s[1].pisti))) {
      CHECK(false);
      break;
    }
  }
  CHECK(ps.phase != PS_PLAY);
  // ekran: el sonu → sonraki el
  appOpenChild(&APP_PISTI);
  CHECK(curApp == &APP_PISTI && ps.phase == PS_PLAY && ps.s[0].nh == 4 && ps.np == 4 && ps.hidden == 3);
  tap(psHandX(0) + 10, PS_HY + 20);
  CHECK(ps.s[0].nh == 3 && ps.turn == 1);
  step(1200);
  CHECK(ps.turn == 0 && ps.s[1].nh == 3);
  appExit();

  group("Kart oyunları: Klondike");
  klDeal();
  int total = kl.ns;
  for (int c = 0; c < 7; c++) {
    CHECK(kl.nc[c] == c + 1 && kl.down[c] == c);
    total += kl.nc[c];
  }
  CHECK(total == 52 && kl.ns == 24 && kl.moves == 0);
  kl = KlState();
  kl.nc[0] = 1, kl.col[0][0] = C(1, 7);  // kupa 8
  kl.nc[1] = 1, kl.col[1][0] = C(0, 6);  // maça 7
  kl.nc[2] = 1, kl.col[2][0] = C(2, 6);  // karo 7
  CHECK(klFits(C(0, 6), 0) && !klFits(C(2, 6), 0) && klFits(C(3, 12), 3) && !klFits(C(3, 11), 3));
  CHECK(klMoveFromCol(1, 0) && kl.nc[0] == 2 && kl.nc[1] == 0 && kl.moves == 1);
  CHECK(!klMoveFromCol(2, 0));  // kırmızı yediliye yer yok (boş sütun yalnızca papaz)
  CHECK(klUndo.size() == 1);
  kl = klUndo.back();
  klUndo.pop_back();
  CHECK(kl.nc[1] == 1 && kl.moves == 0);
  // temel: as önce
  kl = KlState();
  kl.nw = 1, kl.waste[0] = C(3, 0);
  CHECK(klMoveWaste() && kl.found[3] == 1 && kl.nw == 0);
  // deste: aç, bitince geri
  kl = KlState();
  kl.ns = 2, kl.stock[0] = C(0, 3), kl.stock[1] = C(0, 4);
  klStock();
  klStock();
  CHECK(kl.ns == 0 && kl.nw == 2 && kl.waste[1] == C(0, 3));
  klStock();
  CHECK(kl.ns == 2 && kl.nw == 0 && kl.stock[1] == C(0, 4));  // sıra korunur
  // bitir: hepsi açıkken kalanlar temele, kazanınca istatistik
  kl = KlState();
  for (int s = 0; s < 4; s++) kl.found[s] = 11;
  for (int s = 0; s < 4; s++) kl.nc[s] = 2, kl.col[s][0] = C(s, 12), kl.col[s][1] = C(s, 11);
  CHECK(klCanFinish());
  uint32_t wins = kgGet("kl_kaz");
  int guard = 0;
  while (klFinishStep() && guard++ < 20) {
  }
  CHECK(kl.won && kgGet("kl_kaz") == wins + 1);
  // dokunarak oynanabilir: açılışta dağıtır, karta dokununca taşınır ya da "yer yok" der
  kl = KlState();
  appOpenChild(&APP_KLON);
  CHECK(kl.ns == 24 && klUndo.capacity() >= (size_t)KL_UNDO);
  for (int i = 0; i < 60 && !kl.won; i++) {
    int c = i % 9;
    if (c == 7) tap(klX(0) + 10, KL_TOP + 10);
    else if (c == 8) tap(klX(1) + 10, KL_TOP + 10);
    else if (kl.nc[c]) tap(klX(c) + 10, klCardY(c, kl.nc[c] - 1) + 5);
  }
  int cnt = kl.ns + kl.nw;
  for (int s = 0; s < 4; s++) cnt += kl.found[s];
  for (int c = 0; c < 7; c++) cnt += kl.nc[c];
  CHECK(cnt == 52 && kl.moves > 0);
  tap(hdrActX(1) + 10, 10);  // geri al
  CHECK(kl.moves >= 0);
  appExit();
  CHECK(klUndo.capacity() == 0);
  appExit();
}

// ---------------------------------------------------------------------------
// Saat: elle ayar, takvim hesabı, DS3231 yazmaç biçimi (core/clockcalc.h), Ayarlar → Sistem → Saat
// ---------------------------------------------------------------------------
static void testClock() {
  group("Saat: elle girilen tarih-saat");
  time_t t;
  CHECK(clkParse("02.12.2026 23:45", t) == nullptr && t == clkUtc(2026, 12, 2, 20, 45, 0));  // Türkiye UTC+3
  CHECK(clkFormat(t) == "02.12.2026 23:45");
  CHECK(clkParse("1/1/26 0:00", t) == nullptr && clkFormat(t) == "01.01.2026 00:00");
  CHECK(clkParse(" 31-12-2026  23:59 ", t) == nullptr && clkFormat(t) == "31.12.2026 23:59");
  CHECK(clkParse("01.01.2027 01:00", t) == nullptr && clkSplit(t, 0).y == 2026 && clkSplit(t, 0).h == 22);  // UTC'de önceki yıl
  CHECK(clkParse("29.02.2028 12:00", t) == nullptr);  // artık yıl
  const char* bad[] = {"29.02.2027 12:00", "31.04.2027 12:00", "02.12.2026",       "02.12.2026 24:00", "02.12.2026 23:60",
                       "02.12.2019 10:00", "02.13.2026 10:00", "00.12.2026 10:00", "ab",               "02.12.2026 10:00 5",
                       "",                 "02.12.20266 10:00"};
  int rejected = 0;
  for (const char* b : bad) rejected += clkParse(b, t) != nullptr;
  CHECK(rejected == (int)(sizeof bad / sizeof bad[0]));
  bool same = true;  // takvim hesabı libc ile aynı (2023–2099)
  for (long long x = 1700000000LL; x < 4102444800LL; x += 86400LL * 37 + 3601) {
    time_t tx = (time_t)x;
    struct tm g;
    gmtime_r(&tx, &g);
    ClkParts p = clkSplit(tx, 0);
    if (p.y != g.tm_year + 1900 || p.mo != g.tm_mon + 1 || p.d != g.tm_mday || p.h != g.tm_hour || p.mi != g.tm_min ||
        p.s != g.tm_sec || p.wday != g.tm_wday || clkUtc(p.y, p.mo, p.d, p.h, p.mi, p.s) != tx)
      same = false;
  }
  CHECK(same);

  group("Saat: DS3231 yazmaçları");
  uint8_t r[7];
  clkParse("02.12.2026 23:45", t);
  dsEncode(t + 17, r);  // UTC 20:45:17, çarşamba
  CHECK(r[0] == 0x17 && r[1] == 0x45 && r[2] == 0x20 && r[3] == 3 && r[4] == 0x02 && r[5] == 0x12 && r[6] == 0x26);
  time_t back = 0;
  CHECK(dsDecode(r, back) && back == t + 17);
  uint8_t pm[7] = {0x00, 0x30, 0x40 | 0x20 | 0x11, 1, 0x05, 0x06, 0x27};  // 12 saat kipi: ÖS 11.30
  CHECK(dsDecode(pm, back) && clkSplit(back, 0).h == 23 && clkSplit(back, 0).mi == 30);
  uint8_t am[7] = {0x00, 0x00, 0x40 | 0x12, 1, 0x05, 0x06, 0x27};  // ÖÖ 12 → 00
  CHECK(dsDecode(am, back) && clkSplit(back, 0).h == 0);
  uint8_t reset[7] = {0, 0, 0, 1, 0x01, 0x01, 0x00};  // pil bitince sıfırlanmış: 2000-01-01
  uint8_t junk[7] = {0x5A, 0, 0, 1, 0x01, 0x01, 0x26};
  uint8_t feb30[7] = {0, 0, 0, 1, 0x30, 0x02, 0x26};
  CHECK(!dsDecode(reset, back) && !dsDecode(junk, back) && !dsDecode(feb30, back));

  group("Saat: Ayarlar → Sistem → Saat");
  clkSrc = CLK_NTP;
  dsState = 0;
  g_clkSet = 0;
  settingsOpenPage(SP_SYSTEM);
  tap(160, SYS_Y + 10);
  CHECK(kbm.active && kbm.title == "Saat ve tarih" && kbm.value.length() == 16);  // şimdiki saatle dolu
  typePin("31.12.2026 21:30");
  CHECK(!kbm.active && clkSrc == CLK_MANUAL && clkFormat(g_clkSet) == "31.12.2026 21:30");
  g_clkSet = 0;
  tap(160, SYS_Y + 10);
  typePin("31.02.2026 21:30");
  CHECK(g_clkSet == 0);  // hatalı tarih ayarlanmaz
  CHECK(dsText() == "takılı değil");
  dsState = 1;
  dsTempQ = 4 * 24 + 1;
  CHECK(dsText() == "var · 24 °C");
  dsState = -1;
  dsTempQ = -32768;
  appExit();

  group("Hoparlör (SPEAK soketi)");
  cfg.speaker = 0;
  g_beeps = 0;
  sysBeep(2);
  CHECK(g_beeps == 0);  // kapalıyken ses yok
  settingsOpenPage(SP_DISPLAY);
  tap(160, HDR_H + 50 + 4 * DISP_ROW + 10);
  CHECK(ov.kind == OV_MENU && ov.opts.size() == 3);
  {
    auto cb = ov.cb;
    ov = Overlay();
    cb(2);
  }
  CHECK(cfg.speaker == 2 && g_beeps == 1);  // seçilince deneme bipi
  appExit();
  ringStartNow("Deneme");
  bool sounded = false;
  for (int i = 0; i < 8; i++) {
    g_ms += 260;
    clockBgTick();
    sounded = sounded || g_tone == 2000;
  }
  CHECK(sounded);
  ringTap(250, 200);  // kapat
  g_ms += 260;
  clockBgTick();
  CHECK(!ringOn && g_tone == 0);
  cfg.speaker = 0;
  homeShow();
}

// ---------------------------------------------------------------------------
// Gölge Kılıcı: hareket tanıma (yapay telefon), kurallar, bağlantı paketleri, ekranlar
// ---------------------------------------------------------------------------
#include "../kilic/sim.h"
static uint16_t gkSeq = 0;
static const uint32_t GK_IP = 0x2A01A8C0;  // 192.168.1.42
static void gkHello(uint32_t ip = GK_IP, uint16_t port = 50123) {
  uint8_t b[6] = {'G', 'K', KL_VER, 'H', 1, 0};
  klOnPacket(b, 6, ip, port);
}
// Telefonun bir örneği: her pakette son 3 örnek (en yeni önde), kayıpları sonraki doldurur
static std::vector<std::array<int16_t, 7>> gkHist;
static void gkPacket(uint32_t t, KlVec w, KlVec a, bool drop = false) {
  std::array<int16_t, 7> s = {(int16_t)(gkSeq++), (int16_t)(int)lroundf(w.x * 1000), (int16_t)(int)lroundf(w.y * 1000),
                              (int16_t)(int)lroundf(w.z * 1000), (int16_t)(int)lroundf(a.x * 1000),
                              (int16_t)(int)lroundf(a.y * 1000), (int16_t)(int)lroundf(a.z * 1000)};
  gkHist.insert(gkHist.begin(), s);
  static std::vector<uint32_t> times;
  times.insert(times.begin(), t);
  if (gkHist.size() > 3) gkHist.pop_back(), times.pop_back();
  if (drop) return;
  uint8_t b[64] = {'G', 'K', KL_VER, 'S', (uint8_t)gkHist.size()};
  for (size_t i = 0; i < gkHist.size(); i++) {
    uint8_t* o = b + 5 + i * 16;
    klWr16(o, (uint16_t)gkHist[i][0]);
    klWr16(o + 2, (uint16_t)times[i]);
    for (int k = 0; k < 6; k++) klWr16(o + 4 + 2 * k, (uint16_t)gkHist[i][1 + k]);
  }
  klOnPacket(b, 5 + gkHist.size() * 16, GK_IP, 50123);
}
// Yapay telefonun ürettiklerini parça parça yolla; arada oyun döner (halka taşmasın)
static void gkFeed(Phone& p, int dropEvery = 0) {
  int n = 0;
  for (auto& s : p.out) {
    gkPacket(s.first, s.second.first, s.second.second, dropEvery && (n % dropEvery == dropEvery - 1));
    if (++n % 30 == 0) step(20);
  }
  p.out.clear();
  step(20);
}
static void gkSwing(Phone& p, int8_t d) {
  p.swing(d, p.U(8, 11), p.U(170, 230), 0.15f, 1.0f);
  p.hold(60);
  p.recoil(0.4f, 360);
  p.hold(150);
  gkFeed(p);
}
static KlFoe* gkTarget(KlGame& g) {
  KlFoe* t = nullptr;
  for (auto& f : g.foe)
    if (g.inRange(f) && (!t || f.d < t->d)) t = &f;
  return t;
}
static bool gkSentHas(char type, int evCode = -1) {
  for (auto& b : klHostSent) {
    if (b.size() < 4 || b[3] != (uint8_t)type) continue;
    if (evCode < 0) return true;
    // 'T': olaylar sonda (KLT_EVN sayı, KLT_EV0'dan 6'şar bayt)
    if (b.size() <= KLT_EVN) continue;
    int n = b[KLT_EVN];
    for (int k = 0; k < n; k++)
      if (b[KLT_EV0 + k * 6 + 2] == evCode) return true;
  }
  return false;
}

// Yapay telefonla tam kalibrasyon: hazır, kalkan, 8 yön (her birinden sonra geri getir ve bekle), iki daire
static int gkCalibrate(KlMotion& m, Phone& p, std::vector<KlMotEvent>* all = nullptr) {
  auto feed = [&](std::vector<KlMotEvent>* ev) {
    for (auto& s : p.out) {
      m.sample(s.first, s.second.first, s.second.second);
      KlMotEvent e;
      while (m.pop(e))
        if (ev) ev->push_back(e);
    }
    p.out.clear();
  };
  int retries = 0;
  m.startCal(true);
  p.hold(1500, 0.03f);
  p.toShield();
  p.hold(900, 0.03f);
  p.fromShield();
  p.hold(500, 0.03f);
  feed(all);
  for (int d = 0; d < 8; d++)
    for (int tries = 0; tries < 6 && m.calStep == KCS_RIGHT + d; tries++) {  // her yön iki savurma
      std::vector<KlMotEvent> ev;
      p.swing(d, p.U(7, 11), p.U(170, 260), 0.12f, 1.2f);
      p.hold(150);
      p.recoil(0.4f, p.U(350, 500));
      p.hold(500, 0.03f);
      feed(&ev);
      for (auto& e : ev) retries += e.type == KM_CAL_RETRY;
      if (all) all->insert(all->end(), ev.begin(), ev.end());
    }
  for (int c = 0; c < 2; c++)
    for (int tries = 0; tries < 3 && m.calStep == KCS_CW + c; tries++) {
      p.circle(c == 0, p.U(6, 9), p.U(700, 1000));
      p.hold(300);
      p.recoil(0.4f, 300);
      p.hold(500, 0.03f);
      feed(all);
    }
  return retries;
}
static void testKilicMotion() {
  group("Gölge Kılıcı: hareket tanıma (yapay telefon)");
  // Kullanıcının bulduğu hata: yukarı savurup kolu geri getirmek "aşağı" sayılmamalı (önce ortaya gel)
  {
    Phone p(11);
    KlMotion m;
    m.startCal(true);
    auto feed = [&]() {
      for (auto& s : p.out) {
        m.sample(s.first, s.second.first, s.second.second);
        KlMotEvent e;
        while (m.pop(e)) {}
      }
      p.out.clear();
    };
    p.hold(1500, 0.03f), p.toShield(), p.hold(900, 0.03f);
    feed();
    CHECK(m.calStep == KCS_RIGHT && m.calReturn);  // kalkandan ortaya dönmeden sağ istenmez
    p.fromShield(), p.hold(500, 0.03f);
    feed();
    CHECK(m.calStep == KCS_RIGHT && !m.calReturn);
    for (int d = 0; d < 3; d++)  // sağ, sol, yukarı: her biri iki kez
      for (int rep = 0; rep < 2; rep++) {
        p.swing(d, 9, 200, 0.1f, 1.0f);
        p.hold(80);
        feed();
        int want = KCS_RIGHT + d + rep;
        CHECK(m.calStep == want && m.calReturn && m.calRep == (rep ? 0 : 1));  // kaydedildi; "ortaya getir"
        p.recoil(0.4f, 260);  // hızlı geri dönüş (ters yönde savurma gibi)
        feed();
        CHECK(m.calStep == want);  // geri dönüş sıradaki savurma sayılmadı
        p.hold(400, 0.03f);
        feed();
        CHECK(!m.calReturn);
      }
    CHECK(klDot(m.cal.tpl[KD_UP], m.cal.tpl[KD_RIGHT]) < 0.5f);
  }
  // fw-125..129 kalibrasyonu (0xC6: sağ ekseni ters, daire işareti ona göre) yeni kurala çevrilir
  {
    Phone p(21);
    KlMotion m;
    gkCalibrate(m, p);
    CHECK(m.calOk());
    KlCal good = m.cal;
    m.cal.magic = 0xC6;
    m.cal.r = klScale(good.r, -1), m.cal.f = klScale(good.f, -1), m.cal.cwSign = (int8_t)-good.cwSign;
    CHECK(m.migrateCal() && m.calOk() && m.cal.cwSign == good.cwSign && klDot(m.cal.r, good.r) > 0.999f &&
          klDot(m.cal.f, good.f) > 0.999f && !m.migrateCal());
  }
  int ok = 0, adj = 0, wrong = 0, missed = 0, total = 0, extra = 0, shOk = 0, shTot = 0, circOk = 0, circTot = 0, calOk = 0;
  float trackErr = 0;
  int trackN = 0;
  for (int seed = 1; seed <= 6; seed++) {
    Phone p(seed);
    KlMotion m;
    std::vector<KlMotEvent> calEv;
    gkCalibrate(m, p, &calEv);
    int steps = 0;
    for (auto& e : calEv) steps += e.type == KM_CAL_STEP;
    calOk += m.calOk() && steps == KCS_DONE;
    if (!m.calOk()) continue;
    auto feed = [&](std::vector<KlMotEvent>* ev) {
      for (auto& s : p.out) {
        m.sample(s.first, s.second.first, s.second.second);
        KlMotEvent e;
        while (m.pop(e))
          if (ev) ev->push_back(e);
      }
      p.out.clear();
    };
    for (int k = 0; k < 32; k++) {
      int d = (int)p.U(0, 8) % 8;
      p.swing(d, p.U(6, 13), p.U(130, 300), 0.3f, 2.0f);
      p.hold(40);
      std::vector<KlMotEvent> e1;
      feed(&e1);
      KlVec b = m.blade(), tb = p.tip();
      trackErr += acosf(fmaxf(-1.f, fminf(1.f, klDot(klNorm(b), tb)))), trackN++;
      int got = -1, n = 0;
      for (auto& e : e1)
        if (e.type == KM_SWING) n++, got = got < 0 ? e.dir : got;
      total++;
      if (got == d) ok++;
      else if (got < 0) missed++;
      else if (klAdjacent((int8_t)d, (int8_t)got)) adj++;
      else wrong++;
      extra += n > 1 ? n - 1 : 0;
      p.hold((int)p.U(40, 160));
      p.recoil(0.4f, p.U(250, 500));
      p.hold((int)p.U(100, 400), 0.15f);
      std::vector<KlMotEvent> e2;
      feed(&e2);
      for (auto& e : e2)
        if (e.type == KM_SWING && !e.weak) extra++;  // geri dönüş "weak" değilse ıska sayılabilirdi
      if (k % 8 == 3) {
        circTot++;
        bool cw = p.U(0, 1) < 0.5f;
        p.circle(cw, p.U(6, 9), p.U(600, 1000));
        p.hold(200), p.recoil(0.4f, 300), p.hold(300);
        std::vector<KlMotEvent> e3;
        feed(&e3);
        bool got = false;
        for (auto& e : e3)
          if (e.type == KM_CIRCLE) {
            got = e.dir == (cw ? KD_CW : KD_CCW);
            circOk += got;
            break;
          }
        if (!got) {
          printf("    daire tutmadı: tohum %d, %s, olaylar:", seed, cw ? "saat" : "ters");
          for (auto& e : e3) printf(" %d/%d", e.type, e.dir);
          printf("\n");
        }
      }
      if (k % 8 == 7) {
        shTot++;
        p.toShield(p.U(250, 450));
        p.hold(400, 0.1f);
        std::vector<KlMotEvent> e3;
        feed(&e3);
        for (auto& e : e3) shOk += e.type == KM_SHIELD_ON;
        p.fromShield(p.U(250, 450));
        p.hold(200);
        feed(nullptr);
      }
    }
  }
  printf("    kalibrasyon %d/6; tanıma: %d/%d doğru, %d komşu çapraz, %d yanlış, %d kaçan, %d fazladan; daire %d/%d; "
         "kalkan %d/%d; kılıç izleme ort. %.1f°\n",
         calOk, ok, total, adj, wrong, missed, extra, circOk, circTot, shOk, shTot, trackErr / std::max(1, trackN) * 57.3f);
  CHECK(calOk == 6 && wrong == 0 && ok * 100 >= total * 93 && (ok + adj) * 100 >= total * 99 && extra * 100 <= total * 3);
  CHECK(circOk == circTot && shOk == shTot && trackErr / std::max(1, trackN) < 0.17f);
}

static bool gkLastEvIs(const KlGame& g, uint8_t code) {
  for (int i = 0; i < g.evN; i++)
    if (g.ev[i].code == code) return true;
  return false;
}
static void testKilicRules() {
  group("Gölge Kılıcı: kurallar");
  KlGame g;
  g.rand = [](uint32_t n) { return n ? esp_random() % n : 0; };
  g.start();
  CHECK(g.phase == KP_READY && g.wave == 1 && g.hearts == 3);
  for (int i = 0; i < 100; i++) g.update(20);
  CHECK(g.phase == KP_PLAY);
  auto put = [&](uint8_t type, float d, float x, int8_t dir) {
    KlFoe* f = g.newFoe(type);
    f->d = d, f->x = x, f->dir = dir, f->speed = 0;
    if (type == KN_ORC) f->shieldUp = true;
    return f;
  };
  g.clearField();
  g.spN = g.spI = 0;
  // menzil dışı: savurma hiçbir şey yapmaz (ıska da değil)
  KlFoe* s1 = put(KN_SKEL, 5.0f, 0, KD_RIGHT);
  g.swing(KD_LEFT);
  CHECK(g.misses == 0 && !s1->dying);
  s1->d = 2.0f;
  g.swing(KD_LEFT);  // yanlış yön: ıska, kombo sıfır
  CHECK(g.misses == 1 && !s1->dying);
  g.swing(KD_RIGHT, true);  // doğru yön (geri dönüş işaretli olsa da) keser
  CHECK(s1->dying && g.kills == 1 && g.score == 10);
  // ork: önce aşağı, sonra kendi oku
  KlFoe* o = put(KN_ORC, 2.2f, 0, KD_LEFT);
  g.swing(KD_LEFT);
  CHECK(!o->dying && g.misses == 2);
  g.swing(KD_DOWN);
  CHECK(!o->shieldUp && !o->dying);
  g.swing(KD_LEFT);
  CHECK(o->dying);
  // geri dönüş işaretli yanlış savurma ıska sayılmaz
  KlFoe* s2 = put(KN_SKEL, 2.0f, 0, KD_UP);
  uint32_t m0 = g.misses;
  g.swing(KD_DOWN, true);
  CHECK(g.misses == m0 && !s2->dying);
  g.swing(KD_UP);
  // kombo: 4 kesmede x2, 10'da x3, 18'de x5
  g.streak = 0, g.mult = 1;
  for (int i = 0; i < 18; i++) {
    KlFoe* f = put(KN_SKEL, 2.0f, 0, KD_RIGHT);
    g.swing(KD_RIGHT);
    f->used = false;
    if (i == 3) CHECK(g.mult == 2);
    if (i == 9) CHECK(g.mult == 3);
  }
  CHECK(g.mult == 5);
  // alevli kılıç: yan yana iki düşman
  g.fxFlame = true;
  KlFoe* a = put(KN_SKEL, 2.1f, -0.85f, KD_UP);
  KlFoe* b = put(KN_SKEL, 2.2f, 0, KD_LEFT);
  g.swing(KD_UP);
  CHECK(a->dying && b->dying);
  CHECK(g.shieldMax() == 900);
  g.fxFlame = false;
  // kan bağı: ıskada bir kademe; en çok x3
  g.fxBlood = true;
  g.streak = 20, g.mult = g.multFor(20);
  CHECK(g.mult == 3);
  put(KN_SKEL, 2.0f, 0, KD_UP);
  g.swing(KD_DOWN);
  CHECK(g.mult == 2);
  g.fxBlood = false;
  // zaman büyüsü: skor yarı; iksir: çarpan yok
  g.clearField();
  g.streak = 12, g.mult = 3;
  uint32_t sc0 = g.score;
  g.fxTime = true;
  put(KN_SKEL, 2.0f, 0, KD_UP);
  g.swing(KD_UP);
  CHECK(g.score - sc0 == 15);  // 10 × 3 / 2
  g.fxTime = false;
  g.fxPotion = true;
  sc0 = g.score;
  put(KN_GOBLIN, 2.0f, 0, KD_DOWN);
  g.swing(KD_DOWN);
  CHECK(g.score - sc0 == 15 && g.effMult() == 1);
  g.fxPotion = false;
  // ruh kalkanı: hasarı engeller; yarasa sürüsü ulaşınca tek hasar (uzaktaki bekçi dalgayı açık tutar)
  g.clearField();
  put(KN_SKEL, 8.5f, 0, KD_UP);
  g.soul = true;
  uint8_t h0 = g.hearts;
  KlFoe* z = put(KN_SKEL, 1.3f, 0, KD_UP);
  z->speed = 1;
  for (int i = 0; i < 10 && z->used; i++) g.update(60);
  CHECK(g.hearts == h0 && !g.soul && g.blocks >= 1);
  for (int i = 0; i < 4; i++) {
    KlFoe* bt = put(KN_BAT, 1.3f + i * 0.01f, 0, KD_UP);
    bt->speed = 2;
  }
  g.update(60);
  CHECK(g.hearts == h0 - 1);
  // goblin: menzile girerken ok değişir
  g.clearField();
  put(KN_SKEL, 8.5f, 0, KD_UP);
  KlFoe* gb = put(KN_GOBLIN, 3.05f, 0, KD_RIGHT);
  gb->speed = 2.0f;
  g.update(50);
  CHECK(gb->flipped && gb->dir != KD_RIGHT);
  // kartlar: üç farklı; iksir yalnız eksik kalpte; seçim sonraki dalgayı başlatır
  g.clearField();
  g.hearts = 3;
  g.waveDone();
  CHECK(g.phase == KP_CARDS && g.offer[0] != g.offer[1] && g.offer[1] != g.offer[2] && g.offer[0] != g.offer[2]);
  bool potion = false;
  for (int i = 0; i < 3; i++) potion |= g.offer[i] == KK_POTION;
  CHECK(!potion);
  uint16_t w0 = g.wave;
  CHECK(!g.pick((uint8_t)(g.offerId + 1), 0));  // eski teklif
  // etkisi sonraki denetimleri değiştirmeyen kart (teklif rastgele: alev gelirse kalkan erken yorulur, kılıç zincirler)
  g.offer[0] = KK_PURSE;
  CHECK(g.pick(g.offerId, 0) && g.wave == w0 + 1 && g.phase == KP_READY);
  // şövalye: yanlış savurma komboyu baştan alır; kılıç kalkınca kalkan engeller
  g.clearField();
  g.wave = 4;
  g.nextWave();
  CHECK(g.bossWave(g.wave) && g.kn.on && g.kn.seqN == 3);
  g.phase = KP_PLAY;
  g.kn.d = 2.31f;
  g.kn.modeAt = 0;
  for (int i = 0; i < 50 && g.kn.mode != KM_SEQ; i++) g.update(40);
  CHECK(g.kn.mode == KM_SEQ);
  g.kn.nextAtk = g.gt + 100000;
  g.swing(g.kn.seq[0]);
  CHECK(g.kn.seqI == 1);
  g.swing((int8_t)((g.kn.seq[1] + 1) % 4));
  CHECK(g.kn.seqI == 0);
  for (int i = 0; i < g.kn.seqN; i++) g.swing(g.kn.seq[i]);
  CHECK(g.kn.hp == g.kn.hpMax - 1 && g.kn.mode == KM_STAGGER);
  for (int i = 0; i < 20; i++) g.update(50);
  CHECK(g.kn.mode == KM_SEQ);
  g.kn.nextAtk = g.gt;
  g.update(20);
  CHECK(g.kn.mode == KM_WINDUP);
  g.shield(true);
  uint32_t b0 = g.blocks;
  h0 = g.hearts;
  for (int i = 0; i < 60 && g.kn.mode == KM_WINDUP; i++) g.update(50);
  CHECK(g.kn.mode == KM_STRIKE && g.blocks == b0 + 1 && g.hearts == h0);
  // kalkan çok uzun tutulursa yorulur: sonraki saldırı geçer
  for (int i = 0; i < 10; i++) g.update(50);
  g.soul = false;  // kart seçiminden kalmış olabilir
  for (int i = 0; i < 20 && g.kn.mode != KM_SEQ; i++) g.update(50);
  g.kn.nextAtk = g.gt;
  for (int i = 0; i < 80 && g.hearts == h0; i++) g.update(50);
  CHECK(g.hearts == h0 - 1);
  g.shield(false);

  // çapraz hoşgörüsü: tanınan çaprazın komşusu olan ana yön, kesme ona da yeterince benziyorsa kabul
  g.clearField();
  g.phase = KP_PLAY;
  g.kn = KlKnight{};
  KlFoe* r1 = put(KN_SKEL, 2.0f, 0, KD_RIGHT);
  int8_t cq[8] = {80, -80, 55, -55, 93, -10, 40, -90};  // sağ üst en benzer; sağa da 0,80
  uint32_t mm = g.misses;
  g.swing(KD_UR, false, true, cq);
  CHECK(r1->dying && g.misses == mm);
  KlFoe* r2 = put(KN_SKEL, 2.0f, 0, KD_RIGHT);
  KlFoe* r3 = put(KN_SKEL, 2.1f, 0.85f, KD_UR);
  g.swing(KD_UR, false, true, cq);  // çaprazı isteyen varsa o kesilir
  CHECK(r3->dying && !r2->dying);
  int8_t cw[8] = {60, -60, 60, -60, 93, -10, 40, -90};  // sağa yalnız 0,60: kabul yok
  r3->used = false;
  g.swing(KD_UR, false, true, cw);
  CHECK(!r2->dying && g.misses == mm + 1);
  g.swing(KD_UR);  // benzerlik bilinmiyorsa (eski yol) hoşgörü yok
  CHECK(!r2->dying);
  // daire: menzildeki bütün yarasalar; dairenin başı az önce ıska sayıldıysa geri alınır
  g.clearField();
  put(KN_SKEL, 8.5f, 0, KD_UP);
  for (int i = 0; i < 4; i++) put(KN_BAT, 2.2f + i * 0.1f, -0.5f + i * 0.3f, KD_UP);
  put(KN_SKEL, 2.4f, 0, KD_LEFT);
  g.streak = 5, g.mult = 2;
  mm = g.misses;
  g.swing(KD_RIGHT);  // dairenin ilk çeyreği sağa kesme sanıldı: ıska
  CHECK(g.misses == mm + 1 && g.mult == 1);
  g.update(100);
  uint32_t k0 = g.kills;
  g.ringReadyAt = g.gt + 60000;  // alev halkası beklemede: daire girdaptır
  g.circle(KD_CW);
  CHECK(g.kills == k0 + 4 && g.misses == mm && g.streak >= 5 && gkLastEvIs(g, KE_WHIRL));
  // şövalye daire isterse: doğru yön adım, yanlış yön kombo baştan; düz kesme ıska sayılmaz
  g.clearField();
  g.kn = KlKnight{};
  g.kn.on = true, g.kn.appear = 3, g.kn.seqN = 3, g.kn.hp = g.kn.hpMax = 3, g.kn.mode = KM_SEQ, g.kn.d = 2.3f;
  g.kn.nextAtk = g.gt + 60000;
  g.kn.seq[0] = KD_UP, g.kn.seq[1] = KD_CCW, g.kn.seq[2] = KD_DL;
  g.kn.seqI = 0;
  g.swing(KD_UP);
  mm = g.misses;
  g.swing(KD_LEFT);  // daire beklerken düz kesme: ıska değil
  CHECK(g.kn.seqI == 1 && g.misses == mm);
  g.circle(KD_CW);
  CHECK(g.kn.seqI == 0 && g.misses == mm + 1);
  g.swing(KD_UP), g.circle(KD_CCW), g.swing(KD_DL);
  CHECK(g.kn.hp == 2 && g.kn.mode == KM_STAGGER);

  // ---- 4. tur: büyüler, yeni düşmanlar, altın, demirci, bölgeler ----
  // Alev halkası (daire, hazırken): yakındaki herkes yanar (ork kalkanıyla birlikte), uzaktaki kalır; bekleme başlar
  {
    g.clearField();
    g.ringReadyAt = g.gt;
    KlFoe* a = put(KN_SKEL, 2.0f, 0, KD_UP);
    KlFoe* b = put(KN_ORC, 3.0f, 0.8f, KD_LEFT);
    KlFoe* c = put(KN_GOBLIN, 6.0f, -0.8f, KD_RIGHT);
    uint16_t gold0 = g.gold;
    g.circle(KD_CCW);
    CHECK(a->dying && b->dying && !c->dying && gkLastEvIs(g, KE_RING) && !g.ringReady() && g.fx.ringAt);
    CHECK(g.gold > gold0 && g.cdTenths(g.shopLv[KSH_RING], g.ringReadyAt) == KL_RING_CD[1] / 100);
  }
  // Yer sarsıntısı: iki aşağı (650 ms içinde). Yakındakiler geri savrulur ve sersemler, ıskalar geri alınır
  {
    g.clearField();
    g.shopLv[KSH_SLAM] = 1, g.slamReadyAt = g.gt;
    KlFoe* a = put(KN_SKEL, 2.0f, 0, KD_UP);
    KlFoe* o = put(KN_ORC, 4.0f, 0.8f, KD_LEFT);
    uint32_t mm0 = g.misses;
    g.swing(KD_DOWN);
    g.update(200);
    g.swing(KD_DOWN);
    CHECK(gkLastEvIs(g, KE_SLAM) && g.misses == mm0 && a->d > 2.5f && (int32_t)(a->stunUntil - g.gt) > 0 &&
          !o->shieldUp && !g.slamReady());
    g.clearField();
  }
  // Kalkanlı muhafız: ilk kesme kalkanı düşürür, ok değişir; ikinci kesme öldürür
  {
    KlFoe* u = put(KN_GUARD, 2.2f, 0, KD_LEFT);
    u->shieldUp = true;
    g.swing(KD_LEFT);
    CHECK(!u->shieldUp && !u->dying && u->dir != KD_LEFT && u->d > 2.2f);  // geri sendeler
    u->d = 2.2f;  // yeniden menzile girdi
    g.swing(u->dir);
    CHECK(u->dying);
    g.clearField();
  }
  // Okçu: uzakta durur, nişan alır, ok atar; ok oku yönünde kesilince savuşturulur
  {
    KlFoe* ar = put(KN_ARCHER, 5.0f, 0.5f, KD_UP);
    ar->stopD = 5.3f, ar->shots = 2;
    KlFoe* bolt = nullptr;
    for (int i = 0; i < 80 && !bolt; i++) {
      g.update(20);
      for (auto& f : g.foe)
        if (f.used && f.type == KN_BOLT) bolt = &f;
    }
    CHECK(ar->mode == 1 && bolt && gkLastEvIs(g, KE_SHOOT));
    if (bolt) {
      bolt->d = 2.0f, bolt->speed = 0;
      uint32_t p0 = g.parries;
      g.swing(bolt->dir);
      CHECK(bolt->dying && g.parries == p0 + 1);
    }
    g.clearField();
  }
  // Seçkin: bir can fazla, ölünce bol altın
  {
    KlFoe* e = put(KN_SKEL, 2.0f, 0, KD_RIGHT);
    e->elite = true, e->hp = 2;
    uint16_t g0 = g.gold;
    g.swing(KD_RIGHT);
    CHECK(!e->dying && e->hp == 1);
    g.swing(e->dir);
    CHECK(e->dying && g.gold >= g0 + (KL_GOLDV[KN_SKEL] + g.stage()) * 3);
    g.clearField();
  }
  // Sandıklar: aynı kart üst üste gelmez; en nadir üstte
  {
    KlGame c = g;
    bool noRepeat = true, sorted = true;
    for (int i = 0; i < 40; i++) {
      c.phase = KP_PLAY, c.wave = 2;
      uint8_t prev[3];
      memcpy(prev, c.offer, 3);
      c.waveDone();
      for (int a = 0; a < 3; a++)
        for (int b = 0; b < 3; b++) noRepeat &= i == 0 || c.offer[a] != prev[b];
      sorted &= KL_CARD_RAR[c.offer[0]] >= KL_CARD_RAR[c.offer[1]] && KL_CARD_RAR[c.offer[1]] >= KL_CARD_RAR[c.offer[2]];
    }
    CHECK(noRepeat && sorted);
  }
  // Demirci: şövalyeden sonra açılır; zırh kalp yeri ekler, kılıç yolu seçilince ötekiler kapanır, tekrar alım elenir
  {
    KlGame d = g;
    d.clearField();
    d.kn.on = false;
    d.wave = 5, d.phase = KP_PLAY;
    d.waveDone();
    CHECK(d.phase == KP_SHOP && gkLastEvIs(d, KE_SHOP));
    d.gold = 500, d.souls = 4;
    uint8_t mh = d.maxHearts;
    CHECK(d.buy(d.offerId, 1, KSH_ARMOR) && d.maxHearts == mh + 1 && d.gold == 500 - KL_SHOP_GOLD[KSH_ARMOR][0]);
    CHECK(!d.buy(d.offerId, 1, KSH_ARMOR) && d.shopLv[KSH_ARMOR] == 1);  // aynı sıra numarası: tekrar
    CHECK(d.buy(d.offerId, 2, KSH_ICE) && !d.canBuy(KSH_FIRE) && !d.canBuy(KSH_BOLT) && d.canBuy(KSH_ICE));
    CHECK(d.shopDone(d.offerId) && d.wave == 6 && d.phase == KP_READY && d.region() == KR_FOREST && gkLastEvIs(d, KE_WAVE));
  }

  // zorluk planı: ilk dalgalar sakin; yeni düşman ilk gelirken alan boşalır, o bitene dek başkası gelmez
  {
    KlGame z;
    z.rand = [](uint32_t n) { return n ? esp_random() % n : 0; };
    bool earlyOk = true, gob3 = true, noOrc = true, noBat = true, noDiag = true, calmGob = true;
    for (int rep = 0; rep < 30; rep++) {
      z.start();
      for (uint16_t w = 1; w <= 12; w++) {
        if (w > 1) z.wave = w - 1, z.nextWave();
        if (z.bossWave(w)) continue;
        bool hasGob = false;
        for (int i = 0; i < z.spN; i++) {
          const KlSpawn& sp = z.sp[i];
          if (w <= 2 && (sp.type != KN_SKEL || sp.count != 1)) earlyOk = false;
          if (sp.type == KN_GOBLIN) hasGob = true, calmGob &= w >= 8 || (sp.flags & (SP_CALM | SP_SOLO)) == (SP_CALM | SP_SOLO);
          if (w < 6 && sp.type == KN_ORC) noOrc = false;
          if (w < 8 && sp.type == KN_BAT) noBat = false;
        }
        if (w == 3 && !hasGob) gob3 = false;
        if (w < 7 && z.diagPct()) noDiag = false;
      }
    }
    CHECK(earlyOk && gob3 && noOrc && noBat && noDiag && calmGob);
    // ilk dalga yavaş: hız çarpanı 0,72; 20. dalgada bile 1,45'i geçmez
    // hız: ilk dalga Normal'de 0,74; dalgalarla artar; zorlukla sıralı (Kolay < Normal < Kâbus)
    z.start();
    CHECK(fabsf(z.speedMul - 0.74f) < 0.01f);
    z.wave = 39, z.nextWave();
    CHECK(z.speedMul <= 1.701f && z.speedMul > 1.5f);
    {
      KlGame e = z, k = z;
      e.diff = KDF_EASY, k.diff = KDF_NIGHTMARE;
      bool order = true;
      for (uint16_t w = 1; w < 40; w++) order &= e.speedFor(w) < z.speedFor(w) && z.speedFor(w) < k.speedFor(w);
      CHECK(order);
      e.start();
      k.start();
      CHECK(e.maxHearts == 4 && e.hearts == 4 && e.shopLv[KSH_SLAM] == 1 && k.maxHearts == 3 && !k.shopLv[KSH_SLAM]);
    }
    // sakin gelen goblin: alanda düşman varken bekler, alan boşalınca (1 sn sonra) gelir; o bitene dek sıradaki gelmez
    z.start();
    for (int i = 0; i < 100; i++) z.update(20);
    z.clearField();
    z.spN = z.spI = 0;
    z.spLast = z.gt;
    z.addSpawn(100, KN_GOBLIN, 0, 1, SP_CALM | SP_SOLO);
    z.addSpawn(100, KN_SKEL, 1);
    KlFoe* blocker = z.newFoe(KN_SKEL);
    blocker->d = 8, blocker->speed = 0, blocker->dir = KD_UP;
    for (int i = 0; i < 50; i++) z.update(20);
    CHECK(z.spI == 0);  // alan dolu: goblin beklemede
    blocker->used = false;
    for (int i = 0; i < 30; i++) z.update(20);
    CHECK(z.spI == 0);  // boşaldı ama henüz 1 sn olmadı
    for (int i = 0; i < 40; i++) z.update(20);
    CHECK(z.spI == 1);
    for (int i = 0; i < 100; i++) z.update(20);
    CHECK(z.spI == 1);  // goblin yaşarken iskelet gelmez
  }
}

static void testKilicNet() {
  group("Gölge Kılıcı: bağlantı paketleri");
  CHECK(klNetOpen());
  klHostSent.clear();
  gkSeq = 0;
  gkHist.clear();
  gkHello();
  CHECK(KLL->peerPort == 50123 && KLL->helloNew);
  // başka biri örnek yollarsa yok sayılır
  uint8_t foreign[21] = {'G', 'K', KL_VER, 'S', 1};
  klOnPacket(foreign, 21, 0x2B01A8C0, 50123);
  CHECK(KLL->samples == 0);
  for (int i = 0; i < 10; i++) gkPacket(1000 + i * 10, KlVec{0.1f * i, 0, 0}, KlVec{0, 1, 0}, i == 4 || i == 5);
  // 10 örnek, 2 paket düştü ama sonraki paketler taşıdı: kayıp yok, tekrar yok
  KlSample s;
  int n = 0;
  float last = -1;
  bool mono = true;
  while (klNextSample(s)) {
    mono &= s.g[0] / 1000.0f > last - 1e-3f;
    last = s.g[0] / 1000.0f;
    n++;
  }
  CHECK(n == 10 && KLL->lost == 0 && mono);
  // 4 ardışık paket düşerse 1 örnek kaybolur (3'lük yedek yetmez)
  for (int i = 10; i < 16; i++) gkPacket(1000 + i * 10, KlVec{1, 0, 0}, KlVec{0, 1, 0}, i >= 11 && i <= 14);
  n = 0;
  while (klNextSample(s)) n++;
  CHECK(n == 4 && KLL->lost == 2);  // 11 ve 12 gitti; 15'in paketi 13-14'ü taşıdı
  // telefon saati 16 bitte taşar: açılır
  gkPacket(65530, KlVec{0, 0, 0}, KlVec{0, 1, 0});
  gkPacket(4, KlVec{0, 0, 0}, KlVec{0, 1, 0});
  KlSample s1, s2;
  CHECK(klNextSample(s1) && klNextSample(s2) && s2.t - s1.t == 10);
  // kart seçimi
  uint8_t c[6] = {'G', 'K', KL_VER, 'C', 7, 2};
  klOnPacket(c, 6, GK_IP, 50123);
  CHECK(KLL->choiceId == 7 && KLL->choiceIdx == 2);
  // durum paketi: olaylar ve yaşları
  KlGame g;
  g.nowMs = []() { return (uint32_t)millis(); };
  g.event(KE_KILL, KN_SKEL);
  g_ms += 30;
  klSendState(g, KP_PLAY, KCS_DONE);
  CHECK(klHostSent.size() == 1 && klHostSent[0][3] == 'T' && klHostSent[0][KLT_EVN] == 1 &&
        klHostSent[0][KLT_EV0 + 2] == KE_KILL && klRd16(&klHostSent[0][KLT_EV0 + 4]) == 30);
  // v3 alanları: en çok kalp, altın, ruh taşı, zorluk, bölge, demirci düzeyleri, büyü beklemeleri
  {
    klHostSent.clear();
    g.maxHearts = 5, g.gold = 1234, g.souls = 3, g.diff = KDF_NIGHTMARE, g.wave = 12;
    g.shopLv[KSH_FIRE] = 2, g.shopLv[KSH_RING] = 1, g.shopLv[KSH_SLAM] = 0;
    g.ringReadyAt = g.gt + 2500;
    klSendState(g, KP_PLAY, KCS_DONE, 0, 1);
    const auto& b = klHostSent[0];
    CHECK(b[KLT_MAXH] == 5 && klRd16(&b[KLT_GOLD]) == 1234 && b[KLT_SOULS] == 3 && b[KLT_DIFF] == KDF_NIGHTMARE &&
          b[KLT_REGION] == KR_ICE && b[KLT_SHOP + KSH_FIRE] == 2 && b[KLT_RING] == 25 && b[KLT_SLAM] == 255 &&
          b[KLT_CALREP] == 1 && b.size() == (size_t)(KLT_EV0 + 6));
  }
  // demirci: alım (sıra numarasıyla tekrar elenir) ve bitti
  {
    uint8_t buy[7] = {'G', 'K', KL_VER, 'B', 4, 9, KSH_ARMOR};
    klOnPacket(buy, 7, GK_IP, 50123);
    CHECK(KLL->buyId == 4 && KLL->buySeq == 9 && KLL->buyItem == KSH_ARMOR);
    uint8_t done[5] = {'G', 'K', KL_VER, 'D', 4};
    klOnPacket(done, 5, GK_IP, 50123);
    CHECK(KLL->shopDoneId == 4);
    KLL->buySeq = -1, KLL->shopDoneId = -1;
  }
  // sürüm uyuşmazlığı: eski telefon uygulaması (sürüm 1) menüde uyarılır; yeni uygulamanın eski sürümlü yoklaması değil
  {
    uint8_t probe[7] = {'G', 'K', 1, 'H', 9, 0, KL_VER};
    KLL->oldAppAt = 0;
    klOnPacket(probe, 7, GK_IP + (1u << 24), 50124);
    CHECK(KLL->oldAppAt == 0);
    uint8_t old[6] = {'G', 'K', 1, 'H', 3, 0};
    klOnPacket(old, 6, GK_IP + (1u << 24), 50124);
    CHECK(KLL->oldAppAt != 0);
    KLL->oldAppAt = 0;
  }
  klNetClose();
  CHECK(KLL == nullptr);
}

static void testKilicUi() {
  group("Gölge Kılıcı: ekranlar ve oynanış");
  printf("    bellek: çizici %u, kol %u, oyun %u, bağlantı %u bayt (bilgisayarda; kartta işaretçiler 4 bayt)\n",
         (unsigned)sizeof(KlGfx), (unsigned)sizeof(KlArm), (unsigned)sizeof(KlCtx), (unsigned)sizeof(KlLink));
  klHostSent.clear();
  gkSeq = 0;
  gkHist.clear();
  appOpen(&APP_GAMES);
  int x, y;
  gmCell(0, x, y);
  tap(x + 40, y + 15);
  CHECK(curApp == &APP_KILIC && KC && KG && KLL && (netHold & HOLD_GAME) && g_ledQuiet);
  CHECK(KC->scr == KW_MENU && !klLinked());
  shot("kilic_menu_bekliyor");
  tap(160, 166);  // Başla: telefon yokken olmaz
  CHECK(KC->scr == KW_MENU);
  gkHello();
  step(60);
  CHECK(klLinked() && gkSentHas('W') && gkSentHas('T'));
  shot("kilic_menu");
  // kılıç seçimi: sağ üstteki kutu sıradaki kılıca geçer ve kalıcıdır
  {
    uint8_t s0 = KG->arm->sword;
    tap(291, 47);
    CHECK(KC->scr == KW_MENU && KG->arm->sword == (s0 + 1) % 3);
    shot("kilic_menu_kilic");
    prefs.begin("kilic", true);
    CHECK(prefs.getUChar("sword", 9) == KG->arm->sword);
    prefs.end();
    tap(291, 47);
    tap(291, 47);
    CHECK(KG->arm->sword == s0);
    klPlay(true);
    CHECK(KG->arm->sword == s0);  // oyuna başlarken kol sıfırlanır, seçim kalır
    klShowMenu();
  }
  // kalibrasyon
  tap(60, 209);
  CHECK(KC->scr == KW_CAL && KC->m.calibrating && KC->m.calStep == KCS_READY);
  shot("kilic_kalibrasyon_hazir");
  Phone p(7);
  p.hold(1500, 0.03f);
  gkFeed(p);
  CHECK(KC->m.calStep == KCS_SHIELD && gkSentHas('T', KE_CAL_OK));
  p.toShield();
  p.hold(900, 0.03f);
  gkFeed(p);
  CHECK(KC->m.calStep == KCS_RIGHT);
  step(120);
  {
    uint8_t fl = 0;
    for (auto& b : klHostSent)
      if (b.size() > KLT_FLAGS && b[3] == 'T') fl = b[KLT_FLAGS];
    CHECK(KC->m.calReturn && (fl & KF_CALRET));  // "ortaya getir" telefona da gider
  }
  step(40);
  shot("kilic_kalibrasyon_ortaya");
  p.fromShield();
  p.hold(500, 0.03f);
  gkFeed(p);
  CHECK(KC->m.calStep == KCS_RIGHT && !KC->m.calReturn);
  shot("kilic_kalibrasyon_kes");
  for (int d = 0; d < 8; d++)
    for (int r = 0; r < 2; r++) {  // her yön iki kez: ikisi benzerse kalıp ikisinin ortası
      p.swing(d, 9, 200, 0.12f, 1.0f);
      p.hold(150);
      p.recoil(0.4f, 420);
      p.hold(500, 0.03f);
      gkFeed(p);
      if (d == 0 && r == 0) {
        CHECK(KC->m.calStep == KCS_RIGHT && KC->m.calRep == 1);
        shot("kilic_kalibrasyon_tekrar");
      }
      if (d == 4 && r == 0) shot("kilic_kalibrasyon_capraz");
    }
  CHECK(KC->m.calStep == KCS_CW);
  shot("kilic_kalibrasyon_daire");
  for (int c = 0; c < 2; c++) {
    p.circle(c == 0, 8, 850);
    p.hold(300);
    p.recoil(0.4f, 300);
    p.hold(500, 0.03f);
    gkFeed(p);
  }
  CHECK(KC->m.calOk() && !KC->m.calibrating);
  shot("kilic_kalibrasyon_bitti");
  step(1400);
  CHECK(KC->scr == KW_MENU);
  {
    Lock l;
    prefs.begin("kilic", true);
    CHECK(prefs.getBytesLength("cal") == sizeof(KlCal));
    prefs.end();
  }
  // hareket testi
  tap(160, 209);
  CHECK(KC->scr == KW_TEST);
  p.hold(200);
  gkFeed(p);
  p.swing(KD_UP, 10, 200, 0.1f, 1.0f);
  p.hold(60);
  gkFeed(p);
  CHECK(KC->tDir == KD_UP && KC->tCount[KD_UP] == 1);
  step(40);
  shot("kilic_test");
  p.hold(100);
  p.recoil(0.4f, 420);
  p.hold(300);
  gkFeed(p);
  tap(20, 16);
  CHECK(KC->scr == KW_MENU);
  // oyun: kısa hazırlık, sonra dalga 1
  tap(160, 166);
  CHECK(KC->scr == KW_GAME && KC->ov == KO_PREP);
  shot("kilic_hazirlan");
  p.hold(1000, 0.03f);
  gkFeed(p);
  CHECK(KC->ov == KO_READY && KC->g.phase == KP_READY && KC->g.wave == 1);
  shot("kilic_dalga1");
  step(1900);
  KlGame& g = KC->g;
  CHECK(g.phase == KP_PLAY && KC->ov == KO_NONE);
  // telefonla oyna: menzildeki en yakın düşmana doğru yönde savur
  bool shotMid = false;
  uint32_t fullFrames = 0, frames = 0, pixSum = 0;
  for (int guard = 0; guard < 3000 && g.phase == KP_PLAY; guard++) {
    step(20);
    frames++;
    pixSum += KG->pixels;
    if (KG->pixels >= (uint32_t)(KL_SW * KL_SH)) fullFrames++;
    if (!shotMid && g.alive() >= 2) {
      shot("kilic_oyun");
      shotMid = true;
    }
    KlFoe* t = gkTarget(g);
    if (t) gkSwing(p, g.need(*t));
    else {
      p.hold(20);
      gkFeed(p);
    }
  }
  printf("    dalga 1: %u öldürme, %u ıska, %u hasar; ortalama %u piksel/kare, %u tam kare / %u\n", g.kills, g.misses,
         g.hurts, frames ? pixSum / frames : 0, fullFrames, frames);
  CHECK(g.phase == KP_CARDS && g.kills >= 3 && g.hearts == 3 && gkSentHas('T', KE_KILL));
  CHECK(frames && pixSum / frames < (uint32_t)(KL_SW * KL_SH / 4) && fullFrames <= 3);
  step(40);
  shot("kilic_kartlar_telefon");
  uint8_t c[6] = {'G', 'K', KL_VER, 'C', g.offerId, 1};
  uint8_t chosen = g.offer[1];
  klOnPacket(c, 6, GK_IP, 50123);
  step(40);
  CHECK(g.wave == 2 && g.phase == KP_READY && KC->ov == KO_READY);
  if (chosen == KK_TIME) CHECK(g.fxTime);
  if (chosen == KK_FLAME) CHECK(g.fxFlame);
  // vitrin sahnesi: düşmanlar elle yerleşir
  step(1900);
  g.clearField();
  g.spN = g.spI = 0;
  auto put = [&](uint8_t type, float d, float xx, int8_t dir) {
    KlFoe* f = g.newFoe(type);
    f->d = d, f->x = xx, f->dir = dir, f->speed = 0, f->lane = xx / 0.85f;
    if (type == KN_ORC) f->shieldUp = true;
    if (type == KN_BAT) f->y = 1.6f;
    return f;
  };
  put(KN_SKEL, 2.3f, 0.0f, KD_LEFT);
  put(KN_GOBLIN, 4.2f, -0.85f, KD_UP);
  put(KN_ORC, 3.3f, 0.85f, KD_RIGHT);
  KlFoe* bat = put(KN_BAT, 3.6f, -0.3f, KD_UP);
  put(KN_BAT, 3.9f, 0.35f, KD_UP);
  put(KN_SKEL, 6.5f, 0.85f, KD_DOWN);
  (void)bat;
  KG->full = true;
  step(20);
  shot("kilic_sahne");
  gkSwing(p, KD_LEFT);  // ön iskelet
  step(20);
  shot("kilic_kesme");
  // 4. tur vitrini: her bölge kendi renkleriyle; muhafız, okçu, ok, seçkin; büyü ışıltıları
  {
    uint16_t w0 = g.wave;
    static const char* const RN[4] = {"kilic_bolge_zindan", "kilic_bolge_orman", "kilic_bolge_buz", "kilic_bolge_volkan"};
    for (int rg = 0; rg < KR_N; rg++) {
      g.wave = (uint16_t)(rg * 5 + 2);
      g.clearField();
      KlFoe* gd = put(KN_GUARD, 2.4f, 0.0f, KD_LEFT);
      gd->shieldUp = true;
      KlFoe* ar = put(KN_ARCHER, 5.2f, 0.85f, KD_UP);
      ar->mode = 1;
      KlFoe* el = put(rg == 1 ? KN_GOBLIN : KN_SKEL, 3.4f, -0.85f, KD_RIGHT);
      el->elite = true;
      KlFoe* bo = put(KN_BOLT, 3.0f, 0.6f, KD_DL);
      bo->y = 0.9f;
      put(KN_ORC, 6.5f, -0.3f, KD_DOWN);
      KG->full = true;
      step(20);
      CHECK(KG->region == rg);
      shot(RN[rg]);
    }
    g.wave = 7;
    g.clearField();
    put(KN_SKEL, 2.2f, 0.0f, KD_UP);
    put(KN_GOBLIN, 3.0f, 0.85f, KD_UP);
    put(KN_GUARD, 6.0f, -0.85f, KD_UP)->shieldUp = true;
    g.ringReadyAt = g.gt;
    g.circle(KD_CW);
    KG->full = true;
    step(160);
    shot("kilic_alev_halkasi");
    g.clearField();
    put(KN_ORC, 2.2f, 0.0f, KD_UP)->shieldUp = true;
    put(KN_SKEL, 2.6f, 0.85f, KD_UP);
    g.shopLv[KSH_SLAM] = 1, g.slamReadyAt = g.gt;
    g.swing(KD_DOWN);
    g.swing(KD_DOWN);
    step(120);
    shot("kilic_yer_sarsintisi");
    g.clearField();
    g.wave = w0;
    g.shopLv[KSH_SLAM] = 0;
    put(KN_GOBLIN, 4.2f, -0.85f, KD_UP);  // alan boşalırsa dalga biter: vitrindeki gibi uzakta düşmanlar kalsın
    put(KN_ORC, 3.3f, 0.85f, KD_RIGHT);
    put(KN_SKEL, 6.5f, 0.85f, KD_DOWN);
    KG->full = true;
    step(20);
    CHECK(g.phase == KP_PLAY);
  }
  // Ekrandaki kol ve kılıç: telefonun duruşunu izler (yapay telefon bir yöne tutulur)
  {
    KlArm& A = *KG->arm;
    CHECK(A.on);
    auto pose = [&](KlVec ax, float ang) {  // hazır duruştan dünya ekseni etrafında döndür ve tut
      int n = 20;
      for (int i = 0; i < n; i++) p.step(KlVec{ax.x * ang / (n * 0.01f), ax.y * ang / (n * 0.01f), ax.z * ang / (n * 0.01f)}, 10);
      p.hold(300, 0.02f);
      gkFeed(p);
      for (int i = 0; i < 15; i++) step(20);
    };
    float tip0 = A.blade.y[2];
    pose(KlVec{1, 0, 0}, 1.1f);  // uç yukarı (sağ eksen etrafında artı)
    CHECK(A.blade.y[2] < tip0 - 40);  // kılıcın ucu ekranda yukarı çıktı
    g.fxFlame = true;
    g.hearts = 2, g.hurts = 1;
    step(40);
    shot("kilic_kol_alev");
    CHECK(A.wounds == 1 && (A.fx & KAF_FLAME) && A.glow.n);
    p.recoil(0.4f, 300), p.hold(200);
    pose(KlVec{0, -1, 0}, 1.0f);  // sağa (yukarı eksen etrafında eksi)
    CHECK(KC->m.blade().x > 0.5f);  // kılıç gerçekten sağda (fw-125..129'da aynalıydı)
    CHECK(A.blade.x[2] > 200);
    g.fxFlame = false, g.soul = true;
    g.hearts = 1, g.hurts = 3;  // iki yara, bir iz (iksirle geri gelen)
    step(40);
    shot("kilic_kol_ruh_yarali");
    CHECK(A.wounds == 2 && A.scars == 1 && A.woundOn[0] && A.woundOn[1] && A.woundOn[3]);
    p.recoil(0.4f, 300), p.hold(200);
    gkFeed(p);
    g.soul = false, g.fxTime = true;
    g.hearts = 3, g.hurts = 0;
    // savururken iz: kesmenin ortasında
    p.swing(KD_DL, 10, 240, 0.05f, 0);
    gkFeed(p);
    step(20);
    shot("kilic_kol_iz_zaman");
    CHECK(A.trailN >= 2);
    p.recoil(0.4f, 300), p.hold(300);
    gkFeed(p);
    g.fxTime = false, g.fxBlood = true;
    step(200);
    shot("kilic_kol_kan");
    g.fxBlood = false, g.fxPotion = true;
    pose(KlVec{-1, 0, 0}, 0.6f);  // aşağı
    shot("kilic_kol_iksir");
    g.fxPotion = false;
    p.recoil(0.4f, 300), p.hold(300);
    gkFeed(p);
    // çapraz oklar
    g.clearField();
    put(KN_SKEL, 2.4f, 0.0f, KD_UR);
    put(KN_GOBLIN, 3.6f, -0.85f, KD_DL);
    put(KN_SKEL, 4.4f, 0.85f, KD_UL);
    put(KN_ORC, 5.6f, -0.3f, KD_DR);
    KG->full = true;
    step(40);
    shot("kilic_capraz");
  }
  // şövalye
  g.clearField();
  g.wave = 4;
  g.nextWave();
  // giriş sinematiği: sahne canlı, şeritler açık, şövalye karanlıktan yürür; adımlar sarsar ve telefona gider
  CHECK(g.cinematic() && g.phase == KP_READY);
  float kd0 = g.kn.d;
  auto live = [&](uint32_t ms) {  // oyun saatinde ms; telefon bu arada da yollar (bağlantı kopmasın)
    uint32_t t0 = g.gt;
    for (int i = 0; i < 400 && g.gt - t0 < ms; i++) p.hold(60, 0.03f), gkFeed(p), step(40);
  };
  live(1700);
  CHECK(g.cinematic() && KC->ov == KO_NONE && KC->cineBar == 26 && g.kn.d < kd0 - 1.0f);
  CHECK(gkSentHas('T', KE_STOMP) && g.fx.shakeAt);
  shot("kilic_sovalye_giris");
  live(KL_CINE_MS - 1700 + 150);
  CHECK(!g.cinematic() && g.phase == KP_PLAY && KC->cineBar == 0 && KG->clipTop == KL_SY0);
  g.kn.d = 2.3f;
  g.kn.mode = KM_SEQ;
  g.kn.modeAt = g.gt;
  g.kn.nextAtk = g.gt + 60000;
  g.newSeq();
  step(40);
  shot("kilic_sovalye");
  {  // ileri gelişlerde çapraz ve daire kombosu (yalnız görüntü)
    int8_t keep[10];
    memcpy(keep, g.kn.seq, sizeof keep);
    uint8_t kn0 = g.kn.seqN;
    g.kn.seqN = 5;
    int8_t sq[5] = {KD_UR, KD_LEFT, KD_CW, KD_DL, KD_CCW};
    memcpy(g.kn.seq, sq, 5);
    step(40);
    shot("kilic_sovalye_daire");
    memcpy(g.kn.seq, keep, sizeof keep);
    g.kn.seqN = kn0;
    step(20);
  }
  gkSwing(p, g.kn.seq[0]);
  CHECK(g.kn.seqI == 1);  // kolu geri getirmek (yavaş ters dönüş) komboyu ilerletmez
  g.kn.nextAtk = g.gt;
  step(220);
  CHECK(g.kn.mode == KM_WINDUP);
  shot("kilic_sovalye_kalkan");
  p.toShield(300);
  p.hold(300, 0.05f);
  gkFeed(p);
  CHECK(g.shieldOn);
  uint32_t b0 = g.blocks;
  for (int i = 0; i < 100 && g.kn.mode == KM_WINDUP; i++) step(20);  // zaman büyüsü kılıcı yavaşlatmış olabilir
  CHECK(g.blocks == b0 + 1);
  p.fromShield(300);
  p.hold(200);
  gkFeed(p);
  // telefon susarsa oyun durur
  step(4000);
  CHECK(KC->ov == KO_LINK && g.phase == KP_PAUSE);
  shot("kilic_baglanti");
  gkHello();
  step(60);
  tap(96, 154);  // Devam
  CHECK(g.phase == KP_PLAY && KC->ov == KO_NONE);
  // kalpler biter: oyun sonu, rekor
  g.clearField();
  g.hearts = 1;
  g.soul = false;
  KlFoe* last = put(KN_SKEL, 1.3f, 0, KD_UP);
  last->speed = 1.2f;
  for (int i = 0; i < 20 && g.phase != KP_OVER; i++) {
    gkHello();
    step(20);
  }
  CHECK(g.phase == KP_OVER && KC->ov == KO_OVER && g.newBest && klBestScore() == g.score && gkSentHas('T', KE_OVER));
  step(40);
  shot("kilic_bitti");
  uint32_t best = g.score;
  tap(224, 190);  // Menü
  CHECK(KC->scr == KW_MENU);
  // dokunmatik kip: kaydır = kesme, basılı tut = kalkan, kartlar CYD'de
  tap(253, 209);
  CHECK(KC->scr == KW_GAME && KC->touch && g.phase == KP_READY);
  step(1900);
  g.clearField();
  g.spN = g.spI = 0;
  put(KN_SKEL, 2.2f, 0, KD_RIGHT);
  drag(100, 150, 200, 150);
  CHECK(g.kills == 1);
  shellTouch(true, 160, 150);
  step(300);
  CHECK(g.shieldOn);
  shellTouch(false, 0, 0);
  g_ms += 50;
  shellTouch(false, 0, 0);
  step(20);
  CHECK(!g.shieldOn);
  g.clearField();
  g.waveDone();
  step(40);
  CHECK(KC->ov == KO_CARDS);
  shot("kilic_kartlar_cyd");
  uint16_t w0 = g.wave;
  tap(160, 60 + 58 + 20);
  step(20);
  CHECK(g.wave == w0 + 1);
  // dokunmatik demirci: şövalyeden sonra; satırlara dokunarak alınır, Devam ile sürer
  {
    g.wave = 5;
    g.gold = 200, g.souls = 2;
    g.clearField();
    g.waveDone();
    step(40);
    CHECK(g.phase == KP_SHOP && KC->ov == KO_SHOP);
    tap(160, 52 + KSH_FIRE * 22 + 10);  // alev yolu
    step(20);
    CHECK(g.shopLv[KSH_FIRE] == 1 && g.gold == 120 && g.souls == 1 && g.pathLocked(KSH_ICE));
    shot("kilic_demirci_cyd");
    tap(160, 219);  // Devam
    step(20);
    CHECK(g.phase == KP_READY && g.wave == 6 && g.region() == KR_FOREST);
    step(400);
    shot("kilic_bolge_giris");
  }
  tap(160, 10);  // gösterge: duraklat
  CHECK(KC->ov == KO_PAUSE && g.phase == KP_PAUSE);
  shot("kilic_duraklat");
  tap(100, 136);
  CHECK(g.phase == KP_READY || g.phase == KP_PLAY);
  // çıkış: bellek ve bulut geri
  appExit();
  CHECK(KC == nullptr && KG == nullptr && KLL == nullptr && !(netHold & HOLD_GAME) && !g_ledQuiet);
  CHECK(klBestScore() == best && gameBest("kilic") == best);
  shScreen = SH_HOME;
  shellRedraw(true);
  shot("kilic_ana_ekran");
}
static void testKilic() {
  testKilicMotion();
  testKilicRules();
  testKilicNet();
  testKilicUi();
}

// --- Oda Nöbetçisi (core/sentrycalc.h) -----------------------------------------------------
static void testSentry() {
  group("Nöbetçi: CSI genlikleri ve titreme");
  {
    int8_t buf[128];
    for (int i = 0; i < 64; i++) buf[2 * i] = 3, buf[2 * i + 1] = 4;
    float a[64];
    CHECK(csiAmps(buf, 128, a) == CSI_SUB);
    CHECK_NEAR(a[0], 5, 1e-4);
    CHECK(csiAmps(buf, 100, a) == 0);  // kısa tampon
    float prev[CSI_SUB], cur[CSI_SUB];
    bool have = false;
    for (int i = 0; i < CSI_SUB; i++) cur[i] = 10 + i % 5;
    CHECK(csiJitter(prev, have, cur, CSI_SUB) < 0);  // ilk paket
    CHECK_NEAR(csiJitter(prev, have, cur, CSI_SUB), 0, 1e-5);
    for (int i = 0; i < CSI_SUB; i++) cur[i] *= 2;  // kazanç değişimi titreme değildir
    CHECK_NEAR(csiJitter(prev, have, cur, CSI_SUB), 0, 1e-5);
    for (int i = 0; i < CSI_SUB; i += 2) cur[i] *= 1.5f;
    CHECK(csiJitter(prev, have, cur, CSI_SUB) > 0.05f);
  }
  group("Nöbetçi: Hampel, alt taşıyıcı ağırlığı, tutarlılık (fw-v153)");
  {
    uint32_t rng = 777;
    auto rnd = [&]() { rng = rng * 1664525u + 1013904223u; return ((rng >> 8) & 0xFFFF) / 65535.f - 0.5f; };
    // Hampel: tek paketlik sıçrama ortancayla değişir, süren değişim geçer
    Hampel7 h;
    for (int i = 0; i < 20; i++) h.feed(0.02f + 0.004f * rnd());
    CHECK(h.feed(0.5f) < 0.05f);
    float last = 0;
    for (int i = 0; i < 5; i++) last = h.feed(0.3f);
    CHECK(last > 0.25f);
    Hampel7 h0;
    CHECK_NEAR(h0.feed(0.7f), 0.7f, 1e-6);  // ilk paketler olduğu gibi
    // tutarlılık: beyaz gürültü ≈0, yavaş zarf yüksek
    Coherence cn, cs;
    CHECK(cn.ac() == 0);
    for (int i = 0; i < 64; i++) cn.push(0.02f + 0.01f * rnd()), cs.push(0.05f + 0.03f * std::sin(i * 0.25f) + 0.003f * rnd());
    CHECK(std::fabs(cn.ac()) < 0.35f);
    CHECK(cs.ac() > 0.7f);
    // alt taşıyıcı ağırlığı: 8 alt taşıyıcı hep titriyor (sönüm noktası), hareket sakin olanlarda.
    // Ağırlıklı ölçüde hareket/sakin oranı, eşit ağırlıklıdakinin belirgin üstünde olmalı.
    float base[CSI_SUB], cur[CSI_SUB];
    for (int i = 0; i < CSI_SUB; i++) base[i] = 20 + 8 * std::sin(i * 0.37f);
    auto run = [&](bool weigh, float& calm, float& move) {
      CsiTrack t;
      t.weigh = weigh;
      calm = move = 0;
      int nc = 0, nm = 0;
      for (int k = 0; k < 600; k++) {
        bool mv = k >= 400;
        for (int i = 0; i < CSI_SUB; i++) {
          float noisy = i % 6 == 0 ? 6.f : 0.4f;
          float m = mv && i % 6 != 0 ? 1 + 0.06f * std::sin(k * 0.16f + i * 0.4f) : 1;
          cur[i] = base[i] * m + noisy * rnd();
        }
        float d = t.feed(cur, CSI_SUB, 40, mv);
        if (k >= 200 && k < 400) calm += d, nc++;
        if (mv) move += d, nm++;
      }
      calm /= nc, move /= nm;
    };
    float cw, mw, ce, me;
    run(true, cw, mw);
    run(false, ce, me);
    CHECK(mw / cw > 1.5f * (me / ce));
    // hareket sürerken gürültü öğrenilmez
    CsiTrack th;
    for (int k = 0; k < 300; k++) {
      for (int i = 0; i < CSI_SUB; i++) cur[i] = base[i] + 0.4f * rnd();
      th.feed(cur, CSI_SUB);
    }
    float v0 = 0, v1 = 0;
    for (int i = 0; i < CSI_SUB; i++) v0 += th.var[i];
    for (int k = 0; k < 100; k++) {
      for (int i = 0; i < CSI_SUB; i++) cur[i] = base[i] * (1 + 0.2f * std::sin(k * 0.3f + i)) ;
      th.feed(cur, CSI_SUB, 40, true);
    }
    for (int i = 0; i < CSI_SUB; i++) v1 += th.var[i];
    CHECK_NEAR(v1, v0, 1e-6);
    // resim süresi paket hızından bağımsız: basamaktan 400 ms sonra 25/sn ve 50/sn benzer sapma
    auto step = [&](float dt) {
      CsiTrack t;
      for (int i = 0; i < CSI_SUB; i++) cur[i] = base[i];
      for (int k = 0; k < 50; k++) t.feed(cur, CSI_SUB, dt);
      for (int i = 0; i < CSI_SUB; i++) cur[i] = base[i] * (i % 2 ? 1.1f : 0.9f);
      float d = 0;
      for (int k = 0; k < (int)(400 / dt); k++) d = t.feed(cur, CSI_SUB, dt);
      return d;
    };
    float d40 = step(40), d20 = step(20);
    CHECK(d40 > 0 && std::fabs(d20 - d40) < 0.25f * d40);
    // tutarlı ama eşik altı değişim: tutarlılıkla yakalanır, tutarlılık yokken yakalanmaz
    MotionDet md;
    md.sens = SS_MID;
    for (int w = 0; w < ST_LEARN_N + 1; w++) md.feed(0.02f + 0.004f * rnd());
    CHECK(md.learned);
    // puanı 0,7–0,95 arasında tutan değer
    float lo = 0.02f, hi = 0.2f, vv = 0;
    for (int it = 0; it < 30; it++) {
      float m = (lo + hi) / 2;
      MotionDet c = md;
      float mx = 0;
      bool mo = false;
      for (int w = 0; w < 6; w++) c.feed(m), mx = std::max(mx, c.score), mo = mo || c.motion;
      if (mo || mx > 0.95f) hi = m;
      else if (mx < 0.75f) lo = m;
      else { vv = m; break; }
    }
    CHECK(vv > 0);
    MotionDet a = md, b = md;
    bool ga = false, gb = false;
    a.coh = 0.7f, b.coh = 0.1f;
    for (int w = 0; w < 6; w++) a.feed(vv), b.feed(vv), ga = ga || a.motion, gb = gb || b.motion;
    CHECK(ga);
    CHECK(!gb);
  }
  group("Nöbetçi: kanal resminden sapma ve paket türü");
  {
    // Sabit oda deseni + paket gürültüsü; hareket: birkaç alt taşıyıcıda yavaş (1,6 sn) dalgalanma.
    // Ardışık fark yavaş hareketi gürültüden pek ayıramaz; resimden sapma ayırır.
    uint32_t rng = 12345;
    auto rnd = [&]() { rng = rng * 1664525u + 1013904223u; return ((rng >> 8) & 0xFFFF) / 65535.f - 0.5f; };
    float base[CSI_SUB], cur[CSI_SUB], prev[CSI_SUB];
    for (int i = 0; i < CSI_SUB; i++) base[i] = 20 + 8 * std::sin(i * 0.37f) + 3 * std::cos(i * 1.1f);
    CsiTrack trk;
    bool have = false;
    auto window = [&](int w, bool move, float& vt, float& vj) {
      float st = 0, sj = 0;
      int nt = 0, nj = 0;
      for (int k = 0; k < 6; k++) {
        float t = (w * 6 + k) * 0.04f;
        float gain = 1 + 0.3f * std::sin(t * 0.7f);  // otomatik kazanç oynar: etkilememeli
        for (int i = 0; i < CSI_SUB; i++) {
          float m = move ? 1 + 0.12f * std::sin(t * 3.9f + i * 0.5f) * (i % 3 == 0) : 1;
          cur[i] = (base[i] * m + 0.7f * rnd()) * gain;
        }
        float a = trk.feed(cur, CSI_SUB), b = csiJitter(prev, have, cur, CSI_SUB);
        if (a >= 0) st += a, nt++;
        if (b >= 0) sj += b, nj++;
      }
      vt = nt ? st / nt : -1;
      vj = nj ? sj / nj : -1;
    };
    MotionDet dt, dj;
    dt.sens = dj.sens = SS_HIGH;
    float vt, vj;
    for (int w = 0; w < ST_LEARN_N + 1; w++) window(w, false, vt, vj), dt.feed(vt), dj.feed(vj);
    CHECK(dt.learned && dj.learned);
    float maxT = 0, maxJ = 0;
    bool gotT = false;
    for (int w = 0; w < 24; w++) {
      window(100 + w, true, vt, vj);
      dt.feed(vt), dj.feed(vj);
      maxT = std::max(maxT, dt.score), maxJ = std::max(maxJ, dj.score);
      gotT = gotT || dt.motion;
    }
    CHECK(gotT);              // yavaş hareket yakalanır
    CHECK(maxT > 2 * maxJ);   // eski ölçünün çok üstünde
    // sakinken yanlış alarm yok
    MotionDet calm;
    calm.sens = SS_HIGH;
    CsiTrack t2;
    trk = t2;
    bool fa = false;
    for (int w = 0; w < 400; w++) {
      window(200 + w, false, vt, vj);
      calm.feed(vt);
      fa = fa || calm.motion;
    }
    CHECK(!fa);
    // iki tür paket karışırsa: ayrı izlenen her türün sapması küçük kalır
    float other[CSI_SUB];
    for (int i = 0; i < CSI_SUB; i++) other[i] = 25 + 6 * std::cos(i * 0.9f);
    CsiTrack mixed, ht, legacy;
    float sm = 0, ss = 0;
    int nm = 0, ns = 0;
    for (int k = 0; k < 200; k++) {
      bool leg = k % 4 == 0;
      for (int i = 0; i < CSI_SUB; i++) cur[i] = (leg ? other[i] : base[i]) + 0.7f * rnd();
      float a = mixed.feed(cur, CSI_SUB), b = (leg ? legacy : ht).feed(cur, CSI_SUB);
      if (k > 20 && a >= 0) sm += a, nm++;
      if (k > 20 && b >= 0) ss += b, ns++;
    }
    CHECK(nm && ns && sm / nm > 3 * (ss / ns));
    CHECK(mixed.feed(cur, 10) < 0);  // yanlış boyut
    // tür seçimi: çok gelen kilitlenir, kilitli tür 4 sn gelmezse diğerine geçer
    CsiPick pk;
    CHECK(pk.pick(0, 1, 0) == -1);   // tek paket: karar yok
    CHECK(pk.pick(1, 6, 250) == 1 && !pk.switched);
    CHECK(pk.pick(5, 0, 500) == 1);  // kısa kesinti: kilit sürer
    CHECK(pk.pick(5, 0, 3000) == 1 && !pk.switched);
    CHECK(pk.pick(5, 0, 4600) == 0 && pk.switched);
    CHECK(pk.pick(0, 0, 9000) == 0 && !pk.switched);  // hiç paket yoksa değişmez (Radar dinliyor)
    int8_t buf[128];
    for (int i = 0; i < 64; i++) buf[2 * i] = (int8_t)(i < 2 ? 100 : 3), buf[2 * i + 1] = 4;
    float a[64];
    CHECK(csiAmps(buf, 128, a) == 51 && std::fabs(a[0] - 5) < 1e-4);  // bozuk ilk kelime kullanılmaz
    // kaynak seçimi: seyrek CSI'de CSI ↔ RSSI arasında gidip gelmez
    SrcPick sp;
    uint32_t t = 0;
    CHECK(sp.pick(false, true, true, t) == SRC_NONE);
    for (t = 250; t < 6000; t += 250) sp.pick(false, true, true, t);
    CHECK(sp.pick(false, true, true, 6000) == SRC_RSSI);  // 6 sn CSI yok: yedek
    int flips = 0;
    uint8_t last = SRC_RSSI;
    for (t = 6250; t < 60000; t += 250) {  // pencerelerin yarısında paket: kaynak değişmez
      uint8_t c = sp.pick((t / 250) % 2 == 0, true, true, t);
      if (c != last) flips++, last = c;
    }
    CHECK(flips == 0 && last == SRC_RSSI);
    for (; t < 70000; t += 250) last = sp.pick(true, true, true, t);  // düzenli CSI: geçer
    CHECK(last == SRC_CSI);
    uint32_t sw = t;
    for (; t < sw + 15000; t += 250) last = sp.pick(t % 3000 == 0, true, true, t);  // seyrekleşse de kalır
    CHECK(last == SRC_CSI);
    for (sw = t; t < sw + 21000; t += 250) last = sp.pick(false, true, true, t);  // 20 sn hiç yok: bırakır
    CHECK(last == SRC_RSSI);
    CHECK(sp.pick(true, false, true, t) == SRC_RSSI);  // CSI kapalı
    sp.reset();
    for (t = 0; t < 2000; t += 250) last = sp.pick(true, true, true, t);
    CHECK(last == SRC_CSI);  // açılışta CSI hemen seçilir
  }
  group("Tilki avı, düğümler, Bluetooth");
  {
    // Hedef 120°'de: o yöne bakınca güçlü, arkada kalınca vücut 10 dB söndürür; gürültü ±3 dB
    FoxHunt h;
    uint32_t seed = 7;
    auto rnd = [&]() {
      seed = seed * 1103515245u + 12345u;
      return ((seed >> 16) % 600) / 100.f - 3.f;
    };
    for (int a = 0; a < 360; a += 3)
      for (int k = 0; k < 3; k++) {
        float off = std::cos((a - 120) * 3.14159265f / 180.f);  // 1 yüz yüze, -1 sırtta
        h.add(a, (int)std::lround(-60 + 5 * off + rnd()));
      }
    float b = -1, dpt = 0;
    CHECK(h.result(b, dpt));
    CHECK(std::fabs(b - 120) < 25);
    CHECK(dpt >= 6 && FoxHunt::quality(dpt) == 2);
    FoxHunt e;  // az veri: sonuç yok
    for (int i = 0; i < 4; i++) e.add(i * 45, -60), e.add(i * 45, -61);
    CHECK(!e.result(b, dpt));
    CHECK(FoxHunt::binOf(359) == 0 && FoxHunt::binOf(23) == 1 && FoxHunt::binOf(-45) == 7);
    // sıcak-soğuk: güçlü sinyal hızlı yanıp söner; ısınma eğilimi
    CHECK(htBlinkMs(-40) < htBlinkMs(-70) && htBlinkMs(-200) == 700 && htBlinkMs(0) == 80);
    FoxHunt t;
    for (int i = 0; i < 30; i++) t.feed(-80);
    for (int i = 0; i < 8; i++) t.feed(-60);
    CHECK(t.trend() == 1);
    // uzaklık: güçlü yakın
    CHECK(htMeters(-45) < 1.2f && htMeters(-75) > 5 && htMeters(-75) < 15);
    // kesişim: (0,10)'dan kuzeydoğu (45°), (10,10)'dan kuzeybatı (315°) → (5,5)
    float x, y;
    CHECK(htCross(0, 10, 45, 10, 10, 315, x, y) && std::fabs(x - 5) < 0.01f && std::fabs(y - 5) < 0.01f);
    CHECK(!htCross(0, 10, 0, 10, 10, 2, x, y));     // paralele yakın
    CHECK(!htCross(0, 10, 225, 10, 10, 135, x, y));  // kesişim geride
    // ağırlıklı merkez: güçlü duyan düğüme yakın
    float nx[3] = {0, 10, 0}, ny[3] = {0, 0, 10};
    int8_t rs[3] = {-45, -75, -75};
    CHECK(htCentroid(nx, ny, rs, 3, x, y) && x < 2 && y < 2);
    int8_t one[3] = {-50, 0, 0};
    CHECK(!htCentroid(nx, ny, one, 3, x, y));  // tek düğüm yetmez
    CHECK(htZone(-52, -50) == 1 && htZone(-62, -50) == 2 && htZone(-80, -50) == 3 && htZone(-60, 0) == 0);
    // düğüm raporu: yaz, oku, bozuğu reddet
    DnReport r;
    for (int i = 0; i < 6; i++) r.node[i] = 0x10 + i;
    r.name = "Mutfak düğümü";
    DnItem w{{1, 2, 3, 4, 5, 6}, -61, 0, ""}, bl{{9, 9, 9, 9, 9, 9}, -70, 1, "Galaxy Buds2 Pro kulaklık"};
    r.items = {w, bl};
    uint8_t pk[1024];
    int n = dnEncode(r, pk, sizeof pk);
    CHECK(n > 20);
    DnReport q;
    CHECK(dnDecode(pk, n, q) && q.name == r.name && q.items.size() == 2 && q.items[0].rssi == -61 && q.items[1].kind == 1);
    CHECK(q.items[1].name.size() <= DN_NAME && q.items[1].name == "Galaxy Buds2 Pro kul");
    CHECK(!dnDecode(pk, n - 1, q) && !dnDecode(pk, 8, q));
    pk[2] = 9;
    CHECK(!dnDecode(pk, n, q));
    std::vector<DnItem> many(60, w);
    r.items = many;
    n = dnEncode(r, pk, sizeof pk);
    CHECK(n > 0 && dnDecode(pk, n, q) && (int)q.items.size() == DN_MAX);
    // telefondan Bluetooth listesi
    VlBle be[2];
    memset(be, 0, sizeof be);
    memcpy(be[0].addr, "\x01\x02\x03\x04\x05\x06", 6), be[0].rssi = -58, be[0].flags = 1;
    strcpy(be[0].name, "AirPods");
    memcpy(be[1].addr, "\x0A\x0B\x0C\x0D\x0E\x0F", 6), be[1].rssi = -80;
    uint8_t bb[256];
    int bn = vlBlePut(be, 2, bb, sizeof bb);
    CHECK(bn > 0 && vlType(bb, bn) == 'B');
    VlBle got[4];
    CHECK(vlBleList(bb + 4, bn - 4, got, 4) == 2 && got[0].rssi == -58 && got[0].flags == 1 && !strcmp(got[0].name, "AirPods"));
    CHECK(vlBleList(bb + 4, bn - 6, got, 4) == -1);
    // yön bul durumu paketi
    int8_t bins[8] = {-60, -62, 0, 0, -70, 0, 0, -61};
    uint8_t mac6[6] = {1, 2, 3, 4, 5, 6};
    int hn = vlHunt(mac6, HT_TURN, 3, -61, 1, bins, 120, 9, 345, bb, sizeof bb);
    CHECK(hn == 4 + 6 + 4 + 8 + 2 + 1 + 2 && vlType(bb, hn) == 'y' && bb[4 + 6] == HT_TURN && (int8_t)bb[4 + 6 + 2] == -61);
    // yaklaşan cihaz
    RadDev ap;
    ap.ble = true, ap.bleFlags = 1, ap.rssi = -60, ap.heardMs = 1000;
    CHECK(radApproach(ap, 2000) && !radApproach(ap, 9000));
    RadDev wf;
    wf.rssi = -55, wf.heardMs = 1000;
    for (int k = 0; k < 4; k++) radPushHist(wf, -75);
    for (int k = 0; k < 4; k++) radPushHist(wf, -56);
    CHECK(radApproach(wf, 1500));
    wf.gateway = true;
    CHECK(!radApproach(wf, 1500));
  }
  group("Nöbetçi: hareket algılayıcı");
  {
    MotionDet d;
    for (int i = 0; i < ST_LEARN_N; i++) CHECK(!d.feed(0.02f + (i % 3) * 0.001f));
    CHECK(d.learned && d.learnPct() == 100);
    CHECK_NEAR(d.mu, 0.021, 0.0015);
    CHECK(d.sigma >= 0.004f);
    d.feed(0.3f);  // tek paketlik sıçrama: ortanca süzer
    for (int i = 0; i < 6; i++) d.feed(0.02f);
    CHECK(!d.motion);
    int start = -1;
    for (int i = 0; i < 10 && start < 0; i++)
      if (d.feed(0.15f) && d.motion) start = i;
    CHECK(start >= 1 && start <= 4);  // birkaç pencerede başlar
    CHECK(d.motion);
    int end = -1;
    for (int i = 0; i < 40 && end < 0; i++)
      if (d.feed(0.02f) && !d.motion) end = i;
    CHECK(end >= 5 && end <= 12);  // ani bitmez (6 sakin pencere)
    CHECK(!d.feed(NAN) && !d.feed(-1));
    MotionDet low;
    low.sens = SS_LOW;
    for (int i = 0; i < ST_LEARN_N; i++) low.feed(0.02f);
    for (int i = 0; i < 6; i++) low.feed(0.045f);  // Orta'da hareket, Düşük'te değil
    CHECK(!low.motion);
    MotionDet mid;
    for (int i = 0; i < ST_LEARN_N; i++) mid.feed(0.02f);
    for (int i = 0; i < 6; i++) mid.feed(0.045f);
    CHECK(mid.motion);
    // oda dolu öğrenilse bile taban aşağı hızlı iner; ikinci hareket kaçmaz
    MotionDet busy;
    for (int i = 0; i < ST_LEARN_N; i++) busy.feed(0.05f + (i % 3) * 0.002f);
    float mu0 = busy.mu;
    for (int i = 0; i < 60; i++) busy.feed(0.02f);
    CHECK(!busy.motion && busy.mu < mu0 - 0.02f);
    int st = -1;
    for (int i = 0; i < 10 && st < 0; i++)
      if (busy.feed(0.12f) && busy.motion) st = i;
    CHECK(st >= 0);
  }
  group("Nöbetçi: hareket sürerken yeni hareket");
  {
    Sentry s;
    uint32_t ms = 0, ut = 1765560000;
    s.live(false);
    s.arm(true, ms);
    ms += 15000;
    for (int i = 0; i < ST_LEARN_N; i++, ms += 250) s.window(0.02f, SRC_CSI, ms, ut);
    for (int i = 0; i < 8; i++, ms += 250) s.window(0.2f, SRC_CSI, ms, ut + 10);
    CHECK(s.evN == 1 && s.evOpen);
    for (int i = 0; i < 12; i++, ms += 250) s.window(0.035f, SRC_CSI, ms, ut + 12);  // kısa duraklama (sürüyor sayılır)
    CHECK(s.det.motion);
    for (int i = 0; i < 8; i++, ms += 250) s.window(0.2f, SRC_CSI, ms, ut + 14);  // yeniden hareket
    CHECK(s.evN == 2 && s.retrigN == 1);
    for (int i = 0; i < 20; i++, ms += 250) s.window(0.02f, SRC_CSI, ms, ut + 20);
    CHECK(!s.evOpen && !s.det.motion);
    for (int i = 0; i < 8; i++, ms += 250) s.window(0.2f, SRC_CSI, ms, ut + 30);  // bittikten sonra yeni hareket
    CHECK(s.evN == 3 && s.det.motion);
  }
  group("Nöbetçi: ışık değişimi");
  {
    LightDet l;
    CHECK(!l.feed(50, 0, false));
    for (int i = 1; i <= 20; i++) CHECK(!l.feed(50 + i % 3, i * 250, false));  // küçük oynama
    CHECK(!l.feed(80, 6000, false) && !l.feed(80, 6250, false) && !l.feed(80, 6500, false));
    CHECK(l.feed(80, 6750, false));
    CHECK(l.lastDelta >= 28);
    for (int i = 0; i < 8; i++) CHECK(!l.feed(20, 7000 + i * 250, false));  // 10 sn susar
    LightDet b;
    b.feed(50, 0, false);
    for (int i = 0; i < 10; i++) CHECK(!b.feed(90, 250 + i * 250, true));  // kendi ışığımız
  }
  group("Nöbetçi: kurma, öğrenme, olaylar");
  {
    Sentry s;
    uint32_t ms = 1000, ut = 1765560000;
    s.arm(true, ms);
    CHECK(s.mode == SM_ARMING && s.armLeftSec(ms + 5000) == 10);
    s.window(0.02f, SRC_CSI, ms + 5000, ut);
    CHECK(s.mode == SM_ARMING);
    ms += 15000;
    for (int i = 0; i < ST_LEARN_N; i++, ms += 250) s.window(0.02f, SRC_CSI, ms, ut + i / 4);
    CHECK(s.mode == SM_WATCH && s.armedUnix == ut);
    for (int i = 0; i < 12; i++, ms += 250) s.window(0.2f, SRC_CSI, ms, ut + 100);
    CHECK(s.motionNow() && s.evOpen && s.evN == 1 && s.unseen == 1);
    CHECK(s.ev[0].kind == SE_MOTION && s.ev[0].val > 10 && s.ev[0].t == ut + 100);
    for (int i = 0; i < 30; i++, ms += 250) s.window(0.02f, SRC_CSI, ms, ut + 110);
    CHECK(!s.evOpen && s.ev[0].secs >= 3 && s.ev[0].secs <= 10 && s.dirty);
    CHECK(s.hN == 103);  // her pencere grafiğe bir nokta
    // ışık olayı yalnızca kuruluyken yazılır
    for (int i = 0; i < 4; i++) s.light(40, ms + i * 250, ut + 200, false);
    for (int i = 0; i < 4; i++) s.light(90, ms + 1000 + i * 250, ut + 201, false);
    CHECK(s.evN == 2 && s.ev[1].kind == SE_LIGHT && s.ev[1].val >= 40);
    // kaynak değişince yeniden öğrenir
    s.window(1.0f, SRC_RSSI, ms, ut);
    CHECK(s.mode == SM_LEARN && s.det.minSig > 0.5f);
    s.arm(false, ms);
    CHECK(s.mode == SM_IDLE && !s.armed);
    // canlı izleme olay yazmaz
    Sentry v;
    v.live(true);
    for (int i = 0; i < ST_LEARN_N; i++) v.window(0.02f, SRC_CSI, i * 250, 0);
    for (int i = 0; i < 12; i++) v.window(0.3f, SRC_CSI, 20000 + i * 250, 0);
    CHECK(v.motionNow() && v.evN == 0);
    // 10 dakikadan uzun hareket bölünür
    Sentry w;
    w.resume(ut);
    CHECK(w.mode == SM_LEARN && w.armed);
    uint32_t t = 0;
    for (int i = 0; i < ST_LEARN_N; i++, t += 250) w.window(0.02f, SRC_CSI, t, ut);
    for (int i = 0; i < 4 * 610; i++, t += 250) w.window(0.25f, SRC_CSI, t, ut);
    CHECK(w.evN == 1 && !w.evOpen && w.ev[0].secs >= 599 && w.ev[0].secs <= 602);
    for (int i = 0; i < ST_EV_MAX + 5; i++) w.addEvent(StEvent());
    CHECK(w.evN == ST_EV_MAX);
  }
  group("Nöbetçi: kayıt satırı");
  {
    StEvent e;
    e.t = 1765560123;
    e.secs = 75;
    e.kind = SE_MOTION;
    e.val = 42;
    StEvent r;
    CHECK(nbParseEvent(nbEventLine(e), r));
    CHECK(r.t == e.t && r.secs == 75 && r.kind == SE_MOTION && r.val == 42);
    e.kind = SE_LIGHT, e.val = -35, e.secs = 0;
    CHECK(nbParseEvent(nbEventLine(e), r) && r.val == -35 && r.kind == SE_LIGHT);
    CHECK(!nbParseEvent("bozuk", r) && !nbParseEvent("1|5|2|3", r) && !nbParseEvent("1|0|2|300", r));
    CHECK(nbDur(45) == "45 sn" && nbDur(200) == "3 dk 20 sn" && nbDur(120) == "2 dk" && nbDur(3720) == "1 sa 2 dk");
  }
}

// --- Ağ Radarı (core/radarcalc.h) --------------------------------------------------------------
static void testRadar() {
  group("Radar: üretici tablosu (SD paketi)");
  {
    hostOuiLoad();
    CHECK(g_oui.ok && g_oui.vendors() >= 60);
    CHECK(g_oui.count > 10000);
    uint8_t apple[6] = {0x00, 0x03, 0x93, 1, 2, 3}, tp[6] = {0x00, 0x0A, 0xEB, 1, 2, 3}, none[6] = {0xFC, 0xFF, 0xFF, 0, 0, 0};
    int a = hostVendor(apple), t = hostVendor(tp);
    CHECK(a >= 0 && g_oui.name(a) == "Apple");
    CHECK(t >= 0 && g_oui.name(t).startsWith("TP-Link") && g_oui.kind(t) == RK_NET);
    CHECK(hostVendor(none) == -1);
    CHECK(g_oui.name(-1) == "" && g_oui.kind(999) == RK_UNKNOWN);
    OuiIndex bad;
    const uint8_t junk[] = "OUIX....";
    CHECK(!bad.parse(junk, 8, 8) && bad.find(apple, [](uint32_t, uint8_t*, size_t) { return true; }) == -1);
    CHECK(macRandom((const uint8_t*)"\x7A\x11\x22") && !macRandom(apple));
  }
  group("Radar: mDNS ve NetBIOS adları");
  {
    uint8_t q[128];
    const uint8_t ip[4] = {192, 168, 1, 23};
    int n = mdnsPtrQuery(q, sizeof q, ip, 0x4D07);
    CHECK(n > 30 && q[0] == 0x4D && q[1] == 0x07 && q[12] == 2 && q[13] == '2' && q[14] == '3');
    CHECK(q[n - 3] == 12);  // PTR
    // yanıt: soru + yanıt adı sıkıştırılmış (0xC00C), hedef "Sinan-iPhone.local"
    std::vector<uint8_t> r(q, q + n);
    r[2] = 0x84, r[3] = 0, r[4] = 0, r[5] = 1, r[6] = 0, r[7] = 1;
    const uint8_t rr[] = {0xC0, 0x0C, 0, 12, 0, 1, 0, 0, 0, 10, 0, 20,
                          12, 'S', 'i', 'n', 'a', 'n', '-', 'i', 'P', 'h', 'o', 'n', 'e', 5, 'l', 'o', 'c', 'a', 'l', 0};
    r.insert(r.end(), rr, rr + sizeof rr);
    CHECK(mdnsPtrAnswer(r.data(), r.size(), 0x4D07) == "Sinan-iPhone");
    CHECK(mdnsPtrAnswer(r.data(), r.size(), 0x4D08) == "");  // başka sorgunun yanıtı
    CHECK(mdnsPtrAnswer(r.data(), r.size() - 5, 0x4D07) == "");  // kesik paket
    uint8_t loop[] = {0, 1, 0x84, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0xC0, 12, 0, 12, 0, 1};  // kendini gösteren ad
    CHECK(mdnsPtrAnswer(loop, sizeof loop, 1) == "");
    n = nbstatQuery(q, sizeof q, 0x4E02);
    CHECK(n == 50 && q[12] == 32 && q[13] == 'C' && q[14] == 'K' && q[47] == 0x21);
    std::vector<uint8_t> b(q, q + 46);
    b[2] = 0x84, b[5] = 0, b[7] = 1;
    const uint8_t hd[] = {0, 0x21, 0, 1, 0, 0, 0, 0, 0, 37, 2};
    b.insert(b.end(), hd, hd + sizeof hd);
    auto ent = [&](const char* nm, uint8_t suf, uint16_t fl) {
      uint8_t e[18];
      memset(e, ' ', 15);
      memcpy(e, nm, strlen(nm));
      e[15] = suf, e[16] = fl >> 8, e[17] = fl & 255;
      b.insert(b.end(), e, e + 18);
    };
    ent("WORKGROUP", 0x00, 0x8400);  // grup adı atlanır
    ent("DESKTOP-SINAN", 0x00, 0x0400);
    CHECK(nbstatAnswer(b.data(), b.size(), 0x4E02) == "DESKTOP-SINAN");
    CHECK(nbstatAnswer(b.data(), b.size() - 10, 0x4E02) == "");
  }
  group("Radar: SSDP ve cihaz türü");
  {
    SsdpInfo s;
    CHECK(ssdpParse("HTTP/1.1 200 OK\r\nCACHE-CONTROL: max-age=1800\r\nServer: Linux/4.9 UPnP/1.0 Roku/9.4\r\n"
                    "ST: urn:dial-multiscreen-org:service:dial:1\r\n\r\n",
                    s));
    CHECK(s.kind == RK_TV && s.product == "Roku");
    CHECK(ssdpParse("HTTP/1.1 200 OK\r\nSERVER: Linux UPnP/1.0 miniupnpd/2.1\r\n"
                    "ST: urn:schemas-upnp-org:device:InternetGatewayDevice:1\r\n\r\n",
                    s));
    CHECK(s.kind == RK_NET && s.product == "");
    CHECK(!ssdpParse("GET / HTTP/1.1\r\n\r\n", s));
    CHECK(kindFromText("Sinan-iPhone") == RK_PHONE && kindFromText("HP-LaserJet-M110") == RK_PRINTER &&
          kindFromText("DESKTOP-ABC") == RK_PC && kindFromText("PlayStation 5") == RK_CONSOLE && kindFromText("x") == RK_UNKNOWN);
  }
  group("Radar: ad, konum, bilinen cihazlar");
  {
    hostSampleRadar();
    CHECK(g_rd.size() == 9);
    CHECK(radTitle(g_rd[0], g_oui) == "DAXEN VANE (bu kart)" && radRadius(g_rd[0]) == 0);
    CHECK(radTitle(g_rd[1], g_oui).endsWith(" modem") && radKind(g_rd[1]) == RK_NET);
    CHECK(radTitle(g_rd[2], g_oui) == "Sinan-iPhone" && radKind(g_rd[2]) == RK_PHONE);
    CHECK(radTitle(g_rd[3], g_oui) == "Samsung" && radKind(g_rd[3]) == RK_TV);
    CHECK(radTitle(g_rd[6], g_oui) == "Telefon (gizli adres)" && radVendorName(g_rd[6], g_oui) == "Gizli adres");
    CHECK(radRadius(g_rd[8]) == 1000 && radRadius(g_rd[5]) < radRadius(g_rd[6]) && radRadius(g_rd[1]) < radRadius(g_rd[5]));
    RadDev c = g_rd[3];
    c.custom = "Salon TV";
    CHECK(radTitle(c, g_oui) == "Salon TV");
    CHECK(radAngle(g_rd[2].mac) == radAngle(g_rd[2].mac) && radAngle(g_rd[2].mac) < 360);
    CHECK(radIpText(g_rd[2].ip) == "192.168.1.23");
    String line = radKnownLine(g_rd[2].mac, 100, 200, "Annemin|telefonu\n");
    uint8_t m[6];
    uint32_t f, l;
    String cu;
    CHECK(radParseKnown(line, m, f, l, cu));
    CHECK(!memcmp(m, g_rd[2].mac, 6) && f == 100 && l == 200 && cu == "Annemin/telefonu");
    CHECK(!radParseKnown("00112233|1|2|x", m, f, l, cu) && !radParseKnown("0011223344ZZ|1|2|", m, f, l, cu));
  }
  group("Radar: sinyal, uzaklık, hareket");
  {
    RadDev d;
    CHECK(radRadius(d) == 1000 && radMetersText(0) == "");
    d.rssi = -35;
    CHECK(radRadius(d) == 120);
    d.rssi = -90;
    CHECK(radRadius(d) == 1000);
    CHECK(radMetersText(-40) == "~1 m" && radMetersText(-55) == "~3 m" && radMetersText(-85) == "10 m+");
    CHECK(radMoveText(d) == "");
    for (int i = 0; i < 8; i++) radPushHist(d, (int8_t)(-80 + i * 3));
    float sp, tr;
    CHECK(radMotion(d, sp, tr) && tr > 5 && radMoveText(d) == "yaklaşıyor");
    RadDev e;
    for (int i = 0; i < 8; i++) radPushHist(e, (int8_t)(-50 - i * 3));
    CHECK(radMoveText(e) == "uzaklaşıyor");
    RadDev f;
    for (int i = 0; i < 8; i++) radPushHist(f, (int8_t)(i % 2 ? -50 : -62));
    CHECK(radMoveText(f) == "hareket ediyor");
    RadDev g;
    for (int i = 0; i < 40; i++) radPushHist(g, (int8_t)(i % 3 ? -60 : 0));
    CHECK(g.histN == RD_HIST && radMoveText(g) == "");
    RadDev h;
    for (int i = 0; i < 4; i++) radPushHist(h, -60);
    CHECK(!radMotion(h, sp, tr));
  }
  group("Harita: dosya biçimi ve oda tahmini");
  {
    hostSampleMap();
    CHECK(g_vm.rooms() == 5 && g_vm.roomName(1) == "Salon" && g_vm.roomName(6) == "Oda 6");
    CHECK(vmCardRoom(g_vm) == 1 && g_vm.kind(2, 2) == VK_WALL && g_vm.kind(5, 5) == VK_FLOOR && g_vm.kind(39, 27) == VK_OUT);
    std::vector<uint8_t> b(VM_BYTES + 10);
    int n = vmEncode(g_vm, b.data(), b.size());
    CHECK(n == VM_BYTES && !vmEncode(g_vm, b.data(), 100));
    VaneMap m;
    CHECK(vmDecode(b.data(), n, m) && m.ok && m.ver == 3 && m.cardX == 6 && !memcmp(m.cell, g_vm.cell, sizeof m.cell));
    CHECK(m.roomName(3) == "Yatak odası" && m.fp[0] == -50);
    CHECK(!vmDecode(b.data(), n - 1, m) && !vmDecode(b.data() + 1, n - 1, m));
    b[9] = 0xFF;  // tanımsız tür temizlenir
    b[n - 1] = 5;  // olmayacak sinyal atılır
    VaneMap q;
    CHECK(vmDecode(b.data(), n, q) && q.kind(0, 0) == VK_OUT && q.fp[VM_ROOMS - 1] == 0);
    float cx, cy;
    CHECK(vmRoomCenter(g_vm, 2, cx, cy) && cx > 18 && cx < 29 && cy > 2 && cy < 10 && !vmRoomCenter(g_vm, 7, cx, cy));
    CHECK(vmRoomFor(g_vm, -50) == 1 && vmRoomFor(g_vm, -73) == 3 && vmRoomFor(g_vm, -95) == 0);
    CHECK(vmRoomFor(g_vm, -61) == -2);  // mutfak (-63) ile koridor (-58) yakın: belirsiz
    CHECK(vmRoomFor(g_vm, 0) == 0);
    VaneMap empty;
    CHECK(vmRoomFor(empty, -50) == 0 && empty.rooms() == 0);
  }
  group("Gözcü: bağlantı paketleri");
  {
    uint8_t o[1536];
    Sentry s;
    s.arm(true, 0);
    int n = vlState(s, SS_MID, 5000, o, sizeof o);
    CHECK(n > 0 && vlType(o, n) == 'n');
    VlR r(o + 4, n - 4);
    CHECK(r.u8() == SM_ARMING && r.u8() == 1 && r.u8() == SRC_NONE && r.u8() == 0);
    r.i16();
    r.u8();
    CHECK(r.u8() == SS_MID && r.u8() == 10);
    CHECK(vlType(o, 3) == 0 && vlType((const uint8_t*)"DV\x02n", 4) == 0);
    // cihaz kaydı gidip gelir; ad UTF-8 harfinin ortasından kesilmez
    hostSampleRadar();
    VlW w(o, sizeof o);
    w.head('d');
    VlDev a = vlFromRad(g_rd[2], "Sinan'ın iPhone'u çok uzun bir adla ğğğğğğğ", -3, millis());
    vlDevPut(w, a);
    VlR rr(o + 4, w.len() - 4);
    VlDev bdev;
    CHECK(vlDevGet(rr, bdev) && !memcmp(bdev.mac, g_rd[2].mac, 6) && bdev.rssi == -62 && bdev.room == -3);
    CHECK((bdev.flags & 16) && !(bdev.flags & 8) && bdev.trend > 5 && bdev.title.length() <= 32 && bdev.title.startsWith("Sinan"));
    CHECK(vlUtf8Cut("ağ", 3, 2) == 1 && vlUtf8Cut("abc", 3, 5) == 3);
    VlDev away = vlFromRad(g_rd[7], "x", 0, millis());
    CHECK((away.flags & 8) && away.ago >= 419 && away.ago <= 421);
    // harita parçaları: sıra karışık gelse de birleşir
    std::vector<uint8_t> mb(VM_BYTES);
    hostSampleMap();
    int mn = vmEncode(g_vm, mb.data(), mb.size());
    int cnt = vlChunkCount(mn);
    CHECK(cnt == 3);
    VlAsm as;
    bool done = false;
    for (int i : {2, 0, 1}) {
      int pn = vlChunk('M', 7, mb.data(), mn, i, o, sizeof o);
      VlR c(o + 4, pn - 4);
      uint16_t ver = c.u16();
      int idx = c.u8(), cc = c.u8(), len = c.u16();
      CHECK(ver == 7 && idx == i && cc == 3 && len == (i == 2 ? mn - 2 * VL_CHUNK : VL_CHUNK));
      done = as.put(ver, idx, cc, c.b + c.p, len);
      CHECK(done == (i == 1));
    }
    VaneMap back;
    CHECK(done && vmDecode(as.buf.data(), as.buf.size(), back) && back.rooms() == 5);
    CHECK(!as.put(1, 5, 3, o, 10) && !as.put(1, 0, 3, o, 10));  // geçersiz sıra, kısa ara parça
    CHECK(vlChunk('M', 1, mb.data(), mn, 3, o, sizeof o) == 0);
  }
  group("Radar ve Nöbetçi: ekranlar");
  {
    g_wifi = true;
    ndConsented = true;
    openApp(AID_RADAR);
    agStart();
    CHECK(agProgress() == 0 && agDevices().size() == 9);
    CHECK(agOrder().size() == 9);
    tap(160, HDR_H + 12);  // Liste sekmesi
    agTab = 1;
    agDraw(true);
    agTab = 0;
    appExit();
    openApp(AID_SENTRY);
    CHECK(g_stOpen);
    appExit();
    CHECK(!g_stOpen);
  }
}

// ---------------------------------------------------------------------------
// Arayüz güncellemesi: yazıyla saat, QR, GIF, kedi XP, bildirimler, başlatıcı sırası, görünüm
// ---------------------------------------------------------------------------
static const uint8_t TEST_GIF[] = {0x47,0x49,0x46,0x38,0x39,0x61,0x0C,0x00,0x14,0x00,0x87,0x00,0x00,0xFF,0x00,0x00,0x00,0xFF,0x00,0x00,0x00,0xFF,0xFF,0xFF,0xFF,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x21,0xFF,0x0B,0x4E,0x45,0x54,0x53,0x43,0x41,0x50,0x45,0x32,0x2E,0x30,0x03,0x01,0x00,0x00,0x00,0x21,0xF9,0x04,0x00,0x0A,0x00,0x00,0x00,0x2C,0x00,0x00,0x00,0x00,0x0C,0x00,0x14,0x00,0x00,0x08,0x4D,0x00,0x01,0x08,0x0C,0x40,0x50,0x80,0xC1,0x01,0x08,0x05,0x02,0x20,0x18,0xC0,0xA0,0x00,0x84,0x03,0x14,0x32,0x74,0x08,0x51,0x62,0xC1,0x83,0x09,0x07,0x5E,0x7C,0x98,0x71,0xE1,0xC6,0x8A,0x1A,0x1B,0x62,0x8C,0x18,0x92,0x62,0xC7,0x89,0x23,0x2D,0x8A,0xE4,0x48,0xD2,0xE3,0x4A,0x90,0x2E,0x4D,0xB6,0x44,0xC9,0x52,0xA5,0x4C,0x9B,0x29,0x4B,0xE6,0x8C,0xB9,0x93,0x26,0x4C,0x9F,0x27,0x3F,0x22,0x0C,0x08,0x00,0x21,0xF9,0x04,0x00,0x14,0x00,0x00,0x00,0x2C,0x00,0x00,0x00,0x00,0x0C,0x00,0x14,0x00,0x87,0xFF,0x00,0x00,0x00,0xFF,0x00,0x00,0x00,0xFF,0xFF,0xFF,0xFF,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x08,0x34,0x00,0x01,0x08,0x1C,0x48,0xB0,0xA0,0xC1,0x83,0x08,0x13,0x2A,0x2C,0x18,0xA0,0xA1,0xC3,0x87,0x10,0x23,0x4A,0x9C,0x48,0xB1,0x22,0x44,0x01,0x18,0x33,0x6A,0xDC,0xC8,0xB1,0xA3,0xC7,0x8F,0x20,0x37,0x0E,0x18,0x49,0xB2,0xA4,0xC9,0x93,0x28,0x53,0xAA,0x5C,0x69,0x32,0x20,0x00,0x3B};  // Pillow: 12×20, 2 kare (100, 200 ms), satır atlamalı

static void testInterface() {
  group("Yazıyla saat");
  String a, b;
  wordClock(3, 15, a, b);
  CHECK(a == "Saat üçü" && b == "çeyrek geçiyor");
  wordClock(15, 45, a, b);
  CHECK(a == "Saat dörde" && b == "çeyrek var");
  wordClock(11, 58, a, b);
  CHECK(a == "Saat on iki" && b == "tam");
  wordClock(9, 31, a, b);
  CHECK(a == "Saat dokuz" && b == "buçuk");
  wordClock(0, 22, a, b);
  CHECK(a == "Saat on ikiyi" && b == "yirmi geçiyor");

  group("QR kod");
  {
    // Reed-Solomon: ISO 18004'teki "HELLO WORLD" 1-M örneğinin 10 hata düzeltme baytı
    const uint8_t d[16] = {32, 91, 11, 120, 209, 114, 220, 77, 67, 64, 236, 17, 236, 17, 236, 17};
    const uint8_t want[10] = {196, 35, 39, 119, 235, 215, 231, 226, 93, 23};
    uint8_t ec[10];
    qrRs(d, 16, 10, ec);
    CHECK(!memcmp(ec, want, 10));
    Qr q;
    qrMake(q, "DAXEN");
    CHECK(q.size == 21);
    for (int i = 0; i < 7; i++) CHECK(q.dark(i, 0) && q.dark(20 - i, 0) && q.dark(0, 20 - i));  // bulucu desenler
    CHECK(q.dark(8, 13));                                                                       // sabit koyu modül
    for (int i = 8; i < 13; i++) CHECK(q.dark(i, 6) == (i % 2 == 0));                           // zamanlama
    String big;
    for (int i = 0; i < 150; i++) big += 'x';
    qrMake(q, big);  // 134 bayta kesilir
    CHECK(q.size == 41);
    qrMake(q, crashQrText());
    CHECK(q.size >= 21 && q.size <= 41);
    // Biçim bilgisi iki kopyada aynı (L, seçilen maske)
    int f1 = 0, f2 = 0, s = q.size;
    for (int i = 0; i <= 5; i++) f1 |= q.dark(8, i) << i;
    f1 |= q.dark(8, 7) << 6 | q.dark(8, 8) << 7 | q.dark(7, 8) << 8;
    for (int i = 9; i < 15; i++) f1 |= q.dark(14 - i, 8) << i;
    for (int i = 0; i < 8; i++) f2 |= q.dark(s - 1 - i, 8) << i;
    for (int i = 8; i < 15; i++) f2 |= q.dark(8, s - 15 + i) << i;
    CHECK(f1 == f2 && ((f1 ^ 0x5412) >> 13) == 1);  // L = 01
  }

  group("GIF");
  {
    SD.mkdir("/resim");
    File f = SD.open("/resim/t.gif", FILE_WRITE);
    f.write(TEST_GIF, sizeof TEST_GIF);
    f.close();
    GifPlayer g;
    tft.fillScreen(C_BG);
    CHECK(gifOpen(g, "/resim/t.gif", 0, 0, SCR_W, SCR_H) == "");
    int ox = (SCR_W - 12) / 2, oy = (SCR_H - 20) / 2;
    CHECK(gifFrame(g) == 100);
    CHECK(tft.readPixel(ox + 4, oy) == rgbn(0, 255, 0) && tft.readPixel(ox + 0, oy + 12) == rgbn(255, 0, 0) &&
          tft.readPixel(ox + 11, oy + 19) == rgbn(255, 255, 255));
    CHECK(tft.readPixel(ox - 1, oy) == C_BG);  // kutunun dışı boyanmaz
    CHECK(gifFrame(g) == 200);
    CHECK(tft.readPixel(ox + 0, oy + 12) == rgbn(0, 0, 255) && tft.readPixel(ox + 4, oy + 7) == rgbn(0, 255, 0));
    CHECK(gifFrame(g) == 100);  // başa sarar
    CHECK(tft.readPixel(ox + 0, oy + 12) == rgbn(255, 0, 0));
    gifClose(g);
    CHECK(gifOpen(g, "/daxen/notlar/alisveris.txt", 0, 0, 100, 100) == "GIF değil");
    gifClose(g);
    uint32_t keep = g_heapFree;
    g_heapFree = 30000;
    CHECK(gifOpen(g, "/resim/t.gif", 0, 0, 100, 100).startsWith("Bellek"));  // bütçe yetmezse açılmaz
    g_heapFree = keep;
    gifClose(g);
  }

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

  group("Bildirimler");
  {
    noticeUnread = 0;
    size_t n0 = notices.size();
    notify(I_RADAR, "Yeni\tcihaz\nağda");
    CHECK(notices.size() == n0 + 1 && notices.back().msg == "Yeni cihaz ağda" && noticeUnread == 1);
    for (int i = 0; i < 60; i++) notify(I_BELL, "b" + String(i));
    CHECK((int)notices.size() == NOTICE_MAX && notices.back().msg == "b59" && noticeUnread == 61);
    noticeSave();
    notices.clear();
    noticeLoaded = false;
    noticeLoad();
    CHECK((int)notices.size() == NOTICE_MAX && notices.back().msg == "b59");
  }

  group("Başlatıcı: sıra ve sık kullanılanlar");
  {
    String o = cfg.lnOrder, fv = cfg.lnFav;
    cfg.lnOrder = "";
    cfg.lnFav = "";
    lnTab = 0;
    lnBuild();
    int first = lnView[0], second = lnView[1];
    lnMove(first, 1);
    lnBuild();
    CHECK(lnView[0] == second && lnView[1] == first);
    lnToggleFav(lnKey(lnView[5]));
    int fav = lnView[5];
    lnBuild();
    CHECK(lnView[0] == fav && lnIsFav(lnKey(fav)));
    lnMove(fav, 1);  // sık kullanılan, ötekilerin arasına geçmez
    lnBuild();
    CHECK(lnView[0] == fav);
    std::set<int> seen(lnView.begin(), lnView.end());
    CHECK((int)seen.size() == lnCount() && (int)lnView.size() == lnCount());
    cfg.lnOrder = o;
    cfg.lnFav = fv;
  }

  group("Görünüm ve tur");
  {
    Config keep = cfg;
    openApp(AID_LOOK);
    CHECK(curApp == &APP_LOOK);
    lookTap(100, HDR_H + LR_ICOL * LK_ROW + 5);  // Renkli simgeler (geçiş ve LED satırları kaldırıldı)
    CHECK(cfg.iconColor == !keep.iconColor && cfg.fx == 0 && !cfg.touchLed);
    lookTap(100, HDR_H + LR_THEME * LK_ROW + 5);
    CHECK(lkPage == LK_THEME);
    lookTap(SCR_W / 4 + 10, HDR_H + 10);  // ikinci renk
    CHECK(cfg.theme == 1 && C_ACC == THEMES[1].acc);
    CHECK(lookBack() && lkPage == LK_MAIN);
    lookSwipe(SW_UP);
    CHECK(lkFirst > 0);
    appExit();
    cfg = keep;
    themeApply(cfg.theme);
    cfg.tourDone = false;
    tourStart();
    CHECK(curApp == &APP_TOUR && tourStep == 0);
    tourSwipe(SW_LEFT);
    CHECK(tourStep == 1);
    appExit();
    CHECK(cfg.tourDone);
    cfg = keep;
  }
}

// Şarkı sözü araması: LRCLIB yanıtının akışta okunması ve eşleştirme (core/lrcjson.h)
struct LrcOut : LrcScan {
  std::string s;
  int begins = 0;
  void begin() override { s.clear(), begins++; }
  void put(char c) override { s += c; }
};
static void testLyricSearch() {
  group("Şarkı sözü araması");
  auto fold = [](const char* s) {
    char b[64];
    lrFold(s, b, sizeof b);
    return std::string(b);
  };
  CHECK(fold("İkimizin Yerine") == "ikimizin yerine" && fold("ŞIMARIK") == "simarik" && fold("Çok Güzel  (Akustik)") == "cok guzel");
  CHECK(fold("Beyoncé feat. Jay-Z") == "beyonce" && fold("Don't Stop - 2011") == "dont stop 2011" && fold("[Remix]") == "");
  CHECK(fold(std::string(200, 'a').c_str()).size() == 63 && fold("\xC4") == "" + fold("\xC4"));
  CHECK(lrScore("a b c", "tarkan", 200, "a b c", "tarkan", 201) == 100 && lrScore("a b c", "tarkan", 200, "a b c", "tarkan", 230) == 0);
  CHECK(lrScore("a b c", "tarkan", 200, "a b c", "baskasi", 200) == 0 && lrScore("a b c", "", 0, "a b c", "x", 5) == 65);
  const char* J =
      "[{\"id\":1,\"name\":\"X\",\"trackName\":\"Gülpembe (Live)\",\"artistName\":\"Barış Manço\",\"albumName\":\"a, \\\"b\\\"\",\"duration\":310.0,"
      "\"instrumental\":false,\"plainLyrics\":\"\\\"syncedLyrics\\\": \\\"tuzak\\\"\",\"syncedLyrics\":\"[00:01.00] yanlış sürüm\"},"
      "{\"id\":2,\"name\":\"X\",\"trackName\":\"Gülpembe\",\"artistName\":\"Baris Manco\",\"albumName\":null,\"duration\":264,\"instrumental\":false,"
      "\"plainLyrics\":\"a\\nb\",\"syncedLyrics\":null},"
      "{\"id\":3,\"name\":\"X\",\"trackName\":\"G\\u00fclpembe\",\"artistName\":\"Barış Manço\",\"albumName\":\"b\",\"duration\":269.1,\"instrumental\":false,"
      "\"plainLyrics\":\"a\",\"syncedLyrics\":\"[00:10.00] iyi\\n[00:12.00] \\u015fark\\u0131\"},"
      "{\"id\":4,\"name\":\"X\",\"trackName\":\"Gülpembe\",\"artistName\":\"Barış Manço\",\"albumName\":\"b\",\"duration\":264.9,\"instrumental\":false,"
      "\"plainLyrics\":\"a\",\"syncedLyrics\":\"[00:10.50] Sen gülünce \\\"güller\\\" açar\\n[00:15.00] \\ud83c\\udf39 Gülpembe\\n\"},"
      "{\"id\":5,\"trackName\":\"Gülpembe\",\"artistName\":\"Barış Manço\",\"duration\":264.9,\"syncedLyrics\":\"sonra gelen\"}]";
  for (int step : {1, 7, 4096}) {  // parça sınırları nereye düşerse düşsün
    LrcOut o;
    o.want("Gülpembe", "Barış Manço", 265.f);
    for (size_t i = 0; i < strlen(J); i += step) o.feed((const uint8_t*)J + i, std::min<size_t>(step, strlen(J) - i));
    CHECK(o.done && o.best == 100 && o.seen == 4 && o.begins == 2);
    CHECK(o.s == "[00:10.50] Sen gülünce \"güller\" açar\n[00:15.00] \xF0\x9F\x8C\xB9 Gülpembe\n");
  }
  {
    LrcOut o;
    o.want("Firuze", "Sezen Aksu", 240.f);
    o.feed((const uint8_t*)J, strlen(J));
    CHECK(!o.done && o.best == 0 && o.begins == 0 && o.seen == 5);
    LrcOut e;
    e.want("x", "y", 0);
    e.feed((const uint8_t*)"[]", 2);
    CHECK(e.seen == 0 && !e.best);
  }
  // Bozuk veri: rasgele baytlar taşırmaz
  for (int k = 0; k < 300; k++) {
    LrcOut o;
    o.want("g", "b", 1);
    std::string s = J;
    for (int m = 0; m < 30; m++) s[esp_random() % s.size()] = (char)esp_random();
    o.feed((const uint8_t*)s.data(), s.size());
  }
  CHECK(lrUrl("Barış & Manço") == "Bar%C4%B1%C5%9F+%26+Man%C3%A7o");
}

int main() {
  setupState();
  testCalib();
  testChess();
  testChessEngine();
  testCalc();
  testText();
  testSudoku();
  testLua();
  testKernel();
  testMigrate();
  testLog();
  testOtaRoots();
  testCmd();
  testNet();
  testGesture();
  testDesk();
  testChessUi();
  testAuth();
  testGizli();
  testMem();
  testDraw();
  testSoru();
  testStore();
  testShot();
  testSmac();
  testMarket();
  testCards();
  testKilic();
  testSession();
  testClock();
  testSentry();
  testRadar();
  testInterface();
  testFetch();
  testPrep();
  testSatoshi();
  testLyricSearch();
  testElab();  // en sonda: esp_random dizisini kaydırır
  group("kalıcı ayarlar");
  CHECK(Preferences::misuse() == 0);  // her kullanım begin()/end() içinde
  printf("\n%d denetim geçti, %d hata\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
