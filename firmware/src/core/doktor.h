#pragma once
// Kart doktoru (docs/firebase.md "kart/olcum"): 5 dakikada bir ve uygulama değişince bir satır ölçüm. Son bir saat
// bellekte durur, Daxen'e yalnız özeti gider; son 200 satır kendi Firebase'inde. Ağ adı ve IP hiçbirinde yok.

struct KartOlcum {
  uint32_t at = 0;       // Unix saniyesi
  uint16_t up = 0;       // açık kalma, dakika
  uint16_t uzun = 0;     // en uzun kare aralığı, ms (ekranın donduğu süre)
  uint8_t bos = 0, blok = 0, enaz = 0;  // KB: boş bellek, en büyük parça, açılıştan beri en az boş
  uint8_t kare = 0;      // saniyede kabuk turu
  int8_t rssi = 0;       // 0: bağlı değil
  uint8_t kop = 0;       // bu arada Wi-Fi kopması
  char app[18] = "";
};
static const int DK_RAM = 12, DK_BULUT = 200;
static KartOlcum dkSon[DK_RAM];  // halka
static uint8_t dkN = 0, dkI = 0;
static uint8_t dkBek = 0;                          // buluta gitmemiş satır (en çok DK_RAM)
static volatile bool dkCokmeGonder = false, dkSinaGonder = false;
static volatile uint8_t dkBulut = 0;               // Kendini sına: 1 istendi, 2 ölçüldü
static volatile int32_t dkBulutMs = 0;             // yanıt süresi; olmadıysa eksi
static String dkRapor;                             // son "Kendini sına" raporu

static void dkEkle(const KartOlcum& o) {
  Lock l;
  dkSon[dkI] = o;
  dkI = (dkI + 1) % DK_RAM;
  if (dkN < DK_RAM) dkN++;
  if (dkBek < DK_RAM) dkBek++;
}
static const KartOlcum& dkAl(int geri) { return dkSon[(dkI + DK_RAM * 2 - 1 - geri) % DK_RAM]; }  // 0: en yeni
static uint8_t dkKB(uint32_t b) { return std::min<uint32_t>(255, b / 1024); }
static String dkSure(int dk) { return dk < 60 ? String(dk) + " dakika" : String(dk / 60) + " saat " + String(dk % 60) + " dakika"; }

// Daxen'e giden özet: yalnız kart kendisi sorulduğunda (zkKartSorusu)
static String dkOzet() {
  Lock l;
  String s;
  if (dkN) {
    const KartOlcum& y = dkAl(0);
    int kare = 0, kop = 0, blok = 255, u = 0;
    for (int i = 0; i < dkN; i++) {
      const KartOlcum& o = dkAl(i);
      kare += o.kare, kop += o.kop, blok = std::min<int>(blok, o.blok);
      if (o.uzun > dkAl(u).uzun) u = i;
    }
    int dk = std::max<int>(5, (y.at - dkAl(dkN - 1).at) / 60 + 5);
    s = "son " + dkSure(dk) + ": ekran saniyede " + String(kare / dkN) + " tur, en uzun takılma " + String(dkAl(u).uzun) + " ms (" + dkAl(u).app + "), ";
    s += "boş bellek " + String(y.bos) + " KB, en büyük parça " + String(y.blok) + " KB (en az " + String(blok) + "), ";
    s += y.rssi ? "Wi-Fi " + String(y.rssi) + " dBm" : String("Wi-Fi bağlı değil");
    s += ", kopma " + String(kop) + ", ";
  }
  if (zkSayYaz().length()) s += "Google denemeleri: " + zkSayYaz() + ", ";
  s += "açık kalma " + dkSure(millis() / 60000) + ", SD kart " + (sdOk ? "var" : "yok") + ", yazılım fw-" + String(FW_BUILD) + ", ";
  s += diagLastCrash.length() ? "bu açılıştan önce çöktü (" + diagLastCrash.substring(0, 60) + ")." : String("çökme yok.");
  return s;
}

// kart/olcum'a eklenecek satırlar: {"o12":{...}}. no: buluttaki sıradaki yer (200'lük halka)
static String dkBulutGovde(uint16_t& no, int& n) {
  Lock l;
  n = dkBek;
  String s = "{";
  for (int i = dkBek - 1; i >= 0; i--) {
    const KartOlcum& o = dkAl(i);
    s += (s.length() > 1 ? ",\"o" : "\"o") + String(no) + "\":{\"t\":" + String(o.at) + ",\"v\":" + String(FW_BUILD) + ",\"up\":" + String(o.up);
    s += ",\"b\":" + String(o.bos) + ",\"m\":" + String(o.blok) + ",\"e\":" + String(o.enaz) + ",\"f\":" + String(o.kare) + ",\"u\":" + String(o.uzun);
    s += ",\"r\":" + String(o.rssi) + ",\"w\":" + String(o.kop) + ",\"a\":\"";
    zkKacis(s, o.app);
    s += "\"}";
    no = (no + 1) % DK_BULUT;
  }
  return s + "}";
}
