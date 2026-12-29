// Daxen'in elleri: gündelik terminal komutları, çıktının maskelenmesi, cevaptaki KOMUT satırlarının çalışması,
// ekranda izin, tur sınırı, planın bitirilmesi
static std::string cik(const char* komut, bool* oldu = nullptr) {
  CmdOut o = termExec(komut);
  if (oldu) *oldu = o.oldu;
  std::string s;
  for (auto& l : o.lines) s += (s.empty() ? "" : "\n") + std::string(l.c_str());
  return s;
}
static bool var(const std::string& s, const char* a) { return s.find(a) != std::string::npos; }

static void testKomutlar() {
  group("gündelik komutlar: alarm, sayaç, odak, yapılacak, plan, not, ekran, bilgi");
  bool ok;
  setClock(2027, 1, 4, 14, 0);
  sdOk = true;
  alarmN = 0, alarmsLoaded = true;
  CHECK(cik("alarm") == "Alarm yok" && cik("alarm kur 07:30 hafta içi", &ok) == "Alarm kuruldu: 07:30 Hafta içi" && ok);
  CHECK(cik("ALARM KUR 7.05") == "Alarm kuruldu: 07:05 Bir kez" && cik("alarm kur 22:00 her gün") == "Alarm kuruldu: 22:00 Her gün");
  struct { const char* s; uint8_t b; } G[] = {{"pazartesi", 1}, {"pazar", 64}, {"cuma", 16}, {"cumartesi", 32}, {"salı ve çarşamba, perşembe", 14}, {"Pzt Cmt", 33}, {"hafta sonu", 0x60}, {"", 0}, {"bugün", 0}, {"cumartesi pazar", 0x60}};
  for (auto& g : G) CHECK(kmGunler(cmdAd(g.s)) == g.b);
  CHECK(var(cik("alarm kur 25:00", &ok), "SS:DD") && !ok && var(cik("alarm kur", &ok), "Kullanım") && !ok && var(cik("alarm kur yarın"), "SS:DD"));
  CHECK(cik("alarm kapat 2") == "Alarm kapandı: 07:05" && cik("alarm") == "1) 07:30 Hafta içi\n2) 07:05 Bir kez (kapalı)\n3) 22:00 Her gün");
  CHECK(cik("alarm sil 1") == "Alarm silindi: 07:30 Hafta içi" && alarmN == 2 && alarms[0].m == 5 && var(cik("alarm sil 9"), "1–2") && var(cik("alarm sil x"), "Böyle"));
  for (int i = 0; i < 8; i++) termExec("alarm kur 10:0" + String(i));
  CHECK(alarmN == 6 && var(cik("alarm kur 11:11"), "dolu"));
  alarmsLoad();
  CHECK(alarmN == 6);
  while (alarmN) termExec("alarm sil 1");
  // sayaç
  CHECK(cik("sayac") == "Sayaç çalışmıyor" && cik("sayaç kur 10") == "Sayaç başladı: 10 dk" && cdRunning && cik("sayac") == "Kalan 10 dk");
  CHECK(cik("sayac kur 90 sn") == "Sayaç başladı: 1 dk 30 sn" && cik("sayac kur 1 saat 30 dakika") == "Sayaç başladı: 1 sa 30 dk" && cik("sayac kur 45 saniye") == "Sayaç başladı: 45 sn");
  CHECK(var(cik("sayac kur"), "Kullanım") && var(cik("sayac kur 0"), "arası") && var(cik("sayac kur 99999999999 saat"), "arası") && var(cik("sayac kur bok"), "arası"));
  CHECK(cik("sayac dur") == "Sayaç durdu" && !cdRunning);
  // odak
  timerReset();
  CHECK(var(cik("odak"), "Odak çalışmıyor") && var(cik("odak basla pomodoro"), "25 dk") && swRunning && cfg.pomodoro && var(cik("odak basla"), "Zaten"));
  g_ms += 120000;
  CHECK(var(cik("odak dur"), "2 dk") && !swRunning && var(cik("odak başla"), "sürüyor") && var(cik("odak bitir"), "Odak bitti: 2 dk"));
  timerReset();
  CHECK(cik("odak sessiz ac") == "Bildirimler ve oyunlar 3 saat kapalı" && focusOn && cik("odak sessiz kapat") == "Bildirimler açık" && !focusOn);
  CHECK(var(cik("odak zıpla"), "odak basla"));  // seçenekleri gösterir
  // yapılacaklar
  todos.clear(), todoLoaded = true;
  CHECK(cik("yapilacak") == "Liste boş" && cik("yapılacak ekle Ali'nin \"kitabını\" geri ver, sonra uğra da çay iç bir ara") == "Yapılacaklara eklendi: Ali'nin \"kitabını\" geri ver, sonra uğra da çay iç bir ara");
  CHECK(cik("yapilacak ekle Fatura") == "Yapılacaklara eklendi: Fatura" && cik("yapilacak bitir 1", &ok).substr(0, 7) == "Bitti: " && ok);
  CHECK(zkIsler(8) == "2) Fatura" && var(cik("yapilacak"), "(bitti)\n2) Fatura") && zkKart().endsWith(" Yapılacaklar: 2) Fatura."));
  todoLoad();
  CHECK(todos.size() == 2 && todos[0].done && cik("yapilacak sil 2") == "Silindi: Fatura" && todos.size() == 1);
  todos.clear(), todoSave();
  // plan
  ajKart.clear(), ajTakvim.clear();
  CHECK(cik("plan") == "Plan yok" && cik("plan ekle 18:30 Dişçi") == "Plan eklendi: Bugün 18:30 Dişçi" && cik("plan ekle 2027-01-05 09:00 Kahve") == "Plan eklendi: Yarın 09:00 Kahve");
  CHECK(cik("plan ekle 15:00 Ekmek") == "Plan eklendi: Bugün 15:00 Ekmek" && var(cik("plan ekle Dişçi"), "Önce saat") && var(cik("plan ekle 2027-01-04 10:00 geçmiş"), "Eklenemedi"));
  CHECK(cik("plan bitir 1") == "Plan bitti: Ekmek" && cik("plan") == "1) Bugün 15:00 Ekmek (bitti)\n2) Bugün 18:30 Dişçi\n3) Yarın 09:00 Kahve");
  uint32_t son = ajCoz("2027-01-04 14:59");
  CHECK(ajVakti(son, ajCoz("2027-01-04 15:00")).empty());  // biten plan hatırlatılmaz
  setClock(2027, 1, 4, 19, 0);
  CHECK(cik("plan") == "1) Bugün 15:00 Ekmek (bitti)\n2) Bugün 18:30 Dişçi (vakti geçti)\n3) Yarın 09:00 Kahve" && ajListe().size() == 1);
  ajKart.clear(), ajBitik.clear(), ajYuklu = false;  // yeniden başladı
  CHECK(ajListe(true).size() == 3 && ajListe(true)[0].bitti && !ajListe(true)[1].bitti);
  // takvime geçen plan bitmiş kalır; listeden düşenin işareti unutulur
  String j = "{\"p\":[{\"t\":" + String(ajCoz("2027-01-04 15:00")) + "000,\"a\":\"Ekmek\",\"k\":" + String(ajListe(true)[0].kim) + "}]}";
  CHECK(ajTakvimOku(j) && ajListe(true)[0].bitti && ajListe(true)[0].tur == AJ_T);
  setClock(2027, 1, 5, 0, 1);
  CHECK(ajListe(true).size() == 1);
  CHECK(cik("plan sil 1") == "Plan silindi: Kahve" && var(cik("plan bitir 1"), "Liste boş"));
  ajKart.clear(), ajTakvim.clear(), ajKaydet(), ajTamam = false;
  Plan bos;
  ajBitir(bos, false);
  CHECK(ajBitik.empty());
  // notlar
  setClock(2027, 1, 5, 10, 0);
  CHECK(cik("not ekle Süt al, 2 ekmek; \"kapı\" kodu değişti") == "Not yazıldı: Süt al, 2 ekmek; \"kapı\" kodu değişti");
  std::string nl = cik("not");
  CHECK(var(nl, "Süt al, 2 ekmek") && ntsList.empty());
  int no = 0;
  for (size_t i = 0, n = 1; i < nl.size(); i++) {
    if (!nl.compare(i, 7, "Süt al")) no = n;
    if (nl[i] == '\n') n++;
  }
  CHECK(var(cik(("not oku " + std::to_string(no)).c_str()), "kodu değişti") && var(cik("not oku 99"), "Böyle"));
  sdOk = false;
  CHECK(cik("not") == "SD kart takılı değil" && cik("not ekle x") == "SD kart takılı değil" && cik("not oku 1") == "SD kart takılı değil");
  sdOk = true;
  // ekran
  int b0 = cfg.bright, t0 = cfg.theme;
  CHECK(cik("parlaklik %40") == "Parlaklık %40" && cfg.bright == 16 + 40 * 239 / 100 && cik("parlaklık 0") == "Parlaklık %0" && cfg.bright == 16 && var(cik("parlaklik bol"), "sayı"));
  CHECK(cik("tema zümrüt") == "Tema: Zümrüt" && cfg.theme == 2 && var(cik("tema"), "Zümrüt (seçili)") && var(cik("tema mor"), "Temalar"));
  cfg.bright = b0, cfg.theme = t0;
  themeApply(cfg.theme);
  // bilgi
  Weather w0 = weather;
  weather.valid = false;
  CHECK(cik("hava") == "Hava durumu yok");
  weather.valid = true, weather.temp = 7.4, weather.feels = 4, weather.code = 3, weather.hum = 81, weather.wind = 12, weather.days = 2;
  weather.dMin[0] = 3, weather.dMax[0] = 9, weather.dMin[1] = -1, weather.dMax[1] = 5, weather.dRain[1] = 70, weather.dCode[1] = 71;
  CHECK(var(cik("hava"), "Şimdi 7°, hissedilen 4°") && var(cik("hava"), "Yarın: -1–5°") && var(cik("hava"), "%70"));
  weather = w0;
  mkRam = MK_SAMPLE;
  std::string p = cik("piyasa");
  CHECK(std::count(p.begin(), p.end(), '\n') >= 6 && var(p, "Fiyatların saati") && var(cik("piyasa dolar"), "TL") && var(cik("piyasa yokböyle"), "Bulunamadı"));
  mkRam = "";
  mkWant = false;
  if (!SD.exists(MK_FILE)) CHECK(var(cik("piyasa"), "şimdi istendi") && mkWant);
  mkWant = false;
  CHECK(cik("olcum").size() > 20 && cik("bildirim").size() > 3);
  // her satırın eksik ve fazla argümanı: çökmez
  for (auto& c : TL_CMDS)
    if (c.fn != cReboot && c.fn != cGhost && c.fn != cRadar && c.fn != cHistory)
      for (const char* a : {"", " 1", " x", " \"", " 99999999999999999999", " ş ğ ü"}) {
        if (c.level) continue;
        termExec(String(c.name) + (c.sub ? " " + String(c.sub) : String()) + a);
        ov = Overlay();
        if (kbm.active) kbmFinish(false);
      }
  std::vector<String> bosalt;
  ndDrain(bosalt);
  homeShow();
  timerReset();
  cdRunning = false, focusOn = false, alarmN = 0, shotAt = 0;
  alarmsSave();
  cfg.bright = b0, cfg.theme = t0;
  themeApply(cfg.theme);
  todos.clear(), todoSave();
  ajKart.clear(), ajTakvim.clear(), ajKaydet();
}

