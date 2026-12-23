#pragma once
// Kahramanın gelişimi: deneyim (XP), seviye, açılan rüzgârlar (kıyafet ve hareket), ruh hali.
// XP: YKS kronometresi (dakika başına 1), Oda Nöbetçisi (nöbetteki her saat 5), Gölge Kılıcı (oyun sonu),
// top paslaşması (günde en çok 10), dokunmak (günde ilk 5). Seviye L için gereken toplam: 25·L·(L−1).
// Kayıt eskiden kedininkiydi (NVS "kedi"): XP, yaş ve sevilme sayısı kahramana geçti.
struct HeroLife {
  uint32_t xp = 0, born = 0, lastXp = 0, lastPet = 0;  // Unix saati (bilinmiyorsa 0)
  uint16_t pets = 0, petsToday = 0, rally = 0, rallyDay = 0;  // rally: en uzun paslaşma; rallyDay: bugün top XP'si
  int16_t petDay = -1;
  bool met = false;  // tanışıldı (ilk açılışta kendini tanıtır)
  String name, why;   // ad: yalnızca kullanıcı verirse; boşsa hiçbir yerde ad yazmaz
};
static HeroLife hl;
static bool hlLoaded = false;
static int hlLevelUp = 0;  // gösterilecek yeni seviye (ana ekran kutlar)

static uint32_t heroNeed(int lvl) { return 25UL * lvl * (lvl - 1); }
static int heroLevel(uint32_t xp) {
  int l = 1;
  while (l < 99 && xp >= heroNeed(l + 1)) l++;
  return l;
}
static void heroLifeLoad() {  // Lock tutularak çağrılır
  if (hlLoaded) return;
  hlLoaded = true;
  prefs.begin("kedi", true);
  hl.xp = prefs.getUInt("xp", 0);
  hl.born = prefs.getUInt("born", 0);
  hl.lastXp = prefs.getUInt("lastxp", 0);
  hl.pets = prefs.getUShort("pets", 0);
  hl.rally = prefs.getUShort("pas", 0);
  hl.name = prefs.getString("kad", "");
  if (hl.name == "Poyraz") hl.name = "";  // fw-v189 ve fw-v191'in kendiliğinden koyduğu ad
  hl.met = prefs.getBool("tanis", false);
  prefs.end();
}
static void heroLifeSave() {
  prefs.begin("kedi", false);
  prefs.putUInt("xp", hl.xp);
  prefs.putUInt("born", hl.born);
  prefs.putUInt("lastxp", hl.lastXp);
  prefs.putUShort("pets", hl.pets);
  prefs.putUShort("pas", hl.rally);
  prefs.putString("kad", hl.name);
  prefs.putBool("tanis", hl.met);
  prefs.end();
}
static int hLvlCache = 1;
static int hLvl() { return hLvlCache; }
static void heroLvlRefresh() {
  Lock l;
  heroLifeLoad();
  hLvlCache = heroLevel(hl.xp);
}
static int heroWindFor(int lvl) {  // o seviyeye kadar açılmış kıyafet sayısı
  int n = 0;
  for (int i = 0; i < HWIND_N; i++)
    if (HWINDS[i].lvl <= lvl) n = i + 1;
  return n;
}

static void heroAddXp(int xp, const char* why) {  // her görevden çağrılabilir
  if (xp <= 0) return;
  Lock l;
  heroLifeLoad();
  uint32_t now = timeOk() ? (uint32_t)time(nullptr) : 0;
  if (!hl.born && now) hl.born = now;
  int before = heroLevel(hl.xp);
  hl.xp += xp;
  if (now) hl.lastXp = now;
  hl.why = why;
  heroLifeSave();
  int after = heroLevel(hl.xp);
  if (after > before) {
    hlLevelUp = after;
    String extra;
    for (int i = 0; i < HWIND_N; i++)
      if (HWINDS[i].lvl > before && HWINDS[i].lvl <= after) extra = String(". Yeni kıyafet ve hareket: ") + HWINDS[i].move;
    notify(I_HEART, (hl.name.length() ? hl.name : String("Kahramanın")) + " " + String(after) + ". seviyeye çıktı (" + why + ")" + extra);
  }
}

// Ruh hali: uyku, son dokunuş, son çalışma
static const char* heroMood() {
  if (hDay == HD_NIGHT) return "Uykulu";
  uint32_t now = timeOk() ? (uint32_t)time(nullptr) : 0;
  if (hl.lastPet && now - hl.lastPet < 600) return "Mutlu";
  if (!now || !hl.lastXp) return "Meraklı";
  uint32_t h = (now - hl.lastXp) / 3600;
  if (h < 6) return "Keyifli";
  if (h < 48) return "Sakin";
  return "Seni özledi";
}

static void heroPetXp() {  // dokunmak: günde ilk 5 dokunuş 1'er XP
  struct tm t;
  bool tk = localNow(t);
  {
    Lock l;
    heroLifeLoad();
    if (tk && t.tm_yday != hl.petDay) hl.petDay = t.tm_yday, hl.petsToday = 0, hl.rallyDay = 0;
    if (hl.pets < 65535) hl.pets++;
    hl.lastPet = tk ? (uint32_t)time(nullptr) : 0;
  }
  if (hl.petsToday < 5) {
    hl.petsToday++;
    heroAddXp(1, "sevgi");
  }
}

// Nöbetçi açıkken: her saat 5 XP (kabuk döngüsünden)
static void heroSentryTick(bool sentryArmed) {
  static uint32_t armedMs = 0, last = 0;
  uint32_t ms = millis();
  if (sentryArmed && last) armedMs += ms - last;
  last = ms;
  if (armedMs >= 3600000UL) {
    armedMs -= 3600000UL;
    heroAddXp(5, "Oda Nöbetçisi");
  }
}
