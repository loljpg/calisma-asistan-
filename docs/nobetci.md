# Oda Nöbetçisi

Kamera ya da ek sensör olmadan, yalnızca Wi-Fi ve kartın ışık sensörüyle (LDR) "sen yokken odaya
biri girdi mi?" sorusunu yanıtlar. Deneysel bir özelliktir: duvar, mobilya ve modemin yeri sonucu etkiler.

## Nasıl çalışır
- **Wi-Fi CSI.** Kart, modeme saniyede ~25 kez küçük bir ping atar. Gelen her yanıtta ESP32'nin
  verdiği kanal bilgisinden (CSI, 52 alt taşıyıcının genliği) bir "titreme" değeri çıkar: iki paket arası
  genlik deseninin ne kadar değiştiği. Kazanç değişimi titreme sayılmaz (genlikler ortalamaya bölünür).
  Odada biri yürüdüğünde yansımalar değişir ve titreme artar.
- **Öğrenme.** Nöbet kurulunca 15 sn sayılır (odadan çık), sonra 15 sn boyunca sakin oda ölçülür:
  taban (ortanca) ve oynama (MAD × 1,4826).
- **Karar.** Her 250 ms'lik pencere: son üç değerin ortancası (tek paketlik sıçrama alarm saymaz),
  yumuşatılır; puan = (değer − taban) / (k · oynama). Hassasiyet k: Yüksek 3, Orta 5, Düşük 8.
  2 pencere puan ≥ 1 → hareket başlar; 8 pencere puan < 0,5 → biter. Sakinken taban yavaşça uyar.
- **Yedek.** CSI gelmezse (5 sn) sinyal gücü (RSSI) kullanılır; daha kaba, ölçek ayrı öğrenilir.
- **Işık.** LDR yavaş ortalamasından en az %12 sapma 1 sn sürerse "ışık yandı/karardı" olayı.
  Kartın kendi LED'i yandığında ve ekran parlaklığı değiştiğinde 1,5 sn kör sayılır.

## Ekran
Durum (Kapalı, Kuruluyor, Öğreniyor, Sakin, Hareket var), son 60 sn grafiği (kesikli çizgi eşik,
kırmızı eşik üstü, soluk çizgi ışık), nöbetin zaman şeridi, son iki olay, düğmeler:
Nöbeti kur/kaldır, Odayı tanı (yeniden öğren), menü (Hassasiyet, Olayları temizle, Nasıl çalışır?).
Kurulu değilken uygulama açıksa canlı izler ama olay yazmaz.

Dönüşte uygulama açılınca "Sen yokken…" özeti çıkar.

## LED
- Nöbet kuruluyken hareket: hızlı kırmızı yanıp sönme.
- Görülmemiş olay varken (uygulama kapalı): yavaş, sönük kırmızı.

## Kayıt ve ayar
- Olaylar `/daxen/nobetci/olaylar.txt` (`ut|tür|süre|değer`, en çok 24).
- NVS `nobetci`: kurulu mu, kurulma anı, hassasiyet, görülmemiş sayısı. Açılışta kuruluysa beklemeden
  yeniden öğrenir.

## Bellek
~4 KB RAM (240'lık iki geçmiş dizisi, öğrenme tamponu, olaylar), ~10 KB flaş. Ayrı görev yok:
CSI geri çağrısı Wi-Fi görevinde bir sayaç toplar, hesap kabuk servisinde (40 ms) yapılır.

## En iyi sonuç için
Kartı modemle odanın arasında bir yere koy. Odayı tanıtırken içeride kimse hareket etmesin.
Yanlış alarm çoksa hassasiyeti Düşük yap ya da "Odayı tanı".

Kod: `firmware/src/core/sentrycalc.h` (hesap, testli), `sys/sentry.h`, `apps/sentry.h`.
