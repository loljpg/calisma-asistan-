#!/usr/bin/env python3
"""Gölge Kılıcı piksel sanatı: düşmanlar, şövalye, meşale, ok, kalp; kol parçaları (kodla çizilir).
Dış görseller (lisanslı; kaynakları depoda değil, tools/kilic_assets/ altında ve .gitignore'da):
  ghoul.png        Retro FPS Enemy Kit (Free Sample) · enemy_ghoul.png: 64×64 kareler, 8 sütun × 17 satır
                   (satır 0: yüzü bize dönük; sütun 0-3 yürüme, 4 hamle, 5-6 pençe, 7 acı; satır 16 ölüm 0-4)
  longsword_00N.png BigWander Weapons Rack (NightBound) · Longsword_002/003/005: 16×48
Paketlerin lisansı oyunda kullanmaya izin verir, paketi ya da parçalarını ayrıca paylaşmaya izin vermez:
depoya yalnız oyunun dönüştürülmüş verisi (kl_art.h) girer. Yeniden üretmek için paketleri buraya koy.

Her görsel 4 bitlik dizinli (16 renk, 0 saydam), satır başına bayt hizalı, iki piksel bir bayt
(sol piksel üst dört bit). Çıktı: src/apps/games/kilic/kl_art.h (flaşta; RAM harcamaz).
   python3 tools/kilic_art.py                 # başlığı yazar
   python3 tools/kilic_art.py --png out.png   # gözle bakmak için hepsi bir sayfada (4×)
"""
import argparse
import math
import os
import sys

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "src", "apps", "games", "kilic", "kl_art.h")
ASSETS = os.path.join(HERE, "kilic_assets")


