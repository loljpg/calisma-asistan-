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
- **Yedek.** CSI gelmezse (5 sn) sinyal gücü (RSSI) kullanılır; daha kaba, ölçek ayrı öğrenilir.
  CSI geri gelince kaynak geri döner ve oda yeniden öğrenilir (eski taban yanlış ölçekte kalmasın).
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

## LED
- Nöbet kuruluyken hareket: hızlı kırmızı yanıp sönme.
- Görülmemiş olay varken (uygulama kapalı): yavaş, sönük kırmızı.

## Kayıt ve ayar
- Olaylar `/daxen/nobetci/olaylar.txt` (`ut|tür|süre|değer`, en çok 24).
- NVS `nobetci`: kurulu mu, kurulma anı, hassasiyet, görülmemiş sayısı. Açılışta kuruluysa beklemeden
  yeniden öğrenir.

## Ölçüm kaydı
Menü → Ölçüm kaydı açıkken her saniye `/daxen/nobetci/olcum.csv`'ye bir satır yazılır
(`ms,kaynak,değer,taban,oynama,puan,hareket`, 512 KB'ta başa sarar). Kaçan hareketleri incelemek için.

## Bellek
~4 KB RAM (240'lık iki geçmiş dizisi, öğrenme tamponu, olaylar), ~10 KB flaş. Ayrı görev yok:
CSI geri çağrısı Wi-Fi görevinde bir sayaç toplar, hesap kabuk servisinde (40 ms) yapılır.

## En iyi sonuç için
Kartı modemle odanın arasında bir yere koy. Odayı tanıtırken içeride kimse hareket etmesin.
Yanlış alarm çoksa hassasiyeti Düşük yap ya da "Odayı tanı".

Kod: `firmware/src/core/sentrycalc.h` (hesap, testli), `sys/sentry.h`, `apps/sentry.h`.
