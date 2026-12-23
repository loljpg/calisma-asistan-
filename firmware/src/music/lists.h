#pragma once
// Şarkı listeleri ve çalma kaynağı (player.h ekler).
//   Listeler  Favoriler, Odak, Mola: raftan doldurulur, SD'de düz metin (her satır bir dosya yolu).
//   Kaynak    sıradaki şarkı nereden gelir: tüm şarkılar, bir liste ya da bir klasör. Raftan hangi sekmede
//             seçildiyse o; pomodoro müziği (pomo.h) kendisi değiştirir.
//   Sıra      "Sıradaki çalsın" denen şarkılar kaynaktan önce gelir (en çok 12; kapanınca unutulur).
//   Karışık   her şarkı bir kez çalmadan hiçbiri yinelenmez; geri tuşu aynı sırada geri gider.
enum PlFrom : uint8_t { PF_ALL, PF_FAV, PF_ODAK, PF_MOLA, PF_DIR };
static const int PL_SETS = 3;
static const char* const PL_SET_FILE[PL_SETS] = {"/daxen/sys/muzik-favori.txt", "/daxen/sys/muzik-odak.txt", "/daxen/sys/muzik-mola.txt"};
static const char* const PL_SET_NAME[PL_SETS] = {"Favoriler", "Odak", "Mola"};
static std::vector<uint16_t> plSets[PL_SETS];  // şarkı sıraları (artan)
static std::vector<uint16_t>& plFav = plSets[0];
static uint8_t plFrom = PF_ALL;
static uint16_t plDirA = 0, plDirB = 0;  // PF_DIR: şarkı aralığı [A, B)
static std::vector<uint16_t> plQueue;

// Kaynağın şarkıları: kaç tane, k. hangisi, bu şarkı kaçıncı (yoksa gireceği yer)
static int plSrcN(uint8_t from) { return from == PF_ALL ? plCount() : from == PF_DIR ? plDirB - plDirA : (int)plSets[from - 1].size(); }
static int plSrcAt(uint8_t from, int k) { return from == PF_ALL ? k : from == PF_DIR ? plDirA + k : plSets[from - 1][k]; }
static int plSrcFind(uint8_t from, int track, bool& here) {
  int n = plSrcN(from), k;
  if (from == PF_ALL || from == PF_DIR) k = constrain(track - (from == PF_DIR ? plDirA : 0), 0, n);
  else k = (int)(std::lower_bound(plSets[from - 1].begin(), plSets[from - 1].end(), (uint16_t)std::max(0, track)) - plSets[from - 1].begin());
  here = k < n && plSrcAt(from, k) == track;
  return k;
}
static void plDirRange(int d) {  // klasör listesinin d. satırı
  plDirA = plDirAt[d];
  plDirB = plCount();
  for (uint16_t k : plDirAt)
    if (k > plDirA && k < plDirB) plDirB = k;
}

