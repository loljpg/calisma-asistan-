#pragma once
// DAXEN VANE sistem katmanı · Satoshi: öğrenme amaçlı Bitcoin solo kazısı (docs/satoshi.md).
// main.cpp'den sırayla eklenir (tek çeviri birimi); kendinden önceki dosyalardaki tanımları kullanır.
//
// Üç süreç:
//  - "satoshi": havuzla Stratum v1 konuşur (TCP, satır başına bir JSON). İşi alır, başlığı kurar
//    (core/satcalc.h), bulunan payları gönderir, hızı ve sayaçları günceller. Çekirdek 0, öncelik 1,
//    çoğunlukla uyur.
//  - "kazı0" / "kazı1": nonce dener (iki çekirdekte, nonce alanının iki yarısı). Öncelik 0: yalnızca
//    işlemci boşken çalışır; arayüz, ağ ve Wi-Fi her zaman önce gelir.
// Durum satSt'de (Lock ile), ayarlar satCfg'de (NVS "sat"). Ödül adresi kodda yok: kullanıcı girer.

static const double SAT_SUGGEST_DIFF = 0.001;  // havuza önerilen pay zorluğu (~40 kH/s'de 2 dakikada bir pay)
static volatile bool satRun = false;
static int satNetPid = -1, satWkPid[2] = {-1, -1};
static uint32_t satSeq = 0;        // iş değişince artar (Lock); 0: iş yok
static SatWork satWork;            // Lock
static double satTarget = 1;       // havuz zorluğu (Lock)
static volatile bool satExhausted = false;  // nonce alanı bitti: yeni extranonce2 gerekli
static volatile uint32_t satCount[2] = {0, 0};  // görev başına denenen (taşabilir; farkı alınır)
struct SatFound {
  uint32_t seq, nonce;
  double diff;
};
static std::vector<SatFound> satFoundQ;  // Lock

static void satLoadCfg() {
  Lock l;
  prefs.begin("sat", true);
  satCfg.addr = prefs.getString("addr", "");
  satCfg.worker = prefs.getString("wrk", "daxen");
  satCfg.host = prefs.getString("host", "public-pool.io");
  satCfg.port = prefs.getUShort("port", 21496);
  satCfg.autoStart = prefs.getBool("auto", false);
  satSt.bestAll = prefs.getDouble("best", 0);
  prefs.end();
}

static void satSaveCfg() {
  Lock l;
  prefs.begin("sat", false);
  prefs.putString("addr", satCfg.addr);
  prefs.putString("wrk", satCfg.worker);
  prefs.putString("host", satCfg.host);
  prefs.putUShort("port", satCfg.port);
  prefs.putBool("auto", satCfg.autoStart);
  prefs.end();
}

static void satPhase(uint8_t ph, const String& msg) {
  Lock l;
  satSt.phase = ph;
  satSt.msg = msg;
}

// --- Kazı görevleri ---
static void satMine(Proc* p, int idx) {
  uint32_t mySeq = 0, nonce = 0, left = 0, out[8];
  SatWork w;
  double target, best = 0;
  {
    Lock l;
    target = satTarget;
  }
  while (!p->killReq && satRun) {
    {
      Lock l;
      if (satSeq != mySeq) {
        mySeq = satSeq;
        if (mySeq) w = satWork;
        nonce = idx ? 0x80000000u : 0;
        left = 0x80000000u;
      }
    }
    if (!mySeq || !left) {
      if (mySeq && !left) satExhausted = true;
      vTaskDelay(pdMS_TO_TICKS(100));
      continue;
    }
    uint32_t n = std::min<uint32_t>(left, 2048);
    for (uint32_t i = 0; i < n; i++, nonce++) {
      satHashNonce(w, nonce, out);
      if (satBswap(out[7]) >= 0x20000) continue;  // zorluk < ~0,00001: hiçbir şeye yetmez
      double d = satHashDiff(out);
      if (d > best) best = d;
      if (d >= target) {
        Lock l;
        if (satFoundQ.size() < 8) satFoundQ.push_back({mySeq, nonce, d});
      }
    }
    left -= n;
    satCount[idx] += n;
    {
      Lock l;
      if (best > satSt.best) satSt.best = best;
      target = satTarget;  // havuz zorluğu değişebilir
    }
    vTaskDelay(1);  // aynı öncelikteki boşta görevine (bekçi köpeği) fırsat
  }
}
static void satMine0(Proc* p) { satMine(p, 0); }
static void satMine1(Proc* p) { satMine(p, 1); }

// --- Stratum ---
static bool satSend(WiFiClient& c, JsonDocument& d) {
  String s;
  serializeJson(d, s);
  s += '\n';
  return c.print(s) == s.length();
}

