#pragma once
// GIF oynatıcı (ana ekran kutucuğu ve bekleme ekranı: SD'den kendi resmin). Kare kare SD'den okur,
// ekrana doğrudan yazar (ara bellek yok). LZW tabloları yalnızca oynatırken tutulur (~17 KB) ve
// boş bellek yetmiyorsa hiç ayrılmaz. Destek: genel ve yerel palet, saydamlık, satır atlamalı (interlace),
// "arka plana boya" bırakma (2); "öncekine dön" (3) 1 gibi davranır. Ekrandan büyük resim ortadan kırpılır.

struct GifPlayer {
  File f;
  int W = 0, H = 0;                // mantıksal ekran
  int bx = 0, by = 0, bw = 0, bh = 0;  // ekrandaki kutu (kırpma)
  int ox = 0, oy = 0;              // resmin sol üstü (ekranda)
  uint32_t first = 0;              // ilk bloğun konumu (döngü)
  uint16_t* gpal = nullptr;        // genel palet (256)
  uint16_t* lpal = nullptr;        // yerel palet (256)
  uint16_t* prefix = nullptr;      // LZW (4096)
  uint8_t* suffix = nullptr;       // LZW (4096)
  uint8_t* stack = nullptr;        // LZW (4097)
  uint16_t* line = nullptr;        // bir satır (en çok W)
  uint8_t rb[256];                 // okuma ara belleği
  int rn = 0, ri = 0;
  int transp = -1, disposal = 0, delay = 100;
  int px = 0, py = 0, pw = 0, ph = 0, pdisp = 0;  // önceki kare (bırakma 2 için)
  bool open = false;
  uint16_t bg = 0;
  int frames = 0;
};
static const uint32_t GIF_HEAP = 17 * 1024 + 3072;  // tablolar + satır

static int gifByte(GifPlayer& g) {
  if (g.ri >= g.rn) {
    g.rn = g.f.read(g.rb, sizeof g.rb);
    g.ri = 0;
    if (g.rn <= 0) {
      g.rn = 0;
      return -1;
    }
  }
  return g.rb[g.ri++];
}
static int gifU16(GifPlayer& g) {
  int a = gifByte(g), b = gifByte(g);
  return a < 0 || b < 0 ? -1 : a | (b << 8);
}
static void gifSeek(GifPlayer& g, uint32_t pos) {
  g.f.seek(pos);
  g.rn = g.ri = 0;
}
static uint32_t gifPos(GifPlayer& g) { return g.f.position() - (g.rn - g.ri); }
static bool gifPalette(GifPlayer& g, uint16_t* pal, int n) {
  for (int i = 0; i < n; i++) {
    int r = gifByte(g), gg = gifByte(g), b = gifByte(g);
    if (b < 0) return false;
    pal[i] = rgbn(r, gg, b);
  }
  for (int i = n; i < 256; i++) pal[i] = 0;
  return true;
}
static void gifSkipBlocks(GifPlayer& g) {
  for (int n; (n = gifByte(g)) > 0;)
    for (int i = 0; i < n; i++) gifByte(g);
}

static void gifClose(GifPlayer& g) {
  if (g.f) g.f.close();
  free(g.gpal), free(g.lpal), free(g.prefix), free(g.suffix), free(g.stack), free(g.line);
  g.gpal = g.lpal = g.prefix = g.line = nullptr;
  g.suffix = g.stack = nullptr;
  g.open = false;
}

// Açar ve başlığı okur. Kutu (bx, by, bw, bh): resim ortalanır, taşan kısım kırpılır. Hata: boş değilse neden
static String gifOpen(GifPlayer& g, const String& path, int bx, int by, int bw, int bh) {
  gifClose(g);
  g = GifPlayer();
  if (sysHeapFree() < GIF_HEAP + 18 * 1024 + 6 * 1024 || sysHeapMaxAlloc() < 9000) return "Bellek yetmiyor (GIF)";
  g.f = SD.open(path);
  if (!g.f) return "Dosya açılamadı";
  char sig[6];
  for (int i = 0; i < 6; i++) sig[i] = gifByte(g);
  if (memcmp(sig, "GIF8", 4)) {
    gifClose(g);
    return "GIF değil";
  }
  g.W = gifU16(g), g.H = gifU16(g);
  int pk = gifByte(g);
  int bgi = gifByte(g);
  gifByte(g);  // en-boy oranı
  if (g.W <= 0 || g.H <= 0 || g.W > 2048 || pk < 0) {
    gifClose(g);
    return "GIF okunamadı";
  }
  g.gpal = (uint16_t*)malloc(512);
  g.lpal = (uint16_t*)malloc(512);
  g.prefix = (uint16_t*)malloc(4096 * 2);
  g.suffix = (uint8_t*)malloc(4096);
  g.stack = (uint8_t*)malloc(4097);
  g.line = (uint16_t*)malloc(std::min(g.W, 2048) * 3);  // renkler (2 bayt) + palet sıraları (1 bayt)
  if (!g.gpal || !g.lpal || !g.prefix || !g.suffix || !g.stack || !g.line) {
    gifClose(g);
    return "Bellek yetmiyor (GIF)";
  }
  if (pk & 0x80) {
    if (!gifPalette(g, g.gpal, 2 << (pk & 7))) {
      gifClose(g);
      return "GIF okunamadı";
    }
  } else {
    for (int i = 0; i < 256; i++) g.gpal[i] = rgbn(i, i, i);
  }
  g.bg = C_BG;
  (void)bgi;
  g.bx = bx, g.by = by, g.bw = bw, g.bh = bh;
  g.ox = bx + (bw - g.W) / 2;
  g.oy = by + (bh - g.H) / 2;
  g.first = gifPos(g);
  g.open = true;
  return "";
}

