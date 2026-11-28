# Piyasa

**Piyasa** uygulaması hava durumu gibi tek bakışta piyasayı gösterir: döviz, altın, borsa
endeksleri, kripto ve TEFAS fonları. Her kalemde fiyat, günlük değişim (yeşil artış, kırmızı düşüş),
gün içi eğri (fonlarda son bir ay), en düşük ve en yüksek değer görünür.

| Sekme | Kalemler | Kaynak |
| --- | --- | --- |
| Döviz | Dolar, Euro, Sterlin (TL), Euro/Dolar | Yahoo Finance |
| Altın | Gram altın (hesaplanan), ons altın, gümüş (ons) | Yahoo Finance |
| Borsa | BIST 100, BIST 30, S&P 500, Nasdaq, DAX | Yahoo Finance |
| Kripto | Bitcoin, Ethereum, Solana (USD ve TL karşılığı) | Binance |
| Fonlar | Takip ettiğin fonlar (en çok 5, ilk açılışta HVT); TEFAS'ta son 1 ayın ve son 1 yılın en iyi 5 fonu | TEFAS |

- **Gram altın** has altındır: ons (USD) × dolar kuru ÷ 31,1035. Kuyumcu fiyatı işçilik ve alış-satış
  farkıyla bundan ayrılır. Yahoo spot ons vermezse COMEX vadeli fiyatı kullanılır; ekranda "Vadeli"
  yazar. Gümüş her zaman vadelidir.
- **BIST** verisi 15 dakika gecikmelidir. Piyasa kapalıyken "Kapalı · son 18:10" yazar.
- **Fonlar:** fiyat, günlük değişim (TEFAS günde bir kez, akşam yayımlar), son bir ayın eğrisi,
  1 ay ve 1 yıl getirisi, kategori sırası. **En iyiler** listesine yalnızca herkesin alabildiği
  fonlar girer: serbest fonlar (nitelikli yatırımcıya) ve veri hatası olanlar (bir dönemde -%90 ya da
  %1000 üstü; pay bölünmesinde TEFAS böyle gösteriyor) dışarıda. Getiriler geçmişe dönüktür,
  ekranda yatırım önerisi yoktur.
- **Fon ekleme:** sağ üstteki liste simgesi ya da Fonlarım'daki "Fon ekle" satırı (TEFAS kodu, ör.
  HVT). En iyiler listesinde bir fona dokunup kahramana dokununca "Fonlarıma ekle" çıkar.

Hesap, şifre ya da kişisel bilgi hiçbir yerde yoktur; yalnızca herkese açık fiyatlar okunur.
Aracı kurum hesabı (ör. Midas) bağlanmaz: kartta şifreli olmayan bellekte hesap bilgisi tutulmaz.

## Veri nasıl gelir

```
Yahoo Finance ─┐
Binance ───────┼─► geçit (Vercel, Frankfurt) ──► telefon ──Bluetooth──► kart
TEFAS ─────────┘   gateway/piyasa                  └──── ya da Wi-Fi'den doğrudan (şifreli) ──► kart
```

- **Telefon bağlıysa** kart `p` iletisiyle sorar, telefon geçitten alır ve yanıtı olduğu gibi `P`
  ile yollar ([bluetooth.md](bluetooth.md)). Kart şifreli bağlantı açmaz, bellek harcamaz.
  Telefon 25 sn içinde yanıt vermezse bir kez daha sorulur; iki kez yanıt gelmezse (eski telefon
  uygulaması) Wi-Fi denenir.
- **Telefon yoksa** ağ görevi Wi-Fi'den şifreli bağlantıyla sorar (`sys/net.h`, `mkNetPump`).
  Bluetooth açıkken (telefon bağlı olmasa da) bellek buna çoğu zaman yetmez: ekranda "Bellek
  yetmedi" yazar. Telefon kullanmıyorsan **Ayarlar → Bluetooth → Bluetooth** anahtarını kapat;
  kart yeniden başlar, Bluetooth hiç başlamaz ve ona ayrılan bellek öteki işlere kalır
  ([bellek.md](bellek.md)).
  Şifreli bağlantı ~40 KB ister: bulutun canlı akışı açıksa ve en büyük boş blok 40 KB'tan küçükse
  akış kapatılır, döngünün sonraki turunda kendiliğinden yeniden bağlanır. Kıyas testi, web sunucusu
  ya da ağ aracı belleği tutuyorsa sorulmaz. Sunucu sertifikası doğrulanır: `*.vercel.app` bugün
  Google Trust Services'ten (WR1 → GTS Root R1), kart Firebase'deki Google kökleriyle doğrular;
  bağlanamazsa sonraki denemede güncellemenin kökleriyle (ISRG, Vercel'in eski sağlayıcısı Let's
  Encrypt) dener. CI her derlemede geçidin gerçek zincirini kartın kökleriyle dener.
