#pragma once
// Daxen'in davranışı (os/atolye.h'nin parçası): hangi durumda ne yapar. Öncelik: kapanma, söz, hata, işlem, odak,
// ödül (duvarda tüy yakma), uyku, dokunma, boşta. Söz odağı ve uykuyu keser, bitince kaldığı işe döner.

// Saklananlar (NVS "golge"): yanan tüy, uyku ve kalkış saati (dakika). Eski "kedi" alanına dokunulmaz (müzik kullanıyor)
static uint8_t dxTuy = 0;
static bool dxYuklu = false;
static void dxYukle() {
  if (dxYuklu) return;
  dxYuklu = true;
  Lock l;
  prefs.begin("golge", true);
  dxTuy = std::min<int>(8, prefs.getUChar("tuy", 0));
  dxUyku = prefs.getUShort("uyku", 1320) % 1440;
  dxKalk = prefs.getUShort("kalk", 420) % 1440;
  prefs.end();
  D.tuy = dxTuy;
}
static void dxSaatKaydet() {
  Lock l;
  prefs.begin("golge", false);
  prefs.putUShort("uyku", dxUyku);
  prefs.putUShort("kalk", dxKalk);
  prefs.end();
}
static bool dxGeceMi(int dk) {  // dk: günün dakikası, bilinmiyorsa -1
  if (dk < 0 || dxUyku == dxKalk) return false;
  return dxUyku > dxKalk ? dk >= dxUyku || dk < dxKalk : dk >= dxUyku && dk < dxKalk;
}
static bool dxGece() {
  struct tm t;
  return dxGeceMi(localNow(t) ? t.tm_hour * 60 + t.tm_min : -1);
}
static bool dxOdak() { return swRunning && cfg.pomodoro && !pomoAt(swElapsedMs() / 1000).rest; }

enum : uint8_t { DP_YOK, DP_BOS, DP_DOKUN, DP_GECE, DP_ODUL, DP_ODAK, DP_ISLEM, DP_HATA, DP_SOZ, DP_KAPAN };
static uint8_t dxP = DP_YOK;      // süren iş
static uint8_t dxGunI = 0;        // gündüz işlerinin sırası
static bool dxSelamli = false;    // açılış selamı verildi
static bool dxOdulBek = false, dxHataBek = false;
static uint8_t dxDokBek = 0;      // 1 dokunuş, 2 yumruk
enum { DE_YUMRUK = 1, DE_GECE, DE_ODAK, DE_WIFI, DE_SD, DE_FW, DE_COKME };
static uint8_t dxOlay = 0;        // Daxen'in fark ettiği şey; sözü os/soz.h ister (anahtar yoksa hiçbir şey olmaz)
static uint32_t dxOlayAt = 0;
static void dxOlayYaz(uint8_t o) {
  if (dxOlay && dxOlay > o) return;  // daha önemlisi bekliyor
  dxOlay = o, dxOlayAt = millis();
}
static uint8_t dxYumruk = 0;      // yumruğun gücü
enum : uint8_t { DZ_YOK, DZ_DINLE, DZ_DUSUN, DZ_KONUS, DZ_BITTI };
static uint8_t dxSozMod = DZ_YOK;
static uint8_t dxSozSon = SQ_NEFES;  // söz bittikten sonraki duruş (cevabın ruh hali)
static uint32_t dxBasili = 0;     // şeride basılı tutuluyor (başladığı an)
static uint8_t dxSarj = 0;
static uint32_t dxDok[3];

static void dxKivilEkle(int x, int y, int a, int b, int o) {
  for (DxKivil& k : dxKiv)
    if (!k.o) {
      k = {(int16_t)(x * 8), (int16_t)(y * 8), (int8_t)a, (int8_t)b, (uint8_t)o};
      return;
    }
}

