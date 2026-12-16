// Futbol oturumunun akışı bilgisayarda: menü, telefon bağlanması, maç, olaylar, duraklatma, maç sonu.
// Ekranları PPM olarak yazar (argv[1] klasörü). g++ -O2 -std=gnu++17 -DHOST -I../../src/apps/games/futbol app.cpp
#include <cstdio>
#include <cstdlib>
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

int main(int argc, char** argv) {
  outDir = argc > 1 ? argv[1] : nullptr;
  fbAppInit();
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
  fbAppTap(250, FBM_CHIP_Y + 10, now);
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
  CHECK(fbHostSent.back().size() == FBT_LEN && fbHostSent.back()[3] == 'T');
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
      fbAppTap(160, 26 + 196 - 20, now);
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
  fbAppTap(220, 26 + 196 - 20, now);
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
  printf("%d denetim, %d hata\n", checks, fails);
  return fails ? 1 : 0;
}