- **Ne zaman:** ekran açılınca hemen, açıkken 3 dakikada bir; ekran bu açılışta bir kez açıldıysa
  arka planda 30 dakikada bir de (hiç açılmadıysa kart hiç sormaz). Başarısız
  olursa ekran açıkken 30 sn, kapalıyken 2 dk sonra yeniden. Yenile düğmesi en sık 5 sn'de bir sorar.
- **Saklama:** son yanıt SD'de `/daxen/piyasa.txt` (SD yoksa bellekte, ~4 KB). Ekran açıkken
  ayrıştırılmış hali ~5 KB tutar, kapanınca bırakır.

## Geçit (gateway/piyasa)

Vercel'de `daxen-piyasa` projesi, işlev bölgesi `fra1` (Binance ABD'den erişimi kısıtlıyor).
Adres: `https://daxen-piyasa-sn-1cd0.vercel.app/api/piyasa?fon=HVT,TTE` (en çok 6 fon).

- Kaynaklar paralel sorulur; biri düşerse ötekiler gelir, düşen `E` satırında yazar.
- Önbellek: CDN 2 dk (`s-maxage=120`, sonra 10 dk eskiyi verip arkada yeniler). İşlev belleğinde
  Yahoo 1 dk, Binance 30 sn, TEFAS fon fiyatı 1 saat, fon getirileri 3 saat tutulur; kaynak hata
  verirse 24 saate kadar eski değer kullanılır (TEFAS birkaç istekten sonra 45 sn bekletiyor).
- TEFAS 2026'da yeni siteye geçti: eski `/api/DB/BindHistoryInfo` "Method not found" (ERR-006)
  döndürüyor. Geçit yenilerini kullanır: `POST /api/funds/fonFiyatBilgiGetir`
  (`{fonKodu, dil, periyod: 1}`: son bir ayın günlük fiyatları) ve
  `POST /api/funds/fonGetiriBazliBilgiGetir` (TEFAS'ta işlem gören ~1.080 fonun dönem getirileri,
  tek çağrı). İkisi de resmi olarak belgelenmemiştir; değişirse geçit güncellenir, kartın
  yazılımı değişmez.
- Testler: `cd gateway/piyasa && npm test` (CI her derlemede çalıştırır).
- Yayın: dosyalar Vercel'e doğrudan yüklenir (Git bağlantısı yok). Projenin koruması yalnızca
  önizlemelerde açıktır; üretim adresi herkese açıktır (veri zaten herkese açık).

## Biçim (DXP 1)

UTF-8 düz metin, satır sonu `\n`, alanlar sekmeyle ayrılır. Ayrıştırıcı: `core/marketcalc.h`
(bilgisayarda sınanır), üreten: `gateway/piyasa/lib/piyasa.js`.

```
DXP   1   <unix sn>
G     <grup>   <başlık>                     doviz, altin, borsa, kripto, fonum, enfon1a, enfon1y
I     <kod> <ad> <fiyat> <değişim %> <birim> <eğri süresi> <eğri> <ekler>
E     <kaynak> <hata>
```

- `fiyat` noktalı ondalık, büyüklüğe göre 2–6 hane; en iyi fonlarda boş (yalnızca getiri).
- `değişim` yüzde; `ekler`'de `g=1A`/`1Y` varsa bu dönemin getirisidir, yoksa günlük.
- `birim`: `TL`, `$` ya da boş (endeks puanı). `eğri süresi`: `1G` gün içi, `1A` son bir ay.
- `eğri`: en çok 32 nokta, her biri `0-9A-Za-z-_` alfabesinde 0..63 (en düşükten en yükseğe).
- `ekler` (`a=b;c=d`): `lo`/`hi` eğrinin en düşük/en yüksek değeri, `t` fiyatın zamanı (unix sn),
  `k=1` piyasa kapalı, `v=1` vadeli fiyat, `h=1` hesaplanan, `gec` gecikme (dk), `tl` TL karşılığı,
  `1A`/`1Y`/`YB` dönem getirileri, `tur` fon türü, `r` risk (1–7), `sira` kategori sırası (`1/86`).
