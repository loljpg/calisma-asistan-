#pragma once
// Sahte duvar saati: sınama günün hangi saatinde koşarsa koşsun aynı sonucu verir (host_sys.h'den önce eklenir)
#include <cstring>
#include <ctime>
#include <sys/time.h>
#include <signal.h>
#include <Arduino.h>
static time_t g_epoch = 1766480400;  // 23 Aralık 2025 12:00 (Istanbul)
static time_t heroFakeTime(time_t* p) {
  time_t v = g_epoch + (time_t)(millis() / 1000);
  if (p) *p = v;
  return v;
}
#define time(p) heroFakeTime(p)
static void setClock(int y, int mo, int d, int h, int mi, int s = 0) {  // Istanbul saati
  struct tm t;
  memset(&t, 0, sizeof t);
  t.tm_year = y - 1900, t.tm_mon = mo - 1, t.tm_mday = d, t.tm_hour = h, t.tm_min = mi, t.tm_sec = s;
  g_epoch = timegm(&t) - 3 * 3600 - (time_t)(millis() / 1000);
}
