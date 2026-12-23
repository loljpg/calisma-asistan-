#pragma once
// Şarkı sözleri (Araçlar): müzik oturumunun SD'ye bıraktığı istekleri LRCLIB'den (lrclib.net; anahtarsız, açık söz
// arşivi) indirir. Ağ görevinde, başka iş yokken; birkaç saniyede bir şarkı. Yalnızca şarkının adı ve sanatçısı
// gönderilir. Bulunan söz /daxen/soz/<ad>.lrc olur, müzik oturumu şarkı çalarken gösterir.
#include "../core/lrcjson.h"

static volatile uint16_t lyGot = 0, lyMiss = 0;  // bu açılışta
static bool lyAlt = false;                       // öteki kök kümesi (sunucu sertifika sağlayıcısını değiştirirse)

struct LyFile : public Stream, public LrcScan {
  File f;
  char b[256];
  uint16_t n = 0;
  void flushOut() {
    if (n && f) f.write((const uint8_t*)b, n);
    n = 0;
  }
  void begin() override {
    if (f) f.close();
    n = 0;
    f = SD.open("/daxen/soz/gelen.tmp", FILE_WRITE);
  }
  void put(char c) override {
    b[n++] = c;
    if (n == sizeof b) flushOut();
  }
  size_t write(const uint8_t* p, size_t k) override {
    feed(p, k);
    return done ? 0 : k;  // tam uyan bulundu: indirme kesilir
  }
  size_t write(uint8_t c) override { return write(&c, 1); }
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
};
// 1 bulundu, 0 yok, -1 bağlanılamadı
static int lySearch(const LrcAsk& q, bool loose) {
  std::unique_ptr<LyFile> out(new (std::nothrow) LyFile);
  if (!out || ESP.getMaxAllocHeap() < 40000) return -1;
  out->want(q.title.c_str(), q.artist.c_str(), q.ms / 1000.f);
  String url = "https://lrclib.net/api/search?";
  if (loose || !q.artist.length()) url += "q=" + lrUrl(q.artist.length() ? q.artist + " " + q.title : q.title);
  else url += "track_name=" + lrUrl(q.title) + "&artist_name=" + lrUrl(q.artist);
  int code;
  {
    WiFiClientSecure client;
    if (lyAlt) client.setCACertBundle(OTA_ROOTS);
    else client.setCACert(GOOGLE_ROOTS);
    HTTPClient http;
    http.setConnectTimeout(8000);
    http.setTimeout(12000);
    if (!http.begin(client, url)) return -1;
    http.setUserAgent("daxen-vane/" + String(FW_BUILD));
    code = http.GET();
    if (code == 200) http.writeToStream(out.get());
    http.end();
  }
  out->flushOut();
  if (out->f) out->f.close();
  if (code < 0) lyAlt = !lyAlt;
  return code == 200 ? out->best > 0 : code == 404 ? 0 : -1;
}
static void lyPump() {  // ağ görevi, bağlıyken
  static uint32_t nextAt = 60000;  // açılıştan bir dakika sonra: önce asıl işler
  uint32_t now = millis();
  if (!sdOk || netHold || (int32_t)(now - nextAt) < 0) return;
  nextAt = now + 600000UL;
  File d = SD.open(LRC_ASK_DIR);
  if (!d || !d.isDirectory()) return;
  LrcAsk q;
  String ask;
  for (File f = d.openNextFile(); f; f = d.openNextFile()) {
    String n = baseName(f.name());
    bool ok = !f.isDirectory() && !n.endsWith(".yok") && lrAskParse(f, q);
    f.close();
    if (ok) {
      ask = String(LRC_ASK_DIR "/") + n;
      break;
    }
  }
  d.close();
  if (!ask.length()) return;
  netPhase = "şarkı sözü";
  if (live.c && ESP.getMaxAllocHeap() < 42000) {
    liveClose();
    vTaskDelay(pdMS_TO_TICKS(50));
  }
  static uint8_t bad = 0;
  int r = lySearch(q, false);
  if (r == 0 && q.artist.length()) r = lySearch(q, true);
  if (r < 0) {
    bad = std::min(bad + 1, 6);
    nextAt = millis() + (30000UL << bad);  // sunucu ya da bellek: araları açarak yeniden
    return;
  }
  bad = 0;
  nextAt = millis() + 4000;
  if (r) {
    String to = String("/daxen/soz/") + q.name + ".lrc";
    SD.remove(to);
    SD.rename("/daxen/soz/gelen.tmp", to);
    SD.remove(ask);
    lyGot = lyGot + 1;
  } else {
    SD.remove(ask + ".yok");
    SD.rename(ask, ask + ".yok");  // bir daha sorulmaz
    lyMiss = lyMiss + 1;
  }
  sysLog("sözler", String(r ? "indi: " : "bulunamadı: ") + q.title);
}
