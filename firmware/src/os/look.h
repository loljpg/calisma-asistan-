#pragma once
// DAXEN VANE · Görünüm: tema, saat yüzü, bekleme ekranı, ana ekran kutucuğu ve resmi, geçişler,
// renkli simgeler, dokununca ışık, başlatıcı sırası. Aynı ayarlar web panelinden de değişir
// (sys/web.h → /gorunum) ve ayar yedeğine girer (sys/backup.h, "gorunum").

static void tourStart();  // os/tour.h

static const char* const FACE_NAMES[] = {"Dijital", "Analog", "Yazıyla"};
static const char* const SAVER_NAMES[] = {"Kapalı", "Büyük saat", "Analog saat", "Kayan yazı", "Resim"};
static const uint8_t SAVER_MINS[] = {1, 3, 5, 10, 15, 30};

enum LookPage : uint8_t { LK_MAIN, LK_THEME, LK_PICK };
static uint8_t lkPage = LK_MAIN;
static int lkFirst = 0;  // ana listede ilk görünen satır
static const int LK_ROW = 42, LK_VIS = (SCR_H - HDR_H) / LK_ROW;

// Resim seçici (SD'de .jpg, .bmp, .gif)
struct LkFile {
  String name;
  bool dir;
};
static std::vector<LkFile> lkFiles;
static String lkDir = "/";
static int lkPickFirst = 0;
static const int LK_PROW = 35, LK_PVIS = (SCR_H - HDR_H) / LK_PROW;

static bool lkImgExt(const String& n) {
  String l = n;
  l.toLowerCase();
  return l.endsWith(".jpg") || l.endsWith(".jpeg") || l.endsWith(".bmp") || l.endsWith(".gif");
}

