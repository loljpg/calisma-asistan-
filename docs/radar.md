# Ağ Radarı

Aynı Wi-Fi'ye bağlı cihazları radar ekranında gösterir: adı, üreticisi, türü, IP, MAC ve ping süresi.
Yeni bir cihaz ağa katıldığında LED yanıp söner.

## Tarama
1. **ARP.** Alt ağdaki her adrese (en çok /24) altışarlı ARP isteği, iki tur; lwIP'nin ARP tablosu
   10 kayıtlık olduğundan yanıtlar hemen okunur.
2. **Ping.** Bulunan her cihaza bir ICMP yankısı (lwIP raw, tcpip görevinde zamanlanır): radardaki
   uzaklık ping süresinden gelir (log ölçek). Açı MAC'ten gelir, her taramada aynı yerde durur.
3. **Adlar.** mDNS ters sorgusu (`Sinan-iPhone`), NetBIOS düğüm durumu (Windows: `DESKTOP-…`) ve
   SSDP (TV, modem, yazıcı ürün adı). Yanıtlar 3 sn toplanır.
4. **Üretici.** MAC'in ilk 3 baytı SD'deki varlık paketindeki `oui` tablosundan aranır
   (`tools/make_oui.py`, ~11 500 kayıt, 75 üretici, 46 KB; flaşta yer kaplamaz).
   Rastgele (gizli) adresli cihazlar "Telefon (gizli adres)" görünür.

Ad önceliği: senin verdiğin ad > cihazın kendi adı > SSDP ürünü > üretici + tür.

## Ekran
Radar ve Liste sekmeleri. Radarda noktaya dokun: sağda ayrıntı; listede satıra dokun: ayrıntı ekranı
(Adlandır, Ping → Terminal). Alt satırda Tara/Durdur ve "Yeni cihaz bildir".

İlk taramada izin sorulur: yalnızca kendi ağında ya da izin aldığın ağlarda tara.

## Yeni cihaz bildirimi
Açıksa her 10 dakikada bir arka planda yalnızca ARP taraması yapılır (uygulama kapalıyken). Bilinen
listede olmayan cihaz gelirse LED mavi yanıp söner ve bildirim çıkar. Bilinen cihazlar
`/daxen/radar/cihazlar.txt` (`MAC|ilk|son|ad`, en çok 96). İlk taramada bildirim olmaz.

## Bellek
Tarama sırasında ~9 KB (ağ aracı bütçesi, MJ_NETTOOL), en büyük blok 2 KB; bitince geri verilir.
~20 KB flaş.

Kod: `firmware/src/core/radarcalc.h` (paket çözümü, testli), `sys/radar.h`, `apps/radar.h`.
