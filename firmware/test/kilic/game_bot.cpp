// Oyun dengesi: farklı tepki süresi ve hata oranındaki botlar kaçıncı dalgaya varıyor (bilgisayarda)
//   g++ -O2 game_bot.cpp -o /tmp/bot && /tmp/bot 600 15 [40 oyun] [zorluk 0-2]
#include <cstdio>
#include <cstdlib>
#include <random>
#include "../../src/apps/games/kilic/kl_game.h"
static std::mt19937 rng;
static uint32_t R(uint32_t n) { return n ? rng() % n : 0; }
int main(int argc, char** argv) {
  int react = argc > 1 ? atoi(argv[1]) : 250, errPct = argc > 2 ? atoi(argv[2]) : 5, games = argc > 3 ? atoi(argv[3]) : 40;
  int diff = argc > 4 ? atoi(argv[4]) : KDF_NORMAL;
  long sumWave = 0, sumScore = 0, sumMs = 0;
  int maxWave = 0, hist[8] = {0};
  for (int gi = 0; gi < games; gi++) {
    rng.seed(gi + 1);
    KlGame G;
    G.rand = R;
    G.diff = (uint8_t)diff;
    G.start();
    uint32_t swingReadyAt = 0, seenSince = 0;
    int lastTarget = -1;
    for (int step = 0; step < 400000 && G.phase != KP_OVER; step++) {
      G.update(16);
      if (G.phase == KP_CARDS) {
        G.pick(G.offerId, R(3));
        continue;
      }
      if (G.phase == KP_SHOP) {  // demirci: önce zırh, sonra alev yolu, sarsıntı, halka; iksir
        static uint8_t seq = 0;
        static const uint8_t ORD[] = {KSH_POTION, KSH_ARMOR, KSH_FIRE, KSH_SLAM, KSH_RING};
        for (int k = 0; k < 20; k++)
          for (uint8_t it : ORD) G.buy(G.offerId, ++seq, it);
        G.shopDone(G.offerId);
        continue;
      }
      if (G.phase != KP_PLAY) continue;
      // kalkan: şövalye kılıcı kaldırınca tepki süresi sonra
      if (G.kn.on && G.kn.mode == KM_WINDUP) {
        if (G.gt - G.kn.modeAt > (uint32_t)react) G.shield(true);
      } else if (G.shieldOn)
        G.shield(false);
      if (G.gt < swingReadyAt) continue;
      int8_t d = -1;
      bool knight = false;
      if (G.kn.on && G.kn.mode == KM_SEQ && G.gt - G.kn.modeAt > (uint32_t)react) d = G.kn.seq[G.kn.seqI], knight = true;
      KlFoe* t = nullptr;
      int bats = 0;
      for (auto& f : G.foe)
        if (G.inRange(f)) {
          bats += f.type == KN_BAT;
          if (!t || f.d < t->d) t = &f;
        }
      // hedefi görünce tepki süresi kadar bekle (goblin oku dönünce de yeniden)
      int key = t ? t->id * 16 + G.need(*t) : -1;
      if (key != lastTarget) lastTarget = key, seenSince = G.gt;
      if (t && d < 0 && G.gt - seenSince >= (uint32_t)react) d = bats >= 3 ? (int8_t)KD_CW : G.need(*t);
      if (d < 0) continue;
      if ((int)R(100) < errPct) {  // hata: çoğu komşu yön (çapraz karışıklığı), bazen bambaşka
        if (d < 4 && R(2)) d = (int8_t)(KD_UR + R(4));
        else if (d >= 4 && d < 8) d = (int8_t)R(4);
        else d = (int8_t)((d + 1 + R(3)) % 4);
      }
      if (d >= KL_NLIN) G.circle(d);
      else G.swing(d);
      (void)knight;
      swingReadyAt = G.gt + (uint32_t)(react * 0.8f);
    }
    sumWave += G.wave, sumScore += G.score, sumMs += G.gt;
    if (G.wave > maxWave) maxWave = G.wave;
    hist[std::min(7, (int)G.wave / 5)]++;
    if (getenv("BOT_V")) printf("  dalga %d skor %u öldürme %u ıska %u hasar %u engel %u\n", G.wave, G.score, G.kills, G.misses, G.hurts, G.blocks);
  }
  printf("tepki %d ms, hata %%%d: ortalama dalga %.1f (en çok %d), ortalama skor %ld, ortalama süre %.1f dk; dalga dağılımı",
         react, errPct, sumWave / (float)games, maxWave, sumScore / games, sumMs / (float)games / 60000.0f);
  for (int i = 0; i < 8; i++) printf(" %d-%d:%d", i * 5, i * 5 + 4, hist[i]);
  printf("\n");
}