// --- Hareketlerin sırası ---
static void dxYuru(int x) { dxKoy(DO_YURU, 0, x); }
static void dxSelam() {
  dxPoz(SQ_SELAM0, 2), dxPoz(SQ_SELAM1, 5), dxPoz(SQ_SELAM2, 4), dxPoz(SQ_SELAM0, 1), dxPoz(SQ_NEFES, 6);
}
static void dxKaynak(int n) { dxYuru(DX_TEZGAH), dxKoy(DO_KAYNAK, 0, n), dxSet(DS_KAYNAK, 0); }
static void dxCekic(int n) { dxYuru(DX_TEZGAH), dxKoy(DO_CEKIC, 0, n); }
static void dxSabah() {  // kapıdan girer, zırhın ışıkları gelir, yuvadan çıkar
  dxSet(DS_VAR, 0), dxSet(DS_KAPI, 1), dxKoy(DO_BEKLE, 0, 3), dxSet(DS_LAMBA, 1), dxSet(DS_ADAM, DX_KAPI), dxKoy(DO_ADAM, 0, 252);
  dxSet(DS_KAPI, 0), dxSet(DS_ADAM, DX_YUVA), dxKoy(DO_BEKLE, 0, 4), dxSet(DS_ADAM, 0), dxKoy(DO_BEKLE, 0, 3);
  dxSet(DS_TON, DT_NORMAL), dxKoy(DO_BEKLE, 0, 6), dxSet(DS_ASILI, 0), dxSet(DS_VAR, 1), dxSet(DS_X, DX_YUVA), dxPoz(SQ_ASKI, 3);
  dxYuru(212), dxSelam();
}
static void dxAksam() {  // zırhı asar, siluet çıkıp gider, lamba söner
  dxYuru(DX_YUVA), dxPoz(SQ_ASKI, 5), dxSet(DS_TON, DT_SONUK), dxKoy(DO_BEKLE, 0, 5), dxSet(DS_ASILI, 1), dxSet(DS_VAR, 0);
  dxSet(DS_ADAM, DX_YUVA), dxKoy(DO_BEKLE, 0, 4), dxKoy(DO_ADAM, 0, DX_KAPI), dxSet(DS_ADAM, 0), dxKoy(DO_BEKLE, 0, 3);
  dxSet(DS_KAPI, 0), dxKoy(DO_BEKLE, 0, 3), dxSet(DS_LAMBA, 0);
}
static void dxVur(int g) {
  dxPoz(SQ_GERIN, 3), dxSet(DS_FLAS, 1), dxSet(DS_CATLAK, g), dxPoz(SQ_YUMRUK, 1), dxSet(DS_FLAS, 0), dxPoz(SQ_YUMRUK, 3), dxPoz(SQ_DIKDIK, 18);
}

// Yarıda kesilen işten kalanlar
static void dxTopla(uint8_t yeni) {
  dxQh = dxQn = 0, dxI = dxA = 0;
  D.kaynak = D.flas = false, D.holo = -1, D.salla = 0;
  if (!D.asili) {
    if (D.var || yeni != DP_GECE) D.lamba = true, D.ton = DT_NORMAL;
    if (!D.var) D.var = true, D.adam = D.kapi = false;
  }
}

static uint8_t dxIstenen() {
  bool kal = dxQn > 0;  // başlamış iş bitirilir
  if (dxP == DP_KAPAN) return DP_KAPAN;
  if (dxSozMod) return DP_SOZ;
  bool burada = !D.asili && D.var;
  if (burada && (dxHataBek || (dxP == DP_HATA && kal))) return DP_HATA;
  if (burada && (otaProgress >= 0 || (dxP == DP_ISLEM && kal))) return DP_ISLEM;
  if (dxOdak()) return DP_ODAK;
  if (burada && (dxOdulBek || (dxP == DP_ODUL && kal))) return DP_ODUL;
  if (dxGece()) return DP_GECE;
  if (burada && (dxDokBek || dxSarj || (dxP == DP_DOKUN && kal))) return DP_DOKUN;
  return DP_BOS;
}

