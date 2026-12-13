#pragma once
// DAXEN VANE sistem katmanı · DAXEN Gözcü bağlantısı ve ev haritası.
// Telefon uygulaması (vane-gozcu/) aynı Wi-Fi'de UDP 47810'a "merhaba" yayınlar; kart yanıt verir ve
// telefon sn'de bir merhaba dedikçe bağlı kalır (6 sn sessizlikte düşer). Bağlıyken Nöbetçi canlı izler,
// Radar listesi ve dinlemesi açık kalır (sys/radar.h); kart yarım sn'de bir nöbetçi durumunu, sn'de bir
// cihaz listesini yollar. Paket biçimi core/linkcalc.h'de.
// Harita telefonda çizilir, parça parça gelir, /daxen/harita.bin'e yazılır; ekranda Radar'ın Harita
// sekmesinde görünür. "Oda öğret": telefon bir odada dururken kart onun sinyalini 8 sn dinler ve o
// odanın parmak izi olarak haritaya yazar (core/mapcalc.h vmRoomFor).
// Bellek: soket ve 1,5 KB alım tamponu Wi-Fi bağlıyken; harita (1,3 KB) yalnızca bağlıyken ya da Radar
// açıkken.

#define VL_FILE "/daxen/harita.bin"

static int vlSock = -1;
static uint8_t* vlBuf = nullptr;  // alım ve gönderim (1,5 KB)
static struct sockaddr_in vlPeer;
static bool vlOn = false;
static uint32_t vlHelloAt = 0, vlStateAt = 0, vlDevAt = 0, vlNodeAt = 0;
static VaneMap* vlMapP = nullptr;
static bool vlMapTried = false;
static VlAsm vlAsm;
static int vlSavedVer = -1;  // bu açılışta kaydedilen son harita sürümü
// oda öğretme
static int vlCalRoom = 0, vlCalN = 0, vlCalSum = 0;
static uint32_t vlCalAt = 0, vlCalTick = 0, vlCalHeard = 0;
static uint8_t vlCalMac[6];
static bool vlCalMacOk = false;

static void vlMapLoad() {
  if (vlMapP || vlMapTried) return;
  vlMapTried = true;
  if (!sdOk || !SD.exists(VL_FILE)) return;
  File f = SD.open(VL_FILE, FILE_READ);
  if (!f) return;
  std::vector<uint8_t> b(f.size() < 4096 ? f.size() : 0);
  bool ok = b.size() && f.read(b.data(), b.size()) == (int)b.size();
  f.close();
  if (!ok) return;
  auto* m = new (std::nothrow) VaneMap;
  if (!m) return;
  if (vmDecode(b.data(), b.size(), *m)) vlMapP = m;
  else delete m;
}
static bool vlMapSave(const VaneMap& m) {
  if (!sdOk) return false;
  if (!SD.exists("/daxen")) SD.mkdir("/daxen");
  std::vector<uint8_t> b(VM_BYTES);
  int n = vmEncode(m, b.data(), b.size());
  File f = SD.open(VL_FILE, FILE_WRITE);
  if (!f) return false;
  bool ok = f.write(b.data(), n) == (size_t)n;
  f.close();
  return ok;
}
static void vlMapFree() {
  delete vlMapP;
  vlMapP = nullptr;
  vlMapTried = false;
}

