#pragma once
// DAXEN VANE arayüzü: tasarım sistemi, kabuk ve uygulamalar (sırası önemli).
// main.cpp (cihaz) ve ev önizleme düzeneği aynı dosyayı içerir.
#include "core/types.h"
#include "core/state.h"
#include "core/util.h"
#include "core/sysapi.h"
#include "core/migrate.h"
#include "core/log.h"
#include "core/auth.h"
#include "core/netcalc.h"
#include "core/blecalc.h"
#include "core/miniscan.h"
#include "ui/theme.h"
#include "ui/icons.h"
#include "ui/widgets.h"
#include "ui/keyboard.h"
#include "os/kernel.h"
#include "os/shell.h"
#include "os/authui.h"

#include "apps/yks.h"
#include "apps/settings.h"
#include "apps/phone.h"
#include "apps/files.h"
#include "apps/games.h"
#include "apps/transfer.h"
#include "apps/todo.h"
#include "apps/calc.h"
#include "apps/clock.h"
#include "apps/weather.h"
#include "apps/market.h"  // döviz, altın, borsa, kripto, TEFAS fonları
#include "apps/notes.h"
#include "apps/photos.h"
#include "apps/reader.h"
#include "apps/draw.h"
#include "apps/cards.h"
#include "apps/light.h"
#include "apps/lua.h"
#include "apps/store.h"  // isteğe bağlı Lua uygulamaları (varlık paketinden)
#include "apps/taskman.h"
#include "apps/terminal.h"
#include "apps/network.h"
#include "apps/bench.h"  // CYD Infinity Engine: işlemci, ekran ve bellek kıyası

#include "os/membudget.h"  // ağır işlerin bellek bütçesi (uygulamaların durumunu okur)
#include "os/home.h"
#include "os/registry.h"
