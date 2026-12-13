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

## Masa modu, Bluetooth, yön bulma
- **Masa modu:** Canlı'nın en üstünde. Açınca kart arkandaki hareketi izler; TEMİZ / ARKANDA HAREKET /
  YAKLAŞAN CİHAZ. Hareket başlayınca telefon titrer. İlk açılışta yerleştirme ipuçları çıkar.
- **Bluetooth taraması:** telefonun duyduğu BLE cihazları, sinyal ve telefona göre tahmini uzaklık
  (1 m'de -45 dBm, üs 3). Her cihazın sinyali Kalman süzgecinden geçer (düzey + dB/sn hız; ölçüm
  gürültüsü ~4 dB). Sinyal 1,5 sn boyunca saniyede 1,5 dB'den hızlı güçlenir, 20 sn'lik tabanın 4 dB
  üstüne çıkar ve -75'ten güçlüyse "YAKLAŞIYOR" (gozcu-v8; eski hızlı/yavaş ortalama yerinde duran
  telefonda bile ara sıra uyarı veriyordu). Benzetimde 2 dakikalık 50 sakin denemede yanlış uyarı 0,
  yürüyerek gelen biri ~3 sn'de yakalanıyor;
  masa modu açıksa telefon titrer (20 sn'de en çok bir kez). Liste saniyede bir karta da gider.
  İzin: Android 12+ "Yakındaki cihazlar" (konum istemez), 11 ve öncesi konum izni.
- **Cihaza dokun:** Adlandır, Yön bul (telefonla dönerek), Yön bul (sıcak-soğuk), Haritada mesafe halkası.
- **Yön bul:** kadran 8 dilimi gösterir (parlak dilim güçlü), sarı ok hedef; ok telefonun önüne göre
  döner. "Yönü haritaya ekle" → haritada durduğun yere dokun. İki farklı yerden iki çizginin kesiştiği
  yer tahmini konumdur (sarı nokta). Haritanın yukarısı yürüyerek çizime başladığın yöndür.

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

6. **Mesafe halkası:** seçili cihazın karttan tahmini uzaklığı sarı halka; bant, sinyalin yarıdan iki
   katına dek şaşabileceğini gösterir. Kartın odası öğretildiyse "bu oda / yan oda / uzak" da yazar
   (öğretilen sinyalden en çok 6 dB zayıf: bu oda, 15 dB: yan oda).
7. **Düğüm yerleştir:** ek ESP32 düğümü varsa yerine dokun; cihazlar pembe elmas olarak haritaya oturur.

Harita telefonda `harita.bin`, kartta `/daxen/harita.bin` (SD). Kartta Radar → Harita sekmesinde görünür.

## Sınırlar
- Uzaklık sinyal gücünden kaba bir tahmin (duvar ve vücut onu büyütür). Yön yalnız "Yön bul" ile ve
  ±45° kadar doğru. Oda tahmini, kartın sinyali odalar arasında belirgin fark ettiği evlerde işe yarar.
  Daha iyi konum için 2–3 ESP32 düğümü gerekir.
- Bluetooth uzaklığı telefona göredir, karta göre değil. Pek çok telefon kilitliyken seyrek yayın yapar.
- Telefonlar MAC adresini rastgele değiştirebilir: aynı telefon ağdan çıkıp girince yeni cihaz görünebilir.
- Yürüyerek çizim kaba bir taslak verir; düzeltme adımı bu yüzden var.
