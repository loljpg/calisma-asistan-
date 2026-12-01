// Müzik oturumunun yazılımı bilgisayarda (DX_MUSIC): gerçek arayüz ve çalar kodu, sahte ekran, sahte
// kulaklık (mshim/BluetoothA2DPSource.h) ve sahte MP3 çözücü. Birim denetimleri ve ekran görüntüleri
// (out/m*.png). run.sh test ve preview ikisinde de çalıştırır.
#include "host_sys.h"

#include <cstdio>
#include <string>

static int g_fail = 0, g_pass = 0;
static std::string g_group;
#define CHECK(cond)                                                                    \
  do {                                                                                 \
    if (cond) g_pass++;                                                                \
    else {                                                                             \
      g_fail++;                                                                        \
      printf("  HATA %s:%d [%s] %s\n", __FILE__, __LINE__, g_group.c_str(), #cond); \
    }                                                                                  \
  } while (0)
static void group(const char* g) {
  g_group = g;
  printf("· %s\n", g);
}

static void testLauncher() {
  group("Müzik oturumu: uygulamalar");
  CHECK(SS_SELF == SS_MUSIC && !strcmp(APP_SESSION.label, "Araçlar"));
  const App* const* at = appTable();
  CHECK(appTableCount() == AID_COUNT && at[AID_PLAYER] == &APP_PLAYER && at[AID_SESSION] == &APP_SESSION);
  for (uint8_t id : {AID_TERMINAL, AID_NETWORK, AID_TRANSFER, AID_WEATHER, AID_STORE, AID_BENCH, AID_MARKET})
    CHECK(at[id] == &APP_SESSION);  // Wi-Fi'li ve telefonlu olanların yerinde "Araçlar"
  for (uint8_t id : {AID_YKS, AID_GAMES, AID_NOTES, AID_TODO, AID_CLOCK, AID_SETTINGS}) CHECK(at[id] && at[id] != &APP_SESSION);
  // Başlatıcı: her uygulama bir kez, "Araçlar" en sonda
  CHECK(lnAppN() == 16 && lnApp(0) == &APP_PLAYER && lnApp(lnAppN() - 1) == &APP_SESSION);
  int sessions = 0;
  for (int i = 0; i < lnAppN(); i++) {
    CHECK(lnApp(i) != nullptr);
    if (lnApp(i) == &APP_SESSION) sessions++;
    for (int j = 0; j < i; j++) CHECK(lnApp(i) != lnApp(j));
  }
  CHECK(sessions == 1 && lnCount() == 16);
  homeShow();
  shot("m10-ana");
  launcherShow();
  shot("m11-uygulamalar");
  launcherSwipe(SW_LEFT);
  shot("m11b-uygulamalar-2");
  homeShow();
}

static void fillRing(uint32_t n, int16_t v) {
  for (uint32_t i = 0; i < n; i++) {
    uint32_t k = (plRbHead % plRbFrames) * 2;
    plRb[k] = v;
    plRb[k + 1] = -v;
    plRbHead++;
  }
}

static void testPlayer() {
  group("Müzik oturumu: şarkı listesi ve Bluetooth sırası");
  plLoadPrefs();
  plScan(plLast);
  CHECK(plCount() == 8 && !plCapped && plMem != nullptr && !plIdx);  // az şarkı: yollar bellekte (açık dosyadan ucuz)
  CHECK(plPath(3) == "/Muzik/Sezen Aksu/Firuze.mp3");
  plMemKeep = 0;  // çok şarkı gibi: yollar SD'deki dizinde
  plScan(plLast);
  CHECK(plCount() == 8 && !plCapped && plMem == nullptr && plIdx && SD.exists(PL_IDX_FILE));
  CHECK(plPath(0) == "/Muzik/Barış Manço - Gülpembe.mp3" && plTrackName(0) == "Barış Manço - Gülpembe");
  CHECK(plPath(2) == "/Muzik/Sezen Aksu - Gidiyorum.mp3" && plPath(3) == "/Muzik/Sezen Aksu/Firuze.mp3");  // ' ' < '/'
  CHECK(plPath(7) == "/Muzik/Tarkan - Kuzu Kuzu.mp3" && plFolderOf(3) == "Sezen Aksu" && plPath(99) == "" && plCur == -1);
  plScan("/Muzik/Tarkan - Kuzu Kuzu.mp3");
  CHECK(plLastIdx == 7 && plCount() == 8);
  // Dizin yazılamazsa (burada aynı adda bir klasör var) yollar bellekte kalır, sıra aynı
  SD.remove(PL_IDX_FILE);
  SD.mkdir(PL_IDX_FILE);
  plScan();
  CHECK(plMem != nullptr && plCount() == 8 && plPath(3) == "/Muzik/Sezen Aksu/Firuze.mp3" && plPath(7) == "/Muzik/Tarkan - Kuzu Kuzu.mp3");
  SD.rmdir(PL_IDX_FILE);
  plScan();
  CHECK(plMem == nullptr && plCount() == 8 && plFolderOf(3) == "Sezen Aksu");
  // Sıralama trLower ile aynı (bellek ayırmadan): Türkçe büyük/küçük harf, I → ı, İ → i
  const char* ns[] = {"Işık", "ılık", "İz", "iz", "Iz", "Çay", "cay", "çay", "Zebra", "şeker", "Şeker", "a b", "a/b", "ab",
                      "Öykü", "ödev", "Ünlü", "ülke", "Ğ", "ğ", "Gül", "x\xff", "", "abc", "ab"};
  bool same = true;
  for (auto a : ns)
    for (auto b : ns) same &= plLess(a, b) == (trLower(a) < trLower(b));
  CHECK(same);
  // Bluetooth en çok boş bellekle başlar: çalar belleği henüz yok; denetleyici yalnız klasik kipte
  CHECK(plBtStart() && plRb == nullptr && plDec == nullptr);
  CHECK(g_btReleased == ESP_BT_MODE_BLE && g_btInitMode == ESP_BT_MODE_CLASSIC_BT && g_btEnableMode == ESP_BT_MODE_CLASSIC_BT);
  CHECK(a2dp.started && a2dp.autoReconnect && a2dp.dataCb != nullptr && a2dp.ssidCb != nullptr && plA2dpOn);

  group("Müzik oturumu: ID3");
  {
    // Başlık (Latin-5) ve ardından boyu bozuk bir çerçeve: döngü taşmadan biter
    const uint8_t tag[] = {'I', 'D', '3', 3, 0, 0, 0, 0, 0, 60, 'T', 'I', 'T', '2', 0, 0, 0, 4, 0, 0, 0, 'G', 0xFC, 'l',
                           'T', 'P', 'E', '1', 0xFF, 0xFF, 0xFF, 0xF6, 0, 0};
    File f = SD.open("/Muzik/etiket.bin", FILE_WRITE);
    f.write(tag, sizeof tag);
    for (int i = 0; i < 40; i++) f.write((uint8_t)0);
    f.close();
    f = SD.open("/Muzik/etiket.bin");
    String ti, ar;
    uint32_t start = plReadId3(f, ti, ar);
    f.close();
    SD.remove("/Muzik/etiket.bin");
    CHECK(start == 70 && ti == "Gül" && ar == "");
  }

  group("Müzik oturumu: kaldığın yer ve çalar belleği");
  plLastIdx = 3;
  plLastOff = 12345;
  plRestore();  // yalnızca bilgisi: çalar belleği ayrılmaz
  CHECK(plCur == 3 && plCued && !plWant && plTitle == "Firuze" && plRb == nullptr && plCmdTrack < 0);
  plSave();
  {
    Lock lk;
    prefs.begin("muzik", true);
    CHECK(prefs.getUInt("off", 0) == 12345);  // hiç çalınmadan kaydedilince kaldığın yer kaybolmaz
    prefs.end();
  }
  // Bellek yetmezse çalmaz, nedenini söyler (çökmez); bırakılabilecekler de yetmeyecekse dokunulmaz
  a2dp.conn = true;
  g_heapFree = 40 * 1024;
  uint32_t gc0 = gcBytes();
  plToggle();
  CHECK(!plWant && plCued && plRb == nullptr && plDec == nullptr && plErr.startsWith("Bellek yetmedi") && gcBytes() == gc0);
  // Kulaklık bağlı değilken çalar belleği ayrılmaz (bağlanırken Bluetooth'a yer kalsın); bağlanınca başlar
  g_heapFree = 96 * 1024;
  a2dp.conn = false;
  plToggle();
  CHECK(plWant && plCued && plRb == nullptr && plDec == nullptr && plCmdTrack < 0);
  a2dp.conn = true;
  plTick();
  CHECK(plWant && !plCued && plErr == "" && plCmdTrack == 3 && plCmdOffset == 12345 && plDec != nullptr && plPlaying);
  CHECK(plRb != nullptr && plRbFrames == 16 * 1024 / 4 && plMp3 && plMp3->maxPcm == 4616);
  plCmdTrack = -1;
  plWant = false;
  plTick();

  group("Müzik oturumu: çalma");
  a2dp.conn = false;
  plTick();
  plPlay(0);
  CHECK(plCur == 0 && plTitle == "Gülpembe" && plArtist == "Barış Manço" && plWant && plCued && plCmdTrack < 0);
  plTick();
  CHECK(!plPlaying);  // kulaklık yokken ilerlemez
  a2dp.conn = true;
  plTick();
  CHECK(plPlaying && plCmdTrack == 0);
  plCmdTrack = -1;  // çözücü görevi yok: şarkı açılmış say
  // Kulaklığa giden ses: düzey karesel (100 → aynen, 50 → dörtte bir), arabellek boşalınca sessizlik
  Frame f[8];
  plVol = 100;
  fillRing(4, 1000);
  uint32_t fr0 = plFrames;
  CHECK(plA2dpData(f, 8) == 8 && f[0].channel1 == 1000 && f[0].channel2 == -1000 && f[4].channel1 == 0);
  CHECK(plFrames - fr0 == 4 && plRbUsed() == 0);
  plVol = 50;
  fillRing(2, 1000);
  plA2dpData(f, 2);
  CHECK(f[0].channel1 == 250 && f[1].channel2 == -250);
  plPlaying = false;
  fillRing(2, 1000);
  plA2dpData(f, 2);
  CHECK(f[0].channel1 == 0 && plRbUsed() == 2);  // duraklatınca arabellek beklenir
  plRbTail = plRbHead;
  plPlaying = true;
  plSetVol(60);
  // Sıradaki: liste sonunda başa döner; tek şarkı tekrarı; karışık aynı şarkıyı seçmez
  plRepeat = 1;
  plCur = 7;
  CHECK(plNextIndex(1) == 0 && plNextIndex(-1) == 6);
  plRepeat = 0;
  CHECK(plNextIndex(1) == -1);
  plCur = 0;
  CHECK(plNextIndex(-1) == 0);
  plShuffle = true;
  for (int i = 0; i < 20; i++) CHECK(plNextIndex(1) != 0);
  plShuffle = false;
  plRepeat = 1;
  // Şarkı bitti (çözücü sonu gördü, arabellek boşaldı): sıradaki açılır
  plPlay(1);
  plCmdTrack = -1;
  plEnded = true;
  plTick();
  CHECK(plCur == 2 && plWant && plTitle == "Gidiyorum" && plArtist == "Sezen Aksu");
  plCmdTrack = -1;
  plRepeat = 2;
  plEnded = true;
  plTick();
  CHECK(plCur == 2);
  plCmdTrack = -1;
  plRepeat = 0;  // liste sonu, tekrar kapalı: başa sarar ve durur
  plPlay(7);
  plCmdTrack = -1;
  plEnded = true;
  plTick();
  CHECK(plCur == 7 && !plWant);
  plCmdTrack = -1;
  plRepeat = 1;
  plPlay(2);
  plCmdTrack = -1;
  // Önceki: 3 sn'den sonra şarkının başına, önce bir önceki şarkıya
  plFrames = 44100 * 5;
  plSkip(-1);
  CHECK(plCur == 2);
  plCmdTrack = -1;
  plFrames = 0;
  plSkip(-1);
  CHECK(plCur == 1);
  plCmdTrack = -1;

  group("Müzik oturumu: kulaklık");
  esp_bd_addr_t ad = {};
  plTarget = "";
  CHECK(!a2dp.ssidCb("JBL Tune 510BT", ad, -70) && !a2dp.ssidCb("Galaxy Buds2", ad, -81) && !a2dp.ssidCb("", ad, -40));
  CHECK(!a2dp.ssidCb("Sony WH-1000XM4", ad, -52));
  auto l = plBtList();
  CHECK(l.size() == 3 && l[0].name == "Sony WH-1000XM4" && l[2].name == "Galaxy Buds2");  // güçlü önce
  int d0 = a2dp.disconnects;
  plBtPick("Galaxy Buds2");
  CHECK(plTarget == "Galaxy Buds2" && a2dp.disconnects == d0 + 1);  // bağlıydı: ayrılır, seçilene bağlanır
  CHECK(plBtList()[0].name == "Galaxy Buds2" && a2dp.ssidCb("Galaxy Buds2", ad, -60));  // seçili önce; bulununca bağlan
  a2dp.ssidCb("Sony WH-1000XM4", ad, -50);
  CHECK(plBtList().size() == 3);  // aynı cihaz iki kez eklenmez
  a2dp.conn = true;

  group("Müzik oturumu: kalıcı durum");
  plVol = 35;
  plShuffle = true;
  plSave();
  {
    Lock lk;
    prefs.begin("muzik", true);
    CHECK(prefs.getString("yol", "") == plPath(plCur) && prefs.getInt("ses", 0) == 35 && prefs.getBool("kar", false));
    CHECK(prefs.getString("kul", "") == "Galaxy Buds2");
    prefs.end();
  }
  plShuffle = false;
  plSave();

  group("Müzik oturumu: sorunlu dosyalar");
  plRepeat = 1;
  plPlay(0);
  plCmdTrack = -1;
  plDecFail = 2;  // çözücü: 64 KB okundu, ses çıkmadı
  plTick();
  CHECK(plCur == 1 && plWant && plErr == "Çözülemedi: Barış Manço - Gülpembe");  // sıradakine geçti, uyarı kaldı
  plCmdTrack = -1;
  plDecFail = 3;
  plTick();
  CHECK(plCur == 2 && plWant && plErr.startsWith("Açılamadı"));
  plCmdTrack = -1;
  plDecFail = 2;
  plEnded = true;  // çözücü sorunu bildirirken şarkıyı da bitmiş sayar
  plTick();
  CHECK(!plWant && plCur == 2 && plErr == "Şarkılar okunamıyor (SD kartı denetle)" && plCmdTrack < 0);  // üst üste üç: durur
  plBadRun = 0;
  plPlay(2);
  plCmdTrack = -1;
  CHECK(plErr == "" && plWant);
  plDecFail = 1;  // çözücü şarkı açarken belleği geri alamadı
  plTick();
  CHECK(!plWant && plErr == "Bellek yetmedi (MP3 çözücü)");
  plPlay(2);
  plCmdTrack = -1;
}

// Art arda yarıda kalan açılışlardan sonra: kendiliğinden bağlanma ve son şarkı yok, kart yine açılır
static void testFreeUp() {
  group("Müzik oturumu: çalara yer açma");
  g_heapFree = 90 * 1024;
  CHECK(plFreeUp(plNeed(8 * 1024)) && gcBytes() > 0);  // yetiyorsa hiçbir şey bırakılmaz
  g_heapFree = 60 * 1024;                              // bırakınca yetecek kadar eksik
  plFreeUp(plNeed(8 * 1024));
  CHECK(gcBytes() == 0 && !sprOk);  // önce glif önbelleği, yetmezse ara bellek
  homeShow();                       // ikisi olmadan da çizilir
  g_heapFree = 96 * 1024;
}

static void testSafeBoot() {
  group("Müzik oturumu: açılış koruması");
  {
    Lock lk;
    prefs.begin("muzik", false);
    prefs.putUChar("bas", 2);
    prefs.putString("kul", "Sony WH-1000XM4");
    prefs.putString("yol", "/Muzik/Tarkan - Kuzu Kuzu.mp3");
    prefs.end();
  }
  plSafe = false;
  plGuardDone = false;
  plGuardBegin();
  CHECK(plSafe && plErr.startsWith("Önceki açılış"));
  plLoadPrefs();
  plScan(plLast);
  g_btStatus = ESP_BT_CONTROLLER_STATUS_IDLE;
  a2dp.autoReconnect = true;
  int cur = plCur;
  CHECK(plBtStart() && !a2dp.autoReconnect && plTarget == "Sony WH-1000XM4" && plLastIdx == 7);
  plRestore();
  CHECK(plCur == cur);  // son şarkı yüklenmedi
  esp_bd_addr_t ad = {};
  CHECK(!a2dp.ssidCb("Sony WH-1000XM4", ad, -50));  // bulununca bağlanılmaz
  plBtPick("Sony WH-1000XM4");                      // kullanıcı seçince bağlanır
  CHECK(!plSafe && a2dp.ssidCb("Sony WH-1000XM4", ad, -50) && plErr == "");
  {
    Lock lk;
    prefs.begin("muzik", true);
    CHECK(prefs.getUChar("bas", 0) == 3);
    prefs.end();
  }
  g_ms += 61000;  // 60 sn sorunsuz: sayaç sıfırlanır
  plTick();
  {
    Lock lk;
    prefs.begin("muzik", true);
    CHECK(plGuardDone && prefs.getUChar("bas", 9) == 0);
    prefs.end();
  }
}

static void testScreens() {
  group("Müzik oturumu: ekranlar");
  plTarget = "Sony WH-1000XM4";
  a2dp.conn = true;
  plPlay(4);
  plCmdTrack = -1;
  plTick();
  plDurMs = 245000;
  plBaseMs = 92000;
  plFrames = 0;
  openApp(AID_PLAYER);
  CHECK(curApp == &APP_PLAYER);
  shot("m12-muzik-caliyor");
  tap(160, 170);  // duraklat
  CHECK(!plWant);
  tap(160, 170);
  CHECK(plWant);
  tap(292, 216);  // ses +
  CHECK(plVol == 40);
  tap(hdrActX(1) + 14, 14);  // kitaplık
  CHECK(plaScr == PS_LIB);
  shot("m13-kitaplik");
  int want = plaFirst + 2;
  tap(160, HDR_H + 2 * PLA_ROW + 10);
  CHECK(plCur == want && plaScr == PS_NOW);
  plCmdTrack = -1;
  tap(hdrActX(0) + 14, 14);  // kulaklık
  CHECK(plaScr == PS_BT);
  shot("m14-kulaklik");
  tap(160, PLA_BT_Y + PLA_BT_ROW + 10);  // ikinci satır
  CHECK(plTarget == plBtList()[0].name && plTarget != "Sony WH-1000XM4");
  tap(290, PLA_BT_Y - 12);  // unut
  CHECK(ov.kind == OV_DIALOG);
  auto cb = ov.cb;
  ov = Overlay();
  cb(1);
  CHECK(plTarget == "" && a2dp.cleans > 0);
  plBtPick("Sony WH-1000XM4");
  a2dp.conn = true;
  plTick();
  appBack();
  CHECK(plaScr == PS_NOW && curApp == &APP_PLAYER);
  appBack();
  CHECK(curApp == nullptr);
  // Çalma arka planda sürer: ana ekranın sağ üstünde
  homeShow();
  step(200);
  shot("m15-ana-caliyor");
  a2dp.conn = false;
  plTick();
  CHECK(!plPlaying && plWant);
  openApp(AID_PLAYER);
  shot("m16-muzik-kulaklik-yok");
  a2dp.conn = true;
  plTick();
  homeShow();

  // Ayarlar: Wi-Fi ve telefonun yerinde kulaklık ve oturum
  openApp(AID_SETTINGS);
  shot("m17-ayarlar");
  tap(160, HDR_H + 10);
  CHECK(curApp == &APP_PLAYER && plaScr == PS_BT);
  openApp(AID_SETTINGS);
  tap(160, HDR_H + SET_ROW + 10);
  CHECK(curApp == &APP_SESSION);
  homeShow();
  // Sistem menüsü: Wi-Fi ve telefon yerine kulaklık ve oturum
  sysMenuOpen();
  shot("m20-sistem-menusu");
  tap(40, SM_TILE_Y + 20);
  CHECK(curApp == &APP_PLAYER && plaScr == PS_BT && ov.kind == OV_NONE);
  sysMenuOpen();
  tap(120, SM_TILE_Y + 20);
  CHECK(curApp == &APP_SESSION);
  homeShow();
  // Wi-Fi'li uygulama açılmaya çalışılırsa "Araçlar" ekranı
  openApp(AID_WEATHER);
  CHECK(curApp == &APP_SESSION);
  shot("m18-araclar-oturumu");
  int r0 = g_restarts;
  tap(160, 214);
  cb = ov.cb;
  ov = Overlay();
  cb(1);
  CHECK(g_ssSwitch == SS_TOOLS && g_restarts == r0 + 1 && ssTakeOnce() == SS_TOOLS);
  homeShow();
  // Açılıştaki seçim ekranı (Araçlar'a geçmeden doğrudan buradan başlanırsa)
  ssSetAsk(true);
  CHECK(ssBootPick(SS_MUSIC) == SS_MUSIC);
  shot("m19-secim");
  ssSetOnce(SS_MUSIC);
  uint32_t t0 = g_ms;
  CHECK(ssBootPick(SS_MUSIC) == SS_MUSIC && g_ms - t0 < 100);  // Araçlar'dan gelindi: sorulmaz
  homeShow();
}

int main() {
  setupState();
  cloudOk = false;
  testLauncher();
  testPlayer();
  testScreens();
  testSafeBoot();
  testFreeUp();
  group("kalıcı ayarlar");
  CHECK(Preferences::misuse() == 0);
  printf("\n%d denetim geçti, %d hata\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
