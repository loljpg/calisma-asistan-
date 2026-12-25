#pragma once
// Elle yazı klavyesinin ekranları (docs/klavye.md): yazma, simgeler, ayarlar, bağlanma, öğretme.
// Ortak arayüz parçaları (ui/theme.h, ui/icons.h, ui/widgets.h) kullanılır; yazı tipleri yazılımın içindedir.
#include "kv_core.h"

enum KvScr : uint8_t { KS_WRITE, KS_SYM, KS_MENU, KS_LINK, KS_TEACH, KS_TEACHW };
static KvScr kvScr = KS_WRITE;
// Dışarının sağladıkları (klavye_main.cpp; bilgisayarda klavye_host.cpp)
static bool kvLinked();              // bir cihaz bağlı ve şifreli
static String kvPeer();              // bağlı cihazın adresi; yoksa ""
static void kvLinkSwitch();          // bağlı cihazı bırak, başkasını bekle
static void kvLinkForget();          // bütün eşleşmeleri sil
static void kvSaveSet();             // ayarlar NVS'ye
static void kvOwnRewrite();          // örnekler dosyaya baştan yazılır
static void kvExit();                // Araçlar'a dön
#define KV_NAME "DAXEN Klavye"

static const int KY_BOX = 27, KY_CHIP = 159, KH_CHIP = 38, KY_KEY = 201, KH_KEY = 38;
static uint16_t kvPaper, kvGuide;  // yazma kutusunun zemini ve kılavuz çizgileri
static uint32_t kvRevSeen = 0;
static uint8_t kvInkSeen[2] = {0, 0};  // kutuda çizim var mı
static int8_t kvKeyDown = -1;
static uint32_t kvKeyAt = 0, kvRepAt = 0, kvFlashAt = 0;
static int8_t kvFlashKey = -1;
static uint8_t kvPrevShift = 9, kvPrevMode = 9;
static bool kvPrevLink = false;

static String kvStr(uint16_t c) {
  char b[4];
  kvUtf8(c, b);
  return String(b);
}

// Titremesiz tek renk yazı: ara bellekte (ui/theme.h spr, 16 düzey) çizilir. w ≤ 264, h ≤ 52
static void kvCell(const String& s, Font f, int x, int y, int w, int h, uint16_t fg, uint16_t bg, uint8_t align = TC_DATUM, uint16_t border = 0) {
  int tw = textW(s, f), ty = (h - fontHeight(f)) / 2 + 1;
  if (!sprOk) {
    tft.fillRect(x, y, w, h, bg);
    text(s, align == TC_DATUM ? x + w / 2 : align == TR_DATUM ? x + w : x, y + ty, f, fg, bg, align);
  } else {
    sprPalN = 16;
    for (int i = 0; i < 16; i++) sprPal[i] = i == 15 ? fg : fontBlend(i * 17, fg, bg), spr.setPaletteColor(i, sprPal[i]);
    spr.fillRect(0, 0, w, h, 0);
    fontDraw<TFT_eSprite, true>(spr, f, s, align == TC_DATUM ? (w - tw) / 2 : align == TR_DATUM ? w - tw : 0, ty, 15, 0, TL_DATUM);
    spr.pushSprite(x, y, 0, 0, w, h);
  }
  if (border) tft.drawRect(x, y, w, h, border);
}

