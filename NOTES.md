# NOTES: Gölge Kılıcı (12.12.2026)

Ayrıntılı tasarım ve kurallar: `docs/golge-kilici.md`.

## Durum
- **CYD tarafı bitti, dev/daxen'de.** `firmware/src/apps/games/kilic/`:
  - `kl_proto.h` paket biçimi
  - `kl_motion.h` hareket tanıma ve kalibrasyon
  - `kl_game.h` oyun kuralları
  - `kl_draw.h` çizici
  - `kl_arm.h` ekrandaki kol ve kılıç (3B, yaylı fizik, güçlendirme ışıltıları, yaralar)
  - `kl_net.h` UDP (lwIP soketi, her karede okunur, ayrı görev yok)
  - `kilic.h` ekranlar ve akış
  - `kl_art.h` görseller (`tools/kilic_art.py` üretir)
- Oyunlar listesinde ilk döşeme (10 döşemelik düzen). Müzik oturumunda yok.
- Rekor ana ekranın durum çubuğunda (kılıç simgesi + sayı).
- **Telefon uygulaması bitti, dev/daxen'de.** `golge-kilici/`: doğrudan Android Java, ek kitaplık yok.
  - Sesler `golge-kilici/tools/sesler.py` ile üretildi.
  - İş akışı `.github/workflows/golge-kilici.yml`: dev'de APK yapıt, main'de `kilic-vN` (make_latest: false).
  - CI'da derlendi (APK ~950 KB).
- **Bilgisayar testleri (tests.cpp, testKilic*):**
  - Yapay telefonla tanıma
  - Kurallar
  - Paketler (yedekli örnek, kayıp, taşma, kart seçimi, durum)
  - Ekran akışı (menü → kalibrasyon → test → oyun → kartlar → şövalye/kalkan → bağlantı kopması → oyun sonu → dokunmatik kip → çıkış)
- **Ölçümler (bilgisayarda):**
  - Tanıma (8 yön, ~17° sapma) 190/192 tam, 2 komşu çapraz, yanlış 0, fazladan 0; daire 24/24; kılıç izleme ~6°.
  - Dalga 1'de ortalama ~3900 piksel/kare (kol dahil).
  - Bot dengesi: `test/kilic/game_bot.cpp` (docs/golge-kilici.md → Tempo).
  - Flaş %84,4, durağan RAM +48 B.
  - Oyunun belleği ~25 KB, açıkken.
- **Yayınlandı (12.12.2026):** main = 08de751 → fw-v123 (CYD) ve kilic-v3 (APK). En son sürüm işareti v12'de kaldı.
  Bundan sonrası için de: kullanıcı "yayınla" demeden main'e itme.
- **İkinci tur (12.12.2026, kullanıcı denedi: 260 skoru geçemedi, kalibrasyonda geri dönüş sonraki yön sayılıyordu):**
  - Kalibrasyon 12 adım (8 yön + 2 daire) ve her savurmadan sonra "Ortaya getir ve bekle" (dördeyle dönüş açısı).
  - Protokol sürüm 2 (KF_CALRET, KE_WHIRL); eski uygulama/CYD birbirini uyarır.
  - Tempo: yavaş başlangıç, yeni düşmanlar alan sakinken ve tek başına; çapraz oklar 7'den, daire 3. şövalyeden.
  - Ekranda kol ve kılıç (telefonun duruşunu izler), güçlendirmeye göre ışıltı, kaybedilen kalpler kolda yara.
  - Kullanıcı bittiğinde doğrudan yayınlanmasını istedi ("Bitince direkt yayınla").
  - **Yayınlandı:** main = 215c5b3 → fw-v125 (CYD) ve kilic-v5 (APK). En son sürüm işareti v12'de kaldı.
    Flaş %85,3, durağan RAM değişmedi (65 472 B).
  - fw-123 bu güncellemeyi indirirken 3 kez "görev bekçisi" ile yeniden başladı (çökme: görev net, PC IRAM).
    Sebep: indirme döngüsü hiç beklemiyor, çekirdek 0'ın boşta görevi 5 sn çalışamıyor. Düzeltme 82d1678
    (her 4 KB'ta vTaskDelay(1): güncelleme, müzik oturumu, varlık paketi) → **fw-v127** (sürüm numarası CI
    çalışma sayısı: dev çalışması 126'yı aldı). fw-123'ün kendi indiricisi düzelmediği için kullanıcıya SD kart
    yolu (kök klasöre firmware-cyd_st7789.bin) önerildi. Kullanıcının kartı: cyd_st7789.
  - Bu tahmin eksikti: SD'den kurulan fw-127 de ilk açılışta çöktü. Kullanıcının SD günlüğü (gunluk.txt):
    115/123/127 hep GitHub'a şifreli bağlantı açarken (denetim, indirme, müzik yazılımı) "görev bekçisi",
    aynı PC 0x40083e29, görev net; Wi-Fi geç bağlanıp denetim atlanınca çökme yok. Sebep: GitHub'ın ECC
    zinciri (Sectigo E36 → E46 → USERTrust ECC) imza doğrulaması ~4-6 sn, çekirdek 0'ın boşta görevi
    çalışamıyor. Düzeltme abc37a8: setup başında esp_task_wdt_init(30, true) → **fw-v129** (main = abc37a8).
    Kullanıcı SD karttan kurdu: fw-129 Wi-Fi'li açıldı, 1 dk 51 sn sonra hâlâ fw-129 (sağlam işaretlendi),
    çökme kaydı yok (12.12.2026 17:52). Gölge Kılıcı v2 ve müzik oturumu indirmesi kartta henüz denenmedi.

## Bilinmeyenler (kartta ve telefonda denenmedi)
- Gerçek savurmalarda tanıma oranı; eşikler `kl_motion.h` başında (onThr 3.2 rad/sn, decideAng 0.52 rad).
- Kartta kare hızı (deneme ekranında güven gösteriliyor; oyunda kare hızı KC->fps'te ama ekrana yazılmıyor).
- Ev modeminin UDP gecikmesi ve yayın (broadcast) geçişi. Bulamazsa telefonda "IP ile bağlan".
- Seslerin kulağa nasıl geldiği.

## Sıradaki adımlar
1. Deneme geri bildirimine göre ayarla:
   - kolun görünüşü ve yayları (`kl_arm.h`: el konumu, K/C, kılıç boyu)
   - çapraz hoşgörüsü (`kl_game.h` lenient, cos ≥ 0,72) ve daire eşiği (`kl_motion.h` 1,6 tur)
   - eşikler
   - düşman hızları (`kl_game.h` speedMul, KL_CUT_D)
   - ses seviyeleri
   - görseller

## Bekleyen diğer iş
- `wip/zeka-oyunlari` dalı (GitHub'da):
  - 7 zeka oyunu bitti, testten geçti.
  - Dört Taş açılış kitabı ortadan başlayarak baştan üretilmeli (`tools/c4_book.cpp`, iki süreç ~40 dk).
  - Mat Bulmacası verisi (`tools/chess_puzzles.cpp`) ve ekranı yok.
  - Bu dal dev'in gerisinde: birleştirirken `games.h` çakışır (Gölge Kılıcı da 10 döşemelik düzeni kullanıyor).