static void dxBasla(uint8_t p) {  // sıradaki işler
  switch (p) {
    case DP_SOZ:
      if (D.asili || !D.var) {  // gece: zırh yuvada konuşur, ışıkları açılır
        D.adam = D.kapi = false, D.asili = true, D.var = false, D.ton = DT_NORMAL;
        dxKoy(DO_BEKLE, 0, 8);
      } else {
        dxPoz(dxSozMod == DZ_DINLE ? SQ_DINLE : dxSozMod == DZ_DUSUN ? SQ_DUSUN : SQ_KONUS, dxSozMod == DZ_KONUS ? 12 : 8);
      }
      if (dxSozMod == DZ_BITTI) {  // söz okunacak kadar durur
        dxQn = 0;
        if (D.var) dxPoz(SQ_KONUS, std::min<int>(40, 8 + dxSoz.length() / 4)), dxPoz(dxSozSon, std::min<int>(200, 28 + dxSoz.length()));
        else dxKoy(DO_BEKLE, 0, std::min<int>(240, 36 + dxSoz.length()));
        dxSet(DS_SOZ, 0);
      }
      break;
    case DP_HATA:
      dxHataBek = false;
      for (uint8_t t : {DT_SONUK, DT_NORMAL, DT_SONUK}) dxSet(DS_TON, t), dxPoz(SQ_DUR, 1);
      dxPoz(SQ_HATA0, 6), dxPoz(SQ_HATA1, 8), dxSet(DS_TON, DT_NORMAL), dxPoz(SQ_HATA2, 1), dxSet(DS_TON, DT_SONUK), dxPoz(SQ_HATA2, 1);
      dxSet(DS_TON, DT_NORMAL), dxPoz(SQ_DINLE, 10);
      break;
    case DP_ISLEM: dxPoz(SQ_DON, 1), dxKoy(DO_ISLEM, 0, 0), dxSet(DS_HOLO, -1), dxSet(DS_TON, DT_NORMAL), dxPoz(SQ_DON, 1); break;
    case DP_ODAK:
      if (D.asili || !D.var) dxSabah();
      dxKaynak(44), dxCekic(4);
      break;
    case DP_ODUL:
      dxOdulBek = false;
      dxSet(DS_PARCA, 5), dxPoz(SQ_DON, 2), dxYuru(DX_AMBLEM), dxSet(DS_TUY, dxTuy), dxPoz(SQ_BAK, 28), dxSet(DS_PARCA, 1);
      break;
    case DP_GECE:
      if (!D.asili) dxAksam();
      D.kapi = D.asili ? false : D.kapi, D.adam = D.asili ? false : D.adam;
      if (D.asili) D.lamba = false, D.ton = DT_SONUK;
      if (dxDokBek && D.asili) dxSet(DS_TON, DT_NORMAL), dxKoy(DO_BEKLE, 0, 5), dxSet(DS_TON, DT_SONUK);
      dxDokBek = 0;
      dxKoy(DO_BEKLE, 0, 1);
      break;
    case DP_DOKUN: {
      uint8_t d = dxDokBek;
      dxDokBek = 0;
      if (dxSarj) dxKoy(DO_SARJ, 0, 0);
      else if (d == 2) dxVur(dxYumruk);
      else if (d) dxPoz(SQ_DON, 1), dxPoz(SQ_DIKDIK, 26);
      break;
    }
    case DP_BOS:
      if (D.asili || !D.var) {
        dxSabah();
        dxSelamli = true;
        break;
      }
      if (!dxSelamli) {  // kart açıldı
        dxSelamli = true;
        dxSet(DS_X, 190), dxSelam();
        break;
      }
      dxSet(DS_PARCA, 1 + dxGunI / 5 % 5);
      switch (dxGunI++ % 5) {
        case 0: dxKaynak(56); break;
        case 1: dxCekic(5); break;
        case 2: dxYuru(DX_AMBLEM), dxPoz(SQ_BAK, 26); break;
        case 3: dxKaynak(40); break;
        case 4: dxYuru(150 + dxR(40)), dxPoz(SQ_NEFES, 48); break;
      }
      break;
  }
}

