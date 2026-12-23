#pragma once
// Telefondan müzik · telefonla bağ: eşleşme, gelen paketlerin yerine konması, komut kuyruğu, durum paketi.
// Ağ yuvasından bağımsız (net.h onu akRx/akNetTick ile besler; test/host/akis_ui.cpp elle). Ağ görevi yazar,
// arayüz okur: ses halkası dışındaki her şey akNetMtx ile korunur.
#include <Arduino.h>
#include "proto.h"

static AkRing akRing;
static AkDecoder akDec;
static SemaphoreHandle_t akNetMtx = nullptr;   // bilgi, söz, liste, komutlar
static SemaphoreHandle_t akRingMtx = nullptr;  // halkanın sıfırlanması ile okunması
struct AkNetLock {
  AkNetLock() { xSemaphoreTake(akNetMtx, portMAX_DELAY); }
  ~AkNetLock() { xSemaphoreGive(akNetMtx); }
};
enum AkTo : uint8_t { TO_PHONE, TO_ALL, TO_SENDER };          // telefon · ağdaki herkes · gelen paketin sahibi
static void akTx(const uint8_t* b, int n, uint8_t to);  // net.h
static void akLog(const char* fmt, ...);              // akis_main.cpp
static uint8_t akLinkCh();                            // net.h: evin Wi-Fi kanalı
static void akStatFill(AkStatus& s);                  // bt.h: kulaklık, ses, bellek

static const int AK_COV = 2560;
RTC_NOINIT_ATTR alignas(4) static uint8_t akCover[AK_COV];  // çalan şarkının kapağı (RTC belleği: genel bellekten yemez)

struct AkCmd {
  uint8_t id = 0, op = 0, len = 0, tries = 0;
  uint32_t at = 0;
  uint8_t d[92];
};
enum AkAsk : uint8_t { AA_NONE, AA_WAIT, AA_YES, AA_NO };
struct AkLink {
  uint32_t key = 0;        // eşleşen telefonun anahtarı (NVS "akis"/"key"; 0: yok)
  char phone[44] = "";     // telefonun adı
  uint16_t app = 0;        // uygulamanın sürümü
  volatile uint32_t seenAt = 0;  // telefondan gelen son geçerli paket (0: hiç)
  // eşleşme: tanınmayan telefon merhaba dedi, ekranda sorulur
  volatile uint8_t ask = AA_NONE;
  char askName[44] = "";
  volatile uint32_t askAt = 0;
  volatile bool keyNew = false;  // arayüz anahtarı saklasın
  // içerik
  AkMeta meta, next;       // next: halkada henüz sırası gelmemiş şarkı
  volatile bool hasNext = false;
  volatile uint16_t metaGen = 0, lyrGen = 0, listGen = 0, covGen = 0;  // değiştikçe artar (ekran yenilenir)
  AkLyrics lyr;
  uint8_t list[1012];
  int listLen = 0;
  uint8_t covVer = 0, covPart = 0, covTry = 0;
  // komutlar: sırayla, telefon "aldım" diyene dek yinelenir
  AkCmd q[5];
  volatile uint8_t qn = 0;
  uint8_t cmdId = 0;
  volatile uint8_t lost = 0;  // yanıtsız kalan komut
  AkStatus st;
  uint32_t statAt = 0, beaconAt = 0;
  uint32_t rxAudio = 0, rxStale = 0;
};
static AkLink akL;
static volatile bool akTake = false;  // ses kabul edilsin (kulaklık bağlı, halka ayrıldı)

static bool akLinked(uint32_t now) { return akL.key && akL.seenAt && now - akL.seenAt < 4000; }

static void akCmdPush(uint8_t op, const void* d = nullptr, int len = 0) {
  AkNetLock l;
  if (len > (int)sizeof akL.q[0].d) len = sizeof akL.q[0].d;
  int i = akL.qn;
  if (i && akL.q[i - 1].op == op && op == AO_SEEK && !akL.q[i - 1].tries) i--;  // sürüklerken yalnız sonuncusu
  else if (i == 5) return;
  AkCmd& c = akL.q[i];
  c.id = ++akL.cmdId ? akL.cmdId : ++akL.cmdId;
  c.op = op, c.len = (uint8_t)len, c.tries = 0, c.at = 0;
  if (len) memcpy(c.d, d, len);
  akL.qn = i + 1;
}
static void akCmdText(uint8_t op, uint8_t req, uint8_t kind, const char* s) {  // FIND
  uint8_t b[92];
  int n = strlen(s), m = n < 88 ? n : 88;
  while (m > 0 && m < n && ((uint8_t)s[m] & 0xC0) == 0x80) m--;
  b[0] = req, b[1] = kind, memcpy(b + 2, s, m);
  akCmdPush(op, b, 2 + m);
}
static void akCmd2(uint8_t op, uint8_t a, uint8_t b, uint8_t c = 0) {
  uint8_t d[3] = {a, b, c};
  akCmdPush(op, d, 3);
}

