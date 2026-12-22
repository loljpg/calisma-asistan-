# Poyraz: ana ekranın kahramanı

Ana ekranda yaşayan küçük piksel karakter. Şapkası çizgili bir rüzgâr tulumu (uçları gerçek zamanlı
salınır), eşyası bir rüzgâr gülü. Adı basılı tutunca açılan kartta değiştirilebilir. Eski kedinin yerini
aldı; XP'si, yaşı ve sevilme sayısı ona geçti. Karakter, çizimleri ve adı bu projeye özgüdür: piksel
haritaları kodda durur (`src/os/hero/art.h`), dışarıdan resim kullanılmaz.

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

## Gezinme

Şeritle sınırlı değildir: ekranın boş yerlerinde dolaşır. Yazıların ve kutuların üstünden geçmez; aralarından
geçerken küçük bir esintiye dönüşüp boşlukları izler. Bunun için ekrana yazı, simge ve kutu çizen her işlev
kapladığı yeri bir haritaya işler (`src/ui/occ.h`, 2 × 2 piksellik gözler, 2,4 KB). Kahramanın çizicisi
haritada dolu olan piksele hiçbir zaman yazmaz.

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

## Seviye ve rüzgârlar

XP: YKS kronometresi (dakikada 1), Oda Nöbetçisi (saatte 5), Gölge Kılıcı (oyun sonunda), paslaşma (günde en
çok 10), dokunmak (günde ilk 5). Seviye L için toplam 25·L·(L−1) XP gerekir. Yeni rüzgârlar kıyafet ve
hareket açar:

| Seviye | Rüzgâr | Hareket |
| --- | --- | --- |
| 1 | Poyraz | koşu, zıplama, kartopu |
| 2 | Lodos | çift zıplama |
| 3 | Karayel | kayarak geçme |
| 4 | Yıldız | rüzgâr gülüyle süzülme |
| 5 | Kıble | havada takla |
| 6 | Keşişleme | rüzgâr atılımı |
| 8 | Gündoğusu | top cambazlığı |
| 10 | Günbatısı | girdap |

Basılı tut: kimlik kartı (seviye, rüzgâr gülü, ruh hali, yaş, ad değiştirme).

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
- **Uzun çalışma:** kışın, yağmurda ve yazın dakikalarca izlenir; hiçbir karede yazıya ya da kutuya değmemeli,
  arkasında iz bırakmamalıdır.

Ayrı çalıştırma: `hero test <ad>`; `TOHUM`, `OYUN`, `UZUN` ortam değişkenleri (rastgele sıra, oyun sayısı, dakika).
