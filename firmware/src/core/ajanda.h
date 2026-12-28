#pragma once
// Ortak plan (docs/daxen/plan.md "Ortak plan"). İki kaynak: kartta eklenenler (NVS "golge"/"plan") ve telefonun
// takviminden gelen 7 gün (device/ajanda; SD'de saklanır, internetsiz de hatırlatılır). Kartta eklenen plan buluta
// da yazılır (device/plan); telefon takvime ekler ve ajandada "k" ile geri bildirir, o zaman iki kez sayılmaz.

#include "jsmini.h"

#define AJ_DOSYA "/daxen/sys/ajanda.json"
static const int AJ_KART = 12, AJ_TAKVIM = 40;
enum : uint8_t { AJ_K, AJ_T, AJ_G };  // kartta eklendi, takvimden, takvimden (bütün gün)
struct Plan {
  uint32_t at = 0;  // Unix saniyesi
  uint8_t tur = AJ_K;
  uint16_t kim = 0;  // kartta eklenenin numarası (takvimden gelirse karşılığı, yoksa 0)
  String ad;
};
static std::vector<Plan> ajKart, ajTakvim;  // Lock ile
static bool ajYuklu = false;
static volatile bool ajGonder = false, ajIste = false;  // device/plan yazılacak; device/ajanda okunacak
static bool ajTamam = false;                    // telefon takvimi en az bir kez geldi

static String ajSaat(uint32_t at, const char* bic = "%Y-%m-%d %H:%M") {
  time_t t = at;
  struct tm m;
  localtime_r(&t, &m);
  char b[24];
  strftime(b, sizeof b, bic, &m);
  return String(b);
}
// "YYYY-AA-GG SS:DD" → Unix saniyesi; biçim ya da tarih bozuksa 0
static uint32_t ajCoz(const String& s) {
  if (s.length() != 16) return 0;
  static const char B[] = "0000-00-00 00:00";
  for (int i = 0; i < 16; i++)
    if (B[i] == '0' ? !isdigit((uint8_t)s[i]) : s[i] != B[i]) return 0;
  auto say = [&](int a, int n) { return (int)s.substring(a, a + n).toInt(); };
  struct tm m;
  memset(&m, 0, sizeof m);
  m.tm_year = say(0, 4) - 1900, m.tm_mon = say(5, 2) - 1, m.tm_mday = say(8, 2), m.tm_hour = say(11, 2), m.tm_min = say(14, 2);
  m.tm_isdst = -1;
  if (m.tm_mon < 0 || m.tm_mon > 11 || m.tm_mday < 1 || m.tm_hour > 23 || m.tm_min > 59 || m.tm_year < 120 || m.tm_year > 199) return 0;
  int gun = m.tm_mday;
  time_t t = mktime(&m);
  return t < 0 || m.tm_mday != gun ? 0 : (uint32_t)t;  // 31 Şubat kaymasın
}
static String ajAd(const String& s) {  // tek satır, en çok 60 bayt, harf ortadan bölünmez
  String a = s;
  a.replace("\n", " "), a.replace("\t", " "), a.replace("|", "/");
  a.trim();
  while (a.length() > 60) a = utf8Pop(a);
  return a;
}

static void ajKaydet() {  // NVS: her plan bir satır
  String s;
  for (auto& p : ajKart) s += String(p.at) + "|" + String(p.kim) + "|" + p.ad + "\n";
  prefs.begin("golge", false);
  prefs.putString("plan", s);
  prefs.end();
  ajGonder = true;
}
static bool ajTakvimOku(const String& json) {  // device/ajanda: {"p":[{"t":ms,"a":"ad","g":1,"k":3}]}
  std::vector<Plan> v;
  int son = -1;
  bool ok = jsGez(json, [&](const String& y, const String& d) {
    if (!y.startsWith("p.")) return;
    int i = y.substring(2).toInt(), n = y.lastIndexOf('.');
    if (i != son) {
      if ((int)v.size() > AJ_TAKVIM) return;
      son = i;
      Plan p;
      p.tur = AJ_T;
      v.push_back(p);
    }
    Plan& p = v.back();
    String a = y.substring(n + 1);
    if (a == "t") p.at = (uint32_t)(strtoll(d.c_str(), nullptr, 10) / 1000);
    else if (a == "g") p.tur = d == "1" || d == "true" ? AJ_G : AJ_T;
    else if (a == "k") p.kim = d.toInt();
    else if (a == "a") p.ad = ajAd(d);
  });
  if (!ok || json.indexOf("\"p\"") < 0) return false;
  for (size_t i = 0; i < v.size();)
    if (!v[i].at || !v[i].ad.length() || (int)i >= AJ_TAKVIM) v.erase(v.begin() + i);
    else i++;
  Lock l;
  ajTakvim.swap(v);
  ajTamam = true;
  return true;
}
static void ajYukle() {
  if (ajYuklu) return;
  ajYuklu = true;
  Lock l;
  prefs.begin("golge", true);
  String s = prefs.getString("plan", "");
  prefs.end();
  int a = 0;
  while (a < (int)s.length()) {
    int b = s.indexOf('\n', a);
    if (b < 0) b = s.length();
    String r = s.substring(a, b);
    a = b + 1;
    int i = r.indexOf('|'), j = r.indexOf('|', i + 1);
    if (i < 0 || j < 0) continue;
    Plan p;
    p.at = strtoul(r.c_str(), nullptr, 10), p.kim = r.substring(i + 1, j).toInt(), p.ad = r.substring(j + 1);
    if (p.at && p.ad.length() && (int)ajKart.size() < AJ_KART) ajKart.push_back(p);
  }
  if (sdOk && SD.exists(AJ_DOSYA)) {
    File f = SD.open(AJ_DOSYA);
    if (f && f.size() < 8000) ajTakvimOku(f.readString());
    if (f) f.close();
  }
}

