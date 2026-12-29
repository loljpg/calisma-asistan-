# Daxen

Araçlar oturumunun ana ekranında yaşayan zırhlı karakter ve atölyesi. Kendi işini yapar, dokununca karşılık
verir, istersen konuşur. Tasarım ve gerekçeler: [daxen/plan.md](daxen/plan.md); çizimlerin biçimi ve sahne
mantığı: `docs/daxen/kart/`. Müzik oturumunda yoktur, orada eski kahraman sürer ([kahraman.md](kahraman.md)).

**Kartta denenmedi.** Aşağıdaki süre ve bellek sayıları bilgisayardaki testlerden ya da hesaptan. Kartta ilk iş:
Ayarlar → Sistem → **Kendini sına**.

## Atölye

| Ne zaman | Ne yapar |
| --- | --- |
| Gündüz | Kaynak, çekiç, ambleme bakma, dolaşma; sırayla. Tezgâhtaki parça iş ilerledikçe büyür |
| 22:00 | Zırhı yuvasına asar, siluet olarak çıkıp gider, lamba söner. 07:00'de döner. İki saat de Ayarlar → Daxen'den değişir |
| Pomodoro sürerken | O da ara vermeden çalışır; gece de |
| Bir odak bitince | Duvardaki amblemde bir tüy yanar (8 tüy, sonra baştan) |
| Güncelleme inerken | Duvarda ilerleme çubuğu |
| Wi-Fi koparsa, SD çıkarsa, cevap gelmezse | Işıkları titrer, eğilir; aynı neden 10 dakikada bir |
| Yeniden başlatırken | Işıkları söner (~2 sn) |

Dokun: işini bırakıp sana bakar. Art arda üç dokunuş ya da basılı tutup bırakma: ekrana yumruk, cam çatlar; ne kadar
tutarsan o kadar büyük. Alttaki bilgi satırı süren odağı, güncellemeyi ya da 7 gün içindeki ilk planı gösterir.

SD kart ya da varlık paketi yoksa atölye durağan kalır, Daxen tek karede durur; kartın geri kalanı etkilenmez.

## Konuşma

Uygulamalar → **Daxen** ya da alt çubuk. Yazarsın, dinler, düşünür, konuşur. Kart da birkaç olayda söz ister: yumruk,
gece dokunuşu, biten odak, uzun kopmadan sonra gelen Wi-Fi, çıkan SD, yeni sürüm, çökme, plan vakti. Olaylarda ve hatalarda
hazır cümle yoktur: söz o an üretilir, internet ya da anahtar yoksa susar.

- Soru karttan doğrudan Google'a gider: `gemma-4-26b-a4b-it`, olmazsa `gemini-3.5-flash-lite`. İkisi de ücretsiz uçta;
  sınırları garanti değil. **Google ücretsiz uçta yazılanları ürün geliştirmede kullanabilir:** şifre, kart numarası yazma.
- Cevap gelmezse nedeni yazılır: "Google geç kaldı" (20 saniyede yanıt yok), "Bağlantı koptu (kod)", "Google'a bağlanılamadı",
  "Bellek yetmedi". Bağlanamayınca ya da kopunca aynı model bir kez daha denenir; geç kalınca, 429, 5xx ve boş cevapta yedek
  modele geçilir. Bir soruda en çok 3 deneme, ilkinden 30 saniye sonra yenisi başlamaz.
- Her deneme günlüğe yazılır: sonuç, süre, model, Wi-Fi gücü (dBm), sorunun ağ görevini beklediği süre. Açılıştan beri sayılar
  ölçüm özetinde: "Google denemeleri: 12 tamam, 2 geç, 1 koptu".
- Cevap en çok 300 parça (olaylarda 120).
- Giden: kişilik ve komut metni (`src/core/kisilik.h`), son 8 mesaj, tarih ve saat, bugünden sonraki planlar, bitmemiş ilk 8
  yapılacak, çalıştırdığı komutların çıktısı. Kartın kendisi
  sorulunca ("neden kasıyor?") son ölçümlerin özeti. Ağ adı ve IP gitmez.
- Son 24 mesaj SD'de (`/daxen/sys/sohbet.txt`) ve senin Firebase'inde (`kart/sohbet`) durur. *Konuşmayı sil* ikisini de siler.
- Yanılabilir; ekranda da yazar. Kişilik metni Gemma ile denenmedi, yalnız başka bir modelle denendi.

### Elleri

Daxen kartın [terminalini](terminal.md) kullanır: "sabah yediye alarm kur", "fatura işini bitirdim", "dolar kaç", "internet
neden yavaş" deyince komutu kendisi çalıştırır. Çalışan komut ve sonucunun ilk satırı sohbette görünür; Terminal'de `son`
düğmesiyle de bulunur.

- **Ne yapabilir:** tablodaki bütün komutlar. Alarm, sayaç, odak, yapılacaklar, planlar, not yazma, parlaklık, tema, hava,
  piyasa, uygulama açma, ölçümler, günlük, Wi-Fi ve ağ testleri. Listede olmayan hiçbir şey çalışmaz.