static void satNetProc(Proc* p) {
  String addr, worker, host;
  uint16_t port;
  {
    Lock l;
    addr = satCfg.addr;
    worker = satCfg.worker;
    host = satCfg.host;
    port = satCfg.port;
  }
  String user = addr + (worker.length() ? "." + worker : String());
  uint32_t rateAt = millis(), last0 = satCount[0], last1 = satCount[1];
  double rate = 0;
  int backoff = 0;
  auto tickRate = [&]() {
    uint32_t now = millis();
    if (now - rateAt < 2000) return;
    uint32_t c0 = satCount[0], c1 = satCount[1];
    uint32_t dn = (c0 - last0) + (c1 - last1);
    last0 = c0, last1 = c1;
    double r = dn * 1000.0 / (now - rateAt);
    rate = rate ? rate * 0.7 + r * 0.3 : r;
    rateAt = now;
    double bestNow;
    {
      Lock l;
      satSt.rate = rate;
      satSt.hashes += dn;
      bestNow = satSt.best;
    }
    static double savedBest = 0;
    if (bestNow > satSt.bestAll && bestNow > savedBest * 1.01) {  // tüm zamanların en iyisi: NVS'e (seyrek)
      savedBest = bestNow;
      Lock l;
      satSt.bestAll = bestNow;
      prefs.begin("sat", false);
      prefs.putDouble("best", bestNow);
      prefs.end();
    }
  };
  auto wait = [&](uint32_t ms) {
    uint32_t t0 = millis();
    while (!p->killReq && satRun && millis() - t0 < ms) {
      tickRate();
      vTaskDelay(pdMS_TO_TICKS(100));
    }
  };

  while (!p->killReq && satRun) {
    if (WiFi.status() != WL_CONNECTED) {
      satPhase(SAT_NOWIFI, "Wi-Fi bekleniyor");
      wait(2000);
      continue;
    }
    satPhase(SAT_CONNECTING, host + ":" + String(port) + " bağlanıyor");
    WiFiClient c;
    if (!c.connect(host.c_str(), port, 8000)) {
      backoff = std::min(backoff + 1, 6);
      satPhase(SAT_ERROR, "Havuza bağlanılamadı (" + host + ")");
      sysLog("satoshi", "havuza bağlanılamadı: " + host + ":" + String(port));
      wait(5000UL * backoff);
      continue;
    }
    c.setNoDelay(true);
    sysLog("satoshi", "havuza bağlandı: " + host);
    {
      JsonDocument d;
      d["id"] = 1;
      d["method"] = "mining.subscribe";
      d["params"][0] = "DAXEN-Satoshi/1";
      satSend(c, d);
      d.clear();
      d["id"] = 2;
      d["method"] = "mining.authorize";
      d["params"][0] = user;
      d["params"][1] = "x";
      satSend(c, d);
      d.clear();
      d["id"] = 3;
      d["method"] = "mining.suggest_difficulty";
      d["params"][0] = SAT_SUGGEST_DIFF;
      satSend(c, d);
    }
    String rx, ex1;
    int ex2Size = 4;
    uint64_t ex2 = 0;
    SatJob job;
    bool haveJob = false, authFail = false;
    uint32_t lastRx = millis(), workSeq = 0;
    int nextId = 10;
    double netDiff = 0;
    auto rebuild = [&]() {
      SatWork w;
      if (!satBuildWork(job, ex1, satEx2(ex2, ex2Size), w)) return;
      Lock l;
      satWork = w;
      satSeq = (satSeq + 1) | 1;  // 0'a dönmesin
      workSeq = satSeq;
      satFoundQ.clear();
      satExhausted = false;
    };
    while (!p->killReq && satRun && c.connected()) {
      while (c.available()) {
        char ch = c.read();
        if (ch == '\n') {
          lastRx = millis();
          JsonDocument d;
          if (!deserializeJson(d, rx)) {
            const char* m = d["method"] | "";
            int id = d["id"] | -1;
            if (!strcmp(m, "mining.notify")) {
              JsonArrayConst a = d["params"];
              job.id = a[0] | "";
              job.prevhash = a[1] | "";
              job.coinb1 = a[2] | "";
              job.coinb2 = a[3] | "";
              job.branch.clear();
              for (JsonVariantConst b : a[4].as<JsonArrayConst>()) job.branch.push_back(b | "");
              job.version = a[5] | "";
              job.nbits = a[6] | "";
              job.ntime = a[7] | "";
              job.clean = a[8] | false;
              haveJob = ex1.length() > 0;
              ex2 = 0;
              netDiff = satNbitsDiff(satHex32(job.nbits));
              if (haveJob) rebuild();
              Lock l;
              satSt.jobs++;
              satSt.netDiff = netDiff;
              uint32_t ht = satHeight(job.coinb1);
              if (ht) satSt.height = ht;
              if (haveJob && satSt.phase != SAT_MINING) satSt.phase = SAT_MINING, satSt.msg = host;
            } else if (!strcmp(m, "mining.set_difficulty")) {
              double df = d["params"][0] | 1.0;
              Lock l;
              satTarget = df > 0 ? df : 1;
              satSt.poolDiff = satTarget;
            } else if (id == 1) {
              ex1 = d["result"][1] | "";
              ex2Size = d["result"][2] | 4;
              if (!ex1.length()) sysLog("satoshi", "abonelik cevabı okunamadı");
            } else if (id == 2) {
              if (!(d["result"] | false)) {
                authFail = true;
                satPhase(SAT_ERROR, "Havuz adresi kabul etmedi");
                sysLog("satoshi", "havuz yetkilendirmeyi reddetti");
              }
            } else if (id >= 10) {
              bool ok = d["result"] | false;
              Lock l;
              if (ok) satSt.accepted++;
              else satSt.rejected++;
            }
          }
          rx = "";
        } else if (rx.length() < 6000) {
          rx += ch;
        } else {
          rx = "";  // çok uzun satır: at
        }
      }
      if (authFail) break;
      // Bulunan paylar
      std::vector<SatFound> f;
      SatWork w;
      {
        Lock l;
        f.swap(satFoundQ);
        w = satWork;
      }
      for (const SatFound& s : f) {
        if (s.seq != workSeq) continue;  // eski iş
        char nh[9];
        snprintf(nh, sizeof nh, "%08x", (unsigned)s.nonce);
        JsonDocument d;
        d["id"] = nextId++;
        d["method"] = "mining.submit";
        d["params"][0] = user;
        d["params"][1] = w.jobId;
        d["params"][2] = w.ex2;
        d["params"][3] = w.ntime;
        d["params"][4] = nh;
        satSend(c, d);
        bool block = netDiff > 0 && s.diff >= netDiff;
        {
          Lock l;
          satSt.shares++;
          if (block) satSt.blockFound = true;
        }
        if (block) {
          sysLog("satoshi", "AĞ ZORLUĞUNU GEÇEN KARMA GÖNDERİLDİ (blok adayı)");
          notify(I_BITCOIN, "Satoshi: blok adayı bulundu ve gönderildi!");
        }
      }
      if (satExhausted && haveJob) {
        ex2++;
        rebuild();
      }
      if (millis() - lastRx > 180000) {  // 3 dakikadır sessiz: yeniden bağlan
        sysLog("satoshi", "havuz sessiz; yeniden bağlanılıyor");
        break;
      }
      tickRate();
      vTaskDelay(pdMS_TO_TICKS(30));
    }
    c.stop();
    {
      Lock l;
      satSeq = 0;  // görevler beklesin
      satFoundQ.clear();
    }
    if (p->killReq || !satRun) break;
    if (authFail) {
      wait(60000);
      continue;
    }
    backoff = std::min(backoff + 1, 6);
    satPhase(SAT_CONNECTING, "Bağlantı koptu, yeniden deneniyor");
    wait(3000UL * backoff);
  }
}

