# PFE 13 (Profesyonel Futbolun Evrimi)

Futbol maçı CYD ekranında döner; telefon kumanda olur. 5'e 5, 7'ye 7 ya da 11'e 11; bir kişi bilgisayara
karşı, iki kişi karşı karşıya ya da iki kişi aynı takımda. Süper Lig 2026-27'nin 18 takımı; forma renkleri
gerçek, takım ve oyuncu adları tanınacak kadar yakın ama küçük farklarla değiştirilmiş (logo yok). Adlar
telefondan değiştirilebilir. Lig ve kariyer kipi yok. Oyunun adı, yazı biçimi, görüntüsü ve müziği hiçbir
ticari oyundan alınmadı; motor ve çizim bu proje için yazıldı.

## Nasıl açılır

1. Araçlar → Oyunlar → **PFE 13** → "PFE 13'ü aç". Kart yeniden başlar.
2. Futbol yazılımı Müzik oturumu gibi boştaki güncelleme yuvasından açılır (Araçlar flaşa sığmıyor). İlk
   seferde bu sürümün GitHub sayfasından indirilir (`oturum-futbol-<model>.bin`, ~1 MB, Wi-Fi gerekir) ve
   SD karta saklanır; sonra internetsiz açılır. Yuva bir seferde bir oturumu tutar: Müzik'e geçince futbol
   yazılımı SD'den yeniden yazılır (~15 sn).
3. Telefona **PFE 13** kumandasını kur (`futbol-kumanda-vN.apk`, GitHub sürümleri). Telefon ve kart
   aynı Wi-Fi'de olmalı; kart kendini yayınla bulunur. Kart kayıtlı ağlara bağlanamazsa kendi Wi-Fi'sini
   açar: **DAXEN-Futbol**, şifre **daxenfutbol**; telefonu ona bağla.
4. Çıkış: menüde "Araçlar'a dön", duraklatmada "Araçlar" ya da BOOT tuşuna 2 sn bas. Kart kapatılıp
   açılırsa ya da futbol yazılımı çökerse kart Araçlar'la açılır.

## Menü

- Takımlar: kartlardaki < > ile (ya da telefondaki kolu sağa/sola it). Telefon 1 ev sahibi takımı,
  telefon 2 rakibi seçer. Kartta takımın gücü ve kayıtlı dizilişi görünür.
- **Süre** (3/5/8/10 dk gerçek zaman; maç saati 90 dakikaya ölçeklenir), **Zorluk** (Kolay/Normal/Zor),
  **Oyuncu** (7'ye 7 → 5'e 5 → 11'e 11; saha ve kale boyu buna göre küçülür), **Kamera** (Yakın/Orta/Uzak;
  varsayılan Yakın), **Ton** (Doğal varsayılan / Canlı / Koyu: renkler bir γ eğrisinden ve doygunluk
  çarpanından geçer, `fb_draw.h` fbSetTone).
- **Kumanda**: 1 kişi (telefon 1 ev sahibi, rakip bilgisayar), 2 kişi karşı (telefon 1 ev, telefon 2
  deplasman), 2 kişi birlikte (iki telefon aynı takımda, bilgisayara karşı).
- **Kadro kur ›**: kadro ekranı (aşağıda). Telefon 1'de PAS ya da "Maça başla": maç başlar.
- Seçimler kartta saklanır (NVS "pfe"); bir sonraki açılışta aynı ayarlarla gelir.

## Kadro

