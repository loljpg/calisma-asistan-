# Gölge Kılıcı

Telefonu kılıç gibi savurarak oynanan, birinci şahıs, karanlık fantastik hayatta kalma oyunu.
CYD oyunu çizer ve yönetir; telefon (ayrı **Gölge Kılıcı** uygulaması, `golge-kilici/`) kılıçtır.

## Nasıl oynanır
1. CYD'de **Oyunlar → Gölge Kılıcı**. Telefonda Gölge Kılıcı uygulamasını aç. İkisi aynı Wi-Fi'de olmalı;
   telefon CYD'yi yayınla bulur (bulamazsa CYD menüsündeki IP ile bağlanılır).
2. İlk seferde **Kalibre**: hazır duruş (telefon kılıç gibi, ucu ekrana), kalkan duruşu (dik), sonra her yöne
   bir savurma. DAXEN senin tutuşunu öğrenir; kayıtlıdır. Her oyunun başında yalnız kısa bir "hazırlan" var.
3. Düşmanların üstündeki okun yönünde savur. Ok altın rengindeyse menzildedir.
   - İskelet: tek kesme, kalabalık gelir. Goblin: hızlı ve zikzak, oku menzile girerken değişir.
   - Kalkanlı ork: önce **aşağı** kes (kalkan düşer), sonra yeni okun yönünde. Yarasa sürüsü: **yukarı** kes.
   - Şövalye (her 5 dalgada): okları sırayla kes. Kılıcını kaldırınca (KALKAN!) telefonu dik tutup bekle.
4. 3 kalp. Düşman sana ulaşırsa ya da şövalyenin saldırısını engelleyemezsen bir kalp gider.
   Iskalamadan kestikçe çarpan x2 (4), x3 (10), x5 (18). Iska ya da hasar sıfırlar.
5. Dalga aralarında CYD'de "Güçlendirme geldi"; üç kartın birini telefondan seç.
6. **Hareket testi**: savurduğun yönü ve şablonlara benzerliği canlı gösterir (ayar için).
7. **Ekranla**: telefonsuz; kaydır = kes, basılı tut = kalkan, kartlar CYD'de.

## Kartlar
| Kart | Artı | Eksi |
| --- | --- | --- |
| Alevli kılıç | Bir kesme yan yana iki düşmanı vurur | Kalkan 1,6 sn yerine 0,9 sn tutar |
| Can iksiri | Bir kalp geri gelir (yalnız eksik kalpte çıkar) | O dalga çarpan yok |
| Zaman büyüsü | O dalga düşmanlar %60 hızda | O dalga skor yarı |
| Ruh kalkanı | Sıradaki hasarı kendiliğinden engeller | Sonraki dalgaya bir düşman fazla |
| Kan bağı | Iska komboyu bir kademe düşürür, sıfırlamaz | Çarpan en çok x3 |

Kartların etkisi sıradaki dalga boyunca sürer (ruh kalkanı kullanılana dek).

## Hareket tanıma (CYD'de, `kl_motion.h`)
- Açısal hız ~185°/sn'yi geçince savurma başlar; dönüş ~30°'ye varınca **hemen** karar verilir
  (savurmanın bitmesi beklenmez). Yön, kalibrasyondaki dört savurmanın dönüş vektörlerine benzerlikle bulunur.
- Kolu geri getirmek: önceki kesmeye ters ve yavaşsa ya hiç sayılmaz ya da "geri dönüş" işaretlenir; oyun
  onu bir şeye değmezse ıska saymaz, şövalyenin kombosunu da ilerletmez.
- Kalkan: telefon kalkan duruşuna ~27° yakın ve sakinse 140 ms sonra kalkar.
- Bilgisayar ölçümü (yapay telefon, rastgele tutuş ve el titremesi): ~20° sapmada 1600/1600, ~34°'de %99 doğru,
  yanlış yön 0 (`test/kilic/motion_sim.cpp`). Gerçek telefon ve kolla ölçülmedi.

## Bağlantı (UDP, port 47800)
Biçim `firmware/src/apps/games/kilic/kl_proto.h` içinde; telefon tarafı `Proto.java` aynı sayıları kullanır.
- Telefon → CYD: `H` merhaba (bağlanana dek yayın, sonra saniyede bir), `S` sensör (her pakette son 3 örnek,
  örnek: sıra, zaman, jiroskop ×1000 rad/sn, ivme ×1000 g), `C` kart seçimi, `Q` çıkış.
- CYD → telefon: `W` hoş geldin (sürüm, rekor), `T` durum (saniyede 10 kez ve her olayda: evre, kalp, skor,
  çarpan, dalga, kalibrasyon adımı, bayraklar, kart teklifi, son 4 olay yaşlarıyla).
- Telefon 400 ms'den eski olayın sesini çalmaz. Savurma sesi telefonun kendi algısıyla anında çalar.
- CYD yalnız oyun ekranı açıkken dinler. Oyun açıkken bulut eşitlemesi durur (`HOLD_GAME`).
- Telefon 1,2 sn susarsa oyun durur ("Telefon bağlantısı koptu"); dönünce Devam.

## Çizim (`kl_draw.h`)
Tam ekran ara belleği yok. Koridor her pikselde hesaplanır (tuğla, döşeme, kiriş; ışık 4×4 bloklu haritadan
ara değerlenir, Bayer titreşimiyle 32 tona iner). Görseller flaşta, 4 bitlik dizinli (`tools/kilic_art.py`,
~22 KB). Her karede yalnız değişen dikdörtgenler 8 satırlık bantlarla yeniden çizilir; değişen alan sahnenin
%55'ini geçerse sahne baştan çizilir. Bilgisayar ölçümü: dalga 1'de ortalama ~2900 piksel/kare (sahnenin %4'ü).
Kartta kare hızı ölçülmedi; deneme sonuçlarına göre ayarlanacak.

## Telefon uygulaması (`golge-kilici/`)
Doğrudan Android (Java, ek kitaplık yok). Sesler `golge-kilici/tools/sesler.py` ile üretilir (27 WAV).
İş akışı `.github/workflows/golge-kilici.yml`: dev'de APK yapıt, main'de `kilic-vN` sürümü (en son
işaretlenmez; Çalışma Asistanı'nın güncelleme denetimini etkilemez). Uygulama daha yeni `kilic-vN` varsa üstte
bir şeritle haber verir.
