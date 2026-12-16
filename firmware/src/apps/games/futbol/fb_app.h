#pragma once
// Futbol oturumu · oyun akışı: menü (takımlar, süre, zorluk, kumanda), maç, duraklatma, devre arası, maç
// sonu. Donanımdan bağımsız: futbol_main.cpp dokunuşu, saati ve telefon paketlerini verir, ekranı bant
// bant çizdirir (fbAppBand). Bilgisayarda da derlenir (test/futbol).
#include <stdio.h>
#include "fb_draw.h"
#include "fb_ui.h"
#include "fb_net.h"
#ifndef FW_BUILD
#define FW_BUILD 0
#endif

enum FbScreen : uint8_t { FA_MENU, FA_MATCH, FA_PAUSE, FA_HALF, FA_END };
enum FbMode : uint8_t { FM_SOLO, FM_VERSUS, FM_COOP, FM_N };
static const uint8_t FB_MINUTES[] = {3, 5, 8, 10};
static const char* const FB_DIFF_NAME[] = {"Kolay", "Normal", "Zor"};
static const char* const FB_MODE_NAME[] = {"1 kişi", "2 kişi karşı", "2 kişi birlikte"};

struct FbApp {
  uint8_t screen = FA_MENU;
  uint8_t team[2] = {0, 1};
  uint8_t minIdx = 1, diff = 1, mode = FM_SOLO;
  bool dirty = true;          // ekran yeniden çizilecek (menüde; maçta her kare)
  bool wantExit = false;      // Araçlar'a dön (futbol_main.cpp yapar)
  uint8_t pauseSel = 0;
  float acc = 0;              // adım biriktirici (sn)
  uint32_t lastMs = 0;
  // olay yazısı (gol, faul…)
  char banner[40] = "";
  char banner2[40] = "";
  uint32_t bannerUntil = 0;
  uint16_t bannerCol = 0;
  // telefonlara giden durum
  uint32_t lastSend = 0;
  uint8_t evSeq[2] = {0, 0}, ev[2] = {0, 0};
  uint8_t padSig = 0xFF;      // menüde telefon durumu değişti mi
  int8_t joyLatch[2] = {0, 0};  // menüde kol sağa/sola (tekrarsız)
  uint8_t prevHeld[2] = {0, 0};
  // bilgi satırı (futbol_main.cpp yazar)
  char netInfo[48] = "Wi-Fi bekleniyor…";
  float fps = 0;
};
static FbApp FA;
static FbMatch fbMatchMem;

// --- yardımcılar ---
static uint16_t fbTeamC(int td, int which) {
  const FbTeamDef& t = FB_TEAMS[td];
  return which == 0 ? fbRgbA(t.c1) : fbRgbA(t.c2);
}
static uint16_t FBC_BG, FBC_SURF, FBC_LINE, FBC_TEXT, FBC_TEXT2, FBC_ACC, FBC_GOOD, FBC_BAR;
static void fbAppColors() {
  FBC_BG = fbRgb(12, 22, 16), FBC_SURF = fbRgb(24, 40, 30), FBC_LINE = fbRgb(52, 80, 62), FBC_TEXT = fbRgb(236, 242, 236);
  FBC_TEXT2 = fbRgb(150, 172, 156), FBC_ACC = fbRgb(250, 200, 40), FBC_GOOD = fbRgb(90, 210, 120), FBC_BAR = fbRgb(8, 12, 10);
}
static int fbPadCount() { return (fbPads[0].port ? 1 : 0) + (fbPads[1].port ? 1 : 0); }

// Kontrolcülerin takımı (kumanda kipine göre)
static void fbAssignPads() {
  FbMatch& m = *FM;
  for (int c = 0; c < 2; c++) {
    int t = -1;
    if (fbPads[c].port) t = FA.mode == FM_VERSUS ? c : FA.mode == FM_COOP ? 0 : (c == 0 ? 0 : -1);
    m.in[c].team = (int8_t)t;
  }
}

