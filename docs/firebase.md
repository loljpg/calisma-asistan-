# Firebase veri yapısı

Telefon uygulaması ve masa saati (ESP32 CYD) aynı Firebase hesabıyla Realtime Database üzerinden konuşur. İkisi de REST uç noktalarını kullanır, SDK yoktur.

## Kurulum

1. console.firebase.google.com → yeni proje.
2. Authentication → Sign-in method → **E-posta/Şifre** açık.
3. Realtime Database → konum **europe-west1**, kilitli modda başlat.
4. Kurallar:

```json
{
  "rules": {
    "users": {
      "$uid": {
        ".read": "auth != null && auth.uid === $uid",
        ".write": "auth != null && auth.uid === $uid"
      }
    }
  }
}
```

Uygulamada: Ayarlar → Bulut ve masa saati → veritabanı adresi, Web API anahtarı, e-posta, şifre.

## Giriş

- Giriş: `POST https://identitytoolkit.googleapis.com/v1/accounts:signInWithPassword?key=API_KEY` → `idToken`, `refreshToken`, `localId` (uid)
- Yenileme: `POST https://securetoken.googleapis.com/v1/token?key=API_KEY` (form: `grant_type=refresh_token&refresh_token=…`)
- Veritabanı: `https://DB_ADRESI/users/{uid}/…json?auth=ID_TOKEN`

## Ağaç

```
users/{uid}/
  backup          { savedAt, data }        Uygulamanın tüm verisi (API anahtarı hariç). Sadece telefon yazar.
  device/
    view          Telefon yazar, cihaz okur
    events/{id}   Cihaz ekler (PATCH), telefon işleyip siler
    status        Cihaz yazar, telefon okur
    timer         Ortak kronometre: ikisi de yazar, ikisi de okur
    gesture       El Laboratuvarı (kamera) yazar, cihaz okur
    elab          Cihaz yazar: El Laboratuvarı'nın güncel kimlik belgesi
    plan          Cihaz yazar: kartta eklenen (ve silinen) planlar; telefon takvime işler
    ajanda        Telefon yazar: takvimin 7 günü; cihaz okur ve hatırlatır
    claude        Hesaptaki betik yazar: Claude'un karta notu; cihaz okur
  kart/           Canlı akışın dışında: cihaz bağlanınca her seferinde inmesin
    sohbet        Cihaz yazar: Daxen ile son konuşma (başka kartta ya da SD değişince sürer)
    claude        Cihaz yazar: okuduğu son notun numarası
    olcum/o{0-199} Cihaz yazar: 5 dakikada bir ve uygulama değişince bir satır ölçüm; son 200
    sina          Cihaz yazar: Ayarlar → Sistem → Kendini sına'nın son raporu
    cokme         Cihaz yazar: önceki açılışın çökme özeti
```

İki taraf da `users/{uid}/device.json` adresini **canlı akışla** (REST streaming, `Accept: text/event-stream`)
dinler; değişiklikler saniyesinde gelir. Akış koparsa telefon 30 sn'de bir, cihaz plan için 30 sn'de,
kronometre için 10 sn'de bir sorar.

### device/view

```json
{
  "date": "2026-11-17",
  "items": [
    { "id": "m3x…", "saat": "16:00", "ders": "Fizik", "konu": "Kuvvet ve hareket", "dk": 30, "durum": "bekliyor" }
  ],
  "studiedMin": 45,
  "goalMin": 300,
  "streak": 6,
  "examDays": 210,
  "updatedAt": 1794950000000
}
```

`durum`: `bekliyor` | `tamam` | `ertelendi`. `examDays` sınav tarihi girilmemişse `null`.

### device/events

Cihaz olayları `PATCH …/device/events.json` ile 20'şerli paketlerle gönderir. Anahtar olayın
içeriğinden üretilir (`c` + 16 hane), böylece yeniden denenen paket çift kayıt oluşturmaz.
İnternet yokken olaylar SD kartta (`/calisma/kuyruk.txt`), kart yoksa ya da doluysa cihazın hafızasında (en fazla 40) bekler.
Gönderildiği halde SD'den silinemeyen satır yeniden başlatmadan sonra bir kez daha gidebilir; anahtarı aynıdır.

