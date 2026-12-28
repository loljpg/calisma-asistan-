#pragma once
// Satranç: arayüz (büyük tahta, sürükle-bırak, ipucu, analiz). Motor ve kurallar: chess_engine.h
#include "../../os/shell.h"
#include "chess_pieces.h"
// Taş resmi: varlık paketindeki "satranc/tas" (12 kayıt × 873 bayt; 32 bayt palet + 29×29 bayt)
static const int CHP_REC = 32 + 29 * 29;
static uint32_t chPackOff = 0;  // paket hep ASSET_VER sürümü olduğundan yeri değişmez
static bool chPieceLoad(int idx, uint8_t* buf) {
  if (!packOk) return false;
  uint32_t len = 0;
  if (!chPackOff && !(packFind("satranc/tas", chPackOff, len) && len >= 12u * CHP_REC)) {
    chPackOff = 0;
    return false;
  }
  return packRead(chPackOff + idx * CHP_REC, buf, CHP_REC);  // palet küçük uçlu (ESP32 de öyle)
}
#include "chess_engine.h"

// ---------------------------------------------------------------------------
// Oyun durumu
// ---------------------------------------------------------------------------
struct ChLevel {
  const char* name;
  int depth;
  uint32_t ms;
  int noise;
  bool ponder;
};
static const ChLevel CH_LEVELS[4] = {
    {"Kolay", 2, 400, 180, false},
    {"Orta", 3, 1000, 40, false},
    {"Zor", 7, 3000, 0, false},
    {"İmkansız", CH_MAXPLY - 2, 20000, 0, true},
};
static ChPos chStart;                // oyunun başladığı konum (eski kayıtlarda başlangıç olmayabilir)
static ChPos chP;                    // şimdiki konum
static std::vector<uint16_t> chMvs;  // oynanan hamleler
static std::vector<uint64_t> chKeyHist;  // her hamleden önceki konumun karması (tekrar için)
// Konumlar saklanmaz (uzun oyunda büyük, bitişik bellek isterdi): gerekince baştan oynanır
static int chSel = -1, chLastFrom = -1, chLastTo = -1;
static uint8_t chLevel = 1;  // 0 kolay … 3 imkansız
static int8_t chHuman = 1;   // oyuncunun rengi
static bool chLoaded = false, chThinkReq = false;
static std::vector<ChMove> chMoves;  // sıradaki tarafın yasal hamleleri
static String chMsg;                 // durum ("Şah!", oyun sonu)
static bool chOver = false;
static int chEvalW = 0;          // son değerlendirme (beyaz açısından)
static bool chEvalOk = false;
static uint16_t chHint = 0;      // ipucu oku (0 yok)
static uint16_t chPredict = 0;   // İmkansız: senin için beklediği hamle
static int8_t chDragFrom = -1;

static const int CH_SQ = CHP_SQ, CH_X = 2, CH_Y = 4;          // tahta 232 px
static const int CH_BAR_X = CH_X + 8 * CH_SQ + 3, CH_BAR_W = 5;  // değerlendirme çubuğu
static const int CH_PX = 246, CH_PW = SCR_W - CH_PX - 2;        // sağ panel
static const int CH_BTN_Y = 122, CH_BTN_H = 24, CH_BTN_GAP = 28;

static void chUpdateStatus();
static void chAiCancel();
static void chDrawPanel();

// Kayıt: başlangıç konumu + hamleler (açılınca yeniden oynanır, geri alma ve analiz kaybolmaz)
static const uint16_t CH_SAVE_MAX = 400;
static void chSave() {
  uint16_t n = (uint16_t)std::min<size_t>(chMvs.size(), CH_SAVE_MAX);
  std::vector<uint8_t> b(8 + 68 + n * 2);
  b[0] = 0xC6;
  b[1] = chLevel;
  b[2] = chHuman == 1;
  b[3] = (uint8_t)(n & 0xFF);
  b[4] = (uint8_t)(n >> 8);
  memcpy(&b[8], chStart.b, 64);
  b[72] = chStart.side == 1;
  b[73] = chStart.castle;
  b[74] = (uint8_t)chStart.ep;
  b[75] = chStart.half;
  for (int i = 0; i < n; i++) {
    b[76 + i * 2] = (uint8_t)(chMvs[i] & 0xFF);
    b[77 + i * 2] = (uint8_t)(chMvs[i] >> 8);
  }
  Lock l;
  prefs.begin("chess", false);
  prefs.putBytes("g", b.data(), b.size());
  prefs.end();
}

static void chResetView() {
  chSel = chLastFrom = chLastTo = -1;
  chHint = chPredict = 0;
  chDragFrom = -1;
}
static void chNewGame() {
  chAiCancel();
  chInit(chStart);
  chP = chStart;
  chKeyHist.clear();
  chMvs.clear();
  chResetView();
  chEvalOk = false;
  chMsg = "";
  chSave();
  chThinkReq = true;
}

// Hamleyi oyuna işler (arayüz çizimi ayrı)
static int8_t chCap = 0;  // son hamlenin aldığı taş (kahraman tepki verir)
static bool chPlay(uint16_t m) {
  std::vector<ChMove> lg;
  chLegal(chP, lg);
  for (auto& x : lg)
    if (chM16(x) == m) {
      chKeyHist.push_back(chP.key);
      chMvs.push_back(m);
      chCap = chP.b[CM_T(m)];
      ChPos n;
      chMake16(chP, m, n);
      chP = n;
      chLastFrom = CM_F(m);
      chLastTo = CM_T(m);
      return true;
    }
  return false;
}

