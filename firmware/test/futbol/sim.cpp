// Futbol motoru: bilgisayarda yapay zekâya karşı yapay zekâ maçları (ekran yok).
//   g++ -O2 -std=gnu++17 -I../../src/apps/games/futbol sim.cpp -o /tmp/fbsim && /tmp/fbsim [maç] [dakika]
#include <cstdio>
#include <cstdlib>
#define FB_DEBUG 1
#include "fb_core.h"

int main(int argc, char** argv) {
  int games = argc > 1 ? atoi(argv[1]) : 10;
  float mins = argc > 2 ? atof(argv[2]) : 5;
  static FbMatch m;
  int tg = 0, tShots = 0, tOn = 0, tPass = 0, tPassOk = 0, tCorn = 0, tFoul = 0, tOut = 0, tSave = 0, tPost = 0, nan = 0;
  int stuck = 0;
  for (int g = 0; g < games; g++) {
    int a = g % FB_TEAM_N, b = (g * 7 + 3) % FB_TEAM_N;
    if (a == b) b = (b + 1) % FB_TEAM_N;
    fbMatchInit(m, a, b, mins, 1000 + g);
    int outs = 0, saves = 0, posts = 0;
    float lastBx = 0, still = 0, maxStill = 0;
    while (m.phase != FBP_END && m.ticks < 60 * 60 * 30) {
      fbStep();
      if (m.phase == FBP_HALF) fbContinue();
      for (int e = 0; e < m.evN; e++) {
        if (m.ev[e].kind == FBE_OUT) outs++;
        if (m.ev[e].kind == FBE_SAVE) saves++;
        if (m.ev[e].kind == FBE_POST) posts++;
      }
      m.evN = 0;
      if (!(m.b.x == m.b.x) || !(m.b.y == m.b.y)) nan++;
      if (m.phase == FBP_PLAY) {
        if (fabsf(m.b.x - lastBx) < 0.01f) still += FB_DT;
        else still = 0;
        if (still > maxStill) maxStill = still;
        if (still > 8 && still < 9.5f && (m.ticks % 6 == 0)) {
          int o = m.b.owner;
          printf("  takıldı: top %.1f,%.1f z%.1f v%.2f sahip %d (%s slot %d hold %.1f stun %.1f kickCd %.2f) aiT %.2f last %d kicker %d phase %d\n", m.b.x, m.b.y, m.b.z,
                 fbLen(m.b.vx, m.b.vy), o, o >= 0 ? m.pl[o].name : "-", o >= 0 ? m.pl[o].slot : -1, o >= 0 ? m.pl[o].holdBall : 0,
                 o >= 0 ? m.pl[o].stun : 0, o >= 0 ? m.pl[o].kickCd : 0, o >= 0 ? m.aiT[o] : 0, m.b.last, m.b.kicker, m.phase);
        }
        lastBx = m.b.x;
      }
    }
    if (maxStill > 8) stuck++;
    int pt = m.possTicks[0] + m.possTicks[1] + 1;
    printf("%-14s %d-%d %-14s  şut %2d/%2d  isabet %d/%d  pas %3d/%3d %3d/%3d  top %%%d  korner %d/%d faul %d/%d  out %d kurtarış %d direk %d  dk %.0f  durgun %.1fs\n",
           FB_TEAMS[a].name, m.score[0], m.score[1], FB_TEAMS[b].name, m.shots[0], m.shots[1], m.onTarget[0], m.onTarget[1], m.passOk[0],
           m.passes[0], m.passOk[1], m.passes[1], m.possTicks[0] * 100 / pt, m.corners[0], m.corners[1], m.fouls[0], m.fouls[1], outs,
           saves, posts, m.clock / 60, maxStill);
    tg += m.score[0] + m.score[1];
    tShots += m.shots[0] + m.shots[1];
    tOn += m.onTarget[0] + m.onTarget[1];
    tPass += m.passes[0] + m.passes[1];
    tPassOk += m.passOk[0] + m.passOk[1];
    tCorn += m.corners[0] + m.corners[1];
    tFoul += m.fouls[0] + m.fouls[1];
    tOut += outs, tSave += saves, tPost += posts;
  }
  printf("pas: arkadaş %d rakip %d dışarı %d kötü dokunuş %d\n", fbDbgPassTm, fbDbgPassLostOpp, fbDbgPassOut, fbDbgBadTouch);
  printf("ORT: gol %.2f  şut %.1f  isabet %.1f  pas %.0f (%%%d)  korner %.1f  faul %.1f  out %.1f  kurtarış %.1f direk %.1f  NaN %d  takılı %d\n",
         tg / (float)games, tShots / (float)games, tOn / (float)games, tPass / (float)games, tPass ? tPassOk * 100 / tPass : 0,
         tCorn / (float)games, tFoul / (float)games, tOut / (float)games, tSave / (float)games, tPost / (float)games, nan, stuck);
}