| type | Alanlar | Anlamı |
| --- | --- | --- |
| `complete` | `itemId`, `date`, `at` | Oturuma tik atıldı (planlanan süre kadar çalışma sayılır) |
| `uncomplete` | `itemId`, `date`, `at` | Tik geri alındı |
| `postpone` | `itemId`, `date`, `at` | Oturum ertelendi (tamamlanmışsa yok sayılır) |
| `session` | `sec`, `date`, `at`, `itemId` (varsa), `ders`, `konu` | Kronometre bitti; 60 sn – 6 saat arası kaydedilir, oturum varsa tamamlanır |

`at`: milisaniye cinsinden zaman. Telefon aynı olayı iki kez uygulamaz.

### device/status

```json
{ "lastSeen": { ".sv": "timestamp" }, "fw": "fw-5", "variant": "cyd_st7789", "ip": "…", "rssi": -60,
  "heap": 120000, "sd": true, "live": true, "queue": 0 }
```

Cihaz bunu dakikada bir yazar. Telefon son 3 dakikada haber alırsa "Masa saati bağlı" gösterir.

### device/timer

```json
{ "on": true, "itemId": "m3x…", "date": "2026-11-19", "ders": "Fizik", "konu": "Kuvvet", "dk": 45,
  "startedAt": 1795580000000, "acc": 120000, "by": "device", "rev": 1795580000000 }
```

- `startedAt`: çalışıyorsa son başlatılma anı (ms), duraklatıldıysa `0`. Geçen süre = `acc + (şimdi − startedAt)`.
- `on: false`: kronometre kapalı. Bitiren taraf oturumu kendisi kaydeder (cihaz `session` olayıyla);
  diğer taraf yalnızca kronometresini kapatır, böylece süre iki kez sayılmaz.
- `rev`: değişiklik zamanı. Her taraf yalnızca gördüğü en yeni `rev`'den büyük olanı uygular;
  kendi yazdığının yankısını böylece yok sayar.

### device/plan ve device/ajanda (ortak plan)

Planların sahibi telefonun takvimidir. Uygulamada **Ayarlar → Daxen ve takvim → Takvimi kartla paylaş** açılınca
Android eklentisi (`app/native/java`) ikisini eşler: uygulama açıkken hemen, kapalıyken en sık 15 dakikada bir.

```json
// device/plan (kart yazar; bekleyen yoksa yok)
{ "k3": { "t": 1795580000000, "a": "Dişçi" }, "k2": { "t": 1795570000000, "a": "Kargo", "s": 1 } }
// device/ajanda (telefon yazar)
{ "p": [ { "t": 1795580000000, "a": "Dişçi", "k": 3 }, { "t": 1795600000000, "a": "Doğum günü", "g": 1 } ], "at": 1795500000000 }
```

- `t` ms, `a` ad (tek satır, en çok 60 bayt), `g: 1` bütün gün (`t` yerel gece yarısı), `s: 1` kartta silindi.
- `k` kartta eklenen planın numarasıdır. Telefon planı takvime yazar ve ajandada numarasıyla geri bildirir; kart o
  zaman bekleyen kaydı bırakır, sonrasını takvim belirler (telefonda saati değişirse kartta da değişir).
- Kartta silinen numaralı plan `s: 1` ile bekler; telefon **yalnız kendi açtığı**, tekrarı olmayan ve vakti
  geçmemiş etkinliği siler. Takvimde elle açılmış etkinlik karttan silinemez.
- Paylaşım kapatılınca telefon `device/ajanda`'yı siler; kart takvimi unutur, karttan eklenmiş olanlar kartta kalır.
- Numara hiç yeniden kullanılmaz; kart sıfırlanıp baştan sayarsa eşleme ad ve saatle ayırt edilir (`Esle.java`).

### kart/sohbet

`{ "m": [ { "k": 0, "r": 0, "at": 1795580000, "t": "…" } ] }`: `k` 0 kişi, 1 Daxen, 2 kart olayı, 3 bilgi, 4 komut (ilk satırı komut, altı
maskelenmiş çıktısı); `r` ruh.
Kartta konuşma yokken okunur. Ayarlar → Daxen → Konuşmayı sil ikisini de siler. Yapay zekâ anahtarı buluta **yazılmaz**.

