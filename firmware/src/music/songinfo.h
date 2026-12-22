#pragma once
// Müzik oturumu · şarkının kimliği: dalgası (boyunca yükseklik), kapağı, renkleri, sözleri.
//  - Dalga: şarkı çözülmeden çıkarılır. MP3'te her çerçevenin yan bilgisinde "global_gain" vardır (o anki
//    yükseklik); dosyanın 148 yerinden birer çerçevenin yan bilgisi okunur (yer başına ~1,5 KB).
//  - Kapak: ID3 etiketindeki JPEG, ROM'daki çözücüyle 64×64'e küçültülür (parlaklık 4 bit, renk 16×16).
//    Kapak yoksa ya da JPEG aşamalıysa şarkının adından bir kapak üretilir.
//  - Sonuç SD'ye yazılır (/daxen/sys/sahne/<özet>.dvs); aynı şarkı bir daha açılınca hemen gelir.
//  - Söz: şarkıyla aynı adda .lrc ya da /daxen/soz/<ad>.lrc (zaman damgalı).
// Hepsi arayüz görevinde, küçük adımlarla (siTick); çalar beklemez.
#include "stage.h"

static const int WV_N = 148;
#define SI_DIR "/daxen/sys/sahne"
#define LRC_DIR "/daxen/soz"

struct SongInfo {
  int idx = -2;          // hangi şarkı (liste numarası)
  uint32_t key = 0;      // yolun özeti
  uint8_t wave[WV_N];
  int done = 0;          // dalganın kaç yeri hazır
  uint32_t start = 0, size = 0;  // sesin başı, dosya boyu
  uint32_t picOff = 0, picLen = 0;
  bool picJpg = false, art = false;  // art: gerçek kapak
  uint8_t h1 = 0, h2 = 0;  // renk tonları (0..255)
  uint8_t stage = 0;       // 0: önbellek, 1: kapak, 2: dalga, 3: kaydet, 4: bitti
  float gain = 1;          // eşitleme kazancı
  uint16_t coverGen = 0;   // kapak değişti (sahne ve panel yeniden okur)
};
static SongInfo si;

struct SiHead {  // önbellek dosyasının başı
  char magic[4];
  uint32_t size;
  uint8_t h1, h2, art, res;
  uint8_t wave[WV_N];
};

static uint32_t siKey(const String& p) {
  uint32_t h = 2166136261u;
  for (unsigned i = 0; i < p.length(); i++) h = (h ^ (uint8_t)p[i]) * 16777619u;
  return h;
}
static String siPath(uint32_t key) {
  char b[48];
  snprintf(b, sizeof b, SI_DIR "/%08x.dvs", (unsigned)key);
  return b;
}

