#!/usr/bin/env python3
"""Gölge Kılıcı piksel sanatı, ikinci bölüm (4. tur): okçu, kalkanlı muhafız ve kalkanı, ok; bütün düşman
görsellerinin göz konumları (menzile girince gözler kızıl yanar).
Hepsi kodla çizilir (dış görsel yok). Gözler: kl_art.h çözülerek bulunur (gulyabani karelerinde kafanın tepesi,
ötekilerde göz renkleri), yeni görsellerde çizerken bilinir.
Çıktı: src/apps/games/kilic/kl_art2.h. Görseller KL_SPR2'de, numaraları KS_N'den başlar (klSp() ikisini birleştirir).
   python3 tools/kilic_art2.py                 # başlığı yazar
   python3 tools/kilic_art2.py --png out.png   # gözle bakmak için (4×)
"""
import argparse
import os
import re
import sys

from PIL import Image

from kilic_art import OUTLINE, Spr, pack, rgb565

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "src", "apps", "games", "kilic", "kl_art2.h")
ART1 = os.path.join(HERE, "..", "src", "apps", "games", "kilic", "kl_art.h")


# ----------------------------------------------------------------------------
# Okçu (40×64): kukuletalı iskelet, yay; 0-1 yürüme, 2 nişan (yay önde, ok bize bakar)
# ----------------------------------------------------------------------------
def archer(pose):
    pal = [OUTLINE, (40, 52, 36), (64, 82, 52), (96, 118, 74), (150, 140, 118), (212, 204, 180), (255, 70, 40),
           (82, 54, 32), (128, 88, 52), (176, 130, 80), (30, 24, 22), (196, 200, 210)]
    O, CD, CM, CL, BD, BL, EYE, WD, WM, WL, DARK, STEEL = range(1, 13)
    cloak, bone, wood = (CD, CM, CL), (BD, BD, BL), (WD, WM, WL)
    s = Spr("arch%d" % pose, 40, 64, pal)
    lg = (2 if pose == 1 else -2) if pose < 2 else 0
    # bacaklar (kemik) ve pelerin eteği
    s.line(17, 44, 15 + lg, 61, BL, 3, bone)
    s.line(23, 44, 25 - lg, 61, BL, 3, bone)
    s.rect(12 + lg, 61, 17 + lg, 62, DARK)
    s.rect(23 - lg, 61, 28 - lg, 62, DARK)
    s.poly([(11, 22), (29, 22), (32, 50), (8, 50)], CM, cloak)
    s.poly([(13, 46), (27, 46), (25, 52), (15, 52)], CD)
    # sadak (sırtta, sağ omuzdan görünen oklar)
    s.rect(28, 14, 31, 30, WM, wood)
    for x in (28, 30, 32):
        s.line(x, 14, x + 1, 8, BL, 1)
        s.put(x + 1, 7, (CL))
    if pose < 2:  # yürürken yay sol elde, aşağıda
        s.line(10, 24, 7, 36, BL, 2.5, bone)
        s.line(4, 22, 4, 52, WM, 2, wood)
        s.line(4, 22, 7, 26, WM, 2, wood)
        s.line(4, 52, 7, 48, WM, 2, wood)
        s.line(7, 26, 7, 48, BL, 1)  # kiriş
        s.line(30, 24, 31, 38, BL, 2.5, bone)
    else:  # nişan: yay önde dik, kollar öne, ok ucu bize
        s.line(11, 24, 14, 30, BL, 2.5, bone)
        s.line(29, 24, 25, 31, BL, 2.5, bone)
        s.line(13, 16, 11, 26, WM, 2, wood)
        s.line(11, 26, 11, 36, WM, 2, wood)
        s.line(11, 36, 13, 46, WM, 2, wood)
        s.line(13, 16, 24, 31, BL, 1)
        s.line(13, 46, 24, 31, BL, 1)
        s.ellipse(19, 31, 2, 2, STEEL)
        s.put(19, 31, BL)
    # kafa: kukuleta ve kafatası
    s.ellipse(19.5, 12, 8.5, 9, CM, cloak)
    s.ellipse(19.5, 13, 5.5, 6, BL, bone)
    s.shade()
    s.ellipse(17, 12, 1.6, 1.8, DARK)
    s.ellipse(22, 12, 1.6, 1.8, DARK)
    s.put(17, 12, EYE)
    s.put(22, 12, EYE)
    s.rect(18, 15, 21, 15, DARK)
    s.rect(17, 17, 22, 17, DARK)
    s.outline(O)
    s.eyes = (17, 12, 22, 12)
    return s


