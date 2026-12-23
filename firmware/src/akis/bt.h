#pragma once
// Telefondan müzik · Bluetooth kulaklık (A2DP kaynağı). Davranışı müzik oturumuyla aynıdır (music/player.h):
// kayıtlı kulaklığa kendiliğinden bağlanır, akış tıkanırsa yeniden başlatır, evin Wi-Fi kanalından kaçınır.
#include "BluetoothA2DPSource.h"
#ifndef HOST
#include <esp_bt.h>
#endif
#include "audio.h"

static BluetoothA2DPSource a2dp;
struct AkDev {
  char name[40];
  int8_t rssi;
};
static AkDev akDev[10];
static volatile uint8_t akDevN = 0;
static volatile uint32_t akBtGen = 0;
static char akTarget[64] = "", akTargetBt[64] = "";  // seçili kulaklık; Bluetooth görevinin baktığı kopya
static SemaphoreHandle_t akBtMtx = nullptr;
static volatile uint8_t akKey = 0;  // kulaklığın tuşu
static bool akBtOn = false, akSafe = false;
static uint32_t akConnAt = 0, akStalls = 0;

static bool akConn() { return akBtOn && a2dp.is_connected(); }
static void akSetTarget(const char* n, bool bt = true) {
  xSemaphoreTake(akBtMtx, portMAX_DELAY);
  snprintf(akTarget, sizeof akTarget, "%s", n);
  if (bt) memcpy(akTargetBt, akTarget, sizeof akTarget);
  xSemaphoreGive(akBtMtx);
}
static bool akOnFound(const char* ssid, esp_bd_addr_t, int rssi) {
  if (!ssid || !ssid[0]) return false;
  xSemaphoreTake(akBtMtx, portMAX_DELAY);
  int i = 0;
  while (i < akDevN && strncmp(akDev[i].name, ssid, sizeof akDev[i].name - 1)) i++;
  if (i < 10) {
    snprintf(akDev[i].name, sizeof akDev[i].name, "%.39s", ssid);
    akDev[i].rssi = (int8_t)rssi;
    if (i == akDevN) akDevN = i + 1, akBtGen++;
  }
  bool pick = akTargetBt[0] && !strcmp(ssid, akTargetBt) && !a2dp.is_connected();
  xSemaphoreGive(akBtMtx);
  return pick;
}
static void akOnState(esp_a2d_connection_state_t, void*) { akBtGen++; }
static void akOnAudio(esp_a2d_audio_state_t st, void*) {
  akAudio = st == ESP_A2D_AUDIO_STATE_STARTED;
  akPullAt = 0;
  akBtGen++;
}
static void akOnAvrc(uint8_t key, bool released) {
  if (!released) akKey = key;
}
static void akApplyAfh(uint8_t wch) {  // evin Wi-Fi kanalının frekansları kullanılmaz (müzik oturumu: plAfhMap)
  uint8_t m[10];
  memset(m, 0xFF, 9);
  m[9] = 0x7F;
  if (wch < 1 || wch > 14) return;
  int fc = wch == 14 ? 2484 : 2407 + 5 * wch;
  for (int n = 0; n < 79; n++)
    if (2402 + n >= fc - 11 && 2402 + n <= fc + 11) m[n / 8] &= (uint8_t)~(1u << (n % 8));
  esp_bt_gap_set_afh_channels(m);
}
static void akBtStart() {
#ifndef HOST
  if (btStart()) esp_bredr_tx_power_set(ESP_PWR_LVL_N0, ESP_PWR_LVL_P9);
#endif
  a2dp.set_local_name("DAXEN VANE");
  a2dp.set_ssid_callback(akOnFound);
  a2dp.set_auto_reconnect(!akSafe);
  a2dp.set_on_connection_state_changed(akOnState);
  a2dp.set_on_audio_state_changed(akOnAudio);
  a2dp.set_avrc_passthru_command_callback(akOnAvrc);
  a2dp.start(akPull);
  akBtOn = true;
}
static void akStatFill(AkStatus& s) {
  s.flags = (akConn() && akTake ? 1 : 0) | (akAudio ? 2 : 0) | (akWant ? 4 : 0) | (akRing.filling ? 8 : 0);
  s.vol = (uint8_t)akVol, s.heapKb = (uint8_t)std::min<uint32_t>(255, akFree8() / 1024), s.fw = FW_BUILD;
}
static void akBtPick(const char* name) {
  bool same = !strcmp(name, akTarget);
  akSetTarget(name);
  prefs.begin("muzik", false);
  prefs.putString("kul", akTarget);
  prefs.end();
  akSafe = false;
  if (!same && akConn()) {
    a2dp.clean_last_connection();
    a2dp.disconnect();
  }
  akBtGen++;
}
// Akış açılmadıysa ya da kulaklık almayı bıraktıysa yeniden başlatır (müzik oturumunda denenmiş kurallar)
static void akBtTick(uint32_t ms) {
  static uint32_t nudge = 0, flushAt = 0, lastFlush = 0;
  static bool was = false, stalled = false;
  bool c = akConn();
  if (c != was) {
    was = c;
    akConnAt = ms;
    akLog(c ? "kulaklık bağlandı" : "kulaklık ayrıldı");
    if (c) akApplyAfh(akLinkCh());
    akBtGen++;
  }
  if (!c) return;
  bool stall = akAudio && akPullAt && ms - akPullAt > 3000;
  if (stall && !stalled) akStalls++, akLog("ses akışı tıkandı");
  stalled = stall;
  if (stall && !flushAt && ms - akPullAt > 5000 && (!lastFlush || ms - lastFlush > 20000)) {
    flushAt = lastFlush = ms;
    esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_SUSPEND);
  }
  if (flushAt && (!akAudio || ms - flushAt > 2000)) {
    flushAt = 0;
    esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_START);
  }
  if (!akAudio && ms - akConnAt > 15000 && ms - nudge > 10000) {
    nudge = ms;
    esp_a2d_media_ctrl(ESP_A2D_MEDIA_CTRL_START);
  }
}
