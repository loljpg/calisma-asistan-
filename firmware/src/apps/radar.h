#pragma once
// Ağ Radarı: aynı Wi-Fi'deki bütün cihazlar bir radar ekranında. Her cihazın üreticisi (MAC'ten),
// adı (mDNS, NetBIOS, SSDP) ve türü (telefon, TV, yazıcı…). Merkeze uzaklık sinyal gücü: karta yakın
// olan merkeze yakın. Yön ölçülemez (tek anten): cihazlar dairenin çevresine eşit aralıkla dizilir.
// Bir süredir ses vermeyen "uykuda" (soluk) gösterilir. Harita sekmesi: DAXEN Gözcü'de çizilen ev
// planı, kart ve cihazların tahmini odası. Dokununca ayrıntı (sinyal geçmişi, yaklaşıyor/uzaklaşıyor),
// ad verme ve ping. "Yeni cihaz bildir" açıksa 10 dakikada bir bakar, tanımadığı bir cihaz ağa
// katılınca mavi ışık yakar. Sistem tarafı sys/radar.h ve sys/vanelink.h, hesaplar core/radarcalc.h
// ve core/mapcalc.h.
// Ayrıntı: docs/radar.md.
#include "../os/shell.h"

static uint8_t agTab = 0;     // 0 radar, 1 liste, 2 harita
static int agSel = -1;        // seçili cihaz (agDevices sırası)
static bool agDetail = false;
static bool agHunt = false;   // yön bulma ekranı (seçili cihaz)
static uint32_t agHuntAt = 0;
static int agTop = 0;
static int agSweep = 0;       // tarayan çizginin açısı
static uint32_t agDrawAt = 0;
static int agLastCount = -1, agLastProg = -2;
static uint32_t agLiveAt = 0, agMapSig = 0;
static int agMapRoom = 0;  // Harita'da seçili oda
static int agMx = 0, agMy = 0, agCs = 5, agBx = 0, agBy = 0;  // haritanın ekrandaki yeri ve kare boyu
static const char* const RD_TABS[] = {"Radar", "Liste", "Harita"};
#define RD_CX 96
#define RD_CY (HDR_H + 28 + 74)
#define RD_R 66
#define RD_BY 206
static const uint16_t RD_RED = rgbn(0xD0, 0x55, 0x50);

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

// Liste sırası: bu kart, modem, çevrimiçiler (karta yakın önce), sonra uykudakiler
static std::vector<int> agOrder() {
  auto& d = agDevices();
  std::vector<int> o(d.size());
  for (size_t i = 0; i < d.size(); i++) o[i] = i;
  std::sort(o.begin(), o.end(), [&](int a, int b) {
    int ra = d[a].self ? 0 : d[a].gateway ? 1 : d[a].away ? 3 : 2, rb = d[b].self ? 0 : d[b].gateway ? 1 : d[b].away ? 3 : 2;
    if (ra != rb) return ra < rb;
    int sa = d[a].rssi ? d[a].rssi : -127, sb = d[b].rssi ? d[b].rssi : -127;
    if (sa != sb) return sa > sb;
    return d[a].ip[3] < d[b].ip[3];
  });
  return o;
}

