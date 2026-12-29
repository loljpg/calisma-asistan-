#pragma once
// DAXEN VANE sistem katmanı · Kullanılmayan kütüphane parçalarının yerine küçük karşılıklar.
// platformio.ini'deki -Wl,--wrap=<ad> bağlayıcıya o işleve yapılan bütün çağrıları __wrap_<ad>'a
// yönlendirtir; asıl işlev artık çağrılmadığı için yazılıma girmez.
//
// sscanf (yaklaşık 10 KB) ve siscanf (yaklaşık 8 KB): yazılımda yalnızca saat diliminin ("<+03>-3")
// çözümlenmesi ve ESP-IDF'in birkaç sürüm okuması kullanıyor. Yerine core/miniscan.h (tamsayı, küme ve
// %n; C kütüphanesiyle karşılaştırmalı test).
// mbedtls_ssl_handshake_server_step (7 KB): kart hiçbir zaman TLS sunucusu olmaz (web sunucusu
// yerel ağda düz HTTP). Çağrılırsa "özellik yok" hatası döner.
// vfprintf ve vfiprintf (25 KB): dosyaya yazan printf ailesi; yalnız kütüphane günlükleri ve Lua kullanıyor. Yerine
// core/miniprint.h: snprintf ile belleğe, oradan dosyaya. svfiprintf (10 KB): ondalıksız snprintf; ondalıklı olanı
// (_svfprintf_r) zaten yazılımda ve aynı işi yapıyor, ona yönlenir.
// mbedtls_strerror (15 KB) ve esp_err_to_name (7,5 KB): hata adları tablosu; yerine sık görülenler ve hata numarası.
// strerror (3 KB): aynı biçimde küçük tablo. strptime (2 KB): HTTPClient çerez tarihi için istiyor; kart çerez saklamaz.
extern "C" int __wrap_sscanf(const char* s, const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int n = miniVscan(s, fmt, ap);
  va_end(ap);
  return n;
}
extern "C" int __wrap_siscanf(const char* s, const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  int n = miniVscan(s, fmt, ap);
  va_end(ap);
  return n;
}
extern "C" int __wrap_mbedtls_ssl_handshake_server_step(void*) { return -0x7080; }  // MBEDTLS_ERR_SSL_FEATURE_UNAVAILABLE

struct _reent;
extern "C" int _svfprintf_r(struct _reent*, FILE*, const char*, va_list);
extern "C" int __wrap__vfprintf_r(struct _reent*, FILE* f, const char* fmt, va_list ap) { return miniVfprintf(f, fmt, ap); }
extern "C" int __wrap__vfiprintf_r(struct _reent*, FILE* f, const char* fmt, va_list ap) { return miniVfprintf(f, fmt, ap); }
extern "C" int __wrap__svfiprintf_r(struct _reent* r, FILE* f, const char* fmt, va_list ap) { return _svfprintf_r(r, f, fmt, ap); }
extern "C" void __wrap_mbedtls_strerror(int e, char* b, size_t n) { miniTlsErr(e, b, n); }
extern "C" const char* __wrap_esp_err_to_name(int e) {
  static char b[20];
  return miniEspErr(e, b, sizeof b);
}
extern "C" char* __wrap_strerror(int e) {
  static char b[20];
  return (char*)miniErrno(e, b, sizeof b);
}
extern "C" char* __wrap_strptime(const char*, const char*, struct tm* t) {
  memset(t, 0, sizeof *t);
  return nullptr;
}
