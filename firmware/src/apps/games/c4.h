#pragma once
// Dört Taş: 7 sütun, 6 sıra; dört taşı yan yana, üst üste ya da çapraz dizen kazanır.
// DAXEN başlarsa ilk dört hamlesi önceden hesaplanmış açılış kitabından gelir (bilgisayarda her
// konum için 80 milyon düğümlük arama, tools/c4_book.cpp). Sonra iki motor: oyun sonuna doğru kesin
// çözücü (kesin kazanç/kayıp/beraberlik), yetmezse tek-çift sıra tehdit kuralıyla derin arama.
// Motor ayrı bir süreçte, süre sınırıyla düşünür; arayüz donmaz.
#include "c4_engine.h"
#include "c4_book.h"
#include "zeka.h"

static const int C4_CS = 30, C4_X = 6, C4_Y = HDR_H + 22, C4_PX = 224;
static uint8_t c4Cell[7][6];  // 0 boş, 1 sen, 2 DAXEN (sıra 0 en alt)
static uint8_t c4Hist[42];
static int c4N = 0;
static C4Pos c4P{0, 0, 0};
static uint8_t c4DaxFirst = 1;  // DAXEN başlar
static uint8_t c4Over = 0;      // 0 sürüyor, 1 sen kazandın, 2 DAXEN, 3 berabere
static uint64_t c4WinMask = 0;  // kazanan dörtlü (bit: sütun*7 + sıra)
static int8_t c4Hover = -1;
// Düşen taş
static int8_t c4AnimCol = -1, c4AnimRow = 0, c4AnimTo = 0, c4AnimWho = 0;
static uint32_t c4AnimAt = 0;
// Motor
static C4Engine c4E;
static C4Solver c4S;
static void* c4Mem = nullptr;
static volatile bool c4Busy = false, c4Done = false, c4Abort = false;
static volatile int c4Result = -1, c4Score = 0;
static volatile bool c4Exact = false;
static int c4Pid = -1;
static uint32_t c4Deadline = 0, c4ThinkAt = 0;
static Proc* volatile c4ProcP = nullptr;
static int8_t c4Said = 0;  // son kesin sonuç: 1 DAXEN kazanır, 0 berabere, -1 sen kazanabilirsin, 9 bilinmiyor
static bool c4FromBook = false;

#ifdef DX_MUSIC
static const uint32_t C4_STACK = 10 * 1024, C4_THINK_MS = 2500;
struct C4Tier {
  uint8_t sBits, eBits;
};
static const C4Tier C4_TIERS[] = {{10, 9}};
#else
static const uint32_t C4_STACK = 12 * 1024, C4_THINK_MS = 6000;
struct C4Tier {
  uint8_t sBits, eBits;
};
static const C4Tier C4_TIERS[] = {{13, 12}, {12, 11}, {10, 9}};
#endif
#ifdef HOST
static uint32_t c4HostCap = 150000;  // bilgisayarda saat ilerlemez: düğümle sınırlı
#endif

static bool c4MemEnsure() {
  if (c4Mem) return true;
  for (const C4Tier& t : C4_TIERS) {
    uint32_t sb = (1u << t.sBits) * 4, eb = (1u << t.eBits) * sizeof(C4Engine::Ent);
    if (!memAsk(MJ_GAME, sb + eb + C4_STACK, sb, nullptr)) continue;
    uint8_t* m = (uint8_t*)malloc(sb + eb);
    if (!m) continue;
    memset(m, 0, sb + eb);
    c4Mem = m;
    c4S.tt = (uint32_t*)m;
    c4S.ttN = 1u << t.sBits;
    c4E.tt = (C4Engine::Ent*)(m + sb);
    c4E.ttN = 1u << t.eBits;
    return true;
  }
  return false;
}
static void c4MemFree() {
  free(c4Mem);
  c4Mem = nullptr;
  c4S.tt = nullptr;
  c4E.tt = nullptr;
  c4S.ttN = c4E.ttN = 0;
}

