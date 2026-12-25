# DAXEN VANE · masa saati yazılımı (ESP32 CYD)

ESP32-2432S028R ("Cheap Yellow Display") için küçük bir işletim sistemi. Ekstra parça gerekmez:
kart, USB kablosu ve powerbank yeterli. SD kart isteğe bağlıdır ama notlar, kitaplar, fotoğraflar
ve kendi uygulamaların için gerekir.

<img src="onizleme.png" width="880" alt="Ekranların önizlemesi: açılış, ana ekran, uygulamalar, YKS, hava, saat, notlar, satranç, kartlar, Lua uygulaması, ayarlar">

Tasarım: "Obsidian Silver". Siyah zemin, grafit paneller, gümüş yazılar, tek vurgu rengi çelik
mavisi. Yazılar Inter, simgeler çizgi tabanlı ve vektörel. Harf görüntüleri SD'deki varlık paketinden
bir kez okunur, sonra bellekteki önbellekten çizilir.

## Oturumlar

Kart açılışta iki oturumdan birini sorar (5 sn dokunmazsan son kullandığın açılır):
**Araçlar** (bu belgedeki her şey: Wi-Fi, bulut, Piyasa, testler, Lua; Bluetooth yok) ve **Müzik**
(SD karttaki şarkılar Bluetooth kulaklığa; YKS, oyunlar ve ortak uygulamalar da orada, Wi-Fi yok).
İkisi aynı ayarları, notları ve kronometreyi paylaşır. Ayrıntılar: [docs/oturumlar.md](../docs/oturumlar.md).

## Ana ekran

Üstte tarih ve sistem alanı: Wi-Fi (müzik oturumunda kulaklık) ve arka planda süren işler
(Aktarım, arka plandaki Lua uygulaması, ağ taraması, kronometre, odak, çalan müzik). Ortada saat ve hava durumu, altında YKS'ye kalan
gün ve seri (alev), ekranda yaşayan kahraman, şimdiki ya da sıradaki oturum kartı ve alt çubuk:
YKS, Notlar, Ayarlar, Uygulamalar.

Dokunma: dokun, **basılı tut** (bağlam menüsü), kaydır. Ekranın **sol kenarından sağa kaydırmak**
ve başlıktaki sol ok her uygulamada geri gider. Dokunulan düğme vurgu rengiyle çerçevelenir; Görünüm'de
açılırsa LED de kısa yanar. Ekranlar arası kayarak geçilir (başlatıcıda sayfa parmağı izler).

**Görünüm** (Uygulamalar → Görünüm ya da web panelinde `/gorunum`): 8 vurgu rengi (Obsidyen, Kor,
Zümrüt, Ametist, Buz, Altın, Gül, Gümüş), saat yüzü (dijital, analog, yazıyla: "Saat üçü çeyrek
geçiyor"), sağ üst kutucuk (Hava, Piyasa, Oda Nöbetçisi, Ağ Radarı, SD'den resim ya da GIF, bir Lua
uygulamasının `sistem.kutucuk()` ile yazdığı), bekleme ekranı (büyük saat, analog, kayan yazı, resim/GIF;
1-30 dk dokunulmazsa), renkli simgeler, geçiş efektleri, dokununca ışık. Ayar yedeğine girer.

**Bildirimler:** üst kenarın solundan aşağı kaydır ya da durum çubuğundaki zile dokun. Nöbetçi, Radar,
alarm, yeni sürüm, kahramanın seviyesi ve Lua'nın `sistem.bildir()`'i buraya düşer; son 40'ı
`/daxen/sys/bildirim.txt`'de kalır.

**Kahraman:** ne yapacağını kendi seçen piksel karakter: parkur aşar, karda oynar, topuyla sana pas
atar, akşam iglosunu yapıp uyur, oyunlarda kenardan destekler. Çalıştıkça (YKS kronometresi, dakikada 1 XP),
Nöbetçi kuruluyken (saatte 5), Gölge Kılıcı'nda ve sevildikçe seviye atlar; yeni kıyafet ve hareketler açılır.
Bir yere basılı tut: oraya koşar. Kahramana basılı tut: kimlik kartı (istersen ad verirsin; hazır adı yoktur). Ayrıntılar: [docs/kahraman.md](../docs/kahraman.md).

