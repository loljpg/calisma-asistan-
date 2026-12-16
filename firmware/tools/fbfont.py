#!/usr/bin/env python3
"""Futbol oturumunun yazı tipi: DejaVu Sans Bold'dan 2 bit (4 ton) kenar yumuşatmalı bitmap.
Çıktı: src/apps/games/futbol/fb_font.h  (python3 tools/fbfont.py)
DejaVu yazı tipleri serbest lisanslıdır (Bitstream Vera / DejaVu lisansı)."""
import sys
from PIL import Image, ImageDraw, ImageFont

TTF = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"
# ASCII, Latin-1 harfleri ve Latin Genişletilmiş-A (kadrolardaki é, č, š, ł … ve Türkçe harfler), birkaç işaret
CHARS = sorted(set([chr(c) for c in range(32, 127)] + [chr(c) for c in range(0xC0, 0x180) if c not in (0xD7, 0xF7)] +
                   list("·–'…›‹")), key=ord)
SIZES = [("FBF_S", 9), ("FBF_M", 12), ("FBF_L", 20)]

out = ["#pragma once", "// Futbol oturumu yazı tipi (tools/fbfont.py üretir; elle değiştirme). DejaVu Sans Bold, 2 bit.",
       "#include <stdint.h>", "",
       "struct FbGlyph { uint16_t cp; uint16_t off; uint8_t w, adv; };",
       "struct FbFont { const FbGlyph* g; uint16_t n; uint8_t h, base; const uint8_t* bits; };", ""]
seen = []
for cname, px in SIZES:
    f = ImageFont.truetype(TTF, px)
    asc, desc = f.getmetrics()
    h = asc + desc
    glyphs, bits = [], bytearray()
    for ch in sorted(set(CHARS), key=ord):
        adv = int(round(f.getlength(ch)))
        box = f.getbbox(ch)
        w = max(1, adv if ch == " " else max(adv, box[2]))
        img = Image.new("L", (w, h), 0)
        ImageDraw.Draw(img).text((0, 0), ch, font=f, fill=255)
        off = len(bits)
        acc, n = 0, 0
        for y in range(h):
            for x in range(w):
                v = img.getpixel((x, y)) >> 6  # 0..3
                acc |= v << (2 * n)
                n += 1
                if n == 4:
                    bits.append(acc); acc, n = 0, 0
        if n: bits.append(acc)
        glyphs.append((ord(ch), off, w, adv))
    lname = cname.lower()
    out.append(f"static const uint8_t {lname}_bits[] = {{")
    for i in range(0, len(bits), 24):
        out.append("  " + ",".join(str(b) for b in bits[i:i+24]) + ",")
    out.append("};")
    out.append(f"static const FbGlyph {lname}_g[] = {{")
    for cp, off, w, adv in glyphs:
        out.append(f"  {{{cp}, {off}, {w}, {adv}}},")
    out.append("};")
    out.append(f"static const FbFont {cname} = {{{lname}_g, {len(glyphs)}, {h}, {asc}, {lname}_bits}};")
    out.append("")
    print(cname, px, "h", h, "bytes", len(bits), file=sys.stderr)
open(sys.argv[1] if len(sys.argv) > 1 else "src/apps/games/futbol/fb_font.h", "w").write("\n".join(out) + "\n")
