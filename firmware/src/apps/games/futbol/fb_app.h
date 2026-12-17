#pragma once
// PFE 13 · oyun akışı: menü (takımlar, süre, zorluk, kumanda, oyuncu sayısı, kamera), kadro kurma, maç,
// duraklatma (oyuncu değişikliği), devre arası, maç sonu; telefondan ad düzenleme. Donanımdan bağımsız:
// futbol_main.cpp dokunuşu, saati, kaydı ve telefon paketlerini verir, ekranı bant bant çizdirir
// (fbAppBand). Bilgisayarda da derlenir (test/futbol).
#include <stdio.h>
#include "fb_draw.h"
#include "fb_ui.h"
#include "fb_net.h"
#include "fb_store.h"
#ifndef FW_BUILD
#define FW_BUILD 0
#endif

enum FbScreen : uint8_t { FA_MENU, FA_MATCH, FA_PAUSE, FA_HALF, FA_END, FA_SQUAD };
enum FbMode : uint8_t { FM_SOLO, FM_VERSUS, FM_COOP, FM_N };
static const uint8_t FB_MINUTES[] = {3, 5, 8, 10};
static const char* const FB_DIFF_NAME[] = {"Kolay", "Normal", "Zor"};
static const char* const FB_MODE_NAME[] = {"1 kişi", "2 kişi karşı", "2 kişi birlikte"};
static const char* const FB_SIZE_NAME[] = {"5'e 5", "7'ye 7", "11'e 11"};
static const char FB_POS_CH[4] = {'K', 'D', 'O', 'F'};

