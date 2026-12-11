#pragma once
// Hesap Kafesi: N×N tabloya 1..N sayıları; her satırda ve sütunda her sayı bir kez. Kalın çizgili
// her kafesin köşesinde bir hedef ve işlem var: kafesteki sayılar o işlemle hedefi vermeli
// (− ve ÷ iki kareliktir, büyükten küçüğe). Bulmacalar cihazda üretilir; çözücü tek çözüm
// olduğunu doğrulamadan hiçbiri verilmez.
#include "zeka.h"

static const int KF_MAX = 6;
enum : uint8_t { KF_EQ, KF_ADD, KF_SUB, KF_MUL, KF_DIV };
struct KfCage {
  uint8_t op, n;
  uint16_t target;
  uint8_t cell[4];
};
static uint8_t kfN = 4;
static uint8_t kfSol[KF_MAX * KF_MAX], kfCur[KF_MAX * KF_MAX], kfCageOf[KF_MAX * KF_MAX];
static KfCage kfCages[KF_MAX * KF_MAX];
static int kfCageN = 0;
static int8_t kfSel = -1;
static bool kfWon = false, kfReady = false;
static uint32_t kfStart = 0, kfTime = 0, kfLastSec = 0;
static int kfHints = 0;

// --- çözücü (en fazla 2 çözüm sayar) ---
static uint8_t kfG[KF_MAX * KF_MAX];
static uint8_t kfRowM[KF_MAX], kfColM[KF_MAX];
static uint32_t kfNodes = 0;
static const uint32_t KF_NODE_CAP = 300000;

static bool kfCageOk(const KfCage& c, int N) {  // kısmi doluluk tutarlı mı
  int filled = 0, sum = 0, mx = 0, mn = 99;
  uint32_t prod = 1;
  for (int i = 0; i < c.n; i++) {
    int v = kfG[c.cell[i]];
    if (!v) continue;
    filled++;
    sum += v;
    prod *= v;
    mx = std::max(mx, v);
    mn = std::min(mn, v);
  }
  int left = c.n - filled;
  switch (c.op) {
    case KF_EQ: return !filled || sum == c.target;
    case KF_ADD: return sum + left <= c.target && sum + left * N >= c.target;
    case KF_MUL: {
      if (c.target % prod) return false;
      if (!left) return prod == c.target;
      uint32_t rest = c.target / prod, cap = 1;
      for (int i = 0; i < left; i++) cap *= N;
      return rest <= cap;
    }
    case KF_SUB:
      if (filled < 2) return !filled || mx + c.target <= N || mn - (int)c.target >= 1;
      return mx - mn == c.target;
    case KF_DIV:
      if (filled < 2) return !filled || mx * c.target <= (uint32_t)N || mn % c.target == 0;
      return mx == mn * c.target;
  }
  return false;
}
static int kfSolve(int N, int limit) {
  if (++kfNodes > KF_NODE_CAP) return limit;  // çok uzun: "tek değil" say
  int best = -1, bestCnt = 99;
  uint8_t bestMask = 0;
  for (int i = 0; i < N * N; i++) {
    if (kfG[i]) continue;
    uint8_t m = (uint8_t)~(kfRowM[i / N] | kfColM[i % N]), ok = 0;
    int cnt = 0;
    for (int d = 1; d <= N; d++)
      if (m >> d & 1) {
        kfG[i] = (uint8_t)d;
        if (kfCageOk(kfCages[kfCageOf[i]], N)) ok |= 1 << d, cnt++;
        kfG[i] = 0;
      }
    if (cnt < bestCnt) {
      best = i;
      bestCnt = cnt;
      bestMask = ok;
      if (!cnt) return 0;
    }
  }
  if (best < 0) return 1;
  int found = 0, r = best / N, c = best % N;
  for (int d = 1; d <= N && found < limit; d++) {
    if (!(bestMask >> d & 1)) continue;
    kfG[best] = (uint8_t)d;
    kfRowM[r] |= 1 << d;
    kfColM[c] |= 1 << d;
    found += kfSolve(N, limit - found);
    kfRowM[r] &= ~(1 << d);
    kfColM[c] &= ~(1 << d);
    kfG[best] = 0;
  }
  return found;
}
static int kfCount(int N) {
  memset(kfG, 0, sizeof kfG);
  memset(kfRowM, 0, sizeof kfRowM);
  memset(kfColM, 0, sizeof kfColM);
  kfNodes = 0;
  return kfSolve(N, 2);
}

