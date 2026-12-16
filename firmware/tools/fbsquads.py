#!/usr/bin/env python3
"""tools/fbsquads.txt → src/apps/games/futbol/fb_squads.h (PFE 13 kadroları)."""
import os, sys
here = os.path.dirname(os.path.abspath(__file__))
src = os.path.join(here, 'fbsquads.txt')
out = os.path.join(here, '..', 'src', 'apps', 'games', 'futbol', 'fb_squads.h')
POS = {'K': 'FP_GK', 'D': 'FP_DF', 'O': 'FP_MF', 'F': 'FP_FW'}
BASE = {  # hız, şut, pas, top sürme, savunma (kaleci: kalecilik), fizik: güce göre fark
    'K': (-26, -60, -14, -30, 0, -4),
    'D': (-4, -24, -8, -12, 4, 2),
    'O': (0, -6, 4, 2, -12, -4),
    'F': (2, 5, -8, 1, -34, 0),
}
STYLE = {'H': (8, 0, 0, 2, 0, -2), 'Ş': (0, 6, -2, 2, 0, 2), 'P': (-2, 0, 6, 3, 0, 0),
         'S': (-3, -2, 0, -2, 6, 3), 'G': (-3, 2, 0, -2, 2, 8), '-': (0,) * 6}
teams, cur = [], None
for ln, line in enumerate(open(src, encoding='utf-8'), 1):
    line = line.strip()
    if not line or line.startswith('#'):
        continue
    if line.startswith('@'):
        cur = (line[1:], [])
        teams.append(cur)
        continue
    f = line.split(None, 6)
    if len(f) != 7 or cur is None:
        sys.exit(f'{src}:{ln}: bozuk satır')
    num, pos, r, st, skin, hair, name = int(f[0]), f[1], int(f[2]), f[3], int(f[4]), int(f[5]), f[6]
    if pos not in POS or st not in STYLE:
        sys.exit(f'{src}:{ln}: mevki/tarz')
    v = [max(25, min(95, r + b + s)) for b, s in zip(BASE[pos], STYLE[st])]
    if pos == 'K':
        v[1] = 20
    if len(name.encode()) > 19:
        sys.exit(f'{src}:{ln}: ad uzun')
    cur[1].append((name, num, POS[pos], skin, hair, v))
o = ['#pragma once', '// tools/fbsquads.py üretti (kaynak tools/fbsquads.txt): elle düzeltme.', '']
for code, pl in teams:
    if len(pl) != 18:
        sys.exit(f'{code}: {len(pl)} oyuncu (18 olmalı)')
    if [p[2] for p in pl].count('FP_GK') < 2 or pl[0][2] != 'FP_GK':
        sys.exit(f'{code}: kaleci sırası')
    o.append(f'static const FbPlayerDef FB_SQ_{code}[] = {{')
    for name, num, pos, skin, hair, v in pl:
        o.append(f'    {{"{name}", {num}, {pos}, {skin}, {hair}, {", ".join(map(str, v))}}},')
    o.append('};')
open(out, 'w', encoding='utf-8').write('\n'.join(o) + '\n')
print(f'{len(teams)} takım → {os.path.relpath(out)}')
