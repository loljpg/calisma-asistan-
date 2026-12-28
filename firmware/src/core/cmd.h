#pragma once
// Komut yorumlayıcısı: satırı parçalara ayırır, izin listesindeki (komut tablosu) karşılığını bulur,
// argüman sayısını ve yetki seviyesini denetler, işleyiciyi çağırır. Tabloda olmayan hiçbir şey
// çalışmaz; girdi asla fonksiyon adı, adres ya da serbest dosya yolu olarak kullanılmaz.
// Komutların kendisi apps/terminal.h'de; aynı yorumlayıcı ekrandaki Terminal'den ve USB seri
// porttan (115200) kullanılır. Bu bir Linux kabuğu değildir.
#include <vector>

#define CMD_LINE_MAX 200
#define CMD_ARGS_MAX 6
#define CMD_METIN 255  // maxA: komuttan sonraki her şey tek argüman (not, plan, yapılacak metni)

enum CmdLevel : uint8_t { CL_USER = 0, CL_DEV = 1 };  // geliştirici seviyesi Aşama 9'da PIN'le açılır

struct CmdOut {
  std::vector<String> lines;
  bool clear = false;  // ekranı temizle
  bool oldu = false;   // iş yapıldı, çıktı yalnız onay satırı (Daxen'in ikinci kez sorması gerekmez)
  void add(const String& s) { lines.push_back(s); }
  void ok(const String& s) { lines.push_back(s), oldu = true; }
  void kv(const String& k, const String& v) { lines.push_back(k + ": " + v); }
};

// Daxen çalıştırırken (os/soz.h): ekranda sorulur; çıktısı sonradan gelir (ağ araçları)
enum : uint8_t { CB_SOR = 1, CB_AG = 2 };

typedef void (*CmdFn)(const std::vector<String>& a, CmdOut& o);

struct Cmd {
  const char* name;  // ilk kelime
  const char* sub;   // ikinci kelime (yoksa nullptr)
  uint8_t level, minA, maxA;
  CmdFn fn;
  const char* args;  // yardımda gösterilen argümanlar
  const char* help;  // tek satır
  uint8_t bay;       // CB_*
};

// Komut adları ASCII; Türkçe harfle yazılan da bulunur ("yapılacak" → "yapilacak")
static String cmdAd(const String& s) {
  static const char* const D[][2] = {{"ı", "i"}, {"ş", "s"}, {"ç", "c"}, {"ğ", "g"}, {"ö", "o"}, {"ü", "u"}};
  String o = trLower(s);
  for (auto& d : D) o.replace(d[0], d[1]);
  return o;
}

// Satırı kelimelere ayırır; çift tırnak içi tek kelime. Hata varsa false ve sebebi err'de.
static bool cmdSplit(const String& line, std::vector<String>& out, String& err) {
  out.clear();
  if (line.length() > CMD_LINE_MAX) {
    err = "Satır çok uzun (en fazla " + String(CMD_LINE_MAX) + " karakter)";
    return false;
  }
  String cur;
  bool q = false, any = false;
  for (size_t i = 0; i < line.length(); i++) {
    char c = line[i];
    if (c == '"') {
      q = !q;
      any = true;
    } else if ((c == ' ' || c == '\t') && !q) {
      if (any) out.push_back(cur);
      cur = "";
      any = false;
    } else if ((uint8_t)c < 32) {
      err = "Satırda denetim karakteri var";
      return false;
    } else {
      cur += c;
      any = true;
    }
  }
  if (q) {
    err = "Tırnak kapanmamış";
    return false;
  }
  if (any) out.push_back(cur);
  if (out.size() > 2 + CMD_ARGS_MAX) {
    err = "Çok fazla kelime";
    return false;
  }
  return true;
}

// Satırın ilk kelimelerinin tablodaki karşılığı; yoksa nullptr. son: komut adının bittiği yer, ad: ilk kelime
static const Cmd* cmdBul(const Cmd* tbl, size_t n, const String& line, int& son, String& ad, bool& adVar) {
  String w[2];
  int bit[2] = {0, 0}, i = 0;
  for (int k = 0; k < 2; k++) {
    while (i < (int)line.length() && (line[i] == ' ' || line[i] == '\t')) i++;
    int a = i;
    while (i < (int)line.length() && line[i] != ' ' && line[i] != '\t') i++;
    w[k] = cmdAd(line.substring(a, i));
    bit[k] = i;
  }
  ad = w[0];
  adVar = false;
  for (size_t k = 0; k < n; k++) {
    if (ad != tbl[k].name) continue;
    adVar = true;
    if (tbl[k].sub && w[1] != tbl[k].sub) continue;
    son = bit[tbl[k].sub ? 1 : 0];
    return &tbl[k];
  }
  return nullptr;
}

// Satırı çalıştırır. tbl/n: komut tablosu; level: çağıranın yetkisi.
static void cmdRun(const Cmd* tbl, size_t n, const String& line, uint8_t level, CmdOut& o) {
  int son = 0;
  String name, err;
  bool nameKnown;
  const Cmd* hit = cmdBul(tbl, n, line, son, name, nameKnown);
  std::vector<String> a;
  if (hit && hit->maxA == CMD_METIN && line.length() <= CMD_LINE_MAX) {
    String m = line.substring(son);
    m.trim();
    for (size_t i = 0; i < m.length(); i++)
      if ((uint8_t)m[i] < 32) m.setCharAt(i, ' ');
    if (m.length()) a.push_back(m);
  } else {
    if (!cmdSplit(line, a, err)) {
      o.add("Hata: " + err);
      return;
    }
    if (a.empty()) return;
    if (hit) a.erase(a.begin(), a.begin() + (hit->sub ? 2 : 1));
  }
  bool altVar = false;
  for (size_t i = 0; i < n; i++) altVar |= tbl[i].sub && name == tbl[i].name;
  if (!hit || (!hit->sub && altVar && a.size() > hit->maxA)) {
    if (nameKnown) {
      o.add(name + ": alt komut gerekli ya da tanınmıyor. Seçenekler:");
      for (size_t i = 0; i < n; i++)
        if (name == tbl[i].name && tbl[i].sub) o.add("  " + name + " " + tbl[i].sub + (tbl[i].args[0] ? String(" ") + tbl[i].args : String("")));
    } else {
      o.add("Bilinmeyen komut: " + name + " (komutlar için: help)");
    }
    return;
  }
  if (a.size() < hit->minA || a.size() > hit->maxA) {
    o.add("Kullanım: " + String(hit->name) + (hit->sub ? String(" ") + hit->sub : String("")) +
          (hit->args[0] ? String(" ") + hit->args : String("")));
    return;
  }
  if (hit->level > level) {
    o.add("Bu komut geliştirici yetkisi ister (açmak için: dev)");
    return;
  }
  hit->fn(a, o);
}

// Komut geçmişi: son 16 satır, aynı satır art arda tekrar edilmez
struct CmdHistory {
  std::vector<String> items;
  void push(const String& s) {
    if (!s.length() || (items.size() && items.back() == s)) return;
    items.push_back(s);
    if (items.size() > 16) items.erase(items.begin());
  }
};
