# Terminal

DAXEN VANE'in kendi komut yorumlayıcısı. Bir Linux kabuğu değildir: yalnızca aşağıdaki tablodaki
komutlar çalışır (izin listesi `apps/terminal.h` içindeki `TL_CMDS`), hepsi gerçek değer okur ve
girdi asla fonksiyon adı, bellek adresi ya da serbest dosya yolu olarak kullanılmaz
(`core/cmd.h`).

Ekrandan: Uygulamalar → **Terminal**. Alttaki kısayollar (`help`, `sysinfo`, `memory`, `tasks`,
`logs`) tek dokunuşla çalışır; "komut yaz" klavyeyi açar, "son" önceki komutları sırayla getirir.
Yukarı/aşağı kaydırarak eski çıktı okunur.

USB seri porttan: 115200 baud, her komut bir satır (`\n`). Çıktı aynı porta yazılır.

Aynı komutları [Daxen](daxen.md#elleri) de çalıştırır.

Gündelik komutlar (Türkçe harfle de yazılır: `yapılacak`, `sayaç`). `no` listedeki numaradır:

| Komut | Ne yapar |
| --- | --- |
| `plan`, `plan ekle [29.12\|yarın] <SS:DD> <ad>`, `plan bitir <no>`, `plan sil <no>` | Planlar |
| `yapilacak`, `yapilacak ekle <iş>`, `yapilacak bitir <no>`, `yapilacak sil <no>` | Yapılacaklar |
| `alarm`, `alarm kur <SS:DD> [günler]`, `alarm ac\|kapat\|sil <no>` | Alarmlar. Günler: `her gün`, `hafta içi`, `hafta sonu`, gün adları; yazılmazsa bir kez |
| `sayac`, `sayac kur <süre>`, `sayac dur` | Geri sayım: `10 dk`, `90 sn`, `1 saat 30 dk` |
| `odak`, `odak basla [pomodoro\|kronometre]`, `odak dur\|bitir`, `odak sessiz ac\|kapat` | Odak süresi; bildirimleri ve oyunları kapatma |
| `not`, `not ekle <metin>`, `not oku <no>` | Notlar (son 12); okuma ilk 400 baytı verir |
| `parlaklik [0–100]`, `tema [ad]` | Ekran |
| `hava`, `piyasa [ad]` | Kartta kayıtlı son veriler; eskiyse piyasa yeniden istenir |
| `olcum`, `bildirim` | Kart doktorunun özeti; son 8 bildirim |

Sistem komutları:

| Komut | Ne yapar |
| --- | --- |
| `help` | Komutları listeler |
| `clear` | Ekranı temizler |
| `history` | Son 16 komut |
| `sysinfo` | Sürüm, çip, çalışma süresi, son açılış, varsa önceki çökme, bellek, SD, Wi-Fi, çekirdek yükü |
| `version` | Yazılım sürümü ve modeli, çip, Lua sürümü |
| `uptime` | Açılıştan beri geçen süre |
| `screenshot [sn]` | Ekran görüntüsü, isteğe bağlı gecikmeyle (`/daxen/foto/ekran-*.bmp`). Seri porttan da çalışır; ekranın veri çıkışı bağlı olmayan kartta "okunamıyor" der |
| `memory` | Boş bellek, açılıştan beri en az (18 KB tabanıyla karşılaştırılır), en büyük blok |
| `tasks` | Servisler ve görevler: durum, işlemci payı (ölçülmüyorsa `—`), yığın boşluğu |
| `apps` | Yerleşik ve Lua uygulamaları |
| `app launch <ad>` | Uygulamayı açar (ad başlatıcıdaki gibi) |
| `storage` | SD kart dolu/boş, yazılım yuvası, günlük dosyası |
| `logs [satır]` | Sistem günlüğünün son satırları (varsayılan 20) |
| `wifi status` | Bağlı ağ, sinyal (dBm, yüzde), BSSID, kanal, adres ve alt ağ maskesi, ağ geçidi, DNS sunucuları, kartın MAC adresi |
| `wifi ip` | Adres, ağ geçidi ve DNS |
| `wifi saved` | Kayıtlı ağlar (şifreler gösterilmez) |
| `wifi scan` | Çevredeki erişim noktaları: her BSSID ayrı, sinyal, kanal, güvenlik türü (pasif tarama, bağlantı kesilmez) |
| `wifi ping <adres> [adet]` | ICMP yankı (1–10, varsayılan 4): her yanıtın süresi, kayıp yüzdesi, en az/ort/en çok |
| `wifi dns <ad>` | DNS sorgusu: adresler ve süre |
| `wifi tcp <adres> <port>` | TCP bağlantı testi (4 sn zaman aşımı) |
| `wifi traceroute <adres>` | Artan TTL'li ICMP ile yoldaki yönlendiriciler (en fazla 20 adım; yanıt vermeyen adım `*`) |
| `wifi test` | Ağ geçidi (ping), DNS ve internet (TCP 443) testi |
| `stop` | Süren ağ işini durdurur |
| `dev [off]` | Geliştirici seviyesi: PIN kartın ekranında sorulur, 10 dk açık kalır; `dev off` kapatır |
| `backup` | Ayarları SD karta yedekler (şifresiz; şifreli yedek Ayarlar → Güvenlik'te) |
| `restore` | Geliştirici: yedekten geri yükler (kartta onay) |
| `logs clear` | Geliştirici: sistem günlüğünü siler (kartta onay) |
| `lua list` | Lua uygulamaları: sürüm, izinler, onay durumu |
| `lua info <ad>` | Dosya, sürüm, izinler, onay, arka plan, çalışıyor mu, günlüğün son satırları |
| `lua log <ad> [satır]` | Uygulamanın günlüğü (varsayılan 20 satır) |
| `lua remove <ad>` | Geliştirici: uygulamayı kaldırır (kartta onay; veri klasörü kalır) |
| `lua stop` | Geliştirici: çalışan (arka plandaki) Lua uygulamasını durdurur |
| `reboot` | Kartta onay penceresi açar, onaylanırsa yeniden başlatır |

Sınırlar: satır en fazla 200 bayt, en fazla 6 argüman, çift tırnak içi tek argüman (metin alan komutlarda satırın kalanı). Çıktı ve
geçmiş yalnızca Terminal açıkken bellekte tutulur (en fazla 120 satır).

Sistem günlüğü (`logs`) açılışı, önceki çökmenin özetini (çekirdek dökümünden), Wi-Fi bağlantısını, güncellemeleri, web sunucusunu ve en düşük boş belleğin her 1 KB düşüşünü yazar.
RAM'de son 2 KB tutulur; SD varsa `/daxen/sys/gunluk.txt` dosyasına da eklenir. Şifre, PIN ya da
giriş kodu günlüğe yazılmaz.

Ağ araçları ayrı bir süreçte (`ağ-araç`, 6 KB yığın) çalışır, çıktı geldikçe yazılır ve iş bitince
süreç kapanır; `wifi scan` süreç açmaz, ağ görevine yaptırılır. Boş bellek 18 KB tabanını koruyacak
kadar değilse bulutun canlı akışı geçici olarak duraklatılır, bellek açılınca araç başlar (en fazla
8 sn beklenir, açılmazsa nedeni yazılır) ve iş bitince akış geri gelir.
Açılıştan sonraki ilk kullanımda kartın ekranında onay istenir: bu araçlar yalnızca kullanma iznin olan
ağlarda teşhis içindir; tarama pasiftir, ağa müdahale eden hiçbir şey (parola deneme, trafik bozma) yoktur.

Geliştirici seviyesi PIN'le açılır (`dev`, 10 dk); ayrıntılar: [guvenlik.md](guvenlik.md).
