# NOTES: Gölge Kılıcı (yarım iş, 12.12.2026 00:50)

## İstek (özet)
Telefonu kılıç gibi savurarak oynanan, karanlık fantastik, birinci şahıs hayatta kalma oyunu.
- Telefon ivme ölçer + jiroskop → UDP → CYD. Yalnız oyun açıkken. 4 yön kesme, dik tutup sabit = kalkan, başta kısa kalibrasyon.
- Düşmanlar: iskelet (tek kesme, kalabalık), goblin (hızlı, zikzak, ok son anda değişir), kalkanlı ork
  (önce aşağı kesme kalkanı düşürür), yarasa sürüsü (yukarıdan, yukarı kesme), şövalye boss (her 5 dalga,
  yön kombosu, arada saldırır, kalkanla engellenir, her gelişte daha uzun kombo).
- 3 kalp, kombo x2/x3/x5 (ıskada sıfır), rekor CYD'de ve ana ekranda.
- Dalga aralarında CYD'de yalnız "Güçlendirme geldi"; seçim telefonda 3 kartla (artı/eksi yazılı):
  Alevli kılıç, Can iksiri, Zaman büyüsü, Ruh kalkanı, Kan bağı.
- Kesince kıvılcım, CYD LED'i yanıp söner, telefon titrer. Sesler telefon hoparlöründen.
- Kullanıcının öncelikleri: oynanış ve akıcılık > görsellik (keskin ama optimize). Telefon uygulaması AYRI APK
  ("Gölge Kılıcı"), Çalışma Asistanı'na eklenmez.
- Kurallar: boş bellek 18 KB altına inmez, CYD dışında donanım yok, bölüm tablosu değişmez. "yayınla" denmeden main'e yok.

## Verilen kararlar
- Grafikler flaşta (SD değil): oyunda SD okuma takılması yok, RAM harcamaz. Arka plan (koridor) her pikselde
  hesaplanır; ışık haritası 4×4 blok + Bayer titreşim (dither); ekranda yalnız değişen dikdörtgenler yenilenir
  (bant arabelleği ~5 KB). Üstte 20 px gösterge şeridi ayrı çizilir.
- Hareket tanıma CYD'de (ayar OTA ile gelir, yeni APK gerekmez). Telefon ham örnek yollar (~100 Hz, her pakette
  son 3 örnek: kayıp paketi sonraki doldurur).
- Kalibrasyon: hazır duruş (sapma + yerçekimi) → kalkan duruşu → her yöne bir savurma (senin tutuşun öğrenilir).
  Her oyun başında yalnız hazır duruş (kısa). Kalibrasyon prefs'e kaydedilecek ("kilic" / "cal").
- Oyun açıkken bulut eşitlemesi durur: netHold'a HOLD_GAME eklenecek (core/state.h, sys/net.h mesajı).
- LED: power.h'ye süreli bir sysLed + oyun açıkken durum ışığını susturma eklenecek (yoksa bulut duraklayınca kırmızı yanar).
- Telefonsuz yedek: CYD ekranında kaydırma = kesme, basılı tutma = kalkan (deneme ve yedek).
- Telefon uygulaması: Capacitor değil, doğrudan Android (Java): SensorManager, DatagramSocket, SoundPool, Vibrator,
  Canvas ile çizilen ekranlar. Savurma sesi telefonda kendi algısıyla anında; vuruş/hasar sesleri CYD olaylarıyla.
  Sesler Python (numpy/scipy var) ile üretilecek → res/raw WAV. Yeni iş akışı: .github/workflows/ (gradle
  8.14.3 setup-gradle ile, wrapper yok), applicationId ayrı, imza app/keys/debug.keystore gibi. Yerelde Android SDK yok:
  derleme denetimi CI'da (dev dalı itilince).

## Yapılanlar (dev/daxen, firmware/)
- `src/apps/games/kilic/kl_proto.h`: UDP paket biçimi, evreler, kalibrasyon adımları, kartlar, olay kodları.
- `src/apps/games/kilic/kl_motion.h`: hareket tanıma + kalibrasyon + kalkan. Ters yöne hızlı dönüş "weak"
  (geri getirme olabilir) işaretlenir; oyun onu bir şeye değmezse ıska saymaz.
