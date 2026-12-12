#pragma once
// Gölge Kılıcı · oyun kuralları (çizimden bağımsız; bilgisayarda botla sınanır).
// Dünya: göz yüksekliği 1, zemin 0. Düşman uzaklığı d (metre gibi): 9'dan gelir, KL_REACH'e varınca vurur.
// Kesme menzili KL_CUT_D. Oyun saati gt yalnız oyun sürerken ilerler (duraklama ve kart seçimi donar).
// Zorluk yavaş yavaş artar: ilk dalgalar yalnız gulyabani (KN_SKEL; eskiden iskeletti); goblin, ork ve yarasa ilk kez gelirken alan sakinleşir
// (önce boşalır, o düşman bitene dek başkası gelmez). Çapraz oklar 7. dalgadan, daireler şövalyenin üçüncü
// gelişinden sonra katılır.
#include <math.h>
#include <string.h>
#include "kl_proto.h"

enum KlFoeType : uint8_t { KN_SKEL, KN_GOBLIN, KN_ORC, KN_BAT, KN_KNIGHT, KN_N };
static const float KL_REACH = 1.25f, KL_CUT_D = 2.6f, KL_BAT_CUT_D = 2.9f, KL_SPAWN_D = 9.0f;
static const int KL_MAXFOE = 18, KL_MAXEV = 24, KL_MAXSPAWN = 40;
static const uint16_t KL_BASE[KN_N] = {10, 15, 20, 5, 0};

struct KlFoe {
  bool used;
  uint8_t type;
  int8_t dir;       // istenen kesme yönü
  bool shieldUp;    // ork: kalkan duruyor (önce aşağı)
  bool flipped;     // goblin: ok yönü değişti
  bool dying;
  float d, x, y;    // uzaklık, yanal konum, yükseklik (yarasa)
  float lane, speed, ph;
  uint32_t hitAt, dieAt, flipAt, born;
  int8_t dieDir;    // ölümdeki kesme yönü (parçalar o yöne)
  uint8_t id;       // çizim için kalıcı numara
};

enum KlKnMode : uint8_t { KM_WALK, KM_SEQ, KM_WINDUP, KM_STRIKE, KM_STAGGER, KM_DOWN };
struct KlKnight {
  bool on;
  uint8_t mode, hp, hpMax, appear;
  float d;
  int8_t seq[10];
  uint8_t seqN, seqI;
  uint32_t modeAt, nextAtk, windup, hitAt;
  bool blocked;  // son saldırı engellendi
  int16_t lastStep;  // son ağır adımın sırası (sarsıntı ve titreşim)
};
static const uint32_t KL_CINE_MS = 3400;  // şövalye dalgasının giriş sinematiği

enum : uint8_t { SP_CALM = 1, SP_SOLO = 2 };  // alan boşalınca gelir; o bitene dek başkası gelmez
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
  uint32_t hurtAt, blockAt, comboAt, missAt, whirlAt;
  uint8_t comboVal;
  bool soulBlock;
  uint32_t shakeAt;  // ekran sarsıntısı (çizici okur)
  uint16_t shakeMs;
  uint8_t shakeAmp;
};

struct KlGame {
  uint8_t phase = KP_MENU;
  uint8_t hearts = 3;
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
  // ıskayı geri alma: dairenin başı bir düz kesme sayılıp ıska olduysa daire bitince geri alınır
  uint16_t missStreak = 0;
  uint8_t missMult = 1, missSeqI = 0;
  bool missUndo = false;
  float speedMul = 1;
  uint32_t readyUntil = 0;
  // Güçlendirmeler
  uint8_t offer[3] = {0, 1, 2}, offerId = 0;
  int8_t picked = -1;
  bool fxFlame = false, fxPotion = false, fxTime = false, fxBlood = false;  // bu dalga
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
  uint32_t kills = 0, misses = 0, hurts = 0, blocks = 0;
  uint8_t bestMult = 1;
  bool newBest = false;
  uint32_t (*rand)(uint32_t) = nullptr;

  uint32_t R(uint32_t n) { return rand ? rand(n) : 0; }

  void event(uint8_t code, uint8_t val = 0) {
    KlEv e{++evSeq, code, val, nowMs ? nowMs() : 0};
    if (evN == KL_MAXEV) memmove(ev, ev + 1, sizeof(KlEv) * (--evN));
    ev[evN++] = e;
  }

  // ---- Kombo ----
  uint8_t multFor(uint16_t s) const {
    uint8_t m = s >= 18 ? 5 : s >= 10 ? 3 : s >= 4 ? 2 : 1;
    if (fxBlood && m > 3) m = 3;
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
    score += s;
    waveScore += s;
  }