- **Önce ekranda sorar:** not okuma, yedek alma, bir adrese ping/DNS/TCP/traceroute ve ilk ağ aracı. Cevap verilmezse bir
  dakikada vazgeçer.
- **Geçemediği:** yeniden başlatma, geri yükleme, günlük silme ve uygulama kaldırma kartın kendi onay penceresini açar;
  geliştirici komutları PIN ister. İkisine de yalnız sen basarsın.
- **Kendiliğinden iş yapmaz:** komutlar yalnız sen yazınca çalışır. Kartın kendi olaylarında (yumruk, plan vakti) kapalıdır.
- **Sınır:** bir cevapta en çok 3 komut, çıktılar modele en çok 3 kez döner. Her dönüş ücretsiz sınırdan bir istek yer.
- **Google'a giden çıktı:** ağ adları, e-posta, IP, MAC ve anahtara benzeyen uzun diziler silinmiş olarak, komut başına en
  çok 600 bayt. Yazdığın iş, plan ve alarm adları olduğu gibi gider.

### Claude ile yazışma

- **Claude → kart:** Claude'un bıraktığı not sohbete "Claude: …" diye, bildirimlere de düşer; Daxen meşgulse ya da oyundaysan
  bekler. Aynı not bir kez gösterilir, kart yeniden açılsa da. Anahtar ve internet varsa Daxen notu kendi ağzıyla söyler;
  bunun için not da Google'a gider. Yoksa yalnız not görünür.
- **Not iş yaptıramaz:** Daxen'in nota verdiği cevaptan komut çalışmaz, plan eklenmez, silinmez. Notta istenen bir şeyi
  yapmasını istersen Daxen'e kendin yaz.
- **Kart → Claude:** Daxen kartta bir eksik ya da hata yakalarsa ya da sen istersen sohbete "Claude'a: …" satırı yazar.
  Satır sana da görünür; Claude onu Firebase'deki konuşma kopyasından okur.
- Yolun geri kalanı kartın dışında: "Daxen" takvimi ve hesabındaki betik. Veri biçimi [firebase.md](firebase.md)'de.

### Anahtar

Ayarlar → Daxen → **Yapay zekâ**. Anahtar Google AI Studio'dan alınır. Üç giriş yolu:

1. Kartın klavyesi.
2. Telefonun tarayıcısı: karttaki adres (`/zeka`) ve 6 haneli kod. Sayfa şifresizdir, yalnız kendi ağında gir.
3. SD kartın köküne `anahtar.txt`; kart okur ve dosyayı siler.

Anahtar yalnız kartın kalıcı belleğinde (NVS) durur: geri gösterilmez, günlüğe, yedeğe, Firebase'e yazılmaz. Kart
kaybolursa AI Studio'dan silmek yeter. CI, depoda anahtara benzeyen bir şey görürse derlemeyi durdurur.
Anahtar yokken atölye, planlar ve hatırlatmalar eskisi gibi çalışır.

## Planlar

Daxen'e söyle ("yarın 18:30 dişçi") ya da sohbette **Planlar → Plan ekle**. Vakti gelince kart kendi saatinden
bildirim verir, ses ve ışıkla; internet gerekmez.

**Telefon olmadan:** planlar ve yapılacaklar kartta durur. Bugünün listesi vakti geçenlerle birlikte görünür; plana dokun,
**Bitti** de (hatırlatmaz, ana ekranda sıradaki diye durmaz) ya da sil. Yandaki **Yapılacaklar** düğmesi listeyi açar.
İnternet yokken başlıkta "çevrimdışı, planlar çalışıyor" yazar: Daxen konuşamaz, elle ekleme ve hatırlatma sürer.
"Bitti" işareti yalnız kartta durur, telefonun takvimi değişmez.

Telefonun takvimiyle ortak kullanmak için telefon uygulamasında Ayarlar → **Daxen ve takvim** açılır (kapalı gelir, takvim
izni ister). O zaman:

- Takvimin 7 günü karta gelir; bunlar 10 dakika önceden hatırlatılır.
- Karttan eklenen plan takvime yazılır, karttan silinince takvimden de silinir.
- Takvimde doğrudan açılmış bir plan karttan silinemez.
- Uygulama kapalıyken Android en sık 15 dakikada bir eşitler.

Google Takvim'le telefonsuz eşitleme henüz yok: hesabında bir kez kurulum ister, sonraki bir sürümün işi.

## Kart doktoru

Kart 5 dakikada bir ve uygulama değişince bir satır ölçüm tutar: boş bellek, en büyük parça, saniyedeki tur, en uzun
kare, Wi-Fi gücü ve kopmaları, açık uygulama. Son 200 satır senin Firebase'inde (`kart/olcum`).

