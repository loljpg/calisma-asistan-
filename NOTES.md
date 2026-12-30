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
- **Üçüncü tur (12.12.2026). Yayınlandı (kullanıcı "yayınla" dedi): main = 93178ec → fw-v131 (CYD) ve kilic-v7
  (APK). En son sürüm işareti v12'de kaldı. Bundan sonrası için de: "yayınla" demeden main'e itme.**
  Kullanıcı v2'yi denedi: oynanış ve zorluk iyi; sağ/sol ters, kol ve kılıç fazla geometrik, vurma mesafesi
  kestirilemiyor, goblin dışındaki düşmanlar kağıt gibi; şövalyeye sinematik, sarsıntı ve güçlü titreşim istedi.
  - Sağ/sol ters: yapay telefon sol elliydi, yanlış çerçeveyi doğruluyordu. Çerçeve r = yukarı − aşağı, f = u × r;
    yatay ortalama ve tipAngle işaretleri düzeldi; benzetim sağ elli. KL_CAL_MAGIC 0xC7, eski 0xC6 kayıt açılışta
    dönüştürülür (yeniden kalibre gerekmez). Test: kolu sağa savurunca kılıç ekranda sağa.
  - Derinlik: yerde kesme çizgisi, düşman gölgeleri, yürüyüş zıplaması/yalpası, menzilde altın çerçeve ve
    aydınlanma (eski kod menzilde karartıyordu: kademe yönü tersti, düzeldi).
  - Şövalye sinematiği (3,4 sn, şeritler, ad ve geliş), ekran sarsıntısı (adım, darbe, düşüş), yeni olaylar
    KE_STOMP 21, KE_BOSS_HIT 22, KE_INRANGE 23 (protokol sürümü değişmedi: eski uygulama bilmediği olayı yok sayar);
    telefonda stomp.wav, boss_hit.wav ve güçlü titreşim desenleri.
  - Görseller kullanıcının verdiği paketlerden: Retro FPS Enemy Kit gulyabanisi (iskeletin yerine, 13 kare:
    yürüme, hamle, pençe, acı, ölüm), BigWander NightBound üç uzun kılıç (menüde sağ üstte seçilir, prefs
    kilic/sword), kol parçaları aynı paletle çizildi. kl_art.h 36 görsel, 41 681 bayt.
  - **Lisans:** paketler oyunda kullanılabilir ama paketin/parçalarının paylaşımı yasak; depo herkese açık.
    Özgün dosyalar `firmware/tools/kilic_assets/` (gitignore) içinde, depoya yalnız dönüştürülmüş kl_art.h girer.
    Bu oturumun kopyaları: /tmp/assets (çalışma alanı silinince gider; yeniden üretmek için kullanıcıdan
    zip'ler tekrar istenir).
  - Telefon: güçlendirme seçimi sandıkla (28×24 piksel sandık, dokununca sarsılır ve açılır, ışık ve kıvılcım,
    chest.wav). Müzik düğmesi: fon, şövalye müziği ve sandık sesi telefondan seçilir (ACTION_OPEN_DOCUMENT,
    kalıcı izin; dosya depoya girmez). Kullanıcının Dreamer.wav'ı (78 sn, 48 kHz, 32 bit kayan nokta, 30 MB)
    OGG'ye çevrilip kendisine gönderildi (1,4 MB); fon müziği olarak seçecek. Sandık ve şövalye müziği için
    tommusic paketinden dosya seçmesi önerildi.
  - Bilgisayar testleri 894 + 317 denetim geçti; hareket benzetimi 0,3'te %98,5 tam, yanlış 0, daire 180/180.
    CI yeşil (dev = d7bb403): yazılım 4 ortamda derlendi, flaş %86,6 (1 701 701 / 1 966 080), durağan RAM
    değişmedi (65 472 B); APK yapıtı golge-kilici-v6 (~1 MB). Kartta ve telefonda denenmedi.
- **Dördüncü tur (12.12.2026). Yayınlandı (kullanıcı "yayınla" dedi): main = 867171e → fw-v135 (CYD) ve kilic-v9
  (APK, ~1,5 MB). En son sürüm işareti v12'de kaldı. Bundan sonrası için de: "yayınla" demeden main'e itme.** Kullanıcı 3. turu denedi,
  8 madde istedi ve "seçtirme, hepsini yap; beğendiklerimi tutarım" dedi. Ayrıntı docs/golge-kilici.md.
  - Zorluk (Kolay/Normal/Kâbus, menüde, prefs kilic/diff), dalgayla artan hız; muhafız (iki vuruş), okçu (ok
    savuşturulur), seçkin (mor kenar, +1 can, ×3 altın, %50 ruh taşı).
  - Altın ve ruh taşı; her şövalyeden sonra demirci (zırh, alev/buz/şimşek yolu, alev halkası, yer sarsıntısı,
    iksir); 11 kart, 4 nadirlik, tekrar yok, en nadiri üstte.
  - 4 bölge (zindan, orman, buz mağarası, volkan): kendi duvar/zemin deseni, sis ve meşale rengi, düşman
    ağırlıkları, şövalyesi. Beyaz duvar yok.
  - Büyüler: daire = alev halkası (bekleme), iki aşağı = yer sarsıntısı.
  - Yer çizgisi kalktı: menzilde meşaleler alevlenir, gözler kırmızı. Yan gölgelendirme, kenar yumuşatma, 4 kademe
    sis; kalın silindir kol, yüzü dönen kılıç (parıltı). Yeni görseller kl_art2.h (tools/kilic_art2.py, kendi
    çizimimiz); kl_art.h dokunulmadı (özgün paketler bu oturumda yok).
  - Hareket: kalibrasyonda her yön iki kez; telefon 200 Hz (paket başına son 4 örnek); kılıç ileri kestirimi;
    daire süzülmüş uç hızıyla, kısa duraklamada açı yeniden bağlanır.
  - Protokol sürüm 3 (KLT_* bayt yerleri, B/D paketleri, 14 yeni olay). Eski uygulama/CYD birbirini uyarır.
  - Telefon: demirci ekranı, nadir sandıklar (demir/gümüş/mor/altın kuşak), gösterge (bölge, 6 kalbe dek, altın,
    ruh taşı, büyü beklemeleri), 9 yeni ses (sesler.py sonuna eklendi; eski WAV'lar bayt bayt aynı).
  - Ölçümler (bilgisayar): testler geçti; hareket 1437/1440, daire 180/180, izleme 5,6°; dalga 1 ~7900
    piksel/kare (3. turda ~3900), 0 tam kare. Bellek (64 bit): çizici 27,2 KB tek blok (3. turda 21,9), kol 2,2,
    oyun 2,9, bağlantı 2,1 KB. Telefon kodu yerelde eski android.jar ile tür denetiminden geçti.
  - CI (dev = 347bd54) yeşil: 4 ortam derlendi, flaş %88,3 (1 736 889 / 1 966 080; 3. turda %86,6), durağan RAM
    değişmedi (65 472 B); APK yapıtı golge-kilici-v8 (~1,3 MB). İlk deneme (d7c0358) bağlanamadı: kod büyüyünce
    "l32r: literal target out of range"; platformio.ini [daxen] build_src_flags = -mtext-section-literals ile düzeldi.
    Bu oturumda pio yerelde çalışmıyor (platformio kayıt sunucusu ağda kapalı); derlemeyi CI'da dene.
  - Bot (600 ms/%15): Kolay 10,1, Normal 6,6, Kâbus 4,2. dalga (3. turda Normal 9,4).
- **Ekranı uyandırma (12.12.2026, kullanıcı isteği, dev'de):** BOOT ile kapatılan ekran artık tek dokunuşla değil
  **çift dokunuşla** açılır (iki dokunuşun başları arası ≤ 500 ms; os/home.h shellTouch). Kapalıyken her dokunuş
  yutulur, hiçbir şeye basmaz. BOOT kısa basış yine açar/kapatır; alarm kendiliğinden açar. Test güncellendi,
  935 + 317 denetim geçti. README'deki BOOT tarifi de düzeltildi.

- **Renk ve akıcılık (12.12.2026, fw-v135 denemesinden sonra, dev'de):** kullanıcı: "renkler çok parlak, fps bir tık
  düşmüş". Kartta sahne beyazımsı, sis açık/leylak görünüyordu (bilgisayarda koyu).
  - Menüde **Ton** düğmesi (Koyu varsayılan / Orta / Açık), prefs "tone". Sahne renkleri γ eğrisinden geçer
    (`kl_draw.h` klSetTone, `kl_arm.h` klaRgbT). Sisler koyuya çekildi, buz malzemeleri koyulaştı.
  - Çekirdek (os/kernel.h): geride kalan servis artık bir tam periyot değil `max(2, period/8)` ms sonra çalışır.
    16 ms'yi aşan oyun karesi eskiden döngüyü 32 ms'ye çıkarıyordu (20 ms kare → 36 ms, ~28 fps); şimdi ~22 ms.
  - Sarsıntı 33 ms yerine 60 ms'de bir yer değiştirir (her değişim tam ekran çizimi).
  - Duraklatma ekranında "N fps · ort X ms · en uzun Y ms" (son oyun saniyesi). Kullanıcıdan bu sayıları iste.
  - Sonraki akıcılık adımları (ölçüme göre): DMA ile çift bant aktarımı, sıcak döngülere IRAM_ATTR, ışıma/kenar
    yumuşatma maliyeti, sis hesabını tabloya almak.

- **Kasma/donma turu (16.12.2026, fw-v164 denemesinden sonra, dev'de):** kullanıcı: müzik modunda BT cihazlar
  listelenmiyor, BT bağlanınca arayüz ~0,5 fps; genel kasma; animasyonlar şimdilik bırakılsın; temalar pek
  düzgün değil (saat yüzleri güzel, kalsın); dokununca LED gereksiz; bellek boşta 35 / en az 22 KB (müzik),
  SD'siz 180 / 169, SD'li 125 / 65 KB.
  - Geçişler (kayma, büyütme, parmağı izleyen sayfa) kapalı: cfg.fx hep 0 (store.h, yedek, Görünüm satırı yok).
  - Dokununca LED kaldırıldı (cfg.touchLed hep false; fxLedTap silindi). Web panelindeki iki kutu artık etkisiz
    (panel.html varlık paketinde; paket yeniden üretilmedi).
  - Müzik oturumunda bildirim çekmecesi kapalı (SD okuma/yazma ve 40 kayıtlık liste Bluetooth'un payından).
  - Çekirdek: geride kalan servis period/4 (en az 3 ms) sonra (fw-v137'de period/8 idi).
  - SD'li bellek farkı (~55 KB) büyük ölçüde beklenen: glif önbelleği 16+4 KB, yazı tipi dizinleri, SD sürücüsü.
  - fw-v169 yayınlandı. Kullanıcı: BT listesi hiç dolmuyor; eşleşme kipindeki kulaklık hemen kendiliğinden
    bağlanıyor. Neden: aranmadan bağlanan cihaz plFound'a hiç girmiyordu, bağlıyken de arama yok. Düzeltme
    (dev'de): bağlanınca seçili kulaklık listeye eklenir (plOnState). 0,5 fps sorunu fw-v169'da animasyonlar kapanınca geçti (kullanıcı doğruladı).
    Tablet listede görünmez: kart A2DP kaynağı, yalnız ses çalan (rendering) cihazları listeler; beklenen davranış.
  - Temalar: kullanıcı sonradan "çalışıyor, sorunu yok" dedi; tema işi kapandı.
  - docs/dugum.md: harici anten için ESP32-WROOM-32U düğüm önerisi.

- **Futbol Tur 1 (16.12.2026, dev'de; ayrıntı `docs/futbol.md`).** Kullanıcı: PES 2013 tarzı, daha modern
  11'e 11 futbol; telefon kumanda; iki telefonla iki kişi; 2026-27 Süper Lig takımları gerçek renklerle, takım ve
  oyuncu adlarında küçük farklar; ten rengine göre piksel oyuncu; gerçekçi fizik; PES13'teki her şey (oyuncu
  değişikliği vb.). Turlara bölündü:
  - Tur 1 (bu): üçüncü yazılım **Futbol oturumu** (`src/futbol/futbol_main.cpp`, DX_FUTBOL; Araçlar flaşın %96,5'i
    dolu olduğu için ayrı). Boştaki yuvadan açılır (`sys/session.h` ssKind; SD `oturum-futbol-<model>.bin`, yoksa
    GitHub). Araçlar → Oyunlar → Futbol (10. döşeme). Motor, yayın kamerası çizimi, menü, istatistik, devre arası,
    duraklatma, iki telefon (1 kişi / 2 kişi karşı / 2 kişi birlikte), titreşim. Telefon uygulaması
    `futbol-kumanda/` (iş akışı futbol-kumanda.yml, main'de `futbol-vN`). Yazı tipi `tools/fbfont.py` (DejaVu).
  - Kart yoksa: kayıtlı ağlara bağlanamayınca kendi Wi-Fi'si DAXEN-Futbol / daxenfutbol.
  - Bilgisayarda: `test/futbol/app.cpp` run.sh içinde (28 denetim). sim.cpp 18 maç: 2,5 gol, 9,8 şut, %68 pas,
    1,9 korner, 1,7 faul.
  - Bilinmeyen: kartta kare hızı (duraklatma başlığında "N kare/sn", seri portta 5 sn'de bir); ev modeminde UDP
    yayını; dokunmatik ayarı futbol yazılımında doğru mu (Araçlar'ın "cs" kaydı okunuyor).
  - Kadrolar: dört büyükler aramadan (kaynaklar tutarsızdı, bazıları 2025 bilgisi); öbür 14 takım uydurma adlı.
  - Tur 2: kartlar, ofsayt, penaltı/serbest vuruş, oyuncu değişikliği, diziliş/taktik, kondisyon, 18 takımın
    gerçek kadroları. Tur 3: lig/kupa, telefonda ad düzenleyici (SD kadro.txt), tekrar.

- **PFE 13 (Profesyonel Futbolun Evrimi), futbolun son hali (16.12.2026, dev'de; ayrıntı `docs/futbol.md`).**
  Kullanıcı (aracı oturumdan): iki kişi oynansın, kadro kurulsun, kariyer/lig istemiyor; 11'e 11 ekranda küçük
  kalabilir → 5/7/11 seçeneği ve kamera Yakın/Orta/Uzak (varsayılan Yakın); klasik oyun kolu görünümlü
  kumanda, SABİT çubuk; adı "PFE 13" (kendi yazı biçimimiz, PES logosu/yazısı kopyalanmadı); "tam oynanabilir
  final hali, her senaryo denensin, çıktığı gibi yayınlansın". Flaştaki boş şeyleri SD'ye taşıma isteği:
  gerek yok (futbol zaten ayrı oturum), yapılmadı.
  - Kurallar: sarı/kırmızı (iki sarı kırmızı, son adam), ofsayt (5'e 5'te yok), penaltı, barajlı serbest vuruş,
    endirekt; kondisyon (hız, ivme, isabet); 5 değişiklik; bilgisayar da değiştirir.
  - Kadro ekranı (maç öncesi ve maçta), 5+3+3 diziliş, kayıtlar NVS "pfe" (`fb_store.h`).
  - 18 takımın 18'er kişilik kadrosu `tools/fbsquads.txt` → `fbsquads.py` → `fb_squads.h`; ERZ, AMD, ÇRM için
    güvenilir kadro bulunamadı (üretilmiş adlar).
  - Telefondan ad düzenleme: kumandada İSİMLER ('N'/'E' → 'L'/'G').
  - Testler: app.cpp 1186 denetim (ASan/UBSan) her senaryo; sim 36 maç: 11'e 11 1,8 gol, 10 şut, 0,6 sarı,
    0,2 ofsayt, 4,5 değişiklik, penaltı ~%80 gol; serbest vuruş ~%8 gol, ~%25 barajdan döner.
  - Bilinmeyen: kartta kare hızı (yakın kamera daha çok oyuncu çizer), telefonda kol görünümü (bilgisayarda
    benzetimle kontrol edildi, APK CI'da derlenir).

- **PFE 13 düzeltmeleri (17.12.2026, fw-v174 / futbol-kumanda-v3 denemesinden sonra, dev'de).** Kullanıcı: omuz
  tuşlarına basmak zor, kolda oynanış mantıklı olmadı → "kumandayı omuzsuz yap, mobil PES kontrolleri gibi";
  kontrol edilen oyuncunun üstündeki imleç kötü; renkler soluk, aşırı parlak, beyaz gibi parlıyor.
  - Kumanda: omuz tuşu yok; solda sabit çubuk, sağ altta 5 büyük tuş. Duruma göre değişir: top bizde/duran
    top: ŞUT PAS ARA PAS ORTA KOŞ; top rakipte: KAY BASKI DEĞİŞ KALECİ KOŞ (kart 'T' paketine FBT_PLAY ekledi).
    Yeni: KALECİ (topsuzken ORTA basılı) kaleciyi topa çıkarır (`fbGkRush`).
  - İmleç: eski işaret oyuncu satırı dışında kalıyordu (neredeyse hiç çizilmiyordu); şimdi başın üstünde büyük,
    koyu kenarlı, hafif oynayan ok; 1. telefon camgöbeği, 2. turuncu (`fbCursorRow`).
  - Renk: Gölge Kılıcı'ndaki gibi ton eğrisi; menüde **Ton** (Koyu varsayılan γ1,8 / Orta γ1,45 / Canlı γ1,2 +
    doygunluk), ayarlarda saklanır (eski kayıt da okunur). [Sonra: kök neden ekran terslemesiydi; tonlar
    Doğal/Canlı/Koyu oldu, aşağıda.] Başlık yazısı okunur hale getirildi.
  - Kartta bakılacak: Koyu yeterince koyu mu (değilse γ artır), imleç görünüyor mu, tuş yerleri başparmağa uyuyor mu.

- **Ekran rengi kök neden (17.12.2026, dev'de).** Kullanıcı: "ters çevir" kapalıyken PFE 13 sahası beyaz gibi;
  açınca saha düzeliyor ama öbür renkler garip. Neden: iki USB'li kartın ST7789 paneli doğru renk için
  tersleme (INVON) ister; TFT_eSPI açılışta INVON yollar ama bizim kod `invertDisplay(cfg.invert)` ile
  varsayılan "kapalı"da INVOFF yolluyordu → bütün cihazda negatif görüntü (Gölge Kılıcı'nın soluk/beyazımsı
  görüntüsü, temaların tuhaflığı da bu). Ayrıca renk sırası RGB'ydi, panel BGR (CYD2USB topluluk ayarı da
  BGR): ters çevirince kırmızı-mavi yer değiştiriyordu.
  - Düzeltme: ST7789 derlemelerine `-DTFT_RGB_ORDER=0` (BGR); `config.h` panelInvert: ayar doğru renge göre
    (kapalı = doğru). Ayar yeni anahtarda "inv2" (yedekte "ters2"), eski değer okunmaz; herkes doğru renkle
    başlar. Tek USB'li (ILI9341) kartta davranış değişmedi.
  - Telafi için konan koyu tonlar geri alındı: Gölge Kılıcı Ton varsayılanı Açık (kayıt "tone2"), PFE 13 Ton
    Doğal / Canlı / Koyu (varsayılan Doğal).
  - Kartta doğrulanacak: renkler doğru mu (kırmızı forma kırmızı, saha yeşil, arayüz koyu). Panel partisi
    farklıysa "Renkleri ters çevir" yine elle düzeltir.
- **PFE 13 3. tur: hissiyat (17.12.2026; "yayınla" ile main 5e9e895 → fw-v178, futbol-v6).** Kullanıcı: "boş, soğuk, yapay hissettiriyor; benzer projeleri
  incele, oynanışı ve fiziği maksimuma zorla". Türün bilinen ilkeleri uygulandı (geniş web taraması yapılmadı):
  - Ses: kartta hoparlör yok sayılır; telefon stadyum sesini kendisi üretir (`Stadium.java`, AudioTrack 22 kHz):
    heyecana göre tribün uğultusu, vuruş, düdük, direk, file, "ooo", yuhalama, gol coşkusu. Kart 'S' ses
    olaylarını anında, T paketinde FBT_HYPE ve FBT_ATK baytlarını yollar (FBT_LEN 29; telefon 26'dan uzununu kabul eder).
  - Gol anı: sevinç (atan köşeye, arkadaşlar sarılır), kamera atanı izler, ekran sarsıntısı (gol, direk),
    tribün kıpırtısı ve flaşlar, ağır çekim tekrar (fb_app.h fbRp, ~12 KB statik; PAS/ŞUT geçer), "(k.k.)",
    "Kıl payı!". Santra 3 → 4 sn sonra (FB_GOAL_T).
  - Oynanış: pas tuşu basılı tutma = güç ve uzaklık (fbPassPow/fbPassDist, alıcı seçiminde |d − istenen|),
    güç çubuğu okun üstünde; alıcı kol boşken topu karşılar; iyi ilk dokunuş koşu yönüne açılır; yapay zekâda
    en yakın orta saha kısa pas açısına gelir (kurulumda), ikinci orta saha derine koşar.
  - Sim (18 maç, 5 dk): 11'e 11 gol 1.56 → ~1.8, 7'ye 7 7.4 → 7.4, 5'e 5 7.3 → 6.8; NaN/takılma 0. Koşuların
    ilk hali 7'ye 7'de 12,6 gole çıkarmıştı; kısa seçenek yalnız orta sahaya, derin koşu 11 m'ye indirildi.
  - Kartta doğrulanacak: ses gecikmesi ve yüksekliği, tekrarın akıcılığı, flaşların fazla olup olmadığı,
    güç çubuğunun okunurluğu; RAM (tekrar 12 KB) CI derleme çıktısında.

## Bilinmeyenler (kartta ve telefonda denenmedi)
- Gerçek savurmalarda tanıma oranı; eşikler `kl_motion.h` başında (onThr 3.2 rad/sn, decideAng 0.52 rad).
- Kartta kare hızı (deneme ekranında güven gösteriliyor; oyunda kare hızı KC->fps'te ama ekrana yazılmıyor).
- Ev modeminin UDP gecikmesi ve yayın (broadcast) geçişi. Bulamazsa telefonda "IP ile bağlan".
- Seslerin kulağa nasıl geldiği.
- Üçüncü tur: kartta kare hızı (piksel kol ve kılıç, gölgeler, sarsıntıda tam ekran çizim); telefonda müzik
  seçici ve sandık ekranı; kullanıcının seçtiği dosyaların çalması.

## Sıradaki adımlar
1. Ton ve akıcılık turu kullanıcı "yayınla" deyince **fw-v137** olarak yayınlandı (main = 5db03d1; sürüm numarası
   CI çalışma sırasından gelir, fw-v136 yok). Telefon uygulaması değişmedi (kilic-v9 geçerli).
   Kullanıcı denesin: hangi Ton iyi, zindan/orman dalgalarında duraklatmadaki fps sayıları.
   Kartta özellikle: kare hızı (sis, kenar yumuşatma, 7900 px/kare), 27 KB tek blok bellek, 200 Hz UDP.
2. Deneme geri bildirimine göre ayarla:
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

## Oda Nöbetçisi ve Ağ Radarı (dev/oda-nobetcisi)
- Kullanıcı istedi ve "çıkınca direkt yayınla" dedi; Gölge Kılıcı sürümünün üstüne, bir sonraki sürüm.
- Kod: `core/sentrycalc.h`, `sys/sentry.h`, `apps/sentry.h`; `core/radarcalc.h`, `sys/radar.h`, `apps/radar.h`.
  Üretici tablosu SD paketinde (`assets/oui/oui.bin`, `tools/make_oui.py`).
- Ad önekleri: Nöbetçi `nb*`, Radar `ag*` (st* ve rd* Mağaza ve Okuyucu'da var). `unix` g++'ta makro; kullanma.
- Kartta denenmedi: CSI'nin bu kartta ne kadar duyarlı olduğu, eşikler (`sentrycalc.h`), ARP/ping
  sürelerinin büyük ağlarda tutarlılığı. Belgeler: docs/nobetci.md, docs/radar.md.

## Gözcü, ev haritası, kalıcı radar (dev/vane-harita)
- Kullanıcı (Dec 12) Nöbetçi ikinci hareketi kaçırıyor, radar konumları gerçek mi, sayı 9→4 düştü dedi;
  telefon uygulaması + ev haritası istedi. "Bitince testlerden geçir, sonra doğrudan yayınla".
- Gerçek: tek antenle yön yok, uzaklık yalnızca sinyal gücünden; duvar Wi-Fi ile çıkarılamaz.
  Harita telefonda çizilir (yürüyerek + parmakla), kullanıcı düzeltir, karta gönderilir.
- Kod: `core/mapcalc.h` (harita biçimi), `core/linkcalc.h` (UDP 47810 protokolü, başlıkta belgeli),
  `sys/vanelink.h` (kart tarafı), `vane-gozcu/` (Android, Java, `tr.daxen.gozcu`), CI `vane-gozcu.yml` → `gozcu-vN`.
- Kartta denenmedi: promiscuous dinlemenin CSI ile birlikte çalışması, oda öğretme isabeti,
  telefon uygulamasının adım sayımı (eşik 11 m/s², adım 70 cm). Belgeler: docs/gozcu.md.

## Masa modu, yön bulma, Bluetooth, düğümler (dev/vane-harita, fw-v146)
- Kullanıcı (Dec 13) "masamda otururken arkamdan birinin gelip gelmediğini ekrandan net görmek" istedi,
  "hepsini eklesin", hoparlör yok: bip yerine ışık. "Bazen wifi CSI'a geçiyor" → kaynak gidip geliyordu.
- CSI: `SrcPick` (sentrycalc.h) gecikmeli seçim; Radar dinlemesi bitince `nbCsiReapply`; CSI < 12/sn ise
  ARP ek trafiği; tanı satırı. Masa modu `nbDesk` (olay yazmaz).
- Yön bul: `core/huntcalc.h` (FoxHunt, testli), `sys/hunt.h`. Düğüm: `core/nodecalc.h`, `sys/nodes.h`,
  `src/node/node_main.cpp` (env `dugum`, CI `dugum-esp32.bin`). Servis sayısı K_MAX'a dayalı: radar
  servisi `agSvcAll` (radar + düğüm + yön bul) olarak tek kayıt.
- Gözcü: `Ble.java` (BLE tarama, yaklaşma), `HuntView`, mesafe halkası, yön çizgileri, düğüm yeri (prefs `dugum_<MAC>`).
- Kartta denenmedi: vücut gölgesiyle yön isabeti, BLE yaklaşma eşikleri (4 dB, -70), düğüm yazılımı
  gerçek ESP32'de, masa modunun yerleştirmeye duyarlılığı. Belgeler: nobetci.md, radar.md, gozcu.md, dugum.md.


## Nöbetçi ikinci tur ve Kalman BLE (dev/vane-harita, fw-v153)
- Kullanıcı (Dec 13) "biraz daha araştır, daha da iyileşebilir". ESPectre ALGORITHMS.md (Hampel 7,
  turb_autocorr, 100 pps) ve BLE süzgeç karşılaştırması (arXiv 2001.02396) temel alındı.
- `CsiTrack`: dtMs'e göre α, alt taşıyıcı gürültüsü `var[]` (hold'da donar, ilk 100 paket hızlı), 1/std
  ağırlık (`weigh` yalnız sınama için). `Hampel7`, `Coherence` (lag-1). `MotionDet.coh`: puan ≥ 0,65 ve
  uyum ≥ 0,45 üç pencere → hareket. sys: rx_ctrl.timestamp ile dt, `nbBurst` (yanıt ≥ %90 → 2 ping/tik).
- Masa modu sarı ön uyarı (puan ≥ 0,6, çıkış 0,45). Ölçüm CSV'sine uyum ve CSI hızı.
- Gözcü: `RssiKf.java` (Q 0,5, R 16, hız ≥ 1,5 dB/sn 1,5 sn, taban + 4 dB, > -75). APP_VER 3.
- Kartta denenmedi: 50/sn ping'in modemlerde tutması, uyum eşiği gerçek odada, ağırlıklamanın etkisi.

## El Laboratuvarı hareketleri (dev/daxen)
- Kullanıcı (Dec 18) "Evet ekle": kendi sitesi el-laboratuvari.vercel.app'in kamera el/yüz hareketleriyle
  kart menüde gezinsin, onay/geri yapsın, Gölge Kılıcı'nda kes_ yönleri ve kalkan çalışsın.
- Biçim sitenin kaynağından (Vercel): `users/{uid}/device/gesture` = `{g, x?, y?, dir?, at, rev, src:'el-lab'}`.
- Kod: `sys/net.h` takeGesture → `os/home.h` gestPush (rev/eskilik/kuyruk 4) → svcData
  `applyRemoteGestures` → `shellRemoteGesture` (sahte kaydırma/dokunma) ve `kilic.h` `klGesture`.
- Eşleme ve kurallar: docs/firebase.md "device/gesture". Testler: tests.cpp `testGesture`.
- Kartta / kamerayla denenmedi. Sinan "Yayınla" (kart onayıyla) → main 645cfc0, fw-v180.

## El Laboratuvarı QR eşleştirmesi (main 7fecb87, fw-v182)
- Kullanıcı (Dec 18) telefonsuz, Google 2FA yüzünden Firebase bilgilerini alamıyor; "kartta El Lab'a bağla
  QR'ı" istedi, "Yayınlasın direkt". Kurallar konsolsuz değişemediği için kartın kimlik belgesi kullanıldı.
- Kod: `core/elab.h` (kod, eşleşme, yönlendirme adresi), `sys/web.h` `/el`, `sys/net.h` `elabShareToken`/
  `elabPublish` (device/elab), `apps/settings.h` SP_ELAB. Test: tests.cpp `testElab` (en sonda: esp_random).
- QR 134 bayta sığmalı (ui/qr.h sürüm ≤ 6): bu yüzden belge QR'da değil, kartın yerel yönlendirmesinde.
- Site tarafı yapılmadı (başka oturum): biçim docs/firebase.md "El Laboratuvarı'nı QR ile bağlama".
- Kartta ve tabletle denenmedi.

## Satoshi: Bitcoin solo kazısı (dev/daxen)
- Kullanıcı (Dec 20, fikirler kanalı) CYD'de öğrenme amaçlı solo kazı istedi (NerdMiner tarzı, piyango mantığı;
  kazanç beklemiyor), adını kendisi seçti: "Satoshi". Ödül adresi kodda olmasın, kendisi girsin.
- Araçlar içinde (+25 KB; Araçlar 1 849 773 / 1 966 080 bayt, %94,1; CI yeşil). Kod: `core/satcalc.h`, `sys/satoshi.h`, `apps/satoshi.h`,
  `sys/web.h` `/satoshi`, simge `I_BITCOIN`, AID_SATOSHI (AID_LOOK'tan önce; müzik tablosunda APP_SESSION).
- Testler: tests.cpp `testSatoshi` (ilk blok, blok 125552, merkle, adresler Python başvurusuyla).
- Kartta ve gerçek havuzda denenmedi: hız, ısı, public-pool.io'nun suggest_difficulty'yi kabulü. Belge: docs/satoshi.md.
- Sinan "Yayınla" (Dec 20, bu oturumda) → main 2d6a931, fw-v184.

## Müzik oturumu baştan (main a134193, fw-v191, 23.12.2026)
- Sinan "Yayınla" (Dec 23, kart onayıyla) → main a134193, fw-v191 (kahraman fw-v189'da çıkmıştı).
- Kullanıcı (Dec 22): "Müzik modu çalışmıyor, güncelleme indirilemedi diyor… güncelleme sorununu çöz ve orayı
  tamamen baştan tasarla, beni gerçek anlamda şaşırt… müzik modunu kendine ait bir alana çevir."
- **İndirme (53dca4f):** eski yolun zayıf yerleri: yalnız açılışta, ~23 sn'lik Wi-Fi penceresi, tek deneme,
  baştan başlama, belirsiz hata. Kartta hangisine takıldığı DOĞRULANMADI (ekrandaki tam yazı bilinmiyor).
  Yeni motor `core/fetchplan.h` + `sys/fetch.h` + `apps/prep.h`; telefondan yükleme `/yazilim`.
  Düzeltme Araçlar'ın içinde: kart önce yeni Araçlar'ı almalı.
- **Alan:** ana ekran = Sahne (`os/home.h` homeEnter → APP_PLAYER). `music/stage.h` motor (DMA, 2 şerit, maske
  RTC'de), `scenes.h` dokuz sahne, `stageui.h` dokunma ve denetimler, `shelf.h` Raf, `mixui.h`/`mixer.h`/`dsp.h`
  Masa, `scope.h` tayf/vuruş/tempo, `songinfo.h` dalga/kapak/.lrc, `band.h` titremesiz çizim.
- Kurallar: svRun aralarında DMA bekletilmez (her dilim sonunda dmaWait); siTick/bdPaint yalnız svRun
  çağrıları arasında svBuf kullanır; svMem Plak'ta kapak, Raf'ta küçük kapaklar. Plak freni (plSpinTo) parmak
  yokken hep 1'e döner (yoksa ses susar kalır).
- Ses önce: `stCalmTick` kesintide sahneyi yavaşlatır (33 → 250 ms).
- `music/nomesh.c`: BLE Mesh nesneleri bağlanmasın (aynı adlı boş işleyiciler).
- Tercihler korunur: geçiş animasyonu yok, dokunmada LED yok, bildirim çekmecesi kapalı, renk düzeltmesi,
  sahneler koyu tonda.
- Testler: `music_host.cpp` testInfo/testLyrics/testMixer/testStage. Ekran görüntüleri m10-m73.
- **Kartta hiç denenmedi:** kare hızı, efektlerin işlemci yükü, en az bellek, gerçek MP3 kapakları (ROM JPEG
  çözücüsü bilgisayarda sahte), .lrc.

## Ana ekranın kahramanı (kedinin yerine; main 81879dc, fw-v189, 22.12.2026)
- **ADI YOK, ad takma.** Kullanıcı (Dec 23): "Kahramanın adı poyraz değil saçma sapan isim takma". Hazır ad ve
  kıyafet adları kaldırıldı ("Direkt yayınlasın" → main 9a97383, fw-v193). Adı isterse kendisi kimlik kartından verir.
  fw-v189/v191'in kaydettiği "Poyraz" açılışta silinir.
- Kullanıcı (Dec 22): kedi yerine tek karakter, seçenek yok, her şeye kendi karar verir; engel parkuru, top
  (hızlı çarparsa düşer, yavaşsa yakalayıp bize atar), her yerde gezinme ama yazı ve kutulara değmeme, 5 dk
  dokunulmazsa Uygulamalar, yılbaşı ve kar, 21:55 iglo / 22:00 uyku / 09:10 erime, **yalnız oyunlara girer**,
  satrançta "yeni oyun"da topuyla taşları devirir. "Aklına gelen bütün diğer fikirleri de ekle", "oyunları çok
  detaylı testlere tabi tutsun", "hallet yayınlasın direkt" (yayın onayı bu sözle, yalnız karakter için).
- Özgün çizim ve ad; başka oyunun karakteri, adı ya da görseli kullanılmadı (kullanılmayacak).
- Kod: `os/hero/` (art, scene, move, brain, life, card, games, loop), `ui/occ.h` doluluk haritası,
  `apps/games/chess_bowl.h`. Belge: docs/kahraman.md.
- Kurallar: ekrana yazı/simge/kutu çizen işlev `occMark` çağırır, silen `fillBg` kullanır (düğme kayıtlarını da
  unutur: `btnForget`). Kahraman kendi rastgele üretecini kullanır (`hRnd`), oyunların sırası değişmez.
  Oyunda dokunuş almaz; tepki `heroCheer(HC_*)`, köşe `heroStage`, yer yoksa `heroStageOff`.
- NVS alanı hâlâ "kedi" (XP, yaş, sevilme oradan geçti); ad anahtarı "kad".
- Testler: `hero_host.cpp`, `hero_games.h` (run.sh test içinde). Satranç dahil bütün oyunlar kahramanlı ve
  kahramansız ikiz oynatılır. Müzik'in "Kedi DJ" sahnesi kahramanlı "DJ" oldu. Boyut: +53 KB flaş, +2,8 KB durağan bellek, 2,4 KB harita.
- Yok: PFE 13'te (ayrı yazılım), Gölge Kılıcı'nda oyun akarken, satranç analizinde.
- **Kartta denenmedi:** kare hızı, dokunma hissi, top fırlatma eşikleri (hızlı/yavaş).

## Etüt güncellemesi (main 28bfdff, fw-v203, muzik-kopru-v5, 23.12.2026): müzik kısmı GERİ ALINDI
- Kullanıcı kartta denedi: Telefondan müzik olmadı, SD'den dinlerken "tıkandı" diyor. Dec 25 (kart onayıyla): müzik oturumu
  fw-v193 haline (b7133af), Telefondan müzik kalksın; **ana ekran nesneleri, kahraman ve futbol açılış düzeltmesi kalsın**.
  Etüt modu ve Müzik Köprüsü iptal: devam etme.
- Silinenler: `src/akis/`, `muzik-kopru/`, ana ekran sekmesi ve dans, listeler, pomodoro müziği, Haftam, yeni odak
  sesleri, söz isteme. Kaynakları git geçmişinde (28bfdff). muzik-kopru-v5 yayını GitHub'da duruyor.
- Kalan: `os/hero/set.h`, `setlife.h` (mevsimin nesnesi), futbol_main.cpp'de `verifyRollbackLater`.
- Eski kayıt: NVS `oturum` son/gec = 3 → Araçlar açılır; `muzik`/`nz` 5'ten büyükse sınırda durur (testleri var).
  SD'de `/daxen/sys/oturum-akis-*.bin` (~1,6 MB), listeler ve sayaçlar silinmeden durur, okunmaz.
- **"Bağlantı tıkandı" nedeni ve düzeltmesi:** docs/bellek.md → Müzik oturumu, `src/music/btpaket.*`. Kısaca: Bluetooth
  her ses paketine 4 KB ayırıyordu, ~1 KB yazıyordu; bellek bitince ses istemiyordu. fw-v193'te de vardı.
  İki yalancı tıkanma da kapatıldı (akış açılınca süre baştan; saat farkı işaretli).
- btpaket.c derlenmiş kitaplığa göre (ESP-IDF 4.4.7, espressif32@6.9.0): platform sürümünü değiştirme, `#error` verir.
- **Kartta denenmedi.** Bakılacak: Müzik → Kulaklık ekranı "ses paketi N bayt" (~850-1200 beklenir; 4112 yazıyorsa düzeltme
  devrede değil), "Bluetooth'a en az N KB", tıkanma sayısı; günlükte "ses akışı tıkandı (…)".
- Kart onayıyla (Dec 25) main a998935 → **fw-v208**.

## fw-v208 sonrası liste (dev/daxen, 25.12.2026; main'e GİTMEDİ, ayrıca sorulacak)
- Kullanıcının listesi (kart onayıyla, Dec 25). "Bunları main'e göndermeden önce ayrıca sor."
- Müzik, yapılanlar: ön belleksiz çalma kapandı ("Bellek dar"), ses kalitesi (Yüksek/Dengeli/Sağlam), bağlantı göstergesi,
  konum kaydı 2 dakikada bir ve yalnız değiştiyse.
- Atlananlar ve nedeni: (2) istek başına çerçeve sınırı: kitaplık 128 örnek istiyor, istek başına zaten en çok 1 MP3
  çerçevesi çözülüyor. (3) btStart'tan önce BLE belleğini bırakmak: fw-v93 böyle açılmıştı, kartta "Bağlanıyor"da kaldı;
  kazancı ~5 KB. (6)(7) ana ekran sekmesi ve haftalık günlük müzik oturumunda yok.
- Kahraman, yalnız Araçlar'da (`os/hero/sense.h`, `gift.h`, `core/wifiseen.h`): parmağı kovalama, tırmanma, oda ışığı,
  pomodoro ödülü (NVS "kedi"/"pomo"), yeni Wi-Fi ağı (`sys/net.h` wifiWatch: 20 sn'de bir tek kanal).
- **Kartta denenmedi.** Bakılacak: kalite değişince sesin geri gelmesi; ışık sensörü (bazı CYD'lerde çalışmaz); kanal
  dinlemenin canlı akışı aksatıp aksatmadığı.
- cea0f81: CI yeşil (çalışma 212), bütün testler geçti; kahraman testleri rastgele başlangıçlarla da koşuldu (`TOHUM=N`).
  Araçlar flaşı 1.936.165 / 1.966.080 (+7,5 KB, ~29 KB boş): Araçlar'a yeni özellik eklerken yer dar. Durağan bellek 73.496.

## Elle yazı klavyesi (dev/daxen, 25.12.2026; main'e GİTMEDİ, ayrıca sorulacak)
- Kullanıcı: "Klavyeye elle çizelim tablette telefonda klavye yazısı olsun". Kart = Bluetooth (BLE) klavye. Ayrıntı docs/klavye.md.
- Dördüncü yazılım: `src/klavye/`, `DX_KLAVYE`, `SS_KLAVYE = 4` (3 kaldırılan oturumun değeri, kullanma), dosya
  `oturum-klavye-<model>.bin`, işaret `DXKL:`. Araçlar'da `apps/klavye.h` (Uygulamalar → Klavye). `sys/session.h`'de
  oturum türleri `ssIdx`/`ssIsOther` ile; yeni oturum eklerken bu ikisi, `SS_NAME`, `ssTakeOnce`, `ftUpEnd`, web sayfası.
- NimBLE-Arduino 1.4.3 sabit: 2.x sürümleri Arduino 3.x ister. Müzik'in Bluedroid eşleşmelerine dokunmaz.
- Ağ: `tools/harf/` (hazırla, eğit) → `tools/hw_export.py`. NIST kamu malı; **MathWriting (CC BY-NC-SA) yalnız ölçümde,
  ağırlıklara ve depoya girmez.** Ağ değişirse kişisel örnekler sıfırlanır.
- Ölçüm (bilgisayarda, ağın görmediği yazılar): kelime içinde harf %88, ilk üçte %97, tek başına harf %80, rakam %91;
  düzeltmelerle ~500 harften sonra benzetimde ~%96. Yazı tipleri yazılımın içinde (`kv_fonts.h`, make_assets.py üretir), SD şart değil.
- Test: `test/host/klavye_host.cpp` (run.sh içinde). **Kartta denenmedi:** eşleşme, yeniden bağlanma, iPad, parmakla doğruluk.

## Daxen (dev/daxen, 28.12.2026)
- Kart onayıyla (Dec 28): 14a27b8 → **fw-v216** yayınlandı. Aynı kartla ana ekrandaki kahramanın yerine **Daxen ve atölyesi**
  yapıldı; "bitince, testler ve CI yeşilse, yeniden sormadan main'e gönderip yayınla" dedi. Bu onay yalnız Daxen içindi,
  sonraki işler için "yayınla" yine ayrı istenir. Bugünkü hal docs/daxen.md, tasarım ve gerekçe docs/daxen/plan.md.
- Kurallar: müzik moduna dokunulmaz; ayarların düzeni kalır; YKS yalnız müzik oturumunda, kayıtları silinmez; akıcı olmayacak
  animasyona girilmez; **yapay zekâ anahtarını yalnız kullanıcı kartta girer** (koda, nota, teste, günlüğe, buluta, yedeğe yazma,
  sohbette isteme). Depo herkese açık: kişilik metninde ad yerine `{AD}`.
- `DX_DAXEN` = Araçlar. `DX_ESKI` yalnız bilgisayar testinde: müzikteki kahraman ve YKS kodunu Araçlar ekranlarında koşturur.
  Paylaşılan dosyalara eklenen her şey `#ifdef DX_DAXEN` altında; müzik yazılımının önişlenmiş kodu 14a27b8 ile aynı
  (yalnız varlık paketinin boyu ve özeti değişir).
- Kartın C++'ı gnu++11, testler C++17: genel lambda yazma. `core/` ArduinoJson kullanmaz, küçük okuyucu `core/jsmini.h`.
- Bulut: `device/plan` (kart → telefon), `device/ajanda` (telefon → kart), `kart/sohbet|olcum|sina|cokme` (docs/firebase.md).
- Telefon: takvim eklentisi `app/native/java/…`, `app/native/kur.mjs` Capacitor eşitlemesinden sonra kopyalar ve izinleri ekler.
- Yayın notu artık `firmware/YAYIN-NOTU.md`: **her yayından önce yeniden yaz**, iş akışı genel kurulum metnini altına ekler.
- İlk Daxen sürümü 2367242 → **fw-v224** yayınlandı (telefon uygulaması v14); kartın verdiği izin onunla bitti.
- **İkinci sürüm dbb1616 → fw-v227** (29.12.2026, kart onayıyla; izin onunla bitti, sonraki yayın yine ayrı istenir): Daxen'in terminal erişimi ve telefonsuz plan. Kullanıcının sözü: "terminale
  doğrudan erişimi olsun", "telefonum olmasa da planlamamı her şeyimi onunla yapabileyim". Model gizli `KOMUT|` satırı yazar
  (`core/zeka.h` zkAyikla), `os/soz.h` zkElTick `termExec` ile çalıştırır, çıktı `zkMaske`'den geçip modele döner (en çok 3
  komut, 3 tur). Gündelik komutlar `apps/komut.h`, tablo `apps/terminal.h`. İzin isteyenler `CB_SOR`/`CB_AG` ile işaretli. İstem
  metni `core/kisilik.h` DX_ELLER; yeni komut eklersen oraya da yaz (test denetler). PIN ve onay pencerelerini Daxen geçemez.
- **Araçlar'ın yuvası:** asıl ölçü `firmware-*.bin` dosyasının boyudur (CI "Dosyaları hazırla" adımının listesi); "Flash" satırı ~6,6 KB az söyler.
  fw-v227'de 4.816 bayt boştu; ba3c615 ile (çalışma 229) 1.892.960 / 1.966.080, **73.120 bayt boş**. Nasıl: tek sıralama
  işlevi (`core/sirala.h`; Araçlar'da `std::sort` yazma, `sirala` kullan), kütüphanenin büyük parçaları yerine küçükleri
  (`core/miniprint.h` + `sys/libtrim.h`, platformio.ini `[daxen]` `--wrap`: `_vfprintf_r`, `_vfiprintf_r`, `_svfiprintf_r`, `mbedtls_strerror`,
  `esp_err_to_name`, `strerror`, `strptime`). `tools/size_report.py --nesne` kütüphaneleri nesne nesne listeler.
  Yedekte, yapılmadı: yığın koruması (−47 KB, güvenlikten verir: önce sor), libstdc++ istisna metinleri (~11 KB).
- fw-v227'de müzik ikilisi 4 bayt büyüdü: `core/auth.h`, `core/cmd.h`'yi içerdiği için işlevlerin sırası değişti; bilgisayar derlemesinde
  1309 işlevin gövdesi 2367242 ile aynı.
- **Claude ile yazışma** (dev/daxen, 29.12.2026, kart onayıyla; "main'e gönderme ve yayınlama yok"): not `device/claude` {n, y} →
  sohbet ve bildirim → `kart/claude` = n; karşı yön sohbetteki "Claude'a:" satırı (docs/firebase.md). Kod: `core/zeka.h` clGeldi, `os/soz.h`
  clTick, `sys/zeka.h` zkBulutPump, `sys/net.h` liveApply. Nota verilen cevapta gizli satırlar atılır (`clDe`). Tariften fazlası: akış
  kapalıyken 15 dakikada bir sorulur; anahtar artık açılışta okunuyor (önceden sohbet ya da ayar açılana kadar Daxen
  olaylara ses çıkarmıyordu). Takvimden Firebase'e taşıyan betik kullanıcının hesabında, depoda değil; **veritabanı adresi, uid ve
  takvim kimliği depoya yazılmaz**.
- **Bağlantı ve veri kaybı düzeltmeleri** (dev/daxen, 29.12.2026, kart onayıyla; "main'e gönderme ve yayınlama yok, yayın ayrıca istenecek"):
  soruların ~%35'i cevapsızdı. `core/zeka.h` zkSonraki neyin ardından ne deneneceğini söyler, `sys/zeka.h` zkNetPump uygular; `NET_BELLEK`
  (-20) bizim, -1…-11 HTTPClient'ın kodu. Neden henüz bilinmiyor: kart günlüğü görülmedi (en olası 12 sn'lik okuma sınırıydı, sonra zayıf
  Wi-Fi). Önce "soru, deneme" satırlarına ve "Google denemeleri" sayısına bak; akışlı cevap bilerek yapılmadı.
- **SD'ye kayıt** Araçlar'da `core/sdyaz.h` sdYaz ile: doğrudan `FILE_WRITE` ile kullanıcı verisinin üstüne yazma. Dolu kart hatası yazarken değil
  kapanışta çıkar (4 KB tampon), bu yüzden boy denetlenir. `SD.exists` çıkmış kartta da "yok" der: `sdBoy` ayırır. `readStringUntil`
  çıkmış kartta sonsuza dek döner: kuyruk `SdSatir` ile okunur. Çıkma/takılma `sys/sdtak.h`. Sahte kart arızaları `test/host/shim/FS.h` Ariza.
  Müzik oturumunun kuyruk ve not kodu eski yolda kaldı (`#else` dalları, sdlog.h ve notes.h): davranışı değişmesin istendi.
  Doğrudan yazmayı sürdürenler: sohbet, ajanda önbelleği, plan önbelleği, "gönderildi" listesi, Lua `yaz`.
- **Üçüncü Daxen sürümü 1997a38 → fw-v233** (30.12.2026, kart onayıyla; izin onunla bitti, sonraki yayın yine ayrı istenir): yer açma,
  Claude yazışması, bağlantı düzeltmesi, SD kayıtları. 1.902.384 / 1.966.080, 63.696 bayt boş. Onay commit'in kendisi içindi: yeni yayın
  notu (5c66210) main'e girmedi, sürüm sayfasında fw-v227'nin metni kaldı ve bu oturum türü sürüm metnini değiştiremiyor (403).
  `firmware/YAYIN-NOTU.md`'yi yayın onayı istenmeden **önce** yaz.
- Sonraya kalan: telefonsuz Google Takvim eşitlemesi (hesapta bir kez kurulum ister; gizli adres koda, nota, günlüğe yazılmaz).
- "Eski YKS verilerini kaldırabiliriz" dedi; silinmedi: karttaki üç kaydı da müzik oturumundaki YKS okuyor. Silmek istenirse
  neyin silineceği tek tek yazılıp onay alınır.
- **Flaş dar:** çalışma 221'de Araçlar 1.974.409 bayt oldu, 1.966.080'e sığmadı. Zemin ve yamalar karolara bölündü (−39 KB,
  `tools/make_assets.py` golge_header). Bilgisayar testleri boyu görmez: Araçlar'a kod ekleyince CI'daki "Flash" satırına bak.
- **Kartta denenmedi**, hiçbiri. İlk iş Ayarlar → Sistem → Kendini sına. Sınırlar: atölyenin adımı en çok 60 ms (aşarsa saniyede
  6 adım), SD'den kare 10 ms, en büyük parça 38 KB, dokunma 150 ms, Gemma'nın ilk sözü ortanca 3 sn. Gemma'nın kişilik metnine
  nasıl uyduğu da bilinmiyor; gerekiyorsa `core/kisilik.h` kısaltılır.
- Cevap beklenen: "Diğerlerini de ekle" dediği altı fikir (Lua paketi, deprem/uzay istasyonu kutucuğu, sinema, karta mesaj, mola
  hareketleri, kumanda) için soru soruldu, cevap gelmedi: başlama.