  // ---- Oyun akışı ----
  void start() {
    hearts = 3;
    score = waveScore = 0;
    wave = 0;
    streak = 0;
    mult = 1;
    gt = 0;
    memset(foe, 0, sizeof foe);
    kn = KlKnight{};
    soul = false;
    extraFoes = 0;
    fxFlame = fxPotion = fxTime = fxBlood = false;
    kills = misses = hurts = blocks = 0;
    bestMult = 1;
    newBest = false;
    evN = 0;
    fx = KlFx{};
    shieldOn = false;
    nextWave();
  }
  bool bossWave(uint16_t w) const { return w % 5 == 0; }
  void clearField() {  // sahneyi boşalt (menü arkası)
    memset(foe, 0, sizeof foe);
    kn = KlKnight{};
    fx = KlFx{};
    spN = spI = 0;
  }
  void nextWave() {
    wave++;
    waveScore = 0;
    speedMul = fminf(0.72f + 0.03f * (wave - 1), 1.45f);  // ilk dalgalar sakin, sonra yavaş yavaş hızlanır
    planWave();
    phase = KP_READY;
    // Şövalye dalgası: kısa giriş sinematiği (şeritler, ağır adımlar, sarsıntı); şövalye karanlıktan yürür
    readyUntil = gt + (bossWave(wave) ? KL_CINE_MS : 1800);
    if (bossWave(wave)) kn.modeAt = gt, kn.d = KL_SPAWN_D + 1.0f, kn.lastStep = INT16_MIN;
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
  uint32_t diagPct() const { return wave >= 7 ? (uint32_t)fminf(8 + 3 * (wave - 7), 35) : 0; }
  void planWave() {
    spN = spI = 0;
    spLast = gt + 1800;
    soloWait = false;
    if (bossWave(wave)) {
      kn = KlKnight{};
      kn.on = true;
      kn.appear = (uint8_t)(wave / 5);
      kn.hp = kn.hpMax = (uint8_t)fminf(2 + kn.appear / 2, 6);  // 2, 3, 3, 4, 4, ...
      kn.seqN = (uint8_t)fminf(3 + kn.appear / 2, 8);          // 3, 4, 4, 5, 5, ...
      kn.windup = (uint32_t)fmaxf(620, 1150 - 90.0f * (kn.appear - 1));
      kn.d = KL_SPAWN_D;
      kn.mode = KM_WALK;
      kn.modeAt = spLast;
      for (int i = 0; i < extraFoes; i++) addSpawn(i ? 2500 : 4000, KN_SKEL, (int8_t)((int)R(3) - 1));
      extraFoes = 0;
      return;
    }
    int n = 3 + (2 * wave) / 3 + wave / 5 + extraFoes;
    if (n > 22) n = 22;
    extraFoes = 0;
    uint32_t gap = (uint32_t)fmaxf(700, 2000 - 60.0f * (wave - 1));
    bool bats = false, gob = false;
    int8_t lastLane = 0;
    for (int i = 0; i < n && spN < KL_MAXSPAWN - 3;) {
      // Türler: 1-2 yalnız gulyabani; 3 goblin; 4 gulyabani ikilisi; 6 ork; 8 yarasa sürüsü
      uint32_t wS = 100, wG = wave >= 3 ? 14 + 4 * wave : 0, wO = wave >= 6 ? 10 + 3 * wave : 0;
      uint32_t wB = (wave >= 8 && !bats) ? 28 : 0, wC = wave >= 4 ? 10 + 2 * wave : 0;
      uint32_t r = R(wS + wG + wO + wB + wC);
      if (wave == 3 && !gob && i == n / 2) r = wS;  // 3. dalgada bir goblin kesin (tanışma)
      int8_t lane = (int8_t)((int)R(3) - 1);
      if (lane == lastLane && R(2)) lane = (int8_t)((int)R(3) - 1);  // aynı şeritte üst üste az
      lastLane = lane;
      uint32_t dly = i ? gap - R(gap / 4) : 400;
      if (r < wS) {
        addSpawn(dly, KN_SKEL, lane), i++;
      } else if ((r -= wS) < wG) {  // goblin: 8. dalgaya dek hep tek başına, sonra azalarak (15'te hiç)
        addSpawn(dly, KN_GOBLIN, lane, 1, calm(8, 15) ? SP_CALM | SP_SOLO : 0), i++;
        gob = true;
      } else if ((r -= wG) < wO) {  // ork: 8'e dek tek başına, 13'te hiç
        addSpawn(dly, KN_ORC, lane, 1, calm(8, 13) ? SP_CALM | SP_SOLO : 0), i++;
      } else if ((r -= wO) < wB) {  // yarasa sürüsü: 10'a dek alan boşken, 15'te hiç
        uint8_t c = (uint8_t)fminf(3 + (wave - 8) / 3, 6);
        addSpawn(dly, KN_BAT, 0, c, calm(10, 15) ? SP_CALM | SP_SOLO : 0);
        bats = true;
        i += 2;
      } else {  // kalabalık: 2 (9. dalgadan sonra 2-3) gulyabani ayrı şeritlerde
        int c = wave >= 9 ? 2 + (int)R(2) : 2;
        for (int k = 0; k < c && i < n; k++, i++) addSpawn(k ? 260 : dly, KN_SKEL, (int8_t)(k - 1));
      }
    }
    if (wave == 3 && !gob) addSpawn(gap, KN_GOBLIN, 0, 1, SP_CALM | SP_SOLO);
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
        f.id = nextId++;
        if (!nextId) nextId = 1;
        f.born = gt;
        return &f;
      }
    return nullptr;
  }
  int8_t randDir() { return (int8_t)R(4); }
  int8_t foeDir() { return R(100) < diagPct() ? (int8_t)(KD_UR + R(4)) : randDir(); }
  void spawn(const KlSpawn& s) {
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
        case KN_BAT:  // sürü: yukarıdan dalar, hepsi yukarı kesmeyle
          f->speed = 2.3f;
          f->d = 6.0f + 0.45f * k;
          f->x = (float)((int)R(200) - 100) / 100.0f * 0.9f;
          f->y = 2.5f;
          f->dir = KD_UP;
          f->ph = (float)R(628) / 100.0f;
          break;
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
  uint32_t shieldMax() const { return fxFlame ? 900 : 1600; }
  bool shieldUp() const { return shieldOn && gt - shieldAt <= shieldMax(); }

  float cutD(const KlFoe& f) const { return f.type == KN_BAT ? KL_BAT_CUT_D : KL_CUT_D; }
  bool inRange(const KlFoe& f) const { return f.used && !f.dying && f.d <= cutD(f); }
  int8_t need(const KlFoe& f) const { return f.type == KN_ORC && f.shieldUp ? (int8_t)KD_DOWN : f.dir; }

  // back: hareket tanıma "kolu geri getirmek olabilir" dedi: bir şeye değmezse ıska sayılmaz.
  // Şövalye kombo beklerken sıradaki yön ona gider; değilse menzildeki düşmanlara bakılır.
  // quick: geri dönüş işaretliyse bile hızlıydı (bilerek). Şövalye komboyu yalnız bilerek yapılan kesme ilerletir.
  // cosq: hareket tanımanın 8 yöne benzerlikleri (×100). Ana yönle komşu çapraz 45°: istenen yön, tanınan yönün
  // komşusuysa ve kesme ona da yeterince benziyorsa (ve tanınan yönü isteyen biri yoksa) kabul edilir.
  bool lenient(int8_t want, int8_t got, const int8_t* cosq) const {
    return cosq && want >= 0 && want < KL_NLIN && got < KL_NLIN && klAdjacent(want, got) && cosq[want] >= 72;
  }
  void swing(int8_t d, bool back = false, bool quick = true, const int8_t* cosq = nullptr) {
    if (phase != KP_PLAY || d < 0) return;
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
      hit(*best, hd);
      if (fxFlame) {  // alevli kılıç: yanındaki bir düşman daha
        KlFoe* two = nullptr;
        float bd = 99;
        for (auto& f : foe)
          if (&f != best && inRange(f)) {
            float dist = fabsf(f.x - best->x) + fabsf(f.d - best->d) * 0.5f;
            if (dist < bd) bd = dist, two = &f;
          }
        if (two) hit(*two, need(*two));
      }
      return;
    }
    if (any && !back) {
      missStreak = streak, missMult = mult, missSeqI = knSeq ? kn.seqI : 0;
      missUndo = true;
      misses++;
      fx.missAt = gt;
      breakStreak();
      if (knSeq) kn.seqI = 0;  // kombo baştan
      event(KE_MISS);
    }
  }
  // Daire (girdap): şövalye daire bekliyorsa kombo adımı; menzildeki bütün yarasaları biçer.
  // Dairenin başı düz kesme sanılıp ıska olduysa (az önce) o ıska geri alınır.
  void circle(int8_t d) {
    if (phase != KP_PLAY || (d != KD_CW && d != KD_CCW)) return;
    if (missUndo && gt - fx.missAt < 800) {
      misses--;
      streak = missStreak, mult = missMult;
      if (kn.on && kn.mode == KM_SEQ) kn.seqI = missSeqI;
      fx.missAt = 0;
    }
    missUndo = false;
    bool knSeq = kn.on && kn.mode == KM_SEQ;
    if (knSeq && kn.seq[kn.seqI] == d) {
      knightStep(d);
      return;
    }
    int n = 0;
    for (auto& f : foe)
      if (inRange(f) && f.type == KN_BAT) hit(f, KD_UP), n++;
    fx.whirlAt = gt;
    event(KE_WHIRL, (uint8_t)n);
    if (!n && knSeq && kn.seq[kn.seqI] >= KL_NLIN) {  // şövalye öbür yöne daire istiyordu
      misses++;
      fx.missAt = gt;
      breakStreak();
      kn.seqI = 0;
      event(KE_MISS);
    }
  }
  void hit(KlFoe& f, int8_t d) {
    fx.slashAt = gt;
    fx.slashDir = d;
    fx.slashD = f.d;
    fx.slashX = f.x;
    fx.slashY = f.type == KN_BAT ? f.y : 1.0f;
    f.hitAt = gt;
    if (f.type == KN_ORC && f.shieldUp) {
      f.shieldUp = false;
      f.d = fminf(f.d + 0.35f, KL_CUT_D + 0.3f);  // sendeler, geri itilir
      addScore(5);
      addStreak();
      event(KE_SHIELD_BREAK);
      return;
    }
    f.dying = true;
    f.dieAt = gt;
    f.dieDir = d;
    kills++;
    addScore(KL_BASE[f.type]);
    addStreak();
    event(KE_KILL, f.type);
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
        shake(8, 750);  // şövalye düşer: büyük sarsıntı
      } else {
        knMode(KM_STAGGER);
        event(KE_KILL, KN_KNIGHT);
        shake(3, 180);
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
      float v = f.speed * sm;
      if (f.type == KN_ORC && gt - f.hitAt < 450) v = 0;  // kalkanı düşünce sendeler
      float d0 = f.d;
      f.d -= v * dt;
      if (d0 > cutD(f) && f.d <= cutD(f)) event(KE_INRANGE, f.type);  // kesme çizgisini geçti
      if (f.type == KN_GOBLIN) {  // zikzak; menzile girerken ok yönü değişir
        f.ph += 5.5f * dt * sm;
        f.x = f.lane * 0.85f + 0.55f * sinf(f.ph);
        if (!f.flipped && f.d < 3.0f) {
          f.flipped = true;
          f.flipAt = gt;
          int8_t o = f.dir;
          while (f.dir == o) f.dir = foeDir();
          event(KE_GOBLIN_FLIP);
        }
      } else if (f.type == KN_BAT) {
        f.ph += 9.0f * dt;
        f.y = 1.25f + fmaxf(0, (f.d - KL_REACH) / (6.0f - KL_REACH)) * 1.3f;
        f.x += sinf(f.ph) * 0.6f * dt;
      }
      if (f.d <= KL_REACH) {  // vardı: vurur
        f.used = false;
        if (f.type == KN_BAT) {  // sürünün kalanı tek hasar
          for (auto& g : foe)
            if (g.used && g.type == KN_BAT && !g.dying) g.used = false;
        }
        hurt();
        if (!hearts) break;
      }
    }
    if (kn.on) knightUpdate(dt);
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