**Ayarlar → Sistem → Kendini sına** üç noktaya dokunmanı ister, sonra belleği, SD'yi, Wi-Fi'yi, bulutu ve ekranı dener:

| Satır | İyi sayılan |
| --- | --- |
| Dokunma | en çok 14 piksel sapma |
| Bellek | en büyük parça 38 KB ve üstü (şifreli bağlantı bunu ister) |
| SD kart | en az 40 KB/sn yazma, 2 KB'lık kare okuması 10 ms'nin altında |
| Wi-Fi | -70 dBm ve üstü |
| Bulut | 5 saniyenin altında yanıt |
| Ekran | tam ekran 40 ms'nin, atölyenin en uzun adımı 60 ms'nin altında |

Rapor SD'ye (`/daxen/sys/sina.txt`) ve buluta yazılır. Telefon uygulamasında Ayarlar → **Kart raporu → Paylaş** raporu ve
son ölçümleri düz metin olarak verir.

## SD kart ve kayıtlar

Notlar, el yazısı, çizimler ve gönderilecek kayıtların kuyruğu önce geçici dosyaya bütünüyle yazılır, boyu denetlenir, sonra
eskisinin yerine geçer (`src/core/sdyaz.h`). Kart dolarsa, çıkarsa ya da elektrik giderse eskisi durur.

- Kaydedilemeyen not ya da çizim kapanmaz: "Nota dön" ya da "Kaydetmeden çık". Uygulamadan çıkarsan bellekte bekler (kart kapanırsa
  gider), Notlar'ı açınca karşına gelir.
- Kuyruk yenilenemezse gönderilenler yalnız bellekte işaretlenir. Dolu karta yazılamayan kayıt NVS'ye düşer (en çok 40) ve oradan gider.
- **Kart çalışırken çıkarsa** birkaç saniyede "SD kart çıktı" der, yerleşik yazı tipine döner (Türkçe harfler sadeleşir). Geri
  takınca 10-20 saniyede kendiliğinden sürer, bekleyen kayıtlar ve not karta yazılır. O arada en çok bir saniyelik iki duraklama olur.
- **Açılışta kart yoksa** sonradan takılan kart kullanılmaz, "yeniden başlat" der: bağlamak tek parça ~27 KB ister ve şifreli
  bağlantının belleğini böler.
- Müzik oturumu eski kayıt yolunu kullanır; notlar orada hâlâ doğrudan yazılır.

## Araçlar'dan çıkanlar

YKS (plan, soru sayacı, denemeler, geri sayım) ve eski kahraman Araçlar'da yok; ikisi de müzik oturumunda duruyor.
**Kayıtlar silinmedi:** NVS'de, SD'de ve bulutta. Kronometre, Pomodoro ve odak modu ayrı uygulama oldu: **Odak**. İkinci
odağın 25 dakikadan kısa sürmesi de düzeldi. Mağaza'daki Deneme uygulaması kalktı; SD'de kurulu olan silinmez.

## Kod

| Dosya | İş |
| --- | --- |
| `src/os/atolye.h`, `golge_veri.h` | Sahne ve çizici; zemin ve yamalar flaşta (8×4'lük ortak karolar, 65 KB yerine 26 KB), kareler varlık paketinde |
| `src/os/atolye_is.h` | Ne yapacağının sırası, dokunma, olaylar |
| `src/os/soz.h`, `src/apps/daxen.h` | Sözü isteme ve yerine koyma, komutları çalıştırma; sohbet ve plan ekranları |
| `src/apps/komut.h`, `terminal.h`, `src/core/cmd.h` | Gündelik komutlar, komut tablosu, yorumlayıcı |
| `src/core/zeka.h`, `kisilik.h`, `src/sys/zeka.h` | İstek ve cevap (saf), kişilik metni, ağ işleri; Claude'un notu (`cl…`) |
| `src/core/ajanda.h` | Planlar, hatırlatma, telefonla eşleşme |
| `src/core/doktor.h`, `src/os/doktor.h` | Ölçümler ve Kendini sına |
| `src/apps/settings_daxen.h`, `src/apps/odak.h` | Ayar satırları; Odak uygulaması |
| `app/native/java/…/{Takvim,Esitle,DaxenPlugin}.java` | Telefonun takvimi |
| `tools/make_assets.py` | `assets/golge/golge.bin` → varlık paketi ve `golge_veri.h` |

Hepsi `DX_DAXEN` altındadır; müzik yazılımının kodu değişmez. Çizim: saniyede 8 adım, yalnız değişen kutular, var olan
264×52'lik ara bellekte kurulup basılır. Benzetimde adım başına ortalama ~2.400 piksel, %95'i ~4.100'ün altında.
Testler: `test/host/daxen_host.cpp`, `daxen_soz.h`, `daxen_el.h`, `daxen_not.h`, `daxen_ag.h`
(yeniden deneme), `daxen_sd.h` (dolu, açılamayan, çıkan kart; her adımda kesilen elektrik); telefon tarafı `app/tests/takvim.test.mjs`.