static void chLoad() {
  chLoaded = true;
  std::vector<uint8_t> b(8 + 68 + CH_SAVE_MAX * 2);
  size_t n;
  {
    Lock l;
    prefs.begin("chess", true);
    n = prefs.getBytes("g", b.data(), b.size());
    prefs.end();
  }
  if (n >= 76 && b[0] == 0xC6) {
    chLevel = b[1] % 4;
    chHuman = b[2] ? 1 : -1;
    int mv = b[3] | b[4] << 8;
    memset(&chStart, 0, sizeof chStart);
    memcpy(chStart.b, &b[8], 64);
    chStart.side = b[72] ? 1 : -1;
    chStart.castle = b[73];
    chStart.ep = (int8_t)b[74];
    chStart.half = b[75];
    chFix(chStart);
    chP = chStart;
    chKeyHist.clear();
    chMvs.clear();
    if ((size_t)(76 + mv * 2) <= n && chKsq(chStart, 1) >= 0 && chKsq(chStart, -1) >= 0) {
      bool ok = true;
      for (int i = 0; i < mv && ok; i++) ok = chPlay((uint16_t)(b[76 + i * 2] | b[77 + i * 2] << 8));
      chResetView();
      if (!chMvs.empty()) {
        chLastFrom = CM_F(chMvs.back());
        chLastTo = CM_T(chMvs.back());
      }
      chThinkReq = true;
      return;
    }
  } else {  // önceki sürümün kaydı: yalnız konum
    uint8_t pack[70];
    size_t m;
    {
      Lock l;
      prefs.begin("chess", true);
      m = prefs.getBytes("p", pack, sizeof pack);
      prefs.end();
    }
    if (m == sizeof pack && pack[69] == 0xC5) {
      memset(&chStart, 0, sizeof chStart);
      memcpy(chStart.b, pack, 64);
      chStart.side = pack[64] ? 1 : -1;
      chStart.castle = pack[65];
      chStart.ep = (int8_t)pack[66];
      chLevel = pack[67] % 3;
      chHuman = pack[68] ? 1 : -1;
      chFix(chStart);
      if (chKsq(chStart, 1) >= 0 && chKsq(chStart, -1) >= 0) {
        chP = chStart;
        chKeyHist.clear();
        chMvs.clear();
        chResetView();
        chSave();
        Lock l;
        prefs.begin("chess", false);
        prefs.remove("p");  // eski kayıt yeni biçime geçti
        prefs.end();
        chThinkReq = true;
        return;
      }
    }
  }
  chNewGame();
}

static ChPos chPosAt(int ply) {  // ply. hamleden önceki konum (baştan oynayarak)
  ChPos p = chStart, n;
  for (int i = 0; i < ply && i < (int)chMvs.size(); i++) {
    chMake16(p, chMvs[i], n);
    p = n;
  }
  return p;
}
static inline int8_t chSideAt(int ply) { return (int8_t)(ply % 2 ? -chStart.side : chStart.side); }
static int chRepCount() {  // şimdiki konum kaçıncı kez
  int c = 1;
  for (size_t i = chKeyHist.size(); i-- > 0;) {
    if (chKeyHist.size() - i > chP.half) break;
    if (chKeyHist[i] == chP.key) c++;
  }
  return c;
}

// ---------------------------------------------------------------------------
// Notasyon
// ---------------------------------------------------------------------------
static String chSqName(int sq) { return String((char)('a' + sq % 8)) + String(8 - sq / 8); }
static String chSan(const ChPos& p, uint16_t m) {
  int f = CM_F(m), t = CM_T(m), pc = abs(p.b[f]);
  String s;
  if (pc == CP_K && abs(t - f) == 2) s = t > f ? "O-O" : "O-O-O";
  else {
    bool cap = chIsCap(p, m);
    if (pc == CP_P) {
      if (cap) s += (char)('a' + (f & 7));
    } else {
      s += CH_LETTER[pc];
      std::vector<ChMove> lg;
      chLegal(p, lg);
      bool amb = false, sameF = false, sameR = false;
      for (auto& o : lg)
        if (o.to == t && o.from != f && abs(p.b[o.from]) == pc) {
          amb = true;
          sameF |= (o.from & 7) == (f & 7);
          sameR |= (o.from >> 3) == (f >> 3);
        }
      if (amb) {
        if (!sameF) s += (char)('a' + (f & 7));
        else if (!sameR) s += String(8 - (f >> 3));
        else s += chSqName(f);
      }
    }
    if (cap) s += "x";
    s += chSqName(t);
    if (CM_PR(m)) s += String("=") + CH_LETTER[CM_PR(m)];
  }
  ChPos q;
  chMake16(p, m, q);
  if (chInCheck(q, q.side)) {
    std::vector<ChMove> lg;
    chLegal(q, lg);
    s += lg.empty() ? "#" : "+";
  }
  return s;
}
// "12. Fxf7" / "12... Vxf7": ply, oyunun başından sayılır
static String chMoveNo(int ply) {
  int base = chStart.side == 1 ? 0 : 1;
  int k = ply + base;
  return String(k / 2 + 1) + (k % 2 ? "... " : ". ");
}
static String chScoreStr(int cpWhite) {
  if (CH_ISMATE(cpWhite)) {
    int n = (CH_MATE - abs(cpWhite) + 1) / 2;
    return String(cpWhite > 0 ? "+M" : "-M") + n;
  }
  char b[12];
  snprintf(b, sizeof b, "%+.1f", cpWhite / 100.0);
  for (char* c = b; *c; c++)
    if (*c == '.') *c = ',';
  return b;
}
static int chWinPct(int cp) {  // beyazın kazanma olasılığı (lichess'in formülü)
  if (CH_ISMATE(cp)) return cp > 0 ? 100 : 0;
  return (int)lroundf(50 + 50 * (2 / (1 + expf(-0.00368208f * cp)) - 1));
}
static String chNodesStr(uint32_t n) {
  if (n >= 1000000) {
    char b[16];
    snprintf(b, sizeof b, "%.1f milyon", n / 1e6);
    for (char* c = b; *c; c++)
      if (*c == '.') *c = ',';
    return b;
  }
  if (n >= 1000) return String(n / 1000) + " bin";
  return String(n);
}

// ---------------------------------------------------------------------------
// Çizim
// ---------------------------------------------------------------------------
static int chView(int sq) { return chHuman == 1 ? sq : 63 - sq; }  // oyuncu siyahsa tahta döner
static uint16_t CH_LIGHT() { return rgbn(0xC6, 0xCD, 0xD4); }
static uint16_t CH_DARK() { return rgbn(0x74, 0x88, 0x9A); }
static uint16_t CH_GOLD() { return rgbn(0xE6, 0xC4, 0x6A); }
static uint16_t CH_GREEN() { return rgbn(0x4F, 0xB0, 0x5C); }
static uint16_t CH_RED() { return rgbn(0xE0, 0x4E, 0x4E); }

static inline uint16_t chBlend(uint16_t bg, uint16_t fg, int a) {  // a: 0-16
  int r = ((bg >> 11) * (16 - a) + (fg >> 11) * a) >> 4;
  int g = (((bg >> 5) & 63) * (16 - a) + ((fg >> 5) & 63) * a) >> 4;
  int b = ((bg & 31) * (16 - a) + (fg & 31) * a) >> 4;
  return (uint16_t)(r << 11 | g << 5 | b);
}
// Analizde gösterilen konum ve oklar (yoksa oyunun kendisi)
static const ChPos* chShowPos = nullptr;
static ChPos chShowBuf;
static int chShowFrom = -1, chShowTo = -1;
static uint16_t chArrow1 = 0, chArrow2 = 0;  // 1: oynanan (renkli), 2: en iyisi (yeşil)
static uint16_t chArrow1Col = 0;

