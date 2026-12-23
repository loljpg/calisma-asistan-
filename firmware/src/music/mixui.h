#pragma once
// Müzik oturumu · Masa: ekolayzır (canlı tayfın üstünde eğri), efektler ve hız, süzgeç alanı.
#include "mixer.h"

static uint8_t mxPage = 0;  // 0 ekolayzır, 1 efekt, 2 süzgeç
static int mxBand = -1;     // parmağın tuttuğu bant
static bool mxPad = false;  // parmak süzgeç alanında
static int mxPx = 160, mxPy = 135;
static uint32_t mxAt = 0;
static float mxCurve[SV_W / 8 + 1];  // eğri (dB), her 8 pikselde

static const int MX_TOP = 30, MX_MID = 106, MX_DB = 6, MX_BOT = 196, MX_PRE_Y = 202;
static int mxBandX(int i) { return 32 + i * 64; }

static void mxTabs(const char* const* names, int n, int sel, int w = 236) {  // üst çubuk: geri, sekmeler, saat
  btnClear();
  fillBg(0, 0, SCR_W, HDR_H);
  drawIcon(I_BACK, 4, 5, 20, C_TEXT, C_BG);
  segmented(38, 3, w, 23, names, n, sel);
  if (w <= 236) text(clockStr(), 314, 15, F_XS, C_TEXT3, C_BG, MR_DATUM);
}

static void mxCalcCurve() {
  FxCoef c = fxMake(fxSet, 1, 0, 0, false);
  for (int k = 0; k <= SV_W / 8; k++) {
    float p = (k * 8 - 32) / 64.f;
    int i = constrain((int)floorf(p), 0, EQ_N - 2);
    float hz = constrain(EQ_HZ[i] * powf(EQ_HZ[i + 1] / EQ_HZ[i], p - i), 20.f, 20000.f), db = 0;
    for (int b = 0; b < EQ_N; b++)
      if (c.eqMask >> b & 1) db += fxBiquadDb(c.eq[b], hz);
    mxCurve[k] = db;
  }
}
static int mxPresetOf() {
  for (int p = 0; p < EQ_PRESET_N; p++)
    if (!memcmp(EQ_PRESETS[p].g, fxSet.eq, sizeof fxSet.eq)) return p;
  return -1;
}
static void mxBars(int base, int h, float k) {  // canlı tayf, arkada
  uint16_t c = mix565(C_BG, svC1, k), t = mix565(C_BG, svC1, k * 2);
  for (int b = 0; b < SC_BANDS; b++) {
    int v = (int)(sig.band[b] * h), p = (int)(sig.peak[b] * h);
    bdRect(4 + b * 13, base - v, 11, v, c);
    bdRect(4 + b * 13, base - p - 2, 11, 2, t);
  }
}
static void mxPaintEq() {
  uint16_t grid = mix565(C_BG, C_LINE, 0.55f), fill = svC1;
  bdPaint(MX_TOP, MX_BOT, C_BG, [&]() {
    mxBars(MX_BOT - 18, 140, 0.17f);
    for (int g = -10; g <= 10; g += 5) bdRect(0, MX_MID - g * MX_DB, SV_W, 1, g ? grid : C_LINE);
    for (int y = bd.y0; y < bd.y0 + bd.n; y++) {  // eğrinin altı
      uint16_t* d = bdRow(y);
      for (int x = 0; x < SV_W; x++) {
        float v = mxCurve[x >> 3] + (mxCurve[(x >> 3) + 1] - mxCurve[x >> 3]) * (x & 7) * 0.125f, yc = MX_MID - v * MX_DB;
        if ((y >= yc && y < MX_MID) || (y < yc && y >= MX_MID)) d[x] = svMix(d[x], fill, 7);
      }
    }
    for (int k = 0; k < SV_W / 8; k++)
      bdSeg(k * 8, MX_MID - mxCurve[k] * MX_DB, k * 8 + 8, MX_MID - mxCurve[k + 1] * MX_DB, 1.2f, svC1);
    for (int i = 0; i < EQ_N; i++) {
      int x = mxBandX(i), y = MX_MID - fxSet.eq[i] * MX_DB;
      bdRound(x - 2, MX_MID - 62, 4, 124, 2, mxBand == i ? C_LINE : C_SURF);
      bdRect(x - 1, std::min(y, MX_MID), 2, abs(y - MX_MID), svC1);
      bdDisc(x, y, mxBand == i ? 12 : 9, C_BG);
      bdDisc(x, y, mxBand == i ? 10 : 7, fxSet.eq[i] || mxBand == i ? svC1 : C_TEXT2);
      if (fxSet.eq[i] || mxBand == i) {
        String v = (fxSet.eq[i] > 0 ? "+" : "") + String(fxSet.eq[i]);
        bdText(v, i == EQ_N - 1 ? x - 14 : x + 14, y - 7, F_XS, C_TEXT, i == EQ_N - 1 ? TR_DATUM : TL_DATUM);
      }
      bdText(EQ_NAME[i], x, MX_BOT - 8, F_XS, C_TEXT3, MC_DATUM);
    }
  });
}
static void mxDrawPresets() {
  int cur = mxPresetOf(), w = 50;
  for (int p = 0; p < EQ_PRESET_N; p++) {
    int x = 7 + p * 52;
    bool on = p == cur;
    fillBg(x, MX_PRE_Y, w, 32);
    panel(x, MX_PRE_Y, w, 32, on ? C_ACCBG : C_SURF, on ? C_ACC : C_LINE);
    text(EQ_PRESETS[p].name, x + w / 2, MX_PRE_Y + 16, F_XS, on ? C_TEXT : C_TEXT2, on ? C_ACCBG : C_SURF, MC_DATUM);
  }
}

