#!/usr/bin/env python3
"""Elle yazı klavyesinin harf dizilimi tablosu (src/klavye/kv_dil.h): Türkçede hangi harf hangisinden sonra gelir.

  python3 tools/make_kv_dil.py        tabloyu yeniden üret

Kaynak: bu depodaki Türkçe metinler (docs/*.md, NOTES.md, README'ler, uygulamanın ekran yazıları ve kod
açıklamaları); dışarıdan veri yok. Tablo yalnız kararsız kalınca yardım eder, hiçbir harfi yasaklamaz.
"""
import collections
import glob
import os
import re

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
OUT = os.path.join(ROOT, "firmware", "src", "klavye", "kv_dil.h")
ABC = "abcçdefgğhıijklmnoöpqrsştuüvwxyz"
UNIFORM = 16  # tabloda "eşit olasılık" bu değerdir

GLOBS = ["docs/*.md", "NOTES.md", "README.md", "firmware/README.md", "firmware/lua/REHBER.txt",
         "app/www/js/**/*.js", "firmware/src/apps/**/*.h", "firmware/src/os/**/*.h"]


def words(path):
    s = open(path, encoding="utf8", errors="ignore").read()
    if path.endswith((".js", ".h")):  # yalnız açıklamalar ve tırnak içleri
        s = " ".join(re.findall(r"//([^\n]*)", s) + re.findall(r'"([^"\n]*)"', s))
    s = re.sub(r"`[^`]*`|\S*[/_.=()<>{}\[\]\\]\S+|\S*\d\S*", " ", s)  # kod, yol, sayı
    s = s.replace("I", "ı").replace("İ", "i").lower()
    for w in re.findall("[%s]+" % ABC, s):
        # Türkçe olması beklenen sözcükler: q w x geçenler ve sesli harfi olmayanlar dışarıda
        if len(w) > 1 and not re.search("[qwx]", w) and re.search("[aeıioöuü]", w):
            yield w


def main():
    cnt = [collections.Counter() for _ in range(len(ABC) + 1)]
    uni = collections.Counter()
    n = 0
    for g in GLOBS:
        for f in sorted(glob.glob(os.path.join(ROOT, g), recursive=True)):
            for w in words(f):
                p = 0
                for c in w:
                    i = ABC.index(c)
                    cnt[p][i] += 1
                    uni[i] += 1
                    p = i + 1
                n += 1
    tot = sum(uni.values())
    lines = []
    for p in range(len(ABC) + 1):
        t = sum(cnt[p].values())
        row = []
        for i in range(len(ABC)):
            q = (cnt[p][i] + 40 * uni[i] / tot) / (t + 40)  # az görülen satırlar genel sıklığa yaslanır
            row.append(max(1, min(255, round(q * len(ABC) * UNIFORM))))
        lines.append("    {%s},  // %s" % (", ".join(map(str, row)), "sözcük başı" if p == 0 else ABC[p - 1]))
    with open(OUT, "w", encoding="utf8") as f:
        f.write("// Bu dosya tools/make_kv_dil.py ile üretildi, elle değiştirme.\n"
                "// Satır: önceki harf (0: sözcük başı), sütun: sonraki harf (HW_ABC sırası). %d: eşit olasılık.\n"
                "#pragma once\n#include <stdint.h>\nstatic const float KV_BI_1 = %d;\n"
                "static const uint8_t KV_BI[%d][%d] = {\n%s\n};\n" % (UNIFORM, UNIFORM, len(ABC) + 1, len(ABC), "\n".join(lines)))
    print(n, "sözcük,", tot, "harf")


if __name__ == "__main__":
    main()
