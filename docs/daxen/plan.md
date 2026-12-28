# Daxen: karta geçiş planı (28 Aralık 2026)

Bu dosya tek başına yeter: kod oturumu buradan yapabilir. Kod dalı **dev/daxen** (okunan hali 14a27b8). Kartta hiçbir şey denenmedi; süre ve bellek sayıları ölçüldü denmedikçe hesaptır.

**Durum:** yedi adım yapıldı; kartın bugünkü hali [../daxen.md](../daxen.md). Bu dosya tasarım ve gerekçe olarak durur.
Plandan ayrılan yerler: ölçümler `device/olcum` yerine `kart/olcum`'da; plan ekleme ve silme `device/events` yerine
`device/plan`'da; müzikte ölçüm tutulmaz (müziğe dokunulmadı); oyun köşesindeki kahraman, XP ve kimlik kartı önerildiği gibi
Araçlar'da kalktı; kalın dar yazı tipi eklenmedi.

## Yetki
- Sahibi yapımı ve yayını onayladı (28 Aralık 2026): kod dev/daxen'de yapılır; bitince, testler ve CI yeşilse yeniden sormadan main'e gönderilip yayınlanır. Öbür işler için "yayınla" gene ayrı istenir.
- Yayın notunda kartta neyin denenmediği ve ilk neye bakılacağı yazar.
- Yapay zekâ anahtarını sahibi kartın kendisinde girer. Kimse sohbette istemez; koda, nota, günlüğe, teste, Firebase'e, yedeğe yazılmaz.

## Klasör
| Yol | Ne |
|---|---|
| `kart/golge.bin` | bütün çizimler, karta gidecek tek dosya (138.521 bayt) |
| `kart/BICIM.md` | dosya biçimi, yamalar, palet tabloları |
| `kart/ATOLYE.md` | kare dizileri, sahne mantığı, olaylar, saklananlar |
| `kart/golge_oku.h`, `kart/sina.cpp`, `kart/beklenen-sahneler.png` | başvuru okuyucu, bilgisayar sınaması, beklenen görüntü |
| `kisilik.txt` | Daxen'in kişilik metni (modele gider). `{AD}` yerine kart, ayarlarındaki adı koyar; ad girilmemişse "Usta" yazılır |
| `sayfa/` | deneme sayfasının kaynağı; atölyenin çalışan hali `atolye.js` |
| `zirh/` | çizimleri üreten model: `z.c`, `px.py`, `poz.py`, `uretim.py`. Yeni poz için `poz.py`'ye sayı eklenir |

## Sahibinin kararları
1. Karakterin adı **Daxen**, zırhı **Gölge** (Obsidian Silver): kukuletalı kask, siyah cam yüz, iki dikey ışık, tek omuz ağır zırh, palto. Özgün tasarım; bilinen film, dizi ve oyun karakterlerinden biçim, ad, replik alınmaz. Zırhın altında yalnız koyu siluet, yüz hiç görünmez.
2. **Kartın teması kalır**, yalnız renk paleti biraz değişir.
3. **Ayarların düzeni kalır**, beğeniyor. YKS satırları çıkar, Daxen'in satırları aynı biçimde eklenir.
4. **YKS karttan çıkar, müzik modu hariç.** Kayıtlı veriler silinmez.
5. **Müzik moduna dokunulmaz:** eski kahraman, YKS yazıları, renkler ve pomodoro orada bugünkü gibi. Atölye ve Daxen'in konuşması yalnız Araçlar'da.
6. Atölye ana ekranda eski kahramanın yerinde. Kış, kar topu ve oyuncaklar yok; kaynak yapar.
7. 22:00'de zırhı asıp çıkar, 07:00'de döner. Ayarlardan değişir.
8. Pomodoro başlayınca o da tam odakta çalışır.
9. Kartta akıcı olmayacaksa o kadar animasyona girilmez. Akan şehir ve benzeri zemin yok.
10. Dili sert, iğneleyici; küfre aynı ağızla karşılık verir; hazır cümle yok, her söz o an üretilir.
11. Beyin Gemma 4 (Google'ın ücretsiz ucu), Firebase ortak hafıza.

**Sahibine sorulmamış ya da cevaplanmamış:** kalın dar yazı tipi gelsin mi · oyunların köşesindeki kahraman Araçlar'da ne olsun (öneri: kalksın) · XP ve kimlik kartı (öneri: Araçlar'da kalksın).

