#pragma once
// Futbol · telefon ↔ CYD bağlantısı (UDP, aynı Wi-Fi ya da kartın kendi Wi-Fi'si). Ayrıntı: docs/futbol.md
// Telefon uygulaması (futbol-kumanda/) aynı sayıları kullanır: Proto.java
//
// Her paket: 'F' 'B' sürüm tür …   (sayılar küçük uçlu)
// Telefon → CYD (FB_PORT):
//   'H' merhaba : u16 uygulama sürümü. Bağlanana dek yayın (255.255.255.255), sonra saniyede bir.
//   'I' kumanda : u16 sıra, i8 jx, i8 jy (−100 … 100; jy + aşağı), u8 basılı tuşlar (FB_B_*, 128 duraklat).
//                 Saniyede 60 kez. Telefon kısa dokunuşu en az 3 paket basılı yollar (kenar kaybolmasın).
//   'Q' çıkış
//   'N' adlar      : u8 takım (255: takım listesi). Yuvası olmayan telefon da sorabilir.
//   'E' ad değiştir: u8 takım, u8 sıra (0 … 17 oyuncu, 255 takım adı), u8 uzunluk, UTF-8 ad (0: varsayılana dön)
// CYD → telefon (gönderenin adresine), saniyede 10 kez ve her olayda:
//   'W' hoş geldin : u8 yuva (0/1), u16 yazılım sürümü
//   'T' durum      : FBT_* konumları: u8 yuva, u8 ekran (FBS_*), u8 taraf (0 ev, 1 deplasman, 255 yok),
//                    u8 skor ev, u8 skor dep, u8 dakika, u8 top bizde, u8 olay sırası, u8 olay (FBV_*),
//                    3 × u8 kendi forma rengi, 3 × u8 rakip, 3 harf ev, 3 harf dep, u8 kontrol edilen no,
//                    u8 oyun akıyor (1: maçta top oyunda; telefon savunma tuşlarını buna ve "top bizde"ye göre gösterir),
//                    u8 heyecan (0 … 255: top kaleye ne kadar yakın / şut havada; telefon tribün sesini buna göre açar),
//                    u8 hücum (1: top bizim takımda ya da rakip yarı alanda)
//   'S' ses olayı  : u8 tür (FBSN_*), u8 değer (vuruş gücü 0 … 255), u8 biz mi (1 biz, 0 rakip, 255 tarafsız).
//                    Olduğu anda (10 Hz beklemeden) gider; telefon stadyum sesini kendisi üretir.
//   'L' takımlar   : u8 sayı, her takım: u8 uzunluk, ad, 3 × u8 forma rengi
//   'G' kadro      : u8 takım, u8 sonuç (0 reddedildi, 1 kaydedildi, 2 liste), u8 uzunluk, takım adı, u8 sayı,
//                    her oyuncu: u8 sıra, u8 numara, u8 mevki (0 K 1 D 2 O 3 F), u8 değişti mi, u8 uzunluk, ad
#include <stdint.h>

static const uint16_t FB_PORT = 47810;
static const uint8_t FB_VER = 1;
static const uint8_t FB_B_PAUSE = 128;
enum : uint8_t { FBS_MENU, FBS_MATCH, FBS_PAUSE, FBS_HALF, FBS_END, FBS_SQUAD };
// telefon titreşimi: kısa (vuruş), orta (müdahale, direk), uzun (gol bizim), çift (gol yedik), düdük
enum : uint8_t { FBV_NONE, FBV_KICK, FBV_TACKLE, FBV_POST, FBV_GOAL_US, FBV_GOAL_THEM, FBV_WHISTLE, FBV_SAVE };
enum : uint8_t { FBT_SLOT = 4, FBT_SCREEN = 5, FBT_SIDE = 6, FBT_SA = 7, FBT_SB = 8, FBT_MIN = 9, FBT_BALL = 10,
                 FBT_EVSEQ = 11, FBT_EV = 12, FBT_COL = 13, FBT_OPP = 16, FBT_ABA = 19, FBT_ABB = 22, FBT_NUM = 25,
                 FBT_PLAY = 26, FBT_HYPE = 27, FBT_ATK = 28, FBT_LEN = 29 };
// ses olayları ('S')
enum : uint8_t { FBSN_KICK = 1, FBSN_POST, FBSN_SAVE, FBSN_GOAL, FBSN_WHISTLE, FBSN_WHISTLE_LONG, FBSN_TACKLE,
                 FBSN_MISS, FBSN_CARD, FBSN_NET, FBSN_BLOCK };
