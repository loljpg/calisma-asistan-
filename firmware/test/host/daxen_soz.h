// Daxen'in sözü ve ortak plan: istek metni, cevabın ayıklanması, anahtar, sohbet ekranı, hatırlatma. Google'a
// gidilmez: ağ görevinin yaptığını (zkI) sınama yapar. Örnek anahtar çalışırken kurulur, depoda anahtara benzer metin yok.
static String ornekAnahtar() {
  String s = "AIza";
  while (s.length() < 39) s += (char)('a' + s.length() % 26);
  return s;
}
static String dosya(const char* yol) {
  std::string p = __FILE__;
  p = p.substr(0, p.rfind('/') + 1) + yol;
  FILE* f = fopen(p.c_str(), "rb");
  String s;
  char b[512];
  for (size_t n; f && (n = fread(b, 1, sizeof b, f)) > 0;)
    for (size_t i = 0; i < n; i++) s += b[i];
  if (f) fclose(f);
  return s;
}
static int googleN = 0;
static String googleGovde;
// Ağ görevinin yerine: bekleyen soruyu alır, sunucunun yanıtını işler
static void google(int kod, const String& yanit) {
  CHECK(zkI.d == ZK_BEKLER);
  zkI.d = ZK_GIDIYOR;
  googleN++;
  googleGovde = zkI.tur == ZT_SINA ? String() : zkGovde();
  kabuk(300);
  String m;
  zkI.hata = zkYanit(kod, yanit, m);
  zkI.kod = kod, zkI.metin = m, zkI.sure = 300, zkI.d = ZK_GELDI;
  kabuk(100);
}
static String cevapJson(const String& t, const char* son = "STOP") {
  String s = "{\n  \"candidates\": [\n {\"content\": {\"parts\": [{\"text\": \"plan\\u0131m \\u00fc\",\"thought\": true}, {\"text\": \"";
  zkKacis(s, t.c_str());
  return s + "\"}], \"role\": \"model\"}, \"finishReason\": \"" + son + "\", \"index\": 0}], \"usageMetadata\": {\"totalTokenCount\": 1200}, \"modelVersion\": \"x\"}";
}

