#pragma once
// Daxen ve atölyesi (yalnız Araçlar; müzik oturumunda eski kahraman: os/hero.h). Ana ekranda y 100-191, sohbet
// uygulamasında başlığın altında (dxTop). Mantık ve kare dizileri docs/daxen/kart/ATOLYE.md, çizimler BICIM.md.
//
// Zemin ve yamalar yazılımın içinde (os/golge_veri.h), karakterin kareleri SD'deki varlık paketinde: her kare tek
// okumayla dxOnbellek'e alınır. Saniyede 8 adım. Her adımda sahne bir öğe listesi olarak kurulur (dxListe),
// önceki listeyle fark eden kutular ortak ara bellekte (spr, 264×52, 4 bit) kurulup basılır: titremez.
// SD ya da paket yoksa Daxen tek karede durur, atölye gene görünür.
#include "golge_veri.h"

static const int AT_Y = 100, AT_H = 92;
static int dxTop = AT_Y;  // şeridin ekrandaki tepesi
static bool dxVar = false;  // şerit şu an ekranda

// Palet tabloları: ek kare harcamadan ışık nabzı, sönük zırh, gece ve şarj
enum DxTon : uint8_t { DT_NORMAL, DT_N1, DT_N2, DT_SONUK, DT_GECE, DT_SARJ };
static const uint8_t DX_TON[6][16] = {
    {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15}, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 13, 14},
    {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 12, 12, 13}, {0, 1, 1, 2, 3, 4, 5, 6, 7, 8, 9, 2, 3, 4, 5, 5},
    {0, 1, 1, 1, 1, 2, 3, 4, 5, 5, 6, 1, 2, 2, 3, 3},      {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 12, 13, 14, 15, 15}};
static const uint8_t DX_NABIZ[8] = {DT_NORMAL, DT_NORMAL, DT_NORMAL, DT_N1, DT_N2, DT_N2, DT_N1, DT_NORMAL};

// Kare dizileri
struct DxDizi { uint8_t an, n, k[12]; };
enum : uint8_t { SQ_DON, SQ_NEFES, SQ_ASKI, SQ_BAK, SQ_SELAM0, SQ_SELAM1, SQ_SELAM2, SQ_GERIN, SQ_DIKDIK, SQ_DINLE, SQ_DUSUN, SQ_KONUS,
                 SQ_HATA0, SQ_HATA1, SQ_HATA2, SQ_KAPAN0, SQ_KAPAN1, SQ_KAPAN2, SQ_ISLEM, SQ_YUMRUK, SQ_DUR };
static const DxDizi DX_DIZI[] = {
    {GA_DON, 1, {0}}, {GA_NEFES, 8, {0, 0, 0, 1, 2, 2, 2, 1}}, {GA_ASKI, 1, {0}}, {GA_BAK, 1, {0}}, {GA_SELAM, 1, {0}}, {GA_SELAM, 1, {1}},
    {GA_SELAM, 1, {2}}, {GA_GERIN, 3, {0, 1, 1}}, {GA_DIKDIK, 1, {0}}, {GA_DINLE, 8, {0, 0, 0, 0, 1, 1, 1, 1}},
    {GA_DUSUN, 8, {0, 0, 0, 0, 0, 0, 1, 1}}, {GA_KONUS, 12, {0, 0, 1, 1, 1, 2, 2, 0, 1, 1, 2, 2}}, {GA_HATA, 1, {0}}, {GA_HATA, 4, {1, 1, 2, 2}},
    {GA_HATA, 1, {2}}, {GA_KAPAN, 1, {0}}, {GA_KAPAN, 1, {1}}, {GA_KAPAN, 1, {2}}, {GA_ISLEM, 8, {0, 0, 0, 0, 1, 1, 1, 1}}, {GA_YUMRUK, 1, {0}},
    {GA_NEFES, 1, {0}}};

