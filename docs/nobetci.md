# Oda Nöbetçisi

Kamera ya da ek sensör olmadan, yalnızca Wi-Fi ve kartın ışık sensörüyle (LDR) "sen yokken odaya
biri girdi mi?" sorusunu yanıtlar. Deneysel bir özelliktir: duvar, mobilya ve modemin yeri sonucu etkiler.

## Nasıl çalışır
- **Wi-Fi CSI.** Kart, modeme saniyede ~25 kez küçük bir ping atar. Gelen her yanıtta ESP32'nin
  verdiği kanal bilgisinden (CSI, 51 alt taşıyıcının genliği) bir "sapma" değeri çıkar: paketin kanal
  resmi, son ~0,4 sn'nin yumuşatılmış resminden ne kadar farklı. Kazanç değişimi sayılmaz (genlikler
  ortalamaya bölünür). Odada biri hareket edince yansımalar değişir, resim kayar ve sapma artar.
  (fw-v142'ye kadar ardışık iki paketin farkı kullanılıyordu; o, yavaş ya da uzak hareketi paket
  gürültüsünden pek ayıramıyordu.)
- **İkinci tur (fw-v153), ESPectre ve CSI çalışmalarına göre:**
  - *Hampel süzgeci:* her paketin sapması son 7 paketin ortancasıyla karşılaştırılır; ortancadan
    3 × MAD'den uzaksa ortancayla değiştirilir. Tek paketlik bozulma (başka cihazın yayını, girişim)
    pencereyi şişirmez, birkaç paket süren gerçek hareket geçer.
  - *Alt taşıyıcı ağırlığı:* her alt taşıyıcının sakin odadaki kendi gürültüsü öğrenilir (hareket
    sürerken öğrenilmez); sapma 1/std ile ağırlıklanır. Sönüm noktasına düşüp hep titreyen alt
    taşıyıcılar ölçüyü boğmaz, sakin olanlardaki küçük değişim öne çıkar.
  - *Resim süresi paket hızından bağımsız* (~0,4 sn): ping hızı değişse de ölçü aynı kalır.
  - *Zamansal tutarlılık:* son 32 paketin sapma dizisinin 1 gecikmeli öz ilintisi. Gürültü ≈0, hareket
    0,4–0,9. Puan 0,65–1 arasında kalıp tutarlılık ≥ 0,45 ise 3 pencerede (0,75 sn) hareket sayılır:
    eşiğe varmayan ama sürekli yavaş yaklaşma yakalanır. Tanı satırında "uyum".
  - *Daha çok paket:* ping yanıtları %90'ın üstündeyse tik başına 2 ping (~50/sn); %70'in altına
    inerse 25/sn'ye döner. Pencere ortalamasında gürültü ~1,4 kat azalır.
- **Paket türü.** Modemden 802.11n paketleri (ping yanıtları) ve eski tür paketler (yayınlar) gelir;
  kanal resimleri farklıdır. İkisi ayrı izlenir, pencerede en çok gelen tür kullanılır.
- **Radar ile birlikte.** Radar dinlerken (promiscuous) modemin başka cihazlara giden paketlerinin CSI'ı
  da gelir ve ölçüyü bozar. Bu sırada CSI sayılmaz; nöbetçi izlerken Radar 12 sn'de yalnızca 2 sn dinler.
- **Öğrenme.** Nöbet kurulunca 15 sn sayılır (odadan çık), sonra 15 sn boyunca sakin oda ölçülür:
  taban (ortanca) ve oynama (MAD × 1,4826).
- **Karar.** Her 250 ms'lik pencere: son üç değerin ortancası (tek paketlik sıçrama alarm saymaz),
  yumuşatılır; puan = (değer − taban) / (k · oynama). Hassasiyet k: Yüksek 2,5, Orta 5, Düşük 8.
  2 pencere puan ≥ 1 → hareket başlar; 6 pencere puan < 0,6 → biter. Sakinken taban yavaşça uyar:
  aşağı hızlı, yukarı çok yavaş (taban hareketi "öğrenip" ikinci hareketi kaçırmasın). Oynama da
  aşağı daha çabuk iner: öğrenirken odada biri varsa duyarlılık dakikalarca düşük kalmaz.
- **Yeni hareket.** Hareket sürerken puan en az 4 pencere (1 sn) 1'in altına inip yeniden çıkarsa
  bu ayrı bir olay sayılır: dur–yürü–dur–yürü iki hareket olarak yazılır.
- **Yedek.** CSI gelmezse sinyal gücü (RSSI) kullanılır; daha kaba, ölçek ayrı öğrenilir.
- **Kaynak seçimi (fw-v146).** Kaynak artık her boş pencerede gidip gelmez: son 8 pencerenin en az 6'sında
  CSI varsa CSI seçilir (iki değişim arası en az 10 sn); CSI 20 sn hiç gelmezse RSSI'ye düşülür.
  Başta 6 sn CSI gelmezse RSSI ile başlanır. Değişince oda yeniden öğrenilir.
