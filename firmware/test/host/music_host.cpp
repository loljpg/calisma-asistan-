// Müzik oturumunun yazılımı bilgisayarda (DX_MUSIC): gerçek arayüz ve çalar kodu, sahte ekran, sahte
// kulaklık (mshim/BluetoothA2DPSource.h) ve sahte MP3 çözücü. Birim denetimleri ve ekran görüntüleri
// (out/m*.png). run.sh test ve preview ikisinde de çalıştırır.
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "fake_clock.h"
#include "host_sys.h"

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
  for (uint8_t id : {AID_TERMINAL, AID_NETWORK, AID_TRANSFER, AID_WEATHER, AID_STORE, AID_MARKET, AID_FILES, AID_TASKS,
                     AID_CALC, AID_PHOTOS, AID_READER, AID_DRAW, AID_CARDS, AID_LIGHT, AID_SENTRY, AID_RADAR})
    CHECK(at[id] == &APP_SESSION);  // Wi-Fi'liler ve dinlerken gerekmeyenler: yerlerinde "Araçlar"
  for (uint8_t id : {AID_YKS, AID_GAMES, AID_NOTES, AID_TODO, AID_CLOCK, AID_SETTINGS, AID_STYLO, AID_FOCUS}) CHECK(at[id] && at[id] != &APP_SESSION);
  // Başlatıcı: her uygulama bir kez, "Araçlar" en sonda
  CHECK(lnAppN() == 11 && lnApp(0) == &APP_PLAYER && lnApp(1) == &APP_FOCUS && lnApp(2) == &APP_STYLO && lnApp(lnAppN() - 1) == &APP_SESSION);
  int sessions = 0;
  for (int i = 0; i < lnAppN(); i++) {
    CHECK(lnApp(i) != nullptr);
    if (lnApp(i) == &APP_SESSION) sessions++;
    for (int j = 0; j < i; j++) CHECK(lnApp(i) != lnApp(j));
  }
  CHECK(sessions == 1 && lnCount() == 11 && lnPages() == 1);
  // İki sekme: ana ekran (kahraman orada gezer) ve Sahne; oturum en son açık olanla açılır
  musicEnter();
  CHECK(shScreen == SH_HOME && curApp == nullptr && muTab == 0 && hWhere == HW_HOME);
  drag(80, 60, 220, 62);  // sağa kaydır: Sahne; ilk açılışta hareketleri anlatır
  CHECK(shScreen == SH_APP && curApp == &APP_PLAYER && plaScr == PS_HELP && muTab == 1);
  shot("m10-hareketler");
  tap(160, 218);
  CHECK(plaScr == PS_NOW && stPanel);
  tap(16, 14);  // ev simgesi: ana ekran
  CHECK(shScreen == SH_HOME && muTab == 0);
  tap(260, 40);  // çalan şarkının kartı: Sahne
  CHECK(curApp == &APP_PLAYER && plaScr == PS_NOW);  // hareketleri bir daha anlatmaz
  drag(8, 90, 160, 92);  // sol kenardan sağa: ana ekran
  CHECK(shScreen == SH_HOME);
  openApp(AID_PLAYER);
  plSave();
  muTab = 0;
  plLoadPrefs();
  CHECK(muTab == 1);
  musicEnter();
  CHECK(shScreen == SH_APP && curApp == &APP_PLAYER);
  appBack();  // geri: ana ekran
  CHECK(shScreen == SH_HOME);
  launcherShow();
  shot("m11-uygulamalar");
  homeShow();
}

// Sahte MP3 (mshim/MP3DecoderHelix.h): n çerçeve, sıraları 1..n; başta ve arada çöp baytlar
static void writeFakeMp3(const char* path, int n, int junk = 0) {
  File f = SD.open(path, FILE_WRITE);
  for (int i = 0; i < junk; i++) f.write((uint8_t)0x11);
  for (int k = 1; k <= n; k++) {
    uint8_t fr[HX_FRAME] = {0xFF, 0xFB, (uint8_t)k};
    f.write(fr, sizeof fr);
  }
  f.close();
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
  // Bluetooth en çok boş bellekle başlar: çalar belleği henüz yok
  CHECK(plBtStart() && plHx == nullptr && g_hxLive == 0);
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
  CHECK(plCur == 3 && plCued && !plWant && plTitle == "Firuze" && plHx == nullptr && !plFile);
  plSave();
  {
    Lock lk;
    prefs.begin("muzik", true);
    CHECK(prefs.getUInt("off", 0) == 12345);  // hiç çalınmadan kaydedilince kaldığın yer kaybolmaz
    prefs.end();
  }
  // Bellek yetmezse çalmaz, nedenini söyler (çökmez); bırakılabilecekler de yetmeyecekse dokunulmaz
  a2dp.conn = true;
  g_heapFree = 20 * 1024;
  uint32_t gc0 = gcBytes();
  plToggle();
  CHECK(!plWant && plCued && plHx == nullptr && plErr.startsWith("Bellek yetmedi") && gcBytes() == gc0 && sprOk);
  // Kulaklık bağlı değilken çalar belleği ayrılmaz (bağlanırken Bluetooth'a yer kalsın); bağlanınca başlar
  g_heapFree = 96 * 1024;
  a2dp.conn = false;
  plToggle();
  CHECK(plWant && plCued && plHx == nullptr && !plFile);
  a2dp.conn = true;
  plTick();
  CHECK(plWant && !plCued && plErr == "" && plHx != nullptr && g_hxLive == 1 && plFile && plPlaying);
  CHECK(plFileRd == 0 && plStartOff == 0);  // boş dosya: 12345 dosyanın dışında, baştan
  plWant = false;
  plTick();

  group("Müzik oturumu: ses akışı");
  CHECK(a2dp.audioCb != nullptr);
  plPlay(2);
  plTick();
  CHECK(plPlaying && !plAudio && plaBtLine().startsWith("Ses akışı açılıyor"));  // bağlı ama akış henüz yok
  int ms0 = g_mediaStarts;
  g_ms += 16000;  // 15 sn'de açılmadı: yeniden istenir, 10 sn'de bir
  plTick();
  plTick();
  CHECK(g_mediaStarts == ms0 + 1);
  g_ms += 11000;
  plTick();
  CHECK(g_mediaStarts == ms0 + 2);
  a2dp.audioCb(ESP_A2D_AUDIO_STATE_STARTED, nullptr);
  plPullAt = millis();
  plTick();
  CHECK(plAudio && plaBtLine() == "Galaxy Buds2" || plAudio);
  g_ms += 4000;  // akış açık ama ses istenmiyor: tıkanma
  CHECK(plaBtLine().startsWith("Bağlantı tıkandı"));
  plTick();
  CHECK(plStalls == 1 && g_mediaSuspends == 0);
  int st0 = g_mediaStarts;
  g_ms += 2000;  // 5 sn sürdü: askıya alınıp yeniden başlatılır
  plTick();
  CHECK(g_mediaSuspends == 1);
  a2dp.audioCb(ESP_A2D_AUDIO_STATE_REMOTE_SUSPEND, nullptr);
  plTick();
  CHECK(!plAudio && g_mediaStarts == st0 + 1);
  g_ms += 3000;
  plTick();
  CHECK(g_mediaSuspends == 1);  // 20 sn dolmadan yeniden askıya alınmaz
  a2dp.audioCb(ESP_A2D_AUDIO_STATE_STARTED, nullptr);
  plPullAt = millis();
  plWant = false;
  plTick();
  plStalls = 0;

  group("Müzik oturumu: çalma (Bluetooth istedikçe çözülür)");
  writeFakeMp3("/Muzik/Barış Manço - Gülpembe.mp3", 3, 7);  // başta 7 bayt çöp
  a2dp.conn = false;
  plTick();
  plPlay(0);
  CHECK(plCur == 0 && plTitle == "Gülpembe" && plArtist == "Barış Manço" && plWant && plCued);
  plTick();
  CHECK(!plPlaying);  // kulaklık yokken ilerlemez
  a2dp.conn = true;
  int inits0 = g_hxInits;
  plTick();
  CHECK(plPlaying && !plCued && g_hxInits == inits0 + 1 && g_hxLive == 1);  // şarkıda çözücü sıfırlanır, tek kopya
  // Kulaklığa giden ses: düzey karesel (100 → aynen, 50 → dörtte bir)
  static Frame f[4000];
  plVol = 100;
  CHECK(plA2dpData(f, 8) == 8 && f[0].channel1 == 100 && f[0].channel2 == -100 && f[7].channel1 == 100);
  CHECK(plFrames == 8 && plBitrate == 128000 && plDurMs == 307 * 8000 / 128000);
  plA2dpData(f, 1150);
  CHECK(f[1143].channel1 == 100 && f[1144].channel1 == 200);  // ikinci çerçeveye geçiş kesintisiz
  plVol = 50;
  plA2dpData(f, 2);
  CHECK(f[0].channel1 == 50 && f[1].channel2 == -50);
  plPlaying = false;  // duraklatınca sessizlik, çözülmez
  uint32_t fr0 = plFrames;
  plA2dpData(f, 4);
  CHECK(f[0].channel1 == 0 && plFrames == fr0);
  plPlaying = true;
  plVol = 100;
  plSpin = 1;  // (plak kalkışı ayrıca denetlenir)
  plA2dpData(f, 4000);  // kalan 2304 - 4 örnek, sonra şarkı biter: sessizlik
  CHECK(f[0].channel1 == 200 && f[1144].channel1 == 300 && f[2295].channel1 == 300 && f[2296].channel1 == 0 && plEnded);
  plTick();
  CHECK(plCur == 1 && plWant && !plEnded);  // sıradaki açıldı
  // Dosya yarım çerçeveyle biterse: tam çerçeveler çalar, kalan atılır, şarkı biter
  {
    writeFakeMp3("/Muzik/MFÖ - Ele Güne Karşı.mp3", 2);
    File e = SD.open("/Muzik/MFÖ - Ele Güne Karşı.mp3", FILE_APPEND);
    uint8_t half[40] = {0xFF, 0xFB, 9};
    e.write(half, sizeof half);
    e.close();
    plPlay(1);
    plA2dpData(f, 2400);
    CHECK(f[2303].channel1 == 200 && f[2304].channel1 == 0 && plEnded && plFilePos == 240);
    plTick();
    CHECK(plCur == 2);
  }
  // Tek kanal ve 22,05 kHz: iki kanala ve 44,1 kHz'e uydurulur
  writeFakeMp3("/Muzik/MFÖ - Ele Güne Karşı.mp3", 1);
  g_hxRate = 22050;
  g_hxCh = 1;
  plPlay(1);
  plA2dpData(f, 2310);
  CHECK(f[0].channel1 == 100 && f[0].channel2 == 100 && f[2303].channel1 == 100 && f[2304].channel1 == 0 && plEnded);
  g_hxRate = 44100;
  g_hxCh = 2;
  { File e = SD.open("/Muzik/MFÖ - Ele Güne Karşı.mp3", FILE_WRITE); e.close(); }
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
  // Şarkı bitti: sıradaki açılır; tek şarkı tekrarı; liste sonunda tekrar kapalıysa başa sarar ve durur
  plPlay(1);
  plEnded = true;
  plTick();
  CHECK(plCur == 2 && plWant && plTitle == "Gidiyorum" && plArtist == "Sezen Aksu");
  plRepeat = 2;
  plEnded = true;
  plTick();
  CHECK(plCur == 2);
  plRepeat = 0;
  plPlay(7);
  plEnded = true;
  plTick();
  CHECK(plCur == 7 && !plWant);
  plRepeat = 1;
  plPlay(2);
  // Önceki: 3 sn'den sonra şarkının başına, önce bir önceki şarkıya
  plPosFr = 44100 * 5;
  plSkip(-1);
  CHECK(plCur == 2);
  plPosFr = 0;
  plSkip(-1);
  CHECK(plCur == 1);
  // Kaldığın yer: okunan ama çözülmemiş bayt sayılmaz
  writeFakeMp3("/Muzik/Barış Manço - Gülpembe.mp3", 30);
  plPlay(0);
  plA2dpData(f, 1152 * 2);
  CHECK(plFilePos == 2 * HX_FRAME);
  plSave();
  {
    Lock lk;
    prefs.begin("muzik", true);
    CHECK(prefs.getUInt("off", 0) == 2 * HX_FRAME);
    prefs.end();
  }
  plVol = 100;
  plPlay(0, 2 * HX_FRAME);  // oradan sürer
  plA2dpData(f, 1);
  CHECK(f[0].channel1 == 300 && plBaseMs == 2 * HX_FRAME * 8000 / 128000);
  plSetVol(60);
  // Ön bellek: SD gecikirse (okuyucu gelmedi) sessizlik ve boşluk sayılır; veri gelince kaldığı yerden sürer
  CHECK(plMq && plMqSize == 12 * 1024 && plRd);  // Bluetooth'a 28 KB pay kalacak en büyüğü
  writeFakeMp3("/Muzik/Barış Manço - Gülpembe.mp3", 120);  // 12 KB: ilk 4 KB açılışta, kalanı okuyucuyla
  plPlay(0);
  plVol = 100;
  std::vector<Frame> big(1152 * 90);
  plA2dpData(big.data(), 1152 * 41);  // ilk dolumda 40 çerçeve var (4 KB), 41.si yok
  CHECK(big[1152 * 41 - 1].channel1 == 0 && big[1152 * 40 - 1].channel1 != 0 && big[0].channel1 == 100 && !plEnded && plGaps > 0);
  uint32_t g0 = plGaps;
  while (plReadOnce()) {
  }
  CHECK(plMqEof);
  plA2dpData(f, 1152);
  CHECK(f[0].channel1 != 0 && plGaps == g0 && !plEnded);
  plA2dpData(big.data(), 1152 * 90);
  CHECK(plEnded);
  plTick();
  plSetVol(60);
  // MP3 olmayan dosya: 64 KB okunup ses çıkmazsa bırakılır, sıradakine geçilir
  {
    File j = SD.open("/Muzik/Barış Manço - Gülpembe.mp3", FILE_WRITE);
    static uint8_t z[4096];
    for (int i = 0; i < 18; i++) j.write(z, sizeof z);
    j.close();
  }
  plPlay(0);
  for (int i = 0; i < 400 && !plEnded; i++) {  // okuyucu görevin adımları elle (önizlemede görev çalışmaz)
    plReadOnce();
    plA2dpData(f, 1000);
  }
  CHECK(plEnded && plDecFail == 2);
  plTick();
  CHECK(plCur == 1 && plWant && plErr.startsWith("Çözülemedi: Barış Manço"));
  SD.remove("/Muzik/Barış Manço - Gülpembe.mp3");
  { File e = SD.open("/Muzik/Barış Manço - Gülpembe.mp3", FILE_WRITE); e.close(); }
  plBadRun = 0;
  plPlay(2);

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
  // Aranmadan bağlanan kulaklık (eşleşme kipinde kendisi bağlandı) listede görünür
  {
    auto keepF = plFound;
    plFound.clear();
    plSetTarget("Kulak X");
    plOnState(ESP_A2D_CONNECTION_STATE_CONNECTED, nullptr);
    plOnState(ESP_A2D_CONNECTION_STATE_CONNECTED, nullptr);
    CHECK(plBtList().size() == 1 && plBtList()[0].name == "Kulak X");
    plFound = keepF;
    plSetTarget("Galaxy Buds2");
  }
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
  plDecFail = 2;  // çözücü: 64 KB okundu, ses çıkmadı
  plEnded = true;
  plTick();
  CHECK(plCur == 1 && plWant && plErr == "Çözülemedi: Barış Manço - Gülpembe");  // sıradakine geçti, uyarı kaldı
  plDecFail = 3;
  plEnded = true;
  plTick();
  CHECK(plCur == 2 && plWant && plErr.startsWith("Açılamadı"));
  plDecFail = 2;
  plEnded = true;
  plTick();
  CHECK(!plWant && plCur == 2 && plErr == "Şarkılar okunamıyor (SD kartı denetle)");  // üst üste üç: durur
  plBadRun = 0;
  plPlay(2);
  CHECK(plErr == "" && plWant);
  // Şarkı açılırken çözücü belleği geri alınamazsa: durur, nedenini söyler; sonra yeniden ayrılır
  g_hxFailInit = true;
  plPlay(3);
  plTick();
  CHECK(!plWant && plHx == nullptr && plErr == "Bellek yetmedi (MP3 çözücü)");
  g_hxFailInit = false;
  plPlay(2);
  CHECK(plWant && plHx != nullptr && g_hxLive == 1);
}