static void testSozCekirdek() {
  group("söz: kişilik metni, istek, cevabın ayıklanması");
  String k = dosya("../../../docs/daxen/kisilik.txt");
  k.trim();
  CHECK(k.length() > 3000 && k == String(DX_KISILIK));
  CHECK(zkAnahtarOk(ornekAnahtar()) && !zkAnahtarOk(ornekAnahtar() + "a") && !zkAnahtarOk("AIza") && !zkAnahtarOk(""));
  String aq = "AQ.";
  for (int i = 0; i < 40; i++) aq += (char)('A' + i % 26);
  CHECK(zkAnahtarOk(aq) && !zkAnahtarOk(aq + " ") && !zkAnahtarOk("AQ.kisa") && !zkAnahtarOk("https://" + aq));
  // JSON okuyucu
  std::map<std::string, std::string> v;
  auto al = [&](const String& y, const String& d) { v[y.c_str()] = d.c_str(); };
  CHECK(jsGez("{\"a\":[1,{\"b\":\"x\\u011f\\\"\\n\"}],\"c\":{},\"d\":[],\"e\":null,\"f\":true,\"g\":-2.5e3}", al));
  CHECK(v.size() == 4 && v["a.0"] == "1" && v["a.1.b"] == "xğ\"\n" && v["f"] == "true" && v["g"] == "-2.5e3");
  CHECK(jsGez("\"\\ud83d\\ude00\"", al) && v[""] == "\xF0\x9F\x98\x80");
  for (const char* b : {"", "{", "{\"a\"", "{\"a\":", "{\"a\":1", "[1,", "[1 2]", "{\"a\":1}x", "\"\\u12", "\"a\\", "{a:1}", "[1}"}) CHECK(!jsGez(b, al));
  String derin;
  for (int i = 0; i < 40; i++) derin += "[";
  CHECK(!jsGez(derin, al));
  // yarım kalan yanıtlar: hiçbiri çökmez, hiçbiri söz sanılmaz
  String tam = cevapJson("ruh: alay\nBak hele."), m;
  CHECK(zkYanit(200, tam, m) == ZH_YOK && m == "ruh: alay\nBak hele.");
  for (unsigned i = 0; i < tam.length(); i++) CHECK(zkYanit(200, tam.substring(0, i), m) == ZH_BOS);
  CHECK(zkYanit(400, "{\"error\":{\"code\":400,\"message\":\"API key not valid. Please pass a valid API key.\",\"status\":\"INVALID_ARGUMENT\"}}", m) == ZH_ANAHTAR);
  CHECK(zkYanit(400, "{\"error\":{\"message\":\"Thinking level is not supported\"}}", m) == ZH_SUNUCU && zkYanit(403, "", m) == ZH_ANAHTAR);
  CHECK(zkYanit(429, "{}", m) == ZH_SINIR && zkYanit(503, "<html>", m) == ZH_SUNUCU && zkYanit(NET_BELLEK, "", m) == ZH_BELLEK && zkYanit(-8, "", m) == ZH_BELLEK);
  CHECK(zkYanit(-1, "", m) == ZH_BAGLANTI && zkYanit(0, "", m) == ZH_BAGLANTI && zkYanit(-11, "", m) == ZH_GEC);
  for (int k : {-2, -3, -4, -5, -6, -7, -9, -10}) CHECK(zkYanit(k, "", m) == ZH_KOPTU);
  CHECK(zkHataYazi(ZH_KOPTU, -5) == "Bağlantı koptu (-5)" && zkHataYazi(ZH_GEC, -11) == "Google geç kaldı");
  CHECK(zkYanit(200, "{\"promptFeedback\":{\"blockReason\":\"SAFETY\"}}", m) == ZH_ENGEL && zkYanit(200, "{\"candidates\":[{\"finishReason\":\"SAFETY\"}]}", m) == ZH_ENGEL);
  CHECK(zkYanit(200, cevapJson("ruh: sakin\nBirinci cümle tamam. İkinci cümle yarı", "MAX_TOKENS"), m) == ZH_YOK && m.endsWith("tamam."));
  // ayıklama
  uint8_t r;
  std::vector<ZkEmir> e;
  auto a = [&](const char* s) { return e.clear(), zkAyikla(s, r, e); };
  CHECK(a("ruh: alay\nNe var lan.") == "Ne var lan." && r == ZR_ALAY && e.empty());
  CHECK(a("\n **Ruh: Kızgın**\r\n\"Çek elini\" camdan… 😀 # `x` *y*") == "\"Çek elini\" camdan...   x y" && r == ZR_KIZGIN);
  CHECK(a("ruh: düşünce. İki kere iki dört.") == "İki kere iki dört." && r == ZR_DUSUNCE);
  CHECK(a("Ruhu yok bu işin.") == "Ruhu yok bu işin." || r == ZR_SAKIN);
  CHECK(a("ruh: keyif\nTamam lan, yazdım.\nPLAN|2026-12-29 18:30|Dişçi randevusu\nSİL|2\nSIL|0\nPLAN|yarın|x\nPLAN|2026-02-31 10:00|x") == "Tamam lan, yazdım.");
  CHECK(e.size() == 2 && e[0].tur == ZE_PLAN && e[0].ad == "Dişçi randevusu" && ajSaat(e[0].at) == "2026-12-29 18:30" && e[1].tur == ZE_SIL && e[1].no == 2);
  CHECK(a("") == "" && a("ruh: sakin") == "" && a("\n\n") == "" && a("PLAN|") == "");
  for (int i = 0; i < 3000; i++) {  // rastgele çöp
    static const char* const P[] = {"ruh", ":", "\n", "PLAN|", "SIL|", "2026-12-29 18:30", "|", " ", "ş", "\xC5", "\xF0\x9F", "*", "x", "\"", "\\"};
    String s;
    for (int j = dxR(14); j > 0; j--) s += P[dxR(15)];
    a(s.c_str());
  }
}

