// Elle yazı klavyesi oturumu bilgisayarda (DX_KLAVYE): gerçek arayüz, tanıma ve işleyiş; sahte ekran ve sahte
// Bluetooth (yollanan tuşlar g_keys'te birikir, Türkçe düzenle yazıya çevrilir). Denetimler ve ekran görüntüleri (out/k*.png).
#include <Arduino.h>
#include <SD.h>
#include <Preferences.h>
extern uint32_t g_ms;
#include "klavye/klavye.h"
#include <cstdio>
#include <string>

static int g_fail = 0, g_pass = 0;
static std::string g_group;
#define CHECK(cond)                                                                    \
  do {                                                                                 \
    if (cond) g_pass++;                                                                \
    else {                                                                             \
      g_fail++;                                                                        \
      printf("  HATA %s:%d [%s] %s\n", __FILE__, __LINE__, g_group.c_str(), #cond); \
    }                                                                                  \
  } while (0)
static void group(const char* g) {
  g_group = g;
  printf("· %s\n", g);
}

// --- sahte dünya ---
static bool g_link = true;
static int g_switch = 0, g_forget = 0, g_exit = 0;
static bool kvLinked() { return g_link; }
static String kvPeer() { return g_link ? "a4:c1:38:00:11:22" : ""; }
static void kvLinkSwitch() { g_switch++; }
static void kvLinkForget() { g_forget++; }
static void kvExit() { g_exit++; }
static std::vector<KvKey> g_keys;
static bool fakeOut(KvKey k) {
  if (!g_link) return false;
  g_keys.push_back(k);
  return true;
}
// Tablet: tuşları seçili düzenle yazıya çevirir (KV_TR/KV_EN tablolarının tersi), Backspace siler
static std::string typed(uint8_t layout = KL_TR) {
  std::vector<uint16_t> t;
  static uint16_t all[400];
  static int n = 0;
  if (!n)
    for (uint16_t c = 0x20; c < 0x180; c++) all[n++] = c;
  for (KvKey k : g_keys) {
    if (k.use == KU_BACK) {
      if (!t.empty()) t.pop_back();
      continue;
    }
    if (k.use == KU_ENTER) {
      t.push_back('\n');
      continue;
    }
    uint16_t hit = '?';
    for (int i = 0; i < n; i++) {
      KvKey q;
      if (layout == KL_EN && kvFold(all[i]) != all[i]) continue;
      if (kvKeyOf(all[i], layout, q) && q.mod == k.mod && q.use == k.use) {
        hit = all[i];
        break;
      }
    }
    t.push_back(hit);
  }
  std::string s;
  for (uint16_t c : t) {
    char b[4];
    kvUtf8(c, b);
    s += b;
  }
  return s;
}
// Tanıma: hemen hesaplanır; g_slow > 0 ise sonuç o kadar ms sonra hazır olur (karttaki gibi)
static HwAns g_ans;
static uint32_t g_readyAt = 0, g_slow = 0;
static bool g_have = false;
static int g_waits = 0;
static void fakeAsk(const HwInk& k, int prev, bool digits) {
  HwTune t;
  t.bar = kvSet.bar / 100.f;
  hwRead(k, KV_BH, prev, digits, kvOwn, kvOwnN, g_ans, t);
  g_have = true, g_readyAt = g_ms + g_slow;
}
static bool fakeGet(HwAns& a, bool wait) {
  if (!g_have) return false;
  if (g_ms < g_readyAt) {
    if (!wait) return false;
    g_waits++, g_ms = g_readyAt;
  }
  a = g_ans, g_have = false;
  return true;
}
static void ui(bool down, int x = 0, int y = 0) {
  kvUi(down, x, y, g_ms);
  g_ms += 5;
}
static void idle(uint32_t ms) {
  for (uint32_t t = 0; t < ms; t += 5) ui(false);
}
static void tap(int x, int y) {
  for (int i = 0; i < 8; i++) ui(true, x, y);
  ui(false);
  idle(20);
}
// Çoklu çizgi: noktalar 0..100 kutu içi ölçüde; box 0/1; (ox, oy, sz) harfin yeri ve boyu
typedef std::vector<std::pair<float, float>> Poly;
static int g_jit = 0;  // dokunmanın titremesi (± piksel)
static uint32_t g_rnd = 7;
static int jit() {
  g_rnd = g_rnd * 1103515245u + 12345u;
  return g_jit ? (int)((g_rnd >> 16) % (2 * g_jit + 1)) - g_jit : 0;
}
static void stroke(const Poly& p, float ox, float oy, float sz, float szx = 0) {
  if (!szx) szx = sz;
  for (size_t i = 0; i < p.size(); i++) {
    int m = i ? std::max(1, (int)(hypotf((p[i].first - p[i - 1].first) * szx, (p[i].second - p[i - 1].second) * sz) / 100 / 3)) : 1;
    for (int t = 1; t <= m; t++) {
      float a = i ? (float)t / m : 0, x = i ? p[i - 1].first + (p[i].first - p[i - 1].first) * a : p[i].first,
            y = i ? p[i - 1].second + (p[i].second - p[i - 1].second) * a : p[i].second;
      ui(true, (int)lroundf(ox + x * szx / 100) + jit(), (int)lroundf(KY_BOX + oy + y * sz / 100) + jit());
    }
    if (p.size() == 1)
      for (int t = 0; t < 4; t++) ui(true, (int)(ox + p[0].first * szx / 100), (int)(KY_BOX + oy + p[0].second * sz / 100));
  }
  ui(false);
}
static Poly arc(float cx, float cy, float rx, float ry, float a0, float a1, int n = 18) {
  Poly p;
  for (int i = 0; i <= n; i++) {
    float a = (a0 + (a1 - a0) * i / n) * 0.0174533f;
    p.push_back({cx + rx * cosf(a), cy + ry * sinf(a)});
  }
  return p;
}
static Poly operator+(Poly a, const Poly& b) {
  a.insert(a.end(), b.begin(), b.end());
  return a;
}
// Harfler elle yazılır gibi: gövde + işaret
static void draw(const char* c, int box) {
  float ox = box * 160 + 45, oy = 40, s = 62;
  std::string k(c);
  auto S = [&](const Poly& p) { stroke(p, ox, oy, s); idle(90); };
  auto dot = [&](float x, float y) { S({{x, y}}); };
  Poly o = arc(50, 50, 46, 50, -80, 285);
  if (k == "o") S(o);
  else if (k == "ö") S(o), dot(32, -28), dot(68, -28);
  else if (k == "ı") S({{50, 0}, {50, 100}});
  else if (k == "i") S({{50, 0}, {50, 100}}), dot(50, -30);
  else if (k == "j") S({{60, 0}, {60, 80}, {52, 112}, {30, 124}, {6, 114}}), dot(60, -30);
  else if (k == "l") oy = 8, s = 98, S({{50, 0}, {50, 100}});
  else if (k == "u") S({{6, 0}, {6, 60}, {20, 92}, {46, 100}, {72, 90}, {90, 60}, {92, 0}, {92, 100}});
  else if (k == "ü") S({{6, 0}, {6, 60}, {20, 92}, {46, 100}, {72, 90}, {90, 60}, {92, 0}, {92, 100}}), dot(30, -28), dot(66, -28);
  else if (k == "s") S(arc(50, 26, 40, 26, -30, -270, 12) + arc(50, 76, 40, 24, -90, 150, 12));
  else if (k == "ş") S(arc(50, 26, 40, 26, -30, -270, 12) + arc(50, 76, 40, 24, -90, 150, 12)), S({{50, 108}, {52, 132}});
  else if (k == "c") S(arc(56, 50, 48, 50, -40, -320));
  else if (k == "ç") S(arc(56, 50, 48, 50, -40, -320)), S({{56, 108}, {60, 132}});
  else if (k == "g") S(arc(44, 30, 38, 30, -30, -340) + Poly{{84, 4}, {84, 70}, {70, 98}, {40, 102}, {10, 90}});
  else if (k == "ğ") S(arc(44, 30, 38, 30, -30, -340) + Poly{{84, 4}, {84, 70}, {70, 98}, {40, 102}, {10, 90}}), S(arc(48, -40, 22, 14, 160, 20, 8));
  else if (k == "k") S({{8, 0}, {8, 100}}), S({{80, 36}, {10, 70}, {84, 100}});
  else if (k == "e") S({{8, 50}, {90, 48}, {82, 14}, {50, 0}, {16, 16}, {4, 50}, {18, 86}, {50, 100}, {90, 88}});
  else if (k == "t") oy = 14, s = 90, S({{46, 0}, {46, 100}}), S({{10, 30}, {84, 30}});
  else if (k == "m") S({{4, 0}, {4, 100}, {6, 30}, {26, 2}, {46, 26}, {48, 100}, {50, 30}, {72, 2}, {92, 28}, {96, 100}});
  else if (k == "a") S(arc(46, 50, 42, 48, -30, -340) + Poly{{88, 2}, {88, 70}, {98, 98}});
  else if (k == "r") S({{12, 0}, {12, 100}, {14, 40}, {40, 8}, {84, 8}});
  else if (k == "b") oy = 8, s = 98, S({{8, 0}, {8, 100}, {10, 62}, {46, 44}, {82, 66}, {78, 92}, {40, 100}, {10, 92}});
  else if (k == "n") S({{6, 0}, {6, 100}, {8, 36}, {40, 2}, {80, 20}, {90, 100}});
  else if (k == "h") oy = 8, s = 98, S({{8, 0}, {8, 100}, {10, 62}, {46, 42}, {80, 60}, {86, 100}});
  else if (k == "1") oy = 20, s = 90, S({{20, 24}, {54, 0}, {54, 100}});
  else if (k == "4") oy = 20, s = 90, S({{50, 0}, {8, 60}, {90, 60}}), S({{66, 34}, {62, 100}});
  else if (k == "7") oy = 20, s = 90, S({{8, 4}, {90, 4}, {40, 100}}), S({{26, 50}, {80, 50}});
  else if (k == "0") oy = 20, s = 90, S(arc(50, 50, 36, 50, -80, 285));
  else if (k == ".") oy = 100, S({{50, 0}});
  else printf("çizimi yok: %s\n", c), g_fail++;
}
static void word(const std::vector<const char*>& w) {
  int b = 0;
  for (const char* c : w) draw(c, b), b ^= 1;
}
extern std::string g_outdir;
static void shot(const char* name) {
  FILE* f = fopen((g_outdir + "/" + name + ".ppm").c_str(), "wb");
  if (!f) return;
  fprintf(f, "P6 320 240 255\n");
  uint16_t* b = tft.buf();
  for (int i = 0; i < 320 * 240; i++) {
    uint16_t c = b[i];
    uint8_t px[3] = {(uint8_t)(((c >> 11) & 31) * 255 / 31), (uint8_t)(((c >> 5) & 63) * 255 / 63), (uint8_t)((c & 31) * 255 / 31)};
    fwrite(px, 1, 3, f);
  }
  fclose(f);
}

static void fresh() {
  kvOwnN = 0;
  kvSet = KvSet();
  kvSet.autoCap = false;
  g_keys.clear();
  kvReset();
  kvShow(KS_WRITE);
  g_slow = 0;
  idle(50);
}

static void testKeys() {
  group("tuş tablosu");
  KvKey k;
  // Android kcm ile elden karşılaştırılan yerler
  struct { uint16_t c; uint8_t m, u; } T[] = {{0x131, 0, 0x0C}, {'I', 2, 0x0C}, {'i', 0, 0x34}, {0x130, 2, 0x34}, {0x11F, 0, 0x2F}, {0xFC, 0, 0x30},
      {0x15F, 0, 0x33}, {0xF6, 0, 0x36}, {0xE7, 0, 0x37}, {'.', 0, 0x38}, {',', 0, 0x31}, {'?', 2, 0x2D}, {'!', 2, 0x1E}, {'@', 0x40, 0x14},
      {'q', 0, 0x14}, {'a', 0, 0x04}, {'Z', 2, 0x1D}, {'1', 0, 0x1E}, {'0', 0, 0x27}, {' ', 0, 0x2C}, {'\n', 0, 0x28}, {'"', 0, 0x35}};
  for (auto& t : T) CHECK(kvKeyOf(t.c, KL_TR, k) && k.mod == t.m && k.use == t.u);
  // Bütün harfler iki düzende de yazılır; büyük/küçük gidiş geliş; iki karakter aynı tuşa düşmez
  for (uint8_t lay = 0; lay < 2; lay++) {
    std::vector<int> seen;
    for (int i = 0; i < HW_NL; i++)
      for (int up = 0; up < 2; up++) {
        uint16_t c = up ? kvUpper(HW_ABC[i]) : HW_ABC[i];
        CHECK(kvKeyOf(c, lay, k) && kvLower(c) == HW_ABC[i] && (up ? kvUpper(HW_ABC[i]) == c && c != HW_ABC[i] : true));
        if (lay == KL_EN && kvFold(c) != c) continue;
        int id = k.mod << 8 | k.use;
        CHECK(std::find(seen.begin(), seen.end(), id) == seen.end());
        seen.push_back(id);
      }
    for (uint16_t c : KV_SYM)
      if ((c & 0xF000) != 0xF000 && kvKeyOf(c, lay, k)) {
        int id = k.mod << 8 | k.use;
        CHECK(std::find(seen.begin(), seen.end(), id) == seen.end());
        seen.push_back(id);
      } else CHECK((c & 0xF000) == 0xF000 || (lay == KL_EN && c == 0x20AC));
  }
  CHECK(kvKeyOf(0x130, KL_EN, k) && k.mod == 2 && k.use == 0x0C);  // İ → I
  CHECK(!kvKeyOf('^', KL_TR, k));                                  // Android'de ölü tuş
}

static void testWrite() {
  group("yazma: harf harf");
  for (const char* c : {"o", "ö", "ı", "i", "l", "u", "ü", "s", "ş", "c", "ç", "g", "ğ", "k", "e", "t", "m", "a", "r", "b", "n", "h", "."}) {
    fresh();
    draw(c, 0);
    idle(1200);
    if (typed() != c) printf("  %s → %s (%.2f %s %.2f)\n", c, typed().c_str(), KV.ans.p[0], kvStr(KV.ans.ch[1]).c_str(), KV.ans.p[1]);
    CHECK(typed() == c);
  }
  // titreyen dokunma (±3 piksel): 6 tekrarda harflerin en az %85'i yine doğru
  int ok = 0, all = 0;
  for (int t = 0; t < 6; t++)
    for (const char* c : {"o", "ö", "i", "l", "u", "ü", "s", "ş", "c", "ç", "g", "ğ", "k", "e", "t", "m", "a", "r", "b", "n", "h"}) {
      fresh();
      g_jit = 3;
      draw(c, t & 1);
      g_jit = 0;
      idle(1200);
      all++, ok += typed() == c;
    }
  printf("  titreyerek: %d / %d\n", ok, all);
  CHECK(ok * 100 >= all * 85);
  fresh();
  tap(70, 220);
  CHECK(KV.mode == KV_NUM);
  for (const char* c : {"1", "4", "7", "0"}) draw(c, c[0] & 1);
  idle(1200);
  CHECK(typed() == "1470");
  group("yazma: kutu değişince bekletmeden");
  fresh();
  uint32_t t0 = g_ms;
  word({"m", "e", "r", "h", "a", "b", "a"});
  CHECK(typed() == "merhab" && KV.box == 0);  // sonuncu henüz bekliyor
  idle(1200);
  CHECK(typed() == "merhaba" && KV.box < 0);
  (void)t0;
  group("yavaş tanıma: öteki kutuya geçince sonuç beklenir, sıra bozulmaz");
  fresh();
  g_slow = 160, g_waits = 0;
  word({"ç", "o", "c", "u", "k"});
  idle(1500);
  CHECK(typed() == "çocuk" && g_waits > 0);
}

static void testKeysUi() {
  group("tuşlar ve hareketler");
  fresh();
  tap(20, 220);  // büyük
  CHECK(KV.shift == 1);
  draw("i", 0);
  idle(1200);
  CHECK(typed() == "İ" && KV.shift == 0);
  draw("ı", 1);
  idle(1200);
  tap(180, 220);  // boşluk
  tap(20, 220), tap(20, 220);  // kilit
  CHECK(KV.shift == 2);
  draw("ı", 0), draw("ş", 1);
  idle(1200);
  if (typed() != "İı IŞ") printf("  %s\n", typed().c_str());
  CHECK(typed() == "İı IŞ" && KV.shift == 2);
  tap(20, 220);
  CHECK(KV.shift == 0);
  // sağa çekiş: boşluk, sola çekiş: sil
  stroke({{0, 50}, {100, 52}}, 40, 40, 62, 230);
  CHECK(typed() == "İı IŞ " && KV.box < 0);
  stroke({{100, 50}, {0, 47}}, 40, 40, 62, 230);
  CHECK(typed() == "İı IŞ");
  // yazarken sil: harften vazgeçilir, eski yazı durur
  draw("o", 0);
  tap(250, 220);
  idle(1200);
  CHECK(typed() == "İı IŞ");
  // sil tuşu basılı: tekrarlar
  for (int i = 0; i < 160; i++) ui(true, 250, 220);
  ui(false);
  CHECK(typed() == "");
  // Enter ve simge
  tap(120, 220);
  CHECK(kvScr == KS_SYM);
  tap(2 * 40 + 20, KY_BOX + 20);
  CHECK(kvScr == KS_WRITE && typed() == "?");
  tap(300, 220);
  CHECK(typed() == "?\n" && KV.tailN == 0);
  tap(120, 220);
  g_keys.clear();
  tap(0 * 40 + 20, KY_BOX + 3 * 43 + 20);  // sol ok: tablo açık kalır
  CHECK(kvScr == KS_SYM && g_keys.size() == 1 && g_keys[0].use == KU_LEFT);
  tap(70, 220);
  CHECK(kvScr == KS_WRITE && KV.mode == KV_ABC);
  group("cümle başı");
  fresh();
  kvSet.autoCap = true;
  draw("o", 0), draw(".", 1);
  idle(1200);
  tap(180, 220);
  CHECK(typed() == "o. " && KV.shift == 1);
  draw("b", 0);
  idle(1200);
  CHECK(typed() == "o. B" && KV.shift == 0);
  tap(300, 220);
  CHECK(KV.shift == 1);
}

static void testFix() {
  group("düzeltme ve öğrenme");
  fresh();
  draw("s", 0);
  idle(1200);
  CHECK(typed() == "s" && KV.sent);
  int at = -1;
  for (int i = 0; i < KV_CHIPS; i++)
    if (KV.ans.ch[i] == 0x15F) at = i;
  CHECK(at > 0);  // kardeşi hep adaylarda
  tap(at * kvChipW() + 20, KY_CHIP + 15);
  CHECK(typed() == "ş" && kvOwnCount(0x15F) == 1);
  // aynı yazılış artık ş
  draw("s", 1);
  idle(1200);
  if (typed() != "şş") printf("  %s: %s %.3f %s %.3f\n", typed().c_str(), kvStr(KV.ans.ch[0]).c_str(), KV.ans.p[0], kvStr(KV.ans.ch[1]).c_str(), KV.ans.p[1]);
  CHECK(typed() == "şş");
  // seyrek harf: iki örnek öğretilince sözcük başında ve ortasında çıkar
  fresh();
  KV.teach = 'j', kvShow(KS_TEACHW);
  draw("j", 0), draw("j", 1);
  idle(1200);
  CHECK(kvOwnCount('j') == 2);
  kvReset(), kvShow(KS_WRITE);
  g_keys.clear();
  draw("j", 0), draw("a", 1), draw("j", 0);
  idle(1200);
  if (typed() != "jaj") printf("  %s\n", typed().c_str());
  CHECK(typed() == "jaj");
  // beklerken adaya dokunmak: beklemeden o harf gider, silme olmaz
  fresh();
  draw("c", 0);
  at = 0;
  for (int i = 0; i < KV_CHIPS; i++)
    if (KV.ans.ch[i] == 0xE7) at = i;
  g_keys.clear();
  tap(at * kvChipW() + 20, KY_CHIP + 15);
  CHECK(typed() == "ç" && g_keys.size() == 1);
  // örnek sınırı
  HwOwn o;
  memset(&o, 0, sizeof o);
  for (int i = 0; i < 300; i++) o.v[0] = i, kvLearn('a', 0, o.v);
  CHECK(kvOwnCount('a') == HW_OWN_PER);
  bool newest = false;
  for (int i = 0; i < kvOwnN; i++) newest |= kvOwn[i].ch == 'a' && kvOwn[i].v[0] == (int8_t)299;
  CHECK(newest);
  for (int i = 0; i < HW_NL; i++)
    for (int j = 0; j < 9; j++) kvLearn(HW_ABC[i], 0, o.v);
  for (int i = 0; i < 10; i++)
    for (int j = 0; j < 9; j++) kvLearn('0' + i, 0, o.v);
  CHECK(kvOwnN <= HW_OWN_MAX);
  group("sonradan konan nokta");
  fresh();
  stroke({{50, 0}, {50, 100}}, 45, 40, 62);
  idle(900);
  CHECK(typed() == "ı");
  stroke({{50, -30}}, 45, 40, 62);
  idle(1200);
  CHECK(typed() == "i");
  fresh();
  tap(20, 220);
  draw("o", 1);
  idle(800);
  CHECK(typed() == "O");
  stroke({{32, -28}}, 205, 40, 62), idle(80), stroke({{68, -28}}, 205, 40, 62);
  idle(1200);
  CHECK(typed() == "Ö");
  // geç kalan nokta (süre geçti) ayrı işarettir
  fresh();
  draw("ı", 0);
  idle(3000);
  stroke({{50, -30}}, 45, 40, 62);
  idle(1200);
  CHECK(typed() == "ı'");
}

static void testStore() {
  group("örneklerin saklanması");
  sdOk = true;
  SD.remove(KV_OWN_FILE);
  fresh();
  kvSaved = kvOwnAppend;
  draw("s", 0);
  idle(1200);
  for (int i = 0; i < KV_CHIPS; i++)
    if (KV.ans.ch[i] == 0x15F) {
      tap(i * kvChipW() + 20, KY_CHIP + 15);
      break;
    }
  CHECK(kvOwnCount(0x15F) == 1);
  HwOwn a = kvOwn[0];
  kvOwnLoad();
  CHECK(kvOwnN == 1 && kvOwn[0].ch == a.ch && kvOwn[0].mark == a.mark && !memcmp(kvOwn[0].v, a.v, HW_D1X));
  // başka ağın dosyası: atılır
  File f = SD.open(KV_OWN_FILE, FILE_WRITE);
  f.write((const uint8_t*)"DXEL\1\2\3\4", 8);
  f.write((const uint8_t*)&a, sizeof a);
  f.close();
  kvOwnLoad();
  CHECK(kvOwnN == 0);
  kvSaved = nullptr;
  kvOwnRewrite();
  kvLoadSet();
  kvSet.layout = KL_EN, kvSet.wait = 2, kvSet.autoCap = false;
  kvSaveSet();
  kvSet = KvSet();
  kvLoadSet();
  CHECK(kvSet.layout == KL_EN && kvSet.wait == 2 && !kvSet.autoCap);
}

static void testScreens() {
  group("ekranlar");
  fresh();
  g_link = false;
  idle(20);
  shot("k1-bagli-degil");
  tap(150, 10);
  CHECK(kvScr == KS_LINK);
  shot("k2-baglanma");
  g_link = true;
  idle(20);
  tap(60, 218), tap(240, 218);
  CHECK(g_switch == 1 && g_forget == 0 && kvSure());  // silmeden önce sorar
  idle(3200);
  CHECK(!kvSure());
  tap(240, 218);
  CHECK(g_forget == 0);
  tap(240, 218);
  CHECK(g_forget == 1 && !kvSure());
  tap(10, 10), tap(10, 10);
  CHECK(kvScr == KS_WRITE);
  word({"ç", "o", "c", "u", "k"});
  idle(1200);
  tap(180, 220);
  word({"g", "ü", "l"});
  idle(60);
  shot("k3-yazma");
  idle(1200);
  draw("ş", 1);
  shot("k4-yaziliyor");
  idle(1200);
  tap(120, 220);
  shot("k5-simgeler");
  tap(120, 220);
  tap(305, 10);
  CHECK(kvScr == KS_MENU);
  shot("k6-ayarlar");
  tap(100, HDR_H + 45);
  CHECK(kvSet.layout == KL_EN);
  tap(100, HDR_H + 45);
  g_keys.clear();
  tap(100, HDR_H + 75);
  CHECK(kvScr == KS_WRITE && typed() == "çğıöşü ÇĞİÖŞÜ .,? ");
  tap(305, 10), tap(100, HDR_H + 165);
  CHECK(kvScr == KS_TEACH);
  tap(23 % 8 * 40 + 20, HDR_H + 23 / 8 * 35 + 15);
  CHECK(kvScr == KS_TEACHW && KV.teach == HW_ABC[23]);
  g_keys.clear();
  for (int i = 0; i < 3; i++) draw("ş", i & 1), idle(300);
  idle(1200);
  CHECK(kvOwnCount(0x15F) == 3 && g_keys.empty());
  draw("ş", 1);
  shot("k7-ogretme");
  idle(1200);
  tap(230, 218);
  CHECK(kvScr == KS_TEACH && KV.teach == 0 && kvOwnCount(0x15F) == 4);
  shot("k8-ogretme-liste");
  int before = kvOwnN;
  tap(200, HDR_H + 190);
  CHECK(kvOwnN == before && before > 0);
  tap(10, 10), tap(100, HDR_H + 165);  // çıkıp dönünce soru düşer
  tap(200, HDR_H + 190);
  CHECK(kvOwnN == before);
  tap(200, HDR_H + 190);
  CHECK(kvOwnN == 0);
  tap(10, 10);
  tap(100, HDR_H + 195);
  CHECK(g_exit == 1);
}

// Rastgele dokunuşlar: hiçbir sıra çökertmemeli, çizim sınırları aşmamalı
static void testFuzz() {
  group("rastgele dokunuşlar");
  fresh();
  srand(7);
  for (int i = 0; i < 6000; i++) {
    int x = rand() % 320, y = rand() % 240, n = rand() % 60;
    for (int k = 0; k < n; k++) ui(true, x = constrain(x + rand() % 21 - 10, 0, 319), y = constrain(y + rand() % 21 - 10, 0, 239));
    ui(false);
    if (rand() % 4 == 0) idle(rand() % 1500);
    if (rand() % 50 == 0) g_link = !g_link;
    CHECK(KV.tailN >= 0 && KV.tailN <= KV_TAIL && KV.ink[0].n <= HW_MAXP && KV.ink[1].ns <= HW_MAXS && kvOwnN <= HW_OWN_MAX);
  }
  g_link = true;
}

int main() {
  mtx = xSemaphoreCreateRecursiveMutex();
  tft.init(), tft.setRotation(1), tft.setSwapBytes(true);
  themeApply(0);
  packOpen();
  sprInit();
  kvOut = fakeOut, kvAsk = fakeAsk, kvGet = fakeGet;
  kvUiBegin();
  testKeys();
  testWrite();
  testKeysUi();
  testFix();
  testStore();
  testScreens();
  testFuzz();
  printf("klavye: %d denetim, %d hata\n", g_pass + g_fail, g_fail);
  return g_fail ? 1 : 0;
}