// Art arda yarıda kalan açılışlardan sonra: kendiliğinden bağlanma ve son şarkı yok, kart yine açılır
// Xing etiketli sahte VBR dosyası: 1000 çerçeve (1152 örnek, 44,1 kHz) = 26,1 sn; tablo doğrusal değil
static void writeXingMp3(const char* path) {
  File f = SD.open(path, FILE_WRITE);
  uint8_t h[4 + 32 + 120] = {0xFF, 0xFB, 0x90, 0x64};
  uint8_t* x = h + 4 + 32;
  memcpy(x, "Xing", 4);
  x[7] = 0x07;                               // çerçeve, bayt, tablo
  x[8] = 0, x[9] = 0, x[10] = 0x03, x[11] = 0xE8;  // 1000 çerçeve
  x[12] = 0, x[13] = 0, x[14] = 0x13, x[15] = 0x88;  // 5000 bayt
  for (int i = 0; i < 100; i++) x[16 + i] = i < 50 ? i * 4 : 200 + (i - 50);  // ilk yarı hızlı, ikinci yavaş
  f.write(h, sizeof h);
  for (int k = 1; k <= 50; k++) {
    uint8_t fr[HX_FRAME] = {0xFF, 0xFB, (uint8_t)k};
    f.write(fr, sizeof fr);
  }
  f.close();
}

static void testFeatures() {
  group("Müzik: VBR süresi ve sarma");
  a2dp.conn = true;
  plTick();
  writeXingMp3("/Muzik/Tarkan - Kuzu Kuzu.mp3");
  plPlay(7, 0, false);  // çalmadan: süre etiketten hemen
  CHECK(plX.frames == 1000 && plX.bytes == 5000 && plX.hasToc && plDurMs == 1000ULL * 1152 * 1000 / 44100);
  plSeek(0.25f);  // açılmadı: konum görünür, yer tablodan (yüzde 25 → 100/256)
  CHECK(plCued && plBaseMs == (uint32_t)(0.25f * plDurMs) && plCueOff == (uint32_t)(100 / 256.f * 5000));
  plToggle();  // çal: oradan
  CHECK(plWant && !plCued && plBaseFixed && plBaseMs == (uint32_t)(0.25f * plDurMs));
  plSeek(0.75f);  // çalarken: tablonun ikinci yarısı (yüzde 75 → 225/256)
  CHECK(plCueOff == (uint32_t)(225 / 256.f * 5000) && plBaseMs == (uint32_t)(0.75f * plDurMs) && plFrames == 0);
  { File e = SD.open("/Muzik/Tarkan - Kuzu Kuzu.mp3", FILE_WRITE); e.close(); }
  plPlay(2);

  group("Müzik: favoriler");
  plFav.clear();
  CHECK(plFavToggle(2) && plFavToggle(5) && plIsFav(2) && !plIsFav(3) && SD.exists(PL_SET_FILE[0]));
  CHECK(!plFavToggle(5) && plFav.size() == 1);
  plFavToggle(6);
  plScan(plLast);  // yeniden tarama: favoriler dosyadan
  CHECK(plFav.size() == 2 && plFav[0] == 2 && plFav[1] == 6);
  plFrom = PF_FAV;
  plRepeat = 1;
  plCur = 2;
  CHECK(plNextIndex(1) == 6 && plNextIndex(-1) == 6);
  plCur = 6;
  CHECK(plNextIndex(1) == 2);
  plCur = 4;  // favori olmayan çalarken: sıradaki favori
  CHECK(plNextIndex(1) == 6);
  plShuffle = true;
  plCur = 2;
  for (int i = 0; i < 5; i++) CHECK(plNextIndex(1) == 6);
  plShuffle = false;
  plFrom = PF_ALL;
  plPlay(2);

  group("Müzik: uyku zamanlayıcısı");
  plWant = true;
  plTick();
  plSleepSet(15);
  CHECK(plSleepLeftMin() == 15 && plFade == 256);
  g_ms += 15 * 60000 - 15000;  // son 15 sn: ses azalıyor
  plTick();
  CHECK(plWant && plFade > 100 && plFade < 160);
  g_ms += 16000;
  plTick();
  CHECK(!plWant && !plSleepAt && plFade == 256);
  plPlay(2);
  plSleepSet(-1);  // şarkı bitince: sıradaki hazır bekler
  plEnded = true;
  plTick();
  CHECK(!plWant && plCur == 3 && plCued && !plSleepEnd);

  group("Müzik: bağlanınca ve odak modunda çal");
  plAutoPlay = true;
  a2dp.conn = false;
  plTick();
  CHECK(!plWant);
  a2dp.conn = true;
  plTick();
  CHECK(plWant);  // bağlanınca kaldığın yerden
  plAutoPlay = false;
  plWant = false;
  plFocusPlay = true;
  focusOn = true;
  plTick();
  CHECK(plWant);
  focusOn = false;
  plTick();
  CHECK(!plWant);
  plFocusPlay = false;
  plSave();
  {
    Lock lk;
    prefs.begin("muzik", true);
    CHECK(!prefs.getBool("odk", true) && !prefs.getBool("otc", true));
    prefs.end();
  }

  group("Müzik: ekran");
  openApp(AID_PLAYER);
  writeFakeMp3("/Muzik/Sezen Aksu - Gidiyorum.mp3", 30);
  plPlay(2);
  plDurMs = 200000;
  plPosFr = 0;
  plaDraw(true);
  CHECK(stPanel && svY0 == ST_PY && svH == ST_PH);
  tap(265, 14);  // seçenekler → uyku
  CHECK(plaScr == PS_OPT);
  shot("m22-muzik-secenekler");
  tap(60, OP_Y + 1 * (OP_H + OP_GAP) + 15);
  {
    CHECK(ov.kind == OV_MENU);
    auto cb = ov.cb;
    ov = Overlay();
    cb(2);
    CHECK(plSleepLeftMin() == 30);
    plSleepSet(0);
    toastUntil = 0;
  }
  CHECK(plaBack() && plaScr == PS_NOW);
  plaDraw(true);
  tap(12 + 148, ST_WY + 12);  // dalganın ortası: sar
  CHECK(plBaseMs > 90000 && plBaseMs < 110000);
  if (plIsFav(2)) plFavToggle(2);
  tap(298, 141);  // kalp
  CHECK(plIsFav(2) && svHeart > 0);
  tap(60, 14);  // Raf
  CHECK(plaScr == PS_LIB && rfTab == 0);
  tap(110, 14);  // Favori
  CHECK(rfTab == 1 && rfCount() == (int)plFav.size());
  tap(160, RF_TOP + 10);
  CHECK(plCur == plFav[0] && plFrom == PF_FAV && plaScr == PS_NOW);
  plFrom = PF_ALL;
  plWant = false;
  plTick();
  { File e = SD.open("/Muzik/Sezen Aksu - Gidiyorum.mp3", FILE_WRITE); e.close(); }
}