enum AkHi : uint8_t { HI_OK = 1, HI_ASK, HI_NO, HI_HERE };  // tamam (anahtarla) · ekranda soruluyor · reddedildi · buradayım
static void akWelcome(uint8_t state, uint8_t to) {
  uint8_t b[16];
  akHead(b, 'w', 0);
  b[8] = state, b[9] = (uint8_t)akRing.n;
  akP16(b + 10, FW_BUILD);
  akP32(b + 12, state == HI_OK ? akL.key : 0);  // anahtar yalnız soran telefona gider
  akTx(b, sizeof b, to);
}

// Telefondan bir paket. true: tanınan telefon (yanıtlar ona gider)
static bool akRx(const uint8_t* b, int n, uint32_t now) {
  char t = akType(b, n);
  if (!t) return false;
  uint32_t key = akU32(b + 4);
  if (t == 'H') {
    char name[44];
    if (n < 11) return false;
    akStr(b + 10, b + n, name, sizeof name);
    if (akL.key && key == akL.key) {
      AkNetLock l;
      akL.seenAt = now ? now : 1;
      akL.app = akU16(b + 8);
      memcpy(akL.phone, name, sizeof name);
      akL.ask = AA_NONE;
      akWelcome(HI_OK, TO_SENDER);
      return true;
    }
    AkNetLock l;
    if (akL.ask == AA_NO && now - akL.askAt > 60000) akL.ask = AA_NONE;
    if (akL.ask == AA_YES && now - akL.askAt > 30000) akL.ask = AA_NONE;
    if (akL.ask == AA_NONE && !(akL.key && akL.seenAt && now - akL.seenAt < 10000)) {  // başka telefon bağlıyken sorulmaz
      memcpy(akL.askName, name, sizeof name);
      akL.askAt = now;
      akL.ask = AA_WAIT;
    }
    if (akL.ask == AA_WAIT) akL.askAt = now;
    bool same = !strcmp(name, akL.askName);
    if (akL.ask == AA_YES && same) akWelcome(HI_OK, TO_SENDER);
    else if (akL.ask == AA_NO) akWelcome(HI_NO, TO_SENDER);
    else if (akL.ask == AA_WAIT && same) akWelcome(HI_ASK, TO_SENDER);
    return false;
  }
  if (!akL.key || key != akL.key) return false;
  akL.seenAt = now ? now : 1;
  switch (t) {
    case 'A': {
      if (!akTake) return true;
      int r = akRing.put(b, n);
      if (r == 4) {
        xSemaphoreTake(akRingMtx, portMAX_DELAY);
        akRing.restart(akU16(b + 12), now);
        akDec.reset();
        xSemaphoreGive(akRingMtx);
        r = akRing.put(b, n);
      }
      if (r == 0) akL.rxAudio++;
      else if (r > 1) akL.rxStale++;
      break;
    }
    case 'M': {
      AkNetLock l;
      AkMeta m;
      if (!akMeta(b, n, m)) break;
      akL.st.metaVer = m.ver;
      if (m.gen != akL.meta.gen && akRing.open && akRing.gen != m.gen && !akRing.filling) {
        akL.next = m;  // halkada hâlâ önceki şarkı çalıyor
        akL.hasNext = true;
      } else if (m.ver != akL.meta.ver || !akL.metaGen) {
        akL.meta = m;
        akL.hasNext = false;
        akL.metaGen++;
      }
      break;
    }
    case 'L': {
      AkNetLock l;
      if (n >= 16 && b[9] != akL.lyr.ver && akL.lyr.load(b, n)) akL.lyrGen++;
      akL.st.lyrVer = akL.lyr.ver;
      break;
    }
    case 'C': {
      if (n != 12 + AK_COV / 2 || b[9] > 1) break;
      AkNetLock l;
      if (b[8] == akL.covVer) break;  // tamamdı
      if (b[8] != akL.covTry) akL.covTry = b[8], akL.covPart = 0;
      memcpy(akCover + b[9] * AK_COV / 2, b + 12, AK_COV / 2);
      akL.covPart |= 1 << b[9];
      if (akL.covPart == 3) akL.covVer = akL.covTry, akL.st.cover = akL.covVer, akL.covGen++;
      break;
    }
    case 'S': {
      AkNetLock l;
      if (n < 12 || n > (int)sizeof akL.list) break;
      if (akL.listLen == n && !memcmp(akL.list, b, n)) break;  // yinelenen
      memcpy(akL.list, b, n);
      akL.listLen = n;
      akL.listGen++;
      break;
    }
    case 'K': {
      AkNetLock l;
      if (n < 9 || !akL.qn || akL.q[0].id != b[8]) break;
      for (int i = 1; i < akL.qn; i++) akL.q[i - 1] = akL.q[i];
      akL.qn--;
      break;
    }
  }
  return true;
}

