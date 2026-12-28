#pragma once
// Daxen: sohbet, soru ve planlar (docs/daxen/plan.md). Üstte atölye şeridi (o burada da yaşar: dinler, düşünür,
// konuşur), altında konuşma, en altta yazı kutusu. Konuşmaya dokununca konuşma ekranı doldurur, sürükleyince kayar.
// Anahtar yoksa sohbet kapalıdır, planlar elle eklenir.
#include "../os/home.h"

static const int SB_Y = HDR_H + AT_H, SB_BAR = 204, SB_SAT = 19;
static bool sbPlan = false, sbGenis = false;  // planlar sayfası; konuşma tam boy
static int sbKay = 0;                         // alttan kaç satır yukarıda
static uint16_t sbSur = 0xFFFF;               // çizilen konuşmanın sürümü
static uint8_t sbDurum = 0xFF;
static uint8_t sbN[ZK_SAKLA + 1];             // mesajların satır sayısı (yeniden sarmamak için)

static int sbY0() { return sbGenis ? HDR_H : SB_Y; }
static int sbSatN() { return (SB_BAR - sbY0() - 4) / SB_SAT; }
static bool dxSohbette() { return shScreen == SH_APP && curApp == appTable()[AID_DAXEN]; }

static std::vector<String> sbSar(const ZkMesaj& m) {
  if (m.kim == ZM_OLAY) return {};
  if (m.kim == ZM_KOMUT) {  // çalışan komut ve çıktısının ilk satırı
    int a = m.t.indexOf('\n'), b = m.t.indexOf('\n', a + 1);
    String c = a < 0 ? String() : m.t.substring(a + 1, b < 0 ? m.t.length() : b);
    c.trim();
    return {fit("> " + m.t.substring(0, a < 0 ? m.t.length() : a), F_XS, 262), fit(c + (b < 0 ? "" : " ..."), F_XS, 262)};
  }
  return wrapText(m.t, m.kim == ZM_BILGI ? F_XS : F_SM, m.kim == ZM_BEN ? 236 : 262);
}
static String sbDurumYazi() {
  if (!zkVar && zkM.empty()) return "";
  if (zkE.k.size()) return "çalışıyor: " + zkE.k[zkE.i];
  if (zkI.d != ZK_BOS && zkI.tur == ZT_SOHBET) return zkI.d == ZK_BEKLER ? "soru gidiyor" : "düşünüyor";
  return zkSonHata.length() ? zkSonHata + " · dokun, yeniden sor" : String();
}
static int sbSay() {
  int t = 0;
  Lock l;
  for (size_t i = 0; i < zkM.size() && i < sizeof sbN; i++) t += sbN[i] = std::min<size_t>(60, sbSar(zkM[i]).size());
  return t + (sbDurumYazi().length() ? 1 : 0);
}
static int sbToplam = 0;

