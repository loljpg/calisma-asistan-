#pragma once
// Gizli Resim (nonogram): satır ve sütun başındaki sayılar, o çizgideki dolu karelerin blok
// uzunlukları. Rastgele resim üretilir; yalnızca satır satır mantıkla (tahminsiz) çözülebilenler
// verilir, bu yüzden çözüm tektir. Dokun ya da sürükle: seçili araçla (dolu / çarpı) boya.
#include "zeka.h"

static const int NN_MAX = 10;
static uint8_t nnN = 10;                 // kenar (5, 8, 10)
static uint8_t nnSol[NN_MAX * NN_MAX];   // 1 dolu
static uint8_t nnCur[NN_MAX * NN_MAX];   // 0 boş, 1 dolu, 2 çarpı
static uint8_t nnRowC[NN_MAX][6], nnColC[NN_MAX][6], nnRowK[NN_MAX], nnColK[NN_MAX];
static bool nnWon = false, nnReady = false;
static uint8_t nnTool = 1;  // 1 dolu, 2 çarpı
static int8_t nnPaint = -1;  // sürüklerken yazılan değer
static int nnHints = 0;

static int nnCell() { return nnN == 5 ? 28 : nnN == 8 ? 20 : 16; }
static int nnGX() { return 8 + 46 + (nnN == 5 ? 20 : 0); }
static int nnGY() { return HDR_H + 4 + 44 + (nnN == 5 ? 4 : 0); }

static void nnClues(const uint8_t* line, int n, uint8_t* out, uint8_t& k) {
  k = 0;
  int run = 0;
  for (int i = 0; i <= n; i++) {
    if (i < n && line[i]) run++;
    else if (run) {
      if (k < 6) out[k++] = (uint8_t)run;
      run = 0;
    }
  }
}

// Çizgi çözücü: cell 0 bilinmiyor, 1 dolu, 2 boş. Tutarlı yerleşim var mı (dinamik programlama)
static bool nnFits(const uint8_t* cell, int n, const uint8_t* cl, int k) {
  // F[j][i]: ilk j blok [0,i) içine sığar (i'den önceki kare boş ya da sınır)
  bool F[7][NN_MAX + 2];
  memset(F, 0, sizeof F);
  F[0][0] = true;
  for (int i = 1; i <= n; i++) F[0][i] = F[0][i - 1] && cell[i - 1] != 1;
  for (int j = 1; j <= k; j++) {
    int len = cl[j - 1];
    for (int i = 1; i <= n; i++) {
      bool v = F[j][i - 1] && cell[i - 1] != 1;  // i-1 boş
      int s = i - len;                            // blok s..i-1
      if (!v && s >= 0) {
        bool ok = true;
        for (int t = s; t < i && ok; t++) ok = cell[t] != 2;
        if (ok) {
          if (j == 1) v = F[0][s];
          else v = s >= 1 && cell[s - 1] != 1 && F[j - 1][s - 1];
        }
      }
      F[j][i] = v;
    }
  }
  return F[k][n];
}
// Bir çizgide kesinleşen kareler; değişiklik varsa true. Çelişkide err.
static bool nnLine(uint8_t* cell, int n, const uint8_t* cl, int k, bool& err) {
  if (!nnFits(cell, n, cl, k)) {
    err = true;
    return false;
  }
  bool ch = false;
  for (int i = 0; i < n; i++) {
    if (cell[i]) continue;
    cell[i] = 1;
    bool canF = nnFits(cell, n, cl, k);
    cell[i] = 2;
    bool canE = nnFits(cell, n, cl, k);
    cell[i] = 0;
    if (canF && !canE) {
      cell[i] = 1;
      ch = true;
    } else if (!canF && canE) {
      cell[i] = 2;
      ch = true;
    }
  }
  return ch;
}
// Yalnız çizgi mantığıyla çözülür mü
static bool nnLogicSolvable() {
  int n = nnN;
  uint8_t g[NN_MAX * NN_MAX];
  memset(g, 0, sizeof g);
  bool dirty[2][NN_MAX];
  memset(dirty, 1, sizeof dirty);
  for (int pass = 0; pass < 60; pass++) {
    bool any = false;
    for (int r = 0; r < n; r++) {
      if (!dirty[0][r]) continue;
      dirty[0][r] = false;
      uint8_t line[NN_MAX];
      memcpy(line, g + r * n, n);
      bool err = false;
      if (nnLine(line, n, nnRowC[r], nnRowK[r], err)) {
        for (int c = 0; c < n; c++)
          if (line[c] != g[r * n + c]) {
            g[r * n + c] = line[c];
            dirty[1][c] = true;
          }
        any = true;
      }
      if (err) return false;
    }
    for (int c = 0; c < n; c++) {
      if (!dirty[1][c]) continue;
      dirty[1][c] = false;
      uint8_t line[NN_MAX];
      for (int r = 0; r < n; r++) line[r] = g[r * n + c];
      bool err = false;
      if (nnLine(line, n, nnColC[c], nnColK[c], err)) {
        for (int r = 0; r < n; r++)
          if (line[r] != g[r * n + c]) {
            g[r * n + c] = line[r];
            dirty[0][r] = true;
          }
        any = true;
      }
      if (err) return false;
    }
    if (!any) break;
  }
  for (int i = 0; i < n * n; i++)
    if (!g[i]) return false;
  return true;
}