// Gelecek planlar, zamana göre. Bütün günlük takvim kayıtları o gün bitene kadar görünür
static std::vector<Plan> ajListe(uint32_t su = 0) {
  ajYukle();
  if (!su) su = timeOk() ? (uint32_t)time(nullptr) : 0;
  std::vector<Plan> v;
  Lock l;
  for (auto& p : ajKart)
    if (p.at > su) v.push_back(p);
  for (auto& p : ajTakvim) {
    bool var = p.at + (p.tur == AJ_G ? 86400 : 0) > su;
    for (auto& k : ajKart)
      if (p.kim && p.kim == k.kim) var = false;  // kartta zaten var
    if (var) v.push_back(p);
  }
  std::stable_sort(v.begin(), v.end(), [](const Plan& a, const Plan& b) { return a.at < b.at; });
  return v;
}
// Bilgi satırı ve Daxen'in penceresi: "Bugün 18:30 Dişçi", "Yarın …", "Per 09:00 …"
static String ajYaz(const Plan& p) {
  static const char* const G[7] = {"Paz", "Pzt", "Sal", "Çar", "Per", "Cum", "Cmt"};
  time_t n = time(nullptr), t = p.at;
  struct tm a, b;
  localtime_r(&n, &a), localtime_r(&t, &b);
  a.tm_hour = 12, a.tm_min = a.tm_sec = 0, a.tm_isdst = -1;
  struct tm c = b;
  c.tm_hour = 12, c.tm_min = c.tm_sec = 0, c.tm_isdst = -1;
  int g = (int)((mktime(&c) - mktime(&a) + 43200) / 86400);
  String s = g <= 0 ? String("Bugün") : g == 1 ? String("Yarın") : g < 7 ? String(G[b.tm_wday]) : ajSaat(p.at, "%d.%m");
  if (p.tur != AJ_G) s += " " + ajSaat(p.at, "%H:%M");
  return s + " " + p.ad;
}

// false: geçmişte, yer yok ya da ad boş
static bool ajEkle(uint32_t at, const String& ad) {
  ajYukle();
  String a = ajAd(ad);
  if (!timeOk() || at <= (uint32_t)time(nullptr) || !a.length()) return false;
  Lock l;
  uint32_t su = time(nullptr);
  for (size_t i = 0; i < ajKart.size();)
    if (ajKart[i].at + 86400 < su) ajKart.erase(ajKart.begin() + i);  // bir günden eskiler
    else i++;
  for (auto& p : ajKart)
    if (p.at == at && p.ad == a) return true;  // aynısı var
  if ((int)ajKart.size() >= AJ_KART) return false;
  prefs.begin("golge", false);  // numara hiç yeniden kullanılmaz: telefon eşleştirmeyi onunla yapar
  uint16_t n = prefs.getUShort("planno", 0) + 1;
  prefs.putUShort("planno", n ? n : 1);
  prefs.end();
  Plan p;
  p.at = at, p.kim = n ? n : 1, p.ad = a;
  ajKart.push_back(p);
  ajKaydet();
  return true;
}
// Yalnız kartta eklenen silinir; takvimdeki kayıt telefondan silinir (yanlış anlaşılan bir söz randevuyu götürmesin)
static bool ajSil(const Plan& q) {
  Lock l;
  for (size_t i = 0; i < ajKart.size(); i++)
    if (q.kim && ajKart[i].kim == q.kim) {
      ajKart.erase(ajKart.begin() + i);
      for (size_t j = 0; j < ajTakvim.size();)
        if (ajTakvim[j].kim == q.kim) ajTakvim.erase(ajTakvim.begin() + j);
        else j++;
      ajKaydet();
      return true;
    }
  return false;
}
// device/plan: {"<numara>":{"t":ms,"a":"ad"}}; boşsa null
static String ajBulut() {
  Lock l;
  if (ajKart.empty()) return "null";
  String s = "{";
  for (auto& p : ajKart) {
    s += (s.length() > 1 ? ",\"k" : "\"k") + String(p.kim) + "\":{\"t\":" + String(p.at) + "000,\"a\":\"";
    zkKacis(s, p.ad.c_str());
    s += "\"}";
  }
  return s + "}";
}

// Hatırlatma: kartta eklenen vaktinde, takvimdeki 10 dakika önce, bütün günlükler hatırlatılmaz. son: geçen
// denetimin anı; saat atlarsa (elle ayar, uzun bir iş) en çok 10 dakika geriye bakılır
static std::vector<Plan> ajVakti(uint32_t& son, uint32_t su) {
  std::vector<Plan> v;
  if (!son || son > su) son = su - 1;
  if (su - son > 600) son = su - 600;
  Lock l;
  auto bak = [&](const Plan& p, uint32_t once) {
    if (p.at - once > son && p.at - once <= su) v.push_back(p);
  };
  for (auto& p : ajKart) bak(p, 0);
  for (auto& p : ajTakvim) {
    bool kart = p.tur == AJ_G;
    for (auto& k : ajKart) kart |= p.kim && p.kim == k.kim;
    if (!kart) bak(p, 600);
  }
  son = su;
  return v;
}
