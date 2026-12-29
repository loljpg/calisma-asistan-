#pragma once
// Terminalin gündelik komutları: alarm, sayaç, odak, yapılacaklar, planlar, notlar, parlaklık, tema, hava, piyasa.
// Aynı komutları Daxen de kullanır (os/soz.h, docs/daxen.md "Elleri"): karşılığı ekranda dokunarak yapılan işlerdir,
// aynı fonksiyonları çağırırlar. Tablosu apps/terminal.h'de.

#include "../os/notify.h"

static bool kmNo(const String& s, int n, int& i, CmdOut& o) {  // 1'den başlayan sıra numarası
  i = s.toInt() - 1;
  if (i >= 0 && i < n) return true;
  o.add(n ? "Böyle bir numara yok (1–" + String(n) + ")" : String("Liste boş"));
  return false;
}
static String kmDk(uint32_t sn) {
  if (sn < 60) return String(sn) + " sn";
  if (sn < 3600) return String(sn / 60) + " dk" + (sn % 60 ? " " + String(sn % 60) + " sn" : String());
  return String(sn / 3600) + " sa " + String(sn / 60 % 60) + " dk";
}

// --- Alarm ve sayaç ---
static String kmAlarm(const Alarm& a) { return fmtHM(a.h, a.m) + " " + alarmDays(a.days) + (a.on ? "" : " (kapalı)"); }
static void cAlarm(const std::vector<String>&, CmdOut& o) {
  if (!alarmsLoaded) alarmsLoad();
  if (!alarmN) o.add("Alarm yok");
  for (int i = 0; i < alarmN; i++) o.add(String(i + 1) + ") " + kmAlarm(alarms[i]));
}
// Günler: "her gün", "hafta içi", "hafta sonu", gün adları; hiçbiri yoksa bir kez
static uint8_t kmGunler(const String& s) {
  static const char* const G[7][2] = {{"pazart", "pzt"}, {"sal", "sal"}, {"car", "car"}, {"per", "per"}, {"cum", "cum"}, {"cumart", "cmt"}, {"paz", "paz"}};
  if (s.indexOf("her") >= 0) return 0x7F;
  uint8_t b = 0;
  if (s.indexOf("hafta") >= 0) b = s.indexOf("son") >= 0 ? 0x60 : 0x1F;
  for (int i = 0; i < (int)s.length(); i++) {
    if (i && s[i - 1] != ' ' && s[i - 1] != ',') continue;
    String k = s.substring(i, i + 6);
    int g = -1;
    for (int j = 0; j < 7; j++)
      if ((k.startsWith(G[j][0]) || k.startsWith(G[j][1])) && (g < 0 || strlen(G[j][0]) > 3)) g = j;
    if (g >= 0) b |= 1 << g;
  }
  return b;
}
static void cAlarmKur(const std::vector<String>& a, CmdOut& o) {
  int h, m, n = 0;
  if (sscanf(a[0].c_str(), "%d%*[:.]%d%n", &h, &m, &n) != 2 || h < 0 || h > 23 || m < 0 || m > 59) return o.add("Saat SS:DD olmalı: alarm kur 07:30 hafta içi");
  if (!alarmsLoaded) alarmsLoad();
  Alarm y;
  y.h = h, y.m = m, y.days = kmGunler(cmdAd(a[0].substring(n)));
  int i = 0;
  while (i < alarmN && !(alarms[i].h == h && alarms[i].m == m && alarms[i].days == y.days)) i++;
  if (i == 6) return o.add("Alarm listesi dolu (6)");
  alarms[i] = y;
  if (i == alarmN) alarmN++;
  alarmsSave();
  o.ok("Alarm kuruldu: " + kmAlarm(y));
}
static void cAlarmSil(const std::vector<String>& a, CmdOut& o) {
  if (!alarmsLoaded) alarmsLoad();
  int i;
  if (!kmNo(a[0], alarmN, i, o)) return;
  o.ok("Alarm silindi: " + kmAlarm(alarms[i]));
  for (alarmN--; i < alarmN; i++) alarms[i] = alarms[i + 1];
  alarmsSave();
}
static void kmAlarmAc(const String& s, bool on, CmdOut& o) {
  if (!alarmsLoaded) alarmsLoad();
  int i;
  if (!kmNo(s, alarmN, i, o)) return;
  alarms[i].on = on;
  alarmsSave();
  o.ok(String(on ? "Alarm açık: " : "Alarm kapandı: ") + fmtHM(alarms[i].h, alarms[i].m));
}
static void cAlarmAc(const std::vector<String>& a, CmdOut& o) { kmAlarmAc(a[0], true, o); }
static void cAlarmKapat(const std::vector<String>& a, CmdOut& o) { kmAlarmAc(a[0], false, o); }