static bool plInSet(int s, int i) { return std::binary_search(plSets[s].begin(), plSets[s].end(), (uint16_t)i); }
static bool plIsFav(int i) { return plInSet(0, i); }
static void plSetSave(int s) {
  if (!sdOk) return;
  String all;  // yollar önce toplanır: dizin okunurken başka dosya açık kalmasın (aynı anda 3 dosya sınırı)
  for (uint16_t i : plSets[s]) all += plPath(i) + "\n";
  File f = SD.open(PL_SET_FILE[s], FILE_WRITE);
  if (!f) return;
  f.print(all);
  f.close();
}
static bool plSetToggle(int s, int i) {  // true: şimdi listede
  if (i < 0 || i >= plCount()) return false;
  auto& v = plSets[s];
  auto it = std::lower_bound(v.begin(), v.end(), (uint16_t)i);
  bool on = !(it != v.end() && *it == i);
  if (on) v.insert(it, (uint16_t)i);
  else v.erase(it);
  if (v.empty() && plFrom == s + 1) plFrom = PF_ALL;
  plSetSave(s);
  plGen++;
  return on;
}
static bool plFavToggle(int i) { return plSetToggle(0, i); }
static int plSetAddDir(int s, int d) {  // klasörün bütün şarkıları; eklenen sayısı
  uint16_t a = plDirA, b = plDirB;
  plDirRange(d);
  auto& v = plSets[s];
  size_t was = v.size();
  for (int i = plDirA; i < plDirB && v.size() < 300; i++)
    if (!plInSet(s, i)) v.insert(std::lower_bound(v.begin(), v.end(), (uint16_t)i), (uint16_t)i);
  plDirA = a, plDirB = b;
  plSetSave(s);
  plGen++;
  return (int)(v.size() - was);
}
// Tarama sırasında (yollar hâlâ bellekteyken; SD'den tek tek aramak gerekmesin)
static void plSetsLoad(const char* blob) {
  plQueue.clear();
  for (int s = 0; s < PL_SETS; s++) {
    plSets[s].clear();
    File ff = SD.open(PL_SET_FILE[s], FILE_READ);
    if (!ff) continue;
    std::vector<String> want;
    while (ff.available() && want.size() < 300) {
      String l = ff.readStringUntil('\n');
      l.trim();
      if (l.length()) want.push_back(l);
    }
    ff.close();
    for (int i = 0; i < plCount() && !want.empty(); i++)
      for (size_t k = 0; k < want.size(); k++)
        if (want[k] == blob + plOff[i]) {
          plSets[s].push_back(i);
          want.erase(want.begin() + k);
          break;
        }
    plSets[s].shrink_to_fit();
  }
}

// Karışık sıra: 0..n-1'in tohuma bağlı bir dizilişi (dört turlu Feistel; bellek istemez)
static uint32_t plShSeed = 0;
static int plShN = 0, plShPos = -1;
static uint8_t plShFrom = 255;
static int plShufAt(int k, int n, uint32_t seed) {
  int half = 1;
  while ((1 << (2 * half)) < n) half++;
  uint32_t mask = (1u << half) - 1, x = k;
  do {
    uint32_t l = x >> half, r = x & mask;
    for (int i = 0; i < 4; i++) {
      uint32_t h = (r + 1) * 0x9E3779B1u ^ (seed + i * 0x7F4A7C15u);
      h = (h ^ h >> 15) * 0x85EBCA6Bu;
      uint32_t t = l ^ ((h ^ h >> 13) & mask);
      l = r, r = t;
    }
    x = l << half | r;
  } while (x >= (uint32_t)n);
  return (int)x;
}
static int plShufNext(uint8_t from, int n, int dir) {
  if (plShN != n || plShFrom != from) plShN = n, plShFrom = from, plShSeed = esp_random(), plShPos = -1;
  for (int tries = 0;; tries++) {
    plShPos += dir;
    if (plShPos >= n || plShPos < 0) plShSeed = esp_random(), plShPos = 0;  // tur bitti: yeni diziliş
    int j = plSrcAt(from, plShufAt(plShPos, n, plShSeed));
    if (j != plCur || tries > 8) return j;
  }
}

static int plNextIndex(int dir) {
  if (dir > 0 && !plQueue.empty()) {
    int j = plQueue.front();
    plQueue.erase(plQueue.begin());
    if (j < plCount()) return j;
  }
  uint8_t from = plSrcN(plFrom) > 0 ? plFrom : (uint8_t)PF_ALL;
  int n = plSrcN(from);
  if (!n) return -1;
  if (plShuffle && n > 1) return plShufNext(from, n, dir);
  bool here;
  int k = plSrcFind(from, plCur, here), j = dir > 0 ? (here ? k + 1 : k) : k - 1;
  if (j >= n && n && !here && dir > 0) j = 0;  // kaynağın dışından gelindi, ötesinde şarkı yok: başından
  if (j >= n) return plRepeat == 1 ? plSrcAt(from, 0) : -1;
  if (j < 0) return plSrcAt(from, plRepeat == 1 ? n - 1 : 0);
  return plSrcAt(from, j);
}
