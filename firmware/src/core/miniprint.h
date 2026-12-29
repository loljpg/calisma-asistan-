#pragma once
// C kütüphanesinin ve ESP-IDF'in büyük parçalarının küçük karşılıkları (sys/libtrim.h bağlayıcıda bunları onların
// yerine koyar; bilgisayarda test edilir). Donanım ve bellek kullanmaz, miniVfprintf dışında.
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

// Dosyaya yazan printf: önce belleğe biçimler (snprintf zaten yazılımda), sonra yazar. 128 baytı aşan satır yığından
// (heap) geçici yer alır; yer yoksa ilk 127 baytı yazar.
static int miniVfprintf(FILE* f, const char* fmt, va_list ap) {
  char k[128], *b = k;
  va_list kop;
  va_copy(kop, ap);
  int n = vsnprintf(k, sizeof k, fmt, ap), yaz = n;
  if (n >= (int)sizeof k) {
    b = (char*)malloc(n + 1);
    if (b) vsnprintf(b, n + 1, fmt, kop);
    else b = k, yaz = sizeof k - 1;
  }
  va_end(kop);
  if (yaz > 0 && fwrite(b, 1, yaz, f) != (size_t)yaz) n = -1;
  if (b != k) free(b);
  return n;
}

struct MiniAd {
  uint16_t no;
  const char* ad;
};
template <size_t N>
static const char* miniAd(const MiniAd (&t)[N], uint32_t no) {  // no 0 bulunmaz
  for (size_t i = 0; i < N; i++)
    if (t[i].no == no) return t[i].ad;
  return nullptr;
}

// ESP-IDF hata kodu: kartta görülebilecekler adıyla, kalanı numarasıyla
static const char* miniEspErr(int e, char* b, size_t n) {
  static const MiniAd T[] = {
      {0x101, "ESP_ERR_NO_MEM"},     {0x102, "ESP_ERR_INVALID_ARG"},       {0x103, "ESP_ERR_INVALID_STATE"},
      {0x104, "ESP_ERR_INVALID_SIZE"}, {0x105, "ESP_ERR_NOT_FOUND"},       {0x106, "ESP_ERR_NOT_SUPPORTED"},
      {0x107, "ESP_ERR_TIMEOUT"},    {0x109, "ESP_ERR_INVALID_CRC"},       {0x1502, "ESP_ERR_OTA_SELECT_INFO_INVALID"},
      {0x1503, "ESP_ERR_OTA_VALIDATE_FAILED"}, {0x6001, "ESP_ERR_FLASH_OP_FAIL"}, {0x6002, "ESP_ERR_FLASH_OP_TIMEOUT"}};
  if (e == 0) return "ESP_OK";
  if (e == -1) return "ESP_FAIL";
  if (const char* s = miniAd(T, e)) return s;
  snprintf(b, n, "hata 0x%x", (unsigned)e);
  return b;
}

// Dosya hatası (errno): Lua'nın dosya açamama iletisinde görünür
static const char* miniErrno(int e, char* b, size_t n) {
  static const MiniAd T[] = {{2, "No such file or directory"}, {5, "I/O error"}, {12, "Not enough space"}, {13, "Permission denied"},
                             {17, "File exists"}, {21, "Is a directory"}, {24, "File descriptor value too large"}, {28, "No space left on device"}};
  if (const char* s = e > 0 ? miniAd(T, e) : nullptr) return s;
  snprintf(b, n, "errno %d", e);
  return b;
}

// Şifreli bağlantı hatası (mbedTLS): "sertifika doğrulanamadı (-0x2700)". Kod iki parçadır: üst (TLS) ve alt (ağ, sayı)
static void miniTlsErr(int e, char* b, size_t n) {
  static const MiniAd T[] = {
      {0x2700, "sertifika doğrulanamadı"}, {0x6800, "zaman aşımı"},           {0x7200, "bozuk kayıt"},
      {0x7280, "bağlantı kapandı"},        {0x7780, "sunucu bağlantıyı reddetti"}, {0x7880, "sunucu kapattı"},
      {0x7f00, "bellek yetmedi"},          {0x42, "soket açılamadı"},         {0x44, "bağlanılamadı"},
      {0x4c, "veri alınamadı"},            {0x4e, "veri gönderilemedi"},      {0x50, "bağlantı koptu"},
      {0x52, "sunucu adı bulunamadı"},     {0x10, "bellek yetmedi"}};
  if (!n) return;
  uint32_t v = e < 0 ? 0u - (uint32_t)e : (uint32_t)e;
  const char* s = miniAd(T, v & 0xff80);
  if (!s) s = miniAd(T, v & 0x7f);
  if (s) snprintf(b, n, "%s (-0x%04x)", s, (unsigned)v);
  else snprintf(b, n, "TLS hatası -0x%04x", (unsigned)v);
}
