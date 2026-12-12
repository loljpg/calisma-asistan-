# DAXEN Gözcü (telefon uygulaması)

Oda Nöbetçisi ve Ağ Radarı'nı telefondan canlı izler; ev haritasını çizip kartın ekranına gönderir.
Kaynak `vane-gozcu/` (Android, Java, ek kütüphane yok). Releases'te `gozcu-vN` olarak çıkar.

## Bağlantı
Telefon ve kart aynı Wi-Fi'de olmalı. Uygulama UDP 47810'a saniyede bir "merhaba" yayınlar; kart
yanıt verince ona bağlanır. Bağlıyken kart Nöbetçi'yi canlı izler ve Radar'ın kalıcı listesini tutar
(uygulama kapalı olsa bile); bağlantı 6 sn sessiz kalırsa bırakır. Protokol: `core/linkcalc.h`.

## Canlı
- Nöbetçi: durum, puan, son 10 sn grafiği (kırmızı çizgi eşik), son olaylar. Nöbeti kur/kaldır,
  Odayı yeniden tanı, Duyarlılık. Nöbet kuruluyken yeni olayda telefon titrer.
- Cihazlar: "N açık · M uykuda", her cihazın odası, sinyali, tahmini uzaklığı, hareketi. Dokun → ad ver
  (kartın bilinen cihazlar listesine yazılır). Tara: kart yeni bir ARP taraması yapar.

## Harita
Bir kare 50 cm, 40 × 28 kare (20 × 14 m), en çok 7 oda.
1. Kartın yanında dur, telefonu önünde tut, **Yürüyerek çiz**. Başladığın yön haritada yukarı sayılır.
   Adımlar ivmeölçerden (tepe > 11 m/s², adım ~70 cm), yön dönme sensöründen gelir; yürüdüğün yerin
   çevresi seçili odanın zemini olur. Odayı değiştirince **Oda** düğmesiyle sıradakini seç.
2. **Duvarları öner**: küçük boşlukları doldurur, zeminin çevresine duvar koyar.
3. Kontrol: araç seçip parmakla sürükle. **Duvar**, **Sil**, **Oda zemini**, **Kart yeri**, **Geri al**.
4. **Onayla ve karta gönder**. İlk haritada üstteki sarı şerit kontrol etmeni ister.
5. Her odada dururken **Oda öğret**: kart 8 sn boyunca telefonunun sinyalini ölçer ve o odaya yazar.
   Cihazların odası bu değerlere en yakın sinyalden tahmin edilir; iki oda 3 dB'den yakınsa `?`.

Harita telefonda `harita.bin`, kartta `/daxen/harita.bin` (SD). Kartta Radar → Harita sekmesinde görünür.

## Sınırlar
- Yön yok; uzaklık sinyal gücünden kaba bir tahmin. Oda tahmini, kartın sinyali odalar arasında
  belirgin fark ettiği evlerde işe yarar. Daha iyi konum için 2–3 ESP32 düğümü gerekir.
- Telefonlar MAC adresini rastgele değiştirebilir: aynı telefon ağdan çıkıp girince yeni cihaz görünebilir.
- Yürüyerek çizim kaba bir taslak verir; düzeltme adımı bu yüzden var.
