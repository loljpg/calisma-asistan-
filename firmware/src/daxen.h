#pragma once
// DAXEN VANE arayüzü: tasarım sistemi, kabuk ve uygulamalar (sırası önemli).
// main.cpp (cihaz) ve ev önizleme düzeneği aynı dosyayı içerir.
#include "core/types.h"
#include "core/state.h"
#include "core/util.h"
#ifndef DX_MUSIC
#include "core/sirala.h"
#endif
#include "core/clockcalc.h"  // elle saat ayarı, pilli saat (DS3231) biçimi
#include "core/fwmark.h"  // yazılım dosyalarındaki sürüm işareti
#include "core/sysapi.h"
#include "core/migrate.h"
#include "core/log.h"
#include "core/auth.h"
#include "core/elab.h"  // El Laboratuvarı eşleştirmesi (QR, tek kullanımlık kod)
#include "core/satcalc.h"  // Satoshi: SHA-256d, stratum işi, zorluk, adres doğrulama
#include "core/netcalc.h"
#include "core/miniscan.h"
#ifndef DX_MUSIC
#include "core/miniprint.h"
#endif
#include "ui/theme.h"
#include "ui/icons.h"
#include "ui/widgets.h"
#include "ui/keyboard.h"
#include "os/kernel.h"
#include "os/shell.h"
#include "os/authui.h"
#include "os/session.h"  // oturumlar (Araçlar / Müzik): kalıcı seçim, açılıştaki seçim ekranı
#ifdef DX_MUSIC
#include "music/player.h"  // müzik oturumunun çaları (kulaklık, MP3); arayüzü apps/player.h
#endif

// Müzik oturumunun yazılımı (DX_MUSIC, music/music_main.cpp) Wi-Fi'li ve telefonlu uygulamaları içermez;
// onların yerine "Araçlar" ekranı açılır (apps/session.h). Ayrıntı: docs/oturumlar.md.
#ifndef DX_MUSIC
static void prepOpen(uint8_t kind);  // apps/prep.h: oturum yazılımını indirip açma ekranı
#endif
#ifdef DX_DAXEN
#include "core/zeka.h"  // Daxen'in sözü: konuşma, plan, istek ve cevap (docs/daxen)
#include "core/doktor.h"  // kartın kendi ölçümleri
#include "apps/odak.h"  // kronometre, Pomodoro, odak modu (YKS yalnız müzik oturumunda)
#else
#include "apps/yks.h"
#endif
#include "apps/settings.h"
#ifndef DX_MUSIC
#include "apps/files.h"
#endif
#include "apps/games.h"
#ifndef DX_MUSIC
#include "apps/transfer.h"
#endif
#include "apps/todo.h"
#ifndef DX_MUSIC
#include "apps/calc.h"
#endif
#include "apps/clock.h"
#ifndef DX_MUSIC
#include "apps/weather.h"
#include "apps/market.h"  // döviz, altın, borsa, kripto, TEFAS fonları
#endif
#include "apps/notes.h"
#ifndef DX_MUSIC  // müzik oturumu yalnızca dinlerken gerekenleri taşır (docs/oturumlar.md)
#include "apps/photos.h"
#include "apps/reader.h"
#include "apps/draw.h"
#include "apps/cards.h"
#include "apps/light.h"
#endif
#ifndef DX_MUSIC
#include "apps/lua.h"
#include "apps/store.h"  // isteğe bağlı Lua uygulamaları (varlık paketinden)
#endif
#ifndef DX_MUSIC
#include "apps/taskman.h"
#include "apps/terminal.h"
#include "apps/network.h"
#include "apps/sentry.h"  // Oda Nöbetçisi: Wi-Fi CSI ile hareket, ışık değişimi
#include "apps/radar.h"   // Ağ Radarı: aynı Wi-Fi'deki cihazlar, üretici ve ad
#include "apps/satoshi.h"  // Satoshi: öğrenme amaçlı Bitcoin solo kazısı
#else
#include "apps/player.h"  // SD'den Bluetooth kulaklığa müzik
#include "apps/focus.h"   // odak sesleri (kartta üretilen gürültüler)
#include "apps/stylo.h"   // Stylophone (dokunmatik tuş şeridi)
#endif
#ifndef DX_MUSIC
#include "apps/prep.h"    // oturum yazılımının hazırlanması: adımlar, hata, telefondan yükleme
#include "apps/klavye.h"  // elle yazı klavyesi oturumuna geçiş
#endif
#include "apps/session.h"  // öteki oturuma geçiş (Araçlar ↔ Müzik, docs/oturumlar.md)
#ifdef DX_MUSIC
#include "music/away.h"  // müzik oturumunda olmayan uygulamaların yerine geçenler
#endif

#include "os/membudget.h"  // ağır işlerin bellek bütçesi (uygulamaların durumunu okur)
#include "os/home.h"
#ifdef DX_DAXEN
#include "apps/daxen.h"  // Daxen'le sohbet, planlar
#include "os/doktor.h"   // ölçüm, Kendini sına
#endif
#include "os/registry.h"
