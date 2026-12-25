#pragma once
// Elle yazı klavyesinin Bluetooth'u: standart bir BLE klavye (HOGP). Tablette/telefonda uygulama gerekmez.
// Kitaplık NimBLE-Arduino 1.4 (Arduino 2.x ile çalışan sürüm). Eşleşmeler NimBLE'ın kendi kaydında durur; müzik
// oturumunun kulaklık eşleşmesine dokunmaz.
//  - Tuşlar sıraya girer, her turda en çok bir rapor gider (basıldı / bırakıldı), hiçbiri düşmez.
//  - Kart kapanıp açılınca bazı telefonlar "bildirim istiyorum" yazısını yinelemez (eşleşme durur, tuş gelmez).
//    Bu yüzden bağlantı şifrelendikten 2 sn sonra, abonelik görünmese de rapor yollanır.
#include <NimBLEDevice.h>
#include <NimBLEHIDDevice.h>

static const uint8_t KV_HID_MAP[] = {
    0x05, 0x01, 0x09, 0x06, 0xA1, 0x01,              // klavye
    0x85, 0x01,                                      // rapor 1
    0x05, 0x07, 0x19, 0xE0, 0x29, 0xE7, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x08, 0x81, 0x02,  // shift, altgr…
    0x95, 0x01, 0x75, 0x08, 0x81, 0x01,              // ayrılmış
    0x95, 0x05, 0x75, 0x01, 0x05, 0x08, 0x19, 0x01, 0x29, 0x05, 0x91, 0x02, 0x95, 0x01, 0x75, 0x03, 0x91, 0x01,  // ışıklar
    0x95, 0x06, 0x75, 0x08, 0x15, 0x00, 0x25, 0x65, 0x05, 0x07, 0x19, 0x00, 0x29, 0x65, 0x81, 0x00,  // 6 tuş
    0xC0};

static NimBLEServer* bleSrv = nullptr;
static NimBLEHIDDevice* bleHid = nullptr;
static NimBLECharacteristic* bleIn = nullptr;
static volatile uint16_t bleConn = BLE_HS_CONN_HANDLE_NONE;
static volatile bool bleEnc = false;
static volatile uint32_t bleConnAt = 0, bleEncAt = 0;
static char blePeerName[20] = "";
static char bleAvoid[20] = "";        // "Başka cihaza geç": bu cihaz bir süre geri alınmaz
static volatile uint32_t bleAvoidUntil = 0;

static bool bleAvoided() { return bleAvoid[0] && (int32_t)(bleAvoidUntil - millis()) > 0 && !strcmp(bleAvoid, blePeerName); }
class KvServerCb : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer* s, ble_gap_conn_desc* d) override {
    strlcpy(blePeerName, NimBLEAddress(d->peer_id_addr).toString().c_str(), sizeof blePeerName);
    bleEnc = d->sec_state.encrypted;
    bleConnAt = bleEncAt = millis();
    bleConn = d->conn_handle;
    if (bleAvoided()) s->disconnect(d->conn_handle);
  }
  void onDisconnect(NimBLEServer*, ble_gap_conn_desc*) override {
    bleConn = BLE_HS_CONN_HANDLE_NONE;
    bleEnc = false;
  }
  void onAuthenticationComplete(ble_gap_conn_desc* d) override {
    strlcpy(blePeerName, NimBLEAddress(d->peer_id_addr).toString().c_str(), sizeof blePeerName);  // gerçek adres şimdi belli
    if (!d->sec_state.encrypted || bleAvoided()) {
      bleSrv->disconnect(d->conn_handle);
      return;
    }
    bleEncAt = millis();
    bleEnc = true;
  }
};

static bool kvLinked() {
  return bleConn != BLE_HS_CONN_HANDLE_NONE && bleEnc && (bleIn->getSubscribedCount() > 0 || millis() - bleEncAt > 2000);
}
static String kvPeer() { return kvLinked() ? String(blePeerName) : String(""); }