static int c4BookFind(uint64_t key) {
  int lo = 0, hi = C4_BOOK_N - 1;
  while (lo <= hi) {
    int mid = (lo + hi) / 2;
    uint64_t k = C4_BOOK_KEY[mid];
    if (k == key) return C4_BOOK_COL[mid];
    if (k < key) lo = mid + 1;
    else hi = mid - 1;
  }
  return -1;
}

static bool c4StopFn() {
  if (c4Abort || (c4ProcP && c4ProcP->killReq)) return true;
  return c4Deadline && (int32_t)(millis() - c4Deadline) >= 0;
}
static uint32_t c4Deadline2 = 0;  // arama evresinin süre sonu
static void c4HeurPhase() { c4Deadline = c4Deadline2; }
static void c4Proc(Proc* me) {
  c4ProcP = me;
  bool ex = false;
  int sc = 0;
  uint64_t cap = 0;
#ifdef HOST
  cap = c4HostCap;
#endif
  if (!me) cap = 40000;  // süreç açılamadı: kısa arama burada
  c4S.stopFn = c4StopFn;
  c4E.stopFn = c4StopFn;
  int col = c4Choose(c4E, c4S, c4P, cap, ex, sc, c4HeurPhase);
  c4Result = col;
  c4Exact = ex;
  c4Score = sc;
  c4ProcP = nullptr;
  c4Done = true;
}

