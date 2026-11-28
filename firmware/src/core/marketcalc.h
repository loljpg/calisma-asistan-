#pragma once
// DAXEN VANE · Piyasa: geçidin satırlarını ayrıştırma, Türkçe sayı biçimi, ne zaman sorulacağı,
// takip edilen fon listesi (saf hesap; bilgisayarda sınanır). Biçim: docs/piyasa.md,
// geçit: gateway/piyasa. Kullanımı: sys/market.h (veri) ve apps/market.h (ekran).
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <algorithm>

#define MK_SPARK 32
#define MK_MAX 40     // en çok kalem (geçit bugün ~30 yollar)
#define MK_FON_MAX 5  // takip edilen fon sayısı (geçit en çok 6 kabul eder; TEFAS sık sorulunca bekletir)

enum MkGroup : uint8_t { MG_DOVIZ, MG_ALTIN, MG_BORSA, MG_KRIPTO, MG_FONUM, MG_TOP1A, MG_TOP1Y, MG_N };
static const char* const MG_IDS[MG_N] = {"doviz", "altin", "borsa", "kripto", "fonum", "enfon1a", "enfon1y"};

enum MkFlag : uint8_t { MKF_DEG = 1, MKF_CLOSED = 2, MKF_CALC = 4, MKF_R1A = 8, MKF_R1Y = 16, MKF_RYB = 32, MKF_LOHI = 64, MKF_FUT = 128 };

struct MkItem {
  uint8_t group = 0, flags = 0, nSpark = 0, risk = 0, gec = 0;  // gec: gecikme (dk)
  uint8_t dec = 2;                                                // fiyatın ondalık hanesi (geçitten)
  uint16_t rank = 0, rankOf = 0;                                  // kategori sırası (fonlar)
  char kod[8] = "";
  char ad[32] = "";
  char fiyat[16] = "";  // geçitteki gibi ("59459.34"); boşsa fiyat yok (en iyi fonlar)
  char birim[4] = "";   // "TL", "$" ya da boş (endeks puanı)
  char sure[3] = "";    // eğrinin süresi: "1G" gün içi, "1A" son bir ay
  char per[3] = "";     // deg'in dönemi: boş = günlük; "1A" / "1Y" (en iyi fonlar)
  char tur[16] = "";    // fon türü
  float deg = 0, lo = 0, hi = 0, r1a = 0, r1y = 0, ryb = 0;
  uint32_t t = 0;   // fiyatın zamanı (unix sn)
  uint32_t tl = 0;  // kriptonun TL karşılığı
  uint8_t spark[MK_SPARK] = {};
};

// "a\tb\tc" içinden k. alanı (0'dan) dst'ye kopyalar; yoksa boş. Sığmazsa UTF-8 harf ortasından kesmez.
static void mkField(const char* line, const char* end, int k, char* dst, size_t cap) {
  const char* p = line;
  for (int i = 0; i < k && p < end; i++) {
    while (p < end && *p != '\t') p++;
    if (p < end) p++;
  }
  size_t len = 0;
  while (p + len < end && p[len] != '\t') len++;
  size_t n = std::min(len, cap - 1);
  if (n < len)
    while (n > 0 && ((uint8_t)p[n] & 0xC0) == 0x80) n--;
  memcpy(dst, p, n);
  dst[n] = 0;
}

static int mkSparkVal(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'Z') return c - 'A' + 10;
  if (c >= 'a' && c <= 'z') return c - 'a' + 36;
  if (c == '-') return 62;
  if (c == '_') return 63;
  return -1;
}

static int mkDecimals(const char* s) {
  const char* d = strchr(s, '.');
  return d ? (int)strlen(d + 1) : 0;
}

