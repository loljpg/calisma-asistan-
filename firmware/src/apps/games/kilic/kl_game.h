#pragma once
// Gölge Kılıcı · oyun kuralları (çizimden bağımsız; bilgisayarda botla sınanır).
// Dünya: göz yüksekliği 1, zemin 0. Düşman uzaklığı d (metre gibi): 9'dan gelir, KL_REACH'e varınca vurur.
// Kesme menzili KL_CUT_D. Oyun saati gt yalnız oyun sürerken ilerler (duraklama, kart ve demirci donar).
// Zorluk: başta seçilir (Kolay / Normal / Kâbus) ve dalga dalga artar. Yeni düşman türleri ilk gelirken alan
// sakinleşir (önce boşalır, o düşman bitene dek başkası gelmez). Her beş dalga bir bölgedir (zindan, lanetli
// orman, buz mağarası, volkan); beşinci dalga bölgenin şövalyesi, ardından demirci ve yeni bölge.
// İlerleme: düşmanlar altın ve (seçkinler, şövalyeler) ruh taşı düşürür; demircide zırh, kılıç yolları
// (alev, buz, şimşek), büyü düzeyleri ve iksir alınır. Dalga sonlarında nadirlikli sandıklar.
// Büyüler hareketle: daire = alev halkası, iki kez hızlıca aşağı = yer sarsıntısı (bekleme süreli).
#include <math.h>
#include <string.h>
#include <algorithm>
#include "kl_proto.h"

// KN_SKEL: gulyabani (adı eskiden iskeletti). KN_GUARD: kalkanlı muhafız (iki vuruş), KN_ARCHER: okçu,
// KN_BOLT: okçunun oku (savuşturulur ya da kalkanla karşılanır)
enum KlFoeType : uint8_t { KN_SKEL, KN_GOBLIN, KN_ORC, KN_BAT, KN_KNIGHT, KN_GUARD, KN_ARCHER, KN_BOLT, KN_N };
static const float KL_REACH = 1.25f, KL_CUT_D = 2.6f, KL_BAT_CUT_D = 2.9f, KL_SPAWN_D = 9.0f;
static const int KL_MAXFOE = 20, KL_MAXEV = 24, KL_MAXSPAWN = 44;
static const uint16_t KL_BASE[KN_N] = {10, 15, 20, 5, 0, 20, 15, 5};
static const uint8_t KL_GOLDV[KN_N] = {2, 3, 5, 1, 0, 5, 4, 0};
static const uint8_t KL_MAXHEART = 6;

struct KlFoe {
  bool used;
  uint8_t type;
  int8_t dir;       // istenen kesme yönü
  bool shieldUp;    // ork: kalkan duruyor (önce aşağı); muhafız: kalkan duruyor (oku kesince düşer)
  bool flipped;     // goblin: ok yönü değişti
  bool dying;
  bool elite;       // seçkin: bir can fazla, hızlı, bol altın
  uint8_t hp;       // kalan vuruş (kalkan hariç)
  uint8_t mode;     // okçu: 0 yürür, 1 nişan alır ve atar, 2 saldırır
  uint8_t shots;    // okçu: kalan ok
  float d, x, y;    // uzaklık, yanal konum, yükseklik (yarasa, ok)
  float lane, speed, ph, stopD;
  uint32_t hitAt, dieAt, flipAt, born, stunUntil, fireAt;
  int8_t dieDir;    // ölümdeki kesme yönü (parçalar o yöne)
  uint8_t id;       // çizim için kalıcı numara
};

enum KlKnMode : uint8_t { KM_WALK, KM_SEQ, KM_WINDUP, KM_STRIKE, KM_STAGGER, KM_DOWN };
struct KlKnight {
  bool on;
  uint8_t mode, hp, hpMax, appear, region;
  float d;
  int8_t seq[10];
  uint8_t seqN, seqI;
  uint32_t modeAt, nextAtk, windup, hitAt;
  bool blocked;  // son saldırı engellendi
  int16_t lastStep;  // son ağır adımın sırası (sarsıntı ve titreşim)
};
static const uint32_t KL_CINE_MS = 3400;  // şövalye dalgasının giriş sinematiği

enum : uint8_t { SP_CALM = 1, SP_SOLO = 2, SP_ELITE = 4 };  // alan boşalınca gelir; o bitene dek başkası gelmez
struct KlSpawn {
  uint16_t delay;  // öncekinin gelişinden (ya da yalnız gelen düşmanın bitişinden) sonra
  uint8_t type, count;
  int8_t lane;
  uint8_t flags;
};

struct KlEv {
  uint16_t seq;
  uint8_t code, val;
  uint32_t t;  // CYD ms (yaş için)
};

// Görsel izler (çizici okur)
struct KlFx {
  uint32_t slashAt;
  int8_t slashDir;
  float slashD, slashX, slashY;  // dünyada nerede
  uint32_t hurtAt, blockAt, comboAt, missAt, whirlAt, ringAt, slamAt, freezeAt, chainAt, goldAt;
  float chainX0, chainD0, chainX1, chainD1;
  uint8_t comboVal, goldVal;
  bool soulBlock;
  uint32_t shakeAt;  // ekran sarsıntısı (çizici okur)
  uint16_t shakeMs;
  uint8_t shakeAmp;
};

// Demirci fiyatları: [eşya][düzey] altın; kılıç yollarında ruh taşı da
static const uint16_t KL_SHOP_GOLD[KSH_N][3] = {{60, 110, 170}, {80, 140, 220}, {80, 140, 220}, {80, 140, 220},
                                                {0, 70, 130},   {50, 90, 150},  {35, 35, 35}};
static const uint8_t KL_SHOP_SOUL[KSH_N][3] = {{0, 0, 0}, {1, 2, 3}, {1, 2, 3}, {1, 2, 3}, {0, 1, 1}, {0, 1, 1}, {0, 0, 0}};
static const uint16_t KL_RING_CD[4] = {0, 14000, 10000, 7000}, KL_SLAM_CD[4] = {0, 16000, 12000, 9000};
static const float KL_RING_R[4] = {0, 3.3f, 3.8f, 4.4f};