static void cSayac(const std::vector<String>&, CmdOut& o) {
  if (cdRunning) o.add("Kalan " + kmDk((cdRemain() + 999) / 1000));
  else o.add("Sayaç çalışmıyor");
}
static void cSayacKur(const std::vector<String>& a, CmdOut& o) {  // "10", "90 sn", "1 saat 30 dk"
  String s = cmdAd(a[0]);
  uint32_t t = 0;
  for (int i = 0; i < (int)s.length();) {
    if (!isdigit((uint8_t)s[i])) {
      i++;
      continue;
    }
    uint32_t n = 0;
    while (i < (int)s.length() && isdigit((uint8_t)s[i])) n = std::min<uint32_t>(100000, n * 10 + (s[i++] - '0'));
    while (i < (int)s.length() && s[i] == ' ') i++;
    String b = s.substring(i, i + 3);
    t += n * (b.startsWith("sn") || b == "san" ? 1 : b.startsWith("sa") ? 3600 : 60);
  }
  if (t < 1 || t > 86400) return o.add("Süre 1 sn ile 24 saat arası olmalı: sayac kur 10 dk");
  cdSet = t, cdLeft = t * 1000UL, cdEnd = millis() + cdLeft, cdRunning = true;
  o.ok("Sayaç başladı: " + kmDk(t));
}
static void cSayacDur(const std::vector<String>&, CmdOut& o) {
  if (!cdRunning) return o.add("Sayaç çalışmıyor");
  cdRunning = false, cdLeft = cdSet * 1000UL;
  o.ok("Sayaç durdu");
}

// --- Odak ---
static void cOdak(const std::vector<String>&, CmdOut& o) {
  String s = odakLine();
  o.add(s.length() ? s + ", toplam " + kmDk(swElapsedMs() / 1000) : String("Odak çalışmıyor"));
  o.add(focusOn ? "Bildirimler ve oyunlar kapalı" : "Bildirimler açık");
}
static void cOdakBasla(const std::vector<String>& a, CmdOut& o) {
  if (swRunning) return o.add("Zaten çalışıyor: " + odakLine());
  bool yeni = !swElapsedMs();
  if (a.size() && yeni) setPomodoro(cmdAd(a[0]).startsWith("pomo"));
  timerToggleRun();
  o.ok(String(yeni ? "Odak başladı" : "Odak sürüyor") + (cfg.pomodoro ? " (25 dk çalış, 5 dk mola)" : " (kronometre)"));
}
static void cOdakDur(const std::vector<String>&, CmdOut& o) {
  if (!swRunning) return o.add("Odak çalışmıyor");
  timerToggleRun();
  o.ok("Odak duraklatıldı, " + kmDk(swElapsedMs() / 1000));
}
static void cOdakBitir(const std::vector<String>&, CmdOut& o) {
  uint32_t sn = swElapsedMs() / 1000;
  if (!sn) return o.add("Odak çalışmıyor");
  finishTimer();
  o.ok("Odak bitti: " + kmDk(sn) + (sn < 60 ? " (bir dakikadan kısa, kaydedilmedi)" : ""));
}
static void cOdakSessiz(const std::vector<String>& a, CmdOut& o) {
  bool on = !cmdAd(a[0]).startsWith("kapa");
  focusSet(on);
  o.ok(on ? "Bildirimler ve oyunlar 3 saat kapalı" : "Bildirimler açık");
}