static void testFreeUp() {
  group("Müzik oturumu: çalara ve Bluetooth'a yer açma");
  MP3FreeDecoder(plHx);
  plHx = nullptr;
  gcTab = nullptr, gcPool = nullptr, gcCap = 0;
  gcTried = false;  // glif önbelleği ve ara bellek yeniden (önceki çalışta bırakılmışlardı)
  if (!sprOk) sprInit();
  homeShow();
  CHECK(gcBytes() > 0 && sprOk);
  g_heapFree = 20 * 1024;  // bırakınca da çözücü sığmaz: dokunulmaz
  CHECK(!plMakeRoom() && gcBytes() > 0 && sprOk);
  g_heapFree = 60 * 1024;  // sığıyor: yine de ikisi bırakılır (Bluetooth'un ses sırasına pay)
  CHECK(plMakeRoom() && gcBytes() == 0 && !sprOk);
  CHECK(gcSmall() && gcCap == GC_RTC);  // yerine RTC belleğindeki küçük önbellek
  homeShow();
  {
    uint32_t m0 = gcMiss;
    textW("Gülpembe", F_SM);
    text("Gülpembe", 10, 10, F_SM, C_TEXT, C_BG);
    uint32_t m1 = gcMiss;
    text("Gülpembe", 10, 40, F_SM, C_TEXT, C_BG);
    CHECK(gcMiss == m1 && m1 >= m0);  // ikinci çizimde SD'ye gidilmez
  }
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
  a2dp.autoReconnect = true;
  int cur = plCur;
  CHECK(plBtStart() && !a2dp.autoReconnect && plTarget == "Sony WH-1000XM4" && plLastIdx == 7);
  plRestore();
  CHECK(plCur == cur);  // son şarkı yüklenmedi
  esp_bd_addr_t ad = {};
  a2dp.conn = false;
  CHECK(!a2dp.ssidCb("Sony WH-1000XM4", ad, -50));  // bulununca bağlanılmaz
  plBtPick("Sony WH-1000XM4");                      // kullanıcı seçince bağlanır
  CHECK(!plSafe && a2dp.ssidCb("Sony WH-1000XM4", ad, -50) && plErr == "");
  a2dp.conn = true;  // bağlıyken arama sonucu yeniden bağlanmaya yol açmaz (akış kesilmesin)
  CHECK(!a2dp.ssidCb("Sony WH-1000XM4", ad, -50));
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
  a2dp.audioCb(ESP_A2D_AUDIO_STATE_STARTED, nullptr);
  plPullAt = millis();
  plPlay(4);
  plTick();
  plDurMs = 245000;
  plBaseMs = 92000;
  plFrames = 0;
  openApp(AID_PLAYER);
  CHECK(curApp == &APP_PLAYER && plaScr == PS_NOW && stPanel);
  tap(160, ST_CY);  // duraklat
  CHECK(!plWant);
  tap(160, ST_CY);
  CHECK(plWant);
  plTick();
  int v0 = plVol;
  drag(300, 110, 300, 65);  // sağ kenar: ses
  CHECK(plVol > v0 && svVolA > 0);
  plSetVol(v0);
  tap(60, 14);  // Raf
  CHECK(plaScr == PS_LIB);
  int want = (int)((rfY + 2 * RF_ROW + 10) / RF_ROW);
  tap(160, RF_TOP + 2 * RF_ROW + 10);
  CHECK(plCur == want && plaScr == PS_NOW);
  tap(232, 14);  // kulaklık
  CHECK(plaScr == PS_BT);
  shot("m14-kulaklik");
  tap(160, plaBtY() + PLA_BT_ROW + 10);  // ikinci satır
  CHECK(plTarget == plBtList()[0].name && plTarget != "Sony WH-1000XM4");
  tap(290, plaBtY() - 12);  // unut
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
  CHECK(curApp == nullptr && shScreen == SH_HOME);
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
  tap(160, SSA_Y + SSA_STEP + 20);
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
  // Seçeneklerden telefondan müziğe
  openApp(AID_PLAYER);
  plaGo(PS_OPT);
  tap(hdrActX(0) + 14, 14);
  CHECK(plaScr == PS_HELP);
  plaGo(PS_OPT);
  tap(240, OP_Y + 4 * (OP_H + OP_GAP) + 10);
  CHECK(ov.kind == OV_DIALOG);
  cb = ov.cb;
  ov = Overlay();
  cb(1);
  CHECK(g_ssSwitch == SS_AKIS && ssTakeOnce() == SS_AKIS);
  plaGo(PS_NOW);
  homeShow();
}

static void testAfh() {
  group("Müzik oturumu: Bluetooth Wi-Fi kanalından kaçınır (AFH)");
  uint8_t m[10];
  auto bad = [&](int n) { return !(m[n / 8] & (1 << (n % 8))); };
  CHECK(plAfhMap(0, m) == 0 && m[0] == 0xFF && m[9] == 0x7F);  // kanal bilinmiyor: hepsi açık
  CHECK(plAfhMap(6, m) == 23 && bad(24) && bad(46) && !bad(23) && !bad(47) && !bad(0) && !bad(78));  // 2426–2448 MHz
  CHECK(plAfhMap(1, m) == 22 && bad(0) && bad(21) && !bad(22));
  CHECK(plAfhMap(13, m) == 20 && bad(59) && bad(78) && !bad(58) && !(m[9] & 0x80));
  CHECK(plAfhMap(14, m) == 8 && bad(71) && bad(78) && !bad(70));
  int open = 0;
  for (int n = 0; n < 79; n++) open += !bad(n);
  CHECK(open >= 20);
  plWifiCh = 11;
  int c0 = g_afhCalls;
  plApplyAfh();
  CHECK(g_afhCalls == c0 + 1 && !(g_afh[49 / 8] & (1 << (49 % 8))) && (g_afh[48 / 8] & (1 << (48 % 8))));
  plWifiCh = 0;
  plApplyAfh();
  CHECK(g_afhCalls == c0 + 1);  // kanal yoksa dokunulmaz
}

static void testLook() {
  group("Müzik oturumu: kısa ad, kısa kesinti, ekranlar");
  CHECK(plShortTitle("Ben Anlamam (Prod. by dj.young.mes)") == "Ben Anlamam");
  CHECK(plShortTitle("Yalan (feat. X) [Official Video]") == "Yalan" && plShortTitle("(Intro)") == "(Intro)" &&
        plShortTitle("Firuze") == "Firuze" && plShortTitle("Kuzu Kuzu (Remix") == "Kuzu Kuzu (Remix");
  static Frame f[64];
  plPlaying = true;
  plFrames = 50000;
  plHiccups = plPullMaxMs = 0;
  plPullAt = millis();
  g_ms += 30;
  plA2dpData(f, 8);
  g_ms += 400;  // 400 ms istenmedi: kısa kesinti
  plA2dpData(f, 8);
  CHECK(plHiccups == 1 && plPullMaxMs == 400);
  plPlaying = false;
  plHiccups = plPullMaxMs = 0;
  plDiag = {2, 30, 9, 3, 4, 21, 0, 5, 420, 3, true};
  a2dp.conn = true;
  openApp(AID_PLAYER);
  plaGo(PS_BT);
  shot("m32-kulaklik-tani");
  plDiag.have = false;
}

// Ses üreteci: düzeyler (RMS), kırpılma, başlat/durdur ve MP3 ile birbirini durdurma
static double synthRms(uint8_t mode, uint8_t kind, int64_t* peak, int secs = 3) {
  static Frame f[512];
  syStart(mode);
  syNoise = kind;
  if (mode == SY_STYLO) syInc = syIncForMidi(45 + 7);  // Mi3 (asıl aralık La2-Mi4)
  double sum = 0;
  int64_t n = 0, pk = 0;
  for (int b = 0; b < secs * 44100 / 512; b++) {
    syFill(f, 512, 256);
    if (b < 44100 / 512) continue;  // ilk saniye: yükselme
    for (auto& x : f) {
      sum += (double)x.channel1 * x.channel1;
      pk = std::max<int64_t>(pk, std::abs((int)x.channel1));
      n++;
    }
  }
  if (peak) *peak = pk;
  return std::sqrt(sum / n);
}

static void testSynth() {
  group("Ses üreteci: düzeyler, kırpılma, iki kanal");
  for (int k = 0; k < NZ_COUNT; k++) {
    int64_t pk;
    double r = synthRms(SY_NOISE, k, &pk, k == NZ_LOFI ? 40 : k >= NZ_CAFE ? 12 : 3);  // lo-fi yavaş yavaş kurulur
    if (r <= 2300 || r >= 6000 || pk >= 32000) printf("    %s: rms %.0f tepe %lld\n", NZ_NAMES[k], r, (long long)pk);
    CHECK(r > 2300 && r < 6000);  // aşağı yukarı eşit ses (dalga kabarıp çekildiği için biraz düşük)
    CHECK(pk < 32000);            // kırpılmaz
  }
  {
    int64_t pk;
    double r = synthRms(SY_STYLO, 0, &pk);
    CHECK(r > 4500 && r < 7500 && pk < 30000);  // vızıltılı dar darbe: tepe yüksek ama kırpılmaz
    static Frame f[256];
    syInc = 0;  // tuş bırakıldı: kısa sönüm, sonra sessizlik
    for (int b = 0; b < 40; b++) syFill(f, 256, 256);
    bool quiet = true;
    for (auto& x : f) quiet &= std::abs((int)x.channel1) < 40;
    CHECK(quiet);
    syStart(SY_NOISE);
    syNoise = NZ_PINK;
    for (int b = 0; b < 200; b++) syFill(f, 256, 256);
    int same = 0;
    for (auto& x : f) same += x.channel1 == x.channel2;
    CHECK(same < 32);  // sol ve sağ ayrı gürültü: kafanın içinde değil, çevrede
    syFill(f, 256, 0);
    bool zero = true;
    for (auto& x : f) zero &= x.channel1 == 0 && x.channel2 == 0;
    CHECK(zero);  // ses düzeyi 0
    CHECK(syIncForMidi(69) > 0 && std::abs(syFreqForMidi(69) - 440.0f) < 0.01f && std::abs(syFreqForMidi(57) - 220.0f) < 0.01f);
    syStop();
  }

  group("Ses üreteci: şarkıyla birbirini durdurma, süre");
  a2dp.conn = true;
  a2dp.audioCb(ESP_A2D_AUDIO_STATE_STARTED, nullptr);
  plPullAt = millis();
  plPlay(0);
  plTick();
  CHECK(plWant && syMode == SY_OFF);
  syStart(SY_NOISE);
  CHECK(!plWant && syMode == SY_NOISE);
  {
    static Frame f[512];
    for (int b = 0; b < 100; b++) plA2dpData(f, 512);  // şarkı duraklamışken de ses verir
    int nz = 0;
    for (auto& x : f) nz += x.channel1 != 0;
    CHECK(nz > 400);
  }
  plToggle();  // şarkıya dönünce gürültü durur
  CHECK(plWant && syMode == SY_OFF);
  syStart(SY_NOISE);
  plPlay(1);
  CHECK(syMode == SY_OFF && plWant);
  syStart(SY_NOISE);
  plAvrc = 0x46;  // kulaklıktaki duraklat düğmesi: gürültüyü durdurur, şarkıyı başlatmaz
  plTick();
  CHECK(syMode == SY_OFF && !plWant);
  syStart(SY_NOISE);
  syEndAt = millis() + 60000;
  g_ms += 45000;
  plTick();
  CHECK(syMode == SY_NOISE && syFadeQ > 0 && syFadeQ < 256);  // son 30 sn: azalıyor
  g_ms += 16000;
  plTick();
  CHECK(syMode == SY_OFF && syEndAt == 0);
}

