#pragma once
// Ortak plan (docs/firebase.md "device/plan"). Planların sahibi telefonun takvimidir: 7 gün device/ajanda ile gelir,
// SD'de saklanır, internetsiz de hatırlatılır. Kartta eklenen plan NVS'te ("golge"/"plan") ve device/plan'da bekler;
// telefon takvime yazıp ajandada numarasıyla ("k") geri bildirince karttaki bekleyen kayıt düşer. Kartta silinen
// numaralı plan "silindi" diye yazılır, telefon takvimden siler. Telefon uygulaması yoksa plan yalnız kartta yaşar.

#include "jsmini.h"

#define AJ_DOSYA "/daxen/sys/ajanda.json"
static const int AJ_KART = 12, AJ_TAKVIM = 40;
enum : uint8_t { AJ_K, AJ_T, AJ_G, AJ_S };  // kartta bekliyor, takvimden, takvimden (bütün gün), kartta silindi
struct Plan {
  uint32_t at = 0;  // Unix saniyesi
  uint8_t tur = AJ_K;
  uint16_t kim = 0;  // kartta eklenenin numarası; takvimde açılmış etkinlikte 0
  String ad;
  bool bitti = false;  // yalnız ajListe doldurur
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
  for (auto& p : ajKart) s += String(p.at) + "|" + String(p.kim) + (p.tur == AJ_S ? "|1|" : "|0|") + p.ad + "\n";
  prefs.begin("golge", false);
  prefs.putString("plan", s);
  prefs.end();
  ajGonder = true;
}
// "Bitirildi" işareti yalnız karttadır (NVS "golge"/"bitti"): zamanın ve adın özeti, plan takvime geçince de tutar
static std::vector<uint32_t> ajBitik;
static uint32_t ajOz(const Plan& p) {
  uint32_t h = 2166136261u ^ p.at;
  for (size_t i = 0; i < p.ad.length(); i++) h = (h ^ (uint8_t)p.ad[i]) * 16777619u;
  return h;
}
static bool ajBittiMi(const Plan& p) { return std::find(ajBitik.begin(), ajBitik.end(), ajOz(p)) != ajBitik.end(); }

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
  bool dustu = false;
  for (size_t i = 0; i < ajKart.size();) {
    bool var = false;
    for (size_t j = 0; j < v.size();) {
      if (v[j].kim != ajKart[i].kim) {
        j++;
      } else if (ajKart[i].tur == AJ_S) {
        v.erase(v.begin() + j);  // telefon henüz silmedi
      } else {
        var = true, j++;
      }
    }
    if (var) ajKart.erase(ajKart.begin() + i), dustu = true;
    else i++;
  }
  if (dustu) ajKaydet();
  ajTakvim.swap(v);
  ajTamam = true;
  return true;
}
static void ajTakvimBitti() {  // telefonda paylaşım kapatıldı: takvim gider, kartta eklenmiş olanlar kartta kalır
  Lock l;
  bool geldi = false;
  for (auto& p : ajTakvim)
    if (p.kim) p.tur = AJ_K, ajKart.push_back(p), geldi = true;
  ajTakvim.clear();
  ajTamam = false;
  if (geldi) ajKaydet();
}
static void ajYukle() {
  if (ajYuklu) return;
  Lock l;
  if (ajYuklu) return;
  prefs.begin("golge", true);
  String s = prefs.getString("plan", "");
  ajBitik.resize(std::min<size_t>(prefs.getBytesLength("bitti") / 4, 32));
  if (ajBitik.size()) prefs.getBytes("bitti", ajBitik.data(), ajBitik.size() * 4);
  prefs.end();
  int a = 0;
  while (a < (int)s.length()) {
    int b = s.indexOf('\n', a);
    if (b < 0) b = s.length();
    String r = s.substring(a, b);
    a = b + 1;
    int i = r.indexOf('|'), j = r.indexOf('|', i + 1);
    if (i < 0 || j < 0 || r[j + 1] == 0 || r[j + 2] != '|') continue;
    Plan p;
    p.at = strtoul(r.c_str(), nullptr, 10), p.kim = r.substring(i + 1, j).toInt(), p.ad = r.substring(j + 3);
    if (r[j + 1] == '1') p.tur = AJ_S;
    if (p.at && p.kim && p.ad.length()) ajKart.push_back(p);
  }
  if (sdOk && SD.exists(AJ_DOSYA)) {
    File f = SD.open(AJ_DOSYA);
    if (f && f.size() < 8000) ajTakvimOku(f.readString());
    if (f) f.close();
  }
  ajYuklu = true;
}

