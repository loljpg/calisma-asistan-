#pragma once
// Deneme netleri (donanımdan bağımsız, bilgisayarda test edilir): deneme türleri ve testleri, net
// hesabı (4 yanlış 1 doğruyu götürür), SD'deki kayıt satırının biçimi.
// Kayıt: /daxen/yks/denemeler.txt, her satır "YYYY-AA-GG;TÜR;d/y;d/y;…" (testler türdeki sırayla).
// Soru sayıları ÖSYM 2026 YKS dağılımı: TYT 40/20/40/20; AYT TDE-Sos1 24+10+6, Sos2 11+11+12+6,
// Matematik 40, Fen 14+13+13; YDT 80.
#include <Arduino.h>
#include <vector>

#define DN_FILE "/daxen/yks/denemeler.txt"
// Mağaza'daki Lua "Deneme" uygulamasının kaydı ("tarih;TYT|AYT;d,y;…"; AYT sayısal düzende). İlk açılışta
// buradan bir kez aktarılır, dosyaya dokunulmaz.
#define DN_LUA_FILE "/daxen/uygulamalar/veri/deneme/denemeler.txt"
static const int DN_MAX_TESTS = 7, DN_KEEP = 10;

struct DnType {
  const char* id;     // dosyadaki adı
  const char* label;  // ekranda
  uint8_t n;
  const char* names[DN_MAX_TESTS];
  uint8_t qs[DN_MAX_TESTS];
};
static const DnType DN_TYPES[] = {
    {"TYT", "TYT", 4, {"Türkçe", "Sosyal", "Matematik", "Fen"}, {40, 20, 40, 20}},
    {"SAY", "SAY", 4, {"Matematik", "Fizik", "Kimya", "Biyoloji"}, {40, 14, 13, 13}},
    {"EA", "EA", 4, {"Matematik", "Edebiyat", "Tarih-1", "Coğrafya-1"}, {40, 24, 10, 6}},
    {"SOZ", "SÖZ", 7, {"Edebiyat", "Tarih-1", "Coğrafya-1", "Tarih-2", "Coğrafya-2", "Felsefe", "Din"}, {24, 10, 6, 11, 11, 12, 6}},
    {"YDT", "DİL", 1, {"Yabancı dil"}, {80}},
};
static const int DN_NTYPES = sizeof(DN_TYPES) / sizeof(DN_TYPES[0]);

static int dnTotalQs(int type) {
  int s = 0;
  for (int i = 0; i < DN_TYPES[type].n; i++) s += DN_TYPES[type].qs[i];
  return s;
}

struct Deneme {
  String date;  // YYYY-AA-GG
  uint8_t type = 0;
  uint8_t d[DN_MAX_TESTS] = {0}, y[DN_MAX_TESTS] = {0};
  int line = -1;  // dosyadaki satır (silmek için)
};

// Net, dörtte bir hassasiyetle (tam sayı): 4 × doğru − yanlış
static int dnNet4(const Deneme& e, int test) { return 4 * e.d[test] - e.y[test]; }
static int dnTotal4(const Deneme& e) {
  int s = 0;
  for (int i = 0; i < DN_TYPES[e.type].n; i++) s += dnNet4(e, i);
  return s;
}
// "78,5" / "-1,25" / "40"
static String dnFmt(int net4) {
  bool neg = net4 < 0;
  int a = neg ? -net4 : net4;
  String s = (neg ? "-" : "") + String(a / 4);
  static const char* const F[] = {"", ",25", ",5", ",75"};
  return s + F[a % 4];
}

// "32 5", "32/5", "32-5", "32" (yanlış yok), "" (boş bırakıldı: 0 0). Hata varsa açıklama, yoksa nullptr.
static const char* dnParseDY(const String& in, int qs, uint8_t& d, uint8_t& y) {
  int v[2] = {0, 0}, n = 0;
  bool inNum = false;
  for (size_t i = 0; i <= in.length(); i++) {
    char c = i < in.length() ? in[i] : ' ';
    if (c >= '0' && c <= '9') {
      if (!inNum) {
        if (n == 2) return "En çok iki sayı: doğru ve yanlış";
        inNum = true;
      }
      if (v[n] > 99) return "Sayı çok büyük";
      v[n] = v[n] * 10 + (c - '0');
    } else if (c == ' ' || c == '/' || c == '-' || c == ',' || c == ';') {
      if (inNum) n++;
      inNum = false;
    } else {
      return "Yalnızca rakam: doğru ve yanlış, ör. 32 5";
    }
  }
  if (v[0] + v[1] > qs) return "Doğru ve yanlış toplamı soru sayısını aşıyor";
  d = v[0];
  y = v[1];
  return nullptr;
}

static int dnTypeOf(const String& id) {
  for (int i = 0; i < DN_NTYPES; i++)
    if (id == DN_TYPES[i].id) return i;
  return id == "AYT" ? 1 : -1;  // Lua uygulamasının AYT'si: Matematik, Fizik, Kimya, Biyoloji
}
static String dnLine(const Deneme& e) {
  String s = e.date + ";" + DN_TYPES[e.type].id;
  for (int i = 0; i < DN_TYPES[e.type].n; i++) s += ";" + String(e.d[i]) + "/" + String(e.y[i]);
  return s;
}
// Bozuk ya da tanınmayan satırda false (atlanır)
static bool dnParseLine(const String& l, Deneme& e) {
  int a = l.indexOf(';');
  if (a < 0) return false;
  int b = l.indexOf(';', a + 1);
  int t = dnTypeOf(l.substring(a + 1, b < 0 ? l.length() : b));
  if (t < 0 || b < 0) return false;
  e = Deneme();
  e.date = l.substring(0, a);
  e.type = t;
  int pos = b + 1;
  for (int i = 0; i < DN_TYPES[t].n; i++) {
    int end = l.indexOf(';', pos);
    if (end < 0) end = l.length();
    String f = l.substring(pos, end);
    int sl = f.indexOf('/');
    if (sl < 0) sl = f.indexOf(',');  // Lua uygulamasının biçimi
    if (sl <= 0) return false;
    long d = f.substring(0, sl).toInt(), y = f.substring(sl + 1).toInt();
    if (d < 0 || y < 0 || d + y > DN_TYPES[t].qs[i]) return false;
    e.d[i] = d;
    e.y[i] = y;
    pos = end + 1;
  }
  return true;
}
// "2026-12-02" → "02.12"
static String dnShortDate(const String& iso) {
  if (iso.length() != 10) return "—";
  return iso.substring(8, 10) + "." + iso.substring(5, 7);
}