struct FbApp {
  uint8_t screen = FA_MENU;
  uint8_t team[2] = {0, 1};
  uint8_t minIdx = 1, diff = 1, mode = FM_SOLO;
  uint8_t size = 1;           // 0 → 5'e 5, 1 → 7'ye 7, 2 → 11'e 11
  uint8_t zoom = FBZ_NEAR;
  uint8_t tone = 0;  // renk tonu (fbSetTone)
  bool dirty = true;          // ekran yeniden çizilecek (menüde; maçta her kare)
  bool wantExit = false;      // Araçlar'a dön (futbol_main.cpp yapar)
  bool settingsDirty = false;
  uint8_t pauseSel = 0;
  float acc = 0;              // adım biriktirici (sn)
  uint32_t lastMs = 0;
  // kadro ekranı
  uint8_t sqSide = 0;         // hangi takım
  uint8_t sqBack = FA_MENU;   // Tamam'da dönülecek ekran
  int8_t selCol = -1, selRow = -1;  // seçili satır (0 sahadakiler, 1 yedekler)
  uint8_t curCol = 0, curRow = 0;   // telefonla gezinen imleç
  int8_t joyLatchY[2] = {0, 0};
  char sqMsg[44] = "";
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

// --- gol tekrarı: son 3,2 sn 20 Hz'de kaydedilir (~12 KB), golden sonra ağır çekim oynatılır ---
struct FbSnapP {
  int16_t x, y;      // metre × 256
  uint8_t dir, anim;  // açı (256 = tam tur), adım evresi
  uint8_t fl;         // 1 kayıyor, 2 yerde, 4 koşuyor
};
struct FbSnap {
  FbSnapP p[2 * FB_NP];
  int16_t bx, by, bz;
};
static const int FB_RP_N = 64, FB_RP_EVERY = 3;  // 60 Hz adımın her 3.sü
static const float FB_RP_SLOW = 0.45f, FB_RP_AT = 2.6f;  // ağır çekim hızı; golden kaç sn sonra başlar
static const int FB_RP_SLOWN = 28;  // son kaç kare ağır (golden ~0,7 sn önce başlar); öncesi gerçek hızda
struct FbReplay {
  FbSnap fr[FB_RP_N];
  int head = 0, n = 0, sub = 0;  // halka: sonraki yazılacak, kayıtlı sayı, alt sayaç
  bool on = false, done = false;
  float t = 0;                   // oynatılan kare (kesirli)
  FbPl plBak[2 * FB_NP];
  FbBall bBak;
  uint8_t held[2] = {0, 0};
};
static FbReplay fbRp;
static inline int fbNOn() { return fbSizeOf(FA.size); }

// --- yardımcılar ---
static uint16_t FBC_BG, FBC_SURF, FBC_LINE, FBC_TEXT, FBC_TEXT2, FBC_ACC, FBC_GOOD, FBC_BAR, FBC_BAD, FBC_YEL;
static void fbAppColors() {
  FBC_BG = fbRgb(12, 22, 16), FBC_SURF = fbRgb(24, 40, 30), FBC_LINE = fbRgb(52, 80, 62), FBC_TEXT = fbRgb(236, 242, 236);
  FBC_TEXT2 = fbRgb(150, 172, 156), FBC_ACC = fbRgb(250, 200, 40), FBC_GOOD = fbRgb(90, 210, 120), FBC_BAR = fbRgb(8, 12, 10);
  FBC_BAD = fbRgb(230, 60, 60), FBC_YEL = fbRgb(250, 220, 40);
}
// Ton değişince bütün hazır renkler yeniden kurulur
static void fbApplyTone() {
  fbSetTone(FA.tone);
  fbAppColors();
  fbPalInit();
}
static void fbToneNext() {
  FA.tone = (uint8_t)((FA.tone + 1) % 3);
  fbApplyTone();
  FA.dirty = true;
}
static int fbPadCount() { return (fbPads[0].port ? 1 : 0) + (fbPads[1].port ? 1 : 0); }
static uint16_t fbRoleC(int r) {
  return r == FP_GK ? fbRgb(240, 170, 40) : r == FP_DF ? fbRgb(70, 150, 240) : r == FP_MF ? fbRgb(80, 200, 110) : fbRgb(240, 80, 80);
}

static void fbSettingsLoad() {
  FbSettings st;
  size_t got = fbStoreLoad ? fbStoreLoad("set", &st, sizeof st) : 0;
  if (got == sizeof st - 1) st.tone = 0, got = sizeof st;  // ton eklenmeden önceki kayıt
  if (got == sizeof st && st.ver == 1) {
    if (st.team[0] < FB_TEAM_N && st.team[1] < FB_TEAM_N && st.team[0] != st.team[1]) FA.team[0] = st.team[0], FA.team[1] = st.team[1];
    if (st.minIdx < sizeof FB_MINUTES) FA.minIdx = st.minIdx;
    if (st.diff < 3) FA.diff = st.diff;
    if (st.mode < FM_N) FA.mode = st.mode;
    if (st.size < 3) FA.size = st.size;
    if (st.zoom < 3) FA.zoom = st.zoom;
    if (st.tone < 3) FA.tone = st.tone;
  }
}
static void fbSettingsSave() {
  if (!FA.settingsDirty) return;
  FA.settingsDirty = false;
  FbSettings st;
  st.team[0] = FA.team[0], st.team[1] = FA.team[1];
  st.minIdx = FA.minIdx, st.diff = FA.diff, st.mode = FA.mode, st.size = FA.size, st.zoom = FA.zoom, st.tone = FA.tone;
  if (fbStoreSave) fbStoreSave("set", &st, sizeof st);
}

// Kontrolcülerin takımı (kumanda kipine göre)
static int fbPadSide(int c) { return FA.mode == FM_VERSUS ? c : FA.mode == FM_COOP ? 0 : (c == 0 ? 0 : -1); }
static void fbAssignPads() {
  FbMatch& m = *FM;
  for (int c = 0; c < 2; c++) m.in[c].team = (int8_t)(fbPads[c].port ? fbPadSide(c) : -1);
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
  int n = fbNOn();
  fbMatchInit(fbMatchMem, FA.team[0], FA.team[1], FB_MINUTES[FA.minIdx], seed, n, &fbLineupFor(FA.team[0], n),
              &fbLineupFor(FA.team[1], n));
  FM->difficulty = FA.diff;
  fbRp.on = false, fbRp.n = 0, fbRp.head = 0, fbRp.sub = 0, fbRp.done = false;
  fbCamSetup(FA.zoom);
  fbPalInit();
  fbAssignPads();
  fbSettingsSave();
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
// Ses olayı: hemen (10 Hz durumu beklemeden) her telefona; "biz mi" telefonun takımına göre
static void fbSoundEv(uint8_t kind, int team, uint8_t param = 0) {
  for (int c = 0; c < 2; c++) {
    FbPad& p = fbPads[c];
    if (!p.port) continue;
    int t = FM->in[c].team;
    uint8_t us = team < 0 || t < 0 ? 255 : (t == team ? 1 : 0);
    uint8_t o[7] = {'F', 'B', FB_VER, 'S', kind, param, us};
    fbSendTo(p, o, sizeof o);
  }
}
static void fbHandleEvents(uint32_t now) {
  FbMatch& m = *FM;
  for (int i = 0; i < m.evN; i++) {
    const FbEvent& e = m.ev[i];
    const FbTeamDef& td = FB_TEAMS[m.teamDef[e.team & 1]];
    const FbPl& p = m.pl[e.who % (2 * FB_NP)];
    char b[40];
    snprintf(b, sizeof b, "%s %d", p.name ? p.name : "", p.num);
    switch (e.kind) {
      case FBE_GOAL:
        if (p.team != e.team) snprintf(b + strlen(b), sizeof b - strlen(b), " (k.k.)");  // kendi kalesine
        fbBanner(now, "GOL!", b, fbRgbA(td.c1), 3200);
        fbPadEvent(e.team, FBV_GOAL_US, FBV_GOAL_THEM);
        fbSoundEv(FBSN_NET, e.team), fbSoundEv(FBSN_GOAL, e.team);
        fbCamShake(1.0f);
        break;
      case FBE_POST: fbBanner(now, "Direk!", nullptr, FBC_TEXT, 1200); fbPadEvent(-1, FBV_POST, FBV_POST); fbSoundEv(FBSN_POST, e.team); fbCamShake(0.6f); break;
      case FBE_SAVE: fbBanner(now, "Kurtarış", nullptr, FBC_TEXT, 1000); fbPadEvent(e.team, FBV_SAVE, FBV_NONE); fbSoundEv(FBSN_SAVE, e.team); break;
      case FBE_FOUL: fbBanner(now, "Faul", td.abbr, FBC_ACC, 1400); fbPadEvent(-1, FBV_WHISTLE, FBV_WHISTLE); fbSoundEv(FBSN_WHISTLE, e.team); break;
      case FBE_YELLOW: fbBanner(now, "Sarı kart", b, FBC_YEL, 2200); fbSoundEv(FBSN_CARD, e.team); break;
      case FBE_RED: fbBanner(now, "Kırmızı kart!", b, FBC_BAD, 2600); fbPadEvent(-1, FBV_WHISTLE, FBV_WHISTLE); fbSoundEv(FBSN_CARD, e.team, 1); break;
      case FBE_OFFSIDE: fbBanner(now, "Ofsayt", td.abbr, FBC_ACC, 1600); fbPadEvent(-1, FBV_WHISTLE, FBV_WHISTLE); fbSoundEv(FBSN_WHISTLE, e.team); break;
      case FBE_PENALTY: fbBanner(now, "PENALTI", td.abbr, fbRgbA(td.c1), 2400); fbPadEvent(-1, FBV_WHISTLE, FBV_WHISTLE); fbSoundEv(FBSN_WHISTLE, e.team, 1); break;
      case FBE_SUB: fbBanner(now, "Oyuncu değişikliği", b, fbRgbA(td.c1), 2000); break;
      case FBE_BLOCK: fbPadEvent(e.team, FBV_TACKLE, FBV_NONE); fbSoundEv(FBSN_BLOCK, e.team); break;
      case FBE_TACKLE: fbPadEvent(e.team, FBV_TACKLE, FBV_TACKLE); fbSoundEv(FBSN_TACKLE, e.team); break;
      case FBE_MISS: fbBanner(now, "Kıl payı!", nullptr, FBC_TEXT, 1200); fbSoundEv(FBSN_MISS, e.team); break;
      case FBE_WHISTLE: fbSoundEv(FBSN_WHISTLE, e.team); break;
      case FBE_KICK: {
        int who = e.who % (2 * FB_NP);
        for (int c = 0; c < 2; c++)
          if (m.pl[who].human == c) FA.ev[c] = FBV_KICK, FA.evSeq[c]++;
        float v = sqrtf(m.b.vx * m.b.vx + m.b.vy * m.b.vy + m.b.vz * m.b.vz);
        fbSoundEv(FBSN_KICK, e.team, (uint8_t)std::min(255.0f, v * 255 / 32));
        break;
      }
      case FBE_HALF:
        FA.screen = FA_HALF, FA.pauseSel = 0, FA.dirty = true;
        fbPadEvent(-1, FBV_WHISTLE, FBV_WHISTLE);
        fbSoundEv(FBSN_WHISTLE_LONG, -1);
        break;
      case FBE_END:
        FA.screen = FA_END, FA.pauseSel = 0, FA.dirty = true;
        fbPadEvent(-1, FBV_WHISTLE, FBV_WHISTLE);
        fbSoundEv(FBSN_WHISTLE_LONG, -1, 1);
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
                  : FA.screen == FA_HALF ? FBS_HALF : FA.screen == FA_END ? FBS_END : FBS_SQUAD;
    t[FBT_SCREEN] = scr;
    bool inMatch = FA.screen != FA_MENU && !(FA.screen == FA_SQUAD && FA.sqBack == FA_MENU);
    int side = inMatch ? FM->in[c].team : (fbPads[c].port ? fbPadSide(c) : -1);
    t[FBT_SIDE] = side < 0 ? 255 : (uint8_t)side;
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
    t[FBT_PLAY] = FA.screen == FA_MATCH && FM->phase == FBP_PLAY;
    if (inMatch) {
      // heyecan: topun en yakın kaleye uzaklığı (ceza sahası çevresinde dolu), havadaki şut ve gol anı
      const FbBall& bb = FM->b;
      float dg = fminf(fbLen(bb.x, bb.y - FB_W / 2), fbLen(FB_L - bb.x, bb.y - FB_W / 2));
      float h = fbClamp(1.15f - dg / (0.4f * FB_L), 0, 1);
      if (bb.shotT > 0) h = fmaxf(h, 0.9f);
      if (FM->phase == FBP_GOAL) h = 1;
      t[FBT_HYPE] = (uint8_t)(h * 255);
      int ot = bb.owner >= 0 ? fbTeamOf(bb.owner) : (bb.last >= 0 ? fbTeamOf(bb.last) : -1);
      t[FBT_ATK] = side >= 0 && ot == side;
    }
    fbSendTo(p, t, sizeof t);
  }
}

// --- telefondan ad düzenleme ('N', 'E' → 'L', 'G') ---
static void fbSendSquadNames(int team, uint8_t result, uint32_t ip, uint16_t port) {
  uint8_t o[600];
  size_t n = 0;
  o[n++] = 'F', o[n++] = 'B', o[n++] = FB_VER, o[n++] = 'G';
  o[n++] = (uint8_t)team, o[n++] = result;
  const char* tn = fbTeamName(team);
  size_t l = strlen(tn);
  o[n++] = (uint8_t)l, memcpy(o + n, tn, l), n += l;
  o[n++] = FB_SQ;
  for (int k = 0; k < FB_SQ; k++) {
    FbPlayerDef d = fbSquadPlayer(team, k, 0);
    l = strlen(d.name);
    if (l > FB_NAME_LEN) l = FB_NAME_LEN;
    o[n++] = (uint8_t)k, o[n++] = d.num, o[n++] = d.pos, o[n++] = fbNameLookup(team, k) ? 1 : 0;
    o[n++] = (uint8_t)l, memcpy(o + n, d.name, l), n += l;
  }
  fbSendAddr(ip, port, o, n);
}
static void fbOnNameReq(const uint8_t* b, size_t n, uint32_t ip, uint16_t port) {
  char type = (char)b[3];
  if (type == 'N' && n >= 5) {
    if (b[4] == 255) {
      uint8_t o[600];
      size_t k = 0;
      o[k++] = 'F', o[k++] = 'B', o[k++] = FB_VER, o[k++] = 'L', o[k++] = (uint8_t)FB_TEAM_N;
      for (int t = 0; t < FB_TEAM_N; t++) {
        const char* tn = fbTeamName(t);
        size_t l = strlen(tn);
        o[k++] = (uint8_t)l, memcpy(o + k, tn, l), k += l;
        memcpy(o + k, FB_TEAMS[t].c1, 3), k += 3;
      }
      fbSendAddr(ip, port, o, k);
    } else if (b[4] < FB_TEAM_N)
      fbSendSquadNames(b[4], 2, ip, port);
  } else if (type == 'E' && n >= 7) {
    int team = b[4], idx = b[5];
    size_t l = b[6];
    if (team >= FB_TEAM_N || n < 7 + l) return;
    bool ok = fbNameSet(team, idx, (const char*)b + 7, l);
    fbSendSquadNames(team, ok ? 1 : 0, ip, port);
    FA.dirty = true;
  }
}

// --- menü ---
static const int FBM_CARD_Y = 28, FBM_CARD_H = 74, FBM_CHIP_Y = 106, FBM_CHIP2_Y = 138, FBM_CHIP_H = 28, FBM_BTN_Y = 202,
                 FBM_BTN_H = 34;
// Başlık: PFE 13 (kendi çizimimiz: eğik vurgu şeridi üstünde kalın harfler)
static void fbTitle(int x, int y) {
  // altta eğik hız şeritleri, üstte turuncu "PFE" ve beyaz "13"
  for (int k = 0; k < 3; k++) {
    int len = 88 - k * 18, yy = y + 20 + k * 3, x0 = x + 2 + k * 6;
    for (int j = 0; j < 2; j++) fbUiRect(x0 + 2 - j, yy + j, len, 1, k == 1 ? fbRgb(200, 150, 20) : FBC_ACC);
  }
  fbUiText(x + 4, y - 3, "PFE", FBC_ACC, FBF_L);
  fbUiText(x + 4 + fbTextW("PFE", FBF_L) + 6, y - 3, "13", FBC_TEXT, FBF_L);
}
static void fbTeamCard(int x, int side) {
  int td = FA.team[side];
  const FbTeamDef& t = FB_TEAMS[td];
  int y = FBM_CARD_Y;
  fbUiPanel(x, y, 148, FBM_CARD_H, FBC_SURF, FBC_LINE);
  fbUiRect(x + 10, y + 18, 22, 28, fbRgbA(t.c1));
  fbUiRect(x + 10 + (t.pattern == FPT_STRIPES ? 7 : 11), y + 18, t.pattern == FPT_STRIPES ? 7 : 11, 28, fbRgbA(t.c2));
  fbUiRect(x + 10, y + 46, 22, 7, fbRgbA(t.shorts));
  const char* who = FA.mode == FM_VERSUS ? (side == 0 ? "Telefon 1" : "Telefon 2")
                    : side == 0           ? (FA.mode == FM_COOP ? "Telefon 1 + 2" : "Sen")
                                          : "Bilgisayar";
  fbUiText(x + 74, y + 3, who, FBC_TEXT2, FBF_S, FA_C);
  char nm[32];
  snprintf(nm, sizeof nm, "%s", fbTeamName(td));
  fbFit(nm, FBF_M, 104);
  fbUiText(x + 40, y + 18, nm, FBC_TEXT, FBF_M);
  char pw[24];
  snprintf(pw, sizeof pw, "Güç %d · %s", t.power, FB_FORM_NAME[fbLineupFor(td, fbNOn()).form]);
  fbUiText(x + 40, y + 36, pw, FBC_TEXT2, FBF_S);
  fbUiText(x + 8, y + 53, "<", FBC_ACC, FBF_M);
  fbUiText(x + 140, y + 53, ">", FBC_ACC, FBF_M, FA_R);
  fbUiText(x + 74, y + 56, "değiştir", FBC_TEXT2, FBF_S, FA_C);
}
static void fbChipAt(int x, int y, int w, const char* label, const char* val, bool hot = false) {
  fbUiPanel(x, y, w, FBM_CHIP_H, hot ? FBC_ACC : FBC_SURF, hot ? FBC_ACC : FBC_LINE);
  fbUiText(x + w / 2, y + 1, label, hot ? FBC_BAR : FBC_TEXT2, FBF_S, FA_C);
  fbUiText(x + w / 2, y + 13, val, hot ? FBC_BAR : FBC_TEXT, FBF_S, FA_C);
}
static void fbBuildMenu() {
  fbUiClear();
  fbUiRect(0, 0, FB_SW, FB_SH, FBC_BG);
  fbUiRect(0, 0, FB_SW, 26, FBC_BAR);
  fbTitle(8, 2);
  fbUiText(314, 1, "Profesyonel Futbolun Evrimi", FBC_TEXT2, FBF_S, FA_R);
  fbUiText(314, 12, "Süper Lig 2026-27", FBC_ACC, FBF_S, FA_R);
  fbTeamCard(8, 0);
  fbTeamCard(164, 1);
  fbUiText(160, FBM_CARD_Y + 28, "-", FBC_TEXT2, FBF_M, FA_C);
  char v[16];
  snprintf(v, sizeof v, "%d dk", FB_MINUTES[FA.minIdx]);
  fbChipAt(8, FBM_CHIP_Y, 72, "Süre", v);
  fbChipAt(84, FBM_CHIP_Y, 72, "Zorluk", FB_DIFF_NAME[FA.diff]);
  fbChipAt(160, FBM_CHIP_Y, 74, "Oyuncu", FB_SIZE_NAME[FA.size]);
  fbChipAt(238, FBM_CHIP_Y, 74, "Kamera", FB_ZOOM_NAME[FA.zoom]);
  fbChipAt(8, FBM_CHIP2_Y, 100, "Kumanda", FB_MODE_NAME[FA.mode]);
  fbChipAt(112, FBM_CHIP2_Y, 72, "Ton", FB_TONE_NAME[FA.tone]);
  fbChipAt(188, FBM_CHIP2_Y, 124, "Kadro ve diziliş", "Kadro kur ›");
  for (int c = 0; c < 2; c++) {
    char s[40];
    snprintf(s, sizeof s, "Telefon %d: %s", c + 1, fbPads[c].port ? "bağlı" : "bekleniyor");
    fbUiRect(12 + c * 154, FBM_CHIP2_Y + 38, 6, 6, fbPads[c].port ? FBC_GOOD : FBC_LINE);
    fbUiText(22 + c * 154, FBM_CHIP2_Y + 34, s, fbPads[c].port ? FBC_TEXT : FBC_TEXT2, FBF_S);
  }
  bool need2 = FA.mode != FM_SOLO && fbPadCount() < 2;
  if (need2) fbUiText(160, FBM_CHIP2_Y + 48, "İki kişi için ikinci telefon da bağlansın", FBC_ACC, FBF_S, FA_C);
  else fbUiText(160, FBM_CHIP2_Y + 48, FA.netInfo, FBC_TEXT2, FBF_S, FA_C);
  fbUiPanel(8, FBM_BTN_Y, 104, FBM_BTN_H, FBC_SURF, FBC_LINE);
  fbUiText(60, FBM_BTN_Y + 11, "Araçlar'a dön", FBC_TEXT2, FBF_S, FA_C);
  fbUiPanel(120, FBM_BTN_Y, 192, FBM_BTN_H, FBC_ACC, FBC_ACC);
  fbUiText(216, FBM_BTN_Y + 9, "MAÇA BAŞLA", FBC_BAR, FBF_M, FA_C);
}

// --- kadro ekranı (maç öncesi kadro kurma ve maçta oyuncu değişikliği) ---
static const int FBQ_LIST_Y = 48, FBQ_LX = 4, FBQ_LW = 196, FBQ_RX = 204, FBQ_RW = 112;
static bool fbSqInMatch() { return FA.sqBack != FA_MENU; }
static int fbSqTeamDef() { return fbSqInMatch() ? FM->teamDef[FA.sqSide] : FA.team[FA.sqSide]; }
static FbLineup& fbSqLineup() { return fbSqInMatch() ? FM->lu[FA.sqSide] : fbLineupFor(FA.team[FA.sqSide], fbNOn()); }
static int fbSqN() { return fbSqInMatch() ? FM->nOn : fbNOn(); }
static int fbSqRows(int col) { return col == 0 ? fbSqN() : FB_SQ - fbSqN(); }
static int fbSqRowH(int col) { return std::min(16, (FB_SH - FBQ_LIST_Y - 4) / std::max(1, fbSqRows(col))); }

static void fbSqRow(int col, int row, bool sel, bool cur) {
  int n = fbSqN(), h = fbSqRowH(col), y = FBQ_LIST_Y + row * h;
  int x = col ? FBQ_RX : FBQ_LX, w = col ? FBQ_RW : FBQ_LW;
  FbLineup& lu = fbSqLineup();
  int td = fbSqTeamDef();
  int sq = col ? lu.ord[n + row] : lu.ord[row];
  const FbPl* p = fbSqInMatch() && col == 0 ? &FM->pl[FA.sqSide * FB_NP + row] : nullptr;
  if (p) sq = p->sq;
  FbPlayerDef d = fbSquadPlayer(td, sq, 0);
  bool out = fbSqInMatch() && (FM->outMask[FA.sqSide] >> sq & 1);
  bool off = p && !p->on;
  uint16_t bg = sel ? FBC_ACC : (row & 1) ? FBC_SURF : FBC_BG;
  fbUiPanel(x, y, w, h - 1, bg, cur ? FBC_TEXT : bg);
  uint16_t tc = sel ? FBC_BAR : (out || off) ? FBC_LINE : FBC_TEXT;
  int fy = y + (h - 1 - FBF_S.h) / 2;
  int role = col == 0 ? fbFormRole(lu.form, row) : d.pos;
  fbUiRect(x + 2, y + 2, 12, h - 5, off ? FBC_LINE : fbRoleC(role));
  char s[8];
  snprintf(s, sizeof s, "%c", FB_POS_CH[role]);
  fbUiText(x + 8, fy, s, FBC_BAR, FBF_S, FA_C);
  snprintf(s, sizeof s, "%d", d.num);
  fbUiText(x + 32, fy, s, tc, FBF_S, FA_R);
  char nm[28];
  snprintf(nm, sizeof nm, "%s", off ? "atıldı" : d.name);
  int nameW = col ? w - 52 : w - 92;
  fbFit(nm, FBF_S, nameW);
  fbUiText(x + 36, fy, nm, tc, FBF_S);
  if (col == 0 && !off) {
    if (d.pos != role) {  // oyuncunun kendi mevkii farklı: küçük harf
      snprintf(s, sizeof s, "%c", FB_POS_CH[d.pos]);
      fbUiText(x + w - 58, fy, s, sel ? FBC_BAR : FBC_TEXT2, FBF_S, FA_C);
    }
    int ov = (d.pac + d.sho + d.pas + d.dri + d.def + d.phy) / 6;
    if (d.pos == FP_GK) ov = (d.def * 3 + d.pas + d.phy) / 5;
    snprintf(s, sizeof s, "%d", ov);
    fbUiText(x + w - 36, fy, s, sel ? FBC_BAR : FBC_TEXT2, FBF_S, FA_R);
    if (p) {  // kondisyon çubuğu ve kart
      int bw = 28, fill = (int)(bw * (1 - p->fatigue) + 0.5f);
      fbUiRect(x + w - 32, y + h / 2 - 2, bw, 4, FBC_LINE);
      fbUiRect(x + w - 32, y + h / 2 - 2, fill, 4, p->fatigue > 0.5f ? FBC_BAD : p->fatigue > 0.3f ? FBC_ACC : FBC_GOOD);
      if (p->yellow) fbUiRect(x + w - 64, y + 3, 5, h - 7, FBC_YEL);
    }
  } else if (col == 1) {
    if (out) fbUiText(x + w - 4, fy, "çıktı", FBC_LINE, FBF_S, FA_R);
  }
}
static void fbBuildSquad() {
  fbUiClear();
  fbUiRect(0, 0, FB_SW, FB_SH, FBC_BG);
  fbUiRect(0, 0, FB_SW, 22, FBC_BAR);
  int td = fbSqTeamDef();
  const FbTeamDef& t = FB_TEAMS[td];
  fbUiRect(4, 5, 5, 12, fbRgbA(t.c1)), fbUiRect(9, 5, 5, 12, fbRgbA(t.c2));
  char s[44];
  snprintf(s, sizeof s, "%s", fbTeamName(td));
  fbFit(s, FBF_M, 150);
  fbUiText(18, 3, s, FBC_TEXT, FBF_M);
  fbUiPanel(232, 2, 84, 18, FBC_SURF, FBC_LINE);
  fbUiText(274, 4, FA.sqSide == 0 ? "Ev sahibi ›" : "Deplasman ›", FBC_TEXT, FBF_S, FA_C);
  FbLineup& lu = fbSqLineup();
  snprintf(s, sizeof s, "Diziliş %s ›", FB_FORM_NAME[lu.form]);
  fbUiPanel(4, 25, 110, 20, FBC_SURF, FBC_LINE);
  fbUiText(59, 28, s, FBC_TEXT, FBF_S, FA_C);
  if (fbSqInMatch()) snprintf(s, sizeof s, "Değişiklik %d/%d", FM->subs[FA.sqSide], FB_MAXSUB);
  else snprintf(s, sizeof s, "Varsayılan");
  fbUiPanel(118, 25, 108, 20, FBC_SURF, FBC_LINE);
  fbUiText(172, 28, s, fbSqInMatch() ? FBC_TEXT2 : FBC_TEXT, FBF_S, FA_C);
  fbUiPanel(230, 25, 86, 20, FBC_ACC, FBC_ACC);
  fbUiText(273, 27, "Tamam", FBC_BAR, FBF_S, FA_C);
  for (int col = 0; col < 2; col++)
    for (int r = 0; r < fbSqRows(col); r++)
      fbSqRow(col, r, FA.selCol == col && FA.selRow == r, fbPadCount() && FA.curCol == col && FA.curRow == r);
  if (FA.sqMsg[0]) {
    fbUiPanel(20, 200, 280, 22, FBC_BAR, FBC_ACC);
    fbUiText(160, 204, FA.sqMsg, FBC_ACC, FBF_S, FA_C);
  }
}
static void fbOpenSquad(int side, uint8_t back) {
  FA.sqSide = (uint8_t)side, FA.sqBack = back;
  FA.selCol = FA.selRow = -1, FA.curCol = 0, FA.curRow = 0;
  FA.sqMsg[0] = 0;
  FA.screen = FA_SQUAD, FA.dirty = true;
}
static void fbSquadClose(uint32_t now) {
  FA.screen = FA.sqBack, FA.pauseSel = 0, FA.dirty = true, FA.lastMs = now;
  FA.sqMsg[0] = 0;
}
// İki satırı değiştir (seçimin sonucu)
static void fbSquadSwap(int c1, int r1, int c2, int r2) {
  FA.sqMsg[0] = 0;
  if (c1 == c2 && r1 == r2) return;
  int n = fbSqN();
  if (!fbSqInMatch()) {
    FbLineup& lu = fbSqLineup();
    int a = c1 ? n + r1 : r1, b = c2 ? n + r2 : r2;
    uint8_t t = lu.ord[a];
    lu.ord[a] = lu.ord[b], lu.ord[b] = t;
    fbLineupSave(FA.team[FA.sqSide], n);
    return;
  }
  int team = FA.sqSide;
  if (c1 == 0 && c2 == 0) {
    if (!fbSwapSlots(team, r1, r2)) snprintf(FA.sqMsg, sizeof FA.sqMsg, "Atılan oyuncunun yeri değişmez");
    return;
  }
  if (c1 == 1 && c2 == 1) return;  // yedeklerin sırası maçta önemsiz
  int slot = c1 == 0 ? r1 : r2, bk = c1 == 1 ? r1 : r2;
  if (fbSubstitute(team, slot, bk)) {
    fbHandleEvents(FA.lastMs);
    return;
  }
  const FbPl& p = FM->pl[team * FB_NP + slot];
  int sq = FM->lu[team].ord[FM->nOn + bk];
  if (FM->subs[team] >= FB_MAXSUB) snprintf(FA.sqMsg, sizeof FA.sqMsg, "Değişiklik hakkı bitti (%d)", FB_MAXSUB);
  else if (!p.on) snprintf(FA.sqMsg, sizeof FA.sqMsg, "Atılan oyuncunun yerine giriş yok");
  else if (FM->outMask[team] >> sq & 1) snprintf(FA.sqMsg, sizeof FA.sqMsg, "Oyundan çıkan geri giremez");
}
static void fbSquadPick(int col, int row) {
  if (FA.selCol < 0) {
    FA.selCol = (int8_t)col, FA.selRow = (int8_t)row;
    FA.sqMsg[0] = 0;
  } else {
    fbSquadSwap(FA.selCol, FA.selRow, col, row);
    FA.selCol = FA.selRow = -1;
  }
  FA.dirty = true;
}
static void fbSquadFormation() {
  FbLineup& lu = fbSqLineup();
  int n = fbSqN(), f0 = fbFormFirst(n), cnt = fbFormCount(n);
  int f = f0 + ((lu.form - f0 + 1) % cnt);
  if (fbSqInMatch()) fbSetFormation(FA.sqSide, f);
  else {
    lu.form = (uint8_t)f;
    fbLineupSave(FA.team[FA.sqSide], n);
  }
  FA.dirty = true;
}
static void fbSquadTap(int x, int y, uint32_t now) {
  if (y < 22) {
    if (x >= 232 && !(fbSqInMatch() && FA.mode == FM_VERSUS && fbPadCount() == 2)) {
      FA.sqSide ^= 1, FA.selCol = FA.selRow = -1;
    }
  } else if (y < 46) {
    if (x < 114) fbSquadFormation();
    else if (x < 226) {
      if (!fbSqInMatch()) {
        fbLineupReset(FA.team[FA.sqSide], fbNOn());
        snprintf(FA.sqMsg, sizeof FA.sqMsg, "Varsayılan kadroya dönüldü");
      }
    } else
      return fbSquadClose(now);
  } else {
    int col = x < FBQ_RX - 2 ? 0 : 1;
    int row = (y - FBQ_LIST_Y) / fbSqRowH(col);
    if (row >= 0 && row < fbSqRows(col)) fbSquadPick(col, row);
  }
  FA.dirty = true;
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
  for (int t = 0; t < 2; t++)  // kırmızı kartlar
    for (int k = 0; k < m.reds[t] && k < 3; k++) fbUiRect((t ? 150 : 50) + k * 4, 4, 3, 10, FBC_BAD);
  int min = (int)(m.clock / 60);
  snprintf(s, sizeof s, "%d'", std::min(min + 1, m.half == 1 ? 45 : 90));
  if ((m.half == 1 && min >= 45) || min >= 90) snprintf(s, sizeof s, "%d+'", m.half == 1 ? 45 : 90);
  fbUiText(176, 3, s, FBC_ACC, FBF_S, FA_C);
  // kontrol edilen oyuncu(lar): ad ve kondisyon
  int x = 314;
  for (int c = 1; c >= 0; c--) {
    if (m.ctrl[c] < 0) continue;
    const FbPl& p = m.pl[m.ctrl[c]];
    char n[28];
    snprintf(n, sizeof n, "%d %s", p.num, p.name ? p.name : "");
    fbFit(n, FBF_S, m.ctrl[1 - c] >= 0 ? 52 : 100);
    fbUiText(x, 2, n, fbHumC[c], FBF_S, FA_R);
    int w = fbTextW(n, FBF_S);
    fbUiRect(x - w, 15, w, 2, FBC_LINE);
    fbUiRect(x - w, 15, (int)(w * (1 - p.fatigue)), 2, p.fatigue > 0.5f ? FBC_BAD : FBC_GOOD);
    x -= w + 8;
  }
  // tekrar: köşede yanıp sönen kırmızı nokta, altta ince şeritler
  if (fbRp.on) {
    fbUiRect(0, FB_TOP, FB_SW, 3, FBC_BAR), fbUiRect(0, FB_SH - 3, FB_SW, 3, FBC_BAR);
    fbUiPanel(6, FB_TOP + 7, 74, 18, FBC_BAR, FBC_BAR);
    if ((now / 400) & 1) fbUiRect(12, FB_TOP + 13, 6, 6, FBC_BAD);
    fbUiText(24, FB_TOP + 9, "TEKRAR", FBC_TEXT, FBF_S);
    fbUiText(FB_SW - 6, FB_SH - 18, "PAS: geç", FBC_TEXT2, FBF_S, FA_R);
  }
  // olay yazısı
  if (!fbRp.on && FA.bannerUntil && (int32_t)(FA.bannerUntil - now) > 0) {
    bool big = !strcmp(FA.banner, "GOL!");
    int h = big ? (FA.banner2[0] ? 46 : 32) : FA.banner2[0] ? 38 : 22;
    int y = 60;
    fbUiDim(0, y, FB_SW, h);
    fbUiRect(0, y, 6, h, FA.bannerCol);
    fbUiText(160, y + 3, FA.banner, big ? FBC_ACC : FBC_TEXT, big ? FBF_L : FBF_M, FA_C);
    if (FA.banner2[0]) fbUiText(160, y + (big ? 29 : 21), FA.banner2, big ? FBC_TEXT : FBC_TEXT2, big ? FBF_M : FBF_S, FA_C);
  }
  // duran top ipuçları (insan kullanıyorsa)
  const char* hint = nullptr;
  for (int c = 0; c < 2 && !hint; c++) {
    if (m.ctrl[c] < 0) continue;
    if (m.phase == FBP_PENALTY && m.ctrl[c] == m.taker) hint = "ŞUT basılı: güç · çubuk yukarı/aşağı: köşe";
    else if (m.phase == FBP_PENALTY && m.pl[m.ctrl[c]].slot == 0) hint = "Kaleci: çubukla yön seç, o yana atlar";
    else if (m.phase == FBP_FREEKICK && m.ctrl[c] == m.taker && m.wallN && !m.indirect) hint = "ŞUT: kaleye · PAS: kısa · çubuk: falso";
    else if (m.phase == FBP_FREEKICK && m.ctrl[c] == m.taker && m.indirect) hint = "Endirekt serbest vuruş: pas ver";
  }
  if (hint) {
    fbUiDim(0, FB_MAP_Y - 18, FB_SW, 15);
    fbUiText(160, FB_MAP_Y - 17, hint, FBC_ACC, FBF_S, FA_C);
  }
  // bağlı telefon yoksa ipucu
  if (m.in[0].team < 0 && m.in[1].team < 0) fbUiText(160, FB_TOP + 2, "Telefon bağlı değil: bilgisayar oynuyor", FBC_TEXT2, FBF_S, FA_C);
}

// İstatistik kutusu (devre arası, maç sonu, duraklatma)
static const int FBS_PX = 10, FBS_PY = 24, FBS_PW = 300, FBS_PH = 210;
static void fbBuildStats(const char* title, const char* const* btns, int nb) {
  FbMatch& m = *FM;
  int px = FBS_PX, py = FBS_PY, pw = FBS_PW, ph = FBS_PH;
  fbUiDim(0, FB_TOP, FB_SW, FB_SH - FB_TOP);
  fbUiPanel(px, py, pw, ph, FBC_SURF, FBC_LINE);
  fbUiText(160, py + 4, title, FBC_ACC, FBF_M, FA_C);
  char s[44];
  snprintf(s, sizeof s, "%s  %d - %d  %s", FB_TEAMS[m.teamDef[0]].abbr, m.score[0], m.score[1], FB_TEAMS[m.teamDef[1]].abbr);
  fbUiText(160, py + 20, s, FBC_TEXT, FBF_L, FA_C);
  uint32_t pt = m.possTicks[0] + m.possTicks[1];
  int pa = pt ? (int)(m.possTicks[0] * 100 / pt) : 50;
  struct Row { const char* k; int a, b; bool pct; } rows[] = {
      {"Topla oynama", pa, 100 - pa, true},
      {"Şut", m.shots[0], m.shots[1], false},
      {"İsabetli şut", m.onTarget[0], m.onTarget[1], false},
      {"Pas isabeti", m.passes[0] ? m.passOk[0] * 100 / m.passes[0] : 0, m.passes[1] ? m.passOk[1] * 100 / m.passes[1] : 0, true},
      {"Korner", m.corners[0], m.corners[1], false},
      {"Faul", m.fouls[0], m.fouls[1], false},
      {"Ofsayt", m.offsides[0], m.offsides[1], false},
      {"Sarı kart", m.yellows[0], m.yellows[1], false},
      {"Kırmızı kart", m.reds[0], m.reds[1], false},
  };
  for (int i = 0; i < 9; i++) {
    int y = py + 46 + i * 13;
    snprintf(s, sizeof s, rows[i].pct ? "%d%%" : "%d", rows[i].a);
    fbUiText(px + 50, y, s, FBC_TEXT, FBF_S, FA_C);
    fbUiText(160, y, rows[i].k, FBC_TEXT2, FBF_S, FA_C);
    snprintf(s, sizeof s, rows[i].pct ? "%d%%" : "%d", rows[i].b);
    fbUiText(px + pw - 50, y, s, FBC_TEXT, FBF_S, FA_C);
  }
  int bw = (pw - 16 - (nb - 1) * 6) / nb;
  for (int i = 0; i < nb; i++) {
    int bx = px + 8 + i * (bw + 6);
    bool sel = i == FA.pauseSel;
    fbUiPanel(bx, py + ph - 36, bw, 28, sel ? FBC_ACC : FBC_BG, sel ? FBC_ACC : FBC_LINE);
    fbUiText(bx + bw / 2, py + ph - 29, btns[i], sel ? FBC_BAR : FBC_TEXT, FBF_S, FA_C);
  }
}
static const char* const FB_PAUSE_BTN[] = {"Devam", "Değişiklik", "Maçı bitir", "Araçlar"};
static const char* const FB_HALF_BTN[] = {"Değişiklik", "2. yarıya başla"};
static const char* const FB_END_BTN[] = {"Rövanş", "Menü"};
static int fbBtnCount() { return FA.screen == FA_PAUSE ? 4 : 2; }
static int fbStatsBtnAt(int x, int y, int nb) {
  int px = FBS_PX, py = FBS_PY, pw = FBS_PW, ph = FBS_PH;
  if (y < py + ph - 40 || y > py + ph - 4) return -1;
  int bw = (pw - 16 - (nb - 1) * 6) / nb;
  for (int i = 0; i < nb; i++) {
    int bx = px + 8 + i * (bw + 6);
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
      fbBuildHud(now), fbBuildStats(t, FB_PAUSE_BTN, 4);
      break;
    }
    case FA_HALF: fbBuildHud(now), fbBuildStats("Devre arası", FB_HALF_BTN, 2); break;
    case FA_END: fbBuildHud(now), fbBuildStats("Maç sonu", FB_END_BTN, 2); break;
    case FA_SQUAD: fbBuildSquad(); break;
  }
}

// --- seçimler ---
static int fbSubSide() {  // değişiklik ekranı önce hangi takımı açsın
  if (FM->in[0].team >= 0) return FM->in[0].team;
  if (FM->in[1].team >= 0) return FM->in[1].team;
  return 0;
}
static void fbPauseChoose(int i, uint32_t now, int c = -1) {
  if (FA.screen == FA_PAUSE) {
    if (i == 0) FA.screen = FA_MATCH, FA.lastMs = now;
    else if (i == 1) return fbOpenSquad(c >= 0 && FM->in[c].team >= 0 ? FM->in[c].team : fbSubSide(), FA_PAUSE);
    else if (i == 2) FA.screen = FA_MENU;
    else if (i == 3) FA.wantExit = true;
  } else if (FA.screen == FA_HALF) {
    if (i == 0) return fbOpenSquad(c >= 0 && FM->in[c].team >= 0 ? FM->in[c].team : fbSubSide(), FA_HALF);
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
    if (x < 82) FA.minIdx = (uint8_t)((FA.minIdx + 1) % sizeof FB_MINUTES);
    else if (x < 158) FA.diff = (uint8_t)((FA.diff + 1) % 3);
    else if (x < 236) FA.size = (uint8_t)((FA.size + 2) % 3);  // 7 → 5 → 11 → 7
    else FA.zoom = (uint8_t)((FA.zoom + 1) % 3);
  } else if (y >= FBM_CHIP2_Y && y < FBM_CHIP2_Y + FBM_CHIP_H) {
    if (x < 110) FA.mode = (uint8_t)((FA.mode + 1) % FM_N);
    else if (x < 186) fbToneNext();
    else return fbOpenSquad(0, FA_MENU);
  } else if (y >= FBM_BTN_Y - 4) {
    if (x < 114) {
      fbSettingsSave();
      FA.wantExit = true;
    } else
      fbStartMatch(now * 2654435761u + 7);
    return;
  } else {
    return;
  }
  FA.settingsDirty = true;
  FA.dirty = true;
}

// Dokunuş (yalnız basış anı)
static void fbAppTap(int x, int y, uint32_t now) {
  switch (FA.screen) {
    case FA_MENU: fbMenuTap(x, y, now); break;
    case FA_MATCH: FA.screen = FA_PAUSE, FA.pauseSel = 0, FA.dirty = true; break;
    case FA_SQUAD: fbSquadTap(x, y, now); break;
    default: {
      int i = fbStatsBtnAt(x, y, fbBtnCount());
      if (i >= 0) fbPauseChoose(i, now);
      break;
    }
  }
}

// Telefonla menü, kadro ve duraklatma: kol seçer, PAS onaylar, duraklat tuşu geri/tamam
static void fbPadMenu(uint32_t now) {
  for (int c = 0; c < 2; c++) {
    FbPad& p = fbPads[c];
    if (!p.port) {
      FA.prevHeld[c] = 0;
      continue;
    }
    int dir = p.jx > 0.6f ? 1 : p.jx < -0.6f ? -1 : 0;
    int dy = p.jy > 0.6f ? 1 : p.jy < -0.6f ? -1 : 0;
    bool tapDir = dir != 0 && dir != FA.joyLatch[c];
    bool tapY = dy != 0 && dy != FA.joyLatchY[c];
    FA.joyLatch[c] = (int8_t)dir, FA.joyLatchY[c] = (int8_t)dy;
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
        FA.settingsDirty = FA.dirty = true;
      }
      if (c == 0 && (rel & FB_B_PASS)) fbStartMatch(now * 2654435761u + 3);
      else if (rel & FB_B_SWITCH) fbOpenSquad(side, FA_MENU);
    } else if (FA.screen == FA_SQUAD) {
      if (FA.mode == FM_VERSUS && fbPadCount() == 2 && c != FA.sqSide) continue;  // her kişi kendi takımını
      if (tapY) FA.curRow = (uint8_t)((FA.curRow + dy + fbSqRows(FA.curCol)) % fbSqRows(FA.curCol)), FA.dirty = true;
      if (tapDir) {
        FA.curCol ^= 1;
        if (FA.curRow >= fbSqRows(FA.curCol)) FA.curRow = (uint8_t)(fbSqRows(FA.curCol) - 1);
        FA.dirty = true;
      }
      if (rel & FB_B_PASS) fbSquadPick(FA.curCol, FA.curRow);
      if (rel & FB_B_SHOT) FA.selCol = FA.selRow = -1, FA.dirty = true;  // seçimi bırak
      if (rel & FB_B_THRU) fbSquadFormation();
      if (pauseEdge || (rel & FB_B_SWITCH)) fbSquadClose(now);
    } else if (FA.screen == FA_MATCH) {
      if (pauseEdge) FA.screen = FA_PAUSE, FA.pauseSel = 0, FA.dirty = true;
    } else {
      int nb = fbBtnCount();
      if (tapDir) FA.pauseSel = (uint8_t)((FA.pauseSel + dir + nb) % nb), FA.dirty = true;
      if (rel & FB_B_PASS) fbPauseChoose(FA.pauseSel, now, c);
      else if (pauseEdge && FA.screen == FA_PAUSE) fbPauseChoose(0, now, c);
    }
  }
}