// Satırın görünen ve saydam olmayan parçalarını ekrana yazar
static void gifPutRow(GifPlayer& g, const uint8_t* idx, int n, int sx, int sy, const uint16_t* pal) {
  if (sy < g.by || sy >= g.by + g.bh) return;
  int run = 0, rs = 0;
  for (int i = 0; i <= n; i++) {
    int x = sx + i;
    bool vis = i < n && idx[i] != g.transp && x >= g.bx && x < g.bx + g.bw;
    if (vis) {
      if (!run) rs = i;
      g.line[run++] = pal[idx[i]];
    } else if (run) {
      tft.pushImage(sx + rs, sy, run, 1, g.line);
      run = 0;
    }
  }
}

// Sonraki kareyi çizer; bekleme süresini (ms) döndürür, hata ya da bozuk dosyada -1. Sona gelince başa sarar.
static int gifFrame(GifPlayer& g) {
  if (!g.open) return -1;
  for (int guard = 0; guard < 64; guard++) {
    int b = gifByte(g);
    if (b == 0x3B || b < 0) {  // son: başa sar
      if (!g.frames) return -1;
      gifSeek(g, g.first);
      continue;
    }
    if (b == 0x21) {
      int label = gifByte(g);
      if (label == 0xF9) {
        int n = gifByte(g);
        int p = gifByte(g);
        int d = gifU16(g);
        int t = gifByte(g);
        for (int i = 4; i < n; i++) gifByte(g);
        gifSkipBlocks(g);
        g.disposal = (p >> 2) & 7;
        g.transp = p & 1 ? t : -1;
        g.delay = d > 1 ? d * 10 : 100;
      } else {
        gifSkipBlocks(g);
      }
      continue;
    }
    if (b != 0x2C) return -1;
    int fx = gifU16(g), fy = gifU16(g), fw = gifU16(g), fh = gifU16(g), pk = gifByte(g);
    if (fh < 0 || pk < 0 || fw <= 0 || fh <= 0 || fx + fw > g.W + 2048) return -1;
    const uint16_t* pal = g.gpal;
    if (pk & 0x80) {
      if (!gifPalette(g, g.lpal, 2 << (pk & 7))) return -1;
      pal = g.lpal;
    }
    bool inter = pk & 0x40;
    // önceki karenin bırakması
    if (g.pdisp == 2 && g.pw) {
      int x0 = std::max(g.bx, g.ox + g.px), y0 = std::max(g.by, g.oy + g.py);
      int x1 = std::min(g.bx + g.bw, g.ox + g.px + g.pw), y1 = std::min(g.by + g.bh, g.oy + g.py + g.ph);
      if (x1 > x0 && y1 > y0) tft.fillRect(x0, y0, x1 - x0, y1 - y0, g.bg);
    }
    g.px = fx, g.py = fy, g.pw = fw, g.ph = fh, g.pdisp = g.disposal;
    // LZW
    int minCode = gifByte(g);
    if (minCode < 2 || minCode > 8) return -1;
    int clear = 1 << minCode, eoi = clear + 1, size = minCode + 1, next = eoi + 1, old = -1, firstCh = 0;
    for (int i = 0; i < clear; i++) g.prefix[i] = 0, g.suffix[i] = i;
    uint32_t bits = 0;
    int nbits = 0, blk = 0;
    int x = 0, row = 0, pass = 0, rowStep = inter ? 8 : 1;
    int lw = std::min(g.W, 2048), wr = std::min(fw, lw);
    uint8_t* idx = (uint8_t*)(g.line + lw);  // satırın palet sıraları (renkler line'ın başında)
    bool done = false;
    auto emit = [&](uint8_t v) {
      if (row >= fh) return;
      if (x < wr) idx[x] = v;
      if (++x == fw) {
        gifPutRow(g, idx, wr, g.ox + fx, g.oy + fy + row, pal);
        x = 0;
        row += rowStep;
        while (inter && row >= fh && pass < 3) {
          pass++;
          row = pass == 1 ? 4 : pass == 2 ? 2 : 1;
          rowStep = pass == 1 ? 8 : pass == 2 ? 4 : 2;
        }
      }
    };
    while (!done) {
      while (nbits < size) {
        if (!blk) {
          blk = gifByte(g);
          if (blk <= 0) {
            done = true;
            break;
          }
        }
        int c = gifByte(g);
        if (c < 0) return -1;
        blk--;
        bits |= (uint32_t)c << nbits;
        nbits += 8;
      }
      if (done) break;
      int code = bits & ((1 << size) - 1);
      bits >>= size;
      nbits -= size;
      if (code == clear) {
        size = minCode + 1, next = eoi + 1, old = -1;
        continue;
      }
      if (code == eoi) break;
      if (old < 0) {
        if (code >= clear) return -1;
        emit(code);
        old = firstCh = code;
        continue;
      }
      int in = code, sp = 0;
      if (code >= next) {
        if (code > next) return -1;
        g.stack[sp++] = firstCh;
        code = old;
      }
      while (code >= clear && sp < 4096) {
        g.stack[sp++] = g.suffix[code];
        code = g.prefix[code];
      }
      firstCh = code;
      g.stack[sp++] = code;
      while (sp) emit(g.stack[--sp]);
      if (next < 4096) {
        g.prefix[next] = old;
        g.suffix[next] = firstCh;
        if (++next == (1 << size) && size < 12) size++;
      }
      old = in;
    }
    if (blk > 0)
      while (blk--) gifByte(g);
    if (!done) gifSkipBlocks(g);  // kalan alt bloklar ve sonlandırıcı
    g.frames++;
    int d = g.delay;
    g.delay = 100, g.transp = -1, g.disposal = 0;
    return std::max(20, d);
  }
  return -1;
}
