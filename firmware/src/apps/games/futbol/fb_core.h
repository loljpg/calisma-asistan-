#pragma once
// Futbol · oyun motoru: fizik (3B top, falso, sekme, ilk dokunuş; oyuncu ivmesi ve dönüşü), kurallar
// (santra, taç, korner, aut, gol, devre), yapay zekâ (diziliş, pres, pas/şut kararı, kaleci).
// Saf C++: ekran ve ağ bilmez (bilgisayarda test/futbol ile maç maç denenir).
//
// Dünya: metre ve saniye. x sahanın boyu (0 … 105, takım 0 ilk yarıda +x'e hücum eder), y eni
// (0 uzak taç çizgisi … 68 yakın taç çizgisi), z yükseklik. Sabit adım: 1/60 sn.
#include <math.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "fb_data.h"

static const float FB_L = 105.0f, FB_W = 68.0f;
static const float FB_GOAL_W = 7.32f, FB_GOAL_H = 2.44f, FB_POST_R = 0.06f, FB_BALL_R = 0.11f;
static const float FB_DT = 1.0f / 60.0f, FB_G = 9.81f;
static const int FB_NP = 11;  // takım başına sahadaki oyuncu

enum FbFormation : uint8_t { FF_442, FF_4231, FF_433, FF_N };
// Diziliş yerleri: x 0 (kendi kalesi) … 1 (rakip kale), y 0 … 1. Sıra kadrodaki ilk 11'le aynı.
static const float FB_FORM[FF_N][FB_NP][2] = {
    {{0.02f, 0.5f}, {0.22f, 0.86f}, {0.17f, 0.62f}, {0.17f, 0.38f}, {0.22f, 0.14f}, {0.42f, 0.62f}, {0.42f, 0.38f},
     {0.48f, 0.88f}, {0.48f, 0.12f}, {0.68f, 0.40f}, {0.70f, 0.60f}},  // 4-4-2
    {{0.02f, 0.5f}, {0.22f, 0.86f}, {0.17f, 0.62f}, {0.17f, 0.38f}, {0.22f, 0.14f}, {0.36f, 0.62f}, {0.36f, 0.38f},
     {0.58f, 0.86f}, {0.58f, 0.14f}, {0.56f, 0.50f}, {0.72f, 0.50f}},  // 4-2-3-1 (9: 10 numara)
    {{0.02f, 0.5f}, {0.22f, 0.86f}, {0.17f, 0.62f}, {0.17f, 0.38f}, {0.22f, 0.14f}, {0.36f, 0.50f}, {0.46f, 0.70f},
     {0.66f, 0.86f}, {0.66f, 0.14f}, {0.46f, 0.30f}, {0.72f, 0.50f}},  // 4-3-3
};