// --- Dalga ---
// Çerçeve başı bulup ilk kanalın global_gain'ini verir (0..255); −1: çerçeve yok
static int siGain(const uint8_t* b, int n) {
  for (int i = 0; i + 44 < n; i++) {
    if (b[i] != 0xFF || (b[i + 1] & 0xE6) != 0xE2) continue;  // eşleşme + Layer III
    int ver = (b[i + 1] >> 3) & 3, bri = b[i + 2] >> 4, sri = (b[i + 2] >> 2) & 3;
    if (ver == 1 || bri == 0 || bri == 15 || sri == 3) continue;
    static const uint16_t BR1[15] = {0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320};
    static const uint16_t BR2[15] = {0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160};
    static const uint16_t FS[3] = {44100, 48000, 32000};
    bool v1 = ver == 3, mono = (b[i + 3] >> 6) == 3;
    int fs = FS[sri] >> (v1 ? 0 : ver == 2 ? 1 : 2), len = (v1 ? 144000 : 72000) * (v1 ? BR1[bri] : BR2[bri]) / fs + ((b[i + 2] >> 1) & 1);
    // Rastlantı eşleşme olmasın: sonraki çerçevenin başı da yerinde (arabellekteyse)
    if (i + len + 1 < n && (b[i + len] != 0xFF || (b[i + len + 1] & 0xE6) != 0xE2)) continue;
    const uint8_t* s = b + i + 4 + (b[i + 1] & 1 ? 0 : 2);
    // Yan bilgi: MPEG1: 9 + (5|3) + 4×kanal bit; MPEG2: 8 + (1|2). Sonra her parça: 12 + 9 bit, 8 bit global_gain
    int pre = v1 ? 9 + (mono ? 5 : 3) + (mono ? 4 : 8) : 8 + (mono ? 1 : 2);
    int gl = v1 ? 59 : 63, ch = mono ? 1 : 2, best = 0;  // bir parçanın bit sayısı
    for (int g = 0; g < (v1 ? 2 : 1) * ch; g++) {
      int bit = pre + g * gl + 21, by = bit >> 3;
      if (s + by + 1 >= b + n) break;
      int v = ((s[by] << 8 | s[by + 1]) >> (8 - (bit & 7))) & 255;
      best = std::max(best, v);
    }
    return best;
  }
  return -1;
}
static uint8_t siLevel(int gg) {  // global_gain → 0..255 (210 ≈ tam yükseklik, 4 adım = 6 dB)
  if (gg < 0) return 0;
  return (uint8_t)svClamp((gg - 138) * 4.1f, 0, 255);
}

