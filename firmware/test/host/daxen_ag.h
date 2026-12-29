// Daxen'in ağ işleri (sys/zeka.h) sahte bir sunucuyla: hangi hatadan sonra ne denenir, süre sınırı, günlük, sayaç,
// Claude'un notunun sorulması ve okundu bilgisi. Şifreli bağlantı ve HTTP yok; saat her istekte ilerletilir.
struct SahteLive {
  void* c = nullptr;
} live;
static void liveClose() { live.c = nullptr; }
static String idToken = "t", agIz;
static String fbUrl(const char* y) { return String("fb/") + y; }
struct AgYanit {
  int kod;
  uint32_t ms;
  String govde;
  std::function<void()> sirasinda;
};
static std::vector<AgYanit> agSira;  // sıradaki yanıtlar; bitince 200 ve boş gövde
static uint16_t agSure = 0;
static String httpsRequest(const char* yol, const String& url, const String& body, int& kod, const char* = "", const char* = nullptr, const String* = nullptr, uint16_t sure = 12000) {
  int i = url.indexOf("models/");
  agIz += String(yol) + " " + (i >= 0 ? url.substring(i + 7, i + 12) : url) + (i < 0 && body.length() && body.length() < 20 ? "=" + body : String()) + ";";
  agSure = sure;
  if (agSira.empty()) return kod = 200, String();
  AgYanit y = agSira.front();
  agSira.erase(agSira.begin());
  g_ms += y.ms, kod = y.kod;
  if (y.sirasinda) y.sirasinda();
  return y.govde;
}
#include "sys/zeka.h"

