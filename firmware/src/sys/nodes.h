#pragma once
// DAXEN VANE sistem katmanı · Ek ESP32 düğümleri ve Bluetooth listesi.
// Düğüm: aynı Wi-Fi'ye bağlı sıradan bir ESP32 (src/node/, docs/dugum.md). Kendi yerinden duyduğu
// Wi-Fi istasyonlarının ve BLE cihazlarının sinyalini 2 sn'de bir UDP 47811'e yayar (core/nodecalc.h).
// Kart en çok 4 düğümü tanır; Radar listesi tutulurken (uygulama ya da Gözcü açık) her cihaza düğümlerin
// duyduğu sinyali yazar. Gözcü bunları haritada düğüm yerleriyle birleştirip konum tahmin eder.
// Bluetooth cihazları Radar listesine "ble" işaretiyle girer: telefonun (Gözcü 'B' paketi) ya da
// düğümlerin duyduğu sinyalle. Kartın kendisinde Bluetooth yığını yok (flaş ve bellek yetmez).
// main.cpp'den sırayla eklenir (radar.h'den sonra).

#define DN_NODES 4
#define DN_BLE_MAX 16
static DnNode dnNodes[DN_NODES];
static int dnUsed = 0;
static int dnSock = -1;
static uint8_t* dnBuf = nullptr;

static void dnClose() {
  if (dnSock >= 0) lwip_close(dnSock);
  dnSock = -1;
  free(dnBuf);
  dnBuf = nullptr;
}
static void dnOpen() {
  if (dnSock >= 0) return;
  if (!dnBuf) dnBuf = (uint8_t*)malloc(1024);
  if (!dnBuf) return;
  dnSock = lwip_socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (dnSock < 0) return;
  int one = 1;
  lwip_setsockopt(dnSock, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
  struct sockaddr_in a = {};
  a.sin_family = AF_INET;
  a.sin_port = lwip_htons(DN_PORT);
  a.sin_addr.s_addr = INADDR_ANY;
  if (lwip_bind(dnSock, (struct sockaddr*)&a, sizeof a) < 0) {
    dnClose();
    return;
  }
  int fl = lwip_fcntl(dnSock, F_GETFL, 0);
  lwip_fcntl(dnSock, F_SETFL, fl | O_NONBLOCK);
}

static int dnSlot(const uint8_t* mac, const uint8_t* ip, const std::string& name, uint32_t ms) {
  int k = -1, old = 0;
  for (int i = 0; i < dnUsed; i++) {
    if (!memcmp(dnNodes[i].mac, mac, 6)) k = i;
    if (dnNodes[i].ms < dnNodes[old].ms) old = i;
  }
  if (k < 0) {
    if (dnUsed < DN_NODES) k = dnUsed++;
    else if (ms - dnNodes[old].ms > 300000) k = old;  // 5 dk susan düğümün yeri
    else return -1;
    memset(&dnNodes[k], 0, sizeof(DnNode));
    memcpy(dnNodes[k].mac, mac, 6);
    for (auto& d : agList) d.nodeR[k] = 0, d.nodeMs[k] = 0;
    sysLog("düğüm", "yeni düğüm: " + String(name.c_str()));
  }
  DnNode& n = dnNodes[k];
  memcpy(n.ip, ip, 4);
  snprintf(n.name, sizeof n.name, "%s", name.c_str());
  n.ms = ms;
  return k;
}

static int agBleCount() {
  int n = 0;
  for (auto& d : agList) n += d.ble;
  return n;
}
// Bluetooth kaydı: node < 0 telefondan (sinyal telefona göre), yoksa o düğümden
static void agBleSeen(const uint8_t* addr, int rssi, const char* name, uint8_t flags, int node, uint32_t ms) {
  RadDev* d = nullptr;
  for (auto& x : agList)
    if (x.ble && !memcmp(x.mac, addr, 6)) d = &x;
  if (!d) {
    if (agBleCount() >= DN_BLE_MAX || (int)agList.size() >= RD_MAX || agList.empty() || agPhase != RP_IDLE || agJobBusy) return;
    RadDev nd;
    memcpy(nd.mac, addr, 6);
    nd.ble = true;
    nd.via = "Bluetooth";
    nd.first = nd.last = timeOk() ? (uint32_t)time(nullptr) : 0;
    agRtt[agList.size()] = -1;
    agList.push_back(nd);
    d = &agList.back();
  }
  if (name && name[0]) d->host = name;
  d->seenMs = ms;
  d->away = false;
  if (node < 0) d->rssi = (int8_t)rssi, d->heardMs = ms, d->bleFlags = flags;
  else d->nodeR[node] = (int8_t)rssi, d->nodeMs[node] = ms;
}

static void dnSvc() {
  if (WiFi.status() != WL_CONNECTED) {
    if (dnSock >= 0) dnClose();
    return;
  }
  dnOpen();
  if (dnSock < 0) return;
  uint32_t ms = millis();
  for (int k = 0; k < 4; k++) {
    struct sockaddr_in src = {};
    socklen_t sl = sizeof src;
    int n = lwip_recvfrom(dnSock, dnBuf, 1024, MSG_DONTWAIT, (struct sockaddr*)&src, &sl);
    if (n <= 0) break;
    DnReport r;
    if (!dnDecode(dnBuf, n, r)) continue;
    uint8_t ip[4];
    memcpy(ip, &src.sin_addr.s_addr, 4);
    int slot = dnSlot(r.node, ip, r.name, ms);
    if (slot < 0 || !agHeld()) continue;
    for (auto& it : r.items) {
      if (it.kind == 1) {
        agBleSeen(it.mac, it.rssi, it.name.c_str(), 0, slot, ms);
        continue;
      }
      for (auto& d : agList)
        if (!d.ble && !memcmp(d.mac, it.mac, 6)) d.nodeR[slot] = it.rssi, d.nodeMs[slot] = ms;
    }
  }
}

// --- Arayüzün çağırdıkları (core/sysapi.h) ---
static int dnCount() {
  int n = 0;
  for (int i = 0; i < dnUsed; i++) n += millis() - dnNodes[i].ms < 30000;
  return n;
}
static const DnNode* dnNode(int i) { return i >= 0 && i < dnUsed ? &dnNodes[i] : nullptr; }
static bool agApproaching(String& who) {
  uint32_t ms = millis();
  const RadDev* best = nullptr;
  for (auto& d : agList)
    if (radApproach(d, ms) && (!best || d.rssi > best->rssi)) best = &d;
  if (!best) return false;
  who = radTitle(*best, agOuiIdx);
  return true;
}
