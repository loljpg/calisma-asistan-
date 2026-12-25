// Müzik oturumu · Bluetooth ses paketi gerektiği kadar bellek alsın (nedeni ve hesabı: btpaket.h).
// platformio.ini [muzik]: -Wl,--wrap=malloc -Wl,--wrap=SBC_Encoder_Init. Bağlayıcı bu iki işlevin bütün
// çağrılarını buraya yöneltir; ses paketi dışındaki istekler hiç değişmeden geçer.
#include "btpaket.h"
#include <esp_attr.h>
#include <esp_heap_caps.h>
#include <esp_idf_version.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <stddef.h>

#if ESP_IDF_VERSION_MAJOR != 4 || ESP_IDF_VERSION_MINOR != 4
#error "btpaket.c, ESP-IDF 4.4'un derlenmis Bluetooth kitapligina gore yazildi: yeni surumde yerler yeniden dogrulanmali"
#endif

volatile uint32_t bpUsed = 0, bpLow = 0, bpLowAt = 0, bpRate = 0;
static volatile uint32_t bpBytes = 0;  // paketin boyu (0: bilinmiyor, kitaplığın istediği kadar)
static TaskHandle_t bpTask = NULL;  // paketleri hazırlayan görev (BTC)

void* __real_malloc(size_t n);
void __real_SBC_Encoder_Init(void* p);

// Kodek ayarı değişince (kulaklık bağlanınca, akış başlarken) kitaplık bunu BTC görevinde çağırır.
// p: SBC_ENC_PARAMS, A2DP kaynağının durum yapısının 0x30. baytı; o yapıda 0: kodek hazır (1), 4: MTU.
// Kitaplık bit hızını (0xE) her seferinde 328'den başlatır; bit havuzunu gerçek işlev o değerden yeniden hesaplar.
void __wrap_SBC_Encoder_Init(void* p) {
  volatile uint16_t* rate = (volatile uint16_t*)((uint8_t*)p + 0xE);
  uint32_t cap = bpRate;
  if (cap && ((const volatile uint8_t*)p)[0x10] == 0 && *rate > cap) *rate = (uint16_t)cap;
  __real_SBC_Encoder_Init(p);
  const volatile int16_t* e = (const volatile int16_t*)p;  // 2 bayt aralıkla: 1 kanal kipi, 2 alt bant, 4 blok, 6 bit havuzu
  const volatile uint8_t* st = (const volatile uint8_t*)p - 0x30;
  uint8_t msbc = ((const volatile uint8_t*)p)[0x10];
  uint32_t n = msbc || st[0] != 1 ? 0 : bpSize(e[1], e[2], e[4], e[6], *(const volatile uint16_t*)(st + 4));
  bpTask = xTaskGetCurrentTaskHandle();
  bpBytes = n;
  bpUsed = 0;
}

static void* bpTake(void) {
  uint32_t n = bpBytes;
  void* p = heap_caps_get_free_size(MALLOC_CAP_8BIT) >= n + BP_FLOOR ? __real_malloc(n) : NULL;
  if (p) {
    bpUsed = n;
  } else {
    bpLowAt = (uint32_t)(esp_timer_get_time() / 1000);
    bpLow = bpLow + 1;
  }
  return p;
}

void* IRAM_ATTR __wrap_malloc(size_t n) {
  if (n != BP_BLOCK || !bpBytes || xTaskGetCurrentTaskHandle() != bpTask) return __real_malloc(n);
  return bpTake();
}