# ----------------------------------------------------------------------------
# Kalkanlı muhafız (44×66): zırhlı asker, miğfer yarığında göz; kule kalkanı ayrı (34×48)
# ----------------------------------------------------------------------------
def guard(step):
    pal = [OUTLINE, (46, 50, 62), (84, 90, 108), (136, 144, 162), (196, 202, 214), (255, 90, 40), (96, 32, 30),
           (150, 52, 44), (64, 44, 30), (110, 78, 50), (24, 22, 26), (200, 160, 70)]
    O, MD, MM, ML, MH, EYE, RD, RM, LD, LM, DARK, GOLD = range(1, 13)
    metal, cloth, leather = (MD, MM, ML), (RD, RM, RM), (LD, LM, LM)
    s = Spr("guard%d" % step, 44, 66, pal)
    lg = 2 if step else -2
    s.rect(15 + lg, 44, 20 + lg, 62, MM, metal)
    s.rect(24 - lg, 44, 29 - lg, 62, MM, metal)
    s.rect(13 + lg, 62, 21 + lg, 64, DARK)
    s.rect(23 - lg, 62, 31 - lg, 64, DARK)
    s.poly([(12, 20), (32, 20), (33, 46), (11, 46)], MM, metal)  # zırh
    s.poly([(14, 36), (30, 36), (32, 50), (12, 50)], RM, cloth)  # etek
    s.rect(12, 34, 32, 36, LM, leather)
    s.rect(20, 34, 23, 36, GOLD)
    s.line(11, 21, 6, 38, MM, 5, metal)  # kol (kalkanın arkasında)
    s.line(33, 21, 38, 36, MM, 5, metal)
    s.line(39, 38, 40, 6, ML, 2, metal)  # mızrak
    s.poly([(38, 6), (40, 0), (42, 6), (40, 10)], MH)
    # miğfer
    s.ellipse(22, 11, 8, 9, MM, metal)
    s.rect(14, 11, 30, 19, MM, metal)
    s.shade()
    s.rect(16, 10, 28, 12, DARK)  # yarık
    s.put(18, 11, EYE)
    s.put(19, 11, EYE)
    s.put(25, 11, EYE)
    s.put(26, 11, EYE)
    s.rect(21, 2, 23, 6, RM)  # sorguç
    s.outline(O)
    s.eyes = (18.5, 11, 25.5, 11)
    return s


def tower_shield():
    pal = [OUTLINE, (60, 64, 76), (110, 116, 132), (170, 176, 190), (96, 30, 30), (150, 48, 42), (196, 70, 56),
           (200, 160, 70), (240, 210, 120)]
    O, MD, MM, ML, RD, RM, RL, GD, GL = range(1, 10)
    s = Spr("towershield", 34, 48, pal)
    s.poly([(1, 2), (32, 2), (32, 36), (16.5, 47), (1, 36)], MM, (MD, MM, ML))
    s.poly([(4, 5), (29, 5), (29, 34), (16.5, 43), (4, 34)], RM, (RD, RM, RL))
    s.shade()
    s.rect(15, 7, 18, 40, GD)  # haç arma
    s.rect(7, 16, 26, 19, GD)
    s.rect(15, 7, 15, 40, GL)
    s.rect(7, 16, 26, 16, GL)
    for x, y in ((5, 6), (28, 6), (5, 33), (28, 33), (16, 42)):
        s.put(x, y, ML)
    s.outline(O)
    return s


