# DAXEN VANE · donanım eklentileri

Kart (ESP32-2432S028R, "CYD") olduğu gibi çalışır; aşağıdakiler isteğe bağlıdır. Yazılım takılı
olmayan parçayı arar, bulamazsa hiçbir şey yapmaz (bellek ve uç harcamaz).

## Boş uçlar

| Soket | Uçlar | Not |
| --- | --- | --- |
| CN1 | GND, IO22, IO27, 3,3 V | I2C hattı: SDA IO22, SCL IO27 (`config.h`: `PIN_I2C_SDA`, `PIN_I2C_SCL`). Klima IR LED'i de IO27'de (`PIN_IR_TX`): pilli saatle birlikte olmaz |
| P3 | GND, IO35, IO22, IO21 | IO35 yalnızca giriş (ADC); Klima IR alıcısı burada (`PIN_IR_RX`). IO21 ekran ışığını sürer: kullanılamaz |
| P1 | 5 V, TX, RX, GND | USB-seri çipine bağlı (günlük ve Terminal bu porttan) |
| SPEAK | 2 uçlu 1,25 mm JST | IO26 → kart üzerindeki ses yükselteci |

## Klima için IR LED ve alıcı

Kızılötesi LED IO27'ye (CN1), isteğe bağlı IR alıcı IO35'e (P3). Bağlantı, dirençsiz kullanım ve
markalar: [klima.md](klima.md). Yayınlanmadı (`dev/klima`).

## Hoparlör (SPEAK soketi)

8 Ω, 1–2 W küçük hoparlör, lehimsiz takılır. **Ayarlar → Ekran → Hoparlör**: Kapalı (varsayılan),
Kısık, Yüksek; seçince bir deneme bipi çalar. Alarm ve sayaç çalarken ışıkla birlikte bip, Pomodoro
molasında iki bip. Müzik buradan çalmaz (kulaklıktan).

Kare dalga, LEDC kanal 4 (zamanlayıcı 2; ekran ışığı ve LED'lerin zamanlayıcılarından ayrı). Ses
yokken uç LOW tutulur, yükselteç vızıldamaz. Kısık: dar darbe (temel bileşen ~18 dB düşük).
Kod: `sys/power.h` (`spkTone`, `sysBeep`). **Kartta hoparlörle henüz denenmedi.**

## DS3231 pilli saat

Kart elektriksiz kalınca kendi saatini kaybeder (yazılımla yeniden başlarken korunur). DS3231
modülü (pil yuvalı, CR2032 ya da CR1220) takılıysa saat elektrik kesintisinden sonra da bilinir;
Müzik oturumuna geçiş Wi-Fi'den saat beklemez.

Bağlantı: modülün VCC → CN1 3,3 V, GND → GND, SDA → IO22, SCL → IO27. Adres 0x68.

- Açılışta (iki oturumda da) kartın saati yoksa pilli saatten okunur; günlüğe "saat: pilli saatten
  alındı" yazılır. Saat varsa yalnızca karşılaştırılır (2 sn'den büyük fark günlüğe).
- İnternetten saat gelince (Araçlar) ve elle ayarlanınca pilli saate yazılır. Pilli saat UTC tutar.
- Pil bitmiş ya da modül ilk kez takılmışsa (durdu işareti, OSF) saati kullanılmaz; Sistem sayfasında
  "takılı, saati ayarsız (pil?)" görünür. Bir kez ayarlanınca (internet ya da elle) düzelir.
- Modülün sıcaklık ölçümü (±3 °C) dakikada bir okunur, Sistem sayfasında görünür.
- I2C sürücüsü yalnızca okuyup yazarken açık kalır (`Wire.end`).

Kod: `sys/rtc.h`, yazmaç biçimi `core/clockcalc.h` (host testleri: takvim hesabı libc ile
karşılaştırılır, BCD, 12 saat kipi, bozuk değerler). **Kartta modülle henüz denenmedi.**

## Saat

- **Elle ayar** (Wi-Fi'siz): Ayarlar → Sistem → Saat, ya da saat bilinmiyorken ana ekranın sol üstündeki,
  sistem menüsündeki ya da Saat → Dünya'daki "Saat yok" yazısına dokun. Biçim `GG.AA.YYYY SS:DD`
  (Türkiye saati). Takılıysa pilli saate de yazılır.
- Sistem sayfası saatin kaynağını gösterir: internetten, elle ayarlandı, pilli saatten, önceki açılıştan
  (yazılımla yeniden başlarken korundu).
- Sistem sayfasında ve günlükte açılış süresi ("bellek: açılış bitti (2,4 sn): …"): yazılımın
  başlamasından ana ekrana kadar (Araçlar'da Wi-Fi ve güncelleme denetimi dahil).

## Sonra eklenebilecekler

Aynı I2C hattına (IO22/IO27) adresleri farklı modüller birlikte takılabilir: oda sıcaklığı ve nemi
(AHT20, SHT31), CO₂ (SCD40, 0x62; tepe akımı ~200 mA, 5 V'tan beslenmeli), I2C döner düğme ya da tuş
genişletici (PCF8574). Pil (LiPo + şarj + 5 V yükseltici) kartın 5 V girişine; pil gerilimi bölücüyle
IO35'ten ölçülebilir. I2S mikrofon (INMP441) IO22/IO27/IO35'i kullanır, I2C hattıyla birlikte olmaz.
Yol haritası ve kaynaklar: "DAXEN VANE · Yol haritası" belgesi.
