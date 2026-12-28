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
// olay: kartın fark ettiği şey, sohbette görünmez; bilgi: "plan eklendi" satırı, modele gitmez
enum : uint8_t { ZM_BEN, ZM_DAXEN, ZM_OLAY, ZM_BILGI };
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
  while (a.length() > 24) a = utf8Pop(a);
  Lock l;
  zkAd = a;
  prefs.begin("golge", false);
  prefs.putString("ad", a);
  prefs.end();
}
static void zkYukle() {
  if (zkYuklu) return;
  zkYuklu = true;
  Lock l;
  prefs.begin("golge", true);
  zkAd = prefs.getString("ad", "");
  zkVar = prefs.getString("anahtar", "").length() > 0;
  prefs.end();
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
    ZkMesaj m{(uint8_t)std::min<int>(ZM_BILGI, l.toInt()), (uint8_t)std::min<int>(ZR_N - 1, l.substring(a + 1, b).toInt()),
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
  String s = t;
  while (s.length() > (unsigned)ZK_BOY) s = utf8Pop(s.substring(0, ZK_BOY + 1));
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
    if (a == "k") m.kim = constrain(d.toInt(), 0, (long)ZM_BILGI);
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
static String zkKart(const String& soru = "") {
  static const char* const G[7] = {"Pazar", "Pazartesi", "Salı", "Çarşamba", "Perşembe", "Cuma", "Cumartesi"};
  String s = "KART: ";
  struct tm t;
  if (localNow(t)) s += "şu an " + ajSaat(time(nullptr)) + ", " + G[t.tm_wday] + ". ";
  else s += "saat bilinmiyor. ";
  s += "Planlar: ";
  std::vector<Plan> v = ajListe();
  if (v.size() > 8) v.resize(8);
  for (size_t i = 0; i < v.size(); i++)
    s += (i ? "; " : "") + String(i + 1) + ") " + (v[i].tur == AJ_G ? ajSaat(v[i].at, "%Y-%m-%d bütün gün") : ajSaat(v[i].at)) + " " + v[i].ad;
  s += v.empty() ? "yok." : ".";
  Lock l;
  zkPlan.swap(v);
  if (zkOlcum && zkKartSorusu(soru)) s += " Kartın ölçümleri: " + zkOlcum() + " Kartla ilgili soruyu yalnız bu ölçümlere göre cevapla.";
  return s;
}
static String zkKisilik() {
  String k = FPSTR(DX_KISILIK);
  Lock l;
  k.replace("{AD}", zkAd.length() ? zkAd : String("Usta"));
  return k;
}
static String zkGovde() {
  String kart, k = zkKisilik();
  {
    Lock l;
    kart = zkM.size() ? zkM.back().t : String();
  }
  kart = zkKart(kart);
  Lock l;
  int n = zkM.size(), i0 = std::max(0, n - ZK_GIDEN);
  while (i0 < n && zkM[i0].kim != ZM_BEN && zkM[i0].kim != ZM_OLAY) i0++;  // ilk söz kullanıcının olmalı
  size_t boy = k.length() + kart.length() + 700;
  for (int i = i0; i < n; i++) boy += zkM[i].t.length() + 80;
  String o;
  o.reserve(boy);
  o += "{\"systemInstruction\":{\"parts\":[{\"text\":\"";
  zkKacis(o, k.c_str());
  k = String();
  o += "\"}]},\"contents\":[";
  for (int i = i0; i < n; i++) {
    const ZkMesaj& m = zkM[i];
    if (m.kim == ZM_BILGI) continue;
    o += i > i0 ? ",{\"role\":\"" : "{\"role\":\"";
    o += m.kim == ZM_DAXEN ? "model" : "user";
    o += "\",\"parts\":[{\"text\":\"";
    if (m.kim == ZM_DAXEN) o += String("ruh: ") + ZR_AD[m.ruh % ZR_N] + "\\n";
    if (i == n - 1 && m.kim != ZM_DAXEN) zkKacis(o, kart.c_str()), o += "\\n";
    if (m.kim == ZM_OLAY) o += "[KART OLAYI] ";
    zkKacis(o, m.t.c_str());
    o += "\"}]}";
  }
  o += "],\"generationConfig\":{\"maxOutputTokens\":";
  o += n && zkM[n - 1].kim == ZM_OLAY ? "120" : "400";
  o += ",\"temperature\":1,\"thinkingConfig\":{\"thinkingLevel\":\"minimal\"}}}";
  return o;
}

// --- Cevap ---
struct ZkEmir {
  bool sil = false;
  int no = 0;       // sil: listedeki sırası (1'den)
  uint32_t at = 0;  // plan
  String ad;
};
// Modelin metni → görünen söz, ruh hali ve gizli satırlar (PLAN|…, SIL|…)
static String zkAyikla(const String& ham, uint8_t& ruh, std::vector<ZkEmir>& emir) {
  String soz;
  ruh = ZR_SAKIN;
  bool ilk = true;
  int a = 0;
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
      e.sil = true;
      e.no = k.substring(k.indexOf('|') + 1).toInt();
      if (e.no > 0) emir.push_back(e);
    } else {
      soz += l + "\n";
    }
  }
  return zkHarf(soz);
}

enum : uint8_t { ZH_YOK, ZH_WIFI, ZH_BELLEK, ZH_BAGLANTI, ZH_ANAHTAR, ZH_SINIR, ZH_SUNUCU, ZH_BOS, ZH_MESGUL, ZH_ENGEL };
static String zkHataYazi(uint8_t h, int kod) {
  switch (h) {
    case ZH_WIFI: return "Wi-Fi bağlı değil";
    case ZH_BELLEK: return "Bellek yetmedi";
    case ZH_BAGLANTI: return "Google'a bağlanılamadı";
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
  if (kod == -2) return ZH_BELLEK;
  if (kod <= 0) return ZH_BAGLANTI;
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
