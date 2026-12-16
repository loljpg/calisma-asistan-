#pragma once
// Futbol · telefon kumandaları (UDP). İki yuva: ilk bağlanan telefon 0, ikincisi 1. Ayrı görev yok:
// soket her karede beklemeden okunur. 4 sn paket gelmeyen telefonun yuvası boşalır.
#include "fb_proto.h"
#include <vector>
#ifndef HOST
#include <lwip/sockets.h>
#endif

struct FbPad {
  uint32_t ip = 0;     // ağ bayt sırası
  uint16_t port = 0;   // 0: boş
  uint32_t lastPkt = 0;
  uint16_t seq = 0;
  bool haveSeq = false;
  float jx = 0, jy = 0;
  uint8_t held = 0;
  uint8_t pauseEdge = 0;  // duraklat tuşuna basıldı (uygulama tüketir)
  uint16_t appVer = 0;
  uint8_t evSeq = 0, ev = 0;  // telefona giden son titreşim
  bool welcome = false;       // 'W' yollanacak
};
static FbPad fbPads[2];
#ifndef HOST
static int fbSock = -1;
#else
static std::vector<std::vector<uint8_t>> fbHostSent;
#endif

// Ad düzenleme istekleri ('N', 'E'): yuvası olmayan telefondan da gelir (fb_app.h bağlar)
static void (*fbNameReq)(const uint8_t* b, size_t n, uint32_t ip, uint16_t port) = nullptr;

static inline uint16_t fbRd16(const uint8_t* p) { return (uint16_t)(p[0] | p[1] << 8); }

static void fbPadReset(FbPad& p) { p = FbPad(); }

// Gelen paket
static void fbOnPacket(const uint8_t* b, size_t n, uint32_t ip, uint16_t port, uint32_t now) {
  if (n < 4 || b[0] != 'F' || b[1] != 'B' || b[2] != FB_VER) return;
  char type = (char)b[3];
  int s = -1;
  for (int i = 0; i < 2; i++)
    if (fbPads[i].port && fbPads[i].ip == ip) s = i;  // aynı telefon (uygulama yeniden açıldıysa port değişir)
  if (type == 'N' || type == 'E') {
    if (fbNameReq) fbNameReq(b, n, ip, port);
    if (s >= 0 && fbPads[s].port == port) fbPads[s].lastPkt = now;
    return;
  }
  if (type == 'H') {
    if (s < 0)
      for (int i = 0; i < 2 && s < 0; i++)
        if (!fbPads[i].port) s = i;
    if (s < 0) return;  // iki yuva dolu
    FbPad& p = fbPads[s];
    if (p.port != port) p.haveSeq = false, p.held = 0;
    p.ip = ip, p.port = port, p.lastPkt = now;
    if (n >= 6) p.appVer = fbRd16(b + 4);
    p.welcome = true;
    return;
  }
  if (s < 0 || fbPads[s].port != port) return;
  FbPad& p = fbPads[s];
  p.lastPkt = now;
  if (type == 'I' && n >= 9) {
    uint16_t seq = fbRd16(b + 4);
    if (p.haveSeq && (int16_t)(seq - p.seq) <= 0) return;  // eski ya da tekrar
    p.haveSeq = true, p.seq = seq;
    p.jx = (int8_t)b[6] / 100.0f, p.jy = (int8_t)b[7] / 100.0f;
    uint8_t h = b[8];
    if ((h & FB_B_PAUSE) && !(p.held & FB_B_PAUSE)) p.pauseEdge = 1;
    p.held = h;
  } else if (type == 'Q') {
    fbPadReset(p);
  }
}

static void fbSendAddr(uint32_t ip, uint16_t port, const uint8_t* b, size_t n) {
  if (!port) return;
#ifndef HOST
  if (fbSock < 0) return;
  sockaddr_in to{};
  to.sin_family = AF_INET;
  to.sin_port = htons(port);
  to.sin_addr.s_addr = ip;
  sendto(fbSock, b, n, 0, (sockaddr*)&to, sizeof to);
#else
  (void)ip;
  fbHostSent.push_back(std::vector<uint8_t>(b, b + n));
#endif
}
static void fbSendTo(const FbPad& p, const uint8_t* b, size_t n) { fbSendAddr(p.ip, p.port, b, n); }

static bool fbNetOpen() {
#ifndef HOST
  if (fbSock >= 0) return true;
  fbSock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  sockaddr_in me{};
  me.sin_family = AF_INET;
  me.sin_port = htons(FB_PORT);
  me.sin_addr.s_addr = htonl(INADDR_ANY);
  if (fbSock < 0 || bind(fbSock, (sockaddr*)&me, sizeof me) < 0) {
    if (fbSock >= 0) close(fbSock);
    fbSock = -1;
    return false;
  }
  fcntl(fbSock, F_SETFL, fcntl(fbSock, F_GETFL, 0) | O_NONBLOCK);
#endif
  return true;
}

// Gelenleri oku (her karede; beklemez) ve sessiz telefonları düşür
static void fbNetPoll(uint32_t now) {
#ifndef HOST
  if (fbSock >= 0) {
    uint8_t buf[128];
    for (int i = 0; i < 48; i++) {
      sockaddr_in from{};
      socklen_t fl = sizeof from;
      int n = recvfrom(fbSock, buf, sizeof buf, MSG_DONTWAIT, (sockaddr*)&from, &fl);
      if (n <= 0) break;
      fbOnPacket(buf, (size_t)n, from.sin_addr.s_addr, ntohs(from.sin_port), now);
    }
  }
#endif
  for (auto& p : fbPads)
    if (p.port && now - p.lastPkt > 4000) fbPadReset(p);
}
