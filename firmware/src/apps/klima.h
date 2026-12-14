#pragma once
// Klima: kart, sınıfın klimasının kumandası olur. Kızılötesi LED IO27'de (CN1), isteğe bağlı IR alıcı IO35'te (P3).
//  - Ana ekran: aç/kapat, sıcaklık, kip, fan, salınım/turbo/sessiz. Değişiklik 0,4 sn sonra klimaya gider.
//  - Marka: listeden seç ya da "Markayı ara" ile her markayı sırayla dene (klima bip edince "Çalıştı").
//  - Kumandadan öğren (alıcı takılıysa): marka tanınırsa doğrudan kullanılır; tanınmazsa tuş olarak SD'ye kaydedilir.
//  - Ayarlar: LED gücü (dirençsiz takılırsa Düşük), LED'i dene, bağlantı.
// Son durum ve marka kalıcıdır (klima kumandası gibi her gönderişte bütün durum gider). Sistem tarafı sys/ir.h,
// hesaplar core/klimacalc.h. Bağlantı ve ayrıntı: docs/klima.md.
#include "../os/shell.h"

enum KlmPage : uint8_t { KLMG_MAIN, KLMG_BRAND, KLMG_SCAN, KLMG_LEARN, KLMG_SAVED, KLMG_SET };
static uint8_t klmPage = KLMG_MAIN;
static KlmState klmSt, klmPrev;
static bool klmHasPrev = false;   // klmPrev bu açılışta gönderilen son durum (aç/kapa, salınım gibi geçişler için)
static uint8_t klmPwr = KLMW_LOW;  // LED gücü
static uint32_t klmDue = 0;       // gönderilecek değişiklik (0: yok)
static String klmStatus;          // en alttaki son gönderme sonucu
static int klmBrTop = 0;          // marka listesinin ilk satırı
static KlmScan klmScan;
static KlmCapture klmCap;
static bool klmCapOk = false, klmRxWarn = false;
static std::vector<String> klmFiles;
static int klmFlTop = 0;
static const int KLM_ROW = 34, KLM_ROWS = 6;

static void klmDraw(bool full);

static void klmStore() {
  Lock l;
  prefs.begin("klima", false);
  prefs.putString("st", klmSave(klmSt));
  prefs.putUChar("pwr", klmPwr);
  prefs.end();
}
static void klmRestore() {
  Lock l;
  prefs.begin("klima", true);
  String s = prefs.getString("st", "");
  klmPwr = prefs.getUChar("pwr", KLMW_LOW);
  prefs.end();
  if (klmPwr >= KLMW_N) klmPwr = KLMW_LOW;
  KlmState t;
  klmSt = s.length() && klmLoad(s, t) ? t : KlmState();
}

static String klmBrandName(int16_t proto) {
  int b = klmBrandOf(proto);
  return b >= 0 ? KLM_BRANDS[b].name : "Marka seç";
}

// En alttaki satır: son sonuç solda, direnç notu sağda
static void klmDrawStatus() {
  fillBg(0, 226, SCR_W, SCR_H - 226);
  if (klmStatus.length()) text(fit(klmStatus, F_XS, 150), 10, 233, F_XS, C_TEXT2, C_BG, ML_DATUM);
  text("47–220 ohm direnç daha güvenli", 310, 233, F_XS, C_TEXT3, C_BG, MR_DATUM);
}

static uint8_t klmSendNow() {
  klmDue = 0;
  uint8_t r = irSend(klmSt, klmHasPrev ? &klmPrev : nullptr, klmPwr);
  if (r == KLMS_OK) {
    klmPrev = klmSt;
    klmHasPrev = true;
    klmStatus = String("Gönderildi ") + clockStr();
  } else {
    klmStatus = klmSendText(r);
  }
  klmStore();
  return r;
}
static void klmChanged() {  // ana ekrandaki değişiklik: kısa bekleyip gönderilir (art arda + basışlar tek gider)
  klmSt.fix();
  klmDue = millis() + 400;
  if (!klmDue) klmDue = 1;
}