// Radardaki yer: yarıçap sinyal gücünden (karta yakın = merkeze yakın). Yön bilinmediği için açı
// gerçek değildir: cihazlar türlerine göre sıralanıp çevreye eşit aralıkla dizilir.
static void agLayout(std::vector<int16_t>& px, std::vector<int16_t>& py) {
  auto& d = agDevices();
  px.assign(d.size(), RD_CX), py.assign(d.size(), RD_CY);
  std::vector<int> o;
  for (size_t i = 0; i < d.size(); i++)
    if (!d[i].self) o.push_back(i);
  std::sort(o.begin(), o.end(), [&](int a, int b) {
    int ka = d[a].gateway ? -1 : radKind(d[a]), kb = d[b].gateway ? -1 : radKind(d[b]);
    if (ka != kb) return ka < kb;
    return memcmp(d[a].mac, d[b].mac, 6) < 0;
  });
  for (size_t k = 0; k < o.size(); k++) {
    float a = (-90.f + k * 360.f / o.size()) * 3.14159265f / 180.f, r = radRadius(d[o[k]]) * (RD_R - 6) / 1000.f;
    px[o[k]] = RD_CX + (int)(r * std::cos(a));
    py[o[k]] = RD_CY + (int)(r * std::sin(a));
  }
}
static String agAgo(uint32_t ms) {
  uint32_t s = ms / 1000;
  if (s < 20) return "az önce";
  if (s < 60) return String(s) + " sn önce";
  if (s < 3600) return String(s / 60) + " dk önce";
  return String(s / 3600) + " sa önce";
}
// "-62 dBm · ~3 m" ya da "uykuda · 7 dk önce"
static String agSignalText(const RadDev& d) {
  if (d.self) return "bu kart";
  if (d.away) return "uykuda · " + agAgo(millis() - d.seenMs);
  if (d.ble && !d.rssi) return "yalnızca düğümler duyuyor";
  if (!d.rssi) return "sinyali henüz duyulmadı";
  return String(d.rssi) + " dBm · " + radMetersText(d.rssi) + (d.ble ? " (telefona)" : "");
}
// Ek düğümlerin duyduğu sinyal: "Salon -58 · Mutfak -71" (son 10 sn)
static String agNodeText(const RadDev& d) {
  String o;
  uint32_t ms = millis();
  for (int i = 0; i < 4; i++) {
    const DnNode* n = dnNode(i);
    if (!n || !d.nodeR[i] || ms - d.nodeMs[i] > 10000) continue;
    o += String(o.length() ? " · " : "") + n->name + " " + String(d.nodeR[i]);
  }
  return o;
}
static String agRoomText(const RadDev& d) {
  if (d.ble) return "";  // sinyal telefona göre: kartın oda öğrenmesiyle karşılaştırılamaz
  const VaneMap* m = vlMap();
  int r = vlRoomOf(d);
  if (!m || !r) return "";
  return (r < 0 ? "büyük ihtimalle " : "") + m->roomName(r < 0 ? -r : r);
}
static uint16_t agDotColor(const RadDev& d) {
  uint16_t c = d.self ? C_TEXT : rkColor(radKind(d));
  return d.away ? mix565(C_BG, c, 0.35f) : c;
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
  segmented(8, HDR_H + 3, 160, 22, RD_TABS, 3, agTab);
  auto& d = agDevices();
  int n = 0, on = 0;
  for (auto& x : d) n += !x.self, on += !x.self && !x.away;
  String r = d.empty() ? (agLastScan() ? "" : "Henüz taranmadı") : String(on) + " açık" + (n > on ? " · " + String(n - on) + " uykuda" : "");
  text(fit(r, F_XS, 140), 312, HDR_H + 14, F_XS, C_TEXT2, C_BG, MR_DATUM);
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
  std::vector<int16_t> px, py;
  agLayout(px, py);
  for (size_t i = 0; i < d.size(); i++) {
    int x = px[i], y = py[i];
    if (d[i].away) tft.drawCircle(x, y, 3, agDotColor(d[i]));
    else tft.fillCircle(x, y, d[i].self ? 4 : 3, agDotColor(d[i]));
    if (!d[i].away && radMoveText(d[i]).length()) tft.drawCircle(x, y, 5, mix565(C_BG, C_ACC, 0.7f));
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
    text(s.ip[0] ? radIpText(s.ip) : String("IP henüz yok"), PX, y, F_XS, C_TEXT2, C_BG), y += 15;
    text(fit(agSignalText(s), F_XS, PW), PX, y, F_XS, s.away ? C_TEXT3 : C_TEXT2, C_BG), y += 15;
    String mv = s.away ? "" : radMoveText(s), rm = agRoomText(s);
    if (mv.length()) text(mv, PX, y, F_XS, C_ACC, C_BG), y += 15;
    if (rm.length() && y < RD_BY - 30) text(fit(rm, F_XS, PW), PX, y, F_XS, C_TEXT2, C_BG);
    if (!s.self) text("Ayrıntı: dokun", PX, RD_BY - 18, F_XS, C_ACC, C_BG);
  } else if (!d.empty()) {
    int y = Y0 + 8;
    for (auto& l : agSummary()) {
      if (y > RD_BY - 52) break;
      text(l, PX, y, F_SM, C_TEXT2, C_BG);
      y += 18;
    }
    text("Merkez: karta yakın", PX, RD_BY - 32, F_XS, C_TEXT3, C_BG);
    text("Yön gösterilmez", PX, RD_BY - 18, F_XS, C_TEXT3, C_BG);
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
    String rm = agRoomText(x);
    String sub = (v.length() ? v + " · " : String("")) + (rm.length() ? rm : x.ip[0] ? radIpText(x.ip) : String("IP yok"));
    String val = x.isNew ? "Yeni" : x.self ? "" : x.away ? "uykuda" : x.rssi ? radMetersText(x.rssi) : "";
    listRow(Y0 + k * RH, RH, x.self ? I_RADAR : rkIcon(kind), radTitle(x, agOui()), sub, val, !x.self, false,
            x.isNew ? C_ACC : x.away ? C_TEXT3 : C_TEXT);
  }
  scrollBar(Y0, RD_BY - Y0, agTop, VIS, o.size());
}

