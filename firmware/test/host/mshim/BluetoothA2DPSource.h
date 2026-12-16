#pragma once
// Önizleme taklidi: ESP32-A2DP (pschatzmann, v1.8.12) BluetoothA2DPSource'un müzik oturumunun kullandığı kısmı
#include <Arduino.h>
typedef uint8_t esp_bd_addr_t[6];
typedef int esp_a2d_connection_state_t;
static const int ESP_A2D_CONNECTION_STATE_CONNECTED = 2;
typedef enum { ESP_A2D_AUDIO_STATE_REMOTE_SUSPEND = 0, ESP_A2D_AUDIO_STATE_STOPPED, ESP_A2D_AUDIO_STATE_STARTED } esp_a2d_audio_state_t;
typedef enum {
  ESP_A2D_MEDIA_CTRL_NONE = 0,
  ESP_A2D_MEDIA_CTRL_CHECK_SRC_RDY,
  ESP_A2D_MEDIA_CTRL_START,
  ESP_A2D_MEDIA_CTRL_STOP,
  ESP_A2D_MEDIA_CTRL_SUSPEND
} esp_a2d_media_ctrl_t;
#define ESP_BT_GAP_AFH_CHANNELS_LEN 10
typedef uint8_t esp_bt_gap_afh_channels[ESP_BT_GAP_AFH_CHANNELS_LEN];
static uint8_t g_afh[ESP_BT_GAP_AFH_CHANNELS_LEN];  // son verilen AFH kanal haritası
static int g_afhCalls = 0;
inline int esp_bt_gap_set_afh_channels(esp_bt_gap_afh_channels c) {
  memcpy(g_afh, c, ESP_BT_GAP_AFH_CHANNELS_LEN);
  g_afhCalls++;
  return 0;
}
static int g_mediaStarts = 0, g_mediaSuspends = 0;  // esp_a2d_media_ctrl(START / SUSPEND) çağrısı
inline int esp_a2d_media_ctrl(esp_a2d_media_ctrl_t c) {
  if (c == ESP_A2D_MEDIA_CTRL_START) g_mediaStarts++;
  if (c == ESP_A2D_MEDIA_CTRL_SUSPEND) g_mediaSuspends++;
  return 0;
}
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
  void (*audioCb)(esp_a2d_audio_state_t, void*) = nullptr;
  void set_on_audio_state_changed(void (*cb)(esp_a2d_audio_state_t, void*), void* = nullptr) { audioCb = cb; }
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