static void testMaske() {
  std::vector<String> g = {"Komşu Ağı 5G", "EvAgi", "", "x"};
  auto m = [&](const char* s) { return zkMaske(s, g); };
  CHECK(m("Ağ: EvAgi, komşu Komşu Ağı 5G.") == "Ağ: [gizli], komşu [gizli]." && m("x y") == "x y");
  CHECK(m("Adres: 192.168.1.40 / 255.255.255.0") == "Adres: [ip] / [ip]" && m("tcp 140.82.121.4:443 61 ms") == "tcp [ip]:443 61 ms" && m("10.0.0.1.") == "[ip].");
  CHECK(m("BSSID: AA:BB:cc:0d:1E:ff · kanal 6") == "BSSID: [mac] · kanal 6" && m("aa-bb-cc-dd-ee-ff") == "[mac]");
  CHECK(m("12:33:05 fw-999 2.0.17 v1.2.3 29.12.2026 18:30") == "12:33:05 fw-999 2.0.17 v1.2.3 29.12.2026 18:30");
  CHECK(m(("anahtar " + ornekAnahtar() + "9.").c_str()).indexOf("AIza") < 0 && m("çok uzun ama düz bir cümle, sorun yok") == "çok uzun ama düz bir cümle, sorun yok");
  for (int i = 0; i < 2000; i++) {
    static const char* const P[] = {"1", "192", ".", ":", "a", "f0", "-", " ", "ş", "EvAgi", "\n", "_", "999"};
    String s;
    for (int j = dxR(24); j > 0; j--) s += P[dxR(13)];
    m(s.c_str());
  }
}