// Sıradaki işi bir kare ilerletir; false: iş bitti, bu adımda sonrakine geçilir
static bool dxIlerle(const DxIs& q) {
  switch (q.is) {
    case DO_POZ: {
      if (dxI >= q.n) return false;
      const DxDizi& s = DX_DIZI[q.a];
      D.an = s.an, D.k = s.k[dxI % s.n];
      return true;
    }
    case DO_BEKLE: return dxI < q.n;
    case DO_YURU: {
      int h = q.n * 4, d = h - D.x4;
      if (dxA == 0) {  // başta bir adım döner
        if (abs(d) < 16) return D.x4 = h, false;
        D.yon = d < 0 ? -1 : 1, D.an = GA_DON, D.k = 0, dxA = 1;
        return true;
      }
      if (dxA == 2) return D.yon = -1, false;
      if (abs(d) < DX_ADIM4) {
        D.x4 = h, D.an = GA_DON, D.k = 0, dxA = 2;
        return true;
      }
      D.an = GA_YURU, D.k = (dxI - 1) & 7, D.x4 += D.yon * DX_ADIM4;
      return true;
    }
    case DO_KAYNAK: {  // 7-15 adım yanar, 4 adım ara
      if (dxI >= q.n) return false;
      if (dxA == 0) dxA = 11 + dxR(9);
      D.an = GA_KAYNAK;
      dxA--;
      if (dxA >= 4) {
        static const uint8_t S[4] = {0, 0, 2, 1};
        D.k = dxI == 0 ? 0 : S[dxR(4)];
        D.kaynak = D.k != 1;
        if (D.kaynak)
          for (int j = 0; j < 3; j++) dxKivilEkle(88, 36, (int)dxR(56) - 20, -(int)dxR(40), 3 + dxR(4));
      } else {
        D.kaynak = false, D.k = 1;
      }
      return true;
    }
    case DO_CEKIC: {
      static const uint8_t S[5] = {0, 1, 1, 2, 2};
      if (dxI >= q.n * 5) return false;
      D.an = GA_CEKIC, D.k = S[dxI % 5];
      if (dxI % 5 == 3)
        for (int j = 0; j < 5; j++) dxKivilEkle(90, 40, (int)dxR(64) - 26, -(int)dxR(32), 3);
      return true;
    }
    case DO_ADAM: {
      int h = q.n * 4;
      D.ady = h > D.adx4 ? 1 : -1;
      if (dxI && (dxA ? D.adx4 >= h : D.adx4 <= h)) return false;
      if (!dxI) dxA = h > D.adx4;
      D.aan = GA_AYURU, D.ak = dxI & 7, D.adx4 += D.ady * DX_ADIM4;
      if (dxA && D.adx4 > 258 * 4) D.kapi = true;   // çıkarken
      if (!dxA && D.adx4 < 282 * 4) D.kapi = false;  // girince
      return true;
    }
    case DO_ISLEM: {
      static const uint8_t T[4] = {DT_N2, DT_NORMAL, DT_SARJ, DT_NORMAL};
      if (otaProgress < 0) return false;
      const DxDizi& s = DX_DIZI[SQ_ISLEM];
      D.an = s.an, D.k = s.k[dxI & 7], D.ton = T[dxI & 3], D.holo = constrain((int)otaProgress, 0, 100) * 26 / 100;
      return true;
    }
    case DO_SARJ:
      if (!dxSarj) return false;
      dxSarj = std::min(100, dxSarj + 6);
      D.an = GA_GERIN, D.k = dxSarj > 15, D.ton = DT_SARJ, D.salla = dxSarj > 30 ? (dxTik & 1 ? 1 : -1) : 0;
      return true;
    case DO_SET:
      switch (q.a) {
        case DS_TON: D.ton = q.n; break;
        case DS_ASILI: D.asili = q.n; break;
        case DS_VAR: D.var = q.n; break;
        case DS_ADAM: D.adam = q.n, D.adx4 = q.n * 4, D.aan = GA_ADUR, D.ak = 0; break;
        case DS_KAPI: D.kapi = q.n; break;
        case DS_LAMBA: D.lamba = q.n; break;
        case DS_X: D.x4 = q.n * 4, D.yon = -1; break;
        case DS_PARCA: D.parca = q.n; break;
        case DS_TUY: D.tuy = q.n; break;
        case DS_FLAS: D.flas = q.n; break;
        case DS_CATLAK: D.catG = q.n, D.catO = 56 + q.n * 2 / 5, D.catX = dxX() + 4, D.catT = dxRnd | 1; break;
        case DS_HOLO: D.holo = q.n; break;
        case DS_KAYNAK: D.kaynak = q.n; break;
        case DS_SOZ:
          dxSozMod = DZ_YOK, dxSoz = "";
          dxSozKur();
          if (D.asili) D.ton = DT_SONUK;
          break;
      }
      return false;
  }
  return false;
}