static inline uint16_t chGlyphPx(int g, int gx, int gy, int xx, int yy, uint16_t v, uint16_t col) {
  int x = xx - gx, y = yy - gy;
  if (x < 0 || y < 0 || x >= CHP_GW[g] || y >= CHP_GH) return v;
  int a = CHP_GLYPH[g][y * CHP_GWMAX + x];
  return a ? chBlend(v, col, a + (a >> 3)) : v;
}

// Kare satır satır çizilir (ara bellek yok): zemin, hedef noktası/halkası, koordinat, taş
static void chDrawSquare(int sq) {
  const ChPos& p = chShowPos ? *chShowPos : chP;
  int v = chView(sq), r = v / 8, c = v % 8;
  int x = CH_X + c * CH_SQ, y = CH_Y + r * CH_SQ;
  bool light = (r + c) % 2 == 0;
  uint16_t bg = light ? CH_LIGHT() : CH_DARK();
  int lf = chShowPos ? chShowFrom : chLastFrom, lt = chShowPos ? chShowTo : chLastTo;
  if (sq == lf || sq == lt) bg = chBlend(bg, CH_GOLD(), 7);
  if (!chShowPos && sq == chSel) bg = chBlend(bg, CH_GOLD(), 11);
  int8_t pc = p.b[sq];
  if (abs(pc) == CP_K && chInCheck(p, pc > 0 ? 1 : -1)) bg = chBlend(bg, CH_RED(), 10);
  // Seçili taşın gidebileceği kare: boşsa nokta, taş varsa halka
  bool target = false;
  if (!chShowPos && chSel >= 0)
    for (auto& m : chMoves)
      if (m.from == chSel && m.to == sq) target = true;
  uint16_t dot = chBlend(bg, grayn(0x10), 6);
  // Koordinatlar (taşın altında kalır): alt sırada sütun harfi sağ altta, sol sütunda sıra numarası sol üstte
  uint16_t co = light ? CH_DARK() : CH_LIGHT();
  int fg = sq & 7, fgx = CH_SQ - CHP_GW[fg] - 1, fgy = CH_SQ - CHP_GH;
  int rg = 15 - (sq >> 3);
  // Taş resmi SD'deki varlık paketinden (taş başına 873 bayt); paket yoksa harfle çizilir
  uint8_t pbuf[CHP_REC];
  const uint8_t* px = nullptr;
  const uint16_t* pal = nullptr;
  if (pc && chPieceLoad((pc > 0 ? pc : -pc) - 1 + (pc < 0 ? 6 : 0), pbuf)) {
    pal = (const uint16_t*)pbuf;
    px = pbuf + 32;
  }
  uint16_t row[CHP_SQ];
  int cx = CH_SQ / 2;
  tft.startWrite();
  for (int yy = 0; yy < CH_SQ; yy++) {
    for (int xx = 0; xx < CH_SQ; xx++) {
      uint16_t col = bg;
      if (target) {
        int dx = xx - cx, dy = yy - cx, d2 = dx * dx + dy * dy;
        if (pc ? (d2 >= 12 * 12 && d2 <= 14 * 14 + 4) : d2 <= 16) col = dot;
      }
      if (r == 7) col = chGlyphPx(fg, fgx, fgy, xx, yy, col, co);
      if (c == 0) col = chGlyphPx(rg, 1, 0, xx, yy, col, co);
      if (px) {
        uint8_t v8 = px[yy * CH_SQ + xx];
        int a = v8 & 15;
        if (a) col = a == 15 ? pal[v8 >> 4] : chBlend(col, pal[v8 >> 4], a + (a >> 3));
      }
      row[xx] = col;
    }
    tft.pushImage(x, y + yy, CH_SQ, 1, row);
  }
  tft.endWrite();
  if (pc && !px) {  // varlık paketi yok: taşın harfi (beyaz açık, siyah koyu daire üstünde)
    static const char* const L[6] = {"P", "A", "F", "K", "V", "Ş"};
    uint16_t fill = pc > 0 ? grayn(0xE8) : grayn(0x20), ink = pc > 0 ? grayn(0x20) : grayn(0xE8);
    tft.fillCircle(x + cx, y + cx, 11, fill);
    text(L[(pc > 0 ? pc : -pc) - 1], x + cx, y + cx + 1, F_SM, ink, fill, MC_DATUM);
  }
}

static void chSqCenter(int sq, int& x, int& y) {
  int v = chView(sq);
  x = CH_X + (v % 8) * CH_SQ + CH_SQ / 2;
  y = CH_Y + (v / 8) * CH_SQ + CH_SQ / 2;
}
static void chDrawArrow(uint16_t m, uint16_t col) {
  if (!m) return;
  int x0, y0, x1, y1;
  chSqCenter(CM_F(m), x0, y0);
  chSqCenter(CM_T(m), x1, y1);
  float dx = x1 - x0, dy = y1 - y0, len = sqrtf(dx * dx + dy * dy);
  if (len < 1) return;
  float ux = dx / len, uy = dy / len;
  float hx = x1 - ux * 9, hy = y1 - uy * 9;  // uç
  tft.drawWideLine(x0 + ux * 6, y0 + uy * 6, hx, hy, 5, col);
  tft.fillTriangle((int)(x1 - ux * 2), (int)(y1 - uy * 2), (int)(hx - uy * 8), (int)(hy + ux * 8), (int)(hx + uy * 8), (int)(hy - ux * 8), col);
}

static void chDrawEvalBar() {
  int h = 8 * CH_SQ, w = chEvalOk ? chWinPct(chEvalW) : 50;
  int wh = h * w / 100;  // beyazın payı
  bool whiteBottom = chHuman == 1;
  int y0 = CH_Y;
  if (whiteBottom) {
    tft.fillRect(CH_BAR_X, y0, CH_BAR_W, h - wh, grayn(0x26));
    tft.fillRect(CH_BAR_X, y0 + h - wh, CH_BAR_W, wh, C_TEXT);
  } else {
    tft.fillRect(CH_BAR_X, y0, CH_BAR_W, wh, C_TEXT);
    tft.fillRect(CH_BAR_X, y0 + wh, CH_BAR_W, h - wh, grayn(0x26));
  }
  tft.drawFastHLine(CH_BAR_X, y0 + h / 2, CH_BAR_W, C_ACC);
}

static void chDrawBoard() {
  for (int i = 0; i < 64; i++) chDrawSquare(i);
  if (chShowPos) {
    chDrawArrow(chArrow2, CH_GREEN());
    chDrawArrow(chArrow1, chArrow1Col);
  } else chDrawArrow(chHint, CH_GREEN());
}

