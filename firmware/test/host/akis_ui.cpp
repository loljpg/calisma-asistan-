// Telefondan müzik oturumunun arayüzü bilgisayarda (DX_AKIS): sahte ekran, sahte kulaklık, sahte telefon (paketler
// elle kurulur). Bağlantı, komutlar, sözler, pomodoro ve ekran görüntüleri (out/a*.png). run.sh derler ve çalıştırır.
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
#include <string>
#include <vector>
#include "fake_clock.h"
#include <Preferences.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include "config.h"
#include "core/types.h"
static Config cfg;
static Preferences prefs;
static SemaphoreHandle_t mtx;
struct Lock {};
#include "core/util.h"
#include "ui/theme.h"
#include "ui/icons.h"
#include "ui/widgets.h"
#include "ui/keyboard.h"
#include "music/stage.h"
#include "akis/ui.h"
#include "music/scenes.h"

static int g_fail = 0, g_pass = 0;
static const char* g_group = "";
static void chk(bool ok, int line, const char* what) {
  if (ok) g_pass++;
  else g_fail++, printf("  HATA akis_ui.cpp:%d [%s] %s\n", line, g_group, what);
}
#define CHECK(...) chk((__VA_ARGS__), __LINE__, #__VA_ARGS__)
static void group(const char* g) { printf("· %s\n", g_group = g); }

extern uint32_t g_ms;
extern std::string g_outdir;
static void shot(const char* name) {
  char path[256];
  snprintf(path, sizeof path, "%s/%s.ppm", g_outdir.c_str(), name);
  FILE* f = fopen(path, "wb");
  if (!f) return;
  fprintf(f, "P6 320 240 255\n");
  uint16_t* b = tft.buf();
  for (int i = 0; i < 320 * 240; i++) {
    uint16_t c = b[i];
    uint8_t px[3] = {(uint8_t)(((c >> 11) & 31) * 255 / 31), (uint8_t)(((c >> 5) & 63) * 255 / 63), (uint8_t)((c & 31) * 255 / 31)};
    fwrite(px, 1, 3, f);
  }
  fclose(f);
}

// --- Sahte ağ ve sistem ---
struct Pkt {
  std::vector<uint8_t> b;
  uint8_t to;
};
static std::vector<Pkt> out;
static void akTx(const uint8_t* b, int n, uint8_t to) { out.push_back({std::vector<uint8_t>(b, b + n), to}); }
static bool g_wifi = true;
static bool akWifiUp() { return g_wifi; }
static uint8_t akLinkCh() { return 6; }
static String akWifiLine() { return "Wi-Fi'ye bağlanıyor: EvAgi"; }
static void akLog(const char*, ...) {}
static int g_leave = -1;
static void akLeave(uint8_t to) { g_leave = to; }
static String akDiagLine(int i) { return i < 6 ? "Boş bellek 41 KB, en az 33 KB" : "12 sn: kulaklık bağlandı"; }