static void nnMakeClues() {
  int n = nnN;
  for (int r = 0; r < n; r++) nnClues(nnSol + r * n, n, nnRowC[r], nnRowK[r]);
  for (int c = 0; c < n; c++) {
    uint8_t line[NN_MAX];
    for (int r = 0; r < n; r++) line[r] = nnSol[r * n + c];
    nnClues(line, n, nnColC[c], nnColK[c]);
  }
}
static void nnGenerate() {
  int n = nnN;
  for (int attempt = 0; attempt < 400; attempt++) {
    int dens = 55 + (int)rnd(12);
    for (int i = 0; i < n * n; i++) nnSol[i] = rnd(100) < (uint32_t)dens;
    // Çok dağınık olmasın: yalnız kalan kareleri komşusuyla birleştir
    for (int i = 0; i < n * n; i++) {
      int r = i / n, c = i % n, nb = 0;
      if (r > 0) nb += nnSol[i - n];
      if (r < n - 1) nb += nnSol[i + n];
      if (c > 0) nb += nnSol[i - 1];
      if (c < n - 1) nb += nnSol[i + 1];
      if (nnSol[i] && !nb) nnSol[i] = 0;
    }
    nnMakeClues();
    bool tooMany = false;
    for (int i = 0; i < n; i++) tooMany |= nnRowK[i] > 4 || nnColK[i] > 4;
    if (tooMany) continue;
    if (nnLogicSolvable()) break;
  }
  memset(nnCur, 0, sizeof nnCur);
  nnWon = false;
  nnHints = 0;
  nnReady = true;
}

static void nnDrawClues() {
  int n = nnN, cs = nnCell(), gx = nnGX(), gy = nnGY();
  fillBg(0, HDR_H, gx - 1, SCR_H - HDR_H);
  fillBg(gx, HDR_H, n * cs + 1, gy - HDR_H - 1);
  for (int r = 0; r < n; r++) {
    String s;
    for (int k = 0; k < nnRowK[r]; k++) s += (k ? " " : "") + String(nnRowC[r][k]);
    if (!nnRowK[r]) s = "0";
    text(s, gx - 4, gy + r * cs + cs / 2 + 1, F_XS, C_TEXT2, C_BG, MR_DATUM);
  }
  for (int c = 0; c < n; c++) {
    int k = nnColK[c];
    if (!k) text("0", gx + c * cs + cs / 2, gy - 4, F_XS, C_TEXT2, C_BG, BC_DATUM);
    for (int i = 0; i < k; i++) text(String(nnColC[c][i]), gx + c * cs + cs / 2, gy - 4 - (k - 1 - i) * 11, F_XS, C_TEXT2, C_BG, BC_DATUM);
  }
}
static void nnDrawCell(int i) {
  int n = nnN, cs = nnCell(), x = nnGX() + (i % n) * cs, y = nnGY() + (i / n) * cs;
  uint16_t bg = C_SURF;
  tft.fillRect(x + 1, y + 1, cs - 1, cs - 1, nnCur[i] == 1 ? C_TEXT : bg);
  if (nnCur[i] == 2) {
    tft.drawLine(x + 4, y + 4, x + cs - 4, y + cs - 4, C_TEXT3);
    tft.drawLine(x + cs - 4, y + 4, x + 4, y + cs - 4, C_TEXT3);
  }
}
static void nnDrawGrid() {
  int n = nnN, cs = nnCell(), gx = nnGX(), gy = nnGY();
  for (int i = 0; i <= n; i++) {
    uint16_t c = i % 5 == 0 ? C_TEXT3 : C_LINE;
    tft.drawFastVLine(gx + i * cs, gy, n * cs + 1, c);
    tft.drawFastHLine(gx, gy + i * cs, n * cs + 1, c);
  }
  for (int i = 0; i < n * n; i++) nnDrawCell(i);
}
static void nnDrawPanel() {
  int x = 226, w = SCR_W - x - 6;
  fillBg(x - 2, HDR_H, SCR_W - x + 2, SCR_H - HDR_H);
  if (nnWon) {
    text("Çözdün!", x, HDR_H + 10, F_MD, C_ACC, C_BG);
    text(String(zkGet("nono", nnN == 5 ? "s5" : nnN == 8 ? "s8" : "s10")) + ". bulmaca", x, HDR_H + 34, F_XS, C_TEXT3, C_BG);
    button(x, SCR_H - 40, w, 32, "Yeni", B_PRIMARY);
    return;
  }
  button(x, HDR_H + 8, w, 34, "Dolu", nnTool == 1 ? B_ON : B_NORMAL);
  button(x, HDR_H + 48, w, 34, "Çarpı", nnTool == 2 ? B_ON : B_NORMAL);
  button(x, HDR_H + 98, w, 30, "İpucu", B_NORMAL);
  if (nnHints) text(String(nnHints) + " ipucu", x, HDR_H + 132, F_XS, C_TEXT3, C_BG);
  button(x, SCR_H - 40, w, 32, "Yeni", B_NORMAL);
}

