#pragma once
// SD karta güvenli kayıt (yalnız Araçlar; müzik oturumu bu dosyayı içermez). Yeni içerik önce "<yol>.tmp"
// dosyasına bütünüyle yazılır, kapanınca boyu denetlenir, ancak ondan sonra eskisinin yerine geçer: kart dolarsa,
// çıkarsa ya da elektrik giderse eski kayıt ya da yenisi bütün olarak kalır. Yazım arada kesildiyse sdToparla
// sonraki açılışta düzeltir.
#include <SD.h>
#include <errno.h>
#include <sys/stat.h>
#include <vector>

static volatile bool sdSupheli = false;  // bir okuma ya da yazma olmadı: kart yerinde mi, sys/sdtak.h bakar

// Dosyanın boyu (klasörde 0). Yok ile okunamıyor ayrıdır: SD.exists kart çıkınca da "yok" der.
static const int32_t SD_YOK = -1, SD_OKUNMUYOR = -2;
static int32_t sdBoy(const String& yol) {
  struct stat st;
#ifdef HOST
  int r = fs::hostStat(yol.c_str(), &st);
#else
  int r = ::stat(("/sd" + yol).c_str(), &st);
#endif
  if (!r) return S_ISDIR(st.st_mode) ? 0 : (int32_t)st.st_size;
  return errno == ENOENT ? SD_YOK : SD_OKUNMUYOR;
}

// Asıl dosya yoksa bütün yazılmış geçici dosya onun yerine geçer (ad değiştirilirken kesilmiş)
static bool sdKurtar(const String& yol) {
  String g = yol + ".tmp";
  return sdBoy(yol) == SD_YOK && sdBoy(g) > 0 && SD.rename(g, yol);
}

struct SdYazar {
  File f;
  size_t n = 0;
  bool ok = true;
  void yaz(const void* p, size_t k) {
    if (k && ok) ok = f.write((const uint8_t*)p, k) == k;
    n += k;
  }
};
// SY_ADSIZ: yeni içerik bütün olarak geçici dosyada, adı değiştirilemedi (eskisi silinmişti)
enum SdSonuc : uint8_t { SY_OLMADI, SY_TAMAM, SY_ADSIZ };
template <class F>
static SdSonuc sdYaz(const String& yol, F icerik) {
  String g = yol + ".tmp";
  sdKurtar(yol);
  int32_t eski = sdBoy(yol);
  if (eski == SD_OKUNMUYOR || (eski == SD_YOK && sdBoy(g) > 0)) return SY_OLMADI;  // tek bütün kopya geçici dosyada: ezilmesin
  SdYazar y;
  y.f = SD.open(g, FILE_WRITE);
  if (!y.f) return SY_OLMADI;
  icerik(y);
  y.f.close();  // tampon burada boşalır: dolu kart ancak boydan anlaşılır
  if (!y.ok || sdBoy(g) != (int32_t)y.n || (eski >= 0 && !SD.remove(yol))) {
    SD.remove(g);
    return SY_OLMADI;
  }
  return SD.rename(g, yol) ? SY_TAMAM : SY_ADSIZ;
}

// Klasörde bulunan geçici dosyalar (adları): asılsızsa yerine geçer, yarımsa silinir. Geri gelen varsa true.
static bool sdToparla(const String& klasor, const std::vector<String>& adlar) {
  bool geldi = false;
  for (auto& a : adlar) {
    String g = klasor + "/" + a, yol = g.substring(0, g.length() - 4);
    int32_t b = sdBoy(yol);
    if (b == SD_YOK && sdBoy(g) > 0) geldi |= SD.rename(g, yol);
    else if (b != SD_OKUNMUYOR) SD.remove(g);
  }
  return geldi;
}