// --- üretici ---
static void kfLatin(int N) {
  uint8_t perm[KF_MAX], rows[KF_MAX], cols[KF_MAX];
  for (int i = 0; i < N; i++) perm[i] = rows[i] = cols[i] = (uint8_t)i;
  for (int i = N - 1; i > 0; i--) {
    std::swap(perm[i], perm[rnd(i + 1)]);
    std::swap(rows[i], rows[rnd(i + 1)]);
    std::swap(cols[i], cols[rnd(i + 1)]);
  }
  for (int r = 0; r < N; r++)
    for (int c = 0; c < N; c++) kfSol[r * N + c] = (uint8_t)(perm[(rows[r] + cols[c]) % N] + 1);
}
static void kfCages_(int N) {
  memset(kfCageOf, 0xFF, sizeof kfCageOf);
  kfCageN = 0;
  int singles = 0;
  for (int i = 0; i < N * N; i++) {
    if (kfCageOf[i] != 0xFF) continue;
    int want = 2 + (int)rnd(N >= 6 ? 3 : 2);  // 2..3 (6×6'da 2..4)
    if (rnd(10) == 0 && singles < N / 2) want = 1;
    KfCage& c = kfCages[kfCageN];
    c.n = 0;
    c.cell[c.n++] = (uint8_t)i;
    kfCageOf[i] = (uint8_t)kfCageN;
    while (c.n < want) {  // kafese bitişik boş kare ekle
      uint8_t opts[16];
      int k = 0;
      for (int j = 0; j < c.n; j++) {
        int x = c.cell[j], r = x / N, cc = x % N;
        if (cc < N - 1 && kfCageOf[x + 1] == 0xFF) opts[k++] = (uint8_t)(x + 1);
        if (r < N - 1 && kfCageOf[x + N] == 0xFF) opts[k++] = (uint8_t)(x + N);
        if (cc > 0 && kfCageOf[x - 1] == 0xFF) opts[k++] = (uint8_t)(x - 1);
      }
      if (!k) break;
      int x = opts[rnd(k)];
      c.cell[c.n++] = (uint8_t)x;
      kfCageOf[x] = (uint8_t)kfCageN;
    }
    if (c.n == 1) singles++;
    kfCageN++;
  }
  for (int k = 0; k < kfCageN; k++) {
    KfCage& c = kfCages[k];
    int v[4];
    for (int i = 0; i < c.n; i++) v[i] = kfSol[c.cell[i]];
    if (c.n == 1) {
      c.op = KF_EQ;
      c.target = (uint16_t)v[0];
    } else if (c.n == 2) {
      int a = std::max(v[0], v[1]), b = std::min(v[0], v[1]);
      int pick = (int)rnd(4);
      if (a % b == 0 && pick < 2) c.op = KF_DIV, c.target = (uint16_t)(a / b);
      else if (pick < 3) c.op = KF_SUB, c.target = (uint16_t)(a - b);
      else if (rnd(2)) c.op = KF_ADD, c.target = (uint16_t)(a + b);
      else c.op = KF_MUL, c.target = (uint16_t)(a * b);
    } else {
      int s = 0, p = 1;
      for (int i = 0; i < c.n; i++) s += v[i], p *= v[i];
      if (rnd(2) && p <= 999) c.op = KF_MUL, c.target = (uint16_t)p;
      else c.op = KF_ADD, c.target = (uint16_t)s;
    }
    // 6×6'da üç basamaklı etiket kareye sığmaz: sağdaki kare de kafesteyse taşabilir, değilse toplama
    int h = 99;
    for (int i = 0; i < c.n; i++) h = std::min(h, (int)c.cell[i]);
    bool roomRight = h % N < N - 1 && kfCageOf[h + 1] == k;
    if (N >= 6 && c.target >= 100 && !roomRight) {
      int s = 0;
      for (int i = 0; i < c.n; i++) s += v[i];
      c.op = KF_ADD;
      c.target = (uint16_t)s;
    }
  }
}
static bool kfGenerate(int N) {
  for (int attempt = 0; attempt < 200; attempt++) {
    kfLatin(N);
    kfCages_(N);
    if (kfCount(N) == 1) return true;
  }
  return false;
}

static void kfNew() {
  kfN = (uint8_t)std::max(4, std::min(6, (int)kfN));
  if (!kfGenerate(kfN)) kfN = 4, kfGenerate(4);
  memset(kfCur, 0, sizeof kfCur);
  kfSel = 0;
  kfWon = false;
  kfHints = 0;
  kfStart = millis();
  kfTime = 0;
  kfReady = true;
}

// --- çizim ---
static int kfCs() { return kfN == 4 ? 48 : kfN == 5 ? 40 : 34; }
static int kfGX() { return 6 + (204 - kfN * kfCs()) / 2; }
static int kfGY() { return HDR_H + 4; }
static const int KF_PX = 222, KF_KW = 32, KF_KH = 34;

