#pragma once
// Pomodoro ödülleri: biten her pomodoro için yerde küçük bir nesne. Ertesi gün sıfırlanır (NVS "kedi"/"pomo").
// Kahraman nesneyi kendi koyar (os/hero/sense.h, A_GIFT).

static const int GIFT_MAX = 12, GIFT_X0 = 66, GIFT_GAP = 14;
static uint8_t hPomoN = 0, hPomoShown = 0;  // bugün biten; yere konmuş olan
static uint16_t hPomoDay = 0;               // yılın günü + 1 (0: bilinmiyor)
static uint8_t hStripPoke = 0;              // şeridi bir kez boya (kar yağmıyorsa kendiliğinden boyanmaz)
static int giftX(int i) { return GIFT_X0 + i * GIFT_GAP; }

static const char* const GIFT_PAT[8][8] = {
    {"...GG....", "..GGGG...", ".RRGRRR..", "RRWRRRRR.", "RRRRRRRR.", "RRRRRRRR.", ".RRRRRR..", "..RRRR..."},  // domates
    {".........", "..AAAAAA.", "..WWWWWW.", ".RRRRRR..", ".WWWWWW..", "HHHHHHHH.", "WWWWWWWW.", "HHHHHHHH."},  // kitaplar
    {"..B......", "...B.....", ".WWWWW...", "..RRR....", "..RRR....", ".RRRRR...", ".RRRRR...", "WWWWWWW.."},  // çay
    {"..G...G..", "...G.G...", ".GG.GG.G.", "...GGG...", "..HHHHH..", "..HHHHH..", "...HHH...", "...HHH..."},  // saksı
    {"...Y.....", "..YWY....", "...Y.....", "..WWW....", "..WWW....", "..WWW....", ".gWWWg...", "ggggggg.."},  // mum
    {"....W....", "....WW...", "....WWW..", "....W....", "WWWWWWWWW", ".WgWWWgW.", "..WWWWW..", ".BBBBBBB."},  // kâğıt gemi
    {"..HHHH...", ".gWWWWg..", ".g.Y..g..", ".gYYY.g..", ".g.Y.Yg..", ".g..Y.g..", ".gY...g..", ".gggggg.."},  // yıldız kavanozu
    {".YYYYYY..", "YYWYYYYY.", "Y.YYYY.Y.", ".YYYYYY..", "...YY....", "...YY....", "..HHHH...", ".HHHHHH.."},  // kupa
};
static void drawGift(int x, int y, int i) {  // x: orta, y: altı
  const uint16_t cols[] = {H_RED, H_GREEN, H_WHITE, H_WARM, H_ICE, H_HAIR, H_GREY, C_ACC};
  hPat(x - 4, y - 8, GIFT_PAT[i & 7], 8, "RGWYBHgA", cols);
}
static void drawGifts() {
  if (!hcHit(GIFT_X0 - 4, ST_FLOOR - 8, GIFT_MAX * GIFT_GAP, 8)) return;
  for (int i = 0; i < hPomoShown && i < GIFT_MAX; i++) drawGift(giftX(i), ST_FLOOR, i);
}
