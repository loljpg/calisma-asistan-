#pragma once
// Önizleme taklidi: ESP-IDF Bluetooth denetleyicisi (müzik oturumu yalnız klasik kipte başlatır)
#include <stdint.h>
typedef int esp_err_t;
#ifndef ESP_OK
#define ESP_OK 0
#endif
typedef enum { ESP_BT_MODE_IDLE = 0, ESP_BT_MODE_BLE = 1, ESP_BT_MODE_CLASSIC_BT = 2, ESP_BT_MODE_BTDM = 3 } esp_bt_mode_t;
typedef enum {
  ESP_BT_CONTROLLER_STATUS_IDLE = 0,
  ESP_BT_CONTROLLER_STATUS_INITED,
  ESP_BT_CONTROLLER_STATUS_ENABLED
} esp_bt_controller_status_t;
struct esp_bt_controller_config_t {
  int mode;
};
#define BT_CONTROLLER_INIT_CONFIG_DEFAULT() \
  esp_bt_controller_config_t { ESP_BT_MODE_BTDM }
// Denetimler için: bırakılan, başlatılan ve açılan kip
static int g_btReleased = -1, g_btInitMode = -1, g_btEnableMode = -1;
static esp_bt_controller_status_t g_btStatus = ESP_BT_CONTROLLER_STATUS_IDLE;
inline esp_bt_controller_status_t esp_bt_controller_get_status() { return g_btStatus; }
inline esp_err_t esp_bt_controller_mem_release(esp_bt_mode_t m) {
  g_btReleased = m;
  return ESP_OK;
}
inline esp_err_t esp_bt_controller_init(esp_bt_controller_config_t* c) {
  g_btInitMode = c->mode;
  g_btStatus = ESP_BT_CONTROLLER_STATUS_INITED;
  return ESP_OK;
}
inline esp_err_t esp_bt_controller_enable(esp_bt_mode_t m) {
  if (m != g_btInitMode) return 0x102;  // ESP_ERR_INVALID_ARG: kip başlatılanla aynı olmalı
  g_btEnableMode = m;
  g_btStatus = ESP_BT_CONTROLLER_STATUS_ENABLED;
  return ESP_OK;
}
