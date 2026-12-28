# Ana ekranın kahramanı

> Artık yalnız **müzik oturumunda** ve bilgisayar testlerinde. Araçlar'da yerini Daxen ve atölyesi aldı:
> [daxen.md](daxen.md). Aşağıda Araçlar'a özgü anlatılanlar (oyunlar, mevsimlik eşya, XP) şu an kartta görünmez.

Ana ekranda yaşayan küçük piksel karakter. Şapkası çizgili bir rüzgâr tulumu (uçları gerçek zamanlı
salınır), eşyası bir rüzgâr gülü. Eski kedinin yerini aldı; XP'si, yaşı ve sevilme sayısı ona geçti.
Karakter ve çizimleri bu projeye özgüdür: piksel haritaları kodda durur (`src/os/hero/art.h`), dışarıdan
resim kullanılmaz.

**Hazır adı yoktur** ve ad verilmedikçe hiçbir yerde ad yazmaz. İstersen kimlik kartındaki *Ad ver* ile sen
verirsin (boş bırakınca kalkar). Kart: kahramana basılı tut ya da Görünüm → Kahramanın kimlik kartı.

Ne yapacağını **kendi seçer**; ayarı ya da kipi yoktur. Kararını saat, mevsim, gerçek hava durumu, çalışan
kronometre, bildirimler, seviyesi ve dokunuşlar etkiler.

## Gün düzeni (kartın saati)

| Saat | Ne yapar |
| --- | --- |
| 09:15 – 21:55 | Gezer, engel parkuru kurup aşar, topuyla oynar, çay içer, oturur, hareketlerini dener |
| 21:55 – 22:00 | Evini yapar: kışın iglo, öteki mevsimlerde çadır |
| 22:00 – 09:10 | Evinde uyur. Dokunursan kapıdan bakar |
| 09:10 – 09:15 | İglo erir (çadır toplanır), 09:15'te uyanır |

31 Aralık 22:00 – 00:10 arası uyumaz, yılbaşını kutlar. 15 Aralık – 7 Ocak arası başında yılbaşı şapkası,
şeritte süslü ağaç vardır. Kışın (aralık – şubat) şeride kar yağar ve birikir: iz bırakır, kardan adam
yapar, kızakla kayar, kar topu yapıp ekrana atar. Yağmurda şemsiye açar, sonbaharda yaprak, ilkbaharda
çiçek uçuşur.

Kronometre çalışırken o da sessizce kitap okur. Yeni bildirimi haber verir.

## Çevresini fark eder (yalnız Araçlar oturumunda; `os/hero/sense.h`)

| Ne | Ne yapar |
| --- | --- |
| **Parmak:** ana ekranda bir yere basılı tut | Oraya koşar (şerit dışındaysa en yakın yazının, kutunun üstüne çıkar); parmağını kaydırırsan peşinden gelir. 8 sn dokunulmazsa esner, orada uyur; dokununca gözünü ovuşturup döner. En çok 20 dakika uyur |
| **Oda ışığı** (GPIO34 sensörü) | Oda kararınca esner, kandil yakıp yanına oturur; aydınlanınca kandil söner, gözünü ovuşturur. Gece evinde uyurken ışık açılırsa kapıdan bakar |
| **Biten pomodoro** | Yere küçük bir nesne getirir: domates, kitaplar, çay, saksı, mum, kâğıt gemi, yıldız kavanozu, kupa. En çok 12'si görünür, ertesi gün sıfırlanır |
| **Yeni Wi-Fi ağı** | Çevrede ilk kez görülen ağın adını söyler, ekrandaki Wi-Fi simgesine doğru bakar (kart ağın gerçek yönünü bilemez) |

- Kahramanın kendisine basılı tutmak yine kimlik kartını açar. Alt çubukta ve durum çubuğunda uzun basış değişmedi.
- Işıkta mutlak değere bakılmaz: sensörün ölçeği karttan karta değişir. Gördüğü en karanlık ile en aydınlık arasındaki
  yere bakılır, fark 30 puandan azsa hiçbir şey yapmaz (sensörü çalışmayan kartta sessiz kalır). Tepkisi ters çıkarsa
  Işık ölçer'deki "ters" ayarı.
- Yeni ağ için ana ekran açıkken 20 saniyede bir yalnız bir kanal dinlenir (~0,1 sn, bağlantı kopmaz), 13 kanal ~4,5
  dakikada biter. İlk iki tur (~9 dakika) çevre öğrenilir. Oda Nöbetçisi açıkken dinlenmez. En çok 10 dakikada bir haber verir.

## Mevsimin nesnesi

Şeridin sağında, saatte bir değişen büyük bir eşya durur (`os/hero/set.h`, `setlife.h`). Kahraman onu kendi kurar ve
kendi kullanır; sen de dokunabilir, topla oynayabilirsin.

| Nesne | Ne zaman | Dokununca, top değince |
| --- | --- | --- |
| Kardan adam | kış | Sallanır; top hızlı çarparsa yıkılır, kahraman yeniden yapar |
| Salıncak | her mevsim | İtince sallanır |
| Pota | her mevsim | Topu at: 45 sn içindeki basketler sayılır |
| Kamp ateşi | akşam | Odun atılır, harlanır |
| Yaprak yığını | sonbahar | Yapraklar savrulur |
| Çiçekler, günebakanlar | ilkbahar, yaz | Sallanır, zamanla uzar |

## Gezinme

Şeritle sınırlı değildir: ekranın boş yerlerinde dolaşır. Yazıların ve kutuların üstünden geçmez; aralarından
geçerken küçük bir esintiye dönüşüp boşlukları izler. Bunun için ekrana yazı, simge ve kutu çizen her işlev
kapladığı yeri bir haritaya işler (`src/ui/occ.h`, 2 × 2 piksellik gözler, 2,4 KB). Kahramanın çizicisi
haritada dolu olan piksele hiçbir zaman yazmaz.