static const char* kfOpStr(uint8_t op) { return op == KF_ADD ? "+" : op == KF_SUB ? "−" : op == KF_MUL ? "×" : op == KF_DIV ? "÷" : ""; }
static int kfCageHead(int k) {
  int m = 99;
  for (int i = 0; i < kfCages[k].n; i++) m = std::min(m, (int)kfCages[k].cell[i]);
  return m;
}
static bool kfCageWrong(int k) {
  const KfCage& c = kfCages[k];
  for (int i = 0; i < c.n; i++) {
    if (!kfCur[c.cell[i]]) return false;
    kfG[c.cell[i]] = kfCur[c.cell[i]];
  }
  bool ok = kfCageOk(c, kfN);
  for (int i = 0; i < c.n; i++) kfG[c.cell[i]] = 0;
  return !ok;
}
static bool kfConflict(int i) {
  int N = kfN, v = kfCur[i], r = i / N, c = i % N;
  if (!v) return false;
  for (int j = 0; j < N; j++) {
    if (j != c && kfCur[r * N + j] == v) return true;
    if (j != r && kfCur[j * N + c] == v) return true;
  }
  return false;
}
static void kfDrawCell(int i) {
  int N = kfN, cs = kfCs(), x = kfGX() + (i % N) * cs, y = kfGY() + (i / N) * cs;
  bool sel = i == kfSel && !kfWon;
  uint16_t bg = sel ? C_ACCBG : C_SURF;
  tft.fillRect(x + 1, y + 1, cs - 1, cs - 1, bg);
  int k = kfCageOf[i];
  if (kfCageHead(k) == i) {
    const KfCage& c = kfCages[k];
    String lab = String(c.target) + kfOpStr(c.op);
    text(lab, x + 3, y + 2, F_XS, kfCageWrong(k) ? rgbn(0xE0, 0x60, 0x50) : C_TEXT2, bg);
  }
  if (kfCur[i]) {
    uint16_t fg = kfConflict(i) ? rgbn(0xE8, 0x60, 0x50) : C_TEXT;
    text(String(kfCur[i]), x + cs / 2, y + cs / 2 + (cs >= 40 ? 5 : 6), cs >= 40 ? F_LG : F_MD, fg, bg, MC_DATUM);
  }
}
static void kfDrawGrid() {
  int N = kfN, cs = kfCs(), gx = kfGX(), gy = kfGY();
  tft.drawRect(gx, gy, N * cs + 1, N * cs + 1, C_LINE);
  for (int i = 0; i < N * N; i++) kfDrawCell(i);
  // ince çizgiler, sonra kafes sınırları kalın
  for (int r = 0; r < N; r++)
    for (int c = 0; c < N; c++) {
      int i = r * N + c, x = gx + c * cs, y = gy + r * cs;
      bool rb = c == N - 1 || kfCageOf[i] != kfCageOf[i + 1];
      bool bb = r == N - 1 || kfCageOf[i] != kfCageOf[i + N];
      tft.drawFastVLine(x + cs, y, cs + 1, rb ? C_TEXT2 : C_LINE);
      if (rb) tft.drawFastVLine(x + cs - 1, y, cs + 1, C_TEXT2);
      tft.drawFastHLine(x, y + cs, cs + 1, bb ? C_TEXT2 : C_LINE);
      if (bb) tft.drawFastHLine(x, y + cs - 1, cs + 1, C_TEXT2);
      if (c == 0) tft.drawFastVLine(x, y, cs + 1, C_TEXT2), tft.drawFastVLine(x + 1, y, cs + 1, C_TEXT2);
      if (r == 0) tft.drawFastHLine(x, y, cs + 1, C_TEXT2), tft.drawFastHLine(x, y + 1, cs + 1, C_TEXT2);
    }
}
static const char* const KF_KEYS[9] = {"1", "2", "3", "4", "5", "6", "", "Sil", ""};
static void kfDrawTime() {
  uint32_t s = (kfWon ? kfTime : millis() - kfStart) / 1000;
  char b[12];
  snprintf(b, sizeof b, "%u:%02u", (unsigned)(s / 60), (unsigned)(s % 60));
  fillBg(KF_PX, HDR_H + 2, SCR_W - KF_PX, 18);
  text(b, KF_PX + 2, HDR_H + 4, F_SM, kfWon ? C_ACC : C_TEXT2, C_BG);
}
static void kfDrawPanel() {
  fillBg(KF_PX - 4, HDR_H + 20, SCR_W - KF_PX + 4, SCR_H - HDR_H - 20);
  kfDrawTime();
  int w = SCR_W - KF_PX - 4;
  if (kfWon) {
    text("Çözdün!", KF_PX + 2, HDR_H + 30, F_MD, C_ACC, C_BG);
    char k[4] = {'t', (char)('0' + kfN), 0, 0};
    uint32_t b = zkGet("kafes", k);
    if (b) {
      char s[32];
      snprintf(s, sizeof s, "En iyi %u:%02u", (unsigned)(b / 60), (unsigned)(b % 60));
      text(s, KF_PX + 2, HDR_H + 54, F_XS, C_TEXT3, C_BG);
    }
    if (kfHints) text(String(kfHints) + " ipucuyla", KF_PX + 2, HDR_H + 70, F_XS, C_TEXT3, C_BG);
    button(KF_PX, SCR_H - 40, w, 32, "Yeni", B_PRIMARY);
    return;
  }
  const char* keys[9];
  for (int i = 0; i < 9; i++) keys[i] = (i < 6 && i >= kfN) ? "" : KF_KEYS[i];
  zkPadDraw(KF_PX, HDR_H + 24, KF_KW, KF_KH, keys, 9);
  button(KF_PX, SCR_H - 40, w, 32, "İpucu", B_NORMAL);
}
static void kfDraw(bool full) {
  if (full) {
    char t[40];
    snprintf(t, sizeof t, "Hesap Kafesi · %d×%d", kfN, kfN);
    header(t);
    headerAction(0, I_MORE);
    fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  }
  if (!kfReady) {
    text("Hazırlanıyor…", 160, 130, F_SM, C_TEXT3, C_BG, MC_DATUM);
    kfNew();
    fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  }
  kfDrawGrid();
  kfDrawPanel();
}