struct KlGame {
  uint8_t phase = KP_MENU;
  uint8_t diff = KDF_NORMAL;
  uint8_t hearts = 3, maxHearts = 3;
  uint32_t score = 0, best = 0, waveScore = 0;
  uint16_t wave = 0;
  uint16_t streak = 0;
  uint8_t mult = 1;
  uint32_t gt = 0;  // oyun saati (ms)
  KlFoe foe[KL_MAXFOE];
  uint8_t nextId = 1;
  KlKnight kn{};
  KlSpawn sp[KL_MAXSPAWN];
  int spN = 0, spI = 0;
  uint32_t spLast = 0, quietSince = 0;
  bool soloWait = false;  // yalnız gelen (ve sürüsü) bitene dek sıradaki gelmez
  // ıskayı geri alma: dairenin (ya da yer sarsıntısının) başı düz kesme sayılıp ıska olduysa geri alınır
  uint16_t missStreak = 0;
  uint8_t missMult = 1, missSeqI = 0, missN = 0;
  bool missUndo = false;
  float speedMul = 1;
  uint32_t readyUntil = 0;
  // İlerleme
  uint16_t gold = 0;
  uint8_t souls = 0;
  uint8_t shopLv[KSH_N] = {0};  // zırh, alev, buz, şimşek, halka, sarsıntı, (iksir sayısı)
  uint32_t ringReadyAt = 0, slamReadyAt = 0, lastDownAt = 0;
  bool ringWasReady = true, slamWasReady = true;
  uint8_t lastBuySeq = 0xFF;
  // Güçlendirmeler (sandık)
  uint8_t offer[3] = {0, 1, 2}, offerId = 0, lastOffer[3] = {0xFF, 0xFF, 0xFF};
  int8_t picked = -1;
  bool fxFlame = false, fxPotion = false, fxTime = false, fxBlood = false, fxHaste = false, fxHoly = false,
       fxShadow = false;  // bu dalga
  bool soul = false;      // sıradaki hasarı engeller (kullanılana dek)
  uint8_t extraFoes = 0;  // ruh kalkanının bedeli: sonraki dalgaya bir düşman
  // Kalkan
  bool shieldOn = false;
  uint32_t shieldAt = 0;
  // Olaylar (telefona) ve görsel izler
  KlEv ev[KL_MAXEV];
  uint8_t evN = 0;
  uint16_t evSeq = 0;
  uint32_t (*nowMs)() = nullptr;  // olay zamanı (CYD saati)
  KlFx fx{};
  // Sayaçlar (test ve sonuç ekranı)
  uint32_t kills = 0, misses = 0, hurts = 0, blocks = 0, parries = 0;
  uint8_t bestMult = 1;
  bool newBest = false;
  uint32_t (*rand)(uint32_t) = nullptr;

  uint32_t R(uint32_t n) { return rand ? rand(n) : 0; }

  void event(uint8_t code, uint8_t val = 0) {
    KlEv e{++evSeq, code, val, nowMs ? nowMs() : 0};
    if (evN == KL_MAXEV) memmove(ev, ev + 1, sizeof(KlEv) * (--evN));
    ev[evN++] = e;
  }

  // ---- Bölge ve güç ----
  uint16_t stage() const { return wave ? (uint16_t)((wave - 1) / 5) : 0; }  // kaçıncı bölge (0'dan; dördü geçince sürer)
  uint8_t region() const { return (uint8_t)(stage() % KR_N); }
  bool bossWave(uint16_t w) const { return w % 5 == 0; }

  // ---- Kombo ----
  uint8_t multFor(uint16_t s) const {
    uint8_t m = s >= 18 ? 5 : s >= 10 ? 3 : s >= 4 ? 2 : 1;
    if ((fxBlood || fxShadow) && m > 3) m = 3;
    return m;
  }
  uint8_t effMult() const { return fxPotion ? 1 : mult; }
  void addStreak() {
    streak++;
    uint8_t m = multFor(streak);
    if (m > mult) {
      fx.comboAt = gt;
      fx.comboVal = m;
      event(KE_COMBO, m);
    }
    mult = m;
    if (mult > bestMult) bestMult = mult;
  }
  void breakStreak() {
    if (fxShadow) return;  // gölge adımı: ıska komboyu bozmaz
    if (fxBlood) {  // kan bağı: bir kademe düşer
      static const uint16_t LV[4] = {0, 4, 10, 18};
      int lv = mult == 5 ? 3 : mult == 3 ? 2 : mult == 2 ? 1 : 0;
      streak = lv > 0 ? LV[lv - 1] : 0;
    } else streak = 0;
    mult = multFor(streak);
  }
  void addScore(uint32_t base) {
    uint32_t s = base * effMult();
    if (fxTime) s /= 2;
    if (fxHoly) s *= 2;
    if (diff == KDF_EASY) s = s * 3 / 4;
    else if (diff == KDF_NIGHTMARE) s = s * 3 / 2;
    score += s;
    waveScore += s;
  }
  void addGold(uint32_t g) {
    if (!g) return;
    gold = (uint16_t)std::min<uint32_t>(9999, gold + g);
    fx.goldAt = gt ? gt : 1;
    fx.goldVal = (uint8_t)std::min<uint32_t>(255, g);
    event(KE_GOLD, fx.goldVal);
  }