// Atölyenin bir adımı (1/8 sn); çizmez
static void dxAdim() {
  dxTik++;
  uint8_t p = dxIstenen();
  if (p != dxP) {
    dxTopla(p);
    dxP = p;
  }
  if (p != DP_BOS && p != DP_GECE && p != DP_DOKUN) dxDokBek = 0;
  if (p == DP_GECE && dxDokBek && D.asili) dxQn = 0;  // gece dokunma: zırhın ışığı yanar
  if (p == DP_DOKUN && dxDokBek) dxTopla(p);
  if (p == DP_ODAK) {
    PomoAn a = pomoAt(swElapsedMs() / 1000);
    D.parca = std::min<int>(5, 1 + (a.len - a.left) * 4 / a.len);
  }
  for (int guard = 0; guard < 64; guard++) {
    if (!dxQn) {
      dxI = dxA = 0;
      dxBasla(p);
      if (!dxQn) break;
    }
    if (dxIlerle(dxQ[dxQh])) {
      dxI++;
      break;
    }
    if (!dxQn) break;
    dxQh = (dxQh + 1) % DX_ISN, dxQn--;
    dxI = dxA = 0;
    if (dxIstenen() != p) break;  // iş bitti, durum değişti: sıradaki adımda
  }
  for (DxKivil& k : dxKiv)
    if (k.o && --k.o) {
      k.x += k.a, k.y += k.b, k.b = std::min(120, k.b + 14);
      if (k.y > 86 * 8) k.y = 86 * 8, k.b = 0;
    }
  if (D.catO) D.catO--;
  if (dxSayfaN() > 1 && dxTik % 34 == 33) dxSay = (dxSay + 1) % dxSayfaN();
}

// --- Dışarıdan ---
// Uzun aradan sonra açılınca durum doğrudan yerine oturur (gece: boş atölye)
static uint32_t dxGizliAt = 0;
static void dxYerles() {
  dxTopla(DP_YOK);
  dxP = DP_YOK, D.catO = 0;
  for (DxKivil& k : dxKiv) k.o = 0;
  bool g = dxGece() && !dxOdak();
  D.asili = g, D.var = !g, D.lamba = !g, D.kapi = D.adam = false, D.ton = g ? DT_SONUK : DT_NORMAL;
  D.x4 = 170 * 4, D.yon = -1, D.an = GA_NEFES, D.k = 0;
}
static void dxShow(bool on, int top = AT_Y) {  // top: şeridin yeri (ana ekran, sohbet)
  static bool ilk = true;
  dxYukle();
  uint32_t ms = millis();
  if (on && !dxVar && (ilk || ms - dxGizliAt > 60000UL)) dxYerles(), ilk = false;
  if (!on && dxVar) dxGizliAt = ms;
  dxVar = on, dxBasili = dxSarj = 0;
  if (on) dxTop = top;
}
static void dxPomoDone() {  // bir odak bitti: duvarda bir tüy yanar, 8'den sonra 1'e döner
  dxYukle();
  dxTuy = dxTuy >= 8 ? 1 : dxTuy + 1;
  {
    Lock l;
    prefs.begin("golge", false);
    prefs.putUChar("tuy", dxTuy);
    prefs.end();
  }
  dxOdulBek = true;
  dxOlayYaz(DE_ODAK);
}
// Hata hareketi: neden 0 Wi-Fi, 1 SD, 2 cevap gelmedi; aynı neden 10 dakikada bir
static void dxHata(uint8_t neden) {
  static uint32_t at[3];
  uint32_t ms = millis();
  if (neden > 2 || (at[neden] && ms - at[neden] < 600000UL)) return;
  at[neden] = ms | 1;
  dxHataBek = true;
}
// Söz: dinler (yazı kutusu açık), düşünür (soru gitti), konuşur; bitti: okunacak kadar durup işine döner
static void dxSozAyar(uint8_t mod, const String& s = "") {
  bool yeni = mod != dxSozMod;
  dxSozMod = mod;
  if (s != dxSoz || !dxSat.size()) {
    if (!s.startsWith(dxSoz) || !dxSoz.length()) dxSay = 0;
    dxSoz = s;
    dxSozKur();
  }
  if (yeni) dxQn = 0, dxI = dxA = 0;
  if (!mod && D.asili) D.ton = DT_SONUK;
}