static void fbRpRecord() {
  const FbMatch& m = *FM;
  if (m.phase != FBP_PLAY && m.phase != FBP_GOAL) {  // duran topta kayıt baştan (tekrar sıçramasın)
    fbRp.n = 0, fbRp.sub = 0, fbRp.done = false;
    return;
  }
  if (m.phase == FBP_GOAL && m.phaseT > 0.7f) return;  // golden sonra 0,7 sn: file ve ilk sevinç
  if (m.phase == FBP_PLAY) fbRp.done = false;
  if (++fbRp.sub < FB_RP_EVERY) return;
  fbRp.sub = 0;
  FbSnap& f = fbRp.fr[fbRp.head];
  for (int i = 0; i < 2 * FB_NP; i++) {
    const FbPl& p = m.pl[i];
    FbSnapP& q = f.p[i];
    q.x = (int16_t)(fbClamp(p.x, -100, 120) * 256), q.y = (int16_t)(fbClamp(p.y, -100, 120) * 256);
    q.dir = (uint8_t)(int)(p.dir * (256 / 6.2831853f));
    q.anim = (uint8_t)(int)(fmodf(p.anim, 64) * 4);
    q.fl = (p.slide > 0 ? 1 : 0) | (p.stun > 0.3f ? 2 : 0) | (fbLen(p.vx, p.vy) >= 0.6f ? 4 : 0);
  }
  f.bx = (int16_t)(fbClamp(m.b.x, -100, 120) * 256), f.by = (int16_t)(fbClamp(m.b.y, -100, 120) * 256);
  f.bz = (int16_t)(fbClamp(m.b.z, 0, 100) * 256);
  fbRp.head = (fbRp.head + 1) % FB_RP_N;
  if (fbRp.n < FB_RP_N) fbRp.n++;
}
// Kayıttaki k. kareyi (kesirli: iki kare arası doğrusal) sahaya koyar
static void fbRpApply(float k) {
  FbMatch& m = *FM;
  int a = (int)k;
  if (a >= fbRp.n - 1) a = fbRp.n - 1, k = (float)a;
  int b = a + 1 < fbRp.n ? a + 1 : a;
  float u = k - a;
  int base = (fbRp.head - fbRp.n + FB_RP_N) % FB_RP_N;
  const FbSnap& A = fbRp.fr[(base + a) % FB_RP_N];
  const FbSnap& B = fbRp.fr[(base + b) % FB_RP_N];
  for (int i = 0; i < 2 * FB_NP; i++) {
    FbPl& p = m.pl[i];
    const FbSnapP &qa = A.p[i], &qb = B.p[i];
    p.x = (qa.x + (qb.x - qa.x) * u) / 256.0f, p.y = (qa.y + (qb.y - qa.y) * u) / 256.0f;
    const FbSnapP& q = u < 0.5f ? qa : qb;
    p.dir = q.dir * (6.2831853f / 256);
    p.anim = q.anim / 4.0f;
    p.slide = (q.fl & 1) ? 0.1f : 0, p.stun = (q.fl & 2) ? 0.5f : 0;
    float sp = (q.fl & 4) ? 3.0f : 0;
    p.vx = cosf(p.dir) * sp, p.vy = sinf(p.dir) * sp;
  }
  m.b.x = (A.bx + (B.bx - A.bx) * u) / 256.0f, m.b.y = (A.by + (B.by - A.by) * u) / 256.0f;
  m.b.z = (A.bz + (B.bz - A.bz) * u) / 256.0f;
  m.b.vx = (B.bx - A.bx) / 256.0f * (60.0f / FB_RP_EVERY), m.b.vy = m.b.vz = 0;
  m.b.owner = -1;
}
static void fbRpStart() {
  fbRp.on = true, fbRp.done = true, fbRp.t = 0;
  memcpy(fbRp.plBak, FM->pl, sizeof fbRp.plBak);
  fbRp.bBak = FM->b;
  for (int c = 0; c < 2; c++) fbRp.held[c] = fbPads[c].held;
  FA.bannerUntil = 0;
  fbRpApply(0);
}
static void fbRpEnd() {
  fbRp.on = false;
  memcpy(FM->pl, fbRp.plBak, sizeof fbRp.plBak);
  FM->b = fbRp.bBak;
  FA.acc = 0;
}
// Tekrar sürerken bir kare: ağır çekim ilerler; PAS ya da ŞUT ile geçilir
static void fbRpFrame(float dt) {
  bool skip = false;
  for (int c = 0; c < 2; c++) {
    uint8_t h = fbPads[c].held, e = h & ~fbRp.held[c];
    if (e & (FB_B_PASS | FB_B_SHOT)) skip = true;
    fbRp.held[c] = h;
  }
  fbRp.t += dt * (60.0f / FB_RP_EVERY) * (fbRp.t < fbRp.n - FB_RP_SLOWN ? 1.0f : FB_RP_SLOW);
  if (skip || fbRp.t >= fbRp.n - 1) {
    fbRpEnd();
    return;
  }
  fbRpApply(fbRp.t);
}