// Ağ görevinden sık sık: durum, komut, sıradaki şarkının bilgisi, "buradayım"
static void akNetTick(uint32_t now) {
  if (akL.hasNext && (akRing.gen == akL.next.gen || !akRing.open || akRing.filling)) {
    AkNetLock l;
    akL.meta = akL.next;
    akL.hasNext = false;
    akL.metaGen++;
  }
  if (!akLinked(now)) {
    if (now - akL.beaconAt > 2000) {  // telefon kartı bulsun (bazı ağlar telefonun yayınını karta geçirmez)
      akL.beaconAt = now;
      akWelcome(HI_HERE, TO_ALL);
    }
    return;
  }
  uint32_t gap = akTake && akRing.open && !akRing.filling ? 40 : 120;
  bool hole = akRing.open && akRing.top > akRing.base + 1 && !akRing.have(akRing.base);
  if (now - akL.statAt >= (hole ? 25 : gap)) {
    akL.statAt = now;
    uint8_t b[AK_FLEN];
    akStatFill(akL.st);
    akTx(b, akStatus(b, akL.key, akRing, akL.st), TO_PHONE);
  }
  if (akL.qn) {
    AkNetLock l;
    AkCmd& c = akL.q[0];
    if (akL.qn && (!c.tries || now - c.at > 120)) {
      if (c.tries >= 30) {
        akL.lost++;
        for (int i = 1; i < akL.qn; i++) akL.q[i - 1] = akL.q[i];
        akL.qn--;
      } else {
        c.tries++;
        c.at = now;
        uint8_t b[12 + sizeof c.d];
        akHead(b, 'c', akL.key);
        b[8] = c.id, b[9] = c.op, b[10] = c.len, b[11] = 0;
        memcpy(b + 12, c.d, c.len);
        akTx(b, 12 + c.len, TO_PHONE);
      }
    }
  }
}

// Ekrandaki "bağlansın mı" sorusunun yanıtı (arayüz)
static void akAskAnswer(bool yes, uint32_t now) {
  AkNetLock l;
  if (akL.ask != AA_WAIT) return;
  akL.askAt = now;
  if (yes) {
    do akL.key = esp_random();
    while (!akL.key);
    akL.seenAt = 0;
    akL.qn = 0;
    akL.keyNew = true;
  }
  akL.ask = yes ? AA_YES : AA_NO;
}

// --- Liste ('S'): [8] istek, [9] durum (0 aranıyor, 1 tamam, 2 yok, 3 hata), [10] satır; satır: tür, ad, alt yazı ---
struct AkRow {
  uint8_t kind = 0;
  char title[84] = "", sub[64] = "";
};
static bool akListRow(int i, AkRow& r) {
  AkNetLock l;
  if (akL.listLen < 12 || i >= akL.list[10]) return false;
  const uint8_t *p = akL.list + 12, *e = akL.list + akL.listLen;
  for (;; i--) {
    if (p >= e) return false;
    r.kind = *p++;
    p = akStr(p, e, r.title, sizeof r.title);
    p = akStr(p, e, r.sub, sizeof r.sub);
    if (!i) return true;
  }
}
static bool akListHead(uint8_t& req, uint8_t& status, uint8_t& n) {
  AkNetLock l;
  if (akL.listLen < 12) return false;
  req = akL.list[8], status = akL.list[9], n = akL.list[10];
  return true;
}