static const int DX_TEZGAH = 114, DX_AMBLEM = 172, DX_YUVA = 248, DX_KAPI = 302, DX_ADIM4 = 27;  // yürüme adımı 6,75 piksel

// --- Durum ---
struct DxKivil { int16_t x, y; int8_t a, b; uint8_t o; };  // 1/8 piksel
struct Dx {
  int16_t x4 = 150 * 4, adx4 = 0;  // Daxen ve siluet: ayak ortası, çeyrek piksel
  int8_t yon = -1, ady = 1, salla = 0;
  uint8_t an = GA_NEFES, k = 0, ton = DT_NORMAL, aan = GA_ADUR, ak = 0;
  bool var = true, adam = false, asili = false, kapi = false, lamba = true, kaynak = false, flas = false;
  uint8_t parca = 1, tuy = 0;  // iş parçasının aşaması, duvardaki yanan tüy
  int8_t holo = -1;            // işlem penceresi: ilerleme 0-26
  uint8_t catO = 0, catG = 0;  // çatlak: kalan adım, güç 0-100
  int16_t catX = 0;
  uint32_t catT = 1;  // çatlağın tohumu: çizgiler her karede aynı yerden üretilir, saklanmaz
};
static Dx D;
static const int DX_KIV = 20;
static DxKivil dxKiv[DX_KIV];
static uint32_t dxTik = 0;

// Yapılacaklar: her adımda sıradaki iş bir kare ilerler; süresiz işler (SET) aynı adımda geçilir
enum : uint8_t { DO_POZ, DO_YURU, DO_KAYNAK, DO_CEKIC, DO_BEKLE, DO_ADAM, DO_ISLEM, DO_SARJ, DO_SET };
enum : uint8_t { DS_TON, DS_ASILI, DS_VAR, DS_ADAM, DS_KAPI, DS_LAMBA, DS_X, DS_POZ, DS_PARCA, DS_TUY, DS_FLAS, DS_CATLAK, DS_HOLO, DS_KAYNAK, DS_SOZ };
struct DxIs { uint8_t is, a; int16_t n; };
static const int DX_ISN = 40;
static DxIs dxQ[DX_ISN];
static uint8_t dxQh = 0, dxQn = 0;
static int16_t dxI = 0, dxA = 0;  // sıradaki işin içindeki adım, yardımcı sayaç
static uint32_t dxRnd = 2463534242u;
static uint32_t dxR(uint32_t n) {
  dxRnd ^= dxRnd << 13, dxRnd ^= dxRnd >> 17, dxRnd ^= dxRnd << 5;
  return dxRnd % n;
}

static void dxKoy(uint8_t is, uint8_t a, int n) {
  if (dxQn < DX_ISN) dxQ[(dxQh + dxQn++) % DX_ISN] = {is, a, (int16_t)n};
}
static void dxSet(uint8_t a, int n) { dxKoy(DO_SET, a, n); }
static void dxPoz(uint8_t sq, int n) { dxKoy(DO_POZ, sq, n); }

// --- Veri: karakterin kareleri (SD). Zemin ve yamalar yazılımın içinde, karolar hâlinde (dxYama) ---
struct DxOn { uint32_t off = 0; uint32_t at = 0; uint8_t b[2048]; };
static DxOn dxOn[2];
static uint32_t dxPak = 0;          // paketteki yeri
static uint32_t dxPakAt = 0;        // arandığı an (0: henüz aranmadı); bulunmazsa 5 saniyede bir yeniden
static bool dxPakVar = false;
static uint16_t dxOkuN = 0;         // ölçüm: SD okuması
static uint32_t dxOkuMax = 0;
static bool dxPaket() {
  if (!packOk) return dxPakAt = 0, dxPakVar = false;
  if (!dxPakAt || (!dxPakVar && millis() - dxPakAt > 5000)) {
    uint32_t len;
    dxPakAt = millis() | 1;
    dxPakVar = packFind("golge", dxPak, len) && len == GOLGE_LEN;
    dxOn[0].at = dxOn[1].at = 0;
  }
  return dxPakVar;
}
static const uint8_t* dxVeri(uint32_t off, uint32_t n) {
  if (off == GOLGE_TEK_OFF) return GOLGE_TEK;
  if (!dxPaket() || n > sizeof dxOn[0].b) return nullptr;
  for (DxOn& s : dxOn)
    if (s.at && s.off == off) return s.at = dxTik + 1, s.b;
  DxOn& s = dxOn[dxOn[0].at <= dxOn[1].at ? 0 : 1];
  uint32_t t0 = micros();
  s.at = 0;
  if (!packRead(dxPak + off, s.b, n)) return dxPakVar = false, nullptr;  // SD çıktı: tek kare
  dxOkuMax = std::max(dxOkuMax, (uint32_t)(micros() - t0));
  if (dxOkuN < 65535) dxOkuN++;
  s.off = off, s.at = dxTik + 1;
  return s.b;
}