### device/claude ve kart/claude (Claude ile yazışma)

Claude kartın veritabanına doğrudan bağlanmaz: notunu kullanıcının "Daxen" takvimine yazar, kullanıcının hesabındaki
betik oradan buraya taşır. Veritabanının adresi, uid ve takvimin kimliği yalnız o betikte durur, depoya yazılmaz.

```json
// device/claude (betik yazar)
{ "n": 1798560000, "y": "Yeni sürüm hazır, Ayarlar → Sistem'den bak." }
// kart/claude (kart yazar)
1798560000
```

- `n` notun numarası (Unix saniyesi), `y` düz metin, en çok 400 bayt (uzunu harf bölünmeden kesilir). Aynı anda tek not
  durur: yenisi, kart `kart/claude`'a öncekinin `n`'sini yazdıktan sonra konmalı.
- Kart notu canlı akıştan alır; akış taşarsa bir kez, akış kapalıysa (bellek dar) 15 dakikada bir `GET device/claude` ile
  sorar. Okuduğu son numarayı NVS'te
  (`golge`/`claude`) tutar: aynı `n` yeniden gelirse mesaj yinelenmez, yalnız `kart/claude` yeniden yazılır. Yazılamazsa bir
  dakika sonra yeniden denenir.
- Not sohbete "Claude: …" diye, bildirimlere de girer. Daxen meşgulken, oyunda ya da ağ aracı açıkken bekler. Anahtar ve
  bağlantı varsa Daxen kendi ağzıyla iletir; o cevaptaki `KOMUT|`, `PLAN|`, `SIL|` satırları çalışmaz.
- Karşı yön: sohbette "Claude'a:" ile başlayan satır. Ayrı bir yazma yok, `kart/sohbet` zaten gidiyor.

### kart/olcum, kart/sina, kart/cokme (kart doktoru)

```json
// kart/olcum/o12
{ "t": 1795580000, "v": 220, "up": 312, "b": 96, "m": 52, "e": 61, "f": 39, "u": 240, "r": -61, "w": 0, "a": "Ana ekran" }
```

`t` Unix saniyesi, `v` sürüm, `up` açık dakika; `b` boş bellek, `m` en büyük parça, `e` açılıştan beri en az (KB);
`f` saniyede kabuk turu, `u` en uzun kare aralığı (ms), `r` dBm (0: bağlı değil), `w` bu arada Wi-Fi kopması, `a` uygulama.
`kart/sina` ve `kart/cokme`: `{ "t", "v", "m": "düz metin" }`. Ağ adı ve IP yazılmaz. Üçer üçer ya da 15 dakikada bir
gider. Uygulamada Ayarlar → Kart raporu → Paylaş hepsini düz metin olarak verir. Kart kendisi sorulunca
("neden kasıyor?") son bir saatin özeti Daxen'e gider (`core/doktor.h` `dkOzet`).

### device/gesture

El Laboratuvarı sitesinin (el-laboratuvari.vercel.app) "DAXEN Kumanda" kipi her hareketi buraya `PUT` eder:

```json
{ "g": "sol", "at": 1795580000000, "rev": 1795580000000, "src": "el-lab" }
```

`tikla` ve `imlec` ayrıca `x`, `y` (0..1 oran) taşır. Cihaz yalnızca gördüğü en yeni `rev`'den büyük
olanı uygular; bağlanırken gelen ilk görüntüdeki hareketi uygulamaz; saat biliniyorsa 15 sn'den eski
olanı atlar. Kuyruk 4 hareket (`os/home.h` `gestPush` / `shellRemoteGesture`).