static void testPlan() {
  group("ortak plan: ekleme, silme, takvim, hatırlatma");
  setClock(2027, 1, 4, 14, 0);  // Pazartesi
  CHECK(ajCoz("2027-01-04 14:00") == (uint32_t)time(nullptr));
  for (const char* b : {"2027-1-4 14:00", "2027-01-04T14:00", "2027-13-04 14:00", "2027-02-30 14:00", "2027-01-04 24:00", "2027-01-04 14:60", "", "2027-01-00 10:00"}) CHECK(!ajCoz(b));
  CHECK(ajListe().empty());
  CHECK(!ajEkle(ajCoz("2027-01-04 13:59"), "geçmiş") && !ajEkle(ajCoz("2027-01-04 15:00"), "  "));
  CHECK(ajEkle(ajCoz("2027-01-05 18:30"), "Dişçi | randevu\nsaat") && ajEkle(ajCoz("2027-01-04 16:00"), "Ekmek al"));
  CHECK(ajEkle(ajCoz("2027-01-04 16:00"), "Ekmek al"));  // aynısı ikinci kez yazılmaz
  auto L = ajListe();
  CHECK(L.size() == 2 && L[0].ad == "Ekmek al" && L[1].ad == "Dişçi / randevu saat" && L[0].kim == 2);
  CHECK(ajYaz(L[0]) == "Bugün 16:00 Ekmek al" && ajYaz(L[1]).startsWith("Yarın 18:30"));
  CHECK(ajBulut() == "{\"k1\":{\"t\":" + String(ajCoz("2027-01-05 18:30")) + "000,\"a\":\"Dişçi / randevu saat\"},\"k2\":{\"t\":" + String(ajCoz("2027-01-04 16:00")) + "000,\"a\":\"Ekmek al\"}}");
  // yeniden başlayınca durur
  ajKart.clear(), ajYuklu = false;
  CHECK(ajListe().size() == 2);
  // takvim: telefon numarasıyla geri bildirince bekleyen kayıt düşer; bozuk veri eskisini bozmaz
  auto ms = [](const char* z) { return String(ajCoz(z)) + "000"; };
  String j = "{\"at\":1,\"p\":[{\"t\":" + ms("2027-01-04 16:00") + ",\"a\":\"Ekmek al\",\"k\":2},{\"a\":\"Toplantı\",\"t\":" + ms("2027-01-07 09:00") +
             "},{\"t\":" + ms("2027-01-06 00:00") + ",\"a\":\"Doğum günü\",\"g\":1},{\"t\":0,\"a\":\"bozuk\"},{\"t\":" + ms("2027-01-04 09:00") + ",\"a\":\"geçti\"}]}";
  CHECK(ajTakvimOku(j) && ajListe().size() == 4 && !ajTakvimOku("{\"p\":[{\"t\":1") && !ajTakvimOku("[]") && !ajTakvimOku("null") && ajListe().size() == 4);
  CHECK(ajKart.size() == 1 && ajKart[0].kim == 1 && ajGonder);
  L = ajListe();
  CHECK(L[2].ad == "Doğum günü" && ajYaz(L[2]) == "Çar Doğum günü" && ajYaz(L[3]) == "Per 09:00 Toplantı");
  String kart = zkKart();
  CHECK(kart.startsWith("KART: şu an 2027-01-04 14:00, Pazartesi. Planlar: 1) 2027-01-04 09:00 geçti (vakti geçti); 2) 2027-01-04 16:00 Ekmek al; "
                        "3) 2027-01-05 18:30 Dişçi / randevu saat; 4) 2027-01-06 bütün gün Doğum günü; 5) 2027-01-07 09:00 Toplantı."));
  CHECK(ajEkle(ajCoz("2027-01-04 16:00"), "Ekmek al") && ajKart.size() == 1);  // takvime yazılmış olan ikinci kez eklenmez
  CHECK(!ajSil(L[3]) && ajSil(L[0]) && !ajSil(L[0]) && ajListe().size() == 3);  // takvimde açılmış olan karttan silinmez
  String sil = "\"k2\":{\"t\":" + ms("2027-01-04 16:00") + ",\"a\":\"Ekmek al\",\"s\":1}";
  CHECK(ajBulut().indexOf(sil) > 0);
  CHECK(ajTakvimOku(j) && ajListe().size() == 3);  // telefon daha silmemiş: kartta geri gelmez
  ajKart.clear(), ajTakvim.clear(), ajYuklu = false;
  CHECK(ajListe().size() == 1 && ajKart.size() == 2 && ajBulut().indexOf(sil) > 0);  // yeniden başlayınca da silinmiş
  CHECK(ajTakvimOku(j) && ajListe().size() == 3);
  // telefonda saati ve adı değiştirilen karttaki eskisinin yerine geçer
  CHECK(ajTakvimOku("{\"p\":[{\"t\":" + ms("2027-01-05 19:00") + ",\"a\":\"Dişçi, geç\",\"k\":1}]}") && ajListe().size() == 1 && ajListe()[0].ad == "Dişçi, geç");
  // paylaşım kapanınca karttan eklenmiş olan kartta kalır
  ajTakvimOku(j.substring(0, j.length() - 2) + ",{\"t\":" + ms("2027-01-05 18:30") + ",\"a\":\"Dişçi / randevu saat\",\"k\":1}]}");
  CHECK(ajListe().size() == 3 && ajKart.size() == 1);
  auto yedek = ajTakvim;
  ajTakvimBitti();
  CHECK(ajListe().size() == 1 && ajListe()[0].kim == 1 && !ajTamam && ajBulut().indexOf("\"k1\"") > 0);
  ajKart.clear(), ajTakvim = yedek;
  // hatırlatma
  uint32_t son = 0;
  auto v = [&](const char* z) {
    std::string s;
    for (auto& p : ajVakti(son, ajCoz(z))) s += std::string(p.ad.c_str()) + ";";
    return s;
  };
  CHECK(v("2027-01-05 18:29") == "" && v("2027-01-05 18:30") == "Dişçi / randevu saat;" && v("2027-01-05 18:30") == "" && v("2027-01-05 18:31") == "");
  CHECK(v("2027-01-06 00:00") == "" && v("2027-01-07 08:49") == "" && v("2027-01-07 08:52") == "Toplantı;" && v("2027-01-07 09:00") == "");
  CHECK(v("2027-01-01 10:00") == "");  // saat geri alındı
  // elle
  String ad;
  auto el = [&](const char* s) { return std::string(ajElle(s, ad) ? ajSaat(ajElle(s, ad)).c_str() : "-") + " " + ad.c_str(); };
  CHECK(el("18:30 Dişçi") == "2027-01-04 18:30 Dişçi" && el("9:05 Kahve") == "2027-01-05 09:05 Kahve" && el("yarın 9:05 Kahve") == "2027-01-05 09:05 Kahve");
  CHECK(el("5.2 10:00 Sinema gecesi") == "2027-02-05 10:00 Sinema gecesi" && el("29.12 18:30 Dişçi") == "2027-12-29 18:30 Dişçi" && el("3.1 10:00 x") == "2028-01-03 10:00 x");
  for (const char* b : {"", "Dişçi", "18:30", "25:00 x", "31.2 10:00 x", "18.30 Dişçi", "12.13 10:00 x", "yarın Dişçi", "::", "1.1.1 1:1"}) CHECK(!ajElle(b, ad));
  // dolu liste
  for (int i = 0; i < 20; i++) ajEkle(ajCoz("2027-01-10 10:00") + i * 60, "p" + String(i));
  CHECK((int)ajKart.size() == AJ_KART);
  for (auto& p : ajListe()) ajSil(p);
  CHECK(ajListe().size() == 2 && (int)ajKart.size() == AJ_KART);  // takvimdekiler durur; silinenlerin en eskisi düşer
  setClock(2027, 1, 11, 10, 0);
  CHECK(ajEkle(ajCoz("2027-01-12 10:00"), "yeni") && ajKart.size() == 1);  // vakti geçen silinmişler temizlenir
  ajKart.clear(), ajTakvim.clear(), ajKaydet();
  CHECK(ajBulut() == "null");
}