- `src/apps/games/kilic/kl_game.h`: kurallar (dalgalar, 5 düşman, şövalye, kalp, kombo, 5 kart, ruh kalkanı, kan bağı…).
- `tools/kilic_art.py` → `src/apps/games/kilic/kl_art.h` (19 görsel, ~20 KB flaş): iskelet, goblin, ork + kalkan,
  yarasa, şövalye (3 duruş), meşale tutacağı + 3 alev, ok, kalp. `--png` ile gözle bakılır (henüz bakılmadı!).
- `test/kilic/motion_sim.cpp` + `sim.h`: yapay telefonla tanıma ölçümü (`g++ -O2 motion_sim.cpp && ./a.out 0.35`).
  Sonuç: el titremesi ~20°'de 1600/1600, ~34°'de %99, yanlış yön 0, kalkan 200/200. (Gerçek telefon değil!)
- `test/kilic/game_bot.cpp`: botla denge (`./a.out tepki_ms hata_yüzde`): 250 ms/%5 → ort. dalga 18;
  400 ms/%10 → 9; 600 ms/%15 → 6.
- Bunların hiçbiri henüz derlemeye bağlı değil (games.h içermez); firmware değişmedi.

## Sıradaki adımlar (sırayla)
1. Sprite sayfasına bak (`python3 tools/kilic_art.py --png /tmp/s.png`), çirkin olanları düzelt.
2. `kl_draw.h`: koridor (satır/sütun tabloları, ışık haritası, Bayer), düşman ölçekleme (derinlikle gölgelenmiş
   palet), ok göstergesi, şövalye kombo okları, kıvılcım/parça, kesme izi, hasar/engel çerçevesi, meşale alevleri,
   kirli dikdörtgen birleştirme (alan %55'i geçerse tüm sahne), 8 satırlık bantlar.
3. `kl_net.h`: AsyncUDP (yalnız oyun açıkken listen), 'H' → 'W', örnek halkası (64, tek üretici/tüketici),
   'T' durumu 10 Hz + her olayda (son 4 olay, yaşlarıyla), 'C' seçim. HOST'ta enjeksiyon/yakalama.
4. `kilic.h` (App, full=true): menü (Başla, Kalibrasyon, Hareket testi, Dokunmatikle oyna, rekor, CYD IP),
   kalibrasyon ekranları, deneme ekranı (tanınan yön + kosinüsler + FPS), oyun, duraklat, kart bekleme
   ("Güçlendirme geldi"; dokunmatik kipte kartlar CYD'de), oyun sonu. Rekor prefs "kilic"/"best".
5. games.h: dokuzuncu oyun (DX_MUSIC'te yok; 9 döşeme sığsın diye satır 38 px, wip dalındaki düzen gibi);
   ana ekranda rekor (homeDrawInfo satırı); HOLD_GAME; LED.
6. Bilgisayar testleri (tests.cpp: tanıma simülasyonu kısaltılmış, oyun botu, ağ paketleri, ekran görüntüleri)
   ve preview senaryoları. Bellek: docs/bellek.md'ye satır.
7. Android uygulaması `golge-kilici/` + iş akışı + sesler (tools/kilic_sounds.py).
8. dev'e commit, CI yeşil. Kullanıcıya ekran görüntüleriyle rapor; kartta ve telefonda denenmedi diye açıkça söyle.

## Bekleyen diğer iş
- `wip/zeka-oyunlari` dalı (GitHub'da): 7 zeka oyunu bitti ve testten geçti; Dört Taş açılış kitabını ortadan
  başlayarak baştan üretmek gerek (tools/c4_book.cpp, iki süreç ~40 dk); Mat Bulmacası verisi
  (tools/chess_puzzles.cpp) ve ekranı yok. Kullanıcı bunları "ikinci plana" aldı.