// Ekler: "lo=1;hi=2;k=1;1A=3.11;tur=Hisse"
static void mkExtras(const char* p, const char* end, MkItem& it) {
  while (p < end) {
    const char* e = p;
    while (e < end && *e != ';') e++;
    const char* eq = p;
    while (eq < e && *eq != '=') eq++;
    if (eq < e) {
      char key[6] = "", val[20] = "";
      size_t kn = std::min<size_t>(eq - p, sizeof key - 1), vn = std::min<size_t>(e - eq - 1, sizeof val - 1);
      memcpy(key, p, kn);
      memcpy(val, eq + 1, vn);
      key[kn] = val[vn] = 0;
      float f = strtof(val, nullptr);
      if (!strcmp(key, "lo")) it.lo = f, it.flags |= MKF_LOHI;
      else if (!strcmp(key, "hi")) it.hi = f;
      else if (!strcmp(key, "t")) it.t = strtoul(val, nullptr, 10);
      else if (!strcmp(key, "k")) it.flags |= val[0] == '1' ? MKF_CLOSED : 0;
      else if (!strcmp(key, "h")) it.flags |= MKF_CALC;
      else if (!strcmp(key, "v")) it.flags |= MKF_FUT;  // vadeli işlem fiyatı
      else if (!strcmp(key, "gec")) it.gec = (uint8_t)atoi(val);
      else if (!strcmp(key, "tl")) it.tl = strtoul(val, nullptr, 10);
      else if (!strcmp(key, "1A")) it.r1a = f, it.flags |= MKF_R1A;
      else if (!strcmp(key, "1Y")) it.r1y = f, it.flags |= MKF_R1Y;
      else if (!strcmp(key, "YB")) it.ryb = f, it.flags |= MKF_RYB;
      else if (!strcmp(key, "r")) it.risk = (uint8_t)atoi(val);
      else if (!strcmp(key, "g")) strncpy(it.per, val, sizeof it.per - 1);
      else if (!strcmp(key, "tur")) {
        size_t n = std::min<size_t>(e - eq - 1, sizeof it.tur - 1);
        memcpy(it.tur, eq + 1, n);
        it.tur[n] = 0;
      } else if (!strcmp(key, "sira")) {
        it.rank = (uint16_t)atoi(val);
        const char* sl = strchr(val, '/');
        it.rankOf = sl ? (uint16_t)atoi(sl + 1) : 0;
      }
    }
    p = e + 1;
  }
}

// Geçidin yanıtını ayrıştırır. Dönen: kalem sayısı; başlık yanlışsa -1.
// stamp: verinin hazırlandığı an (unix sn); errs: alınamayan kaynak sayısı.
static int mkParse(const char* s, size_t n, MkItem* out, int cap, uint32_t* stamp = nullptr, int* errs = nullptr) {
  if (n < 6 || strncmp(s, "DXP\t1\t", 6)) return -1;
  const char* end = s + n;
  if (stamp) *stamp = strtoul(s + 6, nullptr, 10);
  if (errs) *errs = 0;
  int cnt = 0, group = -1;
  for (const char* p = s; p < end;) {
    const char* e = p;
    while (e < end && *e != '\n') e++;
    const char* le = (e > p && e[-1] == '\r') ? e - 1 : e;
    if (le - p >= 2 && p[1] == '\t') {
      if (p[0] == 'G') {
        char id[12];
        mkField(p, le, 1, id, sizeof id);
        group = -1;
        for (int g = 0; g < MG_N; g++)
          if (!strcmp(id, MG_IDS[g])) group = g;
      } else if (p[0] == 'E') {
        if (errs) (*errs)++;
      } else if (p[0] == 'I' && group >= 0 && cnt < cap) {
        MkItem& it = out[cnt];
        it = MkItem();
        it.group = (uint8_t)group;
        char deg[12], sp[MK_SPARK + 4];
        mkField(p, le, 1, it.kod, sizeof it.kod);
        mkField(p, le, 2, it.ad, sizeof it.ad);
        mkField(p, le, 3, it.fiyat, sizeof it.fiyat);
        mkField(p, le, 4, deg, sizeof deg);
        mkField(p, le, 5, it.birim, sizeof it.birim);
        mkField(p, le, 6, it.sure, sizeof it.sure);
        mkField(p, le, 7, sp, sizeof sp);
        if (deg[0]) {
          it.deg = strtof(deg, nullptr);
          it.flags |= MKF_DEG;
        }
        it.dec = (uint8_t)mkDecimals(it.fiyat);
        for (int i = 0; sp[i] && it.nSpark < MK_SPARK; i++) {
          int v = mkSparkVal(sp[i]);
          if (v >= 0) it.spark[it.nSpark++] = (uint8_t)v;
        }
        // 8. alan: ekler (geri kalan her şey)
        const char* q = p;
        for (int k = 0; k < 8 && q < le; k++) {
          while (q < le && *q != '\t') q++;
          if (q < le) q++;
        }
        if (q < le) mkExtras(q, le, it);
        if (it.kod[0]) cnt++;
      }
    }
    p = e + 1;
  }
  return cnt;
}