// Telefon girişini motora ver (her adımdan önce): basılan/bırakılan kenarları ve basılı kalma süresi
static void fbFeed(FbInput& in, float jx, float jy, uint8_t held) {
  held &= 0x7F;
  uint8_t prev = in.held;
  in.pressed |= held & ~prev;
  in.released |= prev & ~held;
  for (int k = 0; k < 7; k++)
    if (held & (1 << k)) {
      if (!(prev & (1 << k))) in.holdT[k] = 0;
      in.holdT[k] += FB_DT;
    }
  in.held = held, in.jx = jx, in.jy = jy;
}

static void fbStartMatch(uint32_t seed) {
  fbMatchInit(fbMatchMem, FA.team[0], FA.team[1], FB_MINUTES[FA.minIdx], seed);
  FM->difficulty = FA.diff;
  fbCamInit();
  fbCam.x = FM->b.x;
  fbPalInit();
  fbAssignPads();
  FA.screen = FA_MATCH;
  FA.acc = 0;
  FA.bannerUntil = 0;
  FA.dirty = true;
}

static void fbBanner(uint32_t now, const char* a, const char* b, uint16_t col, uint32_t ms) {
  snprintf(FA.banner, sizeof FA.banner, "%s", a);
  snprintf(FA.banner2, sizeof FA.banner2, "%s", b ? b : "");
  FA.bannerCol = col;
  FA.bannerUntil = now + ms;
}

// Olaylar: yazı ve telefon titreşimi
static void fbPadEvent(int team, uint8_t usKind, uint8_t themKind) {
  for (int c = 0; c < 2; c++) {
    int t = FM->in[c].team;
    if (t < 0) continue;
    uint8_t k = team < 0 ? usKind : (t == team ? usKind : themKind);
    if (k == FBV_NONE) continue;
    FA.ev[c] = k, FA.evSeq[c]++;
  }
}
static void fbHandleEvents(uint32_t now) {
  FbMatch& m = *FM;
  for (int i = 0; i < m.evN; i++) {
    const FbEvent& e = m.ev[i];
    const FbTeamDef& td = FB_TEAMS[m.teamDef[e.team & 1]];
    char b[40];
    switch (e.kind) {
      case FBE_GOAL: {
        const FbPl& p = m.pl[e.who % (2 * FB_NP)];
        snprintf(b, sizeof b, "%s %d", p.name ? p.name : "", p.num);
        fbBanner(now, "GOL!", b, fbRgbA(td.c1), 3200);
        fbPadEvent(e.team, FBV_GOAL_US, FBV_GOAL_THEM);
        break;
      }
      case FBE_POST: fbBanner(now, "Direk!", nullptr, FBC_TEXT, 1200); fbPadEvent(-1, FBV_POST, FBV_POST); break;
      case FBE_SAVE: fbBanner(now, "Kurtarış", nullptr, FBC_TEXT, 1000); fbPadEvent(e.team, FBV_SAVE, FBV_NONE); break;
      case FBE_FOUL: fbBanner(now, "Faul", td.abbr, FBC_ACC, 1400); fbPadEvent(-1, FBV_WHISTLE, FBV_WHISTLE); break;
      case FBE_TACKLE: fbPadEvent(e.team, FBV_TACKLE, FBV_TACKLE); break;
      case FBE_KICK: {
        int who = e.who % (2 * FB_NP);
        for (int c = 0; c < 2; c++)
          if (m.pl[who].human == c) FA.ev[c] = FBV_KICK, FA.evSeq[c]++;
        break;
      }
      case FBE_HALF:
        FA.screen = FA_HALF, FA.dirty = true;
        fbPadEvent(-1, FBV_WHISTLE, FBV_WHISTLE);
        break;
      case FBE_END:
        FA.screen = FA_END, FA.dirty = true;
        fbPadEvent(-1, FBV_WHISTLE, FBV_WHISTLE);
        break;
      default: break;
    }
  }
  m.evN = 0;
}

