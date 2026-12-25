#!/usr/bin/env python3
"""El yazısı ağının ağırlıklarını 8 bite çevirip src/klavye/hw_model.h'ye yazar (tools/harf/egit.py'nin son adımı).

  python3 tools/hw_export.py harf.npz rakam.npz

npz: c1 (3,3,4,C1) b1 c2 (3,3,C1,C2) b2 d1 (16·C2,D1) e1 d2 (D1,K) e2
"""
import os
import sys

import numpy as np

OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "src", "klavye", "hw_model.h")


def q8(w):  # w: [çıkış][giriş] → 8 bit ve çıkış başına ölçek
    s = np.maximum(np.abs(w).max(1), 1e-9) / 127
    return np.round(w / s[:, None]).astype(int), s


def ints(name, a):
    a = a.reshape(-1)
    rows = [",".join(map(str, a[i:i + 48])) for i in range(0, len(a), 48)]
    return "static const int8_t %s[%d] = {\n%s};\n" % (name, len(a), ",\n".join(rows))


def floats(name, a):
    return "static const float %s[%d] = {%s};\n" % (name, len(a), ", ".join("%.6gf" % v if "." in "%.6g" % v or "e" in "%.6g" % v else "%.6g.f" % v for v in a))


def net(tag, z):
    C1, C2 = z["c1"].shape[3], z["c2"].shape[3]
    D1, K = z["d1"].shape[1], z["d2"].shape[1]
    out, n = [], 0
    ws = [z["c1"].transpose(3, 0, 1, 2).reshape(C1, -1), z["c2"].transpose(3, 0, 1, 2).reshape(C2, -1), z["d1"].T, z["d2"].T]
    names = []
    for i, w in enumerate(ws):
        q, s = q8(w)
        out += [ints("HW_%s_W%d" % (tag, i + 1), q), floats("HW_%s_S%d" % (tag, i + 1), s)]
        n += q.size
    for i, b in enumerate(["b1", "b2", "e1", "e2"]):
        out.append(floats("HW_%s_B%d" % (tag, i + 1), z[b]))
    names = ["HW_%s_%s%d" % (tag, c, i) for c in "WSB" for i in range(1, 5)]
    out.append("static const HwNet HW_%s = {%d, %d, %d, %d, %s};\n" % (tag, C1, C2, D1, K, ", ".join(names)))
    print(tag, C1, C2, D1, K, n, "bayt")
    return "".join(out)


def main():
    s = ("// Bu dosya tools/hw_export.py ile üretildi, elle değiştirme.\n"
         "// El yazısı ağının ağırlıkları. Eğitim verisi: NIST Special Database 19 / EMNIST (ABD hükümeti, kamu malı) ve\n"
         "// bu proje için yazılmış harf biçimleri (tools/harf/bicim.py). Ayrıntı: docs/klavye.md\n#pragma once\n")
    s += net("HARF", np.load(sys.argv[1])) + net("RAKAM", np.load(sys.argv[2]))
    import zlib
    s += "static const uint32_t HW_MODEL_ID = 0x%08Xu;  // kayıtlı örnekler bu ağa göre mi\n" % zlib.crc32(s.encode())
    open(OUT, "w", encoding="utf8").write(s)


if __name__ == "__main__":
    main()
