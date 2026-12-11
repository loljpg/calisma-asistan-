#include <cstdio>
#include <random>
#include "../../src/apps/games/kilic/kl_game.h"
static std::mt19937 rng;
static uint32_t R(uint32_t n) { return n ? rng() % n : 0; }
int main(int argc, char** argv) {
  int react = argc > 1 ? atoi(argv[1]) : 250, errPct = argc > 2 ? atoi(argv[2]) : 5, games = 20;
  long sumWave = 0, sumScore = 0; int maxWave = 0;
  for (int g = 0; g < games; g++) {
    rng.seed(g + 1);
    KlGame G; G.rand = R; G.start();
    uint32_t swingReadyAt = 0; int shieldTimer = -1;
    for (int step = 0; step < 200000 && G.phase != KP_OVER; step++) {
      G.update(16);
      if (G.phase == KP_CARDS) { G.pick(G.offerId, R(3)); continue; }
      if (G.phase != KP_PLAY) continue;
      // kalkan: şövalye kılıcı kaldırınca tepki süresi sonra
      if (G.kn.on && G.kn.mode == KM_WINDUP) { if (G.gt - G.kn.modeAt > (uint32_t)react) G.shield(true); }
      else if (G.shieldOn) G.shield(false);
      if (G.gt < swingReadyAt) continue;
      int8_t d = -1;
      if (G.kn.on && G.kn.mode == KM_SEQ && G.gt - G.kn.modeAt > (uint32_t)react) d = G.kn.seq[G.kn.seqI];
      KlFoe* t = nullptr;
      for (auto& f : G.foe) if (G.inRange(f) && (!t || f.d < t->d)) t = &f;
      if (t && d < 0) { uint32_t since = G.gt; (void)since; d = G.need(*t); }
      if (d >= 0) {
        if ((int)R(100) < errPct) d = (d + 1 + R(3)) % 4;
        G.swing(d);
        swingReadyAt = G.gt + react;
      }
    }
    sumWave += G.wave; sumScore += G.score; if (G.wave > maxWave) maxWave = G.wave;
    printf("oyun %2d: dalga %2d skor %6u öldürme %3u ıska %3u hasar %u engel %u en yüksek çarpan x%u\n", g, G.wave, G.score, G.kills, G.misses, G.hurts, G.blocks, G.bestMult);
  }
  printf("ortalama dalga %.1f, en çok %d, ortalama skor %ld\n", sumWave / (float)games, maxWave, sumScore / games);
}