// --- Yazma ekranı ---
static void kvDrawTop() {
  int x0 = 30, w = 260;
  bool link = kvLinked();
  tft.fillRect(0, 0, 28, 26, C_BG);
  drawIcon(I_BT, 4, 4, 18, link ? C_ACC : C_TEXT3, C_BG);
  if (!KV.tailN && !(KV.box >= 0 && KV.ansOk)) {
    kvCell(link ? "Kutulara yaz" : "Bağlı değil · nasıl bağlanır?", F_SM, x0, 1, w, 24, link ? C_TEXT3 : C_TEXT2, C_BG, TL_DATUM);
    return;
  }
  // Bekleyen harf vurgu renginde, sonda
  String p = KV.box >= 0 && KV.ansOk ? kvStr(KV.fix ? (KV.fixUp ? kvUpper(KV.ans.ch[0]) : KV.ans.ch[0]) : kvCase(KV.ans.ch[0])) : String("");
  int pw = p.length() ? textW(p, F_MD) + 3 : 0, n = KV.tailN - (KV.fix && KV.box >= 0 && pw ? 1 : 0), from = n, tw = 0;
  while (from > 0) {
    int cw = textW(kvStr(KV.tail[from - 1]), F_MD);
    if (KV.tail[from - 1] == ' ') cw = std::max(cw, 5);
    if (tw + cw > w - pw - 10) break;
    tw += cw, from--;
  }
  String s;
  for (int i = from; i < n; i++) s += kvStr(KV.tail[i]);
  tw = textW(s, F_MD);
  kvCell(s, F_MD, x0, 1, w, 24, C_TEXT, C_BG, TL_DATUM);
  if (pw) kvCell(p, F_MD, x0 + tw + 1, 1, pw, 24, C_ACC, C_BG, TL_DATUM);
  tft.fillRect(x0 + tw + pw + 2, 5, 2, 16, C_ACC);
}
static void kvDrawBox(int b) {
  int x = b * KV_BW + 2, w = KV_BW - 4;
  tft.fillRect(x, KY_BOX, w, KV_BH, kvPaper);
  tft.drawRect(x, KY_BOX, w, KV_BH, C_LINE);
  // kılavuz: küçük harfin üstü ve yazının oturduğu çizgi (ı ile l'yi boyları ayırır)
  for (int i = x + 6; i < x + w - 6; i += 6) {
    tft.drawFastHLine(i, KY_BOX + KV_BH * 45 / 100, 2, kvGuide);
    tft.drawFastHLine(i, KY_BOX + KV_BH * 80 / 100, 3, kvGuide);
  }
  kvInkSeen[b] = 0;
}
static void kvSeg(int x0, int y0, int x1, int y1) {
  x0 = constrain(x0, 5, 314), x1 = constrain(x1, 5, 314), y0 = KY_BOX + constrain(y0, 3, KV_BH - 4), y1 = KY_BOX + constrain(y1, 3, KV_BH - 4);
  tft.drawWideLine(x0, y0, x1, y1, 3, C_TEXT, kvPaper);
  tft.fillRect(x0 - 1, y0 - 1, 3, 3, C_TEXT);  // ek yeri: yumuşatılmış ucun koyu kenarı görünmesin
}
static void kvDrawInk(int b) {
  const HwInk& k = KV.ink[b];
  for (int s = 0; s < k.ns; s++)
    for (int i = k.at[s]; i < k.at[s + 1]; i++) {
      int j = i > k.at[s] ? i - 1 : i;
      kvSeg(k.x[j] + b * KV_BW, k.y[j], k.x[i] + b * KV_BW, k.y[i]);
    }
  kvInkSeen[b] = k.ns > 0;
}
static int kvChipW() { return SCR_W / KV_CHIPS; }
static void kvDrawChips() {
  int w = kvChipW();
  for (int i = 0; i < KV_CHIPS; i++) {
    bool on = KV.ansOk && i < KV.ans.n && KV.ans.p[0] > 0;
    uint16_t c = on ? KV.ans.ch[i] : 0;
    if (on) c = (KV.sent || KV.fix) ? ((KV.fix ? KV.fixUp : KV.sentCh != kvLower(KV.sentCh)) ? kvUpper(c) : c) : kvCase(c);
    kvCell(c ? kvStr(c) : String(""), F_LG, i * w + 2, KY_CHIP, w - 3, KH_CHIP, i ? C_TEXT2 : C_TEXT, i || !on ? C_BG : C_ACCBG, TC_DATUM,
           on ? (i ? C_LINE : C_ACC) : C_SURF);
  }
}
struct KvKeyRect {
  int16_t x, w;
};
static const KvKeyRect KV_KEYS[6] = {{0, 46}, {48, 48}, {98, 44}, {144, 84}, {230, 42}, {274, 46}};
enum : int8_t { KK_SHIFT = 0, KK_MODE, KK_SYM, KK_SPACE, KK_BACK, KK_ENTER };
static void kvDrawKey(int i, bool hi = false) {
  int x = KV_KEYS[i].x, w = KV_KEYS[i].w, y = KY_KEY, h = KH_KEY, cx = x + w / 2, cy = y + h / 2;
  bool on = hi || (i == KK_SHIFT && KV.shift) || (i == KK_SYM && kvScr == KS_SYM) || (i == KK_MODE && kvScr == KS_WRITE && KV.mode == KV_NUM);
  uint16_t bg = on ? C_ACCBG : C_SURF, fg = on ? C_TEXT : C_TEXT2;
  panel(x, y, w, h, bg, on ? C_ACC : C_LINE);
  if (i == KK_SHIFT) {
    drawIcon(I_UP, cx - 10, cy - 11, 20, fg, bg);
    if (KV.shift == 2) tft.fillRect(cx - 8, cy + 10, 16, 2, C_ACC);  // kilitli
  } else if (i == KK_MODE) {
    text(kvScr == KS_SYM ? "yaz" : KV.mode == KV_NUM ? "abc" : "123", cx, cy + 1, F_SM, fg, bg, MC_DATUM);
  } else if (i == KK_SYM) {
    text(".,?!", cx, cy + 1, F_SM, fg, bg, MC_DATUM);
  } else if (i == KK_SPACE) {
    text("boşluk", cx, cy + 1, F_SM, fg, bg, MC_DATUM);
  } else if (i == KK_BACK) {
    text("sil", cx, cy + 1, F_SM, fg, bg, MC_DATUM);
  } else {  // Enter: aşağı inip sola dönen ok
    tft.drawWideLine(cx + 9, cy - 8, cx + 9, cy + 3, 2, fg, bg);
    tft.drawWideLine(cx + 9, cy + 3, cx - 8, cy + 3, 2, fg, bg);
    tft.drawWideLine(cx - 8, cy + 3, cx - 3, cy - 2, 2, fg, bg);
    tft.drawWideLine(cx - 8, cy + 3, cx - 3, cy + 8, 2, fg, bg);
  }
}
static void kvDrawKeys() {
  for (int i = 0; i < 6; i++) kvDrawKey(i);
  kvPrevShift = KV.shift, kvPrevMode = KV.mode;
}
static int kvKeyHit(int x, int y) {
  if (y < KY_KEY - 1) return -1;
  for (int i = 0; i < 6; i++)
    if (x < KV_KEYS[i].x + KV_KEYS[i].w + 1) return i;
  return 5;
}