  // ---- Oyun akışı ----
  void start() {
    maxHearts = diff == KDF_EASY ? 4 : 3;
    hearts = maxHearts;
    score = waveScore = 0;
    wave = 0;
    streak = 0;
    mult = 1;
    gt = 0;
    memset(foe, 0, sizeof foe);
    kn = KlKnight{};
    soul = false;
    extraFoes = 0;
    fxFlame = fxPotion = fxTime = fxBlood = fxHaste = fxHoly = fxShadow = false;
    kills = misses = hurts = blocks = parries = 0;
    bestMult = 1;
    newBest = false;
    evN = 0;
    fx = KlFx{};
    shieldOn = false;
    gold = 0;
    souls = 0;
    memset(shopLv, 0, sizeof shopLv);
    shopLv[KSH_RING] = 1;                      // alev halkası baştan açık
    if (diff == KDF_EASY) shopLv[KSH_SLAM] = 1;  // Kolay'da yer sarsıntısı da
    ringReadyAt = slamReadyAt = lastDownAt = 0;
    ringWasReady = slamWasReady = true;
    memset(lastOffer, 0xFF, sizeof lastOffer);
    nextWave();
  }
  void clearField() {  // sahneyi boşalt (menü arkası)
    memset(foe, 0, sizeof foe);
    kn = KlKnight{};
    fx = KlFx{};
    spN = spI = 0;
  }
  // Hız: zorluğa göre başlangıç ve artış; her bölge biraz daha
  float speedFor(uint16_t w) const {
    static const float B[3] = {0.64f, 0.74f, 0.86f}, S[3] = {0.026f, 0.04f, 0.05f}, M[3] = {1.35f, 1.7f, 1.95f};
    return fminf(B[diff] + S[diff] * (w - 1), M[diff]);
  }
  void nextWave() {
    wave++;
    waveScore = 0;
    speedMul = speedFor(wave);
    planWave();
    phase = KP_READY;
    // Şövalye dalgası: kısa giriş sinematiği (şeritler, ağır adımlar, sarsıntı); şövalye karanlıktan yürür
    readyUntil = gt + (bossWave(wave) ? KL_CINE_MS : (wave > 1 && wave % 5 == 1) ? 2600 : 1800);
    if (bossWave(wave)) kn.modeAt = gt, kn.d = KL_SPAWN_D + 1.0f, kn.lastStep = INT16_MIN;
    if (wave > 1 && wave % 5 == 1) event(KE_REGION, region());
    event(bossWave(wave) ? KE_BOSS : KE_WAVE, (uint8_t)wave);
  }
  bool cinematic() const { return phase == KP_READY && bossWave(wave) && kn.on; }
  void shake(uint8_t amp, uint16_t ms) {
    if (fx.shakeAt && gt - fx.shakeAt < fx.shakeMs && fx.shakeAmp > amp) return;  // güçlüsü sürüyor
    fx.shakeAt = gt ? gt : 1, fx.shakeMs = ms, fx.shakeAmp = amp;
  }
  void addSpawn(uint32_t delay, uint8_t type, int8_t lane, uint8_t count = 1, uint8_t flags = 0) {
    if (spN < KL_MAXSPAWN) sp[spN++] = KlSpawn{(uint16_t)delay, type, count, lane, flags};
  }
  // Sakin geliş: a. dalgaya dek hep, b'ye dek azalan olasılıkla (zorluk sıçramasın)
  bool calm(uint16_t a, uint16_t b) { return wave < a || (wave < b && R(100) < 100u * (b - wave) / (b - a + 1)); }
  // Çapraz ok olasılığı (yüzde): 7. dalgadan sonra azar azar
  uint32_t diagPct() const {
    if (wave < 7) return 0;
    return (uint32_t)fminf(8 + 3 * (wave - 7) + (diff == KDF_NIGHTMARE ? 6 : 0), diff == KDF_EASY ? 25 : 40);
  }
  // Seçkin olasılığı (yüzde): ilk şövalyeden sonra, bölge bölge artar
  uint32_t elitePct() const {
    if (wave < 6) return 0;
    static const float K[3] = {0.5f, 1.0f, 1.6f};
    return (uint32_t)fminf((4 + 2.2f * (wave - 6)) * K[diff], 35);
  }
  void planWave() {
    spN = spI = 0;
    spLast = gt + 1800;
    soloWait = false;
    uint8_t rg = region();
    if (bossWave(wave)) {
      kn = KlKnight{};
      kn.on = true;
      kn.appear = (uint8_t)(wave / 5);
      kn.region = rg;
      int hp = 2 + kn.appear / 2 + (rg == KR_ICE) + (diff == KDF_NIGHTMARE);
      kn.hp = kn.hpMax = (uint8_t)std::min(hp, 8);                                         // 2, 3, 4 (buz), 4, ...
      kn.seqN = (uint8_t)std::min(3 + kn.appear / 2 + (diff == KDF_NIGHTMARE) - (diff == KDF_EASY && kn.appear > 1), 8);
      float wu = fmaxf(560, 1150 - 90.0f * (kn.appear - 1));
      if (rg == KR_VOLCANO) wu *= 0.85f;  // kor lordu hızlı
      if (diff == KDF_EASY) wu *= 1.2f;
      else if (diff == KDF_NIGHTMARE) wu *= 0.88f;
      kn.windup = (uint32_t)wu;
      kn.d = KL_SPAWN_D;
      kn.mode = KM_WALK;
      kn.modeAt = spLast;
      for (int i = 0; i < extraFoes; i++) addSpawn(i ? 2500 : 4000, KN_SKEL, (int8_t)((int)R(3) - 1));
      extraFoes = 0;
      return;
    }
    static const float CM[3] = {0.8f, 1.0f, 1.25f};
    int n = (int)((3 + (2 * wave) / 3 + wave / 5) * CM[diff]) + extraFoes;
    if (n > 24) n = 24;
    extraFoes = 0;
    uint32_t gap = (uint32_t)fmaxf(diff == KDF_NIGHTMARE ? 600 : 700, 2000 - 60.0f * (wave - 1));
    bool bats = false, gob = false, arch = false;
    int8_t lastLane = 0;
    // Bölgenin düşmanları: zindan dengeli; orman goblin ve okçu; buz ork ve muhafız; volkan yarasa ve seçkin
    static const uint8_t RW[KR_N][6] = {  // gulyabani, goblin, ork, yarasa, muhafız, okçu (ağırlık çarpanı ×10)
        {10, 10, 10, 10, 10, 10}, {9, 16, 7, 8, 8, 16}, {9, 8, 15, 7, 16, 9}, {9, 9, 10, 16, 9, 10}};
    const uint8_t* rw = RW[rg];
    for (int i = 0; i < n && spN < KL_MAXSPAWN - 3;) {
      // Türler: 1-2 yalnız gulyabani; 3 goblin; 4 okçu ve gulyabani ikilisi; 6 ork; 7 muhafız; 8 yarasa sürüsü
      uint32_t wS = 100, wG = wave >= 3 ? (14 + 4 * wave) * rw[1] / 10 : 0, wO = wave >= 6 ? (10 + 3 * wave) * rw[2] / 10 : 0;
      uint32_t wB = (wave >= 8 && !bats) ? 28 * rw[3] / 10 : 0, wC = wave >= 4 ? 10 + 2 * wave : 0;
      uint32_t wU = wave >= 7 ? (8 + 3 * wave) * rw[4] / 10 : 0, wA = wave >= 4 ? (8 + 2 * wave) * rw[5] / 10 : 0;
      uint32_t r = R(wS + wG + wO + wB + wC + wU + wA);
      if (wave == 3 && !gob && i == n / 2) r = wS;  // 3. dalgada bir goblin kesin (tanışma)
      int8_t lane = (int8_t)((int)R(3) - 1);
      if (lane == lastLane && R(2)) lane = (int8_t)((int)R(3) - 1);  // aynı şeritte üst üste az
      lastLane = lane;
      uint32_t dly = i ? gap - R(gap / 4) : 400;
      uint8_t el = R(100) < elitePct() ? SP_ELITE : 0;
      if (r < wS) {
        addSpawn(dly, KN_SKEL, lane, 1, el), i++;
      } else if ((r -= wS) < wG) {  // goblin: 8. dalgaya dek hep tek başına, sonra azalarak (15'te hiç)
        addSpawn(dly, KN_GOBLIN, lane, 1, (calm(8, 15) ? SP_CALM | SP_SOLO : 0) | el), i++;
        gob = true;
      } else if ((r -= wG) < wO) {  // ork: 8'e dek tek başına, 13'te hiç
        addSpawn(dly, KN_ORC, lane, 1, (calm(8, 13) ? SP_CALM | SP_SOLO : 0) | el), i++;
      } else if ((r -= wO) < wB) {  // yarasa sürüsü: 10'a dek alan boşken, 15'te hiç
        uint8_t c = (uint8_t)fminf(3 + (wave - 8) / 3, 6);
        addSpawn(dly, KN_BAT, 0, c, calm(10, 15) ? SP_CALM | SP_SOLO : 0);
        bats = true;
        i += 2;
      } else if ((r -= wB) < wC) {  // kalabalık: 2 (9. dalgadan sonra 2-3) gulyabani ayrı şeritlerde
        int c = wave >= 9 ? 2 + (int)R(2) : 2;
        for (int k = 0; k < c && i < n; k++, i++) addSpawn(k ? 260 : dly, KN_SKEL, (int8_t)(k - 1));
      } else if ((r -= wC) < wU) {  // kalkanlı muhafız: 9'a dek tek başına
        addSpawn(dly, KN_GUARD, lane, 1, (calm(9, 14) ? SP_CALM | SP_SOLO : 0) | el), i++;
      } else {  // okçu: uzakta durur, ok atar; ok savuşturulur ya da kalkanla karşılanır
        addSpawn(dly, KN_ARCHER, lane, 1, (calm(7, 12) ? SP_CALM | SP_SOLO : 0) | el), i++;
        arch = true;
      }
    }
    if (wave == 3 && !gob) addSpawn(gap, KN_GOBLIN, 0, 1, SP_CALM | SP_SOLO);
    if (wave == 4 && !arch) addSpawn(gap, KN_ARCHER, 0, 1, SP_CALM | SP_SOLO);  // okçuyla tanışma
  }
  // Sıradaki gelişler: zamanı gelince; sakin olanlar alan boşalıp biraz durulunca; yalnız gelen bitene dek bekleme
  void spawnTick() {
    while (spI < spN) {
      if (soloWait) {
        if (alive()) return;
        soloWait = false;
        spLast = gt;
      }
      const KlSpawn& s = sp[spI];
      uint32_t dly = s.delay;
      if (spI && (sp[spI - 1].flags & SP_SOLO) && dly < 1300) dly = 1300;  // yalnızın ardından nefes
      if ((int32_t)(gt - (spLast + dly)) < 0) return;
      if ((s.flags & SP_CALM) && (alive() || gt - quietSince < 1000)) return;
      spawn(s);
      spLast = gt;
      spI++;
      soloWait = s.flags & SP_SOLO;
    }
  }
  KlFoe* newFoe(uint8_t type) {
    for (auto& f : foe)
      if (!f.used) {
        memset(&f, 0, sizeof f);
        f.used = true;
        f.type = type;
        f.hp = 1;
        f.id = nextId++;
        if (!nextId) nextId = 1;
        f.born = gt;
        return &f;
      }
    return nullptr;
  }
  int8_t randDir() { return (int8_t)R(4); }
  int8_t foeDir() { return R(100) < diagPct() ? (int8_t)(KD_UR + R(4)) : randDir(); }
  int8_t otherDir(int8_t o) {
    int8_t d = foeDir();
    for (int k = 0; k < 8 && d == o; k++) d = foeDir();
    return d == o ? (int8_t)((o + 1) % 4) : d;
  }
  void spawn(const KlSpawn& s) {
    uint16_t st = stage();
    for (int k = 0; k < s.count; k++) {
      KlFoe* f = newFoe(s.type);
      if (!f) return;
      f->lane = s.lane;
      f->x = s.lane * 0.85f;
      f->d = KL_SPAWN_D;
      f->dir = foeDir();
      switch (s.type) {
        case KN_SKEL: f->speed = 1.25f; break;
        case KN_GOBLIN: f->speed = 1.75f, f->ph = (float)R(628) / 100.0f; break;
        case KN_ORC:
          f->speed = 0.78f;
          f->shieldUp = true;
          while (f->dir == KD_DOWN) f->dir = foeDir();  // kalkan düşünce istenecek yön
          break;
        case KN_GUARD:  // kalkanlı muhafız: oku kesince kalkan düşer, yeni okla ikinci vuruş
          f->speed = 0.9f;
          f->shieldUp = true;
          break;
        case KN_ARCHER:
          f->speed = 1.05f;
          f->stopD = 5.3f + (float)R(130) / 100.0f;
          f->shots = (uint8_t)(2 + std::min<int>(2, st / 2) + (diff == KDF_NIGHTMARE));
          break;
        case KN_BAT:  // sürü: yukarıdan dalar, hepsi yukarı kesmeyle
          f->speed = 2.3f;
          f->d = 6.0f + 0.45f * k;
          f->x = (float)((int)R(200) - 100) / 100.0f * 0.9f;
          f->y = 2.5f;
          f->dir = KD_UP;
          f->ph = (float)R(628) / 100.0f;
          break;
      }
      // bölgeler ilerledikçe düşmanlar güçlenir: üçüncü bölgeden sonra gulyabani ve goblin de iki vuruş
      if (st >= 3 && (s.type == KN_SKEL || s.type == KN_GOBLIN) && R(100) < std::min<uint32_t>(60, 15 * (st - 2)))
        f->hp = 2;
      if ((s.flags & SP_ELITE) && s.type != KN_BAT) {
        f->elite = true;
        f->hp++;
        f->speed *= 1.12f;
        event(KE_ELITE, s.type);
      }
    }
  }
  int alive() const {
    int n = 0;
    for (auto& f : foe) n += f.used && !f.dying;
    return n;
  }

