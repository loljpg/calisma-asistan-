# Satoshi: öğrenme amaçlı Bitcoin solo kazısı

Kartın iki çekirdeği boştayken Bitcoin bloğu arar. Amaç öğrenmek: kazanç beklentisi yok. Bu hızla
(yaklaşık 30–50 kH/s, kartta ölçülmedi) bir blok bulmanın ortalama süresi yüz milyarlarca yıldır; her deneme bağımsızdır,
piyango gibi. Bulunursa ödülün tamamı girilen adrese gider (solo havuz).

## Kullanım

1. **Uygulamalar → Ağ → Satoshi**.
2. Ödül adresini gir: ayarlar simgesi → **Ödül adresi**, ya da **Telefondan gir** (telefonun tarayıcısında
   `http://<kartın IP'si>/satoshi`, giriş kodu ekranda). Ana ağ adresi olmalı: `bc1q…`, `bc1p…`, `1…`, `3…`.
   Sağlama toplamı denetlenir; bir harf yanlışsa kabul edilmez. Adres kodda yok, yalnızca kartta (NVS "sat").
3. Oynat düğmesi kazıyı başlatır, uygulamadan çıkınca da sürer. **Açılışta başlat** açıksa kart açıldığında kendiliğinden başlar.
4. Kitap simgesi: beş sayfalık "nasıl çalışıyor" anlatımı.

Havuz: varsayılan `public-pool.io:21496` (solo, ücretsiz; çalışanı `web.public-pool.io` sayfasında adresinle
görebilirsin). Seçenek: `solo.ckpool.org:3333` (blok bulunursa %2 pay) ya da elle `adres:port`.

## Ekrandakiler

| Alan | Anlamı |
|---|---|
| H/s | Saniyede denenen karma (son birkaç saniye) |
| Denenen | Bu çalışmada denenen toplam karma |
| Paylar | Havuzun kabul ettiği / reddettiği paylar |
| En iyi zorluk | Bu çalışmada bulunan en zor karma; "Tüm zamanlar" NVS'te saklanır |
| Havuz zorluğu | Pay sayılması için gereken zorluk (kart 0,001 önerir; havuz değiştirebilir) |
| Ağ zorluğu | Blok için gereken zorluk (iş içindeki nbits'ten) |
| Blok | Aranan bloğun yüksekliği (coinbase'deki BIP34 yüksekliği) |

## Nasıl çalışıyor (kod)

- `core/satcalc.h`: SHA-256 / SHA-256d, kazı için ara durum (ilk 64 baytın SHA durumu bir kez hesaplanır,
  her nonce'ta yalnızca son 16 bayt ve ikinci SHA), Stratum işinden başlık (coinbase = coinb1 + extranonce1 +
  extranonce2 + coinb2 → merkle kökü → 80 bayt), zorluk hesapları, Base58Check / Bech32 / Bech32m adres denetimi.
  Bilgisayardaki testler ilk bloğu, blok 125552'yi ve Python başvuru kodlayıcısıyla üretilen adresleri sınar.
- `sys/satoshi.h`: Stratum v1 (TCP, satır başına JSON: `mining.subscribe`, `mining.authorize`,
  `mining.suggest_difficulty`, `mining.notify`, `mining.set_difficulty`, `mining.submit`). Süreçler:
  "satoshi" (havuz, çekirdek 0, öncelik 1) ve "kazı0"/"kazı1" (iki çekirdek, nonce alanının iki yarısı,
  **öncelik 0**: yalnızca işlemci boşken; arayüz, bulut ve Wi-Fi her zaman önce gelir). Nonce alanı biterse
  extranonce2 artırılır. 3 dakika sessiz havuzdan yeniden bağlanılır.
- `apps/satoshi.h`: ekran, ayarlar, anlatım. Web sayfası `sys/web.h` `/satoshi` (giriş kodlu).

Kart sürekli tam yükte çalışınca ısınır ve biraz daha çok akım çeker. Durdurmak her zaman serbest.
Kartta ve gerçek havuzda henüz denenmedi.