static void sbSatir(int y, const String& s, uint8_t kim) {  // bir satır, titremeden
  Font f = kim >= ZM_BILGI ? F_XS : F_SM;
  if (!s.length()) return fillBg(0, y, SCR_W - 4, SB_SAT);
  if (kim == ZM_BEN) {
    int w = std::min(textW(s, f) + 2, 262), x = SCR_W - 10 - w;
    fillBg(0, y, x, SB_SAT);
    lineText(s, x, y, w, SB_SAT, f, C_TEXT2, C_BG);
    return fillBg(SCR_W - 10, y, 6, SB_SAT);
  }
  fillBg(0, y, 12, SB_SAT);
  if (kim == ZM_DAXEN) tft.fillRect(4, y + 2, 2, SB_SAT - 3, C_ACC);
  lineText(s, 12, y, 264, SB_SAT, f, kim == ZM_DAXEN ? C_TEXT : kim == ZM_BILGI || s[0] == '>' ? C_ACC : C_TEXT3, C_BG);
  fillBg(276, y, SCR_W - 4 - 276, SB_SAT);
}
static void sbDrawKonusma() {
  int n = sbSatN(), y0 = sbY0(), y1 = SB_BAR;
  sbSur = zkSur;
  String d = sbDurumYazi();
  sbToplam = sbSay();
  sbKay = constrain(sbKay, 0, std::max(0, sbToplam - n));
  if (!sbToplam) {
    fillBg(0, y0, SCR_W, y1 - y0);
    auto ls = wrapText(zkVar ? "Yaz kutusuna dokun, Daxen cevap versin: soru sor, plan yazdır, alarm kurdur, kartı ona yönettir."
                             : "Yapay zekâ anahtarı yok, Daxen susuyor. Ayarlar → Daxen'den girilince konuşur. Planlar anahtarsız da çalışır.",
                       F_SM, 292, 4);
    int y = y0 + (y1 - y0 - (int)ls.size() * SB_SAT) / 2;
    for (size_t i = 0; i < ls.size(); i++) text(ls[i], 160, y + i * SB_SAT + 9, F_SM, C_TEXT2, C_BG, MC_DATUM);
    return;
  }
  int ilk = std::max(0, sbToplam - n - sbKay), s = 0, r = 0, y = y0 + 2;  // ekrandaki ilk satır
  fillBg(0, y0, SCR_W, 2);
  std::vector<ZkMesaj> gor;  // görünen mesajların kopyası (kilit kısa kalsın)
  std::vector<int> bas;
  {
    Lock l;
    for (size_t i = 0; i < zkM.size() && i < sizeof sbN; i++) {
      if (sbN[i] && s + sbN[i] > ilk && s < ilk + n) gor.push_back(zkM[i]), bas.push_back(s);
      s += sbN[i];
    }
  }
  for (size_t i = 0; i < gor.size(); i++) {
    auto ls = sbSar(gor[i]);
    for (size_t j = 0; j < ls.size() && r < n; j++)
      if (bas[i] + (int)j >= ilk) sbSatir(y + r++ * SB_SAT, ls[j].length() ? ls[j] : String(" "), gor[i].kim);
  }
  if (d.length() && r < n && s < ilk + n) sbSatir(y + r++ * SB_SAT, fit(d, F_XS, 262), ZM_BILGI + 1);
  fillBg(0, y + r * SB_SAT, SCR_W, y1 - y - r * SB_SAT);
  scrollBar(y0 + 2, y1 - y0 - 4, ilk, n, sbToplam);
}
static uint8_t sbHal() { return zkI.d + (zkE.k.empty() ? 0 : 8); }
static void sbDrawBar() {
  fillBg(0, SB_BAR, SCR_W, SCR_H - SB_BAR);
  bool mesgul = zkE.k.size() || (zkI.d != ZK_BOS && zkI.tur == ZT_SOHBET);
  sbDurum = sbHal();
  if (zkVar) {
    button(8, SB_BAR + 2, 216, 32, "");
    drawIcon(I_PENCIL, 16, SB_BAR + 9, 18, mesgul ? C_TEXT3 : C_TEXT2, C_SURF);
    text(mesgul ? "Cevap bekleniyor" : "Yaz…", 42, SB_BAR + 19, F_SM, C_TEXT3, C_SURF, ML_DATUM);
  } else {
    button(8, SB_BAR + 2, 216, 32, "Anahtar gir", B_PRIMARY, I_LOCK);
  }
  button(232, SB_BAR + 2, 80, 32, "Planlar");
}