static uint32_t dxSureTop = 0, dxSureMax = 0, dxSureN = 0;  // ölçüm: adımın süresi (µs)
static void dxAdimBas() {
  uint32_t t0 = micros();
  dxAdim();
  dxFark();
  uint32_t t = micros() - t0;
  dxSureTop += t, dxSureN++, dxSureMax = std::max(dxSureMax, t);
}
static void dxTick() {
  static uint32_t son = 0, kopuk = 0;
  static bool bagli = false, sd = false;
  uint32_t ms = millis();
  if (!sprOk || scrOff || !dxVar) return;
  bool b = wifiConnected();
  if (b) bagli = true, kopuk = 0;
  else if (bagli && !kopuk) kopuk = ms | 1;
  else if (bagli && ms - kopuk > 4000) {
    bagli = false;
    if (!wifiOff) dxHata(0);
  }
  if (sd && !sdOk) dxHata(1);
  sd = sdOk;
  if (dxBasili && !dxSarj && ms - dxBasili > 400 && (dxP == DP_BOS || dxP == DP_DOKUN) && D.var && !D.asili) dxSarj = 1, dxQn = 0;
  if (ms - son < 125) return;
  son = ms - son > 400 ? ms : son + 125;
  dxAdimBas();
}
static bool dxTouch(uint8_t ev, int x, int y) {
  static int sx, sy;
  uint32_t ms = millis();
  if (ev == TE_DOWN) {
    dxBasili = 0;
    if (!dxVar || y < dxTop || y >= dxTop + AT_H) return false;
    dxBasili = ms | 1, sx = x, sy = y;
    return true;
  }
  if (!dxBasili) return false;
  if (ev == TE_MOVE) {
    if (abs(x - sx) > 14 || abs(y - sy) > 14) {  // kaydırma: bırak, kabuk alsın
      dxBasili = 0;
      if (dxSarj) dxSarj = 0, dxQn = 0, D.ton = DT_NORMAL, D.salla = 0;
      return false;
    }
    return true;
  }
  dxBasili = 0;
  if (dxSarj) {  // bırakınca tuttuğu kadar büyük çatlak
    dxYumruk = 15 + dxSarj * 85 / 100;
    dxSarj = 0, dxDokBek = 2;
    dxOlayYaz(DE_YUMRUK);
    return true;
  }
  dxDok[2] = dxDok[1], dxDok[1] = dxDok[0], dxDok[0] = ms | 1;
  dxDokBek = 1;
  if (dxGece() && !dxSozMod) dxOlayYaz(DE_GECE);
  if (dxDok[2] && ms - dxDok[2] < 4000) dxDok[0] = dxDok[1] = dxDok[2] = 0, dxDokBek = 2, dxYumruk = 10, dxOlayYaz(DE_YUMRUK);
  return true;
}
// Yeniden başlatma: kaskın ışığı ve lamba söner (en çok 2 saniye)
static void dxKapan() {
  if (!sprOk || scrOff || !dxVar || !D.var || D.asili || ov.kind) return;
  dxTopla(DP_KAPAN);
  dxP = DP_KAPAN;
  dxPoz(SQ_KAPAN0, 3), dxPoz(SQ_KAPAN1, 2), dxPoz(SQ_KAPAN2, 5);
  for (uint8_t t : {DT_N1, DT_N2, DT_SONUK}) dxSet(DS_TON, t), dxKoy(DO_BEKLE, 0, 2);
  dxSet(DS_LAMBA, 0), dxSet(DS_TON, DT_GECE), dxKoy(DO_BEKLE, 0, 1);
  for (int i = 0; i < 17; i++) {
    dxAdimBas();
    delay(100);
  }
}
#include "soz.h"
