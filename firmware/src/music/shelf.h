#pragma once
// Müzik oturumu · Raf: kapaklı, parmakla kayan şarkı listesi. Sağdaki harf şeridinde gezdirince o harfe gider.
// Kapaklar 24×24 (360 bayt), yedisi sahnenin boştaki belleğinde (svMem) durur; kayma yavaşlayınca gelir.
#include "mixui.h"

static const int RF_ROW = 36, RF_TOP = 30, RF_N = 7, RF_CV = 24, RF_CLEN = RF_CV * RF_CV / 2 + 72;
static_assert(RF_N * RF_CLEN <= sizeof svMem, "raf kapakları svMem'e sığmalı");
enum : uint8_t { RF_ALL, RF_DIRS = PL_SETS + 1 };  // 1..3: favoriler, odak, mola listeleri
static uint8_t rfTab = 0;
static float rfY = 0, rfV = 0;
static bool rfDirty = true, rfRail = false, rfDrag = false;
static int rfRailRow = -1, rfLastY = 0, rfDownY = 0, rfDownX = 0;
static uint32_t rfMoveAt = 0, rfAt = 0;
static bool rfMoved = false;
struct RfSlot {
  int row = -1, track = -1;
  bool cover = false;
  String a, b;
};
static RfSlot rfSlot[RF_N];

static bool rfSet() { return rfTab > RF_ALL && rfTab < RF_DIRS; }  // listelerden biri açık
static int rfCount() { return rfSet() ? (int)plSets[rfTab - 1].size() : rfTab == RF_DIRS ? (int)plDirAt.size() : plCount(); }
static int rfTrack(int r) { return rfSet() ? plSets[rfTab - 1][r] : rfTab == RF_DIRS ? plDirAt[r] : r; }
static float rfMax() { return std::max(0.f, (float)rfCount() * RF_ROW - (SCR_H - RF_TOP)); }
static void rfForget() {
  for (auto& s : rfSlot) s = RfSlot();
  rfDirty = true;
}
static uint8_t* rfCover(int slot) { return svMem + slot * RF_CLEN; }

static void rfSplit(const String& n, String& title, String& artist) {  // "Sanatçı - Şarkı"
  int d = n.indexOf(" - ");
  title = d > 0 ? n.substring(d + 3) : n;
  artist = d > 0 ? n.substring(0, d) : String();
}
static RfSlot& rfRow(int r) {  // satırın yazıları (yer değiştirdiyse yeniden okunur)
  RfSlot& s = rfSlot[r % RF_N];
  if (s.row == r) return s;
  s.row = r;
  s.track = rfTrack(r);
  s.cover = false;
  if (rfTab == RF_DIRS) {
    s.a = fit(plFolderOf(s.track), F_MD, 236);
    s.b = "";
    return s;
  }
  String t, a;
  rfSplit(plTrackName(s.track), t, a);
  if (!a.length()) a = plFolderOf(s.track);
  s.a = fit(plShortTitle(t), F_SM, 216);
  s.b = fit(a, F_XS, 216);
  return s;
}
// 64×64 kapaktan 24×24'lük: parlaklık 4 bit, renk 6×6
static void rfShrink(const uint8_t* t, uint8_t* o) {
  for (int v = 0; v < RF_CV; v++)
    for (int u = 0; u < RF_CV; u++) {
      int su = u * 8 / 3, sv = v * 8 / 3, s = 0;
      for (int k = 0; k < 4; k++) {
        int i = (sv + (k >> 1)) * CV_N + su + (k & 1);
        s += i & 1 ? t[i >> 1] & 15 : t[i >> 1] >> 4;
      }
      int i = v * RF_CV + u;
      uint8_t q = (uint8_t)((s + 2) >> 2);
      o[i >> 1] = i & 1 ? (o[i >> 1] & 0xF0) | q : (o[i >> 1] & 15) | q << 4;
    }
  for (int j = 0; j < 36; j++) {
    int k = ((j / 6) * 16 / 6 + 1) * 16 + (j % 6) * 16 / 6 + 1;
    o[288 + j] = t[2048 + k];
    o[324 + j] = t[2304 + k];
  }
}
static uint16_t rfPix(const uint8_t* t, int u, int v) {
  int i = v * RF_CV + u, y = (i & 1 ? t[i >> 1] & 15 : t[i >> 1] >> 4) * 17, j = (v >> 2) * 6 + (u >> 2);
  int cb = t[288 + j] - 128, cr = t[324 + j] - 128;
  int r = y + (cr * 359 >> 8), g = y - ((cb * 88 + cr * 183) >> 8), b = y + (cb * 454 >> 8);
  return rgbn(constrain(r, 0, 255), constrain(g, 0, 255), constrain(b, 0, 255));
}

