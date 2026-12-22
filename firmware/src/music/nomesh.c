// Müzik oturumu · kullanılmayan Bluetooth Mesh bağlantıdan çıkar (~6 KB genel bellek, ~60 KB flaş).
//
// Bluedroid'in görev dağıtıcısı (btc_task.c) her profilin işleyicisine tablodan bağlıdır; Arduino'nun
// derlenmiş kitaplığında Mesh açık olduğu için, hiç çağrılmasa da Mesh'in ağ tamponları (adv.c, net.c)
// yazılıma girer. Aynı adlı boş işleyiciler burada tanımlanınca kitaplıktaki nesneler hiç bağlanmaz.
// Bu yazılım Mesh başlatmaz: tablodaki bu satırlara ileti gelmez.
#define NOMESH(f) \
  void f(void* msg) { (void)msg; }

NOMESH(btc_ble_mesh_prov_call_handler)
NOMESH(btc_ble_mesh_prov_cb_handler)
NOMESH(btc_ble_mesh_model_call_handler)
NOMESH(btc_ble_mesh_model_cb_handler)
NOMESH(btc_ble_mesh_health_server_call_handler)
NOMESH(btc_ble_mesh_health_server_cb_handler)
NOMESH(btc_ble_mesh_config_server_cb_handler)
NOMESH(btc_ble_mesh_generic_server_cb_handler)
NOMESH(btc_ble_mesh_lighting_server_cb_handler)
NOMESH(btc_ble_mesh_sensor_server_cb_handler)
NOMESH(btc_ble_mesh_time_scene_server_cb_handler)
