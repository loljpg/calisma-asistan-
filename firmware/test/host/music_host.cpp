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
  homeShow();
  shot("m10-ana");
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
  plFrames = 44100 * 5;
  plSkip(-1);
  CHECK(plCur == 2);
  plFrames = 0;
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
  CHECK(plFavToggle(2) && plFavToggle(5) && plIsFav(2) && !plIsFav(3) && SD.exists(PL_FAV_FILE));
  CHECK(!plFavToggle(5) && plFav.size() == 1);
  plFavToggle(6);
  plScan(plLast);  // yeniden tarama: favoriler dosyadan
  CHECK(plFav.size() == 2 && plFav[0] == 2 && plFav[1] == 6);
  plFavOnly = true;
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
  plFavOnly = false;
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
  plFrames = 0;
  plaDraw(true);
  plSleepSet(30);
  if (!plIsFav(2)) plFavToggle(2);
  plaDraw(true);
  shot("m21-muzik-uyku-favori");
  tap(hdrActX(2) + 14, 14);
  CHECK(ov.kind == OV_MENU);
  ov = Overlay();
  plaDraw(true);
  tap(hdrActX(3) + 14, 14);
  CHECK(ov.kind == OV_MENU);
  shot("m22-muzik-secenekler");
  ov = Overlay();
  plaDraw(true);
  tap(160, 123);  // ilerleme çizgisinin ortası: sar
  CHECK(plBaseMs > 90000 && plBaseMs < 110000);
  tap(hdrActX(1) + 14, 14);
  tap(hdrActX(0) + 14, 14);  // kitaplıkta favoriler
  CHECK(plaScr == PS_LIB && plaFavView);
  shot("m23-favoriler");
  tap(160, HDR_H + 10);
  CHECK(plCur == plFav[0] && plFavOnly && plaScr == PS_NOW);
  plFavOnly = false;
  plaFavView = false;
  plSleepSet(0);
  plWant = false;
  plTick();
  { File e = SD.open("/Muzik/Sezen Aksu - Gidiyorum.mp3", FILE_WRITE); e.close(); }
}