static void nnDraw(bool full) {
  if (full) {
    header(nnN == 5 ? "Gizli Resim · 5×5" : nnN == 8 ? "Gizli Resim · 8×8" : "Gizli Resim · 10×10");
    headerAction(0, I_MORE);
    fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  }
  if (!nnReady) {
    text("Hazırlanıyor…", 160, 130, F_SM, C_TEXT3, C_BG, MC_DATUM);
    nnGenerate();
    fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  }
  nnDrawClues();
  nnDrawGrid();
  nnDrawPanel();
}

static bool nnCheck() {
  for (int i = 0; i < nnN * nnN; i++)
    if ((nnCur[i] == 1) != (nnSol[i] == 1)) return false;
  return true;
}
static void nnWin() {
  nnWon = true;
  const char* k = nnN == 5 ? "s5" : nnN == 8 ? "s8" : "s10";
  zkPut("nono", k, zkGet("nono", k) + 1);
  for (int i = 0; i < nnN * nnN; i++)
    if (nnCur[i] == 2) nnCur[i] = 0;
  nnDrawGrid();
  nnDrawPanel();
  sysBeep(1);
}

static int nnCellAt(int x, int y) {
  int cs = nnCell(), c = (x - nnGX()) / cs, r = (y - nnGY()) / cs;
  if (x < nnGX() || y < nnGY() || c >= nnN || r >= nnN) return -1;
  return r * nnN + c;
}
static bool nnRaw(uint8_t ev, int x, int y) {
  if (nnWon) return false;
  int i = nnCellAt(x, y);
  if (ev == TE_DOWN) {
    if (i < 0) return false;
    nnPaint = (int8_t)(nnCur[i] == nnTool ? 0 : nnTool);  // aynı araçla dokunmak siler
  } else if (ev == TE_UP) {
    nnPaint = -1;
    if (nnCheck()) nnWin();
    return true;
  }
  if (nnPaint >= 0 && i >= 0 && nnCur[i] != nnPaint) {
    nnCur[i] = (uint8_t)nnPaint;
    nnDrawCell(i);
  }
  return true;
}

static void nnNewOf(int n) {
  nnN = (uint8_t)n;
  nnReady = false;
}
static void nnTap(int x, int y) {
  if (y < HDR_H) {
    if (headerHit(x, y) == 0)
      menu("Boyut", {"5×5 (kolay)", "8×8 (orta)", "10×10 (zor)"}, [](int c) {
        if (c >= 0) nnNewOf(c == 0 ? 5 : c == 1 ? 8 : 10);
        nnDraw(true);
      });
    return;
  }
  if (x < 222) return;
  if (y >= SCR_H - 44) {
    nnReady = false;
    nnDraw(true);
  } else if (nnWon) return;
  else if (y < HDR_H + 44) nnTool = 1;
  else if (y < HDR_H + 86) nnTool = 2;
  else if (y < HDR_H + 130) {  // ipucu: yanlış ya da boş bir kareyi doğrusu yap
    int cand[NN_MAX * NN_MAX], k = 0;
    for (int i = 0; i < nnN * nnN; i++)
      if ((nnCur[i] == 1) != (nnSol[i] == 1) || (!nnCur[i] && !nnSol[i])) cand[k++] = i;
    if (k) {
      int i = cand[rnd(k)];
      nnCur[i] = nnSol[i] ? 1 : 2;
      nnHints++;
      nnDrawCell(i);
      if (nnCheck()) {
        nnWin();
        return;
      }
    }
  }
  nnDrawPanel();
}

static const App APP_NONO = {"Gizli Resim", "Gizli Resim", I_GRID, nullptr, nnDraw, nnTap, nullptr, nullptr, nnRaw, nullptr, nullptr, nullptr};