**Güvenlik:** Ayarlar → Güvenlik'te PIN, ekran kilidi, geliştirici seviyesi (Terminal'in
yönetim komutları, 10 dk) ve ayar yedeği. Bulut girişi Google'ın kökleriyle doğrulanır, şifre
saklanmaz. Ayrıntılar ve sınırlar: [docs/guvenlik.md](../docs/guvenlik.md).

**Sistem menüsü:** her ekranda üst kenarın ortasından ya da sağından aşağı kaydır ya da ana ekranın durum çubuğuna dokun.
Saat ve boş bellek; Wi-Fi, oturum, SD kart ve bulut kutucukları (dokununca ilgili ayar sayfası ya da
öteki oturumun ekranı); parlaklık; son kullanılan dört uygulama (hızlı geçiş) ve arka planda süren işler;
kronometre (dokununca YKS) ve yanında ekran görüntüsü (`/daxen/foto/ekran-*.bmp`); Terminal, Görevler
ve onaylı yeniden başlatma. Yukarı kaydırınca, üst
satıra dokununca ya da BOOT'a basınca kapanır. Menü açıkken alttaki uygulama çalışmaya devam eder.

## Uygulamalar

| Uygulama | Ne yapar |
| --- | --- |
| **YKS** | Plan (dokun: tamamlandı, basılı tut: başlat / ertele), Sayaç (Pomodoro ve odak modu dahil, telefondaki sayaçla ortak), Soru (günlük çözülen soru, derse göre, hedef, son 14 gün), Özet (Çalışma serisi → son 12 haftanın ısı haritası; Denemeler → TYT, AYT SAY/EA/SÖZ ve YDT deneme netleri: testlere göre doğru/yanlış, son 10 denemenin gidişi, ortalamaya göre fark; SD'de `/daxen/yks/denemeler.txt`, Mağaza'daki Deneme uygulamasının kayıtları bir kez aktarılır) |
| **Notlar** | Klavyeyle metin notu ve parmakla el yazısı notu (`/daxen/notlar`) |
| **Dosyalar** | SD kart: aç, yeniden adlandır, kopyala, kes, yapıştır, sil, klasör oluştur |
| **Görünüm** | Tema, saat yüzü, kutucuk, resim seçici (`.jpg`, `.bmp`, `.gif`), bekleme ekranı, başlatıcı sırasını sıfırlama, web paneli adresi, tanıtım turu, kahramanın kimlik kartı |
| **Ayarlar** | Wi-Fi (ağ listesi, şifre, 5 kayıtlı ağ; güç simgesiyle tamamen kapatılabilir, belleği açılır), Oturum (öteki oturumun ekranı), Ekran (parlaklık, gece kısma, otomatik parlaklık, dokunmatik ayarı, hoparlör), Bulut hesabı, Depolama, Güncelleme, Sistem |
| **Klavye** | Karta elle çizilen harfler tablette ya da telefonda klavye yazısı olur (Bluetooth klavye, ayrı oturum; [docs/klavye.md](../docs/klavye.md)) |
| **Müzik** | Araçlar'da müzik oturumuna geçiş ekranı; müzik oturumunda SD'den Bluetooth kulaklığa çalar ([docs/oturumlar.md](../docs/oturumlar.md)) |
| **Odak** | Müzik oturumunda: kulaklıktan beyaz/pembe/kahverengi gürültü, yağmur, dalga; 25/50/90 dk sonra azalarak durur |
| **Stylophone** | Müzik oturumunda: asıl çalgı gibi 20 tuş (La2-Mi4, tuşlarda 1-12 numaraları), vızıltılı ses, titreşim, 3 oktav; kulaklıktan ya da hoparlörden |
| **Hesap Mak.** | Bilimsel hesap makinesi: işlem önceliği, parantez, trigonometri (derece/radyan), Ans |
| **Saat** | Alarm (günler, erteleme), geri sayım, kronometre (turlar), dünya saatleri |
| **Hava** | Şimdi, 24 saatlik grafik, 7 günlük tahmin, şehir arama (Open-Meteo) |
| **Piyasa** | Döviz, altın (gram, ons, gümüş), borsa endeksleri (BIST 100/30, S&P 500, Nasdaq, DAX), kripto (BTC, ETH, SOL), TEFAS fonları (takip ettiklerin ve son 1 ay / 1 yılın en iyileri): fiyat, günlük değişim, gün içi eğri. Wi-Fi'den; geçit Vercel'de (`gateway/piyasa`). Ayrıntılar: [docs/piyasa.md](../docs/piyasa.md) |
| **Yapılacaklar** | Basit yapılacaklar listesi |
| **Oyunlar** | Gölge Kılıcı (telefonu kılıç gibi savur: ayrı Gölge Kılıcı uygulaması, aynı Wi-Fi'den UDP; 8 yön ve daire (girdap), 12 adımlı kalibrasyon; ekranda telefonu izleyen kol ve kılıç, güçlendirme ışıltıları ve yaralar, seçilebilir üç piksel kılıç; gulyabani, goblin, kalkanlı ork, yarasa sürüsü, her 5 dalgada sinematik girişli şövalye (ekran sarsıntısı, güçlü titreşim); yerde kesme çizgisi ve gölgelerle derinlik; sakin başlayıp yavaş yavaş zorlaşan tempo; 3 kalp, x2/x3/x5 kombo, dalga aralarında telefonda sandık açarak güçlendirme seçimi; telefondan seçilen fon ve şövalye müziği; telefonsuz ekranla da oynanır; rekor ana ekranda), Smaç (sapanla potadan potaya: geri çek, bırak; Mükemmel ve Bant bonusları, kayan potalar), Blok Patlat, Yılan, 2048, Mayın Tarlası, Sudoku, Satranç (tam ekran tahta, sürükle-bırak; Kolay, Orta, Zor, İmkansız; ipucu, değerlendirme çubuğu, hamle hamle analiz); Kart oyunları: 21 (blackjack, sanal çip; ikiye katlama), Pişti (DAXEN'e karşı, 101'e kadar; DAXEN gördüğü kartları sayar), Klondike (dokun-taşı, geri al, Bitir) |
| **Fotoğraflar** | SD'deki JPEG ve BMP resimleri (`/daxen/foto`, `/DCIM`, `/Resimler`, `/Pictures`) |
| **Okuyucu** | Metin kitapları, kaldığı sayfayı hatırlar (`/daxen/kitaplar`) |
| **Çizim** | Vektör çizim: kalem (titreme sabitleyicili), çizgi, dikdörtgen, elips (boş/dolu), yazı, silgi, damlalık; 20 renk, 1-20 px; geri al/yinele; ayna, kılavuz (şekiller ızgaraya yaslanır), kağıt rengi; resim olarak kaydetme (`/daxen/foto/*.bmp`); küçük resimli liste (`/daxen/cizim`) |
| **Kartlar** | Aralıklı tekrarlı bilgi kartları: TYT matematik, geometri, fizik, kimya, edebiyat; kendi destelerin `/daxen/kartlar/*.txt` (`ön|arka` satırları) |
| **Işık ölçer** | Ortam ışığı ve 1 dakikalık grafik |
| **Mağaza** | Yazılımla gelen isteğe bağlı Lua uygulamaları (Deneme: net hesabı ve gelişim grafiği; Nefes: yönlendirmeli nefes; Mayın Tarlası; Pong). Varlık paketinde durur, flash'ta yer tutmaz; Kur / Güncelle, basılı tut: kaldır |
| **Aktarım** | Tarayıcıdan SD karta dosya yükleme ve indirme (aynı Wi-Fi ağında, ekrandaki adresi aç ve ekrandaki 6 haneli kodla gir); sayfada ilerleme çubuğu, yükleme sürerken saat donmaz. Görünüm ve Wi-Fi paneli (`/gorunum`: tema, saat yüzü, kutucuk, bekleme ekranı, başlatıcı sırası, kayıtlı ağları ekle/sil); tarayıcıda metin dosyalarını düzenleme (`.txt`, `.md`, `.lua`, `.csv`, `.json`, `.ini`; 64 KB'a kadar, sistem klasörleri hariç), yeni metin dosyası, Yapılacaklar listesi (ekle, işaretle, sil) |
| **Sistem** | Sürüm, çip, saat ve kaynağı (dokun: elle ayarla), pilli saat (DS3231), çalışma süresi, son açılış sebebi ve açılış süresi (önceki çökme kaydı varsa belirtilir), bellek (boş, en az, en büyük blok), Wi-Fi adresi ve sinyali |
| **Görevler** | Çekirdeğin süreçleri: servisler ve görevler, işlemci payı, yığın, bellek; görevleri sonlandırma. Wi-Fi ve TCP/IP sistem görevleri de görünür (yığın ve durum; işlemci payı ölçülemez, "—") |
| **Ağ** | Bağlı Wi-Fi'nin ayrıntıları (sinyal, BSSID, kanal, adres, ağ geçidi, DNS) ve bağlantı testi (ağ geçidi, DNS, internet); çevredeki erişim noktalarının taranması (her BSSID ayrı, kanal, güvenlik) |
| **Ağ Radarı** | Aynı Wi-Fi'deki cihazlar radar ekranında: ad (mDNS, NetBIOS, SSDP), üretici (MAC tablosu SD'de), tür, IP, ping süresi; cihaza ad verme, ping. İsteğe bağlı: 10 dakikada bir arka planda tarar, yeni cihazda LED ve bildirim. Ayrıntılar: [docs/radar.md](../docs/radar.md) |
| **Oda Nöbetçisi** | Kamerasız hareket algılama (deneysel): Wi-Fi CSI ve ışık sensörüyle odayı izler; nöbet kuruluyken hareket ve ışık değişimlerini zamanıyla yazar, LED kırmızı yanar, dönüşte "Sen yokken…" özeti. Ayrıntılar: [docs/nobetci.md](../docs/nobetci.md) |
| **Terminal** | Kendi komut yorumlayıcısı (Linux değil): `help`, `sysinfo`, `memory`, `tasks`, `logs`, `storage`, `apps`, `app launch`, `wifi status/ip/saved/scan/ping/dns/tcp/traceroute/test`, `stop`, `lua list/info/log/remove/stop`, `dev`, `backup`, `restore`, `logs clear`, `version`, `uptime`, `history`, `clear`, `reboot`. USB seri porttan da (115200) çalışır. Ayrıntılar: [docs/terminal.md](../docs/terminal.md) |

**Başlatıcı:** üstte Tümü, Çalışma, Ağ, Eğlence, Sistem sekmeleri (yukarı/aşağı kaydırarak da geçilir).
Simgeye basılı tut: sık kullanılanlara ekle (başa gelir, yeşil nokta), sola / sağa taşı. Sıra ve sık
kullanılanlar web panelinden de düzenlenir.

**Kendi uygulamaların:** SD karttaki `/daxen/uygulamalar/*.lua` dosyaları Uygulamalar ekranında
görünür. Her biri ayrı bir süreç olarak çalışır; `-- arkaplan: evet` diyen uygulama çıkınca da sürer.
İlk açılışta örnekler ve `REHBER.txt` yazılır. Ayrıntılar: [docs/lua.md](../docs/lua.md).

## Çekirdek ve süreçler

Donanım zamanlayıcısı saniyede 1000 kez kesme üretir. Kesme, vakti gelen işi olduğunda çekirdeği
uyandırır; çekirdek o an çalışan düşük öncelikli süreci keser, servisleri öncelik sırasıyla çalıştırır
ve bir sonraki vakte kadar uyur. Böylece satranç motoru düşünürken ya da bir Lua uygulaması uzun bir
hesap yaparken saat, dokunma ve alarmlar donmaz.

| Süreç | Tür | Periyot | İş |
| --- | --- | --- | --- |
| dokunma | servis | 10 ms | Dokunmatik ve BOOT tuşu |
| kabuk | servis | 16 ms | Ekran, pencereler, uygulamanın adımı |
| veri | servis | 50 ms | Buluttan gelen kronometre ve plan |
| saat | servis | 200 ms | Dakika işleri, Pomodoro, gece bakımı |
| ışık | servis | 50 ms | RGB ışık ve ekran parlaklığı |
| ağ | görev, çekirdek 0 | — | Wi-Fi, bulut, hava, güncelleme |
| wifi, tcp/ip | sistem görevi | — | ESP-IDF'in kendi görevleri (yalnızca izlenir) |
| web | görev, çekirdek 1 | — | Aktarım ve hesap sayfası sunucusu, yalnızca o ekran açıkken (üstünde başka ekran açık kalırsa 10 dk istek gelmeyince kapanır) |
| ağ-araç | görev, çekirdek 1 | — | Terminal ağ araçları (ping, dns, tcp, traceroute, test), iş bitince kapanır |
| lua:… | görev, çekirdek 1 | — | Açık (ya da arka plandaki) Lua uygulaması |
| satranç | görev, çekirdek 1 | — | Satranç motoru: DAXEN'in hamlesi, ipucu, analiz; İmkansız'da sen düşünürken de (tahmin) |

Servisler çekirdek görevinde (öncelik 3) çalışır ve ekrana serbestçe çizer. Görevlerin kendi yığını
vardır (öncelik 1), ekrana yalnızca ekran kilidiyle çizer. Sonlandırma işbirliklidir: süreç isteği
görür ve kendisi çıkar, böylece yarım kalan SD yazması ya da tutulan bir kilit olmaz.

Ağır işler (Lua, web sunucusu, ağ aracı, satranç motoru) başlamadan önce bellek
bekçisine sorar: 18 KB taban korunur, aynı anda en çok 3 ağır iş çalışır. Ayrıntı ve sayılar:
[docs/bellek.md](../docs/bellek.md).

**Odak modu** (YKS → Sayaç): Oyunlar açılmaz; 3 saat sonra kendiliğinden biter. Sistem alanında "Odak" görünür.

**Soru sayacı** (YKS → Soru): +1/+5/+10/+20 ve −1 düzeltme; ders seçici (kronometredeki ders varsayılan).
Sayılar NVS'de; her değişiklik birkaç saniye sonra `soru` olayı olarak buluta ve SD'deki kalıcı kayda
gider; telefondaki uygulama İstatistik ekranında "Çözülen soru" olarak gösterir. Çalışma geçmişi SD'deki aylık kalıcı
kayıttaki kronometre oturumlarından hesaplanır (telefonda tutulan süreler dahil değildir).

## Ses

Müzik, **Müzik oturumunda** Bluetooth kulaklıktan çalar (SD karttaki MP3'ler; kulaklık seçimi,
kitaplık, karışık/tekrar, kulaklık tuşları). Aynı oturumda **Odak sesleri** (kartta üretilen beyaz,
pembe, kahverengi gürültü, yağmur, dalga; süreli) ve dokunmatik tuş şeritli **Stylophone** var. İlk geçişte kart müzik yazılımını bu sürümün sayfasından
indirir ve SD'ye saklar. Ayrıntılar: [docs/oturumlar.md](../docs/oturumlar.md).

Müzik kartın hoparlöründen çalmaz. `SPEAK` soketine hoparlör takılırsa Ayarlar → Ekran → Hoparlör'den
açılır: alarm, sayaç ve Pomodoro molası bip sesiyle; kulaklık yokken Stylophone da buradan. Ses yokken yükseltecin girişi (GPIO26) LOW tutulur,
takılı hoparlör vızıldamaz. Pilli saat (DS3231) ve öteki eklentiler: [docs/donanim.md](../docs/donanim.md). Eski müzik modülünün SD'de kalmış olabilecek dosyası
(`/daxen/sys/muzik-*.bin`) artık kullanılmaz; Dosyalar'dan silinebilir.

## İlk yükleme (telefondan, OTG ile)

Önce kartın hangi model olduğuna bak:

| Kart | Yüklenecek dosya |
| --- | --- |
| Tek USB (sadece micro-USB) | `ilk-kurulum-cyd.bin` |
| İki USB (micro-USB **ve** USB-C) | `ilk-kurulum-cyd_st7789.bin` |

1. [Releases](https://github.com/loljpg/calisma-asistan-/releases) sayfasından en yeni
   **fw-v…** sürümündeki doğru dosyayı indir.
2. Play Store'dan **ESPFlash** uygulamasını kur. Kartı telefona bağla, USB iznini ver.
3. Dosyayı seç, adres **0x0**, hız 460800 (olmazsa 115200). Yaz.
4. Bağlanamazsa: kartta **BOOT** tuşunu basılı tut, **RST**'ye bir kez bas, BOOT'u bırak ve
   tekrar dene.

**Kablo:** veri taşıyan bir kablo olmalı. İki USB'li kartın USB-C girişinde gerekli dirençler yok,
bu yüzden **iki ucu USB-C olan kablo çalışmaz**. Telefondan USB-C → micro-USB kablo kullan ya da
USB-C → USB-A OTG çevirici takıp normal kablo bağla. Powerbank'te de USB-A çıkışını kullan.

## İlk açılış

1. **Dokunmatik ayarı:** 9 artının ortasına sırayla dokun, sonra 2 doğrulama noktasına. Sonuçta
   ortalama sapma piksel olarak görünür; yüksekse *Yeniden*. Tırnakla dokunmak daha hassastır.
   BOOT ile atlanabilir; sonradan Ayarlar → Ekran → *Dokunmatiği ayarla*.
2. **Wi-Fi:** kayıtlı ağ yoksa Ayarlar → Wi-Fi kendiliğinden açılır. Ağı seç, şifreyi ekrandaki
   klavyeyle yaz. Eski yazılımda kaydedilmiş ağ otomatik alınır.
3. **Tanıtım turu:** ilk kurulumda bir kez (dokunmatik, Wi-Fi, şehir, vurgu rengi, ipuçları); sonradan
   Görünüm → Tanıtım turu.
4. **Bulut hesabı:** Ayarlar → Bulut hesabı. Alanları ekran klavyesiyle doldurabilir ya da
   *Tarayıcıdan gir*'e basıp telefonda ekrandaki adresi açabilirsin.

**BOOT tuşu:** kısa bas → ekranı kapat / aç (yalnızca görüntü: kulaklık, müzik, odak sesi, sayaç ve
alarm sürer; ekrana çift dokunmak da açar (tek dokunuş açmaz, istemeden uyanmasın), açan dokunuşlar hiçbir şeye
basmaz; alarm çalınca kendiliğinden açılır),
2 saniye → Ayarlar, 6 saniye → Wi-Fi ayarları. Ana ekrana sol üstteki ‹ ya da soldan kaydırarak dönülür.

**Çökme ekranı:** kart bir hatayla yeniden başladıysa bir sonraki açılışta özet ve QR kod çıkar;
telefonla okutup çıkan yazıyı geliştiriciye (Claude'a) gönder.

**Açılışta BOOT** (logo ekranındaki 2 saniye): kısa bas → dokunmatik ayarı, 3 saniye basılı tut →
**kurtarma kipi**. Art arda 3 çökmeden sonra kurtarma kipi kendiliğinden açılır. Seçenekler: normal
başlat, güvenli başlat (Wi-Fi kapalı), PIN'i ve ekran kilidini kaldır, dokunmatik ayarını sıfırla,
önceki yazılıma dön, bütün ayarları sıfırla. Silen ya da değiştiren seçenek ikinci kez seçilince
uygulanır; SD karttaki dosyalara hiçbiri dokunmaz.

**Işık:** yeşil = sayaç çalışıyor, mavi yanıp sönme = 2 dk içinde oturum başlıyor ya da Pomodoro
molası, kırmızı = buluta bağlanamıyor. *Gece ekranı kıs* açıksa ekran 22:00–07:00 arası kısılır (Ayarlar → Ekran).
Otomatik parlaklık ortam ışığına göre ayarlar; sensör ters çalışıyorsa Işık ölçer → *Ters çevir*.

## Güncellemeler

Kart her açılışta, bulut akışı açılmadan önce GitHub'daki en yeni **fw-v…** sürümünü denetler,
varsa indirip kurar. Her gece 04:00–04:30 arasında, kimse kullanmıyorsa kendini yeniden başlatır.
Ayarlar → Güncelleme → *Güncellemeyi denetle* hemen denetler. Yeni sürüm açıldıktan 45 saniye sonra
sağlam sayılır; daha önce çökerse kart eski sürüme döner.

GitHub bağlantılarının sertifikaları kartta gömülü 8 kök sertifikayla doğrulanır
(`certs/ota-roots.pem` → `src/sys/ota_roots.h`, `tools/make_ota_roots.py`). CI her derlemede GitHub'ın
gerçek zincirlerini kartın algoritmasıyla dener (`tools/check_ota_chains.py`); tutmazsa yayın yapılmaz.
Doğrulama kartta başarısız olursa güncelleme kurulmaz ve sebep günlüğe yazılır; SD karttan güncelleme
her zaman çalışır. Kart saati denetlenmez (sertifika tarihleri kartta karşılaştırılmaz).

**SD karttan:** Releases'taki `firmware-cyd_st7789.bin` (ya da `firmware-cyd.bin`) dosyasını kartın
köküne kopyala, cihazı yeniden başlat. Dosya `update.bin` ya da `firmware.bin` adında da olabilir.
Kart yalnızca aynı modelin **daha yeni** sürümünü yükler; işlediği dosyanın sonuna `.yuklendi`,
`.eski` ya da `.bad` ekler. İlk kurulum dosyası SD'den yüklenmez.

## SD kart

Takılı değilse sistem yine çalışır (notlar, fotoğraf ve Lua uygulamaları hariç). FAT32 olmalı.

**Yazı tipleri, logo ve Lua dosyaları SD karttadır** (`/daxen/sys/varlik.bin`, yazılıma gömülü
değil; bellekte yer açmak için). Paket yoksa ya da yazılımın beklediği sürüm değilse kart onu
Wi-Fi'deyken çalıştığı sürümün GitHub sayfasından indirir (açılışta, sonra dakikada bir dener);
indirme sertifika doğrulamalıdır, dosya boyu, sürümü ve CRC32'si tutmazsa kullanılmaz. Paket
inene kadar ya da SD kart yokken ekran yerleşik yazıyla çalışır (ç → c, ğ → g …).

| Klasör | İçerik |
| --- | --- |
| `/calisma/` | Plan önbelleği, internet yokken biriken kayıtlar ve aylık kalıcı kayıt |
| `/daxen/notlar/` | Notlar (`.txt` metin, `.el` el yazısı) |
| `/daxen/kitaplar/` | Okuyucu için `.txt` kitaplar |
| `/daxen/foto/` | Fotoğraflar |
| `/daxen/cizim/` | Çizimler |
| `/daxen/kartlar/` | Kendi bilgi kartı destelerin |
| `/daxen/uygulamalar/` | Lua uygulamaları ve verileri (her uygulamanın günlüğü `veri/<ad>/gunluk.txt`); izinler ilk açılışta sorulur ([docs/lua.md](../docs/lua.md)) |
| `/daxen/sys/` | Sistem dosyaları; `varlik.bin` yazı tipleri, logo, Lua dosyaları; `gunluk.txt` sistem günlüğü (32 KB'ta `gunluk.1.txt`'ye döner) |
| `/daxen/gizli/` | Gizli özelliklerin açıldığı yer ([docs/gizli.md](../docs/gizli.md)) |

## Telefondaki uygulamayla

Plan, tikler ve sayaç bulut üzerinden gider gelir (Firebase): [docs/firebase.md](../docs/firebase.md).
Bu bağlantı Bluetooth kullanmaz (Bluetooth yalnız Müzik ve Klavye oturumlarında).

## Geliştirme notları

- PlatformIO, `espressif32@6.9.0` (Arduino core 2.0.x).
  Ortamlar: `cyd` (ILI9341), `cyd_st7789` ve müzik oturumu için `muzik_cyd`, `muzik_cyd_st7789`;
  PFE 13 için `futbol_…`, elle yazı klavyesi için `klavye_…`.
- `src/main.cpp` açılış ve çekirdek servislerinin kaydı; `src/sys/` sistem katmanı (kalıcı ayarlar,
  SD kart, ağ ve bulut, web sunucusu, ışıklar, sistem hizmetleri, oturumlar);
  `src/os/kernel.h` zamanlayıcı kesmesi ve süreç zamanlayıcı; `src/daxen.h` arayüzü toplar:
  `core/` ortak durum ve yardımcılar, `ui/` tasarım sistemi (renkler, simgeler, bileşenler, klavye),
  `os/` çekirdek ve kabuk (ana ekran, başlatıcı, dokunma), `apps/` uygulamalar. Yeni uygulama: `apps/` altına
  bir `App` tanımı yaz, `os/shell.h` içindeki `AppId` ve `os/registry.h` tablosuna ekle.
- Renkler `ui/theme.h`, simgeler `ui/icons.h` (48'lik ızgarada vektör), logo `tools/make_logo.py`,
  yazı tipleri `tools/make_fonts.py` (Inter, SIL Open Font License 1.1) → `assets/`. Satranç taşları
  `tools/chess_pieces.py` → `src/apps/games/chess_pieces.h` (Chessnut takımı, Alexis Luengas, Apache
  License 2.0: [docs/lisanslar](../docs/lisanslar/chessnut-apache-2.0.txt)). Varlık paketi
  `tools/make_assets.py` (`assets/`, `lua/` → `varlik.bin` ve beklenen sürüm `src/core/varlik.h`;
  `--check` ile denetler); okuma `ui/font.h`, indirme `sys/assets.h`. Lua dosyası, yazı tipi ya da
  logo değişince `make_assets.py` çalıştırılıp `varlik.h` işlenmeli, yoksa CI geçmez. Mağaza
  uygulamaları `lua/magaza/*.lua` (dosya adı en çok 16 bayt; başlıkta `-- aciklama:` satırı).
- Lua 5.4 `lib/lua/` (MIT).
- Dokunmatik: `core/touch.h` (XPT2046, eksen başına 5 ölçümün ortancası), `core/calib.h`
  (9 noktadan en küçük karelerle afin dönüşüm: ölçek, kayma, eksen takası, dönüklük), `os/calibrate.h`.
- **Testler:** `test/host/run.sh test` gerçek kodu bilgisayarda AddressSanitizer ve
  UndefinedBehaviorSanitizer ile derler; birim testlerini (satranç perft, hesap makinesi, kalibrasyon,
  sudoku, Lua, Türkçe metin, çekirdek, ayar geçişleri) ve bütün ekran senaryolarını çalıştırır. GitHub'da her derlemeden
  önce çalışır; geçmezse sürüm çıkmaz. `run.sh preview` ekran görüntülerini `test/host/out/` klasörüne yazar.
- Derleme ve sürüm yayınlama `.github/workflows/firmware.yml` ile GitHub'da yapılır.