// Kısaltmanın ilk 3 harfi ASCII'ye (telefon paketinde sabit 3 bayt): Ş→S, Ö→O, İ→I …
static void fbAscii3(const char* s, uint8_t* out) {
  int n = 0;
  while (*s && n < 3) {
    uint16_t c = fbUtf8(s);
    char a = c < 128 ? (char)c : c == 0x15E || c == 0x15F ? 'S' : c == 0xD6 || c == 0xF6 ? 'O' : c == 0x130 || c == 0x131 ? 'I'
                               : c == 0xC7 || c == 0xE7 ? 'C' : c == 0xDC || c == 0xFC ? 'U' : c == 0x11E || c == 0x11F ? 'G' : '?';
    out[n++] = (uint8_t)a;
  }
  while (n < 3) out[n++] = ' ';
}

// --- telefonlara durum ---
static void fbSendState(uint32_t now, bool force) {
  if (fbPads[0].welcome || fbPads[1].welcome) force = true;
  if (!force && now - FA.lastSend < 100) return;
  FA.lastSend = now;
  for (int c = 0; c < 2; c++) {
    FbPad& p = fbPads[c];
    if (!p.port) continue;
    if (p.welcome) {
      uint8_t w[7] = {'F', 'B', FB_VER, 'W', (uint8_t)c, (uint8_t)(FW_BUILD & 255), (uint8_t)(FW_BUILD >> 8)};
      fbSendTo(p, w, sizeof w);
      p.welcome = false;
    }
    uint8_t t[FBT_LEN] = {'F', 'B', FB_VER, 'T'};
    t[FBT_SLOT] = (uint8_t)c;
    uint8_t scr = FA.screen == FA_MENU ? FBS_MENU : FA.screen == FA_MATCH ? FBS_MATCH : FA.screen == FA_PAUSE ? FBS_PAUSE
                  : FA.screen == FA_HALF ? FBS_HALF : FBS_END;
    t[FBT_SCREEN] = scr;
    int side = FA.screen == FA_MENU ? (FA.mode == FM_VERSUS ? c : FA.mode == FM_COOP ? 0 : (c == 0 ? 0 : -1)) : FM->in[c].team;
    t[FBT_SIDE] = side < 0 ? 255 : (uint8_t)side;
    bool inMatch = FA.screen != FA_MENU && FM;
    t[FBT_SA] = inMatch ? FM->score[0] : 0;
    t[FBT_SB] = inMatch ? FM->score[1] : 0;
    t[FBT_MIN] = inMatch ? (uint8_t)std::min(120.0f, FM->clock / 60.0f) : 0;
    t[FBT_BALL] = inMatch && FM->b.owner >= 0 && FM->pl[FM->b.owner].human == c;
    t[FBT_EVSEQ] = FA.evSeq[c], t[FBT_EV] = FA.ev[c];
    int my = side < 0 ? 0 : side;
    const FbTeamDef& a = FB_TEAMS[FA.team[my]];
    const FbTeamDef& o = FB_TEAMS[FA.team[1 - my]];
    memcpy(t + FBT_COL, a.c1, 3), memcpy(t + FBT_OPP, o.c1, 3);
    fbAscii3(FB_TEAMS[FA.team[0]].abbr, t + FBT_ABA), fbAscii3(FB_TEAMS[FA.team[1]].abbr, t + FBT_ABB);
    t[FBT_NUM] = inMatch && FM->ctrl[c] >= 0 ? FM->pl[FM->ctrl[c]].num : 0;
    fbSendTo(p, t, sizeof t);
  }
}

