#pragma once
// Daxen'in sözü: konuşma geçmişi, modele giden istek, gelen cevabın ayıklanması. Ağ isteği sys/zeka.h'de, ekranı
// apps/daxen.h'de. Hazır cümle yoktur: anahtar ya da internet yoksa Daxen susar, kart aynen çalışır.
//
// Anahtar yalnız kartın NVS'inde durur ("golge"/"anahtar"); yedeğe, günlüğe, buluta, ekrana yazılmaz.
#include "ajanda.h"
#include "kisilik.h"

#define ZK_DOSYA "/daxen/sys/sohbet.txt"
#define ZK_ANAHTAR_DOSYA "/anahtar.txt"
static const int ZK_SAKLA = 24, ZK_GIDEN = 8, ZK_BOY = 900, ZK_TOPLAM = 6000;  // saklanan ve modele giden mesaj; mesajın ve hepsinin en çok baytı
// olay: kartın fark ettiği şey, sohbette görünmez; bilgi: "plan eklendi" satırı, modele gitmez; komut: Daxen'in
// çalıştırdığı satır, altında maskelenmiş çıktısı (ikisi de modele gider)
enum : uint8_t { ZM_BEN, ZM_DAXEN, ZM_OLAY, ZM_BILGI, ZM_KOMUT };
enum : uint8_t { ZR_SAKIN, ZR_ALAY, ZR_KEYIF, ZR_KIZGIN, ZR_DUSUNCE, ZR_N };
static const char* const ZR_AD[ZR_N] = {"sakin", "alay", "keyif", "kizgin", "dusunce"};
struct ZkMesaj {
  uint8_t kim, ruh;
  uint32_t at;
  String t;
};
static std::vector<ZkMesaj> zkM;  // eskiden yeniye; Lock ile
static bool zkMYuklu = false, zkYuklu = false;
static volatile bool zkVar = false;       // anahtar kayıtlı
static volatile bool zkGonder = false;    // konuşma buluta yazılacak (kart/sohbet)
static uint16_t zkSur = 0;                // konuşma değişti (sohbet ekranı)
static uint16_t dxUyku = 1320, dxKalk = 420;  // uyku ve kalkış saati, günün dakikası (os/atolye_is.h okur ve yazar)
static String zkAd;                       // Daxen'in seslendiği ad; boşsa "Usta"
static uint32_t clSon = 0;                // Claude'un okunan son notunun numarası (NVS golge/claude)

static String zkKes(String s, unsigned n) {  // en çok n bayt, harf bölünmez
  while (s.length() > n) s = utf8Pop(s.substring(0, n + 1));
  return s;
}

// --- Anahtar ---
static bool zkAnahtarOk(const String& k) {
  for (size_t i = 0; i < k.length(); i++)
    if (!isalnum((uint8_t)k[i]) && k[i] != '_' && k[i] != '-' && k[i] != '.') return false;
  return (k.startsWith("AIza") && k.length() == 39) || (k.startsWith("AQ.") && k.length() >= 23 && k.length() <= 200);
}
static String zkAnahtar() {
  Lock l;
  prefs.begin("golge", true);
  String k = prefs.getString("anahtar", "");
  prefs.end();
  return k;
}
static bool zkAnahtarYaz(const String& k) {  // boş: sil
  Lock l;
  prefs.begin("golge", false);
  if (k.length()) prefs.putString("anahtar", k);
  else prefs.remove("anahtar");
  prefs.end();
  return zkVar = k.length() > 0;
}
static void zkAdYaz(const String& s) {
  String a = s;
  a.trim();
  a = zkKes(a, 24);
  Lock l;
  zkAd = a;
  prefs.begin("golge", false);
  prefs.putString("ad", a);
  prefs.end();
}
static void zkYukle() {  // iki görevden de çağrılır
  if (zkYuklu) return;
  Lock l;
  if (zkYuklu) return;
  prefs.begin("golge", true);
  zkAd = prefs.getString("ad", "");
  zkVar = prefs.getString("anahtar", "").length() > 0;
  clSon = prefs.getUInt("claude", 0);
  prefs.end();
  zkYuklu = true;
}
// SD kökündeki anahtar.txt: okunur, NVS'e yazılır, dosya silinir. 0 dosya yok, 1 kaydedildi, -1 anahtar değil
static int zkAnahtarSd() {
  if (!sdOk || !SD.exists(ZK_ANAHTAR_DOSYA)) return 0;
  File f = SD.open(ZK_ANAHTAR_DOSYA);
  if (!f) return 0;
  String s = f.size() < 1000 ? f.readString() : String();
  f.close();
  s.replace("\xEF\xBB\xBF", "");  // Not Defteri'nin başa koyduğu işaret
  s.trim();
  if (!zkAnahtarOk(s)) return -1;
  zkAnahtarYaz(s);
  SD.remove(ZK_ANAHTAR_DOSYA);
  return 1;
}