// Harf şeridi: listedeki harfler (sırayla), her birinin ilk satırı
static uint8_t rfAbc[PL_ABC_N];
static int16_t rfAbcRow[PL_ABC_N];
static int rfAbcN = 0;
static void rfIndex() {
  rfAbcN = 0;
  if (rfTab == RF_DIRS) return;
  int16_t first[PL_ABC_N];
  for (auto& f : first) f = -1;
  for (int r = 0, n = rfCount(); r < n; r++) {
    int t = rfTrack(r);
    if (t < (int)plLetter.size() && plLetter[t] < PL_ABC_N && first[plLetter[t]] < 0) first[plLetter[t]] = r;
  }
  for (int i = 0; i < PL_ABC_N; i++)
    if (first[i] >= 0) rfAbc[rfAbcN] = i, rfAbcRow[rfAbcN++] = first[i];
}
static bool rfHasRail() { return rfAbcN > 2 && rfCount() * RF_ROW > SCR_H - RF_TOP; }

static void rfPaint(int y0 = RF_TOP, int y1 = SCR_H) {
  int n = rfCount(), r0 = std::max(0, (int)(rfY / RF_ROW)), off = (int)rfY;
  bool rail = rfHasRail();
  for (int r = r0; r < n && r * RF_ROW - off < SCR_H - RF_TOP; r++) rfRow(r);  // önce okunur (şeritlerin arasında SD yok)
  bdPaint(y0, y1, C_BG, [&]() {
    for (int r = r0; r < n; r++) {
      int y = RF_TOP + r * RF_ROW - off;
      if (y >= bd.y0 + bd.n) break;
      if (!bdSees(y, RF_ROW)) continue;
      RfSlot& s = rfSlot[r % RF_N];
      if (rfTab == RF_DIRS) {
        bool here = plCur >= 0 && s.a == fit(plFolder, F_MD, 236);
        uint16_t c = here ? svC1 : C_TEXT3;
        bdRound(12, y + 9, 10, 6, 2, c);
        bdRound(12, y + 12, 22, 14, 3, c);
        bdText(s.a, 46, y + RF_ROW / 2, F_MD, here ? C_TEXT : C_TEXT2, ML_DATUM);
      } else {
        bool on = s.track == plCur;
        if (on) {
          bdRound(4, y + 1, rail ? 290 : 312, RF_ROW - 2, 6, svC1, 6);
          bdRect(4, y + 9, 2, RF_ROW - 18, svC1);
        }
        int cy = y + (RF_ROW - RF_CV) / 2;
        const uint8_t* t = rfCover(r % RF_N);
        for (int v = std::max(0, bd.y0 - cy); v < std::min(RF_CV, bd.y0 + bd.n - cy); v++) {
          uint16_t* d = bdRow(cy + v) + 11;
          for (int u = 0; u < RF_CV; u++) d[u] = s.cover ? rfPix(t, u, v) : C_SURF;
        }
        bdText(s.a, 44, y + 2, F_SM, on ? C_TEXT : mix565(C_TEXT2, C_TEXT, 0.55f));
        bdText(s.b, 44, y + 20, F_XS, C_TEXT3);
        if (plIsFav(s.track)) bdHeart(280, y + RF_ROW / 2, 5.5f, rgbn(176, 62, 84));
        if (on)
          for (int k = 0; k < 3; k++) {  // çalan: üç çubuk, sesle
            int h = plPlaying ? 3 + (int)(sig.band[2 + k * 7] * 13) : 3;
            bdRect(260 + k * 4, y + RF_ROW / 2 + 7 - h, 3, h, svC1);
          }
      }
      bdRect(44, y + RF_ROW - 1, rail ? 248 : 268, 1, C_SURF);
    }
    if (rail) {
      float step = (SCR_H - RF_TOP - 6.f) / rfAbcN;
      int cur = rfRailRow, top = rfTrack(std::min(n - 1, (int)(rfY / RF_ROW + 0.5f)));
      for (int i = 0; i < rfAbcN && !rfRail; i++)
        if (top < (int)plLetter.size() && rfAbc[i] == plLetter[top]) cur = i;  // en üstteki şarkının harfi
      int every = step >= 12 ? 1 : step >= 6 ? 2 : 3;
      for (int i = 0; i < rfAbcN; i++) {
        int y = RF_TOP + 3 + (int)((i + 0.5f) * step);
        if (i % every == 0 || i == cur) bdText(PL_ABC[rfAbc[i]], 308, y, F_XS, i == cur ? svC1 : C_TEXT3, MC_DATUM);
        else bdRect(307, y, 2, 2, C_TEXT3);
      }
      if (rfRail && rfRailRow >= 0) {
        bdRound(222, 106, 56, 56, 12, svC1, 28);
        bdText(PL_ABC[rfAbc[rfRailRow]], 250, 134, F_MD, C_BG, MC_DATUM);
      }
    }
  });
  rfDirty = false;
}
static void rfDraw(bool full) {
  static const char* const T[5] = {"Tümü", "Favori", "Odak", "Mola", "Klasör"};
  rfIndex();
  if (full) {
    mxTabs(T, 5, rfTab, 276);
    rfForget();
  }
  if (!rfCount()) {
    fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
    if (rfTab == 1) emptyState(HDR_H, SCR_H - HDR_H, I_HEART, "Favori yok", "Sahnede çift dokun: çalan şarkı favorilere eklenir.");
    else if (rfSet())
      emptyState(HDR_H, SCR_H - HDR_H, I_LIST, String(PL_SET_NAME[rfTab - 1]) + " listesi boş",
                 "Tümü'nde bir şarkıya ya da Klasör'de bir klasöre basılı tut, listeye ekle.");
    else emptyState(HDR_H, SCR_H - HDR_H, I_NOTE, "SD kartta şarkı yok", "MP3 dosyalarını SD karttaki Muzik klasörüne koy.");
    return;
  }
  rfY = constrain(rfY, 0.f, rfMax());
  rfPaint();
}
static void rfGoRow(int r) {  // satır ortaya yakın gelsin
  rfV = 0;
  rfY = constrain((float)(r - 2) * RF_ROW, 0.f, rfMax());
  rfDirty = true;
}
static void rfShowCurrent() {
  bool here;
  if (rfSet() && plCur >= 0) rfGoRow(plSrcFind(rfTab, plCur, here));
  else if (rfTab == RF_ALL) rfGoRow(std::max(0, plCur));
  else rfGoRow(0);
}
static void rfRailTo(int y) {
  float step = (SCR_H - RF_TOP - 6.f) / rfAbcN;
  int i = constrain((int)((y - RF_TOP - 3) / step), 0, rfAbcN - 1);
  if (i == rfRailRow) return;
  rfRailRow = i;
  rfV = 0;
  rfY = constrain((float)rfAbcRow[i] * RF_ROW, 0.f, rfMax());
  rfDirty = true;
}
static void plaPlayed();  // apps/player.h: şarkı seçildi, sahneye dön
static bool rfPicked(int dir);  // music/muopt.h: pomodoro için klasör seçiliyordu
static void rfTap(int x, int y) {
  int r = (int)((y - RF_TOP + rfY) / RF_ROW);
  if (y < RF_TOP || r < 0 || r >= rfCount()) return;
  if (rfTab == RF_DIRS) {
    if (rfPicked(r)) return;
    int t = plDirAt[r];
    rfTab = RF_ALL;
    rfIndex();
    rfDraw(true);
    rfV = 0;
    rfY = constrain((float)t * RF_ROW, 0.f, rfMax());
    rfPaint();
    return;
  }
  int t = rfTrack(r);
  if (x >= 266 && x < 298) {  // kalp
    plFavToggle(t);
    if (rfTab == 1) rfDraw(true);
    else rfDirty = true;
    return;
  }
  plFrom = rfTab;  // hangi sekmeden seçildiyse sıradaki de oradan
  plShPos = -1;
  plPlay(t);
  plSave();
  plaPlayed();
}
// Basılı tutma: sıraya ve listelere ekleme
static void rfHold(int x, int y) {
  int r = (int)((y - RF_TOP + rfY) / RF_ROW);
  if (y < RF_TOP || r < 0 || r >= rfCount()) return;
  if (rfTab == RF_DIRS) {
    String n = plFolderOf(plDirAt[r]);
    menu(fit(n, F_SM, 190), {"Bu klasörü çal", "Odak listesine ekle", "Mola listesine ekle"}, [r](int c) {
      if (c == 0) {
        plDirRange(r);
        plFrom = PF_DIR;
        plShPos = -1;
        plPlay(plShuffle ? plNextIndex(1) : plDirA);
        plSave();
        plaPlayed();
      } else if (c > 0) {
        int k = plSetAddDir(c, r);
        toast(k ? String(k) + " şarkı " + PL_SET_NAME[c] + " listesine eklendi" : String("Hepsi zaten listede"));
      }
    });
    return;
  }
  int t = rfTrack(r);
  String ti, ar;
  rfSplit(plTrackName(t), ti, ar);
  std::vector<String> o = {"Sıradaki çalsın"};
  for (int s = 1; s < PL_SETS; s++) o.push_back(String(PL_SET_NAME[s]) + (plInSet(s, t) ? " listesinden çıkar" : " listesine ekle"));
  menu(fit(plShortTitle(ti), F_SM, 190), o, [t](int c) {
    if (c == 0) {
      if (plQueue.size() >= 12) return toast("Sıra dolu (12 şarkı)");
      plQueue.push_back((uint16_t)t);
      toast(plQueue.size() == 1 ? String("Bu şarkıdan sonra çalacak") : String((int)plQueue.size()) + ". sırada çalacak");
    } else if (c > 0) {
      bool on = plSetToggle(c, t);
      if (rfTab == c) rfDraw(true);
      toast(String(PL_SET_NAME[c]) + (on ? " listesine eklendi" : " listesinden çıktı"));
    }
  });
}
static uint32_t rfDownAt = 0;
static bool rfRaw(uint8_t ev, int x, int y) {
  if (ev == TE_DOWN) {
    if (y < RF_TOP || x < 8 || !rfCount()) return false;
    rfDownX = x, rfDownY = rfLastY = y;
    rfMoved = rfV > 60 || rfV < -60;  // kayarken dokunmak yalnızca durdurur
    rfV = 0;
    rfDrag = true;
    rfMoveAt = rfDownAt = millis();
    rfRail = rfHasRail() && x >= 296;
    rfRailRow = -1;
    if (rfRail) rfRailTo(y);
    return true;
  }
  if (rfRail) {
    if (ev == TE_MOVE) rfRailTo(y);
    else rfRail = false, rfDrag = false, rfDirty = true;
    return true;
  }
  uint32_t ms = millis();
  if (ev == TE_MOVE) {
    if (!rfMoved && abs(y - rfDownY) + abs(x - rfDownX) > 10) rfMoved = true, rfLastY = y;
    if (rfMoved) {
      float dt = std::max(8.f, (float)(ms - rfMoveAt)) * 0.001f, dy = rfLastY - y;
      rfY = constrain(rfY + dy, 0.f, rfMax());
      rfV = rfV * 0.4f + dy / dt * 0.6f;
      rfDirty = true;
    }
    rfLastY = y;
    rfMoveAt = ms;
    return true;
  }
  if (!rfDrag) return true;  // basılı tutma işi gördü
  rfDrag = false;
  if (!rfMoved) {
    rfTap(rfDownX, rfDownY);
    return true;
  }
  if (rfDownX < 30 && x - rfDownX > 60 && abs(y - rfDownY) < 40) {  // soldan içeri: geri
    appBack();
    return true;
  }
  if (ms - rfMoveAt > 140) rfV = 0;
  rfV = constrain(rfV, -2600.f, 2600.f);
  return true;
}
static void rfTick(uint32_t ms) {
  float dt = std::min(0.06f, (ms - rfAt) * 0.001f);
  if (ms - rfAt < 20) return;
  rfAt = ms;
  if (rfDrag && !rfMoved && !rfRail && ms - rfDownAt > 550) {
    rfDrag = false;
    return rfHold(rfDownX, rfDownY);
  }
  if (toastUntil || !rfCount()) return;
  if (!rfDrag && fabsf(rfV) > 12) {  // sürüklenip bırakıldı: yavaşlayarak kayar
    rfY += rfV * dt;
    rfV *= expf(-dt * 2.6f);
    if (rfY <= 0 || rfY >= rfMax()) rfY = constrain(rfY, 0.f, rfMax()), rfV = 0;
    rfDirty = true;
  } else if (!rfDrag) {
    rfV = 0;
  }
  bool slow = fabsf(rfV) < 200 && !rfRail;
  if (rfTab != RF_DIRS && slow && !rfDirty) {  // boş kapak varsa bir tane getir
    for (auto& s : rfSlot) {
      int y = s.row * RF_ROW - (int)rfY;
      if (s.row < 0 || s.cover || y <= -RF_ROW || y >= SCR_H - RF_TOP) continue;
      uint8_t* t = siWork();
      siCoverOf(siKey(plPath(s.track)), t);
      rfShrink(t, rfCover(s.row % RF_N));
      s.cover = true;
      int a = std::max(RF_TOP, RF_TOP + y), b = std::min(SCR_H, RF_TOP + y + RF_ROW);
      rfPaint(a, b);
      return;
    }
  }
  static uint32_t anim = 0;
  if (rfDirty) rfPaint();
  else if (plPlaying && rfTab != RF_DIRS && ms - anim > 70) {  // çalan satırın çubukları
    anim = ms;
    for (auto& s : rfSlot) {
      int y = RF_TOP + s.row * RF_ROW - (int)rfY;
      if (s.row >= 0 && s.track == plCur && y > RF_TOP - RF_ROW && y < SCR_H) rfPaint(std::max(RF_TOP, y), std::min(SCR_H, y + RF_ROW));
    }
  }
}