// ---------------------------------------------------------------------------
// Ana ekran
// ---------------------------------------------------------------------------
static void klmDrawTemp() {
  fillBg(64, 70, 192, 60);
  bool used = klmTempUsed(klmSt);
  uint16_t fg = !klmSt.power || !used ? C_TEXT3 : C_TEXT;
  String t = used ? String(klmSt.temp) : String("--");
  int w = bigW(t);
  bigText(t, 160 - (w + 28) / 2, 72, w + 2, 56, fg, C_BG, TL_DATUM);
  text("°C", 160 - (w + 28) / 2 + w + 4, 82, F_MD, fg, C_BG);
}

static void klmDrawMain() {
  bool known = klmKnown(klmSt.proto);
  button(8, 36, 208, 28, klmBrandName(klmSt.proto), known ? B_NORMAL : B_PRIMARY, I_REMOTE);
  button(224, 36, 88, 28, klmSt.power ? "Açık" : "Kapalı", klmSt.power ? B_ON : B_NORMAL, I_POWER);
  iconButton(12, 76, 46, I_MINUS);
  iconButton(262, 76, 46, I_PLUS);
  klmDrawTemp();
  segmented(8, 136, 304, 28, KLM_MODE_NAME, KLMM_N, klmSt.mode);
  fillBg(0, 166, SCR_W, 2);
  text("Fan", 10, 183, F_SM, C_TEXT2, C_BG, ML_DATUM);
  segmented(52, 170, 260, 26, KLM_FAN_NAME, KLMF_N, klmSt.fan);
  fillBg(0, 196, SCR_W, 4);
  button(8, 200, 96, 24, "Salınım", klmSt.swing ? B_ON : B_NORMAL);
  button(112, 200, 96, 24, "Turbo", klmSt.turbo ? B_ON : B_NORMAL);
  button(216, 200, 96, 24, "Sessiz", klmSt.quiet ? B_ON : B_NORMAL);
  klmDrawStatus();
}

static void klmTapMain(int x, int y) {
  if (y >= 36 && y < 64 && x < 220) {
    klmBrTop = std::max(0, std::min(klmBrandOf(klmSt.proto) - 2, KLM_BRAND_N + 1 - KLM_ROWS));
    klmPage = KLMG_BRAND;
    klmDraw(true);
    return;
  }
  if (y >= 36 && y < 64) {
    if (!klmKnown(klmSt.proto)) {
      klmStatus = klmSendText(KLMS_NOBRAND);
      klmDrawStatus();
      return;
    }
    klmSt.power = !klmSt.power;
    klmDrawMain();
    klmSendNow();  // aç/kapa beklemeden
    klmDrawStatus();
    return;
  }
  if (y >= 70 && y < 130 && (x < 64 || x >= 256)) {
    if (!klmTempUsed(klmSt)) {
      toast("Fan kipinde sıcaklık yok");
      return;
    }
    int t = klmSt.temp + (x < 64 ? -1 : 1);
    if (t < KLM_TMIN || t > KLM_TMAX) return;
    klmSt.temp = t;
    if (!klmSt.power) klmSt.power = true;  // kumandadaki gibi: kapalıyken sıcaklık değişirse açar
    klmChanged();
    klmDrawMain();
    return;
  }
  if (y >= 136 && y < 166) {
    klmSt.mode = segmentedHit(x, 8, 304, KLMM_N);
  } else if (y >= 168 && y < 197 && x >= 48) {
    klmSt.fan = segmentedHit(x, 52, 260, KLMF_N);
  } else if (y >= 200 && y < 226) {
    if (x < 108) klmSt.swing = !klmSt.swing;
    else if (x < 212) klmTurbo(klmSt, !klmSt.turbo);
    else klmQuiet(klmSt, !klmSt.quiet);
  } else {
    return;
  }
  klmChanged();
  klmDrawMain();
}

