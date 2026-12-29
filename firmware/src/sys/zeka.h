#pragma once
// DAXEN VANE sistem katmanı · Daxen'in ağ işleri: soru doğrudan Google'a gider (core/zeka.h isteği kurar), konuşma,
// planlar ve ölçümler Firebase'de durur (docs/daxen/plan.md "Beyin"). main.cpp'den net.h'den sonra eklenir;
// işler ağ görevinde yapılır.

// Asıl model, olmazsa yedek. İkisi de ücretsiz uçta; sınırlar garanti değil
static const char* const ZK_MODEL[] = {"gemma-4-26b-a4b-it", "gemini-3.5-flash-lite"};
#define ZK_ADRES "https://generativelanguage.googleapis.com/v1beta/models/"

static void zkBitir(uint8_t hata, int kod, const String& metin) {
  {
    Lock l;
    zkI.metin = metin;
  }
  zkI.hata = hata, zkI.kod = kod, zkI.sure = millis() - zkI.bas;
  zkI.d = ZK_GELDI;
}

static void zkNetPump() {
  if (zkI.d != ZK_BEKLER || (netHold & HOLD_GAME)) return;
  zkI.d = ZK_GIDIYOR;
  netPhase = "Daxen";
  String anahtar = zkAnahtar();
  if (!anahtar.length()) return zkBitir(ZH_ANAHTAR, 0, "");
  bool sina = zkI.tur == ZT_SINA, ayni = false;
  String govde = sina ? String() : zkGovde(), metin;
  const uint32_t t0 = millis(), sira = t0 - zkI.bas;  // soru ağ görevini bu kadar bekledi
  int kod = 0, m = 0;
  uint8_t hata;
  for (int n = 1;; n++) {  // hangi hatadan sonra ne denenir: core/zeka.h zkSonraki
    // Şifreli bağlantı tek parça ~38 KB ister: yetmiyorsa bulutun canlı akışı kapanır, sonra kendiliğinden açılır
    if (live.c && ESP.getMaxAllocHeap() < 48000) {
      liveClose();
      vTaskDelay(pdMS_TO_TICKS(50));
    }
    uint32_t t1 = millis();
    String r = httpsRequest(sina ? "GET" : "POST", String(ZK_ADRES) + ZK_MODEL[m] + (sina ? "" : ":generateContent"), govde, kod, "application/json",
                            "x-goog-api-key", &anahtar, 20000);
    hata = sina && kod == 200 ? (uint8_t)ZH_YOK : zkYanit(kod, r, metin);
    zkSay[hata]++;
    sysLog("daxen", String(sina ? "anahtar denemesi " : "soru, deneme ") + String(n) + ": HTTP " + String(kod) + ", " + String(millis() - t1) + " ms, " +
                        ZK_MODEL[m] + ", " + String(wifiRssi()) + " dBm, sırada " + String(sira) + " ms");
    uint8_t s = zkSonraki(hata, n, ayni, m > 0, millis() - t0);
    if (s == ZD_DUR || (netHold & HOLD_GAME)) break;
    ayni = s == ZD_AYNI;
    if (ayni) vTaskDelay(pdMS_TO_TICKS(700));  // bağlantı toparlansın
    else m = 1;
    if (!wifiConnected()) {
      hata = ZH_WIFI;
      break;
    }
  }
  zkBitir(hata, kod, metin);
}

