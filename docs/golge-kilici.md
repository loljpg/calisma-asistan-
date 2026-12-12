# Gölge Kılıcı

Telefonu kılıç gibi savurarak oynanan, birinci şahıs, karanlık fantastik hayatta kalma oyunu.
CYD oyunu çizer ve yönetir; telefon (ayrı **Gölge Kılıcı** uygulaması, `golge-kilici/`) kılıçtır.

## Nasıl oynanır
1. CYD'de **Oyunlar → Gölge Kılıcı**. Telefonda Gölge Kılıcı uygulamasını aç. İkisi aynı Wi-Fi'de olmalı;
   telefon CYD'yi yayınla bulur (bulamazsa CYD menüsündeki IP ile bağlanılır).
2. İlk seferde **Kalibre** (12 adım): hazır duruş (telefon kılıç gibi, ucu ekrana), kalkan duruşu (dik), sonra
   sağa, sola, yukarı, aşağı, dört çapraz birer savurma, en sonda ucuyla saat yönünde ve tersine birer daire.
   Her savurmadan sonra **"Ortaya getir ve bekle"**: kol hazır duruşa (~24° içine) gelip 0,3 sn durmadan sıradaki
   yön istenmez; böylece kolu geri getirmek bir sonraki yön sanılmaz. DAXEN senin tutuşunu öğrenir; kayıtlıdır.
   Her oyunun başında yalnız kısa bir "hazırlan" var.