Saatin, kutucuğun ve yazıların **üstüne tırmanır**: yanlarından tutunup çıkar, kenarda bacaklarını sarkıtıp oturur,
sonra kenardan sarkıp atlar. Kenarları da aynı haritadan bulur; saat yüzü ya da kutucuk değişse de çalışır.

**5 dakika dokunulmazsa** topunu alıp Uygulamalar ekranına geçer, simgelerin arasında gezer ve oynar, birkaç
dakika sonra döner. Dokununca ana ekrana dönmen yeter. Geçmediği durumlar: ekran kilidi açıksa (kart 5
dakikada kilitlenir), kronometre çalışırken, akşam 21:47'den sonra. Görünüm'de bekleme ekranı açıksa
önceliği odur.

Uygulamaların içine **girmez**; yalnızca oyunlarda vardır.

## Top

Topu tutup fırlatabilirsin. Kahramana **hızlı** çarparsa yere düşer; **yavaş** gelirse yakalayıp sana geri
atar. Art arda paslaşma sayılır (en uzunu kartında yazar).

Kahramanı parmağınla tutup kaldırabilirsin. Dokunuşa tepkisi art arda dokunuş sayısına göre değişir:
sevinir, gıdıklanır, sonunda kızar.

## Seviye, kıyafet ve hareketler

XP: YKS kronometresi (dakikada 1), Oda Nöbetçisi (saatte 5), Gölge Kılıcı (oyun sonunda), paslaşma (günde en
çok 10), dokunmak (günde ilk 5). Seviye L için toplam 25·L·(L−1) XP gerekir. Bu seviyelerde yeni bir
kıyafet ve hareket açılır:

| Seviye | Hareket |
| --- | --- |
| 1 | koşu, zıplama, kartopu |
| 2 | çift zıplama |
| 3 | kayarak geçme |
| 4 | rüzgâr gülüyle süzülme |
| 5 | havada takla |
| 6 | rüzgâr atılımı |
| 8 | top cambazlığı |
| 10 | girdap |

Kahramana basılı tut: kimlik kartı (seviye, rüzgâr gülü, ruh hali, yaş, ad verme).

## Oyunlarda

Kenarda durur, seyreder, destekler: iyi hamlede alkışlar, rekorda dans eder, kaybedince üzülür, gergin
anlarda titrer. Uzun süre dokunulmazsa uyuklar. **Dokunuş almaz, oyunun durumuna ve rastgele sırasına
dokunmaz.** Başlık çubuğundaki en geniş boşlukta durur; skor uzayıp yer kalmazsa çekilir.

| Oyun | Yeri |
| --- | --- |
| 2048, Yılan, Smaç, Mayın Tarlası, Sudoku, Blok Patlat, 21, Pişti, Klondike | Başlık çubuğu |
| Satranç | Sağ panelde, düğmelerin üstünde. Analiz ekranında yok (yer yazılara gerekli) |
| Gölge Kılıcı | Yalnızca duraklatma ve oyun sonu ekranında; oyun akarken yok ki kare hızı etkilenmesin |
| PFE 13 | Yok (ayrı yazılım, kendi çizicisi var) |

**Satrançta "Yeni oyun":** topunu atar, taşlar birbirini de devirir, ayakta kalan olursa yer sarsılır; sonra
rüzgâr gülüyle hepsini tahtadan üfler, yeni takım yerine düşer (yaklaşık 4,6 saniye). Sahne yalnızca
görüntüdür: yeni oyun daha başında kurulup kaydedilir. Ekrana dokununca atlanır. Bellek yetmezse sahne
gösterilmez, oyun hemen başlar.

## Bellek ve hız

- Sürekli: doluluk haritası 2,4 KB ve durum değişkenleri. Çizim için kabuğun ortak ara belleği kullanılır.
- Satranç sahnesi: çalışırken ~4 KB ve taş türü başına 873 bayt (en çok ~14 KB), bitince geri verilir.
- Saniyede 30 adım; yalnızca değişen bölge (kahraman, top, parçacıklar) yeniden çizilir.

## Testler (kart gerekmez)

`test/host/run.sh test` içinde (`hero_host.cpp`, `hero_games.h`):

- **İkiz oyun:** aynı oyun aynı dokunuşlarla iki süreçte oynanır, birinde kahraman yoktur. Her adımda ekranlar
  ve kayıtlar karşılaştırılır; fark yalnızca kahramanın boş yerdeki pikselleri olabilir.
- **Bayat ekran:** her adımda ekran baştan çizdirilir, görünenle aynı çıkmalıdır (iz, eskimiş yazı kalmaz).
- **Satranç sahnesi:** 24 farklı konumda bütün taşlar devrilir, her anında dokunma, geri, pencere, bildirim ve
  bellek yokluğu denenir.
- **Bellek:** oyunlar 270 kez açılıp kapanır, bellek artmamalıdır.
- **Çevre** (`hero_sense.h`): parmak, tırmanma (3 saat yüzü × 4 kutucuk), oda ışığı, pomodoro ödülü, yeni ağ.
- **Uzun çalışma:** kışın, yağmurda ve yazın dakikalarca izlenir; hiçbir karede yazıya ya da kutuya değmemeli,
  arkasında iz bırakmamalıdır.

Ayrı çalıştırma: `hero test <ad>`; `TOHUM`, `OYUN`, `UZUN` ortam değişkenleri (rastgele sıra, oyun sayısı, dakika).