- **Neden düşüyordu.** CSI yalnızca modemden karta gelen paketlerde çıkar. Radar dinledikten sonra CSI
  ayarı kapanıyordu (artık her dinleme bitince yeniden kurulur); bazı modemler ping'e yavaş yanıt verir.
  CSI saniyede 12'nin altına inerse kart modeme ek ARP sorusu da yollar (yanıtı yine CSI taşır).
- **Tanı satırı.** Ekranın altında kaynak ve hız: "Wi-Fi CSI · 48/sn · uyum 0,12" ya da
  "RSSI (yedek) · CSI 3/sn · ping 0/sn". Ping yanıtı 0 ise modem ping'e yanıt vermiyordur.
- **Işık.** LDR yavaş ortalamasından en az %12 sapma 1 sn sürerse "ışık yandı/karardı" olayı.
  Kartın kendi LED'i yandığında ve ekran parlaklığı değiştiğinde 1,5 sn kör sayılır.

## Ekran
Durum (Kapalı, Kuruluyor, Öğreniyor, Sakin, Hareket var), son 60 sn grafiği (kesikli çizgi eşik,
kırmızı eşik üstü, soluk çizgi ışık), nöbetin zaman şeridi, son iki olay, düğmeler:
Nöbeti kur/kaldır, Odayı tanı (yeniden öğren), menü (Hassasiyet, Olayları temizle, Nasıl çalışır?).
Kurulu değilken uygulama açıksa canlı izler ama olay yazmaz. İzlerken "Orta · puan 0.4/1" satırı
anlık puanı gösterir (1 ve üstü hareket).

Telefondaki **DAXEN Gözcü** uygulaması da canlı izler (durum, puan grafiği, olaylar, kur/kaldır,
titreşimli uyarı): bkz. [gozcu.md](gozcu.md).

Dönüşte uygulama açılınca "Sen yokken…" özeti çıkar.

## Masa modu (arkamı kolla)
Menünün ilk satırı. Masada otururken arkandan biri geliyor mu, ekrandan bir bakışta görmek için:
tüm ekran yeşil (TEMİZ), sarı (Bir şey kıpırdıyor: puan 0,6'yı geçti, henüz kesin değil) ya da kırmızı
(HAREKET), puan çubuğu, "Yaklaşan: …" satırı (Bluetooth ya da
Wi-Fi'de güçlenen cihaz), kaynak satırı. Hareket olunca kartın ışığı kırmızı yanıp söner (hoparlör yok).
Açınca kendi küçük hareketlerini (klavye, sandalye) birkaç saniye temel olarak öğrenir; olay yazmaz,
nöbet kurmaz. Gözcü'den de açılıp kapanır, telefon titrer.

En iyi yer: modemle kart arasındaki çizgi sandalyenin arkasından geçsin (kart masanın arka köşesinde,
modem karşı duvarda 3–8 m uzakta), kart yerden 1–1,5 m yüksekte. Arkadaki geçiş bu çizgiyi keser; yan
odadaki hareket daha az etkiler. Kaynak "RSSI (yedek)" ise yalnız iri hareketleri görür.

Bu ayarlar ESPectre (ESP32 CSI hareket algılama) deneylerine dayanır: modem 3–8 m, kart 1–1,5 m yükseklik.

## LED
- Nöbet kuruluyken ya da masa modu ekrandayken hareket: hızlı kırmızı yanıp sönme.
- Görülmemiş olay varken (uygulama kapalı): yavaş, sönük kırmızı.

## Kayıt ve ayar
- Olaylar `/daxen/nobetci/olaylar.txt` (`ut|tür|süre|değer`, en çok 24).
- NVS `nobetci`: kurulu mu, kurulma anı, hassasiyet, görülmemiş sayısı. Açılışta kuruluysa beklemeden
  yeniden öğrenir.

## Ölçüm kaydı
Menü → Ölçüm kaydı açıkken her saniye `/daxen/nobetci/olcum.csv`'ye bir satır yazılır
(`ms,kaynak,deger,puan,hareket,uyum,csi_sn`, en çok 1 saat). Kaçan hareketleri incelemek için.

## Bellek
~4 KB RAM (240'lık iki geçmiş dizisi, öğrenme tamponu, olaylar), ~10 KB flaş. Ayrı görev yok:
CSI geri çağrısı Wi-Fi görevinde bir sayaç toplar, hesap kabuk servisinde (40 ms) yapılır.

## En iyi sonuç için
Kartı modemle odanın arasında bir yere koy. Odayı tanıtırken içeride kimse hareket etmesin.
Yanlış alarm çoksa hassasiyeti Düşük yap ya da "Odayı tanı".

Kod: `firmware/src/core/sentrycalc.h` (hesap, testli), `sys/sentry.h`, `apps/sentry.h`.