// ---------------------------------------------------------------------------
// Motor süreci: hamle, tahmin (İmkansız'da sen düşünürken), ipucu, analiz
// ---------------------------------------------------------------------------
enum ChJob : uint8_t { CJ_NONE, CJ_MOVE, CJ_PONDER, CJ_HINT, CJ_ANALYZE };
static volatile uint8_t chJob = CJ_NONE;
static ChPos chJobPos;
static std::vector<uint64_t> chJobHist;
static int chJobDepth = 2, chJobNoise = 0;
static uint32_t chJobMs = 0;
static uint16_t chAiMove = 0;
static int chAiScore = 0, chAiPid = -1;
static volatile bool chAiBusy = false, chAiDone = false, chAiOk = false;
static uint8_t chDots = 0;
static uint32_t chDotsAt = 0, chInfoAt = 0;
// Analiz: her konum için en iyi hamle ve değer (beyaz açısından)
static std::vector<int16_t> chAnScore;
static std::vector<uint16_t> chAnBest;
static volatile int chAnDone = 0;
static uint8_t chMode = 0;  // 0 oyun, 1 analiz sürüyor, 2 analiz sonuçları
static uint64_t chPonderKey = 0;  // bu konumda tahmin bitti (yeniden başlatılmaz)
#ifdef HOST
static uint32_t chHostCap = 40000;  // bilgisayarda saat ilerlemez: arama düğümle sınırlı
#endif
static int chAnPly = 0;     // incelenen hamle

static void chAiProc(Proc* pr) {
  chAiProcP = pr;
  uint32_t t0 = micros();
  bool ok = false;
  if (chJob == CJ_ANALYZE) {
    // Oyunun her konumu: en iyi hamle ve değeri. Sırayla, her biri kısa süre.
    size_t N = chMvs.size() + 1, i0 = (size_t)chAnDone;
    ChPos p = chPosAt((int)i0), nx;
    for (size_t i = i0; i < N && !chAiStopReq(); i++) {
      if (i > i0) {
        chMake16(p, chMvs[i - 1], nx);
        p = nx;
      }
      const uint64_t* h = chKeyHist.data();
      int sc = 0;
      uint16_t bm = 0;
      std::vector<ChMove> lg;
      chLegal(p, lg);
      if (lg.empty()) sc = chInCheck(p, p.side) ? CH_MATED_IN(0) : 0;
      else bm = chSearchRoot(p, h, (int)i, CH_MAXPLY - 2, chJobMs, 0, sc);
      if (chAiStopReq()) break;
      chAnScore[i] = (int16_t)(p.side == 1 ? sc : -sc);
      chAnBest[i] = bm;
      chAnDone = (int)i + 1;
    }
    ok = chAnDone == (int)N;
  } else {
    uint16_t m = chSearchRoot(chJobPos, chJobHist.data(), (int)chJobHist.size(), chJobDepth, chJobMs, chJobNoise, chAiScore,
                              chJob == CJ_PONDER);
    chAiMove = m;
    ok = m != 0;
  }
  kAddBusy(pr, micros() - t0);
  chAiOk = ok && !chAiStopReq();
  chAiProcP = nullptr;
  chAiDone = true;
}

static void chAiCancel() {
  if (!chAiBusy) return;
  chAiAbort = true;
  kWait(chAiPid, 3000);
  chAiBusy = chAiDone = false;
  chJob = CJ_NONE;
}

#ifdef DX_MUSIC
static const uint32_t CH_STACK = 10 * 1024;  // müzik oturumu: kulaklığın belleği korunur
static const int CH_PLY_PROC = 24;
#else
static const uint32_t CH_STACK = 16 * 1024;
static const int CH_PLY_PROC = CH_MAXPLY;
#endif
static bool chAiStart(uint8_t job, const ChPos& p, int depth, uint32_t ms, int noise) {
  if (chAiBusy) return false;
  if (!chCtxEnsure()) {
    toast("Satranç motoru için bellek yetmedi");
    return false;
  }
  chJob = job;
  chJobPos = p;
  chJobHist = chKeyHist;
  chJobDepth = depth;
  chJobMs = ms;
  chJobNoise = noise;
  chAiAbort = chAiDone = false;
  chInfoDepth = 0;
  chInfoNodes = 0;
  chPlyCap = CH_PLY_PROC;
#ifdef HOST
  chNodeCap = chHostCap;
#endif
  chAiPid = memAsk(MJ_CHESS, CH_STACK, CH_STACK, nullptr) ? kSpawn("satranç", chAiProc, CH_STACK, true) : -1;
  chAiBusy = chAiPid >= 0;
  if (!chAiBusy) {
    if (job == CJ_MOVE || job == CJ_HINT) {
      // Ayrı süreç sığmadı: kısa arama arayüz görevinde (ekran o sırada bekler, yığın az kullanılır)
      chPlyCap = 14;
      uint32_t cap = chNodeCap;
      chNodeCap = 15000;
      chJobDepth = std::min(depth, 3);
      chJobMs = std::min<uint32_t>(ms ? ms : 1500, 1500);
      chAiProc(nullptr);
      chNodeCap = cap;
      chPlyCap = CH_PLY_PROC;
      chAiBusy = true;  // chTick sonucu işler
      return true;
    }
    chJob = CJ_NONE;
    toast("Satranç motoru başlatılamadı (bellek)");
  }
  return chAiBusy;
}

static bool chPonderOk() {
#ifdef DX_MUSIC
  return false;  // müzik oturumunda işlemci sese ayrılır: tahmin yok
#elif defined(HOST)
  return false;
#else
  return CH_LEVELS[chLevel].ponder;
#endif
}

// Sıra DAXEN'deyse düşünmeye başlar; sıra sendeyse (İmkansız) senin hamleni tahmin eder
static void chThink() {
  if (chMode || chOver) return;
  if (chP.side != chHuman) {
    if (chAiBusy && chJob == CJ_PONDER) chAiCancel();
    if (chAiBusy) return;
    const ChLevel& L = CH_LEVELS[chLevel];
    chAiStart(CJ_MOVE, chP, L.depth, L.ms, L.noise);
    chDrawPanel();
  } else if (chPonderOk() && !chAiBusy && chPonderKey != chP.key) {
    chPredict = 0;
    chAiStart(CJ_PONDER, chP, CH_MAXPLY - 2, 0, 0);
  }
}

#ifndef DX_DAXEN
#include "chess_bowl.h"  // "Yeni oyun": taşları deviren sahne
#else  // kahraman yok: yeni oyun hemen açılır
static const bool chBow = false;
static bool chBowlStart() { return false; }
static bool chBowlTick() { return false; }
static void chBowlPaint(bool) {}
static void chBowlEnd(bool) {}
#endif