## Renkler (`ui/theme.h`, yalnız `#ifndef DX_MUSIC`)
| Sabit | Bugün | Yeni |
|---|---|---|
| C_BG | 050505 | 04060d |
| C_SURF | 151515 | 0d1424 |
| C_SURF2 | 101010 | 090e1a |
| C_PRESS | 222222 | 17233c |
| C_LINE | 30353a | 25365a |
| C_TEXT3 | 555b60 | 566582 |
| C_TEXT2 | 858b91 | 8d9bb8 |
| C_TEXT | c5c9ce | dfe7f6 |
| C_ACC0 (Obsidyen teması) | 7892a5 | 4e92f0 |

Bedeli yok. Görünüm'deki öbür temalar yalnız vurguyu değiştirir, öyle kalır. 16 bite yuvarlamada koyu renkler yeşile ya da mora kayabilir: ekranda bakılıp düzeltilecek.

## Ana ekran (Araçlar)
"YKS'ye N gün" satırı (y 80-99) sıradaki planı ya da "Odak 24:10"u gösterir. YKS kartı (y 134-185) kalkar; y 100-191 atölyenindir. Alt sıra: Notlar, Ayarlar, Uygulamalar ve boşalan yere Daxen (öneri).

## Atölyenin bedeli (hesap)
| Hareket (`ad`) | Kare | En büyük kutu | SD | RAM (tek kare) | Basma, kare başına |
|---|---|---|---|---|---|
| bekleme (`nefes`) | 3 | 30×87 | 3.8 KB | 1.3 KB | 0.8 ms |
| kaynak (`kaynak`) | 3 | 40×85 | 5.0 KB | 1.7 KB | 1.0 ms |
| çekiç (`cekic`) | 3 | 41×86 | 4.9 KB | 1.8 KB | 1.0 ms |
| yürüme (`yuru`) | 8 | 43×86 | 10.3 KB | 1.8 KB | 1.1 ms |
| dönme (`don`) | 1 | 26×86 | 1.1 KB | 1.1 KB | 0.7 ms |
| düşünme (`dusun`) | 2 | 28×87 | 2.4 KB | 1.2 KB | 0.7 ms |
| dinleme (`dinle`) | 2 | 30×87 | 2.5 KB | 1.3 KB | 0.8 ms |
| konuşma (`konus`) | 3 | 43×86 | 5.0 KB | 1.8 KB | 1.1 ms |
| dik dik bakma (`dikdik`) | 1 | 34×86 | 1.4 KB | 1.4 KB | 0.9 ms |
| şarj (`gerin`) | 2 | 44×88 | 3.7 KB | 1.9 KB | 1.1 ms |
| yumruk (`yumruk`) | 1 | 37×92 | 1.7 KB | 1.7 KB | 1.0 ms |
| ambleme bakma (`bak`) | 1 | 30×85 | 1.2 KB | 1.2 KB | 0.7 ms |
| selam (`selam`) | 3 | 45×86 | 5.0 KB | 1.9 KB | 1.1 ms |
| işlem (`islem`) | 2 | 34×87 | 2.9 KB | 1.4 KB | 0.9 ms |
| hata (`hata`) | 3 | 38×86 | 4.4 KB | 1.6 KB | 1.0 ms |
| kapanma (`kapan`) | 3 | 41×85 | 3.9 KB | 1.7 KB | 1.0 ms |
| yuvada durma (`aski`) | 1 | 30×86 | 1.3 KB | 1.3 KB | 0.8 ms |
| siluet yürüyor (`ayuru`) | 8 | 42×84 | 9.3 KB | 1.7 KB | 1.0 ms |
| siluet duruyor (`adur`) | 1 | 28×85 | 1.2 KB | 1.2 KB | 0.7 ms |

