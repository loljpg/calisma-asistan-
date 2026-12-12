#pragma once
// Ağ Radarı: aynı Wi-Fi'deki bütün cihazlar bir radar ekranında. Her cihazın üreticisi (MAC'ten),
// adı (mDNS, NetBIOS, SSDP) ve türü (telefon, TV, yazıcı…); merkeze uzaklık yanıt süresi. Dokununca
// ayrıntı, ad verme ve ping. "Yeni cihaz bildir" açıksa 10 dakikada bir bakar, tanımadığı bir cihaz
// ağa katılınca mavi ışık yakar. Sistem tarafı sys/radar.h, hesaplar core/radarcalc.h.
// Ayrıntı: docs/radar.md.
#include "../os/shell.h"

static uint8_t agTab = 0;     // 0 radar, 1 liste
static int agSel = -1;        // seçili cihaz (agDevices sırası)
static bool agDetail = false;
static int agTop = 0;
static int agSweep = 0;       // tarayan çizginin açısı
static uint32_t agDrawAt = 0;
static int agLastCount = -1, agLastProg = -2;
static const char* const RD_TABS[] = {"Radar", "Liste"};
#define RD_CX 96
#define RD_CY (HDR_H + 28 + 74)
#define RD_R 66
#define RD_BY 206

static uint8_t rkIcon(uint8_t k) {
  static const uint8_t T[RK_N] = {I_CHIP, I_WIFI, I_PHONE, I_CODE, I_DISPLAY, I_FILE, I_LIGHT, I_GAMEPAD, I_EYE, I_VOLUME};
  return k < RK_N ? T[k] : I_CHIP;
}
static uint16_t rkColor(uint8_t k) {
  switch (k) {
    case RK_NET: return rgbn(0xC8, 0x96, 0x3C);
    case RK_PHONE: return C_ACC;
    case RK_PC: return rgbn(0x78, 0xB0, 0x82);
    case RK_TV: return rgbn(0xB0, 0x82, 0xD0);
    case RK_PRINTER: return rgbn(0xA0, 0xA4, 0xA8);
    case RK_SMART: return rgbn(0x50, 0xB4, 0xAA);
    case RK_CONSOLE: return rgbn(0xD2, 0x78, 0xA0);
    case RK_CAMERA: return rgbn(0xD0, 0x55, 0x50);
    case RK_SPEAKER: return rgbn(0x64, 0x8C, 0xDC);
  }
  return C_TEXT3;
}

// Liste sırası: bu kart, modem, sonra IP'ye göre
static std::vector<int> agOrder() {
  auto& d = agDevices();
  std::vector<int> o(d.size());
  for (size_t i = 0; i < d.size(); i++) o[i] = i;
  std::sort(o.begin(), o.end(), [&](int a, int b) {
    int ra = d[a].self ? 0 : d[a].gateway ? 1 : 2, rb = d[b].self ? 0 : d[b].gateway ? 1 : 2;
    if (ra != rb) return ra < rb;
    return d[a].ip[3] < d[b].ip[3];
  });
  return o;
}

static void agDotPos(const RadDev& d, int& x, int& y) {
  float a = radAngle(d.mac) * 3.14159265f / 180.f, r = radRadius(d) * (RD_R - 6) / 1000.f;
  x = RD_CX + (int)(r * std::cos(a));
  y = RD_CY + (int)(r * std::sin(a));
}

static std::vector<String> agSummary() {
  auto& d = agDevices();
  int cnt[RK_N] = {0};
  for (auto& x : d)
    if (!x.self) cnt[radKind(x)]++;
  std::vector<String> out;
  static const uint8_t ORD[] = {RK_PHONE, RK_PC, RK_TV, RK_SPEAKER, RK_PRINTER, RK_SMART, RK_CONSOLE, RK_CAMERA, RK_NET, RK_UNKNOWN};
  for (uint8_t k : ORD)
    if (cnt[k]) out.push_back(String(cnt[k]) + " " + (k == RK_UNKNOWN ? "diğer" : rkLower(k)));
  return out;
}

static void agDrawTabs() {
  fillBg(0, HDR_H, SCR_W, 28);
  segmented(8, HDR_H + 3, 160, 22, RD_TABS, 2, agTab);
  auto& d = agDevices();
  int n = 0;
  for (auto& x : d) n += !x.self;
  String r = d.empty() ? (agLastScan() ? "" : "Henüz taranmadı") : String(n) + " cihaz";
  text(r, 308, HDR_H + 14, F_SM, C_TEXT2, C_BG, MR_DATUM);
}