// --- Ortak hafıza (Firebase) ---
static void ajAjandaGeldi(const String& json) {  // telefonun takvimi: bellekte ve SD'de
  static uint32_t son = 0;
  ajYukle();
  if (json == "null") {  // telefonda paylaşım kapalı
    if (!ajTamam) return;
    ajTakvimBitti();
    son = 0;
    if (sdOk) SD.remove(AJ_DOSYA);
    dataDirty = true;
    return;
  }
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < json.length(); i++) h = (h ^ (uint8_t)json[i]) * 16777619u;
  if (h == son || !ajTakvimOku(json)) return;
  son = h;
  if (sdOk) {
    if (!SD.exists("/daxen")) SD.mkdir("/daxen");
    if (!SD.exists("/daxen/sys")) SD.mkdir("/daxen/sys");
    File f = SD.open(AJ_DOSYA, FILE_WRITE);
    if (f) f.print(json), f.close();
  }
  dataDirty = true;
}
static void zkBulutPump() {
  static uint32_t sonra = 0, ajandaAt = 0;
  static bool sordu = false;
  int kod = 0;
  if (dkBulut == 1) {  // Kendini sına: küçük bir okuma ne kadar sürüyor
    uint32_t t0 = millis();
    httpsRequest("GET", fbUrl("device/timer/rev"), "", kod);
    dkBulutMs = kod == 200 ? (int32_t)(millis() - t0) : -std::max(1, abs(kod));
    dkBulut = 2;
  }
  if (sonra && (int32_t)(millis() - sonra) < 0) return;
  sonra = 0;
  auto oldu = [&]() {
    if (kod == 200) return true;
    if (kod == 401) idToken = "";
    sonra = (millis() + 60000) | 1;
    return false;
  };
  if (uint32_t n = clOkundu) {  // Claude'un notu okundu: numarası yazılır, olmazsa bir dakika sonra yeniden
    netPhase = "not";
    httpsRequest("PUT", fbUrl("kart/claude"), String(n), kod);
    if (oldu() && clOkundu == n) clOkundu = 0;
    return;
  }
  if (clIste) {  // canlı akış taştı ya da kapalı: not ayrıca sorulur
    clIste = false;
    netPhase = "not";
    String r = httpsRequest("GET", fbUrl("device/claude"), "", kod), y;
    uint32_t n = 0;
    if (!oldu()) clIste = true;
    else if (jsGez(r, [&](const String& a, const String& d) {
               if (a == "n") n = strtoul(d.c_str(), nullptr, 10);
               else if (a == "y") y = d;
             }))
      clGeldi(n, y);
    return;
  }
  ajYukle();
  if (ajGonder) {
    netPhase = "plan";
    ajGonder = false;
    httpsRequest("PUT", fbUrl("device/plan"), ajBulut(), kod);
    if (!oldu()) ajGonder = true;
    return;
  }
  // Telefonun takvimi: değişince canlı akış haber verir (liveApply), yoksa 15 dakikada bir sorulur
  if (ajIste || !ajandaAt || millis() - ajandaAt > 900000UL) {
    ajIste = false;
    ajandaAt = millis() | 1;
    if (!liveOn) clIste = true;  // akış kapalı (bellek dar): not da sorularak gelir
    netPhase = "ajanda";
    String r = httpsRequest("GET", fbUrl("device/ajanda"), "", kod);
    if (oldu()) ajAjandaGeldi(r);
    else ajandaAt = 0;  // bir dakika sonra yeniden
    return;
  }
  if (!sordu && zkMYuklu && zkVar) {  // SD'de konuşma yoksa buluttaki sürer
    sordu = true;
    bool bos;
    {
      Lock l;
      bos = zkM.empty();
    }
    if (bos && !zkGonder) {
      String r = httpsRequest("GET", fbUrl("kart/sohbet"), "", kod);
      if (oldu()) zkBuluttan(r);
      return;
    }
  }
  if (zkGonder && zkI.d == ZK_BOS) {
    zkGonder = false;
    netPhase = "konuşma";
    httpsRequest("PUT", fbUrl("kart/sohbet"), zkBulut(), kod);
    if (!oldu()) zkGonder = true;
    return;
  }
  // Kart doktoru: rapor ve çökme hemen, ölçümler üçer üçer ya da 15 dakikada bir
  static uint32_t olcumAt = 0;
  if (dkSinaGonder || (dkCokmeGonder && timeOk())) {
    bool sina = dkSinaGonder;
    String m;
    {
      Lock l;
      m = sina ? dkRapor : diagLastCrash;
    }
    String g = "{\"t\":" + String((uint32_t)time(nullptr)) + ",\"v\":" + String(FW_BUILD) + ",\"m\":\"";
    zkKacis(g, m.c_str());
    netPhase = "kart raporu";
    httpsRequest("PUT", fbUrl(sina ? "kart/sina" : "kart/cokme"), g + "\"}", kod);
    if (oldu()) (sina ? dkSinaGonder : dkCokmeGonder) = false;
    return;
  }
  if (dkBek >= 3 || (dkBek && millis() - olcumAt > 900000UL)) {
    olcumAt = millis();
    uint16_t no;
    {
      Lock l;
      prefs.begin("golge", true);
      no = prefs.getUShort("olcno", 0) % DK_BULUT;
      prefs.end();
    }
    int n = 0;
    String g = dkBulutGovde(no, n);
    netPhase = "ölçüm";
    httpsRequest("PATCH", fbUrl("kart/olcum"), g, kod);
    if (!oldu()) return;
    Lock l;
    dkBek -= std::min<int>(n, dkBek);
    prefs.begin("golge", false);
    prefs.putUShort("olcno", no);
    prefs.end();
  }
}
