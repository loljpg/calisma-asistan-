#pragma once
// DAXEN VANE tasarım sistemi: renkler, yazı tipleri, yazı ve temel şekiller.
// Gece mavisi zemin ve yüzeyler, gümüş yazı; tek vurgu rengi mavi. Müzik oturumunda Obsidian Silver: siyah,
// grafit, çelik mavisi.
#include <TFT_eSPI.h>
#include "logo.h"
#include "occ.h"  // doluluk haritası (kahramanın geçemeyeceği yerler)

// --- RGB565 dönüşümü ---
// Yuvarlayarak çevirir (kırpmak renkleri koyulaştırır). Griler nötr kalır: yeşil kanal
// kırmızı/mavinin iki katına oturtulur, yoksa koyu grilerde yeşil ya da mor ton çıkar.
static constexpr uint16_t rgbn(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((((r * 31 + 127) / 255) & 31) << 11) | ((((g * 63 + 127) / 255) & 63) << 5) | (((b * 31 + 127) / 255) & 31));
}
static constexpr int cR5(int v) { return (v * 31 + 127) / 255; }
static constexpr int cAbs(int v) { return v < 0 ? -v : v; }
static constexpr int cG6n(int v) {
  return cAbs(v * 63 - 255 * 2 * cR5(v)) <= cAbs(v * 63 - 255 * (2 * cR5(v) + 1)) ? 2 * cR5(v) : 2 * cR5(v) + 1;
}
static constexpr uint16_t grayn(uint8_t v) { return (uint16_t)((cR5(v) << 11) | (cG6n(v) << 5) | cR5(v)); }

#ifndef DX_MUSIC
// --- Renk paleti (Gölge: gece mavisi, docs/daxen/plan.md) ---
static const uint16_t C_BG = rgbn(0x04, 0x06, 0x0D);     // #04060D ana arka plan
static const uint16_t C_SURF = rgbn(0x0D, 0x14, 0x24);   // #0D1424 kart ve panel
static const uint16_t C_SURF2 = rgbn(0x09, 0x0E, 0x1A);  // #090E1A ikincil yüzey
static const uint16_t C_TEXT = rgbn(0xDF, 0xE7, 0xF6);   // #DFE7F6 ana metin
static const uint16_t C_TEXT2 = rgbn(0x8D, 0x9B, 0xB8);  // #8D9BB8 ikincil metin
static const uint16_t C_TEXT3 = rgbn(0x56, 0x65, 0x82);  // #566582 pasif metin
static const uint16_t C_LINE = rgbn(0x25, 0x36, 0x5A);   // #25365A kenarlık
static const uint16_t C_ACC0 = rgbn(0x4E, 0x92, 0xF0);   // #4E92F0 vurgu (zırhın ışığı)
static const uint16_t C_PRESS = rgbn(0x17, 0x23, 0x3C);  // basılı / seçili satır
#else
// --- Renk paleti (DAXEN VANE · Obsidian Silver) ---
static const uint16_t C_BG = grayn(0x05);                // #050505 ana arka plan
static const uint16_t C_SURF = grayn(0x15);              // #151515 kart ve panel
static const uint16_t C_SURF2 = grayn(0x10);             // #101010 ikincil yüzey
static const uint16_t C_TEXT = rgbn(0xC5, 0xC9, 0xCE);   // #C5C9CE ana metin (gümüş)
static const uint16_t C_TEXT2 = rgbn(0x85, 0x8B, 0x91);  // #858B91 ikincil metin
static const uint16_t C_TEXT3 = rgbn(0x55, 0x5B, 0x60);  // #555B60 pasif metin
static const uint16_t C_LINE = rgbn(0x30, 0x35, 0x3A);   // #30353A kenarlık
static const uint16_t C_ACC0 = rgbn(0x78, 0x92, 0xA5);   // #7892A5 vurgu (çelik mavisi)
static const uint16_t C_PRESS = grayn(0x22);             // basılı / seçili satır
#endif

static uint16_t C_ACC = C_ACC0;
static uint16_t C_ACCBG = 0;  // vurgulu yüzey (vurgu, grafitin üstünde %20)

static uint16_t mix565(uint16_t a, uint16_t b, float t) {  // t=0 a, t=1 b
  int ar = (a >> 11) & 31, ag = (a >> 5) & 63, ab = a & 31;
  int br = (b >> 11) & 31, bg = (b >> 5) & 63, bb = b & 31;
  return (uint16_t)(((int)(ar + (br - ar) * t + .5f) << 11) | ((int)(ag + (bg - ag) * t + .5f) << 5) | (int)(ab + (bb - ab) * t + .5f));
}

