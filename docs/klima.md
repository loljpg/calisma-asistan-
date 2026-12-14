# DAXEN VANE · Klima (kızılötesi kumanda)

Kart, sınıftaki klimanın kumandası olur: aç/kapa, sıcaklık (16–30 °C), kip (Oto, Soğuk, Sıcak, Nem,
Fan), fan (Oto, 1, 2, 3), salınım, turbo, sessiz. Her değişiklik 0,4 sn sonra klimaya gider; klima
kumandası gibi her seferinde bütün durum gönderilir, son durum ve marka kartta kalır.

**Durum: `dev/klima` dalında hazır, yayınlanmadı. Kartta LED'le henüz denenmedi.**

## Gereken parçalar

- Kızılötesi LED (eski TV kumandasından sökülebilir; 940 nm, iki bacaklı, şeffaf ya da mavimsi).
- İsteğe bağlı: 3 bacaklı IR alıcı (VS1838B, TSOP38238 benzeri). Yalnızca "Kumandadan öğren" için.
- İsteğe bağlı ama önerilir: 47–220 Ω direnç (LED'le seri). Yoksa da çalışır, aşağıya bak.
- Dişi-dişi jumper kablo (CN1 ve P3 soketleri 1,25 mm; kartla gelen kablolar uyar).

## Bağlantı

| Parça | Bacak | Kartta | Soket |
| --- | --- | --- | --- |
| IR LED | uzun bacak (+, anot) | IO27 | CN1 |
| IR LED | kısa bacak (−, katot; gövdede düz kenar) | GND | CN1 |
| IR alıcı | OUT | IO35 | P3 |
| IR alıcı | VCC | 3,3 V | CN1 |
| IR alıcı | GND | GND | CN1 ya da P3 |

CN1 soketi: GND, IO22, IO27, 3,3 V. P3 soketi: GND, IO35, IO22, IO21 (IO21'e bağlama: ekran ışığı).

VS1838B'de bacak sırası çoğunlukla, yuvarlak çıkıntı sana bakarken soldan **OUT, GND, VCC**'dir;
modülün üstünde yazıyorsa ona uy. Alıcıyı 5 V'a değil **3,3 V**'a bağla (IO35 5 V kaldırmaz).

Direnç takarsan LED'in bir bacağıyla soket arasına seri girer (hangi bacak olduğu fark etmez).

## Dirençsiz kullanım

ESP32'nin ucu en düşük sürme gücünde (Ayarlar → LED gücü: **Düşük**, varsayılan) akımı kendisi
~5–10 mA'e sınırlar; sinyal %50 dolulukla kısa darbeler hâlinde gider. Bu, 1–2 m'lik menzil için
yeterlidir ve pini zorlamaz. **Orta** biraz daha uzağa ulaşır. **Yüksek** yalnızca dirençle
seçilebilir (uygulama sorar); dirençsiz Yüksek LED'i ve pini yıpratır.

## İlk deneme

1. Klima uygulamasını aç, ⚙ → **LED'i dene**. Telefonun kamerasıyla LED'e bak: mor yanıp sönmeli.
   Görünmüyorsa LED ters takılıdır (bacakları değiştir) ya da kablo IO27'de değildir.
2. **Marka**: biliyorsan listeden seç. Bilmiyorsan **Markayı bilmiyorum: ara**: kartı klimaya tut,
   **Otomatik**'e bas; her 5 sn'de bir sonraki markanın diliyle "aç, 24° soğuk" gider. Klima bip
   edince ya da açılınca **Çalıştı, bunu kullan**. Klima zaten açıksa "Kapat" denemesini seç.
3. Hiçbiri tutmazsa ve IR alıcın varsa: ⋯ → **Kumandadan öğren**, klimanın kendi kumandasını karta tut,
   bir tuşa bas. Marka tanınırsa doğrudan kullanılır. Tanınmazsa **Tuş olarak kaydet** ile o tuş
   olduğu gibi SD karta yazılır (`/daxen/klima/<ad>.ir`); ⋯ → **Kayıtlı tuşlar**'dan gönderilir.
   Her durum için (aç 22°, kapat…) ayrı tuş kaydetmek gerekir.

## Markalar

Vestel, Mitsubishi Electric, Daikin · Airfel, Beko · Midea · Toshiba (Coolix), Samsung, LG, Gree,
Midea · Trotec · Comfee, Toshiba · Carrier, Fujitsu, Panasonic, Hitachi, Haier, AUX · Electra · AEG,
TCL · Daewoo, Sharp, Bosch, Whirlpool, Kelvinator · Gree (eski), Daikin (ARC4xx), LG (eski kumanda),
Haier (eski kumanda). Kütüphane: IRremoteESP8266 2.8.6, yalnızca bu protokoller derlenir
(`platformio.ini`, `-D_IR_ENABLE_DEFAULT_=false`). Aynı marka farklı modellerde farklı protokol
kullanabilir: arama bu yüzden var.

## Pilli saatle (DS3231) birlikte olmaz

DS3231 de IO27'yi (I2C SCL) kullanır. Pilli saat takılıysa uygulama LED'e hiç dokunmaz ve
"Pilli saat takılı: IO27 onunla ortak" der. İkisinden birini seç.

## Teknik

- Gönderme: `sys/ir.h` `irSend` → `IRac::sendAc(istenen, önceki)`; 38 kHz yazılımla üretilir
  (bir sinyal 0,1–0,4 sn). Önceki durum, güç ve salınımı geçiş sinyaliyle gönderen markalar içindir.
- Sürme gücü: `gpio_set_drive_capability` (Düşük CAP_0, Orta CAP_1, Yüksek CAP_3), her gönderişte.
- Öğrenme: `IRrecv` yalnızca öğren ekranı açıkken (1024 kenarlık ara bellek, zamanlayıcı 2; çekirdeğin
  zamanlayıcısı 3). 12 kenardan kısa ya da taşan yakalamalar gürültü sayılır. Ham dosya biçimi:
  `khz 38` satırı ve mikrosaniye sürelerin listesi (`core/klimacalc.h` `klmRawText`/`klmRawParse`).
- Uygulama `apps/klima.h`, hesaplar `core/klimacalc.h`, bilgisayar testleri `testKlima`.