static void testSynthApps() {
  group("Odak sesleri ekranı");
  a2dp.conn = true;
  plPlay(0);
  plTick();
  homeShow();
  openApp(AID_FOCUS);
  CHECK(curApp == &APP_FOCUS);
  auto ftap = [](int kind) {  // sesin karesi; -1: sustur
    int i = NZ_COUNT, x, y;
    for (int j = 0; j < NZ_COUNT; j++)
      if (kind >= 0 && FOC_ORDER[j] == kind) i = j;
    focCell(i, x, y);
    tap(x + 40, y + 16);
  };
  ftap(NZ_PINK);
  CHECK(syMode == SY_NOISE && syNoise == NZ_PINK && !plWant && syEndAt == 0);
  tap(FOC_DUR_X + 30, FOC_DUR_Y + 14), tap(FOC_DUR_X + 30, FOC_DUR_Y + 14);  // 50 dk
  CHECK(focDur == 2 && syEndAt - millis() > 49 * 60000UL && syEndAt - millis() <= 50 * 60000UL);
  ftap(NZ_RAIN);  // başka ses: geçer, süre yeniden
  CHECK(syMode == SY_NOISE && syNoise == NZ_RAIN && syEndAt - millis() > 49 * 60000UL);
  int v = plVol;
  tap(294, HDR_H + 15);
  CHECK(plVol == std::min(100, v + 5));
  step(100);
  shot("m35-odak");
  appBack();  // ekran kapanınca ses sürer
  CHECK(curApp == nullptr && syMode == SY_NOISE);
  openApp(AID_FOCUS);
  CHECK(curApp == &APP_FOCUS && syMode == SY_NOISE);
  ftap(NZ_RAIN);  // çalana dokun: durur
  CHECK(syMode == SY_OFF);
  {
    Preferences p;
    p.begin("muzik", true);
    CHECK(p.getUChar("nz", 9) == NZ_RAIN && p.getUChar("nzd", 9) == 2);
    p.end();
  }
  a2dp.conn = false;
  plTick();
  toastUntil = 0;
  ftap(NZ_WHITE);
  CHECK(syMode == SY_OFF && toastUntil > millis());  // kulaklıksız çalmaz, söyler
  toastUntil = 0;
  // Lo-fi: çalarken sahne ve kahraman onu da duyar
  a2dp.conn = true;
  plTick();
  a2dp.audioCb(ESP_A2D_AUDIO_STATE_STARTED, nullptr);
  ftap(NZ_LOFI);
  CHECK(syMode == SY_NOISE && syNoise == NZ_LOFI && muSounding());
  shot("m35b-lofi");
  // Şarkının altına serme: şarkı durmaz, ses ona karışır; düzey ve seçim saklanır
  tap(12 + FOC_MODE_W * 3 / 4, FOC_DUR_Y + 12);
  CHECK(focMode == 1 && syMode == SY_NOISE);
  plPlay(0);
  plTick();
  CHECK(syMode == SY_OFF && plWant);
  plVol = 80;
  ftap(NZ_LOFI);
  CHECK(syBed == 0 && toastUntil);  // lo-fi serilmez
  toastUntil = 0;
  ftap(NZ_RAIN);
  CHECK(syBed == NZ_RAIN + 1 && plWant && syMode == SY_OFF);
  tap(FOC_DUR_X + 30, FOC_DUR_Y + 14);  // orta → çok
  CHECK(syBedLv == 2);
  shot("m35c-altina");
  syBed = 0;
  plLoadPrefs();
  CHECK(syBed == NZ_RAIN + 1 && syBedLv == 2);
  ftap(-1);
  CHECK(syBed == 0);
  tap(20, FOC_DUR_Y + 12);
  CHECK(focMode == 0);
  plWant = false;
  plTick();
  appBack();

  group("Stylophone");
  a2dp.conn = true;
  plTick();
  plPlay(0);
  openApp(AID_STYLO);
  CHECK(curApp == &APP_STYLO && styOut == 1 && syMode == SY_STYLO && !plWant);  // açılınca şarkı duraklar
  CHECK(styKeyAt(STY_X0 + 3 * STY_WW + 13, STY_KB_Y + 100) == 5);   // 4. beyaz: Re
  CHECK(styKeyAt(STY_X0 + STY_WW, STY_KB_Y + 20) == 1);             // La ile Si arası siyah: La#
  CHECK(styKeyAt(STY_X0 + 2 * STY_WW - 3, STY_KB_Y + 20) == 2);     // Si-Do arası siyah yok: Si
  CHECK(styKeyAt(318, STY_KB_Y + 100) == 19 && styKeyAt(100, STY_KB_Y - 2) == -1);
  CHECK(styNoteName(0) == "La 2" && styNoteName(3) == "Do 3" && styNoteName(19) == "Mi 4");  // asıl çalgının aralığı
  CHECK(std::abs(syFreqForMidi(styMidi(0)) - 110.0f) < 0.01f && std::abs(syFreqForMidi(styMidi(19)) - 329.63f) < 0.01f);
  CHECK(styNum(0) == "1" && styNum(1) == "1½" && styNum(2) == "2" && styNum(3) == "3" && styNum(16) == "10½" &&
        styNum(18) == "11½" && styNum(19) == "12");  // Stylophone notalarındaki numaralar
  int x5 = STY_X0 + 3 * STY_WW + 13, y5 = STY_KB_Y + 100;
  shellTouch(true, x5, y5);
  g_ms += 20;
  shellTouch(true, x5, y5);
  CHECK(styKey == 5 && syInc == syIncForMidi(45 + 5));
  auto holdAt = [](int x, int y) {
    for (int i = 0; i < 8; i++) {
      g_ms += 20;
      shellTouch(true, x, y);
    }
  };
  holdAt(STY_X0 + 4 * STY_WW + 1, y5);  // sınırı 1 px geçti: titreme sayılır, nota değişmez
  CHECK(styKey == 5);
  holdAt(STY_X0 + 4 * STY_WW + 6, y5);
  CHECK(styKey == 7);
  holdAt(x5, y5);
  for (int i = 1; i <= 8; i++) {  // kalemi sağa gezdir: tuştan tuşa (dokunmatik yumuşatılır)
    g_ms += 20;
    shellTouch(true, x5 + std::min(i, 3) * STY_WW, y5);
  }
  CHECK(styKey == STY_WHITE[6] && syInc == syIncForMidi(45 + STY_WHITE[6]));
  step(40);
  shot("m36-stylophone");
  g_ms += 60;
  shellTouch(false, 0, 0);
  g_ms += 50;
  shellTouch(false, 0, 0);
  CHECK(styKey == -1 && syInc == 0 && syMode == SY_STYLO);
  tap(12 + 186 / 6, HDR_H + 64);  // 1 Pes
  CHECK(styOct == 0 && styNoteName(0) == "La 1");
  tap(290, HDR_H + 62);  // titreşim: asıl çalgıdaki gibi başta kapalı
  CHECK(syVib);
  {
    Preferences p;
    p.begin("muzik", true);
    CHECK(p.getUChar("sto", 9) == 0 && p.getUChar("stv", 9) == 1);
    p.end();
  }
  tap(290, HDR_H + 62);
  CHECK(!syVib);
  tap(12 + 186 / 2, HDR_H + 64);  // 2 Normal
  CHECK(styOct == 1);
  plAvrc = 0x44;  // kulaklıktan "çal": şarkı başlar; tuşa basınca yeniden Stylophone
  plTick();
  CHECK(plWant && syMode == SY_OFF);
  tap(x5, y5);
  CHECK(syMode == SY_STYLO && !plWant);
  // Kulaklık yoksa hoparlör (açıksa), gecikmesiz
  a2dp.conn = false;
  plTick();
  bool spk = cfg.speaker;
  cfg.speaker = true;
  step(40);
  CHECK(styOut == 2 && syMode == SY_OFF);
  shellTouch(true, x5, y5);
  g_ms += 20;
  shellTouch(true, x5, y5);
  step(20);
  CHECK(std::abs(g_tone - (int)syFreqForMidi(50)) <= 1);  // Re 3
  g_ms += 60;
  shellTouch(false, 0, 0);
  g_ms += 50;
  shellTouch(false, 0, 0);
  CHECK(g_tone == 0);
  cfg.speaker = false;
  step(40);
  CHECK(styOut == 0);
  step(40);
  shot("m38-stylophone-sessiz");
  appBack();
  CHECK(curApp == nullptr && styOut == 0 && syMode == SY_OFF);
  cfg.speaker = spk;
  homeShow();
}