// --- Harita sekmesi ---
static uint16_t agRoomColor(int r) {
  static const uint8_t P[7][3] = {{0x5A, 0x8C, 0xC8}, {0xC8, 0x96, 0x50}, {0x78, 0xAA, 0x6E}, {0xA0, 0x78, 0xC8},
                                  {0x50, 0xAA, 0xAA}, {0xC8, 0x6E, 0x8C}, {0x96, 0x96, 0x6E}};
  if (r < 1 || r > 7) return mix565(C_BG, C_TEXT3, 0.25f);
  return mix565(C_BG, rgbn(P[r - 1][0], P[r - 1][1], P[r - 1][2]), 0.32f);
}
// Kullanılan alanı ekrana sığdır (kare boyu en çok 12 px)
static void agMapFit(const VaneMap& m) {
  int x0 = VM_W, y0 = VM_H, x1 = -1, y1 = -1;
  for (int y = 0; y < VM_H; y++)
    for (int x = 0; x < VM_W; x++)
      if (m.kind(x, y) != VK_OUT || (x == m.cardX && y == m.cardY)) x0 = std::min(x0, x), y0 = std::min(y0, y), x1 = std::max(x1, x), y1 = std::max(y1, y);
  if (x1 < 0) x0 = y0 = 0, x1 = VM_W - 1, y1 = VM_H - 1;
  const int AW = 200, AH = RD_BY - HDR_H - 28 - 8;
  int bw = x1 - x0 + 1, bh = y1 - y0 + 1;
  agCs = std::max(2, std::min(12, std::min(AW / bw, AH / bh)));
  agBx = x0, agBy = y0;
  agMx = 4 + (AW - bw * agCs) / 2;
  agMy = HDR_H + 28 + 4 + (AH - bh * agCs) / 2;
}
static uint32_t agMapSignature() {
  auto& d = agDevices();
  uint32_t h = 2166136261u ^ (uint32_t)agMapRoom;
  for (size_t i = 0; i < d.size(); i++) h = (h ^ (uint32_t)(vlRoomOf(d[i]) + 8 + i * 16 + d[i].away * 4096)) * 16777619u;
  h ^= nbGet().det.motion * 77u + nbGet().armed * 131u;
  return h;
}
static void agDrawMap() {
  const int Y0 = HDR_H + 28, PX = 212, PW = SCR_W - PX - 4;
  fillBg(0, Y0, SCR_W, RD_BY - Y0);
  const VaneMap* m = vlMap();
  if (!m) {
    emptyState(Y0, RD_BY - Y0, I_RADAR, "Ev haritası yok", "Telefondaki DAXEN Gözcü uygulamasında çiz, kontrol et ve gönder");
    return;
  }
  agMapFit(*m);
  // kareler: aynı renkteki yan yana kareler tek dikdörtgen
  for (int y = agBy; y < VM_H; y++) {
    int sy = agMy + (y - agBy) * agCs;
    if (sy + agCs > RD_BY - 2) break;
    int x = agBx;
    while (x < VM_W) {
      uint8_t k = m->kind(x, y);
      int rr = m->room(x, y);
      uint16_t c = k == VK_WALL ? C_TEXT2 : k == VK_FLOOR ? agRoomColor(rr) : C_BG;
      int x2 = x + 1;
      while (x2 < VM_W && m->kind(x2, y) == k && m->room(x2, y) == rr) x2++;
      int sx = agMx + (x - agBx) * agCs, ex = std::min(agMx + (x2 - agBx) * agCs, 208);
      if (c != C_BG && sx < 208) tft.fillRect(sx, sy, ex - sx, agCs, c);
      x = x2;
    }
  }
  // oda adları ve seçili odanın çerçevesi
  for (int r = 1; r <= VM_ROOMS; r++) {
    float cx, cy;
    if (!vmRoomCenter(*m, r, cx, cy)) continue;
    int sx = agMx + (int)((cx - agBx) * agCs), sy = agMy + (int)((cy - agBy) * agCs);
    String nm = fit(m->roomName(r), F_XS, 70);
    text(nm, sx, sy - 9, F_XS, r == agMapRoom ? C_ACC : C_TEXT2, agRoomColor(r), MC_DATUM);
  }
  // kart
  if (m->cardX >= 0) {
    int sx = agMx + (m->cardX - agBx) * agCs + agCs / 2, sy = agMy + (m->cardY - agBy) * agCs + agCs / 2;
    tft.fillCircle(sx, sy, 4, C_TEXT);
    tft.drawCircle(sx, sy, 7, nbGet().det.motion && nbGet().mode == SM_WATCH ? RD_RED : C_ACC);
  }
  // cihazlar: tahmini odasının ortasına, yan yana
  auto& d = agDevices();
  int perRoom[VM_ROOMS + 1] = {0}, unknown = 0;
  for (size_t i = 0; i < d.size(); i++) {
    if (d[i].self || d[i].away) continue;
    int r = vlRoomOf(d[i]), ar = r < 0 ? -r : r;
    float cx, cy;
    if (!ar || !vmRoomCenter(*m, ar, cx, cy)) {
      unknown++;
      continue;
    }
    int k = perRoom[ar]++;
    int sx = agMx + (int)((cx - agBx) * agCs) + (k % 4 - 1) * 8 - 4, sy = agMy + (int)((cy - agBy) * agCs) + 4 + (k / 4) * 8;
    if (r < 0) tft.drawCircle(sx, sy, 3, agDotColor(d[i]));
    else tft.fillCircle(sx, sy, 3, agDotColor(d[i]));
  }
  // sağ panel
  int y = Y0 + 6;
  if (agMapRoom) {
    text(fit(m->roomName(agMapRoom), F_SM, PW), PX, y, F_SM, C_ACC, C_BG), y += 20;
    int n = 0;
    for (auto& x : d) {
      if (x.self || x.away) continue;
      int r = vlRoomOf(x);
      if ((r < 0 ? -r : r) != agMapRoom) continue;
      if (y < RD_BY - 44) text(fit(radTitle(x, agOui()), F_XS, PW), PX, y, F_XS, r < 0 ? C_TEXT3 : C_TEXT, C_BG), y += 15;
      n++;
    }
    if (!n) text("Burada cihaz yok", PX, y, F_XS, C_TEXT3, C_BG);
  } else {
    bool anyFp = false;
    for (int r = 1; r <= VM_ROOMS; r++) anyFp |= m->fp[r - 1] != 0;
    if (!anyFp) {
      for (auto& l : wrapText("Odaları tanıtmak için Gözcü'de her odada \"Oda öğret\"e bas.", F_XS, PW, 5)) text(l, PX, y, F_XS, C_TEXT3, C_BG), y += 14;
    } else {
      for (int r = 1; r <= VM_ROOMS && y < RD_BY - 60; r++)
        if (perRoom[r]) text(fit(m->roomName(r), F_XS, PW - 22) , PX, y, F_XS, C_TEXT2, C_BG), text(String(perRoom[r]), PX + PW, y, F_XS, C_TEXT, C_BG, TR_DATUM), y += 15;
      if (unknown) text("Belirsiz: " + String(unknown), PX, y, F_XS, C_TEXT3, C_BG), y += 15;
    }
  }
  const Sentry& st = nbGet();
  String ns = st.armed ? (st.mode == SM_WATCH ? (st.det.motion ? "Nöbet: hareket!" : "Nöbet kurulu") : "Nöbet kuruluyor") : "Nöbet kapalı";
  text(ns, PX, RD_BY - 32, F_XS, st.armed && st.det.motion ? RD_RED : C_TEXT2, C_BG);
  text(vlLinked() ? "Gözcü bağlı" : "Odaya dokun", PX, RD_BY - 18, F_XS, vlLinked() ? C_ACC : C_TEXT3, C_BG);
  agMapSig = agMapSignature();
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
  text(String(x.ble ? "Bluetooth" : rkName(k)) + (x.isNew ? " · yeni görüldü" : ""), 56, HDR_H + 30, F_XS,
       x.isNew ? C_ACC : C_TEXT2, C_BG);
  struct Row {
    const char* k;
    String v;
  };
  String v = radVendorName(x, agOui());
  String mv = x.away ? "" : radMoveText(x), rm = agRoomText(x);
  std::vector<Row> rows = {
      {"Sinyal", agSignalText(x) + (mv.length() ? " · " + mv : String(""))},
      {"Üretici", v.length() ? v : String("bilinmiyor")},
      {"IP", x.ip[0] ? radIpText(x.ip) + (x.rtt >= 0 ? " · " + String(x.rtt) + " ms" : String("")) : String("henüz yok (yalnızca dinlendi)")},
      {"MAC", macText(x.mac) + (macRandom(x.mac) ? " (gizli)" : "")},
  };
  if (rm.length()) rows.insert(rows.begin() + 1, {"Oda", rm});
  String nt = agNodeText(x);
  if (nt.length()) rows.insert(rows.begin() + 1, {"Düğümler", nt});
  if (x.ble)  // Bluetooth'ta IP ve üretici tablosu yok
    rows.erase(std::remove_if(rows.begin(), rows.end(), [](const Row& r) { return !strcmp(r.k, "IP") || !strcmp(r.k, "Üretici"); }),
               rows.end());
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
  if (!x.self) {  // son 1 dk sinyal: yükselen çizgi yaklaşıyor demek
    const int SX = 200, SY = HDR_H + 30, SW = 112, SH = 16;
    tft.drawFastHLine(SX, SY + SH, SW, C_LINE);
    int px = -1, py = 0;
    for (int i = 0; i < x.histN; i++) {
      int v = x.hist[i];
      int cx = SX + (RD_HIST - x.histN + i) * (SW - 1) / (RD_HIST - 1);
      if (!v) {
        px = -1;
        continue;
      }
      int cy = SY + SH - (constrain(v, -95, -35) + 95) * SH / 60;
      if (px >= 0) tft.drawLine(px, py, cx, cy, C_ACC);
      else tft.drawPixel(cx, cy, C_ACC);
      px = cx, py = cy;
    }
  }
  fillBg(0, RD_BY, SCR_W, SCR_H - RD_BY);
  if (x.ble) text("Bluetooth cihazının yönünü telefon bulur (DAXEN Gözcü)", 12, RD_BY + 17, F_XS, C_TEXT3, C_BG, ML_DATUM);
  else if (!x.self) {
    button(8, RD_BY + 2, 98, 30, "Adlandır", B_NORMAL, I_PENCIL);
    button(111, RD_BY + 2, 98, 30, "Yön bul", B_PRIMARY, I_TARGET);
    button(214, RD_BY + 2, 98, 30, "Ping", B_NORMAL, I_TERMINAL);
  }
}