// --- çizim ---
static uint16_t c4Color(int who) { return who == 1 ? rgbn(0xF2, 0xC4, 0x3C) : rgbn(0xE0, 0x4E, 0x4E); }
static void c4DrawSlot(int c, int r) {
  int x = C4_X + c * C4_CS, y = C4_Y + (5 - r) * C4_CS, cx = x + C4_CS / 2, cy = y + C4_CS / 2;
  tft.fillRect(x, y, C4_CS, C4_CS, rgbn(0x22, 0x3A, 0x7A));
  int who = c4Cell[c][r];
  if (c == c4AnimCol && r == c4AnimRow) who = c4AnimWho;
  else if (c == c4AnimCol && r == c4AnimTo) who = 0;  // taş henüz düşüyor
  tft.fillCircle(cx, cy, 12, who ? c4Color(who) : C_BG);
  if (who && (c4WinMask >> (c * 7 + r) & 1)) {
    tft.drawCircle(cx, cy, 12, C_TEXT);
    tft.drawCircle(cx, cy, 11, C_TEXT);
    tft.fillCircle(cx, cy, 3, C_TEXT);
  } else if (who && c4N && c4Hist[c4N - 1] == c && c4Over == 0 && c4AnimCol < 0) {
    // son taş: ortada küçük nokta
    int top = 5;
    while (top >= 0 && !c4Cell[c][top]) top--;
    if (top == r) tft.fillCircle(cx, cy, 2, mix565(c4Color(who), C_BG, 0.5f));
  }
}
static void c4DrawBoard() {
  for (int c = 0; c < 7; c++)
    for (int r = 0; r < 6; r++) c4DrawSlot(c, r);
}
static bool c4MyTurn() { return !c4Over && ((c4P.moves & 1) == (c4DaxFirst ? 1 : 0)); }
static void c4DrawHover() {
  fillBg(C4_X, HDR_H + 2, 7 * C4_CS, C4_Y - HDR_H - 3);
  if (c4Hover >= 0 && c4MyTurn() && c4AnimCol < 0) tft.fillCircle(C4_X + c4Hover * C4_CS + C4_CS / 2, HDR_H + 11, 8, c4Color(1));
}
static void c4DrawStatus() {
  int x = C4_PX, w = SCR_W - C4_PX - 4;
  fillBg(x - 2, HDR_H, SCR_W - x + 2, 92);
  String st, sub;
  uint16_t col = C_TEXT;
  if (c4Over == 1) st = "Kazandın!", col = rgbn(0x4F, 0xB0, 0x5C);
  else if (c4Over == 2) st = "DAXEN kazandı", col = rgbn(0xE0, 0x4E, 0x4E);
  else if (c4Over == 3) st = "Berabere";
  else if (c4Busy) {
    st = "DAXEN düşünüyor";
    int dots = (int)((millis() - c4ThinkAt) / 400 % 4);
    for (int i = 0; i < dots; i++) st += ".";
  } else if (c4MyTurn()) st = "Sıra sende";
  else st = "DAXEN oynar";
  if (!c4Over) {
    if (c4Said == 1) sub = "DAXEN kesin kazancı gördü";
    else if (c4Said == 0) sub = "Doğru oynarsan berabere";
    else if (c4Said == -1) sub = "Kazanma yolun var";
    else if (c4FromBook) sub = "Açılış kitabından";
  }
  tft.fillCircle(x + 6, HDR_H + 13, 5, c4MyTurn() || c4Over == 1 ? c4Color(1) : c4Color(2));
  auto ls = wrapText(st, F_SM, w - 14, 2);
  for (size_t i = 0; i < ls.size(); i++) text(ls[i], x + 15, HDR_H + 5 + i * 17, F_SM, col, C_BG);
  if (sub.length()) {
    auto ss = wrapText(sub, F_XS, w, 3);
    for (size_t i = 0; i < ss.size(); i++) text(ss[i], x, HDR_H + 44 + i * 14, F_XS, C_TEXT3, C_BG);
  }
}
static bool c4LastByUser() { return c4N && (((c4N - 1) & 1) == 0) != (c4DaxFirst != 0); }
static int c4UndoCount() {  // geri alınacak yarım hamle sayısı (0: olmaz)
  if (c4Busy || c4AnimCol >= 0 || !c4N) return 0;
  if (!c4Over && !c4MyTurn()) return 0;
  int back = c4LastByUser() ? 1 : 2;
  return c4N - back >= (c4DaxFirst ? 1 : 0) ? back : 0;
}
static void c4DrawPanel() {
  int x = C4_PX, w = SCR_W - C4_PX - 4;
  fillBg(x - 2, HDR_H + 92, SCR_W - x + 2, SCR_H - HDR_H - 92);
  c4DrawStatus();
  uint32_t w0 = zkGet("c4", "w"), l0 = zkGet("c4", "l"), d0 = zkGet("c4", "d");
  text("Sen " + String(w0) + " · DAXEN " + String(l0), x, SCR_H - 94, F_XS, C_TEXT3, C_BG);
  text("Berabere " + String(d0), x, SCR_H - 80, F_XS, C_TEXT3, C_BG);
  button(x, SCR_H - 64, w, 28, "Geri al", c4UndoCount() ? B_NORMAL : B_DISABLED);
  button(x, SCR_H - 32, w, 28, "Yeni oyun", c4Over ? B_PRIMARY : B_NORMAL);
}
static void c4Draw(bool full) {
  if (full) {
    header("Dört Taş");
    headerAction(0, I_MORE);
    fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  }
  c4DrawHover();
  c4DrawBoard();
  c4DrawPanel();
}

