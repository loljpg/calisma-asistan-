#pragma once
// Ek ESP32 düğümleri: kartın Wi-Fi'sine bağlanan sıradan ESP32'ler (src/node/). Her biri kendi
// yerinden duyduğu Wi-Fi istasyonlarının ve Bluetooth (BLE) cihazlarının sinyalini 2 sn'de bir
// yerel ağa yayar; kart (sys/nodes.h) toplar, Gözcü haritada konuma çevirir. Bilgisayarda test edilir.
//
// UDP 47811, yayın (255.255.255.255). Paket: "DN" | sürüm 1 | 'r' | düğüm MAC 6 | ad boyu u8 | ad |
//   n u8 | n × (MAC 6 | sinyal i8 | tür u8 (0 Wi-Fi, 1 BLE) | ad boyu u8 | ad (yalnızca BLE, en çok 20))
// Bir pakette en çok 40 kayıt (1 KB altında).
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#define DN_PORT 47811
#define DN_VER 1
#define DN_MAX 40
#define DN_NAME 20

struct DnItem {
  uint8_t mac[6];
  int8_t rssi;
  uint8_t kind;  // 0 Wi-Fi, 1 BLE
  std::string name;
};
struct DnReport {
  uint8_t node[6];
  std::string name;
  std::vector<DnItem> items;
};

static int dnCut(const std::string& s, int max) {  // UTF-8 harfini bölmeden
  int c = (int)s.size() < max ? (int)s.size() : max;
  if (c == (int)s.size()) return c;
  while (c > 0 && ((uint8_t)s[c] & 0xC0) == 0x80) c--;
  return c;
}

static int dnEncode(const DnReport& r, uint8_t* o, int cap) {
  int n = 0;
  auto put = [&](int v) {
    if (n >= cap) return false;
    o[n++] = (uint8_t)v;
    return true;
  };
  put('D'), put('N'), put(DN_VER), put('r');
  for (int i = 0; i < 6; i++) put(r.node[i]);
  int l = dnCut(r.name, DN_NAME);
  put(l);
  for (int i = 0; i < l; i++) put(r.name[i]);
  int cnt = (int)r.items.size() < DN_MAX ? (int)r.items.size() : DN_MAX;
  put(cnt);
  for (int k = 0; k < cnt; k++) {
    const DnItem& it = r.items[k];
    for (int i = 0; i < 6; i++) put(it.mac[i]);
    put((uint8_t)it.rssi), put(it.kind);
    int nl = it.kind == 1 ? dnCut(it.name, DN_NAME) : 0;
    put(nl);
    for (int i = 0; i < nl; i++) put(it.name[i]);
  }
  return n < cap ? n : 0;  // sığmadıysa 0
}

static bool dnDecode(const uint8_t* b, int len, DnReport& r) {
  int p = 0;
  auto get = [&](int& v) {
    if (p >= len) return false;
    v = b[p++];
    return true;
  };
  if (len < 12 || b[0] != 'D' || b[1] != 'N' || b[2] != DN_VER || b[3] != 'r') return false;
  p = 4;
  memcpy(r.node, b + p, 6);
  p += 6;
  int l;
  if (!get(l) || l > DN_NAME || p + l > len) return false;
  r.name.assign((const char*)b + p, l);
  p += l;
  int cnt;
  if (!get(cnt) || cnt > DN_MAX) return false;
  r.items.clear();
  for (int k = 0; k < cnt; k++) {
    DnItem it;
    if (p + 9 > len) return false;
    memcpy(it.mac, b + p, 6);
    p += 6;
    it.rssi = (int8_t)b[p++];
    it.kind = b[p++];
    int nl = b[p++];
    if (nl > DN_NAME || p + nl > len || it.kind > 1) return false;
    it.name.assign((const char*)b + p, nl);
    p += nl;
    r.items.push_back(it);
  }
  return p == len;
}