// --- Simgeler ---
static const uint16_t KV_SYM[32] = {'.', ',', '?', '!', '\'', '"', ':', ';', '-', '_', '(', ')', '/', '@', '#', '&',
                                    '+', '*', '=', '%', 0x20AC, '$', '<', '>', 0xF000 | KU_LEFT, 0xF000 | KU_UP, 0xF000 | KU_DOWN,
                                    0xF000 | KU_RIGHT, 0xF000 | KU_TAB, 0xF000 | KU_ESC, '[', ']'};
static String kvSymName(uint16_t c) {
  switch (c) {
    case 0xF000 | KU_LEFT: return "←";
    case 0xF000 | KU_RIGHT: return "→";
    case 0xF000 | KU_UP: return "↑";
    case 0xF000 | KU_DOWN: return "↓";
    case 0xF000 | KU_TAB: return "Tab";
    case 0xF000 | KU_ESC: return "Esc";
  }
  return kvStr(c);
}
static void kvDrawSymCell(int i, bool hi) {
  bool word = KV_SYM[i] == (0xF000 | KU_TAB) || KV_SYM[i] == (0xF000 | KU_ESC);
  KvKey k;
  bool ok = (KV_SYM[i] & 0xF000) == 0xF000 || kvKeyOf(KV_SYM[i], kvSet.layout, k);
  kvCell(kvSymName(KV_SYM[i]), word ? F_SM : F_LG, i % 8 * 40 + 1, KY_BOX + i / 8 * 43, 38, 41, ok ? C_TEXT : C_TEXT3, hi ? C_ACCBG : C_SURF2, TC_DATUM,
         hi ? C_ACC : C_LINE);
}
static int kvSymHit(int x, int y) { return y >= KY_BOX && y < KY_BOX + 172 ? (y - KY_BOX) / 43 * 8 + constrain(x / 40, 0, 7) : -1; }