  // ---- Girdi ----
  void shield(bool on) {
    if (on && !shieldOn) {
      shieldAt = gt;
      event(KE_SHIELD_UP);
    }
    shieldOn = on;
  }
  uint32_t shieldMax() const { return fxFlame || fxHaste ? 900 : 1600; }
  bool shieldUp() const { return shieldOn && gt - shieldAt <= shieldMax(); }

  float cutD(const KlFoe& f) const { return f.type == KN_BAT ? KL_BAT_CUT_D : KL_CUT_D; }
  bool inRange(const KlFoe& f) const { return f.used && !f.dying && f.d <= cutD(f); }
  int8_t need(const KlFoe& f) const { return f.type == KN_ORC && f.shieldUp ? (int8_t)KD_DOWN : f.dir; }

  // Büyüler: hazır mı, ne kadar kaldı (1/10 sn; 255 yok)
  uint32_t ringCd() const { return fxHaste ? KL_RING_CD[shopLv[KSH_RING]] / 2 : KL_RING_CD[shopLv[KSH_RING]]; }
  uint32_t slamCd() const { return fxHaste ? KL_SLAM_CD[shopLv[KSH_SLAM]] / 2 : KL_SLAM_CD[shopLv[KSH_SLAM]]; }
  bool ringReady() const { return shopLv[KSH_RING] && (int32_t)(gt - ringReadyAt) >= 0; }
  bool slamReady() const { return shopLv[KSH_SLAM] && (int32_t)(gt - slamReadyAt) >= 0; }
  uint8_t cdTenths(uint8_t lv, uint32_t readyAt) const {
    if (!lv) return 255;
    int32_t l = (int32_t)(readyAt - gt);
    return l <= 0 ? 0 : (uint8_t)std::min<int32_t>(254, (l + 99) / 100);
  }

