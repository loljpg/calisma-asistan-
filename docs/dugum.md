# DAXEN düğümü (ek ESP32)

Düğüm, DAXEN VANE'nin yanına koyduğun ikinci (ya da üçüncü) bir ESP32'dir. Ekranı olması gerekmez:
herhangi bir ESP32 geliştirme kartı (ESP32-WROOM, DevKit) olur. Çevresindeki Wi-Fi cihazlarının
sinyalini (promiscuous dinleme) ve Bluetooth (BLE) cihazlarını dinler, 2 sn'de bir aynı ağdaki
DAXEN VANE'ye yollar (UDP 47811, yerel ağa yayın). Kart en çok 4 düğüm tutar.

İşe yarar mı? Tek kart yalnız uzaklık tahmini verir. Kart + 2 düğüm, cihazı üç noktanın duyduğu
sinyale göre ağırlıklı ortaya koyar: oda düzeyinde konum için yeterli, metre düzeyinde değil.

## Harici antenle menzil (Radar'ı güçlendirmek)
CYD'nin (ESP32-2432S028) modülü ESP32-WROOM-32: anteni devre kartına basılı, anten soketi yok. Karta anten
takmak için modülün anten yolunu kesip pigtail lehimlemek gerekir; riskli ve kalıcı. Kolay yol: **harici
antenli bir ESP32'yi düğüm yapmak**. `dugum-esp32.bin` her ESP32-WROOM kartında çalışır.
- Kart: **ESP32-WROOM-32U** modüllü DevKit (ör. "ESP32-DevKitC-32U"). Adındaki **U** anten soketi
  (IPEX/u.FL) demek; "32D/32E" olanlarda soket yok.
- Anten: **2.4 GHz, 3–8 dBi**, IPEX (u.FL) → RP-SMA ara kablolu (pigtail) çubuk anten. Bazı kartlar antenle
  birlikte satılır. Kazanç arttıkça menzil artar ama yatay düzlemde yoğunlaşır: anteni dik tut.
- Aramak için: "ESP32-WROOM-32U DevKitC", "2.4GHz 5dBi IPEX u.FL RP-SMA anten".
- Antensiz 32U kartı çalıştırma: soket boşken Wi-Fi çok zayıf duyar ve verici zorlanır.
- Düğümü evin öbür ucuna ya da pencere kenarına koy; kartla birlikte iki nokta, konum tahminini de iyileştirir.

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