// --- Konuşma ---
// Modelin yazdığı işaretler yazı tipindekilere çevrilir, emoji ve biçim işaretleri düşer
static String zkHarf(const String& s) {
  static const char* const D[][2] = {{"“", "\""}, {"”", "\""}, {"„", "\""}, {"«", "\""}, {"»", "\""}, {"‘", "'"}, {"’", "'"}, {"—", "-"}, {"−", "-"},
                                     {"‑", "-"}, {"•", "·"}, {"…", "..."}, {"\xC2\xA0", " "}, {"²", "^2"}, {"³", "^3"}};
  static const char KAL[] = "çÇğĞıİöÖşŞüÜâÂîÎûÛ·°×–";
  String o;
  o.reserve(s.length());
  for (size_t i = 0; i < s.length();) {
    int n = std::min<int>(utf8Len((uint8_t)s[i]), s.length() - i);
    if (n <= 1) {
      char c = s[i++];
      if ((c >= ' ' && c < 127 && c != '*' && c != '#' && c != '`') || c == '\n') o += c;
      continue;
    }
    String h = s.substring(i, i + n);
    i += n;
    bool bul = false;
    for (auto& d : D)
      if (h == d[0]) o += d[1], bul = true;
    if (!bul && strstr(KAL, h.c_str())) o += h;
  }
  while (o.indexOf("\n\n\n") >= 0) o.replace("\n\n\n", "\n\n");
  o.trim();
  return o;
}