static void vlSend(int n) {
  if (vlSock < 0 || n <= 0) return;
  lwip_sendto(vlSock, vlBuf, n, MSG_DONTWAIT, (struct sockaddr*)&vlPeer, sizeof vlPeer);
}
static void vlOpenSock() {
  if (vlSock >= 0) return;
  vlBuf = (uint8_t*)malloc(1536);
  if (!vlBuf) return;
  vlSock = lwip_socket(AF_INET, SOCK_DGRAM, 0);
  if (vlSock < 0) {
    free(vlBuf);
    vlBuf = nullptr;
    return;
  }
  struct sockaddr_in a = {};
  a.sin_family = AF_INET;
  a.sin_port = lwip_htons(VL_PORT);
  a.sin_addr.s_addr = INADDR_ANY;
  if (lwip_bind(vlSock, (struct sockaddr*)&a, sizeof a) < 0) {
    lwip_close(vlSock);
    vlSock = -1;
    free(vlBuf);
    vlBuf = nullptr;
    return;
  }
  int fl = lwip_fcntl(vlSock, F_GETFL, 0);
  lwip_fcntl(vlSock, F_SETFL, fl | O_NONBLOCK);
}
static void vlLinkSet(bool on) {
  if (on == vlOn) return;
  vlOn = on;
  agLink(on);
  nbLink(on);
  vlCalRoom = 0;
  if (!on) vlAsm.clear();
  if (!on && htPhone) htStop();  // telefonla başlayan yön bulma telefonla biter
  sysLog("gözcü", on ? "telefon bağlandı" : "telefon bağlantısı düştü");
}
static void vlCloseSock() {
  vlLinkSet(false);
  if (vlSock >= 0) lwip_close(vlSock);
  vlSock = -1;
  free(vlBuf);
  vlBuf = nullptr;
}

static void vlWelcome() {
  VlW w(vlBuf, 64);
  w.head('W');
  w.u16(FW_BUILD);
  vlMapLoad();
  w.u16(vlMapP ? vlMapP->ver : 0);
  vlSend(w.len());
}
static void vlSendMap() {
  vlMapLoad();
  if (!vlMapP) return;
  std::vector<uint8_t> b(VM_BYTES);
  int n = vmEncode(*vlMapP, b.data(), b.size());
  for (int i = 0; i < vlChunkCount(n); i++) vlSend(vlChunk('m', vlMapP->ver, b.data(), n, i, vlBuf, 1536));
}
static void vlAck(uint16_t ver, int idx, int st) {
  VlW w(vlBuf, 16);
  w.head('k');
  w.u16(ver), w.u8(idx), w.u8(st);
  vlSend(w.len());
}
static void vlCalReply(int room, int rssi, int st) {
  VlW w(vlBuf, 16);
  w.head('c');
  w.u8(room), w.u8((uint8_t)rssi), w.u8(st);
  vlSend(w.len());
}

// Telefonun MAC'i: Radar listesinde ya da ARP tablosunda IP'sinden
static bool vlPeerMac(uint8_t* mac) {
  uint8_t ip[4];
  memcpy(ip, &vlPeer.sin_addr.s_addr, 4);
  for (auto& d : agList)
    if (!memcmp(d.ip, ip, 4)) return memcpy(mac, d.mac, 6), true;
  for (int i = 0; i < agTabN; i++)
    if (!memcmp(agArp[i].ip, ip, 4)) return memcpy(mac, agArp[i].mac, 6), true;
  return false;
}