// Gelecek planlar, zamana göre. Bütün günlük takvim kayıtları o gün bitene kadar görünür. gecen: bugün vakti geçenler de
static std::vector<Plan> ajListe(bool gecen = false) {
  ajYukle();
  uint32_t su = timeOk() ? (uint32_t)time(nullptr) : 0;
  if (gecen && su) {
    time_t t = su;
    struct tm m;
    localtime_r(&t, &m);
    su -= m.tm_hour * 3600 + m.tm_min * 60 + m.tm_sec + 1;
  }
  std::vector<Plan> v;
  Lock l;
  for (auto& p : ajKart)
    if (p.at > su && p.tur == AJ_K) v.push_back(p);
  for (auto& p : ajTakvim)
    if (p.at + (p.tur == AJ_G ? 86400 : 0) > su + (gecen && p.tur == AJ_G ? 1 : 0)) v.push_back(p);
  for (auto& p : v) p.bitti = ajBittiMi(p);
  for (size_t i = 1; i < v.size(); i++)  // araya sokarak sırala: liste kısa, std::stable_sort ~3 KB flaş
    for (size_t j = i; j && v[j].at < v[j - 1].at; j--) std::swap(v[j], v[j - 1]);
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

static String ajDurum(const Plan& p) {
  return p.bitti ? " (bitti)" : p.tur != AJ_G && timeOk() && p.at <= (uint32_t)time(nullptr) ? " (vakti geçti)" : "";
}
static void ajBitir(const Plan& q, bool b = true) {
  Lock l;
  std::vector<uint32_t> v;  // listeden düşenler unutulur
  for (auto* L : {&ajKart, &ajTakvim})
    for (auto& p : *L)
      if (ajBittiMi(p) && ajOz(p) != ajOz(q)) v.push_back(ajOz(p));
  if (b) v.push_back(ajOz(q));
  if (v.size() > 32) v.erase(v.begin(), v.end() - 32);
  ajBitik.swap(v);
  prefs.begin("golge", false);
  if (ajBitik.size()) prefs.putBytes("bitti", ajBitik.data(), ajBitik.size() * 4);
  else prefs.remove("bitti");
  prefs.end();
}
// false: geçmişte, yer yok ya da ad boş
static bool ajEkle(uint32_t at, const String& ad) {
  ajYukle();
  String a = ajAd(ad);
  if (!timeOk() || at <= (uint32_t)time(nullptr) || !a.length()) return false;
  Lock l;
  uint32_t su = time(nullptr);
  for (size_t i = 0; i < ajKart.size();)
    if (ajKart[i].at + (ajKart[i].tur == AJ_S ? 0 : 86400) < su) ajKart.erase(ajKart.begin() + i);  // bir günden eskiler
    else i++;
  int n12 = 0;
  for (auto& p : ajKart) {
    if (p.tur != AJ_K) continue;
    if (p.at == at && p.ad == a) return true;  // aynısı var
    n12++;
  }
  for (auto& p : ajTakvim)
    if (p.at == at && p.ad == a) return true;
  if (n12 >= AJ_KART) return false;
  prefs.begin("golge", false);  // numara hiç yeniden kullanılmaz: telefon eşleştirmeyi onunla yapar
  uint16_t n = prefs.getUShort("planno", 0) + 1;
  prefs.putUShort("planno", n ? n : 1);
  prefs.end();
  Plan p;
  p.at = at, p.kim = n ? n : 1, p.ad = a;
  if (ajBittiMi(p)) ajBitir(p, false);  // aynısı daha önce bitirilip silinmişti
  ajKart.push_back(p);
  ajKaydet();
  return true;
}
// Yalnız karttan eklenmiş plan silinir; takvimde açılmış etkinlik telefondan silinir (yanlış anlaşılan bir söz
// randevuyu götürmesin). Silinen, vakti geçene kadar "silindi" diye durur: telefon görünce takvimden siler
static bool ajSil(const Plan& q) {
  if (!q.kim) return false;
  Lock l;
  bool var = false;
  auto cik = [&](std::vector<Plan>& v) {
    for (size_t i = 0; i < v.size();)
      if (v[i].kim == q.kim && v[i].tur != AJ_S) v.erase(v.begin() + i), var = true;
      else i++;
  };
  cik(ajKart), cik(ajTakvim);
  if (!var) return false;
  int s = 0, ilk = -1;
  for (int i = 0; i < (int)ajKart.size(); i++)
    if (ajKart[i].tur == AJ_S) s++, ilk = ilk < 0 ? i : ilk;
  if (s >= AJ_KART) ajKart.erase(ajKart.begin() + ilk);
  Plan p = q;
  p.tur = AJ_S;
  ajKart.push_back(p);
  ajKaydet();
  return true;
}
// device/plan: {"k<numara>":{"t":ms,"a":"ad"[,"s":1]}}, s: silindi; boşsa null
static String ajBulut() {
  Lock l;
  if (ajKart.empty()) return "null";
  String s = "{";
  for (auto& p : ajKart) {
    s += (s.length() > 1 ? ",\"k" : "\"k") + String(p.kim) + "\":{\"t\":" + String(p.at) + "000,\"a\":\"";
    zkKacis(s, p.ad.c_str());
    s += p.tur == AJ_S ? "\",\"s\":1}" : "\"}";
  }
  return s + "}";
}

// Hatırlatma: karttan eklenmiş olan vaktinde, takvimdeki 10 dakika önce, bütün günlükler hatırlatılmaz. son: geçen
// denetimin anı; saat atlarsa (elle ayar, uzun bir iş) en çok 10 dakika geriye bakılır
static std::vector<Plan> ajVakti(uint32_t& son, uint32_t su) {
  std::vector<Plan> v;
  if (!son || son > su) son = su - 1;
  if (su - son > 600) son = su - 600;
  Lock l;
  auto bak = [&](const Plan& p) {
    uint32_t t = p.at - (p.kim ? 0 : 600);
    if (p.tur != AJ_G && p.tur != AJ_S && t > son && t <= su && !ajBittiMi(p)) v.push_back(p);
  };
  for (auto& p : ajKart) bak(p);
  for (auto& p : ajTakvim) bak(p);
  son = su;
  return v;
}

// Elle plan: "29.12 18:30 Dişçi", "18:30 Dişçi" (bugün, geçtiyse yarın), "yarın 9:00 Dişçi", "2026-12-29 18:30 Dişçi"
static uint32_t ajElle(const String& s, String& ad) {
  struct tm t;
  if (!localNow(t)) return 0;
  String r = s;
  r.trim();
  if (uint32_t tam = ajCoz(r.substring(0, 16))) {
    ad = ajAd(r.substring(16));
    return ad.length() ? tam : 0;
  }
  int g = t.tm_mday, a = t.tm_mon + 1, sa, dk, n = 0;
  bool gunVar = false;
  String k = r.substring(0, 6);
  if (k.startsWith("yarın") || k.startsWith("Yarın")) {
    time_t y = time(nullptr) + 86400;
    struct tm q;
    localtime_r(&y, &q);
    t.tm_year = q.tm_year, g = q.tm_mday, a = q.tm_mon + 1, gunVar = true;
    r = r.substring(6);
  } else if (sscanf(r.c_str(), "%d.%d%n", &g, &a, &n) == 2 && r.length() > (unsigned)n && r[n] == ' ') {
    gunVar = true;
    if (a < t.tm_mon + 1 || (a == t.tm_mon + 1 && g < t.tm_mday)) t.tm_year++;  // geçen bir gün: seneye
    r = r.substring(n);
  } else {
    g = t.tm_mday, a = t.tm_mon + 1;
  }
  r.trim();
  n = 0;
  if (sscanf(r.c_str(), "%d:%d%n", &sa, &dk, &n) != 2 || g < 1 || g > 31 || a < 1 || a > 12 || sa < 0 || sa > 23 || dk < 0 || dk > 59) return 0;
  char b[24];
  snprintf(b, sizeof b, "%04d-%02d-%02d %02d:%02d", t.tm_year + 1900, a, g, sa, dk);
  uint32_t at = ajCoz(b);
  if (at && !gunVar && at <= (uint32_t)time(nullptr)) at += 86400;
  ad = ajAd(r.substring(n));
  return ad.length() ? at : 0;
}