static const uint32_t KEY = 0x1234ABCD;
static std::vector<Pkt> sent(char t) {
  std::vector<Pkt> v;
  for (auto& p : out)
    if (p.b[3] == (uint8_t)t || akType(p.b.data(), p.b.size()) == t) v.push_back(p);
  return v;
}
static void rx(const std::vector<uint8_t>& b) { akRx(b.data(), b.size(), millis()); }
static std::vector<uint8_t> head(char t, uint32_t key, int n) {
  std::vector<uint8_t> b(n, 0);
  akHead(b.data(), t, key);
  return b;
}
static void str(std::vector<uint8_t>& b, const char* s) {
  b.push_back(strlen(s));
  b.insert(b.end(), s, s + strlen(s));
}
static std::vector<uint8_t> hello(uint32_t key, const char* name) {
  auto b = head('H', key, 10);
  b[8] = 1;
  str(b, name);
  return b;
}
static bool g_ack = true, g_hello = false;
static std::vector<std::vector<uint8_t>> cmds;  // telefonun aldığı komutlar (op, yük)
static void phone(uint32_t ms) {                // telefon tarafı: merhaba, komut onayı
  static uint32_t hi = 0;
  if (g_hello && akL.key && ms - hi > 1000) hi = ms, rx(hello(akL.key, "Telefon"));
  static uint8_t lastId = 0;
  for (auto& p : sent('c')) {
    if (!g_ack) continue;
    if (p.b[8] != lastId) lastId = p.b[8], cmds.push_back(std::vector<uint8_t>(p.b.begin() + 9, p.b.end()));
    auto k = head('K', akL.key, 9);
    k[8] = p.b[8];
    rx(k);
  }
  out.clear();
}
static void run(uint32_t ms) {
  for (uint32_t e = millis() + ms; millis() < e;) {
    delay(8);
    phone(millis());
    akNetTick(millis());
    akBtTick(millis());
    akUiTick(millis());
  }
}
static void tap(int x, int y) {
  akUiTouch(TE_DOWN, x, y);
  run(40);
  akUiTouch(TE_UP, x, y);
  run(40);
}
static void drag(int x0, int y0, int x1, int y1) {
  akUiTouch(TE_DOWN, x0, y0);
  for (int i = 1; i <= 6; i++) run(16), akUiTouch(TE_MOVE, x0 + (x1 - x0) * i / 6, y0 + (y1 - y0) * i / 6);
  akUiTouch(TE_UP, x1, y1);
  run(40);
}
static void snap(const char* n) {
  for (int i = 0; i < 400 && svMid; i++) run(8);
  run(200);
  for (int i = 0; i < 400 && svMid; i++) run(8);
  shot(n);
}
static std::vector<uint8_t> meta(int ver, int gen, uint32_t dur, uint32_t pos, int flags, const char* t, const char* a, const char* app, const char* note = "") {
  auto b = head('M', akL.key, 20);
  b[8] = ver, b[9] = flags, akP16(&b[10], gen), akP32(&b[12], dur), akP32(&b[16], pos);
  str(b, t), str(b, a), str(b, app), str(b, note);
  return b;
}
static std::vector<uint8_t> list(int req, int st, std::vector<std::array<const char*, 2>> rows) {
  auto b = head('S', akL.key, 11);
  b[8] = req, b[9] = st, b[10] = rows.size();
  b.push_back(0);
  for (auto& r : rows) b.push_back(1), str(b, r[0]), str(b, r[1]);
  return b;
}
static const std::vector<uint8_t>* cmdOf(uint8_t op) {  // en son gelen o komut
  for (int i = (int)cmds.size() - 1; i >= 0; i--)
    if (cmds[i][0] == op) return &cmds[i];
  return nullptr;
}

// --- Ses: telefonun kodlayıcısı Java'da; burada sessiz ama geçerli çerçeveler yeter (taşıma akis_host.cpp'de) ---
static uint32_t g_seq = 0;
static uint16_t g_ep = 0;
static void audio(int gen, uint32_t ms) {
  auto b = head('A', akL.key, AK_AHDR);
  akP32(&b[8], g_seq++), akP16(&b[12], g_ep);
  b[14] = 1, b[15] = 0;  // bir çerçeve
  akP32(&b[16], ms);
  akP16(&b[20], 2), b[22] = gen;
  b.insert(b.end(), {1, 0, 0, 0, 0, 0, 0, 0});
  rx(b);
}

