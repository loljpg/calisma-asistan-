# NOTES: Gölge Kılıcı (12.12.2026)

Ayrıntılı tasarım ve kurallar: `docs/golge-kilici.md`.

## Durum
- **CYD tarafı bitti, dev/daxen'de.** `firmware/src/apps/games/kilic/`:
  - `kl_proto.h` paket biçimi
  - `kl_motion.h` hareket tanıma ve kalibrasyon
  - `kl_game.h` oyun kuralları
  - `kl_draw.h` çizici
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
  - Tanıma 144/144, fazladan kesme 0.
  - Dalga 1'de ortalama ~2900 piksel/kare.
  - Flaş %84,4, durağan RAM +48 B.
  - Oyunun belleği ~25 KB, açıkken.
- **YAYINLANMADI.** main hâlâ fw-v118. Kullanıcı "yayınla" demeden main'e itme.

## Bilinmeyenler (kartta ve telefonda denenmedi)
- Gerçek savurmalarda tanıma oranı; eşikler `kl_motion.h` başında (onThr 3.2 rad/sn, decideAng 0.52 rad).
- Kartta kare hızı (deneme ekranında güven gösteriliyor; oyunda kare hızı KC->fps'te ama ekrana yazılmıyor).
- Ev modeminin UDP gecikmesi ve yayın (broadcast) geçişi. Bulamazsa telefonda "IP ile bağlan".
- Seslerin kulağa nasıl geldiği.

## Sıradaki adımlar
1. Kullanıcı "yayınla" derse:
   - dev'i main'e it (`git push origin <sha>:refs/heads/main`).
   - fw-vN ve kilic-vN sürümlerinin çıktığını denetle.
2. Deneme geri bildirimine göre ayarla:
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
