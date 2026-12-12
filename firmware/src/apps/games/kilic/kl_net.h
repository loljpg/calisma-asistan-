#pragma once
// Gölge Kılıcı · telefon bağlantısı (UDP). Yalnız oyun ekranı açıkken dinler; kapanınca soket kapanır.
// Ayrı görev yok: soket her karede beklemeden okunur (ESP32'nin AsyncUDP'si kapanmayan bir görev
// açardı). Örnekler bir halkaya yazılır, hareket tanıma aynı karede boşaltır. Telefon her pakette son 3
// örneği yollar: arada düşen paketin örneğini sonraki taşır; sıra numarası tekrarları eler.
#include "kl_proto.h"
#ifndef HOST
#include <lwip/sockets.h>
#endif

struct KlSample {
  uint32_t t;  // telefon saati (ms, taşma açılmış)
  int16_t g[3], a[3];
};
static const int KL_RING = 64;

struct KlLink {
  volatile uint16_t head = 0, tail = 0;  // halka: paket okuyucu yazar, hareket tanıma okur
  KlSample ring[KL_RING];
  volatile bool haveSeq = false;
  volatile uint16_t lastSeq = 0;
  volatile uint32_t lastPkt = 0, lastHello = 0;  // CYD saati
  volatile uint32_t pkts = 0, samples = 0, lost = 0;
  volatile int choiceId = -1, choiceIdx = -1;
  volatile bool quit = false, helloNew = false;
  uint32_t phoneT = 0;   // taşma açma
  uint16_t phoneLast = 0;
  bool phoneTInit = false;
  uint32_t peerIp = 0;   // telefon (ağ bayt sırası)
  uint16_t peerPort = 0;
  uint16_t appVer = 0;
  uint32_t oldAppAt = 0;  // başka sürümde bir telefon uygulaması yazdı (güncellenmeli)
  // saniyelik ölçüm (gösterge)
  uint32_t rateAt = 0, ratePkts = 0, rateSamples = 0, rateLost = 0;
  uint16_t hz = 0, lossPct = 0;
};
static KlLink* KLL = nullptr;
static volatile bool klNetOn = false;  // paket görevi bunu görünce KLL'ye dokunmaz
#ifndef HOST
static int klSock = -1;
#else
static std::vector<std::vector<uint8_t>> klHostSent;  // testler: CYD'nin yolladıkları
#endif

static inline uint16_t klRd16(const uint8_t* p) { return (uint16_t)(p[0] | p[1] << 8); }
static inline void klWr16(uint8_t* p, uint16_t v) { p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8); }
static inline void klWr32(uint8_t* p, uint32_t v) {
  for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i));
}

static void klSendRaw(const uint8_t* b, size_t n) {
  if (!KLL || !KLL->peerPort) return;
#ifndef HOST
  if (klSock < 0) return;
  sockaddr_in to{};
  to.sin_family = AF_INET;
  to.sin_port = htons(KLL->peerPort);
  to.sin_addr.s_addr = KLL->peerIp;
  sendto(klSock, b, n, 0, (sockaddr*)&to, sizeof to);
#else
  klHostSent.push_back(std::vector<uint8_t>(b, b + n));
#endif
}

// Gelen paket (oyunun kendi görevinde, her karede)
static void klOnPacket(const uint8_t* b, size_t n, uint32_t ip, uint16_t port) {
  if (!klNetOn) return;
  KlLink* L = KLL;
  if (!L || n < 4 || b[0] != 'G' || b[1] != 'K') return;
  uint32_t now = millis();
  if (b[2] != KL_VER) {  // eski (ya da yeni) telefon uygulaması: anlaşamayız, menü uyarır
    bool probe = b[3] == 'H' && n >= 7 && b[6] == KL_VER;  // yeni uygulama eski CYD'leri yokluyor: o bizimle konuşur
    if (!probe) L->oldAppAt = now ? now : 1;
    return;
  }
  char type = (char)b[3];
  if (type == 'H') {
    if (n >= 6) L->appVer = klRd16(b + 4);
    // ilk gelen telefon bağlanır; aynı telefon port değiştirirse (uygulama yeniden açıldı) güncellenir
    if (!L->peerPort || L->peerIp == ip || now - L->lastPkt > 3000) {
      if (L->peerIp != ip || L->peerPort != port) L->haveSeq = false;
      L->peerIp = ip;
      L->peerPort = port;
      L->lastHello = now;
      L->lastPkt = now;
      L->helloNew = true;
      L->quit = false;
    }
    return;
  }
  if (ip != L->peerIp || port != L->peerPort) return;  // başka biri
  L->lastPkt = now;
  L->pkts++;
  if (type == 'S' && n >= 5) {
    int cnt = b[4];
    if (cnt > 4 || n < (size_t)(5 + cnt * 16)) return;
    // en yeni önde: eskiden yeniye yaz
    for (int i = cnt - 1; i >= 0; i--) {
      const uint8_t* s = b + 5 + i * 16;
      uint16_t seq = klRd16(s);
      if (L->haveSeq) {
        int16_t df = (int16_t)(seq - L->lastSeq);
        if (df <= 0) continue;  // gördük
        if (df > 1) L->lost += df - 1;
      }
      L->haveSeq = true;
      L->lastSeq = seq;
      uint16_t nh = (uint16_t)((L->head + 1) % KL_RING);
      if (nh == L->tail) return;  // dolu: oyun boşaltmıyor (duraklatılmış)
      KlSample& o = L->ring[L->head];
      o.t = klRd16(s + 2);  // açma okuyanda
      for (int k = 0; k < 3; k++) o.g[k] = (int16_t)klRd16(s + 4 + 2 * k), o.a[k] = (int16_t)klRd16(s + 10 + 2 * k);
      L->head = nh;
      L->samples++;
    }
  } else if (type == 'C' && n >= 6) {
    L->choiceId = b[4];
    L->choiceIdx = b[5];
  } else if (type == 'Q') {
    L->quit = true;
  }
}

