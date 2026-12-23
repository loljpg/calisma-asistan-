#pragma once
// Şarkı sözü araması · LRCLIB yanıtı (docs/oturumlar.md). Yanıt 100 KB'ı geçebilir: tümü bellekte tutulmaz, bayt
// bayt okunur. Her sonucun adı, sanatçısı ve süresi istenenle karşılaştırılır; o ana kadarkilerden iyiyse
// zamanlı sözü doğrudan dosyaya yazılır. Tam uyan bulununca indirme kesilir.
// Alan sırası (belgelenen yanıt): trackName, artistName, albumName, duration, …, plainLyrics, syncedLyrics.
#include <Arduino.h>
#include <FS.h>

#define LRC_ASK_DIR "/daxen/soz/istek"  // müzik oturumu yazar, Araçlar indirir (<özet>; bulunamazsa <özet>.yok)

// Karşılaştırma için sade yazı: küçük harf, Türkçe ve aksanlı harfler ASCII; ayraç içi, "feat." sonrası ve
// noktalama atılır
static void lrFold(const char* s, char* o, int cap) {
  static const char* const C3 = "aaaaaaaceeeeiiiidnooooo ouuuuyts";  // 0xC3 0x80–0x9F (küçükleri +0x20)
  int n = 0, par = 0;
  bool gap = false;
  while (*s && n < cap - 1) {
    uint8_t c = (uint8_t)*s++;
    if (c == '(' || c == '[') {
      par++;
      continue;
    }
    if (c == ')' || c == ']') {
      if (par) par--;
      continue;
    }
    char r = 0;
    if (c >= 0xC0 && (uint8_t)*s >= 0x80) {
      uint8_t d = (uint8_t)*s++;
      while (((uint8_t)*s & 0xC0) == 0x80 && c >= 0xE0) s++;
      if (c == 0xC3) r = C3[d & 0x1F];
      else if (c == 0xC4) r = d <= 0x85 ? 'a' : d <= 0x8D ? 'c' : d <= 0x91 ? 'd' : d <= 0x9B ? 'e' : d <= 0xA3 ? 'g' : d <= 0xA7 ? 'h' : d <= 0xB1 ? 'i' : 'l';
      else if (c == 0xC5) r = d <= 0x84 ? 'l' : d <= 0x8B ? 'n' : d <= 0x93 ? 'o' : d <= 0x99 ? 'r' : d <= 0xA1 ? 's' : d <= 0xA7 ? 't' : d <= 0xB3 ? 'u' : 'z';
      else if (c == 0xCC || c == 0xCD || c == 0xE2) r = c == 0xE2 ? ' ' : 0;  // ayrı yazılan aksan atılır; uzun tire, tırnak
      else r = 'x';
      if (!r) continue;
    } else if (c >= 'A' && c <= 'Z') r = c + 32;
    else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) r = c;
    else if (c == '\'') continue;
    else r = ' ';
    if (par) continue;
    if (r == ' ') {
      gap = n > 0;
      if (n > 1 && (!strncmp(s, "feat", 4) || !strncmp(s, "ft.", 3) || !strncmp(s, "Feat", 4))) break;
      continue;
    }
    if (gap && n < cap - 2) o[n++] = ' ';
    gap = false;
    o[n++] = r;
  }
  o[n] = 0;
}
static bool lrHas(const char* a, const char* b) { return (strlen(b) >= 3 && strstr(a, b)) || (strlen(a) >= 3 && strstr(b, a)); }
// 0: uymuyor, 100: tam. Süreler saniye; istenen 0 ise bilinmiyor.
static int lrScore(const char* wt, const char* wa, float wd, const char* t, const char* a, float d) {
  int s = !strcmp(wt, t) ? 50 : lrHas(wt, t) ? 30 : 0;
  if (!s) return 0;
  int k = !*wa ? 10 : !strcmp(wa, a) ? 30 : lrHas(wa, a) ? 22 : 0;
  if (!k) return 0;
  if (wd <= 0) return s + k + 5;
  float e = fabsf(wd - d);
  return e <= 2.5f ? s + k + 20 : e <= 4.5f ? s + k + 10 : e <= 8 && s == 50 ? s + k : 0;
}

struct LrcScan {
  char wt[64], wa[64];  // istenen (sadeleştirilmiş)
  float wd = 0;
  int best = 0, seen = 0;
  bool done = false;  // tam uyan bulundu: gerisi gerekmez
  LrcScan() { wt[0] = wa[0] = 0; }
  virtual ~LrcScan() {}
  virtual void begin() = 0;  // yeni en iyi: önceki sözü sil
  virtual void put(char c) = 0;

  void want(const char* title, const char* artist, float sec) {
    lrFold(title, wt, sizeof wt), lrFold(artist, wa, sizeof wa);
    wd = sec;
  }
  void feed(const uint8_t* p, size_t n) {
    for (size_t i = 0; i < n && !done; i++) one((char)p[i]);
  }

