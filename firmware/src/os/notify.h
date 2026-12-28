#pragma once
// Bildirim çekmecesi: Nöbetçi alarmları, Radar'da yeni cihazlar, çalan alarmlar, güncellemeler, Lua
// uygulamalarının bildirimleri. Son 40'ı RAM'de; SD'de /daxen/sys/bildirim.txt (açılışta okunur).
// Açmak: üst kenarın solundan aşağı kaydır, ya da sistem menüsündeki zil. Durum çubuğunda okunmamış sayısı.
#define NOTICE_FILE "/daxen/sys/bildirim.txt"
static const int NOTICE_MAX = 40;
struct Notice {
  uint32_t t;  // Unix saati (saat bilinmiyorsa 0)
  uint8_t icon;
  String msg;
};
static std::vector<Notice> notices;  // eskiden yeniye
static uint8_t noticeUnread = 0;
static bool noticeDirty = false, noticeLoaded = false;

static void noticeLoad() {
#ifdef DX_MUSIC
  return;  // müzik oturumunda bildirim yok: bellek ve SD Bluetooth'a ve çalara
#endif
  if (noticeLoaded || !sdOk) return;
  noticeLoaded = true;
  File f = SD.open(NOTICE_FILE);
  if (!f) return;
  std::vector<Notice> v;
  while (f.available()) {
    String l = f.readStringUntil('\n');
    int a = l.indexOf('\t'), b = l.indexOf('\t', a + 1);
    if (a < 0 || b < 0) continue;
    v.push_back({(uint32_t)strtoul(l.substring(0, a).c_str(), nullptr, 10), (uint8_t)l.substring(a + 1, b).toInt(), l.substring(b + 1)});
    if ((int)v.size() > NOTICE_MAX) v.erase(v.begin());
  }
  f.close();
  Lock l;
  v.insert(v.end(), notices.begin(), notices.end());  // açılıştan beri gelenler sonda
  while ((int)v.size() > NOTICE_MAX) v.erase(v.begin());
  notices.swap(v);
}

// Her görevden çağrılabilir; SD'ye kabuk yazar (noticeTick)
static void notify(uint8_t icon, const String& msg) {
#ifdef DX_MUSIC
  return;
#endif
  Lock l;
  uint32_t t = timeOk() ? (uint32_t)time(nullptr) : 0;
  String m = msg;
  m.replace("\t", " ");
  m.replace("\n", " ");
  notices.push_back({t, icon, m.substring(0, 90)});
  if ((int)notices.size() > NOTICE_MAX) notices.erase(notices.begin());
  if (noticeUnread < 99) noticeUnread++;
  noticeDirty = true;
}

static void noticeSave() {
  if (!sdOk) return;
  std::vector<Notice> v;
  {
    Lock l;
    v = notices;
    noticeDirty = false;
  }
  if (!SD.exists("/daxen/sys")) {
    if (!SD.exists("/daxen")) SD.mkdir("/daxen");
    SD.mkdir("/daxen/sys");
  }
  File f = SD.open(NOTICE_FILE, FILE_WRITE);
  if (!f) return;
  for (auto& n : v) f.print(String(n.t) + "\t" + String(n.icon) + "\t" + n.msg + "\n");
  f.close();
}

// Açılışta yeni sürüme geçildiyse bildirir (NVS'deki son sürümle karşılaştırır)
#ifdef DX_DAXEN
static bool noticeFwYeni = false;  // bu açılışta yeni sürüm var (os/soz.h)
#endif
static void noticeBootCheck() {
  Lock l;
  prefs.begin("cs", false);
  uint32_t last = prefs.getUInt("lastfw", 0);
  if (last != FW_BUILD) prefs.putUInt("lastfw", FW_BUILD);
  prefs.end();
#ifdef DX_DAXEN
  noticeFwYeni = last && last != FW_BUILD;
#endif
  if (last && last != FW_BUILD) notify(I_UPDATE, "Yazılım güncellendi: fw-v" + String(FW_BUILD));
}

static String noticeWhen(uint32_t t) {
  if (!t) return "";
  time_t tt = t;
  struct tm a, now;
  localtime_r(&tt, &a);
  if (!localNow(now)) return fmtHM(a.tm_hour, a.tm_min);
  if (a.tm_yday == now.tm_yday && a.tm_year == now.tm_year) return fmtHM(a.tm_hour, a.tm_min);
  if (now.tm_yday - a.tm_yday == 1 && a.tm_year == now.tm_year) return "dün " + fmtHM(a.tm_hour, a.tm_min);
  return String(a.tm_mday) + " " + String(AY_ADI[a.tm_mon]).substring(0, 3);
}