// --- Ayarlar, bağlanma, öğretme ---
static const char* const KV_WAITN[3] = {"Hızlı", "Normal", "Yavaş"};
static void kvRow(int i, uint8_t icon, const String& t, const String& v, bool go) { listRow(HDR_H + i * 30, 30, icon, t, "", v, go); }
static void kvDrawMenu() {
  header("Klavye", true, false);
  kvRow(0, I_BT, "Bağlantı", kvLinked() ? "Bağlı" : "Bekliyor", true);
  kvRow(1, I_KEYBOARD, "Tabletteki düzen", kvSet.layout == KL_TR ? "Türkçe" : "İngilizce", false);
  kvRow(2, I_CHECK, "Düzeni dene: çğıöşü yolla", "", false);
  kvRow(3, I_CLOCK, "Harf bitince bekleme", KV_WAITN[kvSet.wait > 2 ? 1 : kvSet.wait], false);
  kvRow(4, I_TEXT, "Cümle başı büyük", kvSet.autoCap ? "Açık" : "Kapalı", false);
  int n = 0;
  for (int i = 0; i < kvOwnN; i++) n += kvOwn[i].ch != 0;
  kvRow(5, I_PENCIL, "Yazını öğret", n ? String(n) + " örnek" : String("Örnek yok"), true);
  kvRow(6, I_BACK, "Araçlar'a dön", "", false);
}
// Geri alınamayan silmeler: ilk dokunuş sorar, 3 sn içindeki ikincisi siler
static uint32_t kvSureAt = 0;
static bool kvSure() { return kvSureAt && millis() - kvSureAt < 3000; }
static bool kvAskSure() {  // true: ikinci dokunuş
  bool ok = kvSure();
  kvSureAt = ok ? 0 : millis();
  return ok;
}
static void kvDrawLink() {
  header("Bağlantı", true, false);
  fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  bool l = kvLinked();
  text(l ? "Bağlı: " + kvPeer() : String("Eşleşme bekleniyor: " KV_NAME), 12, HDR_H + 8, F_SM, l ? C_ACC : C_TEXT, C_BG);
  int y = HDR_H + 32;
  for (const char* p : {"1. Tablette ya da telefonda Bluetooth ayarını aç, “" KV_NAME "” adına dokun, eşleştir.",
                        "2. Android: Ayarlar'da “Fiziksel klavye” sayfasında bu klavye için “Türkçe” düzenini seç.",
                        "3. iPad: Ayarlar → Genel → Klavye → Donanım Klavyesi'nden Türkçe düzeni seç.",
                        "Bağlı olduğu halde harfler yanlış çıkıyorsa düzen Türkçe değildir; menüdeki “Düzeni dene” ile bak."})
    for (auto& s : wrapText(p, F_XS, 296, 3)) text(s, 12, y, F_XS, C_TEXT2, C_BG), y += 15;
  button(12, 202, 144, 32, "Başka cihaza geç", l ? B_NORMAL : B_DISABLED);
  button(164, 202, 144, 32, kvSure() ? "Emin misin? Sil" : "Eşleşmeleri sil", kvSure() ? B_PRIMARY : B_NORMAL);
}
static uint16_t kvTeachCh(int i) { return i < HW_NL ? HW_ABC[i] : i < HW_NL + 10 ? '0' + (i - HW_NL) : 0; }
static void kvDrawTeach() {
  header("Yazını öğret", true, false);
  fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  for (int i = 0; i < HW_NL + 10; i++) {
    int x = i % 8 * 40 + 1, y = HDR_H + 1 + i / 8 * 35, n = kvOwnCount(kvTeachCh(i));
    kvCell(kvStr(kvTeachCh(i)), F_MD, x, y, 38, 33, n ? C_TEXT : C_TEXT2, C_SURF2, TC_DATUM, C_LINE);
    for (int k = 0; k < n; k++) tft.fillRect(x + 19 - n * 3 + k * 6 + 1, y + 28, 4, 2, C_ACC);
  }
  button(2 * 40 + 4, HDR_H + 1 + 5 * 35, 232, 32, kvSure() ? "Emin misin? Hepsini sil" : "Bütün örnekleri sil", !kvOwnN ? B_DISABLED : kvSure() ? B_PRIMARY : B_NORMAL);
}
static uint32_t kvTeachSeen = 0;
static void kvDrawTeachTop() {
  int n = kvOwnCount(KV.teach);
  fillBg(0, 0, SCR_W, 26);
  text(String("“") + kvStr(KV.teach) + "” harfini yaz, bekle" + (n ? " · " + String(n) + " örnek" : String("")), 12, 13, F_SM, C_TEXT, C_BG, ML_DATUM);
  kvTeachSeen = KV.learned;
}
static void kvDrawTeachW() {
  fillBg(0, 0, SCR_W, SCR_H);
  kvDrawTeachTop();
  kvDrawBox(0), kvDrawBox(1);
  text("Nasıl yazıyorsan öyle; 3 örnek yeter, en çok 5 tutulur.", 160, KY_CHIP + 18, F_XS, C_TEXT2, C_BG, MC_DATUM);
  button(12, 202, 144, 34, "Bu harfi sil");
  button(164, 202, 144, 34, "Bitti", B_PRIMARY);
}