static void zkMYaz() {  // SD: her satır kim|ruh|zaman|metin
  zkGonder = true;
  zkSur++;
  if (!sdOk) return;
  if (!SD.exists("/daxen")) SD.mkdir("/daxen");
  if (!SD.exists("/daxen/sys")) SD.mkdir("/daxen/sys");
  File f = SD.open(ZK_DOSYA, FILE_WRITE);
  if (!f) return;
  Lock l;
  for (auto& m : zkM) {
    String t = m.t;
    t.replace("\n", "\x01");
    f.print(String(m.kim) + "|" + String(m.ruh) + "|" + String(m.at) + "|" + t + "\n");
  }
  f.close();
}
static void zkMOku() {
  if (zkMYuklu) return;
  zkMYuklu = true;
  if (!sdOk || !SD.exists(ZK_DOSYA)) return;
  File f = SD.open(ZK_DOSYA);
  if (!f) return;
  std::vector<ZkMesaj> v;
  while (f.available()) {
    String l = f.readStringUntil('\n');
    int a = l.indexOf('|'), b = l.indexOf('|', a + 1), c = l.indexOf('|', b + 1);
    if (a < 0 || b < 0 || c < 0) continue;
    ZkMesaj m{(uint8_t)std::min<int>(ZM_KOMUT, l.toInt()), (uint8_t)std::min<int>(ZR_N - 1, l.substring(a + 1, b).toInt()),
              (uint32_t)strtoul(l.substring(b + 1, c).c_str(), nullptr, 10), l.substring(c + 1)};
    m.t.replace("\x01", "\n");
    if (!m.t.length()) continue;
    v.push_back(m);
    if ((int)v.size() > ZK_SAKLA) v.erase(v.begin());
  }
  f.close();
  Lock l;
  zkM.swap(v);
  zkSur++;
}
static void zkMEkle(uint8_t kim, const String& t, uint8_t ruh = 0) {
  zkMOku();
  String s = zkKes(t, ZK_BOY);
  {
    Lock l;
    zkM.push_back({kim, ruh, timeOk() ? (uint32_t)time(nullptr) : 0, s});
    size_t boy = 0;
    for (auto& m : zkM) boy += m.t.length() + 24;
    while ((int)zkM.size() > ZK_SAKLA || (boy > ZK_TOPLAM && zkM.size() > 1)) boy -= zkM[0].t.length() + 24, zkM.erase(zkM.begin());
  }
  zkMYaz();
}
static void zkMSil() {
  {
    Lock l;
    zkM.clear();
    zkM.shrink_to_fit();
    zkMYuklu = true;
  }
  if (sdOk && SD.exists(ZK_DOSYA)) SD.remove(ZK_DOSYA);
  zkGonder = true;
  zkSur++;
}
// Bulut kopyası (kart/sohbet; device'ın altında değil: canlı akışı şişirmesin)
static String zkBulut() {
  Lock l;
  if (zkM.empty()) return "null";
  String s = "{\"m\":[";
  s.reserve(ZK_TOPLAM + 1200);
  for (auto& m : zkM) {
    if (s.length() > 7) s += ',';
    s += "{\"k\":" + String(m.kim) + ",\"r\":" + String(m.ruh) + ",\"at\":" + String(m.at) + ",\"t\":\"";
    zkKacis(s, m.t.c_str());
    s += "\"}";
  }
  return s + "]}";
}
static void zkBuluttan(const String& json) {  // SD boşsa (yeni kart, silinen SD) konuşma buluttan sürer
  std::vector<ZkMesaj> v;
  int son = -1;
  jsGez(json, [&](const String& y, const String& d) {
    if (!y.startsWith("m.")) return;
    int i = y.substring(2).toInt();
    if (i != son) {
      if ((int)v.size() >= ZK_SAKLA) return;
      son = i;
      v.push_back({ZM_BEN, 0, 0, String()});
    }
    ZkMesaj& m = v.back();
    String a = y.substring(y.lastIndexOf('.') + 1);
    if (a == "k") m.kim = constrain(d.toInt(), 0, (long)ZM_KOMUT);
    else if (a == "r") m.ruh = constrain(d.toInt(), 0, (long)ZR_N - 1);
    else if (a == "at") m.at = strtoul(d.c_str(), nullptr, 10);
    else if (a == "t") m.t = d.substring(0, ZK_BOY);
  });
  for (size_t i = 0; i < v.size();)
    if (!v[i].t.length()) v.erase(v.begin() + i);
    else i++;
  Lock l;
  if (!zkM.empty() || v.empty()) return;
  zkM.swap(v);
  zkSur++;
}

// --- Claude'un notu (device/claude → sohbet → kart/claude; docs/firebase.md) ---
// Ağ görevi notu tek yuvaya koyar, kabuk meşgul değilken alır (os/soz.h clTick)
static const unsigned CL_BOY = 400;
static volatile uint32_t clN = 0;       // bekleyen notun numarası, 0 yok; metniyle birlikte Lock ile
static String clY;
static volatile uint32_t clOkundu = 0;  // buluta yazılacak: okunan notun numarası
static volatile bool clIste = false;    // canlı akış taştı ya da kapalı: not ayrıca sorulur
static bool clDe = false;               // Daxen'in şu anki sözü o nota: cevabındaki gizli satırlar çalışmaz
static void clGeldi(uint32_t n, const String& y) {
  if (!n || !y.length()) return;
  zkYukle();
  Lock l;
  if (n == clSon) clOkundu = n;  // zaten söylendi: yalnız okundu bilgisi yeniden gider
  else clY = zkKes(y, CL_BOY), clN = n;
}

