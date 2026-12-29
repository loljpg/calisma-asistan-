// SD karta kayıt (core/sdyaz.h), gönderilecek kayıtların kuyruğu (sys/sdlog.h), notlar ve çizimler, kartın
// çalışırken çıkması (sys/sdtak.h): dolu kart, açılamayan dosya, elektriğin her adımda gitmesi. Arızalar shim/FS.h.
static String g_nvs;  // NVS'deki kuyruk
static void saveOutboxNvs() {
  g_nvs = "";
  for (auto& e : outbox) g_nvs += e + "\n";
}
static void nvsYukle() {
  outbox.clear();
  for (int i = 0, j; (j = g_nvs.indexOf('\n', i)) >= 0; i = j + 1) outbox.push_back(g_nvs.substring(i, j));
}
#include "sys/sdlog.h"
static bool g_kartVar = false;
static bool sdKartVar() { return g_kartVar; }
#include "sys/sdtak.h"

static String sdOku(const String& p) {
  File f = SD.open(p);
  if (!f) return "<yok>";
  String s = f.readString();
  f.close();
  return s;
}
static void sdKoy(const String& p, const String& s) {
  File f = SD.open(p, FILE_WRITE);
  f.print(s);
  f.close();
}
static SdSonuc sdYazStr(const String& p, const String& s, size_t parca = 100) {
  return sdYaz(p, [&](SdYazar& y) {
    for (size_t i = 0; i < s.length(); i += parca) y.yaz(s.c_str() + i, std::min(parca, s.length() - i));
  });
}
static std::vector<String> gecici(const char* dir) {
  std::vector<String> v;
  File d = SD.open(dir);
  for (File f = d.openNextFile(); f; f = d.openNextFile()) {
    if (String(f.name()).endsWith(".tmp")) v.push_back(f.name());
    f.close();
  }
  d.close();
  return v;
}

static void testSdYaz() {
  group("SD kaydı: dolu kart, açılamayan dosya, her adımda kesilen elektrik");
  const char* const K = "/daxen/yazdene";
  SD.mkdir(K);
  const String P = String(K) + "/a.txt";
  String A, B;
  for (int i = 0; i < 60; i++) A += "eski satır " + String(i) + "\n", B += "yeni içerik " + String(i * 7) + "\n";
  CHECK(sdYazStr(P, A) == SY_TAMAM && sdOku(P) == A && gecici(K).empty());
  CHECK(sdYazStr(P, B) == SY_TAMAM && sdOku(P) == B && gecici(K).empty());
  CHECK(sdYazStr(P, "") == SY_TAMAM && sdOku(P) == "" && sdBoy(P) == 0);
  CHECK(sdBoy("/daxen/olmayan") == SD_YOK && sdBoy("/daxen") == 0);
  // dolu kart: hata yazarken de görünse kapanışta da saklansa eskisi durur, yarım dosya kalmaz
  for (int gizli = 0; gizli < 2; gizli++)
    for (long yer = 0; yer <= (long)B.length(); yer += yer < (long)B.length() - 3 ? 37 : 1) {
      sdKoy(P, A);
      fs::ariza.gizli = gizli, fs::ariza.yer = yer;
      SdSonuc s = sdYazStr(P, B);
      fs::ariza = fs::Ariza();
      bool sigar = yer >= (long)B.length();
      CHECK(s == (sigar ? SY_TAMAM : SY_OLMADI) && sdOku(P) == (sigar ? B : A) && gecici(K).empty());
    }
  sdKoy(P, A);
  fs::ariza.acilmaz = 1;
  CHECK(sdYazStr(P, B) == SY_OLMADI && sdOku(P) == A);
  fs::ariza = fs::Ariza();
  fs::ariza.yok = true;
  CHECK(sdBoy(P) == SD_OKUNMUYOR && sdYazStr(P, B) == SY_OLMADI);
  fs::ariza = fs::Ariza();
  CHECK(sdOku(P) == A && gecici(K).empty());
  // elektrik her değişiklikte bir kez gider: açılışta toparlanınca ya eskisi ya yenisi bütündür
  fs::ariza.is = 0;
  sdYazStr(P, B);
  int adim = fs::ariza.is, eski = 0, yeni = 0;
  CHECK(adim > 5);
  for (int k = 0; k <= adim; k++) {
    sdKoy(P, A);
    fs::ariza = fs::Ariza();
    fs::ariza.kes = k;
    sdYazStr(P, B);
    fs::ariza = fs::Ariza();
    sdToparla(K, gecici(K));
    String s = sdOku(P);
    CHECK((s == A || s == B) && gecici(K).empty());
    (s == A ? eski : yeni)++;
  }
  CHECK(eski > 0 && yeni > 0);
  // eskisi silinmiş, yenisi geçici dosyada kalmış: yeni bir kayıt (olmasa da) tek kopyayı ezmez
  SD.remove(P);
  sdKoy(P + ".tmp", A);
  fs::ariza.yer = 10, fs::ariza.gizli = true;
  CHECK(sdYazStr(P, B) == SY_OLMADI);
  fs::ariza = fs::Ariza();
  CHECK(sdOku(P) == A && gecici(K).empty());
  SD.remove(P);
  SD.rmdir(K);
}

