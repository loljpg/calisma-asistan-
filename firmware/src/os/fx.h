#pragma once
// Geçişler ve dokunma geri bildirimi (Görünüm → Geçişler, Dokununca ışık).
//
// Kayarak geçiş: ekran yongasının donanım kaydırması (ILI9341/ST7789 "dikey kaydırma"; yatay
// kullanımda ekran yana kayar). Ara bellek gerekmez: eski ekran kaydıkça açılan sütunlara yeni
// ekran şerit şerit çizilir. Kaydırma ofseti S iken ekranın x sütununda belleğin (x+S) mod 320
// sütunu görünür; yeni ekranın c sütunu belleğin c sütununa yazılır, S > c olduğunda görünür.
// Sonunda S = 0: bellek baştan sona yeni ekran. Çizim işlevleri değişmez, yalnızca kırpılır.
//
// Dokunma: basılan düğmenin kenarı vurgu rengine döner, LED vurgu renginde kısa yanar.

static int fxX0 = 0, fxX1 = SCR_W;  // şimdi çizilen şerit (çiziciler dışındakini atlayabilir)
static bool fxVisible(int x, int w) { return x + w > fxX0 && x < fxX1; }
static int fxScrollNow = 0;

static void fxScroll(int s) {
  s = ((s % SCR_W) + SCR_W) % SCR_W;
  if (s == fxScrollNow) return;
  fxScrollNow = s;
#ifndef HOST
  static bool defined = false;
  if (!defined) {  // kaydırma alanı: bütün ekran (üst ve alt sabit bölge yok)
    defined = true;
    tft.writecommand(0x33);
    const uint8_t d[6] = {0, 0, (uint8_t)(SCR_W >> 8), (uint8_t)(SCR_W & 0xFF), 0, 0};
    for (uint8_t b : d) tft.writedata(b);
  }
  tft.writecommand(0x37);
  tft.writedata(s >> 8);
  tft.writedata(s & 0xFF);
#endif
}

// Şeridi [a, b) kırparak çizer
static void fxPaint(void (*paint)(), int a, int b) {
  a = std::max(0, a), b = std::min<int>(SCR_W, b);
  if (b <= a) return;
  fxX0 = a, fxX1 = b;
  tft.setViewport(a, 0, b - a, SCR_H, false);
  paint();
  tft.resetViewport();
  fxX0 = 0, fxX1 = SCR_W;
}

// Yeni ekranın sütunlarından drawn kadarı çizili (dir > 0 soldan, dir < 0 sağdan); kaydırmayı ayarlar
static void fxShow(int dir, int drawn) { fxScroll(dir > 0 ? drawn : SCR_W - drawn); }

// Yeni ekran kayarak gelir: dir > 0 sağdan (ileri), dir < 0 soldan (geri). from: zaten çizili sütun
static void fxSlide(int dir, void (*paint)(), int from = 0) {
  if (!cfg.fx) {
    paint();
    fxScroll(0);
    return;
  }
  const int STEP = 32;
  for (int d = from; d < SCR_W; d += STEP) {
    int e = std::min<int>(SCR_W, d + STEP);
    if (dir > 0) fxPaint(paint, d, e);
    else fxPaint(paint, SCR_W - e, SCR_W - d);
    fxShow(dir, e);
#ifndef HOST
    delay(4);
#endif
  }
  fxScroll(0);
}

// Uygulama açılırken: dokunulan yerden büyüyen çerçeve (kısa)
static void fxZoom(int x, int y, int w, int h) {
  if (!cfg.fx) return;
  for (int i = 1; i <= 4; i++) {
    int nx = x - x * i / 4, ny = y - y * i / 4;
    int nw = w + (SCR_W - w) * i / 4, nh = h + (SCR_H - h) * i / 4;
    tft.drawRect(nx, ny, nw, nh, C_ACC);
#ifndef HOST
    delay(12);
#endif
    if (i < 4) tft.drawRect(nx, ny, nw, nh, C_BG);
  }
}

// ---------------------------------------------------------------------------
// Dokunma geri bildirimi
// ---------------------------------------------------------------------------
static void fxLedTap() {
  if (!cfg.touchLed || sysLedBusy()) return;
  uint16_t c = C_ACC;  // vurgu rengi, kısık
  uint8_t r = ((c >> 11) & 31) * 255 / 31, g = ((c >> 5) & 63) * 255 / 63, b = (c & 31) * 255 / 31;
  sysLedPulse(r / 5, g / 5, b / 5, 70);
}

// Basılı düğme: button()/iconButton() çizdiklerini kaydeder (ui/widgets.h btnReg); dokunulan düğmenin
// kenarı bırakılana dek vurgu renginde
static int fxPressed = -1;
static void fxPressDown(int x, int y) {
  fxPressed = btnFind(x, y);
  if (fxPressed < 0) return;
  const BtnRect& b = btnRects[fxPressed];
  tft.drawRoundRect(b.x, b.y, b.w, b.h, R_UI, C_ACC);
  if (b.w > 8 && b.h > 8) tft.drawRoundRect(b.x + 1, b.y + 1, b.w - 2, b.h - 2, R_UI, C_ACC);
}
static void fxPressUp() {
  if (fxPressed < 0) return;
  int i = fxPressed;
  fxPressed = -1;
  if (i >= btnN) return;  // ekran baştan çizildi: kayıt silinmiş
  const BtnRect& b = btnRects[i];
  tft.drawRoundRect(b.x, b.y, b.w, b.h, R_UI, b.border);
  if (b.w > 8 && b.h > 8) tft.drawRoundRect(b.x + 1, b.y + 1, b.w - 2, b.h - 2, R_UI, b.fill);
}
