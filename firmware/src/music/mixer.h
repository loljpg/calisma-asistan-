#pragma once
// Müzik oturumu · ses masasının cihaz tarafı: ayarların saklanması, yankının belleği, şarkı eşitleme.
#include "band.h"
#include "songinfo.h"

struct MixSaved {
  uint8_t ver;
  FxSet s;
};
static uint32_t mixDirtyAt = 0;

static void mixLoad() {  // açılışta (Bluetooth'tan önce; bellek ayırmaz)
  Lock l;
  prefs.begin("muzik", true);
  MixSaved m;
  if (prefs.getBytesLength("masa") == sizeof m && prefs.getBytes("masa", &m, sizeof m) == sizeof m && m.ver == 1) fxSet = m.s;
  plStopFx = prefs.getBool("pfr", true);
  scDelayMs = constrain((int)prefs.getUShort("sgc", 200), 0, 500);
  prefs.end();
  for (auto& g : fxSet.eq) g = constrain((int)g, -EQ_MAX, EQ_MAX);
  if (fxSet.speed >= SPD_COUNT) fxSet.speed = 0;
  fxApply();
}
static void mixSave() {
  mixDirtyAt = 0;
  Lock l;
  prefs.begin("muzik", false);
  MixSaved m;
  memset(&m, 0, sizeof m);
  m.ver = 1;
  m.s = fxSet;
  prefs.putBytes("masa", &m, sizeof m);
  prefs.putBool("pfr", plStopFx);
  prefs.putUShort("sgc", scDelayMs);
  prefs.end();
}
static void mixChanged() {  // ayar değişti: hemen duyulur, 2 sn sonra saklanır
  fxApply();
  mixDirtyAt = millis() | 1;
}

// Yankının 3,6 KB'ı yalnızca açıkken ve çalar hazırken ayrılır; Bluetooth'un payına dokunmaz
static bool mixRoomArm() {
  const uint32_t n = RV_LEN * sizeof(int16_t);
  if (fxC.rv.mem) return true;
  if (plHeap8() < n + PL_BT_MIN + 4096 || plHeap8Max() < n + 256) return false;
  int16_t* m = (int16_t*)calloc(RV_LEN, sizeof(int16_t));
  if (!m) return false;
  xSemaphoreTake(plDecMtx, portMAX_DELAY);
  fxC.rv.mem = m;
  xSemaphoreGive(plDecMtx);
  fxApply();
  return true;
}
static void mixRoomSet(bool on) {
  fxSet.room = on;
  if (on) {
    if (plHx && !mixRoomArm()) {
      fxSet.room = false;
      toast("Yankıya bellek yetmedi (" + String(plHeap8() / 1024) + " KB boş)");
    }
    mixChanged();
    return;
  }
  mixChanged();  // önce kapanır, sonra belleği bırakılır
  if (!fxC.rv.mem) return;
  xSemaphoreTake(plDecMtx, portMAX_DELAY);
  int16_t* m = fxC.rv.mem;
  fxC.rv.mem = nullptr;
  fxC.c.room = false;
  xSemaphoreGive(plDecMtx);
  free(m);
}

static void mixTick() {  // çaların tikinden (20 ms)
  static bool tried = false;
  if (fxSet.room && !fxC.rv.mem && plHx && plPlaying && !tried) {  // açılıştan sonra ilk çalış
    tried = true;
    if (!mixRoomArm()) sysLog("müzik", "yankıya bellek yetmedi: " + plMemText());
  }
  // Şarkı eşitleme: yeni düzeye ~1 sn'de yumuşakça geçer
  float to = si.idx == plCur ? si.gain : 1.f;
  if (fabsf(to - fxSongGain) > 0.004f) {
    fxSongGain += (to - fxSongGain) * 0.08f;
    if (fabsf(to - fxSongGain) <= 0.004f) fxSongGain = to;
    if (fxSet.level) fxApply();
  }
  if (mixDirtyAt && millis() - mixDirtyAt > 2000) mixSave();
}
