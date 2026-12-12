#pragma once
// Gölge Kılıcı · telefon ↔ CYD bağlantısı (UDP, aynı Wi-Fi). Ayrıntı: docs/golge-kilici.md
// Telefon uygulaması (golge-kilici/) aynı sayıları kullanır: Proto.java
//
// Her paket: 'G' 'K' sürüm tür …   (sayılar küçük uçlu)
// Telefon → CYD (CYD'nin KL_PORT'u):
//   'H' merhaba   : u16 uygulama sürümü, u8 konuştuğu sürüm. Bağlanana dek yayın, sonra saniyede bir.
//   'S' sensör    : u8 n (≤ 4), n × örnek (en yenisi önde; kayıp paketi sonraki doldurur). ~200 örnek/sn,
//                   her pakette son 4 örnek (paket başına 2 yeni örnek).
//                   örnek: u16 sıra, u16 zaman (ms, taşar), i16 jx jy jz (jiroskop, 1/1000 rad/s),
//                          i16 ax ay az (ivme, 1/1000 g; yerçekimi dahil)
//   'C' seçim     : u8 teklif no, u8 kart sırası (0-2)
//   'B' satın al  : u8 teklif no (demirci açılınca artar), u8 alım sırası (tekrarlar elenir), u8 eşya (KSH_*)
//   'D' demirci bitti: u8 teklif no
//   'Q' çıkış     : telefon oyundan çıktı
// CYD → telefon (gönderenin adresine):
//   'W' hoş geldin: u16 yazılım sürümü, u32 rekor
//   'T' durum     : saniyede 10 kez ve her olayda (bayt konumları KLT_* ile):
//                   u8 evre, u8 kalp, u8 en çok kalp, u32 skor, u8 çarpan, u16 dalga, u8 kalibrasyon adımı,
//                   u8 adımın tekrarı (0/1), u16 bayraklar, u32 CYD zamanı (ms), u8 teklif no, 3 × u8 kart,
//                   u16 altın, u8 ruh taşı, u8 zorluk, u8 bölge, 7 × u8 demirci düzeyleri, u8 alev halkası
//                   bekleme (1/10 sn; 0 hazır, 255 yok), u8 yer sarsıntısı bekleme, u8 olay sayısı,
//                   olaylar: u16 sıra, u8 kod, u8 değer, u16 yaş (ms)
#include <stdint.h>

static const uint16_t KL_PORT = 47800;
static const uint8_t KL_VER = 3;  // 3: zorluk, altın, demirci, bölgeler, büyüler (2: 8 yön + daire)
// 'T' paketinde alanların yeri
enum : uint8_t { KLT_PHASE = 4, KLT_HEARTS = 5, KLT_MAXH = 6, KLT_SCORE = 7, KLT_MULT = 11, KLT_WAVE = 12, KLT_CAL = 14,
                 KLT_CALREP = 15, KLT_FLAGS = 16, KLT_TIME = 18, KLT_OFFER = 22, KLT_CARDS = 23, KLT_GOLD = 26,
                 KLT_SOULS = 28, KLT_DIFF = 29, KLT_REGION = 30, KLT_SHOP = 31, KLT_RING = 38, KLT_SLAM = 39,
                 KLT_EVN = 40, KLT_EV0 = 41 };

// Kesme yönleri: 4 ana yön, 4 çapraz (ilerleyen dalgalarda), 2 daire (girdap)
enum KlDir : int8_t {
  KD_NONE = -1,
  KD_RIGHT = 0,
  KD_LEFT = 1,
  KD_UP = 2,
  KD_DOWN = 3,
  KD_UR = 4,  // sağ yukarı
  KD_UL = 5,
  KD_DR = 6,  // sağ aşağı
  KD_DL = 7,
  KD_CW = 8,  // saat yönünde daire
  KD_CCW = 9,
};
static const int KL_NLIN = 8;  // düz kesmeler
static inline int8_t klOpposite(int8_t d) {
  static const int8_t O[10] = {KD_LEFT, KD_RIGHT, KD_DOWN, KD_UP, KD_DL, KD_DR, KD_UL, KD_UR, KD_CCW, KD_CW};
  return d < 0 || d > 9 ? KD_NONE : O[d];
}
static inline bool klAdjacent(int8_t a, int8_t b) {  // ana yön ile ona komşu çapraz
  static const uint8_t ADJ[4] = {1 << KD_UR | 1 << KD_DR, 1 << KD_UL | 1 << KD_DL, 1 << KD_UR | 1 << KD_UL, 1 << KD_DR | 1 << KD_DL};
  if (a >= 0 && a < 4 && b >= 4 && b < 8) return ADJ[a] >> b & 1;
  if (b >= 0 && b < 4 && a >= 4 && a < 8) return ADJ[b] >> a & 1;
  return false;
}

// Oyun evresi (telefon buna göre ekranını seçer)
enum KlPhase : uint8_t {
  KP_MENU = 0,   // başlangıç ekranı
  KP_CAL = 1,    // kalibrasyon (adım: KC_*)
  KP_READY = 2,  // dalga başlıyor
  KP_PLAY = 3,
  KP_CARDS = 4,  // güçlendirme: seçim telefonda
  KP_PAUSE = 5,
  KP_OVER = 6,
  KP_TEST = 7,   // hareket deneme ekranı
  KP_SHOP = 8,   // demirci (şövalyeden sonra): alışveriş telefonda
};

