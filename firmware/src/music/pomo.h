#pragma once
// Pomodoro müziği (player.h'ten sonra). Çalışma sayacı çalışırken bir kaynak, molada başkası çalar; geçişte ses
// yavaşça kısılır, yenisi yavaşça açılır. Her bölüm kendi yerini hatırlar: moladan dönünce odak şarkısı kaldığı
// yerden sürer. Müziği elle durdurduysan geçişte kendiliğinden başlamaz.
enum PmKind : uint8_t { PM_KEEP, PM_QUIET, PM_ALL, PM_FAV, PM_ODAK, PM_MOLA, PM_DIR, PM_NOISE };  // PM_NOISE + ses türü
struct PmPlace {
  int track = -1;
  uint32_t off = 0;
};
static bool pmOn = false;
static uint8_t pmKind[2] = {PM_ODAK, PM_MOLA};  // 0 çalışırken, 1 molada
static String pmDir[2];                         // PM_DIR: klasörün adı
static uint8_t pmSec = 6;                       // kısılma süresi
static PmPlace pmPlace[2];
static uint8_t pmPhase = 0, pmNext = 0;  // 0 sayaç yok, 1 çalışma, 2 mola; pmNext: geçiş sürüyor
static bool pmHushed = false;            // müziği biz susturduk (kaynak "Sessizlik")
static uint32_t pmAt = 0, pmUpAt = 0;    // kısılmanın / açılmanın başı

static void pmLoad() {
  Lock l;
  prefs.begin("muzik", true);
  pmOn = prefs.getBool("pmo", false);
  pmKind[0] = prefs.getUChar("pm0", PM_ODAK), pmKind[1] = prefs.getUChar("pm1", PM_MOLA);
  pmDir[0] = prefs.getString("pd0", ""), pmDir[1] = prefs.getString("pd1", "");
  pmSec = constrain((int)prefs.getUChar("pms", 6), 2, 20);
  prefs.end();
  for (auto& k : pmKind)
    if (k >= PM_NOISE + NZ_COUNT) k = PM_KEEP;
}
static void pmSave() {
  Lock l;
  prefs.begin("muzik", false);
  prefs.putBool("pmo", pmOn);
  prefs.putUChar("pm0", pmKind[0]), prefs.putUChar("pm1", pmKind[1]);
  prefs.putString("pd0", pmDir[0]), prefs.putString("pd1", pmDir[1]);
  prefs.putUChar("pms", pmSec);
  prefs.end();
}
static String pmName(int w) {
  static const char* const N[6] = {"Değiştirme", "Sessizlik", "Tüm şarkılar", "Favoriler", "Odak listesi", "Mola listesi"};
  uint8_t k = pmKind[w];
  return k < PM_DIR ? String(N[k]) : k == PM_DIR ? pmDir[w] : String(NZ_NAMES[k - PM_NOISE]);
}
static bool pmSound() { return plWant || syMode == SY_NOISE; }

// Bölümün kaynağına geç (ses şu an kısık). false: kaynak boş, dokunulmadı
static bool pmApply(int w) {
  uint8_t k = pmKind[w];
  if (k == PM_KEEP) return true;
  if (k == PM_QUIET) {
    pmHushed = true;
    if (syMode) syStop();
    plWant = false;
    plSave();
    plGen++;
    return true;
  }
  pmHushed = false;
  if (k >= PM_NOISE) {
    syStart(SY_NOISE);
    syNoise = k - PM_NOISE;
    return true;
  }
  uint8_t from = k == PM_ALL ? PF_ALL : k == PM_FAV ? PF_FAV : k == PM_ODAK ? PF_ODAK : k == PM_MOLA ? PF_MOLA : PF_DIR;
  if (from == PF_DIR) {
    int d = -1;
    for (int i = 0; i < (int)plDirAt.size() && d < 0; i++)
      if (plFolderOf(plDirAt[i]) == pmDir[w]) d = i;
    if (d < 0) return false;
    plDirRange(d);
  }
  if (!plSrcN(from)) return false;
  plFrom = from;
  bool here = false;
  if (plCur >= 0) plSrcFind(from, plCur, here);
  if (here && plWant && !syMode) return true;  // zaten bu listeden çalıyor
  PmPlace& p = pmPlace[w];
  bool known = false;
  if (p.track >= 0) plSrcFind(from, p.track, known);
  if (known) plPlay(p.track, p.off);
  else if (here) {
    if (syMode) syStop();
    plWant = true;
    if (plCued) plCue();
  } else {
    int cur = plCur;
    if (!plShuffle) plCur = -1;  // listenin başından
    int j = plNextIndex(1);
    plCur = cur;
    if (j < 0) return false;
    plPlay(j);
  }
  plSave();
  plGen++;
  return true;
}
static void pmTick(uint32_t ms) {  // 20 ms
  static bool booted = false;
  uint8_t ph = swRunning ? (pomoBreak ? 2 : 1) : swElapsedMs() ? pmPhase : 0;  // sayaç duraklayınca bölüm değişmez
  if (!booted) booted = true, pmPhase = ph;  // açılışta süren sayaç müzik başlatmaz
  if (pmUpAt) {
    uint32_t t = ms - pmUpAt;
    plPhaseQ = t >= 3000 ? 256 : (int32_t)(t * 256 / 3000);
    if (t >= 3000) pmUpAt = 0;
  }
  if (pmNext) {
    uint32_t t = ms - pmAt, len = pmSec * 1000UL;
    if (t < len && pmSound()) {
      int32_t q = (int32_t)((len - t) * 256 / len);
      if (q < plPhaseQ) plPhaseQ = q;
      return;
    }
    int w = pmNext - 1;
    pmNext = 0;
    if (pmApply(w)) {
      sysLog("müzik", String(w ? "mola: " : "çalışma: ") + pmName(w));
      if (pmKind[w] != PM_KEEP && pmKind[w] != PM_QUIET) toast(String(w ? "Mola: " : "Çalışma: ") + pmName(w));
    } else {
      toast(pmName(w) + " boş: Raf'ta bir şarkıya basılı tutup ekle");
    }
    pmUpAt = ms | 1;
    return;
  }
  if (ph == pmPhase) return;
  uint8_t was = pmPhase;
  pmPhase = ph;
  if (!pmOn || !ph || (was == ph)) return;
  if (was && plWant && plCur >= 0 && !plCued) pmPlace[was - 1].track = plCur, pmPlace[was - 1].off = plFilePos;
  if (pmKind[ph - 1] == PM_KEEP) return;
  if (was && !pmSound() && !pmHushed) return;  // elle durdurulmuş: karışma
  pmNext = ph;
  pmAt = ms;
  pmUpAt = 0;
}
