#pragma once
// DAXEN VANE sistem katmanı · Tilki avı (yön bulma). Hesaplar core/huntcalc.h, ayrıntı docs/radar.md.
// Hedef: Radar listesindeki bir Wi-Fi cihazı. Kart hedefin modeme yolladığı her paketin sinyalini
// dinler (radar.h'deki dinleme; yön bulurken sürekli açık) ve hedefi 100 ms'de bir pingler ki uyuyan
// telefon da konuşsun. Üç kip:
//   dönerek: 3 sn hazırlık, sonra 8 × 1,5 sn; her dilimin başında beyaz ışık çakar, kişi 45° sağa döner
//   telefonla: Gözcü'nün pusulası ('Y' paketi) açıyı verir; kişi kendi hızında bir tur döner
//   sıcak-soğuk: ışık yaklaştıkça hızlı yanıp söner (kırmızı: güçlü, mavi: zayıf)
// Kartta hoparlör yok: bütün "bip"ler ışıktır.

#define HT_ICMP_ID 0x4854
static FoxHunt htF;
static uint8_t htOp = HT_OFF;
static bool htPhone = false;  // telefondan başlatıldı: durum 'y' ile gider
static uint32_t htT0 = 0, htPingAt = 0, htLedAt = 0, htHeardAt = 0;
static uint16_t htTail = 0;
static uint32_t htPk = 0;
static int htLast = 0;
static int16_t htAz = -1;
static uint32_t htAzAt = 0;
static int htSock = -1;
static uint8_t htIp[4];
static bool htLedOn = false;

static int htStepAt(uint32_t ms) {  // dönerek: -1 hazırlık, 0..7, 8 bitti
  uint32_t t = ms - htT0;
  if (t < 3000) return -1;
  int s = (t - 3000) / HT_STEP_MS;
  return s > HT_BINS ? HT_BINS : s;
}
static void htPingClose() {
  if (htSock >= 0) lwip_close(htSock);
  htSock = -1;
}
static void htPing() {
  if (!htIp[0]) return;
  if (htSock < 0) {
    htSock = lwip_socket(AF_INET, SOCK_RAW, IPPROTO_ICMP);
    if (htSock < 0) return;
    int fl = lwip_fcntl(htSock, F_GETFL, 0);
    lwip_fcntl(htSock, F_SETFL, fl | O_NONBLOCK);
  }
  uint8_t buf[64];
  for (int i = 0; i < 8 && lwip_recvfrom(htSock, buf, sizeof buf, MSG_DONTWAIT, nullptr, nullptr) > 0; i++) {
  }
  static uint16_t seq = 0;
  uint8_t pkt[sizeof(struct icmp_echo_hdr) + 8] = {0};
  auto* h = (struct icmp_echo_hdr*)pkt;
  ICMPH_TYPE_SET(h, ICMP_ECHO);
  ICMPH_CODE_SET(h, 0);
  h->id = lwip_htons(HT_ICMP_ID);
  h->seqno = lwip_htons(++seq);
  h->chksum = inet_chksum(pkt, sizeof pkt);
  struct sockaddr_in to = {};
  to.sin_family = AF_INET;
  memcpy(&to.sin_addr.s_addr, htIp, 4);
  lwip_sendto(htSock, pkt, sizeof pkt, MSG_DONTWAIT, (struct sockaddr*)&to, sizeof to);
}