// ---------------------------------------------------------------------------
// Panel
// ---------------------------------------------------------------------------
// Dar panel düğmesi: yazı sığmazsa küçük yazı tipi
static void chBtn(int x, int y, int w, int h, const String& label, BtnStyle st, uint8_t icon = I_NONE) {
  if (icon || textW(label, F_SM) <= w - 8) {
    button(x, y, w, h, label, st, icon);
    return;
  }
  uint16_t fill = st == B_DISABLED ? C_SURF2 : C_SURF, border = st == B_PRIMARY ? C_ACC : C_LINE;
  panel(x, y, w, h, fill, border);
  text(fit(label, F_XS, w - 4), x + w / 2, y + h / 2 + 1, F_XS, st == B_DISABLED ? C_TEXT3 : C_TEXT, fill, MC_DATUM);
}
static void chPanelBtn(int k, const char* label, bool on) {
  chBtn(CH_PX, CH_BTN_Y + k * CH_BTN_GAP, CH_PW, CH_BTN_H, label, on ? B_NORMAL : B_DISABLED);
}
static String chLastSan() {
  if (chMvs.empty()) return "";
  int k = (int)chMvs.size() - 1;
  return chMoveNo(k) + chSan(chPosAt(k), chMvs[k]);
}

static void chTurnDot(int side) {  // sıradaki tarafın rengi
  tft.fillCircle(CH_PX + 3, 42, 3, side == 1 ? rgbn(0xF2, 0xF2, 0xF2) : grayn(0x10));
  tft.drawCircle(CH_PX + 3, 42, 3, C_TEXT3);
}
// Durum yazıları: 32–99. Altı (100–121, "Geri al"ın üstü) seyreden kahramanın yeri.
static const int CH_HERO_Y = 100;
static void chDrawStatus() {
  fillBg(CH_PX, 32, CH_PW, CH_HERO_Y - 32);
  bool myTurn = chP.side == chHuman;
  bool thinking = chAiBusy && chJob == CJ_MOVE;
  String l1, l2, l3;
  uint16_t c1 = C_TEXT;
  bool row3 = false;  // y 68 dolu
  if (chMsg.length()) {
    auto ls = wrapText(chMsg, F_SM, CH_PW, 3);
    l1 = ls.size() > 0 ? ls[0] : "";
    l2 = ls.size() > 1 ? ls[1] : "";
    l3 = ls.size() > 2 ? ls[2] : "";
    c1 = C_ACC;
    text(l1, CH_PX, 34, F_SM, c1, C_BG);
    if (l2.length()) text(l2, CH_PX, 51, F_SM, c1, C_BG);
    if (l3.length()) text(l3, CH_PX, 66, F_SM, c1, C_BG), row3 = true;
  } else if (thinking) {
    chTurnDot(chP.side);
    text("Düşünüyor", CH_PX + 9, 36, F_XS, C_TEXT, C_BG);
    if (chLevel >= 2 && chInfoDepth > 0) {  // derinlik ve konum sayısı (yoksa altta noktalar döner)
      text("Derinlik " + String((int)chInfoDepth), CH_PX, 54, F_XS, C_TEXT2, C_BG);
      text(chNodesStr(chInfoNodes), CH_PX, 68, F_XS, C_TEXT2, C_BG);
      row3 = true;
    }
  } else {
    chTurnDot(chP.side);
    text(myTurn ? "Sıra sende" : "DAXEN oynar", CH_PX + 9, 36, F_XS, C_TEXT, C_BG);
    if (chHint) text("İpucu: " + chSan(chP, chHint), CH_PX, 54, F_XS, CH_GREEN(), C_BG);
    else if (myTurn && chAiBusy && chJob == CJ_PONDER && chInfoDepth > 0)
      text("Tahmin ediyor", CH_PX, 54, F_XS, C_TEXT3, C_BG);
  }
  String last = chLastSan(), res;
  if (chOver) res = chMsg.startsWith("Mat") ? (chP.side == 1 ? "0-1" : "1-0") : "½-½";  // sonuç
  else if (chEvalOk) res = chScoreStr(chEvalW);
  if (last.length()) text(fit(last, F_SM, CH_PW), CH_PX, 83, F_SM, C_TEXT2, C_BG);
  if (res.length()) {  // değer ya da sonuç: son hamlenin sağında, sığmazsa üstünde
    if (textW(last, F_SM) + textW(res, F_XS) + 6 <= CH_PW) text(res, CH_PX + CH_PW, 85, F_XS, C_TEXT3, C_BG, TR_DATUM);
    else if (!row3) text(res, CH_PX, 68, F_XS, C_TEXT3, C_BG);
  }
}

static void chDrawPanel() {
  if (chMode) return;
  fillBg(CH_PX - 2, 0, SCR_W - CH_PX + 2, SCR_H);
  drawIcon(I_BACK, CH_PX - 5, 5, 20, C_TEXT, C_BG);
  panel(CH_PX + 15, 4, CH_PW - 15, 22, C_SURF, C_LINE);
  text(fit(CH_LEVELS[chLevel].name, F_XS, CH_PW - 19), CH_PX + 15 + (CH_PW - 15) / 2, 15, F_XS, chLevel == 3 ? C_ACC : C_TEXT, C_SURF,
       MC_DATUM);
  chDrawStatus();
  bool idle = !(chAiBusy && chJob == CJ_MOVE);
  bool myTurn = chP.side == chHuman && !chOver;
  chPanelBtn(0, "Geri al", !chMvs.empty());  // düşünürken de: yalnız senin son hamlen
  chPanelBtn(1, "İpucu", myTurn && idle && !chMoves.empty());
  chPanelBtn(2, "Analiz", chMvs.size() >= 2 && idle);
  chBtn(CH_PX, CH_BTN_Y + 3 * CH_BTN_GAP, CH_PW, CH_BTN_H, "Yeni oyun", B_PRIMARY);
  chDrawEvalBar();
  heroStage(CH_PX, CH_HERO_Y - 14, SCR_W, CH_BTN_Y, C_BG);
  heroRefresh();
}

static void chUpdateStatus() {
  chLegal(chP, chMoves);
  bool check = chInCheck(chP, chP.side);
  chOver = true;
  if (chMoves.empty()) {
    if (check) {
      chMsg = chP.side == chHuman ? "Mat! DAXEN kazandı" : "Mat! Kazandın";
      chEvalW = chP.side == 1 ? -CH_MATE : CH_MATE;
      chEvalOk = true;
    } else chMsg = "Pat: berabere";
  } else if (chP.half >= 100) chMsg = "Berabere: 50 hamle";
  else if (chRepCount() >= 3) chMsg = "Berabere: üç kez tekrar";
  else if (chInsufficient(chP)) chMsg = "Berabere: mat için taş yok";
  else {
    chOver = false;
    chMsg = check ? "Şah!" : "";
  }
}