// Temalar (Görünüm → Tema): vurgu rengi. Zemin ve yazı renkleri hepsinde aynı (Obsidian Silver).
struct ThemeDef {
  const char* name;
  uint16_t acc;
};
static const ThemeDef THEMES[] = {
    {"Obsidyen", C_ACC0},                     {"Kor", rgbn(0xE0, 0x7A, 0x3C)},   {"Zümrüt", rgbn(0x4C, 0xB0, 0x86)},
    {"Ametist", rgbn(0x9C, 0x86, 0xD8)},      {"Buz", rgbn(0x7A, 0xC6, 0xE0)},   {"Altın", rgbn(0xD0, 0xAC, 0x58)},
    {"Gül", rgbn(0xD8, 0x7A, 0x98)},          {"Gümüş", rgbn(0xB4, 0xBA, 0xC0)},
};
static const int THEME_N = sizeof THEMES / sizeof THEMES[0];

static void themeApply(uint8_t t = 0) {
  C_ACC = THEMES[t < THEME_N ? t : 0].acc;
  C_ACCBG = mix565(C_SURF, C_ACC, 0.20f);
}

// Uygulama simgelerinin rengi (Görünüm → Renkli simgeler): her simgeye kısık bir ton
static uint16_t iconTint(uint8_t id);  // ui/icons.h

// Ders renkleri (telefondaki uygulamayla aynı tonlar, gümüşe doğru kısılmış)
static uint16_t dersCol(const String& d) {
  uint16_t c;
  if (d == "Türkçe") c = rgbn(217, 80, 142);
  else if (d == "Edebiyat") c = rgbn(180, 85, 201);
  else if (d == "Matematik") c = rgbn(47, 134, 209);
  else if (d == "Geometri") c = rgbn(75, 104, 214);
  else if (d == "Fizik") c = rgbn(115, 87, 214);
  else if (d == "Kimya") c = rgbn(30, 156, 116);
  else if (d == "Biyoloji") c = rgbn(90, 158, 54);
  else if (d == "Tarih") c = rgbn(217, 115, 43);
  else if (d == "Coğrafya") c = rgbn(201, 148, 21);
  else if (d == "Felsefe") c = rgbn(142, 98, 201);
  else if (d == "Din Kültürü") c = rgbn(168, 133, 54);
  else if (d == "İngilizce") c = rgbn(28, 147, 168);
  else return C_TEXT3;
  return mix565(c, C_TEXT2, 0.45f);
}

// --- Ekran ---
static TFT_eSPI tft;
// Titremesiz çizim için ara bellek (büyük rakamlar, kahraman): 4 bit, 16 renkli palet. 264×52 →
// 6,9 KB (16 bit olsaydı 27,5 KB, sürekli). Büyük rakamların 16 saydamlık düzeyi paletin 16 rengi
// olur, görüntü 16 bitlikle aynıdır; kahramanın sahnesi (os/hero/) de burada kurulur. Çizimden önce palet kurulur.
static TFT_eSprite spr(&tft);
static bool sprOk = false;
static const int SPR_W = 264, SPR_H = 52;
static uint16_t sprPal[16];
static uint8_t sprPalN = 0;
static void sprInit() {
  spr.setColorDepth(4);
  sprOk = spr.createSprite(SPR_W, SPR_H) != nullptr;
  if (sprOk) spr.createPalette(sprPal, 16);
}
static void sprPalBegin() { sprPalN = 0; }
// Rengin paletteki yeri (yoksa eklenir; palet doluysa 0 = ilk renk)
static uint8_t sprC(uint16_t c) {
  for (uint8_t i = 0; i < sprPalN; i++)
    if (sprPal[i] == c) return i;
  if (sprPalN >= 16) {  // palet dolu: en yakın renk
    int best = 0, bd = 1 << 30;
    for (int i = 0; i < 16; i++) {
      int dr = (sprPal[i] >> 11) - (c >> 11), dg = ((sprPal[i] >> 5) & 63) - ((c >> 5) & 63), db = (sprPal[i] & 31) - (c & 31);
      int d = dr * dr * 4 + dg * dg + db * db * 4;
      if (d < bd) bd = d, best = i;
    }
    return best;
  }
  sprPal[sprPalN] = c;
  spr.setPaletteColor(sprPalN, c);
  return sprPalN++;
}
#include "font.h"  // yazı tipleri ve logo SD'deki varlık paketinden

