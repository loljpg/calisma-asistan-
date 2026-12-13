# Ağ Radarı

Aynı Wi-Fi'ye bağlı cihazları gösterir: adı, üreticisi, türü, IP, MAC, sinyal gücü, tahmini uzaklık
ve (ev haritası varsa) büyük ihtimalle hangi odada olduğu. Yeni bir cihaz ağa katıldığında LED yanıp söner.

## Ne ölçülebilir, ne ölçülemez
Kartta tek anten var. Bir cihazın **sinyal gücü** (dBm) ölçülebilir; buradan kaba bir uzaklık çıkar
(1 m ≈ −42 dBm, üs 2,7). Duvar, vücut ve telefonun cepte olması sinyali düşürür, uzaklık büyük görünür.
**Yön ölçülemez**: radarda halkalar yakınlığı gösterir, noktalar türüne göre eşit aralıkla dizilir,
açının anlamı yoktur. (Eski sürümde açı MAC'ten, uzaklık ping süresinden geliyordu; ikisi de konum değildi.)
Oda tahmini, her odada telefonla "Oda öğret" yapılınca kaydedilen sinyal değerleriyle karşılaştırılarak
yapılır; iki oda yakınsa "büyük ihtimalle" ya da `?` ile gösterilir.

## Tarama
1. **ARP.** Alt ağdaki her adrese (en çok /24) altışarlı ARP isteği, iki tur; lwIP'nin ARP tablosu
   10 kayıtlık olduğundan yanıtlar hemen okunur.
2. **Ping.** Bulunan her cihaza bir ICMP yankısı (lwIP raw, tcpip görevinde zamanlanır).
   Yanıt süresi ayrıntıda görünür; konum için kullanılmaz.
3. **Adlar.** mDNS ters sorgusu (`Sinan-iPhone`), NetBIOS düğüm durumu (Windows: `DESKTOP-…`) ve
   SSDP (TV, modem, yazıcı ürün adı). Yanıtlar 3 sn toplanır.
4. **Üretici.** MAC'in ilk 3 baytı SD'deki varlık paketindeki `oui` tablosundan aranır
   (`tools/make_oui.py`, ~11 500 kayıt, 75 üretici, 46 KB; flaşta yer kaplamaz).
   Rastgele (gizli) adresli cihazlar "Telefon (gizli adres)" görünür.

Ad önceliği: senin verdiğin ad > cihazın kendi adı > SSDP ürünü > üretici + tür.

## Kalıcı liste ve dinleme
Uygulama açıkken (ya da Gözcü bağlıyken) liste silinmez:
- Kart, modeme giden veri çerçevelerini dinler (promiscuous, yalnızca kendi ağının BSSID'si) ve her
  cihazın sinyal gücünü 2 sn'de bir günceller. Uyuyan telefonlar ARP'ye yanıt vermese de ara sıra
  veri gönderdiği için listede kalır.
- 3 dk duyulmayan cihaz **uykuda** sayılır: soluk ve içi boş nokta, "uykuda · 5 dk önce".
  30 dk görülmeyen listeden düşer.
- Her 5 dk sessiz bir ARP taraması, her 15 sn en çok 8 cihaza ping.
- Son 30 sinyal ölçümünden "yaklaşıyor / uzaklaşıyor / hareket ediyor" çıkar.
Önceki sürümde liste her taramada sıfırlanıyordu; uyuyan telefonlar yanıt vermeyince sayı 9'dan 4'e düşebiliyordu.

## Ekran
Radar, Liste ve Harita sekmeleri. Radarda noktaya dokun: sağda ayrıntı; listede satıra dokun: ayrıntı
ekranı (sinyal geçmişi grafiği, Adlandır, Ping → Terminal). Harita: telefondan gelen ev planı, kart,
odalardaki cihazlar; odaya dokun → o odadaki cihazlar. Nöbetçi hareket görürse kartın çevresi kırmızı olur. Alt satırda Tara/Durdur ve "Yeni cihaz bildir".

İlk taramada izin sorulur: yalnızca kendi ağında ya da izin aldığın ağlarda tara.

## Yön bul (fw-v146)
Ayrıntı ekranında **Yön bul**. Vücut 2,4 GHz sinyali 5–15 dB gölgeler: kartı göğsüne tutup kendi
etrafında dönersen, hedef arkanda kaldığında sinyal düşer. Kart hedefe 100 ms'de bir ping atar ve
yalnız onun paketlerini dinler; 8 yön diliminin ortalamasından (birinci harmonik) yön ve güven çıkar.
- **Dönerek:** 8 adım, her 1,5 sn'de bir beyaz ışık: o an 45° dön. Sonuç ilk baktığın yöne göre.
- **Telefon:** Gözcü bağlıyken telefonu kartın üstünde tut; telefonun pusulası her dilimi gerçek yöne koyar.
- **Sıcak-soğuk:** kartla gez; ışık yaklaştıkça hızlanır (kırmızı yakın, mavi uzak), ekranda ısınıyor/soğuyor.
Yansıma çok olan evlerde yön ±45° şaşabilir; güven "zayıf" ise başka bir yerden tekrar dene.
Bluetooth cihazlarında yön yok.

## Bluetooth
Gözcü'de Bluetooth taraması açıkken telefonun duyduğu BLE cihazları (saat, kulaklık, telefon) karta
gelir ve listede "Bluetooth cihazı" olarak görünür. Sinyal telefona göredir. 2 dk duyulmayan düşer.
Hızla güçlenen cihaz "yaklaşıyor" sayılır; masa modunda "Yaklaşan: …" satırına çıkar.

## Ek düğümler
İkinci, üçüncü bir ESP32 (CYD olması gerekmez) `dugum-esp32.bin` ile düğüm olur: çevresindeki Wi-Fi ve
Bluetooth cihazlarını dinler, 2 sn'de bir karta UDP 47811 ile yollar. Kart en çok 4 düğüm tutar;
cihaz ayrıntısında "Düğümler" satırı her düğümün duyduğu sinyali gösterir. Gözcü haritasında düğümleri
yerleştirince cihazlar, kartla düğümlerin ağırlıklı ortasında (1/uzaklık²) görünür. Kurulum: [dugum.md](dugum.md).

## Yeni cihaz bildirimi
Açıksa her 10 dakikada bir arka planda yalnızca ARP taraması yapılır (uygulama kapalıyken). Bilinen
listede olmayan cihaz gelirse LED mavi yanıp söner ve bildirim çıkar. Bilinen cihazlar
`/daxen/radar/cihazlar.txt` (`MAC|ilk|son|ad`, en çok 96). İlk taramada bildirim olmaz.

## Bellek
Dinleme tablosu ~0,5 KB (48 cihaz). Harita açıkken 1,3 KB. Tarama sırasında ~9 KB (ağ aracı bütçesi, MJ_NETTOOL), en büyük blok 2 KB; bitince geri verilir.
~20 KB flaş.

Kod: `firmware/src/core/radarcalc.h` (paket çözümü, testli), `sys/radar.h`, `apps/radar.h`.