// --- İstek ---
static std::vector<Plan> zkPlan;  // isteğe giren planlar: "SIL|2" bu listenin ikincisidir
static String (*zkOlcum)() = nullptr;  // kart doktoru: ölçüm özeti (os/doktor.h)
static bool zkKartSorusu(const String& s) {  // kartın kendisi soruluyor: ölçüm özeti de gider
  static const char* const K[] = {"kasıyo", "kasma", "kasti", "kastı", "donuyo", "dondu", "takıl", "yavaş", "bellek", "RAM", "ram ", "wifi", "wi-fi", "Wi-Fi",
                                  "Wifi", "internet", "çöktü", "çöküy", "yeniden başla", "ölç", "hızın", "fps", "FPS", "kartın dur", "kart nasıl", "SD kart"};
  for (auto k : K)
    if (s.indexOf(k) >= 0) return true;
  return false;
}
static String zkIsler(int cok);  // apps/komut.h: bitmemiş yapılacaklar
static String zkKart(const String& soru = "") {
  static const char* const G[7] = {"Pazar", "Pazartesi", "Salı", "Çarşamba", "Perşembe", "Cuma", "Cumartesi"};
  String s = "KART: ";
  struct tm t;
  if (localNow(t)) s += "şu an " + ajSaat(time(nullptr)) + ", " + G[t.tm_wday] + ". ";
  else s += "saat bilinmiyor. ";
  s += "Planlar: ";
  std::vector<Plan> v = ajListe(true);
  if (v.size() > 8) v.resize(8);
  for (size_t i = 0; i < v.size(); i++)
    s += (i ? "; " : "") + String(i + 1) + ") " + (v[i].tur == AJ_G ? ajSaat(v[i].at, "%Y-%m-%d bütün gün") : ajSaat(v[i].at)) + " " + v[i].ad + ajDurum(v[i]);
  s += v.empty() ? "yok." : ".";
  String is = zkIsler(8);
  if (is.length()) s += " Yapılacaklar: " + is + ".";
  Lock l;
  zkPlan.swap(v);
  if (zkOlcum && zkKartSorusu(soru)) s += " Kartın ölçümleri: " + zkOlcum() + " Kartla ilgili soruyu yalnız bu ölçümlere göre cevapla.";
  return s;
}
static String zkKisilik(bool eller) {
  String k = FPSTR(DX_KISILIK);
  if (eller) k += FPSTR(DX_ELLER);
  Lock l;
  k.replace("{AD}", zkAd.length() ? zkAd : String("Usta"));
  return k;
}
// Komut çıktısı modele gitmeden: bilinen adlar (ağlar, e-posta), IP, MAC ve anahtara benzeyen uzun diziler düşer
static String zkMaske(const String& s, const std::vector<String>& gizli) {
  String o = s, r;
  for (auto& g : gizli)
    if (g.length() > 1) o.replace(g, "[gizli]");
  r.reserve(o.length());
  auto kelime = [](char c) { return isalnum((uint8_t)c) || c == '.' || c == ':' || c == '-' || c == '_'; };
  for (int i = 0; i < (int)o.length();) {
    if (!kelime(o[i])) {
      r += o[i++];
      continue;
    }
    int j = i, x[6], n = 0;
    bool sayi = false;
    while (j < (int)o.length() && kelime(o[j])) sayi |= isdigit((uint8_t)o[j++]) != 0;
    String w = o.substring(i, j);
    i = j;
    if (sscanf(w.c_str(), "%2x%*1[:-]%2x%*1[:-]%2x%*1[:-]%2x%*1[:-]%2x%*1[:-]%2x%n", (unsigned*)x, (unsigned*)x + 1, (unsigned*)x + 2, (unsigned*)x + 3,
               (unsigned*)x + 4, (unsigned*)x + 5, &n) == 6 && n >= 11)
      r += "[mac]" + w.substring(n);
    else if (n = 0, sscanf(w.c_str(), "%3d.%3d.%3d.%3d%n", x, x + 1, x + 2, x + 3, &n) == 4 && n >= 7)
      r += "[ip]" + w.substring(n);
    else r += sayi && w.length() >= 30 ? String("[gizli]") : w;
  }
  return r;
}
static const int ZK_TUR = 3;  // bir soruda komut çıktısı en çok kaç kez modele döner
static uint8_t zkTurN = 0;
static String zkGovde() {
  String kart;
  bool olay;
  {
    Lock l;
    kart = zkM.size() && zkM.back().kim == ZM_BEN ? zkM.back().t : String();
    olay = zkM.size() && zkM.back().kim == ZM_OLAY;
  }
  String k = zkKisilik(!olay);
  kart = zkKart(kart);
  Lock l;
  int n = zkM.size(), son = n - 1, i0 = n, say = 0;
  size_t gecmis = 0;
  auto soz = [](const ZkMesaj& m) { return m.kim == ZM_BEN || m.kim == ZM_OLAY; };
  while (son > 0 && !soz(zkM[son])) son--;  // son soru ve ardındakiler her durumda gider
  while (i0 > 0 && (i0 > son || (say < ZK_GIDEN && gecmis < 4500))) {
    i0--;
    if (zkM[i0].kim < ZM_BILGI) say++;
    gecmis += zkM[i0].t.length() + 80;
  }
  while (i0 < son && !soz(zkM[i0])) i0++;  // ilk söz kullanıcının olmalı
  String o;
  o.reserve(k.length() + kart.length() + 900 + gecmis);
  o += "{\"systemInstruction\":{\"parts\":[{\"text\":\"";
  zkKacis(o, k.c_str());
  k = String();
  o += "\"}]},\"contents\":[";
  uint8_t rol = 0;  // açık olan konuşma parçası: 1 kullanıcı, 2 model. Art arda gelenler birleşir
  auto ac = [&](uint8_t r) {
    if (rol == r) {
      o += "\\n";
      return;
    }
    o += rol ? "\"}]},{\"role\":\"" : "{\"role\":\"";
    o += r == 2 ? "model" : "user";
    o += "\",\"parts\":[{\"text\":\"";
    rol = r;
  };
  for (int i = i0; i < n; i++) {
    const ZkMesaj& m = zkM[i];
    if (m.kim == ZM_BILGI) continue;
    if (m.kim == ZM_DAXEN) {
      ac(2);
      o += String("ruh: ") + ZR_AD[m.ruh % ZR_N] + "\\n";
      zkKacis(o, m.t.c_str());
    } else if (m.kim == ZM_KOMUT) {  // komutlar modelin sözü, çıktıları kullanıcının
      int j = i;
      bool yeni = rol != 2;
      ac(2);
      if (yeni) o += "ruh: sakin\\n";
      for (; j < n && zkM[j].kim >= ZM_BILGI; j++)
        if (zkM[j].kim == ZM_KOMUT) o += j > i ? "\\nKOMUT|" : "KOMUT|", zkKacis(o, zkM[j].t.substring(0, zkM[j].t.indexOf('\n')).c_str());
      ac(1);
      if (j == n) zkKacis(o, kart.c_str()), o += "\\n";
      o += "[TERMİNAL]";
      for (int q = i; q < j; q++)
        if (zkM[q].kim == ZM_KOMUT) o += "\\n> ", zkKacis(o, zkM[q].t.c_str());
      if (j == n && zkTurN >= ZK_TUR) o += "\\nBaşka komut çalışmaz, sözünü söyle.";
      i = j - 1;
    } else {
      ac(1);
      if (i == n - 1) zkKacis(o, kart.c_str()), o += "\\n";
      if (m.kim == ZM_OLAY) o += "[KART OLAYI] ";
      zkKacis(o, m.t.c_str());
    }
  }
  o += rol ? "\"}]}],\"generationConfig\":{\"maxOutputTokens\":" : "],\"generationConfig\":{\"maxOutputTokens\":";
  o += olay && !clDe ? "120" : "300";  // kısa cevap erken biter, süre sınırına takılmaz
  o += ",\"temperature\":1,\"thinkingConfig\":{\"thinkingLevel\":\"minimal\"}}}";
  return o;
}