// Efekt sayfası: 2 × 3 kart, altta hız
struct MxFx {
  const char* name;
  const char* sub;
  bool FxSet::*on;
};
static const MxFx MX_FX[6] = {
    {"8D", "Ses çevrende döner", &FxSet::orbit},         {"Karaoke", "Vokali kısar", &FxSet::karaoke},
    {"Yankı", "Salon gibi", &FxSet::room},               {"Geniş", "Sahneyi açar", &FxSet::wide},
    {"Rahat", "Kulağı yormaz", &FxSet::relax},   {"Eşitle", "Şarkılar eşit yüksek", &FxSet::level},
};
static const uint8_t MX_SPD[SPD_COUNT] = {SPD_SLOW, SPD_CHILL, SPD_NORMAL, SPD_FAST, SPD_NIGHT};
static void mxDrawFx() {
  fillBg(0, MX_TOP, SCR_W, SCR_H - MX_TOP);
  for (int i = 0; i < 6; i++) {
    int x = 6 + (i % 2) * 156, y = 35 + (i / 2) * 49;
    bool on = fxSet.*MX_FX[i].on;
    uint16_t bg = on ? C_ACCBG : C_SURF;
    panel(x, y, 152, 44, bg, on ? C_ACC : C_LINE);
    text(MX_FX[i].name, x + 10, y + 5, F_MD, on ? C_TEXT : C_TEXT2, bg);
    text(fit(MX_FX[i].sub, F_XS, 134), x + 10, y + 27, F_XS, on ? C_TEXT2 : C_TEXT3, bg);
    tft.fillCircle(x + 138, y + 14, 4, on ? svC1 : C_LINE);
  }
  text("Hız", 10, 183, F_XS, C_TEXT3, C_BG);
  text(fxSet.speed ? "×" + String(SPD_MUL[fxSet.speed], 2) : String("normal"), 310, 183, F_XS, fxSet.speed ? C_ACC : C_TEXT3, C_BG, TR_DATUM);
  for (int k = 0; k < SPD_COUNT; k++) {
    int x = 6 + k * 62;
    bool on = fxSet.speed == MX_SPD[k];
    panel(x, 200, 59, 34, on ? C_ACCBG : C_SURF, on ? C_ACC : C_LINE);
    text(SPD_NAME[MX_SPD[k]], x + 30, 217, F_XS, on ? C_TEXT : C_TEXT2, on ? C_ACCBG : C_SURF, MC_DATUM);
  }
}

static void mxPaintPad() {
  float px = constrain((mxPx - 160) / 150.f, -1.f, 1.f);
  uint16_t a = mix565(C_BG, svC1, 0.34f), b = mix565(C_BG, svC2, 0.34f);
  bdPaint(MX_TOP, SCR_H, C_BG, [&]() {
    for (int y = bd.y0; y < bd.y0 + bd.n; y++) {  // solda bas rengi, sağda tiz rengi
      uint16_t* d = bdRow(y);
      for (int x = 0; x < SV_W; x += 2) {
        int k = abs(x - 160) * (SCR_H + 40 - y) / 1500 + (((x >> 1) ^ y) & 1);
        d[x] = d[x + 1] = svMix(C_BG, x < 160 ? a : b, std::min(32, k));
      }
    }
    for (int k = 0; k < SC_BANDS; k++) {
      int v = (int)(sig.band[k] * 150);
      bdRect(4 + k * 13, SCR_H - v, 11, v, mix565(svC1, svC2, k / 23.f), mxPad ? 14 : 8);
    }
    bdRect(159, MX_TOP, 2, SCR_H - MX_TOP, C_LINE, 20);
    if (mxPad) {
      bdRect(mxPx, MX_TOP, 1, SCR_H - MX_TOP, C_TEXT, 12);
      bdRect(0, mxPy, SV_W, 1, C_TEXT, 12);
      float r = 20 + sig.beat * 10;
      bdDisc(mxPx, mxPy, r + 8, px < 0 ? svC1 : svC2, 8);
      bdDisc(mxPx, mxPy, r, px < 0 ? svC1 : svC2, 18);
      bdDisc(mxPx, mxPy, 7, C_TEXT);
    } else {
      bdText("Parmağını gezdir", 160, 112, F_MD, C_TEXT, MC_DATUM);
      bdText("Sola: yalnız bas · sağa: yalnız tiz · yukarı: çınlak", 160, 136, F_XS, C_TEXT2, MC_DATUM);
    }
  });
}