// --- Kapak: 64×64 yama (svMem düzeni: scenes.h svCover) ---
struct SiArt {  // kapak üretilirken ara toplamlar
  uint8_t* t;   // 2560 bayt
  int w, h, side, ox, oy;
  int16_t cb[256], cr[256];
  uint8_t cn[256];  // en çok 255 örnek (toplam 16 bite sığar)
};
// Yığından yer alınmaz: kareler arasında boş duran çizim ara belleğinin (5 KB) ilk yarısı kapak, sonrası toplamlar
static_assert(CV_LEN + sizeof(SiArt) <= sizeof svBuf, "kapak ara belleğe sığmalı");
static uint8_t* siWork() { return (uint8_t*)svBuf; }
static SiArt& siArt() { return *(SiArt*)((uint8_t*)svBuf + CV_LEN); }
static const uint8_t SI_BAYER[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
static void siPut(SiArt& a, int u, int v, int r, int g, int b) {  // u, v: 0..63
  int y = (77 * r + 150 * g + 29 * b) >> 8;
  int q = (y * 15 * 16 / 255 + SI_BAYER[(v & 3) * 4 + (u & 3)]) >> 4;
  if (q > 15) q = 15;
  int i = v * CV_N + u;
  uint8_t& o = a.t[i >> 1];
  o = i & 1 ? (o & 0xF0) | q : (o & 15) | q << 4;
  int j = (v >> 2) * 16 + (u >> 2);
  if (a.cn[j] == 255) return;
  a.cb[j] += (b - y) * 144 >> 8;
  a.cr[j] += (r - y) * 183 >> 8;
  a.cn[j]++;
}
static void siArtBegin(SiArt& a, uint8_t* t) {
  memset(&a, 0, sizeof a);
  a.t = t;
  memset(t, 0, 2048);
  memset(t + 2048, 128, 512);
}
static void siArtEnd(SiArt& a) {
  for (int j = 0; j < 256; j++) {
    int n = std::max<int>(1, a.cn[j]);
    a.t[2048 + j] = (uint8_t)constrain(128 + a.cb[j] / n, 0, 255);
    a.t[2304 + j] = (uint8_t)constrain(128 + a.cr[j] / n, 0, 255);
  }
}
// Kapaktan iki baskın renk tonu (canlı karelerin ağırlığıyla 12 dilimlik çember)
static void siHues(const uint8_t* t, uint8_t& h1, uint8_t& h2) {
  float w[12] = {0}, sx[12] = {0};
  for (int j = 0; j < 256; j++) {
    int cb = t[2048 + j] - 128, cr = t[2304 + j] - 128, m = abs(cb) + abs(cr);
    if (m < 14) continue;
    uint16_t c = svCover(t, (j & 15) * 4 + 2, (j >> 4) * 4 + 2);
    float r = (c >> 11) / 31.f, g = ((c >> 5) & 63) / 63.f, b = (c & 31) / 31.f, mx = std::max(r, std::max(g, b)), mn = std::min(r, std::min(g, b));
    if (mx - mn < 0.08f) continue;
    float h = mx == r ? (g - b) / (mx - mn) : mx == g ? 2 + (b - r) / (mx - mn) : 4 + (r - g) / (mx - mn);
    h = h / 6;
    if (h < 0) h += 1;
    int k = std::min(11, (int)(h * 12));
    float q = (mx - mn) * (0.3f + mx);
    w[k] += q;
    sx[k] += q * h;
  }
  int a = -1, b = -1;
  for (int k = 0; k < 12; k++)
    if (w[k] > 0 && (a < 0 || w[k] > w[a])) a = k;
  if (a < 0) return;  // siyah beyaz kapak: addan gelen renkler kalır
  for (int k = 0; k < 12; k++) {
    int d = abs(k - a);
    if (std::min(d, 12 - d) >= 2 && w[k] > w[a] * 0.06f && (b < 0 || w[k] > w[b])) b = k;
  }
  h1 = (uint8_t)(sx[a] / w[a] * 255);
  h2 = b >= 0 ? (uint8_t)(sx[b] / w[b] * 255) : (uint8_t)(h1 + 34);
}
// Kapaksız şarkı: addan türeyen desen (her şarkıya hep aynı)
static void siMakeArt(uint8_t* t, uint32_t key, float h1, float h2) {
  SiArt* a = &siArt();
  siArtBegin(*a, t);
  uint32_t k = svHash(key);
  int kind = k % 5;
  float a0 = (k >> 8 & 255) / 40.f, s0 = 1.2f + (k >> 16 & 7) * 0.3f, ca = cosf(a0), sa = sinf(a0);
  uint16_t c0 = svHsv(h1, 0.72f, 0.22f), c1 = svHsv(h1, 0.60f, 0.86f), c2 = svHsv(h2, 0.62f, 0.88f), c3 = rgbn(222, 218, 208);
  for (int v = 0; v < 64; v++)
    for (int u = 0; u < 64; u++) {
      float x = (u - 31.5f) / 32, y = (v - 31.5f) / 32, r = sqrtf(x * x + y * y);
      float rx = x * ca + y * sa, ry = y * ca - x * sa;
      uint16_t c = mix565(c0, c1, svClamp(0.5f - y * 0.5f, 0, 1));
      switch (kind) {
        case 0:  // güneş ve dalgalar
          if (hypotf(x, y + 0.18f) < 0.46f) c = c2;
          if (y > 0.28f + 0.07f * sinf(x * 9 + a0)) c = c0;
          if (y > 0.52f + 0.06f * sinf(x * 7 - a0)) c = svDim(c1, 3);
          break;
        case 1:  // eğik şeritler
          if (sinf(rx * 9 * s0) > 0.1f) c = c2;
          if (fabsf(ry) < 0.16f) c = c3;
          break;
        case 2:  // iç içe halkalar
          c = fmodf(r * 4.5f * s0 + a0, 1.f) < 0.5f ? c1 : c0;
          if (r < 0.2f) c = c2;
          break;
        case 3:  // kesişen daireler
          if (hypotf(x - 0.26f, y) < 0.5f) c = c2;
          if (hypotf(x + 0.26f, y) < 0.5f) c = hypotf(x - 0.26f, y) < 0.5f ? c3 : c1;
          else if (hypotf(x - 0.26f, y) >= 0.5f) c = c0;
          break;
        default:  // üçgenler
          c = fabsf(fmodf(fabsf(rx) * 2.4f, 1.f) - 0.5f) * 2 > fabsf(fmodf(fabsf(ry) * 2.4f, 1.f)) ? c1 : c0;
          if (fabsf(rx) + fabsf(ry) < 0.42f) c = c2;
      }
      siPut(*a, u, v, (c >> 11) * 255 / 31, ((c >> 5) & 63) * 255 / 63, (c & 31) * 255 / 31);
    }
  siArtEnd(*a);
}

// JPEG (ROM'daki TJpgDec): MP3'ün içinden, küçültülerek; ortadan kare kırpılır
#ifndef HOST
#include "rom/tjpgd.h"
struct SiJpg {
  File* f;
  uint32_t left;
  SiArt* a;
  uint32_t t0;  // çok büyük resim ekranı dondurmasın: SI_JPG_MS'de bırakılır, kapak addan üretilir
};
static const uint32_t SI_JPG_MS = 1800;
static UINT siJpgIn(JDEC* jd, BYTE* buf, UINT n) {
  SiJpg* j = (SiJpg*)jd->device;
  if (n > j->left) n = j->left;
  j->left -= n;
  if (buf) return j->f->read(buf, n);
  j->f->seek(j->f->position() + n);
  return n;
}
static UINT siJpgOut(JDEC* jd, void* bmp, JRECT* r) {
  SiArt& a = *((SiJpg*)jd->device)->a;
  if (millis() - ((SiJpg*)jd->device)->t0 > SI_JPG_MS) return 0;
  const uint8_t* p = (const uint8_t*)bmp;
  for (int y = r->top; y <= r->bottom; y++)
    for (int x = r->left; x <= r->right; x++, p += 3) {
      int sx = x - a.ox, sy = y - a.oy;
      if (sx < 0 || sy < 0 || sx >= a.side || sy >= a.side) continue;
      int u0 = (sx * CV_N + a.side - 1) / a.side, u1 = ((sx + 1) * CV_N + a.side - 1) / a.side;  // büyütülürken boşluk kalmasın
      int v0 = (sy * CV_N + a.side - 1) / a.side, v1 = ((sy + 1) * CV_N + a.side - 1) / a.side;
      for (int v = v0; v < v1 && v < CV_N; v++)
        for (int u = u0; u < u1 && u < CV_N; u++) siPut(a, u, v, p[0], p[1], p[2]);
    }
  return 1;
}
static bool siJpgArt(File& f, uint32_t off, uint32_t len, uint8_t* t) {
  const size_t WORK = 3100;
  std::unique_ptr<uint8_t, void (*)(void*)> work((uint8_t*)malloc(WORK), free);
  SiArt* a = &siArt();
  if (!work || !f.seek(off)) return false;
  JDEC jd;
  SiJpg j{&f, len, a, millis()};
  if (jd_prepare(&jd, siJpgIn, work.get(), WORK, &j) != JDR_OK) return false;
  uint8_t sc = 0;
  while (sc < 3 && (std::min(jd.width, jd.height) >> (sc + 1)) >= CV_N) sc++;
  siArtBegin(*a, t);
  a->w = jd.width >> sc, a->h = jd.height >> sc;
  a->side = std::min(a->w, a->h);
  a->ox = (a->w - a->side) / 2, a->oy = (a->h - a->side) / 2;
  if (a->side < 8 || jd_decomp(&jd, siJpgOut, sc) != JDR_OK) return false;
  siArtEnd(*a);
  return true;
}
#else
static bool g_siJpgOk = true;
static bool siJpgArt(File&, uint32_t, uint32_t len, uint8_t* t) {
  if (!g_siJpgOk) return false;
  siMakeArt(t, len, 0.08f, 0.55f);
  return true;
}
#endif

// ID3v2 etiketindeki resmin yeri (APIC): türü, açıklaması atlanır
static bool siFindPic(File& f, uint32_t& off, uint32_t& len, bool& jpg) {
  uint8_t h[10];
  if (!f.seek(0) || f.read(h, 10) != 10 || memcmp(h, "ID3", 3)) return false;
  uint8_t ver = h[3];
  uint32_t end = 10 + (((h[6] & 0x7F) << 21) | ((h[7] & 0x7F) << 14) | ((h[8] & 0x7F) << 7) | (h[9] & 0x7F)), pos = 10;
  if (ver < 3) return false;
  for (int guard = 0; pos + 10 < end && guard < 64; guard++) {
    uint8_t fh[10];
    if (!f.seek(pos) || f.read(fh, 10) != 10 || !fh[0]) break;
    uint32_t fs = ver >= 4 ? ((fh[4] & 0x7F) << 21) | ((fh[5] & 0x7F) << 14) | ((fh[6] & 0x7F) << 7) | (fh[7] & 0x7F)
                           : ((uint32_t)fh[4] << 24) | (fh[5] << 16) | (fh[6] << 8) | fh[7];
    if (fs > end - pos - 10) break;
    if (!memcmp(fh, "APIC", 4) && fs > 32) {
      uint8_t b[200];
      int n = f.read(b, std::min<uint32_t>(sizeof b, fs));
      for (int i = 1; i + 3 < n; i++)  // resmin ilk baytları: JPEG FF D8 FF, PNG 89 50 4E 47
        if ((b[i] == 0xFF && b[i + 1] == 0xD8 && b[i + 2] == 0xFF) || (b[i] == 0x89 && b[i + 1] == 'P')) {
          off = pos + 10 + i;
          len = fs - i;
          jpg = b[i] == 0xFF;
          return true;
        }
      return false;
    }
    pos += 10 + fs;
  }
  return false;
}

// Şarkı eşitleme: dalganın yüksek yarısının ortalaması ortak bir düzeye çekilir (en çok ±5 dB)
static float siSongGain(const uint8_t* w, int n) {
  if (n < WV_N) return 1;
  uint32_t s = 0, c = 0, all = 0;
  for (int i = 0; i < n; i++) all += w[i];
  uint32_t av = all / n;
  for (int i = 0; i < n; i++)
    if (w[i] >= av) s += w[i], c++;
  if (!c || s / c < 30) return 1;
  float db = (205.f - (float)s / c) / 4.1f * 1.505f;  // siLevel'in tersi: 1 adım global_gain = 1,5 dB
  db = svClamp(db, -5, 5);
  return powf(10.f, db / 20.f);
}

static void siNameHues(uint32_t key, uint8_t& h1, uint8_t& h2) {
  uint32_t k = svHash(key);
  h1 = k & 255;
  h2 = (uint8_t)(h1 + 60 + (k >> 8 & 63));
}
// Şarkı değişti: renkler hemen addan gelir, gerisi siTick'te
static void siOpen(int idx, const String& path, uint32_t start, uint32_t size) {
  si.idx = idx;
  si.key = siKey(path);
  si.done = 0;
  si.start = start;
  si.size = size;
  si.stage = 0;
  si.art = false;
  si.gain = 1;
  si.picOff = si.picLen = 0;
  siNameHues(si.key, si.h1, si.h2);
  si.coverGen++;
  memset(si.wave, 0, sizeof si.wave);
  svTheme(si.h1 / 255.f, si.h2 / 255.f);
}
static void siUseArt(uint8_t* t) {
  siHues(t, si.h1, si.h2);
  svTheme(si.h1 / 255.f, si.h2 / 255.f);
}
// Bir şarkının kapağını t'ye getirir: önbellekten; yoksa addan üretir (çalınınca gerçeği çıkarılır)
static bool siCoverOf(uint32_t key, uint8_t* t) {
  if (sdOk) {
    File f = SD.open(siPath(key));
    if (f) {
      SiHead h;
      bool ok = f.read((uint8_t*)&h, sizeof h) == sizeof h && !memcmp(h.magic, "DVS1", 4) && f.read(t, CV_LEN) == CV_LEN;
      f.close();
      if (ok) return true;
    }
  }
  uint8_t h1, h2;
  siNameHues(key, h1, h2);
  siMakeArt(t, key, h1 / 255.f, h2 / 255.f);
  return false;
}
static void siCoverTo(uint8_t* t) { siCoverOf(si.key, t); }

// Bir adım (arayüz, iki kare arasında, ~50 ms'de bir). true: görünen bir şey değişti
static bool siTick(const String& path) {
  uint8_t* work = siWork();
  if (si.idx < 0 || si.stage >= 4 || !sdOk) return false;
  if (si.stage == 0) {
    File f = SD.open(siPath(si.key));
    if (f) {
      SiHead h;
      bool ok = f.read((uint8_t*)&h, sizeof h) == sizeof h && !memcmp(h.magic, "DVS1", 4) && h.size == si.size && f.size() == sizeof h + CV_LEN;
      f.close();
      if (ok) {
        memcpy(si.wave, h.wave, WV_N);
        si.done = WV_N;
        si.h1 = h.h1, si.h2 = h.h2, si.art = h.art;
        si.gain = siSongGain(si.wave, WV_N);
        si.stage = 4;
        svTheme(si.h1 / 255.f, si.h2 / 255.f);
        si.coverGen++;
        return true;
      }
    }
    si.stage = 2;
    return false;
  }
  if (si.stage == 2) {  // dalga: her adımda birkaç yer
    File f = SD.open(path);
    if (!f) {
      si.stage = 5;
      return false;
    }
    uint32_t span = si.size > si.start ? si.size - si.start : 0;
    uint8_t* b = work;
    for (int k = 0; k < 3 && si.done < WV_N; k++, si.done++) {
      uint32_t at = si.start + (uint32_t)((uint64_t)span * si.done / WV_N);
      int n = f.seek(at) ? (int)f.read(b, 1536) : 0;
      si.wave[si.done] = siLevel(siGain(b, n));
    }
    f.close();
    if (si.done >= WV_N) {
      si.gain = siSongGain(si.wave, WV_N);
      si.stage = 1;
    }
    return true;
  }
  if (si.stage == 1) {  // kapak ve kayıt
    File f = SD.open(path);
    bool jpg = false;
    if (f) {
      if (siFindPic(f, si.picOff, si.picLen, jpg) && jpg) si.art = siJpgArt(f, si.picOff, si.picLen, work);
      f.close();
    }
    if (si.art) siUseArt(work);
    else siMakeArt(work, si.key, si.h1 / 255.f, si.h2 / 255.f);
    if (!SD.exists("/daxen/sys")) SD.mkdir("/daxen"), SD.mkdir("/daxen/sys");
    if (!SD.exists(SI_DIR)) SD.mkdir(SI_DIR);
    SiHead h;
    memset(&h, 0, sizeof h);
    memcpy(h.magic, "DVS1", 4);
    h.size = si.size;
    h.h1 = si.h1, h.h2 = si.h2, h.art = si.art;
    memcpy(h.wave, si.wave, WV_N);
    File o = SD.open(siPath(si.key), FILE_WRITE);
    bool ok = o && o.write((const uint8_t*)&h, sizeof h) == sizeof h && o.write(work, CV_LEN) == CV_LEN;
    if (o) o.close();
    if (!ok) SD.remove(siPath(si.key));
    si.stage = ok ? 4 : 5;  // 5: yazılamadı; kapak addan üretilir
    si.coverGen++;
    return true;
  }
  return false;
}

// ============================================================================
// Sözler (.lrc): dosyanın tamamı bellekte durmaz. Satırların zamanı ve dosyadaki yeri tutulur (en çok
// LRC_MAX satır, 6 bayt), metin gösterilecekken okunur.
// ============================================================================
static const int LRC_MAX = 160;
struct Lyrics {
  String path;
  uint16_t at[LRC_MAX];    // 0,1 sn
  uint32_t off[LRC_MAX];
  int n = 0;
  int32_t shift = 0;       // [offset:…] ms
};
static std::unique_ptr<Lyrics> lrc;  // yalnızca söz varken ayrılır (~1 KB)

// "[mm:ss.xx]" → ms; değilse −1. p ilerler.
static int32_t lrcStamp(const char*& p) {
  if (*p != '[' || !isdigit((uint8_t)p[1])) return -1;
  const char* q = p + 1;
  int32_t m = 0, s = 0, f = 0, fd = 100;
  while (isdigit((uint8_t)*q)) m = m * 10 + (*q++ - '0');
  if (*q != ':') return -1;
  q++;
  while (isdigit((uint8_t)*q)) s = s * 10 + (*q++ - '0');
  if (*q == '.' || *q == ':') {
    q++;
    while (isdigit((uint8_t)*q)) {
      f += (*q++ - '0') * fd;
      fd /= 10;
    }
  }
  if (*q != ']') return -1;
  p = q + 1;
  return m * 60000 + s * 1000 + f;
}
static int lrcLine(File& f, char* b, int cap) {  // satır sonuna kadar (en çok cap−1); −1: dosya bitti
  int n = 0, c = -1;
  while (f.available() && (c = f.read()) != '\n')
    if (c != '\r' && n < cap - 1) b[n++] = (char)c;
  b[n] = 0;
  return n || c == '\n' ? n : -1;
}
static bool lrcLoad(const String& song) {
  lrc.reset();
  if (!sdOk) return false;
  int dot = song.lastIndexOf('.');
  String p = song.substring(0, dot) + ".lrc", q = String(LRC_DIR "/") + baseName(song.substring(0, dot)) + ".lrc";
  if (!SD.exists(p)) p = q;
  if (!SD.exists(p)) return false;
  File f = SD.open(p);
  if (!f) return false;
  std::unique_ptr<Lyrics> L(new (std::nothrow) Lyrics);
  if (!L) {
    f.close();
    return false;
  }
  L->path = p;
  char b[256];
  for (;;) {
    uint32_t at = f.position();
    int n = lrcLine(f, b, sizeof b);
    if (n < 0) break;
    const char* s = b;
    if (!at && !strncmp(s, "\xEF\xBB\xBF", 3)) s += 3;
    if (!strncmp(s, "[offset:", 8)) {
      L->shift = atoi(s + 8);
      continue;
    }
    const char* t = s;
    int32_t ms[4];
    int k = 0;
    while (k < 4) {
      int32_t v = lrcStamp(t);
      if (v < 0) break;
      ms[k++] = v;
    }
    for (int i = 0; i < k && L->n < LRC_MAX; i++) {  // sıralı ekle (aynı satır birkaç kez söylenebilir)
      uint16_t a = (uint16_t)std::min<int32_t>(65535, ms[i] / 100);
      int j = L->n++;
      for (; j > 0 && L->at[j - 1] > a; j--) L->at[j] = L->at[j - 1], L->off[j] = L->off[j - 1];
      L->at[j] = a;
      L->off[j] = at + (uint32_t)(t - b);
    }
  }
  f.close();
  if (!L->n) return false;
  lrc = std::move(L);
  return true;
}
static int lrcAt(uint32_t ms) {  // o anda söylenen satır (−1: henüz başlamadı)
  if (!lrc) return -1;
  int32_t t = ((int32_t)ms + lrc->shift) / 100;
  int lo = 0, hi = lrc->n;
  while (lo < hi) {
    int m = (lo + hi) / 2;
    if ((int32_t)lrc->at[m] <= t) lo = m + 1;
    else hi = m;
  }
  return lo - 1;
}
static String lrcText(int i) {
  if (!lrc || i < 0 || i >= lrc->n) return "";
  File f = SD.open(lrc->path);
  if (!f) return "";
  char b[200] = {0};
  if (f.seek(lrc->off[i])) lrcLine(f, b, sizeof b);
  f.close();
  String s;
  for (const char* p = b; *p;) {  // sözcük damgaları (<mm:ss.xx>) atılır
    if (*p == '<' && isdigit((uint8_t)p[1])) {
      while (*p && *p != '>') p++;
      if (*p) p++;
    } else {
      s += *p++;
    }
  }
  s.trim();
  return s;
}