// Listeler, sıra, karışık; pomodoro müziği; haftalık özet
static void menuPick(int c) {
  CHECK(ov.kind == OV_MENU);
  auto cb = ov.cb;
  ov = Overlay();
  if (cb) cb(c);
}
static void longHold(int x, int y) {
  shellTouch(true, x, y);
  for (int i = 0; i < 14; i++) step(50), shellTouch(true, x, y);
  shellTouch(false, 0, 0);
  g_ms += 50;
  shellTouch(false, 0, 0);
}
static void testLists() {
  group("Müzik: listeler, sıra, karışık");
  for (int s = 0; s < PL_SETS; s++) plSets[s].clear(), SD.remove(PL_SET_FILE[s]);
  plScan();
  plFrom = PF_ALL;
  plRepeat = 1;
  plShuffle = false;
  CHECK(plNextIndex(1) >= 0);
  // Karışık diziliş: her n için bir permütasyon
  bool perm = true;
  for (int n = 2; n <= 700; n += n < 40 ? 1 : 61) {
    std::vector<int> c(n, 0);
    for (int k = 0; k < n; k++) c[plShufAt(k, n, 12345u + n)]++;
    for (int v : c) perm &= v == 1;
  }
  CHECK(perm);
  plShuffle = true;
  plShN = 0;
  std::set<int> seen;
  plCur = -1;
  for (int i = 0; i < 8; i++) seen.insert(plCur = plNextIndex(1));
  CHECK(seen.size() == 8);  // sekiz şarkı, sekizi de bir kez
  int last = plCur, back = plNextIndex(-1);
  plCur = back;
  CHECK(plNextIndex(1) == last);  // geri, sonra ileri: aynı sıra
  plShuffle = false;
  plQueue = {5, 1};
  plCur = 3;
  CHECK(plNextIndex(1) == 5 && plNextIndex(1) == 1 && plNextIndex(1) == 4 && plQueue.empty());

  group("Müzik: raftan listeye ekleme");
  a2dp.conn = true;
  plTick();
  openApp(AID_PLAYER);
  plaGo(PS_LIB);
  tap(60, 14);
  CHECK(rfTab == RF_ALL);
  rfY = 0;
  rfPaint();
  int was = plCur;
  longHold(120, RF_TOP + RF_ROW * 2 + 12);
  CHECK(ov.kind == OV_MENU && plCur == was);
  shot("m60-raf-menu");
  menuPick(1);
  CHECK(plInSet(1, 2) && SD.exists(PL_SET_FILE[1]) && toastUntil);
  toastUntil = 0;
  plaDraw(true);
  longHold(120, RF_TOP + RF_ROW * 4 + 12);
  menuPick(2);
  CHECK(plInSet(2, 4));
  toastUntil = 0;
  plaDraw(true);
  longHold(120, RF_TOP + RF_ROW * 1 + 12);
  menuPick(0);
  CHECK(plQueue.size() == 1 && plQueue[0] == 1);
  plQueue.clear();
  toastUntil = 0;
  tap(290, 14);  // Klasör
  longHold(120, RF_TOP + RF_ROW + 12);
  menuPick(2);  // Sezen Aksu → Mola
  CHECK(plSets[2].size() >= 4 && plInSet(2, 3));
  toastUntil = 0;
  longHold(120, RF_TOP + RF_ROW + 12);
  menuPick(0);
  CHECK(plFrom == PF_DIR && plCur == 3 && plDirA == 3 && plaScr == PS_NOW);
  plaGo(PS_LIB);
  tap(176, 14);
  CHECK(rfTab == 2 && rfCount() == 1);
  shot("m61-raf-odak");
  tap(230, 14);
  CHECK(rfTab == 3 && rfCount() == (int)plSets[2].size());
  plScan();
  CHECK(plSets[1].size() == 1 && plSets[1][0] == 2 && plInSet(2, 3));  // dosyadan geri gelir

  group("Müzik: pomodoro müziği");
  plaGo(PS_NOW);
  tap(265, 14);
  tap(60, OP_Y + 12);
  CHECK(plaScr == PS_POMO);
  tap(290, 49);
  CHECK(pmOn && cfg.pomodoro);
  tap(200, 114);  // Molada
  CHECK(plaScr == PS_PICK && pmoPick == 1);
  shot("m62-kaynak");
  int px, py;
  pkCell(7 + 1, px, py);  // yağmur
  tap(px + 20, py + 10);
  CHECK(plaScr == PS_POMO && pmKind[1] == PM_NOISE + NZ_RAIN && pmKind[0] == PM_ODAK);
  tap(200, 82);
  pkCell(6, px, py);
  tap(px + 20, py + 10);
  CHECK(plaScr == PS_LIB && rfTab == RF_DIRS);
  tap(120, RF_TOP + RF_ROW + 12);
  CHECK(plaScr == PS_POMO && pmKind[0] == PM_DIR && pmDir[0] == "Sezen Aksu");
  pmKind[0] = PM_ODAK;
  pmKind[1] = PM_MOLA;
  pmSave();
  pmLoad();
  CHECK(pmKind[1] == PM_MOLA && pmOn);
  pmoDraw(true);
  shot("m63-pomodoro");
  for (int i = 0; i < 8; i++) writeFakeMp3(plPath(i).c_str(), 400);
  timerReset();
  plWant = false;
  plTick();
  pmSec = 6;
  auto run = [&](int ms) {
    for (int i = 0; i < ms; i += 20) g_ms += 20, plTick();
  };
  run(100);
  timerToggleRun();  // çalışma başladı: ses yok, hemen odak listesi
  run(100);
  CHECK(plWant && plCur == 2 && plFrom == PF_ODAK && pmPhase == 1);
  run(3200);
  CHECK(plPhaseQ == 256);
  plFilePos = 7777;
  pomoBreak = true;  // mola: önce kısılır
  run(3000);
  CHECK(plCur == 2 && plPhaseQ > 90 && plPhaseQ < 170);
  run(3100);
  CHECK(plInSet(2, plCur) && plWant && plFrom == PF_MOLA);
  int mola = plCur;
  run(1500);
  CHECK(plPhaseQ > 60 && plPhaseQ < 200);  // açılıyor
  run(2000);
  CHECK(plPhaseQ == 256 && pmPlace[0].track == 2 && pmPlace[0].off == 7777);
  plFilePos = 5555;
  pomoBreak = false;  // moladan dönüş: odak şarkısı kaldığı yerden
  run(6200);
  CHECK(plCur == 2 && plWant && pmPlace[1].track == mola);
  run(3200);
  timerToggleRun();  // duraklat, sürdür: bölüm değişmez
  run(200);
  timerToggleRun();
  run(200);
  CHECK(plCur == 2 && !pmNext);
  plWant = false;  // elle durduruldu: molada kendiliğinden başlamaz
  run(100);
  pomoBreak = true;
  run(7000);
  CHECK(!plWant && syMode == SY_OFF);
  pomoBreak = false;
  run(200);
  pmKind[1] = PM_QUIET;
  plPlay(2);
  run(100);
  pomoBreak = true;  // molada sessizlik, dönüşte kendisi başlatır
  run(6500);
  CHECK(!plWant && pmHushed);
  pomoBreak = false;
  run(500);
  CHECK(plWant && !pmHushed && plCur == 2);
  pmKind[1] = PM_NOISE + NZ_CAFE;
  run(3200);
  pomoBreak = true;
  run(6500);
  CHECK(syMode == SY_NOISE && syNoise == NZ_CAFE && !plWant);
  pomoBreak = false;
  run(6500);
  CHECK(syMode == SY_OFF && plWant && plCur == 2);
  plSets[1].clear();
  pmPhase = 2;
  toastUntil = 0;
  run(6500);
  CHECK(toastUntil && plWant);  // boş liste: çalan sürer, söyler
  toastUntil = 0;
  timerReset();
  pmOn = false;
  pmSave();
  run(100);

  group("Müzik: haftalık özet");
  memset(wkDays, 0, sizeof wkDays);
  SD.remove(WK_LOG);
  uint16_t day = wkToday();
  CHECK(day > 20000);
  plAudio = true;
  plPlay(1);
  plTick();
  for (int i = 0; i < 100; i++) g_ms += 1000, plPosFr = plPosFr + 44100, plPullAt = millis(), plTick();
  CHECK(wkDay(day) && wkDay(day)->listen >= 95 && wkDay(day)->listen <= 102 && wkDay(day)->songs == 1);
  timerToggleRun();
  for (int i = 0; i < 60; i++) g_ms += 1000, plPosFr = plPosFr + 44100, plPullAt = millis(), plTick();
  CHECK(wkDay(day)->work >= 58 && wkDay(day)->work <= 61 && wkDay(day)->songs == 1);
  timerReset();
  static const uint16_t LI[13] = {95, 40, 0, 120, 60, 75, 30, 160, 95, 205, 40, 0, 110}, WO[13] = {60, 30, 20, 90, 45, 0, 25, 130, 120, 190, 75, 25, 100};
  for (int i = 0; i < 13; i++) {
    WkDay& d = wkSlot(day - 13 + i);
    d.listen = LI[i] * 60, d.work = WO[i] * 60, d.pomo = WO[i] / 25, d.songs = LI[i] / 4, d.amb = i * 40;
  }
  {
    File f = SD.open(WK_LOG, FILE_APPEND);
    for (int k = 0; k < 9; k++) f.print(String(day - k % 5) + "\t" + plPath(7) + "\n");
    for (int k = 0; k < 5; k++) f.print(String(day - 1) + "\t" + plPath(0) + "\n");
    for (int k = 0; k < 30; k++) f.print(String(day - 9) + "\t" + plPath(4) + "\n");  // geçen hafta: sayılmaz
    f.close();
  }
  WkTop top[3];
  int n = wkTop(day - 6, day, top, 3, svBuf, sizeof svBuf);
  CHECK(n == 3 && top[0].path == plPath(7) && top[0].n == 9 && top[1].path == plPath(0) && top[1].n == 5 && top[2].path == plPath(1) && top[2].n == 1);
  wkDirty = true;
  wkSave();
  WkDay keep[WK_N];
  memcpy(keep, wkDays, sizeof keep);
  memset(wkDays, 0, sizeof wkDays);
  wkLoad();
  CHECK(!memcmp(keep, wkDays, sizeof keep));
  plaGo(PS_OPT);
  tap(240, OP_Y + 12);
  CHECK(plaScr == PS_WEEK && wkSel == -1);
  shot("m64-haftam");
  tap(12 + 3 * 42 + 15, 130);
  CHECK(wkSel == 3);
  shot("m65-gun");
  CHECK(plaBack() && plaScr == PS_OPT && plaBack() && plaScr == PS_NOW);
  // Günlük büyüyünce son yarısı kalır, ilk satır bütün
  {
    File f = SD.open(WK_LOG, FILE_APPEND);
    String l = String(day) + "\t" + plPath(2) + "\n";
    for (int k = 0; k < 4000; k++) f.print(l);
    f.close();
    wkLoad();
    f = SD.open(WK_LOG, FILE_READ);
    CHECK(f.size() < 66000 && f.size() > 60000 && f.readStringUntil('\n') + "\n" == l);
    f.close();
  }
  SD.remove(WK_LOG);
  for (int i = 0; i < 8; i++) {
    File e = SD.open(plPath(i), FILE_WRITE);
    e.close();
  }
  plWant = false;
  plAudio = false;
  a2dp.conn = false;
  plTick();
  plScan();
  toastUntil = 0;
}