3. Düşmanların üstündeki okun yönünde savur. Ok altın rengindeyse menzildedir: düşman yerdeki altın kesik
   çizgiyi geçer, altın bir çizgiyle çevrelenir ve biraz aydınlanır (telefon hafifçe tıklar).
   - Gulyabani: tek kesme; yaklaşınca kollarını kaldırır, dibe gelince pençe atar, kesilince yığılır. 4. dalgadan ikişer (9'dan üçe dek) gelebilir. Goblin (3. dalgadan): zikzak, oku menzile
     girerken değişir.
   - Kalkanlı ork (6'dan): önce **aşağı** kes (kalkan düşer), sonra yeni okun yönünde.
   - Yarasa sürüsü (8'den): her biri **yukarı** kesilir ya da bir **daire** (girdap) menzildekilerin hepsini biçer.
   - Çapraz oklar 7. dalgadan, azar azar (%8'den %35'e).
   - Şövalye (her 5 dalgada): önce kısa bir giriş sinematiği (3,4 sn): sinema şeritleri, adını ve kaçıncı
     gelişi olduğunu yazar, koridorun sonundan ağır adımlarla yürür; her adımda ekran sarsılır, telefon güçlü
     titrer. Sonra okları sırayla kes. İlk gelişte 2 can, 3 ok, kılıç kalkışı 1,15 sn; ikinciden
     çaprazlar, üçüncüden bir daire de ister. Kılıcını kaldırınca (KALKAN!) telefonu dik tutup bekle.
4. 3 kalp. Düşman sana ulaşırsa ya da şövalyenin saldırısını engelleyemezsen bir kalp gider.
   Iskalamadan kestikçe çarpan x2 (4), x3 (10), x5 (18). Iska ya da hasar sıfırlar.
5. Dalga aralarında "Güçlendirme geldi": telefonda üç sandık; dokunduğun sandık açılır (sarsılır, kapak kalkar,
   içinden güçlendirmenin rengiyle ışık ve kıvılcım, sandık sesi ve titreşim).
6. **Hareket testi**: savurduğun yönü (8 yön ve daireler) ve şablonlara benzerliği canlı gösterir.
7. **Ekranla**: telefonsuz; kaydır = kes (7. dalgaya dek 4 yön, sonra 8), basılı tut = kalkan, kartlar CYD'de.

## Tempo
İlk dalgalar sakin ve yavaş başlar, zorluk dalga dalga artar:
- Hız çarpanı 0,72'den başlar, dalga başına +0,03 (en çok 1,45). Düşman sayısı 3 + 2w/3 + w/5 (en çok 22),
  gelişler arası 2 sn'den dalga başına 60 ms kısalır (en az 0,7 sn).
- Yeni düşman ilk gelirken **alan sakinleşir**: goblin, ork ve yarasa sürüsü önce alanın boşalmasını (ve 1 sn
  durulmasını) bekler, o bitene dek başkası gelmez. Goblinde 8. dalgaya dek hep, sonra azalarak (15'te hiç); orkta
  8→13, yarasada 10→15. Zorluk bir dalgada sıçramaz.
- Bot ölçümü (`test/kilic/game_bot.cpp`, 40 oyun): tepki 800 ms/%20 hata → ortalama dalga 5,7 (2,5 dk);
  600/%15 → 9,4 (5 dk); 450/%10 → 11,8; 350/%7 → 14,2; 250/%5 → 18,3 (8,7 dk). Eski ayarda 600/%15 bot 6. dalgada
  kalıyordu.

## Kartlar
| Kart | Artı | Eksi | Kılıçta |
| --- | --- | --- | --- |
| Alevli kılıç | Bir kesme yan yana iki düşmanı vurur | Kalkan 1,6 sn yerine 0,9 sn tutar | Titreyen alev, turuncu çelik |
| Can iksiri | Bir kalp geri gelir (yalnız eksik kalpte çıkar) | O dalga çarpan yok | Yeşil kıvılcımlar |
| Zaman büyüsü | O dalga düşmanlar %60 hızda | O dalga skor yarı | Soluk mavi ışıltı |
| Ruh kalkanı | Sıradaki hasarı kendiliğinden engeller | Sonraki dalgaya bir düşman fazla | Camgöbeği ışıltı |
| Kan bağı | Iska komboyu bir kademe düşürür, sıfırlamaz | Çarpan en çok x3 | Kızıl kenarlar |

Kartların etkisi sıradaki dalga boyunca sürer (ruh kalkanı kullanılana dek).

## Görseller ve lisans
- Gulyabani: Retro FPS Enemy Kit (ücretsiz örnek) gulyabani sayfası; yürüme 4, hamle, pençe 2, acı, ölüm 5 kare.
- Kılıç: BigWander "NightBound" silah rafı, üç uzun kılıç (CYD menüsünde sağ üstteki kutuya dokununca sıradaki;
  seçim kalıcı). Kol (kolluk, zırhlı ön kol, eldiven) aynı paletle bu oyun için çizildi.
- Paketlerin lisansı oyunda kullanıma izin verir, paketin ya da parçalarının paylaşılmasına izin vermez. Depo
  herkese açık olduğundan özgün dosyalar depoya girmez (`firmware/tools/kilic_assets/`, gitignore); yalnız
  dönüştürülmüş veriler `kl_art.h` içindedir. Yeniden üretmek için dosyalar o klasöre konup
  `python3 firmware/tools/kilic_art.py` çalıştırılır.
- Müzik ve sandık sesi de depoya girmez: telefonda **Müzik** düğmesiyle oyuncu kendi dosyasını seçer.

## Derinlik ve sinematik
- Yerde, kesme mesafesinde altın kesik çizgi (önünde hafif ışık bandı). Düşmanların altında gölge; yürürken
  hafif zıplama ve iki yana yalpalama; menzildeyken altın çerçeve ve daha aydınlık.
- Ekran sarsıntısı: şövalyenin adımları, darbesi (engellenince hafif, yara alınca güçlü), düşüşü.
- Telefon: şövalye gelirken uzun güçlenen titreşim, her adımda güçlü vuruş, darbe ve düşüşte ayrı desenler.

## Ekrandaki kol ve kılıç (`kl_arm.h`)
- Hareket tanıma telefonun duruşunu izler (jiroskop dördeyi; ivmeölçerle eğim düzeltmesi, sakinken yatay sapma
  yavaşça ortalanır). Kılıcın yönü buradan gelir; kılıç ve el ona yaylı ve sönümlü yetişir (biraz salınır),
  kol omuzdan ele iki kemikle bağlanır. Her şey 3B'de hesaplanıp izdüşürülür: kılıç her yöne 360° döner.
- Vuruşta kılıç kesme yönünde biraz daha gider ve el geri teper; engelde kılıç geri itilir; hasarda kol sarsılır.
- Hızlı savurmada son ~110 ms'nin yarı saydam izi kalır (rengi güçlendirmeye göre).
- Kaybedilen her kalp ön kolda bir yara; iksirle geri gelen kalplerin yerinde açık renkli iz kalır.
- Ekranla oynarken kılıç kaydırma yönüne yapay olarak savrulur.
- Görünüş: her parça piksel görselidir ve kendi kemiğine eğilip uzatılarak basılır (kolluk üst kola, zırhlı kol
  ön kola; kılıç görselinin satırı kılıcın ekseni boyunca, uçta incelir; yumruk kılıcın ekrandaki doğrultusuna
  döner). Güçlendirmeler kılıcın çeliğini boyar (kabza ve siper kendi rengini korur).
- Eksen: telefon jiroskobu sağ elli; hazır duruş çerçevesi r = yukarı − aşağı (u'ya dik), f = u × r. Eski
  (0xC6) kalibrasyon kaydı açılışta dönüştürülür (sağ ve sol ters görünüyordu); yeniden kalibre gerekmez.
- Kirli alan: kol her karede yalnız değiştiyse ve 8 satırlık bant başına (şimdiki ∪ önceki) x aralığında yeniden
  çizilir; ince çapraz kılıç büyük bir kutuya dönmez. Bilgisayar ölçümü: dalga 1'de ortalama ~3900 piksel/kare
  (kolsuz ~2200).
- Bellek: kol ~1,9 KB ayrı küçük blok (çizici tablolarının büyük bloğu ~21,9 KB'ta kaldı).

## Hareket tanıma (CYD'de, `kl_motion.h`)
- Açısal hız ~185°/sn'yi geçince savurma başlar; dönüş ~30°'ye varınca **hemen** karar verilir
  (savurmanın bitmesi beklenmez). Dönüş hızı hazır duruş çerçevesine çevrilir (kol ortadan uzaktayken de yönler
  doğru kalır); yön, kalibrasyondaki 8 savurmanın dönüş vektörlerine benzerlikle bulunur. Benzerlikler olayla
  oyuna gider: istenen yön, tanınan yönün komşusuysa (ana yön ↔ çapraz) ve kesme ona da yeterince benziyorsa
  (cos ≥ 0,72) ve tanınan yönü isteyen başka düşman yoksa kesme sayılır.
- Daire: kılıcın ucunun hız yönü ~1,6 tur dönerse (1,7 sn içinde) girdap; yönü kalibrasyondaki saat yönü
  dairesinden. Dairenin ilk çeyreği bir düz kesme sanılıp ıska olduysa daire bitince o ıska geri alınır.
- Kolu geri getirmek: önceki kesmeye ters ve yavaşsa ya hiç sayılmaz ya da "geri dönüş" işaretlenir; oyun
  onu bir şeye değmezse ıska saymaz, şövalyenin kombosunu da ilerletmez.
- Kalkan: telefon kalkan duruşuna ~27° yakın ve sakinse 140 ms sonra kalkar.
- Bilgisayar ölçümü (yapay telefon, rastgele tutuş ve el titremesi): 8 yönde ~17° sapmada %97 tam doğru, kalanı
  komşu çapraz (oyunda hoşgörü kurtarır), yanlış yön 0; daireler 180/180; kılıç izleme ortalama hatası ~6°
  (`test/kilic/motion_sim.cpp`). Gerçek telefon ve kolla ölçülmedi.

## Bağlantı (UDP, port 47800, sürüm 2)
Biçim `firmware/src/apps/games/kilic/kl_proto.h` içinde; telefon tarafı `Proto.java` aynı sayıları kullanır.
- Telefon → CYD: `H` merhaba (bağlanana dek yayın, sonra saniyede bir), `S` sensör (her pakette son 3 örnek,
  örnek: sıra, zaman, jiroskop ×1000 rad/sn, ivme ×1000 g), `C` kart seçimi, `Q` çıkış.
- CYD → telefon: `W` hoş geldin (sürüm, rekor), `T` durum (saniyede 10 kez ve her olayda: evre, kalp, skor,
  çarpan, dalga, kalibrasyon adımı, bayraklar (kalibrasyonda "ortaya getir" dahil), kart teklifi, son 4 olay).
- Sürüm uyuşmazlığı: CYD eski uygulamayı görünce menüde "Telefon uygulaması eski" der. Yeni uygulama bağlanana dek
  arada bir eski sürüm numarasıyla da merhaba der; eski CYD yanıt verirse "CYD'nin yazılımı eski" yazar.
- Telefon 400 ms'den eski olayın sesini çalmaz. Savurma sesi telefonun kendi algısıyla anında çalar.
- CYD yalnız oyun ekranı açıkken dinler. Oyun açıkken bulut eşitlemesi durur (`HOLD_GAME`).
- Telefon 1,2 sn susarsa oyun durur ("Telefon bağlantısı koptu"); dönünce Devam.

## Çizim (`kl_draw.h`)
Tam ekran ara belleği yok. Koridor her pikselde hesaplanır (tuğla, döşeme, kiriş; ışık 4×4 bloklu haritadan
ara değerlenir, Bayer titreşimiyle 32 tona iner). Görseller flaşta, 4 bitlik dizinli (`tools/kilic_art.py`, 36 görsel,
~41 KB); çapraz oklar aynı görselin 45° döndürülmüşü, daire okları çizilir. Her karede yalnız değişen
dikdörtgenler (en çok 64) 8 satırlık bantlarla yeniden çizilir; değişen alan sahnenin %55'ini geçerse sahne
baştan çizilir. Kartta kare hızı ölçülmedi; deneme sonuçlarına göre ayarlanacak.

## Telefon uygulaması (`golge-kilici/`)
Doğrudan Android (Java, ek kitaplık yok). Sesler `golge-kilici/tools/sesler.py` ile üretilir (30 WAV).
- **Müzik** düğmesi (oyun sürerken kapalı): fon müziği, şövalye müziği, sandık sesi için telefondan dosya seçilir
  (kalıcı izin; dosya kopyalanmaz). Fon menüde ve dalgalarda, şövalye müziği giriş sinematiğinden şövalye
  dalgasının sonuna dek; geçişler yarım saniyede çapraz. Seçilmezse yerleşik ortam sesi ve sandık sesi.
  Çalınamayan dosyada uyarı verip yerleşik sese döner. OGG, MP3, M4A, 16 bitlik WAV güvenli; büyük ya da
  32 bit kayan noktalı WAV bazı telefonlarda açılmayabilir.
İş akışı `.github/workflows/golge-kilici.yml`: dev'de APK yapıt, main'de `kilic-vN` sürümü (en son
işaretlenmez; Çalışma Asistanı'nın güncelleme denetimini etkilemez). Uygulama daha yeni `kilic-vN` varsa üstte
bir şeritle haber verir.
