#pragma once
// DAXEN VANE sistem katmanı · ağsız ortak işler: plan önbelleği, kronometrenin saklanması, kayıtlı
// Wi-Fi ağları. İki oturumda da (Araçlar: main.cpp, Müzik: music/music_main.cpp) aynıdır; ağ
// gerektirenler sys/net.h'tedir.

static void pruneLocalEvents() {
  Lock l;
  localEvents.erase(std::remove_if(localEvents.begin(), localEvents.end(),
                                   [](const LocalEvent& e) { return e.date != view.date || e.at <= view.updatedAt; }),
                    localEvents.end());
}

// Plan JSON'u (REST, canlı akış ya da SD önbelleği) View'a çevirir.
static void parseView(JsonVariantConst d, View& v) {
  v = View();
  if (!d.is<JsonObjectConst>()) return;
  v.valid = true;
  v.date = String((const char*)(d["date"] | ""));
  v.studiedMin = d["studiedMin"] | 0;
  v.goalMin = d["goalMin"] | 300;
  v.streak = d["streak"] | 0;
  v.examDays = d["examDays"].isNull() ? -1 : d["examDays"].as<int>();
  v.updatedAt = d["updatedAt"].as<long long>();
  for (JsonObjectConst it : d["items"].as<JsonArrayConst>()) {
    Item x;
    x.id = String((const char*)(it["id"] | ""));
    x.saat = String((const char*)(it["saat"] | ""));
    x.ders = String((const char*)(it["ders"] | ""));
    x.konu = String((const char*)(it["konu"] | ""));
    x.durum = String((const char*)(it["durum"] | "bekliyor"));
    x.dk = it["dk"] | 0;
    v.items.push_back(x);
  }
}

static String lastViewRaw;
static void applyView(JsonVariantConst d) {
  String raw;
  serializeJson(d, raw);
  if (raw == lastViewRaw) return;
  View v;
  parseView(d, v);
  {
    Lock l;
    view = v;
  }
  lastViewRaw = raw;
  pruneLocalEvents();
  if (v.valid) sentPrune(v.updatedAt, v.date);
  dataDirty = true;
  if (v.valid) cacheView(raw);
}

// --- Ortak kronometre ---
static void parseTimer(JsonVariantConst v, SharedTimer& t) {
  t = SharedTimer();
  if (!v.is<JsonObjectConst>()) return;
  t.on = v["on"] | false;
  t.itemId = String((const char*)(v["itemId"] | ""));
  t.date = String((const char*)(v["date"] | ""));
  t.ders = String((const char*)(v["ders"] | ""));
  t.konu = String((const char*)(v["konu"] | ""));
  t.by = String((const char*)(v["by"] | ""));
  t.dk = v["dk"] | 0;
  t.startedAt = v["startedAt"].as<long long>();
  t.acc = v["acc"].as<long long>();
  t.rev = v["rev"].as<long long>();
}

// Buluttaki kronometre bizim gördüğümüzden yeniyse ana döngüye bırakılır.

// Kronometre her değiştiğinde saklanır; kart yeniden başlarsa kaldığı yerden sürer.
static void timerSave(const SharedTimer& t) {
  JsonDocument d;
  d["on"] = t.on;
  if (t.on) {
    d["itemId"] = t.itemId;
    d["date"] = t.date;
    d["ders"] = t.ders;
    d["konu"] = t.konu;
    d["dk"] = t.dk;
    d["startedAt"] = t.startedAt;
    d["acc"] = t.acc;
  }
  d["rev"] = t.rev;
  String s;
  serializeJson(d, s);
  Lock l;
  prefs.begin("cs", false);
  prefs.putString("tmr", s);
  prefs.end();
}

static void timerRestore() {
  String s;
  {
    Lock l;
    prefs.begin("cs", true);
    s = prefs.getString("tmr", "");
    prefs.end();
  }
  if (!s.length()) return;
  JsonDocument d;
  if (deserializeJson(d, s)) return;
  SharedTimer r;
  parseTimer(d.as<JsonVariantConst>(), r);
  if (!r.on || !r.rev) return;
  r.by = "restore";
  Lock l;
  timerRevSeen = r.rev;
  remoteTimer = r;
  remoteTimerDirty = true;
}

// Wi-Fi'nin kendisi (Ayarlar → Wi-Fi, güç simgesi): kapalıysa açılışta bağlanılmaz, sürücü durdurulur
// (belleği bırakılır), ağ görevi boşta bekler. Bluetooth'unki gibi yeniden başlayınca geçerli.
static bool wifiOffLoad() {
  Lock l;
  prefs.begin("cs", true);
  bool v = prefs.getBool("wifioff", false);
  prefs.end();
  return v;
}
static void wifiSetOff(bool off) {
  {
    Lock l;
    prefs.begin("cs", false);
    prefs.putBool("wifioff", off);
    prefs.end();
  }
  sysLog("wifi", off ? "Wi-Fi kapatıldı (yeniden başlayınca)" : "Wi-Fi açıldı (yeniden başlayınca)");
}

static void wifiKnownLoad() {
  Lock l;
  wifiKnown.clear();
  prefs.begin("wifi", true);
  int n = prefs.getInt("n", 0);
  for (int i = 0; i < n && i < 5; i++) {
    WifiCred c;
    c.ssid = prefs.getString(("s" + String(i)).c_str(), "");
    c.pass = prefs.getString(("p" + String(i)).c_str(), "");
    if (c.ssid.length()) wifiKnown.push_back(c);
  }
  prefs.end();
}

static void wifiKnownSave() {
  Lock l;
  prefs.begin("wifi", false);
  prefs.putInt("n", wifiKnown.size());
  for (size_t i = 0; i < wifiKnown.size(); i++) {
    prefs.putString(("s" + String(i)).c_str(), wifiKnown[i].ssid);
    prefs.putString(("p" + String(i)).c_str(), wifiKnown[i].pass);
  }
  prefs.end();
}

// Başarılı bağlantı listenin başına alınır (en fazla 5 ağ).
static void wifiRemember(const String& ssid, const String& pass) {
  {
    Lock l;
    wifiKnown.erase(std::remove_if(wifiKnown.begin(), wifiKnown.end(), [&](const WifiCred& c) { return c.ssid == ssid; }), wifiKnown.end());
    wifiKnown.insert(wifiKnown.begin(), WifiCred{ssid, pass});
    if (wifiKnown.size() > 5) wifiKnown.resize(5);
    for (auto& n : wifiNets) n.known = n.known || n.ssid == ssid;
  }
  wifiKnownSave();
}
