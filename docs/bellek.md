# DAXEN VANE · bellek bütçesi

ESP32'nin 320 KB'lık belleğinin bir kısmını ESP-IDF, Wi-Fi ve Bluetooth yığınları alır; kalanı
yazılımla paylaşılır. Bu belge kalanın nasıl bölündüğünü ve ağır işlerin hangi kuralla başladığını
anlatır. Kartta gerçek değerler Terminal'de `memory` ve `tasks`, Görevler uygulamasında ve
Ayarlar → Sistem'de görünür.

## Taban

Boş bellek hiçbir işle **18 KB**'ın altına inmez. Bu pay Wi-Fi'nin ve Bluetooth'un anlık
ayırmalarına, ekrana ve günlüğe kalır. Açılıştan beri en düşük değer `memory` komutunda tabanla
karşılaştırılır; her 1 KB düşüşte günlüğe yazılır (`/daxen/sys/gunluk.txt`, etiket `bellek`).

## Sürekli tutulanlar

| Ne | Boy | Not |
| --- | --- | --- |
| Durağan değişkenler (.data + .bss) | 67 KB | ESP-IDF, Wi-Fi, NimBLE ve yazılım birlikte |
| Çekirdek görevi (arayüz, servisler) | 8 KB yığın | Arduino döngü görevi |
| Ağ görevi | 12 KB yığın | Şifreli bağlantı el sıkışması burada (açılıştaki güncelleme denetimi dahil; ölçülen 6,4 KB) |
| Ara bellek (büyük rakamlar, kedi) | 6,9 KB | 4 bit, 16 renkli palet; 16 bit olsaydı 27,5 KB |
| Yazı tiplerinin karakter dizinleri | yaklaşık 4 KB | İlk kullanımda; harf görüntüleri SD'den okunur |
| Günlük halkası | 2 KB | Son satırlar, SD yokken de |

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
| Satranç motoru | 10 KB yığın | 10 KB | Yalnızca kart düşünürken |
| Bluetooth taraması | cihaz listesi | liste boyu | Tarama başlarken |
| Kıyas testi (Infinity) | 4 × 5 KB bant + 2 × 3 KB işçi yığını (yetmezse 4 × 2,5 KB, sonra 2 × 2,5 KB; iki işçi hep önce, tek işçi en son) + test sürerken 3,5 KB glif önbelleği | 5 KB | Görüntü hesaplanırken ve test sürerken; boştayken hepsi geri verilir. Başlarken bulut akışı bırakılır, en iyi düzen sığana dek en çok 3 sn beklenir |

## Bluetooth kapalıyken

**Ayarlar → Bluetooth → Bluetooth** kapatılınca kart yeniden başlar ve Bluetooth hiç başlamaz:
denetleyiciye açılışta ayrılan bölge (`esp_bt_controller_mem_release`) yığına katılır, NimBLE
yığını ve 16 KB'lık gelen veri tamponu da ayrılmaz. Kaç KB açıldığı Sistem günlüğüne yazılır
("bellek: Bluetooth kapalı: … KB geri alındı"). Kapalıyken telefon bağlanamaz, Bluetooth
taraması (Ağ, Terminal, Lua) "Bluetooth kapalı" der. Telefon kullanmayan için önerilir: Piyasa'nın
Wi-Fi'den şifreli bağlantısı ancak böyle rahat sığar. Geri açmak da yeniden başlatır.

## Wi-Fi kapalıyken

**Ayarlar → Wi-Fi → güç simgesi** ile kapatılınca kart yeniden başlar; Wi-Fi sürücüsü bir kez kurulur
(TCP/IP yığını hazır olsun diye) ve hemen durdurulur, belleği bırakılır ("wifi: Wi-Fi kapalı: … KB geri
alındı"). Ağ görevi boşta bekler: bulut, hava durumu, Piyasa (Wi-Fi'den), güncelleme denetimi ve müzik
oturumunun ilk indirmesi çalışmaz. Kayıtlı ağlar silinmez; geri açmak da yeniden başlatır.

## Müzik oturumu

Müzik oturumu ayrı bir yazılımdır ([oturumlar.md](oturumlar.md)): Wi-Fi, NimBLE, web sunucusu ve Lua
yoktur; klasik Bluetooth (Bluedroid, A2DP) ile MP3 çözücü vardır. Yerel derlemede (ST7789, 30.11.2026)
yazılım 1.506.181 B (yuvanın %76'sı), durağan değişkenler 55 KB.

| Ne | Boy | Not |
| --- | --- | --- |
| Ses arabelleği | 32 KB (yetmezse 16 KB) | ~186 ms; ilk çalışta ayrılır |
| MP3 çözücü | ~25 KB + 8 KB yığın | Çözücü görevi arayüzden önce gelir (öncelik 4) |
| Şarkı listesi | en çok 40 KB (600 şarkı) | Yollar tek parça bellekte |
| Bluetooth (Bluedroid, A2DP) | yığından | Açılışta başlar; kulaklık aranır ya da kayıtlıysa bağlanır |

Açılışta boş bellek ve en büyük blok günlüğe yazılır ("bellek: çalar hazır: …"). Kartta henüz
ölçülmedi.

Ağır iş sayılmayanlar (kendi yığını yok, kısa ve küçük):

| Ne | Bellek | Not |
| --- | --- | --- |
| Piyasa ekranı | ~5 KB (ayrıştırılmış kalemler) + okurken ~4 KB metin | Yalnızca ekran açıkken; kapanınca bırakılır. Son yanıt SD'de |
| Piyasa, Wi-Fi'den sorma | şifreli bağlantı ~40 KB, birkaç saniye | Telefon bağlıyken hiç açılmaz (telefon sorar). Bellek yetmiyorsa bulutun canlı akışı kapatılır; ağır bir iş varsa sorulmaz ([piyasa.md](piyasa.md)) |
| Kart oyunları | Klondike'ın geri alma kaydı ~2,5 KB | Oyun açıkken |

Kurallar:

1. İş ancak **gereksinim + 18 KB taban + 2 KB pay** boşsa ve en büyük boş blok işin yığınını
   (+512 bayt) alabiliyorsa başlar.
2. Aynı anda en çok **3 ağır iş** çalışır. Dördüncüsü açık işlerin adıyla reddedilir; birini
   kapatıp yeniden denersin.
3. Reddedilen iş nedeni ekranda söyler ("Bellek yetersiz: 40 KB gerekiyor, 31 KB boş",
   "Aynı anda en çok 3 ağır iş çalışır; açık: …"). Aynı ret 30 saniyede bir kez günlüğe yazılır.
4. Satranç motoru sığmazsa hamleyi ayrı süreç yerine arayüz görevinde düşünür (ekran o sırada bekler).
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
- **Satranç motoru:** hamle bulununca süreç kapanır.
- **Bluetooth taraması:** kullanılmayan cihaz listesi bırakılır.
- **Gizli özellikler** ([gizli.md](gizli.md)): hiçbiri arka planda çalışmaz; çıkınca kapanır.
- **Telefon Bluetooth'la bağlıyken** bulutun canlı akışı kapatılır; plan ve sayaç telefondan gelir.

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