// --- Yapılacaklar ---
static String zkIsler(int cok) {  // biten hariç: "1) Ekmek al; 3) Fatura"
  if (!todoLoaded) todoLoad();
  String s;
  for (size_t i = 0; i < todos.size() && cok; i++)
    if (!todos[i].done) s += (s.length() ? "; " : "") + String(i + 1) + ") " + todos[i].text.substring(0, 80), cok--;
  return s;
}
static void cYap(const std::vector<String>&, CmdOut& o) {
  if (!todoLoaded) todoLoad();
  if (todos.empty()) o.add("Liste boş");
  for (size_t i = 0; i < todos.size(); i++) o.add(String(i + 1) + ") " + todos[i].text + (todos[i].done ? " (bitti)" : ""));
}
static void cYapEkle(const std::vector<String>& a, CmdOut& o) {
  if (!todoLoaded) todoLoad();
  if ((int)todos.size() >= TD_MAX) return o.add("Liste dolu (en fazla " + String(TD_MAX) + ")");
  todos.push_back({a[0], false});
  todoSave();
  o.ok("Yapılacaklara eklendi: " + a[0]);
}
static void cYapBitir(const std::vector<String>& a, CmdOut& o) {
  if (!todoLoaded) todoLoad();
  int i;
  if (!kmNo(a[0], todos.size(), i, o)) return;
  todos[i].done = true;
  todoSave();
  o.ok("Bitti: " + todos[i].text);
}
static void cYapSil(const std::vector<String>& a, CmdOut& o) {
  if (!todoLoaded) todoLoad();
  int i;
  if (!kmNo(a[0], todos.size(), i, o)) return;
  o.ok("Silindi: " + todos[i].text);
  todos.erase(todos.begin() + i);
  todoSave();
}

// --- Planlar ---
static void cPlan(const std::vector<String>&, CmdOut& o) {
  std::vector<Plan> v = ajListe(true);
  if (v.empty()) o.add("Plan yok");
  for (size_t i = 0; i < v.size() && i < 20; i++) o.add(String(i + 1) + ") " + ajYaz(v[i]) + ajDurum(v[i]));
}
static void cPlanEkle(const std::vector<String>& a, CmdOut& o) {
  Plan p;
  p.at = ajElle(a[0], p.ad);
  if (!p.at) return o.add(timeOk() ? "Önce saat, sonra ad: plan ekle 29.12 18:30 Dişçi" : "Kart saati bilmiyor");
  if (!ajEkle(p.at, p.ad)) return o.add("Eklenemedi: vakti geçmiş ya da liste dolu");
  dataDirty = true;
  o.ok("Plan eklendi: " + ajYaz(p));
}
static void cPlanBitir(const std::vector<String>& a, CmdOut& o) {
  std::vector<Plan> v = ajListe(true);
  int i;
  if (!kmNo(a[0], v.size(), i, o)) return;
  ajBitir(v[i]);
  dataDirty = true;
  o.ok("Plan bitti: " + v[i].ad);
}
static void cPlanSil(const std::vector<String>& a, CmdOut& o) {
  std::vector<Plan> v = ajListe(true);
  int i;
  if (!kmNo(a[0], v.size(), i, o)) return;
  if (!ajSil(v[i])) return o.add("Takvimde açılmış, telefondan silinir: " + v[i].ad);
  dataDirty = true;
  o.ok("Plan silindi: " + v[i].ad);
}

// --- Notlar ---
static bool kmNotlar(CmdOut& o) {
  if (!sdOk) return o.add("SD kart takılı değil"), false;
  ntsLoad();
  return true;
}
static void kmNotBitti() {  // Notlar açık değilse liste bellekte kalmasın
  if (shScreen == SH_APP && curApp && !strcmp(curApp->name, "Notlar")) return;
  ntsList.clear();
  ntsList.shrink_to_fit();
}
static void cNot(const std::vector<String>&, CmdOut& o) {
  if (!kmNotlar(o)) return;
  if (ntsList.empty()) o.add("Not yok");
  for (size_t i = 0; i < ntsList.size() && i < 12; i++) o.add(String(i + 1) + ") " + ntsList[i].title.substring(0, 60) + (ntsList[i].hand ? " (el yazısı)" : ""));
  kmNotBitti();
}
static void cNotEkle(const std::vector<String>& a, CmdOut& o) {
  if (!sdOk || !ensureDir(NOTES_DIR)) return o.add("SD kart takılı değil");
  String s = a[0] + "\n";
  if (sdYaz(ntsNewName(".txt"), [&s](SdYazar& y) { y.yaz(s.c_str(), s.length()); }) != SY_TAMAM) return o.add("Not yazılamadı (SD kart dolu olabilir)");
  o.ok("Not yazıldı: " + a[0]);
}
static void cNotOku(const std::vector<String>& a, CmdOut& o) {
  int i;
  if (!kmNotlar(o)) return;
  if (kmNo(a[0], ntsList.size(), i, o)) {
    if (ntsList[i].hand) {
      o.add("El yazısı not, metni yok");
    } else {
      File f = SD.open(joinPath(NOTES_DIR, ntsList[i].file));
      char b[401];
      int n = f ? f.read((uint8_t*)b, 400) : 0;
      if (f) f.close();
      b[std::max(0, n)] = 0;
      String s = b;
      if (n == 400) s = utf8Pop(s);
      s.replace("\r", "");
      o.add(ntsList[i].title.substring(0, 60) + ":");
      o.add(s);
    }
  }
  kmNotBitti();
}