// --- Türkçe sayı biçimi: binlik ayırıcı nokta, ondalık virgül ---
// "59459.34" → "59.459,34", "-1234.5" → "-1.234,5"; dec>=0 ise o kadar haneye yuvarlar
static void mkFmtStr(const char* s, char* out, size_t cap) {
  const char* d = strchr(s, '.');
  size_t intLen = d ? (size_t)(d - s) : strlen(s);
  size_t o = 0, start = 0;
  if (s[0] == '-' || s[0] == '+') {
    if (o + 1 < cap) out[o++] = s[0];
    start = 1;
  }
  size_t digits = intLen - start;
  for (size_t i = start; i < intLen && o + 1 < cap; i++) {
    size_t left = intLen - i;
    out[o++] = s[i];
    if (left > 1 && (left - 1) % 3 == 0 && digits > 3 && o + 1 < cap) out[o++] = '.';
  }
  if (d && d[1]) {
    if (o + 1 < cap) out[o++] = ',';
    for (const char* p = d + 1; *p && o + 1 < cap; p++) out[o++] = *p;
  }
  out[o] = 0;
}
static void mkFmtNum(double v, int dec, char* out, size_t cap) {
  char tmp[32];
  snprintf(tmp, sizeof tmp, "%.*f", dec < 0 ? 0 : dec, v);
  mkFmtStr(tmp, out, cap);
}
// Yüzde: "+%2,18", "−%0,64" (eksi işareti U+2212: büyük yazı tipinde de var)
static void mkFmtPct(float v, char* out, size_t cap, bool sign = true) {
  char num[24];
  float a = v < 0 ? -v : v;
  mkFmtNum(a, a >= 100 ? 1 : 2, num, sizeof num);
  const char* sg = !sign ? "" : v > 0.0049f ? "+" : v < -0.0049f ? "\xE2\x88\x92" : "";
  snprintf(out, cap, "%s%%%s", sg, num);
}

// --- Ne zaman sorulur ---
// open: Piyasa ekranı açık; want: kullanıcı yeniledi ya da ekran yeni açıldı.
// okAt / tryAt: son başarılı ve son deneme (millis; hiç olmadıysa 0).
static const uint32_t MK_EVERY_OPEN = 3 * 60000u, MK_EVERY_BG = 30 * 60000u;
static bool mkDue(uint32_t now, uint32_t okAt, uint32_t tryAt, bool open, bool want) {
  if (want) return !tryAt || now - tryAt >= 5000;  // art arda yenilemede en sık 5 sn
  if (!okAt) return !tryAt || now - tryAt >= (open ? 30000u : 120000u);
  return now - okAt >= (open ? MK_EVERY_OPEN : MK_EVERY_BG) && now - tryAt >= 60000u;
}

// --- Takip edilen fonlar: "HVT,TTE" ---
static bool mkFonValid(const char* c) {
  size_t n = strlen(c);
  if (n < 2 || n > 5) return false;
  for (size_t i = 0; i < n; i++)
    if (!((c[i] >= 'A' && c[i] <= 'Z') || (c[i] >= '0' && c[i] <= '9'))) return false;
  return true;
}
// Listeyi büyük harfe çevirir, geçersiz ve tekrar edenleri atar, en çok MK_FON_MAX
static void mkFonNormalize(const char* in, char* out, size_t cap) {
  size_t o = 0;
  int cnt = 0;
  out[0] = 0;
  const char* p = in;
  while (*p && cnt < MK_FON_MAX) {
    while (*p == ',' || *p == ' ' || *p == ';') p++;
    char c[8];
    size_t n = 0;
    while (*p && *p != ',' && *p != ' ' && *p != ';') {
      char ch = *p++;
      if (ch >= 'a' && ch <= 'z') ch -= 32;
      if (n < 7) c[n++] = ch;
    }
    c[n] = 0;
    if (!mkFonValid(c)) continue;
    bool dup = false;
    for (const char* q = out; *q;) {
      const char* e = strchr(q, ',');
      size_t l = e ? (size_t)(e - q) : strlen(q);
      if (l == n && !strncmp(q, c, n)) dup = true;
      q += l + (e ? 1 : 0);
    }
    if (dup || o + n + 2 > cap) continue;
    if (o) out[o++] = ',';
    memcpy(out + o, c, n);
    o += n;
    out[o] = 0;
    cnt++;
  }
}
static int mkFonCount(const char* list) {
  if (!*list) return 0;
  int n = 1;
  for (const char* p = list; *p; p++) n += *p == ',';
  return n;
}
static void mkFonRemove(const char* list, const char* kod, char* out, size_t cap) {
  char tmp[64] = "";
  size_t o = 0;
  for (const char* q = list; *q;) {
    const char* e = strchr(q, ',');
    size_t l = e ? (size_t)(e - q) : strlen(q);
    if (!(l == strlen(kod) && !strncmp(q, kod, l)) && o + l + 2 < sizeof tmp) {
      if (o) tmp[o++] = ',';
      memcpy(tmp + o, q, l);
      o += l;
      tmp[o] = 0;
    }
    q += l + (e ? 1 : 0);
  }
  mkFonNormalize(tmp, out, cap);
}