static void htSvc() {
  if (htOp == HT_OFF) return;
  uint32_t ms = millis();
  if (WiFi.status() != WL_CONNECTED || !agHeld()) {
    htStop();
    return;
  }
  // gelen paketler
  uint16_t head;
  int8_t q[AG_HT_Q];
  int n = 0;
  portENTER_CRITICAL(&agSnMux);
  head = agHtHead;
  uint16_t lost = (uint16_t)(head - htTail);
  if (lost > AG_HT_Q) htTail = head - AG_HT_Q;
  for (; htTail != head; htTail++) q[n++] = agHtQ[htTail % AG_HT_Q];
  portEXIT_CRITICAL(&agSnMux);
  int step = htOp == HT_TURN ? htStepAt(ms) : 0;
  for (int i = 0; i < n; i++) {
    int r = q[i];
    htF.feed(r);
    htPk++, htLast = r, htHeardAt = ms;
    if (htOp == HT_TURN && step >= 0 && step < HT_BINS) htF.add(step * 45.f, r);
    else if (htOp == HT_PHONE && htAz >= 0 && ms - htAzAt < 1000) htF.add(htAz, r);
  }
  if (ms - htPingAt >= 100) {
    htPingAt = ms;
    htPing();
  }
  // ışık: dönerken her dilimin başında beyaz çakma, bitince yeşil (iyi) ya da sarı (zayıf);
  // sıcak-soğuk: yanıp sönme hızı sinyalle
  if (htOp == HT_TURN) {
    static int lastStep = -2;
    if (step != lastStep) {
      if (step >= 0 && step < HT_BINS) sysLedPulse(255, 255, 255, 180);
      else if (step == HT_BINS) {
        float b, d;
        bool ok = htF.result(b, d);
        int qy = ok ? FoxHunt::quality(d) : 0;
        sysLedPulse(qy == 2 ? 0 : 200, qy ? 200 : 0, 0, 1500);
      }
      lastStep = step;
    }
  } else if (htOp == HT_HOT) {
    bool heard = ms - htHeardAt < 2000;
    uint16_t half = heard ? htBlinkMs(htF.ema) : 900;
    if (ms - htLedAt >= half) {
      htLedAt = ms;
      htLedOn = !htLedOn;
      if (htLedOn) {
        float t = heard ? constrain((htF.ema + 90.f) / 55.f, 0.f, 1.f) : 0;
        sysLedPulse((uint8_t)(255 * t), 0, (uint8_t)(255 * (1 - t)), half);
      }
    }
  }
}

// --- Arayüzün çağırdıkları (core/sysapi.h) ---
static bool htStart(const uint8_t* mac, uint8_t op, bool fromPhone) {
  if (op == HT_OFF || op > HT_HOT || WiFi.status() != WL_CONNECTED) return false;
  const RadDev* d = nullptr;
  for (auto& x : agList)
    if (!x.ble && !memcmp(x.mac, mac, 6)) d = &x;
  if (!d || d->self) return false;
  memcpy(htIp, d->ip, 4);
  htF = FoxHunt();
  htOp = op;
  htPhone = fromPhone;
  htT0 = millis();
  htPk = 0, htLast = 0, htHeardAt = 0;
  portENTER_CRITICAL(&agSnMux);
  memcpy(agHtMac, mac, 6);
  htTail = agHtHead;
  agHtOn = true;
  portEXIT_CRITICAL(&agSnMux);
  sysLog("yön", String(op == HT_TURN ? "dönerek" : op == HT_PHONE ? "telefon pusulasıyla" : "sıcak-soğuk") +
                    " yön bulma: " + macText(mac));
  return true;
}
static void htStop() {
  if (htOp == HT_OFF) return;
  htOp = HT_OFF;
  agHtOn = false;
  htPingClose();
  htAz = -1;
}
static uint8_t htOpGet() { return htOp; }
static const FoxHunt& htGet() { return htF; }
static int htStepGet() { return htOp == HT_TURN ? htStepAt(millis()) : 0; }
static int htStepLeftMs() {
  uint32_t t = millis() - htT0;
  if (t < 3000) return 3000 - t;
  return HT_STEP_MS - (t - 3000) % HT_STEP_MS;
}
static int htRssiNow() { return htHeardAt && millis() - htHeardAt < 2000 ? (int)lroundf(htF.ema) : 0; }
static int htAzimuth() { return htAz >= 0 && millis() - htAzAt < 1500 ? htAz : -1; }
static uint32_t htPackets() { return htPk; }
// Gözcü'den (sys/vanelink.h)
static void htCompass(int deg) {
  htAz = (int16_t)(((deg % 360) + 360) % 360);
  htAzAt = millis();
}
static const uint8_t* htTarget() { return agHtMac; }
static int htPack(uint8_t* o, int cap) {
  int8_t bins[HT_BINS];
  for (int i = 0; i < HT_BINS; i++) bins[i] = htF.cnt[i] ? (int8_t)lroundf(htF.mean(i)) : 0;
  float b = -1, d = 0;
  if (!htF.result(b, d)) b = -1;
  return vlHunt(agHtMac, htOp, htOp == HT_TURN ? std::max(0, htStepAt(millis())) : 0, htRssiNow(), htF.trend(), bins,
                b < 0 ? -1 : (int)lroundf(b), (int)lroundf(d), htPk, o, cap);
}

// Radar servisinin tamamı: liste ve tarama, düğüm raporları, yön bulma (çekirdekte tek servis)
static void agSvcAll() {
  agSvc();
  dnSvc();
  htSvc();
}