// ---------------------------------------------------------------------------
// Marka listesi: ilk satır "Markayı ara", sonra tablo
// ---------------------------------------------------------------------------
static void klmDrawBrands() {
  int total = KLM_BRAND_N + 1;
  klmBrTop = constrain(klmBrTop, 0, std::max(0, total - KLM_ROWS));
  for (int r = 0; r < KLM_ROWS; r++) {
    int i = klmBrTop + r, y = HDR_H + r * KLM_ROW;
    if (i >= total) {
      fillBg(0, y, SCR_W, KLM_ROW);
      continue;
    }
    if (i == 0) {
      listRow(y, KLM_ROW, I_SEARCH, "Markayı bilmiyorum: ara", "", "", true, false, C_ACC);
    } else {
      const KlmBrand& b = KLM_BRANDS[i - 1];
      bool sel = b.proto == klmSt.proto && b.model == klmSt.model;
      listRow(y, KLM_ROW, sel ? I_CHECK : I_NONE, b.name, "", "", false, sel);
    }
  }
  scrollBar(HDR_H, KLM_ROW * KLM_ROWS, klmBrTop, KLM_ROWS, total);
}

static void klmScanStart() {
  klmScan = KlmScan();
  int b = klmBrandOf(klmSt.proto);
  klmScan.idx = b >= 0 ? b : 0;
  klmPage = KLMG_SCAN;
  klmDraw(true);
}

static void klmTapBrands(int, int y) {
  int i = klmBrTop + (y - HDR_H) / KLM_ROW;
  if (y < HDR_H || i > KLM_BRAND_N) return;
  if (i == 0) {
    klmScanStart();
    return;
  }
  const KlmBrand& b = KLM_BRANDS[i - 1];
  klmSt.proto = b.proto;
  klmSt.model = b.model;
  klmHasPrev = false;
  klmStatus = "";
  klmStore();
  klmPage = KLMG_MAIN;
  klmDraw(true);
  toast(String(b.name) + " seçildi");
}

// ---------------------------------------------------------------------------
// Markayı ara: aynı komut her markanın diliyle gider
// ---------------------------------------------------------------------------
static void klmScanSend() {
  KlmState p = klmScan.probe(klmSt);
  uint8_t r = irSend(p, nullptr, klmPwr);
  klmScan.sentAt = millis();
  if (!klmScan.sentAt) klmScan.sentAt = 1;
  klmScan.sent++;
  klmStatus = r == KLMS_OK ? String(KLM_BRANDS[klmScan.idx].name) + " denendi" : klmSendText(r);
  if (r == KLMS_CLASH) klmScan.autoRun = false;
}

static void klmDrawScan() {
  fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  text("Kartı klimaya tut. Klima bip eder ya da", 160, HDR_H + 10, F_SM, C_TEXT2, C_BG, MC_DATUM);
  text("çalışırsa \"Çalıştı\"ya bas.", 160, HDR_H + 28, F_SM, C_TEXT2, C_BG, MC_DATUM);
  static const char* const T[] = {"Aç · 24° soğuk", "Kapat"};
  segmented(8, HDR_H + 40, 304, 26, T, 2, klmScan.offTest ? 1 : 0);
  text(String(klmScan.idx + 1) + " / " + String(KLM_BRAND_N), 160, HDR_H + 78, F_XS, C_TEXT3, C_BG, MC_DATUM);
  text(fit(KLM_BRANDS[klmScan.idx].name, F_MD, 300), 160, HDR_H + 97, F_MD, C_TEXT, C_BG, MC_DATUM);
  iconButton(8, HDR_H + 112, 40, I_PREV);
  button(56, HDR_H + 112, 208, 40, "Gönder", B_NORMAL, I_REMOTE);
  iconButton(272, HDR_H + 112, 40, I_NEXT);
  button(8, HDR_H + 160, 108, 30, klmScan.autoRun ? "Durdur" : "Otomatik", klmScan.autoRun ? B_ON : B_NORMAL, I_PLAY);
  button(124, HDR_H + 160, 188, 30, "Çalıştı, bunu kullan", B_PRIMARY, I_CHECK);
  fillBg(0, 226, SCR_W, SCR_H - 226);
  String st = klmScan.autoRun ? "Otomatik: 5 sn'de bir sonraki marka" : klmStatus;
  if (st.length()) text(fit(st, F_XS, 300), 10, 233, F_XS, C_TEXT2, C_BG, ML_DATUM);
}