// --- Yazı (ui/font.h) ---
static void text(const String& s, int x, int y, Font f, uint16_t fg, uint16_t bg, uint8_t datum = TL_DATUM) {
  fontDraw(tft, f, s, x, y, fg, bg, datum);
}

static int textW(const String& s, Font f) { return fontWidth(f, s.c_str()); }


// Sığmazsa sonuna "…" koyarak kısaltır.
static String fit(const String& s, Font f, int maxW) {
  if (maxW <= 0) return "";
  if (textW(s, f) <= maxW) return s;
  String t = s;
  while (t.length() && textW(t + "…", f) > maxW) t = utf8Pop(t);
  t.trim();
  return t + "…";
}

// Sözcük kaydırma: en fazla maxLines satır; taşan son satır "…" ile biter.
static std::vector<String> wrapText(const String& s, Font f, int maxW, int maxLines = 99) {
  std::vector<String> out;
  String line, word;
  auto flushWord = [&]() {
    if (!word.length()) return;
    String cand = line.length() ? line + " " + word : word;
    if (textW(cand, f) <= maxW) {
      line = cand;
    } else {
      if (line.length()) out.push_back(line);
      line = word;
      while (textW(line, f) > maxW) {  // tek başına sığmayan uzun sözcük bölünür
        String head = line;
        while (head.length() && textW(head, f) > maxW) head = utf8Pop(head);
        if (!head.length()) break;
        out.push_back(head);
        line = line.substring(head.length());
      }
    }
    word = "";
  };
  for (size_t i = 0; i <= s.length(); i++) {
    char c = i < s.length() ? s[i] : '\n';
    if (c == ' ' || c == '\n' || c == '\t') {
      flushWord();
      if (c == '\n') {
        out.push_back(line);
        line = "";
      }
    } else if (c != '\r') {
      word += c;
    }
  }
  if (!out.empty() && !out.back().length() && s.length() && s[s.length() - 1] != '\n') out.pop_back();
  if ((int)out.size() > maxLines) {
    out.resize(maxLines);
    out.back() = fit(out.back() + " …………", f, maxW);
  }
  return out;
}

// --- Temel şekiller ---
static const int R_UI = 3;  // köşe yarıçapı: kontrollü, hafif yuvarlak

