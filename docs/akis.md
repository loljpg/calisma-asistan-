# DAXEN VANE · Telefondan müzik

Dördüncü yazılım (`src/akis/akis_main.cpp`, `DX_AKIS`). SD kartta olmayan bir şarkıyı da dinleyebilmek için: ses
telefondan Wi-Fi ile karta gelir, kart Bluetooth kulaklığa aktarır. Telefon başka katta, ekranı kapalı olabilir;
kartla aynı Wi-Fi'de olması yeter. Telefonda [Müzik Köprüsü](../muzik-kopru) uygulaması çalışır (Android 10+).

```
YouTube Music vb. ─┐
internet radyosu ──┼─ Müzik Köprüsü (telefon) ══ Wi-Fi, UDP ══► kart ── Bluetooth ──► kulaklık
telefondaki dosya ─┘             ▲                                │
                                 └── oynat, atla, ara, seç, sar ──┘
```

## Neden böyle

**Kartın Spotify Connect cihazı olması mümkün değil.** Denenmiş iki açık proje de fazladan bellek (PSRAM) istiyor,
bu kartta (ESP32-WROOM, 320 KB) yok:

- squeezelite-esp32: "WROOM modules DO NOT work" ([proje](https://github.com/sle118/squeezelite-esp32)).
- [cspot](https://github.com/feelfreelinux/cspot): şifreli oturum, Vorbis çözücü ve arabellekler; PSRAM'siz çalışan
  örneği yok.
- Espressif'in ses rehberi, Wi-Fi ile Bluetooth sesi birlikteyken PSRAM öneriyor
  ([rehber](https://docs.espressif.com/projects/esp-adf/en/v1.0/design-guide/design-considerations.html)).

Bu yüzden ağır işi (oturum, şifre, çözme) telefon yapar. Kart yalnız kendi basit kodeğini çözer: 1 saniyelik ses
~20 KB yer tutar.

**Spotify bu yolla da olmaz.** Android, sesi paylaşıp paylaşmamayı uygulamaya bırakır; Spotify kapatıyor, gelen hep
sessizlik olur. Kart bunu "Spotify sesini paylaşmıyor" diye yazar. Bu kısıtlama aşılmaya çalışılmaz. YouTube Music,
Deezer vb. için ses paylaşımı gerçek telefonda henüz denenmedi; paylaşmayan uygulamada aynı uyarı çıkar.

## Kullanım

1. Telefona Müzik Köprüsü'nü kur, **Başlat**'a dokun, izinleri ver (aşağıda).
2. Kartta Uygulamalar → **Müzik** → **Telefondan müzik**. Kart yeniden başlar.
3. Kart "Telefon bağlansın mı?" diye sorar: **Bağla**. Bir kez sorulur.
4. Kulaklık seçilmemişse listeden seç (Müzik oturumundaki seçim ortaktır).

| Ekran | Ne var |
| --- | --- |
| Çalan | Kapak, ad, zamanlı sözler, sarma, oynat/duraklat, atlama. Yana kaydır: atla. Sağ kenar: ses |
| Ara | **Şarkı** (yaz, listeden seç; telefondaki müzik uygulamasında açılır), **Radyo** (lofi ve öteki internet radyoları), **Telefon** (telefondaki dosyalar ve klasörler) |
| Sahne | Müzik oturumundaki sahnelerin bir bölümü |
| Pomodoro | Çalışma ve mola için ayrı kaynak: listede bir satıra **basılı tut** → Çalışma / Mola. Geçişte ses kısılır, yenisi yavaşça açılır |
| Seçenekler | Kulaklık, uyku zamanlayıcısı, söz gecikmesi, telefon eşleşmesi, haftalık özet, Tanı |

Telefonun izinleri: **Ses** (Android çalan müziği almayı buna bağlıyor; mikrofon açılmaz), **Bildirim erişimi** (şarkı
adını okumak ve şarkı açtırmak için; bildirimler okunmaz), **Pil kısıtlaması olmasın**. İsteğe bağlı: **Üstte gösterme**
(kapalı müzik uygulamasını karttan açabilmek için), **Telefondaki müzikler**. Android 13 ve sonrasında, mağaza dışından
kurulan uygulamada Bildirim erişimi soluk çıkabilir: Uygulama bilgisi → sağ üst üç nokta → *Kısıtlanmış ayarlara izin ver*.

Ses paylaşımı izni Android gereği her Başlat'ta yeniden sorulur.

## Bağ (UDP 47833)

Biçim `src/akis/proto.h` ve telefonda `Wire.java`; ikisi birlikte değişir (sürüm baytı).

- **Bulma:** telefon saniyede bir yerel ağa "merhaba" yayınlar, kart da bağlı değilken 2 sn'de bir "buradayım" der.
- **Eşleşme:** kart ekranda sorar, "Bağla" denince rastgele 32 bit anahtar verir. Anahtarı bilmeyen paket atılır.
  Ses ve komutlar şifrelenmez: aynı Wi-Fi'deki biri dinleyebilir.
- **Neden UDP:** hazır kitaplıkta TCP penceresi 5,7 KB'ta sabit. Radyo Bluetooth'la paylaşılırken gidiş dönüş
  100–200 ms'yi bulur; o pencere sese yetmez. Burada pencere ses halkasının kendisidir: kart hangi paketlerin geldiğini
  söyler (`f`), telefon yalnız eksiği yeniden yollar.
- **Kendini ayarlama:** ses kesilirse kalite bir basamak iner (255 → 213 → 172 → 138 kbps), 40 sn sorunsuzsa çıkar.
  Kulaklığın saati telefonunkinden biraz farklı yürür; telefon sesi en çok ‰2 hızlandırıp yavaşlatarak dengeler.
- Kart ya da uygulama yeniden başlarsa akış kendiliğinden toparlanır.

## Kodek (`src/akis/codec.h`, `Encoder.java`)

44,1 kHz stereo, 256 örneklik çerçeve (5,8 ms), MDCT, 21 bant, Rice kodlama. Hazır kodekler yerine özel yazıldı: çözücü
~6 KB bellek ister, tablolar flaştadır. Bilgisayarda sinyal/gürültü 156 kbps'te 20,7 dB, 220 kbps'te 22 dB.

## Bellek

Wi-Fi ve Bluetooth aynı anda açıkken yer dar; bu yüzden ayrı yazılım: SD, MP3 çözücü, uygulamalar yok, yazı tipleri
flaşta. Ses halkası kalan yere göre 8–24 paket (≈0,4–1,3 sn), önce komut belleğinden (IRAM) alınır. Wi-Fi uykusu açık kalmak
zorunda (Bluetooth'la birlikte kapatılırsa sürücü durur). Sayılar: [bellek.md](bellek.md).

## İnternet kaynakları (telefon sorar)

| Ne | Nereden | Giden |
| --- | --- | --- |
| Şarkı arama | iTunes arama servisi, olmazsa LRCLIB | yazdığın arama |
| Sözler | [LRCLIB](https://lrclib.net), açık söz arşivi | şarkı adı, sanatçı |
| Radyolar | [Radio Browser](https://www.radio-browser.info), açık radyo dizini | arama yazısı |

Şarkının sesi bu servislerden alınmaz: şarkıyı telefondaki müzik uygulaması, kendi hesabınla çalar.

## Testler (kart ve telefon gerekmez)

- `test/host/akis_host.cpp`, `AkisKopru.java`: telefonun kodlayıcısı ve göndericisi, kartın çözücüsüne karşı, gerçek
  UDP ile; %10 kayıp ve 40 ms gecikmede kesintisiz.
- `test/host/akis_ui.cpp`: bütün ekranlar, sahte telefon; `kopru` kipinde telefonun gerçek konuşma katmanı (`Core.java`)
  kartın gerçek koduyla: eşleşme, şarkı bilgisi, kapak, söz, liste, seçme, duraklatma, iki tarafın yeniden başlaması.
- `muzik-kopru/app/src/test`: uygulamanın kendisi, sahte kart ve sahte müzik uygulamasıyla (Robolectric).

**Kartta ve telefonda henüz denenmedi:** Wi-Fi ile Bluetooth birlikteyken ses kesilip kesilmediği, boş bellek,
YouTube Music'in ses paylaşımı ve arama komutu, ekran kapalıyken saatler süren çalışma. Sorun olursa kartta Seçenekler →
**Tanı**, telefonda **Tanı** (yazıya dokununca paylaşılır).
