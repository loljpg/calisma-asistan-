#pragma once
// Daxen'in sözünü isteyen ve gelince yerine koyan kısım (core/zeka.h'nin arayüzü). Anahtar yoksa hiçbiri istek açmaz.

static String zkSonHata;      // sohbet ekranında, yeni söz gelene kadar
static bool zkAcil = false;   // plan vakti: ana ekranda değilken de söylenir
static int8_t zkSina = -1;    // son anahtar denemesi: -1 denenmedi, 0 olmadı, 1 çalışıyor
static uint32_t zkOlayAt = 0;
static bool dxSohbette();     // apps/daxen.h: sohbet ekranı açık
static void setDaxenYenile();  // apps/settings.h

static void zkGonderSon() {  // geçmişteki son mesajı sorar
  zkSonHata = "";
  if (!wifiConnected()) {
    zkSonHata = zkHataYazi(ZH_WIFI, 0);
    zkSur++;
    return;
  }
  if (zkBasla(ZT_SOHBET)) dxSozAyar(DZ_DINLE);
  zkSur++;
}
static bool zkSor(const String& m) {
  String t = m;
  t.trim();
  if (!t.length() || !zkVar) return false;
  if (zkI.d != ZK_BOS) {
    toast("Önceki cevap bekleniyor");
    return false;
  }
  zkMEkle(ZM_BEN, t);
  zkGonderSon();
  return true;
}
// Kartın fark ettiği şey: sözü model üretir. Aynı anda soru varsa, bağlantı yoksa ya da az önce konuştuysa geçilir
static bool zkOlay(const String& o, bool acil = false) {
  uint32_t ms = millis();
  if (!zkVar || zkI.d != ZK_BOS || !wifiConnected() || !timeOk() || netHold) return false;
  if (!acil && (!dxVar || shScreen != SH_HOME || ov.kind || kbm.active || scrOff || (zkOlayAt && ms - zkOlayAt < 300000UL))) return false;
  zkOlayAt = ms | 1;
  zkAcil = acil;
  zkMEkle(ZM_OLAY, o);
  return zkBasla(ZT_OLAY);
}

// Fark edilen olayların cümlesi. Bekleyen olay iki dakika içinde söylenemezse unutulur
static void zkOlayTick() {
  static uint32_t kopuk = 0;
  static uint16_t kopukDk = 0;
  static bool bagli = false, sd = false, ilk = true;
  uint32_t ms = millis();
  if (ilk) {
    ilk = false, sd = sdOk;
    if (diagLastCrash.length()) dxOlayYaz(DE_COKME);
    else if (noticeFwYeni) dxOlayYaz(DE_FW);
  }
  if (wifiConnected()) {
    if (bagli && kopuk && ms - kopuk > 600000UL) kopukDk = std::min<uint32_t>(9999, (ms - kopuk) / 60000), dxOlayYaz(DE_WIFI);
    bagli = true, kopuk = 0;
  } else if (wifiOff) {
    bagli = false, kopuk = 0;
  } else if (bagli && !kopuk) {
    kopuk = ms | 1;
  }
  if (sd && !sdOk) dxOlayYaz(DE_SD);
  sd = sdOk;
  if (!dxOlay) return;
  String s;
  switch (dxOlay) {
    case DE_YUMRUK: s = "Ekranın camına yumruk atıldı, cam çatladı."; break;
    case DE_GECE: s = "Gece uyku saatinde ekrana dokunuldu."; break;
    case DE_ODAK: s = "25 dakikalık odak bitti, 5 dakika mola başladı."; break;
    case DE_WIFI: s = "Wi-Fi " + String(kopukDk) + " dakika sonra geri geldi."; break;
    case DE_SD: s = "SD kart çıkarıldı ya da okunmuyor."; break;
    case DE_FW: s = "Kartın yazılımı güncellendi, yeni sürüm fw-v" + String(FW_BUILD) + "."; break;
    case DE_COKME: s = "Kart az önce çöktü, kendi kendine yeniden açıldı."; break;
  }
  if (!zkVar || ms - dxOlayAt > 120000UL || zkOlay(s)) dxOlay = 0;
}

