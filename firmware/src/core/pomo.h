#pragma once
// Pomodoro: 25 dakika çalışma, 5 dakika mola. Tur, çalışan kronometrenin geçen süresinden hesaplanır (ayrı
// sayaç yok): duraklatma, yeniden başlatma ve telefondan gelen kronometre doğru yerden sürer.
#include <stdint.h>

static const uint32_t POMO_WORK = 25 * 60, POMO_REST = 5 * 60;
struct PomoAn {
  bool rest;      // mola
  uint32_t left;  // bu bölümün kalanı (sn)
  uint32_t len;   // bu bölümün boyu
  int done;       // biten çalışma sayısı
};
static PomoAn pomoAt(uint32_t sec) {
  uint32_t t = sec / (POMO_WORK + POMO_REST), r = sec % (POMO_WORK + POMO_REST);
  if (r < POMO_WORK) return {false, POMO_WORK - r, POMO_WORK, (int)t};
  return {true, POMO_WORK + POMO_REST - r, POMO_REST, (int)t + 1};
}