  void noteMiss(bool knSeq) {
    if (!missUndo || gt - fx.missAt > 900) {  // pencerenin ilk ıskası: önceki durum saklanır
      missStreak = streak, missMult = mult, missSeqI = knSeq ? kn.seqI : 0;
      missN = 0;
      missUndo = true;
    }
    missN++;
    misses++;
    fx.missAt = gt;
    breakStreak();
    if (knSeq) kn.seqI = 0;  // kombo baştan
    event(KE_MISS);
  }
  void undoMiss() {
    if (missUndo && gt - fx.missAt < 900) {
      misses -= std::min<uint32_t>(misses, missN);
      streak = missStreak, mult = missMult;
      if (kn.on && kn.mode == KM_SEQ) kn.seqI = missSeqI;
      fx.missAt = 0;
    }
    missUndo = false;
    missN = 0;
  }

  // back: hareket tanıma "kolu geri getirmek olabilir" dedi: bir şeye değmezse ıska sayılmaz.
  // Şövalye kombo beklerken sıradaki yön ona gider; değilse menzildeki düşmanlara bakılır.
  // quick: geri dönüş işaretliyse bile hızlıydı (bilerek). Şövalye komboyu yalnız bilerek yapılan kesme ilerletir.
  // cosq: hareket tanımanın 8 yöne benzerlikleri (×100). Ana yönle komşu çapraz 45°: istenen yön, tanınan yönün
  // komşusuysa ve kesme ona da yeterince benziyorsa (ve tanınan yönü isteyen biri yoksa) kabul edilir.
  // İki kez hızlıca aşağı (650 ms içinde): yer sarsıntısı (açıksa ve hazırsa).
  bool lenient(int8_t want, int8_t got, const int8_t* cosq) const {
    return cosq && want >= 0 && want < KL_NLIN && got < KL_NLIN && klAdjacent(want, got) && cosq[want] >= 72;
  }
  void swing(int8_t d, bool back = false, bool quick = true, const int8_t* cosq = nullptr) {
    if (phase != KP_PLAY || d < 0) return;
    bool slamNow = d == KD_DOWN && !back && lastDownAt && gt - lastDownAt < 650 && slamReady();
    if (d == KD_DOWN && !back) lastDownAt = gt ? gt : 1;
    swingHit(d, back, quick, cosq);
    if (slamNow) slam();
  }
  void swingHit(int8_t d, bool back, bool quick, const int8_t* cosq) {
    bool knSeq = kn.on && kn.mode == KM_SEQ;
    int8_t kd = knSeq ? kn.seq[kn.seqI] : (int8_t)-1;
    if (knSeq && (kd == d || lenient(kd, d, cosq)) && (!back || quick)) {
      knightStep(kd);
      return;
    }
    KlFoe *best = nullptr, *near = nullptr;
    bool any = knSeq && kd < KL_NLIN, exactWanted = false;  // şövalye daire beklerken düz kesme ıska değil
    for (auto& f : foe)
      if (inRange(f)) {
        any = true;
        int8_t nd = need(f);
        if (nd == d) {
          exactWanted = true;
          if (!best || f.d < best->d) best = &f;
        } else if (lenient(nd, d, cosq) && (!near || f.d < near->d))
          near = &f;
      }
    if (!best && !exactWanted) best = near;
    if (best) {
      int8_t hd = need(*best);
      bool killed = hit(*best, hd);
      swordPath(*best, killed);
      return;
    }
    if (any && !back) noteMiss(knSeq);
  }
  // Kılıç yolu ve kartlar: vuruştan sonra ek etkiler
  void swordPath(KlFoe& t, bool killed) {
    int cleave = (fxFlame ? 1 : 0) + (fxHoly ? 1 : 0) + std::min<int>(2, shopLv[KSH_FIRE]);
    for (int c = 0; c < cleave; c++) {  // alev: yanındaki düşmanlar da
      KlFoe* two = nullptr;
      float bd = 99;
      for (auto& f : foe)
        if (&f != &t && inRange(f)) {
          float dist = fabsf(f.x - t.x) + fabsf(f.d - t.d) * 0.5f;
          if (dist < bd) bd = dist, two = &f;
        }
      if (!two) break;
      hit(*two, need(*two));
    }
    if (shopLv[KSH_FIRE] >= 3 && killed)  // kor: öldürülenin yanındakiler tutuşur
      for (auto& f : foe)
        if (&f != &t && f.used && !f.dying && fabsf(f.x - t.x) < 0.95f && fabsf(f.d - t.d) < 1.2f) hit(f, need(f));
    if (shopLv[KSH_ICE]) {  // buz: yakındakiler donar
      uint32_t ms = 450 + 400 * shopLv[KSH_ICE];
      int n = 0;
      for (auto& f : foe)
        if (f.used && !f.dying && f.d < KL_CUT_D + 1.6f + 0.5f * shopLv[KSH_ICE]) f.stunUntil = gt + ms, n++;
      if (n) fx.freezeAt = gt ? gt : 1, event(KE_FREEZE, (uint8_t)n);
    }
    if (shopLv[KSH_BOLT] && R(100) < 10 + 15u * shopLv[KSH_BOLT]) {  // şimşek: rastgele bir düşmana sıçrar
      KlFoe* c = nullptr;
      int k = 0;
      for (auto& f : foe)
        if (&f != &t && f.used && !f.dying && f.type != KN_BOLT && f.d < 5.5f && R(++k) == 0) c = &f;
      if (c) {
        fx.chainAt = gt ? gt : 1;
        fx.chainX0 = t.x, fx.chainD0 = t.d, fx.chainX1 = c->x, fx.chainD1 = c->d;
        hit(*c, need(*c));
        event(KE_CHAIN);
      }
    }
  }
  // Daire: şövalye daire bekliyorsa kombo adımı; alev halkası hazırsa çevredeki herkesi yakar;
  // değilse girdap menzildeki bütün yarasaları biçer. Dairenin başı az önce ıska sayıldıysa geri alınır.
  void circle(int8_t d) {
    if (phase != KP_PLAY || (d != KD_CW && d != KD_CCW)) return;
    undoMiss();
    bool knSeq = kn.on && kn.mode == KM_SEQ;
    if (knSeq && kn.seq[kn.seqI] == d) {
      knightStep(d);
      return;
    }
    int n = 0;
    if (ringReady()) {
      float R0 = KL_RING_R[shopLv[KSH_RING]];
      bool anyNear = false;
      for (auto& f : foe) anyNear |= f.used && !f.dying && f.d <= R0;
      if (anyNear) {
        for (auto& f : foe)
          if (f.used && !f.dying && f.d <= R0) {
            hit(f, f.type == KN_BAT ? (int8_t)KD_UP : need(f));
            if (f.used && !f.dying && f.type == KN_ORC) hit(f, need(f));  // halka kalkanı da yakar
            n++;
          }
        ringReadyAt = gt + ringCd();
        ringWasReady = false;
        fx.ringAt = gt ? gt : 1;
        shake(3, 200);
        event(KE_RING, (uint8_t)n);
        return;
      }
    }
    for (auto& f : foe)
      if (inRange(f) && f.type == KN_BAT) hit(f, KD_UP), n++;
    fx.whirlAt = gt;
    event(KE_WHIRL, (uint8_t)n);
    if (!n && knSeq && kn.seq[kn.seqI] >= KL_NLIN) noteMiss(true);  // şövalye öbür yöne daire istiyordu
  }
  // Yer sarsıntısı: yakındakiler geri savrulur ve sersemler, ork kalkanları düşer, oklar yere iner, şövalyenin
  // kalkmış kılıcı iner. Az önceki iki aşağı kesmenin ıskası sayılmaz.
  void slam() {
    undoMiss();
    int n = 0;
    uint8_t lv = shopLv[KSH_SLAM];
    for (auto& f : foe) {
      if (!f.used || f.dying || f.d > 5.2f) continue;
      n++;
      if (f.type == KN_BOLT) {
        f.dying = true, f.dieAt = gt, f.dieDir = KD_DOWN;
        continue;
      }
      f.d = fminf(KL_SPAWN_D - 0.5f, f.d + 1.6f * (1 - f.d / 7.0f) + 0.3f * lv);
      f.stunUntil = gt + 800 + 300 * lv;
      if (f.type == KN_ORC && f.shieldUp) f.shieldUp = false, f.hitAt = gt;
      if (f.type == KN_ARCHER) f.fireAt = std::max(f.fireAt, gt + 1800);
      if (f.type == KN_BAT) f.y += 0.6f;
    }
    if (kn.on && kn.mode == KM_WINDUP) {
      knMode(KM_SEQ);
      kn.nextAtk = gt + 2200;
      n++;
    }
    slamReadyAt = gt + slamCd();
    slamWasReady = false;
    lastDownAt = 0;
    fx.slamAt = gt ? gt : 1;
    shake(7, 380);
    event(KE_SLAM, (uint8_t)n);
  }
  // Vuruş: düşer mi (true: öldü)
  bool hit(KlFoe& f, int8_t d) {
    fx.slashAt = gt;
    fx.slashDir = d;
    fx.slashD = f.d;
    fx.slashX = f.x;
    fx.slashY = f.type == KN_BAT || f.type == KN_BOLT ? f.y : 1.0f;
    f.hitAt = gt;
    if (f.type == KN_BOLT) {  // ok savuşturuldu
      f.dying = true, f.dieAt = gt, f.dieDir = d;
      parries++;
      addScore(KL_BASE[KN_BOLT]);
      addStreak();
      event(KE_PARRY);
      return true;
    }
    if (f.type == KN_ORC && f.shieldUp) {
      f.shieldUp = false;
      f.d = fminf(f.d + 0.35f, KL_CUT_D + 0.3f);  // sendeler, geri itilir
      addScore(5);
      addStreak();
      event(KE_SHIELD_BREAK);
      return false;
    }
    if (f.type == KN_GUARD && f.shieldUp) {  // muhafız: kalkan düşer, yeni okla ikinci vuruş
      f.shieldUp = false;
      f.d = fminf(f.d + 0.4f, KL_CUT_D + 0.3f);
      f.dir = otherDir(f.dir);
      addScore(5);
      addStreak();
      event(KE_SHIELD_BREAK);
      return false;
    }
    if (f.hp > 1) {  // zırhlı ya da seçkin: bir can gider, geri sendeler, ok değişir
      f.hp--;
      f.d = fminf(f.d + 0.35f, KL_CUT_D + 0.25f);
      if (f.type != KN_BAT) f.dir = otherDir(f.dir);
      addScore(5);
      addStreak();
      event(KE_ARMOR_HIT, f.type);
      return false;
    }
    f.dying = true;
    f.dieAt = gt;
    f.dieDir = d;
    kills++;
    addScore(KL_BASE[f.type] * (f.elite ? 2 : 1));
    addStreak();
    event(KE_KILL, f.type);
    uint32_t g = KL_GOLDV[f.type] + stage();
    if (f.elite) g = g * 3 + 2;
    if (diff == KDF_EASY) g += g / 4;
    addGold(g);
    if (f.elite && R(100) < 50) souls++, event(KE_SOULSTONE, 1);
    return true;
  }

