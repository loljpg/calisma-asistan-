#pragma once
// Çevrede görülmüş Wi-Fi ağları: hangisi yeni? (sys/net.h besler, os/hero/sense.h tepki verir; testi hero_host.cpp)
// Adların kendisi değil 32 bitlik özetleri tutulur; 48 ağ = 288 bayt. Dolunca en uzun süredir görülmeyen çıkar.
#include <stdint.h>

struct WifiSeen {
  static const int N = 48, LEARN = 2;  // ilk iki tur çevre öğrenilir, haber verilmez
  uint32_t h[N];
  uint16_t at[N];  // en son görüldüğü tur
  uint8_t n;
  uint16_t turn;
  WifiSeen() : n(0), turn(0) {}
  static uint32_t hash(const char* s) {
    uint32_t v = 2166136261u;
    while (*s) v = (v ^ (uint8_t)*s++) * 16777619u;
    return v;
  }
  // true: ilk kez görüldü ve öğrenme bitti
  bool add(const char* ssid) {
    uint32_t v = hash(ssid);
    int old = 0;
    for (int i = 0; i < n; i++) {
      if (h[i] == v) {
        at[i] = turn;
        return false;
      }
      if ((uint16_t)(turn - at[i]) > (uint16_t)(turn - at[old])) old = i;
    }
    if (n < N) old = n++;
    h[old] = v, at[old] = turn;
    return turn >= LEARN;
  }
};