// Radar dairesi: halkalar, tarayan çizgi, noktalar (yalnızca dairenin içi silinir: titremez)
static void agDrawScope() {
  tft.fillCircle(RD_CX, RD_CY, RD_R + 8, C_BG);
  uint16_t ring = C_LINE, dim = mix565(C_BG, C_LINE, 0.6f);
  tft.drawCircle(RD_CX, RD_CY, RD_R, ring);
  tft.drawCircle(RD_CX, RD_CY, RD_R * 2 / 3, dim);
  tft.drawCircle(RD_CX, RD_CY, RD_R / 3, dim);
  tft.drawFastHLine(RD_CX - RD_R, RD_CY, 2 * RD_R, dim);
  tft.drawFastVLine(RD_CX, RD_CY - RD_R, 2 * RD_R, dim);
  if (agProgress() >= 0) {  // tarayan çizgi ve izi
    for (int k = 5; k >= 0; k--) {
      float a = (agSweep - k * 5) * 3.14159265f / 180.f;
      tft.drawLine(RD_CX, RD_CY, RD_CX + (int)(RD_R * std::cos(a)), RD_CY + (int)(RD_R * std::sin(a)), mix565(C_BG, C_ACC, 1.f - k / 6.f));
    }
  }
  auto& d = agDevices();
  for (size_t i = 0; i < d.size(); i++) {
    int x, y;
    agDotPos(d[i], x, y);
    tft.fillCircle(x, y, d[i].self ? 4 : 3, d[i].self ? C_TEXT : rkColor(radKind(d[i])));
    if (d[i].isNew) tft.drawCircle(x, y, 6, C_TEXT);
    if ((int)i == agSel) tft.drawCircle(x, y, 8, C_ACC);
  }
}

// Sağ panel: özet ya da seçili cihaz
static void agDrawPanel() {
  const int Y0 = HDR_H + 28, PX = 190, PW = SCR_W - PX - 6;
  fillBg(PX - 4, Y0, SCR_W - PX + 4, RD_BY - Y0);
  auto& d = agDevices();
  if (agSel >= 0 && agSel < (int)d.size()) {
    const RadDev& s = d[agSel];
    uint8_t k = radKind(s);
    drawIcon(s.self ? I_RADAR : rkIcon(k), PX, Y0 + 8, 24, s.self ? C_TEXT : rkColor(k), C_BG);
    auto ls = wrapText(radTitle(s, agOui()), F_SM, PW, 2);
    int y = Y0 + 38;
    for (auto& l : ls) text(l, PX, y, F_SM, C_TEXT, C_BG), y += 18;
    y += 4;
    String v = radVendorName(s, agOui());
    if (v.length()) text(fit(v, F_XS, PW), PX, y, F_XS, C_TEXT2, C_BG), y += 15;
    text(radIpText(s.ip), PX, y, F_XS, C_TEXT2, C_BG), y += 15;
    text(s.self ? String("bu kart") : s.rtt >= 0 ? String(s.rtt) + " ms" : String("ping yanıtı yok"), PX, y, F_XS, C_TEXT3, C_BG);
    if (!s.self) text("Ayrıntı: dokun", PX, RD_BY - 18, F_XS, C_ACC, C_BG);
  } else if (!d.empty()) {
    int y = Y0 + 8;
    for (auto& l : agSummary()) {
      if (y > RD_BY - 52) break;
      text(l, PX, y, F_SM, C_TEXT2, C_BG);
      y += 18;
    }
    text("Noktaya dokun: adı", PX, RD_BY - 32, F_XS, C_TEXT3, C_BG);
    text("Merkeze yakın: hızlı", PX, RD_BY - 18, F_XS, C_TEXT3, C_BG);
  } else {
    auto ls = wrapText("Tara'ya bas: aynı Wi-Fi'deki telefonlar, TV'ler, yazıcılar burada belirir.", F_SM, PW, 6);
    int y = Y0 + 12;
    for (auto& l : ls) text(l, PX, y, F_SM, C_TEXT3, C_BG), y += 19;
  }
}

static void agDrawRadar() {
  fillBg(0, HDR_H + 28, SCR_W, RD_BY - HDR_H - 28);
  agDrawScope();
  agDrawPanel();
}