static void testJump() {
  group("Müzik oturumu: kitaplıkta harfe ve klasöre atlama");
  plFrom = PF_ALL;
  plScan();
  CHECK(plLetter.size() == 8 && plLetter[0] == 1 && plLetter[1] == 14 && plLetter[3] == 6 && plLetter[7] == 23);  // B M F T
  CHECK(plDirAt.size() == 2 && plDirAt[0] == 0 && plDirAt[1] == 3);  // Muzik, Sezen Aksu
  CHECK(plLetterOf("ışık") == 9 && plLetterOf("ilk") == 10 && plLetterOf("İz") == 10 && plLetterOf("Çiçek") == 3 &&
        plLetterOf("ğ") == 7 && plLetterOf("üç") == 25 && plLetterOf("9 Numara") == 31 && plLetterOf("") == 31 &&
        plLetterOf("queen") == 19 && plLetterOf("Zara") == 30);
  openApp(AID_PLAYER);
  plaGo(PS_LIB);
  tap(80, 14);  // Şarkılar
  CHECK(rfTab == 0 && rfAbcN == 8);  // B F G H M S T Y
  for (int i = 1; i < rfAbcN; i++) CHECK(rfAbc[i] > rfAbc[i - 1]);
  shellTouch(true, 308, RF_TOP + 4);  // harf şeridi: en üst
  CHECK(rfRail && rfRailRow == 0 && rfY == 0);
  for (int i = 0; i < 12; i++) {
    g_ms += 20;
    shellTouch(true, 308, 236);
  }
  CHECK(rfRailRow == rfAbcN - 1 && rfY == rfMax());  // en alt: son harf, liste sonuna dayanır
  step(40);
  shot("m30-harf-seridi");
  g_ms += 60;
  shellTouch(false, 0, 0);
  g_ms += 50;
  shellTouch(false, 0, 0);
  CHECK(!rfRail && plaScr == PS_LIB);
  int cur = plCur;
  drag(150, 80, 150, 200);  // parmakla kaydır: şarkı seçilmez, yukarı döner
  CHECK(plCur == cur && plaScr == PS_LIB && rfY < rfMax());
  for (int i = 0; i < 40; i++) step(20);
  CHECK(rfV == 0 && rfY >= 0);
  tap(290, 14);  // Klasör
  CHECK(rfTab == RF_DIRS && rfCount() == 2);
  shot("m31-klasorler");
  tap(100, RF_TOP + RF_ROW + 10);  // Sezen Aksu: şarkılarının başına
  CHECK(rfTab == 0 && rfY == std::min(rfMax(), 3.f * RF_ROW));
  CHECK(plaBack() && plaScr == PS_NOW);  // geri: sahneye
  homeShow();
}

