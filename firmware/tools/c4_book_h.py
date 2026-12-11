#!/usr/bin/env python3
"""Dört Taş açılış kitabı: c4_book çıktılarını (anahtar sütun hamle kesin değer) birleştirip
src/apps/games/c4_book.h üretir. Kullanım: python3 tools/c4_book_h.py k0.txt k1.txt > src/apps/games/c4_book.h"""
import sys

book = {}
for path in sys.argv[1:]:
    with open(path) as f:
        for line in f:
            p = line.split()
            if len(p) < 3:
                continue
            k, col = int(p[0]), int(p[1])
            if k in book and book[k] != col:
                sys.exit(f"çelişki: {k}")
            book[k] = col
keys = sorted(book)
out = ["#pragma once", "// Dört Taş açılış kitabı (DAXEN başlar). Üreten: tools/c4_book.cpp + tools/c4_book_h.py.",
       "// Anahtar: c4Key(konum) = cur + mask; sıralı (ikili arama).", "#include <stdint.h>",
       f"static const int C4_BOOK_N = {len(keys)};", "static const uint64_t C4_BOOK_KEY[] = {"]
for i in range(0, len(keys), 6):
    out.append("    " + ", ".join(f"0x{k:x}ULL" for k in keys[i:i + 6]) + ",")
out.append("};")
out.append("static const uint8_t C4_BOOK_COL[] = {")
cols = [str(book[k]) for k in keys]
for i in range(0, len(cols), 32):
    out.append("    " + ", ".join(cols[i:i + 32]) + ",")
out.append("};")
print("\n".join(out))