  // ---- Şövalye ----
  // Şövalye kombosu: ilk gelişte 4 ana yön; ikinciden çaprazlar; üçüncüden bir daire de olabilir
  int8_t knDir() { return kn.appear >= 2 && R(100) < 30 ? (int8_t)(KD_UR + R(4)) : randDir(); }
  void newSeq() {
    bool circ = false;
    for (int i = 0; i < kn.seqN; i++) {
      if (kn.appear >= 3 && !circ && i && R(100) < 30) {
        kn.seq[i] = R(2) ? KD_CW : KD_CCW;
        circ = true;
        continue;
      }
      kn.seq[i] = knDir();
      if (i && kn.seq[i] == kn.seq[i - 1] && R(3)) kn.seq[i] = knDir();  // tekrar az olsun
    }
    kn.seqI = 0;
  }
  void knMode(uint8_t m) {
    kn.mode = m;
    kn.modeAt = gt;
  }
  void knightStep(int8_t d) {
    kn.seqI++;
    fx.slashAt = gt;
    fx.slashDir = d;
    fx.slashD = kn.d;
    fx.slashX = 0;
    fx.slashY = 1.2f;
    kn.hitAt = gt;
    addScore(10);
    addStreak();
    event(KE_BOSS_STEP, kn.seqI);
    if (kn.seqI >= kn.seqN) {
      kn.hp--;
      addScore(30 * kn.appear);
      if (!kn.hp) {
        knMode(KM_DOWN);
        addScore(200 * kn.appear);
        kills++;
        event(KE_BOSS_DOWN);
        addGold(30 + 15u * kn.appear);
        souls += 2;
        event(KE_SOULSTONE, 2);
        shake(8, 750);  // şövalye düşer: büyük sarsıntı
      } else {
        knMode(KM_STAGGER);
        event(KE_KILL, KN_KNIGHT);
        shake(3, 180);
        if (kn.region == KR_FOREST) spawn(KlSpawn{0, KN_BAT, 3, 0, 0});  // orman bekçisi yarasa çağırır
      }
    }
  }
  void hurt() {
    if (soul) {
      soul = false;
      blocks++;
      fx.blockAt = gt;
      fx.soulBlock = true;
      event(KE_BLOCK, 1);
      return;
    }
    if (hearts) hearts--;
    hurts++;
    fx.hurtAt = gt;
    streak = 0;
    mult = 1;
    event(KE_HURT, hearts);
  }
  void knightUpdate(float dt) {
    switch (kn.mode) {
      case KM_WALK: {
        if (gt < kn.modeAt) return;
        kn.d -= 0.9f * dt * (fxTime ? 0.6f : 1);
        // ağır adım: yürüyüş salınımı her yarım turda yere basar (çizicideki zıplamayla aynı evre)
        int16_t st = (int16_t)floorf((KL_SPAWN_D + 3 - kn.d) * 3.2f / 3.14159f);
        if (st != kn.lastStep) {
          bool first = kn.lastStep == INT16_MIN;
          kn.lastStep = st;
          if (!first) {
            bool cine = phase == KP_READY;
            shake(cine ? 5 : 2, cine ? 240 : 140);
            event(KE_STOMP, cine ? 1 : 0);
          }
        }
        if (kn.d <= 2.3f) {
          kn.d = 2.3f;
          newSeq();
          knMode(KM_SEQ);
          kn.nextAtk = gt + 3400 + R(1600);  // ilk saldırıdan önce kombo için zaman
        }
        break;
      }
      case KM_SEQ:
        if (gt >= kn.nextAtk) {
          knMode(KM_WINDUP);
          event(KE_BOSS_WARN);
        }
        break;
      case KM_WINDUP:
        if (gt - kn.modeAt >= (uint32_t)(kn.windup * (fxTime ? 1.4f : 1))) {
          kn.blocked = shieldUp() || soul;
          if (shieldUp()) {
            blocks++;
            fx.blockAt = gt;
            fx.soulBlock = false;
            addScore(20);
            event(KE_BLOCK, 0);
            shake(4, 220);
            event(KE_BOSS_HIT, 1);
          } else {
            hurt();
            shake(7, 340);
            event(KE_BOSS_HIT, 0);
          }
          knMode(KM_STRIKE);
        }
        break;
      case KM_STRIKE:
        if (gt - kn.modeAt >= 420) {
          knMode(KM_SEQ);
          kn.nextAtk = gt + (uint32_t)fmaxf(2200, 3600 + R(1600) - 150.0f * (kn.appear - 1));
        }
        break;
      case KM_STAGGER:
        if (gt - kn.modeAt >= 800) {
          newSeq();
          knMode(KM_SEQ);
          kn.nextAtk = gt + 2400 + R(1200);  // toparlanınca saldırabilir
        }
        break;
      case KM_DOWN:
        if (gt - kn.modeAt >= 1400) kn.on = false;
        break;
    }
  }

