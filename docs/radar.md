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

## Yeni cihaz bildirimi
Açıksa her 10 dakikada bir arka planda yalnızca ARP taraması yapılır (uygulama kapalıyken). Bilinen
listede olmayan cihaz gelirse LED mavi yanıp söner ve bildirim çıkar. Bilinen cihazlar
`/daxen/radar/cihazlar.txt` (`MAC|ilk|son|ad`, en çok 96). İlk taramada bildirim olmaz.

## Bellek
Dinleme tablosu ~0,5 KB (48 cihaz). Harita açıkken 1,3 KB. Tarama sırasında ~9 KB (ağ aracı bütçesi, MJ_NETTOOL), en büyük blok 2 KB; bitince geri verilir.
~20 KB flaş.

Kod: `firmware/src/core/radarcalc.h` (paket çözümü, testli), `sys/radar.h`, `apps/radar.h`.
