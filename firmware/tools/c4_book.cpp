// Dört Taş açılış kitabı üreticisi (bilgisayarda çalışır, kart için değil).
// DAXEN başlar; DAXEN'in 0..MAXPLY. yarım hamlelerindeki her konum için c4Choose ile (cihazdakiyle aynı
// motor, çok daha büyük bütçe) en iyi sütunu bulur. Rakibin bütün cevapları gezilir.
//   g++ -O3 -march=native -o c4_book tools/c4_book.cpp
//   ./c4_book 8 80000000 0 2 > k0.txt &  ./c4_book 8 80000000 1 2 > k1.txt   (son kat iki parçada)
//   python3 tools/c4_book_h.py k0.txt k1.txt > src/apps/games/c4_book.h
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <unordered_map>
#include <chrono>
#include "../src/apps/games/c4_engine.h"
static double now() { using namespace std::chrono; return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
int main(int argc, char** argv) {
  int maxPly = argc > 1 ? atoi(argv[1]) : 6;
  uint64_t cap = argc > 2 ? atoll(argv[2]) : 100000000ULL;
  int part = argc > 3 ? atoi(argv[3]) : 0, parts = argc > 4 ? atoi(argv[4]) : 1;
  C4Engine E; E.ttN = 1 << 22; E.tt = (C4Engine::Ent*)calloc(E.ttN, sizeof(C4Engine::Ent));
  C4Solver S; S.ttN = 1 << 24; S.tt = (uint32_t*)calloc(S.ttN, 4);
  std::vector<C4Pos> layer{C4Pos{0, 0, 0}};
  std::unordered_map<uint64_t, int> book;
  double t0 = now();
  for (int ply = 0; ply <= maxPly; ply += 2) {
    std::vector<C4Pos> nextLayer;
    std::unordered_map<uint64_t, bool> seen;
    int idx = 0;
    for (auto& p : layer) {
      uint64_t k = c4Key(p);
      int col;
      if (book.count(k)) col = book[k];
      else {
        bool ex; int sc;
        // ilk katlarda hepsini bu süreç hesaplar; son katta parçalara bölünür
        if (ply == maxPly && (idx++ % parts) != part) continue;
        // Boş tahtada tek kazandıran hamle ortadır (Allen 1988, Allis 1988); arama bunu her zaman görmez
        if (ply == 0) col = 3, ex = false, sc = 0;
        else col = c4Choose(E, S, p, cap, ex, sc);
        book[k] = col;
        printf("%llu %d %d %d %d\n", (unsigned long long)k, col, p.moves, ex ? 1 : 0, sc);
        fflush(stdout);
      }
      if (ply + 2 > maxPly) continue;
      C4Pos q = p;
      if (c4WinsWith(q, col)) continue;
      c4Play(q, col);
      for (int h = 0; h < 7; h++) {
        if (!c4CanPlay(q, h) || c4WinsWith(q, h)) continue;
        C4Pos r = q;
        c4Play(r, h);
        uint64_t rk = c4Key(r);
        if (seen.count(rk)) continue;
        seen[rk] = true;
        nextLayer.push_back(r);
      }
    }
    fprintf(stderr, "kat %d: %zu konum, %.0f s\n", ply, layer.size(), now() - t0);
    layer = nextLayer;
  }
}