static void agDrawList() {
  const int Y0 = HDR_H + 28, RH = 38, VIS = (RD_BY - Y0) / RH;
  fillBg(0, Y0, SCR_W, RD_BY - Y0);
  auto& d = agDevices();
  if (d.empty()) {
    emptyState(Y0, RD_BY - Y0, I_RADAR, "Liste boş", "Tara'ya basınca cihazlar burada sıralanır");
    return;
  }
  auto o = agOrder();
  agTop = constrain(agTop, 0, std::max(0, (int)o.size() - VIS));
  for (int k = 0; k < VIS && agTop + k < (int)o.size(); k++) {
    const RadDev& x = d[o[agTop + k]];
    uint8_t kind = radKind(x);
    String v = radVendorName(x, agOui());
    String sub = (v.length() ? v + " · " : String("")) + radIpText(x.ip);
    String val = x.isNew ? "Yeni" : x.self ? "" : x.rtt >= 0 ? String(x.rtt) + " ms" : "";
    listRow(Y0 + k * RH, RH, x.self ? I_RADAR : rkIcon(kind), radTitle(x, agOui()), sub, val, !x.self, false, x.isNew ? C_ACC : C_TEXT);
  }
  scrollBar(Y0, RD_BY - Y0, agTop, VIS, o.size());
}

static void agDrawBottom() {
  fillBg(0, RD_BY, SCR_W, SCR_H - RD_BY);
  int p = agProgress();
  if (p >= 0) {
    button(8, RD_BY + 2, 100, 30, "Durdur", B_NORMAL, I_CLOSE);
    String ph = p < 70 ? "Cihazlar aranıyor" : p < 80 ? "Adlar soruluyor" : "Yanıtlar toplanıyor";
    text(ph + " · %" + String(p), 118, RD_BY + 9, F_XS, C_TEXT2, C_BG);
    progress(118, RD_BY + 24, 194, 3, p, C_ACC);
  } else {
    button(8, RD_BY + 2, 100, 30, "Tara", B_PRIMARY, I_REFRESH);
    text("Yeni cihaz bildir", 118, RD_BY + 11, F_SM, C_TEXT, C_BG, ML_DATUM);
    text("10 dk'da bir", 118, RD_BY + 26, F_XS, C_TEXT3, C_BG, ML_DATUM);
    toggleSw(274, RD_BY + 7, agNotify(), C_BG);
  }
}

static void agDrawDetail(bool full) {
  auto& d = agDevices();
  if (agSel < 0 || agSel >= (int)d.size()) {
    agDetail = false;
    return;
  }
  const RadDev& x = d[agSel];
  if (full) header("Cihaz");
  fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  uint8_t k = radKind(x);
  drawIcon(x.self ? I_RADAR : rkIcon(k), 12, HDR_H + 8, 32, rkColor(k), C_BG);
  text(fit(radTitle(x, agOui()), F_MD, 256), 56, HDR_H + 8, F_MD, C_TEXT, C_BG);
  text(String(rkName(k)) + (x.isNew ? " · yeni görüldü" : ""), 56, HDR_H + 30, F_XS, x.isNew ? C_ACC : C_TEXT2, C_BG);
  struct Row {
    const char* k;
    String v;
  };
  String v = radVendorName(x, agOui());
  std::vector<Row> rows = {
      {"Üretici", v.length() ? v : String("bilinmiyor")},
      {"IP", radIpText(x.ip)},
      {"MAC", macText(x.mac) + (macRandom(x.mac) ? " (gizli)" : "")},
      {"Yanıt", x.self ? String("-") : x.rtt >= 0 ? String(x.rtt) + " ms" : String("ping yanıtı yok")},
  };
  if (x.host.length()) rows.push_back({"Kendi adı", x.host + " (" + x.via + ")"});
  if (x.product.length()) rows.push_back({"Tanıttığı", x.product});
  if (x.first) rows.push_back({"İlk görülme", nbTime(x.first, true)});
  int y = HDR_H + 50;
  for (auto& r : rows) {
    if (y > 188) break;
    text(r.k, 12, y, F_XS, C_TEXT3, C_BG);
    text(fit(r.v, F_SM, 210), 100, y - 2, F_SM, C_TEXT, C_BG);
    y += 20;
  }
  fillBg(0, RD_BY, SCR_W, SCR_H - RD_BY);
  if (!x.self) {
    button(8, RD_BY + 2, 148, 30, "Adlandır", B_NORMAL, I_PENCIL);
    button(164, RD_BY + 2, 148, 30, "Ping", B_NORMAL, I_TERMINAL);
  }
}

static void agDraw(bool full) {
  if (agDetail) {
    agDrawDetail(full);
    return;
  }
  if (full) {
    header("Ağ Radarı");
    fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  }
  agDrawTabs();
  if (agTab == 0) agDrawRadar();
  else agDrawList();
  agDrawBottom();
  agLastCount = agDevices().size();
  agLastProg = agProgress();
}