// --- Sahne listesi ---
enum : uint8_t { OG_ZEMIN, OG_YAMA, OG_GOLGE, OG_KARE, OG_KIVIL, OG_ISIK, OG_HOLO, OG_FLAS, OG_CATLAK, OG_BALON };
struct DxOge {
  uint8_t tur, id, ton, ters;  // yama: id = ad, ton = bölüm
  int16_t x, bx;               // ayak ortası; kutunun solu
  uint16_t bw, sur;            // eni; içeriği her adım değişenlerde sürüm
  uint8_t by, bh, r0, r1;
};
static const int DX_OGN = 16;
static DxOge dxEski[DX_OGN];
static uint8_t dxEskiN = 0;
struct DxListe { DxOge o[DX_OGN]; uint8_t n = 0; };
static void dxEkle(DxListe& l, uint8_t tur, uint8_t id, uint8_t ton, uint8_t ters, int x, int bx, int by, int bw, int bh, uint16_t sur = 0) {
  if (l.n >= DX_OGN) return;
  int x1 = std::min(320, bx + bw), y1 = std::min(AT_H, by + bh);
  bx = std::max(0, bx), by = std::max(0, by);
  if (x1 <= bx || y1 <= by) return;
  DxOge& o = l.o[l.n++];
  memset(&o, 0, sizeof o);
  o.tur = tur, o.id = id, o.ton = ton, o.ters = ters, o.x = x, o.sur = sur;
  o.bx = bx, o.by = by, o.bw = x1 - bx, o.bh = y1 - by;
}
static void dxYamaEkle(DxListe& l, uint8_t ad, uint8_t bolum = 0) {
  const GolgeYama& y = GOLGE_YAMA[ad];
  dxEkle(l, OG_YAMA, ad, bolum, 0, 0, y.x, y.y, y.w, y.h);
}
static void dxKareEkle(DxListe& l, uint8_t an, uint8_t k, uint8_t ton, int8_t yon, int x) {
  uint8_t id = GOLGE_ILK[an] + k;
  const GolgeKare* f = &GOLGE_KARE[id];
  if (!dxVeri(f->off, (f->w + 1) / 2 * f->h)) id = 0, f = &GOLGE_KARE[0], an = GA_NEFES;  // SD yok: tek kare
  bool ters = an == GA_AYURU ? yon < 0 : (an == GA_YURU || an == GA_DON) && yon > 0;
  dxEkle(l, OG_KARE, id, ton, ters, x, ters ? x - f->ox - f->w : x + f->ox, f->oy, f->w, f->h);
}

static int dxX() { return D.x4 >> 2; }