static void testPair() {
  group("Eşleşme");
  akUiTick(millis());
  run(300);
  shot("a01-telefon-yok");
  CHECK(!akL.key && akTrouble().startsWith("Telefonda"));
  rx(hello(0, "Sinan'ın telefonu"));
  auto w = sent('w');
  CHECK(akL.ask == AA_WAIT && w.size() && w.back().b[8] == HI_ASK && akU32(&w.back().b[12]) == 0 && w.back().to == TO_SENDER);
  akUiTick(millis());
  CHECK(akDlg.on && akDlg.title.startsWith("Telefon"));
  shot("a02-eslesme");
  tap(90, 180);  // Reddet
  CHECK(akL.ask == AA_NO && !akL.key);
  out.clear();
  rx(hello(0, "Sinan'ın telefonu"));
  CHECK(sent('w').back().b[8] == HI_NO && !akDlg.on);
  g_ms += 61000;
  rx(hello(0, "Sinan'ın telefonu"));
  CHECK(akL.ask == AA_WAIT);
  akUiTick(millis());
  tap(230, 180);  // Bağla
  CHECK(akL.key && akL.ask == AA_YES && akL.keyNew);
  out.clear();
  rx(hello(0, "Başka telefon"));  // anahtar yalnız sorulan telefona gider
  CHECK(sent('w').empty());
  rx(hello(0, "Sinan'ın telefonu"));
  w = sent('w');
  CHECK(w.size() == 1 && w[0].b[8] == HI_OK && akU32(&w[0].b[12]) == akL.key && w[0].to == TO_SENDER);
  out.clear();
  rx(hello(akL.key, "Sinan'ın telefonu"));
  CHECK(sent('w').size() == 1 && akPhone() && !strcmp(akL.phone, "Sinan'ın telefonu"));
  // yanlış anahtarla gelenler sayılmaz
  auto b = head('S', akL.key ^ 1, 12);
  CHECK(!akRx(b.data(), 12, millis()) && akL.listLen == 0);
  // bağlıyken başka telefon soru açtıramaz
  g_ms += 31000;
  rx(hello(akL.key, "Sinan'ın telefonu"));
  rx(hello(0, "Yabancı"));
  CHECK(akL.ask != AA_WAIT);
}
static void testLink() {
  group("Komutlar");
  g_hello = true;
  akSetTarget("QCY T13");
  a2dp.conn = true;
  run(300);
  akTake = true;
  akRingGrow(14, 0);
  CHECK(akRing.n == 14);
  cmds.clear();
  g_ack = false;
  for (int i = 0; i < 5; i++) {
    uint8_t p[4];
    akP32(p, 1000 * i);
    akCmdPush(AO_SEEK, p, 4);
  }
  CHECK(akL.qn == 1);  // sürükleme: yalnız son yer
  akCmdPush(AO_NEXT);
  run(1000);
  CHECK(akL.qn == 2 && akL.q[0].tries >= 5);
  g_ack = true;
  run(500);
  CHECK(akL.qn == 0 && cmds.size() == 2 && cmds[0][0] == AO_SEEK && akU32(&cmds[0][3]) == 4000 && cmds[1][0] == AO_NEXT);
  g_ack = false;
  akCmdPush(AO_PAUSE);
  for (int i = 0; i < 6; i++) run(900);
  CHECK(akL.qn == 0 && akL.lost == 1);  // yanıtsız komut kuyruğu tıkamaz
  g_ack = true;
  char uzun[200];
  memset(uzun, 'a', sizeof uzun);
  uzun[87] = (char)0xC5, uzun[88] = (char)0x9F, uzun[199] = 0;  // ş sınıra denk geldi: yarım yazılmaz
  akCmdText(AO_FIND, 1, 0, uzun);
  CHECK(akL.q[0].len == 2 + 87);
  run(300);
}
static void testPlay() {
  group("Çalan ekran");
  akGo(AS_PLAY);
  rx(meta(1, 1, 245000, 61000, 1 | 2, "Kuzu Kuzu", "Tarkan", "YouTube Music"));
  run(300);
  CHECK(akM.gen == 1 && !strcmp(akM.title, "Kuzu Kuzu"));
  snap("a03-calan");
  // ses: halka dolunca başlar, konum paketten gelir
  g_ep = 7;
  auto feed = [&](uint32_t ms) {
    static Frame f[128];
    static uint32_t pos = 61000;
    for (uint32_t e = millis() + ms; millis() < e;) {
      while (akRing.level() < akRing.n - 1 && g_seq < akRing.base + akRing.n) audio(1, pos), pos += 6;
      if (a2dp.dataCb) a2dp.dataCb(f, 128);
      run(8);
    }
  };
  if (!akBtOn) akBtStart();
  akAudio = true;
  feed(2500);
  CHECK(akSoundAt && akSounding() && !akTrouble().length());
  // dokununca yanıt: duraklat düğmesi
  plShow(true);
  cmds.clear();
  tap(160, 218);
  CHECK(!akWant);
  run(400);
  CHECK(cmdOf(AO_PAUSE));
  tap(160, 218);
  run(300);
  CHECK(akWant && cmdOf(AO_PLAY));
  tap(228, 218), run(300);
  CHECK(cmdOf(AO_NEXT));
  tap(92, 218), run(300);
  CHECK(cmdOf(AO_PREV));
  // sarma: ilerlemede parmak nerede bırakılırsa orası
  drag(60, PWY + 10, 160, PWY + 10);
  run(300);
  auto s = cmdOf(AO_SEEK);
  CHECK(s && abs((int)akU32(&(*s)[3]) - 122500) < 2500);
  // ses: sağ kenarda yukarı
  int v = akVol;
  drag(300, 110, 300, 60);
  CHECK(akVol > v && !cmdOf(AO_FIND));
  // sahneler
  for (int k = 0; k < SCENE_N; k++) {
    plSetScene(k, false);
    plShow(false);
    feed(600);
    char n[24];
    snprintf(n, sizeof n, "a1%d-sahne", k);
    snap(n);
  }
  plSetScene(SCN_PLAK, true);
  plShow(true);
  snap("a04-panel");
  // sıradaki şarkının bilgisi, halkadaki eski şarkı bitince görünür
  rx(meta(2, 2, 200000, 0, 1 | 2, "Gülpembe", "Barış Manço", "YouTube Music"));
  run(100);
  CHECK(akL.hasNext && akM.gen == 1);
  g_ep = 8, g_seq = 0;
  audio(2, 0);
  for (int i = 0; i < 12; i++) audio(2, i * 6);
  static Frame f[128];
  for (int i = 0; i < 40; i++) a2dp.dataCb(f, 128), run(8);
  CHECK(!akL.hasNext && akM.gen == 2 && !strcmp(akM.title, "Gülpembe"));
}
static void testLyrics() {
  group("Sözler");
  auto L = [&](int gen, int ver, int first, int total, std::vector<std::pair<uint32_t, const char*>> r) {
    auto b = head('L', akL.key, 16);
    b[8] = gen, b[9] = ver, akP16(&b[10], first), akP16(&b[12], total), b[14] = r.size();
    for (auto& x : r) {
      uint8_t t[4];
      akP32(t, x.first);
      b.insert(b.end(), t, t + 4);
      str(b, x.second);
    }
    return b;
  };
  rx(L(2, 1, 0, 20, {{1000, "Sen gülünce güller açar Gülpembe"}, {5000, "Bülbüller seni söyler, biz dinlerdik Gülpembe"}, {9000, "Sen gelince bahar gelir Gülpembe"}}));
  CHECK(akHasLyr() && akL.lyr.n == 3);
  auto bozuk = L(2, 2, 0, 20, {{1000, "kısa"}});
  bozuk[14] = 9;  // satır sayısı yalan
  rx(bozuk);
  CHECK(akL.lyr.ver == 1 && akL.lyr.n == 3);
  akRing.gen = 2, akRing.posMs = 7000, akRing.open = true, akSoundAt = millis();
  plSetScene(SCN_SOZ, true);
  plShow(false);
  for (int i = 0; i < 40; i++) akSoundAt = millis(), run(8);
  CHECK(plLine == 1);
  snap("a05-soz");
  plShow(true);
  snap("a06-soz-panel");
  rx(meta(3, 3, 180000, 0, 1, "Sözsüz", "Biri", "YouTube Music"));
  akRing.gen = 3;
  run(200);
  CHECK(!akHasLyr());  // önceki şarkının sözü görünmez
}
static void testList() {
  group("Arama ve radyo");
  cmds.clear();
  akGo(AS_PLAY);
  plShow(true);
  tap(60, 14);
  CHECK(akScr == AS_LIST && liKind == 0);
  snap("a20-ara");
  tap(275, 47);
  CHECK(kbm.active);
  shot("a21-klavye");
  kbm.value = "kuzu kuzu";
  auto cb = kbm.done;
  kbm.active = false;
  if (cb) cb(true, "kuzu kuzu");
  run(300);
  auto f = cmdOf(AO_FIND);
  CHECK(f && (*f)[4] == 0 && std::string(f->begin() + 5, f->end()) == "kuzu kuzu" && (*f)[3] == liReq);
  rx(list(liReq - 1, 1, {{"Eski", "yanıt"}}));  // önceki aramanın yanıtı
  run(60);
  CHECK(ls.n == 0);
  rx(list(liReq, 1, {{"Kuzu Kuzu", "Tarkan · Karma"}, {"Kuzu Kuzu (Remix)", "Tarkan"}, {"Kuzu", "Başka Biri"}, {"Kuzu Kuzu canlı", "Tarkan · Konser"}, {"Kuzular", "Çocuk şarkıları"}, {"Kuzu türküsü", "Anonim"}}));
  run(60);
  CHECK(ls.n == 6);
  snap("a22-sonuc");
  drag(100, 200, 100, 120);
  CHECK(ls.y > 40);
  ls.y = 0;
  run(100);
  tap(100, 66 + 38 + 10);
  run(200);
  auto p = cmdOf(AO_PICK);
  CHECK(p && (*p)[3] == liReq && (*p)[4] == 1 && akScr == AS_PLAY);
  // radyo: arama yapılmadan liste gelir; basılı tutunca pomodoroya ayrılır
  tap(120, 14);
  if (akScr != AS_LIST) plShow(true), tap(120, 14);
  run(200);
  CHECK(akScr == AS_LIST && liKind == 1 && cmdOf(AO_LIST) && (*cmdOf(AO_LIST))[4] == 1);
  rx(list(liReq, 1, {{"Lofi radyo", "sakin ritimler, 128 kbps"}, {"Piyano", "128 kbps"}}));
  run(100);
  snap("a23-radyo");
  akUiTouch(TE_DOWN, 100, 80);
  run(700);
  akUiTouch(TE_UP, 100, 80);
  CHECK(akDlg.on && akDlg.n == 3);
  shot("a24-ayir");
  tap(260, 180);
  run(300);
  auto m = cmdOf(AO_MARK);
  CHECK(!akDlg.on && m && (*m)[3] == 0 && (*m)[4] == liReq && (*m)[5] == 0 && po.name[0] == "Lofi radyo");
  // yanıt gelmezse söyler
  g_ack = true;
  liAsk();
  run(9500);
  snap("a25-yanit-yok");
}
static void testPomo() {
  group("Pomodoro");
  akGo(AS_POMO);
  run(200);
  po.set = 0;
  po.name[1] = "";
  cmds.clear();
  tap(60, 150);
  CHECK(po.ph == 1 && po.run);
  run(300);
  CHECK(cmdOf(AO_GO) && (*cmdOf(AO_GO))[3] == 0);
  run(9500);
  CHECK(akFade == 256 && po.sw == 0);
  snap("a30-pomodoro");
  g_ms += 25 * 60000;
  akWant = true;
  // sessizlik molası: ses 5 saniyede kısılır, sonra telefon durdurulur
  for (int i = 0; i < 300; i++) akSoundAt = millis(), run(8);
  CHECK(po.ph == 2 && po.sw == 1 && akFade < 200 && akFade > 20 && akWant && po.done == 1);
  for (int i = 0; i < 400; i++) akSoundAt = millis(), run(8);
  CHECK(!akWant && cmdOf(AO_PAUSE) && wkSlot(wkToday()).pomo == 1);
  run(9500);
  g_ms += 5 * 60000;
  cmds.clear();
  run(10000);
  CHECK(po.ph == 1 && cmdOf(AO_GO) && akWant && akFade == 256);
  poStop();
  // uyku: son 30 saniyede kısılır, sonunda durur
  akSleepAt = millis() + 15000;
  run(100);
  CHECK(akFade < 140 && akFade > 100);
  akSleepAt = millis() + 50;
  run(200);
  CHECK(!akWant && akFade == 256 && !akSleepAt);
}
static void testOther() {
  group("Öteki ekranlar");
  strcpy(akDev[0].name, "QCY T13"), akDev[0].rssi = -48, strcpy(akDev[1].name, "JBL Tune"), akDev[1].rssi = -71, akDevN = 2;
  akGo(AS_BT), run(200), snap("a31-kulaklik");
  tap(100, 56 + 34 + 8);
  CHECK(!strcmp(akTarget, "JBL Tune") && a2dp.disconnects == 1);
  akGo(AS_MORE), run(200), snap("a32-secenekler");
  int d = scDelayMs;
  tap(100, 32 + 38 * 3 + 10);
  CHECK(scDelayMs != d);
  akGo(AS_DIAG), run(200), snap("a33-tani");
  tap(20, 14);
  CHECK(akScr == AS_MORE);
  akGo(AS_SCENES), run(100), shot("a34-sahneler");
  tap(160, 120);
  CHECK(akScr == AS_PLAY && plScene == 4 && !plAuto);
  g_wifi = false;
  run(700);
  plShow(true);
  run(700);
  CHECK(akTrouble() == akWifiLine());
  snap("a35-wifi-yok");
  g_wifi = true;
  tap(16, 14);
  CHECK(akDlg.on);
  shot("a36-cikis");
  tap(260, 180);
  CHECK(g_leave == 0 && !akDlg.on);
}
// Ağdan ne gelirse gelsin (bozuk, kısa, uzun) çökmez: ASan ve UBSan altında
static void testFuzz() {
  group("Bozuk paketler");
  uint32_t r = 12345;
  auto rnd8 = [&]() { r ^= r << 13, r ^= r >> 17, r ^= r << 5; return (uint8_t)(r >> 11); };
  const char T[] = "HAMLCSKwfcx";
  for (int i = 0; i < 60000; i++) {
    int n = 8 + (i % 7 == 0 ? (rnd8() * 6) % 1400 : rnd8() % 60);
    std::vector<uint8_t> b(n);
    for (auto& x : b) x = i % 3 ? rnd8() : rnd8() & 7;
    akHead(b.data(), T[rnd8() % 11], i % 50 ? akL.key : rnd8());
    if (b[2] == 'C' && i % 2) b.resize(12 + AK_COV / 2);
    akRx(b.data(), b.size(), millis());
    if (i % 400 == 0) run(8), akDlg.on = false, akL.ask = AA_NONE;
    static Frame f[64];
    if (i % 20 == 0) a2dp.dataCb(f, 64);
  }
  CHECK(true);
}
// Telefonun gerçek konuşma katmanı (muzik-kopru Core, AkisKopru.java hat) ile: gerçek UDP, gerçek saat, %8 kayıp
#include <arpa/inet.h>
#include <chrono>
#include <sys/socket.h>
#include <unistd.h>
static int g_sock = -1;
static sockaddr_in g_from, g_peer;
static uint32_t g_rnd = 99;
static bool drop() {
  g_rnd = g_rnd * 1664525 + 1013904223;
  return (g_rnd >> 16) % 100 < 8;
}
static void flushOut() {
  for (auto& p : out) {
    if (p.to == TO_ALL || drop()) continue;
    sockaddr_in a = p.to == TO_SENDER ? g_from : g_peer;
    if (a.sin_port) sendto(g_sock, p.b.data(), p.b.size(), 0, (sockaddr*)&a, sizeof a);
  }
  out.clear();
}
static int kopru(int port) {
  g_sock = socket(AF_INET, SOCK_DGRAM, 0);
  sockaddr_in a = {};
  a.sin_family = AF_INET, a.sin_port = htons(port), a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  if (bind(g_sock, (sockaddr*)&a, sizeof a)) return 2;
  timeval tv{0, 2000};
  setsockopt(g_sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
  auto t0 = std::chrono::steady_clock::now();
  uint32_t base = g_ms, at = 0;
  int step = 0, shown = 0, lyrMax = 0;
  double pulled = 0, rms = 0;
  long rn = 0;
  group("Telefonun gerçek koduyla");
  akBtStart();
  akAudio = true;
  while (g_ms - base < 40000 && step < 11) {
    g_ms = base + (uint32_t)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
    alignas(4) uint8_t b[1600];
    socklen_t sl = sizeof g_from;
    int n = recvfrom(g_sock, b, sizeof b, 0, (sockaddr*)&g_from, &sl);
    if (n > 0 && !drop() && akRx(b, n, g_ms)) g_peer = g_from;
    akNetTick(g_ms);
    flushOut();
    akUiTick(g_ms);
    uint32_t ms = g_ms - base;
    if (akTake)
      for (; pulled < (ms - at) * 44.1; pulled += 128) {
        static Frame f[128];
        a2dp.dataCb(f, 128);
        for (auto& x : f) rms += (double)x.channel1 * x.channel1, rn++;
      }
    switch (step) {
      case 0:
        if (akL.ask == AA_WAIT) akDlg.on = false, akAskAnswer(true, g_ms), step++;
        break;
      case 1:
        if (akPhone()) a2dp.conn = true, akRingGrow(14, 0), akTake = true, at = ms, akVol = 100, step++;
        break;
      case 2:
        if (ms - at < 3000) break;
        CHECK(!strcmp(akM.title, "Şarkı 1") && !strcmp(akM.artist, "Sanatçı") && akM.durMs == 200000 && akM.flags == 11);
        CHECK(akHasLyr() && akL.lyr.total == 60);
        CHECK(akL.covVer && akL.covVer == akL.st.cover);
        {
          uint16_t l = svCover(akCover, 10, 30), r = svCover(akCover, 50, 30);
          CHECK((l >> 11) > 20 && (l & 31) < 9 && (r & 31) > 20 && (r >> 11) < 9);
        }
        CHECK(rn && sqrt(rms / rn) > 3000 && akSounding() && akRing.skipped == 0);
        CHECK(abs((int)akPos() - (int)(ms - at)) < 1500);
        liKind = 0, liQuery[0] = "günaydın şarkısı";
        akGo(AS_LIST);
        liAsk();
        shown = ms, step++;
        break;
      case 3: {
        uint8_t q, s, k;
        if (ms - shown < 1200) break;
        CHECK(akListHead(q, s, k) && q == liReq && s == 1 && k == 5 && ls.n == 5);
        AkRow r;
        CHECK(akListRow(4, r) && !strcmp(r.title, "Sonuç 4") && !strcmp(r.sub, "Sanatçı 4"));
        akCmd2(AO_PICK, liReq, 2);
        shown = ms, step++;
        break;
      }
      case 4:
        if (ms - shown < 2500) break;
        CHECK(!strcmp(akM.title, "Şarkı 2") && akRing.gen == 2 && akSounding() && akHasLyr());
        shown = ms, step++;
        break;
      case 5:  // söz penceresi ilerledikçe yenisi gelir: söylenen satır hep pencerede
        if (akHasLyr() && akL.lyr.find(akPos()) >= 0) lyrMax = std::max(lyrMax, akL.lyr.find(akPos()) + akL.lyr.first);
        if (ms - shown < 3000) break;
        CHECK(lyrMax >= 4 && akL.lyr.gen == 2);
        akPlay(false);
        shown = ms, step++;
        break;
      case 6:
        if (ms - shown < 1500) break;
        CHECK(!akSounding() && !akL.qn && akRing.under == 0);
        akPlay(true);
        shown = ms, step++;
        break;
      case 7:  // telefondaki uygulama yeniden başlamış gibi: kartın akış numarası onunkinden ileride
        if (ms - shown < 2000) break;
        CHECK(akSounding());
        akRing.restart(akRing.epoch + 300, g_ms);
        shown = ms, step++;
        break;
      case 8:
        if (ms - shown < 2500) break;
        CHECK(akSounding());
        for (int i = 0; i < akRing.n; i++) akRing.s[i].seq1 = 0;  // kart yeniden başlamış gibi
        akRing.base = akRing.top = 0, akRing.fi = 0, akRing.wi = 0, akRing.epoch = 0, akRing.open = false, akRing.filling = true;
        akL.cmdId = 0;
        shown = ms, step++;
        break;
      case 9:
        if (ms - shown < 2500) break;
        CHECK(akSounding() && akRing.epoch);
        shown = ms, step++;
        break;
      case 10:
        if (ms - shown > 200) step++;
    }
  }
  CHECK(step == 11);
  printf("akis kopru: %d denetim geçti, %d hata; %u ses paketi, %u boşalma, adım %d\n", g_pass, g_fail, akL.rxAudio, (unsigned)akRing.under, step);
  close(g_sock);
  return g_fail ? 1 : 0;
}
int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IOLBF, 0);
  g_ms = 5000;
  tft.init();
  tft.setRotation(1);
  tft.setSwapBytes(true);
  mtx = akNetMtx = akRingMtx = akBtMtx = nullptr;
  themeApply(0);
  svSinInit();
  scDelayMs = 200;
  akGo(AS_PLAY);
  if (argc > 2) return kopru(atoi(argv[2]));
  testPair();
  testLink();
  testPlay();
  testLyrics();
  testList();
  testPomo();
  testOther();
  testFuzz();
  printf("akis: %d denetim geçti, %d hata\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