 private:
  enum { V_NONE, V_KEY, V_TITLE, V_ARTIST, V_LRC, V_SKIP };
  char key[16], t[96], a[96], num[16];
  uint8_t kn = 0, tn = 0, an = 0, nn = 0, sink = V_NONE, un = 0;
  bool str = false, esc = false, isKey = true;
  float dur = 0;
  int pend = 0;
  uint32_t uni = 0, hi = 0;

  void raw(char c) {
    if (sink == V_KEY && kn < sizeof key - 1) key[kn++] = c;
    else if (sink == V_TITLE && tn < sizeof t - 1) t[tn++] = c;
    else if (sink == V_ARTIST && an < sizeof a - 1) a[an++] = c;
    else if (sink == V_LRC) put(c);
  }
  void code(uint32_t u) {
    if (u >= 0xD800 && u < 0xDC00) {
      hi = u;
      return;
    }
    if (u >= 0xDC00 && u < 0xE000 && hi) u = 0x10000 + ((hi - 0xD800) << 10) + (u - 0xDC00);
    hi = 0;
    if (u < 0x80) raw((char)u);
    else if (u < 0x800) raw((char)(0xC0 | u >> 6)), raw((char)(0x80 | (u & 63)));
    else if (u < 0x10000) raw((char)(0xE0 | u >> 12)), raw((char)(0x80 | (u >> 6 & 63))), raw((char)(0x80 | (u & 63)));
    else raw((char)(0xF0 | u >> 18)), raw((char)(0x80 | (u >> 12 & 63))), raw((char)(0x80 | (u >> 6 & 63))), raw((char)(0x80 | (u & 63)));
  }
  bool is(const char* k) { return !strcmp(key, k); }
  void one(char c) {
    if (str) {
      if (un) {
        uni = uni << 4 | (uint32_t)(c <= '9' ? c - '0' : (c | 32) - 'a' + 10);
        if (!--un) code(uni & 0xFFFF);
      } else if (esc) {
        esc = false;
        if (c == 'u') un = 4, uni = 0;
        else raw(c == 'n' ? '\n' : c == 't' ? ' ' : c == 'r' || c == 'b' || c == 'f' ? ' ' : c);
      } else if (c == '\\') {
        esc = true;
      } else if (c == '"') {
        str = false;
        if (sink == V_KEY) key[kn] = 0;
        else if (sink == V_TITLE) t[tn] = 0;
        else if (sink == V_ARTIST) a[an] = 0;
        else if (sink == V_LRC) best = pend, done = best >= 100;
        sink = V_NONE;
      } else {
        raw(c);
      }
      return;
    }
    if (c == '"') {
      str = true;
      if (isKey) kn = 0, sink = V_KEY;
      else if (is("trackName")) tn = 0, sink = V_TITLE;
      else if (is("artistName")) an = 0, sink = V_ARTIST;
      else if (is("syncedLyrics")) {
        char ft[64], fa[64];
        t[tn] = 0, a[an] = 0;
        lrFold(t, ft, sizeof ft), lrFold(a, fa, sizeof fa);
        pend = lrScore(wt, wa, wd, ft, fa, dur);
        sink = pend > best ? V_LRC : V_SKIP;
        if (sink == V_LRC) begin();
      } else sink = V_SKIP;
    } else if (c == ':') {
      isKey = false, nn = 0;
    } else if (c == ',' || c == '}') {
      if (!isKey && is("duration") && nn) num[nn] = 0, dur = (float)atof(num);
      isKey = true, nn = 0;
    } else if (c == '{') {
      isKey = true, tn = an = 0, dur = 0, seen++;
    } else if (!isKey && nn < sizeof num - 1 && ((c >= '0' && c <= '9') || c == '.' || c == '-')) {
      num[nn++] = c;
    }
  }
};

static String lrUrl(const String& s) {
  static const char H[] = "0123456789ABCDEF";
  String o;
  for (unsigned i = 0; i < s.length(); i++) {
    uint8_t c = (uint8_t)s[i];
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.') o += (char)c;
    else if (c == ' ') o += '+';
    else o += '%', o += H[c >> 4], o += H[c & 15];
  }
  return o;
}
// İstek dosyası: dört satır (sözün dosya adı, sanatçı, şarkı, süre ms)
struct LrcAsk {
  String name, artist, title;
  uint32_t ms = 0;
};
static bool lrAskParse(File& f, LrcAsk& q) {
  q.name = f.readStringUntil('\n'), q.artist = f.readStringUntil('\n'), q.title = f.readStringUntil('\n');
  q.ms = (uint32_t)f.readStringUntil('\n').toInt();
  return q.name.length() && q.title.length();
}
