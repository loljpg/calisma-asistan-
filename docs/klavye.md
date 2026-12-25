# Elle yazı klavyesi

Kartın ekranına parmakla (ya da kalemle) çizilen harf, tablette ya da telefonda klavye yazısı olur. Kart sıradan
bir Bluetooth klavye olarak görünür: tablete uygulama kurmak gerekmez, yazı imlecin olduğu her yere gider.

Ayrı bir oturumdur (`src/klavye/klavye_main.cpp`, `DX_KLAVYE`): Bluetooth yığını Araçlar'a sığmaz. Müzik ve PFE 13
gibi boştaki güncelleme yuvasından açılır ([oturumlar.md](oturumlar.md)); orada Wi-Fi kapalıdır.

## Nasıl kullanılır

1. Kartta Uygulamalar → **Klavye** → "Klavyeyi aç". İlk seferde yazılımı iner (`oturum-klavye-<model>.bin`, ~1 MB,
   Wi-Fi gerekir) ve SD karta saklanır; sonra internetsiz açılır. Kart yeniden başlar.
2. Tablette ya da telefonda Bluetooth ayarını aç, **DAXEN Klavye**'ye dokun ve eşleştir. Kod sorulmaz.
3. **Klavye düzenini Türkçe yap** (bir kez). Bluetooth klavye harf değil tuş yollar; harfe tablet çevirir. Düzen
   seçilmezse ç yerine nokta, ş yerine noktalı virgül çıkar.
   - Android: Ayarlar'da "Fiziksel klavye" (genelde Sistem → Diller ve giriş ya da Genel yönetim) → DAXEN Klavye →
     **Türkçe**. "Türkçe F" değil.
   - iPad: Ayarlar → Genel → Klavye → Donanım Klavyesi → Türkçe (Q).
   Kart bağlıyken tabletin kendi ekran klavyesi gizlenir (her Bluetooth klavyede olduğu gibi); Android'de aynı sayfadaki
   "ekran klavyesini göster" ile geri gelir.
4. Kartta sağ üstteki menü → **Düzeni dene**: tablete "çğıöşü ÇĞİÖŞÜ .,?" yollar. Aynısı çıktıysa düzen doğrudur.
   Tabletin düzeni değiştirilemiyorsa menüden "Tabletteki düzen: İngilizce" seçilir; o zaman ç, ş yerine c, s gider.

Yazarken:

- İki kutu var. Bir harfi birine, sonrakini ötekine yaz: öteki kutuya geçince önceki harf hemen yollanır, beklemen
  gerekmez. Tek kutuda yazarsan harf kısa bir bekleyişten sonra gider (menü → Harf bitince bekleme: Hızlı 0,45 /
  Normal 0,7 / Yavaş 1,1 sn).
- Yollanan harf üstte görünür. Altındaki sırada öteki olasılıklar durur: yanlışsa doğrusuna dokun. Tabletteki harf
  silinip doğrusu yazılır ve kart o yazılışını öğrenir.
- Noktayı ya da çengeli geç koyduysan sorun değil: harf gittikten sonra da aynı kutuya eklersen ı → i, s → ş olur.
- İki kutuyu boydan boya geçen çizgi: sağa **boşluk**, sola **sil**. Aynı işler alttaki tuşlarda da var; "sil"i basılı
  tutunca silmeye devam eder.
- **^** bir sonraki harfi büyük yapar, çift dokunuş kilitler. Menüden "Cümle başı büyük" açılabilir.
- **123** rakam kipi: kutuya rakam çizilir. **.,?!** noktalama, simgeler, oklar, Tab ve Esc. Harf kipinde alta konan
  küçük nokta ve virgül, üste konan kesme işareti de tanınır.
- Menü → **Yazını öğret**: harfi seçip üç kez yaz. Tanıma en çok bununla iyileşir. Harf başına en çok 5 örnek tutulur.
- Birden çok cihaz: menü → Bağlantı → "Başka cihaza geç" bağlı olanı bırakır ve 45 sn geri almaz.
- Bağlanmıyorsa ya da bağlı görünüp yazmıyorsa: kartta Bağlantı → "Eşleşmeleri sil", tablette DAXEN Klavye'yi unut, yeniden
  eşleştir. İkisinden yalnız birini silmek yetmez.
- Çıkış: menü → "Araçlar'a dön" ya da BOOT tuşuna 2 sn bas. Kart kapanıp açılırsa Araçlar'la açılır.

3 dakika dokunulmazsa ekran kısılır; ilk dokunuş yalnız ekranı açar.

