#pragma once
// Küçük JSON okuyucu: değerleri sırayla gezer, her yalın değer için yolunu ve metnini verir ("p.0.ad" → "Dişçi").
// Belge ağacı kurmaz: Google'ın cevabı ve telefonun takvimi tek kopya bellekle okunur. Bilgisayarda da sınanır.

static void jsUtf8(String& o, uint32_t c) {
  if (c < 0x80) return void(o += (char)c);
  if (c < 0x800) o += (char)(0xC0 | c >> 6);
  else if (c < 0x10000) o += (char)(0xE0 | c >> 12), o += (char)(0x80 | (c >> 6 & 63));
  else o += (char)(0xF0 | c >> 18), o += (char)(0x80 | (c >> 12 & 63)), o += (char)(0x80 | (c >> 6 & 63));
  o += (char)(0x80 | (c & 63));
}
static bool jsHex(const char*& p, uint32_t& c) {
  c = 0;
  for (int i = 0; i < 4; i++) {
    if (!isxdigit((uint8_t)*p)) return false;
    char h = *p++;
    c = c << 4 | (h <= '9' ? h - '0' : (h | 32) - 'a' + 10);
  }
  return true;
}
static bool jsMetin(const char*& p, String& o) {  // p açılış tırnağında
  for (p++; *p && *p != '"';) {
    if (*p != '\\') {
      o += *p++;
      continue;
    }
    p++;
    char c = *p++;
    uint32_t u, v;
    switch (c) {
      case 'n': o += '\n'; break;
      case 't': o += '\t'; break;
      case 'r': case 'b': case 'f': break;
      case 'u':
        if (!jsHex(p, u)) return false;
        if (u >= 0xD800 && u < 0xDC00 && p[0] == '\\' && p[1] == 'u') {
          p += 2;
          if (!jsHex(p, v)) return false;
          u = 0x10000 + ((u - 0xD800) << 10) + (v - 0xDC00);
        }
        if (u) jsUtf8(o, u);
        break;
      case 0: return false;
      default: o += c;
    }
  }
  if (*p != '"') return false;
  p++;
  return true;
}
static void jsBos(const char*& p) {
  while (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t') p++;
}
template <class F>
static bool jsDeger(const char*& p, const String& yol, F& f, int derin) {
  jsBos(p);
  if (derin > 12) return false;
  if (*p == '{' || *p == '[') {
    bool nesne = *p == '{';
    char son = nesne ? '}' : ']';
    p++;
    jsBos(p);
    if (*p == son) return p++, true;
    for (int i = 0;; i++) {
      String ad;
      jsBos(p);
      if (nesne) {
        if (*p != '"' || !jsMetin(p, ad)) return false;
        jsBos(p);
        if (*p++ != ':') return false;
      } else {
        ad = String(i);
      }
      if (!jsDeger(p, yol.length() ? yol + "." + ad : ad, f, derin + 1)) return false;
      jsBos(p);
      if (*p == ',') {
        p++;
        continue;
      }
      if (*p != son) return false;
      p++;
      return true;
    }
  }
  String d;
  if (*p == '"') {
    if (!jsMetin(p, d)) return false;
  } else {
    while (*p && *p != ',' && *p != '}' && *p != ']' && (uint8_t)*p > ' ') d += *p++;
    if (!d.length()) return false;
    if (d == "null") return true;
  }
  f(yol, d);
  return true;
}
// false: bozuk ya da yarım
template <class F>
static bool jsGez(const String& s, F f) {
  const char* p = s.c_str();
  if (!jsDeger(p, String(), f, 0)) return false;
  jsBos(p);
  return !*p;
}

static void zkKacis(String& o, const char* s) {  // JSON metnine
  for (; *s; s++) {
    if (*s == '"' || *s == '\\') o += '\\', o += *s;
    else if (*s == '\n') o += "\\n";
    else if ((uint8_t)*s >= 32) o += *s;
  }
}