static void lkLoadDir() {
  lkFiles.clear();
  lkPickFirst = 0;
  if (lkDir != "/") lkFiles.push_back({"..", true});
  if (!sdOk) return;
  File d = SD.open(lkDir);
  if (!d) return;
  for (File f = d.openNextFile(); f && lkFiles.size() < 120; f = d.openNextFile()) {
    LkFile e{baseName(f.name()), f.isDirectory()};
    f.close();
    if (e.name.startsWith(".") || e.name == "System Volume Information") continue;
    if (e.dir || lkImgExt(e.name)) lkFiles.push_back(e);
  }
  d.close();
#ifdef DX_DAXEN
  int ust = lkDir != "/" ? 1 : 0;
  sirala(lkFiles.data() + ust, lkFiles.size() - ust, [](const LkFile& a, const LkFile& b) {
#else
  std::sort(lkFiles.begin() + (lkDir != "/" ? 1 : 0), lkFiles.end(), [](const LkFile& a, const LkFile& b) {
#endif
    if (a.dir != b.dir) return a.dir;
    return a.name < b.name;
  });
}

enum LkRow : uint8_t {
  LR_THEME, LR_FACE, LR_SAVER, LR_SAVMIN, LR_SAVTXT, LR_TILE, LR_IMG, LR_ICOL,
#ifndef DX_DAXEN
  LR_CAT,
#endif
  LR_ORDER, LR_WEB, LR_TOUR, LR_N
};

static String lkRowValue(int r) {
  switch (r) {
    case LR_THEME: return THEMES[cfg.theme < THEME_N ? cfg.theme : 0].name;
    case LR_FACE: return FACE_NAMES[cfg.face % 3];
    case LR_SAVER: return SAVER_NAMES[cfg.saver % 5];
    case LR_SAVMIN: return String(cfg.saverMin) + " dk";
    case LR_SAVTXT: return cfg.saverText;
    case LR_TILE: return TILE_NAMES[cfg.tile % 6];
    case LR_IMG: return cfg.homeImg.length() ? baseName(cfg.homeImg) : String("Yok");
    case LR_ICOL: return cfg.iconColor ? "Açık" : "Kapalı";
    default: return "";
  }
}

static void lkDrawRow(int r, int y) {
  static const char* const T[LR_N] = {"Tema",           "Saat yüzü",         "Bekleme ekranı",          "Bekleme süresi",
                                      "Bekleme yazısı", "Ana ekran kutucuğu", "Resim",
                                      "Renkli simgeler",
#ifndef DX_DAXEN
                                      "Kahramanın kimlik kartı",
#endif
                                      "Başlatıcı sırasını sıfırla",
                                      "Web paneli",     "Tanıtım turu"};
  static const uint8_t IC[LR_N] = {I_DISPLAY, I_CLOCK, I_MOON,  I_STOPWATCH, I_TEXT, I_TILES, I_PHOTO,
                                   I_APPS,
#ifndef DX_DAXEN
                                   I_HEART,
#endif
                                   I_LIST, I_WIFI,  I_FLAG};
  bool chev = r == LR_IMG || r == LR_THEME ||
#ifndef DX_DAXEN
              r == LR_CAT ||
#endif
              r == LR_WEB || r == LR_TOUR;
  listRow(y, LK_ROW, IC[r], T[r], "", lkRowValue(r), chev);
  if (r == LR_THEME) tft.fillCircle(SCR_W - 40 - textW(lkRowValue(r), F_SM) - 12, y + LK_ROW / 2, 6, C_ACC);
  btnReg(0, y, SCR_W, LK_ROW - 1, C_BG, C_BG);
}

static void lkDrawMain() {
  lkFirst = constrain(lkFirst, 0, std::max(0, (int)LR_N - LK_VIS));
  for (int i = 0; i < LK_VIS; i++) {
    int r = lkFirst + i, y = HDR_H + i * LK_ROW;
    if (r < LR_N) lkDrawRow(r, y);
    else fillBg(0, y, SCR_W, LK_ROW);
  }
  fillBg(0, HDR_H + LK_VIS * LK_ROW, SCR_W, SCR_H - HDR_H - LK_VIS * LK_ROW);
  scrollBar(HDR_H, LK_VIS * LK_ROW, lkFirst, LK_VIS, LR_N);
}

// Tema: 8 renk, 4 × 2 kare
static void lkDrawTheme() {
  fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  const int cw = SCR_W / 4, ch = (SCR_H - HDR_H) / 2;
  for (int i = 0; i < THEME_N; i++) {
    int cx = (i % 4) * cw, cy = HDR_H + (i / 4) * ch;
    bool on = i == cfg.theme;
    if (on) tft.fillRoundRect(cx + 4, cy + 4, cw - 8, ch - 8, 8, C_SURF);
    tft.fillCircle(cx + cw / 2, cy + ch / 2 - 12, 22, THEMES[i].acc);
    if (on) tft.drawCircle(cx + cw / 2, cy + ch / 2 - 12, 26, C_TEXT);
    text(THEMES[i].name, cx + cw / 2, cy + ch - 22, F_SM, on ? C_TEXT : C_TEXT2, on ? C_SURF : C_BG, MC_DATUM);
    btnReg(cx + 4, cy + 4, cw - 8, ch - 8, on ? C_SURF : C_BG, on ? C_SURF : C_BG);
  }
}

static void lkDrawPick() {
  for (int i = 0; i < LK_PVIS; i++) {
    int k = lkPickFirst + i, y = HDR_H + i * LK_PROW;
    if (k >= (int)lkFiles.size()) {
      fillBg(0, y, SCR_W, LK_PROW);
      continue;
    }
    const LkFile& f = lkFiles[k];
    bool cur = !f.dir && joinPath(lkDir, f.name) == cfg.homeImg;
    listRow(y, LK_PROW, f.dir ? I_FOLDER : I_PHOTO, f.name == ".." ? String("Üst klasör") : f.name, "", cur ? "Seçili" : "", f.dir);
    btnReg(0, y, SCR_W, LK_PROW - 1, C_BG, C_BG);
  }
  fillBg(0, HDR_H + LK_PVIS * LK_PROW, SCR_W, SCR_H - HDR_H - LK_PVIS * LK_PROW);
  if (lkFiles.empty() || (lkFiles.size() == 1 && lkDir != "/"))
    text(sdOk ? "Bu klasörde resim yok (.jpg .bmp .gif)" : "SD kart takılı değil", SCR_W / 2, HDR_H + 120, F_SM, C_TEXT3, C_BG,
         MC_DATUM);
  scrollBar(HDR_H, LK_PVIS * LK_PROW, lkPickFirst, LK_PVIS, lkFiles.size());
}

static void lookDraw(bool full) {
  if (full) header(lkPage == LK_THEME ? "Tema" : lkPage == LK_PICK ? (lkDir == "/" ? String("Resim seç") : baseName(lkDir)) : "Görünüm");
  else btnClear();
  if (lkPage == LK_THEME) lkDrawTheme();
  else if (lkPage == LK_PICK) lkDrawPick();
  else lkDrawMain();
}

static void lkChanged(bool redrawAll = false) {
  saveConfig();
  if (redrawAll) shellRedraw(true);
  else lookDraw(false);
}

static void lkGo(uint8_t p) {
  lkPage = p;
  if (p == LK_PICK) {
    lkDir = cfg.homeImg.length() ? dirName(cfg.homeImg) : String("/");
    if (!lkDir.length()) lkDir = "/";
    lkLoadDir();
  }
  lookDraw(true);
}

static void lkTapRow(int r) {
  switch (r) {
    case LR_THEME: lkGo(LK_THEME); break;
    case LR_FACE:
      menu("Saat yüzü", {FACE_NAMES[0], FACE_NAMES[1], FACE_NAMES[2]}, [](int c) {
        cfg.face = c;
        lkChanged();
      }, cfg.face);
      break;
    case LR_SAVER:
      menu("Bekleme ekranı", {SAVER_NAMES[0], SAVER_NAMES[1], SAVER_NAMES[2], SAVER_NAMES[3], SAVER_NAMES[4]}, [](int c) {
        cfg.saver = c;
        lkChanged();
        if (c == 4 && !cfg.homeImg.length()) toast("Resim satırından bir resim seç");
      }, cfg.saver);
      break;
    case LR_SAVMIN: {
      std::vector<String> o;
      int hl = -1;
      for (size_t i = 0; i < sizeof SAVER_MINS; i++) {
        o.push_back(String(SAVER_MINS[i]) + " dakika");
        if (SAVER_MINS[i] == cfg.saverMin) hl = i;
      }
      menu("Ne kadar dokunulmazsa", o, [](int c) {
        cfg.saverMin = SAVER_MINS[c];
        lkChanged();
      }, hl);
      break;
    }
    case LR_SAVTXT:
      textInput("Kayan yazı", cfg.saverText, [](const String& v) {
        String s = v;
        s.trim();
        cfg.saverText = s.length() ? s.substring(0, 60) : String("DAXEN VANE");
        saveConfig();
      }, false, 60);
      break;
    case LR_TILE:
      menu("Ana ekran kutucuğu", {TILE_NAMES[0], TILE_NAMES[1], TILE_NAMES[2], TILE_NAMES[3], TILE_NAMES[4], TILE_NAMES[5]},
           [](int c) {
             cfg.tile = c;
             lkChanged();
             if (c == 4 && !cfg.homeImg.length()) toast("Resim satırından bir resim seç");
             if (c == 5) toast("Lua uygulaması sistem.kutucuk() ile yazar");
           }, cfg.tile);
      break;
    case LR_IMG:
      if (cfg.homeImg.length())
        menu(baseName(cfg.homeImg), {"Başka resim seç", "Resmi kaldır"}, [](int c) {
          if (c == 0) lkGo(LK_PICK);
          else {
            cfg.homeImg = "";
            lkChanged();
          }
        });
      else lkGo(LK_PICK);
      break;
    case LR_ICOL: cfg.iconColor = !cfg.iconColor; lkChanged(); break;
#ifndef DX_DAXEN
    case LR_CAT: heroCardOpen(); break;
#endif
    case LR_ORDER:
      menu("Başlatıcı", {"Sırayı ve sık kullanılanları sıfırla", "Vazgeç"}, [](int c) {
        if (c) return;
        cfg.lnOrder = "";
        cfg.lnFav = "";
        lkChanged();
        toast("Başlatıcı ilk hâline döndü");
      });
      break;
    case LR_WEB:
#ifndef DX_MUSIC
      if (!wifiConnected()) {
        toast("Önce Wi-Fi'ye bağlan");
        break;
      }
      if (!webRunning() && !webStart()) {
        toast("Web sunucusu açılamadı: " + webError());
        break;
      }
      alertBox("Web paneli", "Tarayıcıda aç: http://" + wifiIp() + "/gorunum\nGiriş kodu: " + webCode() +
                                 "\nTema, saat, sıra ve Wi-Fi buradan da değişir.");
#else
      toast("Web paneli Araçlar oturumunda");
#endif
      break;
    case LR_TOUR: tourStart(); break;
  }
}

static void lookTap(int x, int y) {
  if (y < HDR_H) return;
  if (lkPage == LK_THEME) {
    const int cw = SCR_W / 4, ch = (SCR_H - HDR_H) / 2;
    int i = (y - HDR_H) / ch * 4 + x / cw;
    if (i < 0 || i >= THEME_N) return;
    cfg.theme = i;
    themeApply(cfg.theme);
    saveConfig();
    lookDraw(true);
    return;
  }
  if (lkPage == LK_PICK) {
    int k = lkPickFirst + (y - HDR_H) / LK_PROW;
    if (k < 0 || k >= (int)lkFiles.size()) return;
    LkFile f = lkFiles[k];
    if (f.dir) {
      lkDir = f.name == ".." ? dirName(lkDir) : joinPath(lkDir, f.name);
      if (!lkDir.length()) lkDir = "/";
      lkLoadDir();
      lookDraw(true);
      return;
    }
    cfg.homeImg = joinPath(lkDir, f.name);
    saveConfig();
    lkPage = LK_MAIN;
    lookDraw(true);
    toast(cfg.tile == 4 || cfg.saver == 4 ? "Resim seçildi" : "Resim seçildi. Kutucuk ya da bekleme ekranında Resim'i seç");
    return;
  }
  int r = lkFirst + (y - HDR_H) / LK_ROW;
  if (r >= 0 && r < LR_N) lkTapRow(r);
}

static void lookSwipe(int dir) {
  if (dir != SW_UP && dir != SW_DOWN) return;
  int step = dir == SW_UP ? 1 : -1;
  if (lkPage == LK_PICK) {
    int mx = std::max(0, (int)lkFiles.size() - LK_PVIS);
    int n = constrain(lkPickFirst + step * (LK_PVIS - 1), 0, mx);
    if (n == lkPickFirst) return;
    lkPickFirst = n;
  } else if (lkPage == LK_MAIN) {
    int n = constrain(lkFirst + step * (LK_VIS - 1), 0, std::max(0, (int)LR_N - LK_VIS));
    if (n == lkFirst) return;
    lkFirst = n;
  } else {
    return;
  }
  lookDraw(false);
}

static bool lookBack() {
  if (lkPage == LK_PICK && lkDir != "/") {
    lkDir = dirName(lkDir);
    if (!lkDir.length()) lkDir = "/";
    lkLoadDir();
    lookDraw(true);
    return true;
  }
  if (lkPage != LK_MAIN) {
    lkPage = LK_MAIN;
    lookDraw(true);
    return true;
  }
  return false;
}

static void lookOpen() {
  lkPage = LK_MAIN;
  lkFirst = 0;
}
static void lookClose() {
  lkFiles.clear();
  lkFiles.shrink_to_fit();
}


static const App APP_LOOK = {"Görünüm", "Görünüm", I_EYE, lookOpen, lookDraw, lookTap, nullptr, lookSwipe, nullptr, nullptr, lookBack, lookClose};