def rgb565(c):  # yuvarlayarak (ui/theme.h rgbn ile aynı)
    r, g, b = c
    return (((r * 31 + 127) // 255) << 11) | (((g * 63 + 127) // 255) << 5) | ((b * 31 + 127) // 255)


class Spr:
    """Dizinli tuval. Malzemeler üç tonlu (koyu, orta, açık); çizim orta tonla, sonra ışık/gölge."""

    def __init__(self, name, w, h, palette):
        self.name, self.w, self.h = name, w, h
        self.pal = [(0, 0, 0)] + palette  # 0 saydam
        self.px = [[0] * w for _ in range(h)]
        self.mat = [[None] * w for _ in range(h)]  # (koyu, orta, açık) dizinleri ya da None (düz renk)

    def put(self, x, y, c, mat=None):
        x, y = int(round(x)), int(round(y))
        if 0 <= x < self.w and 0 <= y < self.h:
            self.px[y][x] = c
            self.mat[y][x] = mat

    def rect(self, x0, y0, x1, y1, c, mat=None):
        for y in range(int(y0), int(y1) + 1):
            for x in range(int(x0), int(x1) + 1):
                self.put(x, y, c, mat)

    def ellipse(self, cx, cy, rx, ry, c, mat=None):
        for y in range(int(cy - ry - 1), int(cy + ry + 2)):
            for x in range(int(cx - rx - 1), int(cx + rx + 2)):
                if ((x - cx) / max(rx, .01)) ** 2 + ((y - cy) / max(ry, .01)) ** 2 <= 1.0:
                    self.put(x, y, c, mat)

    def poly(self, pts, c, mat=None):
        ys = [p[1] for p in pts]
        for y in range(int(min(ys)), int(max(ys)) + 1):
            yc = y + 0.5
            xs = []
            n = len(pts)
            for i in range(n):
                (x0, y0), (x1, y1) = pts[i], pts[(i + 1) % n]
                if (y0 <= yc < y1) or (y1 <= yc < y0):
                    xs.append(x0 + (yc - y0) * (x1 - x0) / (y1 - y0))
            xs.sort()
            for i in range(0, len(xs) - 1, 2):
                for x in range(int(math.ceil(xs[i] - 0.5)), int(math.floor(xs[i + 1] - 0.5)) + 1):
                    self.put(x, y, c, mat)

    def line(self, x0, y0, x1, y1, c, w=1, mat=None):
        n = int(max(abs(x1 - x0), abs(y1 - y0)) * 2) + 1
        for i in range(n + 1):
            t = i / n
            x, y = x0 + (x1 - x0) * t, y0 + (y1 - y0) * t
            if w <= 1:
                self.put(x, y, c, mat)
            else:
                self.ellipse(x, y, w / 2, w / 2, c, mat)

    def shade(self):
        """Işık sol üstten: üstü/solu boş olan orta ton açılır, altı/sağı boş olan koyulaşır."""
        new = [row[:] for row in self.px]
        for y in range(self.h):
            for x in range(self.w):
                m = self.mat[y][x]
                if not m:
                    continue
                dark, mid, light = m

                def solid(xx, yy):
                    return 0 <= xx < self.w and 0 <= yy < self.h and self.mat[yy][xx] == m

                if not solid(x, y - 1) or not solid(x - 1, y):
                    new[y][x] = light
                elif not solid(x, y + 1) or not solid(x + 1, y) or not solid(x + 1, y + 1):
                    new[y][x] = dark
                else:
                    new[y][x] = mid
        self.px = new

    def outline(self, c=1):
        new = [row[:] for row in self.px]
        for y in range(self.h):
            for x in range(self.w):
                if self.px[y][x]:
                    continue
                for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    xx, yy = x + dx, y + dy
                    if 0 <= xx < self.w and 0 <= yy < self.h and self.px[yy][xx] and self.px[yy][xx] != c:
                        new[y][x] = c
                        break
        self.px = new

    def mirror(self, name):
        s = Spr(name, self.w, self.h, self.pal[1:])
        s.px = [row[::-1] for row in self.px]
        return s


OUTLINE = (14, 12, 16)


class Shift:
    """Çizim komutlarını kaydırarak bir tuvale ileten sarmalayıcı (koordinatlar aynı kalır)."""

    def __init__(self, spr, dx, dy):
        self.s, self.dx, self.dy = spr, dx, dy

    def __getattr__(self, n):
        return getattr(self.s, n)

    def put(self, x, y, c, mat=None):
        self.s.put(x + self.dx, y + self.dy, c, mat)

    def rect(self, x0, y0, x1, y1, c, mat=None):
        self.s.rect(x0 + self.dx, y0 + self.dy, x1 + self.dx, y1 + self.dy, c, mat)

    def ellipse(self, cx, cy, rx, ry, c, mat=None):
        self.s.ellipse(cx + self.dx, cy + self.dy, rx, ry, c, mat)

    def poly(self, pts, c, mat=None):
        self.s.poly([(x + self.dx, y + self.dy) for x, y in pts], c, mat)

    def line(self, x0, y0, x1, y1, c, w=1, mat=None):
        self.s.line(x0 + self.dx, y0 + self.dy, x1 + self.dx, y1 + self.dy, c, w, mat)


# ----------------------------------------------------------------------------
# İskelet (40×64): kemik, göz çukurunda kızıl ışık, paslı kılıç
# ----------------------------------------------------------------------------
def skeleton(step):
    pal = [OUTLINE, (92, 84, 70), (170, 160, 136), (228, 220, 196), (40, 30, 26), (255, 70, 40),
           (70, 74, 82), (128, 134, 142), (190, 196, 204), (110, 64, 38)]
    O, BD, BM, BL, CAV, EYE, SD, SM, SL, RUST = range(1, 11)
    bone = (BD, BM, BL)
    steel = (SD, SM, SL)
    s = Spr("skel%d" % step, 40, 64, pal)
    lg = 2 if step else -2  # adım: bacaklar
    # bacaklar
    s.line(17, 40, 15 + lg, 52, BM, 3, bone)
    s.line(15 + lg, 52, 14 + lg, 61, BM, 3, bone)
    s.line(23, 40, 25 - lg, 52, BM, 3, bone)
    s.line(25 - lg, 52, 26 - lg, 61, BM, 3, bone)
    s.rect(12 + lg, 61, 16 + lg, 62, BM, bone)
    s.rect(24 - lg, 61, 28 - lg, 62, BM, bone)
    # leğen
    s.poly([(14, 36), (26, 36), (24, 42), (16, 42)], BM, bone)
    s.rect(18, 38, 21, 40, CAV)
    # omurga ve kaburga
    s.rect(19, 20, 20, 36, BM, bone)
    for i, yy in enumerate((21, 25, 29)):
        wv = 8 - i
        s.ellipse(19.5, yy + 1, wv, 1.6, BM, bone)
        s.rect(19, yy, 20, yy + 2, BM, bone)
    s.ellipse(19.5, 33, 4, 1.2, BM, bone)
    # kollar: sol yanda, sağ kılıçlı
    s.line(11, 21, 8, 30, BM, 2.5, bone)
    s.line(8, 30, 10 + (1 if step else 0), 38, BM, 2.5, bone)
    s.line(28, 21, 31, 29, BM, 2.5, bone)
    s.line(31, 29, 33, 35, BM, 2.5, bone)
    s.ellipse(19.5, 20, 9, 2, BM, bone)  # omuz
    # kılıç: el 33,35'te, yukarı çapraz
    s.line(34, 34, 38, 8, SM, 2.5, steel)
    s.rect(31, 33, 37, 34, RUST)
    s.rect(33, 35, 34, 38, RUST)
    # kafatası
    s.ellipse(19.5, 9, 7.5, 7.5, BM, bone)
    s.rect(15, 14, 24, 17, BM, bone)  # çene
    s.shade()
    s.ellipse(16.5, 9, 2, 2.2, CAV)
    s.ellipse(22.5, 9, 2, 2.2, CAV)
    s.put(16, 9, EYE)
    s.put(22, 9, EYE)
    s.put(17, 9, EYE)
    s.put(23, 9, EYE)
    s.rect(19, 12, 20, 13, CAV)
    for x in range(16, 24, 2):
        s.put(x, 15, CAV)
    s.outline(O)
    return s


# ----------------------------------------------------------------------------
# Goblin (40×56): yeşil, sivri kulak, sarı göz, paçavra, hançer
# ----------------------------------------------------------------------------
def goblin(step):
    pal = [OUTLINE, (40, 82, 34), (78, 136, 56), (130, 186, 84), (255, 214, 60), (66, 44, 30),
           (108, 74, 46), (150, 110, 70), (90, 96, 104), (170, 176, 186), (30, 22, 18), (200, 60, 50)]
    O, GD, GM, GL, EYE, CD, CM, CL, KD, KL, MOUTH, TONGUE = range(1, 13)
    skin = (GD, GM, GL)
    cloth = (CD, CM, CL)
    s = Spr("gob%d" % step, 40, 56, pal)
    lg = 3 if step else -3
    # bacaklar (çömelmiş)
    s.line(16, 38, 12 + lg, 46, GM, 3, skin)
    s.line(12 + lg, 46, 14 + lg, 54, GM, 3, skin)
    s.line(24, 38, 28 - lg, 46, GM, 3, skin)
    s.line(28 - lg, 46, 26 - lg, 54, GM, 3, skin)
    s.rect(11 + lg, 53, 16 + lg, 54, GM, skin)
    s.rect(24 - lg, 53, 29 - lg, 54, GM, skin)
    # gövde: paçavra tunik
    s.poly([(13, 22), (27, 22), (30, 40), (25, 42), (20, 39), (15, 42), (10, 40)], CM, cloth)
    # kollar
    s.line(12, 24, 6, 32, GM, 3, skin)
    s.line(6, 32, 8, 38, GM, 3, skin)
    s.line(28, 24, 33, 30, GM, 3, skin)
    s.line(33, 30, 35, 34, GM, 3, skin)
    # hançer
    s.poly([(34, 34), (36, 33), (39, 22), (38, 21)], KL, (KD, KL, KL))
    s.rect(33, 33, 37, 35, CD)
    # kafa: geniş, kulaklar
    s.ellipse(20, 13, 9, 8, GM, skin)
    s.poly([(11, 11), (1, 5), (4, 9), (12, 16)], GM, skin)
    s.poly([(29, 11), (39, 5), (36, 9), (28, 16)], GM, skin)
    s.shade()
    s.ellipse(16, 12, 2.2, 1.6, EYE)
    s.ellipse(24, 12, 2.2, 1.6, EYE)
    s.put(16, 12, MOUTH)
    s.put(24, 12, MOUTH)
    s.rect(15, 17, 25, 18, MOUTH)
    s.put(16, 17, KL)
    s.put(24, 17, KL)
    s.rect(19, 18, 21, 18, TONGUE)
    s.outline(O)
    return s


# ----------------------------------------------------------------------------
# Ork (52×68) ve kalkanı (30×40)
# ----------------------------------------------------------------------------
def orc(step):
    pal = [OUTLINE, (54, 70, 50), (88, 110, 74), (128, 152, 104), (220, 40, 30), (232, 226, 200),
           (64, 40, 28), (104, 70, 44), (146, 104, 66), (80, 84, 92), (150, 156, 166), (30, 22, 18)]
    O, SD, SM, SL, EYE, TUSK, LD, LM, LL, MD, ML, DARK = range(1, 13)
    skin = (SD, SM, SL)
    leather = (LD, LM, LL)
    metal = (MD, ML, ML)
    s = Spr("orc%d" % step, 52, 68, pal)
    lg = 2 if step else -2
    # bacaklar
    s.rect(17 + lg, 46, 23 + lg, 64, LM, leather)
    s.rect(29 - lg, 46, 35 - lg, 64, LM, leather)
    s.rect(15 + lg, 63, 24 + lg, 66, DARK)
    s.rect(28 - lg, 63, 37 - lg, 66, DARK)
    # gövde: iri, deri zırh
    s.poly([(12, 22), (40, 22), (42, 46), (10, 46)], SM, skin)
    s.poly([(15, 26), (37, 26), (38, 47), (14, 47)], LM, leather)
    s.rect(14, 40, 38, 43, LD)
    s.rect(24, 40, 27, 43, ML)
    # kollar
    s.line(11, 24, 6, 40, SM, 6, skin)
    s.line(41, 24, 46, 38, SM, 6, skin)
    # balta (sağ elde)
    s.line(47, 40, 49, 8, LM, 2.5, leather)
    s.poly([(44, 8), (51, 4), (51, 18), (44, 14)], ML, metal)
    # kafa: geniş çene, dişler
    s.ellipse(26, 13, 10, 10, SM, skin)
    s.rect(17, 14, 35, 22, SM, skin)
    s.shade()
    s.rect(18, 9, 34, 10, DARK)  # kaş
    s.rect(20, 11, 22, 12, EYE)
    s.rect(30, 11, 32, 12, EYE)
    s.rect(21, 18, 31, 19, DARK)
    s.rect(20, 15, 21, 18, TUSK)
    s.rect(31, 15, 32, 18, TUSK)
    s.outline(O)
    return s


def orc_shield():
    pal = [OUTLINE, (70, 44, 26), (112, 74, 44), (156, 108, 66), (80, 84, 92), (150, 156, 166),
           (200, 206, 214), (120, 30, 26)]
    O, WD, WM, WL, MD, MM, ML, RED = range(1, 9)
    s = Spr("orcshield", 30, 40, pal)
    s.ellipse(14.5, 20, 14, 19, MM, (MD, MM, ML))
    s.ellipse(14.5, 20, 11.5, 16.5, WM, (WD, WM, WL))
    s.shade()
    for x in (9, 14, 20):  # tahtalar
        s.rect(x, 5, x, 35, WD)
    s.ellipse(14.5, 20, 4, 4, MM, (MD, MM, ML))
    s.shade()
    s.line(7, 12, 22, 28, RED, 2)  # kan kırmızısı çizik işaret
    s.line(22, 12, 7, 28, RED, 2)
    s.ellipse(14.5, 20, 3, 3, MM)
    s.put(13, 19, ML)
    s.outline(O)
    return s


# ----------------------------------------------------------------------------
# Yarasa (28×18), iki kanat konumu
# ----------------------------------------------------------------------------
def bat(step):
    pal = [OUTLINE, (40, 26, 52), (74, 50, 92), (112, 82, 134), (255, 60, 50), (230, 226, 220)]
    O, D, M, L, EYE, FANG = range(1, 7)
    mat = (D, M, L)
    s = Spr("bat%d" % step, 28, 18, pal)
    s.ellipse(14, 9, 4, 5, M, mat)
    s.poly([(13, 5), (12, 1), (14, 4)], M, mat)  # kulak
    s.poly([(15, 5), (16, 1), (14, 4)], M, mat)
    if step == 0:  # kanatlar yukarıda
        s.poly([(11, 8), (1, 1), (3, 6), (0, 9), (5, 9), (8, 12)], M, mat)
        s.poly([(17, 8), (27, 1), (25, 6), (28, 9), (23, 9), (20, 12)], M, mat)
    else:  # aşağıda
        s.poly([(11, 8), (2, 10), (4, 13), (1, 17), (6, 15), (10, 13)], M, mat)
        s.poly([(17, 8), (26, 10), (24, 13), (27, 17), (22, 15), (18, 13)], M, mat)
    s.shade()
    s.put(12, 8, EYE)
    s.put(16, 8, EYE)
    s.put(13, 12, FANG)
    s.put(15, 12, FANG)
    s.outline(O)
    return s


# ----------------------------------------------------------------------------
# Şövalye (64×96): kara zırh, kızıl sorguç, göz yarığında ışık, pelerin, iki elli kılıç
# ----------------------------------------------------------------------------
def knight(pose):
    pal = [OUTLINE, (34, 36, 44), (62, 66, 80), (110, 116, 134), (176, 182, 198), (120, 20, 24),
           (190, 40, 40), (255, 120, 60), (60, 14, 20), (100, 26, 32), (150, 158, 172), (226, 232, 240),
           (200, 160, 60)]
    O, AD, AM, AL, AH, PL1, PL2, GLOW, CD, CM, SM, SL, GOLD = range(1, 14)
    armor = (AD, AM, AL)
    cape = (CD, CM, CM)
    blade = (SM, SL, SL)
    s = Spr("knight%d" % pose, 64, 116, pal)
    s = Shift(s, 0, 20)  # üstte kalkık kılıca yer
    # pelerin (arkada)
    s.poly([(18, 22), (46, 22), (52, 88), (12, 88)], CM, cape)
    # bacaklar
    s.rect(22, 58, 29, 90, AM, armor)
    s.rect(35, 58, 42, 90, AM, armor)
    s.rect(20, 89, 30, 93, AD)
    s.rect(34, 89, 44, 93, AD)
    s.rect(22, 72, 29, 75, AL)
    s.rect(35, 72, 42, 75, AL)
    # gövde
    s.poly([(18, 24), (46, 24), (44, 58), (20, 58)], AM, armor)
    s.rect(20, 54, 44, 60, AD)
    s.rect(30, 54, 34, 60, GOLD)
    # omuzluklar
    s.ellipse(17, 26, 7, 5, AM, armor)
    s.ellipse(47, 26, 7, 5, AM, armor)
    # kafa: miğfer
    s.rect(24, 6, 40, 22, AM, armor)
    s.ellipse(32, 8, 8, 5, AM, armor)
    # sorguç
    s.poly([(30, 2), (34, 2), (38, -2), (44, 8), (36, 6)], PL2, (PL1, PL2, PL2))
    # kollar ve kılıç (duruşa göre)
    if pose == 0:  # bekleyiş: kılıç önde çapraz, uç aşağıda
        s.line(18, 30, 24, 46, AM, 6, armor)
        s.line(46, 30, 40, 46, AM, 6, armor)
        s.line(32, 46, 52, 88, SM, 4, blade)
        s.rect(26, 44, 38, 47, GOLD)
        s.rect(30, 40, 34, 45, AD)
    elif pose == 1:  # kılıç başın üstünde (saldırı geliyor): kollar miğferin iki yanından yukarı
        s.line(17, 28, 19, 4, AM, 5, armor)
        s.line(47, 28, 45, 4, AM, 5, armor)
        s.line(19, 4, 30, -3, AM, 4, armor)
        s.line(45, 4, 34, -3, AM, 4, armor)
        s.line(32, -5, 10, -19, SM, 4, blade)  # başın üstünden geriye çapraz
        s.rect(29, -6, 35, -3, GOLD)
    else:  # vuruş: kılıç öne aşağı
        s.line(18, 30, 26, 50, AM, 6, armor)
        s.line(46, 30, 38, 52, AM, 6, armor)
        s.rect(26, 50, 38, 53, GOLD)
        s.line(32, 54, 34, 95, SM, 5, blade)
    s.shade()
    # göz yarığı
    s.rect(26, 13, 38, 14, OUTLINE and 1)
    s.rect(27, 13, 30, 13, GLOW)
    s.rect(34, 13, 37, 13, GLOW)
    for y in (17, 19):
        for x in range(27, 38, 3):
            s.put(x, y, AD)
    s.outline(O)
    return s.s


# ----------------------------------------------------------------------------
# Meşale: tutacak (12×14) ve alev (12×18, 3 kare)
# ----------------------------------------------------------------------------
def sconce():
    pal = [OUTLINE, (50, 40, 34), (90, 70, 54), (130, 104, 80)]
    O, D, M, L = range(1, 5)
    s = Spr("sconce", 12, 14, pal)
    s.poly([(2, 0), (10, 0), (8, 5), (4, 5)], M, (D, M, L))
    s.rect(5, 5, 7, 12, M, (D, M, L))
    s.rect(3, 12, 9, 13, D)
    s.shade()
    s.outline(O)
    return s


def flame(k):
    pal = [(160, 30, 10), (240, 90, 20), (255, 170, 40), (255, 230, 140), (255, 255, 230)]
    s = Spr("flame%d" % k, 12, 18, pal)
    sway = (-1, 0, 1)[k]
    tall = (0, 2, 1)[k]
    s.poly([(6 + sway, 0 + tall), (11, 11), (9, 17), (3, 17), (1, 11)], 1)
    s.poly([(6 + sway, 4 + tall), (9, 11), (8, 16), (4, 16), (3, 11)], 2)
    s.poly([(6 + sway, 8 + tall), (8, 12), (7, 16), (5, 16), (4, 12)], 3)
    s.rect(5, 13, 7, 16, 4)
    s.put(6, 14, 5)
    return s


# ----------------------------------------------------------------------------
# Ok (24×24, yukarı): 1 dış çizgi, 2 dolgu (renk çalışırken seçilir), 3 parlak kenar
# ----------------------------------------------------------------------------
def arrow():
    pal = [(10, 10, 12), (255, 255, 255), (255, 255, 255)]
    s = Spr("arrow", 24, 24, pal)
    s.poly([(12, 1), (23, 13), (16, 13), (16, 23), (8, 23), (8, 13), (1, 13)], 2)
    s.poly([(12, 3), (19, 11), (12, 6)], 3)
    s.outline(1)
    return s


def heart(full):
    pal = [OUTLINE, (150, 20, 30), (230, 50, 60), (255, 150, 150), (60, 50, 56)]
    s = Spr("heart%d" % full, 14, 12, pal)
    c, mat = (3, (2, 3, 4)) if full else (5, None)
    s.ellipse(3.8, 3.8, 3.4, 3.2, c, mat)
    s.ellipse(9.2, 3.8, 3.4, 3.2, c, mat)
    s.poly([(0.6, 5), (13.4, 5), (6.5, 11.5)], c, mat)
    if full:
        s.shade()
    s.outline(1)
    return s


# ----------------------------------------------------------------------------
# Gulyabani (Retro FPS Enemy Kit'in ghoul'u): bütün kareler ortak 15 renk; ortak kırpma (ayaklar dipte)
# ----------------------------------------------------------------------------
GHOUL_FRAMES = [(0, c) for c in range(8)] + [(16, c) for c in range(5)]  # yürüme 4, hamle, pençe 2, acı, ölüm 5
GHOUL_BOX = (0, 3, 50, 64)  # x0, y0, x1, y1 (64×64 karede)


def ghoul_frames():
    sheet = Image.open(os.path.join(ASSETS, "ghoul.png")).convert("RGBA")
    x0, y0, x1, y1 = GHOUL_BOX
    w, h = x1 - x0, y1 - y0
    crops = [sheet.crop((c * 64 + x0, r * 64 + y0, c * 64 + x1, r * 64 + y1)) for r, c in GHOUL_FRAMES]
    # ortak palet: opak piksellerin hepsinden 15 renk (median cut)
    pix = [p[:3] for im in crops for p in im.getdata() if p[3] >= 128]
    strip = Image.new("RGB", (len(pix), 1))
    strip.putdata(pix)
    q = strip.quantize(colors=15, method=Image.Quantize.MEDIANCUT)
    qp = q.getpalette()[:45]
    pal = [tuple(qp[i * 3:i * 3 + 3]) for i in range(15)]
    out = []
    names = ["ghw0", "ghw1", "ghw2", "ghw3", "gha0", "gha1", "gha2", "ghp", "ghd0", "ghd1", "ghd2", "ghd3", "ghd4"]
    for name, im in zip(names, crops):
        s = Spr(name, w, h, pal)
        rgb = im.convert("RGB").quantize(palette=q, dither=Image.Dither.NONE)
        idx = list(rgb.getdata())
        alpha = [p[3] for p in im.getdata()]
        for i, (k, a) in enumerate(zip(idx, alpha)):
            if a >= 128:
                s.px[i // w][i % w] = k + 1
        out.append(s)
    return out


# ----------------------------------------------------------------------------
# Kılıçlar (BigWander NightBound uzun kılıçları, 16×48): uç satır 3, siper ~38, kabza 40-45, topuz 46-47
# ----------------------------------------------------------------------------
def sword(n, name):
    im = Image.open(os.path.join(ASSETS, "longsword_%03d.png" % n)).convert("RGBA")
    cols = []
    for p in im.getdata():
        if p[3] >= 128 and p[:3] not in cols:
            cols.append(p[:3])
    s = Spr(name, im.width, im.height, cols)
    for i, p in enumerate(im.getdata()):
        if p[3] >= 128:
            s.px[i // im.width][i % im.width] = cols.index(p[:3]) + 1
    return s


# ----------------------------------------------------------------------------
# Kol (bu oyuna çizildi; NightBound paletiyle, kılıçlarla uyumlu): kolluk, eldiven, kol yeni
# Eksen dikey: ön kolda üst dirsek, alt bilek; ışık soldan
# ----------------------------------------------------------------------------
NB = {"k0": (23, 23, 33), "k1": (29, 30, 46), "k2": (35, 38, 55), "k3": (42, 46, 57), "g0": (63, 68, 81),
      "g1": (82, 82, 90), "g2": (114, 115, 123), "b0": (37, 26, 22), "b1": (50, 32, 26), "b2": (75, 48, 37),
      "b3": (87, 62, 49), "b4": (106, 79, 67)}


def nb_spr(name, w, h, keys):
    s = Spr(name, w, h, [NB[k] for k in keys])
    s.c = {k: i + 1 for i, k in enumerate(keys)}
    return s


def forearm():
    """Kolluk: dirsekte kumaş, ortada perçinli metal plaka, iki deri kayış, bilekte eldiven ağzı (16×36)."""
    s = nb_spr("arm_fore", 16, 36, ["k0", "k1", "k2", "k3", "g0", "g1", "g2", "b1", "b2", "b3", "b4"])
    c = s.c
    for y in range(36):
        t = y / 35
        half = 6.4 - 1.6 * t  # bileğe doğru incelir
        xl, xr = 8 - half, 8 + half
        for x in range(16):
            if not (xl <= x + 0.5 <= xr):
                continue
            u = (x + 0.5 - xl) / (xr - xl)  # 0 sol (aydınlık) .. 1 sağ (gölge)
            if y < 7:  # kumaş kol: kıvrımlı lacivert
                fold = (x + y // 2) % 5 == 0
                k = "k1" if u > 0.72 or fold else ("k3" if u < 0.22 else "k2")
            elif y >= 32:  # eldiven ağzı: deri
                k = "b1" if u > 0.75 else ("b4" if u < 0.2 else "b3")
            else:  # metal plaka
                k = "k3" if u > 0.8 else ("g2" if u < 0.12 else ("g1" if u < 0.3 else ("g0" if u < 0.62 else "k3")))
                if y in (7, 19):  # plaka kenarı: koyu çizgi ve altında parlak sırt
                    k = "k1"
                if y in (8, 20) and u < 0.85:
                    k = "g1" if u > 0.25 else "g2"
            s.px[y][x] = c[k]
        if y in (12, 13, 25, 26):  # deri kayışlar
            for x in range(16):
                if s.px[y][x]:
                    u = (x + 0.5 - xl) / (xr - xl)
                    s.px[y][x] = c["b1" if u > 0.78 else ("b4" if u < 0.18 else ("b3" if y in (12, 25) else "b2"))]
            if y in (12, 25):  # toka
                s.px[y][int(8 + half * 0.35)] = c["g2"]
                s.px[y + 1][int(8 + half * 0.35)] = c["g1"]
    for y in (10, 16, 23, 29):  # perçinler
        s.px[y][int(8 - 3.6)] = c["g2"]
        s.px[y][int(8 + 3.2)] = c["k1"]
    s.outline(c["k0"])
    return s


def sleeve():
    """Üst kol: lacivert kumaş, uzun kıvrımlar (16×32)."""
    s = nb_spr("arm_sleeve", 16, 32, ["k0", "k1", "k2", "k3", "g0"])
    c = s.c
    for y in range(32):
        half = 6.8 - 0.6 * y / 31
        xl, xr = 8 - half, 8 + half
        for x in range(16):
            if not (xl <= x + 0.5 <= xr):
                continue
            u = (x + 0.5 - xl) / (xr - xl)
            fold = (x * 2 + y) % 11 in (0, 1) and 0.2 < u < 0.8
            s.px[y][x] = c["k1" if u > 0.74 or fold else ("g0" if u < 0.1 else ("k3" if u < 0.3 else "k2"))]
    s.outline(c["k0"])
    return s


def fist():
    """Eldivenli yumruk, kabzayı kavrar (16×16): yukarısı kılıcın ucuna doğru. Boğumlarda metal plakalar."""
    s = nb_spr("arm_fist", 16, 16, ["k0", "b0", "b1", "b2", "b3", "b4", "g0", "g1", "g2"])
    c = s.c
    s.ellipse(7.6, 8.4, 6.3, 6.6, c["b2"], (c["b1"], c["b2"], c["b4"]))
    s.shade()
    for i in range(4):  # parmak boğumları (sağda) ve aralarındaki çizgiler
        y = 3.4 + i * 2.9
        s.ellipse(12.0, y + 1.0, 1.8, 1.3, c["g0"])
        s.put(12, y + 0.4, c["g2"])
        s.put(11, y + 0.6, c["g1"])
        if i:
            for x in range(7, 14):
                s.put(x, y - 0.2, c["b1"])
    for y in range(4, 12):  # başparmak (sol)
        s.put(3, y, c["b4"])
        s.put(4, y, c["b3"])
    s.put(3, 3, c["b3"])
    s.outline(c["k0"])
    return s


def all_sprites():  # dış görseller (kilic_assets) gerekir; kilic_art2.py yalnız yardımcıları alır
    return [goblin(0), goblin(1), orc(0), orc(1), orc_shield(), bat(0), bat(1),
            knight(0), knight(1), knight(2), sconce(), flame(0), flame(1), flame(2), arrow(), heart(1), heart(0)] + \
        ghoul_frames() + [sword(2, "sword0"), sword(3, "sword1"), sword(5, "sword2"), forearm(), sleeve(), fist()]


SPRITES = []


def pack(s):
    bpr = (s.w + 1) // 2
    out = []
    for y in range(s.h):
        row = s.px[y] + [0]
        for x in range(0, s.w, 2):
            out.append((row[x] << 4) | (row[x + 1] if x + 1 < s.w else 0))
    assert len(out) == bpr * s.h
    return out


def header():
    lines = ["#pragma once", "// Gölge Kılıcı piksel sanatı (üreten: tools/kilic_art.py; elle düzenleme)",
             "// 4 bit dizinli, 0 saydam, iki piksel bir bayt (sol üst dört bit). Flaşta durur.", "#include <stdint.h>",
             "struct KlSprite {", "  uint8_t w, h;", "  const uint16_t* pal;  // 16 renk (RGB565)",
             "  const uint8_t* px;", "};"]
    total = 0
    for s in SPRITES:
        pal = [rgb565(c) for c in s.pal] + [0] * (16 - len(s.pal))
        assert len(s.pal) <= 16, s.name
        data = pack(s)
        total += len(data) + 32
        lines.append("static const uint16_t KLP_%s[16] = {%s};" % (s.name.upper(), ", ".join("0x%04x" % v for v in pal)))
        lines.append("static const uint8_t KLX_%s[%d] = {" % (s.name.upper(), len(data)))
        for i in range(0, len(data), 24):
            lines.append("    " + ", ".join("0x%02x" % v for v in data[i:i + 24]) + ",")
        lines.append("};")
    lines.append("enum KlSprId : uint8_t {")
    lines.append("  " + ", ".join("KS_%s" % s.name.upper() for s in SPRITES) + ", KS_N")
    lines.append("};")
    lines.append("static const KlSprite KL_SPR[KS_N] = {")
    for s in SPRITES:
        lines.append("    {%d, %d, KLP_%s, KLX_%s}," % (s.w, s.h, s.name.upper(), s.name.upper()))
    lines.append("};")
    lines.append("// toplam %d bayt" % total)
    return "\n".join(lines) + "\n", total


def sheet(path, scale=4):
    pad = 4
    W = sum(s.w + pad for s in SPRITES) + pad
    H = max(s.h for s in SPRITES) + 2 * pad
    img = Image.new("RGB", (W, H), (36, 30, 40))
    x = pad
    for s in SPRITES:
        for yy in range(s.h):
            for xx in range(s.w):
                c = s.px[yy][xx]
                if c:
                    img.putpixel((x + xx, pad + yy), s.pal[c])
        x += s.w + pad
    img = img.resize((W * scale, H * scale), Image.NEAREST)
    img.save(path)


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--png")
    ap.add_argument("--out", default=OUT)
    a = ap.parse_args()
    SPRITES[:] = all_sprites()
    if a.png:
        sheet(a.png)
    else:
        txt, total = header()
        with open(a.out, "w") as f:
            f.write(txt)
        print("kl_art.h: %d görsel, %d bayt" % (len(SPRITES), total), file=sys.stderr)