static void agTick() {
  if (agDetail || shellOverlayActive()) return;
  uint32_t ms = millis();
  if (toastUntil && (int32_t)(toastUntil - ms) > 0) return;
  int p = agProgress();
  if (p < 0 && agLastProg < 0) return;
  if (ms - agDrawAt < 120) return;
  agDrawAt = ms;
  agSweep = (agSweep + 12) % 360;
  if (p < 0 && agLastProg >= 0) {  // tarama bitti
    agLastProg = -1;
    String e = agError();
    if (e.length()) toast(e);
    agDraw(false);
    return;
  }
  bool more = (int)agDevices().size() != agLastCount;
  if (agTab == 0) {
    agDrawScope();
    if (more) agDrawPanel();
  } else if (more) agDrawList();
  if (more) agDrawTabs();
  agLastCount = agDevices().size();
  if (p != agLastProg) agDrawBottom();
  agLastProg = p;
}

static void agStart() {
  auto go = []() {
    if (!agScan()) {
      toast(agError().length() ? agError() : "Tarama başlatılamadı");
      return;
    }
    agSel = -1;
    agTop = 0;
    agDraw(false);
  };
  if (ndConsented) {
    go();
    return;
  }
  dialog("Ağ Radarı", "Yalnızca kendi ağında ya da izin aldığın ağlarda tara. Devam edilsin mi?", {"Vazgeç", "Tara"}, [go](int c) {
    if (c != 1) return;
    ndConsented = true;
    go();
  });
}

static void agTapDetail(int x, int y) {
  auto& d = agDevices();
  if (y < RD_BY || agSel < 0 || agSel >= (int)d.size() || d[agSel].self) return;
  if (x < 160) {
    int sel = agSel;
    textInput("Cihaza ad ver", d[sel].custom, [sel](const String& s) {
      agRename(sel, s);
      agDraw(true);
    }, false, 40, "ör. Annemin telefonu");
  } else {
    String ip = radIpText(d[agSel].ip);
    appOpenChild(&APP_TERMINAL);
    tlRun("ping " + ip);
  }
}

static void agTap(int x, int y) {
  if (agDetail) {
    agTapDetail(x, y);
    return;
  }
  if (y >= HDR_H && y < HDR_H + 28 && x < 170) {
    agTab = segmentedHit(x, 8, 160, 2);
    agTop = 0;
    agDraw(false);
    return;
  }
  if (y >= RD_BY) {
    if (agProgress() >= 0) {
      if (x < 112) agCancel();
    } else if (x < 112) agStart();
    else if (x >= 260) {
      agSetNotify(!agNotify());
      toast(agNotify() ? "Yeni bir cihaz katılınca mavi ışık yanar" : "Bildirim kapandı");
    }
    agDrawBottom();
    return;
  }
  auto& d = agDevices();
  if (y < HDR_H + 28 || d.empty()) return;
  if (agTab == 1) {
    const int RH = 38;
    auto o = agOrder();
    int k = agTop + (y - HDR_H - 28) / RH;
    if (k < 0 || k >= (int)o.size()) return;
    agSel = o[k];
    if (d[agSel].self) return;
    agDetail = true;
    agDraw(true);
    return;
  }
  if (x >= 182 && agSel >= 0 && agSel < (int)d.size() && !d[agSel].self) {  // sağ panel: ayrıntı
    agDetail = true;
    agDraw(true);
    return;
  }
  int best = -1, bd = 22 * 22;  // en yakın nokta
  for (size_t i = 0; i < d.size(); i++) {
    int px, py;
    agDotPos(d[i], px, py);
    int dd = (px - x) * (px - x) + (py - y) * (py - y);
    if (dd < bd) bd = dd, best = i;
  }
  agSel = best;
  agDrawScope();
  agDrawPanel();
}

static void agSwipe(int dir) {
  if (agDetail || agTab != 1) return;
  if (dir == SW_UP) agTop += 4;
  else if (dir == SW_DOWN) agTop -= 4;
  else return;
  agDrawList();
}

static bool agBack() {
  if (!agDetail) return false;
  agDetail = false;
  agDraw(true);
  return true;
}

static void agOpenApp() {
  agDetail = false;
  agSel = -1;
  agTop = 0;
  agLastProg = -2;
  agOpen(true);
}
static void agCloseApp() { agOpen(false); }

static const App APP_RADAR = {"Ağ Radarı", "Radar", I_RADAR, agOpenApp, agDraw, agTap, nullptr, agSwipe, nullptr, agTick, agBack, agCloseApp};