static void klmTapScan(int x, int y) {
  if (y >= HDR_H + 40 && y < HDR_H + 66) {
    klmScan.offTest = segmentedHit(x, 8, 304, 2) == 1;
  } else if (y >= HDR_H + 108 && y < HDR_H + 154) {
    if (x < 52) klmScan.prev(), klmScanSend();
    else if (x >= 268) klmScan.next(), klmScanSend();
    else klmScanSend();
  } else if (y >= HDR_H + 158 && y < HDR_H + 194) {
    if (x < 120) {
      klmScan.autoRun = !klmScan.autoRun;
      if (klmScan.autoRun) klmScan.sent = 0, klmScanSend();
    } else {
      KlmState p = klmScan.probe(klmSt);
      klmSt.proto = p.proto;
      klmSt.model = p.model;
      klmSt.power = p.power;
      if (p.power) klmSt.mode = p.mode, klmSt.temp = p.temp, klmSt.fan = p.fan, klmSt.turbo = p.turbo, klmSt.quiet = p.quiet;
      klmPrev = klmSt;
      klmHasPrev = klmScan.sent > 0;
      klmStatus = "";
      klmStore();
      klmPage = KLMG_MAIN;
      klmDraw(true);
      toast(String(KLM_BRANDS[klmScan.idx].name) + " kaydedildi");
      return;
    }
  } else {
    return;
  }
  klmDrawScan();
}

static void klmTickScan() {
  if (!klmScan.due(millis())) return;
  if (klmScan.sent >= KLM_BRAND_N) {  // bütün markalar bir kez denendi
    klmScan.autoRun = false;
    klmStatus = "Hepsi denendi; tutmadıysa kumandadan öğret";
  } else {
    klmScan.next();
    klmScanSend();
  }
  klmDrawScan();
}

// ---------------------------------------------------------------------------
// Kumandadan öğren (IR alıcı)
// ---------------------------------------------------------------------------
static void klmLearnBegin() {
  klmCapOk = false;
  klmCap = KlmCapture();
  klmRxWarn = !irRxIdleHigh();
  if (!irLearnStart()) {
    alertBox("Bellek yetmedi", "Alıcı açılamadı. Başka uygulamaları kapatıp yeniden dene.");
    klmPage = KLMG_MAIN;
    klmDraw(true);
    return;
  }
  klmPage = KLMG_LEARN;
  klmDraw(true);
}

static void klmDrawLearn() {
  fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  if (!klmCapOk) {
    emptyState(HDR_H, 150, I_REMOTE, "Kumandayı karta tut, bir tuşa bas",
               klmRxWarn ? "Alıcı görünmüyor: OUT ucu IO35'te (P3), VCC 3,3 V mu?" : "Alıcı IO35'te dinliyor");
    button(60, 190, 200, 30, "Vazgeç", B_NORMAL);
    return;
  }
  if (klmCap.isAc) {
    text("Tanındı", 160, HDR_H + 18, F_SM, C_TEXT2, C_BG, MC_DATUM);
    text(fit(klmBrandName(klmCap.state.proto), F_MD, 300), 160, HDR_H + 44, F_MD, C_TEXT, C_BG, MC_DATUM);
    text(fit(klmSummary(klmCap.state), F_SM, 300), 160, HDR_H + 72, F_SM, C_TEXT2, C_BG, MC_DATUM);
    button(8, HDR_H + 96, 304, 40, "Bu markayı kullan", B_PRIMARY, I_CHECK);
  } else {
    text("Marka tanınmadı", 160, HDR_H + 18, F_MD, C_TEXT, C_BG, MC_DATUM);
    text(String(klmCap.raw.us.size()) + " kenarlık sinyal yakalandı", 160, HDR_H + 44, F_SM, C_TEXT2, C_BG, MC_DATUM);
    text("Tuş olarak kaydedersen aynısını gönderir", 160, HDR_H + 66, F_SM, C_TEXT2, C_BG, MC_DATUM);
    button(8, HDR_H + 96, 304, 40, "Gönderip dene", B_NORMAL, I_REMOTE);
  }
  button(8, HDR_H + 146, 148, 34, "Tuş kaydet", B_NORMAL);
  button(164, HDR_H + 146, 148, 34, "Yeniden", B_NORMAL, I_REFRESH);
  fillBg(0, 226, SCR_W, SCR_H - 226);
  if (klmStatus.length()) text(fit(klmStatus, F_XS, 300), 10, 233, F_XS, C_TEXT2, C_BG, ML_DATUM);
}

