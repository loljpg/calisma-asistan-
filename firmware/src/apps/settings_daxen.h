#pragma once
// Ayarlar → Daxen: ad, uyku ve kalkış saati, yapay zekâ anahtarı, konuşmayı silme (docs/daxen/plan.md). Anahtar hiçbir
// yerde geri gösterilmez. Girişin üç yolu: kartın klavyesi, tarayıcı (Aktarım'ın sunucusu, sys/web.h "/zeka"), SD'deki anahtar.txt

static void dxYukle();  // os/atolye_is.h
static void dxSaatKaydet();
static void sinaAc();  // os/doktor.h
static const int SDX_Y = HDR_H + 4, SDX_ROW = 38;

static String dkYazi(int dk) {
  char b[8];
  snprintf(b, sizeof b, "%02d:%02d", dk / 60, dk % 60);
  return String(b);
}
static void setDrawDaxen() {
  dxYukle(), zkYukle();
  fillBg(0, HDR_H, SCR_W, SCR_H - HDR_H);
  int y = SDX_Y;
  listRow(y, SDX_ROW, I_PENCIL, "Ad", "Daxen sana böyle seslenir", zkAd.length() ? zkAd : String("Usta"), true);
  listRow(y += SDX_ROW, SDX_ROW, I_MOON, "Uyku saati", "Zırhını asar, çıkar", dkYazi(dxUyku), true);
  listRow(y += SDX_ROW, SDX_ROW, I_SUN, "Kalkış", "Atölyeye döner", dkYazi(dxKalk), true);
  listRow(y += SDX_ROW, SDX_ROW, I_LOCK, "Yapay zekâ", zkVar ? "Yalnız bu kartta saklı" : "Anahtarsız Daxen susar",
          zkVar ? "Anahtar kayıtlı" : "Anahtar yok", true);
  listRow(y += SDX_ROW, SDX_ROW, I_TRASH, "Konuşmayı sil", "Karttan ve buluttan", "", true);
  text("Yazdıkların ve komut çıktıları Google'a gider, şifre yazma", 12, SDX_Y + SDX_ROW * 5 + 1, F_XS, C_TEXT3, C_BG);
}
static void setDaxenYenile() {
  if (shScreen == SH_APP && curApp && setPage == SP_DAXEN && !ov.kind && !kbm.active && !strcmp(curApp->name, "Ayarlar")) setDrawDaxen();
}

static void setSaatSor(const char* baslik, uint16_t& hedef) {
  textInput(baslik, dkYazi(hedef), [&hedef](const String& v) {
    int s, d;
    if (sscanf(v.c_str(), "%d%*[:. ]%d", &s, &d) != 2 || s < 0 || s > 23 || d < 0 || d > 59) return toast("Saat SS:DD olmalı, örneğin 22:00");
    hedef = s * 60 + d;
    dxSaatKaydet();
    setDaxenYenile();
  }, false, 5, "22:00");
}
// Kaydeder ve internet varsa anahtarı bir kez dener (sonucu os/soz.h bildirir)
static void setAnahtarKaydet(const String& v) {
  String k = v;
  k.trim();
  if (!zkAnahtarOk(k)) return alertBox("Anahtar eksik ya da yanlış", "Google anahtarı AIza ile başlar ve 39 harftir, ya da AQ. ile başlar. Kaydedilmedi.");
  zkAnahtarYaz(k);
  toast(wifiConnected() && zkBasla(ZT_SINA) ? "Kaydedildi, deneniyor…" : "Kaydedildi");
}
static void setAnahtarMenu() {
  std::vector<String> o = {"Kartta yaz", "Telefonun tarayıcısından gir", "SD karttan oku (anahtar.txt)"};
  if (zkVar) o.push_back("Dene"), o.push_back("Anahtarı sil");
  menu("Yapay zekâ anahtarı", o, [](int c) {
    if (c == 0) {
      textInput("Anahtar", "", setAnahtarKaydet, true, 200);
    } else if (c == 1) {
      if (!wifiConnected()) return alertBox("Wi-Fi gerekli", "Kart ve telefon aynı Wi-Fi ağında olmalı.");
      if (!webStart()) return alertBox("Bellek açılıyor", "Bulut bağlantısı duraklatıldı; birkaç saniye sonra yeniden dokun.");
      alertBox("Tarayıcıdan gir", "http://" + wifiIp() + "/zeka · Giriş kodu: " + webCode() + ". Sayfa şifresizdir: yalnız evindeki kendi ağında gir.");
    } else if (c == 2) {
      int r = zkAnahtarSd();
      alertBox(r == 1 ? "Anahtar kaydedildi" : r ? "Anahtar okunamadı" : "Dosya yok",
               r == 1 ? "anahtar.txt SD karttan silindi." : r ? "anahtar.txt içinde yalnız anahtar olmalı (AIza… ya da AQ.…)." : "SD kartın köküne anahtar.txt koy, içine yalnız anahtarı yaz.");
      if (r == 1 && wifiConnected()) zkBasla(ZT_SINA);
    } else if (c == 3) {
      if (!wifiConnected()) return toast("Wi-Fi bağlı değil");
      toast(zkBasla(ZT_SINA) ? "Deneniyor…" : "Daxen meşgul, biraz sonra dene");
    } else if (c == 4) {
      dialog("Anahtar silinsin mi?", "Daxen susar, kartın geri kalanı aynen çalışır.", {"Vazgeç", "Sil"}, [](int c) {
        if (c != 1) return;
        zkAnahtarYaz("");
        toast("Anahtar silindi");
        setDaxenYenile();
      }, 0);
    }
  });
}
static void setTapDaxen(int y) {
  int i = (y - SDX_Y) / SDX_ROW;
  if (y < SDX_Y) return;
  if (i == 0) {
    textInput("Ad", zkAd, [](const String& v) {
      zkAdYaz(v);
      setDaxenYenile();
    }, false, 24, "Usta");
  } else if (i == 1) setSaatSor("Uyku saati", dxUyku);
  else if (i == 2) setSaatSor("Kalkış", dxKalk);
  else if (i == 3) setAnahtarMenu();
  else if (i == 4)
    dialog("Konuşma silinsin mi?", "Karttaki ve buluttaki konuşma silinir. Planlar kalır.", {"Vazgeç", "Sil"}, [](int c) {
      if (c != 1) return;
      zkMSil();
      toast("Konuşma silindi");
    }, 0);
}