static void kfCheckWin() {
  for (int i = 0; i < kfN * kfN; i++)
    if (kfCur[i] != kfSol[i]) return;
  kfWon = true;
  kfTime = millis() - kfStart;
  char k[4] = {'t', (char)('0' + kfN), 0, 0};
  uint32_t s = kfTime / 1000, b = zkGet("kafes", k);
  if (!kfHints && (!b || s < b)) zkPut("kafes", k, std::max<uint32_t>(1, s));
  kfDrawGrid();
  kfDrawPanel();
  sysBeep(1);
}
static void kfSet(int v) {
  if (kfSel < 0 || kfWon) return;
  kfCur[kfSel] = (uint8_t)v;
  kfDrawGrid();  // çakışma renkleri ve kafes etiketleri değişebilir; kalın çizgiler de yenilenir
  kfCheckWin();
}
static void kfTap(int x, int y) {
  if (y < HDR_H) {
    if (headerHit(x, y) == 0)
      menu("Boyut", {"4×4", "5×5", "6×6"}, [](int c) {
        if (c >= 0) kfN = (uint8_t)(4 + c), kfReady = false;
        kfDraw(true);
      });
    return;
  }
  int N = kfN, cs = kfCs(), gx = kfGX(), gy = kfGY();
  if (x >= gx && y >= gy && x < gx + N * cs && y < gy + N * cs) {
    kfSel = (int8_t)(((y - gy) / cs) * N + (x - gx) / cs);
    kfDrawGrid();
    return;
  }
  if (x < KF_PX - 2) return;
  if (y >= SCR_H - 44) {
    if (kfWon) {
      kfReady = false;
      kfDraw(true);
      return;
    }
    // ipucu: seçili kare boş ya da yanlışsa onu, değilse rastgele bir yanlışı düzelt
    int t = (kfSel >= 0 && kfCur[kfSel] != kfSol[kfSel]) ? kfSel : -1;
    if (t < 0) {
      int cand[KF_MAX * KF_MAX], k = 0;
      for (int i = 0; i < N * N; i++)
        if (kfCur[i] != kfSol[i]) cand[k++] = i;
      if (k) t = cand[rnd(k)];
    }
    if (t >= 0) {
      kfHints++;
      kfSel = (int8_t)t;
      kfSet(kfSol[t]);
      if (!kfWon) kfDrawPanel();
    }
    return;
  }
  if (kfWon) return;
  int k = zkPadHit(x, y, KF_PX, HDR_H + 24, KF_KW, KF_KH, 9);
  if (k >= 0 && k < N) kfSet(k + 1);
  else if (k == 7) kfSet(0);
}
static void kfTick() {
  if (kfWon || !kfReady) return;
  uint32_t s = (millis() - kfStart) / 1000;
  if (s != kfLastSec) {
    kfLastSec = s;
    kfDrawTime();
  }
}

static const App APP_KAFES = {"Hesap Kafesi", "Kafes", I_TILES, nullptr, kfDraw, kfTap, nullptr, nullptr, nullptr, kfTick, nullptr, nullptr};
