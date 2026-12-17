// Futbol oturumunun akışı bilgisayarda: menü, telefon bağlanması, maç, olaylar, duraklatma, maç sonu.
// Ekranları PPM olarak yazar (argv[1] klasörü). g++ -O2 -std=gnu++17 -DHOST -I../../src/apps/games/futbol app.cpp
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>
#include "fb_app.h"

static int fails = 0, checks = 0;
#define CHECK(c)                                                    \
  do {                                                              \
    checks++;                                                       \
    if (!(c)) fails++, printf("HATA %s:%d  %s\n", __FILE__, __LINE__, #c); \
  } while (0)

static uint16_t fb[FB_SW * FB_SH];
static const char* outDir = nullptr;
static void shot(const char* name, uint32_t now) {
  fbAppPrep(now);
  for (int y = 0; y < FB_SH; y += 16) fbAppBand(y, std::min(16, FB_SH - y), fb + y * FB_SW);
  if (!outDir) return;
  char path[256];
  snprintf(path, sizeof path, "%s/%s.ppm", outDir, name);
  FILE* f = fopen(path, "wb");
  fprintf(f, "P6 %d %d 255\n", FB_SW, FB_SH);
  for (int i = 0; i < FB_SW * FB_SH; i++) {
    uint16_t c = fb[i];
    uint8_t rgb[3] = {(uint8_t)((c >> 11) << 3), (uint8_t)(((c >> 5) & 63) << 2), (uint8_t)((c & 31) << 3)};
    fwrite(rgb, 1, 3, f);
  }
  fclose(f);
}
static void pkt(std::vector<uint8_t> b, uint32_t ip, uint16_t port, uint32_t now) { fbOnPacket(b.data(), b.size(), ip, port, now); }
static uint16_t seqs[2];
static void input(int c, int jx, int jy, uint8_t held, uint32_t now) {
  uint16_t s = ++seqs[c];
  pkt({'F', 'B', FB_VER, 'I', (uint8_t)s, (uint8_t)(s >> 8), (uint8_t)(int8_t)jx, (uint8_t)(int8_t)jy, held}, 100 + c, 5000 + c, now);
}


// Kalıcı kayıt yerine bellek (NVS gibi)
static std::map<std::string, std::vector<uint8_t>> store;
static bool storeSave(const char* k, const void* d, size_t n) {
  store[k] = std::vector<uint8_t>((const uint8_t*)d, (const uint8_t*)d + n);
  return true;
}
static size_t storeLoad(const char* k, void* d, size_t n) {
  auto it = store.find(k);
  if (it == store.end()) return 0;
  size_t m = std::min(n, it->second.size());
  memcpy(d, it->second.data(), m);
  return m;
}
static void rel(int c, uint8_t btn, uint32_t& now, int jx = 0, int jy = 0) {  // telefon tuşuna bas-bırak
  input(c, jx, jy, btn, now);
  fbAppFrame(now += 16);
  input(c, jx, jy, 0, now);
  fbAppFrame(now += 16);
}
// Motoru bir süre adımla (ekran yok); olay türlerini say
static int stepCount(int frames, uint8_t kind, int* who = nullptr) {
  int n = 0;
  for (int f = 0; f < frames; f++) {
    fbStep();
    for (int i = 0; i < FM->evN; i++)
      if (FM->ev[i].kind == kind) {
        n++;
        if (who) *who = FM->ev[i].who;
      }
    FM->evN = 0;
  }
  return n;
}
static int findOn(int team, int pos) {
  for (int k = 1; k < FB_NP; k++)
    if (FM->pl[team * FB_NP + k].on && FM->pl[team * FB_NP + k].pos == pos) return team * FB_NP + k;
  return -1;
}

// --- 1) Menü seçenekleri ve kayıt ---
static void testMenuAndSettings(uint32_t& now) {
  store.clear();
  FA = FbApp();
  fbAppInit();
  CHECK(FA.size == 1 && FA.zoom == FBZ_NEAR);  // varsayılan 7'ye 7, yakın kamera
  fbAppTap(200, FBM_CHIP_Y + 10, now);
  CHECK(FA.size == 0);  // 7 → 5
  fbAppTap(200, FBM_CHIP_Y + 10, now);
  CHECK(FA.size == 2);  // 5 → 11
  fbAppTap(270, FBM_CHIP_Y + 10, now);
  CHECK(FA.zoom == FBZ_MID);
  fbAppTap(140, FBM_CARD_Y + 40, now);
  int t0 = FA.team[0];
  fbAppTap(130, FBM_BTN_Y + 10, now);  // maça başla: ayarlar kaydedilir
  CHECK(FA.screen == FA_MATCH && FM->nOn == 11 && FB_L == 105 && store.count("set"));
  CHECK(fbCam.zoom == fbZoomFor(11, FBZ_MID));
  FA = FbApp();
  fbAppInit();  // yeniden açılış: ayarlar geri gelir
  CHECK(FA.size == 2 && FA.zoom == FBZ_MID && FA.team[0] == t0);
  // Ton: Doğal → Canlı; renkler yeniden kurulur ve saklanır
  CHECK(FA.tone == 0);
  uint16_t acc0 = FBC_GOOD, grass0 = fbGrass[0][31];
  fbAppTap(150, FBM_CHIP2_Y + 10, now);
  CHECK(FA.screen == FA_MENU && FA.tone == 1 && FBC_GOOD != acc0 && fbGrass[0][31] != grass0);
  fbAppTap(130, FBM_BTN_Y + 10, now);
  FA = FbApp();
  fbAppInit();
  CHECK(FA.tone == 1 && fbGrass[0][31] != grass0);
  // tondan önceki (bir bayt kısa) kayıt da okunur
  store["set"].pop_back();
  FA = FbApp();
  fbAppInit();
  CHECK(FA.size == 2 && FA.tone == 0 && fbGrass[0][31] == grass0);
  // bozuk kayıt yok sayılır
  store["set"][0] = 99;  // tanınmayan sürüm
  FA = FbApp();
  fbAppInit();
  CHECK(FA.team[0] == 0 && FA.team[1] == 1);
  store.erase("set");
}

// --- 2) Kadro kurma (maç öncesi) ---
static void testSquad(uint32_t& now) {
  FA = FbApp();
  fbAppInit();
  FA.size = 2;  // 11'e 11
  fbAppTap(240, FBM_CHIP2_Y + 10, now);
  CHECK(FA.screen == FA_SQUAD && FA.sqSide == 0 && FA.sqBack == FA_MENU);
  fbAppFrame(now += 16);
  shot("kadro", now);
  FbLineup before = fbLineupFor(FA.team[0], 11);
  int h0 = fbSqRowH(0), h1 = fbSqRowH(1);
  fbAppTap(50, FBQ_LIST_Y + 9 * h0 + 3, now);   // sahadaki 10. oyuncu
  CHECK(FA.selCol == 0 && FA.selRow == 9);
  fbAppTap(250, FBQ_LIST_Y + 3 * h1 + 3, now);  // 4. yedek
  CHECK(FA.selCol < 0);
  FbLineup& after = fbLineupFor(FA.team[0], 11);
  CHECK(after.ord[9] == before.ord[11 + 3] && after.ord[11 + 3] == before.ord[9]);
  CHECK(store.count("l0_2"));
  // diziliş değişir ve kaydedilir
  int f0 = after.form;
  fbAppTap(40, 34, now);
  CHECK(after.form != f0 && FB_FORM_N[after.form] == 11);
  shot("kadro2", now);
  // deplasman takımına geç
  fbAppTap(270, 10, now);
  CHECK(FA.sqSide == 1);
  fbAppTap(270, 10, now);
  // maç bu kadroyla başlar
  fbAppTap(270, 34, now);  // Tamam
  CHECK(FA.screen == FA_MENU);
  fbAppTap(200, FBM_BTN_Y + 10, now);
  CHECK(FA.screen == FA_MATCH && FM->formation[0] == after.form && FM->pl[9].sq == after.ord[9]);
  // varsayılana dön
  FA.screen = FA_MENU;
  fbAppTap(240, FBM_CHIP2_Y + 10, now);
  fbAppTap(170, 34, now);
  FbLineup def;
  fbDefaultLineup(def, FA.team[0], 11);
  CHECK(!memcmp(&fbLineupFor(FA.team[0], 11), &def, sizeof def));
  // 7'ye 7 ve 5'e 5 varsayılan kadroları: tam bir kaleci, mevkiler dizilişe uygun, 18 kişi tekrar yok
  for (int t = 0; t < FB_TEAM_N; t++)
    for (int n : {5, 7, 11}) {
      FbLineup lu;
      fbDefaultLineup(lu, t, n);
      CHECK(fbLineupValid(lu, n));
      CHECK(fbSquadPlayer(t, lu.ord[0], 0).pos == FP_GK);
      int match = 0;
      for (int s = 1; s < n; s++) match += fbSquadPlayer(t, lu.ord[s], 0).pos == fbFormRole(lu.form, s);
      if (match < n - 2) printf("  %s %d: %d/%d yerinde\n", FB_TEAMS[t].name, n, match, n - 1), fails++;
    }
  // telefonla kadro: kol aşağı, PAS seç, sağ, PAS değiştir, duraklat = tamam
  FA.screen = FA_MENU;
  pkt({'F', 'B', FB_VER, 'H', 1, 0}, 100, 5000, now);
  fbAppFrame(now += 16);
  rel(0, FB_B_SWITCH, now);
  CHECK(FA.screen == FA_SQUAD);
  input(0, 0, 90, 0, now), fbAppFrame(now += 16), input(0, 0, 0, 0, now), fbAppFrame(now += 16);
  CHECK(FA.curRow == 1);
  rel(0, FB_B_PASS, now);
  CHECK(FA.selRow == 1 && FA.selCol == 0);
  input(0, 90, 0, 0, now), fbAppFrame(now += 16), input(0, 0, 0, 0, now), fbAppFrame(now += 16);
  CHECK(FA.curCol == 1);
  uint8_t a = fbLineupFor(FA.team[0], 11).ord[1], b = fbLineupFor(FA.team[0], 11).ord[12];
  rel(0, FB_B_PASS, now);
  CHECK(fbLineupFor(FA.team[0], 11).ord[1] == b && fbLineupFor(FA.team[0], 11).ord[12] == a);
  input(0, 0, 0, FB_B_PAUSE, now), fbAppFrame(now += 16), input(0, 0, 0, 0, now), fbAppFrame(now += 16);
  CHECK(FA.screen == FA_MENU);
  fbLineupReset(FA.team[0], 11);
  fbAppFrame(now += 5000);  // telefon düşer
}

// --- 3) Maçta oyuncu değişikliği ---
static void testSubs(uint32_t& now) {
  FA = FbApp();
  fbAppInit();
  FA.size = 2;
  fbStartMatch(11);
  fbAppTap(160, 120, now);
  CHECK(FA.screen == FA_PAUSE);
  fbAppTap(FBS_PX + 8 + 1 * ((FBS_PW - 16 - 18) / 4 + 6) + 10, FBS_PY + FBS_PH - 20, now);  // "Değişiklik"
  CHECK(FA.screen == FA_SQUAD && FA.sqBack == FA_PAUSE);
  FM->pl[5].fatigue = 0.6f;
  fbAppFrame(now += 16);
  shot("degisiklik", now);
  int h0 = fbSqRowH(0), h1 = fbSqRowH(1);
  uint8_t outSq = FM->pl[5].sq, inSq = FM->lu[0].ord[11 + 2];
  fbAppTap(50, FBQ_LIST_Y + 5 * h0 + 3, now), fbAppTap(250, FBQ_LIST_Y + 2 * h1 + 3, now);
  CHECK(FM->subs[0] == 1 && FM->pl[5].sq == inSq && FM->pl[5].fatigue == 0 && (FM->outMask[0] >> outSq & 1));
  // çıkan oyuncu geri giremez (artık yedeklerde 3. sırada)
  fbAppTap(50, FBQ_LIST_Y + 6 * h0 + 3, now), fbAppTap(250, FBQ_LIST_Y + 2 * h1 + 3, now);
  CHECK(FM->subs[0] == 1 && FA.sqMsg[0]);
  fbAppFrame(now += 16);
  shot("degisiklik2", now);
  // sahadakiler yer değiştirir (yorgunluk kendisiyle)
  FM->pl[2].fatigue = 0.3f;
  uint8_t s2 = FM->pl[2].sq, s3 = FM->pl[3].sq;
  fbAppTap(50, FBQ_LIST_Y + 2 * h0 + 3, now), fbAppTap(50, FBQ_LIST_Y + 3 * h0 + 3, now);
  CHECK(FM->pl[2].sq == s3 && FM->pl[3].sq == s2 && FM->pl[3].fatigue == 0.3f);
  // 5 hak: 4 daha olur, 6. olmaz
  for (int k = 0; k < 4; k++) CHECK(fbSubstitute(0, 6 + k, 3 + k));
  CHECK(!fbSubstitute(0, 1, 0) && FM->subs[0] == FB_MAXSUB);
  // maçta diziliş
  int f = FM->formation[0];
  fbAppTap(40, 34, now);
  CHECK(FM->formation[0] != f && FM->lu[0].form == FM->formation[0]);
  fbAppTap(270, 34, now);  // Tamam → duraklatma
  CHECK(FA.screen == FA_PAUSE);
  fbAppTap(FBS_PX + 20, FBS_PY + FBS_PH - 20, now);  // Devam
  CHECK(FA.screen == FA_MATCH);
  // yapay zekâ takımı yorulunca değiştirir
  fbMatchInit(fbMatchMem, 2, 3, 5, 31, 11);
  FM->clock = 60 * 60;
  for (int k = 1; k < FB_NP; k++) FM->pl[FB_NP + k].fatigue = 0.5f + k * 0.01f;
  FM->phase = FBP_THROW;
  fbStep();
  CHECK(FM->subs[1] == 1 && FM->pl[FB_NP + 10].fatigue == 0);
}

// --- 4) Kartlar ve oyundan atılma ---
static void testCards() {
  fbMatchInit(fbMatchMem, 0, 1, 5, 41, 11);
  int i = FB_NP + 4, v = 9;
  FM->pl[v].x = 40, FM->pl[v].y = 30;
  int y = 0, r = 0;
  for (int k = 0; k < 40 && FM->pl[i].on; k++) {
    FM->phase = FBP_PLAY;
    fbFoul(i, v, 1.0f);
    for (int e = 0; e < FM->evN; e++) y += FM->ev[e].kind == FBE_YELLOW, r += FM->ev[e].kind == FBE_RED;
    FM->evN = 0;
  }
  CHECK(!FM->pl[i].on && FM->reds[1] == 1 && r == 1);
  CHECK(FM->phase == FBP_FREEKICK);
  // atılan oyuncu motorda hiçbir yerde yok: maç devam eder
  int on = 0;
  for (int k = 0; k < FB_NP; k++) on += FM->pl[FB_NP + k].on;
  CHECK(on == 10);
  stepCount(60 * 30, 0);
  CHECK(FM->pl[i].y < -5 && FM->b.owner != i);
  CHECK(!fbCanSub(1, 4, 0));  // atılanın yerine oyuncu girmez
  // kaleci atılırsa bir oyuncu kaleye geçer
  int gk = FB_NP;
  for (int k = 0; k < 40 && FM->reds[1] < 2; k++) {
    FM->phase = FBP_PLAY;
    fbCard(gk, 1.0f, true);
    FM->evN = 0;
  }
  CHECK(FM->reds[1] == 2 && FM->pl[gk].on && FM->pl[gk].slot == 0);
  on = 0;
  for (int k = 0; k < FB_NP; k++) on += FM->pl[FB_NP + k].on;
  CHECK(on == 9);
  stepCount(60 * 20, 0);
  // gol fırsatını engelleme (son adam) çoğunlukla kırmızı
  int reds = 0;
  for (int k = 0; k < 40; k++) {
    fbMatchInit(fbMatchMem, 0, 1, 5, 100 + k, 11);
    for (int j = 1; j < FB_NP; j++) FM->pl[FB_NP + j].x = 50, FM->pl[FB_NP + j].y = 10;  // savunma geride değil
    int att = 10, def = FB_NP + 3;
    float gx = fbOwnGoalX(1);
    FM->pl[att].x = gx - fbAtkDir(0) * 25, FM->pl[att].y = 34;
    FM->pl[def].x = FM->pl[att].x - fbAtkDir(0) * 0.5f;
    FM->phase = FBP_PLAY;
    fbFoul(def, att, 0.5f);
    reds += FM->reds[1];
  }
  printf("son adam faulü: 40'ta %d kırmızı\n", reds);
  CHECK(reds > 12 && reds < 35);
}

// --- 5) Ofsayt ---
static void testOffside() {
  int calls = 0, clean = 0;
  for (int k = 0; k < 20; k++) {
    fbMatchInit(fbMatchMem, 0, 1, 5, 200 + k, 11);
    FM->phase = FBP_PLAY;
    float d = fbAtkDir(0), gx = fbOppGoalX(0);
    for (int j = 0; j < 2 * FB_NP; j++) FM->pl[j].vx = FM->pl[j].vy = 0;
    // savunma çizgisi kaleden 30 m'de; forvet 25 m'de (ofsayt), orta saha 35 m'de (değil)
    for (int j = 1; j < FB_NP; j++) FM->pl[FB_NP + j].x = gx - d * (30 + j), FM->pl[FB_NP + j].y = j < 6 ? 2 + j * 3 : 46 + j * 2;
    int fw = 10, mf = 6, passer = 5;
    FM->pl[passer].x = gx - d * 45, FM->pl[passer].y = 34;
    FM->pl[fw].x = gx - d * 25, FM->pl[fw].y = 34;
    FM->pl[mf].x = gx - d * 35, FM->pl[mf].y = 20;
    FM->b.x = FM->pl[passer].x + d * 0.5f, FM->b.y = 34, FM->b.owner = (int8_t)passer;
    bool toFw = k % 2 == 0;
    fbDoPass(passer, toFw ? fw : mf, 0);
    CHECK((FM->offMask >> 10 & 1) && !(FM->offMask >> 6 & 1));
    int n = 0;
    for (int f = 0; f < 60 * 4 && !n; f++) {
      fbStep();
      for (int e = 0; e < FM->evN; e++) n += FM->ev[e].kind == FBE_OFFSIDE;
      FM->evN = 0;
    }
    if (toFw && n) {
      calls++;
      CHECK(FM->phase == FBP_FREEKICK && FM->indirect && FM->restartTeam == 1 && FM->wallN == 0);
    }
    if (!toFw && !n) clean++;
  }
  printf("ofsayt: 10 pasın %d'i çalındı, temiz 10 pasın %d'i serbest\n", calls, clean);
  CHECK(calls >= 6 && clean >= 8);
  // taç atışında ofsayt yok
  fbMatchInit(fbMatchMem, 0, 1, 5, 9, 11);
  fbSetRestart(FBP_THROW, 0, 70, 0);
  float d = fbAtkDir(0), gx = fbOppGoalX(0);
  FM->pl[10].x = gx - d * 3;
  fbTakeRestart(FM->taker, 10, 0);
  CHECK(FM->offMask == 0);
  // 5'e 5'te ofsayt yok
  fbMatchInit(fbMatchMem, 0, 1, 5, 9, 5);
  FM->phase = FBP_PLAY;
  for (int j = 0; j < FB_NP; j++)
    if (FM->pl[j].on && j) FM->pl[j].x = fbOppGoalX(0) - fbAtkDir(0) * 2;
  FM->b.owner = 1;
  fbDoPass(1, 3, 0);
  CHECK(FM->offMask == 0);
}

// --- 6) Penaltı (insan vurur, insan kaleci) ---
static void testPenalty(uint32_t& now) {
  int goals = 0, saves = 0, misses = 0;
  for (int k = 0; k < 40; k++) {
    fbMatchInit(fbMatchMem, 0, 1, 5, 300 + k, 11);
    FM->in[0].team = 0;
    // savunmacı ceza alanında forveti düşürür
    float d = fbAtkDir(0), gx = fbOppGoalX(0);
    int att = 10, def = FB_NP + 2;
    FM->pl[att].x = gx - d * 8, FM->pl[att].y = 34;
    FM->pl[def].x = gx - d * 7.5f, FM->pl[def].y = 34.3f;
    FM->phase = FBP_PLAY;
    fbFoul(def, att, 0.3f);
    CHECK(FM->phase == FBP_PENALTY && fabsf(FM->rx - (gx - d * FB_SPOT)) < 0.01f);
    // kontrolcü penaltıcıya geçer; herkes yerine gider
    for (int f = 0; f < 150; f++) fbStep();
    CHECK(FM->ctrl[0] == FM->taker);
    const FbPl& tk = FM->pl[FM->taker];
    CHECK(fbLen(tk.x - FM->rx, tk.y - FM->ry) < 1.3f);
    for (int j = 0; j < 2 * FB_NP; j++)  // ceza alanında penaltıcı ve kaleciden başkası yok
      if (FM->pl[j].on && j != FM->taker && FM->pl[j].slot != 0)
        CHECK(fabsf(FM->pl[j].x - gx) > FB_BOX_L - 0.5f || fabsf(FM->pl[j].y - 34) > FB_BOX_W / 2 - 0.5f);
    if (k == 0) {
      fbCamSetup(0), fbPalInit(), fbAppColors();
      FA.screen = FA_MATCH;
      shot("penalti", now);
    }
    // ŞUT'u 0,5 sn basılı tut, kol köşeye
    float jy = (k % 3 - 1) * 0.9f;
    for (int f = 0; f < 30; f++) fbFeed(FM->in[0], 0, jy, FB_B_SHOT), fbStep();
    fbFeed(FM->in[0], 0, jy, 0);
    FM->evN = 0;
    int res = 0;
    for (int f = 0; f < 240 && !res; f++) {
      fbStep();
      for (int e = 0; e < FM->evN; e++)
        res = FM->ev[e].kind == FBE_GOAL ? 1 : FM->ev[e].kind == FBE_SAVE ? 2 : FM->ev[e].kind == FBE_OUT ? 3 : res;
      FM->evN = 0;
    }
    goals += res == 1, saves += res == 2, misses += res == 3;
  }
  printf("insan penaltı: 40'ta %d gol, %d kurtarış, %d dışarı\n", goals, saves, misses);
  CHECK(goals >= 18 && saves >= 3);
  // insan kaleci: kolla seçtiği yana atlar
  int dived = 0;
  for (int k = 0; k < 10; k++) {
    fbMatchInit(fbMatchMem, 0, 1, 5, 400 + k, 11);
    FM->in[1].team = 1;  // kontrolcü 1 deplasman (savunan)
    fbSetRestart(FBP_PENALTY, 0, fbOppGoalX(0) - fbAtkDir(0) * FB_SPOT, 34);
    float want = k % 2 ? 1 : -1;
    for (int f = 0; f < 60 * 10; f++) {
      fbFeed(FM->in[1], 0, want, 0);
      fbStep();
      if (FM->phase == FBP_PLAY) break;
    }
    CHECK(FM->ctrl[1] == FB_NP);
    for (int f = 0; f < 10; f++) fbFeed(FM->in[1], 0, want, 0), fbStep();
    const FbPl& g = FM->pl[FB_NP];
    if ((g.y - 34) * want > 0.5f) dived++;
    else printf("  kaleci: y %.2f istenen %.0f penAim %.2f slide %.2f human %d evre %d\n", g.y, want, FM->penAim, g.slide, g.human, FM->phase);
  }
  CHECK(dived >= 9);
}

// --- 7) Serbest vuruş ve baraj ---
static void testFreeKick(uint32_t& now) {
  fbMatchInit(fbMatchMem, 2, 3, 5, 77, 11);
  float d = fbAtkDir(0), gx = fbOppGoalX(0);
  FM->in[0].team = 0;  // insan kullanır: bekler
  fbSetRestart(FBP_FREEKICK, 0, gx - d * 22, 28);
  CHECK(FM->wallN >= 3 && !FM->indirect);
  for (int f = 0; f < 240; f++) fbStep();  // herkes yerine
  CHECK(FM->phase == FBP_FREEKICK);
  for (int k = 0; k < FM->wallN; k++) {
    const FbPl& w = FM->pl[FM->wall[k]];
    float dd = fbLen(w.x - FM->rx, w.y - FM->ry);
    CHECK(fabsf(dd - FB_CIRC) < 1.0f && w.team == 1);
  }
  for (int j = FB_NP; j < 2 * FB_NP; j++)  // rakipler 9,15 m dışında
    if (FM->pl[j].on) CHECK(fbLen(FM->pl[j].x - FM->rx, FM->pl[j].y - FM->ry) > FB_CIRC - 0.6f);
  fbCamSetup(0), fbPalInit();
  FA.screen = FA_MATCH;
  shot("baraj", now);
  // uzakta baraj yok; ofsayt sonrası endirekt
  fbSetRestart(FBP_FREEKICK, 0, gx - d * 50, 28);
  CHECK(FM->wallN == 0);
  fbSetRestart(FBP_FREEKICK, 0, gx - d * 22, 28, 1);
  CHECK(FM->wallN == 0 && FM->indirect);
  // yapay zekâ direkt serbest vuruşları: bazen şut, bazen gol; barajdan seken olur
  int shotsN = 0, goals = 0, blocks = 0;
  for (int k = 0; k < 60; k++) {
    fbMatchInit(fbMatchMem, k % 18, (k + 3) % 18, 5, 500 + k, 11);
    fbSetRestart(FBP_FREEKICK, 0, fbOppGoalX(0) - fbAtkDir(0) * (18 + k % 8), 20 + k % 28);
    for (int f = 0; f < 60 * 12; f++) {
      int ph = FM->phase;
      fbStep();
      if (ph == FBP_FREEKICK && FM->phase == FBP_PLAY && FM->b.shotT > 0) shotsN++;
      for (int e = 0; e < FM->evN; e++) goals += FM->ev[e].kind == FBE_GOAL, blocks += FM->ev[e].kind == FBE_BLOCK;
      FM->evN = 0;
      if (FM->phase == FBP_GOAL) break;
    }
  }
  printf("serbest vuruş: 60'ta %d şut, %d gol, %d blok\n", shotsN, goals, blocks);
  CHECK(shotsN > 15 && goals > 0);
  // insan serbest vuruşu: ŞUT kaleye vurur
  fbMatchInit(fbMatchMem, 0, 1, 5, 88, 11);
  FM->in[0].team = 0;
  fbSetRestart(FBP_FREEKICK, 0, fbOppGoalX(0) - fbAtkDir(0) * 20, 30);
  for (int f = 0; f < 480; f++) fbStep();  // kullanıcı topa yürür (santra yerinden)
  CHECK(FM->ctrl[0] == FM->taker);
  for (int f = 0; f < 30; f++) fbFeed(FM->in[0], 0, 0.5f, FB_B_SHOT), fbStep();
  fbFeed(FM->in[0], 0, 0.5f, 0), fbStep();
  printf("  serbest: evre %d kullanıcı %d (%.1f,%.1f) top (%.1f,%.1f) baraj %d evreT %.1f\n", FM->phase, FM->taker, FM->pl[FM->taker].x, FM->pl[FM->taker].y, FM->rx, FM->ry, FM->wallN, FM->phaseT);
  CHECK(FM->phase == FBP_PLAY && FM->b.shotT > 0 && FM->shots[0] == 1);
}

// --- 7b) Kaleci çıkışı: topsuzken ORTA basılı → kaleci topa çıkar ---
static float gkRushRun(bool hold) {
  fbMatchInit(fbMatchMem, 0, 1, 5, 21, 11);
  FM->in[0].team = 0;
  FM->phase = FBP_PLAY;
  float own = fbOwnGoalX(0), d = fbAtkDir(0);
  int opp = FB_NP + 9, gk = 0;
  FM->b.owner = (int8_t)opp, FM->b.x = own + d * 30, FM->b.y = FB_W / 2, FM->b.z = 0;  // rakip forvet topla, kaleye 30 m
  FM->poss = 1;
  float x0 = FM->pl[gk].x;
  for (int f = 0; f < 90; f++) {
    fbFeed(FM->in[0], 0, 0, hold ? FB_B_LOB : 0);
    FM->b.owner = (int8_t)opp, FM->pl[opp].vx = FM->pl[opp].vy = 0;  // top rakipte kalsın
    FM->pl[opp].x = own + d * 30, FM->pl[opp].y = FB_W / 2;
    fbStep(), FM->evN = 0;
  }
  return fabsf(FM->pl[gk].x - x0);
}
static void testGkRush() {
  float still = gkRushRun(false), rush = gkRushRun(true);
  printf("kaleci çıkışı: tuşsuz %.1f m, ORTA basılı %.1f m\n", still, rush);
  CHECK(rush > still + 3);
}

// --- 7c) Gol anı: ses paketleri, sevinç (atan köşeye), ağır çekim tekrarı, PAS ile geçme, santra ---
static int goalMomentRun(uint32_t& now, bool skip) {
  FA.screen = FA_MENU, FA.size = 2;
  pkt({'F', 'B', FB_VER, 'H', 1, 0}, 100, 5000, now);  // telefon (yeniden) bağlı
  fbStartMatch(77);
  FA.screen = FA_MATCH, FA.lastMs = now;
  FM->phase = FBP_PLAY;
  for (int f = 0; f < 200; f++) input(0, 0, 0, 0, now), fbAppFrame(now += 16);  // kayıt dolsun (3 sn oyun)
  FM->phase = FBP_PLAY;
  int sh = 9;  // forvet topu kaleye vurur
  float gx = fbOppGoalX(0), d = fbAtkDir(0);
  FbPl& st = FM->pl[sh];
  st.x = gx - d * 11, st.y = FB_W / 2 + 2;
  FM->pl[FB_NP].x = gx - d * 0.5f, FM->pl[FB_NP].y = FB_W / 2 - 3.3f;  // kaleci uzak köşede
  FM->b.owner = -1, FM->b.x = st.x + d * 0.6f, FM->b.y = st.y, FM->b.z = 0;
  FM->b.vx = d * 24, FM->b.vy = 0.2f, FM->b.vz = 0.5f, FM->b.last = FM->b.kicker = (int8_t)sh, FM->b.shotT = 2;
  fbHostSent.clear();
  int phases = 0, rpFrames = 0;
  bool sawGoalS = false, rpMoved = false;
  float celebD0 = -1, celebD = -1;
  for (int f = 0; f < 60 * 14 && FM->phase != FBP_KICKOFF; f++) {
    input(0, 0, 0, skip && rpFrames == 30 ? FB_B_PASS : 0, now);
    fbAppFrame(now += 16 + (f % 3 == 0));
    if (FM->phase == FBP_GOAL && !fbRp.on && FM->celeb >= 0) {
      float dd = fbLen(FM->pl[FM->celeb].x - FM->celebX, FM->pl[FM->celeb].y - FM->celebY);
      if (celebD0 < 0) celebD0 = dd;
      celebD = dd;
    }
    if (fbRp.on) {
      rpFrames++;
      if (rpFrames == 1) shot("tekrar", now);
      if (fabsf(FM->pl[sh].x - fbRp.plBak[sh].x) > 3) rpMoved = true;
    }
    phases |= 1 << FM->phase;
  }
  for (auto& b : fbHostSent)
    if (b.size() == 7 && b[3] == 'S' && b[4] == FBSN_GOAL && b[6] == 1) sawGoalS = true;
  printf("gol anı (%s): tekrar %d kare, sevinç köşeye %.1f → %.1f m, ses paketi %d\n", skip ? "geçildi" : "tam", rpFrames,
         celebD0, celebD, sawGoalS);
  CHECK(sawGoalS);
  CHECK(FM->score[0] == 1);
  CHECK(phases & (1 << FBP_GOAL));
  CHECK(FM->phase == FBP_KICKOFF && !fbRp.on);
  CHECK(rpMoved);  // tekrarda oyuncular golden önceki yerlerinde
  CHECK(celebD0 > 0 && celebD < celebD0 - 3);
  return rpFrames;
}
static void testGoalMoment(uint32_t& now) {
  int full = goalMomentRun(now, false), skipped = goalMomentRun(now, true);
  CHECK(full > 60 * 4 && full < 60 * 6);  // ~1,8 sn gerçek hız + ~3 sn ağır çekim
  CHECK(skipped >= 30 && skipped < 40);
  // heyecan baytı: top kale önünde dolu
  FM->phase = FBP_PLAY, FM->b.x = fbOppGoalX(0) - fbAtkDir(0) * 8, FM->b.y = FB_W / 2, FM->b.shotT = 0;
  fbSendState(now += 200, true);
  int hype = -1;
  for (auto& b : fbHostSent)
    if (b.size() == FBT_LEN && b[3] == 'T') hype = b[FBT_HYPE];
  CHECK(hype > 200);
  FM->b.x = FB_L / 2;
  fbSendState(now += 200, true);
  for (auto& b : fbHostSent)
    if (b.size() == FBT_LEN && b[3] == 'T') hype = b[FBT_HYPE];
  CHECK(hype < 80);
}

// --- 7d) Pas gücü: kısa dokunuş yakındakine yumuşak, basılı tutmak uzaktakine sert; alıcı topu karşılar ---
static int passPowRun(int holdFrames, float& speed, int& frames) {
  fbMatchInit(fbMatchMem, 0, 1, 5, 31, 11);
  FM->in[0].team = 0;
  FM->phase = FBP_PLAY;
  float d = fbAtkDir(0), x0 = FB_L / 2 - d * 20, y0 = 14;
  for (int k = 1; k < 2 * FB_NP; k++) {  // herkes uzakta (karşı kanatta)
    FM->pl[k].x = FB_L / 2 + (k % 7) * 3, FM->pl[k].y = FB_W - 3 - (k % 3);
  }
  int me = 6, nearT = 7, farT = 10;
  FM->pl[me].x = x0, FM->pl[me].y = y0, FM->pl[me].dir = d > 0 ? 0 : 3.14159f;
  FM->pl[nearT].x = x0 + d * 9, FM->pl[nearT].y = y0 + 1;
  FM->pl[farT].x = x0 + d * 32, FM->pl[farT].y = y0 - 1;
  FM->b.owner = (int8_t)me, FM->b.x = x0 + d * 0.5f, FM->b.y = y0, FM->b.z = 0, FM->b.vx = FM->b.vy = 0;
  FM->pl[me].human = 0, FM->ctrl[0] = (int8_t)me;
  FM->poss = 0;
  speed = 0;
  for (int f = 0; f < holdFrames; f++) fbFeed(FM->in[0], d, 0, FB_B_PASS), fbStep(), FM->evN = 0;
  bool shot;
  float shown = fbHeldPow(0, shot);
  fbFeed(FM->in[0], d, 0, 0), fbStep(), FM->evN = 0;  // bırak: pas
  speed = fbLen(FM->b.vx, FM->b.vy);
  CHECK(shown >= 0 && !shot);
  for (frames = 0; frames < 60 * 5; frames++) {
    fbFeed(FM->in[0], 0, 0, 0), fbStep(), FM->evN = 0;  // kol boşta: alıcı topu karşılar
    if (FM->b.owner >= 0) return FM->b.owner == nearT ? 1 : FM->b.owner == farT ? 2 : 0;
  }
  return -1;
}
static void testPassPower() {
  float vs, vl;
  int fs, fl;
  int rs = passPowRun(4, vs, fs), rl = passPowRun(45, vl, fl);
  printf("pas gücü: kısa dokunuş → %s %.1f m/sn (%d kare), basılı → %s %.1f m/sn (%d kare)\n", rs == 1 ? "yakın" : "?", vs, fs,
         rl == 2 ? "uzak" : "?", vl, fl);
  CHECK(rs == 1 && rl == 2);
  CHECK(vl > vs + 4);
  CHECK(fl < 60 * 3);  // uzak pas da kısa sürede alınır (alıcı karşılar)
}

// --- 8) Kondisyon ---
static void testStamina() {
  fbMatchInit(fbMatchMem, 0, 1, 5, 7, 11);
  FM->in[0].team = 0;
  FM->phase = FBP_PLAY;
  fbFeed(FM->in[0], 1, 0, FB_B_RUN), fbStep();
  int c0 = FM->ctrl[0];
  for (int f = 0; f < 60 * 60; f++) {  // hep aynı oyuncu koşsun (kontrol başkasına geçmesin)
    if (c0 >= 0 && FM->ctrl[0] != c0) {
      if (FM->ctrl[0] >= 0) FM->pl[FM->ctrl[0]].human = -1;
      FM->ctrl[0] = (int8_t)c0, FM->pl[c0].human = 0;
    }
    FM->phase = FBP_PLAY;  // oyun durmasın: rakip kaleci topu tutuyor
    FM->b.owner = (int8_t)FB_NP, FM->pl[FB_NP].holdBall = 3;
    fbFeed(FM->in[0], f % 1200 < 600 ? 1 : -1, 0, FB_B_RUN), fbStep(), FM->evN = 0;  // 10 sn'de bir dön
  }
  int c = FM->ctrl[0];
  CHECK(c >= 0);
  float fRun = c >= 0 ? FM->pl[c].fatigue : 0, top = c >= 0 ? fbTopSpeed(FM->pl[c]) : 0;
  FbPl fresh = FM->pl[c];
  fresh.fatigue = 0;
  printf("kondisyon: 60 sn koşu (5 dk maç) sonrası yorgunluk %.2f, hız %.2f / %.2f\n", fRun, top, fbTopSpeed(fresh));
  CHECK(fRun > 0.1f && top < fbTopSpeed(fresh));
  FM->phase = FBP_HALF;
  fbContinue();
  CHECK(FM->pl[c].fatigue < fRun);
}

// --- 9) Telefondan ad düzenleme ---
static void testNames() {
  store.clear();
  FA = FbApp();
  fbAppInit();
  fbHostSent.clear();
  pkt({'F', 'B', FB_VER, 'N', 255}, 150, 6000, 1);  // yuvası olmayan telefon
  CHECK(fbHostSent.size() == 1 && fbHostSent[0][3] == 'L' && fbHostSent[0][4] == FB_TEAM_N);
  // takım listesini çöz
  {
    auto& b = fbHostSent[0];
    size_t p = 5;
    int n = 0;
    for (int t = 0; t < FB_TEAM_N && p < b.size(); t++) p += 1 + b[p] + 3, n++;
    CHECK(n == FB_TEAM_N && p == b.size());
  }
  pkt({'F', 'B', FB_VER, 'N', 4}, 150, 6000, 1);
  CHECK(fbHostSent.back()[3] == 'G' && fbHostSent.back()[4] == 4 && fbHostSent.back()[5] == 2);
  auto edit = [](int team, int idx, const char* s) {
    std::vector<uint8_t> b = {'F', 'B', FB_VER, 'E', (uint8_t)team, (uint8_t)idx, (uint8_t)strlen(s)};
    b.insert(b.end(), s, s + strlen(s));
    pkt(b, 150, 6000, 1);
    return fbHostSent.back()[5];
  };
  CHECK(edit(0, 10, "Sinan Kotan") == 1);
  CHECK(!strcmp(fbSquadPlayer(0, 10, 0).name, "Sinan Kotan") && store.count("nm"));
  CHECK(edit(0, 255, "Cimbom") == 1 && !strcmp(fbTeamName(0), "Cimbom"));
  CHECK(edit(0, 3, "  Boşluklu  ") == 1 && !strcmp(fbSquadPlayer(0, 3, 0).name, "Boşluklu"));
  CHECK(edit(0, 4, "\xC3") == 0);                       // bozuk UTF-8
  CHECK(edit(0, 4, "Çok uzun bir ad yazdım") == 0);     // 19 bayttan uzun
  CHECK(edit(0, 4, "a\tb") == 0);                       // denetim karakteri
  CHECK(edit(0, 40, "X") == 0 && edit(30, 1, "X") == 0);  // olmayan oyuncu / takım
  // 'G' içinde değişti işareti
  {
    pkt({'F', 'B', FB_VER, 'N', 0}, 150, 6000, 1);
    auto& b = fbHostSent.back();
    size_t p = 6;
    std::string tn((const char*)&b[p + 1], b[p]);
    CHECK(tn == "Cimbom");
    p += 1 + b[p];
    CHECK(b[p] == FB_SQ);
    p++;
    int edited = 0;
    for (int k = 0; k < FB_SQ; k++) {
      edited += b[p + 3];
      p += 5 + b[p + 4];
    }
    CHECK(edited == 2 && p == b.size());
  }
  // maçta yeni ad görünür; yeniden açılışta kalır
  fbMatchInit(fbMatchMem, 0, 1, 5, 1, 11);
  CHECK(!strcmp(FM->pl[10].name, "Sinan Kotan"));
  fbNameN = 0;
  fbStoreInit();
  CHECK(fbNameN == 3 && !strcmp(fbTeamName(0), "Cimbom"));
  // boş ad: varsayılana döner
  CHECK(edit(0, 255, "") == 1 && strcmp(fbTeamName(0), "Cimbom"));
  // uydurma kadrolu takımda da 18 oyuncu ve ad değişikliği
  CHECK(edit(17, 17, "Yedek Kaleci") == 1 && !strcmp(fbSquadPlayer(17, 17, 0).name, "Yedek Kaleci"));
  // telefondan gelen dolu liste sınırı
  for (int k = 0; k < FB_NAME_MAX + 5; k++) edit(k % FB_TEAM_N, k % FB_SQ, "Ad");
  CHECK(fbNameN <= FB_NAME_MAX);
  store.clear();
  fbStoreInit();
}

// --- 10) 5/7/11 ve kameralar: bütün maç, iki kişi karşı karşıya ---
static void testSizes(uint32_t& now) {
  for (int sz = 0; sz < 3; sz++)
    for (int z = 0; z < 3; z++) {
      FA = FbApp();
      fbAppInit();
      FA.size = (uint8_t)sz, FA.zoom = (uint8_t)z, FA.mode = FM_VERSUS, FA.minIdx = 0;
      pkt({'F', 'B', FB_VER, 'H', 1, 0}, 100, 5000, now);
      pkt({'F', 'B', FB_VER, 'H', 1, 0}, 101, 5001, now);
      fbStartMatch(1234 + sz * 3 + z);
      CHECK(FM->nOn == fbSizeOf(sz) && FM->in[0].team == 0 && FM->in[1].team == 1);
      int on = 0;
      for (int j = 0; j < 2 * FB_NP; j++) on += FM->pl[j].on;
      CHECK(on == 2 * FM->nOn);
      int nanOrOut = 0, frames = 0;
      for (int f = 0; f < 60 * 60 * 6 && FA.screen != FA_END; f++) {
        now += 16;
        int t = f % 90;
        input(0, 70, (f / 300 % 2) ? 40 : -40, t > 75 ? FB_B_SHOT : t > 40 && t < 46 ? FB_B_PASS : t < 20 ? FB_B_RUN : 0, now);
        input(1, -70, (f / 250 % 2) ? -40 : 40, t > 30 && t < 36 ? FB_B_PASS : t > 80 ? FB_B_SHOT : 0, now);
        fbAppFrame(now);
        if (FA.screen == FA_HALF) fbAppTap(230, FBS_PY + FBS_PH - 20, now);
        for (int j = 0; j < 2 * FB_NP; j++) {
          const FbPl& p = FM->pl[j];
          if (p.on && !(p.x > -4 && p.x < FB_L + 4 && p.y > -3 && p.y < FB_W + 3)) {
            if (!nanOrOut) printf("  dışarıda: f%d j%d slot %d (%.1f,%.1f) evre %d insan %d\n", f, j, p.slot, p.x, p.y, FM->phase, p.human);
            nanOrOut++;
          }
        }
        if (!(FM->b.x == FM->b.x)) nanOrOut++;
        if (f == 900) {
          char nm[32];
          snprintf(nm, sizeof nm, "mac_%d_%d", fbSizeOf(sz), z);
          shot(nm, now);
        }
        if (f % 7 == 0) fbAppPrep(now), frames++;  // çizim yolunu da çalıştır (ASan)
      }
      printf("%s %s: %d-%d şut %d/%d kart %d/%d ofsayt %d/%d\n", FB_SIZE_NAME[sz], FB_ZOOM_NAME[z], FM->score[0], FM->score[1],
             FM->shots[0], FM->shots[1], FM->yellows[0] + FM->reds[0], FM->yellows[1] + FM->reds[1], FM->offsides[0], FM->offsides[1]);
      if (FA.screen != FA_END || nanOrOut) printf("  ekran %d dışarıda %d evre %d saat %.0f\n", FA.screen, nanOrOut, FM->phase, FM->clock);
      CHECK(FA.screen == FA_END && nanOrOut == 0);
      CHECK(fbCam.n >= FB_SH && fbCam.n <= FB_VR);
      fbAppFrame(now += 5000);
    }
}

int main(int argc, char** argv) {
  outDir = argc > 1 ? argv[1] : nullptr;
  fbStoreSave = storeSave, fbStoreLoad = storeLoad;
  fbAppInit();
  FA.size = 2;  // eski akış testi 11'e 11
  uint32_t now = 1000;
  CHECK(fbAppFrame(now));  // ilk çizim
  shot("menu", now);
  CHECK(!fbAppFrame(now += 16));  // değişiklik yok: çizilmez
  // telefon 1 bağlanır
  pkt({'F', 'B', FB_VER, 'H', 1, 0}, 100, 5000, now);
  CHECK(fbPads[0].port == 5000 && fbPads[0].welcome);
  CHECK(fbAppFrame(now += 16));  // menü telefon durumunu gösterir
  CHECK(!fbPads[0].welcome && fbHostSent.size() >= 2 && fbHostSent[0][3] == 'W');
  // yanlış sürüm yok sayılır, ikinci telefon yuva 1
  pkt({'F', 'B', 9, 'H', 1, 0}, 102, 5002, now);
  CHECK(!fbPads[1].port);
  pkt({'F', 'B', FB_VER, 'H', 1, 0}, 101, 5001, now);
  CHECK(fbPads[1].port == 5001);
  // menü: dokunarak takım değiştir, kip
  fbAppTap(140, FBM_CARD_Y + 40, now);  // ev takımı ileri
  CHECK(FA.team[0] == 2);  // 1 deplasmanda: atlanır
  fbAppTap(20, FBM_CARD_Y + 40, now);
  CHECK(FA.team[0] == 0);
  fbAppTap(60, FBM_CHIP2_Y + 10, now);
  CHECK(FA.mode == FM_VERSUS);
  // telefon 2 kolla deplasman takımını seçer
  input(1, 90, 0, 0, now);
  fbAppFrame(now += 16);
  CHECK(FA.team[1] == 2);
  input(1, 95, 0, 0, now);  // kol hâlâ sağda: tekrar etmez
  fbAppFrame(now += 16);
  CHECK(FA.team[1] == 2);
  input(1, 0, 0, 0, now);
  fbAppFrame(now += 16);
  shot("menu2", now);
  // telefon 1 PAS'a basıp bırakır: maç başlar
  input(0, 0, 0, FB_B_PASS, now);
  fbAppFrame(now += 16);
  input(0, 0, 0, 0, now);
  fbAppFrame(now += 16);
  CHECK(FA.screen == FA_MATCH && FM->in[0].team == 0 && FM->in[1].team == 1);
  // maç: telefonlar ileri koşar, ara ara pas ve şut
  int goals = 0, kicks = 0;
  uint8_t lastEv0 = FA.evSeq[0];
  for (int f = 0; f < 60 * 60 && FA.screen == FA_MATCH; f++) {
    now += 16 + (f % 3 == 0);
    int t = f % 120;
    input(0, 80, (f / 200 % 2) ? 30 : -30, t > 100 ? FB_B_SHOT : (t > 60 && t < 70 ? FB_B_PASS : 0), now);
    input(1, -70, 0, t > 30 && t < 40 ? FB_B_PASS : 0, now);
    fbAppFrame(now);
    if (FA.evSeq[0] != lastEv0) {
      lastEv0 = FA.evSeq[0];
      if (FA.ev[0] == FBV_KICK) kicks++;
    }
    if (FA.bannerUntil && !strcmp(FA.banner, "GOL!") && goals < 1) {
      goals++;
      shot("gol", now);
    }
    if (f == 600) shot("mac", now);
  }
  printf("maç: skor %d-%d, telefon 1 vuruş titreşimi %d, dakika %.0f\n", FM->score[0], FM->score[1], kicks, FM->clock / 60);
  CHECK(kicks > 0);
  CHECK(FM->clock > 60);
  // durum paketi doğru uzunlukta
  {
    size_t k = fbHostSent.size();
    while (k > 0 && fbHostSent[k - 1][3] == 'S') k--;  // arada ses olayları
    CHECK(k > 0 && fbHostSent[k - 1].size() == FBT_LEN && fbHostSent[k - 1][3] == 'T');
  }
  // dokununca duraklar, dakika ilerlemez
  if (FA.screen == FA_MATCH) {
    fbAppTap(160, 120, now);
    CHECK(FA.screen == FA_PAUSE);
    float c0 = FM->clock;
    for (int i = 0; i < 30; i++) fbAppFrame(now += 16);
    CHECK(FM->clock == c0);
    shot("duraklat", now);
    // telefonla "Devam": PAS
    input(0, 0, 0, FB_B_PASS, now);
    fbAppFrame(now += 16);
    input(0, 0, 0, 0, now);
    fbAppFrame(now += 16);
    CHECK(FA.screen == FA_MATCH);
  }
  // maçı sonuna dek oynat (insan girdisi yok)
  for (int f = 0; f < 60 * 60 * 12 && FA.screen != FA_END; f++) {
    now += 16;
    if (f % 30 == 0) input(0, 0, 0, 0, now), input(1, 0, 0, 0, now);
    fbAppFrame(now);
    if (FA.screen == FA_HALF) {
      shot("devre", now);
      fbAppTap(230, FBS_PY + FBS_PH - 20, now);  // "2. yarıya başla"
      CHECK(FA.screen == FA_MATCH && FM->half == 2);
    }
  }
  CHECK(FA.screen == FA_END);
  printf("ekran %d evre %d yarı %d saat %.0f\n", FA.screen, FM->phase, FM->half, FM->clock);
  shot("son", now);
  printf("son: %d-%d\n", FM->score[0], FM->score[1]);
  // telefon susunca yuvası boşalır, takımı bilgisayara geçer
  fbAppFrame(now += 5000);
  CHECK(!fbPads[0].port && !fbPads[1].port);
  // menüye dön, Araçlar'a dön
  fbAppTap(230, FBS_PY + FBS_PH - 20, now);  // "Menü"
  CHECK(FA.screen == FA_MENU);
  fbAppTap(40, FBM_BTN_Y + 10, now);
  CHECK(FA.wantExit);
  // yazı: Türkçe harfler yazı tipinde
  CHECK(fbGlyph(FBF_M, 0x15F)->cp == 0x15F && fbGlyph(FBF_S, 0x131)->cp == 0x131 && fbGlyph(FBF_S, 0x2603)->cp == '?');
  char nm[32] = "Gençlerbirligi Uzun Ad";
  fbFit(nm, FBF_M, 60);
  CHECK(fbTextW(nm, FBF_M) <= 60);
  uint8_t a3[3];
  fbAscii3("BŞK", a3);
  CHECK(!memcmp(a3, "BSK", 3));
  fbAscii3("ÇRM", a3);
  CHECK(!memcmp(a3, "CRM", 3));
  // senaryolar
  testMenuAndSettings(now);
  testSquad(now);
  testSubs(now);
  testCards();
  testOffside();
  testPenalty(now);
  testFreeKick(now);
  testGkRush();
  testStamina();
  testNames();
  testGoalMoment(now);
  testPassPower();
  testSizes(now);
  printf("%d denetim, %d hata\n", checks, fails);
  return fails ? 1 : 0;
}