// --- Tilki avı: yön bulma ekranı ---
static const char* agDirWord(int rel) {  // göreli açı (0 önünde, saat yönü)
  static const char* const W[] = {"önünde", "sağ önünde", "sağında", "sağ arkanda", "arkanda", "sol arkanda", "solunda", "sol önünde"};
  return W[FoxHunt::binOf(rel)];
}
static void agHuntDial() {
  const FoxHunt& h = htGet();
  const int CX = 92, CY = HDR_H + 92, R = 74;
  uint8_t op = htOpGet();
  int az = htAzimuth();
  // telefonla: üst taraf telefonun baktığı yön; dönerek: üst taraf başladığın yön
  float rot = op == HT_PHONE && az >= 0 ? -az : 0;
  tft.fillCircle(CX, CY, R + 2, C_BG);
  tft.drawCircle(CX, CY, R, C_LINE);
  tft.drawCircle(CX, CY, R / 2, C_LINE);
  int step = htStepGet();
  float lo = 0, hi = -200;
  for (int b = 0; b < HT_BINS; b++)
    if (h.cnt[b]) lo = lo ? std::min(lo, h.mean(b)) : h.mean(b), hi = std::max(hi, h.mean(b));
  for (int b = 0; b < HT_BINS; b++) {
    float a0 = (b * 45 - 18 + rot) * 3.14159265f / 180.f, a1 = (b * 45 + 18 + rot) * 3.14159265f / 180.f;
    bool cur = op == HT_TURN && step == b;
    if (!h.cnt[b] && !cur) continue;
    float t = h.cnt[b] && hi > lo ? (h.mean(b) - lo) / (hi - lo) : 0.3f;
    int len = (int)(R * (0.35f + 0.6f * t));
    uint16_t c = cur ? C_TEXT : mix565(C_SURF, C_ACC, 0.3f + 0.7f * t);
    tft.fillTriangle(CX, CY, CX + (int)(len * sinf(a0)), CY - (int)(len * cosf(a0)), CX + (int)(len * sinf(a1)),
                     CY - (int)(len * cosf(a1)), c);
  }
  float br, dp;
  if (h.result(br, dp)) {  // ok: en güçlü yön
    float a = (br + rot) * 3.14159265f / 180.f;
    int tx = CX + (int)((R - 4) * sinf(a)), ty = CY - (int)((R - 4) * cosf(a));
    uint16_t c = FoxHunt::quality(dp) == 2 ? RD_RED : FoxHunt::quality(dp) ? rgbn(0xC8, 0x96, 0x3C) : C_TEXT3;
    for (int w = -1; w <= 1; w++) tft.drawLine(CX + w, CY, tx + w, ty, c);
    float l = a + 2.6f, r2 = a - 2.6f;
    tft.fillTriangle(tx, ty, tx + (int)(12 * sinf(l)), ty - (int)(12 * cosf(l)), tx + (int)(12 * sinf(r2)), ty - (int)(12 * cosf(r2)), c);
  }
  tft.fillCircle(CX, CY, 4, C_TEXT);
  text(op == HT_PHONE ? "telefonun yönü" : "ilk baktığın yön", CX, CY - R - 4, F_XS, C_TEXT3, C_BG, BC_DATUM);
}
static void agHuntPanel() {
  const FoxHunt& h = htGet();
  const int X = 178, W = SCR_W - X - 8;
  fillBg(X, HDR_H + 4, SCR_W - X, RD_BY - HDR_H - 4);
  auto& d = agDevices();
  if (agSel >= 0 && agSel < (int)d.size()) text(fit(radTitle(d[agSel], agOui()), F_SM, W), X, HDR_H + 8, F_SM, C_TEXT, C_BG);
  int r = htRssiNow();
  uint8_t op = htOpGet();
  text(r ? String(r) + " dBm" : String("duyulmuyor"), X, HDR_H + 28, F_MD, r ? C_TEXT : C_TEXT3, C_BG);
  if (r) {
    int tr = h.trend();
    text(radMetersText(r) + (tr > 0 ? " · ısınıyor" : tr < 0 ? " · soğuyor" : ""), X, HDR_H + 54, F_XS,
         tr > 0 ? RD_RED : tr < 0 ? C_ACC : C_TEXT2, C_BG);
  }
  String l1, l2;
  float br, dp;
  bool res = h.result(br, dp);
  if (op == HT_TURN) {
    int st = htStepGet();
    if (st < 0) l1 = "Hazır ol: " + String((htStepLeftMs() + 999) / 1000), l2 = "Kartı göğsüne tut, ekran dışa baksın";
    else if (st < HT_BINS) l1 = "Işıkta 45° sağa dön", l2 = String(st + 1) + "/8 · yerinde dön";
    else l1 = res ? String("Hedef ") + agDirWord((int)br) : String("Sonuç belirsiz"), l2 = "ilk baktığın yöne göre";
  } else if (op == HT_PHONE) {
    l1 = htAzimuth() < 0 ? "Telefon pusulası bekleniyor" : "Yavaşça bir tur dön";
    l2 = String(h.filled()) + "/8 yön dolu";
    if (res && htAzimuth() >= 0) l1 = String("Hedef ") + agDirWord((int)br - htAzimuth());
  } else if (op == HT_HOT) {
    l1 = "Yürü: ışık hızlanırsa yaklaşıyorsun";
    l2 = "kırmızı yakın, mavi uzak";
  }
  text(fit(l1, F_SM, W), X, HDR_H + 76, F_SM, C_TEXT, C_BG);
  text(fit(l2, F_XS, W), X, HDR_H + 96, F_XS, C_TEXT2, C_BG);
  if (res && op != HT_HOT) {
    int q = FoxHunt::quality(dp);
    text(String(q == 2 ? "Güven iyi" : q ? "Güven zayıf" : "Belirsiz") + " · " + String((int)dp) + " dB fark", X, HDR_H + 116,
         F_XS, q == 2 ? C_TEXT : C_TEXT3, C_BG);
  }
  text(String(htPackets()) + " paket", X, HDR_H + 134, F_XS, C_TEXT3, C_BG);
}
static void agHuntDraw(bool full) {
  if (full) {
    header("Yön bul");
    fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
    fillBg(0, RD_BY, SCR_W, SCR_H - RD_BY);
    uint8_t op = htOpGet();
    button(8, RD_BY + 2, 98, 30, "Dönerek", op == HT_TURN ? B_ON : B_NORMAL);
    button(111, RD_BY + 2, 98, 30, "Sıcak-soğuk", op == HT_HOT ? B_ON : B_NORMAL);
    button(214, RD_BY + 2, 98, 30, "Telefonla", !vlLinked() ? B_DISABLED : op == HT_PHONE ? B_ON : B_NORMAL);
  }
  agHuntDial();
  agHuntPanel();
}
static void agHuntGo(uint8_t op) {
  auto& d = agDevices();
  if (agSel < 0 || agSel >= (int)d.size()) return;
  if (!htStart(d[agSel].mac, op)) {
    toast("Yön bulma başlamadı (Wi-Fi ya da cihaz yok)");
    return;
  }
  agHunt = true;
  agHuntDraw(true);
}