// --- Cevap ---
enum : uint8_t { ZE_PLAN, ZE_SIL, ZE_KOMUT };
struct ZkEmir {
  uint8_t tur = ZE_PLAN;
  int no = 0;       // sil: listedeki sırası (1'den)
  uint32_t at = 0;  // plan
  String ad;        // planın adı ya da komut satırı
};
// Modelin metni → görünen söz, ruh hali ve gizli satırlar (PLAN|…, SIL|…, KOMUT|…)
static String zkAyikla(const String& ham, uint8_t& ruh, std::vector<ZkEmir>& emir) {
  String soz;
  ruh = ZR_SAKIN;
  bool ilk = true;
  int a = 0, komut = 0;
  while (a <= (int)ham.length()) {
    int b = ham.indexOf('\n', a);
    if (b < 0) b = ham.length();
    String l = ham.substring(a, b), k;
    a = b + 1;
    l.replace("\r", "");
    k = l;
    k.replace("*", ""), k.replace("`", "");
    k.trim();
    if (!k.length() && ilk) continue;
    String kk = k;
    kk.toLowerCase();
    if (ilk && kk.startsWith("ruh")) {
      ilk = false;
      int i = 3;
      while (i < (int)k.length() && (k[i] == ' ' || k[i] == ':')) i++;
      int j = i;
      while (j < (int)k.length() && (uint8_t)k[j] > ' ' && k[j] != '.' && k[j] != ',') j++;
      String r = kk.substring(i, j);
      r.replace("ı", "i"), r.replace("ş", "s"), r.replace("ü", "u");
      for (int q = 0; q < ZR_N; q++)
        if (r == ZR_AD[q]) ruh = q;
      while (j < (int)k.length() && (k[j] == ' ' || k[j] == '.' || k[j] == ',')) j++;
      if (j < (int)k.length()) soz += k.substring(j) + "\n";  // söz aynı satırda sürüyor
      continue;
    }
    ilk = false;
    bool plan = k.startsWith("PLAN|"), sil = k.startsWith("SIL|") || k.startsWith("SİL|");
    if (plan) {
      int p = k.indexOf('|', 5);
      ZkEmir e;
      String z = p > 0 ? k.substring(5, p) : k.substring(5);
      z.trim();
      z.replace("T", " ");
      e.at = ajCoz(z);
      e.ad = p > 0 ? ajAd(zkHarf(k.substring(p + 1))) : String();
      if (e.at && e.ad.length()) emir.push_back(e);
    } else if (sil) {
      ZkEmir e;
      e.tur = ZE_SIL;
      e.no = k.substring(k.indexOf('|') + 1).toInt();
      if (e.no > 0) emir.push_back(e);
    } else if (k.startsWith("KOMUT|") || k.startsWith("KOMUT:")) {
      ZkEmir e;
      e.tur = ZE_KOMUT;
      e.ad = zkHarf(k.substring(6));
      if (e.ad.startsWith(">")) e.ad = e.ad.substring(1);
      e.ad.trim();
      if (e.ad.length() && e.ad.length() <= 200 && ++komut <= 3) emir.push_back(e);
    } else {
      soz += l + "\n";
    }
  }
  return zkHarf(soz);
}