static bool klNetOpen() {
  if (KLL) return true;
  KLL = new (std::nothrow) KlLink();
  if (!KLL) return false;
#ifndef HOST
  klSock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  sockaddr_in me{};
  me.sin_family = AF_INET;
  me.sin_port = htons(KL_PORT);
  me.sin_addr.s_addr = htonl(INADDR_ANY);
  if (klSock < 0 || bind(klSock, (sockaddr*)&me, sizeof me) < 0) {
    if (klSock >= 0) close(klSock);
    klSock = -1;
    delete KLL;
    KLL = nullptr;
    return false;
  }
  fcntl(klSock, F_SETFL, fcntl(klSock, F_GETFL, 0) | O_NONBLOCK);
#endif
  klNetOn = true;
  return true;
}
static void klNetClose() {
  if (!KLL) return;
  klNetOn = false;
#ifndef HOST
  if (klSock >= 0) close(klSock);
  klSock = -1;
#endif
  delete KLL;
  KLL = nullptr;
}
// Gelenleri oku (her karede; beklemez)
static void klNetPoll() {
#ifndef HOST
  if (klSock < 0 || !KLL) return;
  uint8_t buf[96];
  for (int i = 0; i < 64; i++) {
    sockaddr_in from{};
    socklen_t fl = sizeof from;
    int n = recvfrom(klSock, buf, sizeof buf, MSG_DONTWAIT, (sockaddr*)&from, &fl);
    if (n <= 0) break;
    klOnPacket(buf, (size_t)n, from.sin_addr.s_addr, ntohs(from.sin_port));
  }
#endif
}
static bool klLinked() { return KLL && KLL->peerPort && !KLL->quit && millis() - KLL->lastPkt < 2500; }

// Halkadan bir örnek (telefon saatini 32 bite açar)
static bool klNextSample(KlSample& s) {
  KlLink* L = KLL;
  if (!L || L->tail == L->head) return false;
  s = L->ring[L->tail];
  L->tail = (uint16_t)((L->tail + 1) % KL_RING);
  uint16_t t16 = (uint16_t)s.t;
  if (!L->phoneTInit) {
    L->phoneT = t16;
    L->phoneTInit = true;
  } else L->phoneT += (uint16_t)(t16 - L->phoneLast);
  L->phoneLast = t16;
  s.t = L->phoneT;
  return true;
}
static void klRateTick() {
  KlLink* L = KLL;
  if (!L) return;
  uint32_t now = millis();
  if (now - L->rateAt < 1000) return;
  uint32_t dS = L->samples - L->rateSamples, dL = L->lost - L->rateLost;
  L->hz = (uint16_t)(dS * 1000 / std::max<uint32_t>(1, now - L->rateAt));
  L->lossPct = (uint16_t)(dS + dL ? dL * 100 / (dS + dL) : 0);
  L->rateAt = now;
  L->rateSamples = L->samples;
  L->rateLost = L->lost;
}

// CYD → telefon
static void klSendWelcome(uint32_t best) {
  uint8_t b[16] = {'G', 'K', KL_VER, 'W'};
  klWr16(b + 4, (uint16_t)FW_BUILD);
  klWr32(b + 6, best);
  klSendRaw(b, 10);
}
static bool klOldApp() { return KLL && KLL->oldAppAt && millis() - KLL->oldAppAt < 4000 && !(KLL->peerPort && millis() - KLL->lastPkt < 2500); }
static void klSendState(const KlGame& g, uint8_t phase, uint8_t calStep, uint8_t extraFlags = 0) {
  uint8_t b[64] = {'G', 'K', KL_VER, 'T'};
  int i = 4;
  b[i++] = phase;
  b[i++] = g.hearts;
  klWr32(b + i, g.score), i += 4;
  b[i++] = g.effMult();
  klWr16(b + i, g.wave), i += 2;
  b[i++] = calStep;
  b[i++] = (uint8_t)(g.flags() | extraFlags);
  uint32_t now = millis();
  klWr32(b + i, now), i += 4;
  b[i++] = g.offerId;
  for (int k = 0; k < 3; k++) b[i++] = g.offer[k];
  int n = std::min<int>(4, g.evN);
  b[i++] = (uint8_t)n;
  for (int k = g.evN - n; k < g.evN; k++) {
    const KlEv& e = g.ev[k];
    klWr16(b + i, e.seq), i += 2;
    b[i++] = e.code;
    b[i++] = e.val;
    klWr16(b + i, (uint16_t)std::min<uint32_t>(65535, now - e.t)), i += 2;
  }
  klSendRaw(b, (size_t)i);
}
