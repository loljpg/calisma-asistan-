#pragma once
// Yazılım dosyasındaki sürüm işareti: "<baş><model>:<sürüm>;" — ör. "CSFW:cyd:87;" (Araçlar,
// sys/sdupdate.h), "DXMU:cyd_st7789:88;" (müzik oturumu, sys/session.h). Dosya parça parça okunurken
// taranır; işaret iki parçanın sınırına düşse de bulunur.
struct FwMark {
  const char* pat;  // 5 harfli baş
  int m = 0;
  bool coll = false;
  String body;
  String variant;
  int build = -1;
  explicit FwMark(const char* p) : pat(p) {}
  // Parçayı tarar; işaret bulununca true döner (variant, build dolar)
  bool feed(const uint8_t* buf, size_t n) {
    for (size_t i = 0; i < n; i++) {
      char ch = (char)buf[i];
      if (coll) {
        if (ch == ';') {
          int c = body.lastIndexOf(':');
          if (c > 0 && c < (int)body.length() - 1) {
            bool digits = true;
            for (size_t k = c + 1; k < body.length(); k++)
              if (!isdigit((unsigned char)body[k])) digits = false;
            if (digits) {
              variant = body.substring(0, c);
              build = body.substring(c + 1).toInt();
              return true;
            }
          }
          coll = false;
        } else if ((isalnum((unsigned char)ch) || ch == '_' || ch == ':') && body.length() < 40) {
          body += ch;
          continue;
        } else {
          coll = false;
        }
        m = 0;
      }
      if (ch == pat[m]) {
        if (++m == 5) {
          coll = true;
          body = "";
          m = 0;
        }
      } else {
        m = ch == pat[0] ? 1 : 0;
      }
    }
    return false;
  }
};
