#!/usr/bin/env python3
"""Telefondan müzik oturumunun (src/akis) yazı tipleri ve küçük logosu, yazılımın içine gömülü.
O oturumda SD kart hiç açılmaz (sürücüsü ve FAT ~25 KB bellek ister), harf görüntüleri doğrudan flaştan okunur.
Biçim varlık paketiyle aynıdır (tools/make_assets.py), yalnızca gereken öğelerle.

  python3 tools/make_akis_fonts.py           src/akis/fontpack.h'yi yaz
  python3 tools/make_akis_fonts.py --check   kaynaklarla aynı mı (CI)
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_assets as A

OUT = os.path.join(A.ROOT, "src", "akis", "fontpack.h")
KEEP = ("f/xs", "f/sm", "f/md", "f/lg", "f/xl", "logo/s")


def text():
    every = A.entries
    A.entries = lambda: [x for x in every() if x[0] in KEEP]
    pack, _, ents = A.build()
    pack += b"\0" * (-len(pack) % 4)
    w = struct.unpack("<%dI" % (len(pack) // 4), pack)
    o = ["// Bu dosya tools/make_akis_fonts.py ile üretildi, elle değiştirme.",
         "// " + ", ".join("%s %d B" % (n, len(b)) for n, b in ents), "#pragma once", "#include <stdint.h>",
         "static const uint32_t AK_PACK[%d] = {" % len(w)]
    for i in range(0, len(w), 12):
        o.append(",".join("0x%x" % v for v in w[i:i + 12]) + ",")
    o.append("};")
    return "\n".join(o) + "\n"


if __name__ == "__main__":
    t = text()
    if "--check" in sys.argv:
        if open(OUT, encoding="utf-8").read() != t:
            sys.exit("src/akis/fontpack.h eski: python3 tools/make_akis_fonts.py çalıştır")
        print("src/akis/fontpack.h güncel")
    else:
        open(OUT, "w", encoding="utf-8").write(t)
        print("yazıldı:", OUT, len(t), "bayt metin")