// --- rapor sırası ---
static const int BLE_Q = 96;
static KvKey bleQ[BLE_Q];
static int bleQh = 0, bleQn = 0;
static bool bleDown = false;  // son rapor "basıldı": sıradaki "bırakıldı"
static uint32_t bleSentAt = 0;
static bool kvBleOut(KvKey k) {
  if (!kvLinked() || bleQn == BLE_Q) return false;
  bleQ[(bleQh + bleQn++) % BLE_Q] = k;
  return true;
}
static bool bleReport(uint8_t mod, uint8_t use) {
  uint8_t r[8] = {mod, 0, use, 0, 0, 0, 0, 0};
  bleIn->setValue(r, sizeof r);
  os_mbuf* om = ble_hs_mbuf_from_flat(r, sizeof r);
  return om && ble_gattc_notify_custom(bleConn, bleIn->getHandle(), om) == 0;  // om'u her durumda kitaplık bırakır
}
static void kvBleTick(uint32_t now) {
  static uint32_t advAt = 0;
  if (bleConn == BLE_HS_CONN_HANDLE_NONE) {
    bleQn = 0, bleDown = false;
    if (now - advAt > 1000) {  // bağlı değilken hep görünür
      advAt = now;
      NimBLEAdvertising* a = NimBLEDevice::getAdvertising();
      if (!a->isAdvertising()) a->start();
    }
    return;
  }
  // Şifrelemeyi karşı taraf başlatmadıysa biz isteriz (ilk eşleşmenin sorusu tablette çıkar)
  static uint16_t asked = BLE_HS_CONN_HANDLE_NONE;
  static uint32_t askedAt = 0;
  if (!bleEnc && now - bleConnAt > 1500 && (asked != bleConn || now - askedAt > 30000)) {
    asked = bleConn, askedAt = now;
    NimBLEDevice::startSecurity(bleConn);
  }
  if (!kvLinked() || now - bleSentAt < 8) return;
  if (bleDown) {
    if (bleReport(0, 0)) bleDown = false, bleSentAt = now;
  } else if (bleQn) {
    KvKey k = bleQ[bleQh];
    if (bleReport(k.mod, k.use)) bleQh = (bleQh + 1) % BLE_Q, bleQn--, bleDown = true, bleSentAt = now;
  }
}

static void kvLinkSwitch() {
  if (bleConn == BLE_HS_CONN_HANDLE_NONE) return;
  strlcpy(bleAvoid, blePeerName, sizeof bleAvoid);
  bleAvoidUntil = millis() + 45000;
  bleSrv->disconnect(bleConn);
  delay(150);
}
static void kvLinkForget() {
  if (bleConn != BLE_HS_CONN_HANDLE_NONE) bleSrv->disconnect(bleConn), delay(200);
  NimBLEDevice::deleteAllBonds();
}

static void kvBleBegin() {
  NimBLEDevice::init(KV_NAME);
  NimBLEDevice::setSecurityAuth(true, false, true);  // eşleşme kalıcı, kod sorulmaz, güvenli bağlantı
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);
  bleSrv = NimBLEDevice::createServer();
  static KvServerCb cb;
  bleSrv->setCallbacks(&cb, false);
  bleHid = new NimBLEHIDDevice(bleSrv);
  bleIn = bleHid->inputReport(1);
  bleHid->outputReport(1);  // büyük harf ışığı: tabletin yazacağı yer, kullanılmaz
  bleHid->manufacturer("DAXEN VANE");
  bleHid->pnp(0x01, 0x02E5, 0x0001, 0x0100);  // 0x02E5: Espressif (Bluetooth SIG listesi)
  bleHid->hidInfo(0x00, 0x01);
  bleHid->reportMap((uint8_t*)KV_HID_MAP, sizeof KV_HID_MAP);
  bleHid->startServices();
  bleHid->setBatteryLevel(100);  // kart USB'den beslenir
  NimBLEAdvertising* a = NimBLEDevice::getAdvertising();
  a->setAppearance(0x03C1);  // klavye
  a->addServiceUUID(bleHid->hidService()->getUUID());
  a->setMinInterval(0x20), a->setMaxInterval(0x40);
  a->start();
}