static void testEller() {
  group("Daxen'in elleri: komut çalıştırma, izin, maskeleme, tur sınırı");
  testMaske();
  // istemde yazılı her komut gerçekten var
  String el = DX_ELLER;
  el = el.substring(el.indexOf("numaradır:") + 11);
  el = el.substring(0, el.indexOf("\n\nCLAUDE\n"));  // ardından Claude'a yazma kuralı gelir
  el.trim();
  el.replace("\n", ", ");
  int say = 0;
  for (int a = 0; a < (int)el.length();) {
    int b = el.indexOf(", ", a), son;
    if (b < 0) b = el.length();
    String s = el.substring(a, b), ad;
    bool v;
    a = b + 2;
    const Cmd* c = cmdBul(TL_CMDS, sizeof TL_CMDS / sizeof TL_CMDS[0], s, son, ad, v);
    CHECK(c && !c->level && (c->sub || s.indexOf(' ') < 0 || c->maxA));
    if (!c) printf("    yok: %s\n", s.c_str());
    say++;
  }
  CHECK(say > 40);
  setClock(2027, 1, 4, 14, 0);
  g_wifi = true, sdOk = true;
  zkAnahtarYaz(ornekAnahtar());
  zkMSil();
  homeShow();
  openApp(AID_DAXEN);
  kabuk(100);
  // iş yapan komut: söz hemen, ikinci istek yok
  zkSor("Sabah yediye alarm kur, bir de ekmek yaz");
  google(200, cevapJson("ruh: alay\nKurdum. Kalkmayacaksın ama olsun.\nKOMUT|alarm kur 07:00 hafta içi\nKOMUT: `yapilacak ekle Ekmek`"));
  kabuk(100);
  CHECK(alarmN == 1 && alarms[0].days == 0x1F && todos.size() == 1 && todos[0].text == "Ekmek" && !zkMesgul() && zkTurN == 0);
  CHECK(zkM.size() == 4 && zkM[1].kim == ZM_DAXEN && zkM[1].t.indexOf("KOMUT") < 0 && zkM[2].kim == ZM_KOMUT && zkM[2].t == "alarm kur 07:00 hafta içi\nAlarm kuruldu: 07:00 Hafta içi");
  CHECK(googleGovde.indexOf("ELLERİN") > 0 && googleGovde.indexOf("{AD}") < 0);
  CHECK(sbDurum == ZK_BOS);  // alt çubuk yeniden yazmaya açık
  shot("x-el-is");
  // bilgi getiren komut: çıktı maskelenip döner, söz ondan sonra
  auto say2 = [](const String& s, const char* a) {
    int n = 0;
    for (int i = -1; (i = s.indexOf(a, i + 1)) >= 0;) n++;
    return n;
  };
  auto gecerli = [](const String& s) { return jsGez(s, [](const String&, const String&) {}); };
  zkSor("Wi-Fi ne âlemde");
  google(200, cevapJson("ruh: dusunce\nKOMUT|wifi status"));
  CHECK(zkI.d == ZK_BEKLER && zkTurN == 1 && dxSozMod == DZ_DUSUN && zkM.back().kim == ZM_KOMUT);
  shot("x-el-bilgi");
  google(200, cevapJson("ruh: sakin\nÇekiyor işte, neyini soruyorsun."));
  CHECK(gecerli(googleGovde) && googleGovde.indexOf("KOMUT|wifi status\"}]},{\"role\":\"user\"") > 0 && googleGovde.indexOf("[TERMİNAL]\\n> wifi status\\n") > 0);
  CHECK(googleGovde.indexOf("[TERMİNAL]\\n> alarm kur 07:00") > 0 && googleGovde.indexOf("[ip]") > 0 && googleGovde.indexOf("[mac]") > 0);
  std::vector<String> gz = zkGizli();
  for (auto& w : gz)
    if (w.length() > 3) CHECK(googleGovde.indexOf(w) < 0 && zkBulut().indexOf(w) < 0);
  CHECK(googleGovde.indexOf("192.168.") < 0 && !zkMesgul() && zkM.back().t.startsWith("Çekiyor"));
  // roller sırayla
  String son;
  jsGez(googleGovde, [&](const String& y, const String& d) {
    if (!y.startsWith("contents.") || !y.endsWith(".role")) return;
    CHECK(d != son && (son.length() || d == "user"));
    son = d;
  });
  CHECK(son == "user");
  // ağ aracı: önce ekranda izin, çıktı bitince döner
  ndConsented = false, g_ndYavas = true;
  zkSor("internet var mı bak");
  google(200, cevapJson("ruh: sakin\nKOMUT|wifi test\nKOMUT|memory"));
  CHECK(ov.kind == OV_DIALOG && ov.opts.size() == 2 && zkI.d == ZK_BOS && zkMesgul() && !g_ndBusy);
  shot("x-el-izin");
  CHECK(!zkSor("bekleme") && zkM.back().kim == ZM_BEN);
  ovTap(ov.x + ov.w - 30, ov.y + ov.h - 20);
  kabuk(200);
  CHECK(ndConsented && g_ndBusy && zkE.d == EL_AG && zkI.d == ZK_BOS);
  shot("x-el-ag");
  g_ndBusy = g_ndYavas = false;
  kabuk(100);
  CHECK(zkI.d == ZK_BEKLER && zkM[zkM.size() - 2].t.indexOf("internet var") > 0 && zkM[zkM.size() - 2].t.indexOf("140.") < 0 && zkM.back().t.startsWith("memory\n"));
  // yeni komut ister: en çok üç tur
  int g0 = googleN;
  for (int i = 0; i < 6 && zkI.d == ZK_BEKLER; i++) google(200, cevapJson("ruh: sakin\nKOMUT|uptime")), kabuk(50);
  CHECK(googleN - g0 == 3 && !zkMesgul() && googleGovde.indexOf("Başka komut çalışmaz") > 0 && gecerli(googleGovde));
  CHECK(dxSozMod != DZ_DUSUN);
  kabuk(100);
  // hiç bitmeyen ağ işi kesilir
  g_ndYavas = true;
  zkSor("tara");
  google(200, cevapJson("ruh: sakin\nKOMUT|wifi scan"));
  CHECK(!ov.kind && zkE.d == EL_AG);
  kabuk(31000);
  CHECK(!g_ndBusy && zkI.d == ZK_BEKLER && zkM.back().t.indexOf("çok sürdü") > 0);
  g_ndYavas = false;
  google(200, cevapJson("ruh: sakin\nOlmadı."));
  // izin verilmezse çalışmaz, modele söylenir
  zkSor("8.8.8.8'e ping at");
  google(200, cevapJson("ruh: sakin\nKOMUT|wifi ping 8.8.8.8"));
  CHECK(ov.kind == OV_DIALOG);
  ovTap(ov.x + 30, ov.y + ov.h - 20);
  kabuk(100);
  CHECK(!ov.kind && zkI.d == ZK_BEKLER && zkM.back().t == "wifi ping 8.8.8.8\nEkranda izin verilmedi, çalışmadı");
  google(200, cevapJson("ruh: alay\nİzin vermedin, ben ne yapayım."));
  // cevapsız kalan pencere bir dakikada kapanır
  zkSor("ping");
  google(200, cevapJson("ruh: sakin\nKOMUT|wifi ping a.b"));
  kabuk(61000);
  CHECK(!ov.kind && zkI.d == ZK_BEKLER);
  google(200, cevapJson("ruh: sakin\nTamam."));
  // PIN isteyen iş: çalışmaz, model duyar
  zkSor("günlüğü sil");
  google(200, cevapJson("ruh: sakin\nKOMUT|logs clear"));
  CHECK(!ov.kind && zkM.back().t.indexOf("geliştirici yetkisi") > 0);
  google(200, cevapJson("ruh: sakin\nPIN lazım, dev yaz."));
  // onay isteyen iş: kartın kendi penceresi açılır, Daxen basamaz
  zkSor("yeniden başlat");
  google(200, cevapJson("ruh: keyif\nSen onayla.\nKOMUT|reboot"));
  CHECK(ov.kind == OV_DIALOG && ov.title == "Yeniden başlatılsın mı?" && !zkMesgul());
  kapatPencere();
  // olmayan komut ve uzun çıktı
  zkSor("rm -rf");
  google(200, cevapJson("ruh: sakin\nKOMUT|rm -rf /\nKOMUT|help\nKOMUT|logs 60\nKOMUT|uptime"));
  CHECK(zkI.d == ZK_BEKLER);
  int nk = 0;
  for (size_t i = zkM.size() - 1; i && zkM[i].kim == ZM_KOMUT; i--, nk++) CHECK(zkM[i].t.length() < 700);
  CHECK(nk == 3);  // en çok üç satır
  google(200, cevapJson("ruh: sakin\nYok öyle bir şey."));
  CHECK(googleGovde.indexOf("Bilinmeyen komut: rm") > 0 && gecerli(googleGovde) && googleGovde.length() < 12500);
  for (auto& m : zkM) CHECK(m.kim != ZM_KOMUT || m.t.length() <= 160);  // iş bitince başı kalır
  printf("    istek %d bayt\n", (int)googleGovde.length());
  // ikinci istek düşerse: dokununca çıktılarla yeniden sorulur
  zkSor("bellek");
  google(200, cevapJson("ruh: sakin\nKOMUT|memory"));
  google(503, "");
  CHECK(zkSonHata.length() && !zkMesgul());
  tap(100, 150);
  CHECK(zkI.d == ZK_BEKLER && zkM.back().kim == ZM_KOMUT);
  google(200, cevapJson("ruh: sakin\nYeter sana."));
  // kartın kendi olayında komut çalışmaz
  homeShow();
  kabuk(100);
  zkOlayAt = 0;
  int al = alarmN;
  CHECK(zkOlay("Cama yumruk atıldı."));
  google(200, cevapJson("ruh: kizgin\nVurma lan.\nKOMUT|alarm kur 05:00"));
  kabuk(100);
  CHECK(alarmN == al && !zkMesgul() && googleGovde.indexOf("ELLERİN") < 0);
  // başka uygulamadayken: izin penceresi açılmaz, yapılan iş balonla bildirilir
  zkSor("not oku");
  openApp(AID_CALC);
  google(200, cevapJson("ruh: sakin\nAl.\nKOMUT|not oku 1\nKOMUT|parlaklik 100"));
  kabuk(100);
  CHECK(!ov.kind && zkI.d == ZK_BEKLER && toastUntil && cfg.bright == 255);
  google(200, cevapJson("ruh: sakin\nOlmadı."));
  homeShow();
  // uzun kullanım: bellekteki konuşma ve istek sınırlı kalır
  openApp(AID_DAXEN);
  for (int i = 0; i < 12; i++) {
    zkSor("durum " + String(i));
    for (int t = 0; t < 3; t++) google(200, cevapJson("ruh: sakin\nKOMUT|help\nKOMUT|sysinfo\nKOMUT|apps")), kabuk(50);
    google(200, cevapJson("ruh: sakin\nTamam " + String(i)));
    CHECK(googleGovde.indexOf("durum " + String(i)) > 0 && gecerli(googleGovde) && googleGovde.length() < 14000);
    CHECK(zkM.back().t == "Tamam " + String(i) && zkBulut().length() < 9500 && gecerli(zkBulut()));
  }
  printf("    en uzun istek %d bayt\n", (int)googleGovde.length());
  auto eski = zkM;  // SD'den ve buluttan geri gelir
  String bulut = zkBulut();
  zkM.clear(), zkMYuklu = false;
  zkMOku();
  CHECK(zkM.size() == eski.size());
  zkM.clear();
  zkBuluttan(bulut);
  CHECK(zkM.size() == eski.size() && zkM[1].kim == eski[1].kim);
  zkAnahtarYaz("");
  zkMSil();
  todos.clear(), todoSave();
  alarmN = 0, alarmsSave();
  notices.clear();
  dxSozAyar(DZ_YOK);
  homeShow();
}