enum : uint8_t { ZH_YOK, ZH_WIFI, ZH_BELLEK, ZH_BAGLANTI, ZH_ANAHTAR, ZH_SINIR, ZH_SUNUCU, ZH_BOS, ZH_MESGUL, ZH_ENGEL, ZH_GEC, ZH_KOPTU, ZH_N };
static const int NET_BELLEK = -20;  // sys/net.h httpsRequest: bellek yetmedi. -1…-11 HTTPClient'ın kendi kodları
static String zkHataYazi(uint8_t h, int kod) {
  switch (h) {
    case ZH_WIFI: return "Wi-Fi bağlı değil";
    case ZH_BELLEK: return "Bellek yetmedi";
    case ZH_BAGLANTI: return "Google'a bağlanılamadı";
    case ZH_GEC: return "Google geç kaldı";
    case ZH_KOPTU: return "Bağlantı koptu (" + String(kod) + ")";
    case ZH_ANAHTAR: return "Anahtar kabul edilmedi";
    case ZH_SINIR: return "Ücretsiz sınır doldu";
    case ZH_SUNUCU: return "Google yanıt vermedi (" + String(kod) + ")";
    case ZH_BOS: return "Cevap boş geldi";
    case ZH_ENGEL: return "Google buna cevap vermedi";
    case ZH_MESGUL: return "Kart meşguldü";
  }
  return "";
}
// Sunucunun yanıtı → modelin metni ya da hatanın türü. Yanıt gövdesi günlüğe yazılmaz
static uint8_t zkYanit(int kod, const String& body, String& metin) {
  metin = "";
  if (kod == NET_BELLEK || kod == -8) return ZH_BELLEK;
  if (kod == -11) return ZH_GEC;  // bağlandı, soru gitti, süresinde cevap gelmedi
  if (kod <= 0) return kod < -1 ? ZH_KOPTU : ZH_BAGLANTI;
  String hata, son, engel, parca;
  bool dusunce = false;
  auto bitir = [&]() {  // bir parça tamam: düşünme parçaları görünmez
    if (!dusunce) metin += parca;
    parca = "", dusunce = false;
  };
  String onceki;
  bool ok = jsGez(body, [&](const String& y, const String& d) {
    if (y.startsWith("candidates.0.content.parts.")) {
      int n = y.lastIndexOf('.');
      if (y.substring(0, n) != onceki) bitir(), onceki = y.substring(0, n);
      if (y.endsWith(".text")) parca = d;
      else if (y.endsWith(".thought")) dusunce = d == "true";
    } else if (y == "candidates.0.finishReason") son = d;
    else if (y == "promptFeedback.blockReason") engel = d;
    else if (y == "error.message") hata = d;
  });
  bitir();
  if (kod != 200) {
    hata.toLowerCase();
    if (kod == 401 || kod == 403 || (kod == 400 && hata.indexOf("api key") >= 0)) return ZH_ANAHTAR;
    return kod == 429 ? ZH_SINIR : ZH_SUNUCU;
  }
  if (!ok) return metin = "", ZH_BOS;
  if (son == "MAX_TOKENS") {  // yarım kalan son cümle atılır
    int k = std::max(std::max(metin.lastIndexOf('.'), metin.lastIndexOf('!')), metin.lastIndexOf('?'));
    if (k > (int)metin.length() / 3) metin = metin.substring(0, k + 1);
  }
  String t = metin;
  t.trim();
  if (t.length()) return ZH_YOK;
  return engel.length() || son == "SAFETY" || son == "PROHIBITED_CONTENT" ? ZH_ENGEL : ZH_BOS;
}