static void chDraw(bool full);
static void chRefresh() {  // tahta + panel
  chUpdateStatus();
  chDrawBoard();
  chDrawPanel();
}

// Bir hamle oynandıktan sonra
static void chAfterMove(bool byHuman, uint16_t m) {
  chHint = 0;
  chSel = -1;
  chSave();
  chRefresh();
  if (byHuman && chPredict && chPredict == m && !chOver) toast("DAXEN: Bu hamleni bekliyordum");
  chPredict = 0;
  chThinkReq = true;
  int cap = chCap < 0 ? -chCap : chCap;  // kahraman senin tarafında
  if (chOver) {
    if (chMsg.startsWith("Mat")) heroCheer(byHuman ? HC_WIN : HC_LOSE);
  } else if (chMsg.length()) heroCheer(byHuman ? HC_GOOD : HC_TENSE);  // şah
  else if (cap) heroCheer(byHuman ? (cap >= CP_R ? HC_GREAT : HC_GOOD) : cap > CP_P ? HC_BAD : HC_TENSE);
}

// ---------------------------------------------------------------------------
// Analiz
// ---------------------------------------------------------------------------
// Hamle kaybı (santipiyon, oynayan açısından) ve sınıfı
static int chAnLoss(int ply) {
  int before = chAnScore[ply], after = chAnScore[ply + 1];
  int side = chSideAt(ply);
  int wb = side == 1 ? chWinPct(before) : 100 - chWinPct(before);
  int wa = side == 1 ? chWinPct(after) : 100 - chWinPct(after);
  return wb - wa;  // kazanma olasılığındaki düşüş (yüzde puan)
}
static const char* chAnLabel(int ply, uint16_t& col, const char*& mark) {
  int loss = chAnLoss(ply);
  if (chMvs[ply] == chAnBest[ply] || loss <= 2) {
    col = CH_GREEN();
    mark = "";
    return "En iyi hamle";
  }
  if (loss <= 6) {
    col = CH_GREEN();
    mark = "";
    return "İyi hamle";
  }
  if (loss <= 12) {
    col = CH_GOLD();
    mark = "?!";
    return "Kesin değil";
  }
  if (loss <= 22) {
    col = rgbn(0xF0, 0x90, 0x40);
    mark = "?";
    return "Hata";
  }
  col = CH_RED();
  mark = "??";
  return "Büyük hata";
}
static int chAccuracy(int8_t side) {  // lichess'in isabet formülü, o tarafın hamleleri ortalaması
  double sum = 0;
  int n = 0;
  for (size_t i = 0; i < chMvs.size(); i++) {
    if (chSideAt((int)i) != side) continue;
    int loss = std::max(0, chAnLoss((int)i));
    double a = 103.1668 * exp(-0.04354 * loss) - 3.1669;
    sum += std::min(100.0, std::max(0.0, a));
    n++;
  }
  return n ? (int)lround(sum / n) : 0;
}

static void chAnShow() {  // seçili hamle: önceki konum, oynanan ok, en iyi ok
  int k = chAnPly;
  chShowBuf = chPosAt(k);
  chShowPos = &chShowBuf;
  chShowFrom = chShowTo = -1;
  if (k > 0) {
    chShowFrom = CM_F(chMvs[k - 1]);
    chShowTo = CM_T(chMvs[k - 1]);
  }
  const char* mark;
  uint16_t col;
  chAnLabel(k, col, mark);
  chArrow1 = chMvs[k];
  chArrow1Col = col;
  chArrow2 = chAnBest[k] != chMvs[k] ? chAnBest[k] : 0;
}

static void chDrawAnalysis() {
  heroStageOff();  // köşesi yazılara gerekli
  fillBg(CH_BAR_X, 0, SCR_W - CH_BAR_X, SCR_H);  // değer çubuğu da (analizde yok)
  drawIcon(I_BACK, CH_PX - 2, 5, 20, C_TEXT, C_BG);
  text("Analiz", CH_PX + 22, 15, F_SM, C_TEXT, C_BG, ML_DATUM);
  if (chMode == 1) {
    int N = (int)chMvs.size() + 1;
    text("İnceleniyor", CH_PX, 40, F_XS, C_TEXT2, C_BG);
    text(String((int)chAnDone) + " / " + String(N), CH_PX, 56, F_SM, C_TEXT, C_BG);
    int w = CH_PW * chAnDone / std::max(1, N);
    tft.fillRect(CH_PX, 78, CH_PW, 6, C_SURF);
    tft.fillRect(CH_PX, 78, w, 6, C_ACC);
    text("Her konuma", CH_PX, 94, F_XS, C_TEXT3, C_BG);
    text("~0,5 sn", CH_PX, 108, F_XS, C_TEXT3, C_BG);
    chBtn(CH_PX, CH_BTN_Y + 3 * CH_BTN_GAP, CH_PW, CH_BTN_H, "Durdur", B_NORMAL);
    return;
  }
  int k = chAnPly;
  text("İsabet %" + String(chAccuracy(chHuman)), CH_PX, 32, F_XS, C_TEXT2, C_BG);
  // Değer grafiği: beyaz açısından, ortası eşit
  int gx = CH_PX, gy = 48, gw = CH_PW, gh = 30, N = (int)chAnScore.size();
  tft.fillRect(gx, gy, gw, gh, C_SURF);
  tft.drawFastHLine(gx, gy + gh / 2, gw, C_LINE);
  int px = -1, py = -1;
  for (int i = 0; i < N; i++) {
    int x = gx + (N > 1 ? i * (gw - 1) / (N - 1) : 0);
    int w = chWinPct(chAnScore[i]);
    int y = gy + gh - 1 - (gh - 1) * w / 100;
    if (px >= 0) tft.drawLine(px, py, x, y, C_TEXT2);
    px = x;
    py = y;
  }
  int mx = gx + (N > 1 ? (k + 1) * (gw - 1) / (N - 1) : 0);
  tft.drawFastVLine(mx, gy, gh, C_ACC);
  const char* mark;
  uint16_t col;
  const char* lab = chAnLabel(k, col, mark);
  String mv = chMoveNo(k) + chSan(chShowBuf, chMvs[k]) + mark;
  Font mf = textW(mv, F_SM) <= CH_PW ? F_SM : F_XS;
  text(fit(mv, mf, CH_PW), CH_PX, mf == F_SM ? 84 : 86, mf, col, C_BG);
  text(lab, CH_PX, 102, F_XS, col, C_BG);
  if (chAnBest[k] && chAnBest[k] != chMvs[k]) {
    text("En iyisi:", CH_PX, 118, F_XS, C_TEXT3, C_BG);
    text(fit(chSan(chShowBuf, chAnBest[k]), F_SM, CH_PW), CH_PX, 132, F_SM, CH_GREEN(), C_BG);
  }
  text("Değer " + chScoreStr(chAnScore[k + 1]), CH_PX, 152, F_XS, C_TEXT3, C_BG);
  button(CH_PX, CH_BTN_Y + 2 * CH_BTN_GAP, CH_PW / 2 - 2, CH_BTN_H, "", k > 0 ? B_NORMAL : B_DISABLED, I_PREV);
  button(CH_PX + CH_PW / 2 + 2, CH_BTN_Y + 2 * CH_BTN_GAP, CH_PW / 2 - 2, CH_BTN_H, "", k + 1 < (int)chMvs.size() ? B_NORMAL : B_DISABLED,
         I_NEXT);
  chBtn(CH_PX, CH_BTN_Y + 3 * CH_BTN_GAP, CH_PW, CH_BTN_H, "Oyuna dön", B_PRIMARY);
}