// --- Ekran ---
static void cParlaklik(const std::vector<String>& a, CmdOut& o) {
  if (!a.size()) return o.add("Parlaklık %" + String((cfg.bright - 16) * 100 / 239));
  String s = a[0];
  s.replace("%", "");
  int p = constrain(s.toInt(), 0, 100);
  if (!p && s != "0") return o.add("0 ile 100 arası bir sayı ver");
  cfg.bright = 16 + p * 239 / 100;
  sysSetBacklight(cfg.bright);
  saveConfig();
  o.ok("Parlaklık %" + String(p));
}
static void cTema(const std::vector<String>& a, CmdOut& o) {
  String s = a.size() ? cmdAd(a[0]) : String(), l;
  for (int i = 0; i < THEME_N; i++) {
    l += String(i ? ", " : "") + THEMES[i].name + (i == cfg.theme ? " (seçili)" : "");
    if (!s.length() || cmdAd(THEMES[i].name) != s) continue;
    cfg.theme = i;
    themeApply(i);
    saveConfig();
    shellRedraw(true);
    return o.ok("Tema: " + String(THEMES[i].name));
  }
  o.add("Temalar: " + l);
}

// --- Bilgi ---
static void cHava(const std::vector<String>&, CmdOut& o) {
  Weather w;
  {
    Lock l;
    w = weather;
  }
  if (!w.valid) return o.add("Hava durumu yok");
  o.add("Şimdi " + String((int)roundf(w.temp)) + "°, hissedilen " + String((int)roundf(w.feels)) + "°, " + weatherText(w.code) + ", nem %" + String(w.hum) +
        ", rüzgâr " + String((int)roundf(w.wind)) + " km/sa");
  for (int i = 0; i < w.days && i < 4; i++)
    o.add(String(i == 0 ? "Bugün" : i == 1 ? "Yarın" : GUN_ADI[w.dWday[i] % 7]) + ": " + String(w.dMin[i]) + "–" + String(w.dMax[i]) + "°, " +
          weatherText(w.dCode[i]) + ", yağış ihtimali %" + String(w.dRain[i]));
}
static void cPiyasa(const std::vector<String>& a, CmdOut& o) {
  String s = a.size() ? cmdAd(a[0]) : String();
  std::vector<MkItem> v;
  mkLoad(v);
  int say[MG_N] = {}, n = 0;
  uint32_t son = 0;
  for (auto& x : v) {
    if (!x.fiyat[0] || x.group >= MG_N) continue;
    if (s.length() ? cmdAd(x.kod).indexOf(s) < 0 && cmdAd(x.ad).indexOf(s) < 0 : say[x.group]++ >= (x.group == MG_FONUM ? 4 : 2)) continue;
    if (n++ == 10) break;
    char b[20] = "";
    if (x.flags & MKF_DEG) mkFmtPct(x.deg, b, sizeof b);
    o.add(String(x.ad[0] ? x.ad : x.kod) + ": " + mkPriceS(x) + " " + x.birim + (b[0] ? " (" + String(b) + ")" : String()));
    son = std::max(son, x.t);
  }
  uint32_t su = time(nullptr);
  if (son && timeOk()) o.add("Fiyatların saati " + ajSaat(son, "%d.%m %H:%M"));
  if (v.empty() || (son && su > son + 3600)) mkRefresh();
  if (v.empty()) o.add("Piyasa verisi yok, şimdi istendi. Bir dakika sonra yeniden sor");
  else if (!n) o.add("Bulunamadı: " + a[0]);
}
static void cOlcum(const std::vector<String>&, CmdOut& o) { o.add(zkOlcum ? zkOlcum() : String("Ölçüm yok")); }
static void cBildirim(const std::vector<String>&, CmdOut& o) {
  noticeLoad();
  Lock l;
  if (notices.empty()) o.add("Bildirim yok");
  for (size_t i = notices.size() > 8 ? notices.size() - 8 : 0; i < notices.size(); i++)
    o.add((notices[i].t ? ajSaat(notices[i].t, "%d.%m %H:%M ") : String()) + notices[i].msg);
}