static void kvShow(KvScr s) {
  if (s != kvScr) kvSureAt = 0;
  if (s != KS_TEACHW) KV.teach = 0;
  kvScr = s;
  btnClear();
  kvKeyDown = -1;
  if (s == KS_WRITE || s == KS_SYM) {
    fillBg(0, 0, SCR_W, SCR_H);
    kvDrawTop();
    drawIcon(I_MORE, 296, 3, 20, C_TEXT2, C_BG);
    if (s == KS_WRITE) kvDrawBox(0), kvDrawBox(1), kvDrawChips();
    else
      for (int i = 0; i < 32; i++) kvDrawSymCell(i, false);
    kvDrawKeys();
  } else if (s == KS_MENU) {
    fillBg(0, 0, SCR_W, SCR_H);
    kvDrawMenu();
  } else if (s == KS_LINK) kvDrawLink();
  else if (s == KS_TEACH) kvDrawTeach();
  else kvDrawTeachW();
  kvRevSeen = KV.rev;
}
static void kvFlash(int key, uint32_t now) {  // harekette ilgili tuş bir an yanar
  kvFlashKey = key, kvFlashAt = now;
  kvDrawKey(key, true);
}
static void kvTestText() {
  static const uint16_t T[] = {0xE7, 0x11F, 0x131, 0xF6, 0x15F, 0xFC, ' ', 0xC7, 0x11E, 0x130, 0xD6, 0x15E, 0xDC, ' ', '.', ',', '?', ' '};
  for (uint16_t c : T) kvEmit(c);
}

static void kvKeyPress(int k, uint32_t now) {
  switch (k) {
    case KK_SHIFT: kvShiftKey(now); break;
    case KK_MODE:
      if (kvScr == KS_SYM) return kvShow(KS_WRITE);
      kvModeKey(now);
      break;
    case KK_SYM:
      kvCommit(now);
      return kvShow(kvScr == KS_SYM ? KS_WRITE : KS_SYM);
    case KK_SPACE: kvSpace(now); break;
    case KK_BACK: kvBack(now); break;
    case KK_ENTER: kvEnter(now); break;
  }
}

