# DAXEN düğümü (ek ESP32)

Düğüm, DAXEN VANE'nin yanına koyduğun ikinci (ya da üçüncü) bir ESP32'dir. Ekranı olması gerekmez:
herhangi bir ESP32 geliştirme kartı (ESP32-WROOM, DevKit) olur. Çevresindeki Wi-Fi cihazlarının
sinyalini (promiscuous dinleme) ve Bluetooth (BLE) cihazlarını dinler, 2 sn'de bir aynı ağdaki
DAXEN VANE'ye yollar (UDP 47811, yerel ağa yayın). Kart en çok 4 düğüm tutar.

İşe yarar mı? Tek kart yalnız uzaklık tahmini verir. Kart + 2 düğüm, cihazı üç noktanın duyduğu
sinyale göre ağırlıklı ortaya koyar: oda düzeyinde konum için yeterli, metre düzeyinde değil.

## Kurulum
1. Releases'te son `fw-vN` sürümünden `dugum-esp32.bin` dosyasını indir.
2. ESP32'yi bilgisayara bağla, [ESP Web Flasher](https://espressif.github.io/esptool-js/) ile
   `dugum-esp32.bin` dosyasını **0x0** adresine yaz (dosya önyükleyici ve bölümleri içerir).
3. Açılınca `DAXEN-Dugum-XXXX` adlı Wi-Fi yayını açar. Telefondan ona bağlan, tarayıcıda
   `192.168.4.1`'i aç, ev Wi-Fi adını, şifresini ve düğüme bir ad (ör. "Salon") yaz, kaydet.
4. Düğüm yeniden başlar, ev ağına bağlanır. Kurulumdayken ışık yavaşça yanıp söner; ev ağındayken 2 sn'de bir kısa yanıp sönüyorsa yolluyor.
5. Kartta Radar → cihaz ayrıntısında "Düğümler" satırı görünür. Gözcü'de Harita → "Düğüm yerleştir".

## Sıfırlama
BOOT düğmesini 3 sn basılı tut: Wi-Fi bilgileri silinir, kurulum yayını yeniden açılır.

## Yerleştirme
Düğümleri kartla aynı hizaya değil, evin farklı köşelerine koy (üçgen oluşsun). Prize takılı bir USB
şarj aleti yeter.

Kod: `firmware/src/node/node_main.cpp` (PlatformIO ortamı `dugum`), kartta `sys/nodes.h`, paket biçimi
`core/nodecalc.h`.