// --- Söz balonu ---
static String dxSoz;                     // söylenen; boşsa balon yok
static std::vector<String> dxSat;        // satırları
static uint8_t dxSay = 0, dxSozSur = 0;  // sayfa, sürüm
static int16_t dxBalX = 0, dxBalW = 0;
static const int DX_SATIR = 6, DX_SATH = 13;
static void dxSozKur() {
  dxSat.clear();
  dxSozSur++;
  if (!dxSoz.length()) return dxSat.shrink_to_fit();
  int x = D.asili ? DX_YUVA : dxX();
  bool sag = x < 165;
  dxSat = wrapText(dxSoz, F_XS, std::min(156, sag ? 265 - x : x - 54));
  int w = 0;
  for (auto& s : dxSat) w = std::max(w, textW(s, F_XS));
  dxBalW = w + 14;
  dxBalX = sag ? std::min(313 - dxBalW, x + 34) : std::max(6, x - 34 - dxBalW);
}
static int dxSayfaN() { return ((int)dxSat.size() + DX_SATIR - 1) / DX_SATIR; }

static void dxListeKur(DxListe& l) {
  dxEkle(l, OG_ZEMIN, D.lamba ? GY_GUN : GY_GECE, 0, 0, 0, 0, 0, 320, AT_H);
  if (D.lamba) {
    if (D.kaynak) dxYamaEkle(l, GY_KAYNAK);
    dxYamaEkle(l, D.kaynak ? GY_PARCAK : GY_PARCA, D.parca);
    dxYamaEkle(l, GY_AMBLEM, D.tuy);
  }
  if (D.kapi) dxYamaEkle(l, D.lamba ? GY_KAPI : GY_KAPIG);
  if (D.asili) {
    dxYamaEkle(l, D.lamba ? GY_YUVA : GY_YUVAG);
    if (dxPaket()) dxKareEkle(l, GA_ASKI, 0, D.ton == DT_NORMAL ? DT_NORMAL : D.lamba ? DT_SONUK : DT_GECE, -1, DX_YUVA);
  }
  int x = dxX();
  if (D.var) {
    dxEkle(l, OG_GOLGE, 0, 0, 0, 0, x - 17, 88, 34, 2);
    dxKareEkle(l, D.an, D.k, D.ton == DT_NORMAL ? DX_NABIZ[(dxTik >> 1) & 7] : D.ton, D.yon, x + D.salla);
  }
  if (D.adam && dxPaket()) dxKareEkle(l, D.aan, D.ak, DT_NORMAL, D.ady, D.adx4 >> 2);
  int x0 = 999, y0 = 999, x1 = -1, y1 = -1;
  for (const DxKivil& k : dxKiv)
    if (k.o) x0 = std::min(x0, k.x >> 3), x1 = std::max(x1, (k.x >> 3) + 2), y0 = std::min(y0, k.y >> 3), y1 = std::max(y1, (k.y >> 3) + 1);
  if (x1 > x0) dxEkle(l, OG_KIVIL, 0, 0, 0, 0, x0, y0, x1 - x0, y1 - y0, dxTik);
  if (D.kaynak) dxEkle(l, OG_ISIK, 0, 0, 0, 0, 84, 31, 8, 9);
  if (D.holo >= 0) dxEkle(l, OG_HOLO, D.holo, 0, 0, x + 30, x + 24, 9, 38, 26, dxTik);
  if (D.flas) dxEkle(l, OG_FLAS, 0, 0, 0, 0, x - 40, 0, 88, AT_H);
  if (D.catO) dxEkle(l, OG_CATLAK, D.catG, 0, 0, D.catX, D.catX - 70 - D.catG, 0, 140 + 2 * D.catG, AT_H, D.catT);
  if (dxSat.size()) dxEkle(l, OG_BALON, dxSay, 0, 0, dxBalX, dxBalX, 2, dxBalW, std::min(DX_SATIR, (int)dxSat.size() - dxSay * DX_SATIR) * DX_SATH + 9, dxSozSur);
}