- Her takımın 18 kişilik kadrosu var: 11 as, 7 yedek (5'e 5 ve 7'ye 7'de as sayısı küçülür, kalanı yedek).
- Kadro ekranında solda aslar (diziliş sırasıyla, mevki, güç; maçta kondisyon ve sarı kart), sağda yedekler. Bir oyuncuya
  dokun, sonra başka birine: yer değiştirirler. Üstte taraf (ev/deplasman), diziliş düğmesi
  (11'e 11: 4-4-2, 4-2-3-1, 4-3-3, 3-5-2, 4-5-1; 7'ye 7: 2-3-1, 3-2-1, 2-2-2; 5'e 5: 2-1-1, 1-2-1, 2-2),
  "Varsayılan" ve "Tamam".
- Telefondan: kol yukarı/aşağı satır, sağa/sola sütun, PAS seç/değiştir, ŞUT seçimi bırak, ARA PAS diziliş,
  DURAKLAT bitir.
- Maç öncesi kurulan kadro her takım ve oyuncu sayısı için ayrı saklanır.
- Maçta oyuncu değişikliği: duraklatma ya da devre arasında "Değişiklik". En çok 5 değişiklik; oyundan
  çıkan geri giremez, kırmızı kart gören değiştirilemez. Bilgisayar da 55. dakikadan sonra yorulanları
  değiştirir.

## Kumanda (telefon yatay, mobil düzen)

Omuz tuşu yok. Solda **sabit** analog çubuk (yuvası yerinden oynamaz; sol yarıda nereye dokunulursa yön
yuvanın merkezine göre okunur), sağ alt köşede başparmağın altında beş büyük tuş. Tuşlar duruma göre değişir
(kart her pakette "top bizde" ve "oyun akıyor" bilgisini yollar); basılı tuş bırakılana dek basıldığı andaki
anlamını korur. Üstte İSİMLER, skor ve DURAKLAT.

| Yer | Top sende, duran top, menü | Top rakipte ya da boşta (oyun akarken) |
|---|---|---|
| Köşe, en büyük (kırmızı) | **ŞUT**: basılı tut, bırak (güç); çubuk yukarı/aşağı nişan | **KAY**: kayarak müdahale |
| Solunda (yeşil) | **PAS**: yerden pas (çubuğa göre alıcı); kısa dokunuş yakına yumuşak, basılı tutmak uzağa sert | **BASKI**: basılı tut, topa bas, ayakta müdahale |
| Üstünde (sarı) | **ORTA**: havadan pas (basılı: uzağa, daha düz); kanattan orta | **KALECİ**: basılı tut, kaleci topa çıkar |
| Arada (mavi) | **ARA PAS**: koşu yoluna (basılı: daha derine) | **DEĞİŞ**: topa en yakın oyuncuya geç |
| En solda (gri) | **KOŞ**: depar (yorar) | **KOŞ** |

Vuruş tuşu basılıyken oyuncunun okunun üstünde güç çubuğu dolar (pas 0,7 sn'de, şut 0,9 sn'de dolu;
şutta sona doğru kırmızı). Pas çıkınca kontrol alıcıya geçer; çubuğa dokunmazsan alıcı topu karşılamaya
gider ve ilk dokunuşu koşu yönüne yapar.

Duran toplarda (serbest vuruş, penaltı, korner, taç) kontrol vurucuya geçer. Penaltıda kaleci sensen
çubukla köşe seçip uzanırsın. Telefon titrer: vuruş, müdahale, direk, gol, yenilen gol, düdük; "titreşim"
yazısına dokunarak kapatılır. Telefon **stadyum sesini** de çalar ("ses" yazısıyla kapatılır): tribün
uğultusu top kaleye yaklaştıkça yükselir; vuruş (güce göre), düdük, direk çınlaması, file, kıl payı
kaçan şutta "ooo", kart ve yenilen golde yuhalama, golde coşku. Hepsi telefonda üretilir (ses dosyası
yok). Kontrol ettiğin oyuncunun başının üstünde büyük, koyu kenarlı bir ok
var (1. telefon camgöbeği, 2. telefon turuncu; üst şeritteki ad da aynı renkte).

**İSİMLER**: takım seç → oyuncuya dokun → yeni adı yaz (en çok 19 bayt; Türkçe harf 2 bayt sayılır).
"Varsayılan" asıl ada döndürür; takım adı da değiştirilebilir. Adlar kartta saklanır (en çok 96 değişiklik)
ve menüde, kadroda, maçta görünür.

## Oyun

- Fizik (`fb_core.h`, saniyede 60 adım): top 3 boyutlu; hava direnci, falso (Magnus), çimde yuvarlanma
  yavaşlaması, sekme, direk ve üst direk çarpması. Oyuncular ivmelenir, dönüş hızı sınırlı; top sürmek
  ayaktan ayrılan küçük dokunuşlar; ilk dokunuşta ve vuruşta hata oyuncu değerine, baskıya, gövde açısına
  ve yorgunluğa bağlı. Şutlar savunmacıya çarpıp sekebilir.
- Kondisyon: koşmak ve özellikle depar yorar (fizik değeri yüksek olan daha geç); yorgun oyuncu yavaşlar,
  ivmesi ve isabeti düşer. Devre arasında biraz toparlanır. Kontrol ettiğin oyuncunun altında kondisyon
  çubuğu.
- Kurallar: santra, taç, korner, kale vuruşu; faul (arkadan ve kayarak müdahale), **sarı ve kırmızı kart**
  (iki sarı kırmızı; son adamı düşürmek kırmızı olabilir; kaleci atılırsa en geri oyuncu kaleye geçer),
  **ofsayt** (pas anında; taç, korner, kale vuruşu ve santrada yok; 5'e 5'te ofsayt yok) ve endirekt
  serbest vuruş, **ceza sahasında faul: penaltı**, **serbest vuruş barajı** (mesafeye göre 1–4 kişi, 9,15 m
  uzakta; vuruşta zıplar), devre arası, uzatma.
- Yapay zekâ: diziliş, topa en yakın ve ikinci baskıcı, adam takibi, ofsayt çizgisine dikkat; topa sahip
  oyuncu şut/pas/ara pas/sürme/orta arasında seçer; kaleci konum alır, uzanır, tutar ya da çeler;
  penaltıda köşe seçer.
- Çizim (`fb_draw.h`): yandan yayın kamerası topu izler (yakınlıkta yukarı-aşağı da kayar); uzak taç
  çizgisi küçük, yakın büyük (2.5D). Çim şeritleri, çizgiler, ceza yayları, kale ağı, tribün, top gölgesi,
  mini harita. Forma deseni, şort, çorap, kaleci forması takımdan; ten ve saç rengi oyuncudan. Kart, ofsayt,
  penaltı ve değişiklik duyuruları; kırmızı kart görenlerin işareti.
- Gol anı: atan oyuncu köşe bayrağına koşar, takım arkadaşları gelip etrafını sarar, yiyen takım kendi
  yarısına yürür; kamera golü atanı izler, ekran sarsılır (direkte de), tribün kıpırdar ve flaşlar patlar
  (top ceza sahası çevresindeyken de flaş olur). Ardından **ağır çekim tekrar**: son ~3 sn (20 Hz
  kayıt, ~12 KB); gole kadar gerçek hız, son ~1,4 sn ağır. PAS ya da ŞUT ile geçilir. Kendi kalesine
  golde "(k.k.)", kıl payı kaçan şutta "Kıl payı!" yazar.
- Takım arkadaşları: top bir arkadaştayken en yakın orta saha kısa pas için açıya gelir (kurulumda),
  ikinci en yakın orta saha savunmanın arkasına koşar; forvetler ofsayt çizgisinde.
- İstatistik: topla oynama, şut, isabetli şut, pas isabeti, korner, faul, ofsayt, sarı, kırmızı.
- Kadrolar: `tools/fbsquads.txt` (numara, mevki, güç, oyun tarzı, ten, saç, ad) → `tools/fbsquads.py` →
  `fb_squads.h`. 15 takım gerçek kadrolara yakın; güvenilir kadrosu bulunamayan 3 takım (ERZ, AMD, ÇRM)
  üretilmiş adlarla.

## Yazılım

- `src/futbol/futbol_main.cpp` (DX_FUTBOL): ekran (DMA ile 16 satırlık bantlar, iki ara bellek),
  dokunmatik (Araçlar'ın ayarı), Wi-Fi (Araçlar'ın son ağı, sonra kayıtlı ağlar, olmazsa kendi ağı), UDP.
  Arayüz kitaplığı ve SD yok. Sürüm işareti `DXFB:<model>:<sürüm>;`.
- `src/apps/games/futbol/`: `fb_data.h` takımlar ve kadrolar, `fb_core.h` motor, `fb_draw.h` saha,
  `fb_ui.h` yazı ve kutular, `fb_font.h` yazı tipi (DejaVu Sans Bold, `tools/fbfont.py` üretir; Türkçe
  harfli), `fb_app.h` menü, kadro ve maç akışı, `fb_store.h` kayıtlar, `fb_squads.h` kadrolar, `fb_net.h`/`fb_proto.h` telefon paketleri, `futbol_app.h`
  Araçlar'daki giriş ekranı.
- Oturum geçişi `src/sys/session.h`: `ssKind` (Müzik ya da Futbol) dosya adını, indirme adresini ve
  işareti seçer; NVS "oturum"/"knd" yuvada hangisinin olduğunu tutar.
- Telefon paketleri (`fb_proto.h`, `futbol-kumanda/…/Proto.java`): UDP 47810, "FB" + sürüm. Telefon
  saniyede 60 kez kol ve tuş durumunu yollar; kısa dokunuş en az 3 paket basılı gider. Kart saniyede
  10 kez skor, dakika, ekran, takım renkleri, titreşim olayı, "heyecan" (topun kaleye yakınlığı) ve
  "hücum" baytlarını yollar; ses olaylarını ('S': tür, güç, biz mi) olduğu anda yollar. İlk bağlanan telefon 1, ikinci
  telefon 2; 4 sn sesi çıkmayan telefonun yeri boşalır, takımı bilgisayara geçer. Ad düzenleme: telefon
  'N' (takım listesi ya da kadro) ve 'E' (ad değiştir) yollar, kart 'L' ve 'G' ile yanıtlar (yuvası
  olmayan telefon da sorabilir).
- Kayıtlar (`fb_store.h`): NVS "pfe" alanı: "set" ayarlar, "l<takım>_<boy>" kadrolar, "nm" adlar. Bozuk ya da
  eski kayıt yok sayılır.
- Bilgisayarda deneme: `test/futbol/app.cpp` (menü, kadro, değişiklik, kart, ofsayt, penaltı, serbest vuruş, kondisyon, ad düzenleme, gol anı ve
  tekrar, ses paketleri, pas gücü, her boyutta tam maç; `test/host/run.sh test` içinde),
  `test/futbol/sim.cpp` (bilgisayara karşı bilgisayar maç istatistiği), `test/futbol/render.cpp` (kareler).

## Sonraki turlar

- İstenirse: kupa (lig ve kariyer kipi bilerek yok).