// --- menü ---
static const int FBM_CARD_Y = 30, FBM_CARD_H = 84, FBM_CHIP_Y = 122, FBM_CHIP_H = 30, FBM_BTN_Y = 198, FBM_BTN_H = 36;
static void fbTeamCard(int x, int side) {
  int td = FA.team[side];
  const FbTeamDef& t = FB_TEAMS[td];
  fbUiPanel(x, FBM_CARD_Y, 148, FBM_CARD_H, FBC_SURF, FBC_LINE);
  // forma: iki renk şerit
  fbUiRect(x + 10, FBM_CARD_Y + 22, 22, 30, fbRgbA(t.c1));
  fbUiRect(x + 10 + (t.pattern == FPT_STRIPES ? 7 : 11), FBM_CARD_Y + 22, t.pattern == FPT_STRIPES ? 7 : 11, 30, fbRgbA(t.c2));
  fbUiRect(x + 10, FBM_CARD_Y + 52, 22, 8, fbRgbA(t.shorts));
  const char* who = FA.mode == FM_VERSUS ? (side == 0 ? "Telefon 1" : "Telefon 2")
                    : side == 0           ? (FA.mode == FM_COOP ? "Telefon 1 + 2" : "Sen")
                                          : "Bilgisayar";
  fbUiText(x + 74, FBM_CARD_Y + 4, who, FBC_TEXT2, FBF_S, FA_C);
  char nm[32];
  snprintf(nm, sizeof nm, "%s", t.name);
  fbFit(nm, FBF_M, 104);
  fbUiText(x + 40, FBM_CARD_Y + 24, nm, FBC_TEXT, FBF_M);
  char pw[24];
  snprintf(pw, sizeof pw, "Güç %d · %s", t.power, t.formation == FF_442 ? "4-4-2" : t.formation == FF_433 ? "4-3-3" : "4-2-3-1");
  fbUiText(x + 40, FBM_CARD_Y + 44, pw, FBC_TEXT2, FBF_S);
  fbUiText(x + 8, FBM_CARD_Y + 64, "<", FBC_ACC, FBF_M);
  fbUiText(x + 140, FBM_CARD_Y + 64, ">", FBC_ACC, FBF_M, FA_R);
  fbUiText(x + 74, FBM_CARD_Y + 66, "değiştir", FBC_TEXT2, FBF_S, FA_C);
}
static void fbChip(int x, int w, const char* label, const char* val) {
  fbUiPanel(x, FBM_CHIP_Y, w, FBM_CHIP_H, FBC_SURF, FBC_LINE);
  fbUiText(x + w / 2, FBM_CHIP_Y + 2, label, FBC_TEXT2, FBF_S, FA_C);
  fbUiText(x + w / 2, FBM_CHIP_Y + 14, val, FBC_TEXT, FBF_S, FA_C);
}
static void fbBuildMenu() {
  fbUiClear();
  fbUiRect(0, 0, FB_SW, FB_SH, FBC_BG);
  fbUiRect(0, 0, FB_SW, 22, FBC_BAR);
  fbUiText(8, 4, "DAXEN FUTBOL", FBC_ACC, FBF_M);
  fbUiText(312, 6, "Süper Lig 26-27", FBC_TEXT2, FBF_S, FA_R);
  fbTeamCard(8, 0);
  fbTeamCard(164, 1);
  fbUiText(160, FBM_CARD_Y + 34, "-", FBC_TEXT2, FBF_M, FA_C);
  char v[16];
  snprintf(v, sizeof v, "%d dk", FB_MINUTES[FA.minIdx]);
  fbChip(8, 90, "Süre", v);
  fbChip(102, 90, "Zorluk", FB_DIFF_NAME[FA.diff]);
  fbChip(196, 116, "Kumanda", FB_MODE_NAME[FA.mode]);
  // telefonlar
  for (int c = 0; c < 2; c++) {
    char s[40];
    snprintf(s, sizeof s, "Telefon %d: %s", c + 1, fbPads[c].port ? "bağlı" : "bekleniyor");
    fbUiRect(12 + c * 154, FBM_CHIP_Y + 40, 6, 6, fbPads[c].port ? FBC_GOOD : FBC_LINE);
    fbUiText(22 + c * 154, FBM_CHIP_Y + 36, s, fbPads[c].port ? FBC_TEXT : FBC_TEXT2, FBF_S);
  }
  fbUiText(160, FBM_CHIP_Y + 54, FA.netInfo, FBC_TEXT2, FBF_S, FA_C);
  bool need2 = FA.mode != FM_SOLO && fbPadCount() < 2;
  if (need2) fbUiText(160, FBM_CHIP_Y + 66, "İki kişi için ikinci telefon da bağlansın", FBC_ACC, FBF_S, FA_C);
  fbUiPanel(8, FBM_BTN_Y, 104, FBM_BTN_H, FBC_SURF, FBC_LINE);
  fbUiText(60, FBM_BTN_Y + 11, "Araçlar'a dön", FBC_TEXT2, FBF_S, FA_C);
  fbUiPanel(120, FBM_BTN_Y, 192, FBM_BTN_H, FBC_ACC, FBC_ACC);
  fbUiText(216, FBM_BTN_Y + 9, "MAÇA BAŞLA", FBC_BAR, FBF_M, FA_C);
}

