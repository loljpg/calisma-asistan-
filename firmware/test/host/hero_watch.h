#pragma once
// Kahramanın denetçisi: hero_host.cpp (Araçlar) ve music_host.cpp (müzik oturumu) ortak kullanır.
// ---------------------------------------------------------------------------
// Denetim: kahraman yazıya, kutuya, simgeye değmez; arkasında iz bırakmaz
// ---------------------------------------------------------------------------
typedef std::vector<uint16_t> Buf;
static Buf g_ref;
static void refTake(void (*draw)()) {  // aynı ekranın kahramansız hali
  Buf keep(tft.buf(), tft.buf() + 320 * 240);
  std::vector<uint8_t> occ(occBits, occBits + OCC_STRIDE * OCC_H);
  OccLine ln[OCC_LINES];
  memcpy(ln, occLine, sizeof ln);
  uint8_t n = occLineN, w = hWhere;
  hWhere = HW_NONE;
  draw();
  g_ref.assign(tft.buf(), tft.buf() + 320 * 240);
  hWhere = w;
  memcpy(tft.buf(), keep.data(), keep.size() * 2);
  memcpy(occBits, occ.data(), occ.size());
  memcpy(occLine, ln, sizeof ln);
  occLineN = n;
}
static bool inRect(int x, int y, const HRect& r) { return r.w && x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; }
static HRect g_live = {0, 0, 0, 0};  // kendi kendine değişen yer (şarkının ilerleme çizgisi): karşılaştırılmaz
static int g_smear = 0, g_touch = 0, g_seen = 0;
static std::string g_why;
static bool frameOk(const char* tag) {
  static int dumps = 0;
  int bad = -1, kind = 0;
  const uint16_t* b = tft.buf();
  std::vector<HRect> ok = {hPrevHero, hPrevBall, hPrevShot};
  for (int i = 0; i < HBIT_N; i++)
    if (hBit[i].life || hBit[i].lx >= 0) ok.push_back(HRect{(int16_t)(hBit[i].lx - 2), (int16_t)(hBit[i].ly - 6), 6, 9});
  if (hSay_.on) ok.push_back(HRect{hSay_.x, hSay_.y, hSay_.w, hSay_.h});
  HRect sp = {0, 0, 0, 0};
  if (hSplat.on) sp = HRect{(int16_t)(hSplat.x - SPL_R - 2), (int16_t)(hSplat.y - SPL_R - 2), 2 * SPL_R + 6, 2 * SPL_R + 36};
  for (int y = 0; y < 240 && bad < 0; y++) {
    bool line = false;
    for (int i = 0; i < occLineN; i++) line |= occLine[i].y == y;
    for (int x = 0; x < 320; x++) {
      int i = y * 320 + x;
      if (b[i] == g_ref[i] || inRect(x, y, sp) || inRect(x, y, g_live)) continue;
      if (g_ref[i] != C_BG && !line) {
        bad = i, kind = 1;
        break;
      }
      if (hWhere == HW_HOME && y >= ST_Y && y < ST_FLOOR) continue;
      bool in = false;
      for (auto& r : ok) in |= inRect(x, y, r);
      if (!in) {
        bad = i, kind = 2;
        break;
      }
    }
  }
  if (bad < 0) return true;
  if (kind == 1) g_touch++;
  else g_smear++;
  if (dumps++ < 6) {
    char s[200];
    snprintf(s, sizeof s, "%s: (%d,%d) %s; davranış %d evre %d kare %u, kahraman (%.0f,%.0f) top (%.0f,%.0f)", tag, bad % 320, bad / 320,
             kind == 1 ? "yazıya değdi" : "iz kaldı", H.act, H.ph, (unsigned)hT, H.x, H.y, hBall.x, hBall.y);
    printf("    %s\n", s);
    if (getenv("AYR")) {
      printf("      ekran %d yer %d önceki kahraman %d,%d %dx%d · ekran %04x olması gereken %04x · dolu %d\n", shScreen, hWhere, hPrevHero.x, hPrevHero.y, hPrevHero.w, hPrevHero.h, b[bad], g_ref[bad], occAt(bad % 320, bad / 320));
      for (int i = 0; i < HBIT_N; i++)
        if (hBit[i].life || hBit[i].lx >= 0) printf("      parça %d ömür %d (%.1f,%.1f) son %d,%d tür %d\n", i, hBit[i].life, hBit[i].x, hBit[i].y, hBit[i].lx, hBit[i].ly, hBit[i].kind);
    }
    shot(("hata-" + std::to_string(dumps)).c_str());
  }
  return false;
}
static void refHome() { homeDraw(true); }
static void refLauncher() { launcherDraw(true); }
// ms boyunca her kareyi denetler; dakika, sayfa ya da ekran değişince kahramansız hali yeniden alınır
static void (*g_watchTick)() = nullptr;  // müzik oturumu: her karede ses ve çalar da ilerler
static bool watch(int ms, const char* tag, bool keepAwake) {
  bool ok = true;
  int lastMin = -1, lastScr = -1, lastPg = -1, lastUn = -1;
  for (int i = 0; i < ms; i += 33) {
    if (keepAwake) lastInteract = millis();
    g_ms += 33;
    if (g_watchTick) g_watchTick();
    shellTick();
    int m = minutesOfDay();
    if (m != lastMin || shScreen != lastScr || lnPage != lastPg || noticeUnread != lastUn || swRunning) {
      lastMin = m, lastScr = shScreen, lastPg = lnPage, lastUn = noticeUnread;
      refTake(shScreen == SH_HOME ? refHome : refLauncher);
    }
    ok &= frameOk(tag);
    if (!H.hidden) g_seen++;
  }
  return ok;
}
