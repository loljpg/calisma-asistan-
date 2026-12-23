# DAXEN VANE · oturumlar (Araçlar, Müzik, Telefondan müzik)

Kart ayrı yazılımlarla çalışabilir. Açılışta hangisini istediğin sorulur; 5 sn dokunmazsan son
kullandığın açılır. Bluetooth kulaklık (klasik Bluetooth, A2DP) ile Wi-Fi'li araçlar aynı yazılıma ve
aynı belleğe sığmadığı için ayrıldı: her oturum yalnızca kendi işine gerekeni yükler.

- **Müzik:** SD karttaki MP3'ler kulaklığa. Bu belgede.
- **Telefondan müzik:** telefondaki müzik uygulaması, internet radyosu ve telefondaki dosyalar Wi-Fi'den karta, karttan
  kulaklığa. Ayrı belge: [akis.md](akis.md).

Bir yazılım daha var: **Futbol** (`src/futbol/futbol_main.cpp`, `DX_FUTBOL`). Açılışta
sorulmaz; Araçlar → Oyunlar → Futbol'dan açılır, çıkınca Araçlar'a döner. Müzik gibi boştaki yuvada
çalışır (yuva bir seferde birini tutar). Ayrıntı: [futbol.md](futbol.md).

| | Araçlar | Müzik |
| --- | --- | --- |
| Yazılım | `src/main.cpp` | `src/music/music_main.cpp` (`DX_MUSIC`) |
| Ortak | YKS (plan, kronometre, soru sayacı, odak), oyunlar, Notlar, Yapılacaklar, Saat, Ayarlar, Sistem bilgisi | aynı uygulamalar, aynı kod |
| Yalnızca burada | Wi-Fi, bulut, hava durumu, Piyasa, Ağ araçları, Terminal, Lua uygulamaları ve Mağaza, dosya aktarımı, güncelleme; Hesap makinesi, Dosyalar, Fotoğraflar, Okuyucu, Çizim, Bilgi kartları, Işık ölçer, Görevler, ekran görüntüsü | **Müzik**: SD karttaki MP3'ler Bluetooth kulaklığa |
| Bluetooth | yok (belleği öteki işlere kalır) | klasik Bluetooth, yalnızca kulaklık |
| Wi-Fi | var, kapatılabilir (Ayarlar → Wi-Fi, güç simgesi) | yok |
| Ayarlar → Oturum | öteki oturumun ekranı | aynı |

Ortak olan her şey aynı yerde durur: ayarlar (NVS), SD karttaki notlar ve kayıtlar, YKS planının son
hali, kronometre. Müzik oturumunda tutulan çalışma kayıtları SD karttaki kuyrukta bekler; Araçlar'a
geçince buluta gider. Saat Araçlar'dan sürer (yeniden başlatmada korunur).

## Geçiş

- **Açılışta:** "Hangi oturum?" ekranı. Seçim ekranı istenmiyorsa her iki oturumdaki
  *Oturumlar* ekranında *Açılışta oturumu sor* kapatılır; o zaman hep son kullanılan açılır.
- **Çalışırken:** Araçlar'da Uygulamalar → **Müzik**, Müzik'te Uygulamalar → **Araçlar** *Oturumlar* ekranını
  açar: öteki iki oturum orada (Ayarlar → Oturum da aynı ekran). Müzik'te ayrıca ••• → *Telefondan müzik*. Geçiş
  kartı yeniden başlatır (birkaç saniye).
- Müzik oturumu yalnızca dinlerken gerekenleri taşır: Müzik, YKS, Oyunlar, Notlar, Yapılacaklar,
  Saat, Ayarlar (Uygulamalar tek sayfa). Ötekilerin yerine (ör. ana ekrandan hava durumu) "Araçlar"
  ekranı açılır. Oturum **Sahne** ile açılır (aşağıda). Sahne'nin sol üstündeki ev simgesi (ya da sol kenardan
  sağa kaydırma) **ana ekranı** açar: saat, kahraman ve şeridi burada da var; müzik çalarken ritimle dans eder. Ana
  ekrandan sağa kaydırınca Sahne'ye dönülür. Sistem menüsünde Bulut yerine şarkı sayısı (dokununca kitaplık), Görevler yerine
  Sistem bilgisi durur.

## Müzik yazılımı nerede durur