  // ---- Zaman ----
  void foeUpdate(KlFoe& f, float dt, float sm) {
    bool stun = (int32_t)(f.stunUntil - gt) > 0;
    float v = stun ? 0 : f.speed * sm;
    if ((f.type == KN_ORC || f.type == KN_GUARD) && gt - f.hitAt < 450 && f.hitAt) v = 0;  // kalkanı düşünce sendeler
    if (f.type == KN_ARCHER) {
      if (f.mode == 0 && f.d <= f.stopD) f.mode = 1, f.fireAt = gt + 700;
      if (f.mode == 1) {
        v = 0;
        if (stun) f.fireAt += (uint32_t)(dt * 1000);
        else if ((int32_t)(gt - f.fireAt) >= 0) {
          KlFoe* b = newFoe(KN_BOLT);
          if (b) {
            b->x = f.x, b->lane = f.lane, b->d = f.d - 0.3f, b->y = 1.35f, b->speed = 2.5f;
            b->dir = foeDir();
            event(KE_SHOOT);
          }
          if (f.shots) f.shots--;
          f.fireAt = gt + (uint32_t)(2500 / fmaxf(0.7f, sm));
          if (!f.shots) f.mode = 2, f.speed = 1.2f;
        }
      }
    }
    float d0 = f.d;
    f.d -= v * dt;
    if (d0 > cutD(f) && f.d <= cutD(f)) event(KE_INRANGE, f.type);  // menzile girdi
    if (f.type == KN_GOBLIN && !stun) {  // zikzak; menzile girerken ok yönü değişir
      f.ph += 5.5f * dt * sm;
      f.x = f.lane * 0.85f + 0.55f * sinf(f.ph);
      if (!f.flipped && f.d < 3.0f) {
        f.flipped = true;
        f.flipAt = gt;
        f.dir = otherDir(f.dir);
        event(KE_GOBLIN_FLIP);
      }
    } else if (f.type == KN_BAT) {
      f.ph += 9.0f * dt;
      f.y = 1.25f + fmaxf(0, (f.d - KL_REACH) / (6.0f - KL_REACH)) * 1.3f;
      f.x += sinf(f.ph) * 0.6f * dt;
    } else if (f.type == KN_BOLT) {
      f.x *= 1 - fminf(1, dt * 0.35f);  // ok oyuncuya doğru
      f.y += (1.05f - f.y) * fminf(1, dt * 0.8f);
    }
  }
  void update(uint32_t dms) {
    if (phase != KP_PLAY && phase != KP_READY) return;
    if (dms > 60) dms = 60;  // uzun bir takılma: oyun ışınlanmasın
    gt += dms;
    float dt = dms / 1000.0f, sm = speedMul * (fxTime ? 0.6f : 1.0f);
    if (phase == KP_READY) {
      if (cinematic()) knightUpdate(dt);  // giriş sinematiği: şövalye karanlıktan yürür
      if (gt >= readyUntil) phase = KP_PLAY;
      return;
    }
    if (alive()) quietSince = gt;
    spawnTick();
    for (auto& f : foe) {
      if (!f.used) continue;
      if (f.dying) {
        if (gt - f.dieAt > 520) f.used = false;
        continue;
      }
      foeUpdate(f, dt, sm);
      if (f.d <= KL_REACH) {  // vardı: vurur
        f.used = false;
        if (f.type == KN_BAT) {  // sürünün kalanı tek hasar
          for (auto& g : foe)
            if (g.used && g.type == KN_BAT && !g.dying) g.used = false;
        }
        if (f.type == KN_BOLT && shieldUp()) {  // ok kalkana saplandı
          blocks++;
          fx.blockAt = gt;
          fx.soulBlock = false;
          event(KE_BLOCK, 0);
          continue;
        }
        hurt();
        if (!hearts) break;
      }
    }
    if (kn.on) knightUpdate(dt);
    // büyü hazır oldu: telefona haber
    bool rr = ringReady(), sr = slamReady();
    if (rr && !ringWasReady) event(KE_SPELL_READY, 0);
    if (sr && !slamWasReady) event(KE_SPELL_READY, 1);
    ringWasReady = rr, slamWasReady = sr;
    if (!hearts) {
      gameOver();
      return;
    }
    if (spI >= spN && !alive() && !kn.on) {
      bool anyDying = false;
      for (auto& f : foe) anyDying |= f.used;
      if (!anyDying) waveDone();
    }
  }
  void gameOver() {
    phase = KP_OVER;
    newBest = score > best;
    if (newBest) best = score;
    event(KE_OVER, newBest);
  }