// --- maç göstergesi ---
static void fbBuildHud(uint32_t now) {
  FbMatch& m = *FM;
  fbUiClear();
  fbUiRect(0, 0, FB_SW, FB_TOP, FBC_BAR);
  const FbTeamDef& A = FB_TEAMS[m.teamDef[0]];
  const FbTeamDef& B = FB_TEAMS[m.teamDef[1]];
  fbUiRect(6, 4, 4, 10, fbRgbA(A.c1)), fbUiRect(10, 4, 4, 10, fbRgbA(A.c2));
  fbUiText(18, 3, A.abbr, FBC_TEXT, FBF_S);
  char s[24];
  snprintf(s, sizeof s, "%d - %d", m.score[0], m.score[1]);
  fbUiPanel(60, 1, 44, 16, FBC_SURF, FBC_SURF);
  fbUiText(82, 3, s, FBC_TEXT, FBF_S, FA_C);
  fbUiText(110, 3, B.abbr, FBC_TEXT, FBF_S);
  fbUiRect(140, 4, 4, 10, fbRgbA(B.c1)), fbUiRect(144, 4, 4, 10, fbRgbA(B.c2));
  int min = (int)(m.clock / 60);
  snprintf(s, sizeof s, "%d'", std::min(min + 1, m.half == 1 ? 45 : 90));
  if ((m.half == 1 && min >= 45) || min >= 90) snprintf(s, sizeof s, "%d+'", m.half == 1 ? 45 : 90);
  fbUiText(176, 3, s, FBC_ACC, FBF_S, FA_C);
  // kontrol edilen oyuncu(lar)
  int x = 314;
  for (int c = 1; c >= 0; c--) {
    if (m.ctrl[c] < 0) continue;
    const FbPl& p = m.pl[m.ctrl[c]];
    char n[28];
    snprintf(n, sizeof n, "%d %s", p.num, p.name ? p.name : "");
    fbFit(n, FBF_S, m.ctrl[1 - c] >= 0 ? 56 : 110);
    fbUiText(x, 3, n, c == 0 ? fbRgb(110, 170, 255) : fbRgb(255, 110, 110), FBF_S, FA_R);
    x -= fbTextW(n, FBF_S) + 8;
  }
  // olay yazısı
  if (FA.bannerUntil && (int32_t)(FA.bannerUntil - now) > 0) {
    bool big = !strcmp(FA.banner, "GOL!");
    int h = big ? (FA.banner2[0] ? 46 : 32) : 22;
    int y = 60;
    fbUiDim(0, y, FB_SW, h);
    fbUiRect(0, y, 6, h, FA.bannerCol);
    fbUiText(160, y + 3, FA.banner, big ? FBC_ACC : FBC_TEXT, big ? FBF_L : FBF_M, FA_C);
    if (big && FA.banner2[0]) fbUiText(160, y + 29, FA.banner2, FBC_TEXT, FBF_M, FA_C);
    else if (FA.banner2[0]) fbUiText(250, y + 5, FA.banner2, FBC_TEXT2, FBF_S, FA_C);
  }
  // bağlı telefon yoksa ipucu
  if (m.in[0].team < 0 && m.in[1].team < 0) fbUiText(160, FB_SH - 14, "Telefon bağlı değil: bilgisayar oynuyor", FBC_TEXT2, FBF_S, FA_C);
}