static void mxDraw(bool full) {
  static const char* const T[3] = {"Ekolayzır", "Efekt", "Süzgeç"};
  if (full) mxTabs(T, 3, mxPage);
  if (mxPage == 0) {
    mxCalcCurve();
    fillBg(0, MX_BOT, SCR_W, SCR_H - MX_BOT);
    mxPaintEq();
    mxDrawPresets();
  } else if (mxPage == 1) {
    mxDrawFx();
  } else {
    mxPaintPad();
  }
}
static void mxPadSet(bool on, int x, int y) {
  mxPad = on;
  mxPx = x, mxPy = constrain(y, MX_TOP + 4, SCR_H - 6);
  fxPadX = on ? constrain((x - 160) / 150.f, -1.f, 1.f) : 0;
  fxPadY = on ? constrain((SCR_H - 20 - y) / 180.f, 0.f, 1.f) : 0;
  fxApply();
}
static bool mxRaw(uint8_t ev, int x, int y) {
  if (ev == TE_DOWN) {
    if (y < MX_TOP || (x < 14 && mxPage != 0)) return false;
    if (mxPage == 2) {
      mxPadSet(true, x, y);
      return true;
    }
    if (mxPage != 0 || y >= MX_BOT) return false;
    mxBand = constrain((x + 0) / 64, 0, EQ_N - 1);
  } else if (mxPage == 2) {
    mxPadSet(ev == TE_MOVE, x, y);
    return true;
  }
  if (mxBand >= 0) {
    int v = constrain((int)lroundf((MX_MID - y) / (float)MX_DB), -EQ_MAX, EQ_MAX);
    if (v != fxSet.eq[mxBand]) {
      fxSet.eq[mxBand] = v;
      mixChanged();
      mxCalcCurve();
    }
    if (ev == TE_UP) {
      mxBand = -1;
      mxDrawPresets();
    }
    mxPaintEq();
  }
  return true;
}
static void mxTap(int x, int y) {
  if (y < HDR_H) {
    if (x >= 38 && x < 274) {
      mxPage = segmentedHit(x, 38, 236, 3);
      mxDraw(true);
    }
    return;
  }
  if (mxPage == 0 && y >= MX_PRE_Y - 4) {
    int p = constrain((x - 6) / 52, 0, EQ_PRESET_N - 1);
    memcpy(fxSet.eq, EQ_PRESETS[p].g, sizeof fxSet.eq);
    mixChanged();
    mxCalcCurve();
    mxPaintEq();
    mxDrawPresets();
  } else if (mxPage == 1) {
    if (y >= 194) {
      fxSet.speed = MX_SPD[constrain((x - 5) / 62, 0, SPD_COUNT - 1)];
      mixChanged();
      mxDrawFx();
      return;
    }
    int i = (y - 33) / 49 * 2 + (x >= 160);
    if (y < 33 || i > 5) return;
    if (i == 2) mixRoomSet(!fxSet.room);
    else {
      fxSet.*MX_FX[i].on = !(fxSet.*MX_FX[i].on);
      mixChanged();
    }
    mxDrawFx();
  }
}
static void mxTick(uint32_t ms) {  // canlı sayfalar ~20 kare/sn
  if (mxPage == 1 || ms - mxAt < 48) return;
  if (!sig.live && !mxPad && ms - mxAt < 400) return;
  mxAt = ms;
  if (toastUntil) return;
  if (mxPage == 0) mxPaintEq();
  else mxPaintPad();
}
static void mxLeave() {
  if (mxPad) mxPadSet(false, 160, 135);
  mxBand = -1;
  if (mixDirtyAt) mixSave();
}