static String agSor(std::vector<AgYanit> y, uint32_t bekle = 0) {  // bir soru; hangi modeller denendi
  zkI = ZkIs();
  zkBasla(ZT_SOHBET);
  g_ms += bekle;
  agSira = y, agIz = "";
  zkNetPump();
  CHECK(zkI.d == ZK_GELDI);
  agSira.clear();
  return agIz;
}
static void testAg() {
  group("ağ: hata türleri, yeniden deneme, yedek model, süre, okundu bilgisi");
  setClock(2027, 1, 4, 14, 0);
  g_wifi = true, sdOk = true, netHold = 0;
  zkAnahtarYaz(ornekAnahtar());
  zkMSil();
  zkMEkle(ZM_BEN, "Ne haber");
  memset(zkSay, 0, sizeof zkSay);
  const String G = "POST gemma;", Y = "POST gemin;", iyi = cevapJson("ruh: sakin\nİyi.");
  CHECK(agSor({{200, 3000, iyi}}) == G && zkI.hata == ZH_YOK && zkI.metin.endsWith("İyi.") && agSure == 20000);
  // bağlanamadı ya da koptu: aynı model bir kez daha, sonra dur
  CHECK(agSor({{-1, 8000}, {200, 3000, iyi}}) == G + G && zkI.hata == ZH_YOK);
  CHECK(agSor({{-5, 2000}, {-5, 2000}, {200, 1, iyi}}) == G + G && zkI.hata == ZH_KOPTU && zkI.kod == -5);
  // geç kaldı, sınır, sunucu hatası, boş cevap: yedek model
  for (int k : {-11, 429, 500, 503}) CHECK(agSor({{k, 1000}, {200, 3000, iyi}}) == G + Y && zkI.hata == ZH_YOK);
  CHECK(agSor({{200, 1000, "{\"candidates\":["}, {200, 3000, iyi}}) == G + Y && zkI.hata == ZH_YOK);
  CHECK(agSor({{-11, 20000}, {-11, 20000}, {200, 1, iyi}}) == G + Y && zkI.hata == ZH_GEC);
  // karışık: en çok üç deneme
  CHECK(agSor({{-1, 500}, {-11, 9000}, {200, 3000, iyi}}) == G + G + Y && zkI.hata == ZH_YOK);
  CHECK(agSor({{429, 500}, {-2, 500}, {-2, 500}, {200, 1, iyi}}) == G + Y + Y && zkI.hata == ZH_KOPTU);
  CHECK(agSor({{-1, 500}, {503, 500}, {-1, 500}, {200, 1, iyi}}) == G + G + Y && zkI.hata == ZH_BAGLANTI);
  // ilk denemeden 30 sn sonra yenisi başlamaz; sırada beklenen süre sayılmaz
  CHECK(agSor({{-1, 30000}, {200, 1, iyi}}) == G && zkI.hata == ZH_BAGLANTI);
  CHECK(agSor({{-11, 20000}, {200, 3000, iyi}}, 24000) == G + Y && zkI.hata == ZH_YOK);
  // anahtar, bellek, engel: yeniden denenmez
  CHECK(agSor({{403, 500}, {200, 1, iyi}}) == G && zkI.hata == ZH_ANAHTAR);
  CHECK(agSor({{NET_BELLEK, 1}, {200, 1, iyi}}) == G && zkI.hata == ZH_BELLEK);
  CHECK(agSor({{200, 1, "{\"promptFeedback\":{\"blockReason\":\"SAFETY\"}}"}, {200, 1, iyi}}) == G && zkI.hata == ZH_ENGEL);
  // Wi-Fi gitti ya da oyun açıldı: durur
  CHECK(agSor({{-5, 500, "", [] { g_wifi = false; }}, {200, 1, iyi}}) == G && zkI.hata == ZH_WIFI);
  g_wifi = true;
  CHECK(agSor({{-5, 500, "", [] { netHold = HOLD_GAME; }}, {200, 1, iyi}}) == G && zkI.hata == ZH_KOPTU);
  netHold = 0;
  // sayaç ve ölçüm özeti, günlük satırı
  CHECK(zkSay[ZH_GEC] == 5 && zkSay[ZH_ANAHTAR] == 1 && zkSay[ZH_BELLEK] == 1 && zkSay[ZH_WIFI] == 0);
  CHECK(dkOzet().indexOf("Google denemeleri: " + String(zkSay[ZH_YOK]) + " tamam, 1 bellek, ") > 0 && zkSayYaz().indexOf("5 geç") > 0);
  agSor({{-11, 20000}, {200, 3000, iyi}}, 700);
  String g;
  {
    Lock l;
    for (auto& s : logTail(logRing, 2)) g += s + "\n";
  }
  printf("    %s", g.c_str());
  CHECK(g.indexOf("soru, deneme 1: HTTP -11, 20000 ms, gemma-4-26b-a4b-it, -54 dBm, sırada 700 ms") > 0 && g.indexOf("deneme 2: HTTP 200, 3000 ms, gemini-") > 0);
  CHECK(g.indexOf(ornekAnahtar()) < 0);
  zkI = ZkIs();

  // Claude'un notu: okundu bilgisi yazılır, olmazsa bir dakika sonra; akış taşınca bir kez sorulur
  auto bulut = [&](int kod, const char* govde = "") {
    agIz = "", agSira = {{kod, 100, govde}};
    zkBulutPump();
    agSira.clear();
    return agIz;
  };
  liveOn = true;
  ajYukle();
  ajGonder = zkGonder = false, dkBek = 0, dkSinaGonder = dkCokmeGonder = false, dkBulut = 0;
  for (int i = 0; i < 6; i++) bulut(200, "null");  // birikmiş işler
  zkGonder = false;
  clOkundu = 1798560000, clIste = false;
  CHECK(bulut(503) == "PUT fb/kart/claude=1798560000;" && clOkundu == 1798560000);
  CHECK(bulut(200) == "");  // bir dakika dolmadı
  g_ms += 61000;
  CHECK(bulut(200) == "PUT fb/kart/claude=1798560000;" && !clOkundu && bulut(200) == "");
  zkMSil(), zkGonder = false, clSon = 0;
  clIste = true;
  CHECK(bulut(200, "{\"n\":1798560009,\"y\":\"Ta\\u015fan akı\\u015f\\ntan\"}") == "GET fb/device/claude;" && clN == 1798560009 && clY == "Taşan akış\ntan" && !clIste);
  clN = 0;
  clIste = true;
  CHECK(bulut(200, "null") == "GET fb/device/claude;" && !clN && !clIste);
  clIste = true;
  CHECK(bulut(-1) == "GET fb/device/claude;" && clIste);
  g_ms += 61000;
  CHECK(bulut(200, "{\"n\":5") == "GET fb/device/claude;" && !clN && !clIste);  // yarım yanıt
  // akış kapalıyken takvimle birlikte 15 dakikada bir
  liveOn = false;
  g_ms += 901000;
  CHECK(bulut(200, "null") == "GET fb/device/ajanda;" && clIste && bulut(200, "null") == "GET fb/device/claude;" && !clIste);
  liveOn = true;
  clOkundu = 0, clSon = 0;
  prefs.begin("golge", false), prefs.remove("claude"), prefs.end();
  zkMSil(), zkGonder = false;
}