// --- Çizim ---
// Şeridin y satırını r[x0..x1) içine kurar (piksel başına palet sırası)
static void dxYama(const GolgeYama& g, int bolum, int y, int a, int b, uint8_t* r) {  // yamanın y satırından r[a..b)
  int k0 = g.x >> 3, en = ((g.x + g.w + 7) >> 3) - k0, y0 = g.y >> 2, boy = ((g.y + g.h + 3) >> 2) - y0;
  const uint16_t* d = GOLGE_DIZI + g.dizi + (bolum * boy + (y >> 2) - y0) * en;
  while (a < b) {
    const uint8_t* k = GOLGE_KARO + d[(a >> 3) - k0] * 16 + (y & 3) * 4;
    do r[a] = a & 1 ? k[(a & 7) >> 1] & 15 : k[(a & 7) >> 1] >> 4;
    while (++a < b && (a & 7));
  }
}
static void dxSatir(const DxListe& l, int y, int x0, int x1, uint8_t* r) {
  for (int i = 0; i < l.n; i++) {
    const DxOge& o = l.o[i];
    if (o.tur > OG_KARE) break;
    if (y < o.by || y >= o.by + o.bh) continue;
    int a = std::max<int>(x0, o.bx), b = std::min<int>(x1, o.bx + o.bw);
    if (a >= b) continue;
    if (o.tur == OG_GOLGE) {
      memset(r + a, 1, b - a);
    } else if (o.tur == OG_KARE) {
      const GolgeKare& f = GOLGE_KARE[o.id];
      int s = (f.w + 1) / 2;
      const uint8_t* p = dxVeri(f.off, s * f.h);
      if (!p) continue;
      p += (y - f.oy) * s;
      const uint8_t* t = DX_TON[o.ton];
      int sol = o.ters ? o.x - f.ox - 1 : o.x + f.ox;
      for (int x = a; x < b; x++) {
        int j = o.ters ? sol - x : x - sol;
        uint8_t c = j & 1 ? p[j >> 1] & 15 : p[j >> 1] >> 4;
        if (c) r[x] = t[c];
      }
    } else {  // zemin, yama
      dxYama(GOLGE_YAMA[o.id], o.ton, y, a, b, r);
    }
  }
}

// Yazıyı balonun koyu zemininden açığa giden paletle ara belleğe basan hedef (ui/font.h fontDraw)
struct DxYazi {
  void drawRect(int, int, int, int, uint16_t) {}
  void setTextFont(uint8_t) {}
  void setTextSize(uint8_t) {}
  void setTextColor(uint16_t, uint16_t) {}
  void setTextDatum(uint8_t) {}
  void drawString(const String&, int, int) {}
  int textWidth(const String&) { return 0; }
};
static inline void fontPut(DxYazi&, int x, int y, uint16_t* px, int n) {
  static const uint8_t T[16] = {2, 2, 2, 3, 3, 4, 4, 5, 5, 6, 7, 7, 8, 9, 9, 10};
  for (int i = 0; i < n; i++) spr.drawPixel(x + i, y, T[px[i] & 15]);
}

static void dxCatlakCiz(const DxOge& o, int ox, int oy) {
  uint32_t t = D.catT;
  auto rnd = [&]() {
    t ^= t << 13, t ^= t >> 17, t ^= t << 5;
    return (t & 0xFFFF) / 65536.f;
  };
  float g = o.id / 100.f, x = o.x, y = 34;
  auto ciz = [&](float ax, float ay, float bx, float by) {
    spr.drawLine((int)ax - ox + 1, (int)ay - oy + 1, (int)bx - ox + 1, (int)by - oy + 1, 1);
    spr.drawLine((int)ax - ox, (int)ay - oy, (int)bx - ox, (int)by - oy, 10);
  };
  int n = 7 + (int)(g * 5);
  for (int i = 0; i < n; i++) {
    float a = i * 6.283f / n + rnd() * .4f, px = x, py = y, kal = 18 + rnd() * 26 + g * 90;
    while (kal > 0) {
      float s = 5 + rnd() * 9;
      a += (rnd() - .5f) * .32f;
      float nx = px + cosf(a) * s, ny = py + sinf(a) * s * .8f;
      ciz(px, py, nx, ny);
      if (rnd() < .3f) ciz(nx, ny, nx + cosf(a + 1) * s * .7f, ny + sinf(a + 1) * s * .7f);
      px = nx, py = ny, kal -= s;
    }
  }
  const float R[2] = {7 + g * 6, 17 + g * 16};
  for (float q : R) {
    float lx = 0, ly = 0;
    for (int i = 0; i <= 9; i++) {
      float a = i / 9.f * 6.283f, r = q * (.8f + rnd() * .4f), nx = x + cosf(a) * r, ny = y + sinf(a) * r * .85f;
      if (i && rnd() < .72f) ciz(lx, ly, nx, ny);
      lx = nx, ly = ny;
    }
  }
}