static bool klmWriteRaw(const String& name, const KlmRaw& r) {
  if (!ensureDir(KLM_DIR)) return false;
  File f = SD.open(String(KLM_DIR "/") + name + ".ir", FILE_WRITE);
  if (!f) return false;
  f.print(klmRawText(r));
  f.close();
  return true;
}

static void klmSaveCapture() {
  if (!sdOk) {
    alertBox("SD kart yok", "Tuşlar SD kartta /daxen/klima klasörüne kaydedilir.");
    return;
  }
  KlmRaw r = klmCap.raw;
  String def = klmCap.isAc ? klmSummary(klmCap.state) : String("Tuş");
  kbOpen("Tuşun adı", def, [r](bool ok, const String& s) {
    if (ok) {
      String n = klmFileName(s);
      if (!n.length()) toast("Ad boş olamaz");
      else if (klmWriteRaw(n, r)) toast("Kaydedildi: " + n);
      else toast("Kaydedilemedi (SD)");
    }
    klmDraw(true);
  });
}

static void klmTapLearn(int x, int y) {
  if (!klmCapOk) {
    if (y >= 190 && y < 220 && x >= 60 && x < 260) {
      irLearnStop();
      klmPage = KLMG_MAIN;
      klmDraw(true);
    }
    return;
  }
  if (y >= HDR_H + 96 && y < HDR_H + 136) {
    if (klmCap.isAc) {
      int16_t p = klmCap.state.proto;
      klmSt = klmCap.state;
      klmSt.proto = p;
      klmPrev = klmSt;
      klmHasPrev = true;  // klima şu an kumandanın gönderdiği durumda
      klmStatus = "";
      klmStore();
      irLearnStop();
      klmPage = KLMG_MAIN;
      klmDraw(true);
      toast(klmBrandName(p) + " kaydedildi");
      return;
    }
    uint8_t r = irSendRaw(klmCap.raw, klmPwr);
    klmStatus = klmSendText(r);
  } else if (y >= HDR_H + 146 && y < HDR_H + 180) {
    if (x < 160) {
      klmSaveCapture();
      return;
    }
    klmCapOk = false;
    klmStatus = "";
  } else {
    return;
  }
  klmDrawLearn();
}

static void klmTickLearn() {
  if (klmCapOk) return;
  KlmCapture c;
  while (irLearnPoll(c)) {
    if (!klmCaptureOk(c)) continue;  // gürültü ya da taşan sinyal
    klmCap = c;
    klmCapOk = true;
    klmStatus = "";
    klmDrawLearn();
    return;
  }
}

// ---------------------------------------------------------------------------
// Kayıtlı tuşlar (/daxen/klima/*.ir)
// ---------------------------------------------------------------------------
static void klmLoadFiles() {
  klmFiles.clear();
  if (!sdOk || !SD.exists(KLM_DIR)) return;
  File d = SD.open(KLM_DIR);
  for (File f = d.openNextFile(); f && klmFiles.size() < 100; f = d.openNextFile()) {
    String n = baseName(f.name());
    if (!f.isDirectory() && extOf(n) == "ir") klmFiles.push_back(n.substring(0, n.length() - 3));
  }
  std::sort(klmFiles.begin(), klmFiles.end(), [](const String& a, const String& b) { return a < b; });
}

static void klmDrawSaved() {
  if (klmFiles.empty()) {
    emptyState(HDR_H, SCR_H - HDR_H, I_REMOTE, "Kayıtlı tuş yok", "Kumandadan öğren ekranında \"Tuş olarak kaydet\" ile eklenir.");
    return;
  }
  klmFlTop = constrain(klmFlTop, 0, std::max(0, (int)klmFiles.size() - KLM_ROWS));
  for (int r = 0; r < KLM_ROWS; r++) {
    int i = klmFlTop + r, y = HDR_H + r * KLM_ROW;
    if (i >= (int)klmFiles.size()) fillBg(0, y, SCR_W, KLM_ROW);
    else listRow(y, KLM_ROW, I_REMOTE, klmFiles[i], "", "Gönder", false);
  }
  scrollBar(HDR_H, KLM_ROW * KLM_ROWS, klmFlTop, KLM_ROWS, klmFiles.size());
}