// İstatistik kutusu (devre arası, maç sonu, duraklatma)
static void fbBuildStats(const char* title, const char* const* btns, int nb) {
  FbMatch& m = *FM;
  int px = 30, py = 26, pw = 260, ph = 196;
  fbUiDim(0, FB_TOP, FB_SW, FB_SH - FB_TOP);
  fbUiPanel(px, py, pw, ph, FBC_SURF, FBC_LINE);
  fbUiText(160, py + 6, title, FBC_ACC, FBF_M, FA_C);
  char s[40];
  snprintf(s, sizeof s, "%s  %d - %d  %s", FB_TEAMS[m.teamDef[0]].abbr, m.score[0], m.score[1], FB_TEAMS[m.teamDef[1]].abbr);
  fbUiText(160, py + 24, s, FBC_TEXT, FBF_L, FA_C);
  uint32_t pt = m.possTicks[0] + m.possTicks[1];
  int pa = pt ? (int)(m.possTicks[0] * 100 / pt) : 50;
  struct Row { const char* k; int a, b; bool pct; } rows[] = {
      {"Topla oynama", pa, 100 - pa, true},
      {"Şut", m.shots[0], m.shots[1], false},
      {"İsabetli şut", m.onTarget[0], m.onTarget[1], false},
      {"Pas isabeti", m.passes[0] ? m.passOk[0] * 100 / m.passes[0] : 0, m.passes[1] ? m.passOk[1] * 100 / m.passes[1] : 0, true},
      {"Korner", m.corners[0], m.corners[1], false},
      {"Faul", m.fouls[0], m.fouls[1], false},
  };
  for (int i = 0; i < 6; i++) {
    int y = py + 54 + i * 15;
    snprintf(s, sizeof s, rows[i].pct ? "%d%%" : "%d", rows[i].a);
    fbUiText(px + 40, y, s, FBC_TEXT, FBF_S, FA_C);
    fbUiText(160, y, rows[i].k, FBC_TEXT2, FBF_S, FA_C);
    snprintf(s, sizeof s, rows[i].pct ? "%d%%" : "%d", rows[i].b);
    fbUiText(px + pw - 40, y, s, FBC_TEXT, FBF_S, FA_C);
  }
  int bw = (pw - 16 - (nb - 1) * 8) / nb;
  for (int i = 0; i < nb; i++) {
    int bx = px + 8 + i * (bw + 8);
    bool sel = i == FA.pauseSel;
    fbUiPanel(bx, py + ph - 38, bw, 30, sel ? FBC_ACC : FBC_BG, sel ? FBC_ACC : FBC_LINE);
    fbUiText(bx + bw / 2, py + ph - 31, btns[i], sel ? FBC_BAR : FBC_TEXT, FBF_S, FA_C);
  }
}
static const char* const FB_PAUSE_BTN[] = {"Devam", "Maçı bitir", "Araçlar"};
static const char* const FB_HALF_BTN[] = {"2. yarıya başla"};
static const char* const FB_END_BTN[] = {"Rövanş", "Menü"};
static int fbStatsBtnAt(int x, int y, int nb) {
  int px = 30, py = 26, pw = 260, ph = 196;
  if (y < py + ph - 38 || y > py + ph - 8) return -1;
  int bw = (pw - 16 - (nb - 1) * 8) / nb;
  for (int i = 0; i < nb; i++) {
    int bx = px + 8 + i * (bw + 8);
    if (x >= bx && x < bx + bw) return i;
  }
  return -1;
}

