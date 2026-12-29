#pragma once
// SD kartın çalışırken çıkması ve geri takılması (yalnız Araçlar).
// main.cpp'den sırayla eklenir (tek çeviri birimi); kendinden önceki dosyalardaki tanımları kullanır.
//
//  - Çıkınca: bir okuma olmadığında ya da en geç 3 saniyelik yoklamada anlaşılır; bir saniye sonraki ikinci
//    yoklama da olmazsa "çıktı" sayılır. Yazı yerleşik yazı tipine döner, kayıtlar NVS'ye yazılır.
//  - Açılışta takılı olan kart geri takılınca: dosya sistemi bellekte durur (ESP-IDF FatFs her işlemde karta
//    durumunu sorar, yanıt gelince birimi kendisi yeniden bağlar; açık kalmış eski dosyalar geçersiz sayılır).
//    Bu yüzden yeniden başlatmadan sürer, bekleyen kayıtlar karta taşınır. Başka kart da olabilir.
//  - Açılışta kart yoksa: sonradan bağlamak tek parça ~27 KB ister (sys/sdlog.h) ve şifreli bağlantıya gereken
//    38 KB'lık parçayı böler. Zorlanmaz; takıldığı anlaşılır ve yeniden başlatmak gerektiği söylenir.
//  - Kartsız yoklama 0,3-0,6 sn bekler: arayüzde değil ağ görevinde yapılır (sdTakAg).
static bool sdBagliydi = false;         // açılışta bağlandı
static volatile bool sdGeldi = false;   // ağ görevi kartı okuyabildi, arayüz devralacak

#ifndef HOST
// Boş yuvada okuma bacağı boşta kalır, gürültü yanıt sanılmasın diye yukarı çekilir
static void sdTakHazir() {
  sdBagliydi = sdOk;
  gpio_pullup_en((gpio_num_t)SD_MISO);
}
// Hiç bağlanmamış yuvada kart var mı: karta "sıfırlan" (CMD0) denir, yalnız kart 0x01 yanıtını verir (~1 ms).
// Bağlı birimde asla çağrılmaz: kartı dosya sisteminin altından sıfırlardı.
static bool sdKartVar() {
  static const uint8_t CMD0[] = {0xFF, 0x40, 0, 0, 0, 0, 0x95};
  uint8_t r = 0xFF;
  sdSPI.beginTransaction(SPISettings(400000, MSBFIRST, SPI_MODE0));
  pinMode(SD_CS, OUTPUT);
  digitalWrite(SD_CS, HIGH);
  for (int i = 0; i < 10; i++) sdSPI.transfer(0xFF);
  digitalWrite(SD_CS, LOW);
  for (uint8_t b : CMD0) sdSPI.transfer(b);
  for (int i = 0; i < 9 && (r & 0x80); i++) r = sdSPI.transfer(0xFF);
  digitalWrite(SD_CS, HIGH);
  sdSPI.transfer(0xFF);
  sdSPI.endTransaction();
  return r == 1;
}
#endif

static void sdDurum(const String& s) {
  sysLog("sd", s);
  notify(I_SD, s);
  if (!scrOff) uiToast(s);
}

// Ağ görevinde: çıkarılmış kart yeniden okunabiliyor mu
static void sdTakAg() {
  static uint32_t son = 0;
  if (sdOk || !sdBagliydi || sdGeldi || millis() - son < 10000) return;
  son = millis();
  if (sdBoy(SD_DIR) != SD_OKUNMUYOR) sdGeldi = true;
}

// Arayüz görevinde (veri servisi)
static void sdTak() {
  static uint32_t son = 0;
  static uint8_t hata = 0;
  static int8_t vardi = -1;
  uint32_t ms = millis();
  if (sdGeldi && !sdOk) {
    sdSupheli = true;  // paket açılana kadar ağ görevi "paket yok" deyip indirmesin (sys/net.h)
    sdOk = true;
    if (sdBoy(SD_DIR) == SD_YOK) SD.mkdir(SD_DIR);  // başka kart
    packOpen();
    sdSupheli = false;
    queueMigrate();
    sdGeldi = false, hata = 0, son = ms;
    luaScanned = false;
    shellRedraw(true);
    sdDurum("SD kart yeniden takıldı");
    ntsBekleyen();
    return;
  }
  if (ms - son < (sdSupheli || hata ? 1000u : 3000u)) return;
  son = ms;
  if (!sdOk) {
    if (sdBagliydi) return;
    bool var = sdKartVar();
    if (var && !vardi) sdDurum("SD kart takıldı. Kullanmak için yeniden başlat");
    vardi = var;
    return;
  }
  if (sdBoy(SD_DIR) != SD_OKUNMUYOR) {  // kart yerinde: tek okuma tökezledi
    hata = 0;
    if (sdSupheli && !packOk && packOpen()) shellRedraw(true);
    sdSupheli = false;
    return;
  }
  if (++hata < 2) return;
  hata = 0;
  sdOk = false;  // önce bu: günlük dahil herkes kartı bıraksın
  packOpen();    // yerleşik yazıya döner, paket dosyasını kapatır
  sdSupheli = false;
  shellRedraw(true);
  sdDurum("SD kart çıktı. Takınca devam eder");
}