  // ---- Güçlendirme sandıkları ----
  bool cardOk(uint8_t c) const {
    for (uint8_t o : lastOffer)
      if (o == c) return false;  // aynı kart üst üste gelmez
    if (c == KK_POTION && hearts >= maxHearts) return false;
    if (c == KK_SOUL && soul) return false;
    if (c == KK_HEART && maxHearts >= KL_MAXHEART) return false;
    return true;
  }
  // Nadirlik: sıradan %55, nadir %28, destansı %13, efsanevi %4; bölgeler ilerledikçe nadirler artar
  uint8_t rollRarity() {
    uint32_t st = std::min<uint32_t>(stage(), 6);
    uint32_t w[4] = {55 - 5 * st, 28 + 1 * st, 13 + 2 * st, 4 + 2 * st};
    uint32_t r = R(w[0] + w[1] + w[2] + w[3]);
    for (uint8_t k = 0; k < 4; k++) {
      if (r < w[k]) return k;
      r -= w[k];
    }
    return 0;
  }
  void waveDone() {
    shieldOn = false;
    if (bossWave(wave)) {  // şövalyeden sonra demirci
      offerId++;
      phase = KP_SHOP;
      event(KE_SHOP);
      return;
    }
    uint8_t got[3];
    for (int i = 0; i < 3; i++) {
      uint8_t want = rollRarity(), pool[KK_N], n = 0, any[KK_N], an = 0;
      for (uint8_t c = 0; c < KK_N; c++) {
        bool taken = false;
        for (int j = 0; j < i; j++) taken |= got[j] == c;
        if (taken || !cardOk(c)) continue;
        any[an++] = c;
        if (KL_CARD_RAR[c] == want) pool[n++] = c;
      }
      if (!an) {  // her şey elendi (olmamalı): öncekilerden de seç
        for (uint8_t c = 0; c < KK_N && an < KK_N; c++) {
          bool taken = false;
          for (int j = 0; j < i; j++) taken |= got[j] == c;
          if (!taken) any[an++] = c;
        }
      }
      got[i] = n ? pool[R(n)] : any[R(an)];
    }
    // telefonda üstte en nadir: sırala
    for (int i = 0; i < 3; i++)
      for (int j = i + 1; j < 3; j++)
        if (KL_CARD_RAR[got[j]] > KL_CARD_RAR[got[i]]) std::swap(got[i], got[j]);
    memcpy(offer, got, 3);
    memcpy(lastOffer, got, 3);
    offerId++;
    picked = -1;
    phase = KP_CARDS;
    event(KE_CARDS);
  }
  bool pick(uint8_t id, uint8_t idx) {
    if (phase != KP_CARDS || id != offerId || idx > 2) return false;
    uint8_t c = offer[idx];
    picked = (int8_t)idx;
    fxFlame = fxPotion = fxTime = fxBlood = fxHaste = fxHoly = fxShadow = false;
    switch (c) {
      case KK_FLAME: fxFlame = true; break;
      case KK_POTION:
        if (hearts < maxHearts) hearts++;
        fxPotion = true;
        break;
      case KK_TIME: fxTime = true; break;
      case KK_SOUL:
        soul = true;
        extraFoes = 1;
        break;
      case KK_BLOOD:
        fxBlood = true;
        if (mult > 3) mult = 3;
        break;
      case KK_PURSE: addGold(20 + 10u * stage()); break;
      case KK_STONE:
        souls++;
        event(KE_SOULSTONE, 1);
        break;
      case KK_HEART:
        if (maxHearts < KL_MAXHEART) maxHearts++;
        hearts = maxHearts;
        break;
      case KK_HASTE:
        fxHaste = true;
        ringReadyAt = slamReadyAt = gt;  // büyüler hemen hazır
        break;
      case KK_HOLY: fxHoly = true; break;
      case KK_SHADOW:
        fxShadow = true;
        if (mult > 3) mult = 3;
        break;
    }
    event(KE_PICK, c);
    nextWave();
    return true;
  }

  // ---- Demirci ----
  bool pathLocked(uint8_t item) const {  // alev, buz, şimşek: biri seçilince ötekiler kapanır
    if (item < KSH_FIRE || item > KSH_BOLT) return false;
    for (uint8_t k = KSH_FIRE; k <= KSH_BOLT; k++)
      if (k != item && shopLv[k]) return true;
    return false;
  }
  uint8_t shopMax(uint8_t item) const { return item == KSH_POTION ? 255 : 3; }
  bool canBuy(uint8_t item) const {
    if (phase != KP_SHOP || item >= KSH_N || pathLocked(item)) return false;
    uint8_t lv = shopLv[item];
    if (item == KSH_POTION) return hearts < maxHearts && gold >= KL_SHOP_GOLD[item][0];
    if (lv >= shopMax(item)) return false;
    if (item == KSH_ARMOR && maxHearts >= KL_MAXHEART) return false;
    return gold >= KL_SHOP_GOLD[item][lv] && souls >= KL_SHOP_SOUL[item][lv];
  }
  bool buy(uint8_t id, uint8_t seq, uint8_t item) {
    if (phase != KP_SHOP || id != offerId || seq == lastBuySeq) return false;
    lastBuySeq = seq;
    if (!canBuy(item)) return false;
    uint8_t lv = shopLv[item];
    if (item == KSH_POTION) {
      gold -= KL_SHOP_GOLD[item][0];
      hearts++;
      if (shopLv[item] < 250) shopLv[item]++;
    } else {
      gold -= KL_SHOP_GOLD[item][lv];
      souls -= KL_SHOP_SOUL[item][lv];
      shopLv[item]++;
      if (item == KSH_ARMOR) maxHearts++, hearts++;
    }
    event(KE_BUY, item);
    return true;
  }
  bool shopDone(uint8_t id) {
    if (phase != KP_SHOP || id != offerId) return false;
    fxFlame = fxPotion = fxTime = fxBlood = fxHaste = fxHoly = fxShadow = false;
    nextWave();
    return true;
  }

  uint16_t flags() const {
    return (shieldUp() ? KF_SHIELD : 0) | (soul ? KF_SOUL : 0) | (fxFlame ? KF_FLAME : 0) | (fxTime ? KF_TIME : 0) |
           (fxBlood ? KF_BLOOD : 0) | (fxPotion ? KF_POTION : 0) | (kn.on ? KF_BOSS : 0) | (fxHaste ? KF_HASTE : 0) |
           (fxHoly ? KF_HOLY : 0) | (fxShadow ? KF_SHADOW : 0);
  }
};