// ============================================================================
// Yeni alan: dalga ve kapak, sözler, ses masası, plak, sahneler
// ============================================================================
// Yapay müzik (118 BPM): davul, zil, bas, tel. Sahnelerin çözümlemesine doğrudan verilir.
static double g_mt = 0;
static void feedMusic(int ms) {
  const float per = 60 / 118.f;
  for (int i = 0; i < ms * 441 / 10; i++) {
    double t = g_mt, ph = fmod(t, per), ph8 = fmod(t, per / 2), ph2 = fmod(t + per, per * 2);
    float kick = ph < 0.14 ? 21000 * exp(-ph * 24) * sin(2 * M_PI * (50 + 70 * exp(-ph * 40)) * ph) : 0;
    float hat = ph8 < 0.05 ? (rand() % 14000 - 7000) * exp(-ph8 * 70) : 0, sn = ph2 < 0.12 ? (rand() % 22000 - 11000) * exp(-ph2 * 28) : 0;
    static const float N[8] = {220, 261.6, 329.6, 440, 392, 329.6, 261.6, 293.7};
    float nt = N[(int)(t / per * 2) % 8], m = 0;
    for (int h = 1; h < 9; h++) m += sin(2 * M_PI * nt * h * t) / h;
    float x = kick + 5200 * sin(2 * M_PI * nt / 4 * t) + m * 3600 * exp(-ph8 * 3);
    scTap(x * .55f + hat * .5f + sn * .4f, x * .5f + hat * .55f + sn * .45f);
    g_mt += 1 / 44100.;
  }
}
static void play(int ms, int step = 20) {  // zaman ilerler: ses, çalar, kabuk
  for (int i = 0; i < ms; i += step) {
    if (plPlaying) feedMusic(std::min(step, 40));
    plPullAt = millis();
    g_ms += step;
    plTick();
    shellTick();
  }
}
// Gerçek çerçeve başlı MP3 (128 kbit/sn, 44,1 kHz): yalnız yan bilgideki global_gain anlamlı
static void writeGainMp3(const char* path, int frames, bool pic) {
  File f = SD.open(path, FILE_WRITE);
  if (pic) {  // ID3v2.3: TIT2, TPE1 ve APIC (JPEG başı yeter; çözücü burada sahte)
    std::string b;
    auto fr = [&](const char* id, const std::string& d) {
      b += id;
      b += (char)0, b += (char)0, b += (char)(d.size() >> 8), b += (char)(d.size() & 255), b += (char)0, b += (char)0;
      b += d;
    };
    fr("TIT2", std::string("\x03") + "Gece Yolculuğu");
    fr("TPE1", std::string("\x03") + "Deneme Topluluğu");
    std::string im("\0image/jpeg\0\3\0", 14);
    im += "\xFF\xD8\xFF\xE0";
    im += std::string(300, 'x');
    fr("APIC", im);
    uint32_t n = b.size();
    uint8_t h[10] = {'I', 'D', '3', 3, 0, 0, 0, 0, (uint8_t)(n >> 7 & 127), (uint8_t)(n & 127)};
    f.write(h, 10);
    f.write((const uint8_t*)b.data(), b.size());
  }
  for (int k = 0; k < frames; k++) {
    uint8_t fr[417] = {0xFF, 0xFB, 0x90, 0x64};
    float u = (float)k / frames, env = u < .06f ? u / .06f * .5f : u < .3f ? .55f + .1f * sinf(k * .5f) : u < .5f ? .9f + .1f * sinf(k * .9f) : u < .62f ? .35f : u < .93f ? .95f + .05f * sinf(k) : (1 - u) / .07f;
    int gg = 140 + (int)(env * 58);
    for (int g = 0; g < 4; g++) {  // iki parça × iki kanal; global_gain: 20. bitten sonra 21. bit (part2_3 12 + big 9)
      int bit = 4 * 8 + 9 + 3 + 8 + g * 59 + 21;
      for (int i = 0; i < 8; i++)
        if (gg >> (7 - i) & 1) fr[(bit + i) >> 3] |= 0x80 >> ((bit + i) & 7);
    }
    f.write(fr, sizeof fr);
  }
  f.close();
}
static void testInfo() {
  group("Müzik: şarkının dalgası, kapağı, saklanması");
  const char* P = "/Muzik/Tarkan - Kuzu Kuzu.mp3";
  writeGainMp3(P, 3000, true);
  File f = SD.open(P);
  uint8_t b[1536];
  uint32_t off = 0, len = 0;
  bool jpg = false;
  CHECK(siFindPic(f, off, len, jpg) && jpg && len == 304);
  f.seek(200000);
  int n = f.read(b, sizeof b), g = siGain(b, n);
  CHECK(g >= 140 && g <= 199);
  memset(b, 0xFF, sizeof b);
  CHECK(siGain(b, sizeof b) == -1);
  memset(b, 0, sizeof b);
  CHECK(siGain(b, sizeof b) == -1 && siLevel(-1) == 0);
  f.close();
  a2dp.conn = true;
  homeShow();
  plRepeat = 1;
  plPlay(7);
  CHECK(plTitle == "Gece Yolculuğu" && plArtist == "Deneme Topluluğu");
  plTick();
  CHECK(plPlaying);
  play(9000, 50);
  CHECK(si.idx == 7 && si.stage == 4 && si.done == WV_N && si.art && SD.exists(siPath(si.key)));
  int lo = si.wave[(int)(.56f * WV_N)], hi = si.wave[(int)(.8f * WV_N)];
  CHECK(hi > lo + 60 && si.wave[1] < hi);  // dalga şarkının yüksekliğini izliyor
  CHECK(si.gain > 0.55f && si.gain < 1.8f && fabsf(fxSongGain - si.gain) < 0.02f);
  uint8_t h1 = si.h1;
  uint16_t cg = si.coverGen;
  siOpen(7, P, plCueStart, plCueSize);  // ikinci kez: SD'den hemen
  CHECK(si.done == 0);
  siTick(P);
  CHECK(si.stage == 4 && si.done == WV_N && si.h1 == h1 && si.coverGen != cg && si.wave[60] > 0);
  uint8_t *c = new uint8_t[CV_LEN], *d = new uint8_t[CV_LEN];
  CHECK(siCoverOf(si.key, c) && !siCoverOf(12345, d) && memcmp(c, d, CV_LEN));
  siMakeArt(c, 12345, 0, 0);
  delete[] c;
  delete[] d;
  g_siJpgOk = false;  // çözülemeyen kapak: addan üretilir, şarkı etkilenmez
  SD.remove(siPath(si.key));
  siOpen(7, P, plCueStart, plCueSize);
  for (int i = 0; i < 80 && si.stage < 4; i++) siTick(P);
  CHECK(si.stage == 4 && !si.art);
  g_siJpgOk = true;
  SD.remove(siPath(si.key));
  siOpen(7, P, plCueStart, plCueSize);
  for (int i = 0; i < 80 && si.stage < 4; i++) siTick(P);
}
static void testLyrics() {
  group("Müzik: sözler (.lrc)");
  File f = SD.open("/Muzik/Tarkan - Kuzu Kuzu.lrc", FILE_WRITE);
  f.print("\xEF\xBB\xBF[ar:Deneme]\n[offset:+500]\n[00:12.50]Şehir uyurken yollar bizim\r\n[00:18.00]<00:18.00>Işıklar <00:19.10>akıyor camdan\n"
          "[00:24][00:48.2]Bir gece daha sürsün bu şarkı, sabaha kadar durmadan çalsın\nzamansız satır\n[00:30.00]\n");
  f.close();
  CHECK(lrcLoad("/Muzik/Tarkan - Kuzu Kuzu.mp3") && lrc->n == 5 && lrc->shift == 500);
  CHECK(lrcAt(11900) == -1 && lrcAt(12000) == 0 && lrcAt(17600) == 1 && lrcAt(23600) == 2 && lrcAt(47800) == 4 && lrcAt(900000) == 4);
  CHECK(lrcText(0) == "Şehir uyurken yollar bizim" && lrcText(1) == "Işıklar akıyor camdan" && lrcText(3) == "" && lrcText(2) == lrcText(4) && lrcText(9) == "");
  CHECK(!lrcLoad("/Muzik/Sezen Aksu/Firuze.mp3") && !lrc);
  openApp(AID_PLAYER);
  stSong = -2;  // yeniden açılsın: söz bulunur, kendiliğinden kipte Sözler sahnesine geçilir
  stAuto = true;
  play(600);
  CHECK(lrc && stScene == SCN_SOZ);
  plBaseMs = 25200;
  plDurMs = 78000;
  play(200);
  CHECK(svTxN >= 3 && svTx[0].hot > 10 && svTx[0].hotCol == C_TEXT);
  shot("m45-sozler-denetim");
  stShowPanel(false);
  plBaseMs = 26600 - plPosFr / 44.1;
  play(200);
  shot("m46-sozler");
}
static void testLyricAsk() {
  group("Müzik: söz isteği");
  SD.mkdir(LRC_DIR);
  SD.mkdir(LRC_ASK_DIR);
  SD.remove("/Muzik/Tarkan - Kuzu Kuzu.lrc");
  SD.remove(LRC_DIR "/Tarkan - Kuzu Kuzu.lrc");
  for (int i = 0; i < plCount(); i++) SD.remove(lrcAskPath(plPath(i))), SD.remove(lrcAskPath(plPath(i)) + ".yok");
  a2dp.conn = true;
  SD.rename("/Muzik/Tarkan - Kuzu Kuzu.mp3", "/sakla.mp3");
  writeFakeMp3("/Muzik/Tarkan - Kuzu Kuzu.mp3", 200);
  openApp(AID_PLAYER);
  plaGo(PS_NOW);
  stSong = -2;
  plPlay(7);
  plTick();
  plDurMs = 225000;
  CHECK(!lrcHave(plPath(7)) && lrcAskState(plPath(7)) == 0);
  for (int i = 0; i < 20; i++) g_ms += 500, plPullAt = millis(), plDurMs = 225000, plTick(), plaTick();
  CHECK(plPlaying && lrcAskState(plPath(7)) == 1);
  {
    File f = SD.open(lrcAskPath(plPath(7)));
    LrcAsk q;
    CHECK(lrAskParse(f, q) && q.name == "Tarkan - Kuzu Kuzu" && q.artist == "Tarkan" && q.title == "Kuzu Kuzu" && q.ms == 225000);
    f.close();
  }
  stSetScene(SCN_SOZ, true);
  step(40);
  shot("m66-soz-bekliyor");
  SD.rename(lrcAskPath(plPath(7)), lrcAskPath(plPath(7)) + ".yok");
  CHECK(lrcAskState(plPath(7)) == 2);
  // Kitaplık taraması: sözü ve isteği olmayan her şarkı bir kez
  {
    Lock l;
    prefs.begin("muzik", false);
    prefs.remove("lrk");
    prefs.end();
  }
  lrcSweepAt = -1;
  int n = 0;
  while (!lrcSweepStep() && n < 50) n++;
  CHECK(n == plCount() - 1);
  int asked = 0;
  for (int i = 0; i < plCount(); i++) asked += lrcAskState(plPath(i)) == 1;
  CHECK(asked == plCount() - 1);
  lrcSweepAt = -1;
  CHECK(lrcSweepStep() && lrcSweepAt == plCount());  // bitti: bir daha bakılmaz
  for (int i = 0; i < plCount(); i++) SD.remove(lrcAskPath(plPath(i))), SD.remove(lrcAskPath(plPath(i)) + ".yok");
  plWant = false;
  plTick();
  toastUntil = 0;
  SD.remove("/Muzik/Tarkan - Kuzu Kuzu.mp3");
  SD.rename("/sakla.mp3", "/Muzik/Tarkan - Kuzu Kuzu.mp3");
}
static void testMixer() {
  group("Müzik: ses masası");
  static Frame f[2048];
  openApp(AID_PLAYER);
  plaGo(PS_MIX);
  CHECK(mxPage == 0 && !fxC.c.eqMask);
  play(300);
  drag(mxBandX(0), MX_MID, mxBandX(0), MX_MID - 48);  // en pes bant yukarı
  CHECK(fxSet.eq[0] >= 6 && fxSet.eq[1] == 0 && fxBox[fxBoxI].eqMask == 1);
  play(200);
  tap(7 + 3 * 52 + 20, MX_PRE_Y + 10);  // Canlı
  CHECK(!memcmp(fxSet.eq, EQ_PRESETS[3].g, sizeof fxSet.eq) && mxPresetOf() == 3 && mixDirtyAt);
  play(400);
  shot("m40-masa-ekolayzir");
  tap(156, 14);
  CHECK(mxPage == 1);
  tap(60, 50);  // 8D
  tap(60, 150);  // Rahat
  CHECK(fxSet.orbit && fxSet.relax && !fxSet.karaoke);
  tap(60, 100);  // Yankı: belleği ayrılır
  CHECK(fxSet.room && fxC.rv.mem && fxBox[fxBoxI].room);
  shot("m41-masa-efekt");
  tap(60, 100);
  CHECK(!fxSet.room && !fxC.rv.mem);
  g_heapFree = 20 * 1024;  // yer yok: açılmaz, söyler
  tap(60, 100);
  CHECK(!fxSet.room && !fxC.rv.mem && toastUntil);
  g_heapFree = 96 * 1024;
  toastUntil = 0;
  tap(6 + 4 * 62 + 20, 216);  // Nightcore
  CHECK(fxSet.speed == SPD_NIGHT);
  tap(6 + 2 * 62 + 20, 216);
  CHECK(fxSet.speed == SPD_NORMAL);
  tap(240, 14);
  CHECK(mxPage == 2);
  shellTouch(true, 60, 120);
  for (int i = 0; i < 6; i++) {
    g_ms += 20;
    shellTouch(true, 60, 90);
  }
  CHECK(mxPad && fxPadX < -0.6f && fxBox[fxBoxI].padX == fxPadX);
  play(200);
  shot("m42-masa-suzgec");
  g_ms += 60;
  shellTouch(false, 0, 0);
  g_ms += 50;
  shellTouch(false, 0, 0);
  CHECK(!mxPad && fxPadX == 0);  // bırakınca ses eski haline döner
  tap(10, 14);
  CHECK(plaScr == PS_NOW && !mixDirtyAt);  // çıkınca saklanır
  FxSet keep = fxSet;
  fxSet = FxSet();
  mixLoad();
  CHECK(!memcmp(&fxSet, &keep, sizeof keep) && fxBox[fxBoxI].orbit);
  fxSet = FxSet();
  mixChanged();
  mixSave();

  group("Müzik: hız ve plağın durması (ses)");
  writeFakeMp3("/Muzik/Barış Manço - Gülpembe.mp3", 40);  // çerçeve k: hep 100·k
  plVol = 100;
  fxSet.level = false;
  fxApply();
  plPlay(0);
  plPlaying = true;
  fxSet.speed = SPD_NIGHT;
  fxApply();
  plA2dpData(f, 1024);
  CHECK(f[900].channel1 == 100 && f[950].channel1 == 200 && plPosFr == 1280);  // 1,25×: ilk çerçeve 1152/1,25 örnekte biter
  fxSet.speed = SPD_NORMAL;
  fxApply();
  plWant = plPlaying = false;  // duraklat: yavaşlayıp susar
  uint32_t p0 = plPosFr;
  int nz = 0, k = 0;
  for (; k < 40 && plSpin > 0; k++) {
    plA2dpData(f, 1024);
    for (auto& x : f) nz += x.channel1 != 0;
  }
  CHECK(k > 2 && k < 40 && plSpin == 0 && plPosFr > p0 + 2000 && plPosFr < p0 + 30000);
  plA2dpData(f, 1024);
  CHECK(f[0].channel1 == 0 && f[1023].channel1 == 0);
  plWant = plPlaying = true;  // sürdür: hızlanarak
  p0 = plPosFr;
  for (int i = 0; i < 40; i++) plA2dpData(f, 1024);
  CHECK(plSpin == 1);
  {  // şarkının altına serilen ses: şarkının çerçevelerine eklenir, düzeyiyle artar, duraklatınca o da susar
    auto level = [&](int bed, int lv) {
      writeFakeMp3("/Muzik/Barış Manço - Gülpembe.mp3", 200);
      plPlay(0);
      plPlaying = true;
      syBedSet(bed), syBedLv = lv;
      double d = 0;
      for (int b = 0; b < 100; b++) {
        plPullAt = millis();
        while (plMq && plReadOnce()) {
        }
        plA2dpData(f, 1024);
        if (b >= 50)
          for (int i = 1; i < 1024; i++) d += std::abs((int)f[i].channel1 - (int)f[i - 1].channel1);
      }
      return d / 51150;
    };
    double dry = level(-1, 1), wet = level(NZ_RAIN, 1), wetter = level(NZ_RAIN, 2);
    printf("    örnekler arası oynama: şarkı %.0f, altında yağmur %.0f, çok %.0f\n", dry, wet, wetter);
    CHECK(dry < 5 && wet > 50 && wetter > wet * 1.3);
    plWant = plPlaying = false;
    for (int i = 0; i < 60; i++) plA2dpData(f, 1024);
    CHECK(f[1000].channel1 == 0 && f[500].channel2 == 0);
    syBedSet(-1), syBedLv = 1;
    writeFakeMp3("/Muzik/Barış Manço - Gülpembe.mp3", 40);
    plPlay(0);
    plWant = plPlaying = true;
    plA2dpData(f, 64);
  }
  plStopFx = false;  // istenmezse hemen susar
  plWant = plPlaying = false;
  plA2dpData(f, 64);
  CHECK(f[0].channel1 == 0 && plSpin == 0);
  plStopFx = true;
  fxSet.level = true;
  fxApply();
  { File e = SD.open("/Muzik/Barış Manço - Gülpembe.mp3", FILE_WRITE); e.close(); }
  plSetVol(60);
}
static void testStage() {
  group("Müzik: sahneler ve dokunma");
  SD.remove("/Muzik/Tarkan - Kuzu Kuzu.lrc");
  openApp(AID_PLAYER);
  stAuto = false;
  plPlay(7);
  plTick();
  plDurMs = 78000;
  plBaseMs = 31000;
  plFavToggle(7);
  if (!plIsFav(7)) plFavToggle(7);
  toastUntil = 0;
  static const char* const S[SCENE_N] = {"plak", "sehir", "bulutsu", "tunel", "ufuk", "hifi", "dj", "gece", "sozler"};
  for (int k = 0; k < SCENE_N; k++) {
    stSetScene(k, false);
    stShowPanel(false);
    play(1500);
    CHECK(svFps > 0 && !stPanel && svH == 240 && svY0 == 0);
    shot(("m5" + std::to_string(k) + "-sahne-" + S[k]).c_str());
    if (k == SCN_PLAK || k == SCN_SEHIR || k == SCN_VU || k == SCN_GECE) {
      stShowPanel(true);
      play(300);
      shot(("m6" + std::to_string(k) + "-denetim-" + S[k]).c_str());
    }
  }
  // Dokun: denetimler; 7 sn dokunulmazsa yeniden tam ekran
  stSetScene(SCN_SEHIR, false);
  stShowPanel(false);
  play(100);
  tap(160, 100);
  CHECK(!stPanel);  // ikinci dokunuş beklenir
  play(400);
  CHECK(stPanel);
  play(8000, 100);
  CHECK(!stPanel);
  // Çift dokun: favori
  bool fav = plIsFav(plCur);
  tap(160, 100);
  tap(160, 100);
  CHECK(plIsFav(plCur) != fav && svHeart > 0);
  play(400);
  shot("m70-kalp");
  play(400);
  CHECK(!stPanel);
  // Yukarı kaydır: sonraki sahne, seçilen kalır; sola: sonraki şarkı
  drag(160, 180, 160, 80);
  CHECK(stScene == SCN_BULUT && !stAuto);
  play(200);
  shot("m71-sahne-adi");
  drag(200, 120, 80, 120);
  CHECK(plCur == 0);
  drag(80, 120, 200, 120);
  CHECK(plCur == 7);
  play(100);
  // Basılı tut: sahne listesi
  shellTouch(true, 160, 120);
  for (int i = 0; i < 40; i++) {
    shellTouch(true, 160, 120);
    play(20);
  }
  CHECK(plaScr == PS_SCENES);
  g_ms += 60;
  shellTouch(false, 0, 0);
  g_ms += 50;
  shellTouch(false, 0, 0);
  CHECK(plaScr == PS_SCENES);  // bırakmak bir şey seçmez
  play(600);
  shot("m72-sahne-listesi");
  tap(300, 14);
  CHECK(stAuto);
  tap(54, 60);
  CHECK(plaScr == PS_NOW && stScene == SCN_PLAK && !stAuto);
  // Plağa basılı tut: fren; çevir: sarar
  plDurMs = 78000;
  plBaseMs = 30000;
  plPosFr = 0;
  stShowPanel(false);
  play(1000);
  int x0 = 160 + 60, y0 = 120;
  shellTouch(true, x0, y0);
  for (int i = 0; i < 20; i++) {
    shellTouch(true, x0, y0);
    play(20);
  }
  CHECK(stt.kind == SK_DISC && plSpinTo == 0);
  for (int i = 0; i <= 40; i++) {  // yarım tur ileri (saat yönünde)
    float a = i / 40.f * (float)M_PI;
    shellTouch(true, 160 + (int)(60 * cosf(a)), 120 + (int)(60 * sinf(a)));
    play(20);
  }
  CHECK(stt.scrub > 4500 && stt.scrub < 7500);
  shot("m73-plak-sarma");
  uint32_t want = stPos();
  g_ms += 60;
  shellTouch(false, 0, 0);
  g_ms += 50;
  shellTouch(false, 0, 0);
  CHECK(plSpinTo == 1 && llabs((long long)plPosMs() - want) < 1500 && stt.kind == SK_NONE);
  // Duraklayınca denetimler gelir; bildirim balonunun altı çizilmez
  stShowPanel(false);
  plToggle();
  play(3500);
  CHECK(!plPlaying && stPanel);
  toast("Deneme");
  play(100);
  CHECK(svLimit == toastY && toastY < 240);
  play(3000);
  CHECK(svLimit == 240 && !toastUntil);
  // Ekran kapalıyken çizilmez
  int px = tft.dmaPushes;
  scrOff = true;
  play(200);
  CHECK(tft.dmaPushes == px);
  scrOff = false;
  plToggle();
  plTick();
  plaGo(PS_LIB);
  play(900);
  shot("m13-raf");
  plaGo(PS_NOW);
  // Kendiliğinden: 45 sn sonra vuruşta başka sahne
  stAuto = true;
  stSetScene(SCN_VU, false);
  play(47000, 100);
  CHECK(stScene != SCN_VU && stScene != SCN_GECE);
  // Ses kesilirse sahne yavaşlar, sorunsuz geçince yeniden hızlanır
  plTick();
  play(5000);
  CHECK(stCalm == 0 && svGapMs == 33);
  plHiccups = plHiccups + 1;
  play(1000);
  CHECK(stCalm == 0);
  plHiccups = plHiccups + 1;
  play(1000);
  CHECK(stCalm == 1 && svGapMs == 66);
  g_ms += 181000;
  play(200);
  CHECK(stCalm == 0);
  plWant = false;
  play(1000);
  homeShow();
}

