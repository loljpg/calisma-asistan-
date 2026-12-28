# DAXEN VANE · bellek bütçesi

ESP32'nin 320 KB'lık belleğinin bir kısmını ESP-IDF ve Wi-Fi yığını alır; kalanı
yazılımla paylaşılır. Bu belge kalanın nasıl bölündüğünü ve ağır işlerin hangi kuralla başladığını
anlatır. Kartta gerçek değerler Terminal'de `memory` ve `tasks`, Görevler uygulamasında ve
Ayarlar → Sistem'de görünür.

## Taban

Boş bellek hiçbir işle **18 KB**'ın altına inmez. Bu pay Wi-Fi'nin anlık
ayırmalarına, ekrana ve günlüğe kalır. Açılıştan beri en düşük değer `memory` komutunda tabanla
karşılaştırılır; her 1 KB düşüşte günlüğe yazılır (`/daxen/sys/gunluk.txt`, etiket `bellek`).

## Sürekli tutulanlar

| Ne | Boy | Not |
| --- | --- | --- |
| Durağan değişkenler (.data + .bss) | ~63 KB | ESP-IDF, Wi-Fi ve yazılım birlikte (Bluetooth yok; yerel derlemede 64,6 KB, önce 74,1 KB) |
| Çekirdek görevi (arayüz, servisler) | 8 KB yığın | Arduino döngü görevi |
| Ağ görevi | 12 KB yığın | Şifreli bağlantı el sıkışması burada (açılıştaki güncelleme denetimi dahil; ölçülen 6,4 KB) |
| Ara bellek (büyük rakamlar, Daxen ya da kahraman) | 6,9 KB | 4 bit, 16 renkli palet; 16 bit olsaydı 27,5 KB |
| Ekranın doluluk haritası (kahraman; yalnız müzik oturumunda) | 2,4 KB | Hangi 2 × 2 pikselde yazı ya da kutu var (`ui/occ.h`); kahraman oralara çizmez |
| Atölye (`os/atolye.h`) | 2 KB kare + birkaç yüz bayt | Karakterin karesi SD'den tek okumayla gelir; zemin ve yamalar flaşta |
| Konuşma ve planlar (`core/zeka.h`, `ajanda.h`) | en çok ~6 KB metin + ~2 KB | Son 24 mesaj, mesajların toplamı 6.000 baytla sınırlı |
| Ölçümler (`core/doktor.h`) | ~0,5 KB | Son 12 satır; ötekiler bulutta |
| Yazı tiplerinin karakter dizinleri | yaklaşık 4 KB | İlk kullanımda |
| Glif önbelleği | 16 KB + 4 KB dizin (müzik oturumunda 8 + 2 KB) | Harf görüntüleri SD'den bir kez okunur, sonra buradan; dolunca en eskilerin üstüne yazılır (`ui/font.h`) |
| Günlük halkası | 2 KB | Son satırlar, SD yokken de |
| SD kart (FAT) | ~27 KB | 5 açık dosya yuvası × 4,1 KB (FAT'ın dosya başına 4 KB sektör tamponu) + birim; SD bağlanırken ayrılır, dosya açmak ayrıca bellek istemez (ESP-IDF 4.4 başlıklarından ve derlenmiş kitaplıktan hesaplandı) |

Yazı tipleri, logo ve Lua dosyaları yazılıma gömülü değildir; SD karttaki varlık paketinden
(`/daxen/sys/varlik.bin`) okunur. Paket yoksa ya da eskiyse kart onu çalıştığı sürümün GitHub
sayfasından indirir. SD kart yoksa ekran yerleşik yazıyla çalışır (Türkçe harfler ç → c gibi
yazılır), Wi-Fi ayarlanabilir.

## Ağır işler

Kendi yığını ya da büyük tamponu olan işler başlamadan önce bellek bekçisine sorar
(`src/os/membudget.h`, karar `src/core/memcalc.h`):

| İş | Gereksinim | En büyük blok | Ne zaman |
| --- | --- | --- | --- |
| Lua uygulaması | 14 KB yığın + en az 16 KB Lua belleği | 14 KB | Uygulama açılırken |
| Web sunucusu (Aktarım) | 10 KB yığın + 4 KB tampon + 4 KB sunucu | 10 KB | Aktarım açılırken |
| Ağ aracı (ping, dns, tcp, traceroute, test) | 6 KB yığın | 6 KB | Komut verilince, iş bitince kapanır |
| Ağ Radarı taraması | ~9 KB (cihaz listesi en çok 48, ARP ve UDP tamponları); ağ aracıyla aynı bütçe | 2 KB | Tarama sürerken; uygulama kapanınca listeler bırakılır |
| Radar dinleme ve Harita | Dinleme tablosu ~0,5 KB (durağan); harita 1,3 KB (Harita sekmesi açıkken ya da Gözcü bağlıyken yüklenir) | 1,3 KB | Radar açıkken ya da Gözcü bağlıyken; kapanınca bırakılır |
| Gözcü bağlantısı | UDP soketi + 1,5 KB tampon; harita gelirken parça birleştirici 1,3 KB | 1,5 KB | Wi-Fi bağlıyken soket açık; tampon ilk pakette alınır |
| Oda Nöbetçisi | ~4 KB durağan (geçmiş, öğrenme tamponu, olaylar) | — | Hep (servis 40 ms); CSI yalnızca kurulu ya da uygulama açıkken |
| Yön bul, düğümler, Bluetooth (fw-v146) | Yön bul halkası ~0,5 KB ve 8 dilim (durağan); düğüm tablosu 4 × ~40 B; düğüm soketi 1 KB alım tamponu (yalnız Radar listesi tutulurken); cihaz kaydı +22 B (düğüm sinyalleri, en çok 48 + 16 Bluetooth) | 1 KB | Radar açıkken ya da Gözcü bağlıyken |
| Daxen'e soru | İkinci şifreli bağlantı ~38 KB + istek en çok ~7 KB | 38 KB | Soru sorulunca; en büyük parça 48 KB'ın altındaysa önce bulutun canlı akışı kapanır, sonra kendiliğinden açılır |
| Satranç motoru | Konum tablosu ve hamle yığını tek blok: boş belleğe göre 59 KB'tan 13 KB'a (müzik oturumunda en çok 16 KB); 6 KB karma tablosu (sığarsa); süreç yığını 16 KB (müzik oturumunda 10 KB) | Blok kadar | Blok satranç açıkken; süreç DAXEN düşünürken, ipucu ve analizde, İmkansız'da sen düşünürken de |
| Gölge Kılıcı | Çizici tabloları + 8 satırlık bant ~21,9 KB (en büyük parça), ekrandaki kol ve kılıç ~1,9 KB (ayrı blok; seçili kılıç ve piksel paletleri dahil), oyun ~2,3 KB, telefon bağlantısı ~1 KB (UDP soketi her karede okunur, ayrı görev yok) | 21,9 KB | Oyun ekranı açıkken (menü dahil); önce bulut akışı bırakılır, sığana dek 5 sn denenir. Kapanınca hepsi geri verilir |

## Bluetooth yok

Araçlar oturumunda Bluetooth hiç yoktur (kulaklık müzik oturumunda). Arduino, Bluetooth'u kullanan
bir kod olmadığını görüp denetleyiciye ayrılan bölgeyi açılışta yığına katar; NimBLE yığını ve gelen
veri tamponu da yok. Açılışın sonunda boş bellek ve en büyük blok günlüğe yazılır ("bellek: açılış
bitti: …").

## Wi-Fi kapalıyken

**Ayarlar → Wi-Fi → güç simgesi** ile kapatılınca kart yeniden başlar; Wi-Fi sürücüsü bir kez kurulur
(TCP/IP yığını hazır olsun diye) ve hemen durdurulur, belleği bırakılır ("wifi: Wi-Fi kapalı: … KB geri
alındı"). Ağ görevi boşta bekler: bulut, hava durumu, Piyasa (Wi-Fi'den), güncelleme denetimi ve müzik
oturumunun ilk indirmesi çalışmaz. Kayıtlı ağlar silinmez; geri açmak da yeniden başlatır.

## Müzik oturumu

Müzik oturumu ayrı bir yazılımdır ([oturumlar.md](oturumlar.md)): Wi-Fi, web sunucusu ve Lua
yoktur; klasik Bluetooth (Bluedroid, A2DP) ile MP3 çözücü vardır, uygulamalardan yalnızca dinlerken
gerekenler. Yerel derlemede (ST7789, 02.12.2026) yazılım ~1,44 MB (yuvanın %73'ü), durağan değişkenler
59 KB (MP3 girişi ve çözülmüş çerçeve dahil).

Kartta yaşananlar: fw-v89'da son şarkı kayıtlıyken çaların ~70 KB'ı Bluetooth'tan önce ayrılıyordu;
Bluetooth başlarken çöktü ("çökme: görev BTU_TASK, … neden 29": Bluedroid bellek alamayınca boş
göstericiye yazdı). fw-v93'te sıra düzeldi, ama çalar (çözücü görevi, 16 KB arabellek, kitaplığın
kendi tamponları; ~52 KB) ağırdı. Başka bir projede ölçülen (esp32.com forumu): A2DP kaynağının
başlaması ~86 KB, kulaklığın bağlanması ~12 KB daha.

Şimdi çaların ayrı görevi ve arabelleği yok: Bluetooth görevi ses istedikçe (~30 ms'de bir) MP3
çerçevesi SD'den okunup orada çözülür. Sıra:

1. Geçici işler (YKS planı, şarkı taraması) yapılır, belleği bırakılır.
2. Bluetooth en çok boş bellekle başlar (Arduino'nun ikili kipi; fw-v93'teki "yalnız klasik kip"
   denemesi geri alındı).
3. Çözücünün belleği **kulaklık bağlıyken ilk çalışta** ayrılır, bırakılmaz. Bağlanmadan ayrılmaz:
   bağlanırken Bluetooth'a yer kalsın.

| Ne | Boy | Not |
| --- | --- | --- |
| MP3 çözücü (Helix) | ~24 KB, 8 parça (en büyüğü 8,5 KB) | İlk çalışta; her şarkıda sıfırlanır (aynı boylar hemen geri alınır) |
| MP3 girişi ve çözülmüş çerçeve | 2,5 + 4,5 KB (durağan) | Bluetooth görevi kullanır; çözücü görevi ve çözülmüş ses arabelleği yok |
| MP3 ön belleği + okuyucu görev | 12, 8 ya da 4 KB + 3,5 KB yığın | Çözücüden sonra, Bluetooth'a pay kalacak boyda; sıkıştırılmış veri: 12 KB, 128 kbps'te ~750 ms. Yer yoksa çalmaz ("Bellek dar"): Bluetooth görevi SD'ye hiç dokunmaz |
| Şarkı listesi | SD'deki dizinde (`/daxen/sys/muzik-liste.bin`), bellekte şarkı başına 4 bayt; 1 KB'a kadarsa yollar bellekte | Önce yollar hep bellekteydi: 600 şarkı ~40 KB |
| Kitaplıkta atlama | Şarkı başına 1 bayt (ilk harf) + en çok 40 klasör başı × 2 bayt; 600 şarkıda ~0,7 KB | Taramada çıkarılır; sonradan SD'den tek tek okunmaz |
| Glif önbelleği | 8 KB + 2 KB dizin | İlk çalışta bırakılır (Bluetooth'a pay); yerine RTC belleğinde 3,5 KB'lık küçük önbellek geçer |
| Sahne (`music/stage.h`) | ~11 KB durağan: iki şerit (2 × 320 × 4 piksel, DMA ile gönderilir) 5 KB, sahnenin çalışma alanı 2,5 KB, palet ve ara değer tabloları | Tam ekran arabelleği (150 KB) yok: görüntü satır satır hesaplanır |
| Sahnenin yazı maskesi | 3,5 KB, RTC belleğinde | Genel bellekten yemez |
| Yankı | 3,5 KB tek blok, yalnız açıkken | Yer yoksa açılmaz, söyler; kapatınca bırakılır |
| Bluetooth (Bluedroid, A2DP) | yığından | Önce başlar; kayıtlıysa kulaklığa bağlanır, değilse yakındakiler aranır |

**Bluetooth'un payı ve "Bağlantı tıkandı":** ESP-IDF 4.4'ün A2DP kaynağı (`btc_a2dp_source.c`) ~30 ms'de bir ses
paketi hazırlar ve kulaklık yavaş aldıkça 27 pakete kadar sıraya koyar. Kitaplık her pakete 4.112 bayt ayırıyordu,
pakete ise ~1 KB yazıyor. Bir tikte iki paket gerekir: 100 ms'lik kısa bir radyo aksaması ~25 KB yiyordu, müzik
oturumunda ise çözücüden sonra o kadar boş bellek kalmıyor. Blok ayrılamayınca kitaplık ses istemeden döner; ekranda
"Bağlantı tıkandı" böyle çıkıyordu. Bellek dibe vurunca yığının "paket gitti" olayı da ayrılamaz; o olay düşerse
akış, askıya alınıp yeniden başlatılana kadar hiç açılmaz (derlenmiş kitaplığın makine kodundan okundu).

Şimdi (`music/btpaket.h`, `btpaket.c`):

- Blok, o pakete yazılabilecek en büyük boyda ayrılır: 32 + en çok (15 çerçeve; MTU + 1 çerçeve) + 16 bayt. 44,1 kHz
  birleşik stereoda çerçeve 119 bayt; MTU 672 olan kulaklıkta 848, 1005 olanda 1.184 bayt. Aynı bellek 3,5-4,8 kat paket tutar.
  Boy, kulaklıkla anlaşılan ayarlardan hesaplanır; beklenmedik bir değer görülürse eski boy kullanılır.
- Ses paketi boş belleği 3 KB'ın altına indirmez (`BP_FLOOR`): yer yoksa o tik atlanır, sıra boşalınca sürer.
- Çözücü ancak kendisinden sonra 6 KB kalacaksa ayrılır (`PL_PLAY_MIN`; önce 2 KB'tı, tek paket bile sığmıyordu).
- Bağlayıcıda `--wrap=malloc` ve `--wrap=SBC_Encoder_Init` (platformio.ini `[muzik]`). Ses paketi dışındaki istekler
  değişmeden geçer. Kitaplık sürümü değişirse derleme durur (`#error`): yerler yeniden doğrulanmalı.

Bunların yanında ilk çalışta glif önbelleği ve büyük rakamların ara belleği her zaman bırakılır (bırakınca da çözücü
sığmayacaksa dokunulmaz), ön bellek Bluetooth'a pay kalacak boyda seçilir (12 KB: 20 KB kalırsa; 8 KB: 14 KB kalırsa;
4 KB: 6 KB kalırsa; paketler küçüldüğü için pay da küçüldü) ve çözücü her şarkıda yerinde sıfırlanır (bırakılıp yeniden ayrılmaz: parçaları ses paketlerinin arasına
dağılmasın; `music/hxreset.c`). SD'de aynı anda açık dosya sınırı müzik oturumunda 3 (Araçlar'da 5; şarkı dizini her
okumada açılıp kapanır): ~8 KB daha. Kulaklık ekranı son dakikada Bluetooth'a kalan en az belleği ve ses paketinin
boyunu gösterir.

**fw-v193 ile fw-v203 karşılaştırması** (CI, müzik yazılımı, ST7789): durağan değişkenler 76.644 ve 77.548 bayt, yani
fw-v203 yalnızca ~0,9 KB fazla (çalışırken ayrılanlar kartta ölçülmedi). Tıkanmanın nedeni ikisinde de aynıydı.
2 Aralık'taki 59 KB'a göre ise ikisi de ~17 KB fazla: yeni müzik alanı payı azalttı, tıkanma o yüzden sıklaşmış olabilir.

**Bluetooth Mesh çıkarıldı (`music/nomesh.c`):** Arduino'nun derlenmiş Bluetooth kitaplığı, hiç
kullanılmasa da Mesh'in ağ tamponlarını yazılıma katıyordu (görev dağıtıcısı işleyicilerine tablodan
bağlı). Aynı adlı boş işleyiciler tanımlanınca o nesneler bağlanmaz: ~6 KB durağan bellek geri gelir.

Çalar **~38 KB ayrılabilir bellek (çözücü 24, en küçük ön bellek 4, okuyucu görev 3,5, ses paketleri 6 KB) ve 18 KB taban** ister. `ESP.getFreeHeap()` komut belleğini (IRAM,
yalnız 32 bit erişim; müzik yazılımında ~12 KB) de sayar, çalar ondan ayıramaz; çalar karar verirken
ayrılabilir belleğe bakar (`heap_caps_get_free_size(MALLOC_CAP_8BIT)`), taban her zamanki gibi
`getFreeHeap` ile denetlenir. Yetmezse önce glif önbelleği, o da yetmezse büyük rakamların ara
belleği bırakılır (bırakınca da yetmeyecekse hiçbirine dokunulmaz). Yine yetmezse çalmaz, ekranda ve
günlükte söyler ("Bellek dar: M KB var, 38 KB gerek"). Çökmez.

Günlüğe yazılanlar: "bellek: Bluetooth başladı: …", "müzik: kulaklık bağlandı: …", "müzik: ses akışı
açıldı", "bellek: çalar hazır: …" (her biri boş, ayrılabilir ve en büyük blok). Bu değerler kartta
henüz ölçülmedi.

Ağır iş sayılmayanlar (kendi yığını yok, kısa ve küçük):

| Ne | Bellek | Not |
| --- | --- | --- |
| Piyasa ekranı | ~5 KB (ayrıştırılmış kalemler) + okurken ~4 KB metin | Yalnızca ekran açıkken; kapanınca bırakılır. Son yanıt SD'de |
| Piyasa, Wi-Fi'den sorma | şifreli bağlantı ~40 KB, birkaç saniye | Bellek yetmiyorsa bulutun canlı akışı kapatılır; ağır bir iş varsa sorulmaz ([piyasa.md](piyasa.md)) |
| Kart oyunları | Klondike'ın geri alma kaydı ~2,5 KB | Oyun açıkken |

Kurallar:

1. İş ancak **gereksinim + 18 KB taban + 2 KB pay** boşsa ve en büyük boş blok işin yığınını
   (+512 bayt) alabiliyorsa başlar.
2. Aynı anda en çok **3 ağır iş** çalışır. Dördüncüsü açık işlerin adıyla reddedilir; birini
   kapatıp yeniden denersin.
3. Reddedilen iş nedeni ekranda söyler ("Bellek yetersiz: 40 KB gerekiyor, 31 KB boş",
   "Aynı anda en çok 3 ağır iş çalışır; açık: …"). Aynı ret 30 saniyede bir kez günlüğe yazılır.
4. Satranç motorunun süreci sığmazsa hamleyi arayüz görevinde kısa bir aramayla bulur (ekran o sırada
   bekler). Motorun bloğu hiç sığmazsa "bellek yetmedi" der.
5. Web sunucusu ya da ağ aracı belleğe sığmazsa bulutun canlı akışı iş boyunca duraklatılır
   (şifreli bağlantı on binlerce bayt tutar); iş bitince geri açılır.

## Kendiliğinden kapananlar

- **Web sunucusu:** yalnızca Aktarım (ya da Ayarlar → Bulut hesabı → *Tarayıcıdan gir*) açıkken
  çalışır, o ekrandan çıkınca kapanır. Üstünde başka bir ekran açık kalırsa 10 dakika istek
  gelmeyince kapanır (yükleme sürerken kapanmaz). Yığını, tamponu ve bağlantıları serbest kalır;
  bulut akışı geri gelir.
- **Uygulama listeleri:** Fotoğraflar, Dosyalar, Bilgi kartları, Çizim, Terminal ve Ağ kapanınca
  listelerini bellekten atar; açılınca yeniden okur.
- **Ağ aracı:** iş bitince süreç kapanır.
- **Satranç motoru:** hamle bulununca süreç kapanır (İmkansız'da sıra sana gelince tahmin için yeniden
  açılır, sen oynayınca kapanır); satrançtan çıkınca motorun bloğu bırakılır.
- **Gizli özellikler** ([gizli.md](gizli.md)): hiçbiri arka planda çalışmaz; çıkınca kapanır.

## Yığın boyları

Görevlerin yığın boşluğu Görevler'de ve `tasks` komutunda görünür. Bir görevin boşluğu 1,5 KB'ın
altına inerse günlüğe bir kez yazılır (`yığın azaldı: … · açık: <uygulama>`). Yığın boyları bu
kayıtlara göre ayarlanır; ölçmeden küçültülmez (taşan yığın kartı çökertir).

Ölçümler (kart):
- fw-v76: çekirdek görevinde 608 B boş kalmıştı. Sebep: açılıştaki güncelleme denetimi şifreli
  bağlantıyı çekirdek görevinin içinde açıyordu.
- fw-v78: bu işler ayrı görevde çalıştı; güncelleme denetimi 6400 B yığın kullandı, çekirdek
  görevinde 4,3 KB boş kaldı. Ağ görevinde şifreli bağlantı olmadan 13 KB / 16 KB boştu.
- fw-v80: ağ görevi açılışta erkenden kurulur ve açılıştaki şifreli işleri kendisi yapar (ayrı geçici
  görev yok, açılışta belleği parçalayan 12 KB'lık delik de yok); yığını 16 → 12 KB (4 KB açılır,
  ~5 KB pay). Açılışta `güncelleme denetimi: ağ görevinde yığının N B'ı kullanıldı` yazılır; bulut
  bağlıyken `yığın azaldı: ağ` görülürse büyütülür.
- Uyarı eşiği 1,5 KB, küçük sistem yığınlarında yığının dörtte biri (tcp/ip 2,5 KB'ın 1,4 KB'ı boş
  kalıyor, olağan).
