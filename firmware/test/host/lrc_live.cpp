// Kartın söz ayrıştırıcısı (core/lrcjson.h) gerçek bir LRCLIB yanıtıyla: lrc_live "<şarkı>" "<sanatçı>" <saniye> < yanıt.json
// CI'da çalışır (dış sunucu: sonucu yayını durdurmaz). Çıktı: kaç sonuç, puan, sözün ilk satırları.
#include <cmath>
#include <cstdio>
#include <string>
#include "core/lrcjson.h"
struct Out : LrcScan {
  std::string s;
  void begin() override { s.clear(); }
  void put(char c) override { s += c; }
};
int main(int c, char** v) {
  if (c < 4) return 2;
  Out o;
  o.want(v[1], v[2], (float)atof(v[3]));
  uint8_t b[1460];
  size_t n, tot = 0;
  while ((n = fread(b, 1, sizeof b, stdin)) > 0 && !o.done) o.feed(b, n), tot += n;
  int lines = 0;
  for (char ch : o.s) lines += ch == '\n';
  printf("%zu bayt okundu, %d sonuç görüldü, puan %d%s, %d satır\n", tot, o.seen, o.best, o.done ? " (tam)" : "", lines);
  return o.best > 0 && lines > 5 && o.s[0] == '[' ? 0 : 1;
}