static void fbBuildScreen(uint32_t now) {
  switch (FA.screen) {
    case FA_MENU: fbBuildMenu(); break;
    case FA_MATCH: fbBuildHud(now); break;
    case FA_PAUSE: {
      char t[40] = "Duraklatıldı";
      if (FA.fps > 0) snprintf(t, sizeof t, "Duraklatıldı · %d kare/sn", (int)(FA.fps + 0.5f));
      fbBuildHud(now), fbBuildStats(t, FB_PAUSE_BTN, 3);
      break;
    }
    case FA_HALF: fbBuildHud(now), fbBuildStats("Devre arası", FB_HALF_BTN, 1); break;
    case FA_END: fbBuildHud(now), fbBuildStats("Maç sonu", FB_END_BTN, 2); break;
  }
}

// --- seçimler ---
static void fbPauseChoose(int i, uint32_t now) {
  if (FA.screen == FA_PAUSE) {
    if (i == 0) FA.screen = FA_MATCH, FA.lastMs = now;
    else if (i == 1) FA.screen = FA_MENU;
    else if (i == 2) FA.wantExit = true;
  } else if (FA.screen == FA_HALF) {
    fbContinue();
    FA.screen = FA_MATCH, FA.lastMs = now;
  } else if (FA.screen == FA_END) {
    if (i == 0) fbStartMatch(now * 2654435761u);
    else FA.screen = FA_MENU;
  }
  FA.pauseSel = 0;
  FA.dirty = true;
}
static void fbMenuTap(int x, int y, uint32_t now) {
  if (y >= FBM_CARD_Y && y < FBM_CARD_Y + FBM_CARD_H) {
    int side = x < 160 ? 0 : 1;
    int cx = side ? 164 : 8;
    int d = x < cx + 74 ? -1 : 1;
    int t = FA.team[side];
    do t = (t + d + FB_TEAM_N) % FB_TEAM_N;
    while (t == FA.team[1 - side]);
    FA.team[side] = (uint8_t)t;
  } else if (y >= FBM_CHIP_Y && y < FBM_CHIP_Y + FBM_CHIP_H) {
    if (x < 98) FA.minIdx = (uint8_t)((FA.minIdx + 1) % sizeof FB_MINUTES);
    else if (x < 192) FA.diff = (uint8_t)((FA.diff + 1) % 3);
    else FA.mode = (uint8_t)((FA.mode + 1) % FM_N);
  } else if (y >= FBM_BTN_Y - 4) {
    if (x < 114) FA.wantExit = true;
    else fbStartMatch(now * 2654435761u + 7);
  } else {
    return;
  }
  FA.dirty = true;
}

// Dokunuş (yalnız basış anı)
static void fbAppTap(int x, int y, uint32_t now) {
  switch (FA.screen) {
    case FA_MENU: fbMenuTap(x, y, now); break;
    case FA_MATCH: FA.screen = FA_PAUSE, FA.pauseSel = 0, FA.dirty = true; break;
    case FA_PAUSE: {
      int i = fbStatsBtnAt(x, y, 3);
      if (i >= 0) fbPauseChoose(i, now);
      break;
    }
    case FA_HALF:
      if (fbStatsBtnAt(x, y, 1) >= 0) fbPauseChoose(0, now);
      break;
    case FA_END: {
      int i = fbStatsBtnAt(x, y, 2);
      if (i >= 0) fbPauseChoose(i, now);
      break;
    }
  }
}