- **SD:** hareketler 71 KB, zemin ve yamalar 63 KB. Varlık paketi yaklaşık 135 KB büyür.
- **RAM:** şimdiki 264×52 4 bit tampon (6,9 KB) yeter: basılacak kutu en çok 264×52'lik dilimlerle kurulur. Ek: kare için 2 KB, iki satır tamponu 320 bayt, durum ve olay için birkaç yüz bayt. Eski kahramanın 2,8 KB durağan belleği Araçlar'da boşalır.
- **Flash:** `gun` ve `gece` zemini her karede okunur; YKS çıkıp yer açılırsa ikisi (28,8 KB) flash'a, açılmazsa SD'de kalır ve kutunun satırları okunur.
- **Ekran:** saniyede en çok 8 adım. Benzetimde basılan alan ortalama 4.000 piksel (1,2 ms), yüzde 95'i 14.000'in altında (4,1 ms), en büyüğü 29.440 (8,6 ms; kapanıp açılma ve cam çatlağı). 55 MHz hatta yalnız gönderim süresi; SD okuma ve kurma hariç.
- **SD yoksa:** zemin düz renk, Daxen tek `nefes` karesi (1,3 KB, flash'ta).

### Karttan çıkanlar (dev/daxen 14a27b8, `src/os/hero/`)
Top atma, yakalama, paslaşma ve kahramanı devirme · kar, iz, kar topu, kızak, kardan adam, iglo/çadır · yılbaşı şapkası ve ağacı · salıncak, pota, kamp ateşi, yaprak yığını, çiçekler (`set.h`, `setlife.h`) · engel parkuru, rüzgâr gülüyle süzülme, sekiz rüzgâr kıyafeti (`art.h`) · pomodoro hediyeleri (`gift.h`; yerini büyüyen parça alır) · Uygulamalar'da topuyla gezme · satrançta topla taş devirme (`chess_bowl.h`).
Kalabilir: oda ışığını fark etme, parmağı izleme, yeni Wi-Fi haberi (`sense.h`), yeni karaktere uyarlanır. Karar bekleyen: oyunların köşesinde seyretmesi, XP ve kimlik kartı.

**Bunların hepsi yalnız Araçlar'da çıkar.** `os/hero/` müzik oturumunda da derleniyor: dosya silinmez, Araçlar yolunda yerine atölye derlenir. Aynı kural `apps/yks.h`, `core/deneme.h`, `core/soru.h` için de geçerli.

## Bağlanacak yerler (14a27b8)
| İş | Yer |
|---|---|
| Döngü | `os/home.h`: `heroTick()`, `heroPaintAll()`, `heroShow(HW_...)` çağrıları |
| Dokunma | `os/home.h`: `heroTouch(TE_DOWN/MOVE/UP)`; basılı tutmada ana ekran menüsü atölyenin üstünde açılmasın |
| Odak bitti | `main.cpp`: `heroPomoDone()`. Pomodoro `swRunning && cfg.pomodoro` ile YKS'nin kronometresine bağlı: YKS çıkınca kronometre ve odak ayrı, küçük bir "Odak" uygulaması olarak kalmalı |
| İşlem | `otaProgress` (`sys/net.h`, `sys/fetch.h`, `sys/sdupdate.h`) |
| Kapanma | `sys/services.h` `sysRestart()` |
| Uyku saati | bugün sabit: `os/hero/brain.h` HB1, HM0 |
| Çizim dosyası | `tools/make_assets.py` `entries()`, okuma `ui/font.h` `packFind`/`packRead` (kilit `PackLock`) |
| HTTPS | `sys/net.h` `httpsRequest`, `isGoogleHost` |

## Ayarlar → Daxen (öneri, var olan satır biçimiyle)
Ad · Uyku saati 22:00 · Kalkış 07:00 · Yapay zekâ: "Anahtar kayıtlı" ya da "Anahtar yok" · Konuşmayı sil

## Beyin
| Yol | Hız | Günlük sınır | Bedeli |
| --- | --- | --- | --- |
| **Gemma 4 26B, Google'ın ücretsiz API'si (öneri)** | başka bir sunucuda ölçülen ilk söz 0,3-0,7 sn; Google'ın ücretsiz ucunda ölçülmedi | 14.400 istek, dakikada 30 istek ve 16 bin token (üçüncü taraf, 26-27 Aralık) | Google yazılanları ürün geliştirmede kullanır; sınır garanti değil |
| Gemini 3.5 Flash-Lite (yedek) | ölçülmedi | 500 (üçüncü taraf, 26 Aralık) | aynı |
| Qwen 3.5 2B, telefonda (yalnız yedek) | orta sınıf, 8 GB bellekli bir telefonda 9 token/sn, ilk söz 8,9 sn (askloci.ai ölçümleri, eylül-aralık) | yok | ~100 token'lık cevap ~20 sn (hesap); pil, bellek; uygulama açık kalmalı |
| Cloudflare Workers AI, Gemma 4 26B | ölçülmedi | 10.000 neuron | 1.500 token giriş + 100 çıkışta ~600 cevap (hesap); ayrı hesap ister |
| Groq | hızlı | 100 | sohbete az |

- Sansürsüz model gerekmiyor: iğneleyici dil kişilik metninden geliyor. Küçük sansürsüz modeller telefonda aynı yavaşlıkta kalır.
- Gemma 4'te `systemInstruction` var, düşünme `thinkingConfig.thinkingLevel: "minimal"` ile kapanıyor. Kapatılmazsa bir kullanıcı basit soruda 60 sn üstü bekledi. Cevapta boş `"thought": true` parçası gelebilir, atla.
- Uç: `POST https://generativelanguage.googleapis.com/v1beta/models/gemma-4-26b-a4b-it:generateContent`, başlık `x-goog-api-key`. Kart `*.googleapis.com` sertifikasını zaten doğruluyor (sys/net.h `isGoogleHost`), `httpsRequest`'e yalnız başlık eklemek gerekir.
- İstek küçük kalsın: kişilik ~1.300 token (kısaltılacak) + son 6-8 mesaj + kart satırı < 2.000 token. `maxOutputTokens` sohbette 120, soruda 400.
- Google'ın şartları API'yi "mesleki ya da ticari amaçlı geliştirici" için tarif ediyor; kişisel hobi kullanımı gri.

### Firebase köprüsü
- Spark planında Cloud Functions yok; Firebase kendi başına modele soramaz.
- Firebase AI Logic elendi: 2 Kasım 2026'dan beri App Check zorunlu, ESP32 için kiti yok, Gemma'yı bulutta desteklemiyor.
- Bu yüzden: **kart soruyu doğrudan Google'a sorar, Firebase ortak hafıza olur** (konuşma geçmişi, planlar, ölçümler). Telefona yük binmez, telefon kapalıyken de çalışır.
- Yedek: kart 10 sn cevap alamazsa soruyu `device/ai/soru`'ya yazar; telefon uygulaması o an açıksa Qwen ile cevaplar, modeli 2 dk boş kalınca bellekten atar. İlk sürümde yapma, önce asıl yol otursun.

### Anahtar
- Anahtarın yalnız Gemini API'sine izni olmalı. Yapay zekâ anahtarı Firebase'den ayrı bir projede durur: kota ve erişim karışmaz.
- Anahtar koda, NOTES.md'ye, teste, günlüğe, Firebase'e girmez. Yalnız kartın NVS'i.
- Giriş: Aktarım web sayfasına yeni "Yapay zekâ" kutusu (`/hesap` gibi, 6 haneli kodla). Sayfa http: anahtar yalnız **güvenilen, kapalı bir Wi-Fi'de** girilsin, ortak ağda değil. Kaydedilince yalnız "kayıtlı" yazar, geri göstermez. İkinci yol: SD'ye `anahtar.txt`; kart okur, NVS'e yazar, dosyayı siler.
- `sys/backup.h` Firebase web anahtarını yedeğe yazıyor; bu anahtar yedeğe **girmesin**. `AQ.` ve `AIza` ile başlayanlar kabul.
- CI'ya kontrol: depoda `AIza[0-9A-Za-z_-]{35}` ya da `AQ\.[0-9A-Za-z_-]{20,}` varsa derleme dursun.
- Kart çalınırsa NVS okunabilir: anahtarı AI Studio'dan silmek yeter.

### Kişilik metni
`kisilik.txt`. 21 mesajla **Claude'da** sınandı, Gemma 4'te denenmedi. Deneme sayfasındaki Daxen de Claude ile konuşuyor. Kartta ilk iş aynı mesajları Gemma'ya sorup metni kısaltmak ve ayarlamak: küfür, sıkıcı soru, matematik, plan ekleme, gerçekten kötü bir gün. Sınırları metinde: aile, görünüş, sağlık, din, köken yok; gerçekten kötüyse ciddileşir; sınav ve ders konusunu o açmaz.

## Sınırlar
- **Müzik oturumunda Wi-Fi yok (docs/bellek.md), Daxen orada yok**, eski kahraman bugünkü gibi kalır. Wi-Fi'yi oraya sokma: tıkanma yeni düzeldi.
- Araçlar'da ikinci şifreli bağlantı ister: tek parça 38 KB (`httpsRequest` zaten bakıyor). SD'li boşta 125, en az 65 KB görülmüştü (fw-v164). Yetmezse soru sırasında canlı akış kapansın.
- Flaş: Araçlar 1.936.165 / 1.966.080, ~29 KB boş. Sıra bu yüzden önce YKS'yi çıkarmak: `apps/yks.h` (30 KB kaynak), `core/deneme.h`, `core/soru.h`, ana ekran kartı, dock, "YKS'ye N gün". Müzik modundaki YKS yazısı kalır (müziğe dokunulmaz). Kronometre ve odak sayacı kalsın, adı "Odak" olsun. Kazanç CI'da ölçülsün. Kayıtlı veriler silinmesin.
- Mikrofon yok: kartta ekran klavyesi, hazır dokunuşlar ya da telefondan yazma. Hoparlör yok: ses yalnız Bluetooth'ta, Araçlar'da Bluetooth olmadığı için ilk sürüm sessiz.

## Yapay zekâ uygulaması
Uygulamalar → Daxen: sohbet + soru aynı ekranda. Uzun cevap kaydırılır. Zor matematikte yanılabilir, ekranda küçük "yanılabilir" notu.

## Ortak plan
- Planlar sahibinin takviminde durur. Telefon uygulaması takvimi telefondan okur (READ_CALENDAR), 7 günü `device/ajanda`'ya yazar; kart okur. Arka planda en sık 15 dakikada bir.
- Karttan eklenen `device/events`'e `plan_ekle` olur; telefon takvime yazar (WRITE_CALENDAR).
- Hatırlatmayı kart kendi saatinden verir, sözü model üretir; internet yoksa yalnız plan adı görünür (konuşma değil, bildirim).

## Kart doktoru
- Var olan: `device/status` dakikada bir fw, rssi, heap, minHeap, reset nedeni; `sys/diag.h` çökme özeti (görev, PC, iz).
- Eklenecek `device/olcum`: en büyük boş blok, fps ve en uzun kare, ekran/uygulama adı, Wi-Fi kopma sayısı, son çökme özeti. 5 dakikada bir ve uygulama değişince; son 200 kayıt. Müzikte Wi-Fi yok: SD'ye 60 sn'de bir satır, Araçlar açılınca yollanır.
- Daxen'e yalnız özet gider (ağ adı, IP gitmez). "Neden kasıyor?" → özetle birlikte modele sorulur, "ölçümlere göre" diye cevaplar.
- Gerçek kart testi: Ayarlar → Sistem → Kendini sına. Bellek, SD, Wi-Fi, bulut, ekran hızı, dokunma. Rapor telefon uygulamasında "Paylaş" düğmesiyle çıkar: kod oturumu Firebase'i okuyamaz, rapor herkese açık depoya yazılmaz.

## Yapım sırası (her adım dev/daxen'de ayrı işlem, CI yeşil)
1. **YKS'yi Araçlar'dan çıkar**, kronometre ve odağı koru. Boşalan flash'ı CI'da ölç, yaz. Müzik oturumunun ikili dosyası değişmemeli.
2. **Renkler.** Önizleme görüntüleriyle eskisi ve yenisi yan yana.
3. **`golge.bin` pakete, okuyucu, tek kare.** Bilgisayar testine `sina.cpp`'nin üç sahnesi eklenir.
4. **Atölye:** önce zemin, bekleme, yürüme, kaynak. Kartta ölç. Akıcıysa çekiç, dokunma, odak, gece ve sabah, işlem, hata, kapanma.
5. **Anahtar girişi ve sohbet**, sonra dinleme, düşünme, konuşma hareketleri.
6. **Ortak plan.** 7. **Kart doktoru.**

## Kartta önce ölçülecekler
| Ne | Nasıl | Sınır |
|---|---|---|
| Adım süresi (oku, kur, bas) | `micros()`, ortalama ve en uzun, 2 dakika | en uzun 60 ms; aşarsa saniyede 6 adım |
| SD'den kare okuma | 2 KB tek okuma | 10 ms |
| Boş bellek, en büyük blok | ana ekranda, atölye açık ve kapalı | en büyük blok 38 KB'ın altına inmesin (HTTPS) |
| Dokunma gecikmesi | dokunuştan ilk kareye | 150 ms |
| Koyu renkler | parlaklık %30 ve %100'de atölyenin zemini seçiliyor mu | seçilmiyorsa paletin 1-4. renkleri açılır |
| Yırtılma | cam çatlağında ve yürürken gözle | görünmemeli |
| Gemma ilk söz süresi | 20 soru | ortanca 3 sn'nin altı hedef |

## Kaynaklar
aistudio.google.com/docs/pricing ve /rate-limits (Gemma 4 ücretsiz, veri kullanımı; metin modelleri için sayı yok) · imisofts.com ve freeinference.dev (sınır sayıları) · askloci.ai/speed · ai.google.dev/gemini-api/terms · ai.google.dev/gemma/docs/core/gemma_on_gemini_api · discuss.ai.google.dev/t/138885 · firebase.google.com/pricing, /docs/ai-logic/faq-and-troubleshooting, /docs/projects/api-keys · developers.cloudflare.com/workers-ai/platform/pricing · vercel.com/ai-gateway (Gemma 4 gecikmesi)