# ----------------------------------------------------------------------------
# Ok (16×16): bize doğru uçar: çelik uç ortada, sap halkası, dört kızıl tüy
# ----------------------------------------------------------------------------
def bolt():
    pal = [OUTLINE, (120, 30, 30), (200, 60, 50), (250, 120, 90), (110, 112, 122), (200, 204, 214), (255, 255, 255),
           (100, 70, 40)]
    O, FD, FM, FL, SD, SL, HI, WOOD = range(1, 9)
    s = Spr("bolt", 16, 16, pal)
    for dx, dy in ((-1, -1), (1, -1), (-1, 1), (1, 1)):
        s.poly([(7.5 + dx * 1.5, 7.5 + dy * 1.5), (7.5 + dx * 7, 7.5 + dy * 4.5), (7.5 + dx * 5, 7.5 + dy * 6.5)], FM,
               (FD, FM, FL))
    s.shade()
    s.ellipse(7.5, 7.5, 3, 3, WOOD)
    s.poly([(7.5, 4), (11, 7.5), (7.5, 11), (4, 7.5)], SL, (SD, SL, HI))
    s.shade()
    s.put(7, 6, HI)
    s.outline(O)
    return s


NEW = [archer(0), archer(1), archer(2), guard(0), guard(1), tower_shield(), bolt()]