static void vlHandle(int n) {
  char t = vlType(vlBuf, n);
  if (!t) return;
  VlR r(vlBuf + 4, n - 4);
  switch (t) {
    case 'H': {
      bool first = !vlOn;
      vlHelloAt = millis();
      vlLinkSet(true);
      vlWelcome();  // her merhabaya: telefon uygulaması yeniden açılmış olabilir
      if (first) vlDevAt = 0;
      break;
    }
    case 'A':
      if (vlOn) nbArm(r.u8() != 0);
      break;
    case 'L':
      if (vlOn) nbRelearn();
      break;
    case 'T': {
      int s = r.u8();
      if (vlOn && !r.bad && s <= SS_LOW) nbSetSens(s);
      break;
    }
    case 'S':
      if (vlOn && !agScan()) sysLog("gözcü", "tarama başlamadı: " + agError());
      break;
    case 'R':
      if (vlOn) vlSendMap();
      break;
    case 'M': {
      if (!vlOn) break;
      uint16_t ver = r.u16();
      int idx = r.u8(), cnt = r.u8(), len = r.u16();
      if (r.bad || r.p + len > r.n) break;
      if (vlMapP && ver == vlMapP->ver && ver == vlSavedVer) {  // zaten kaydedildi (onay kaybolmuş)
        vlAck(ver, idx, 2);
        break;
      }
      bool done = vlAsm.put(ver, idx, cnt, r.b + r.p, len);
      if (!done) {
        vlAck(ver, idx, 1);
        break;
      }
      auto* m = new (std::nothrow) VaneMap;
      bool ok = m && vmDecode(vlAsm.buf.data(), vlAsm.buf.size(), *m);
      vlAsm.clear();
      if (ok) {
        if (vlMapP) {  // kartın öğrendiği parmak izleri telefonda yoksa korunur
          for (int i = 0; i < VM_ROOMS; i++)
            if (!m->fp[i]) m->fp[i] = vlMapP->fp[i];
        }
        delete vlMapP;
        vlMapP = m;
        vlMapTried = true;
        ok = vlMapSave(*m);
        if (ok) vlSavedVer = ver;
        sysLog("gözcü", "harita alındı (sürüm " + String(ver) + ", " + String(m->rooms()) + " oda)");
        uiToast("Ev haritası telefondan geldi");
      } else delete m;
      vlAck(ver, idx, ok ? 2 : 0);
      break;
    }
    case 'C': {
      int room = r.u8();
      if (!vlOn || r.bad || room < 1 || room > VM_ROOMS) break;
      vlCalRoom = room;
      vlCalN = vlCalSum = 0;
      vlCalAt = vlCalTick = millis();
      vlCalHeard = 0;
      vlCalMacOk = vlPeerMac(vlCalMac);
      if (!vlCalMacOk && !agJobBusy) agPost(agNetCb);  // ARP tablosunu tazele
      break;
    }
    case 'Y': {
      int deg = r.u16();
      if (vlOn && !r.bad) htCompass(deg);
      break;
    }
    case 'U': {
      int op = r.u8();
      uint8_t mac[6];
      if (!vlOn || r.bad || !r.take(mac, 6)) break;
      if (op == HT_OFF) htStop();
      else if (!htStart(mac, (uint8_t)op, true)) uiToast("Yön bulma başlamadı: cihaz listede yok");
      break;
    }
    case 'B': {
      if (!vlOn || !agHeld()) break;
      VlBle e[16];
      int k = vlBleList(r.b + r.p, r.n - r.p, e, 16);
      uint32_t ms = millis();
      for (int i = 0; i < k; i++) agBleSeen(e[i].addr, e[i].rssi, e[i].name, e[i].flags, -1, ms);
      break;
    }
    case 'D': {
      int on = r.u8();
      if (vlOn && !r.bad) nbDeskSet(on != 0);
      break;
    }
    case 'N': {
      uint8_t mac[6];
      int l;
      char nm[41] = {0};
      if (!vlOn || !r.take(mac, 6) || (l = r.u8()) > 40 || !r.take(nm, l)) break;
      for (size_t i = 0; i < agList.size(); i++)
        if (!memcmp(agList[i].mac, mac, 6)) agRename(i, nm);
      break;
    }
  }
}

// Oda öğretme: 2 sn'de bir telefonun dinlenen sinyali (Radar geçmişi), 8 sn sonra ortalama
static void vlCalTickFn(uint32_t ms) {
  if (!vlCalRoom || ms - vlCalTick < 1000) return;
  vlCalTick = ms;
  if (!vlCalMacOk) vlCalMacOk = vlPeerMac(vlCalMac);
  if (vlCalMacOk)
    for (auto& d : agList)
      if (!memcmp(d.mac, vlCalMac, 6) && d.heardMs && d.heardMs != vlCalHeard && ms - d.heardMs < 2000) {
        vlCalHeard = d.heardMs;
        vlCalSum += d.rssi, vlCalN++;
      }
  if (ms - vlCalAt < 8000) return;
  int room = vlCalRoom;
  vlCalRoom = 0;
  vlMapLoad();
  if (vlCalN < 2 || !vlMapP) {
    vlCalReply(room, 0, 0);
    return;
  }
  int avg = (vlCalSum - vlCalN / 2) / vlCalN;
  vlMapP->fp[room - 1] = (int8_t)avg;
  vlMapSave(*vlMapP);
  vlCalReply(room, avg, 1);
  sysLog("gözcü", vlMapP->roomName(room) + " öğrenildi: " + String(avg) + " dBm");
}

