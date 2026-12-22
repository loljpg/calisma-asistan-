#pragma once
// DAXEN VANE'in kahramanı: ana ekranda yaşar, başlatıcıda gezer, oyunlarda destekler (docs/kahraman.md).
//   hero/art.h    çizim: gövde, pozlar, kıyafetler      hero/scene.h  eşyalar, kar, boyayıcı
//   hero/life.h   XP, seviye, ruh hali (NVS "kedi")     hero/move.h   fizik, esinti yolculuğu, top
//   hero/brain.h  davranışlar, dokunuşlar               hero/games.h  oyunlarda destek
//   hero/loop.h   döngü                                 hero/card.h   kimlik kartı
#include "../ui/widgets.h"

static void noticeOpen();     // os/notify.h
#include "hero/art.h"
#include "hero/scene.h"
#include "hero/life.h"
#include "hero/move.h"
#include "hero/brain.h"
#include "hero/games.h"
#include "hero/loop.h"
#include "hero/card.h"
