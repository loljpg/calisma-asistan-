#pragma once
// Önizleme taklidi: ESP32-A2DP (pschatzmann, v1.8.12) BluetoothA2DPSource'un müzik oturumunun kullandığı kısmı
#include <Arduino.h>
typedef uint8_t esp_bd_addr_t[6];
typedef int esp_a2d_connection_state_t;
struct Frame {
  int16_t channel1, channel2;
};
class BluetoothA2DPSource {
 public:
  bool conn = false, autoReconnect = false, started = false;
  int disconnects = 0, cleans = 0;
  bool (*ssidCb)(const char*, esp_bd_addr_t, int) = nullptr;
  int32_t (*dataCb)(Frame*, int32_t) = nullptr;
  void set_local_name(const char*) {}
  void set_ssid_callback(bool (*cb)(const char*, esp_bd_addr_t, int)) { ssidCb = cb; }
  void set_auto_reconnect(bool on) { autoReconnect = on; }
  void set_on_connection_state_changed(void (*)(esp_a2d_connection_state_t, void*), void* = nullptr) {}
  void set_avrc_passthru_command_callback(void (*)(uint8_t, bool)) {}
  void start(int32_t (*cb)(Frame*, int32_t)) {
    dataCb = cb;
    started = true;
  }
  void end() {}
  bool is_connected() { return conn; }
  void disconnect() {
    disconnects++;
    conn = false;
  }
  void clean_last_connection() { cleans++; }
};