// Telefonla menü ve duraklatma: kol sağa/sola seçer, PAS onaylar, duraklat tuşu
static void fbPadMenu(uint32_t now) {
  for (int c = 0; c < 2; c++) {
    FbPad& p = fbPads[c];
    if (!p.port) {
      FA.prevHeld[c] = 0;
      continue;
    }
    int dir = p.jx > 0.6f ? 1 : p.jx < -0.6f ? -1 : 0;
    bool tapDir = dir != 0 && dir != FA.joyLatch[c];
    FA.joyLatch[c] = (int8_t)dir;
    uint8_t rel = FA.prevHeld[c] & ~p.held;
    FA.prevHeld[c] = p.held;
    bool pauseEdge = p.pauseEdge;
    p.pauseEdge = 0;
    if (FA.screen == FA_MENU) {
      int side = FA.mode == FM_VERSUS ? c : 0;
      if (c == 1 && FA.mode != FM_VERSUS) side = 1;  // ikinci telefon rakibi seçer
      if (tapDir) {
        int t = FA.team[side];
        do t = (t + dir + FB_TEAM_N) % FB_TEAM_N;
        while (t == FA.team[1 - side]);
        FA.team[side] = (uint8_t)t;
        FA.dirty = true;
      }
      if (c == 0 && (rel & FB_B_PASS)) fbStartMatch(now * 2654435761u + 3);
    } else if (FA.screen == FA_MATCH) {
      if (pauseEdge) FA.screen = FA_PAUSE, FA.pauseSel = 0, FA.dirty = true;
    } else {
      int nb = FA.screen == FA_PAUSE ? 3 : FA.screen == FA_HALF ? 1 : 2;
      if (tapDir) FA.pauseSel = (uint8_t)((FA.pauseSel + dir + nb) % nb), FA.dirty = true;
      if (rel & FB_B_PASS) fbPauseChoose(FA.pauseSel, now);
      else if (pauseEdge && FA.screen == FA_PAUSE) fbPauseChoose(0, now);
    }
  }
}

// Bir kare: telefonlar, adımlar, olaylar. Dönüş: ekran çizilmeli mi
static bool fbAppFrame(uint32_t now) {
  fbNetPoll(now);
  uint8_t sig = (uint8_t)((fbPads[0].port ? 1 : 0) | (fbPads[1].port ? 2 : 0));
  if (sig != FA.padSig) {
    FA.padSig = sig;
    FA.dirty = true;
    if (FM && FA.screen != FA_MENU) fbAssignPads();
  }
  fbPadMenu(now);
  if (FA.screen == FA_MATCH) {
    float dt = FA.lastMs ? (now - FA.lastMs) / 1000.0f : FB_DT;
    FA.lastMs = now;
    if (dt > 0.1f) dt = 0.1f;  // takılma: en çok 6 adım
    FA.acc += dt;
    while (FA.acc >= FB_DT && FA.screen == FA_MATCH) {
      for (int c = 0; c < 2; c++)
        if (FM->in[c].team >= 0) fbFeed(FM->in[c], fbPads[c].jx, fbPads[c].jy, fbPads[c].held);
      fbStep();
      FA.acc -= FB_DT;
      fbHandleEvents(now);
    }
    fbCamUpdate(dt);
    fbSendState(now, false);
    return true;
  }
  FA.lastMs = now;
  fbSendState(now, false);
  bool d = FA.dirty;
  FA.dirty = false;
  return d;
}

// Çizimden önce bir kez (her kare)
static void fbAppPrep(uint32_t now) {
  if (FA.screen != FA_MENU) fbFramePrep();
  fbBuildScreen(now);
}

// Bant: saha (maçta) + ekran öğeleri
static void fbAppBand(int y0, int h, uint16_t* buf) {
  if (FA.screen != FA_MENU) fbRenderBand(y0, h, buf);
  for (int k = 0; k < h; k++) fbUiRow(y0 + k, buf + k * FB_SW);
}

static void fbAppInit() {
  FM = &fbMatchMem;  // menüde de geçerli (renkler için)
  fbPalInit();
  fbAppColors();
  fbCamInit();
  FA.team[0] = 0, FA.team[1] = 1;
}