// --- oyun ---
static void c4Cancel() {
  if (!c4Busy) return;
  c4Abort = true;
  if (c4Pid >= 0) kWait(c4Pid, 3000);
  c4Busy = false;
  c4Done = false;
  c4Abort = false;
}
static void c4Think() {
  if (c4Over || c4MyTurn() || c4Busy || c4AnimCol >= 0) return;
  c4FromBook = false;
  if (c4DaxFirst) {
    int b = c4BookFind(c4Key(c4P));
    if (b >= 0 && c4CanPlay(c4P, b)) {  // kitap: hemen
      c4Result = b;
      c4Exact = false;
      c4FromBook = true;
      c4Busy = true;
      c4Done = true;
      c4ThinkAt = millis();
      return;
    }
  }
  if (!c4MemEnsure()) {
    toast("Dört Taş motoru için bellek yetmedi");
    // yine de oyna: en iyi bilinen basit kural (kazan, engelle, ortaya yakın)
    uint64_t nl = c4NonLosing(c4P);
    static const int ORDER[7] = {3, 2, 4, 1, 5, 0, 6};
    int pick = -1;
    for (int c = 0; c < 7 && pick < 0; c++)
      if (c4CanPlay(c4P, c) && c4WinsWith(c4P, c)) pick = c;
    for (int i = 0; i < 7 && pick < 0; i++)
      if (nl & c4Col(ORDER[i])) pick = ORDER[i];
    for (int i = 0; i < 7 && pick < 0; i++)
      if (c4CanPlay(c4P, ORDER[i])) pick = ORDER[i];
    c4Result = pick;
    c4Busy = c4Done = true;
    return;
  }
  c4Abort = false;
  c4Done = false;
  c4Busy = true;
  c4ThinkAt = millis();
  c4Deadline = millis() + C4_THINK_MS / 2;  // önce kesin çözüm yarı sürede
  c4Deadline2 = millis() + C4_THINK_MS;
#ifdef HOST
  c4Deadline = c4Deadline2 = 0;
#endif
  c4Pid = memAsk(MJ_GAME, C4_STACK, C4_STACK, nullptr) ? kSpawn("dört taş", c4Proc, C4_STACK, true) : -1;
  if (c4Pid < 0) c4Proc(nullptr);
}

static int c4Fill(int c) {  // sütundaki taş sayısı
  int r = 0;
  while (r < 6 && c4Cell[c][r]) r++;
  return r;
}
static void c4StartDrop(int col, int who) {
  c4AnimCol = (int8_t)col;
  c4AnimTo = (int8_t)c4Fill(col);
  c4AnimRow = 5;
  c4AnimWho = (int8_t)who;
  c4AnimAt = millis();
  c4DrawHover();
  c4DrawSlot(col, 5);
}
static uint64_t c4FindFour(uint64_t pos) {
  uint64_t m = 0;
  static const int D[4] = {1, 7, 6, 8};
  for (int d : D) {
    uint64_t t = pos & (pos >> d) & (pos >> 2 * d) & (pos >> 3 * d);
    for (int k = 0; k < 4; k++) m |= t << (k * d);
  }
  return m;
}
static void c4Finish(int result) {
  c4Over = (uint8_t)result;
  zkPut("c4", result == 1 ? "w" : result == 2 ? "l" : "d", zkGet("c4", result == 1 ? "w" : result == 2 ? "l" : "d") + 1);
  if (result == 1) sysBeep(2);
}
static void c4Commit() {  // düşen taşı tahtaya yaz, bitişi denetle (çizmeden)
  int col = c4AnimCol, who = c4AnimWho;
  c4Cell[col][c4AnimTo] = (uint8_t)who;
  c4AnimCol = -1;
  bool win = c4WinsWith(c4P, col);
  c4Play(c4P, col);
  c4Hist[c4N++] = (uint8_t)col;
  if (win) {
    uint64_t pos = 0;  // kazananın taşları
    for (int c = 0; c < 7; c++)
      for (int r = 0; r < 6; r++)
        if (c4Cell[c][r] == who) pos |= 1ULL << (c * 7 + r);
    c4WinMask = c4FindFour(pos);
    c4Finish(who == 1 ? 1 : 2);
  } else if (c4N == 42) c4Finish(3);
}
static void c4Land() {  // taş yerine oturdu
  c4Commit();
  c4DrawBoard();
  c4DrawPanel();
  c4Think();
  if (c4Busy) c4DrawPanel();
}