// --- Planlar ---
static const int SBP_ROW = 34, SBP_N = 4;
static int sbIlk = 0;
static std::vector<Plan> sbPl;
static void sbDrawPlanlar() {
  sbPl = ajListe(true);
  int n = sbPl.size();
  sbIlk = constrain(sbIlk, 0, std::max(0, n - SBP_N));
  if (!n) {
    emptyState(HDR_H, SB_BAR - HDR_H, I_BELL, "Plan yok", zkVar ? "Daxen'e söyle ya da elle ekle: vakti gelince kart hatırlatır" : "Elle ekle: vakti gelince kart hatırlatır");
  } else {
    for (int r = 0; r < SBP_N; r++) {
      int y = HDR_H + 4 + r * SBP_ROW;
      if (sbIlk + r >= n) {
        fillBg(0, y, SCR_W, SBP_ROW);
        continue;
      }
      const Plan& p = sbPl[sbIlk + r];
      Plan q = p;
      q.ad = "";
      String z = ajYaz(q);
      z.trim();
      listRow(y, SBP_ROW, p.bitti ? I_CHECK : p.kim ? I_BELL : I_PHONE, p.ad, "",
              p.bitti ? String("Bitti") : ajDurum(p).length() ? ajSaat(p.at, "%H:%M geçti") : z, false, false, p.bitti ? C_TEXT3 : C_TEXT);
    }
    fillBg(0, HDR_H, SCR_W, 4);
    fillBg(0, HDR_H + 4 + SBP_N * SBP_ROW, SCR_W, SB_BAR - HDR_H - 4 - SBP_N * SBP_ROW);
    text(ajTamam ? "Telefon simgeli planlar takvimden gelir" : "Takvimdeki planlar telefon uygulamasından gelir", 12, SB_BAR - 24, F_XS, C_TEXT3, C_BG);
    scrollBar(HDR_H + 4, SBP_N * SBP_ROW, sbIlk, SBP_N, n);
  }
  fillBg(0, SB_BAR, SCR_W, SCR_H - SB_BAR);
  button(8, SB_BAR + 2, 180, 32, "Plan ekle", B_PRIMARY, I_PLUS);
  button(196, SB_BAR + 2, 116, 32, "Yapılacaklar");
}
static void sbPlanTap(int x, int y) {
  if (y >= SB_BAR) {
    if (x >= 192) return openApp(AID_TODO);
    if (!timeOk()) return alertBox("Saat yok", "Kart saati öğrenince plan eklenebilir.");
    textInput("Plan", "", [](const String& v) {
      String ad;
      uint32_t at = ajElle(v, ad);
      if (!at) return alertBox("Anlaşılmadı", "Önce saat, sonra ad: 18:30 Dişçi ya da 29.12 18:30 Dişçi");
      toast(ajEkle(at, ad) ? String("Plan eklendi") : String("Eklenemedi: vakti geçmiş ya da liste dolu"));
      dataDirty = true;
      if (dxSohbette()) sbDrawPlanlar();
    }, false, 80, "29.12 18:30 Dişçi");
    return;
  }
  int i = sbIlk + (y - HDR_H - 4) / SBP_ROW;
  if (y < HDR_H + 4 || i >= sbIlk + SBP_N || i >= (int)sbPl.size()) return;
  Plan p = sbPl[i];
  Plan q = p;
  q.ad = "";
  String z = ajYaz(q);
  z.trim();
  z += p.kim ? (p.tur == AJ_K ? "." : ". Silersen telefonun takviminden de silinir.") : ". Telefonun takviminden geliyor; oradan değiştirilir ve silinir.";
  auto cb = [p](int c) {
    if (c < 1) return;
    if (c == 1) ajBitir(p, !p.bitti);
    else ajSil(p);
    dataDirty = true;
    if (dxSohbette()) sbDrawPlanlar();
  };
  const char* b = p.bitti ? "Bitmedi" : "Bitti";
  if (p.kim) dialog(p.ad, z, {"Kapat", b, "Sil"}, cb, 1);
  else dialog(p.ad, z, {"Kapat", b}, cb, 1);
}