static bool satRunning() { return satRun; }

// Kazıyı başlatır; olmazsa nedeni why'a yazar
static bool satStart(String* why) {
  if (satRun) return true;
  if (!satAddrOk(satCfg.addr)) {
    satPhase(SAT_NOADDR, "Ödül adresi girilmedi");
    if (why) *why = "Önce geçerli bir Bitcoin adresi gir.";
    return false;
  }
  if (sysHeapMaxAlloc() < 24 * 1024) {
    if (why) *why = "Bellek yetersiz; ağır uygulamaları kapatıp yeniden dene.";
    return false;
  }
  {
    Lock l;
    double ba = satSt.bestAll;
    satSt = SatStats();
    satSt.bestAll = ba;
    satSt.startMs = millis();
    satSeq = 0;
    satFoundQ.clear();
  }
  satRun = true;
  satNetPid = kSpawn("satoshi", satNetProc, 8192, false, K_PROC_PRIO, 0);
  if (satNetPid < 0) {
    satRun = false;
    if (why) *why = "Süreç açılamadı (bellek).";
    return false;
  }
  satWkPid[0] = kSpawn("kazı0", satMine0, 3072, false, 0, 0);
  satWkPid[1] = kSpawn("kazı1", satMine1, 3072, false, 0, 1);
  {
    Lock l;
    satSt.workers = (satWkPid[0] >= 0) + (satWkPid[1] >= 0);
  }
  sysLog("satoshi", "kazı başladı (" + String(satSt.workers) + " görev)");
  return true;
}

static void satStop() {
  if (!satRun) return;
  satRun = false;
  for (int pid : {satNetPid, satWkPid[0], satWkPid[1]})
    if (pid >= 0) {
      kStop(pid);
      kWait(pid, 3000);
    }
  satNetPid = satWkPid[0] = satWkPid[1] = -1;
  satPhase(SAT_OFF, "Durdu");
  {
    Lock l;
    satSt.rate = 0;
    satSt.workers = 0;
  }
  sysLog("satoshi", "kazı durdu");
}

// Açılışta: ayarları yükler, istenmişse kazıyı başlatır
static void satBoot() {
  satLoadCfg();
  if (satCfg.autoStart && satAddrOk(satCfg.addr)) satStart();
}