// --- Çekmece (pencere) ---
static int ntFirst = 0;  // en yeniden sayılarak
static const int NT_ROW = 32, NT_Y = 32, NT_ROWS = 6;

static void noticeDraw() {
  btnClear();
  fillBg(0, 0, SCR_W, SCR_H);
  drawIcon(I_BELL, 8, 6, 18, C_ACC, C_BG);
  text("Bildirimler", 32, 15, F_MD, C_TEXT, C_BG, ML_DATUM);
  std::vector<Notice> v;
  {
    Lock l;
    v = notices;
  }
  if (!v.empty()) button(226, 3, 88, 24, "Temizle", B_NORMAL);
  hline(0, 29, SCR_W);
  int n = v.size();
  ntFirst = constrain(ntFirst, 0, std::max(0, n - 1));
  if (!n) {
    drawIcon(I_BELL, 140, 80, 40, C_LINE, C_BG);
    text("Bildirim yok", 160, 140, F_SM, C_TEXT3, C_BG, MC_DATUM);
    text("Nöbetçi, Radar, alarm ve güncellemeler burada birikir", 160, 162, F_XS, C_TEXT3, C_BG, MC_DATUM);
  }
  for (int r = 0; r < NT_ROWS && ntFirst + r < n; r++) {
    const Notice& e = v[n - 1 - ntFirst - r];
    int y = NT_Y + r * NT_ROW;
    bool fresh = ntFirst + r < noticeUnread;
    drawIcon(e.icon, 8, y + 7, 18, fresh ? iconTint(e.icon) : C_TEXT3, C_BG);
    String w = noticeWhen(e.t);
    int ww = w.length() ? textW(w, F_XS) + 8 : 0;
    text(fit(e.msg, F_SM, 276 - ww), 34, y + NT_ROW / 2, F_SM, fresh ? C_TEXT : C_TEXT2, C_BG, ML_DATUM);
    if (ww) text(w, 312, y + NT_ROW / 2, F_XS, C_TEXT3, C_BG, MR_DATUM);
    hline(34, y + NT_ROW - 1, 278);
  }
  if (n > NT_ROWS) {  // sayfa
    int y = NT_Y + NT_ROWS * NT_ROW + 4;
    iconButton(8, y, 26, I_UP, ntFirst > 0 ? B_NORMAL : B_DISABLED);
    iconButton(40, y, 26, I_DOWN, ntFirst + NT_ROWS < n ? B_NORMAL : B_DISABLED);
    text(String(ntFirst + 1) + "–" + String(std::min(n, ntFirst + NT_ROWS)) + " / " + String(n), 76, y + 13, F_XS, C_TEXT3, C_BG, ML_DATUM);
  }
  text("Yukarı kaydır: kapat", 312, 228, F_XS, C_TEXT3, C_BG, MR_DATUM);
}

static void noticeClose() {
  noticeUnread = 0;
  ov = Overlay();
  shellRedraw(true);
}

static void noticeTap(int x, int y) {
  if (y < 30) {
    if (x >= 226) {
      dialog("Bildirimler silinsin mi?", "Hepsi kart ve SD'den silinir.", {"Vazgeç", "Sil"}, [](int c) {
        if (c == 1) {
          {
            Lock l;
            notices.clear();
            noticeUnread = 0;
          }
          noticeSave();
        }
      }, 1);
    } else {
      noticeClose();
    }
    return;
  }
  int n;
  {
    Lock l;
    n = notices.size();
  }
  int by = NT_Y + NT_ROWS * NT_ROW + 4;
  if (n > NT_ROWS && y >= by - 2 && x < 70) {
    ntFirst = x < 37 ? std::max(0, ntFirst - NT_ROWS) : std::min(n - 1, ntFirst + NT_ROWS);
    noticeDraw();
    return;
  }
  noticeClose();
}

static void noticeOpen() {
  if (kbm.active || ringOn) return;
  noticeLoad();
  ov = Overlay();
  ov.kind = OV_PANEL;
  ov.pdraw = noticeDraw;
  ov.ptap = noticeTap;
  toastUntil = 0;
  ntFirst = 0;
  noticeDraw();
}

// Kabuk döngüsünden: bekleyen kayıtları SD'ye yazar (seyrek)
static void noticeTick() {
  static uint32_t last = 0;
  if (!noticeDirty || millis() - last < 3000) return;
  last = millis();
  noticeLoad();
  noticeSave();
}