static void kapatPencere() { ov = Overlay(); }
static void yaz(const char* s) {  // klavyeden yazıp onaylar
  CHECK(kbm.active);
  kbm.value = s;
  kbmFinish(true);
}
static void testSohbet() {
  group("sohbet: anahtarsız sessiz, sonra soru, cevap, plan, hata, olay");
  setClock(2027, 1, 4, 14, 0);
  g_wifi = true;
  zkYukle();
  CHECK(!zkVar && !zkOlay("bir şey oldu", true) && !zkSor("selam") && zkI.d == ZK_BOS && zkM.empty());
  homeShow();
  tap(200, 210);  // alt sırada Daxen
  CHECK(dxSohbette() && dxVar && dxTop == HDR_H);
  shot("x-sohbet-yok");
  olc = Olcum();
  adim(40);
  tap(60, 220);  // Anahtar gir → Ayarlar → Daxen
  CHECK(!strcmp(curApp->name, "Ayarlar") && setPage == SP_DAXEN);
  shot("x-ayar-daxen");
  tap(100, SDX_Y + SDX_ROW * 3 + 10);
  CHECK(ov.kind == OV_MENU && ov.opts.size() == 3);
  auto cb = ov.cb;
  kapatPencere();
  cb(0);
  CHECK(kbm.active && kbm.password);
  yaz("AIza yanlış");
  CHECK(!zkVar && ov.kind == OV_DIALOG);
  kapatPencere();
  cb(0);
  yaz(ornekAnahtar().c_str());
  CHECK(zkVar && zkAnahtar() == ornekAnahtar() && zkI.tur == ZT_SINA);
  google(200, "{\"name\":\"models/x\"}");  // deneme: içerik önemsiz
  CHECK(zkSina == 0 || zkSina == 1);
  zkI = ZkIs();
  // anahtar yedeğe girmez: yedek yalnız sys/backup.h'dekileri yazar, orada "golge" yok
  CHECK(dosya("../../src/sys/backup.h").indexOf("golge") < 0 && dosya("../../src/sys/backup.h").indexOf("zkA") < 0);
  // SD'deki dosya: okunur ve silinir; bozuk olan silinmez
  auto sdYaz = [](const String& s) {
    File f = SD.open(ZK_ANAHTAR_DOSYA, FILE_WRITE);
    f.print(s);
    f.close();
  };
  CHECK(zkAnahtarSd() == 0);
  sdYaz("anahtarım budur");
  CHECK(zkAnahtarSd() == -1 && SD.exists(ZK_ANAHTAR_DOSYA));
  sdYaz("\xEF\xBB\xBF" + ornekAnahtar() + "\r\n");
  CHECK(zkAnahtarSd() == 1 && !SD.exists(ZK_ANAHTAR_DOSYA) && zkVar);
  zkAdYaz("  Çırak  ");
  CHECK(zkAd == "Çırak");
  setDrawDaxen();
  shot("x-ayar-daxen2");

  // soru ve cevap
  openApp(AID_DAXEN);
  shot("x-sohbet-bos");
  tap(60, 220);
  yaz("Yarın 18:30'da dişçim var, yaz bakalım");
  CHECK(zkI.d == ZK_BEKLER && dxSozMod == DZ_DINLE && zkM.size() == 1);
  kabuk(500);
  CHECK(D.an == GA_DINLE);
  tap(60, 220);
  CHECK(!kbm.active && toastUntil);  // cevap beklenirken yeni soru yok
  kabuk(3000);
  shot("x-sohbet-dusun");
  google(200, cevapJson("ruh: alay\nDişine kaynak yapsan daha ucuza gelirdi. Yazdım, unutma.\nPLAN|2027-01-05 18:30|Dişçi"));
  CHECK(zkM.size() == 3 && zkM[1].kim == ZM_DAXEN && zkM[1].ruh == ZR_ALAY && zkM[1].t.indexOf("PLAN") < 0 && zkM[2].kim == ZM_BILGI);
  CHECK(ajListe().size() == 1 && dxSozMod == DZ_BITTI && D.an == GA_KONUS);
  kabuk(400);
  shot("x-sohbet-cevap");
  CHECK(googleGovde.indexOf("{AD}") < 0 && googleGovde.indexOf("Kartı Çırak yazıyor") > 0 && googleGovde.indexOf(ornekAnahtar()) < 0);
  CHECK(googleGovde.indexOf("KART: şu an 2027-01-04 14:0") > 0 && googleGovde.indexOf("Planlar: yok.\\nYarın 18:30'da") > 0);
  CHECK(googleGovde.indexOf("\"maxOutputTokens\":300") > 0 && googleGovde.indexOf("\"thinkingLevel\":\"minimal\"") > 0);
  auto say = [](const String& s, const char* a) {
    int n = 0;
    for (int i = -1; (i = s.indexOf(a, i + 1)) >= 0;) n++;
    return n;
  };
  auto gecerli = [](const String& s) { return jsGez(s, [](const String&, const String&) {}); };
  CHECK(gecerli(googleGovde));
  // silme: numara isteğe giren listeye göre
  zkSor("Dişçiyi sil \"hemen\" \\ tamam mı");
  google(200, cevapJson("ruh: keyif\nKorktun demek.\nSIL|1\nSIL|7"));
  CHECK(ajListe().empty() && zkM.back().t == "Plan silindi: Dişçi");
  CHECK(gecerli(googleGovde) && googleGovde.indexOf("\\\"hemen\\\" \\\\ tamam") > 0 && say(googleGovde, "\"role\":\"model\"") == 1 && googleGovde.indexOf("Plan eklendi") < 0);
  CHECK(googleGovde.indexOf("ruh: alay\\nDişine") > 0);
  // uzun konuşma: istek küçük kalır, geçmiş sınırlı
  String uzun;
  for (int i = 0; i < 60; i++) uzun += "Uzun bir cümle daha geliyor. ";
  for (int i = 0; i < 20; i++) {
    zkSor("soru " + String(i));
    google(200, cevapJson("ruh: sakin\n" + uzun.substring(0, 200 + i * 60)));
  }
  size_t boy = 0;
  for (auto& m : zkM) {
    boy += m.t.length();
    CHECK(m.t.length() <= (unsigned)ZK_BOY);
  }
  CHECK((int)zkM.size() <= ZK_SAKLA && boy <= (unsigned)ZK_TOPLAM && googleGovde.length() < 12000 && gecerli(googleGovde));
  CHECK(say(googleGovde, "\"role\"") <= ZK_GIDEN && zkBulut().length() < 9000 && gecerli(zkBulut()));
  printf("    istek en çok %d bayt, bulut kopyası %d bayt\n", (int)googleGovde.length(), (int)zkBulut().length());
  // kaydırma ve tam boy
  dxSozAyar(DZ_YOK);
  kabuk(100);
  int t0 = sbToplam;
  CHECK(t0 > sbSatN() && sbKay == 0);
  drag(150, 140, 150, 200);
  CHECK(sbKay >= 2 && sbKay <= 3 && !sbGenis);
  tap(150, 160);
  CHECK(sbGenis && !dxVar);
  shot("x-sohbet-genis");
  drag(150, 60, 150, 200);
  int k1 = sbKay;
  CHECK(k1 > 3);
  for (int i = 0; i < 40; i++) drag(150, 50, 150, 200);
  CHECK(sbKay == std::max(0, sbToplam - sbSatN()));
  shot("x-sohbet-ust");
  tap(12, 12);  // geri: önce normal boy
  CHECK(dxSohbette() && !sbGenis && dxVar);
  // yeniden başlayınca konuşma SD'den sürer
  auto eski = zkM;
  zkM.clear(), zkMYuklu = false;
  zkMOku();
  CHECK(zkM.size() == eski.size());
  for (size_t i = 0; i < zkM.size() && i < eski.size(); i++) CHECK(zkM[i].t == eski[i].t && zkM[i].kim == eski[i].kim && zkM[i].at == eski[i].at && zkM[i].ruh == eski[i].ruh);
  // buluttan: yalnız kartta konuşma yokken
  String bulut = zkBulut();
  zkM.clear();
  zkBuluttan("{\"m\":[{\"k\":0");
  CHECK(zkM.empty());
  zkBuluttan(bulut);
  CHECK(zkM.size() == eski.size() && zkM.back().t == eski.back().t);

  // hatalar
  zkSor("internet var mı");
  google(503, "");
  CHECK(zkSonHata.indexOf("503") > 0 && zkM.back().kim == ZM_BEN && !dxSozMod && dxP == DP_HATA);
  shot("x-sohbet-hata");
  adim(60);
  tap(150, 190);  // dokun: aynı soru yeniden, geçmişe ikinci kez yazılmaz
  CHECK(zkI.d == ZK_BEKLER && !zkSonHata.length() && zkM.back().t == "internet var mı" && zkM[zkM.size() - 2].kim == ZM_DAXEN);
  google(200, cevapJson("ruh: sakin\nVarmış."));
  CHECK(zkM.back().t == "Varmış.");
  g_wifi = false;
  zkSor("orada mısın");
  CHECK(zkI.d == ZK_BOS && zkSonHata == "Wi-Fi bağlı değil");
  g_wifi = true;
  zkGonderSon();
  g_ms += 26000;  // ağ görevi alamadı
  kabuk(50);
  CHECK(zkI.d == ZK_BOS && zkSonHata.indexOf("meşgul") > 0);
  zkMSil();
  CHECK(zkM.empty() && !SD.exists(ZK_DOSYA) && zkBulut() == "null");
  zkSonHata = "";

  // olay: yalnız ana ekranda, 5 dakikada bir; sohbette görünmez, hata olursa iz bırakmaz
  CHECK(!zkOlay("sohbet ekranındayken"));
  homeShow();
  zkOlayAt = 0;
  CHECK(zkOlay("Cama yumruk atıldı.") && !zkOlay("ikincisi"));
  google(200, cevapJson("ruh: kizgin\nCamı sen mi ödeyeceksin?"));
  CHECK(googleGovde.indexOf("[KART OLAYI] Cama yumruk") > 0 && googleGovde.indexOf("\"maxOutputTokens\":120") > 0);
  CHECK(dxSozMod == DZ_BITTI && dxSozSon == SQ_DIKDIK && zkM.size() == 2);
  kabuk(500);
  shot("x-olay");
  CHECK(!zkOlay("erken") && zkI.d == ZK_BOS);
  g_ms += 301000;
  CHECK(zkOlay("Yine"));
  google(500, "");
  CHECK(zkM.size() == 2 && !dxSozMod);
  dxSozAyar(DZ_YOK);

  // kartın kendi fark ettikleri: yumruk, SD, uzun kopma, odak; bekleyen olay iki dakikada unutulur
  auto olay = [](const char* parca) {
    zkOlayAt = 0, dxOlay = 0;
    zkMSil();
    return [parca] {
      kabuk(100);
      bool ok = zkI.d == ZK_BEKLER && zkI.tur == ZT_OLAY && zkM.size() && zkM.back().kim == ZM_OLAY && zkM.back().t.indexOf(parca) >= 0;
      if (zkI.d == ZK_BEKLER) google(500, "");
      dxSozAyar(DZ_YOK);
      return ok;
    };
  };
  {
    auto k = olay("yumruk");
    dxOlayYaz(DE_YUMRUK);
    CHECK(k());
  }
  {
    auto k = olay("SD kart");
    kabuk(50);
    sdOk = false;
    CHECK(k());
    sdOk = true;
    kabuk(50);
  }
  {
    auto k = olay("Wi-Fi 11 dakika");
    kabuk(50);
    g_wifi = false;
    kabuk(50);
    g_ms += 11 * 60000 + 5000;
    kabuk(50);
    CHECK(zkI.d == ZK_BOS);
    g_wifi = true;
    CHECK(k());
  }
  {
    auto k = olay("odak bitti");
    dxPomoDone();
    CHECK(k());
  }
  {
    olay("");
    zkOlayAt = g_ms | 1;  // az önce konuştu
    dxOlayYaz(DE_YUMRUK);
    kabuk(2000);
    CHECK(dxOlay == DE_YUMRUK && zkI.d == ZK_BOS);
    dxOlayYaz(DE_SD), dxOlayYaz(DE_GECE);
    CHECK(dxOlay == DE_SD);
    g_ms += 121000;
    kabuk(50);
    CHECK(!dxOlay && zkI.d == ZK_BOS);
  }
  bekle([] { return dxP == DP_BOS; }, 300);
  setClock(2027, 1, 4, 14, 1);

  // plan vakti: bildirim hemen, sözü arkadan; başka uygulamadayken bildirim balonuyla
  cfg.speaker = 1, g_beeps = 0;
  setClock(2027, 1, 4, 15, 58);
  kabuk(1500);
  ajEkle(ajCoz("2027-01-04 16:00"), "Ekmek al");
  homeShow();
  CHECK(homeInfoKind == HI_PLAN);
  shot("x-ana-plan");
  tap(60, 90);  // bilgi satırı → planlar
  CHECK(dxSohbette() && sbPlan);
  shot("x-planlar");
  tap(12, 12), tap(12, 12);
  CHECK(shScreen == SH_HOME && homeInfoKind == HI_PLAN);
  openApp(AID_CALC);
  noticeLoad();  // önceki sınamaların SD'de bıraktığı liste şimdi yüklensin, sayımı bozmasın
  notices.clear();
  size_t bn = notices.size();
  setClock(2027, 1, 4, 16, 0);
  kabuk(1100);
  CHECK(notices.size() == bn + 1 && notices.back().msg == "Plan vakti: 16:00 Ekmek al" && g_beeps == 3 && toastUntil);
  CHECK(zkI.d == ZK_BEKLER && zkI.tur == ZT_OLAY);
  google(200, cevapJson("ruh: alay\nEkmek kendi gelmez."));
  CHECK(shScreen == SH_APP && zkM.back().t == "Ekmek kendi gelmez.");
  kabuk(3000);
  // anahtarsız: yalnız bildirim
  zkAnahtarYaz("");
  CHECK(!zkVar && !zkAnahtar().length());
  setClock(2027, 1, 4, 16, 30);
  ajEkle(ajCoz("2027-01-04 16:31"), "Çayı kapat");
  setClock(2027, 1, 4, 16, 31);
  kabuk(1100);
  CHECK(notices.back().msg == "Plan vakti: 16:31 Çayı kapat" && zkI.d == ZK_BOS);
  kabuk(3000);
  // elle plan
  openApp(AID_DAXEN);
  tap(280, 220);
  CHECK(sbPlan);
  tap(160, 220);
  yaz("18:30 Dişçi");
  CHECK(ajListe().size() == 1 && ajListe(true).size() == 3);  // bugün vakti geçen iki plan da listede
  kabuk(3000);
  auto sec = [&](int y, int c) {  // satıra dokun, penceredeki düğme
    tap(100, HDR_H + 20 + y * SBP_ROW);
    CHECK(ov.kind == OV_DIALOG);
    if (c == 2) shot("x-plan-sil");
    cb = ov.cb;
    kapatPencere();
    cb(c);
  };
  sec(0, 1);
  CHECK(ajListe(true)[0].bitti && ajListe(true)[0].ad == "Ekmek al");
  sbDraw(true);
  shot("x-plan-bitti");
  sec(0, 1);
  CHECK(!ajListe(true)[0].bitti);
  sec(2, 1);
  homeShow();
  CHECK(homeInfoKind != HI_PLAN);  // biten plan ana ekranda sıradaki diye durmaz
  openApp(AID_DAXEN);
  g_wifi = false;
  kabuk(50);
  shot("x-sohbet-cevrimdisi");
  CHECK(!sbBagli);
  g_wifi = true;
  tap(280, 220), tap(250, 220);
  CHECK(curApp == appTable()[AID_TODO]);
  openApp(AID_DAXEN);
  tap(280, 220);
  sec(2, 2), sec(1, 2), sec(0, 2);
  CHECK(ajListe(true).empty());
  ajTakvimOku("{\"p\":[{\"t\":" + String(ajCoz("2027-01-07 09:00")) + "000,\"a\":\"Toplantı\"}]}");
  sbDraw(true);
  tap(100, HDR_H + 20);
  CHECK(ov.kind == OV_DIALOG && ov.opts.size() == 2);  // takvimdeki yalnız bitti sayılır
  kapatPencere();
  ajTakvim.clear();
  CHECK(olc.fark == 0 && olc.sizan == 0);
  zkMSil();
  zkAdYaz("");
  cfg.speaker = 0;
  homeShow();
}