static String satir(int i) { return "{\"type\":\"soru\",\"at\":" + String(1798000000 + i) + ",\"n\":" + String(i) + "}"; }
static int satirNo(const String& s) {
  int i = s.indexOf("\"n\":");
  return i < 0 || !s.endsWith("}") ? -1 : atoi(s.c_str() + i + 4);
}
static void kuyrukBosalt() {
  SD.remove(SD_QUEUE), SD.remove(SD_QUEUE ".tmp"), SD.remove(SD_QUEUE_TMP);
  outbox.clear(), saveOutboxNvs();
  sdQueueCount = sdAtla = 0, sdYarim = false;
}
static void yenidenBasla(bool kart) {  // RAM gider; NVS ve SD kalır
  fs::ariza.kes = -1;
  sdAtla = sdQueueCount = 0, sdYarim = false;
  nvsYukle();
  sdOk = kart;
  if (sdOk) queueMigrate();
}
static void testKuyruk() {
  group("gönderilecek kayıtlar: kuyruk hiçbir arızada kayıt yitirmez");
  sdOk = true;
  SD.mkdir(SD_DIR);
  kuyrukBosalt();
  auto gonder = [&](std::vector<int>& giden, int n = 20) {
    bool nvs = false;
    auto b = queuePeek(n, &nvs);
    for (auto& s : b) giden.push_back(satirNo(s));
    if (!b.empty()) queueDropSent(b, nvs);
    return (int)b.size();
  };
  std::vector<int> g;
  for (int i = 0; i < 50; i++) queueAppend(satir(i));
  CHECK(queueCount() == 50 && outbox.empty() && gonder(g) == 20 && queueCount() == 30 && gonder(g) == 20 && gonder(g) == 10 && gonder(g) == 0);
  CHECK(g.size() == 50 && g.front() == 0 && g.back() == 49 && sdBoy(SD_QUEUE) == SD_YOK && !queueCount());

  // geçici dosya açılamıyor ya da sığmıyor: kuyruk silinmez, gönderilen yinelenmez, yenisi sıradan sürer
  for (int gizli = 0; gizli < 3; gizli++) {
    g.clear();
    for (int i = 0; i < 50; i++) queueAppend(satir(i));
    String once = sdOku(SD_QUEUE);
    if (gizli == 2) fs::ariza.acilmaz = 1;
    else fs::ariza.gizli = gizli, fs::ariza.yer = 300;
    gonder(g);
    CHECK(sdOku(SD_QUEUE) == once && queueCount() == 30 && sdAtla == 20 && gecici(SD_DIR).empty());
    fs::ariza = fs::Ariza();
    queueAppend(satir(50));
    CHECK(queueCount() == 31 && queuePeek(1).front() == satir(20));
    gonder(g);
    CHECK(sdAtla == 0 && queueCount() == 11);
    gonder(g);
    CHECK(g.size() == 51 && std::is_sorted(g.begin(), g.end()) && !queueCount());
  }
  // kuyruk okunamıyor (dosya yuvası dolu): sayaç sıfırlanmaz
  queueAppend(satir(1));
  fs::ariza.yok = true;
  CHECK(queuePeek(20).empty() && sdSupheli && queueCount() == 1);
  fs::ariza.yok = false, sdSupheli = false;
  CHECK(queuePeek(20).size() == 1);
  // dolu kart: kayıt sessizce yitmez, NVS'ye düşer ve oradan gider
  kuyrukBosalt();
  fs::ariza.gizli = true, fs::ariza.yer = 20;
  queueAppend(satir(7));
  queueAppend(satir(8));
  CHECK(outbox.size() == 2 && queueCount() == 2 && g_nvs.indexOf(satir(7)) == 0);
  g.clear();
  while (gonder(g)) {}
  CHECK(std::count(g.begin(), g.end(), 7) == 1 && std::count(g.begin(), g.end(), 8) == 1 && outbox.empty());
  // yarım kalmış satırın üstüne eklenen kayıt bozulmaz
  fs::ariza = fs::Ariza();
  kuyrukBosalt();
  sdKoy(SD_QUEUE, satir(1) + "\n" + satir(2).substring(0, 15));
  queueMigrate();
  CHECK(sdYarim && queueCount() == 2);
  queueAppend(satir(3));
  auto v = queuePeek(20);
  CHECK(v.size() == 3 && v[0] == satir(1) && v[2] == satir(3) && !sdYarim);
  // eski sürümün yarıda kalmış yenilemesi
  kuyrukBosalt();
  sdKoy(SD_QUEUE_TMP, satir(4) + "\n");
  queueMigrate();
  CHECK(queueCount() == 1 && queuePeek(1)[0] == satir(4) && sdBoy(SD_QUEUE_TMP) == SD_YOK);
  kuyrukBosalt();

  // elektrik, bir gönderimin her adımında bir kez
  for (int k = 0, son = 0; !son; k++) {
    kuyrukBosalt();
    for (int i = 0; i < 30; i++) queueAppend(satir(i));
    std::vector<int> a;
    fs::ariza.kes = k;
    gonder(a);
    son = fs::ariza.kes > 0;
    fs::ariza = fs::Ariza();
    yenidenBasla(true);
    std::vector<int> b;
    while (gonder(b)) {}
    std::set<int> hepsi(a.begin(), a.end());
    hepsi.insert(b.begin(), b.end());
    CHECK(hepsi.size() == 30 && *hepsi.begin() == 0);
    if (k > 200) break;
  }

  // rastgele: ekle, gönder, dolu kart, açılamayan dosya, kart çıktı/takıldı, elektrik gitti
  uint32_t r = 7;
  auto rnd = [&](int n) { return (int)((r = r * 1103515245u + 12345u) >> 16) % n; };
  int kayip = 0, bekleyen = 0, cok = 0;
  for (int tur = 0; tur < 60; tur++) {
    fs::ariza = fs::Ariza();
    kuyrukBosalt();
    sdOk = true;
    std::set<int> eklenen, giden, belirsiz;
    std::vector<int> a;
    int no = 0;
    for (int i = 0; i < 150; i++) {
      int o = rnd(20);
      if (o < 11) {
        bool kesik = fs::ariza.kes >= 0;
        queueAppend(satir(no));
        (kesik && fs::ariza.kes == 0 ? belirsiz : eklenen).insert(no++);  // elektrik giderken yazılan satır gidebilir
      } else if (o < 15) {
        a.clear();
        gonder(a);
        giden.insert(a.begin(), a.end());
      } else if (o == 15) {
        fs::ariza.gizli = rnd(2), fs::ariza.yer = fs::ariza.yer < 0 ? rnd(600) : -1;
      } else if (o == 16) {
        fs::ariza.acilmaz = rnd(3);
      } else if (o == 17) {
        fs::ariza.yok = !fs::ariza.yok;
        if (fs::ariza.yok) sdOk = rnd(2);  // çıktığı hemen anlaşılmayabilir
        else sdOk = true, queueMigrate();
      } else if (o == 18 && fs::ariza.kes < 0 && !fs::ariza.yok) {
        fs::ariza.kes = rnd(12);
      }
      if (fs::ariza.kes == 0) yenidenBasla(!fs::ariza.yok);
      if (outbox.size() > 36) {  // NVS 40 kayıt tutar; sınırı aşma ayrı konu
        fs::ariza = fs::Ariza();
        sdOk = true, queueMigrate();
      }
      cok = std::max(cok, (int)outbox.size());
    }
    fs::ariza = fs::Ariza();
    yenidenBasla(true);
    bekleyen += queueCount();
    for (int i = 0; i < 40 && queueCount(); i++) a.clear(), gonder(a), giden.insert(a.begin(), a.end());
    CHECK(!queueCount());
    for (int x : eklenen) kayip += !giden.count(x);
  }
  CHECK(!kayip && bekleyen > 200 && cok > 5);
  kuyrukBosalt();
  sentLines.clear();
}