static int klmFileAt(int y) {
  int i = klmFlTop + (y - HDR_H) / KLM_ROW;
  return y >= HDR_H && i < (int)klmFiles.size() ? i : -1;
}

static void klmTapSaved(int, int y) {
  int i = klmFileAt(y);
  if (i < 0) return;
  File f = SD.open(String(KLM_DIR "/") + klmFiles[i] + ".ir");
  String s = f ? f.readString() : String();
  if (f) f.close();
  KlmRaw r;
  if (!klmRawParse(s.c_str(), r)) {
    toast("Dosya okunamadı");
    return;
  }
  toast(klmFiles[i] + ": " + klmSendText(irSendRaw(r, klmPwr)));
}

static bool klmHoldSaved(int, int y) {
  int i = klmFileAt(y);
  if (i < 0) return false;
  String n = klmFiles[i];
  dialog("Tuşu sil", n + " silinsin mi?", {"Vazgeç", "Sil"}, [n](int c) {
    if (c == 1) {
      SD.remove(String(KLM_DIR "/") + n + ".ir");
      klmLoadFiles();
    }
    klmDraw(true);
  });
  return true;
}

// ---------------------------------------------------------------------------
// Ayarlar: LED gücü, deneme, bağlantı
// ---------------------------------------------------------------------------
static void klmDrawSet() {
  fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  text("LED gücü", 10, HDR_H + 16, F_MD, C_TEXT, C_BG, ML_DATUM);
  segmented(120, HDR_H + 4, 192, 26, KLM_PWR_NAME, KLMW_N, klmPwr);
  text("Dirençsizse Düşük kalsın; menzil 1–2 m'ye yeter", 10, HDR_H + 42, F_XS, C_TEXT3, C_BG, ML_DATUM);
  button(8, HDR_H + 54, 304, 30, "LED'i dene (3 sn yanıp söner)", B_NORMAL, I_EYE);
  text("Telefon kamerasıyla bak: LED mor yanıp sönmeli", 10, HDR_H + 96, F_XS, C_TEXT3, C_BG, ML_DATUM);
  hline(10, HDR_H + 108, 300);
  int y = HDR_H + 122;
  static const char* const L[] = {"LED uzun bacak (+) → IO27 (CN1 soketi)", "LED kısa bacak (−) → GND (CN1)",
                                  "Alıcı OUT → IO35 (P3) · VCC → 3,3 V · GND",
                                  "47–220 ohm direnç LED'le seri: pini korur"};
  for (auto s : L) {
    text(s, 10, y, F_XS, C_TEXT2, C_BG, ML_DATUM);
    y += 18;
  }
  if (dsState > 0) text("Pilli saat takılı: IO27 onunla ortak, LED gitmez", 10, y + 4, F_XS, C_ACC, C_BG, ML_DATUM);
}

static void klmTapSet(int x, int y) {
  if (y >= HDR_H + 2 && y < HDR_H + 32 && x >= 116) {
    int p = segmentedHit(x, 120, 192, KLMW_N);
    if (p == KLMW_HIGH && klmPwr != KLMW_HIGH) {
      dialog("Yüksek güç", "Yalnızca LED'le seri 47–220 ohm direnç varsa seç. Dirençsiz LED ve pin zorlanır.",
             {"Vazgeç", "Direnç var"}, [](int c) {
               if (c == 1) {
                 klmPwr = KLMW_HIGH;
                 klmStore();
               }
               klmDraw(true);
             },
             0);
      return;
    }
    klmPwr = p;
    klmStore();
    klmDrawSet();
  } else if (y >= HDR_H + 54 && y < HDR_H + 84) {
    uint8_t r = irBlink(klmPwr, 3000);
    toast(r == KLMS_OK ? "Bitti: kamerada mor ışık gördün mü?" : klmSendText(r));
  }
}