static void testFreeUp() {
  group("Müzik oturumu: çalara ve Bluetooth'a yer açma");
  MP3FreeDecoder(plHx);
  plHx = nullptr;
  gcTried = false;  // glif önbelleği ve ara bellek yeniden (önceki çalışta bırakılmışlardı)
  if (!sprOk) sprInit();
  homeShow();
  CHECK(gcBytes() > 0 && sprOk);
  g_heapFree = 20 * 1024;  // bırakınca da çözücü sığmaz: dokunulmaz
  CHECK(!plMakeRoom() && gcBytes() > 0 && sprOk);
  g_heapFree = 60 * 1024;  // sığıyor: yine de ikisi bırakılır (Bluetooth'un ses sırasına pay)
  CHECK(plMakeRoom() && gcBytes() == 0 && !sprOk);
  homeShow();  // ikisi olmadan da çizilir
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
  tap(hdrActX(0) + 14, 14);  // kulaklık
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
  plDiag = {2, 30, 9, 3, 4, 21, 0, 5, 420, true};
  a2dp.conn = true;
  openApp(AID_PLAYER);
  plaGo(PS_BT);
  shot("m32-kulaklik-tani");
  plaGo(PS_NOW);
  shot("m33-calan-plak");
  homeShow();
  shot("m34-ana-ekran");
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
    double r = synthRms(SY_NOISE, k, &pk);
    CHECK(r > 2500 && r < 6000);  // aşağı yukarı eşit ses (dalga kabarıp çekildiği için biraz düşük)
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
  tap(150, FOC_Y + NZ_PINK * FOC_ROW + 15);
  CHECK(syMode == SY_NOISE && syNoise == NZ_PINK && !plWant && syEndAt == 0);
  tap(FOC_DUR_X + (SCR_W - 12 - FOC_DUR_X) * 5 / 8, FOC_DUR_Y + 14);  // 50 dk
  CHECK(focDur == 2 && syEndAt - millis() > 49 * 60000UL && syEndAt - millis() <= 50 * 60000UL);
  tap(150, FOC_Y + NZ_RAIN * FOC_ROW + 15);  // başka ses: geçer, süre yeniden
  CHECK(syMode == SY_NOISE && syNoise == NZ_RAIN && syEndAt - millis() > 49 * 60000UL);
  int v = plVol;
  tap(294, HDR_H + 15);
  CHECK(plVol == std::min(100, v + 5));
  step(100);
  shot("m35-odak");
  appBack();  // ekran kapanınca ses sürer
  CHECK(curApp == nullptr && syMode == SY_NOISE);
  homeShow();
  step(100);
  shot("m37-ana-odak");
  tap(260, 50);  // ana ekranda sağ üst: Odak'a döner
  CHECK(curApp == &APP_FOCUS);
  tap(150, FOC_Y + NZ_RAIN * FOC_ROW + 15);  // çalana dokun: durur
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
  tap(150, FOC_Y + NZ_WHITE * FOC_ROW + 15);
  CHECK(syMode == SY_OFF && toastUntil > millis());  // kulaklıksız çalmaz, söyler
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

static void testJump() {
  group("Müzik oturumu: kitaplıkta harfe ve klasöre atlama");
  plFavOnly = false;
  plScan();
  CHECK(plLetter.size() == 8 && plLetter[0] == 1 && plLetter[1] == 14 && plLetter[3] == 6 && plLetter[7] == 23);  // B M F T
  CHECK(plDirAt.size() == 2 && plDirAt[0] == 0 && plDirAt[1] == 3);  // Muzik, Sezen Aksu
  CHECK(plLetterOf("ışık") == 9 && plLetterOf("ilk") == 10 && plLetterOf("İz") == 10 && plLetterOf("Çiçek") == 3 &&
        plLetterOf("ğ") == 7 && plLetterOf("üç") == 25 && plLetterOf("9 Numara") == 31 && plLetterOf("") == 31 &&
        plLetterOf("queen") == 19 && plLetterOf("Zara") == 30);
  openApp(AID_PLAYER);
  plaFavView = false;
  plaGo(PS_LIB);
  tap(hdrActX(1, true) + 15, 15);
  CHECK(plaScr == PS_JUMP && plaJumpDirs());
  shot("m30-atla");
  tap(8 + 6 * PLA_J_CW + 10, plaJumpY() + 3 * PLA_J_CH + 10);  // Z: şarkı yok, ekran değişmez
  CHECK(plaScr == PS_JUMP);
  tap(8 + 7 * PLA_J_CW + 10, plaJumpY() + 2 * PLA_J_CH + 10);  // T
  CHECK(plaScr == PS_LIB && plaFirst == 2);                     // son sayfa: Tarkan görünür
  tap(hdrActX(1, true) + 15, 15);
  tap(8 + 1 * PLA_J_CW + 10, plaJumpY() + 10);  // B
  CHECK(plaScr == PS_LIB && plaFirst == 0);
  tap(hdrActX(1, true) + 15, 15);
  tap(240, HDR_H + 18);  // Klasör sekmesi
  CHECK(plaJumpTab == 1);
  shot("m31-atla-klasor");
  tap(100, plaJumpY() + PLA_J_ROW + 10);  // Sezen Aksu (3. sıra; son sayfaya sığdırılır)
  CHECK(plaScr == PS_LIB && plaFirst == 2);
  tap(hdrActX(1, true) + 15, 15);
  CHECK(plaScr == PS_JUMP && plaBack() && plaScr == PS_LIB);  // geri: kitaplığa
  homeShow();
}

int main() {
  setupState();
  cloudOk = false;
  testLauncher();
  testPlayer();
  testScreens();
  testSafeBoot();
  testFeatures();
  testFreeUp();
  testJump();
  testAfh();
  testLook();
  testSynth();
  testSynthApps();
  group("kalıcı ayarlar");
  CHECK(Preferences::misuse() == 0);
  printf("\n%d denetim geçti, %d hata\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
