#pragma once
// Müzik oturumu · Bluetooth ses paketinin belleği (hesabı; bağlantı katmanı btpaket.c).
//
// Neden: ESP-IDF 4.4'ün A2DP kaynağı (btc_a2dp_source.c, btc_a2dp_source_handle_timer; ~30 ms'de bir) her ses
// paketi için 4.112 bayt ayırır, oysa pakete ~1 KB yazar. Kulaklık bir an yavaşlayınca paketler sıraya girer:
// 100 ms'lik bir radyo aksaması ~25 KB yer. Blok ayrılamayınca işlev ses istemeden döner ("Bağlantı tıkandı"),
// üstelik bellek dibe vurduğu için yığının "paket gitti" olayı da ayrılamaz; o olay düşünce akış kendiliğinden
// hiç açılmaz. Çözüm: blok, pakete gerçekten yazılabilecek en büyük boyda ayrılır ve bellek bir tabanın altına
// inecekse hiç ayrılmaz (öteki işlere yer kalır, sıra boşalınca ses sürer).
//
// Sınır, derlenmiş kitaplığın döngüsünden (makine kodundan doğrulandı): veri bloğun 32. baytından başlar;
// çerçeve eklenir, "yazılan + son çerçeve < MTU" ve çerçeve sayısı < 15 ise sürer. Yani en çok
// 32 + min(15 çerçeve, MTU + 1 çerçeve) bayt. test/host/music_host.cpp aynı döngüyle dener.
#include <stdint.h>

#define BP_BLOCK 0x1010u  // kitaplığın istediği boy (yalnız o işlev, yalnız BTC görevinde)
#define BP_HEAD 32u       // BT_HDR (8) + alt katmanların başlık payı (24)
#define BP_GUARD 16u      // sınırın üstüne pay
#define BP_FLOOR 3072u    // ses paketi belleği bunun altına indirmez (radyodan gelen paketler, olaylar, arayüz)

// SBC çerçevesinin boyu (A2DP belgesi, 12.9). mode: 0 mono, 1 iki kanal, 2 stereo, 3 birleşik stereo
static inline uint32_t bpFrame(int mode, int sub, int blk, int pool) {
  uint32_t ch = mode == 0 ? 1 : 2;
  uint32_t bits = mode < 2 ? (uint32_t)(blk * pool) * ch : (uint32_t)(blk * pool) + (mode == 3 ? (uint32_t)sub : 0);
  return 4 + (uint32_t)sub * ch / 2 + (bits + 7) / 8;
}

// Paket bloğunun boyu. Değerler beklenmedikse 0: kitaplığın istediği boy verilir (yalnızca bellek yer).
static inline uint32_t bpSize(int mode, int sub, int blk, int pool, uint32_t mtu) {
  if (mode < 0 || mode > 3 || (sub != 4 && sub != 8) || (blk != 4 && blk != 8 && blk != 12 && blk != 16)) return 0;
  if (pool < 2 || pool > 250 || mtu < 48 || mtu > 0xFF0) return 0;
  uint32_t f = bpFrame(mode, sub, blk, pool), a = 15 * f, b = mtu + f;
  uint32_t n = (BP_HEAD + (a < b ? a : b) + BP_GUARD + 15) & ~15u;
  return n < BP_BLOCK ? n : BP_BLOCK;
}

#ifdef __cplusplus
extern "C" {
#endif
#ifdef HOST
static volatile uint32_t bpUsed = 0, bpLow = 0, bpLowAt = 0;
#else
extern volatile uint32_t bpUsed;   // son ses paketine gerçekten ayrılan boy (0: kitaplığın 4.112 baytı ya da henüz yok)
extern volatile uint32_t bpLow;    // bellek az olduğu için ertelenen paket sayısı
extern volatile uint32_t bpLowAt;  // sonuncusu (millis)
#endif
#ifdef HOST
static volatile uint32_t bpRate = 0;
#else
extern volatile uint32_t bpRate;   // ses kalitesi: kodlayıcının en yüksek bit hızı, kbps (0: kitaplığın seçtiği, 328)
#endif
#ifdef __cplusplus
}
#endif
