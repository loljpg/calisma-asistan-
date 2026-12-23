#!/usr/bin/env python3
"""Akış oturumunun ses çözücüsü için sabit tablolar (src/akis/tables.h): pencere, DCT ve FFT çarpanları.

Kullanım: python3 tools/make_akis_tables.py [--check]
"""
import math
import os
import sys

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src", "akis", "tables.h")
N = 256


def arr(name, v):
    s = "static const float %s[%d] = {\n" % (name, len(v))
    for i in range(0, len(v), 8):
        s += "    " + ", ".join("%.8ff" % x if x != 0 else "0.f" for x in v[i:i + 8]) + ",\n"
    return s + "};\n"


t = "#pragma once\n// tools/make_akis_tables.py üretir; elle değiştirme.\n"
t += "// Sinüs penceresinin ilk yarısı (512 örneklik pencere, 256 adım)\n"
t += arr("AK_WIN", [math.sin(math.pi / (2 * N) * (i + 0.5)) for i in range(N)])
t += "// DCT-IV ön ve son çarpanı: exp(-i·pi·(4n+1)/(4·256)), n = 0..127 (cos, sin)\n"
tw = []
for n in range(N // 2):
    a = math.pi * (4 * n + 1) / (4 * N)
    tw += [math.cos(a), math.sin(a)]
t += arr("AK_TW", tw)
t += "// 128 noktalık FFT: exp(-2·pi·i·k/128), k = 0..63 (cos, sin)\n"
f = []
for k in range(64):
    a = 2 * math.pi * k / 128
    f += [math.cos(a), math.sin(a)]
t += arr("AK_FFT", f)
if "--check" in sys.argv:
    same = os.path.exists(OUT) and open(OUT, encoding="utf-8").read() == t
    print("akis/tables.h güncel" if same else "akis/tables.h eski: tools/make_akis_tables.py çalıştır")
    sys.exit(0 if same else 1)
os.makedirs(os.path.dirname(OUT), exist_ok=True)
open(OUT, "w", encoding="utf-8").write(t)