static void zkEmirler(const std::vector<ZkEmir>& e) {
  std::vector<Plan> p;
  {
    Lock l;
    p = zkPlan;
  }
  for (auto& x : e) {
    String s;
    if (!x.sil) {
      Plan y;
      y.at = x.at, y.ad = x.ad;
      s = ajEkle(x.at, x.ad) ? "Plan eklendi: " + ajYaz(y) : x.at <= (uint32_t)time(nullptr) ? "Plan yazılmadı, vakti geçmiş: " + x.ad : "Plan yazılmadı, liste dolu: " + x.ad;
    } else if (x.no <= (int)p.size()) {
      const Plan& y = p[x.no - 1];
      s = ajSil(y) ? "Plan silindi: " + y.ad : y.tur == AJ_K ? "Plan zaten yok: " + y.ad : "Takvimdeki plan telefondan silinir: " + y.ad;
    }
    if (!s.length()) continue;
    zkMEkle(ZM_BILGI, s);
    if (!dxSohbette()) uiToast(s);
  }
  if (e.size() && shScreen == SH_HOME) dataDirty = true;  // bilgi satırındaki sıradaki plan
}

static void zkTick() {
  uint32_t ms = millis();
  zkOlayTick();
  if (zkI.d == ZK_BEKLER && ms - zkI.bas > 25000) {  // ağ görevi alamadı (bağlantı koptu, uzun bir iş)
    Lock l;
    if (zkI.d == ZK_BEKLER) zkI.metin = "", zkI.hata = ZH_MESGUL, zkI.d = ZK_GELDI;
  }
  if (zkI.d == ZK_GIDIYOR && zkI.tur == ZT_SOHBET && dxSozMod == DZ_DINLE) dxSozAyar(DZ_DUSUN);
  if (zkI.d != ZK_GELDI) return;
  String metin;
  {
    Lock l;
    metin = zkI.metin;
    zkI.metin = String();
  }
  uint8_t tur = zkI.tur, hata = zkI.hata;
  int kod = zkI.kod;
  zkSonSure = zkI.sure;
  zkI.d = ZK_BOS;
  if (tur == ZT_SINA) {
    zkSina = hata == ZH_YOK;
    uiToast(hata == ZH_YOK ? String("Anahtar çalışıyor, Daxen konuşabilir") : "Anahtar denenemedi: " + zkHataYazi(hata, kod));
    setDaxenYenile();
    return;
  }
  uint8_t ruh = 0;
  std::vector<ZkEmir> emir;
  String soz = hata ? String() : zkAyikla(metin, ruh, emir);
  if (!hata && !soz.length() && emir.empty()) hata = ZH_BOS;
  if (hata) {
    if (tur == ZT_OLAY) {  // olay sessizce düşer
      Lock l;
      if (zkM.size() && zkM.back().kim == ZM_OLAY) zkM.pop_back();
    } else {
      zkSonHata = zkHataYazi(hata, kod);
      dxHata(2);
    }
    if (dxSozMod) dxSozAyar(DZ_YOK);
    zkSur++;
    return;
  }
  zkSina = 1;
  if (soz.length()) zkMEkle(ZM_DAXEN, soz, ruh);
  zkEmirler(emir);
  dxSozSon = ruh == ZR_KIZGIN ? SQ_DIKDIK : ruh == ZR_DUSUNCE ? SQ_DUSUN : SQ_NEFES;
  if (dxVar && soz.length()) dxSozAyar(DZ_BITTI, soz);
  else {
    dxSozAyar(DZ_YOK);
    if (tur == ZT_OLAY && zkAcil && soz.length()) uiToast("Daxen: " + soz);
  }
}

// Plan hatırlatma: vakti gelince bildirim ve ses hemen kartın kendi saatinden; Daxen'in sözü bağlantı varsa arkadan
static void ajTick() {
  static uint32_t son = 0, bak = 0;
  uint32_t ms = millis();
  if (ms - bak < 1000 || !timeOk()) return;
  bak = ms;
  ajYukle();
  for (auto& p : ajVakti(son, (uint32_t)time(nullptr))) {
    String s = (p.tur == AJ_K ? "Plan vakti: " : "10 dakika sonra: ") + ajSaat(p.at, "%H:%M") + " " + p.ad;
    notify(I_BELL, s);
    sysWake();
    uiToast(s);
    sysBeep(3);
    sysLedPulse(0, 60, 160, 1500);
    zkOlay(s + ". Kart hatırlattı.", true);
    dataDirty = true;
  }
}