// Bir denemeden sonra ne yapılır (sys/zeka.h zkNetPump): dur, aynı modeli bir kez daha dene, yedek modele geç
enum : uint8_t { ZD_DUR, ZD_AYNI, ZD_YEDEK };
static const int ZK_DENEME = 3;                 // bir soruda en çok
static const uint32_t ZK_DENEME_SURE = 30000;   // ilk denemeden bu kadar sonra yenisi başlamaz (ms)
static uint8_t zkSonraki(uint8_t hata, int n, bool ayni, bool yedekte, uint32_t gecen) {
  if (n >= ZK_DENEME || gecen >= ZK_DENEME_SURE) return ZD_DUR;
  if (hata == ZH_BAGLANTI || hata == ZH_KOPTU) return ayni ? ZD_DUR : ZD_AYNI;
  if (hata == ZH_GEC || hata == ZH_SINIR || hata == ZH_SUNUCU || hata == ZH_BOS) return yedekte ? ZD_DUR : ZD_YEDEK;
  return ZD_DUR;
}
static uint16_t zkSay[ZH_N];  // açılıştan beri denemelerin sonucu (ağ görevi yazar)
static String zkSayYaz() {
  static const char* const AD[ZH_N] = {"tamam", "", "bellek", "bağlanamadı", "anahtar", "sınır", "sunucu", "boş", "", "engel", "geç", "koptu"};
  String s;
  for (int i = 0; i < ZH_N; i++)
    if (zkSay[i]) s += (s.length() ? ", " : "") + String(zkSay[i]) + " " + AD[i];
  return s;
}

// --- Arayüz ile ağ görevi arasındaki iş ---
enum : uint8_t { ZK_BOS, ZK_BEKLER, ZK_GIDIYOR, ZK_GELDI };
enum : uint8_t { ZT_SOHBET, ZT_OLAY, ZT_SINA };  // sına: yalnız anahtarı dener
struct ZkIs {
  volatile uint8_t d = ZK_BOS;
  uint8_t tur = ZT_SOHBET, hata = ZH_YOK;
  int kod = 0;
  uint32_t bas = 0, sure = 0;  // başladığı an, cevabın süresi (ms)
  String metin;
};
static ZkIs zkI;  // metin: Lock ile
static uint32_t zkSonSure = 0;  // ölçüm: son cevap kaç ms sürdü
static bool zkBasla(uint8_t tur) {
  if (zkI.d != ZK_BOS) return false;
  zkI.tur = tur, zkI.hata = ZH_YOK, zkI.kod = 0, zkI.bas = millis();
  zkI.d = ZK_BEKLER;
  return true;
}