# ----------------------------------------------------------------------------
# kl_art.h'deki görsellerin gözleri
# ----------------------------------------------------------------------------
def art1():
    src = open(ART1).read()
    ids = re.search(r"enum KlSprId : uint8_t \{\s*([^}]*)\}", src).group(1).replace("\n", "").split(",")
    ids = [i.strip()[3:] for i in ids if i.strip() and i.strip() != "KS_N"]
    out = []
    for name in ids:
        m = re.search(r"\{(\d+), (\d+), KLP_%s, KLX_%s\}" % (name, name), src)
        w, h = int(m.group(1)), int(m.group(2))

        def arr(kind):
            a = re.search(r"static const uint\d+_t KL%s_%s\[\d+\] = \{([^}]*)\}" % (kind, name), src)
            return [int(x, 16) for x in re.findall(r"0x[0-9a-f]+", a.group(1))]

        pal, px = arr("P"), arr("X")
        st = (w + 1) // 2
        idx = [[(px[y * st + x // 2] >> 4) if x % 2 == 0 else (px[y * st + x // 2] & 15) for x in range(w)] for y in range(h)]
        out.append((name, w, h, pal, idx))
    return out


def eyes_by_color(idx, w, h, pal, pred, ymax):
    pts = [(x, y) for y in range(min(h, ymax)) for x in range(w) if idx[y][x] and pred(pal[idx[y][x]])]
    if not pts:
        return None
    left = [p for p in pts if p[0] < w / 2]
    right = [p for p in pts if p[0] >= w / 2]
    if not left or not right:
        return None
    avg = lambda ps: (sum(p[0] for p in ps) / len(ps), sum(p[1] for p in ps) / len(ps))
    (x1, y1), (x2, y2) = avg(left), avg(right)
    return (x1, y1, x2, y2)


def red(c):
    r, g, b = (c >> 11) & 31, (c >> 5) & 63, c & 31
    return r >= 24 and g <= 20 and b <= 10


def yellow(c):
    r, g, b = (c >> 11) & 31, (c >> 5) & 63, c & 31
    return r >= 28 and g >= 48 and b <= 10


def orange(c):
    r, g, b = (c >> 11) & 31, (c >> 5) & 63, c & 31
    return r >= 28 and 24 <= g <= 50 and b <= 10


def ghoul_eyes(idx, w, h):
    # kafa: gövde ortasındaki sütunlarda (27-37) ilk dolu satır; gözler iki satır aşağıda, ortadan ±1,3
    for y in range(h):
        xs = [x for x in range(28, 37) if idx[y][x]]
        if len(xs) >= 3:
            cx = (xs[0] + xs[-1]) / 2
            return (cx - 1.3, y + 2.2, cx + 1.3, y + 2.2)
    return None


def eye_table():
    rows = []
    for name, w, h, pal, idx in art1():
        e = None
        if name.startswith("GH") and not name.startswith("GHD") and name != "GHP":
            e = ghoul_eyes(idx, w, h)
        elif name.startswith("GOB"):
            e = eyes_by_color(idx, w, h, pal, yellow, h // 2)
        elif name.startswith("ORC") and name != "ORCSHIELD":
            e = eyes_by_color(idx, w, h, pal, red, h // 2)
        elif name.startswith("BAT"):
            e = eyes_by_color(idx, w, h, pal, red, h)
        elif name.startswith("KNIGHT"):
            e = eyes_by_color(idx, w, h, pal, orange, 50)
        rows.append((name, e))
    for s in NEW:
        rows.append((s.name.upper(), getattr(s, "eyes", None)))
    return rows


def header():
    lines = ["#pragma once",
             "// Gölge Kılıcı piksel sanatı, ikinci bölüm (üreten: tools/kilic_art2.py; elle düzenleme)",
             "// Okçu, kalkanlı muhafız, kule kalkanı, ok (kodla çizildi); bütün görsellerin göz konumları.",
             '#include "kl_art.h"']
    total = 0
    for s in NEW:
        pal = [rgb565(c) for c in s.pal] + [0] * (16 - len(s.pal))
        data = pack(s)
        total += len(data) + 32
        lines.append("static const uint16_t KLP_%s[16] = {%s};" % (s.name.upper(), ", ".join("0x%04x" % v for v in pal)))
        lines.append("static const uint8_t KLX_%s[%d] = {" % (s.name.upper(), len(data)))
        for i in range(0, len(data), 24):
            lines.append("    " + ", ".join("0x%02x" % v for v in data[i:i + 24]) + ",")
        lines.append("};")
    lines.append("enum KlSprId2 : uint8_t {")
    lines.append("  " + ", ".join("KS_%s%s" % (s.name.upper(), " = KS_N" if i == 0 else "") for i, s in enumerate(NEW)) +
                 ", KS_N2")
    lines.append("};")
    lines.append("static const KlSprite KL_SPR2[KS_N2 - KS_N] = {")
    for s in NEW:
        lines.append("    {%d, %d, KLP_%s, KLX_%s}," % (s.w, s.h, s.name.upper(), s.name.upper()))
    lines.append("};")
    lines.append("static inline const KlSprite& klSp(uint8_t id) { return id < KS_N ? KL_SPR[id] : KL_SPR2[id - KS_N]; }")
    lines.append("// Gözler (görsel pikseli ×2: sol x, y, sağ x, y; 255 yok). Menzildeki düşmanın gözleri kızıl yanar.")
    lines.append("static const uint8_t KL_EYES[KS_N2][4] = {")
    for name, e in eye_table():
        if e:
            v = [int(round(c * 2)) for c in e]
            lines.append("    {%d, %d, %d, %d},  // %s" % (v[0], v[1], v[2], v[3], name))
        else:
            lines.append("    {255, 255, 255, 255},  // %s" % name)
    lines.append("};")
    lines.append("// toplam %d bayt (+ göz tablosu)" % total)
    return "\n".join(lines) + "\n", total


def sheet(path, scale=4):
    pad = 4
    W = sum(s.w + pad for s in NEW) + pad
    H = max(s.h for s in NEW) + 2 * pad
    img = Image.new("RGB", (W, H), (36, 30, 40))
    x = pad
    for s in NEW:
        for yy in range(s.h):
            for xx in range(s.w):
                c = s.px[yy][xx]
                if c:
                    img.putpixel((x + xx, pad + yy), s.pal[c])
        x += s.w + pad
    img.resize((W * scale, H * scale), Image.NEAREST).save(path)


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--png")
    ap.add_argument("--out", default=OUT)
    a = ap.parse_args()
    if a.png:
        sheet(a.png)
    else:
        txt, total = header()
        with open(a.out, "w") as f:
            f.write(txt)
        print("kl_art2.h: %d görsel, %d bayt" % (len(NEW), total), file=sys.stderr)
