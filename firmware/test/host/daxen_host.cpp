// DAXEN VANE · Daxen: atölye (os/atolye.h), sohbet, ortak plan ve kart doktoru. Saat sahtedir.
//   daxen test      bütün denetimler       daxen kare [ad]   görüntüler (out/x-*.ppm)
#include <fstream>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>
#include <sys/time.h>
#include <signal.h>
#include "fake_clock.h"
#define HOST_KUYRUK
#include "host_sys.h"
#include "market_sample.h"
namespace ref {  // başvuru okuyucusu (docs/daxen/kart)
#include "../../../docs/daxen/kart/golge_oku.h"
}

static int g_fail = 0, g_pass = 0;
static std::string g_group;
#define CHECK(cond)                                                                    \
  do {                                                                                 \
    if (cond) g_pass++;                                                                \
    else {                                                                             \
      g_fail++;                                                                        \
      printf("  HATA %s:%d [%s] %s\n", __FILE__, __LINE__, g_group.c_str(), #cond);    \
    }                                                                                  \
  } while (0)
static void group(const char* g) {
  g_group = g;
  printf("· %s\n", g);
}

// --- yardımcılar ---
static std::vector<uint8_t> golge;
static bool golgeOku(uint32_t o, void* b, uint32_t n) {
  if (o + n > golge.size()) return false;
  memcpy(b, golge.data() + o, n);
  return true;
}
static std::vector<uint16_t> serit() {
  std::vector<uint16_t> v(320 * AT_H);
  for (int y = 0; y < AT_H; y++)
    for (int x = 0; x < 320; x++) v[y * 320 + x] = tft.readPixel(x, dxTop + y);
  return v;
}
static uint32_t disari() {  // şeridin dışındaki ekranın özeti
  uint32_t h = 2166136261u;
  for (int y = 0; y < 240; y++)
    if (y < dxTop || y >= dxTop + AT_H)
      for (int x = 0; x < 320; x++) h = (h ^ tft.readPixel(x, y)) * 16777619u;
  return h;
}
struct Olcum {
  std::vector<uint32_t> px;
  int fark = 0, sizan = 0;
  std::set<int> kareler, isler;
} olc;
// Atölyenin adımları kabuk olmadan; her adımda kısmi basım, baştan çizimle aynı mı
static void adim(int n, bool tam = true) {
  for (int i = 0; i < n; i++) {
    g_ms += 125;
    uint32_t p0 = dxPiksel, d0 = disari();
    dxAdim();
    dxFark();
    olc.px.push_back(dxPiksel - p0);
    olc.isler.insert(dxP);
    if (D.var) olc.kareler.insert(D.an * 16 + D.k);
    if (disari() != d0) olc.sizan++;
    if (!tam) continue;
    auto a = serit();
    dxPaintAll();
    if (a != serit()) olc.fark++;
  }
}
static void kabuk(int ms, bool uyanik = true) {
  for (int i = 0; i < ms; i += 25) {
    g_ms += 25;
    if (uyanik) lastInteract = g_ms;
    shellTick();
  }
}
static int bekle(std::function<bool()> f, int cok = 3000) {  // koşul olana dek adım
  for (int i = 0; i < cok; i++) {
    if (f()) return i;
    adim(1, false);
  }
  return -1;
}

static void testDosya() {
  group("çizim dosyası: tablolar, yazılıma gömülenler");
  uint32_t off = 0, len = 0;
  CHECK(packFind("golge", off, len) && len == GOLGE_LEN);
  std::vector<uint8_t> pk0(len);
  CHECK(packRead(off, pk0.data(), len));
  std::ifstream dosya(std::string(__FILE__).substr(0, std::string(__FILE__).rfind('/')) + "/../../assets/golge/golge.bin", std::ios::binary);
  golge.assign(std::istreambuf_iterator<char>(dosya), std::istreambuf_iterator<char>());
  CHECK(golge.size() == 138521 && !memcmp(golge.data(), pk0.data(), len));  // pakette yalnız kareler
  ref::Golge g;
  CHECK(g.ac(golgeOku) && g.nHar == GA_N && g.nKare == 51 && g.nYama == GY_N && !memcmp(g.palet, GOLGE_PAL, 32));
  int buyuk = 0;
  for (int i = 0; i < g.nKare; i++) {
    ref::GolgeKare k;
    CHECK(g.kare(i, k) && k.w == GOLGE_KARE[i].w && k.h == GOLGE_KARE[i].h && k.ox == GOLGE_KARE[i].ox && k.oy == GOLGE_KARE[i].oy && k.off == GOLGE_KARE[i].off);
    buyuk = std::max(buyuk, (k.w + 1) / 2 * k.h);
  }
  CHECK(buyuk <= (int)sizeof dxOn[0].b);
  int karoKotu = 0, karoN = 0;  // karolardan açılan bütün yamalar asıl çizimle aynı
  for (int i = 0; i < GY_N; i++) {
    const uint8_t* t = golge.data() + 40 + g.nHar * 12 + g.nKare * 8 + i * 20;
    const GolgeYama& v = GOLGE_YAMA[i];
    uint32_t yer;
    memcpy(&yer, t + 16, 4);
    int s = (v.w + 1) / 2;
    for (int b = 0; b < t[15]; b++)
      for (int j = 0; j < v.h; j++) {
        uint8_t r[330];
        memset(r, 99, sizeof r);
        dxYama(v, b, v.y + j, v.x, v.x + v.w, r);
        for (int x = 0; x < v.w; x++, karoN++) {
          uint8_t c = golge[yer + (b * v.h + j) * s + x / 2];
          karoKotu += r[v.x + x] != (x & 1 ? c & 15 : c >> 4);
        }
        karoKotu += (v.x && r[v.x - 1] != 99) || r[v.x + v.w] != 99;
      }
  }
  CHECK(karoKotu == 0 && karoN > 120000);
  for (int t = 0; t < 6; t++) CHECK(!memcmp(ref::GOLGE_TON[t], DX_TON[t], 16));
  for (const DxDizi& s : DX_DIZI)
    for (int i = 0; i < s.n; i++) CHECK(s.k[i] < GOLGE_ILK[s.an + 1] - GOLGE_ILK[s.an]);

  group("üç sahne başvuru okuyucusuyla piksel piksel aynı (sina.cpp)");
  homeShow();
  auto y = [&](const char* ad) {
    ref::GolgeYama v;
    CHECK(g.yama(ad, v));
    return v;
  };
  auto k = [&](const char* ad, int i) {
    uint16_t a, n;
    ref::GolgeKare v;
    CHECK(g.hareket(ad, a, n) && g.kare(a + i, v));
    return v;
  };
  auto gun = y("gun"), gece = y("gece"), am = y("amblem"), kay = y("kaynak"), pk = y("parcak"), pr = y("parca"), yu = y("yuvag");
  auto k1 = k("kaynak", 0), k2 = k("yuru", 3), k3 = k("aski", 0);
  for (int s = 0; s < 3; s++) {
    D = Dx();
    dxTik = 0;
    if (s == 0) D.x4 = 114 * 4, D.kaynak = true, D.parca = 3, D.tuy = 2, D.an = GA_KAYNAK;
    if (s == 1) D.x4 = 200 * 4, D.parca = 1, D.yon = 1, D.an = GA_YURU, D.k = 3;
    if (s == 2) D.lamba = false, D.asili = true, D.var = false, D.ton = DT_GECE;
    dxPaintAll();
    auto e = serit();
    int kotu = 0;
    for (int j = 0; j < AT_H; j++) {
      uint8_t r[320];
      memset(r, 1, 320);
      if (s == 0) g.yamaSatir(gun, 0, j, r), g.yamaSatir(kay, 0, j, r), g.yamaSatir(pk, 3, j, r), g.yamaSatir(am, 2, j, r);
      if (s == 1) g.yamaSatir(gun, 0, j, r), g.yamaSatir(pr, 1, j, r), g.yamaSatir(am, 0, j, r);
      if (s == 2) g.yamaSatir(gece, 0, j, r), g.yamaSatir(yu, 0, j, r), g.kareSatir(k3, 248, false, ref::GT_GECE, j, r);
      if (s < 2 && (j == 88 || j == 89)) memset(r + (s ? 183 : 97), 1, 34);  // ayak gölgesi
      if (s == 0) g.kareSatir(k1, 114, false, ref::GT_NORMAL, j, r);
      if (s == 1) g.kareSatir(k2, 200, true, ref::GT_NORMAL, j, r);
      for (int x = 0; x < 320; x++) {
        if (s == 0 && x >= 84 && x < 92 && j >= 31 && j < 40) continue;  // kaynak noktası kodla
        if (e[j * 320 + x] != GOLGE_PAL[r[x]]) kotu++;
      }
    }
    CHECK(kotu == 0);
    if (kotu) printf("    sahne %d: %d piksel\n", s, kotu);
  }
}

static void testGun() {
  group("gündüz: iş sırası, kısmi basma");
  setClock(2026, 12, 28, 14, 0);
  otaProgress = -1, dxSelamli = false, dxGunI = 0, dxP = DP_YOK;
  homeShow();
  dxYerles();
  dxPaintAll();
  CHECK(dxVar && D.var && !D.asili && D.lamba);
  olc = Olcum();
  adim(1);
  CHECK(D.an == GA_SELAM && dxX() == 190);
  CHECK(bekle([] { return D.an == GA_KAYNAK && D.kaynak; }, 60) > 0 && dxX() == DX_TEZGAH);
  int tur = 0;
  bool cekic = false, bak = false, yuru = false;
  for (int i = 0; i < 1600; i++) {
    adim(1);
    cekic |= D.an == GA_CEKIC, bak |= D.an == GA_BAK && dxX() == DX_AMBLEM, yuru |= D.an == GA_YURU;
    tur = std::max<int>(tur, D.parca);
  }
  CHECK(cekic && bak && yuru && tur >= 4);
  CHECK(olc.fark == 0 && olc.sizan == 0);
  if (olc.fark || olc.sizan) printf("    farklı %d, dışarı taşan %d\n", olc.fark, olc.sizan);
}

static void testDokun() {
  group("dokunma: bakar, üç dokunuşta yumruk, basılı tutunca şarj");
  setClock(2026, 12, 28, 14, 0);
  homeShow();
  adim(30);
  auto dokun = [](int ms = 80) {
    shellTouch(true, 170, 150);
    for (int t = 0; t < ms; t += 25) g_ms += 25, shellTouch(true, 170, 150), lastInteract = g_ms, shellTick();
    for (int t = 0; t < 75; t += 25) g_ms += 25, shellTouch(false, 0, 0), shellTick();
  };
  dokun();
  adim(3);
  CHECK(dxP == DP_DOKUN && (D.an == GA_DON || D.an == GA_DIKDIK) && !D.catO && shScreen == SH_HOME && !ov.kind);
  dokun(), dokun();
  CHECK(bekle([] { return D.catO > 0; }, 10) >= 0 && D.catG == 10);
  adim(30);
  CHECK(bekle([] { return dxP == DP_BOS && !D.catO; }, 200) >= 0);
  dokun(2500);  // uzun basış
  CHECK(!ov.kind && shScreen == SH_HOME);
  CHECK(bekle([] { return D.catO > 0; }, 10) >= 0 && D.catG > 80);
  adim(20);
  CHECK(bekle([] { return !D.catO; }, 200) >= 0);
  // kaydırma şeritten başlasa da başlatıcıyı açar
  shellTouch(true, 250, 150);
  for (int x = 250; x > 90; x -= 16) g_ms += 16, shellTouch(true, x, 150);
  for (int t = 0; t < 100; t += 25) g_ms += 25, shellTouch(false, 0, 0);
  CHECK(shScreen == SH_LAUNCHER && !dxVar && !dxSarj && !dxDokBek);
  homeShow();
  CHECK(dxVar && olc.fark == 0 && olc.sizan == 0);
}

static void testGeceSabah() {
  group("22:00 zırhı asıp çıkar, 07:00 döner");
  CHECK(!dxGeceMi(-1) && dxGeceMi(1320) && dxGeceMi(0) && dxGeceMi(419) && !dxGeceMi(420) && !dxGeceMi(1319));
  {
    uint16_t u = dxUyku, k = dxKalk;
    dxUyku = 60, dxKalk = 480;  // 01:00-08:00
    CHECK(!dxGeceMi(0) && dxGeceMi(60) && dxGeceMi(479) && !dxGeceMi(480));
    dxUyku = dxKalk;
    CHECK(!dxGeceMi(60));
    dxUyku = u, dxKalk = k;
  }
  setClock(2026, 12, 28, 21, 58);
  homeShow();
  adim(10);
  CHECK(!D.asili);
  setClock(2026, 12, 28, 22, 0);
  bool adam = false, kapi = false;
  int n = 0;
  for (; n < 200 && !(D.asili && !D.lamba); n++) adim(1), adam |= D.adam, kapi |= D.kapi && D.adam;
  CHECK(n < 200 && adam && kapi && !D.var && !D.adam && !D.kapi && D.ton == DT_SONUK);
  auto a = serit();
  uint32_t p = dxPiksel;
  adim(40, false);
  CHECK(a == serit() && dxPiksel == p);  // boş atölyede hiçbir şey basılmaz
  dxDokBek = 1;  // gece dokunma: zırhın ışığı yanar
  adim(2);
  CHECK(D.ton == DT_NORMAL && a != serit());
  adim(8);
  CHECK(D.ton == DT_SONUK && a == serit());
  setClock(2026, 12, 29, 7, 0);
  adam = false;
  for (n = 0; n < 200 && !(D.var && D.an == GA_SELAM); n++) adim(1), adam |= D.adam;
  CHECK(n < 200 && adam && D.lamba && !D.asili && !D.kapi && dxX() == 212);
  // uykuda açılan kart: doğrudan boş atölye
  setClock(2026, 12, 29, 23, 30);
  dxYerles();
  CHECK(D.asili && !D.lamba && !D.var);
  adim(3);
  CHECK(D.asili && !D.adam && dxP == DP_GECE);
  CHECK(olc.fark == 0 && olc.sizan == 0);
}

static void testOdakAtolye() {
  group("odak: tezgâhta çalışır, bitince tüy yakar");
  setClock(2026, 12, 29, 23, 30);
  dxYerles();
  dxTuy = 7, D.tuy = 7;
  bool pomo = cfg.pomodoro;
  timerReset();
  cfg.pomodoro = true;
  homeShow();
  timerToggleRun();
  adim(2);
  CHECK(dxP == DP_ODAK && D.asili);  // gece de olsa gelir
  CHECK(bekle([] { return D.var && D.an == GA_KAYNAK; }, 300) > 0);
  CHECK(D.parca == 1);
  g_ms += 20 * 60000;
  adim(2);
  CHECK(D.parca == 4);
  dxDokBek = 1;
  adim(1);
  CHECK(dxP == DP_ODAK && !dxDokBek);
  g_ms += 5 * 60000;
  dxPomoDone();
  adim(1);
  CHECK(dxP == DP_ODUL && dxTuy == 8 && D.tuy == 7);
  CHECK(bekle([] { return D.tuy == 8; }, 60) > 0 && D.an == GA_BAK && dxX() == DX_AMBLEM);
  CHECK(bekle([] { return dxP == DP_GECE; }, 60) > 0);
  dxPomoDone();
  CHECK(dxTuy == 1);
  prefs.begin("golge", true);
  CHECK(prefs.getUChar("tuy", 0) == 1);
  prefs.end();
  dxOdulBek = false;
  timerReset();
  cfg.pomodoro = pomo;
  setClock(2026, 12, 30, 12, 0);
  dxYerles();
  dxPaintAll();
}

static void testOlaylar() {
  group("güncelleme, kopma, kapanma");
  homeShow();
  bekle([] { return dxP == DP_BOS && D.an == GA_KAYNAK; }, 300);
  otaProgress = 40;
  CHECK(dxIslemTick() && homeInfoKind == HI_ISLEM);
  adim(3);
  CHECK(dxP == DP_ISLEM && D.holo == 10);
  otaProgress = 100;
  adim(6);
  CHECK(D.holo == 26);
  otaProgress = -1;
  adim(3);
  CHECK(D.holo == -1);
  homeDrawInfo();
  CHECK(homeInfoKind == HI_BOS);
  g_wifi = true;
  kabuk(1000);
  g_wifi = false;
  kabuk(3000);
  CHECK(dxP != DP_HATA);  // kısa kopma sayılmaz
  kabuk(2000);
  CHECK(dxP == DP_HATA);
  adim(60);
  CHECK(dxP != DP_HATA);
  g_wifi = true;
  kabuk(1000);
  g_wifi = false;
  kabuk(6000);
  CHECK(dxP != DP_HATA);  // aynı neden 10 dakikada bir
  g_wifi = true;
  adim(40);
  uint32_t t0 = g_ms;
  dxKapan();
  CHECK(!D.lamba && D.ton == DT_GECE && dxP == DP_KAPAN && g_ms - t0 <= 2000);
  dxYerles();
  dxPaintAll();
  CHECK(olc.fark == 0 && olc.sizan == 0);
}

static void testSoz() {
  group("söz: dinler, düşünür, konuşur; gündüz ve gece");
  homeShow();
  bekle([] { return dxP == DP_BOS; }, 300);
  dxSozAyar(DZ_DINLE);
  adim(3);
  CHECK(D.an == GA_DINLE);
  dxSozAyar(DZ_DUSUN);
  adim(3);
  CHECK(D.an == GA_DUSUN && !dxSat.size());
  String uzun;
  for (int i = 0; i < 40; i++) uzun += "uzun cevap ";
  dxSozAyar(DZ_KONUS, "Kaynak yarım.");
  adim(3);
  CHECK(D.an == GA_KONUS && dxSat.size() >= 1);
  dxSozAyar(DZ_BITTI, uzun);
  CHECK(dxSayfaN() > 1);
  std::set<int> sayfa;
  for (int i = 0; i < 400 && dxSozMod; i++) adim(1), sayfa.insert(dxSay);
  CHECK(!dxSozMod && !dxSat.size() && (int)sayfa.size() > 1);
  CHECK(olc.fark == 0 && olc.sizan == 0);
  setClock(2026, 12, 30, 23, 0);
  dxYerles();
  dxPaintAll();
  adim(2);
  dxSozAyar(DZ_BITTI, "Saat kaç haberin var mı?");
  adim(3);
  CHECK(D.asili && D.ton == DT_NORMAL && dxSat.size());
  CHECK(bekle([] { return !dxSozMod; }, 300) > 0);
  adim(2);
  CHECK(D.ton == DT_SONUK && !dxSat.size());
  setClock(2026, 12, 31, 12, 0);
  dxYerles();
}

static void testPaketsiz() {
  group("SD yokken: atölye durur, Daxen tek kare");
  bool ok = packOk;
  packOk = false;
  homeShow();
  dxYerles();
  dxPaintAll();
  for (int i = 0; i < 300; i++) adim(1);
  setClock(2026, 12, 31, 22, 30);
  adim(200);
  CHECK(D.asili && olc.fark == 0 && olc.sizan == 0);
  packOk = ok;
  setClock(2027, 1, 1, 12, 0);
  dxYerles();
  dxPaintAll();
}

static void testBildirim() {
  group("bildirim balonu: atölye altını çizmez");
  homeShow();
  bekle([] { return dxP == DP_BOS && D.an == GA_KAYNAK; }, 300);
  toast("Bu iki satıra sığan uzunca bir bildirim yazısı, atölyenin üstüne biniyor olmalı");
  CHECK(toastY < AT_Y + AT_H);
  auto alt = [] {
    std::vector<uint16_t> v;
    for (int y = toastY; y < 240; y++)
      for (int x = 0; x < 320; x++) v.push_back(tft.readPixel(x, y));
    return v;
  };
  auto a = alt();
  for (int i = 0; i < 80; i++) g_ms += 25, shellTick();
  CHECK(alt() == a && toastUntil);
  g_ms += 1500;
  shellTick();
  CHECK(!toastUntil);
  dxPaintAll();
}

static void testUzun(int saat) {
  group("uzun çalışma: rastgele olaylar, her adım denetlenir");
  setClock(2027, 1, 1, 20, 0);
  homeShow();
  uint32_t r = getenv("TOHUM") ? atoi(getenv("TOHUM")) * 7919 + 1 : 12345;
  auto R = [&](int n) { return (r = r * 1103515245u + 12345u, (r >> 16) % n); };
  bool pomo = cfg.pomodoro;
  cfg.pomodoro = true;
  for (int i = 0; i < saat * 600; i++) {
    adim(1, i % 3 == 0);
    if (i % 5 == 0) g_epoch += 25;  // saat hızlı akar
    switch (R(260)) {
      case 0: dxDokBek = 1; break;
      case 1: dxDokBek = 2, dxYumruk = 10 + R(90); break;
      case 2: otaProgress = otaProgress < 0 ? R(100) : -1; break;
      case 3: dxHataBek = true; break;
      case 4: timerToggleRun(); break;
      case 5: dxPomoDone(); break;
      case 6: dxSozAyar(1 + R(4), R(2) ? "Kısa söz." : "Biraz daha uzun, balonun iki üç satıra yayıldığı bir söz bu."); break;
      case 7: dxSozAyar(DZ_YOK); break;
      case 8: dxSarj = 1; break;
      case 9: if (dxSarj) dxYumruk = dxSarj, dxSarj = 0, dxDokBek = 2; break;
      case 10: dxShow(false), dxShow(true), dxPaintAll(); break;
    }
  }
  otaProgress = -1, dxSarj = 0;
  dxSozAyar(DZ_YOK);
  timerReset();
  cfg.pomodoro = pomo;
  CHECK(olc.fark == 0 && olc.sizan == 0);
  if (olc.fark || olc.sizan) printf("    farklı %d, dışarı taşan %d\n", olc.fark, olc.sizan);
  int hepsi = 0;
  for (int a = 0; a < GA_N; a++)
    if (a != GA_ASKI && a != GA_AYURU && a != GA_ADUR)
      for (int k = 0; k < GOLGE_ILK[a + 1] - GOLGE_ILK[a]; k++) hepsi += !olc.kareler.count(a * 16 + k);
  std::sort(olc.px.begin(), olc.px.end());
  uint64_t t = 0;
  for (uint32_t p : olc.px) t += p;
  printf("    %zu adım, basılan piksel: ortalama %d, yüzde 95 %u, en çok %u; görülmeyen kare %d\n", olc.px.size(), (int)(t / olc.px.size()),
         olc.px[olc.px.size() * 95 / 100], olc.px.back(), hepsi);
  CHECK(olc.px.back() <= 320 * AT_H * 5 / 4 && olc.isler.size() >= 7);
}

#include "daxen_soz.h"
#include "daxen_el.h"
#include "daxen_not.h"
#include "daxen_ag.h"
#include "daxen_sd.h"

// --- görüntüler ---
static void seri(const char* ad, int n, int her) {
  for (int i = 0; i < n; i++) {
    adim(her, false);
    shot((std::string("x-") + ad + std::to_string(i)).c_str());
  }
}
static void preview(const std::string& only) {
  auto want = [&](const char* n) { return only.empty() || only == n; };
  setClock(2026, 12, 28, 14, 5);
  dxSelamli = false;
  homeShow();
  dxYerles();
  dxPaintAll();
  if (want("gun")) seri("gun", 12, 11);
  if (want("vur")) dxDokBek = 2, dxYumruk = 90, seri("vur", 6, 2);
  if (want("islem")) otaProgress = 62, homeDrawInfo(), seri("islem", 2, 5), otaProgress = -1, homeDrawInfo();
  if (want("hata")) dxHataBek = true, seri("hata", 4, 4);
  if (want("soz")) {
    dxSozAyar(DZ_DUSUN), seri("dusun", 1, 3);
    dxSozAyar(DZ_KONUS, "Üç kaynak daha var, sonra biter. Sen de başladığın işi bitir, Usta; yarım bırakılan iş paslanır. Lafı uzatma, tezgâha geç.");
    seri("soz", 2, 4);
    dxSozAyar(DZ_YOK);
  }
  if (want("gece")) setClock(2026, 12, 28, 22, 0), seri("gece", 12, 9);
  if (want("sabah")) setClock(2026, 12, 29, 7, 0), seri("sabah", 10, 7);
}

int main(int argc, char** argv) {
  setupState();
  g_wifi = true;
  std::string mode = argc > 1 ? argv[1] : "test", only = argc > 2 ? argv[2] : "";
  if (mode == "kare") {
    preview(only);
    return 0;
  }
  testDosya();
  testGun();
  testDokun();
  testGeceSabah();
  testOdakAtolye();
  testOlaylar();
  testSoz();
  testPaketsiz();
  testBildirim();
  testSozCekirdek();
  testPlan();
  testSohbet();
  testKomutlar();
  testEller();
  testNot();
  testDoktor();
  testUzun(getenv("UZUN") ? atoi(getenv("UZUN")) : 10);
  testSdYaz();
  testKuyruk();
  testKartTak();
  testAg();  // en sonda: saati dakikalarca ileri alır, kart doktoru bunu donma sayardı
  printf("%d geçti, %d başarısız\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