static void vlSendDevices(uint32_t ms) {
  auto& L = agList;
  int total = std::min<int>(L.size(), 255);
  int on = agOnline();
  for (int st = 0; st < std::max(1, total); st += VL_PAGE) {
    VlW w(vlBuf, 1536);
    w.head('d');
    int n = std::min(VL_PAGE, total - st);
    w.u8(total), w.u8(on), w.u8(st), w.u8(std::max(0, n));
    for (int i = st; i < st + n; i++) vlDevPut(w, vlFromRad(L[i], radTitle(L[i], agOuiIdx), vlRoomOf(L[i]), ms));
    vlSend(w.len());
  }
}

// Düğümler ve her cihazın düğümlerden duyulan sinyali ('e')
static void vlSendNodes(uint32_t ms) {
  VlW w(vlBuf, 1536);
  w.head('e');
  w.u8(dnUsed);
  for (int i = 0; i < dnUsed; i++) {
    const DnNode& n = dnNodes[i];
    uint32_t ago = (ms - n.ms) / 1000;
    w.bytes(n.mac, 6), w.u8(ago > 255 ? 255 : ago);
    int l = vlUtf8Cut(n.name, strlen(n.name), 20);
    w.u8(l), w.bytes(n.name, l);
  }
  int at = w.n, m = 0;
  w.u8(0);
  for (auto& d : agList) {
    bool any = false;
    for (int i = 0; i < dnUsed; i++) any |= d.nodeR[i] && ms - d.nodeMs[i] < 10000;
    if (!any || d.self || m >= 60) continue;
    w.bytes(d.mac, 6);
    for (int i = 0; i < dnUsed; i++) w.u8(d.nodeR[i] && ms - d.nodeMs[i] < 10000 ? (uint8_t)d.nodeR[i] : 0);
    m++;
  }
  if (w.bad) return;
  vlBuf[at] = m;
  vlSend(w.len());
}

static void vlSvc() {
  uint32_t ms = millis();
  if (WiFi.status() != WL_CONNECTED) {
    if (vlSock >= 0) vlCloseSock();
    return;
  }
  vlOpenSock();
  if (vlSock < 0) return;
  for (int k = 0; k < 6; k++) {
    struct sockaddr_in src = {};
    socklen_t sl = sizeof src;
    int n = lwip_recvfrom(vlSock, vlBuf, 1535, MSG_DONTWAIT, (struct sockaddr*)&src, &sl);
    if (n <= 0) break;
    if (vlType(vlBuf, n) == 'H' || (vlOn && src.sin_addr.s_addr == vlPeer.sin_addr.s_addr)) {
      if (!vlOn || vlType(vlBuf, n) == 'H') vlPeer = src;
      vlHandle(n);
    }
  }
  if (vlOn && ms - vlHelloAt > 6000) vlLinkSet(false);
  if (!agHeld() && vlMapP) vlMapFree();
  if (!vlOn) return;
  vlCalTickFn(ms);
  if (ms - vlStateAt >= 500) {
    vlStateAt = ms;
    vlSend(vlState(nbGet(), nbSensGet(), ms, vlBuf, 1536, nbDeskGet()));
    if (htOpGet() != HT_OFF) vlSend(htPack(vlBuf, 1536));
  }
  if (dnUsed && ms - vlNodeAt >= 2000) {
    vlNodeAt = ms;
    vlSendNodes(ms);
  }
  if (ms - vlDevAt >= 1000) {
    vlDevAt = ms;
    vlMapLoad();
    vlSendDevices(ms);
  }
}

// --- Arayüzün çağırdıkları (core/sysapi.h) ---
static const VaneMap* vlMap() {
  vlMapLoad();
  return vlMapP;
}
static bool vlLinked() { return vlOn; }
static int vlRoomOf(const RadDev& d) {
  if (d.self) return vlMapP ? vmCardRoom(*vlMapP) : 0;
  if (!vlMapP || !d.heardMs || millis() - d.heardMs > 10000) return 0;
  return vmRoomFor(*vlMapP, d.rssi);
}
