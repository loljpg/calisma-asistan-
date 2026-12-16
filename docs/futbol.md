# Futbol oturumu

11'e 11 futbol maçı CYD ekranında döner; telefon kumanda olur. Süper Lig 2026-27'nin 18 takımı; forma
renkleri gerçek, takım ve oyuncu adları tanınacak kadar yakın ama küçük farklarla değiştirilmiş (tam gerçek
ad yok, logo yok). Oyunun adı, görüntüsü ve müziği hiçbir ticari oyundan alınmadı; motor ve çizim bu proje
için yazıldı.

## Nasıl açılır

1. Araçlar → Oyunlar → **Futbol** → "Futbol oturumuna geç". Kart yeniden başlar.
2. Futbol yazılımı Müzik oturumu gibi boştaki güncelleme yuvasından açılır (Araçlar flaşa sığmıyor). İlk
   seferde bu sürümün GitHub sayfasından indirilir (`oturum-futbol-<model>.bin`, ~1 MB, Wi-Fi gerekir) ve
   SD karta saklanır; sonra internetsiz açılır. Yuva bir seferde bir oturumu tutar: Müzik'e geçince futbol
   yazılımı SD'den yeniden yazılır (~15 sn).
3. Telefona **DAXEN Futbol** kumandasını kur (`futbol-kumanda-vN.apk`, GitHub sürümleri). Telefon ve kart
   aynı Wi-Fi'de olmalı; kart kendini yayınla bulunur. Kart kayıtlı ağlara bağlanamazsa kendi Wi-Fi'sini
   açar: **DAXEN-Futbol**, şifre **daxenfutbol**; telefonu ona bağla.
4. Çıkış: menüde "Araçlar'a dön", duraklatmada "Araçlar" ya da BOOT tuşuna 2 sn bas. Kart kapatılıp
   açılırsa ya da futbol yazılımı çökerse kart Araçlar'la açılır.

## Menü

- Takımlar: kartın sol/sağ yarısına dokun (ya da telefondaki kolu sağa/sola it). Telefon 1 ev sahibi
  takımı, telefon 2 rakibi seçer.
- Süre (3/5/8/10 dk gerçek zaman; maç saati 90 dakikaya ölçeklenir), zorluk (Kolay/Normal/Zor).
- Kumanda: **1 kişi** (telefon 1 ev sahibi, rakip bilgisayar), **2 kişi karşı** (telefon 1 ev, telefon 2
  deplasman), **2 kişi birlikte** (iki telefon aynı takımda, bilgisayara karşı).
- Telefon 1'de PAS: maça başla.

## Kumanda (telefon yatay)

| Tuş | Top sendeyken | Top rakipteyken |
|---|---|---|
| Kol (sol yarı) | koş, sür | koş |
| PAS | yerden pas (kola göre alıcı) | basılı tut: baskı, ayakta müdahale |
| ŞUT | basılı tut, bırak: güç çubuğu; kol yukarı/aşağı nişan | kayarak müdahale |
| ARA | ara pas (koşu yoluna) | — |
| ORTA | havadan pas; kanattan ceza sahasına orta | — |
| KOŞ | depar (yorar) | depar |
| DEĞİŞ | — | topa en yakın oyuncuya geç |
| KAY | — | kayarak müdahale |
| Duraklat | maçı durdurur; kolla seç, PAS onayla | |

Pas verince kontrol alıcıya geçer. Telefon titrer: vuruş (kısa), müdahale, direk, gol (uzun), yenilen
gol (çift), düdük. Üst şeritte "Titreşim" dokunarak kapatılır.

## Oyun

- Fizik (`fb_core.h`, saniyede 60 adım): top 3 boyutlu; hava direnci, falso (Magnus), çimde yuvarlanma
  yavaşlaması, sekme, direk ve üst direk çarpması. Oyuncular ivmelenir, dönüş hızı sınırlı; top sürmek
  ayaktan ayrılan küçük dokunuşlar; ilk dokunuşta ve vuruşta hata oyuncu değerine, baskıya ve gövde
  açısına bağlı.
- Yapay zekâ: diziliş (4-4-2, 4-2-3-1, 4-3-3), topa en yakın ve ikinci baskıcı, adam takibi; topa sahip
  oyuncu şut/pas/ara pas/sürme/orta arasında seçer; kaleci konum alır, uzanır, tutar ya da çeler.
- Kurallar: santra, taç, korner, kale vuruşu, kayarak müdahalede faul ve serbest vuruş, devre arası,
  uzatma (top tehlikesiz yerdeyken biter, en çok 3 dakika).
- Çizim (`fb_draw.h`): yandan yayın kamerası topu izler; uzak taç çizgisi küçük, yakın büyük (2.5D).
  Çim şeritleri, çizgiler, ceza yayları, kale ağı, tribün ve reklam panoları, top gölgesi, mini harita.
  Oyuncular 8×16 piksel; formanın deseni (düz, çizgili, yarım, kol, yatay çizgi), şort, çorap, kaleci
  forması takımdan; ten ve saç rengi oyuncudan.
- İstatistik: topla oynama, şut, isabetli şut, pas isabeti, korner, faul (devre arası, duraklatma, maç sonu).

## Yazılım

- `src/futbol/futbol_main.cpp` (DX_FUTBOL): ekran (DMA ile 16 satırlık bantlar, iki ara bellek),
  dokunmatik (Araçlar'ın ayarı), Wi-Fi (Araçlar'ın son ağı, sonra kayıtlı ağlar, olmazsa kendi ağı), UDP.
  Arayüz kitaplığı ve SD yok. Sürüm işareti `DXFB:<model>:<sürüm>;`.
- `src/apps/games/futbol/`: `fb_data.h` takımlar ve kadrolar, `fb_core.h` motor, `fb_draw.h` saha,
  `fb_ui.h` yazı ve kutular, `fb_font.h` yazı tipi (DejaVu Sans Bold, `tools/fbfont.py` üretir; Türkçe
  harfli), `fb_app.h` menü ve maç akışı, `fb_net.h`/`fb_proto.h` telefon paketleri, `futbol_app.h`
  Araçlar'daki giriş ekranı.
- Oturum geçişi `src/sys/session.h`: `ssKind` (Müzik ya da Futbol) dosya adını, indirme adresini ve
  işareti seçer; NVS "oturum"/"knd" yuvada hangisinin olduğunu tutar.
- Telefon paketleri (`fb_proto.h`, `futbol-kumanda/…/Proto.java`): UDP 47810, "FB" + sürüm. Telefon
  saniyede 60 kez kol ve tuş durumunu yollar; kısa dokunuş en az 3 paket basılı gider. Kart saniyede
  10 kez skor, dakika, ekran, takım renkleri ve titreşim olayını yollar. İlk bağlanan telefon 1, ikinci
  telefon 2; 4 sn sesi çıkmayan telefonun yeri boşalır, takımı bilgisayara geçer.
- Bilgisayarda deneme: `test/futbol/app.cpp` (akış, paketler; `test/host/run.sh test` içinde),
  `test/futbol/sim.cpp` (bilgisayara karşı bilgisayar maç istatistiği), `test/futbol/render.cpp` (kareler).

## Sonraki turlar

- Tur 2: kartlar (sarı/kırmızı), ofsayt, penaltı ve serbest vuruş seçenekleri, oyuncu değişikliği, diziliş
  ve taktik değiştirme, kondisyon, 18 takımın gerçek kadroları (şimdilik dört büyükler; öbürleri uydurma).
- Tur 3: lig ve kupa, telefonda ad düzenleyici (SD'de `kadro.txt`), tekrar gösterimi.