// Çizilen düğmelerin yerleri (basılınca kenarı vurgulanır: os/fx.h). Ekran baştan çizilince silinir.
struct BtnRect {
  int16_t x, y, w, h;
  uint16_t border, fill;
};
static const int BTN_MAX = 24;
static BtnRect btnRects[BTN_MAX];
static int btnN = 0;
static void btnClear() { btnN = 0; }
static void btnReg(int x, int y, int w, int h, uint16_t border, uint16_t fill) {
  for (int i = 0; i < btnN; i++)
    if (btnRects[i].x == x && btnRects[i].y == y && btnRects[i].w == w && btnRects[i].h == h) {
      btnRects[i].border = border, btnRects[i].fill = fill;
      return;
    }
  if (btnN == BTN_MAX) memmove(btnRects, btnRects + 1, sizeof(BtnRect) * --btnN);
  btnRects[btnN++] = {(int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h, border, fill};
}
// Silinen yerdeki düğmeler unutulur: ekranın bir parçası yenilenince eski düğmenin kenarı geri gelmesin
static void btnForget(int x, int y, int w, int h) {
  for (int i = 0; i < btnN;) {
    const BtnRect& b = btnRects[i];
    if (b.x >= x && b.y >= y && std::min(320, b.x + b.w) <= x + w && std::min(240, b.y + b.h) <= y + h) {
      btnN--;
      for (int j = i; j < btnN; j++) btnRects[j] = btnRects[j + 1];
    } else i++;
  }
}

static void fillBg(int x, int y, int w, int h) {
  tft.fillRect(x, y, w, h, C_BG);
  occClear(x, y, w, h);
  if (btnN) btnForget(x, y, w, h);
}

// İnce kenarlıklı grafit yüzey
static void panel(int x, int y, int w, int h, uint16_t fill = C_SURF, uint16_t border = C_LINE) {
  tft.fillRoundRect(x, y, w, h, R_UI, fill);
  if (border != fill) tft.drawRoundRect(x, y, w, h, R_UI, border);
  occMark(x, y, w, h);
}

static void hline(int x, int y, int w, uint16_t c = C_LINE) {
  tft.drawFastHLine(x, y, w, c);
  occHLine(x, y, w, c);
}

// İnce ilerleme çubuğu: iz çizgi renginde, dolan kısım col
static void progress(int x, int y, int w, int h, int pct, uint16_t col, uint16_t track = C_LINE) {
  pct = constrain(pct, 0, 100);
  int fw = w * pct / 100;
  tft.fillRect(x + fw, y, w - fw, h, track);
  if (fw) tft.fillRect(x, y, fw, h, col);
}

// Büyük ince rakamlar ara bellekte çizilir (saat değişirken titremesin).
static int bigW(const String& s) { return textW(s, F_XL); }
static void bigText(const String& s, int x, int y, int w, int h, uint16_t fg, uint16_t bg, uint8_t align) {
  if (!sprOk) {
    tft.fillRect(x, y, w, h, bg);
    text(s, align == TC_DATUM ? x + w / 2 : (align == TR_DATUM ? x + w : x), y, F_XL, fg, bg, align);
    return;
  }
  w = std::min(w, SPR_W);
  h = std::min(h, SPR_H);
  // palet: 0 arka plan, 15 yazı rengi, aradakiler harf kenarlarının karışımları (ui/font.h ile aynı)
  sprPalN = 16;
  for (int i = 0; i < 16; i++) {
    sprPal[i] = i == 15 ? fg : fontBlend(i * 17, fg, bg);
    spr.setPaletteColor(i, sprPal[i]);
  }
  spr.fillRect(0, 0, w, h, 0);
  fontDraw<TFT_eSprite, true>(spr, F_XL, s, align == TC_DATUM ? w / 2 : (align == TR_DATUM ? w : 0), 0, 15, 0, align);
  spr.pushSprite(x, y, 0, 0, w, h);
  int tw = bigW(s);
  occMark(align == TC_DATUM ? x + (w - tw) / 2 : align == TR_DATUM ? x + w - tw : x, y, tw, h);
}

#ifdef DX_DAXEN
// Her saniye değişen küçük yazı: ara bellekte kurulup tek seferde basılır (titremez)
static void lineText(const String& s, int x, int y, int w, int h, Font f, uint16_t fg, uint16_t bg) {
  if (!sprOk) {
    tft.fillRect(x, y, w, h, bg);
    if (s.length()) text(s, x, y + h / 2, f, fg, bg, ML_DATUM);
    return;
  }
  w = std::min(w, SPR_W);
  sprPalN = 16;
  for (int i = 0; i < 16; i++) {
    sprPal[i] = i == 15 ? fg : fontBlend(i * 17, fg, bg);
    spr.setPaletteColor(i, sprPal[i]);
  }
  spr.fillRect(0, 0, w, h, 0);
  if (s.length()) fontDraw<TFT_eSprite, true>(spr, f, s, 0, h / 2, 15, 0, ML_DATUM);
  spr.pushSprite(x, y, 0, 0, w, h);
}
#endif

// --- Logo (açılış ekranı, Sistem sayfası) ---
// 4 bitlik parlaklık; siyah ile kaynağın gümüşü arasında karıştırılır, renk tonu korunur.
// Görüntü SD'deki varlık paketinden satır satır okunur; paket yoksa yalnızca ad yazılır.
static void drawLogo(const char* name, int w, int h, int x, int y, uint16_t bg = C_BG, float level = 1.f) {
  PackLock l;  // paket bu arada değişmesin (ui/font.h)
  uint32_t off, len;
  int stride = (w + 1) / 2;
  if (w > LOGO_L_W || !packFind(name, off, len) || len < (uint32_t)(stride * h)) {
    text("DAXEN VANE", x + w / 2, y + h / 2, F_MD, C_TEXT, bg, MC_DATUM);
    return;
  }
  uint16_t lut[16];
  for (int i = 0; i < 16; i++) lut[i] = i ? grayn((uint8_t)(i * LOGO_PEAK / 15 * level)) : bg;
  uint8_t b[(LOGO_L_W + 1) / 2];
  uint16_t row[LOGO_L_W + 1];
  for (int j = 0; j < h; j++) {
    if (!packRead(off + j * stride, b, stride)) return;
    for (int i = 0; i < w; i++) row[i] = lut[i & 1 ? (b[i / 2] & 15) : (b[i / 2] >> 4)];
    tft.pushImage(x, y + j, w, 1, row);
  }
}
#define LOGO_L_PK "logo/l"
#define LOGO_S_PK "logo/s"
#define DRAW_LOGO(N, x, y, ...) drawLogo(N##_PK, N##_W, N##_H, x, y, ##__VA_ARGS__)