static void testKartTak() {
  group("SD kartın çalışırken çıkması ve takılması, kaydedilemeyen not");
  scrOff = false;
  sdOk = true, sdBagliydi = true, sdSupheli = false, sdGeldi = false;
  packOpen();
  if (curApp) appExit();
  kuyrukBosalt();
  auto adimla = [](int n) {
    while (n--) g_ms += 1000, sdTak();
  };
  size_t n0 = notices.size();
  adimla(10);
  CHECK(sdOk && packOk && notices.size() == n0);
  // tek okuma tökezler: "çıktı" denmez, paket yeniden açılır
  uint8_t b[8];
  fs::ariza.yok = true;
  CHECK(!packRead(0, b, 8) && !packOk && sdSupheli);
  CHECK(!packRead(0, b, 8));
  fs::ariza.yok = false;
  adimla(2);
  CHECK(sdOk && packOk && !sdSupheli && packRead(0, b, 8) && notices.size() == n0);
  CHECK(!packRead(ASSET_LEN - 2, b, 8) && packOk && !sdSupheli);  // paketin dışı kart arızası değil

  // not açıkken kart çıkar: kaydedilemez, yazılan bellekte kalır
  appOpen(&APP_NOTES);
  String p = ntsNewName(".txt");
  sdKoy(p, "eski");
  edOpen(p);
  CHECK(ntsMode == 1 && edText == "eski");
  edText = "eski ve yeni", edDirty = true;
  fs::ariza.yok = true;
  appBack();
  CHECK(ntsMode == 1 && ov.kind == OV_DIALOG && ov.title == "Not kaydedilemedi" && edText == "eski ve yeni");
  auto cb = ov.cb;
  ov = Overlay();
  cb(1);  // nota dön
  CHECK(ntsMode == 1 && edText == "eski ve yeni");
  adimla(5);
  CHECK(!sdOk && !packOk && notices.size() == n0 + 1 && notices.back().msg.indexOf("çıktı") > 0);
  appExit();
  CHECK(ntsMode == 1 && edDirty);
  queueAppend(satir(1));
  CHECK(outbox.size() == 1 && queueCount() == 1);
  adimla(30);
  sdTakAg();
  CHECK(!sdOk && !sdGeldi && notices.size() == n0 + 1);
  // geri takılır: ağ görevi görür, arayüz devralır; bekleyen not ve kayıtlar karta yazılır
  fs::ariza.yok = false;
  g_ms += 11000;
  sdTakAg();
  CHECK(sdGeldi && !sdOk);
  adimla(1);
  CHECK(sdOk && packOk && !sdGeldi && notices.size() == n0 + 2 && ntsMode == 0 && !edDirty && sdOku(p) == "eski ve yeni");
  CHECK(outbox.empty() && queueCount() == 1 && sdOku(SD_QUEUE) == satir(1) + "\n");

  // dolu kart: not açık kalır, "Kaydetmeden çık" eskisini bozmaz
  appOpen(&APP_NOTES);
  CHECK(ntsMode == 0);
  edOpen(p);
  edText += " daha", edDirty = true;
  fs::ariza.gizli = true, fs::ariza.yer = 3;
  appBack();
  CHECK(ntsMode == 1 && ov.kind == OV_DIALOG && ov.msg.indexOf("dolu") > 0);
  cb = ov.cb;
  ov = Overlay();
  cb(0);
  fs::ariza = fs::Ariza();
  CHECK(ntsMode == 0 && !edText.length() && sdOku(p) == "eski ve yeni" && gecici(NOTES_DIR).empty());
  // not okunamıyorsa boş açılmaz (boş açılsa çıkarken silinirdi)
  fs::ariza.yok = true;
  edOpen(p);
  CHECK(ntsMode == 0);
  hwOpen(p);
  CHECK(ntsMode == 0);
  fs::ariza.yok = false;
  // el yazısı: her adımda kesilen elektrik
  String h = joinPath(NOTES_DIR, "deneme.el");
  hwOpen(h);
  CHECK(ntsMode == 2);
  auto ciz = [](int n) {
    for (int i = 0; i < n; i++) {
      HwStroke s;
      s.w = 2, s.start = hwPts.size() / 2, s.n = 12;
      for (int k = 0; k < 24; k++) hwPts.push_back(20 + i + k);
      hwStrokes.push_back(s);
    }
    hwDirty = true;
  };
  ciz(4);
  CHECK(hwSave() && !hwDirty);
  String el4 = sdOku(h);
  ciz(3);
  fs::ariza.is = 0;
  CHECK(hwSave());
  int is = fs::ariza.is;
  String el7 = sdOku(h);
  CHECK(el7.length() == 7 + 7 * (3 + 48) && el4.length() == 7 + 4 * 51);
  for (int k = 0; k <= is; k++) {
    sdKoy(h, el4);
    fs::ariza.kes = k;
    hwDirty = true;
    hwSave();
    fs::ariza = fs::Ariza();
    ntsLoad();
    String s = sdOku(h);
    CHECK((s == el4 || s == el7) && gecici(NOTES_DIR).empty());
  }
  hwDirty = false;
  ntsBirak();
  SD.remove(h), SD.remove(p);
  appExit();
  // çizim: aynı yol
  appOpen(&APP_DRAW);
  String c = joinPath(DRAW_DIR, "sdtest.cizim");
  drEdit(c);
  drDoc.pts = {10, 10, 50, 50};
  drDoc.it.push_back(DrItem{DK_PEN, 3, C_TEXT, 0, 2, false});
  drDirty = true;
  fs::ariza.gizli = true, fs::ariza.yer = 5;
  appBack();
  CHECK(drEditing && ov.kind == OV_DIALOG && ov.title == "Çizim kaydedilemedi");
  ov = Overlay();
  appExit();
  CHECK(drEditing && drDirty && drDoc.it.size() == 1);
  fs::ariza = fs::Ariza();
  appOpen(&APP_DRAW);
  CHECK(drEditing && drDoc.it.size() == 1);
  appBack();
  DrDoc d;
  CHECK(!drEditing && drLoad(c, d) && d.it.size() == 1 && gecici(DRAW_DIR).empty());
  SD.remove(c);
  appExit();

  // açılışta kart yoktu: takılınca yalnız haber verilir
  sdOk = false, sdBagliydi = false, packOpen();
  n0 = notices.size();
  adimla(8);
  CHECK(notices.size() == n0);
  g_kartVar = true;
  adimla(8);
  CHECK(notices.size() == n0 + 1 && !sdOk && notices.back().msg.indexOf("yeniden başlat") > 0);
  g_kartVar = false;
  sdOk = true, sdBagliydi = true, packOpen();
  kuyrukBosalt();
}