static void dxUst(const DxListe& l, int ox, int oy, int w, int h) {  // kodla çizilenler
  for (int i = 0; i < l.n; i++) {
    const DxOge& o = l.o[i];
    if (o.tur < OG_KIVIL || o.bx >= ox + w || o.bx + o.bw <= ox || o.by >= oy + h || o.by + o.bh <= oy) continue;
    int x = o.x - ox;
    switch (o.tur) {
      case OG_KIVIL:
        for (const DxKivil& k : dxKiv)
          if (k.o) spr.fillRect((k.x >> 3) - ox, (k.y >> 3) - oy, k.o > 2 ? 2 : 1, 1, k.o > 2 ? 15 : 14);
        break;
      case OG_ISIK:
        spr.fillRect(86 - ox, 34 - oy, 4, 4, 15);
        spr.fillRect(84 - ox, 35 - oy, 8, 1, 14);
        spr.fillRect(87 - ox, 31 - oy, 1, 9, 14);
        break;
      case OG_HOLO: {
        int y = 9 - oy;
        spr.fillRect(x, y, 32, 25, 11);
        spr.drawRect(x, y, 32, 25, 13);
        spr.fillRect(x - 6, y + 25, 6, 1, 13);
        for (int j = 0; j < 6; j++) {
          int b = 2 + (int)((sinf(o.sur * .9f + j * 1.7f) + 1) * 5);
          spr.fillRect(x + 4 + j * 4, y + 16 - b, 3, b, 14);
        }
        spr.fillRect(x + 3, y + 19, 26, 3, 12);
        if (o.id) spr.fillRect(x + 3, y + 19, o.id, 3, 15);
        break;
      }
      case OG_FLAS: spr.fillRect(o.bx - ox, -oy, o.bw, AT_H, 15); break;
      case OG_CATLAK: dxCatlakCiz(o, ox, oy); break;
      case OG_BALON: {
        int y = o.by - oy;
        spr.fillRect(x, y, dxBalW, o.bh, 2);
        spr.drawRect(x, y, dxBalW, o.bh, 13);
        DxYazi g;
        for (int j = 0; j < DX_SATIR; j++) {
          int s = o.id * DX_SATIR + j, yy = y + 4 + j * DX_SATH;
          if (s >= (int)dxSat.size() || yy >= h) break;
          if (yy + DX_SATH + 3 > 0) fontDraw<DxYazi, true>(g, F_XS, dxSat[s], x + 7, yy + DX_SATH / 2 + 1, 15, 0, ML_DATUM);
        }
        break;
      }
    }
  }
}

