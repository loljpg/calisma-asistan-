#pragma once
// Kimlik kartı (ana ekranda kahramana ya da şeridine uzun bas): portre, seviye, ruh hali, rüzgâr gülü (açılan
// kıyafetler), sayılar.
static void heroRose(int cx, int cy, int r, int lvl, uint8_t now) {  // sekiz uçlu rüzgâr gülü
  static const char* const N8[8] = {"K", "KD", "D", "GD", "G", "GB", "B", "KB"};
  tft.drawCircle(cx, cy, r - 6, C_LINE);
  for (int i = 0; i < HWIND_N; i++) {
    const HeroWind& w = HWINDS[i];
    bool on = lvl >= w.lvl;
    float a = w.dir8 * 0.7854f - 1.5708f;
    int L = (w.dir8 & 1) ? r - 9 : r - 1;
    int tx = cx + lroundf(cosf(a) * L), ty = cy + lroundf(sinf(a) * L);
    int bx = lroundf(cosf(a + 1.5708f) * 4), by = lroundf(sinf(a + 1.5708f) * 4);
    int mx = cx + lroundf(cosf(a) * 7), my = cy + lroundf(sinf(a) * 7);
    tft.fillTriangle(cx, cy, mx + bx, my + by, tx, ty, on ? w.hatA : mix565(C_SURF, C_TEXT3, 0.45f));
    tft.fillTriangle(cx, cy, mx - bx, my - by, tx, ty, on ? w.hatB : mix565(C_SURF, C_TEXT3, 0.25f));
    if (!(w.dir8 & 1)) text(N8[w.dir8], cx + lroundf(cosf(a) * (r + 7)), cy + lroundf(sinf(a) * (r + 7)), F_XS, i == now ? C_ACC : C_TEXT3, C_SURF, MC_DATUM);
  }
}
static void heroCardDraw() {
  btnClear();
  HeroLife c;
  {
    Lock l;
    heroLifeLoad();
    c = hl;
  }
  heroLvlRefresh();
  fillBg(0, 0, SCR_W, SCR_H);
  int lvl = heroLevel(c.xp);
  uint32_t a = heroNeed(lvl), b = heroNeed(lvl + 1);
  panel(8, 6, 304, 200, C_SURF, C_LINE);
  tft.fillRect(8, 6, 304, 3, C_ACC);
  text("Kimlik kartı", 20, c.name.length() ? 21 : 33, F_XS, C_TEXT3, C_SURF, ML_DATUM);
  if (c.name.length()) text(fit(c.name, F_MD, 150), 20, 42, F_MD, C_TEXT, C_SURF, ML_DATUM);
  // portre: kahraman 3 kat büyük
  uint8_t win = std::min<int>(H.wind, HWIND_N - 1);
  HeroLook k;
  k.w = &HWINDS[win], k.santa = hSanta(), k.face = hDay == HD_NIGHT ? HF_SLEEP : HF_OPEN, k.ex = k.ey = 0;
  panel(20, 56, 74, 84, C_BG, C_LINE);
  {
    const uint16_t A = k.santa ? H_RED : k.w->hatA, B = k.santa ? H_RED : k.w->hatB;
    static const int8_t X[6] = {-2, -4, -7, -9, -11, -12}, Y[6] = {-21, -21, -19, -16, -13, -9}, R[6] = {3, 3, 2, 2, 2, 1};
    for (int i = 0; i < 6; i++) tft.fillCircle(60 + X[i] * 3, 134 + Y[i] * 3, R[i] * 3, i & 1 ? B : A);
    tft.fillCircle(60 - 36, 134 - 24, 5, H_WHITE);
  }
  heroBody(60, 134, 1, HP_STAND, 0, k, 3);
  auto row = [](int y, const char* n, const String& v) {
    text(n, 104, y, F_XS, C_TEXT3, C_SURF, ML_DATUM);
    text(v, 104, y + 14, F_SM, C_TEXT, C_SURF, ML_DATUM);
  };
  row(62, "Seviye", String(lvl));
  row(92, "Ruh hali", heroMood());
  String age = "–";
  if (c.born && timeOk()) age = String(std::max<long>(1, ((long)time(nullptr) - (long)c.born) / 86400 + 1)) + " gün";
  row(122, "Birlikte", age);
  heroRose(242, 74, 46, lvl, win);
  text(String("Kıyafet ") + String(heroWindFor(lvl)) + " / " + String(HWIND_N), 242, 138, F_XS, C_TEXT2, C_SURF, MC_DATUM);
  // sıradaki kıyafet ve hareket
  String nx = "Bütün kıyafet ve hareketler açıldı";
  for (int i = HWIND_N - 1; i >= 0; i--)
    if (HWINDS[i].lvl > lvl) nx = String(HWINDS[i].lvl) + ". seviye: " + HWINDS[i].move;
  text(fit(nx, F_XS, 280), 20, 156, F_XS, C_TEXT2, C_SURF, ML_DATUM);
  int w = 280, f = b > a ? (int)((uint64_t)(c.xp - a) * w / (b - a)) : w;
  tft.fillRect(20, 167, w, 7, C_BG);
  tft.fillRect(20, 167, f, 7, C_ACC);
  text(String(c.pets) + " dokunuş · en uzun paslaşma " + String(c.rally), 20, 188, F_XS, C_TEXT3, C_SURF, ML_DATUM);
  text(String(c.xp - a) + " / " + String(b - a) + " XP", 300, 188, F_XS, C_TEXT3, C_SURF, MR_DATUM);
  button(8, 212, 120, 24, c.name.length() ? "Adını değiştir" : "Ad ver", B_NORMAL);
  button(192, 212, 120, 24, "Kapat", B_PRIMARY);
}
static void heroCardTap(int x, int y) {
  if (y >= 208 && x < 132) {
    String cur;
    {
      Lock l;
      cur = hl.name;
    }
    ov = Overlay();
    textInput("Kahramanın adı", cur, [](const String& v) {
      String n = v;
      n.trim();  // boş bırakılırsa ad kalkar
      Lock l;
      hl.name = n.substring(0, 20);
      heroLifeSave();
    }, false, 20);
    return;
  }
  ov = Overlay();
  shellRedraw(true);
}
static void heroCardOpen() {
  ov = Overlay();
  ov.kind = OV_PANEL;
  ov.pdraw = heroCardDraw;
  ov.ptap = heroCardTap;
  heroCardDraw();
}