// Kalibrasyon adımları. Savurma adımı (2-11) için yön = adım - 2. Her savurmadan sonra kol ortaya
// dönüp durmadan sıradaki adım istenmez (durum bayrağında KF_CALRET).
enum KlCalStep : uint8_t {
  KCS_READY = 0,   // telefonu kılıç gibi CYD'ye doğrult, sabit tut
  KCS_SHIELD = 1,  // dik kaldır (kalkan), sabit tut
  KCS_RIGHT = 2,   // sağa savur
  KCS_LEFT = 3,
  KCS_UP = 4,
  KCS_DOWN = 5,
  KCS_UR = 6,
  KCS_UL = 7,
  KCS_DR = 8,
  KCS_DL = 9,
  KCS_CW = 10,   // ucuyla saat yönünde bir daire çiz
  KCS_CCW = 11,
  KCS_DONE = 12,
};

// Durum bayrakları (u16)
enum : uint16_t { KF_SHIELD = 1, KF_SOUL = 2, KF_FLAME = 4, KF_TIME = 8, KF_BLOOD = 16, KF_POTION = 32, KF_BOSS = 64,
                  KF_CALRET = 128,   // kalibrasyon: ortaya getir ve bekle
                  KF_HASTE = 256, KF_HOLY = 512, KF_SHADOW = 1024 };

// Zorluk
enum KlDiff : uint8_t { KDF_EASY = 0, KDF_NORMAL = 1, KDF_NIGHTMARE = 2 };
// Bölgeler (her şövalyeden sonra sıradaki; dördünden sonra baştan, daha güçlü)
enum KlRegion : uint8_t { KR_DUNGEON = 0, KR_FOREST = 1, KR_ICE = 2, KR_VOLCANO = 3, KR_N = 4 };

// Güçlendirme kartları (sandıklar). Nadirlik: KL_CARD_RAR
enum KlCard : uint8_t { KK_FLAME = 0, KK_POTION = 1, KK_TIME = 2, KK_SOUL = 3, KK_BLOOD = 4, KK_PURSE = 5, KK_STONE = 6,
                        KK_HEART = 7, KK_HASTE = 8, KK_HOLY = 9, KK_SHADOW = 10, KK_N = 11 };
enum KlRarity : uint8_t { KRR_COMMON = 0, KRR_RARE = 1, KRR_EPIC = 2, KRR_LEGEND = 3 };
static const uint8_t KL_CARD_RAR[KK_N] = {KRR_RARE, KRR_COMMON, KRR_RARE, KRR_EPIC, KRR_COMMON, KRR_COMMON, KRR_RARE,
                                          KRR_LEGEND, KRR_EPIC, KRR_LEGEND, KRR_EPIC};

// Demirci eşyaları: zırh, kılıç yolları (biri seçilince ötekiler kapanır), büyüler, iksir
enum KlShopItem : uint8_t { KSH_ARMOR = 0, KSH_FIRE = 1, KSH_ICE = 2, KSH_BOLT = 3, KSH_RING = 4, KSH_SLAM = 5, KSH_POTION = 6,
                            KSH_N = 7 };

// Olaylar (telefonda ses ve titreşim)
enum KlEvent : uint8_t {
  KE_CUT = 1,        // değer: düşman türü
  KE_KILL = 2,       // değer: düşman türü
  KE_SHIELD_BREAK = 3,
  KE_MISS = 4,
  KE_HURT = 5,       // değer: kalan kalp
  KE_BLOCK = 6,      // değer: 1 ruh kalkanı
  KE_COMBO = 7,      // değer: yeni çarpan
  KE_WAVE = 8,       // değer: dalga (taşar)
  KE_BOSS = 9,
  KE_BOSS_WARN = 10,  // şövalye kılıcını kaldırdı: kalkan!
  KE_BOSS_STEP = 11,  // kombo adımı doğru
  KE_BOSS_DOWN = 12,
  KE_CARDS = 13,
  KE_PICK = 14,
  KE_OVER = 15,       // değer: 1 yeni rekor
  KE_CAL_OK = 16,     // değer: tamamlanan adım
  KE_CAL_RETRY = 17,
  KE_GOBLIN_FLIP = 18,
  KE_SHIELD_UP = 19,
  KE_WHIRL = 20,      // girdap (daire): değer kesilen yarasa sayısı
  KE_STOMP = 21,      // şövalyenin ağır adımı (ekran sarsılır): değer 1 giriş sinematiğinde
  KE_BOSS_HIT = 22,   // şövalyenin darbesi indi: değer 1 kalkanla karşılandı, 0 yara
  KE_INRANGE = 23,    // bir düşman kesme çizgisini geçti (hafif tık)
  KE_GOLD = 24,       // altın düştü: değer miktar (en çok 255)
  KE_SOULSTONE = 25,  // ruh taşı düştü
  KE_RING = 26,       // alev halkası (daire büyüsü): değer yakılan düşman
  KE_SLAM = 27,       // yer sarsıntısı (çift aşağı): değer sarsılan düşman
  KE_PARRY = 28,      // ok savuşturuldu
  KE_SHOOT = 29,      // okçu ok attı
  KE_SHOP = 30,       // demirci açıldı
  KE_BUY = 31,        // değer eşya
  KE_REGION = 32,     // yeni bölge: değer bölge
  KE_ELITE = 33,      // seçkin düşman geldi
  KE_ARMOR_HIT = 34,  // kalkan ya da zırh kırıldı ama düşman ayakta (değer düşman türü)
  KE_FREEZE = 35,     // buz yolu: düşmanlar dondu
  KE_CHAIN = 36,      // şimşek yolu: sıçradı
  KE_SPELL_READY = 37,  // bir büyü hazır: değer 0 halka, 1 sarsıntı
};