// ---------------------------------------------------------------------------
// Müzikli ana ekran: kart, kahramanın dansı, bellek (çalarken ara bellek yok)
// ---------------------------------------------------------------------------
#include "hero_watch.h"
static void beatFeed() {  // 120 vuruş/dk: yarım saniyede bir bas vuruşu, arada hafif tiz
  static double t = 0;
  static double ph = 0;
  for (int i = 0; i < 1455; i++) {  // 33 ms
    double b = fmod(t, 0.5), env = b < 0.09 ? 1 - b / 0.09 : 0;
    ph += 2 * M_PI * 62 / 44100;
    float s = (float)(sin(ph) * env * 20000 + ((rand() % 2000) - 1000) * 0.6);
    scTap(s, s);
    t += 1.0 / 44100;
  }
}
static void beatTick() {
  if (plPlaying) beatFeed();
  plPullAt = millis();
  plTick();
}
static void testHome() {
  group("Müzik: ana ekran, kahraman ritimle dans eder");
  SD.remove("/Muzik/Tarkan - Kuzu Kuzu.lrc");
  setClock(2025, 12, 23, 15, 0);
  a2dp.conn = true;
  a2dp.audioCb(ESP_A2D_AUDIO_STATE_STARTED, nullptr);
  plPullAt = millis();
  plPlay(7);
  plTick();
  plDurMs = 200000;
  CHECK(plPlaying && muSounding());
  if (sprOk) spr.deleteSprite(), sprOk = false;  // çalarken bu bellek Bluetooth'undur
  toastUntil = 0;
  homeShow();
  hDay = HD_DAY;
  g_watchTick = beatTick;
  g_live = HRect{218, MC_BAR, 94, 2};
  scReset();
  watch(16000, "ısınma", true);
  CHECK(hWhere == HW_HOME && hMus.on && hMusA > 0.9f);
  CHECK(sig.bpm > 114 && sig.bpm < 126);
  // Vuruş sayacı duyulan vuruşlara kilitlenir
  float worst = 0;
  uint32_t b0 = hMus.beats;
  float p0 = hBeatP;
  for (int i = 0; i < 240; i++) {
    uint32_t s0 = hMus.beats;
    watch(33, "vuruş", true);
    if (hMus.beats != s0) {
      float f = hBeatP - floorf(hBeatP);
      worst = std::max(worst, std::min(f, 1 - f));
    }
  }
  printf("    %u vuruş, sayaç %.2f, en kötü sapma %.2f, tempo %.0f\n", hMus.beats - b0, hBeatP - p0, worst, sig.bpm);
  CHECK(hMus.beats - b0 >= 13 && fabsf(hBeatP - p0 - 15.9f) < 1.2f && worst < 0.2f);
  // Dans: her figür, yazıya değmeden, iz bırakmadan
  g_touch = g_smear = 0;
  std::set<int> poses;
  for (int k = 0; k < 8; k++) {
    H.gust = H.hidden = false;
    heroPlaceStrip(70 + k * 24);
    propsLeave(true);
    hAct(A_GROOVE);
    for (int i = 0; i < 180; i++) {
      watch(33, "dans", true);
      if (H.act == A_GROOVE) poses.insert(H.pose);
    }
    if (k < 4) shot(("m60-dans" + std::to_string(k)).c_str());
  }
  printf("    %zu poz, değen %d, iz %d\n", poses.size(), g_touch, g_smear);
  CHECK(poses.size() >= 5 && !g_touch && !g_smear);
  // Kendi seçince de çoğunlukla dans eder
  hSetForce = SE_NONE, hSet = HeroSet();  // (mevsimin nesnesi kurulacaksa önce onu kurar)
  int dance = 0;
  for (int i = 0; i < 200; i++) dance += heroChoose() == A_GROOVE, hLastAct[A_GROOVE] = 0;
  CHECK(dance > 60);
  // Uzun süre: gezer, dans eder; iz yok
  hSetForce = -1, hSet = HeroSet();
  std::set<int> acts;
  for (int i = 0; i < 150; i++) watch(2000, "müzikli ana ekran", true), acts.insert(H.act);
  printf("    %zu davranış, değen %d, iz %d\n", acts.size(), g_touch, g_smear);
  CHECK(acts.count(A_GROOVE) && acts.size() > 4 && !g_touch && !g_smear);
  CHECK(!sprOk);
  hSetForce = SE_NONE, hSet = HeroSet();
  // Çalışırken kitabını okur, başıyla ritim tutar; molada kalkıp dans eder
  heroPlaceStrip(150);
  hIdle(100);
  swRunning = true;
  homeDraw(true);
  watch(3000, "ders", true);
  CHECK(H.act == A_STUDY && H.pose == HP_NOD);
  shot("m61-ders");
  pomoBreak = true, pomoBreakUntil = millis() + 300000;
  bool up = false;
  for (int i = 0; i < 12 && !up; i++) watch(500, "mola", true), up = H.act == A_GROOVE;
  CHECK(up);
  pomoBreak = false;
  watch(20000, "mola bitti", true);
  CHECK(H.act == A_STUDY);
  swRunning = false;
  homeDraw(true);
  // Şarkı kartı: tuşlar ve Sahne
  toastUntil = 0;
  int c0 = plCur;
  tap(300, 84);
  CHECK(plCur != c0 && shScreen == SH_HOME);
  tap(265, 84);
  CHECK(!plWant);
  plTick();
  watch(4000, "duraklatıldı", true);
  CHECK(!hMus.on && hMusA == 0 && H.act != A_GROOVE);
  shot("m62-ana-duraklatilmis");
  tap(265, 84);
  CHECK(plWant);
  tap(265, 45);
  CHECK(curApp == &APP_PLAYER && muTab == 1);
  homeShow();
  // Söz varsa dans ederken mırıldanır
  {
    File f = SD.open("/Muzik/Tarkan - Kuzu Kuzu.lrc", FILE_WRITE);
    for (int i = 0; i < 40; i++) {
      char l[64];
      snprintf(l, sizeof l, "[%02d:%02d.00]Satır %d burada\n", i * 3 / 60, i * 3 % 60, i);
      f.print(l);
    }
    f.close();
  }
  plPlay(7);
  plTick();
  plDurMs = 120000;
  watch(2000, "söz", true);
  CHECK(lrc && lrc->n == 40);
  heroPlaceStrip(120);
  hAct(A_GROOVE);
  bool said = false;
  for (int i = 0; i < 200 && !said; i++) {
    plA2dpData(nullptr, 0);
    plPosFr = plPosFr + 1455;
    watch(33, "mırıldanma", true);
    said = hSay_.on;
  }
  CHECK(said);
  shot("m63-mirildanma");
  // Karttaki seçimler, odak sesi
  syStart(SY_NOISE);
  watch(500, "odak sesi", true);
  CHECK(syMode == SY_NOISE);
  shot("m64-ana-odak");
  tap(265, 84);
  CHECK(syMode == SY_OFF);
  // Kesintiler olursa boyama seyrelir, kahraman yine de iz bırakmaz
  plPlay(7);
  plTick();
  stCalm = 2;
  g_touch = g_smear = 0;
  hAct(A_GROOVE);
  for (int i = 0; i < 200; i++) {
    watch(33, "seyrek", true);
    stCalm = 2;
  }
  stCalm = 0;
  watch(400, "seyrek bitti", true);
  CHECK(!g_touch);
  g_watchTick = nullptr;
  SD.remove("/Muzik/Tarkan - Kuzu Kuzu.lrc");
  plWant = false;
  plTick();
  sprInit();
}

int main() {
  setupState();
  svSinInit();
  mixLoad();
  cloudOk = false;
  testLauncher();
  testPlayer();
  testScreens();
  testSafeBoot();
  testFeatures();
  testFreeUp();
  testLists();
  testJump();
  testAfh();
  testLook();
  testSynth();
  testSynthApps();
  testInfo();
  testLyrics();
  testLyricAsk();
  testMixer();
  testStage();
  testHome();
  group("kalıcı ayarlar");
  CHECK(Preferences::misuse() == 0);
  printf("\n%d denetim geçti, %d hata\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