static void c4New() {
  c4Cancel();
  memset(c4Cell, 0, sizeof c4Cell);
  c4P = C4Pos{0, 0, 0};
  c4N = 0;
  c4Over = 0;
  c4WinMask = 0;
  c4AnimCol = -1;
  c4Said = 9;
  c4FromBook = false;
  c4Hover = 3;
  if (c4E.tt) memset(c4E.tt, 0, c4E.ttN * sizeof(C4Engine::Ent));
  if (c4S.tt) c4S.ttClear();
}
static void c4Undo() {  // son hamleni (ve DAXEN'in cevabını) geri al
  int back = c4UndoCount();
  if (!back) return;
  c4N -= back;
  memset(c4Cell, 0, sizeof c4Cell);
  c4P = C4Pos{0, 0, 0};
  for (int i = 0; i < c4N; i++) {
    int c = c4Hist[i];
    c4Cell[c][c4Fill(c)] = (uint8_t)(((i & 1) == 0) == (c4DaxFirst != 0) ? 2 : 1);
    c4Play(c4P, c);
  }
  c4Over = 0;
  c4WinMask = 0;
  c4Said = 9;
}

static void c4Tap(int x, int y) {
  if (y < HDR_H) {
    if (headerHit(x, y) == 0)
      menu("Dört Taş", {"DAXEN başlasın", "Sen başla"}, [](int c) {
        if (c >= 0) {
          c4DaxFirst = c == 0;
          c4New();
          c4Think();
        }
        c4Draw(true);
      });
    return;
  }
  if (x >= C4_PX - 4) {
    if (y >= SCR_H - 34) {
      c4New();
      c4Think();
      c4Draw(false);
    } else if (y >= SCR_H - 66) {
      if (!c4UndoCount()) return;
      c4Undo();
      c4Draw(false);
      c4Think();
    }
    return;
  }
  int c = (x - C4_X) / C4_CS;
  if (x < C4_X || c > 6 || !c4MyTurn() || c4Busy || c4AnimCol >= 0) return;
  if (!c4CanPlay(c4P, c)) {
    toast("Sütun dolu");
    return;
  }
  c4Hover = (int8_t)c;
  c4StartDrop(c, 1);
}
static bool c4Raw(uint8_t ev, int x, int y) {  // sürüklerken taş sütunun üstünde gezer
  if (y < HDR_H || x >= C4_PX - 4 || !c4MyTurn() || c4Busy || c4AnimCol >= 0) return false;
  if (ev == TE_DOWN || ev == TE_MOVE) {
    int c = constrain((x - C4_X) / C4_CS, 0, 6);
    if (c != c4Hover) {
      c4Hover = (int8_t)c;
      c4DrawHover();
    }
    return false;  // dokunma yine normal "tap" olarak gelir
  }
  return false;
}

static void c4Tick() {
  if (c4AnimCol >= 0) {
    if (millis() - c4AnimAt >= 28) {
      c4AnimAt = millis();
      if (c4AnimRow > c4AnimTo) {
        int prev = c4AnimRow--;
        c4DrawSlot(c4AnimCol, prev);
        c4DrawSlot(c4AnimCol, c4AnimRow);
      } else c4Land();
    }
    return;
  }
  if (c4Busy && c4Done) {
    // kitaptan gelen hamle de en az biraz "düşünür" gibi beklesin
    if (millis() - c4ThinkAt < 350) return;
    c4Busy = false;
    c4Done = false;
    int col = c4Result;
    if (!c4FromBook) {
      if (c4Exact) c4Said = (int8_t)(c4Score > 0 ? 1 : c4Score == 0 ? 0 : -1);
      else if (c4Said != 1) c4Said = 9;
    }
    if (col >= 0 && c4CanPlay(c4P, col)) c4StartDrop(col, 2);
    c4DrawPanel();
    return;
  }
  static uint32_t last = 0;
  if (c4Busy && millis() - last > 400) {
    last = millis();
    c4DrawStatus();
  }
}

static void c4Open() {
  if (c4N == 0 && !c4Over) {
    c4New();
    c4Think();
  } else c4Think();  // dönüşte sıra DAXEN'deyse yeniden düşünür
}
static void c4Close() {
  c4Cancel();
  if (c4AnimCol >= 0) c4Commit();  // düşmekte olan taş kaybolmasın
  c4MemFree();
}

static const App APP_C4 = {"Dört Taş", "Dört Taş", I_C4, c4Open, c4Draw, c4Tap, nullptr, nullptr, c4Raw, c4Tick, nullptr, c4Close};