static void chAnLeave() {
  if (chAiBusy && chJob == CJ_ANALYZE) chAiCancel();
  chMode = 0;
  chShowPos = nullptr;
  chArrow1 = chArrow2 = 0;
  chDraw(true);
  chThinkReq = true;
}
static void chAnStart() {
  chAiCancel();
  size_t N = chMvs.size() + 1;
  chAnScore.assign(N, 0);
  chAnBest.assign(N, 0);
  chAnDone = 0;
  chMode = 1;
  chSel = -1;
  chHint = 0;
  if (!chAiStart(CJ_ANALYZE, chP, CH_MAXPLY - 2, 500, 0)) {
    chMode = 0;
    chDraw(true);
    return;
  }
  chDrawBoard();
  chDrawAnalysis();
}
static void chAnFinish() {
  chMode = 2;
  // İlk dikkat çeken hamlen: büyük hatalardan ilki, yoksa ilk hamlen
  chAnPly = -1;
  for (size_t i = 0; i < chMvs.size(); i++)
    if (chSideAt((int)i) == chHuman && chAnLoss((int)i) > 22) {
      chAnPly = (int)i;
      break;
    }
  if (chAnPly < 0)
    for (size_t i = 0; i < chMvs.size(); i++)
      if (chSideAt((int)i) == chHuman) {
        chAnPly = (int)i;
        break;
      }
  if (chAnPly < 0) chAnPly = 0;
  chAnShow();
  chDrawBoard();
  chDrawAnalysis();
}
static void chAnStep(int d) {
  int k = chAnPly + d;
  if (k < 0 || k >= (int)chMvs.size()) return;
  chAnPly = k;
  chAnShow();
  chDrawBoard();
  chDrawAnalysis();
}

// ---------------------------------------------------------------------------
// Uygulama
// ---------------------------------------------------------------------------
static void chDraw(bool full) {
  if (!chLoaded) chLoad();
  if (full) tft.fillScreen(C_BG);
  if (chBow) {  // taşlar devrilirken
    chUpdateStatus();
    chBowlPaint(true);
    chDrawPanel();
    return;
  }
  if (chMode) {
    chDrawBoard();
    chDrawAnalysis();
    return;
  }
  chUpdateStatus();
  chDrawBoard();
  chDrawPanel();
}

static void chUndo() {
  if (chMvs.empty()) return;
  chAiCancel();
  // Sıra sendeyse senin ve DAXEN'in son hamlesi; DAXEN düşünürken yalnız senin hamlen
  int n = (chP.side == chHuman && chMvs.size() >= 2) ? 2 : 1;
  chMvs.resize(chMvs.size() - n);
  chKeyHist.resize(chMvs.size());
  chP = chPosAt((int)chMvs.size());
  chResetView();
  if (!chMvs.empty()) {
    chLastFrom = CM_F(chMvs.back());
    chLastTo = CM_T(chMvs.back());
  }
  chEvalOk = false;
  chSave();
  chRefresh();
  chThinkReq = true;
}

static void chHintAsk() {
  if (chP.side != chHuman || chOver) return;
  if (chAiBusy && chJob == CJ_PONDER) chAiCancel();
  if (chAiBusy) return;
  chAiStart(CJ_HINT, chP, CH_MAXPLY - 2, 2500, 0);
  fillBg(CH_PX, 52, CH_PW, 16);
  text("İpucu aranıyor", CH_PX, 54, F_XS, C_TEXT2, C_BG);
}

static void chPanelTap(int x, int y) {
  if (y < 30 && x < CH_PX + 14) {  // geri
    if (chMode) chAnLeave();
    else appExit();
    return;
  }
  if (chBow) return chBowlEnd(true);  // dokununca sahne atlanır
  if (chMode == 1) {
    if (y >= CH_BTN_Y + 3 * CH_BTN_GAP - 2) chAnLeave();
    return;
  }
  if (chMode == 2) {
    if (y >= CH_BTN_Y + 2 * CH_BTN_GAP - 2 && y < CH_BTN_Y + 3 * CH_BTN_GAP - 2) chAnStep(x < CH_PX + CH_PW / 2 ? -1 : 1);
    else if (y >= CH_BTN_Y + 3 * CH_BTN_GAP - 2) chAnLeave();
    return;
  }
  if (y < 30) {  // seviye
    std::vector<String> o;
    for (auto& L : CH_LEVELS) o.push_back(L.name);
    menu("Seviye", o,
         [](int c) {
           if (c >= 0 && c != chLevel) {
             if (chAiBusy) chAiCancel();
             chLevel = (uint8_t)c;
             chSave();
             if (c == 3) toast("İmkansız: hamle başına ~20 sn'ye kadar düşünür");
             chThinkReq = true;
           }
           chDraw(true);
         },
         chLevel);
    return;
  }
  int k = (y - CH_BTN_Y + 2) / CH_BTN_GAP;
  if (y < CH_BTN_Y - 2 || k > 3) return;
  bool busyMove = chAiBusy && chJob == CJ_MOVE;
  if (k == 0 && !chMvs.empty()) chUndo();
  else if (k == 1 && !busyMove) chHintAsk();
  else if (k == 2 && !busyMove && chMvs.size() >= 2) chAnStart();
  else if (k == 3)
    menu("Yeni oyun", {"Beyazla oyna", "Siyahla oyna"}, [](int c) {
      bool show = c >= 0 && chBowlStart();  // şimdiki taşlar devrilir; yeni oyun aşağıda hemen kurulur
      if (c >= 0) {
        chHuman = c == 0 ? 1 : -1;
        chNewGame();
      }
      if (show) {  // ekran zaten çizili: titremesin
        chUpdateStatus();
        chBowlPaint(true);
        chDrawPanel();
      } else {
        chDraw(true);
        if (c >= 0) heroCheer(HC_START);
      }
    });
}