  // ---- Güçlendirme kartları ----
  void waveDone() {
    uint8_t pool[KK_N], n = 0;
    for (uint8_t c = 0; c < KK_N; c++) {
      if (c == KK_POTION && hearts >= 3) continue;
      if (c == KK_SOUL && soul) continue;
      pool[n++] = c;
    }
    for (int i = 0; i < 3; i++) {
      int k = i + (int)R(n - i);
      uint8_t tmp = pool[i];
      pool[i] = pool[k];
      pool[k] = tmp;
      offer[i] = pool[i];
    }
    offerId++;
    picked = -1;
    phase = KP_CARDS;
    shieldOn = false;
    event(KE_CARDS);
  }
  bool pick(uint8_t id, uint8_t idx) {
    if (phase != KP_CARDS || id != offerId || idx > 2) return false;
    uint8_t c = offer[idx];
    picked = (int8_t)idx;
    fxFlame = fxPotion = fxTime = fxBlood = false;
    switch (c) {
      case KK_FLAME: fxFlame = true; break;
      case KK_POTION:
        if (hearts < 3) hearts++;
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
    }
    event(KE_PICK, c);
    nextWave();
    return true;
  }
  uint8_t flags() const {
    return (shieldUp() ? KF_SHIELD : 0) | (soul ? KF_SOUL : 0) | (fxFlame ? KF_FLAME : 0) | (fxTime ? KF_TIME : 0) |
           (fxBlood ? KF_BLOOD : 0) | (fxPotion ? KF_POTION : 0) | (kn.on ? KF_BOSS : 0);
  }
};