// --- Uygulama ---
static void sbSeritAc() { dxShow(!sbPlan && !sbGenis, HDR_H); }
static bool sbBagli = false;
static void sbDraw(bool full) {
  if (full) {
    sbBagli = wifiConnected();
    header(sbPlan ? "Planlar" : "Daxen");
    if (!sbPlan && (zkVar || !sbBagli)) text(sbBagli ? "yanılabilir" : "çevrimdışı, planlar çalışıyor", 34 + textW("Daxen", F_MD), 16, F_XS, C_TEXT3, C_BG, ML_DATUM);
  }
  if (sbPlan) return sbDrawPlanlar();
  if (full) {
    if (dxVar) dxPaintAll();
    sbDrawBar();
  }
  sbDrawKonusma();
}
static void sbGit(bool plan) {
  sbPlan = plan, sbGenis = false, sbKay = sbIlk = 0;
  sbSeritAc();
  sbDraw(true);
}
static void sbYaz() {
  if (zkMesgul()) return toast("Önceki cevap bekleniyor");
  textInput("Daxen'e yaz", "", [](const String& v) {
    sbKay = 0;
    zkSor(v);
  }, false, 300);
}
static void sbTap(int x, int y) {
  if (y < HDR_H) return;
  if (sbPlan) return sbPlanTap(x, y);
  if (y >= SB_BAR) {
    if (x >= 228) return sbGit(true);
    if (!zkVar) return settingsChild(SP_DAXEN);
    return sbYaz();
  }
}
static void sbSwipe(int dir) {
  if (!sbPlan || (dir != SW_UP && dir != SW_DOWN)) return;
  int e = sbIlk;
  sbIlk = constrain(sbIlk + (dir == SW_UP ? SBP_N - 1 : 1 - SBP_N), 0, std::max(0, (int)sbPl.size() - SBP_N));
  if (e != sbIlk) sbDrawPlanlar();
}
static bool sbRaw(uint8_t ev, int x, int y) {
  static uint8_t kim = 0;  // 1 atölye, 2 konuşma
  static int sy, k0;
  static bool kaydi;
  if (ev == TE_DOWN) {
    kim = 0;
    if (sbPlan || y < HDR_H || y >= SB_BAR) return false;
    if (dxVar && y < SB_Y) {
      if (dxTouch(ev, x, y)) kim = 1;
      return kim;
    }
    kim = 2, sy = y, k0 = sbKay, kaydi = false;
    return true;
  }
  if (kim == 1) {
    if (!dxTouch(ev, x, y)) kim = 0;
    return true;
  }
  if (kim != 2) return true;
  if (ev == TE_MOVE) {
    int k = constrain(k0 + (y - sy) / SB_SAT, 0, std::max(0, sbToplam - sbSatN()));
    if (abs(y - sy) > 12) kaydi = true;
    if (k != sbKay) sbKay = k, sbDrawKonusma();
    return true;
  }
  kim = 0;
  if (kaydi || !sbToplam) return true;
  if (zkSonHata.length() && !zkMesgul() && zkM.size() && (zkM.back().kim == ZM_BEN || zkM.back().kim == ZM_KOMUT)) {  // hata satırı: aynı soruyu yeniden sor
    zkGonderSon();
    return true;
  }
  sbGenis = !sbGenis;
  sbSeritAc();
  sbDraw(true);
  return true;
}
static void sbTick() {
  if (sbBagli != wifiConnected() && !toastUntil) return sbDraw(true);  // başlıktaki "çevrimdışı"
  if (!sbPlan) {
    if (dxVar) dxTick();
    if (toastUntil) return;
    if (sbDurum != sbHal()) {
      sbDrawBar();
      sbSur = zkSur - 1;
    }
    if (sbSur != zkSur) {
      sbKay = 0;
      sbDrawKonusma();
    }
  } else if (dataDirty && !toastUntil) {
    sbDrawPlanlar();
  }
}
static void sbOpen() {
  zkYukle(), ajYukle(), zkMOku();
  sbPlan = sbGenis = false, sbKay = sbIlk = 0;
  sbSeritAc();
}
static bool sbBack() {
  if (!sbPlan && !sbGenis) return false;
  sbGit(false);
  return true;
}
static void sbClose() {
  dxShow(false);
  if (dxSozMod == DZ_DINLE || dxSozMod == DZ_DUSUN) dxSozAyar(DZ_YOK);
  sbPl.clear();
  sbPl.shrink_to_fit();
}
static const App APP_DAXEN = {"Daxen", "Daxen", I_DAXEN, sbOpen, sbDraw, sbTap, nullptr, sbSwipe, sbRaw, sbTick, sbBack, sbClose};
static void dxPlanlar() {  // ana ekranın bilgi satırından
  openApp(AID_DAXEN);
  if (dxSohbette()) sbGit(true);
}