static void agDraw(bool full) {
  if (agHunt) {
    agHuntDraw(full);
    return;
  }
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
  else if (agTab == 1) agDrawList();
  else agDrawMap();
  agDrawBottom();
  agLastCount = agDevices().size();
  agLastProg = agProgress();
}

static void agTick() {
  uint32_t ms = millis();
  if (agHunt && !shellOverlayActive()) {
    if (htOpGet() == HT_OFF) {  // telefondan bitirildi ya da Wi-Fi gitti
      agHunt = false;
      agDraw(true);
      return;
    }
    if (ms - agHuntAt >= 200 && !(toastUntil && (int32_t)(toastUntil - ms) > 0)) agHuntAt = ms, agHuntDial(), agHuntPanel();
    return;
  }
  if (agDetail || shellOverlayActive()) return;
  if (toastUntil && (int32_t)(toastUntil - ms) > 0) return;
  int p = agProgress();
  if (p < 0 && agLastProg < 0) {  // tarama yok: sinyaller 2 sn'de bir tazelenir
    if (ms - agLiveAt < 2000) return;
    agLiveAt = ms;
    if (agTab == 0) agDrawScope(), agDrawPanel();
    else if (agTab == 2) {
      if (agMapSignature() != agMapSig) agDrawMap();
    } else agDrawList();
    agDrawTabs();
    return;
  }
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
  } else if (agTab == 1 && more) agDrawList();
  else if (agTab == 2 && more) agDrawMap();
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
  if (y < RD_BY || agSel < 0 || agSel >= (int)d.size() || d[agSel].self || d[agSel].ble) return;
  if (x >= 109 && x < 212) {
    agHuntGo(HT_TURN);
    alertBox("Yön bul",
             "Kartı göğsüne tut, ekran dışa baksın. Vücudun sinyali söndürür: hedef arkanda kalınca sinyal düşer. "
             "3 sn sonra her beyaz ışıkta 45° sağa dön (8 kez, tam tur). Ok hedefin yönünü gösterir. Başka bir "
             "yerden bir daha bulursan DAXEN Gözcü iki yönü haritada kesiştirir.");
    return;
  }
  if (x < 109) {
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
  if (agHunt) {
    if (y < RD_BY) return;
    if (x >= 212 && !vlLinked()) {
      toast("Önce telefonda DAXEN Gözcü'yü aç");
      return;
    }
    agHuntGo(x < 109 ? HT_TURN : x < 212 ? HT_HOT : HT_PHONE);
    return;
  }
  if (agDetail) {
    agTapDetail(x, y);
    return;
  }
  if (y >= HDR_H && y < HDR_H + 28 && x < 170) {
    agTab = segmentedHit(x, 8, 160, 3);
    agTop = 0;
    agMapRoom = 0;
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
  if (agTab == 2 && y >= HDR_H + 28) {  // odaya dokun: o odadaki cihazlar
    const VaneMap* m = vlMap();
    if (!m || x >= 208) return;
    int cx = agBx + (x - agMx) / std::max(1, agCs), cy = agBy + (y - agMy) / std::max(1, agCs);
    int r = x < agMx || y < agMy ? 0 : m->room(cx, cy);
    agMapRoom = r == agMapRoom ? 0 : r;
    agDrawMap();
    return;
  }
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
  std::vector<int16_t> lx, ly;
  agLayout(lx, ly);
  for (size_t i = 0; i < d.size(); i++) {
    int px = lx[i], py = ly[i];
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
  if (agHunt) {
    agHunt = false;
    htStop();
    agDraw(true);
    return true;
  }
  if (!agDetail) return false;
  agDetail = false;
  agDraw(true);
  return true;
}

static void agOpenApp() {
  agDetail = false;
  agHunt = false;
  agSel = -1;
  agTop = 0;
  agLastProg = -2;
  agOpen(true);
}
static void agCloseApp() {
  if (agHunt) htStop();
  agHunt = false;
  agOpen(false);
}

static const App APP_RADAR = {"Ağ Radarı", "Radar", I_RADAR, agOpenApp, agDraw, agTap, nullptr, agSwipe, nullptr, agTick, agBack, agCloseApp};