static uint32_t dxPiksel = 0;  // ölçüm: basılan piksel
static void dxBas(const DxListe& l, int x0, int y0, int x1, int y1) {  // [x0,x1) × [y0,y1), şerit koordinatı
  x0 = std::max(x0, fxX0), x1 = std::min(x1, fxX1), y0 = std::max(y0, 0);
  y1 = std::min(y1, (toastUntil ? std::min<int>(toastY, SCR_H) : SCR_H) - dxTop);  // balon bildirimin altını çizmez
  if (x0 >= x1 || y0 >= y1) return;
  if (!((x1 - x0) & 1) && x1 < 320) x1++;  // tek sayı en: TFT_eSPI satır sonunu ayrı basmaz
  sprPalN = 16;
  for (int i = 0; i < 16; i++) spr.setPaletteColor(i, sprPal[i] = GOLGE_PAL[i]);
  uint8_t r[320];
  for (int ox = x0; ox < x1; ox += SPR_W)
    for (int oy = y0; oy < y1; oy += SPR_H) {
      int w = std::min(SPR_W, x1 - ox), h = std::min(SPR_H, y1 - oy);
      for (int j = 0; j < h; j++) {
        dxSatir(l, oy + j, ox, ox + w, r);
#ifndef HOST
        uint8_t* m = (uint8_t*)spr.getPointer() + j * (SPR_W >> 1);
        const uint8_t* s = r + ox;
        for (int i = 0; i < w; i += 2) *m++ = s[i] << 4 | (i + 1 < w ? s[i + 1] : 0);
#else
        for (int i = 0; i < w; i++) spr.drawPixel(i, j, r[ox + i]);
#endif
      }
      dxUst(l, ox, oy, w, h);
      spr.pushSprite(ox, dxTop + oy, 0, 0, w, h);
      dxPiksel += w * h;
    }
}

struct DxKutu { int16_t x0, y0, x1, y1; };
static void dxKutuEkle(DxKutu* k, int& n, int cap, DxKutu r) {
  auto alan = [](const DxKutu& a) { return (int32_t)(a.x1 - a.x0) * (a.y1 - a.y0); };
  auto bir = [](const DxKutu& a, const DxKutu& b) {
    return DxKutu{std::min(a.x0, b.x0), std::min(a.y0, b.y0), std::max(a.x1, b.x1), std::max(a.y1, b.y1)};
  };
  for (;;) {
    int en = -1;
    int32_t kazan = n >= cap ? 0x7FFFFFFF : 0;
    for (int i = 0; i < n; i++) {
      int32_t f = alan(bir(k[i], r)) - (alan(k[i]) + alan(r)) - (alan(k[i]) + alan(r)) / 5;  // birleşik kutu en çok %20 büyükse
      if (f < kazan) kazan = f, en = i;
    }
    if (en < 0) break;
    r = bir(k[en], r);
    k[en] = k[--n];
  }
  k[n++] = r;
}

// Önceki adımdan farkı basar
static void dxFark() {
  DxListe l;
  dxListeKur(l);
  DxKutu k[6];
  int n = 0;
  auto yok = [](const DxOge& a, const DxOge* o, int m) {
    for (int i = 0; i < m; i++)
      if (!memcmp(&a, &o[i], sizeof a)) return false;
    return true;
  };
  auto kutu = [](const DxOge& o) { return DxKutu{o.bx, o.by, (int16_t)(o.bx + o.bw), (int16_t)(o.by + o.bh)}; };
  for (int i = 0; i < dxEskiN; i++)
    if (yok(dxEski[i], l.o, l.n)) dxKutuEkle(k, n, 6, kutu(dxEski[i]));
  for (int i = 0; i < l.n; i++)
    if (yok(l.o[i], dxEski, dxEskiN)) dxKutuEkle(k, n, 6, kutu(l.o[i]));
  for (int i = 0; i < n; i++) dxBas(l, k[i].x0, k[i].y0, k[i].x1, k[i].y1);
  memcpy(dxEski, l.o, sizeof(DxOge) * l.n);
  dxEskiN = l.n;
}
// Şeridin tamamı (kayarak geçişte yalnız görünen sütunlar)
static void dxPaintAll() {
  if (!sprOk) {
    tft.fillRect(0, dxTop, SCR_W, AT_H, C_BG);
    return;
  }
  DxListe l;
  dxListeKur(l);
  dxBas(l, 0, 0, 320, AT_H);
  memcpy(dxEski, l.o, sizeof(DxOge) * l.n);
  dxEskiN = l.n;
}
#include "atolye_is.h"
