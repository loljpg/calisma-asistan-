#pragma once
// Günlük dinleme ve çalışma sayıları: müzik oturumu (music/week.h) ve telefondan müzik (src/akis) aynı kaydı tutar.
struct WkDay {
  uint16_t day, songs;    // 1970'ten beri gün (yerel); 45 sn'den uzun dinlenen şarkı
  uint32_t listen, work;  // saniye
  uint16_t pomo, amb;     // biten pomodoro; odak sesi (4 sn'lik birim)
};
static_assert(sizeof(WkDay) == 16, "NVS'teki biçim");
static const int WK_N = 14;
static WkDay wkDays[WK_N];
static bool wkDirty = false;
static uint32_t wkSavedAt = 0;

static uint16_t wkToday() { return timeOk() ? (uint16_t)((time(nullptr) + 3 * 3600) / 86400) : 0; }
static const WkDay* wkDay(uint16_t day) {
  const WkDay& d = wkDays[day % WK_N];
  return d.day == day ? &d : nullptr;
}
static WkDay& wkSlot(uint16_t day) {
  WkDay& d = wkDays[day % WK_N];
  if (d.day != day) memset(&d, 0, sizeof d), d.day = day;
  return d;
}
static WkDay wkSum(uint16_t last, int n) {  // last günüyle biten n gün
  WkDay s;
  memset(&s, 0, sizeof s);
  uint32_t amb = 0;
  for (int i = 0; i < n; i++)
    if (const WkDay* d = wkDay(last - i)) s.listen += d->listen, s.work += d->work, s.pomo += d->pomo, s.songs += d->songs, amb += d->amb;
  s.amb = (uint16_t)std::min<uint32_t>(amb, 65535);
  return s;
}
static void wkSave() {
  if (!wkDirty) return;
  wkDirty = false;
  wkSavedAt = millis();
  Lock l;
  prefs.begin("muzik", false);
  prefs.putBytes("hafta", wkDays, sizeof wkDays);
  prefs.end();
}
static void wkLoadDays() {
  Lock l;
  prefs.begin("muzik", true);
  if (prefs.getBytesLength("hafta") == sizeof wkDays) prefs.getBytes("hafta", wkDays, sizeof wkDays);
  prefs.end();
}