// ---------------------------------------------------------------------------------------------------------
// Küçük yardımcılar
// ---------------------------------------------------------------------------------------------------------
static inline float fbClamp(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static inline float fbLen(float x, float y) { return sqrtf(x * x + y * y); }
static inline float fbWrapA(float a) {
  while (a > (float)M_PI) a -= 2 * (float)M_PI;
  while (a < -(float)M_PI) a += 2 * (float)M_PI;
  return a;
}
static uint32_t fbRngS = 12345;
static inline uint32_t fbRng() {
  fbRngS ^= fbRngS << 13, fbRngS ^= fbRngS >> 17, fbRngS ^= fbRngS << 5;
  return fbRngS;
}
static inline float fbRand() { return (fbRng() & 0xFFFFFF) / (float)0x1000000; }  // 0 … 1
static inline float fbRandS() { return fbRand() * 2 - 1; }                         // −1 … 1

// ---------------------------------------------------------------------------------------------------------
// Durum
// ---------------------------------------------------------------------------------------------------------
struct FbPl {  // sahadaki oyuncu
  float x, y, vx, vy, dir;  // dir: yüzün baktığı açı (radyan; 0 = +x)
  uint8_t team, slot;       // slot: dizilişteki yer (0 kaleci)
  uint8_t pac, sho, pas, dri, def, phy;
  uint8_t num, skin, hair, pos;
  const char* name;
  float tx, ty;          // yapay zekânın gitmek istediği yer
  float stun, slide;     // yere düşme / kayma süresi (sn)
  float kickCd;          // vuruştan sonra topa dokunamama
  float holdBall;        // kaleci topu tutuyor (sn)
  float anim;            // koşu adımı evresi
  float sprint;          // 0 … 1 (koşu tuşu ya da yapay zekâ)
  float fatigue;         // 0 … 1 (sonraki tur: kondisyon)
  int8_t human;          // −1 yapay zekâ, 0/1: kontrolcü
};

struct FbBall {
  float x, y, z, vx, vy, vz;
  float spin;     // yan falso (−1 … 1): havada eğri, yerde az
  int8_t owner;   // topa sahip oyuncu (sürüyor) ya da −1
  int8_t last;    // son dokunan oyuncu (0..21)
  int8_t kicker;  // son vuran (ofsayt ve asist için)
  float shotT;    // şut sayılır (kaleci tepki verir) süresi
};

enum FbPhase : uint8_t { FBP_KICKOFF, FBP_PLAY, FBP_THROW, FBP_CORNER, FBP_GOALKICK, FBP_FREEKICK, FBP_GOAL, FBP_HALF, FBP_END };

struct FbInput {  // bir kontrolcünün o anki durumu (telefon ya da test)
  float jx, jy;          // −1 … 1 (ekran yönü: jx sağa, jy aşağı = yakın taç)
  uint8_t held;          // basılı tuşlar (FB_B_*)
  uint8_t pressed;       // bu karede basılanlar
  uint8_t released;      // bu karede bırakılanlar
  float holdT[8];        // tuşun basılı kaldığı süre (bırakınca güç)
  int8_t team;           // −1: bağlı değil
};
enum : uint8_t { FB_B_PASS = 1, FB_B_SHOT = 2, FB_B_THRU = 4, FB_B_LOB = 8, FB_B_RUN = 16, FB_B_SWITCH = 32, FB_B_SLIDE = 64 };

struct FbEvent {  // ekrana ve telefona giden olaylar (gol, faul, titreşim)
  uint8_t kind, team, who;
};
enum : uint8_t { FBE_GOAL = 1, FBE_POST, FBE_SAVE, FBE_FOUL, FBE_OUT, FBE_HALF, FBE_END, FBE_KICK, FBE_TACKLE, FBE_WHISTLE };

struct FbMatch {
  FbPl pl[2 * FB_NP];
  FbBall b;
  uint8_t teamDef[2];      // FB_TEAMS sırası
  uint8_t formation[2];
  uint8_t score[2];
  uint8_t half;            // 1, 2
  uint8_t phase;
  float phaseT;            // evrede geçen süre
  float clock;             // maç saati (sn, 0 … 5400)
  float timeScale;         // maç saati / gerçek saniye (ör. 5 dk'lık maç: 18)
  int8_t restartTeam;      // duran topu kullanan takım
  int8_t taker;            // duran topu kullanacak oyuncu
  float rx, ry;            // duran top yeri
  int8_t kickoffTeam;      // ilk yarıyı başlatan
  uint8_t difficulty;      // 0 kolay 1 normal 2 zor (yapay zekâ karar hızı ve isabeti)
  float aiT[2 * FB_NP];    // yapay zekânın bir sonraki karar zamanı
  int8_t ctrl[2];          // kontrolcülerin yönettiği oyuncu (−1)
  FbInput in[2];
  float ballSide;          // topun hangi takımda olduğu duygusu (−1 … 1, takım 0 için +)
  int8_t poss;             // son topa sahip olan takım
  uint32_t ticks;
  // istatistik
  uint16_t shots[2], onTarget[2], passes[2], passOk[2], possTicks[2], fouls[2], corners[2];
  int8_t passFrom;         // son pas (tutarlılık için)
  uint32_t kickAt;         // son vuruşun adımı (rakiplerin tepki gecikmesi)
  int8_t gotFrom[2 * FB_NP];  // oyuncunun son pası kimden aldığı (yapay zekâ hemen geri vermesin)
  FbEvent ev[16];
  uint8_t evN;
};

static FbMatch* FM = nullptr;
#ifdef FB_DEBUG
static int fbDbgPassLostOpp = 0, fbDbgPassOut = 0, fbDbgBadTouch = 0, fbDbgPassTm = 0;
#endif

static inline void fbEvent(uint8_t kind, int team, int who) {
  if (FM->evN < 16) FM->ev[FM->evN++] = {kind, (uint8_t)team, (uint8_t)who};
}
// Takımın hücum yönü (+1: +x'e). İkinci yarıda yer değişir.
static inline float fbAtkDir(int team) { return ((team == 0) == (FM->half == 1)) ? 1.0f : -1.0f; }
static inline float fbOppGoalX(int team) { return fbAtkDir(team) > 0 ? FB_L : 0.0f; }
static inline float fbOwnGoalX(int team) { return fbAtkDir(team) > 0 ? 0.0f : FB_L; }
static inline int fbTeamOf(int i) { return i / FB_NP; }

// Oyuncu değerleri 0..99 → 0..1
static inline float fbS(uint8_t v) { return v / 99.0f; }
static float fbTopSpeed(const FbPl& p) { return (6.2f + 2.6f * fbS(p.pac)) * (1 - 0.12f * p.fatigue); }
static float fbJogSpeed(const FbPl& p) { return 4.4f + 1.2f * fbS(p.pac); }
static float fbAccel(const FbPl& p) { return 5.0f + 3.0f * fbS(p.pac); }

// ---------------------------------------------------------------------------------------------------------
// Kadro kurulumu
// ---------------------------------------------------------------------------------------------------------
static FbPlayerDef fbGenPlayer(int team, int k, uint8_t power) {
  uint32_t h = (uint32_t)(team * 7919 + k * 104729 + 17);
  auto rnd = [&h]() {
    h ^= h << 13, h ^= h >> 17, h ^= h << 5;
    return h;
  };
  static char names[2][FB_NP + 5][20];
  FbPlayerDef d{};
  int slot = team & 1;
  snprintf(names[slot][k % (FB_NP + 5)], 20, "%s %s", FB_GEN_FIRST[rnd() % 14], FB_GEN_LAST[rnd() % 32]);
  d.name = names[slot][k % (FB_NP + 5)];
  d.num = k == 0 ? 1 : (uint8_t)(2 + k);
  d.pos = k == 0 || k == 11 ? FP_GK : k <= 4 ? FP_DF : k <= 8 ? FP_MF : FP_FW;
  d.skin = (uint8_t)(rnd() % 5);
  d.hair = (uint8_t)(rnd() % 5);
  auto v = [&](int base) { return (uint8_t)fbClamp(base + (int)(rnd() % 13) - 6, 30, 95); };
  int p = power;
  switch (d.pos) {
    case FP_GK: d.pac = v(p - 25), d.sho = 20, d.pas = v(p - 15), d.dri = v(p - 30), d.def = v(p + 2), d.phy = v(p - 4); break;
    case FP_DF: d.pac = v(p - 2), d.sho = v(p - 22), d.pas = v(p - 8), d.dri = v(p - 12), d.def = v(p + 4), d.phy = v(p + 2); break;
    case FP_MF: d.pac = v(p), d.sho = v(p - 6), d.pas = v(p + 4), d.dri = v(p + 2), d.def = v(p - 10), d.phy = v(p - 4); break;
    default: d.pac = v(p + 4), d.sho = v(p + 4), d.pas = v(p - 6), d.dri = v(p + 2), d.def = v(p - 30), d.phy = v(p); break;
  }
  return d;
}
static FbPlayerDef fbSquadPlayer(int teamDef, int k, int side) {
  const FbTeamDef& t = FB_TEAMS[teamDef];
  if (t.squadN > k) return t.squad[k];
  return fbGenPlayer(teamDef * 2 + side, k, t.power);
}

// Diziliş yeri (dünya): takım, yer, hücumda mı
static void fbHome(int team, int slot, float& hx, float& hy) {
  const float* f = FB_FORM[FM->formation[team]][slot];
  float d = fbAtkDir(team);
  float fx = f[0];
  hx = fbOwnGoalX(team) + d * fx * FB_L;
  hy = (0.06f + 0.88f * f[1]) * FB_W;
  if (d < 0) hy = FB_W - hy;  // aynalanmış: sağ bek hep kendi sağında
}

static void fbPlace(int i, float x, float y) {
  FbPl& p = FM->pl[i];
  p.x = x, p.y = y, p.vx = p.vy = 0;
  p.tx = x, p.ty = y;
  p.dir = fbAtkDir(p.team) > 0 ? 0 : (float)M_PI;
}

// Santra dizilişi: herkes kendi yarısında; santrayı yapan takımın iki oyuncusu ortada
static void fbKickoffSetup(int team) {
  FbMatch& m = *FM;
  m.b = FbBall{FB_L / 2, FB_W / 2, 0, 0, 0, 0, 0, -1, -1, -1, 0};
  for (int i = 0; i < 2 * FB_NP; i++) {
    FbPl& p = m.pl[i];
    float hx, hy;
    fbHome(p.team, p.slot, hx, hy);
    float own = fbOwnGoalX(p.team), d = fbAtkDir(p.team);
    float rel = (hx - own) * d;          // kendi kalesinden uzaklık
    rel = fbClamp(rel * 0.92f, 1, 50.5f);  // kendi yarısında
    if (p.team != team) rel = fminf(rel, 42.0f);  // santra çemberinin dışı
    fbPlace(i, own + d * rel, hy);
    p.stun = p.slide = p.kickCd = p.holdBall = 0;
  }
  // iki forvet ortada
  int a = team * FB_NP + 10, b = team * FB_NP + 9;
  float d = fbAtkDir(team);
  fbPlace(a, FB_L / 2 - d * 0.6f, FB_W / 2);
  fbPlace(b, FB_L / 2 - d * 1.0f, FB_W / 2 + 6);
  m.taker = (int8_t)a;
  m.restartTeam = (int8_t)team;
  m.rx = FB_L / 2, m.ry = FB_W / 2;
  m.phase = FBP_KICKOFF;
  m.phaseT = 0;
}

static void fbMatchInit(FbMatch& m, int teamA, int teamB, float matchMinutes, uint32_t seed) {
  memset(&m, 0, sizeof m);
  FM = &m;
  fbRngS = seed ? seed : 1;
  m.teamDef[0] = (uint8_t)teamA, m.teamDef[1] = (uint8_t)teamB;
  m.formation[0] = FB_TEAMS[teamA].formation, m.formation[1] = FB_TEAMS[teamB].formation;
  m.timeScale = 90.0f * 60.0f / (matchMinutes * 60.0f);
  m.half = 1;
  m.difficulty = 1;
  m.ctrl[0] = m.ctrl[1] = -1;
  m.in[0].team = m.in[1].team = -1;
  m.passFrom = -1;
  memset(m.gotFrom, -1, sizeof m.gotFrom);
  for (int t = 0; t < 2; t++)
    for (int k = 0; k < FB_NP; k++) {
      FbPl& p = m.pl[t * FB_NP + k];
      FbPlayerDef d = fbSquadPlayer(m.teamDef[t], k, t);
      p.team = (uint8_t)t, p.slot = (uint8_t)k;
      p.name = d.name, p.num = d.num, p.skin = d.skin, p.hair = d.hair, p.pos = d.pos;
      p.pac = d.pac, p.sho = d.sho, p.pas = d.pas, p.dri = d.dri, p.def = d.def, p.phy = d.phy;
      p.human = -1;
    }
  m.kickoffTeam = (int8_t)(fbRng() & 1);
  fbKickoffSetup(m.kickoffTeam);
}

// ---------------------------------------------------------------------------------------------------------
// Top fiziği
// ---------------------------------------------------------------------------------------------------------
static float fbRollDecel(float v) { return 1.1f + 0.075f * v; }  // çimde yuvarlanma yavaşlaması (m/sn²)

// Top, kale direklerine ve üst direğe çarpar mı (x: kale çizgisi)
static bool fbPostHit(FbBall& b, float gx) {
  bool hit = false;
  const float py[2] = {FB_W / 2 - FB_GOAL_W / 2, FB_W / 2 + FB_GOAL_W / 2};
  float r = FB_POST_R + FB_BALL_R;
  if (b.z < FB_GOAL_H) {
    for (float yy : py) {
      float dx = b.x - gx, dy = b.y - yy, d = fbLen(dx, dy);
      if (d < r && d > 1e-4f) {
        float nx = dx / d, ny = dy / d, vn = b.vx * nx + b.vy * ny;
        if (vn < 0) {
          b.vx -= 1.7f * vn * nx, b.vy -= 1.7f * vn * ny;
          b.x = gx + nx * r, b.y = yy + ny * r;
          hit = true;
        }
      }
    }
  }
  // üst direk (y yönünde uzanan silindir)
  if (b.y > py[0] && b.y < py[1]) {
    float dx = b.x - gx, dz = b.z - FB_GOAL_H, d = fbLen(dx, dz);
    if (d < r && d > 1e-4f) {
      float nx = dx / d, nz = dz / d, vn = b.vx * nx + b.vz * nz;
      if (vn < 0) {
        b.vx -= 1.6f * vn * nx, b.vz -= 1.6f * vn * nz;
        b.x = gx + nx * r, b.z = FB_GOAL_H + nz * r;
        hit = true;
      }
    }
  }
  return hit;
}

// Bir adım: döndürür 0, ya da topun çıktığı yer (1 taç, 2 kale çizgisi dışı, 3 gol)
static int fbBallStep(FbBall& b, int& goalSide) {
  float sp = fbLen(b.vx, b.vy);
  if (b.z > 0.001f || b.vz > 0) {  // havada: yerçekimi, hava direnci, falso
    b.vz -= FB_G * FB_DT;
    float v3 = sqrtf(sp * sp + b.vz * b.vz);
    float k = 1 - 0.011f * v3 * FB_DT;
    b.vx *= k, b.vy *= k, b.vz *= k;
    if (sp > 1) {  // Magnus: hıza dik ivme
      float a = b.spin * 0.22f * sp;
      b.vx += -b.vy / sp * a * FB_DT, b.vy += b.vx / sp * a * FB_DT;
    }
    b.spin *= 1 - 0.35f * FB_DT;
  } else {  // yerde
    float dec = fbRollDecel(sp) * FB_DT;
    if (sp <= dec) b.vx = b.vy = 0;
    else {
      float k = (sp - dec) / sp;
      b.vx *= k, b.vy *= k;
    }
    if (sp > 1) {
      float a = b.spin * 0.05f * sp;
      b.vx += -b.vy / sp * a * FB_DT, b.vy += b.vx / sp * a * FB_DT;
    }
    b.spin *= 1 - 2.0f * FB_DT;
  }
  float px = b.x;
  b.x += b.vx * FB_DT, b.y += b.vy * FB_DT, b.z += b.vz * FB_DT;
  if (b.z < 0) {  // yere değdi: sekme
    b.z = 0;
    if (b.vz < -1.2f) {
      b.vz = -b.vz * 0.52f;
      b.vx *= 0.84f, b.vy *= 0.84f;
      b.spin *= 0.5f;
    } else
      b.vz = 0;
  }
  if (b.shotT > 0) b.shotT -= FB_DT;
  // kale ağzı ve direkler
  for (int g = 0; g < 2; g++) {
    float gx = g ? FB_L : 0;
    if (fabsf(b.x - gx) < 1.0f && fbPostHit(b, gx)) {
      fbEvent(FBE_POST, 0, 0);
      return 0;
    }
    bool crossed = g ? (px <= FB_L && b.x > FB_L) : (px >= 0 && b.x < 0);
    if (crossed) {
      bool inMouth = fabsf(b.y - FB_W / 2) < FB_GOAL_W / 2 - FB_BALL_R && b.z < FB_GOAL_H - FB_BALL_R;
      goalSide = g;
      if (inMouth) return 3;
      return 2;
    }
  }
  if (b.y < -FB_BALL_R || b.y > FB_W + FB_BALL_R) return 1;
  return 0;
}

// ---------------------------------------------------------------------------------------------------------
// Vuruşlar
// ---------------------------------------------------------------------------------------------------------
// Baskı: en yakın rakibin uzaklığına göre 0 … 1
static float fbPressure(int i) {
  const FbPl& p = FM->pl[i];
  float best = 99;
  for (int j = 0; j < 2 * FB_NP; j++) {
    if (FM->pl[j].team == p.team) continue;
    float d = fbLen(FM->pl[j].x - p.x, FM->pl[j].y - p.y);
    if (d < best) best = d;
  }
  return fbClamp(1 - (best - 0.8f) / 3.0f, 0, 1);
}

static void fbReleaseBall(int i) {
  FbBall& b = FM->b;
  b.owner = -1;
  b.last = b.kicker = (int8_t)i;
  FM->pl[i].kickCd = 0.28f;
  FM->poss = (int8_t)fbTeamOf(i);
  FM->kickAt = FM->ticks;
}

// Yerden pas: hedefe varınca ~arrive m/sn kalacak hızla
static void fbKickGround(int i, float tx, float ty, float arrive, float errScale) {
  FbPl& p = FM->pl[i];
  FbBall& b = FM->b;
  float dx = tx - b.x, dy = ty - b.y, d = fmaxf(0.5f, fbLen(dx, dy));
  // yuvarlanma: v² = va² + 2·ā·d, ā hıza bağlı (ortalama)
  float v0 = sqrtf(arrive * arrive + 2 * fbRollDecel(arrive + 4) * d);
  v0 = fbClamp(v0, 4, 27);
  float ang = atan2f(dy, dx);
  float body = fabsf(fbWrapA(ang - p.dir));            // gövde açısı: arkaya pas zor
  float err = (0.012f + 0.07f * (1 - fbS(p.pas)) + 0.05f * fbPressure(i) + 0.04f * body / (float)M_PI) * errScale;
  ang += fbRandS() * err;
  v0 *= 1 + fbRandS() * err * 0.8f;
  b.vx = cosf(ang) * v0, b.vy = sinf(ang) * v0;
  b.vz = 0, b.spin = fbRandS() * 0.05f;
  fbReleaseBall(i);
  fbEvent(FBE_KICK, p.team, i);
}

// Havadan: hedefe flight sn'de düşer
static void fbKickAir(int i, float tx, float ty, float flight, float errScale) {
  FbPl& p = FM->pl[i];
  FbBall& b = FM->b;
  float dx = tx - b.x, dy = ty - b.y, d = fbLen(dx, dy);
  float vh = d / flight * 1.12f;  // hava direnci payı
  float vz = FB_G * flight / 2;
  float ang = atan2f(dy, dx);
  float err = (0.02f + 0.08f * (1 - fbS(p.pas)) + 0.05f * fbPressure(i)) * errScale;
  ang += fbRandS() * err;
  vh *= 1 + fbRandS() * err;
  b.vx = cosf(ang) * vh, b.vy = sinf(ang) * vh, b.vz = vz * (1 + fbRandS() * err * 0.5f);
  b.spin = fbRandS() * 0.15f;
  b.z = fmaxf(b.z, 0.05f);
  fbReleaseBall(i);
  fbEvent(FBE_KICK, p.team, i);
}

// Şut: güç 0 … 1, aimY: kale ağzında hedef (−1 sol direk … 1 sağ direk, kalecinin bakışına göre değil dünya y)
static void fbShoot(int i, float power, float aimY, float curl) {
  FbPl& p = FM->pl[i];
  FbBall& b = FM->b;
  float gx = fbOppGoalX(p.team);
  float ty = FB_W / 2 + aimY * (FB_GOAL_W / 2 - 0.45f);
  float dx = gx - b.x, dy = ty - b.y, d = fbLen(dx, dy);
  float s = fbS(p.sho);
  float v = 15 + (12 + 7 * s) * power;
  float ang = atan2f(dy, dx);
  float body = fabsf(fbWrapA(ang - p.dir));
  float err = 0.015f + 0.05f * (1 - s) + 0.05f * power * power + 0.04f * fbPressure(i) + 0.05f * body / (float)M_PI +
              (b.z > 0.3f ? 0.04f : 0);
  ang += fbRandS() * err;
  // yükseklik: güç arttıkça top kalkar; uzaktan biraz daha yüksek
  float t = d / v;
  float zT = 0.25f + power * power * 2.0f + fbRandS() * err * 6;  // kaleye vardığındaki hedef yükseklik
  float vz = (zT - b.z + 0.5f * FB_G * t * t) / t;
  b.vx = cosf(ang) * v, b.vy = sinf(ang) * v, b.vz = fmaxf(0, vz);
  b.z = fmaxf(b.z, 0.02f);
  b.spin = curl + fbRandS() * 0.1f;
  b.shotT = 2.5f;
  fbReleaseBall(i);
  FM->shots[p.team]++;
  fbEvent(FBE_KICK, p.team, i);
}

// ---------------------------------------------------------------------------------------------------------
// Pas alıcısı seçimi: yöne (joystick ya da yapay zekâ) en uygun takım arkadaşı
// ---------------------------------------------------------------------------------------------------------
// Pas yolunun güvenliği: rakiplerin top yoluna en kısa uzaklığı (m)
static float fbLaneSafety(float ax, float ay, float bx, float by, int team) {
  float dx = bx - ax, dy = by - ay, L2 = dx * dx + dy * dy + 1e-3f, best = 99;
  for (int j = 0; j < 2 * FB_NP; j++) {
    const FbPl& o = FM->pl[j];
    if (o.team == team) continue;
    float t = fbClamp(((o.x - ax) * dx + (o.y - ay) * dy) / L2, 0.05f, 1.0f);
    float px = ax + dx * t, py = ay + dy * t, dd = fbLen(o.x - px, o.y - py);
    // uzaktaki pası yetişen rakip daha kolay keser
    dd -= t * sqrtf(L2) * 0.08f;
    if (dd < best) best = dd;
  }
  return best;
}

static int fbPickReceiver(int i, float dirx, float diry, bool through) {
  const FbPl& p = FM->pl[i];
  float dl = fbLen(dirx, diry);
  bool hasDir = dl > 0.3f;
  if (hasDir) dirx /= dl, diry /= dl;
  float atk = fbAtkDir(p.team);
  int best = -1;
  float bestS = -1e9f;
  for (int k = 1; k < FB_NP; k++) {
    int j = p.team * FB_NP + k;
    if (j == i) continue;
    const FbPl& q = FM->pl[j];
    float dx = q.x - p.x, dy = q.y - p.y, d = fbLen(dx, dy);
    if (d < 3 || d > (through ? 45 : 50)) continue;
    float s = 0;
    if (hasDir) {
      float c = (dx * dirx + dy * diry) / d;
      if (c < 0.55f) continue;  // ~56° koni
      s += c * 40;
    } else
      s += dx * atk * 0.6f;
    s -= d * 0.35f;
    float safe = fbLaneSafety(p.x, p.y, q.x, q.y, p.team);
    s += fminf(safe, 5) * 5;
    if (safe < 1.2f) s -= 25;
    if (through) s += (q.x - p.x) * atk * 0.5f;
    if (!hasDir && FM->gotFrom[i] == j) s -= 18;  // az önce pas vereni değil
    if (!hasDir) s += (q.x - p.x) * atk * 0.4f;
    if (s > bestS) bestS = s, best = j;
  }
  return best;
}

// Pas türleri (insan ve yapay zekâ aynı yoldan)
static void fbDoPass(int i, int recv, int kind) {  // kind: 0 yerden, 1 ara pas, 2 havadan
  FbPl& r = FM->pl[recv];
  FbPl& p = FM->pl[i];
  float dx = r.x - p.x, dy = r.y - p.y, d = fbLen(dx, dy);
  float atk = fbAtkDir(p.team);
  FM->passes[p.team]++;
  FM->passFrom = (int8_t)i;
  if (kind == 1) {  // ara pas: alıcının önündeki boşluğa (kaleye doğru)
    float lead = 6 + d * 0.15f;
    float tx = fbClamp(r.x + atk * lead, 2, FB_L - 2), ty = fbClamp(r.y + r.vy * 0.5f, 2, FB_W - 2);
    fbKickGround(i, tx, ty, 6.5f, 1.1f);
    r.tx = tx, r.ty = ty;
    FM->aiT[recv] = 0.9f + d / 20;  // koşu sürsün
  } else if (kind == 2) {
    float t = d / 16 + 0.15f;
    float tx = r.x + r.vx * (0.9f + t), ty = r.y + r.vy * (0.9f + t);
    fbKickAir(i, tx, ty, fbClamp(0.7f + d / 30, 0.8f, 2.2f), 1.0f);
    r.tx = tx, r.ty = ty;
    FM->aiT[recv] = 1.0f;
  } else {
    float t = d / 14;  // alıcının hızına göre önüne
    float tx = r.x + r.vx * t * 0.8f, ty = r.y + r.vy * t * 0.8f;
    fbKickGround(i, tx, ty, d < 10 ? 6.0f : 8.5f, 1.0f);
    r.tx = tx, r.ty = ty;
    FM->aiT[recv] = 0.5f;
  }
}

// ---------------------------------------------------------------------------------------------------------
// Topla temas: sahiplenme, ilk dokunuş, sürme
// ---------------------------------------------------------------------------------------------------------
static float fbReach(const FbPl& p) { return 0.62f + 0.1f * fbS(p.phy); }

// Oyuncu topu kontrol eder mi (ilk dokunuş). Hızlı geleni kaçırabilir.
static void fbTryControl(int i) {
  FbPl& p = FM->pl[i];
  FbBall& b = FM->b;
  if (p.kickCd > 0 || p.stun > 0 || b.owner == i) return;
  if (p.slot == 0 && FM->pl[i].holdBall > 0) return;
  float dx = b.x - p.x, dy = b.y - p.y, d = fbLen(dx, dy);
  float reach = fbReach(p);
  bool gk = p.slot == 0;
  if (gk) {  // kaleci: kendi ceza alanında elle
    float own = fbOwnGoalX(p.team);
    bool inBox = fabsf(b.x - own) < 16.5f && fabsf(b.y - FB_W / 2) < 20.16f;
    if (inBox) reach = b.shotT > 0 ? 1.0f + 1.4f * fbS(p.def) : 1.0f;  // şutta uzanır
    if (inBox && d < reach && b.z < 2.4f) {
      float sp = fbLen(b.vx - p.vx, b.vy - p.vy);
      // sert şutu tutamayabilir: çeler
      if (b.shotT > 0) FM->onTarget[1 - p.team]++;
      if (b.shotT > 0 && (sp > 20 || d > 1.2f) && fbRand() > 0.35f + 0.5f * fbS(p.def) - (d > 1.2f ? 0.2f : 0)) {
        float ang = atan2f(b.y - FB_W / 2, fbAtkDir(p.team));
        b.vx = cosf(ang) * 7 * fbAtkDir(p.team) + fbRandS() * 3, b.vy = sinf(ang) * 7 + fbRandS() * 4, b.vz = 2 + fbRand() * 3;
        b.last = (int8_t)i, b.shotT = 0, p.kickCd = 0.4f;
        fbEvent(FBE_SAVE, p.team, i);
        return;
      }
      if (b.shotT > 0) fbEvent(FBE_SAVE, p.team, i);
      b.owner = (int8_t)i, b.last = (int8_t)i, b.shotT = 0;
      b.vx = b.vy = b.vz = 0, b.z = 0;
      p.holdBall = 1.2f + fbRand();
      FM->poss = (int8_t)p.team;
      return;
    }
  }
  if (d > reach || b.z > (b.vz < 0 ? 1.9f : 0.6f)) return;
  float rvx = b.vx - p.vx, rvy = b.vy - p.vy, rs = fbLen(rvx, rvy);
  // havadan gelen top: kafa ya da göğüs; burada sadeleştirilmiş: dizüstüyse yere indir
  float skill = fbS(p.dri);
  if (b.z > 0.6f) {  // kafa: topa dokunur, kontrol yok; insan ya da yapay zekâ yönlendirir
    float atk = fbAtkDir(p.team);
    float hx = atk, hy = (FB_W / 2 - b.y) * 0.03f;
    float l = fbLen(hx, hy);
    float pw = 5 + 6 * fbS(p.phy);
    b.vx = hx / l * pw, b.vy = hy / l * pw, b.vz = 1.5f + fbRand() * 2;
    if (b.shotT > 0 || fabsf(fbOppGoalX(p.team) - b.x) > 20) b.shotT = 0;
    b.last = b.kicker = (int8_t)i;
    p.kickCd = 0.3f;
    FM->poss = (int8_t)p.team;
    return;
  }
  // ilk dokunuş: hız fazlası kaçırma olasılığı ve top açılır
  float hard = fbClamp((rs - (6 + 10 * skill)) / 12, 0, 1);
  b.owner = (int8_t)i;
  b.last = (int8_t)i;
  b.shotT = 0;
  FM->poss = (int8_t)p.team;
  if (FM->passFrom >= 0 && fbTeamOf(FM->passFrom) == p.team && FM->passFrom != i) FM->passOk[p.team]++;
  FM->gotFrom[i] = FM->passFrom;
#ifdef FB_DEBUG
  if (FM->passFrom >= 0 && fbTeamOf(FM->passFrom) != p.team) fbDbgPassLostOpp++;
  if (FM->passFrom >= 0 && fbTeamOf(FM->passFrom) == p.team) fbDbgPassTm++;
#endif
  FM->passFrom = -1;
  if (hard > 0 && fbRand() < hard) {  // kötü ilk dokunuş: top sekip uzaklaşır
#ifdef FB_DEBUG
    fbDbgBadTouch++;
#endif
    float a = atan2f(rvy, rvx) + fbRandS() * 1.2f;
    float s = rs * 0.35f;
    b.vx = p.vx + cosf(a) * s, b.vy = p.vy + sinf(a) * s;
    b.vz = fbRand() * 1.5f;
    b.owner = -1;
    p.kickCd = 0.25f;
    return;
  }
  // iyi dokunuş: top ayağın önüne, hızını kaybeder
  b.vx = p.vx + rvx * 0.15f, b.vy = p.vy + rvy * 0.15f, b.vz = 0;
}

// Top sürme: top ayağa yakınsa bakış yönüne küçük vuruşlarla ilerletilir
static void fbDribble(int i) {
  FbPl& p = FM->pl[i];
  FbBall& b = FM->b;
  float fx = cosf(p.dir), fy = sinf(p.dir);
  float sp = fbLen(p.vx, p.vy);
  float ahead = 0.45f + 0.04f * sp + 0.35f * p.sprint * (1 - 0.5f * fbS(p.dri));
  float tx = p.x + fx * ahead, ty = p.y + fy * ahead;
  float dx = tx - b.x, dy = ty - b.y, d = fbLen(dx, dy);
  if (fbLen(b.x - p.x, b.y - p.y) > 2.2f) {  // top kaçtı
    b.owner = -1;
    return;
  }
  // topu hedefe çeken yay: yüksek sürme yeteneği = sıkı kontrol
  float k = 6 + 8 * fbS(p.dri);
  b.vx += (dx * k - (b.vx - p.vx) * 3.0f) * FB_DT * 4;
  b.vy += (dy * k - (b.vy - p.vy) * 3.0f) * FB_DT * 4;
  (void)d;
}

// ---------------------------------------------------------------------------------------------------------
// Oyuncu hareketi (hem insan hem yapay zekâ: istenen hız vektörü)
// ---------------------------------------------------------------------------------------------------------
static void fbMove(FbPl& p, float wx, float wy) {
  if (p.stun > 0) {
    p.stun -= FB_DT;
    p.vx *= 0.9f, p.vy *= 0.9f;
    p.x += p.vx * FB_DT, p.y += p.vy * FB_DT;
    return;
  }
  if (p.slide > 0) {  // kayarken yön değişmez, yavaşlar
    p.slide -= FB_DT;
    p.vx *= 1 - 1.6f * FB_DT, p.vy *= 1 - 1.6f * FB_DT;
    p.x += p.vx * FB_DT, p.y += p.vy * FB_DT;
    if (p.slide <= 0) p.stun = 0.55f;
    return;
  }
  bool hasBall = FM->b.owner >= 0 && &FM->pl[FM->b.owner] == &p;
  float ws = fbLen(wx, wy);
  float vs = fbLen(p.vx, p.vy);
  float acc = fbAccel(p) * (hasBall ? 0.8f : 1.0f);
  if (ws > 0.05f) {
    float want = atan2f(wy, wx);
    // dönüş hızı: koşarken ve topla yavaş
    float turn = (hasBall ? 5.0f : 8.0f) * (1.4f - 0.6f * fbClamp(vs / 8, 0, 1)) * (0.8f + 0.4f * fbS(hasBall ? p.dri : p.pac));
    float da = fbWrapA(want - p.dir);
    float step = turn * FB_DT;
    p.dir = fbWrapA(p.dir + fbClamp(da, -step, step));
    // hız: bakış yönüne yakınsa hızlanır, ters yöndeyse önce yavaşlar
    float c = cosf(da);
    float target = ws * fbClamp(c, 0.15f, 1);
    float ns = vs + fbClamp(target - vs, -acc * 1.8f * FB_DT, acc * FB_DT);
    p.vx = cosf(p.dir) * ns, p.vy = sinf(p.dir) * ns;
  } else {
    float ns = fmaxf(0, vs - acc * 1.6f * FB_DT);
    if (vs > 0.01f) p.vx *= ns / vs, p.vy *= ns / vs;
    else p.vx = p.vy = 0;
  }
  p.x += p.vx * FB_DT, p.y += p.vy * FB_DT;
  p.x = fbClamp(p.x, -3, FB_L + 3), p.y = fbClamp(p.y, -2.5f, FB_W + 2.5f);
  p.anim += vs * FB_DT * 1.6f;
  if (p.kickCd > 0) p.kickCd -= FB_DT;
}

// İstenen yere koş (yapay zekâ): yaklaşınca yavaşlar
static void fbSeek(FbPl& p, float tx, float ty, float speed) {
  float dx = tx - p.x, dy = ty - p.y, d = fbLen(dx, dy);
  if (d < 0.3f) {
    fbMove(p, 0, 0);
    return;
  }
  float s = fminf(speed, d * 2.2f);
  fbMove(p, dx / d * s, dy / d * s);
}

// ---------------------------------------------------------------------------------------------------------
// Müdahale
// ---------------------------------------------------------------------------------------------------------
// Ayakta: topa sahip rakip yakındaysa topu alma şansı
static void fbStandTackle(int i) {
  FbPl& p = FM->pl[i];
  FbBall& b = FM->b;
  if (b.owner < 0 || fbTeamOf(b.owner) == p.team || p.kickCd > 0) return;
  FbPl& o = FM->pl[b.owner];
  float d = fbLen(b.x - p.x, b.y - p.y);
  if (d > fbReach(p) + 0.35f) return;
  float chance = 0.35f + 0.5f * fbS(p.def) - 0.35f * fbS(o.dri) + 0.1f * fbS(p.phy) - 0.05f * fbS(o.phy);
  p.kickCd = 0.5f;
  if (fbRand() < chance) {
    int was = b.owner;
    b.owner = -1;
    float a = p.dir + fbRandS() * 0.8f;
    b.vx = p.vx + cosf(a) * 3.5f, b.vy = p.vy + sinf(a) * 3.5f;
    b.last = (int8_t)i;
    FM->pl[was].kickCd = 0.45f;
    o.stun = 0.15f;
    fbEvent(FBE_TACKLE, p.team, i);
  }
}

static void fbStartSlide(int i) {
  FbPl& p = FM->pl[i];
  if (p.slide > 0 || p.stun > 0) return;
  float s = fmaxf(fbLen(p.vx, p.vy), 4.5f) + 1.5f;
  p.vx = cosf(p.dir) * s, p.vy = sinf(p.dir) * s;
  p.slide = 0.6f;
}

// Kayan oyuncu: önce topa değerse temiz, rakibe değerse faul
static bool fbSlideContact(int i) {
  FbPl& p = FM->pl[i];
  FbBall& b = FM->b;
  if (p.slide <= 0) return false;
  float db = fbLen(b.x - p.x, b.y - p.y);
  if (db < 0.95f && b.z < 0.5f && !(b.owner >= 0 && fbTeamOf(b.owner) == p.team)) {
    int was = b.owner;
    b.owner = -1;
    float s = fbLen(p.vx, p.vy);
    b.vx = p.vx * 1.15f + fbRandS() * 1.5f, b.vy = p.vy * 1.15f + fbRandS() * 1.5f;
    (void)s;
    b.last = (int8_t)i;
    if (was >= 0) {
      FM->pl[was].stun = 0.4f;
      FM->pl[was].kickCd = 0.5f;
    }
    p.slide = fminf(p.slide, 0.25f);
    fbEvent(FBE_TACKLE, p.team, i);
    return false;
  }
  for (int j = 0; j < 2 * FB_NP; j++) {
    FbPl& o = FM->pl[j];
    if (o.team == p.team || o.stun > 0) continue;
    if (fbLen(o.x - p.x, o.y - p.y) < 0.8f) {
      bool hadBall = b.owner == j || fbLen(b.x - o.x, b.y - o.y) < 2.0f;
      o.stun = 0.9f;
      o.vx = p.vx * 0.3f, o.vy = p.vy * 0.3f;
      if (b.owner == j) b.owner = -1;
      return hadBall;  // topun yakınındaki rakibi düşürmek faul
    }
  }
  return false;
}

// ---------------------------------------------------------------------------------------------------------
// Duran toplar
// ---------------------------------------------------------------------------------------------------------
static int fbNearestOf(int team, float x, float y, bool noGk) {
  int best = -1;
  float bd = 1e9f;
  for (int k = noGk ? 1 : 0; k < FB_NP; k++) {
    int j = team * FB_NP + k;
    float d = fbLen(FM->pl[j].x - x, FM->pl[j].y - y);
    if (d < bd) bd = d, best = j;
  }
  return best;
}

static void fbSetRestart(uint8_t phase, int team, float x, float y) {
  FbMatch& m = *FM;
  m.phase = phase;
  m.phaseT = 0;
  m.restartTeam = (int8_t)team;
  m.rx = x, m.ry = y;
  m.b = FbBall{x, y, 0, 0, 0, 0, 0, -1, m.b.last, -1, 0};
  int taker = phase == FBP_GOALKICK ? team * FB_NP : fbNearestOf(team, x, y, true);
  m.taker = (int8_t)taker;
  for (int i = 0; i < 2 * FB_NP; i++) m.pl[i].slide = m.pl[i].stun = 0, m.pl[i].holdBall = 0;
}

static void fbBallOut(int kind, int goalSide) {
  FbMatch& m = *FM;
#ifdef FB_DEBUG
  if (m.passFrom >= 0) fbDbgPassOut++;
#endif
  m.passFrom = -1;
  FbBall& b = m.b;
  int lastTeam = b.last >= 0 ? fbTeamOf(b.last) : 0;
  fbEvent(FBE_OUT, lastTeam, 0);
  if (kind == 1) {  // taç
    fbSetRestart(FBP_THROW, 1 - lastTeam, fbClamp(b.x, 1, FB_L - 1), b.y < FB_W / 2 ? 0 : FB_W);
    return;
  }
  // kale çizgisi: son dokunan savunan takımsa korner, değilse aut
  int defTeam = -1;
  for (int t = 0; t < 2; t++)
    if (fbOwnGoalX(t) == (goalSide ? FB_L : 0)) defTeam = t;
  if (lastTeam == defTeam) {
    m.corners[1 - defTeam]++;
    fbSetRestart(FBP_CORNER, 1 - defTeam, goalSide ? FB_L - 0.5f : 0.5f, b.y < FB_W / 2 ? 0.5f : FB_W - 0.5f);
  } else {
    float gx = goalSide ? FB_L - 5.5f : 5.5f;
    fbSetRestart(FBP_GOALKICK, defTeam, gx, FB_W / 2 + (b.y < FB_W / 2 ? -4 : 4));
  }
}

// Duran topta herkesin yeri (yapay zekâ hedefleri); top kullanıcısı topa gider
static void fbRestartPositions() {
  FbMatch& m = *FM;
  for (int i = 0; i < 2 * FB_NP; i++) {
    FbPl& p = m.pl[i];
    if (i == m.taker) {
      float d = fbAtkDir(p.team);
      float bx = m.rx, by = m.ry;
      if (m.phase == FBP_THROW) p.tx = bx, p.ty = by < 1 ? -0.4f : FB_W + 0.4f;
      else p.tx = bx - d * 0.6f, p.ty = by + (m.phase == FBP_CORNER ? (by < FB_W / 2 ? -0.5f : 0.5f) : 0);
      continue;
    }
    float hx, hy;
    fbHome(p.team, p.slot, hx, hy);
    float own = fbOwnGoalX(p.team), d = fbAtkDir(p.team);
    if (m.phase == FBP_CORNER) {
      bool atk = p.team == m.restartTeam;
      float gx = atk ? fbOppGoalX(p.team) : own;
      if (p.slot == 0) {
        hx = atk ? own + d * 40 : own + d * 0.6f, hy = FB_W / 2;
      } else if (atk ? p.slot >= 2 : true) {  // ceza alanına
        hx = gx - (atk ? d : -d) * (4 + (p.slot % 4) * 3.0f);
        hy = FB_W / 2 + ((p.slot * 37) % 9 - 4) * 2.2f;
        if (atk && p.slot <= 4 && p.slot != 2 && p.slot != 3) hx = own + d * 48;  // bekler geride
      }
    } else if (m.phase == FBP_KICKOFF) {  // santrada herkes kendi yarısında, rakip çemberin dışında
      float rel = fbClamp((hx - own) * d * 0.92f, 1, 50.5f);
      if (p.team != m.restartTeam) rel = fminf(rel, 42.0f);
      hx = own + d * rel;
    } else {
      // topun olduğu yere doğru kayan diziliş
      float shift = (m.rx - FB_L / 2) * 0.55f;
      hx += shift;
      hy += (m.ry - FB_W / 2) * 0.25f;
    }
    // top kullanıcısına 9,15 m'den yakın rakip olmasın
    if (p.team != m.restartTeam) {
      float dx = hx - m.rx, dy = hy - m.ry, dd = fbLen(dx, dy);
      if (dd < 9.5f && dd > 0.01f) hx = m.rx + dx / dd * 9.5f, hy = m.ry + dy / dd * 9.5f;
    }
    p.tx = fbClamp(hx, 0.5f, FB_L - 0.5f), p.ty = fbClamp(hy, 0.8f, FB_W - 0.8f);
  }
}

// Duran topu yapay zekâ ya da insan kullanır
static void fbTakeRestart(int i, int recv, int kind) {
  FbMatch& m = *FM;
  uint8_t was = m.phase;
  m.phase = FBP_PLAY;
  m.phaseT = 0;
  FbBall& b = m.b;
  b.x = m.rx, b.y = m.ry, b.z = 0;
  b.owner = -1;
  FbPl& p = m.pl[i];
  if (recv < 0) recv = fbPickReceiver(i, 0, 0, false);
  if (recv < 0) recv = fbNearestOf(p.team, FB_L / 2, FB_W / 2, true);
  FbPl& r = m.pl[recv];
  if (kind == 2 || was == FBP_CORNER) {
    float flight = fbClamp(0.8f + fbLen(r.x - b.x, r.y - b.y) / 28, 0.9f, 2.0f);
    fbKickAir(i, r.x, r.y, flight, 1.0f);
  } else
    fbDoPass(i, recv, 0);
  fbEvent(FBE_WHISTLE, p.team, i);
}

// ---------------------------------------------------------------------------------------------------------
// Yapay zekâ
// ---------------------------------------------------------------------------------------------------------
// Topa ulaşma süresi kestirimi (ileri bakan): oyuncu topun ileriki yerine ne zaman varır
static float fbTimeToBall(const FbPl& p, float& ix, float& iy) {
  const FbBall& b = FM->b;
  float bx = b.x, by = b.y, vx = b.vx, vy = b.vy;
  float sp = fbTopSpeed(p);
  for (float t = 0; t < 3.0f; t += 0.1f) {
    float d = fbLen(bx - p.x, by - p.y);
    if (d / sp <= t + 0.15f) {
      ix = bx, iy = by;
      return t;
    }
    float s = fbLen(vx, vy), dec = fbRollDecel(s) * 0.1f;
    float k = s > dec ? (s - dec) / s : 0;
    bx += vx * 0.1f, by += vy * 0.1f;
    vx *= k, vy *= k;
  }
  ix = bx, iy = by;
  return 3 + fbLen(bx - p.x, by - p.y) / sp;
}

// Ofsayt çizgisi: savunan takımın sondan ikinci oyuncusu (top daha gerideyse top)
static float fbOffsideLine(int atkTeam) {
  int def = 1 - atkTeam;
  float d = fbAtkDir(atkTeam);
  float a = -1e9f, b2 = -1e9f;  // en derin iki (hücum yönünde en ileri)
  for (int k = 0; k < FB_NP; k++) {
    float v = FM->pl[def * FB_NP + k].x * d;
    if (v > a) b2 = a, a = v;
    else if (v > b2) b2 = v;
  }
  float line = fmaxf(b2, FM->b.x * d);
  line = fmaxf(line, FB_L / 2 * d);  // kendi yarısında ofsayt yok
  return line * d;
}

static void fbAiCarrier(int i) {  // topa sahip yapay zekâ oyuncusu: şut, pas, sürme
  FbMatch& m = *FM;
  FbPl& p = m.pl[i];
  float atk = fbAtkDir(p.team);
  float gx = fbOppGoalX(p.team);
  float dg = fbLen(gx - p.x, FB_W / 2 - p.y);
  float press = fbPressure(i);
  // kaleci: hemen boştaki bir savunmacıya
  if (p.slot == 0) {
    if (p.holdBall > 0) return;
    int r = fbPickReceiver(i, atk, 0, false);
    if (r >= 0) fbDoPass(i, r, fbLen(m.pl[r].x - p.x, m.pl[r].y - p.y) > 30 ? 2 : 0);
    else fbKickAir(i, p.x + atk * 45, FB_W / 2 + fbRandS() * 15, 2.0f, 1.0f);
    return;
  }
  float angOk = fabsf(p.y - FB_W / 2) < dg * 0.9f;
  float shootW = 0;
  if (dg < 28 && angOk) shootW = (28 - dg) * 2.5f * (0.6f + fbS(p.sho)) - press * 6;
  int recv = fbPickReceiver(i, 0, 0, false);
  float passW = -100;
  if (recv >= 0) {
    FbPl& r = m.pl[recv];
    float gain = (r.x - p.x) * atk;
    float safe = fbLaneSafety(p.x, p.y, r.x, r.y, p.team);
    float rPress = fbPressure(recv);
    passW = gain * 0.8f + fminf(safe, 4) * 6 - rPress * 10 + press * 12 + (fbS(p.pas) - 0.5f) * 10;
  }
  int thru = fbPickReceiver(i, 0, 0, true);
  float thruW = -100;
  if (thru >= 0) {
    FbPl& r = m.pl[thru];
    float line = fbOffsideLine(p.team);
    bool onside = r.x * atk <= line * atk + 0.3f;
    if (onside && (r.x - p.x) * atk > 4 && (line - r.x) * atk < 6) thruW = 12 + fbS(p.pas) * 14 - fbLaneSafety(p.x, p.y, r.x, r.y, p.team) * 0;
  }
  // sürme: önü boşsa
  float aheadFree = fbLaneSafety(p.x, p.y, p.x + atk * 8, p.y, p.team);
  float dribW = fminf(aheadFree, 5) * 5 + fbS(p.dri) * 10 - press * 14;
  float noise = 8 - 3 * m.difficulty;
  shootW += fbRandS() * noise, passW += fbRandS() * noise, thruW += fbRandS() * noise, dribW += fbRandS() * noise;
  if (shootW > passW && shootW > dribW && shootW > thruW && shootW > 10) {
    float aim = (p.y < FB_W / 2 ? 1 : -1) * (0.55f + 0.4f * fbRand());  // uzak köşe
    float pw = fbClamp(0.45f + (dg - 8) / 30 + fbRandS() * 0.15f, 0.3f, 0.95f);
    fbShoot(i, pw, aim, -aim * 0.3f * fbRand());
    m.onTarget[p.team] += 0;  // sayım kaleciye varınca
  } else if (thruW > passW && thruW > dribW) {
    fbDoPass(i, thru, 1);
  } else if (passW > dribW && recv >= 0) {
    FbPl& r = m.pl[recv];
    bool lob = fbLaneSafety(p.x, p.y, r.x, r.y, p.team) < 1.2f && fbLen(r.x - p.x, r.y - p.y) > 15;
    // kanattan orta
    bool wide = fabsf(p.y - FB_W / 2) > 18 && (gx - p.x) * atk < 25;
    if (wide && fbRand() < 0.6f) {
      int t = -1;
      float bs = 1e9f;
      for (int k = 6; k < FB_NP; k++) {
        int j = p.team * FB_NP + k;
        float dd = fbLen(m.pl[j].x - gx, m.pl[j].y - FB_W / 2);
        if (dd < bs) bs = dd, t = j;
      }
      if (t >= 0) {
        fbKickAir(i, gx - atk * (6 + fbRand() * 5), FB_W / 2 + fbRandS() * 6, 1.25f, 1.0f);
        return;
      }
    }
    fbDoPass(i, recv, lob ? 2 : 0);
  }
  // yoksa sürmeye devam (fbAiTarget yönü verir)
}

// Her oyuncunun hedef yeri ve hızı
static void fbAiTarget(int i, float& tx, float& ty, float& speed) {
  FbMatch& m = *FM;
  FbPl& p = m.pl[i];
  FbBall& b = m.b;
  float atk = fbAtkDir(p.team);
  float hx, hy;
  fbHome(p.team, p.slot, hx, hy);
  bool attacking = m.poss == p.team;
  // diziliş topla birlikte kayar ve hücumda ileri çıkar
  float bxRel = (b.x - fbOwnGoalX(p.team)) * atk;  // topun kendi kalesinden uzaklığı
  float push = attacking ? 0.42f : 0.30f;
  float line = (bxRel - 40) * push + (attacking ? 6 : -2);
  if (p.slot == 0) {  // kaleci: top ile kale ortası arasında, açıya göre
    float own = fbOwnGoalX(p.team);
    float dx = b.x - own, dy = b.y - FB_W / 2, d = fbLen(dx, dy);
    float out = fbClamp(d * 0.08f, 0.8f, 4.5f);
    tx = own + dx / fmaxf(d, 1) * out;
    ty = FB_W / 2 + dy / fmaxf(d, 1) * out;
    ty = fbClamp(ty, FB_W / 2 - FB_GOAL_W / 2 - 0.5f, FB_W / 2 + FB_GOAL_W / 2 + 0.5f);
    speed = 5;
    // şut geliyor: topun kale çizgisini keseceği yere atıl
    if (b.shotT > 0 && b.vx * atk < -3) {
      float t = (own - b.x) / b.vx;
      if (t > 0 && t < 2) {
        float yy = b.y + b.vy * t;
        tx = own + atk * 0.5f, ty = fbClamp(yy, FB_W / 2 - 4.2f, FB_W / 2 + 4.2f);
        speed = 6.0f + 2.5f * fbS(p.def);
      }
    }
    return;
  }
  tx = hx + atk * line;
  ty = hy + (b.y - FB_W / 2) * (attacking ? 0.22f : 0.32f);
  // savunma çizgisi kendi ceza alanının önünden geri gitmez (kaleye çok yığılmasın)
  speed = fbJogSpeed(p);
  if (attacking) {
    // forvetler ofsayt çizgisinde boşluğa koşar
    if (p.pos == FP_FW || (p.slot >= 7 && fbRand() < 0.02f)) {
      float off = fbOffsideLine(p.team);
      float want = off - atk * 0.8f;
      if ((want - tx) * atk > 0) tx = want;
      speed = fbTopSpeed(p) * 0.85f;
    }
    // top sahibine yakın destek: pas açısı
  } else {
    // savunmada: alanına giren rakibi işaretle
    float best = 1e9f;
    int mark = -1;
    for (int k = 1; k < FB_NP; k++) {
      int j = (1 - p.team) * FB_NP + k;
      FbPl& o = m.pl[j];
      float d = fbLen(o.x - tx, o.y - ty);
      if (d < 9 && d < best) best = d, mark = j;
    }
    if (mark >= 0) {
      FbPl& o = m.pl[mark];
      float own = fbOwnGoalX(p.team);
      // rakip ile kale arasında, ona yakın
      float dx = own - o.x, dy = FB_W / 2 - o.y, d = fmaxf(1, fbLen(dx, dy));
      tx = o.x + dx / d * 1.8f, ty = o.y + dy / d * 1.8f;
      speed = fbTopSpeed(p) * 0.8f;
    }
  }
  tx = fbClamp(tx, 1, FB_L - 1), ty = fbClamp(ty, 1, FB_W - 1);
}

// Her takımda topa en çabuk varacak (yapay zekâ) oyuncu topa gider
static void fbAiChasers(int chaser[2], int second[2]) {
  for (int t = 0; t < 2; t++) {
    float best = 1e9f, best2 = 1e9f;
    chaser[t] = second[t] = -1;
    for (int k = 1; k < FB_NP; k++) {
      int i = t * FB_NP + k;
      float ix, iy, tt = fbTimeToBall(FM->pl[i], ix, iy);
      if (tt < best) best2 = best, second[t] = chaser[t], best = tt, chaser[t] = i;
      else if (tt < best2) best2 = tt, second[t] = i;
    }
  }
}

static void fbAiPlayer(int i, int chaser, int second) {
  FbMatch& m = *FM;
  FbPl& p = m.pl[i];
  FbBall& b = m.b;
  if (b.owner == i) {  // top bende
    m.aiT[i] -= FB_DT;
    if (p.holdBall > 0) {
      p.holdBall -= FB_DT;
      fbMove(p, 0, 0);
      b.x = p.x + cosf(p.dir) * 0.4f, b.y = p.y + sinf(p.dir) * 0.4f, b.z = 0.8f;
      b.vx = b.vy = b.vz = 0;
      if (p.holdBall <= 0) fbAiCarrier(i);
      return;
    }
    if (m.aiT[i] <= 0) {
      m.aiT[i] = 0.25f + 0.25f * (2 - m.difficulty) * fbRand();
      fbAiCarrier(i);
      if (b.owner != i) return;
    }
    // sürme yönü: kaleye, önündeki rakipten kaçarak
    float atk = fbAtkDir(p.team);
    float gx = fbOppGoalX(p.team);
    float dx = gx - p.x, dy = (FB_W / 2 - p.y) * 0.5f;
    for (int k = 0; k < FB_NP; k++) {
      FbPl& o = m.pl[(1 - p.team) * FB_NP + k];
      float ox = o.x - p.x, oy = o.y - p.y, od = fbLen(ox, oy);
      if (od < 5 && ox * atk > 0) dy -= oy / od * (5 - od) * 3, dx -= ox / od * (5 - od) * 0.5f;
    }
    float l = fmaxf(0.01f, fbLen(dx, dy));
    float sp = fbJogSpeed(p) * 1.15f;
    p.sprint = 0.3f;
    fbMove(p, dx / l * sp, dy / l * sp);
    fbDribble(i);
    return;
  }
  p.sprint = 0;
  if (m.aiT[i] > 0) m.aiT[i] -= FB_DT;
  bool loose = b.owner < 0;
  bool oppHas = b.owner >= 0 && fbTeamOf(b.owner) != p.team;
  if (i == chaser && p.slot != 0 && (loose || oppHas)) {
    // yeni vurulan topa rakip hemen tepki vermez (kestirme değil, görerek)
    if (loose && b.kicker >= 0 && fbTeamOf(b.kicker) != p.team && m.ticks - m.kickAt < (uint32_t)(20 - 4 * m.difficulty)) {
      fbMove(p, p.vx, p.vy);
      return;
    }
    float ix, iy;
    fbTimeToBall(p, ix, iy);
    if (oppHas) {  // pres: topa koş, yakınsa ayakta müdahale
      FbPl& o = m.pl[b.owner];
      float own = fbOwnGoalX(p.team);
      float dx = own - o.x, dy = FB_W / 2 - o.y, d = fmaxf(1, fbLen(dx, dy));
      ix = o.x + dx / d * 0.7f + o.vx * 0.2f, iy = o.y + dy / d * 0.7f + o.vy * 0.2f;
      float db = fbLen(b.x - p.x, b.y - p.y);
      if (db < 1.2f && fbRand() < 0.05f + 0.04f * m.difficulty) fbStandTackle(i);
      else if (db < 2.2f && db > 1.0f && fbRand() < 0.004f * (1 + m.difficulty) && fbS(p.def) > 0.5f) fbStartSlide(i);
    }
    fbSeek(p, ix, iy, fbTopSpeed(p));
    p.sprint = 1;
    return;
  }
  if (i == second && oppHas && p.slot != 0) {  // ikinci adam: pas yolunu kapat
    FbPl& o = m.pl[b.owner];
    float own = fbOwnGoalX(p.team);
    float tx = (o.x + own) / 2 * 0.3f + o.x * 0.7f, ty = (o.y * 0.7f + FB_W / 2 * 0.3f);
    fbSeek(p, tx, ty, fbTopSpeed(p) * 0.8f);
    return;
  }
  // pas alıcısı koşusu bitene dek hedefe
  if (m.aiT[i] > 0 && loose) {
    fbSeek(p, p.tx, p.ty, fbTopSpeed(p));
    return;
  }
  float tx, ty, sp;
  fbAiTarget(i, tx, ty, sp);
  p.tx = tx, p.ty = ty;
  fbSeek(p, tx, ty, sp);
}

// ---------------------------------------------------------------------------------------------------------
// İnsan kontrolü
// ---------------------------------------------------------------------------------------------------------
static int fbAutoSwitch(int team) {  // topa en yakın (zamanca) oyuncu
  float best = 1e9f;
  int bi = -1;
  for (int k = 1; k < FB_NP; k++) {
    int i = team * FB_NP + k;
    float ix, iy, t = fbTimeToBall(FM->pl[i], ix, iy);
    if (t < best) best = t, bi = i;
  }
  return bi;
}

static void fbHumanPlayer(int c, int i) {
  FbMatch& m = *FM;
  FbInput& in = m.in[c];
  FbPl& p = m.pl[i];
  FbBall& b = m.b;
  float jx = in.jx, jy = in.jy, jl = fbLen(jx, jy);
  if (jl > 1) jx /= jl, jy /= jl, jl = 1;
  bool run = in.held & FB_B_RUN;
  p.sprint = run ? 1 : 0;
  float sp = jl < 0.2f ? 0 : (run ? fbTopSpeed(p) : fbJogSpeed(p) * (0.5f + 0.5f * jl));
  if (p.holdBall > 0 && b.owner == i) {  // kaleci elinde: hareket edebilir, pas ile atar
    p.holdBall = 1;  // insan bırakana dek
    fbMove(p, jl > 0.2f ? jx / jl * 3 : 0, jl > 0.2f ? jy / jl * 3 : 0);
    b.x = p.x + cosf(p.dir) * 0.4f, b.y = p.y + sinf(p.dir) * 0.4f, b.z = 0.8f;
    if (in.released & (FB_B_PASS | FB_B_THRU | FB_B_LOB | FB_B_SHOT)) {
      p.holdBall = 0;
      int r = fbPickReceiver(i, jx, jy, false);
      if (in.released & (FB_B_LOB | FB_B_SHOT)) fbKickAir(i, p.x + fbAtkDir(p.team) * 45, p.y + jy * 15, 2.1f, 1.0f);
      else if (r >= 0) fbDoPass(i, r, 0);
    }
    return;
  }
  fbMove(p, jl > 0.2f ? jx / jl * sp : 0, jl > 0.2f ? jy / jl * sp : 0);
  if (b.owner == i) {
    fbDribble(i);
    // vuruşlar tuş bırakılınca (basılı kaldığı süre güç)
    float dx = jl > 0.2f ? jx : cosf(p.dir), dy = jl > 0.2f ? jy : sinf(p.dir);
    if (in.released & FB_B_SHOT) {
      float pw = fbClamp(in.holdT[1] / 0.9f, 0.1f, 1.0f);
      float aim = fbClamp(jy * 1.2f, -1, 1);
      if (jl < 0.2f) aim = (p.y < FB_W / 2 ? 0.5f : -0.5f);
      fbShoot(i, pw, aim, 0);
    } else if (in.released & FB_B_PASS) {
      int r = fbPickReceiver(i, dx, dy, false);
      if (r >= 0) fbDoPass(i, r, 0);
      else fbKickGround(i, p.x + dx * 15, p.y + dy * 15, 3, 1);
    } else if (in.released & FB_B_THRU) {
      int r = fbPickReceiver(i, dx, dy, true);
      if (r >= 0) fbDoPass(i, r, 1);
    } else if (in.released & FB_B_LOB) {
      int r = fbPickReceiver(i, dx, dy, false);
      float gx = fbOppGoalX(p.team);
      bool cross = fabsf(p.y - FB_W / 2) > 14 && fabsf(gx - p.x) < 30;
      if (cross) fbKickAir(i, gx - fbAtkDir(p.team) * 8, FB_W / 2 + fbRandS() * 3, 1.25f, 1.0f);
      else if (r >= 0) fbDoPass(i, r, 2);
      else fbKickAir(i, p.x + dx * 30, p.y + dy * 30, 1.6f, 1.0f);
    }
    // pasın alıcısına geç (PES gibi)
    if (b.owner != i && b.kicker == i) {
      int r = -1;
      float best = 1e9f;
      for (int k = 1; k < FB_NP; k++) {
        int j = p.team * FB_NP + k;
        if (j == i) continue;
        float ix, iy, t = fbTimeToBall(m.pl[j], ix, iy);
        if (t < best) best = t, r = j;
      }
      m.aiT[i] = 0;
      if (r >= 0 && fbS(1) >= 0) {
        // geçiş top alıcıya yaklaşınca: burada hemen (sadeleştirilmiş)
        p.human = -1;
        m.ctrl[c] = (int8_t)r;
        m.pl[r].human = (int8_t)c;
      }
    }
    return;
  }
  // topsuz: savunma tuşları
  if (in.held & FB_B_PASS) {  // baskı: topa yürü ve ayakta müdahale
    if (b.owner >= 0 && fbTeamOf(b.owner) != p.team) {
      float db = fbLen(b.x - p.x, b.y - p.y);
      if (db < 1.3f) fbStandTackle(i);
    }
  }
  if (in.pressed & (FB_B_SHOT | FB_B_SLIDE)) fbStartSlide(i);  // kayarak müdahale (ŞUT ya da KAY tuşu)
  if (in.pressed & FB_B_SWITCH) {
    int r = fbAutoSwitch(p.team);
    if (r >= 0 && r != i) {
      p.human = -1;
      m.ctrl[c] = (int8_t)r;
      m.pl[r].human = (int8_t)c;
    }
  }
}

// ---------------------------------------------------------------------------------------------------------
// Bir adım (1/60 sn)
// ---------------------------------------------------------------------------------------------------------
static void fbHalfTime() {
  FbMatch& m = *FM;
  m.half = 2;
  fbKickoffSetup(1 - m.kickoffTeam);
}

static void fbStepInner() {
  FbMatch& m = *FM;
  m.ticks++;
  m.phaseT += FB_DT;
  FbBall& b = m.b;
  // kontrolcüler: takım değişirse ya da oyuncu atanmamışsa en yakını
  for (int c = 0; c < 2; c++) {
    if (m.in[c].team < 0) {
      if (m.ctrl[c] >= 0) m.pl[m.ctrl[c]].human = -1, m.ctrl[c] = -1;
      continue;
    }
    int t = m.in[c].team;
    // aynı takımda iki kişi: ikincisi başka oyuncu
    if (m.ctrl[c] < 0 || fbTeamOf(m.ctrl[c]) != t) {
      int r = fbAutoSwitch(t);
      if (r >= 0 && m.pl[r].human >= 0 && m.pl[r].human != c) r = fbNearestOf(t, b.x + fbAtkDir(t) * 10, b.y, true);
      if (m.ctrl[c] >= 0) m.pl[m.ctrl[c]].human = -1;
      m.ctrl[c] = (int8_t)r;
      if (r >= 0) m.pl[r].human = (int8_t)c;
    }
    // savunmada: top rakipteyse ve kontrol edilen uzaksa en yakına otomatik geç (kullanıcı da tuşla geçer)
    int cur = m.ctrl[c];
    if (cur >= 0 && b.owner >= 0 && fbTeamOf(b.owner) == t && b.owner != cur && m.pl[b.owner].human < 0) {
      m.pl[cur].human = -1;  // takım arkadaşı topu aldı: ona geç
      m.ctrl[c] = b.owner;
      m.pl[b.owner].human = (int8_t)c;
    }
  }
  if (m.phase == FBP_HALF || m.phase == FBP_END) return;
  if (m.phase == FBP_GOAL) {  // gol sevinci, sonra santra
    for (int i = 0; i < 2 * FB_NP; i++) fbMove(m.pl[i], 0, 0);
    int g;
    fbBallStep(b, g);
    if (b.x < -1.8f) b.x = -1.8f, b.vx = 0;
    if (b.x > FB_L + 1.8f) b.x = FB_L + 1.8f, b.vx = 0;
    if (m.phaseT > 3.0f) fbKickoffSetup(m.restartTeam);
    return;
  }
  // saat
  if (m.phase == FBP_PLAY) {
    m.clock += FB_DT * m.timeScale;
    float end = m.half == 1 ? 2700 : 5400;
    // süre dolunca top tehlikesiz yerdeyken biter; en çok 3 dakika uzatma
    if (m.clock >= end && (b.owner < 0 || fabsf(b.x - FB_L / 2) < 30 || m.clock >= end + 180)) {
      m.clock = end;
      if (m.half == 1) {
        m.phase = FBP_HALF, m.phaseT = 0;
        fbEvent(FBE_HALF, 0, 0);
      } else {
        m.phase = FBP_END, m.phaseT = 0;
        fbEvent(FBE_END, 0, 0);
      }
      return;
    }
  }
  if (m.phase != FBP_PLAY) {  // duran top: herkes yerine, kullanıcı (insan ya da yapay zekâ) bekler
    fbRestartPositions();
    for (int i = 0; i < 2 * FB_NP; i++) {
      FbPl& p = m.pl[i];
      if (i == m.taker && p.human >= 0) {
        FbInput& in = m.in[p.human];
        // insan: yürür; topa varınca tuşla kullanır
        float d = fbLen(m.rx - p.x, m.ry - p.y);
        if (d > 1.2f) fbSeek(p, p.tx, p.ty, fbTopSpeed(p));
        else {
          fbMove(p, 0, 0);
          float jx = in.jx, jy = in.jy;
          if (fbLen(jx, jy) > 0.3f) p.dir = atan2f(jy, jx);
          if (m.phase == FBP_KICKOFF && m.phaseT > 0.6f && (in.released & (FB_B_PASS | FB_B_THRU | FB_B_LOB | FB_B_SHOT))) {
            int r = fbPickReceiver(i, -fbAtkDir(p.team), 0, false);
            fbTakeRestart(i, r, 0);
          } else if (m.phaseT > 0.6f && (in.released & (FB_B_PASS | FB_B_THRU))) {
            int r = fbPickReceiver(i, cosf(p.dir), sinf(p.dir), false);
            fbTakeRestart(i, r, 0);
          } else if (m.phaseT > 0.6f && (in.released & (FB_B_LOB | FB_B_SHOT))) {
            int r = fbPickReceiver(i, cosf(p.dir), sinf(p.dir), false);
            fbTakeRestart(i, r, 2);
          } else if (m.phaseT > 12) {  // uzun beklemede kendiliğinden
            fbTakeRestart(i, -1, 0);
          }
        }
        continue;
      }
      if (i == m.taker) {
        float d = fbLen(m.rx - p.x, m.ry - p.y);
        if (d > 1.2f) fbSeek(p, p.tx, p.ty, fbTopSpeed(p));
        else {
          fbMove(p, 0, 0);
          bool everyoneSet = m.phaseT > 1.6f;
          if (everyoneSet) {
            if (m.phase == FBP_KICKOFF) fbTakeRestart(i, fbPickReceiver(i, -fbAtkDir(p.team), 0, false), 0);
            else if (m.phase == FBP_CORNER) {
              int t = fbNearestOf(p.team, fbOppGoalX(p.team) - fbAtkDir(p.team) * 7, FB_W / 2, true);
              fbTakeRestart(i, t, 2);
            } else if (m.phase == FBP_GOALKICK) {
              int r = fbPickReceiver(i, fbAtkDir(p.team), 0, false);
              fbTakeRestart(i, r, r >= 0 && fbLen(m.pl[r].x - p.x, m.pl[r].y - p.y) > 25 ? 2 : 0);
            } else
              fbTakeRestart(i, -1, 0);
          }
        }
        continue;
      }
      fbSeek(p, p.tx, p.ty, fbTopSpeed(p) * 0.9f);
    }
    // top yerinde
    if (m.phase != FBP_PLAY) b.x = m.rx, b.y = m.ry, b.z = 0, b.vx = b.vy = b.vz = 0;
    return;
  }
  // oyun
  static int chaser[2] = {-1, -1}, second[2] = {-1, -1};
  if (m.ticks % 3 == 0 || chaser[0] < 0) fbAiChasers(chaser, second);
  for (int i = 0; i < 2 * FB_NP; i++) {
    FbPl& p = m.pl[i];
    if (p.human >= 0) fbHumanPlayer(p.human, i);
    else fbAiPlayer(i, chaser[p.team], second[p.team]);
    if (p.slide > 0 && fbSlideContact(i)) {  // faul: serbest vuruş (kartlar sonraki tur)
      m.fouls[p.team]++;
      fbEvent(FBE_FOUL, p.team, i);
      float fx = fbClamp(p.x, 1, FB_L - 1), fy = fbClamp(p.y, 1, FB_W - 1);
      fbSetRestart(FBP_FREEKICK, 1 - p.team, fx, fy);
      return;
    }
  }
  // oyuncular birbirinin içinden geçmesin (yumuşak itme)
  for (int i = 0; i < 2 * FB_NP; i++)
    for (int j = i + 1; j < 2 * FB_NP; j++) {
      FbPl &a = m.pl[i], &c = m.pl[j];
      float dx = c.x - a.x, dy = c.y - a.y, d2 = dx * dx + dy * dy;
      if (d2 < 0.36f && d2 > 1e-6f) {
        float d = sqrtf(d2), push = (0.6f - d) * 0.5f;
        float wa = 0.5f + 0.25f * (fbS(c.phy) - fbS(a.phy));
        a.x -= dx / d * push * 2 * wa, a.y -= dy / d * push * 2 * wa;
        c.x += dx / d * push * 2 * (1 - wa), c.y += dy / d * push * 2 * (1 - wa);
      }
    }
  // top
  if (b.owner >= 0 && m.pl[b.owner].holdBall > 0) {
    // kalecinin elinde: fbAiPlayer/fbHumanPlayer yerleştirdi
  } else {
    int goalSide = 0;
    int r = fbBallStep(b, goalSide);
    if (r == 3) {
      int scorer = goalSide ? (fbAtkDir(0) > 0 ? 0 : 1) : (fbAtkDir(0) > 0 ? 1 : 0);
      m.score[scorer]++;
      m.onTarget[scorer]++;
      fbEvent(FBE_GOAL, scorer, b.last >= 0 ? b.last : 0);
      m.phase = FBP_GOAL, m.phaseT = 0;
      m.restartTeam = (int8_t)(1 - scorer);
      b.owner = -1;
      b.vx *= 0.15f, b.vy *= 0.15f, b.vz = 0;
      return;
    }
    if (r == 1 || r == 2) {
      b.owner = -1;
      fbBallOut(r, goalSide);
      return;
    }
    if (b.owner < 0) {  // en yakından başlayarak (takım sırası kayırmasın)
      int order[2 * FB_NP];
      float dist[2 * FB_NP];
      for (int i = 0; i < 2 * FB_NP; i++) order[i] = i, dist[i] = fbLen(b.x - m.pl[i].x, b.y - m.pl[i].y);
      for (int a = 1; a < 2 * FB_NP; a++)
        for (int c = a; c > 0 && dist[order[c]] < dist[order[c - 1]]; c--) {
          int t = order[c];
          order[c] = order[c - 1], order[c - 1] = t;
        }
      for (int k = 0; k < 2 * FB_NP && dist[order[k]] < 2.6f; k++) {
        fbTryControl(order[k]);
        if (b.owner >= 0) break;
      }
    }
    else {
      // rakip sürmedeki topa çok yakınsa (gövde teması) top serbest kalabilir
      FbPl& o = m.pl[b.owner];
      for (int i = 0; i < 2 * FB_NP; i++) {
        FbPl& p = m.pl[i];
        if (p.team == o.team || p.stun > 0 || p.kickCd > 0) continue;
        float d = fbLen(b.x - p.x, b.y - p.y);
        if (d < fbReach(p) * 0.8f && fbRand() < 0.04f + 0.04f * (fbS(p.def) - fbS(o.dri))) {
          b.owner = -1;
          fbTryControl(i);
          break;
        }
      }
    }
  }
  if (m.poss >= 0) m.possTicks[m.poss]++;
}
static void fbStep() {
  fbStepInner();
  for (int c = 0; c < 2; c++) FM->in[c].pressed = FM->in[c].released = 0;  // tuş kenarları tüketildi
}

// Devre arası ve maç sonu: dışarıdan (oyun ekranı) devam ettirilir
static void fbContinue() {
  FbMatch& m = *FM;
  if (m.phase == FBP_HALF) fbHalfTime();
}