static int chSqAt(int x, int y) {
  int c = (x - CH_X) / CH_SQ, r = (y - CH_Y) / CH_SQ;
  if (x < CH_X || y < CH_Y || c > 7 || r > 7) return -1;
  return chView(r * 8 + c);
}
static bool chTryMove(int from, int to) {
  for (auto& m : chMoves)
    if (m.from == from && m.to == to) {
      uint16_t mm = chM16(m);  // terfide önce vezir (hamle sırası)
      if (chAiBusy && chJob == CJ_PONDER) {
        chAiCancel();
      }
      if (chPlay(mm)) {
        chAfterMove(true, mm);
        return true;
      }
    }
  return false;
}
static void chSelect(int sq) {
  int old = chSel;
  chSel = sq >= 0 && chP.b[sq] * chHuman > 0 ? sq : -1;
  if (old == chSel) return;
  // yalnız değişen kareler: eski ve yeni seçim ile hedefleri
  std::vector<int> d;
  for (int s : {old, chSel})
    if (s >= 0) {
      d.push_back(s);
      for (auto& m : chMoves)
        if (m.from == s) d.push_back(m.to);
    }
  for (int s : d) chDrawSquare(s);
  if (chHint) {  // ok yumuşak kenarlı: üst üste çizilince kalınlaşmasın diye geçtiği kareler önce yenilenir
    int x0, y0, x1, y1;
    chSqCenter(CM_F(chHint), x0, y0);
    chSqCenter(CM_T(chHint), x1, y1);
    for (int i = 0; i < 64; i++) {
      int x, y;
      chSqCenter(i, x, y);
      if (x >= std::min(x0, x1) - CH_SQ && x <= std::max(x0, x1) + CH_SQ && y >= std::min(y0, y1) - CH_SQ && y <= std::max(y0, y1) + CH_SQ)
        chDrawSquare(i);
    }
    chDrawArrow(chHint, CH_GREEN());
  }
}

// Tahtaya dokunma ve sürükleme: bas-seç, bas-oyna ya da sürükle-bırak
static bool chRaw(uint8_t ev, int x, int y) {
  if (ev == TE_DOWN) {
    if (x >= CH_X + 8 * CH_SQ + 2) return false;  // panel: normal dokunuş
    if (chBow) {
      chBowlEnd(true);
      return true;
    }
    if (chMode == 2) {
      chAnStep(x < CH_X + 4 * CH_SQ ? -1 : 1);  // analizde tahtanın solu geri, sağı ileri
      return true;
    }
    if (chMode || chP.side != chHuman || chOver) return true;
    int sq = chSqAt(x, y);
    chDragFrom = -1;
    if (sq < 0) return true;
    if (chSel >= 0 && chTryMove(chSel, sq)) return true;
    if (chP.b[sq] * chHuman > 0) {
      chSelect(sq);
      chDragFrom = (int8_t)sq;
    } else chSelect(-1);
    return true;
  }
  if (ev == TE_UP && chDragFrom >= 0) {
    int sq = chSqAt(x, y);
    int from = chDragFrom;
    chDragFrom = -1;
    if (sq >= 0 && sq != from) chTryMove(from, sq);
  }
  return true;
}

static void chTap(int x, int y) {
  if (x >= CH_X + 8 * CH_SQ + 2) chPanelTap(x, y);
}

static bool chBack() {
  if (chMode) {
    chAnLeave();
    return true;
  }
  return false;
}

static void chTick() {
  if (chBow) {  // motor sahneden sonra başlar
    if (!chBowlTick()) chBowlEnd(true);
    return;
  }
  if (chAiBusy && chAiDone) {
    chAiBusy = chAiDone = false;
    uint8_t job = chJob;
    chJob = CJ_NONE;
    if (job == CJ_ANALYZE) {
      if (chMode == 1 && chAiOk) chAnFinish();
      return;
    }
    if (!chAiOk) {
      chDrawPanel();
      return;
    }
    if (job == CJ_MOVE && chP.side != chHuman) {
      chEvalW = chP.side == 1 ? chAiScore : -chAiScore;
      chEvalOk = chInfoDepth > 0;
      if (chPlay(chAiMove)) chAfterMove(false, chAiMove);
    } else if (job == CJ_HINT && chP.side == chHuman) {
      chHint = chAiMove;
      chEvalW = chP.side == 1 ? chAiScore : -chAiScore;
      chEvalOk = true;
      chDrawBoard();
      chDrawPanel();
      chThinkReq = true;  // İmkansız: tahmine devam
    } else if (job == CJ_PONDER) {
      chPonderKey = chP.key;  // en derine kadar bitti: bu konumda yeniden başlamaz
    }
    return;
  }
  uint32_t ms = millis();
  if (chAiBusy && chJob == CJ_MOVE && ms - chDotsAt > 300) {  // düşünme göstergesi
    chDotsAt = ms;
    chDots = (chDots + 1) % 3;
    if (!(chLevel >= 2 && chInfoDepth > 0))
      for (int i = 0; i < 3; i++) tft.fillCircle(CH_PX + 14 + i * 7, 60, 2, i == chDots ? C_ACC : C_TEXT3);
    if (ms - chInfoAt > 1000) {
      chInfoAt = ms;
      chDrawStatus();
    }
  }
  if (chAiBusy && chJob == CJ_PONDER && chInfoDepth >= 4) {
    chPredict = chInfoBest;  // tahmin: aramanın şimdiki en iyisi
    if (ms - chInfoAt > 2000) {
      chInfoAt = ms;
      chEvalW = chP.side == 1 ? chInfoScore : -chInfoScore;
      chEvalOk = true;
      chDrawEvalBar();
    }
  }
  if (chMode == 1 && ms - chInfoAt > 400) {
    chInfoAt = ms;
    chDrawAnalysis();
  }
  if (chThinkReq) {
    chThinkReq = false;
    chThink();
  }
}

static void chOpen() {
  heroGameOpen();
  heroStageOff();  // panel çizilince yeri belli olur
  if (!chLoaded) chLoad();
  chMode = 0;
  chShowPos = nullptr;
  chThinkReq = true;
}
static void chClose() {
  chBowlEnd(false);
  chAiCancel();
  chMode = 0;
  chShowPos = nullptr;
  chCtxFree();
}

static const App APP_CHESS = {"Satranç", "Satranç", I_ROOK, chOpen, chDraw, chTap, nullptr, nullptr, chRaw, chTick, chBack, chClose, true};
