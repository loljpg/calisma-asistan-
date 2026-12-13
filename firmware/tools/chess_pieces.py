#!/usr/bin/env python3
"""Satranç taşları: Chessnut takımının SVG'lerinden yumuşak kenarlı küçük resimler üretir.

Kaynak: https://github.com/LexLuengas/chessnut-pieces (Alexis Luengas, Apache 2.0).
Her taş SQ×SQ piksel; piksel başına bir bayt: üst 4 bit renk (taşa özel 16 renklik palet),
alt 4 bit örtücülük (0 saydam, 15 tam). Kullanım:
  python3 tools/chess_pieces.py <chessnut-pieces klasörü> > src/apps/games/chess_pieces.h
"""
import io, os, subprocess, sys
from PIL import Image

SQ = 29
src = sys.argv[1]
order = ["wP", "wN", "wB", "wR", "wQ", "wK", "bP", "bN", "bB", "bR", "bQ", "bK"]


def rgb565(r, g, b):
    return ((r * 31 + 127) // 255) << 11 | ((g * 63 + 127) // 255) << 5 | ((b * 31 + 127) // 255)


print("#pragma once")
print("// Satranç taşları (tools/chess_pieces.py üretir, elle düzenlemeyin).")
print("// Çizim: Chessnut, Alexis Luengas, Apache License 2.0 (https://github.com/LexLuengas/chessnut-pieces).")
print("// Değişiklik: %d px'e küçültüldü, 16 renge indirildi, 4 bit örtücülükle saklanır." % SQ)
print("// Taş resimleri SD kartta, varlık paketinde (\"satranc/tas\", assets/chess/pieces.bin): taş başına 16 renklik")
print("// palet (u16) + 29×29 bayt; bayt: üst 4 bit palet sırası, alt 4 bit örtücülük. Sıra: beyaz P A F K V Ş, siyah P A F K V Ş.")
print("// Burada yalnızca kenar koordinatlarının küçük rakam ve harfleri kalır.")
print("static const int CHP_SQ = %d;" % SQ)
pals, datas = [], []
for name in order:
    png = subprocess.run(["rsvg-convert", "-w", str(SQ), "-h", str(SQ), os.path.join(src, name + ".svg")],
                         capture_output=True, check=True).stdout
    im = Image.open(io.BytesIO(png)).convert("RGBA")
    rgb = Image.new("RGB", im.size, (0, 0, 0))
    rgb.paste(im, mask=im.split()[3])  # renk, örtücülükten bağımsız: kenarda koyulaşmasın
    px = im.load()
    # Yalnızca görünür piksellerin renkleriyle palet (en çok 16)
    opaque = Image.new("RGB", (SQ * SQ, 1))
    pts = [(x, y) for y in range(SQ) for x in range(SQ) if px[x, y][3] > 8]
    for i, (x, y) in enumerate(pts):
        r, g, b, a = px[x, y]
        opaque.putpixel((i, 0), (r, g, b))
    q = opaque.crop((0, 0, max(1, len(pts)), 1)).quantize(colors=16, method=Image.Quantize.MEDIANCUT)
    pal = q.getpalette()[:48]
    pal += [0] * (48 - len(pal))
    qi = q.load()
    data = [0] * (SQ * SQ)
    for i, (x, y) in enumerate(pts):
        a = px[x, y][3]
        data[y * SQ + x] = (qi[i, 0] << 4) | min(15, (a * 15 + 127) // 255)
    pals.append([rgb565(pal[i * 3], pal[i * 3 + 1], pal[i * 3 + 2]) for i in range(16)])
    datas.append(data)
# Taş resimleri SD paketine (tools/make_assets.py "satranc/tas"): küçük uçlu
blob = bytearray()
for p, d in zip(pals, datas):
    blob += struct.pack("<16H", *p) + bytes(d)
open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "assets", "chess", "pieces.bin"), "wb").write(blob)

# Kare köşesindeki koordinat harfleri (a-h, 1-8): Inter SemiBold, ara belleğe çizilir ki taşın altında kalsın
from PIL import ImageDraw, ImageFont
FONT = "/usr/share/fonts/opentype/inter/Inter-SemiBold.otf"
if len(sys.argv) > 2:
    FONT = sys.argv[2]
GH = 10
font = ImageFont.truetype(FONT, 11)
chars = "abcdefgh12345678"
masks, widths = [], []
for ch in chars:
    im = Image.new("L", (16, 16), 0)
    d = ImageDraw.Draw(im)
    d.text((2, -2), ch, font=font, fill=255)
    bb = im.getbbox()
    x0, x1 = bb[0], bb[2]
    crop = im.crop((x0, 0, x1, GH + 0))
    widths.append(x1 - x0)
    masks.append([min(15, (v * 15 + 127) // 255) for v in crop.getdata()])
GW = max(widths)
print("// Koordinat harfleri: Inter SemiBold (SIL OFL 1.1); 4 bit örtücülük, %d px yükseklik" % GH)
print("static const int CHP_GH = %d, CHP_GWMAX = %d;" % (GH, GW))
print("static const uint8_t CHP_GW[16] = {" + ", ".join(str(w) for w in widths) + "};  // %s" % chars)
print("static const uint8_t CHP_GLYPH[16][%d] = {" % (GW * GH))
for m, w in zip(masks, widths):
    rows = []
    for y in range(GH):
        row = m[y * w:(y + 1) * w] + [0] * (GW - w)
        rows.extend(row)
    print("  {" + ",".join(str(v) for v in rows) + "},")
print("};")
