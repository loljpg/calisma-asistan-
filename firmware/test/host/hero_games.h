#pragma once
// Oyunların kahramanla birlikte ayrıntılı denetimi (hero_host.cpp içinden).
//  1) ikiz: aynı oyun, aynı tohum, aynı dokunuşlar iki süreçte oynanır; birinde kahraman yok. Her adımdan
//     sonra ekranlar ve kayıtlar (NVS) karşılaştırılır: fark yalnızca kahramanın boş yerdeki pikselleri
//     olabilir. Yani kahraman oyunun durumunu, rastgele sırasını, süresini ve dokunuşları etkilemez.
//  2) bayat ekran: adımlardan sonra ekran baştan çizdirilir; görünenle aynı çıkmalı (iz, eskimiş yazı yok).
//  3) bellek: oyunlar yüzlerce kez açılıp kapatılır, satrancın sahnesi her anında yarıda kesilir.
#include <malloc.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#if defined(__SANITIZE_ADDRESS__)
extern "C" size_t __sanitizer_get_current_allocated_bytes();
static size_t heapUsed() { return __sanitizer_get_current_allocated_bytes(); }
#else
static size_t heapUsed() { return mallinfo2().uordblks; }
#endif

struct TwinSlot {
  uint16_t scr[320 * 240];
  uint32_t nvs;       // kahramanınki dışındaki kayıtlar
  uint32_t extra;     // oyuna özel durum özeti
  char tag[64];
  bool done, stale;
  int staleAt;
  uint16_t staleGot, staleWant;
  char mood;
  int cheer[10];
  int seen;
};
static TwinSlot* twin = nullptr;  // [0] kahramanlı, [1] kahramansız (paylaşılan bellek)
static int twinMe = -1, twinIn = -1, twinOut = -1, twinStep = 0;
static uint32_t (*twinExtra)() = nullptr;
static bool twinStaleOn = true;
static int tkX0 = 0, tkY0 = 0, tkX1 = 0, tkY1 = 0;  // saniyede bir yenilenen sayaç: bayat ekran denetimine girmez
static uint32_t fnv(const void* p, size_t n, uint32_t h = 2166136261u) {
  const uint8_t* b = (const uint8_t*)p;
  for (size_t i = 0; i < n; i++) h = (h ^ b[i]) * 16777619u;
  return h;
}
static uint32_t nvsHash() {
  uint32_t h = 2166136261u;
  for (auto& k : Preferences::all())
    if (k.first.compare(0, 5, "kedi/")) h = fnv(k.first.data(), k.first.size(), h), h = fnv(k.second.data(), k.second.size(), h);
  return h;
}
// Çatallanan süreçler aynı dosya konumunu paylaşır: varlık paketi kendi süreci için yeniden açılır
static void packReopen() {
  static std::vector<File> keep;
  keep.push_back(packF);
  packF = File();
  packOpen();
}
// Ekranı baştan çizdirip görünenle karşılaştırır (ayrı bir süreçte: oyun etkilenmez)
static void staleCheck(TwinSlot& s) {
  s.stale = false;
  if (!twinStaleOn || shScreen != SH_APP || ov.kind) return;  // pencere açıkken saat durur
  if (curApp == &APP_SMAC && (smH[0].moving || smH[1].moving || smH[2].moving)) return;  // kayan pota çeyrek pikselde bir boyanır
  pid_t p = fork();
  if (!p) {
    packReopen();
    Buf was(tft.buf(), tft.buf() + 320 * 240);
    for (int i = 0; i < 320 * 240; i++) tft.buf()[i] = 0xF81F;  // boyanmayan yer kalırsa belli olsun
    shellRedraw(true);
    int bad = -1;
    for (int i = 0; i < 320 * 240 && bad < 0; i++)
      if (was[i] != tft.buf()[i] && !(i % 320 >= tkX0 && i % 320 < tkX1 && i / 320 >= tkY0 && i / 320 < tkY1)) bad = i;
    if (bad >= 0) {
      s.staleAt = bad, s.staleGot = was[bad], s.staleWant = tft.buf()[bad], s.stale = true;
      if (getenv("AYR")) {
        shot("bayat-olmasi-gereken");
        memcpy(tft.buf(), was.data(), was.size() * 2);
        shot("bayat-gorunen");
      }
    }
    _exit(0);
  }
  int st;
  waitpid(p, &st, 0);
  if (!WIFEXITED(st) || WEXITSTATUS(st)) s.stale = true, s.staleAt = -1;
}
static void twinSync(const char* tag) {
  TwinSlot& s = twin[twinMe];
  memcpy(s.scr, tft.buf(), sizeof s.scr);
  s.nvs = nvsHash();
  s.extra = twinExtra ? twinExtra() : 0;
  snprintf(s.tag, sizeof s.tag, "%s", tag);
  s.mood = hgMood == 255 ? -1 : hgMood;
  if (hWhere == HW_GAME && !H.hidden) s.seen++;
  if (twinMe == 1 && twinStep % 2 == 0) staleCheck(s);
  else s.stale = false;
  twinStep++;
  char c = 1;
  if (write(twinOut, &c, 1) != 1 || read(twinIn, &c, 1) != 1) _exit(3);
}
// Kahramanın çizebileceği yer: başlık çubuğu ya da oyunun ayırdığı köşe
struct TwinZone {
  int x0, y0, x1, y1;
  uint16_t bg;
};
static bool twinRun(const char* name, void (*fn)(), TwinZone z, int& steps, int& seen) {
  if (!twin) twin = (TwinSlot*)mmap(nullptr, 2 * sizeof(TwinSlot), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
  memset(twin, 0, 2 * sizeof(TwinSlot));
  int up[2][2], dn[2][2];
  pid_t pid[2];
  fflush(stdout);
  for (int k = 0; k < 2; k++) {
    if (pipe(up[k]) || pipe(dn[k])) return false;
    pid[k] = fork();
    if (!pid[k]) {
      twinMe = k, twinOut = up[k][1], twinIn = dn[k][0], twinStep = 0;
      close(up[k][0]), close(dn[k][1]);
      packReopen();
      if (k == 1) sprOk = false;  // ara bellek yoksa kahraman hiç çizilmez, adım atmaz
      fn();
      twin[k].done = true;
      char c = 2;
      if (write(twinOut, &c, 1) != 1) _exit(4);
      _exit(0);
    }
    close(up[k][1]), close(dn[k][0]);
  }
  bool ok = true;
  steps = 0;
  for (;;) {
    char c[2] = {0, 0};
    for (int k = 0; k < 2; k++)
      if (read(up[k][0], &c[k], 1) != 1) c[k] = 9;
    if (c[0] != c[1] || c[0] == 9) {
      printf("    %s: süreçlerden biri yarıda kaldı (%d/%d) son adım %d '%s'\n", name, c[0], c[1], steps, twin[0].tag);
      ok = false;
      break;
    }
    if (c[0] == 2) break;
    const TwinSlot &a = twin[0], &b = twin[1];
    int bad = -1;
    for (int i = 0; i < 320 * 240 && bad < 0; i++) {
      if (a.scr[i] == b.scr[i]) continue;
      int x = i % 320, y = i / 320;
      if (x >= z.x0 && x < z.x1 && y >= z.y0 && y < z.y1 && b.scr[i] == z.bg) continue;  // boş yerdeki kahraman
      bad = i;
    }
    if (bad >= 0 || a.nvs != b.nvs || a.extra != b.extra) {
      printf("    %s adım %d '%s': fark (%d,%d) %04x/%04x kayıt %d durum %d\n", name, steps, a.tag, bad % 320, bad / 320, bad < 0 ? 0 : a.scr[bad], bad < 0 ? 0 : b.scr[bad],
             a.nvs == b.nvs, a.extra == b.extra);
      for (int k = 0; k < 2; k++) memcpy(tft.buf(), twin[k].scr, sizeof twin[k].scr), shot(k ? "fark-kahramansiz" : "fark-kahramanli");
      ok = false;
      break;
    }
    if (b.stale) {
      printf("    %s adım %d '%s': ekran bayat (%d,%d) görünen %04x, olması gereken %04x\n", name, steps, b.tag, b.staleAt % 320, b.staleAt / 320, b.staleGot, b.staleWant);
      ok = false;
      if (!getenv("DEVAM")) break;
    }
    steps++;
    c[0] = 1;
    for (int k = 0; k < 2; k++)
      if (write(dn[k][1], c, 1) != 1) ok = false;
  }
  for (int k = 0; k < 2; k++) {
    close(up[k][0]), close(dn[k][1]);
    int st;
    if (!ok) kill(pid[k], SIGKILL);  // kendi çocuğumuz
    waitpid(pid[k], &st, 0);
  }
  seen = twin[0].seen;
  return ok;
}

// --- Oynayan el ---
static uint32_t mkS = 1;
static uint32_t mk(uint32_t n) {
  mkS ^= mkS << 13, mkS ^= mkS >> 17, mkS ^= mkS << 5;
  return n ? (mkS >> 4) % n : 0;
}
static const App* mkApp = nullptr;
static int mkSteps = 160;
// Rastgele dokunur, sürükler, basılı tutar, bekler; açılan pencereleri yanıtlar. Oyundan çıkarsa geri girer.
static void monkey(void (*smart)()) {
  char tag[64];
  for (int i = 0; i < mkSteps; i++) {
    if (shScreen != SH_APP || curApp != mkApp) {
      ov = Overlay();
      homeShow();
      appOpen(mkApp);
      twinSync("yeniden açıldı");
    }
    lastInteract = millis();
    int k = mk(100);
    if (ov.kind) {
      int x = ov.x + 6 + mk(ov.w - 12), y = ov.y + 20 + mk(ov.h - 24);
      snprintf(tag, sizeof tag, "pencere %d,%d", x, y);
      tap(x, y);
    } else if (smart && k < 60) {
      snprintf(tag, sizeof tag, "hamle");
      smart();
    } else if (k < 82) {
      int x = mk(320), y = mk(12) ? 30 + mk(210) : mk(30);
      if (y < 30 && x < 40) x = 60;  // geri tuşu ayrıca
      snprintf(tag, sizeof tag, "dokun %d,%d", x, y);
      tap(x, y);
    } else if (k < 92) {
      int x = 40 + mk(240), y = 50 + mk(160), d = mk(4);
      snprintf(tag, sizeof tag, "kaydır %d,%d yön %d", x, y, d);
      drag(x, y, x + (d == 0 ? 70 : d == 1 ? -70 : 0), y + (d == 2 ? 60 : d == 3 ? -60 : 0));
    } else if (k < 94) {
      int x = 40 + mk(240), y = 50 + mk(160);
      snprintf(tag, sizeof tag, "basılı tut %d,%d", x, y);
      hold(x, y);
    } else if (k < 95) {
      snprintf(tag, sizeof tag, "geri");
      tap(12, 14);
    } else if (k < 97) {
      snprintf(tag, sizeof tag, "bildirim");
      uiToast("Deneme bildirimi");
    } else {
      snprintf(tag, sizeof tag, "bekle");
      run(1000 + mk(4000));
    }
    run(66 + mk(500));
    if (mkApp == &APP_CHESS && chMvs.empty()) run(8000);  // kahramanlıda önce taşlar devrilir
    if (shScreen == SH_APP && curApp == mkApp && !toastUntil) twinSync(tag);
  }
}

// --- Oyunlara özel eller ---
static void smart2048() {
  static const int D[4][2] = {{-70, 0}, {0, 60}, {70, 0}, {0, -60}};
  int d = mk(10) < 5 ? 0 : mk(10) < 8 ? 1 : mk(4);
  drag(160 - D[d][0] / 2, 130 - D[d][1] / 2, 160 + D[d][0] / 2, 130 + D[d][1] / 2);
}
static void smartSnake() {  // yeme doğru döner
  if (snOver) return tap(160, 154);
  int h = snBody.back(), dx = snFood % SN_W - h % SN_W, dy = snFood / SN_W - h / SN_W;
  int d = abs(dx) > abs(dy) ? (dx > 0 ? 1 : 3) : (dy > 0 ? 2 : 0);
  if ((d + 2) % 4 == snDir) d = (d + 1) % 4;
  drag(160, 130, 160 + (d == 1 ? 40 : d == 3 ? -40 : 0), 130 + (d == 2 ? 40 : d == 0 ? -40 : 0));
}
static void smartSmac() {
  if (smSt == SM_OVER) return tap(160, 156);
  run(400);
  int a = 20 + mk(60), p = 60 + mk(40);
  float dir = smH[smNext].x > smH[smCur].x ? -1 : 1;
  drag(160, 100, 160 + (int)(dir * p * cosf(a * 0.01745f) * 0.5f), 100 + (int)(p * sinf(a * 0.01745f)));
  run(900);
}
static void smartMines() {
  for (int t = 0; t < 40; t++) {
    int i = mk(MN_W * MN_H);
    if ((mnCell[i] & (MN_OPEN | MN_FLAG)) || (mnStarted && (mnCell[i] & MN_MINE) && mk(30))) continue;
    tap(MN_X + (i % MN_W) * MN_C + 10, MN_Y + (i / MN_W) * MN_C + 10);
    return;
  }
}
static void smartSudoku() {
  for (int t = 0; t < 60; t++) {
    int i = mk(81);
    if (sdkCur[i]) continue;
    tap(SK_X + (i % 9) * SK_C + 10, SK_Y + (i / 9) * SK_C + 10);
    int v = mk(6) ? sdkSol[i] : 1 + mk(9);
    tap(216 + ((v - 1) % 3) * 34 + 14, HDR_H + 6 + ((v - 1) / 3) * 34 + 14);
    return;
  }
}
static void smartBlok() {
  if (bpOver) return tap(104, 164);
  for (int t = 0; t < 200; t++) {
    int k = mk(3), r = mk(BP_N), c = mk(BP_N);
    const BpPiece& p = bpPieces[k];
    if (p.used || !bpFits(p, r, c)) continue;
    drag(260, BP_SLOT_Y + k * BP_SLOT_H + 20, BP_X + c * BP_CELL + p.w * BP_CELL / 2, BP_Y + r * BP_CELL + p.h * BP_CELL + 14);
    return;
  }
}
static void smartBj() {
  int y = BJ_BAR + 18;
  if (bj.phase == BJ_BET) tap(mk(3) ? 250 : mk(2) ? 30 : 150, y);
  else if (bj.phase == BJ_PLAY) tap(bjValue(bj.p, bj.np) < 16 ? 50 : mk(8) ? 150 : 250, y);
  else if (bj.phase == BJ_DONE) tap(250, y);
}
static void smartPisti() {
  if (ps.phase != PS_PLAY) return tap(160, SCR_H - 24);
  if (ps.turn == 0 && ps.s[0].nh) tap(psHandX(mk(ps.s[0].nh)) + 20, PS_HY + 30);
}
static void smartKlon() {
  if (kl.won) return tap(hdrActX(0, true) + 14, 14);
  if (mk(3) == 0) return tap(klX(0) + 20, KL_TOP + 20);
  if (mk(3) == 0) return tap(klX(1) + 20, KL_TOP + 20);
  int c = mk(7);
  if (kl.nc[c]) tap(klX(c) + 20, klCardY(c, kl.nc[c] - 1 - mk(std::max(1, kl.nc[c] - kl.down[c]))) + 5);
}
static uint32_t chExtra() {
  uint32_t h = fnv(chP.b, 64);
  return fnv(chMvs.data(), chMvs.size() * 2, h);
}
static void smartChess() {
  if (chMode) return tap(CH_PX + 30, CH_BTN_Y + 3 * CH_BTN_GAP + 10);  // analizden oyuna döner
  if (chBow || chP.side != chHuman || chOver || chMoves.empty()) {
    if (chOver && !mk(4)) tap(CH_PX + 30, CH_BTN_Y + 3 * CH_BTN_GAP + 10);
    return;
  }
  const ChMove m = chMoves[mk(chMoves.size())];
  int x, y;
  chSqCenter(m.from, x, y);
  tap(x, y);
  chSqCenter(m.to, x, y);
  tap(x, y);
}
struct GameT {
  const App* a;
  const char* n;
  void (*smart)();
  int tx0, ty0, tx1, ty1;  // saniyelik sayacın yeri
};
static const GameT GT[] = {{&APP_2048, "2048", smart2048, 0, 0, 0, 0},          {&APP_SNAKE, "yılan", smartSnake, 0, 0, 0, 0},   {&APP_SMAC, "smaç", smartSmac, 0, 0, 0, 0},
                           {&APP_MINES, "mayın", smartMines, 120, 210, 200, 240},       {&APP_SUDOKU, "sudoku", smartSudoku, 0, 0, 0, 0}, {&APP_BLOKPATLAT, "blok", smartBlok, 0, 0, 0, 0},
                           {&APP_BJ, "21", smartBj, 0, 0, 0, 0},                {&APP_PISTI, "pişti", smartPisti, 0, 0, 0, 0},   {&APP_KLON, "klondike", smartKlon, 88, 70, 140, 92}};
static const GameT* gtNow = nullptr;

static void testTwins() {
  group("oyunlar kahramanla ve kahramansız aynı (ekran, kayıt, dokunuş)");
  setClock(2025, 12, 23, 16, 0);
  int seeds = getenv("OYUN") ? atoi(getenv("OYUN")) : 3;
  const char* only = getenv("AD");
  mkSteps = getenv("ADIM") ? atoi(getenv("ADIM")) : 120;
  for (const GameT& g : GT) {
    if (only && strcmp(only, g.n)) continue;
    int total = 0, vis = 0, steps = 0, seen = 0;
    bool ok = true;
    for (int s = 1; s <= seeds; s++) {
      gtNow = &g;
      tkX0 = g.tx0, tkY0 = g.ty0, tkX1 = g.tx1, tkY1 = g.ty1;
      mkS = s * 7919 + 13 + (getenv("TOHUM") ? atoi(getenv("TOHUM")) * 104729 : 0);
      for (int i = 0; i < s; i++) esp_random();
      ok &= twinRun(g.n,
                    [] {
                      homeShow();
                      run(200);
                      mkApp = gtNow->a;
                      appOpen(mkApp);
                      twinSync("açıldı");
                      monkey(gtNow->smart);
                    },
                    TwinZone{36, 0, 320, 29, C_BG}, steps, seen);
      total += steps, vis += seen;
    }
    CHECK(ok);
    CHECK(vis > total / 3);  // kahraman gerçekten oradaydı
    printf("    %-9s %d oyun, %d adım, kahramanın göründüğü adım %d\n", g.n, seeds, total, vis);
  }
}

static void testChessTwin() {
  group("satranç: kahramanla ve kahramansız aynı hamleler, aynı ekran");
  int total = 0, vis = 0, steps = 0, seen = 0;
  bool ok = true;
  twinExtra = chExtra;
  mkSteps = getenv("ADIM") ? atoi(getenv("ADIM")) : 90;
  for (int s = 1; s <= (getenv("OYUN") ? atoi(getenv("OYUN")) : 3); s++) {
    mkS = s * 6151 + 7 + (getenv("TOHUM") ? atoi(getenv("TOHUM")) * 104729 : 0);
    ok &= twinRun("satranç",
                  [] {
                    homeShow();
                    run(200);
                    mkApp = &APP_CHESS;
                    appOpen(mkApp);
                    chLevel = 0;
                    chNewGame();
                    chDraw(true);
                    run(500);
                    twinSync("açıldı");
                    monkey(smartChess);
                  },
                  TwinZone{CH_PX, CH_HERO_Y - 14, 320, CH_BTN_Y, C_BG}, steps, seen);
    total += steps, vis += seen;
  }
  twinExtra = nullptr;
  CHECK(ok);
  CHECK(vis > total / 3);
  printf("    %d adım, kahramanın göründüğü adım %d\n", total, vis);
}

// Satrancın devrilme sahnesi
static void chSetup(uint32_t seed, int plies) {  // rastgele bir oyun ortası
  mkS = seed * 2477 + 11;
  chAiCancel();
  chLevel = 0, chHuman = mk(2) ? 1 : -1;
  chNewGame();
  for (int i = 0; i < plies; i++) {
    chLegal(chP, chMoves);
    if (chMoves.empty()) break;
    chPlay(chM16(chMoves[mk(chMoves.size())]));
  }
  chThinkReq = false;
  chDraw(true);
}
static void chAskNew(int c) {  // "Yeni oyun" → renk
  tap(CH_PX + 30, CH_BTN_Y + 3 * CH_BTN_GAP + 10);
  CHECK(ov.kind == OV_MENU);
  tap(ov.x + 60, ov.y + 30 + c * 32 + 16);
  CHECK(!ov.kind);
}
static bool chFresh(int human) {  // yeni oyun kuruldu ve kayıtlı
  ChPos p;
  chInit(p);
  return !memcmp(p.b, chP.b, 64) && chMvs.empty() && chHuman == human && !chOver;
}
static void testChessBowl() {
  group("satranç: yeni oyunda top bütün taşları devirir");
  homeShow();
  run(200);
  appOpen(&APP_CHESS);
  awake(), run(3000);
  size_t base = 0;
  int maxMs = 0, minMs = 1 << 30, px = 0;
  for (int k = 0; k < 24; k++) {
    chSetup(k, k * 5);
    awake(), run(300);
    int pieces = 0;
    for (int i = 0; i < 64; i++) pieces += chP.b[i] != 0;
    Buf before(tft.buf(), tft.buf() + 320 * 240);
    int side = k % 2 ? -1 : 1;
    chAskNew(k % 2);
    CHECK(chBow != nullptr);
    if (!chBow) continue;
    CHECK(chBow->n == pieces);
    CHECK(chFresh(side) && chThinkReq);  // yeni oyun daha sahne başlarken hazır; motor bekliyor
    bool thrown = false, allDown = false, outside = true;
    int ms = 0;
    for (; chBow && ms < 12000; ms += 11) {
      awake(), run(11, 11);
      if (!chBow) break;
      thrown |= chBow->ball;
      if (chBow->ph == CB_BLOW && !allDown) {
        allDown = true;
        for (int i = 0; i < chBow->n; i++) allDown &= chBow->p[i].st == 1;
        CHECK(allDown);
      }
      CHECK(!chAiBusy);
      for (int y = 0; y < 240; y++)  // tahtanın dışına (kenar boşluğu, değer çubuğu) taşmaz
        for (int x : {0, 1, CH_X + CHB_N, CH_X + CHB_N + 1}) outside &= tft.buf()[y * 320 + x] == C_BG;
      for (int x = 0; x < CH_X + CHB_N; x++)
        for (int y : {0, 3, CH_Y + CHB_N, 239}) outside &= tft.buf()[y * 320 + x] == C_BG;
    }
    CHECK(thrown && allDown && outside);
    CHECK(!chBow && chFresh(side));
    maxMs = std::max(maxMs, ms), minMs = std::min(minMs, ms);
    // sahnenin sonunda ekran, baştan çizilenin aynısı
    chAiCancel();
    chThinkReq = false;
    heroShow(HW_NONE);
    Buf end(tft.buf(), tft.buf() + 320 * 240);
    chDraw(true);
    int diff = 0;
    for (int y = 0; y < 240; y++)
      for (int x = 0; x < CH_X + CHB_N; x++) diff += end[y * 320 + x] != tft.buf()[y * 320 + x];
    CHECK(diff == 0);
    chOpen();
    chThinkReq = false;
    chDraw(true);
    awake(), run(1500);
  }
  printf("    24 oyun, sahne %d-%d ms\n", minMs, maxMs);
  CHECK(maxMs < 7000);
  chAiCancel();
  homeShow();
  run(200);
  base = heapUsed();
  appOpen(&APP_CHESS);
  awake(), run(2500);
  // her anında: dokununca atla, geri çık, yine "Yeni oyun", pencere aç, bildirim gelsin
  for (int k = 0; k < 60; k++) {
    chSetup(100 + k, 6 + k % 40);
    awake(), run(100);
    chAskNew(0);
    awake(), run(80 * k, 11);
    int w = k % 5;
    if (w == 0) {  // tahtaya dokun
      bool was = chBow != nullptr;
      tap(100, 100);
      CHECK(!chBow && chFresh(1) && chSel == -1);
      (void)was;
    } else if (w == 1) {  // geri
      tap(CH_PX + 4, 14);
      CHECK(shScreen != SH_APP && !chBow);
      CHECK(hWhere != HW_GAME);
      homeShow();
      appOpen(&APP_CHESS);
      CHECK(chFresh(1));
    } else if (w == 2) {  // sahne sürerken yine "Yeni oyun"
      tap(CH_PX + 30, CH_BTN_Y + 3 * CH_BTN_GAP + 10);
      if (ov.kind) ovTap(2, 2);
      CHECK(!chBow || !ov.kind);
      awake(), run(300);
    } else if (w == 3) {  // araya pencere girer, sahne bekler, sonra sürer
      alertBox("Deneme", "Pencere");
      awake(), run(2000);
      CHECK(ov.kind);
      ov = Overlay();
      shellRedraw(true);
    } else {
      uiToast("Bildirim");
      awake(), run(1000);
    }
    awake(), run(8000);
    CHECK(!chBow && chFresh(1));
    chAiCancel();
  }
  // bellek yetmezse sahne atlanır, oyun yine başlar
  chSetup(7, 20);
  uint32_t hf = g_heapFree;
  g_heapFree = 24 * 1024;
  chAskNew(0);
  CHECK(!chBow && chFresh(1));
  g_heapFree = hf;
  // varlık paketi yoksa pullarla
  chSetup(8, 20);
  awake(), run(300);
  bool po = packOk;
  packOk = false;
  CHECK(chBowlStart());
  chNewGame();
  for (int i = 0; i < 300 && chBow; i++) awake(), run(33);
  CHECK(!chBow);
  packOk = po;
  // sızıntı yok
  for (int k = 0; k < 40; k++) {
    chSetup(200 + k, 10);
    chAskNew(0);
    awake(), run(k * 130, 33);
    tap(100, 100);
    chAiCancel();
  }
  chThinkReq = false;
  homeShow();
  run(200);
  size_t now = heapUsed();
  printf("    bellek: başta %zu, 104 sahneden sonra %zu bayt\n", base, now);
  CHECK(now < base + 4096);
}

// Her oyunda gerçek olaylar: kazanma, kaybetme, rekor → kahramanın tepkisi
static uint8_t moodAfter(void (*fn)()) {
  hgMood = 255, hgMoodT = 0;
  fn();
  return hgMood;
}
static void gameOpen(const App* a) {
  homeShow();
  awake(), run(100);
  appOpen(a);
  awake(), run(2500);
  CHECK(hWhere == HW_GAME && !H.hidden);
}
static void testMoods() {
  group("oyunlardaki olaylara tepkiler");
  gameOpen(&APP_2048);
  CHECK(moodAfter([] { memset(g2b, 0, 16), g2b[0] = g2b[1] = 7, g2Over = false, drag(200, 130, 120, 130); }) == HC_GREAT);
  CHECK(moodAfter([] { memset(g2b, 0, 16), g2b[0] = g2b[1] = 10, g2Won = false, drag(200, 130, 120, 130); }) == HC_WIN);
  CHECK(moodAfter([] {
          for (int i = 0; i < 16; i++) g2b[i] = 1 + ((i / 4 + i) & 1) + (i / 4) * 2;
          g2b[0] = 0, g2b[1] = 9, g2b[2] = 3, g2b[3] = 8;
          drag(200, 130, 120, 130);
        }) == (g2Over ? HC_LOSE : hgMood));
  CHECK(moodAfter([] { tap(290, HDR_H + 78), tap(ov.x + 200, ov.y + ov.h - 30); }) == HC_START && !g2Over);
  gameOpen(&APP_MINES);
  CHECK(moodAfter([] {
          mnNew(), mnDraw(false);
          mnPlace(0);
          for (int i = 0; i < MN_W * MN_H; i++)
            if (mnCell[i] & MN_MINE) {
              tap(MN_X + (i % MN_W) * MN_C + 10, MN_Y + (i / MN_W) * MN_C + 10);
              return;
            }
        }) == HC_LOSE);
  CHECK(moodAfter([] { tap(100, 100); }) == HC_START);
  CHECK(moodAfter([] {
          mnPlace(0);
          for (int i = 0; i < MN_W * MN_H && !mnOver; i++)
            if (!(mnCell[i] & (MN_MINE | MN_OPEN))) tap(MN_X + (i % MN_W) * MN_C + 10, MN_Y + (i / MN_W) * MN_C + 10);
        }) == HC_WIN && mnWon);
  gameOpen(&APP_SUDOKU);
  CHECK(moodAfter([] {
          memcpy(sdkCur, sdkSol, 81);
          int i = 0;
          while (sdkGiven[i]) i++;
          sdkCur[i] = 0, sdkWon = false;
          sdkDraw(true);
          tap(SK_X + (i % 9) * SK_C + 10, SK_Y + (i / 9) * SK_C + 10);
          int v = sdkSol[i];
          tap(216 + ((v - 1) % 3) * 34 + 14, HDR_H + 6 + ((v - 1) / 3) * 34 + 14);
        }) == HC_WIN && sdkWon);
  gameOpen(&APP_SNAKE);
  CHECK(moodAfter([] {
          snNew(), snDraw(true);
          snFood = snBody.back() + 2;
          drag(100, 130, 150, 130);
          run(700);
        }) <= HC_GREAT && snScore == 1);
  CHECK(moodAfter([] { snBest = 99, run(9000); }) == 255 || snOver);
  CHECK(snOver);
  CHECK(moodAfter([] { tap(160, 154); }) == HC_START && !snOver);
  gameOpen(&APP_KLON);
  CHECK(moodAfter([] {
          klDeal();
          memset(kl.nc, 0, sizeof kl.nc), memset(kl.down, 0, sizeof kl.down), kl.ns = kl.nw = 0;
          for (int s = 0; s < 4; s++) kl.found[s] = 13;
          kl.found[2] = 12, kl.col[3][0] = 2 * 13 + 12, kl.nc[3] = 1;
          klDraw(true);
          tap(klX(3) + 20, KL_TAB + 20);
        }) == HC_WIN && kl.won);
  gameOpen(&APP_BJ);
  int w = 0, l = 0;
  for (int i = 0; i < 60; i++) {
    hgMood = 255;
    while (bj.phase != BJ_BET) smartBj(), run(500);
    hgMood = 255;
    tap(250, BJ_BAR + 18);
    for (int k = 0; k < 40 && bj.phase != BJ_DONE; k++) smartBj(), hgMood = 255, run(200, 33);
    if (bj.phase != BJ_DONE) continue;
    if (bj.result > 0) w++;
    if (bj.result < 0) l++;
  }
  CHECK(w && l);
  // oyundan çıkınca kahraman ana ekrandaki yerinde
  homeShow();
  run(500);
  CHECK(hWhere == HW_HOME && !H.hidden && H.y == ST_FLOOR && H.hold != HI_WHEEL);
}

// Uzun süre dokunulmazsa uyuklar; dokununca uyanır. Yer daralınca çekilir, hiç kalmazsa saklanır.
static void testGameIdle() {
  group("oyunda uzun bekleme, yer daralması");
  gameOpen(&APP_SNAKE);
  std::set<int> idles;
  for (int i = 0; i < 400; i++) awake(), run(330), idles.insert(hgIdle);
  CHECK(idles.size() >= 6);
  run(100000);
  CHECK(hgIdle == GI_DOZE);
  tap(160, 100);
  run(400);
  CHECK(hgIdle != GI_DOZE);
  snScore = 88888, snBest = 88888;  // skor uzar
  snDrawScore();
  awake(), run(3000);
  CHECK(H.hidden || (H.x - 11 >= hgX0 - 1 && H.x + 11 <= hgX1 + 1));
  gameOpen(&APP_2048);
  float x0 = H.x;
  fillBg(100, 0, 170, 29);
  text("çok uzun bir başlık yazısı", 100, 15, F_MD, C_TEXT, C_BG, ML_DATUM);
  awake(), run(4000);
  CHECK(H.hidden || (H.x - 11 >= hgX0 - 1 && H.x + 11 <= hgX1 + 1));
  (void)x0;
  homeShow();
}

static void testLeaks() {
  group("oyunlar yüzlerce kez açılıp kapanır: bellek artmaz");
  setClock(2025, 12, 23, 17, 0);
  size_t base = 0;
  for (int r = 0; r < 30; r++) {
    for (const GameT& g : GT) {
      homeShow();
      awake(), run(66);
      appOpen(g.a);
      awake(), run(900);
      mkS = r * 31 + 5;
      for (int k = 0; k < 4 && shScreen == SH_APP && !ov.kind; k++) g.smart(), run(66);
      ov = Overlay();
    }
    homeShow();
    awake(), run(200);
    if (r == 4) base = heapUsed();
  }
  size_t now = heapUsed();
  printf("    %d açılış: %zu → %zu bayt\n", 30 * (int)(sizeof GT / sizeof GT[0]), base, now);
  CHECK(now < base + 8192);
}

static void testKilicStage() {
  group("Gölge Kılıcı: yalnız duran ekranlarda");
  homeShow();
  run(200);
  appOpen(&APP_KILIC);
  CHECK(KC != nullptr);
  if (!KC) return;
  awake(), run(2000);
  CHECK(H.hidden);
  klPlay(true);  // ekranla oyna
  bool never = true;
  for (int i = 0; i < 200; i++) {
    run(33);
    if (KC->ov != KO_OVER && KC->ov != KO_PAUSE) never &= H.hidden;
  }
  CHECK(never);
  KC->g.phase = KP_PLAY;
  klPause(KO_PAUSE);
  run(3000);
  CHECK(!H.hidden && H.y == 116);
  shot("h-kilic-durak");
  klResume();
  run(100);
  CHECK(H.hidden);
  KC->g.score = 4321, KC->g.newBest = true;
  KC->g.phase = KP_OVER;
  run(100);
  heroCheer(HC_WIN);
  run(2500);
  CHECK(KC->ov == KO_OVER && !H.hidden);
  shot("h-kilic-bitti");
  run(3000);
  homeShow();
  run(200);
  CHECK(!KC && hWhere == HW_HOME);
}