Müzik, Telefondan müzik ve Futbol yazılımları, kartın boştaki güncelleme yuvasında çalışır (yuva birini tutar;
ötekiler SD'de bekler, geçişte ~15 sn'de yazılır). Müzik için anlatılan yol hepsinde aynıdır (bölüm tablosu değişmedi:
`min_spiffs.csv`, iki 1,9 MB'lık yuva). Araçlar onu şu sırayla hazırlar (`src/sys/session.h`):

1. Yuvada bu sürümün müzik yazılımı varsa (özeti NVS'de, `oturum` alanı) doğrudan oradan açılır.
2. Yoksa SD karttaki kopyası (`/daxen/sys/oturum-muzik-<model>.bin`, sürümü aynıysa) yuvaya yazılır
   (~15 sn).
3. O da yoksa bu sürümün GitHub sayfasından indirilir (`oturum-muzik-<model>.bin`, ~1,5 MB, Wi-Fi
   gerekir), sonra SD'ye de kopyalanır: bir dahaki sefere internet gerekmez.

Araçlar kendini güncelleyince boştaki yuva yeni Araçlar'la dolar; müzik yazılımının da yeni sürümü
gerekir (SD'deki kopya eski sürümse indirilir). Dosyanın doğru yazılım olduğu içindeki
`DXMU:<model>:<sürüm>;` işaretinden anlaşılır (`src/core/fwmark.h`).

### İndirme

Eskiden yazılım yalnızca açılışta, Araçlar'ın ağ döngüsü çalışmadan, ~23 saniyelik bir Wi-Fi
penceresinde ve tek denemede iniyordu. Wi-Fi o sürede bağlanamazsa ya da bağlantı bir kez koparsa iş
baştan başlıyor, takılan bağlantı 5,5 dakika aynı yüzdede bekliyor, ekranda da belirsiz bir hata
kalıyordu. Şimdi (`src/core/fetchplan.h` motoru, `src/sys/fetch.h` kart tarafı, `src/apps/prep.h` ekran):

- **Araçlar çalışırken iner.** Wi-Fi'yi her zamanki ağ görevi yönetir; ekrandan çıkılsa da sürer.
  Hazır olunca (ekran açıksa) oturuma geçilir.
- **Kopunca kaldığı yerden sürer.** Yazılan yer 64 KB'ta bir NVS'e konur (`oturum`/`dl`): kart kapansa
  bile sonraki deneme oradan başlar. İlerleme olmadan üst üste 8 deneme hakkı vardır, aralar uzar.
- **Takılan bağlantı** 12 saniyede bırakılır.
- **Hata adım adım yazılır:** Wi-Fi, ad çözme, GitHub, dosya sunucusu, aktarım, denetim; koduyla.
- Dosya yuvaya doğrudan yazılır, bitince kendi SHA-256 özetiyle denetlenir. Yarım ya da bozuk dosya
  açılmaz.
- **Telefondan yükle:** kart GitHub'a hiç ulaşamıyorsa. Ekrandaki QR kartın kendi sayfasını açar
  (`/yazilim`, telefon aynı Wi-Fi'de): dosyayı telefon indirir, sayfadan karta gönderir. SD kartı
  çıkarmak ya da bilgisayar gerekmez.
- Müzik'i ya da Telefondan müzik'i daha önce kullanmış kartta, güncellemeden sonra onların yeni yazılımı kart
  boştayken (45 sn dokunulmayınca) kendiliğinden iner.
- Araçlar'ın kendi güncellemesi de aynı motoru kullanır.

## Güvenlik ağı

- Müzik yazılımı kendini hiç "sağlam" işaretlemez: çökerse ya da elektrik kesilirse kart bir önceki
  yazılıma, yani Araçlar'a döner. Elektrik gidip gelirse seçim ekranı yine Müzik'i önerir.
- Müzik oturumu çökerek kapandıysa seçim ekranı bunu yazar ve Araçlar'ı önerir.
- Araçlar müziğe geçmeden önce kendini sağlam işaretler; müzikten dönülünce de beklemeden yeniden
  işaretler.
- Müzik açılamazsa (indirilemedi, SD'deki dosya bozuk) sebep gösterilir ve Araçlar açılır; bir
  sonraki açılışta varsayılan Araçlar'dır.
- Bir kerelik istek (NVS `oturum/gec`): geçişi yapan yazılım yazar, açılan okuyup siler ve sormaz.
  Müzik yazılımı böyle bir istek olmadan başlarsa o da seçim ekranını gösterir.

## Müzik

- **Şarkılar:** SD kartta `Muzik` (ya da `Müzik`, `Music`, `MP3`) klasörü ve üç kat alt klasörü; hiçbiri
  yoksa kökten iki kat. Ada göre sıralı, en çok 600 şarkı. Başlık ve sanatçı ID3 etiketinden (Türkçe
  eski kodlama dahil); etiket yoksa dosya adından ("Sanatçı - Şarkı.mp3").
- **Kulaklık:** Sahne → denetimlerdeki kulaklık simgesi (ya da Ayarlar → Kulaklık). Kulaklığı eşleşme kipine al,
  listeden seç. Seçilen kulaklık sonraki açılışlarda kendiliğinden bağlanır; *Unut* bırakır.
  Telefona bağlıysa önce telefondan ayır.
- **Sahne** (ana ekran, `music/stageui.h`): çalan şarkıyla canlanan tam ekran görüntü. Dokuz sahne:
  Plak, Şehir, Bulutsu, Tünel, Ufuk, Hi-fi, DJ, Gece (saat, tarih, YKS'ye kalan gün ya da süren
  kronometre) ve Sözler. Hareket sesten gelir: tayf, bas, vuruş ve tempo çalan örneklerden hesaplanır
  (`music/scope.h`). Renkler şarkının kapağından. Kendiliğinden değişir (45 sn'de bir, tam vuruşta);
  Sahne listesinde kapatılır. Elle sahne seçilince de o sahnede kalır.
- **Dokunma** (Sahne'de; ilk açılışta bir kez anlatılır, sonra ••• → Dokunma hareketleri):

  | Hareket | Ne yapar |
  | --- | --- |
  | Dokun | Denetimler (7 sn dokunulmazsa kapanır) |
  | Çift dokun | Favorilere ekler / çıkarır |
  | Sola / sağa kaydır | Sonraki / önceki şarkı |
  | Yukarı / aşağı kaydır | Başka sahne |
  | Sağ kenarda yukarı / aşağı | Ses düzeyi |
  | Plağa basılı tut | Plak frenlenir, ses pesleşerek durur; çevirince sarar (bir tur 12 sn) |
  | Başka sahnede basılı tut | Sahne listesi |

- **Denetimler:** çal/duraklat, önceki/sonraki, karışık, tekrar (liste / tek şarkı), favori. Altta
  şarkının dalgası: dokunup sürükleyince sarılır. Değişken bit hızlı (VBR) dosyalarda süre ve sarma
  dosyanın Xing/VBRI etiketinden (yoksa ilk çerçevenin bit hızından tahmin).
- **Dalga ve kapak** (`music/songinfo.h`): dalga şarkı çözülmeden, 148 yerdeki MP3 çerçevesinin
  "global_gain" alanından çıkar. Kapak ID3 etiketindeki JPEG'den; yoksa (ya da aşamalı JPEG'se) şarkının
  adından bir desen üretilir. Şarkı başına bir kez hesaplanır, SD'de `/daxen/sys/sahne/` içinde saklanır.
- **Sözler:** şarkıyla aynı adda `.lrc` dosyası (şarkının yanında ya da `/daxen/soz/` içinde), UTF-8,
  zaman damgalı satırlar. Söylenen satır soldan sağa boyanır. Söz varsa ve sahneler kendiliğinden
  değişiyorsa şarkı Sözler sahnesiyle açılır. **Sözü olmayan şarkılar** SD'ye not edilir (`/daxen/soz/istek/`);
  Araçlar oturumuna geçince kart Wi-Fi'den [LRCLIB](https://lrclib.net)'de arar (giden: şarkı adı ve sanatçı),
  bulduğunu `/daxen/soz/` içine koyar (`sys/lyrics.h`). Süresi tutmayan söz alınmaz: zamanı kayar.
- **Raf** (`music/shelf.h`): Tümü, Favori, Odak, Mola ve Klasör sekmeleri; parmakla kayan liste, kapaklar, sağda
  harf şeridi (Türk alfabesi, yalnızca şarkısı olan harfler). Favori'den seçilince sıradaki ve karışık da
  favorilerden. Favoriler SD'de `/daxen/sys/muzik-favori.txt` (yollar). Şarkıya **basılı tut**: *Sıradaki çalsın* (en
  çok 12 şarkı), Odak ya da Mola listesine ekle; klasöre basılı tut: hepsini ekle (`music/lists.h`).
- **Pomodoro müziği** (••• → *Pomodoro müziği*, `music/pomo.h`): YKS çalışma sayacı çalışırken bir kaynak (Odak
  listesi, bir klasör, odak sesi…), molada başkası çalar. Geçişte ses kısılır, yenisi yavaşça açılır (süre seçilir). Her
  bölüm kaldığı yeri hatırlar. Müziği elle durdurduysan kendiliğinden başlamaz.
- **Haftam** (••• → *Haftam*, `music/week.h`): son 7 günün müzik ve çalışma süresi, biten pomodorolar, önceki
  haftayla karşılaştırma, en çok dinlenen şarkılar. İki müzik oturumu aynı sayaca yazar.
- **Masa** (`music/mixui.h`, `music/dsp.h`): sesin tamamı kartta işlenir.
  - *Ekolayzır:* beş bant (60, 230, 910 Hz, 3,6 ve 12 kHz; ±10 dB), arkasında canlı tayf; altı hazır ayar.
  - *Efekt:* 8D (ses başın çevresinde döner), Karaoke (ortadaki sesi kısar; her kayıtta aynı sonucu
    vermez), Yankı, Geniş, Rahat (kanallar hafifçe karışır, kulaklıkta uzun dinleme için), Eşitle
    (şarkılar benzer yükseklikte). Hız: Yavaş, Sakin, Normal, Hızlı, Nightcore; perde de değişir.
  - *Süzgeç:* parmak ekrandayken sesi süzen alan (sola: yalnız pesler, sağa: yalnız tizler, yukarı: daha çınlak); bırakınca ses
    eski haline döner.
  - Ayarlar NVS'de (`muzik`/`masa`).
- **Duraklatınca** ses plak gibi yavaşlayarak durur (••• → *Plak gibi dur* ile kapatılır).
- **Ses önce:** 20 sn içinde iki kesinti görülürse sahne kare hızını düşürür (33 → 66 → 125 → 250 ms),
  3 dakika sorunsuz geçince bir basamak hızlanır. Günlükte "ses kesildi: sahne yavaşlatıldı". Ekran
  kapalıyken (BOOT) sahne hiç çizilmez.
- **Gecikme** (•••, 0-500 ms, başta 200): kulaklık sesi karttan sonra çalar; görüntü o kadar bekler.
- **Uyku zamanlayıcısı** (•••): 15/30/45/60 dk ya da şarkı bitince. Sürenin son 30 sn'sinde ses
  azalır, sonra durur.
- **•••** → *Bağlanınca çal* (kulaklık bağlanınca kaldığın yerden), *Odakta çal* (YKS odak modu
  başlayınca çalar, bitince durur).
  Kulaklığın tuşları da çalışır (çal/duraklat, sonraki, önceki, ses). Kulaklık koparsa çalma durur,
  bağlanınca sürer. Başka uygulamaya geçince de çalar.
- Kaldığın yer (şarkı ve konumu), ses düzeyi, karışık/tekrar ve kulaklık NVS'de (`muzik` alanı)
  saklanır; elektrik kesilirse en çok 30 sn'lik konum kaybolur. Açılışta kaldığın şarkının yalnızca
  adı ve konumu yüklenir; çözücünün belleği kulaklık bağlıyken ilk çalışta ayrılır
  ([bellek.md](bellek.md#müzik-oturumu)). Kulaklık bağlı değilken çala basılırsa bağlanınca başlar.
- **Kulaklığa giden yol ekranda:** şarkı adının altındaki satır hangi adımda olunduğunu söyler:
  "Bağlanıyor: …" (kulaklık bağlanmadı), "Ses akışı açılıyor: …" (bağlandı, ses kanalı açılmadı;
  15 sn'de açılmazsa 10 sn'de bir yeniden istenir), "Bağlantı tıkandı: …" (kanal açık ama kulaklık
  paketleri almıyor ya da Bluetooth'un ses sırasına bellek kalmadı; 5 sn sürerse akış askıya alınıp
  yeniden başlatılır, en çok 20 sn'de bir), ya da kulaklığın adı (çalıyor). Her adım günlüğe de yazılır.
  Kulaklık ekranında son dakikanın tanısı: kısa kesinti (Bluetooth 150 ms'den uzun ses istemedi; duyulan
  takılma), boşluk (ön bellek boşaldı) ve tıkanma sayısı, Bluetooth'a kalan en az bellek, en uzun ara,
  ön bellek (en az/boy), SD ve çözme süresi, bir istekteki en uzun ses işlemi ve sahnenin kare hızı.
- **Wi-Fi kanalından kaçınma:** Araçlar'dan Müzik'e geçerken bağlı olunan ev ağının kanalı saklanır
  (NVS `muzik`/`wch`). Müzik oturumunda Bluetooth o kanalın frekanslarını (merkez ±11 MHz, 79 kanalın
  en çok 23'ü) "kötü" işaretler (AFH) ve oraya atlamaz; telefonlar Wi-Fi açıkken bunu kendileri yapar.
  Günlükte "Bluetooth, Wi-Fi kanalı N frekanslarından kaçınıyor".
- **Bellek yetmezse** çalmaz, nedenini Müzik ekranında söyler ("Bellek yetmedi: …"); çökmez.
- **Çözülemeyen dosya** (MP3 değil ya da bozuk; 64 KB okunup ses çıkmazsa) atlanır, adı ekranda
  kalır; üst üste üç sorunlu dosyada çalma durur ("Şarkılar okunamıyor").
- **Açılış koruması:** müzik oturumu art arda iki kez yarıda kaldıysa (çökme, elektrik kesilmesi;
  60 sn dolmadan) sonraki açılışta kayıtlı kulaklığa kendiliğinden bağlanılmaz ve son şarkı
  yüklenmez. Ekranda "Önceki açılış yarıda kaldı: kulaklığı listeden seç" yazar; kulaklık listeden
  seçilince bağlanır. 60 sn sorunsuz çalışınca ya da Araçlar'a düzgün geçince sayaç sıfırlanır.
- Müzik kartın hoparlöründen (SPEAK) çalmaz. Sokete hoparlör takılıp Ayarlar → Ekran → Hoparlör'den
  açıldıysa yalnızca alarm, sayaç ve mola bipi ([donanim.md](donanim.md#hoparlör-speak-soketi)) ve
  kulaklık yokken Stylophone.

### Odak sesleri

Ders çalışırken çevredeki sesi bastıran sesler: **Beyaz** (düz hışırtı), **Pembe** (yumuşak),
**Kahverengi** (derin uğultu), **Yağmur** (çisenti ve rastgele damlalar), **Dalga** (12 sn'de kabarıp
çekilen), **Kafe** (uğultu, konuşma mırıltısı, fincan), **Şömine**, **Gece** (cırcır böcekleri), **Fırtına**, **Tren** ve
**Lo-fi** (hiç bitmeyen, kartın kendi ürettiği sakin ritim; `music/ambient.h`). SD kart gerekmez. Dosya değil: kartta, Bluetooth görevinde örnek örnek üretilir (`music/synth.h`; bellek
ayırmaz, SD okumaz). Sol ve sağ kulak ayrı gürültü alır. Ses düzeyi müzikle ortaktır.

- Kulaklıktan çalar (kulaklık yoksa "önce kulaklığı bağla" der). Başlarken ~0,75 sn'de yükselir.
- **Süre:** Kapalı / 25 / 50 / 90 dk. Son 30 sn'de azalarak durur. Seçilen ses ve süre NVS'de
  (`muzik`/`nz`, `nzd`).
- Uygulamadan çıkınca sürer; durdurmak için Odak'a dönülür ya da kulaklığın tuşuna basılır.
- *Tek başına* ya da *Şarkıyla* (şarkının altına serilir; düzeyi Az / Orta / Çok). Tek başınayken odak sesi başlarken şarkı duraklar; şarkı çalınınca odak sesi durur.
  Kulaklığın çal/duraklat tuşu odak sesini durdurur (şarkıyı başlatmaz).

### Stylophone

1967'deki cep çalgısı gibi: ekrandaki metal tuş şeridine parmakla ya da kalemle dokunup gezdirerek
çalınır. Asıl çalgının aralığı: 20 yarım ses, La2 (110 Hz) - Mi4 (330 Hz). Tuşlarda asıl çalgının
numaraları (beyazlar 1-12; siyah tuş soldakinin buçuğu: 7 → 7½), Stylophone notaları bu numaralarla
yazılır; basılan tuşun numarası ve notası üstte. Oktav: Pes / Normal (asıl) / İnce, asıl çalgının yeni
sürümlerindeki 1-2-3 ayarı gibi. Titreşim (~7 Hz) asıl çalgıdaki gibi başta kapalı; oktav ve titreşim
NVS'de (`muzik`/`sto`, `stv`).

- **Ses:** asıl çalgının gevşeme osilatörünün vızıltılı dar darbesi (%12, örtüşmesiz) ve küçük
  hoparlörünün rengi (pes kısık, ~1,5 kHz öne çıkık), ~5 ms vuruş, ~2 ms bırakış.
- Sürüklerken tuş sınırında dokunmatiğin titremesi notayı oynatmaz (yeni tuşun 3 px içine girilmeli).
- **Kulaklık bağlıysa** Bluetooth'tan çalar. Bluetooth'un kendi gecikmesi vardır (kulaklığa göre
  ~0,1–0,3 sn): tuş ile ses arasında fark edilir; hızlı ezgide zorlar.
- **Kulaklık yoksa** ve SPEAK'te hoparlör açıksa oradan çalar (gecikmesiz, dar darbe; titreşimde
  frekans zamanlayıcı sıfırlanmadan değişir).
- Açılınca çalan şarkı ya da odak sesi durur; çıkınca ses kesilir.

## Sınırlar

- Müzik oturumunda Wi-Fi, bulut, hava durumu ve Piyasa yoktur (Wi-Fi'li müzik: [akis.md](akis.md)).
- Müzik oturumunda kartın saati Araçlar'dan gelir. Kart elektriksiz kaldıktan sonra Araçlar saati
  Wi-Fi'den alır (en çok 10 sn bekler), sonra müziğe geçer; Wi-Fi yoksa müzik oturumu saatsiz açılır.
  Saat iki oturumda da elle ayarlanabilir (Ayarlar → Sistem → Saat, ya da "Saat yok" yazısına dokun).
  DS3231 pilli saat takılıysa elektrik kesintisinden sonra da saat bilinir, beklenmez
  ([donanim.md](donanim.md#ds3231-pilli-saat)).
- Müzik yazılımı ayrı güncellenmez; Araçlar'la aynı sürümdür.
- Kartta denenenler:
  - fw-v89: müzik oturumu bir kez açıldı, kulaklık bağlandı, sonra dokunmatik yanıt vermez oldu. Son
    şarkı kaydedildikten sonra her açılışta Bluetooth başlarken çöktü (bellek).
  - fw-v93: çökmedi, ama ekranda "Bağlanıyor" kaldı, süre ilerlemedi, ses yok. Bu sürümde Bluetooth
    denetleyicisi "yalnız klasik" kipte açılıyordu (kartta denenmemişti); geri alındı, fw-v89'daki
    gibi Arduino'nun ikili kipi.
  - fw-v95: çalar baştan yazıldı (ayrı görev ve arabellek yok, ~31 KB). Kartta açıldı, bağlandı,
    çaldı; öteki uygulamalar çalarken sorunsuzdu. İlk şarkı ~2 sn'de bir takıldı ve 2:02'de kesildi,
    ikinci şarkı temiz geldi.
    5-10 dakika sonra takılmalar sürekli hale geldi.
  - Ardından: (1) kitaplık, kulaklık kendisi bağlandığında (kulaklık açılınca son kaynağına bağlanır)
    kulaklık aramayı sürdürüyordu; arama radyoyu sesle bölüşüyordu. Bağlanınca arama durur
    (`PlSource`, music/player.h). (2) Ses, Bluetooth görevinde doğrudan SD'den okunuyordu; ekran ya da
    başka bir iş SD'yi tutunca ses bekliyordu. Araya MP3 ön belleği (16/12/8 KB, 128 kbps'te ~1 sn)
    ve okuyucu görev kondu. (3) Klasik Bluetooth gönderim gücünün üst sınırı +9 dBm. Kartta henüz
    denenmedi.
  - Pomodoro müziği, listeler, yeni odak sesleri, söz indirme ve ana ekran sekmesi kartta henüz denenmedi: bilgisayardaki
    testlerden ve ekran görüntülerinden geçti. Kartta bakılacaklar: sahnelerin kare hızı, efektler
    açıkken kesinti olup olmadığı, Bluetooth'a kalan en az bellek (Kulaklık ekranı).
- **Tanı:** Kulaklık ekranında, bağlıyken, son tam dakikanın ses boşlukları, ön belleğin en az
  doluluğu, en uzun SD okuması ve en uzun çözme süresi yazar; boşluk varsa günlüğe de yazılır.
