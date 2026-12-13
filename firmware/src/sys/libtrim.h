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
// WIFI_PROV_EVENT: Arduino'nun WiFiGeneric'i olay döngüsünü kurarken telefonla Wi-Fi kurulumu
// (provisioning) olaylarına da kaydolur; bu tek adın tanımı için wifi_provisioning, protocomm ve
// protobuf parçaları yazılıma giriyordu. Kart o kurulumu hiç kullanmaz (Wi-Fi Ayarlar'dan girilir).
// Adı burada tanımlayınca bağlayıcı o kütüphaneleri hiç almaz; kayıt yine olur, olay hiç gelmez.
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
ESP_EVENT_DEFINE_BASE(WIFI_PROV_EVENT);  // bildirimi wifi_provisioning/manager.h (WiFi.h) yapar, C bağlantılı
