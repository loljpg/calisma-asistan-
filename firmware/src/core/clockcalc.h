#pragma once
// Saat hesapları (donanımdan bağımsız, bilgisayarda test edilir): elle girilen tarih-saatin
// çözülmesi, DS3231 pilli saatin yazmaç biçimi (BCD) ve saatin kaynağı.
// Türkiye saati sabit UTC+3'tür (yaz saati yok); kartın saati UTC tutulur, gösterirken +3 eklenir.
#include <Arduino.h>
#include <time.h>

static const long CLK_TZ_SEC = 3L * 3600L;

// Saatin nereden geldiği (Ayarlar → Sistem'de gösterilir)
enum : uint8_t { CLK_NONE, CLK_KEPT, CLK_NTP, CLK_MANUAL, CLK_RTC };
static const char* const CLK_SRC_NAME[] = {"bilinmiyor", "önceki açılıştan", "internetten", "elle ayarlandı", "pilli saatten"};

// 1970-01-01'den bu yana gün (proleptik Gregoryen; Howard Hinnant'ın days_from_civil'i)
static long clkDays(int y, int m, int d) {
  y -= m <= 2;
  long era = (y >= 0 ? y : y - 399) / 400;
  unsigned yoe = (unsigned)(y - era * 400);
  unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (long)doe - 719468;
}
static int clkMonthDays(int y, int m) {
  static const uint8_t D[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0)) return 29;
  return D[m - 1];
}
// UTC zaman damgası (saniye)
static time_t clkUtc(int y, int mo, int d, int h, int mi, int s) {
  return (time_t)(clkDays(y, mo, d) * 86400L + h * 3600L + mi * 60L + s);
}
// Zaman damgasını takvime çevirir (offset saniye eklenerek); wday 0 = pazar
struct ClkParts {
  int y, mo, d, h, mi, s, wday;
};
static ClkParts clkSplit(time_t t, long offset) {
  long long x = (long long)t + offset;
  long days = (long)(x >= 0 ? x / 86400 : (x - 86399) / 86400);
  long sec = (long)(x - (long long)days * 86400);
  ClkParts p;
  p.h = sec / 3600;
  p.mi = sec / 60 % 60;
  p.s = sec % 60;
  p.wday = (int)((days % 7 + 11) % 7);  // 1970-01-01 perşembe (4)
  long z = days + 719468;
  long era = (z >= 0 ? z : z - 146096) / 146097;
  unsigned doe = (unsigned)(z - era * 146097);
  unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  unsigned mp = (5 * doy + 2) / 153;
  p.d = doy - (153 * mp + 2) / 5 + 1;
  p.mo = mp < 10 ? mp + 3 : mp - 9;
  p.y = (int)(yoe + era * 400 + (p.mo <= 2));
  return p;
}

// Elle girilen yerel saat: "GG.AA.YYYY SS:DD" (ayırıcı olarak . / - boşluk : kabul edilir; yıl iki
// haneyse 2000 eklenir). Başarılıysa nullptr ve UTC zaman damgası; değilse kullanıcıya gösterilecek hata.
static const char* clkParse(const String& in, time_t& out) {
  int v[5] = {0, 0, 0, 0, 0}, n = 0, digits = 0;
  bool inNum = false;
  for (size_t i = 0; i <= in.length(); i++) {
    char c = i < in.length() ? in[i] : ' ';
    if (c >= '0' && c <= '9') {
      if (!inNum) {
        if (n == 5) return "Fazla sayı var";
        inNum = true;
        digits = 0;
      }
      if (++digits > 4) return "Sayılardan biri çok uzun";
      v[n] = v[n] * 10 + (c - '0');
    } else if (c == '.' || c == '/' || c == '-' || c == ' ' || c == ':' || c == ',') {
      if (inNum) n++;
      inNum = false;
    } else {
      return "Yalnızca rakam, nokta ve iki nokta kullan";
    }
  }
  if (n != 5) return "Gün, ay, yıl, saat ve dakika gerekli";
  int d = v[0], mo = v[1], y = v[2], h = v[3], mi = v[4];
  if (y < 100) y += 2000;
  if (y < 2024 || y > 2099) return "Yıl 2024 ile 2099 arasında olmalı";
  if (mo < 1 || mo > 12) return "Ay 1 ile 12 arasında olmalı";
  if (d < 1 || d > clkMonthDays(y, mo)) return "Bu ayda o gün yok";
  if (h > 23) return "Saat 0 ile 23 arasında olmalı";
  if (mi > 59) return "Dakika 0 ile 59 arasında olmalı";
  out = clkUtc(y, mo, d, h, mi, 0) - CLK_TZ_SEC;
  return nullptr;
}
// Giriş kutusunun başlangıç metni: "GG.AA.YYYY SS:DD" (yerel saat)
static String clkFormat(time_t t) {
  ClkParts p = clkSplit(t, CLK_TZ_SEC);
  char b[20];
  snprintf(b, sizeof b, "%02d.%02d.%04d %02d:%02d", p.d, p.mo, p.y, p.h, p.mi);
  return String(b);
}

// --- DS3231: 0x00–0x06 yazmaçları (saniye, dakika, saat, haftanın günü, gün, ay/yüzyıl, yıl), BCD ---
// Pilli saat UTC tutulur. 24 saat kipi yazılır; okurken 12 saat kipindeki bir saat de çözülür.
static uint8_t clkBcd(int v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }
static int clkUnBcd(uint8_t b) { return (b >> 4) * 10 + (b & 0x0F); }
static void dsEncode(time_t t, uint8_t r[7]) {
  ClkParts p = clkSplit(t, 0);
  r[0] = clkBcd(p.s);
  r[1] = clkBcd(p.mi);
  r[2] = clkBcd(p.h);  // bit 6 = 0: 24 saat
  r[3] = (uint8_t)(p.wday == 0 ? 7 : p.wday);
  r[4] = clkBcd(p.d);
  r[5] = (uint8_t)(clkBcd(p.mo) | (p.y >= 2100 ? 0x80 : 0));
  r[6] = clkBcd(p.y % 100);
}
// Geçersiz (bozuk ya da hiç ayarlanmamış) değerde false
static bool dsDecode(const uint8_t r[7], time_t& out) {
  for (int i = 0; i < 7; i++)
    if (i != 2 && i != 5 && ((r[i] & 0x0F) > 9 || (r[i] >> 4) > 9)) return false;
  int s = clkUnBcd(r[0] & 0x7F), mi = clkUnBcd(r[1] & 0x7F), h;
  if (r[2] & 0x40) {  // 12 saat kipi
    h = clkUnBcd(r[2] & 0x1F) % 12 + ((r[2] & 0x20) ? 12 : 0);
  } else {
    h = clkUnBcd(r[2] & 0x3F);
  }
  int d = clkUnBcd(r[4] & 0x3F), mo = clkUnBcd(r[5] & 0x1F), y = 2000 + clkUnBcd(r[6]) + ((r[5] & 0x80) ? 100 : 0);
  if (s > 59 || mi > 59 || h > 23 || mo < 1 || mo > 12 || d < 1 || d > clkMonthDays(y, mo)) return false;
  if (y < 2024 || y > 2099) return false;  // pil bitip sıfırlanmış saat (2000-01-01) kabul edilmez
  out = clkUtc(y, mo, d, h, mi, s);
  return true;
}