static void testDoktor() {
  group("kart doktoru: ölçüm, özet, Kendini sına");
  setClock(2027, 1, 5, 12, 0);
  g_wifi = true, sdOk = true;
  homeShow();
  dkN = dkI = dkBek = 0;
  openApp(AID_CALC);
  kabuk(301000);
  CHECK(dkN >= 1 && dkBek == dkN);
  int n0 = dkN;
  kabuk(280000);
  g_ms += 700;  // ekran 700 ms dondu
  g_wifi = false;
  kabuk(100);
  g_wifi = true;
  kabuk(25000);
  CHECK(dkN == n0 + 1 && !strcmp(dkAl(0).app, "Hesap makinesi") && dkAl(0).uzun >= 700 && dkAl(0).uzun < 800 && dkAl(0).kop == 1);
  CHECK(dkAl(0).blok == g_heapMax / 1024 && dkAl(0).rssi < 0 && dkAl(0).kare >= 20);
  kabuk(20000);
  homeShow();  // 20 saniyeden uzun kullanılmış ekrandan çıkınca satır
  kabuk(100);
  CHECK(dkN == n0 + 2 && !strcmp(dkAl(0).app, "Hesap makinesi"));
  kabuk(5000);
  openApp(AID_NOTES);  // kısa uğrama sonrakine eklenir
  kabuk(100);
  CHECK(dkN == n0 + 2);
  kabuk(25000);
  homeShow();
  kabuk(100);
  CHECK(dkN == n0 + 3 && !strcmp(dkAl(0).app, "Notlar"));
  String o = dkOzet();
  printf("    %s\n", o.c_str());
  CHECK(o.indexOf("en uzun takılma 7") > 0 && o.indexOf("(Hesap makinesi)") > 0 && o.indexOf("kopma 1") > 0 && o.indexOf("EvAgi") < 0 && o.indexOf("192.168") < 0);
  CHECK(zkKart("kart neden kasıyor").indexOf("Kartın ölçümleri: son") > 0 && zkKart("hava nasıl").indexOf("ölçüm") < 0);
  uint16_t no = 199;
  int n = 0;
  String g = dkBulutGovde(no, n);
  std::set<std::string> yer;
  CHECK(jsGez(g, [&](const String& y, const String&) { yer.insert(y.substring(0, y.indexOf('.')).c_str()); }));
  CHECK(n == dkBek && (int)yer.size() == n && yer.count("o199") && yer.count("o0") && no == n - 1);
  for (int i = 0; i < 40; i++) dkEkle(dkAl(0));
  CHECK(dkN == DK_RAM && dkBek == DK_RAM && dkOzet().length() < 500);

  openApp(AID_SETTINGS);
  setGo(SP_SYSTEM);
  shot("x-sistem");
  tap(80, 224);
  CHECK(!strcmp(curApp->name, "Kendini sına"));
  shot("x-sina-dokun");
  for (auto& p : SINA_NOKTA) tap(p[0] + 4, p[1] - 3);
  CHECK(sinaAdim > SINA_DOKUN && sinaS[SINA_DOKUN].d == KS_IYI && sinaSapma == 5);
  for (int i = 0; i < 200 && sinaAdim < SINA_BULUT; i++) kabuk(25);
  CHECK(sinaAdim == SINA_BULUT);
  kabuk(400);
  CHECK(dkBulut == 1);
  dkBulutMs = 840, dkBulut = 2;
  kabuk(1000);
  CHECK(sinaAdim == SINA_N && sinaS[SINA_SD].d == KS_IYI && sinaS[SINA_BULUT].t == "840 ms" && !SD.exists("/daxen/sys/sina.tmp"));
  shot("x-sina");
  CHECK(dkSinaGonder && dkRapor.indexOf("Bulut: iyi, 840 ms") > 0 && dkRapor.indexOf("EvAgi") < 0 && dkRapor.indexOf("192.168") < 0 && SD.exists("/daxen/sys/sina.txt"));
  // kötü günler: dokunulmaz, bellek az, SD yok, internet yok, çökme kaydı
  tap(12, 12);
  CHECK(!strcmp(curApp->name, "Ayarlar") && setPage == SP_SYSTEM);
  uint32_t hm = g_heapMax;
  g_heapMax = 20 * 1024, sdOk = false, g_wifi = false;
  diagLastCrash = "görev net, PC 0x400d1234, neden 28";
  tap(80, 224);
  kabuk(21000);
  kabuk(4000);
  CHECK(sinaAdim == SINA_N && sinaS[SINA_DOKUN].d == KS_YOK && sinaS[SINA_BELLEK].d == KS_KOTU && sinaS[SINA_SD].d == KS_YOK && sinaS[SINA_WIFI].d == KS_YOK && sinaS[SINA_BULUT].d == KS_YOK);
  CHECK(dkRapor.indexOf("Çökme: görev net") > 0 && dkOzet().indexOf("çöktü") > 0);
  shot("x-sina-kotu");
  g_wifi = true;
  tap(12, 12);
  tap(80, 224);
  for (int i = 0; i < 3; i++) tap(160, 100);
  CHECK(sinaS[SINA_DOKUN].d == KS_KOTU);
  kabuk(23000);  // ağ görevi hiç yanıt vermez
  CHECK(sinaAdim == SINA_N && sinaS[SINA_BULUT].d == KS_KOTU);
  g_heapMax = hm, sdOk = true;
  diagLastCrash = "";
  dkBulut = 0, dkSinaGonder = dkCokmeGonder = false;
  homeShow();
}