// ---------------------------------------------------------------------------
static void klmMenu() {
  menu("Klima", {"Marka seç", "Markayı ara (tek tek dene)", "Kumandadan öğren", "Kayıtlı tuşlar"}, [](int c) {
    if (c == 0) {
      klmBrTop = std::max(0, klmBrandOf(klmSt.proto) - 2);
      klmPage = KLMG_BRAND;
    } else if (c == 1) {
      klmScanStart();
      return;
    } else if (c == 2) {
      klmLearnBegin();
      return;
    } else if (c == 3) {
      klmLoadFiles();
      klmFlTop = 0;
      klmPage = KLMG_SAVED;
    }
    klmDraw(true);
  });
}

static void klmDraw(bool full) {
  static const char* const T[] = {"Klima", "Marka", "Markayı ara", "Kumandadan öğren", "Kayıtlı tuşlar", "Klima ayarları"};
  if (full) {
    header(T[klmPage]);
    if (klmPage == KLMG_MAIN) {
      headerAction(0, I_SETTINGS);
      headerAction(1, I_MORE);
    }
    fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  }
  switch (klmPage) {
    case KLMG_MAIN: klmDrawMain(); break;
    case KLMG_BRAND: klmDrawBrands(); break;
    case KLMG_SCAN: klmDrawScan(); break;
    case KLMG_LEARN: klmDrawLearn(); break;
    case KLMG_SAVED: klmDrawSaved(); break;
    case KLMG_SET: klmDrawSet(); break;
  }
}

static void klmTap(int x, int y) {
  if (klmPage == KLMG_MAIN && y < HDR_H) {
    int k = headerHit(x, y);
    if (k == 0) {
      klmPage = KLMG_SET;
      klmDraw(true);
    } else if (k == 1) {
      klmMenu();
    }
    return;
  }
  switch (klmPage) {
    case KLMG_MAIN: klmTapMain(x, y); break;
    case KLMG_BRAND: klmTapBrands(x, y); break;
    case KLMG_SCAN: klmTapScan(x, y); break;
    case KLMG_LEARN: klmTapLearn(x, y); break;
    case KLMG_SAVED: klmTapSaved(x, y); break;
    case KLMG_SET: klmTapSet(x, y); break;
  }
}

static bool klmHold(int x, int y) { return klmPage == KLMG_SAVED && klmHoldSaved(x, y); }

static void klmSwipe(int dir) {
  if (dir != SW_UP && dir != SW_DOWN) return;
  int d = dir == SW_UP ? KLM_ROWS - 1 : -(KLM_ROWS - 1);
  if (klmPage == KLMG_BRAND) klmBrTop += d, klmDrawBrands();
  else if (klmPage == KLMG_SAVED) klmFlTop += d, klmDrawSaved();
}

static void klmTick() {
  if (klmPage == KLMG_MAIN && klmDue && (int32_t)(millis() - klmDue) >= 0) {
    klmSendNow();
    klmDrawStatus();
  } else if (klmPage == KLMG_SCAN) {
    klmTickScan();
  } else if (klmPage == KLMG_LEARN) {
    klmTickLearn();
  }
}

static bool klmBack() {
  if (klmPage == KLMG_MAIN) return false;
  if (klmPage == KLMG_LEARN) irLearnStop();
  klmScan.autoRun = false;
  klmPage = KLMG_MAIN;
  klmDraw(true);
  return true;
}

static void klmOpen() {
  klmRestore();
  klmPage = KLMG_MAIN;
  klmHasPrev = false;
  klmDue = 0;
  klmStatus = dsState > 0 ? klmSendText(KLMS_CLASH) : "";
}

static void klmClose() {
  if (klmDue) klmSendNow();  // bekleyen değişiklik kaybolmasın
  irLearnStop();
  klmScan.autoRun = false;
  klmStore();
}

static const App APP_KLIMA = {"Klima", "Klima", I_SNOW, klmOpen, klmDraw, klmTap, klmHold, klmSwipe, nullptr, klmTick, klmBack, klmClose};