| Hareket | Kartta |
|---|---|
| `sol` `sag` `yukari` `asagi` | Kaydırma (ekranın kendi kaydırma davranışı) |
| `tikla` | (x, y) noktasına dokunma |
| `onay` (başparmak) | İletişim kutusunda ana düğme; yoksa son 3 sn'deki `imlec` noktasına dokunma |
| `yumruk` | Geri (menüyü kapat / uygulamada geri / başlatıcıdan ana ekrana). İletişim kutusunu kapatmaz |
| `zafer` | Ana ekran |
| `rock` | Oyunlar |
| `agiz_ac` | Bildirimler |
| `daire_saat` / `daire_ters` | Başlatıcıda sayfa değiştir |
| `goz_kirp2` | Ekranı kapat / aç |
| `gulumse` | Selam |
| Gölge Kılıcı: `kes_<yön>`, `kalkan`, `daire_*` | Kesik (dalga 7'den önce çaprazlar yataya döner), 0,9 sn kalkan, döner kesik |

PIN kilidi, gelen arama ve klavye açıkken hareketler uygulanmaz; ekran kapalıyken ilk hareket yalnızca uyandırır.
`avuc` sitenin kendisince `device/timer`'a çevrilir.

### El Laboratuvarı'nı QR ile bağlama (device/elab)

Şifre yazmadan bağlamak için: kartta **Ayarlar → Bulut hesabı → El Lab'a bağla → Yeni kod al**.
Kurallar değişmeden (`auth.uid === $uid`) çalışır; site, kartın kendi hesabının kimlik belgesiyle yazar.

1. Kart QR gösterir: `http://<kartın IP'si>/el?c=<KOD>`. KOD 10 harf (`A-Z` ve `2-9`, karışan harfler yok),
   5 dakika geçerli, tek kullanımlık; 5 yanlış denemede silinir. Tablet kartla aynı Wi-Fi'de olmalı.
2. Doğru kodla gelen tarayıcıyı kart `302` ile siteye yönlendirir (`Cache-Control: no-store`, `Referrer-Policy: no-referrer`):

```
https://el-laboratuvari.vercel.app/#daxen=1&db=<veritabanı adresi>&k=<Web API anahtarı>&u=<uid>&s=<eşleşme kimliği>&exp=<ms>&t=<kimlik belgesi>
```

   Değerler URL kodlu (`URLSearchParams` ile okunur). `t` Firebase kimlik belgesidir (JWT, en çok 1 saat);
   `exp` bitişi (epoch ms, saat bilinmiyorsa 0; asıl bitiş JWT'nin `exp` alanında). `s` 16 onaltılık karakter.
   Şifre ve yenileme anahtarı hiçbir zaman verilmez. `#` sonrası Vercel'e gönderilmez.
3. Site açılınca `#daxen=1` görürse değerleri saklar (localStorage), adres çubuğunu temizler
   (`history.replaceState(null, '', location.pathname)`) ve `t` ile yazar/okur:
   `PUT {db}/users/{u}/device/gesture.json?auth={t}`, `GET …/device/timer.json?auth={t}`.
4. Kart belgesini yeniledikçe (yaklaşık 55 dakikada bir, bitişten en az 5 dk önce) yazar:

```json
{ "s": "9f2c…", "t": "<yeni kimlik belgesi>", "exp": 1795583600000, "rev": 1795580300000, "by": "device" }
```

   Site `GET …/device/elab.json?auth={t}` ile (ya da `device` canlı akışından) okur; `s` kendi
   eşleşmesiyse `t`'yi yenisiyle değiştirir. `s` farklıysa ya da düğüm yoksa eşleşme bitmiştir: site
   yazmayı bırakır ve "Kartta yeniden QR okut" der. Önerilen: 5 dakikada bir ve 401 alınca bak.
5. Her yeni eşleşme yeni `s` üretir (önceki tablet bırakılır). Kartta **Ayır** düğümü siler. Elde kalan
   belge Firebase'in sınırı yüzünden en çok 1 saat daha geçerlidir. Kart kapalıyken yenileme gelmez;
   belge bitince site kartın açılmasını bekler (kart açılınca yenisini yazar).

Güvenlik: QR yalnız 5 dakikalık, tek kullanımlık bir koddur; yetkiyi kart verir. Kimlik belgesi
hesabın tüm verisine erişir (kurallar uid düzeyinde), bu yüzden tableti güvendiğin yerde bağla.
Kart yerel sunucusu (`/el`) giriş kodu istemez ama kod olmadan bir şey vermez.