// Bir kare: telefonlar, adımlar, olaylar. Dönüş: ekran çizilmeli mi
static bool fbAppFrame(uint32_t now) {
  fbNetPoll(now);
  uint8_t sig = (uint8_t)((fbPads[0].port ? 1 : 0) | (fbPads[1].port ? 2 : 0));
  if (sig != FA.padSig) {
    FA.padSig = sig;
    FA.dirty = true;
    if (FM && FA.screen != FA_MENU && !(FA.screen == FA_SQUAD && FA.sqBack == FA_MENU)) fbAssignPads();
  }
  fbPadMenu(now);
  if (FA.screen == FA_MATCH) {
    float dt = FA.lastMs ? (now - FA.lastMs) / 1000.0f : FB_DT;
    FA.lastMs = now;
    if (dt > 0.1f) dt = 0.1f;  // takılma: en çok 6 adım
    if (fbRp.on) {
      fbRpFrame(dt);
    } else {
      FA.acc += dt;
      while (FA.acc >= FB_DT && FA.screen == FA_MATCH && !fbRp.on) {
        for (int c = 0; c < 2; c++)
          if (FM->in[c].team >= 0) fbFeed(FM->in[c], fbPads[c].jx, fbPads[c].jy, fbPads[c].held);
        fbStep();
        FA.acc -= FB_DT;
        fbHandleEvents(now);
        fbRpRecord();
        if (FM->phase == FBP_GOAL && FM->phaseT >= FB_RP_AT && !fbRp.done && fbRp.n >= 20) fbRpStart();
      }
    }
    fbCamUpdate(dt);
    fbSendState(now, false);
    return true;
  }
  if (fbRp.on) fbRpEnd();  // duraklatınca tekrar biter (oyuncular yerine)
  FA.lastMs = now;
  fbSendState(now, false);
  bool d = FA.dirty;
  FA.dirty = false;
  return d;
}

// Çizimden önce bir kez (her kare)
static bool fbAppPitch() { return FA.screen != FA_MENU && FA.screen != FA_SQUAD; }
static void fbAppPrep(uint32_t now) {
  if (fbAppPitch()) fbFramePrep();
  fbBuildScreen(now);
}

// Bant: saha (maçta) + ekran öğeleri
static void fbAppBand(int y0, int h, uint16_t* buf) {
  if (fbAppPitch()) fbRenderBand(y0, h, buf);
  for (int k = 0; k < h; k++) fbUiRow(y0 + k, buf + k * FB_SW);
}

static void fbAppInit() {
  FM = &fbMatchMem;  // menüde de geçerli (renkler için)
  fbStoreInit();
  fbNameReq = fbOnNameReq;
  FA.team[0] = 0, FA.team[1] = 1;
  fbSettingsLoad();
  fbMatchMem.teamDef[0] = FA.team[0], fbMatchMem.teamDef[1] = FA.team[1];
  fbApplyTone();
  fbCamInit();
}