static bool kvTouchOn = false;
static int kvTX = 0, kvTY = 0;  // son dokunma yeri
static bool kvPenOn = false;    // bu dokunuş yazma kutusunda başladı
static void kvTapScreen(int x, int y, uint32_t now) {  // yazma dışındaki ekranlar
  if (kvScr == KS_MENU) {
    if (y < HDR_H) return kvShow(KS_WRITE);
    switch ((y - HDR_H) / 30) {
      case 0: return kvShow(KS_LINK);
      case 1: kvSet.layout = kvSet.layout == KL_TR ? KL_EN : KL_TR; break;
      case 2: kvTestText(); return kvShow(KS_WRITE);
      case 3: kvSet.wait = (kvSet.wait + 1) % 3; break;
      case 4: kvSet.autoCap = !kvSet.autoCap; break;
      case 5: return kvShow(KS_TEACH);
      case 6: return kvExit();
      default: return;
    }
    kvSaveSet();
    return kvDrawMenu();
  }
  if (kvScr == KS_LINK) {
    if (y < HDR_H) return kvShow(KS_MENU);
    if (y >= 196) {
      if (x < 160) {
        kvSureAt = 0;
        if (kvLinked()) kvLinkSwitch();
      } else if (kvAskSure()) kvLinkForget();
      return kvShow(KS_LINK);
    }
    return;
  }
  if (kvScr == KS_TEACH) {
    if (y < HDR_H) return kvShow(KS_MENU);
    int i = std::min(5, (y - HDR_H) / 35) * 8 + constrain(x / 40, 0, 7);
    if (kvTeachCh(i)) {
      kvReset();
      KV.teach = kvTeachCh(i), KV.mode = i >= HW_NL ? KV_NUM : KV_ABC;
      return kvShow(KS_TEACHW);
    }
    if (!kvOwnN) return;
    if (kvAskSure()) kvOwnForget(0), kvOwnRewrite();
    return kvShow(KS_TEACH);
  }
  (void)now;
}
static void kvTouchDown(int x, int y, uint32_t now) {
  kvPenOn = false;
  bool wr = kvScr == KS_WRITE || kvScr == KS_TEACHW;
  if (wr && y >= KY_BOX - 2 && y < KY_BOX + KV_BH + 2) {
    kvPenOn = true;
    kvPenDown(constrain(x, 0, SCR_W - 1), constrain(y - KY_BOX, 0, KV_BH - 1), now);
    int b = x < KV_BW ? 0 : 1;
    if (KV.pen && KV.ink[b].ns == 1 && kvInkSeen[b]) kvDrawBox(b);  // önceki harf silinir
    if (KV.pen) kvSeg(KV.px, KV.py, KV.px, KV.py), kvInkSeen[b] = 1;
    return;
  }
  if (kvScr == KS_TEACHW) {
    if (y < 198) return;
    kvCommit(now);
    if (x < 160) kvOwnForget(KV.teach), kvOwnRewrite(), kvDrawTeachTop();
    else {
      kvReset();
      kvShow(KS_TEACH);
    }
    return;
  }
  if (kvScr != KS_WRITE && kvScr != KS_SYM) return kvTapScreen(x, y, now);
  if (y < KY_BOX - 2) {
    kvCommit(now);
    if (x > 284) return kvShow(KS_MENU);
    if (x < 30 || !kvLinked()) return kvShow(KS_LINK);
    return;
  }
  int k = kvKeyHit(x, y);
  if (k >= 0) {
    kvKeyDown = k, kvKeyAt = now, kvRepAt = now + 420;
    KvScr was = kvScr;
    kvKeyPress(k, now);
    if (kvScr == was) kvDrawKey(k, true);
    else kvKeyDown = -1;
    return;
  }
  if (kvScr == KS_SYM) {
    int i = kvSymHit(x, y);
    if (i < 0) return;
    kvDrawSymCell(i, true);
    kvSymbol(KV_SYM[i], now);
    if (i < 24 || i >= 30) kvShow(KS_WRITE);  // noktalama: yazmaya döner; oklar açık kalır
    else kvFlashKey = -2 - i, kvFlashAt = now;
    return;
  }
  if (y >= KY_CHIP - 2 && y < KY_CHIP + KH_CHIP + 2) kvPick(x / kvChipW(), now);
}
static void kvTouchUp(uint32_t now) {
  if (kvPenOn) {
    kvPenOn = false;
    int was = KV.box;
    KvGest g = kvPenUp(now);
    if (g) {
      kvDrawBox(0), kvDrawBox(1);
      kvFlash(g == KG_SPACE ? KK_SPACE : KK_BACK, now);
    } else if (KV.fix && was >= 0 && KV.ink[was].ns > 1) {
      kvDrawInk(was);  // geç konan nokta: harf geri geldi
    }
  }
  if (kvKeyDown >= 0) kvDrawKey(kvKeyDown), kvKeyDown = -1;
}
// Ana döngü: her turda çağrılır. down: ekrana basılı
static void kvUi(bool down, int x, int y, uint32_t now) {
  if (down) kvTX = x, kvTY = y;
  if (down && !kvTouchOn) kvTouchDown(x, y, now);
  else if (down && kvPenOn) {
    int ox = KV.px, oy = KV.py;
    if (kvPenMove(constrain(x, 0, SCR_W - 1), constrain(y - KY_BOX, 0, KV_BH - 1))) kvSeg(ox, oy, KV.px, KV.py);
  } else if (down && kvKeyDown == KK_BACK && (int32_t)(now - kvRepAt) >= 0) {
    kvRepAt = now + 90;  // basılı tutunca silmeye devam
    kvBack(now);
  } else if (!down && kvTouchOn) kvTouchUp(now);
  kvTouchOn = down;
  kvTick(now);
  // ekrandaki izler
  if (kvScr == KS_WRITE || kvScr == KS_TEACHW)
    for (int b = 0; b < 2; b++)
      if (kvInkSeen[b] && !KV.ink[b].ns) kvDrawBox(b);
  if (kvScr == KS_TEACHW && kvTeachSeen != KV.learned) kvDrawTeachTop();
  if (kvScr != KS_WRITE && kvScr != KS_SYM) {
    if (kvSureAt && !kvSure()) kvSureAt = 0, kvShow(kvScr);  // soru düştü
    if (kvLinked() != kvPrevLink) {
      kvPrevLink = kvLinked();
      if (kvScr == KS_LINK) kvDrawLink();
      if (kvScr == KS_MENU) kvDrawMenu();
    }
    return;
  }
  if (kvFlashKey != -1 && now - kvFlashAt > 140) {
    if (kvFlashKey >= 0) kvDrawKey(kvFlashKey);
    else if (kvScr == KS_SYM) kvDrawSymCell(-2 - kvFlashKey, false);
    kvFlashKey = -1;
  }
  bool shift = kvPrevShift != KV.shift;
  if (shift || kvPrevMode != KV.mode) {
    kvPrevShift = KV.shift, kvPrevMode = KV.mode;
    kvDrawKey(KK_SHIFT, kvKeyDown == KK_SHIFT), kvDrawKey(KK_MODE, kvKeyDown == KK_MODE);
  }
  if (kvRevSeen != KV.rev || kvLinked() != kvPrevLink || shift) {
    if (KV.pen) return;  // yazarken ekran işi yok: noktalar kaçmasın
    kvRevSeen = KV.rev, kvPrevLink = kvLinked();
    kvDrawTop();
    if (kvScr == KS_WRITE) kvDrawChips();
  }
}
static void kvUiBegin() {
  kvPaper = C_SURF2, kvGuide = mix565(C_SURF2, C_TEXT3, 0.5f);
  kvReset();
  kvShow(KS_WRITE);
}