## Ne kadar doğru

Sayılar bilgisayarda, kartla aynı kodla ve ağın eğitimde hiç görmediği yazılarla ölçüldü (MathWriting, ayar için
kullanılmayan yarısı; ç ş ğ ü ö işaretleri benzetim). **Kartın ekranında, gerçek parmakla ölçülmedi.**

| Ölçüm | İlk tahmin doğru | İlk üçte |
| --- | --- | --- |
| Türkçe kelimeler içinde küçük harf | %88 | %97 |
| Aynısı, dokunma 2,5 piksel titrerse | %86 | |
| Tek başına küçük harf (kelime yok, 26 harf eşit ağırlıkta) | %80 | %92 |
| Tek rakam | %91 | %97 |
| Kelimeler, yanlışlar düzeltilerek ~500 harf yazıldıktan sonra (24 yazı benzetimi) | %96 (en kötüsü %90) | |

En çok karışanlar: r–v, n–h, ı–l, e–l, e–a. **j, q, w, x** ilk tahminde çoğu kez çıkmaz (Türkçede seyrek ya da yok): bir kez
aday sırasından seçince ya da "Yazını öğret"ten iki örnek verince düzelir (benzetimde öğretilmiş j %72).

## Nasıl çalışır

- `hw.h`: çizgiler → titreme yumuşatılır → gövde ve işaret (nokta, çengel, şapka) ayrılır → gövdeden 16×16×4 yön haritası → küçük bir ağ
  (iki evrişim, 128'lik katman; 8 bit, harf 109 KB, rakam 37 KB) → harf olasılıkları. İşaretlerle birleşip ç ğ i j ö ş
  ü olur. İki okunuş birlikte tartılır (ör. "i" mi, "ı" üstünde kaza noktası mı). ı ile l düz çizgidir, boyundan
  ayrılır; ayıran boy düzeltmelerle kayar.
- `kv_dil.h`: Türkçede hangi harfin hangisinden sonra geldiği (deponun kendi Türkçe metinlerinden, 43 bin kelime).
  Kararsız çizimde ağır basar; öğretilmiş bir yazılışa benzeyen harfte etkisi azalır. q, w, x Türkçe olmadığı için ancak açık çizilirse yazılır; kelime listesi ve otomatik
  düzeltme yoktur, yazdığın neyse o gider.
- Kişisel örnekler: ağın 128'lik ara katmanı saklanır (132 bayt), yeni çizim ona ne kadar yakınsa örneğin harfi o
  kadar öne geçer. SD kartta `/daxen/sys/elyazisi.bin`; SD yoksa kart açık kaldıkça. Çizimin kendisi saklanmaz.
- `kv_core.h`: ne zaman yollanacağı, geri alma, hareketler. `kv_ui.h`: ekranlar. `kv_ble.h`: Bluetooth (HOGP,
  NimBLE-Arduino 1.4.3). Tanıma çekirdek 0'da ayrı görevdedir, yazarken ekran beklemez.
- `kv_keys.h`: harf → tuş. Android'in Türkçe fiziksel klavye dosyasıyla (Android 13–16) ve Linux'un `tr` düzeniyle
  karşılaştırıldı.

Bağlantı şifrelidir ve eşleşme kalıcıdır, ama kartta ekran kodu doğrulanmaz ("Just Works"): eşleştirirken yakındaki
birinin araya girmesine karşı koruma yoktur. Yazılan metin karta kaydedilmez.

## Ağı yeniden eğitmek

`tools/harf/hazirla.py` → `tools/harf/egit.py` → `tools/hw_export.py` (adımlar dosyaların başında). Eğitim verisi
NIST Special Database 19 (EMNIST; ABD hükümeti, kamu malı) ve bu proje için yazılmış harf biçimleridir
(`tools/harf/bicim.py`). MathWriting (CC BY-NC-SA) yalnız ölçümde kullanıldı; ağırlıklarda ve depoda yoktur. Ağ değişince
kayıtlı kişisel örnekler geçersiz olur (`HW_MODEL_ID`), yeniden öğretmek gerekir.

## Kartta denenmeyenler

Bilgisayarda sahte ekran ve sahte Bluetooth'la sınandı (`test/host/klavye_host.cpp`, `run.sh test` içinde). Gerçek kartta
bakılacaklar: eşleşme ve kapanıp açılınca kendiliğinden bağlanma, Android ve iPad'de Türkçe harfler, parmakla tanıma
doğruluğu, tanıma süresi (seri günlükte "tanıma N ms"), boş bellek.
