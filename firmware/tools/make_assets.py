#!/usr/bin/env python3
"""Varlık paketi: yazı tipleri, logo ve Lua dosyaları tek dosyada (SD: /daxen/sys/varlik.bin).
Yazılıma gömülmezler; kart paketi her sürümün GitHub sayfasından kendisi indirir (sys/assets.h).
Yalnızca Python'un kendi kitaplığını kullanır (CI'da ek kurulum yok).

  python3 tools/make_assets.py --out <yol>   paketi yaz (ve src/core/varlik.h'yi güncelle)
  python3 tools/make_assets.py --check       src/core/varlik.h kaynaklarla aynı mı (CI)

Kaynaklar: assets/fonts/*.vlw (tools/make_fonts.py), assets/logo/*.bin (tools/make_logo.py),
assets/oui/oui.bin (tools/make_oui.py, Ağ Radarı'nın üretici tablosu), assets/chess/pieces.bin
(tools/chess_pieces.py, satranç taşları), assets/golge/golge.bin (Daxen: docs/daxen/zirh/uretim.py), assets/web/panel.html (web paneli), lua/ (örnek uygulamalar, rehber, gizli özellikler).

Paket: "DXV1" | u32 sürüm (= CRC32, 8. bayttan sona) | u32 öğe sayısı |
       öğeler: ad[24] (NUL ile dolu) u32 başlangıç u32 uzunluk | veriler. Hepsi küçük uçlu.
Yazı tipi (DXF): u16 n, u16 satır yüksekliği, u16 en büyük yükselme, u16 yükselme (başlık),
       u16 boşluk genişliği, u16 0 | kod u16[n] | kayıt yeri u16[n] | en u8[n] | ilerleme u8[n] |
       sol kayma i8[n] | kayıtlar: boy u8, üst kayma i8, satırlar (her satır (en+1)/2 bayt, 4 bit,
       üst yarım bayt önce). TFT_eSPI'nin .vlw ölçüleri aynen korunur (yerleşim değişmez).
"""
import os
import struct
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
HDR = os.path.join(ROOT, "src", "core", "varlik.h")

FONTS = ["F_XS", "F_SM", "F_MD", "F_LG", "F_XL"]
LUA = [
    ("lua/merhaba.lua", "ornek/merhaba.lua"),
    ("lua/zar.lua", "ornek/zar.lua"),
    ("lua/sayac.lua", "ornek/sayac.lua"),
    ("lua/top.lua", "ornek/top.lua"),
    ("lua/zamanlayici.lua", "ornek/zamanlayici.lua"),
    ("lua/REHBER.txt", "REHBER.txt"),
    ("gizli/vane.lua", "gizli/vane.lua"),
    ("gizli/uyanis.lua", "gizli/uyanis.lua"),
    ("gizli/hayalet.lua", "gizli/hayalet.lua"),
    ("gizli/radar.lua", "gizli/radar.lua"),
    ("gizli/bilinmeyen.lua", "gizli/bilinmeyen.lua"),
]


def vlw_to_dxf(v):
    n, _, _, _, ascent, descent = struct.unpack(">IIIIII", v[:24])
    glyphs = []
    p = 24
    for _ in range(n):
        code, h, w, adv, dy, dx, _ = struct.unpack(">IIIIiiI", v[p:p + 28])
        glyphs.append([code, h, w, adv, dy, dx])
        p += 28
    max_desc = descent
    for code, h, w, adv, dy, dx in glyphs:  # TFT_eSPI loadMetrics ile aynı kural
        if h - dy > max_desc and ((0x20 < code < 0xA0 and code != 0x7F) or code > 0xFF):
            max_desc = h - dy
    y_adv = ascent + max_desc
    space = (ascent + descent) * 2 // 7
    recs = bytearray()
    offs = []
    head = 12 + n * 7
    for code, h, w, adv, dy, dx in glyphs:
        bmp = v[p:p + w * h]
        p += w * h
        if (head + len(recs)) % 2:
            recs.append(0)
        offs.append(head + len(recs))
        assert head + len(recs) < 65536 and 0 <= w < 256 and 0 <= h < 256 and -128 <= dy < 128 and -128 <= dx < 128
        recs += struct.pack("<Bb", h, dy)
        for y in range(h):
            row = bmp[y * w:(y + 1) * w]
            q = [min(15, (a * 15 + 127) // 255) for a in row] + [0]
            for i in range(0, w, 2):
                recs.append(q[i] << 4 | q[i + 1])
    out = bytearray(struct.pack("<HHHHHH", n, y_adv, ascent, ascent, space, 0))
    out += b"".join(struct.pack("<H", g[0]) for g in glyphs)
    out += b"".join(struct.pack("<H", o) for o in offs)
    out += bytes(g[2] for g in glyphs)
    out += bytes(g[3] for g in glyphs)
    out += b"".join(struct.pack("<b", g[5]) for g in glyphs)
    assert len(out) == head
    return bytes(out + recs)


# Daxen ve atölyesi: tablolar, zemin ve yamalar ile bir tek kare (SD kart yokken) yazılımın içinde; öbür kareler pakette.
# Zemin ve yamalar şeride hizalı 8×4'lük karolara bölünür, aynı karolar bir kez yazılır (65 KB → 26 KB; satırlar yine
# doğrudan okunur, ara bellek istemez). Yamanın dışına taşan karo pikselleri gündüz zemininden doldurulur: daha çok karo ortak olur
GOLGE_HDR = os.path.join(ROOT, "src", "os", "golge_veri.h")
GOLGE_FLASH = "gun"  # bu yamadan dosyanın sonuna kadarı yazılıma gömülür, pakete girmez
KARO_W, KARO_H = 8, 4


def golge():
    return open(os.path.join(ROOT, "assets", "golge", "golge.bin"), "rb").read()


def golge_yamalar(b):
    for i in range(b[7]):
        o = 40 + b[5] * 12 + b[6] * 8 + i * 20
        yield (b[o:o + 8].rstrip(b"\0").decode(),) + struct.unpack_from("<HHHBBI", b, o + 8)


def golge_kareler(b):  # pakete giren kısım: başlık, tablolar ve karakterin kareleri
    return b[:next(y[6] for y in golge_yamalar(b) if y[0] == GOLGE_FLASH)]


def golge_header():
    b = golge()
    assert b[:5] == b"DXG1\x01"
    na, nk, ny = b[5], b[6], b[7]
    ad = lambda o: b[o:o + 8].rstrip(b"\0").decode()
    out = ["// Bu dosya tools/make_assets.py ile assets/golge/golge.bin'den üretildi, elle değiştirme (biçim: docs/daxen/kart/BICIM.md).",
           "#pragma once", "#include <stdint.h>",
           "#define GOLGE_LEN %du  // paketteki boyu" % len(golge_kareler(b)),
           "static const uint16_t GOLGE_PAL[16] = {%s};" % ", ".join("0x%04x" % v for v in struct.unpack_from("<16H", b, 8)),
           "struct GolgeKare { uint8_t w, h; int8_t ox; uint8_t oy; uint32_t off; };",
           "struct GolgeYama { uint16_t x; uint8_t y; uint16_t w; uint8_t h; uint16_t dizi; };  // dizi: ilk karosunun GOLGE_DIZI'deki yeri"]
    adlar, ilk = [], []
    for i in range(na):
        o = 40 + i * 12
        adlar.append("GA_" + ad(o).upper())
        ilk.append(struct.unpack_from("<H", b, o + 8)[0])
    out.append("enum GolgeAn : uint8_t { %s, GA_N };" % ", ".join(adlar))
    out.append("static const uint8_t GOLGE_ILK[GA_N + 1] = {%s, %d};  // hareketin ilk karesi" % (", ".join(map(str, ilk)), nk))
    kare = [struct.unpack_from("<BBbBI", b, 40 + na * 12 + i * 8) for i in range(nk)]
    out.append("static const GolgeKare GOLGE_KARE[%d] = {\n    %s};" % (nk, ",\n    ".join(
        ", ".join("{%d, %d, %d, %d, %du}" % k for k in kare[i:i + 6]) for i in range(0, nk, 6))))
    adlar, yama, karo, sira = [], [], {}, []
    renk = lambda off, w, x, y: b[off + y * ((w + 1) // 2) + x // 2] >> (0 if x & 1 else 4) & 15
    gun = next(y for y in golge_yamalar(b) if y[0] == GOLGE_FLASH)
    for a, x, y, w, h, n, off in golge_yamalar(b):
        adlar.append("GY_" + a.upper())
        yama.append("{%d, %d, %d, %d, %d}" % (x, y, w, h, len(sira)))
        for k in range(n):
            bas = off + k * h * ((w + 1) // 2)
            for ky in range(y // KARO_H * KARO_H, y + h, KARO_H):
                for kx in range(x // KARO_W * KARO_W, x + w, KARO_W):
                    p = [renk(bas, w, i - x, j - y) if x <= i < x + w and y <= j < y + h else renk(gun[6], gun[3], i, j) if i < gun[3] and j < gun[4] else 0
                         for j in range(ky, ky + KARO_H) for i in range(kx, kx + KARO_W)]
                    sira.append(karo.setdefault(bytes(p[i] << 4 | p[i + 1] for i in range(0, len(p), 2)), len(karo)))
    assert len(sira) < 65536
    out.append("enum GolgeYamaAd : uint8_t { %s, GY_N };" % ", ".join(adlar))
    out.append("static const GolgeYama GOLGE_YAMA[GY_N] = {%s};" % ", ".join(yama))

    def dizi(ad, d, tur="uint8_t"):
        out.append("static const %s %s[%d] = {\n%s};" % (tur, ad, len(d), ",\n".join(
            ",".join(map(str, d[i:i + 48])) for i in range(0, len(d), 48))))

    w, h, _, _, off = kare[0]
    out.append("#define GOLGE_TEK_OFF %du" % off)
    dizi("GOLGE_TEK", b[off:off + (w + 1) // 2 * h])
    dizi("GOLGE_KARO", b"".join(karo))  # 8×4 piksel = 16 bayt
    dizi("GOLGE_DIZI", sira, "uint16_t")
    return "\n".join(out) + "\n"


def entries():
    ents = []
    for f in FONTS:
        ents.append(("f/" + f[2:].lower(), vlw_to_dxf(open(os.path.join(ROOT, "assets", "fonts", f + ".vlw"), "rb").read())))
    ents.append(("logo/l", open(os.path.join(ROOT, "assets", "logo", "LOGO_L.bin"), "rb").read()))
    ents.append(("logo/s", open(os.path.join(ROOT, "assets", "logo", "LOGO_S.bin"), "rb").read()))
    # Ağ Radarı'nın üretici tablosu (tools/make_oui.py)
    ents.append(("oui", open(os.path.join(ROOT, "assets", "oui", "oui.bin"), "rb").read()))
    # Satranç taşları (tools/chess_pieces.py): 12 × (16 renk + 29×29 bayt), apps/games/chess.h okur
    ents.append(("satranc/tas", open(os.path.join(ROOT, "assets", "chess", "pieces.bin"), "rb").read()))
    # Daxen ve atölyesi (docs/daxen/kart/BICIM.md): karakterin kareleri buradan okunur (os/atolye.h)
    ents.append(("golge", golge_kareler(golge())))
    # Web paneli (sys/web.h → /gorunum): görünüm ayarları ve Wi-Fi ağları, tarayıcıdan
    ents.append(("web/panel", open(os.path.join(ROOT, "assets", "web", "panel.html"), "rb").read()))
    for name, rel in LUA:
        ents.append((name, open(os.path.join(ROOT, "lua", rel), "rb").read()))
    # Mağaza (apps/store.h): lua/magaza/ içindeki bütün uygulamalar, ada göre sıralı
    mdir = os.path.join(ROOT, "lua", "magaza")
    for f in sorted(os.listdir(mdir)) if os.path.isdir(mdir) else []:
        if f.endswith(".lua"):
            name = "magaza/" + f
            if len(name.encode()) > 23:
                sys.exit("mağaza dosya adı çok uzun (en çok 16 bayt): " + f)
            ents.append((name, open(os.path.join(mdir, f), "rb").read()))
    if len(ents) > 64:
        sys.exit("pakette en çok 64 dosya olabilir")
    return ents


def build():
    return pack_of(entries())


def pack_of(ents):
    table = bytearray()
    data = bytearray()
    start = 12 + 32 * len(ents)
    for name, blob in ents:
        assert len(name) < 24
        while (start + len(data)) % 4:
            data.append(0)
        table += name.encode().ljust(24, b"\0") + struct.pack("<II", start + len(data), len(blob))
        data += blob
    body = struct.pack("<I", len(ents)) + table + data
    ver = zlib.crc32(body) & 0xFFFFFFFF
    return b"DXV1" + struct.pack("<I", ver) + body, ver, ents


# Elle yazı klavyesi oturumu (src/klavye): aynı biçimde küçük bir paket, yazılımın içinde (SD kart şart olmasın)
KV_HDR = os.path.join(ROOT, "src", "klavye", "kv_fonts.h")


def klavye_header():
    ents = [("f/" + n, vlw_to_dxf(open(os.path.join(ROOT, "assets", "fonts", f + ".vlw"), "rb").read()))
            for n, f in (("xs", "F_XS"), ("sm", "F_SM"), ("md", "F_MD"), ("lg", "F_KV"))]
    pack, _, _ = pack_of(ents)
    rows = [",".join(map(str, pack[i:i + 48])) for i in range(0, len(pack), 48)]
    return ("// Bu dosya tools/make_assets.py ile üretildi, elle değiştirme.\n"
            "// Elle yazı klavyesinin yazı tipleri (Inter, SIL OFL 1.1): f/xs f/sm f/md ve adaylar için f/lg (26 px)\n"
            "#pragma once\n#include <stdint.h>\nstatic const uint8_t KV_PACK[%d] = {\n%s};\n" % (len(pack), ",\n".join(rows)))


def header(pack, ver, ents):
    lines = [
        "// Bu dosya tools/make_assets.py ile üretildi, elle değiştirme.",
        "// SD karttaki varlık paketinin (/daxen/sys/varlik.bin) beklenen sürümü ve boyu. Paket her",
        "// sürümün GitHub sayfasında; eksik ya da eskiyse kart indirir (sys/assets.h).",
        "#pragma once",
        "#define ASSET_VER 0x%08Xu" % ver,
        "#define ASSET_LEN %du" % len(pack),
        "// içerik:",
    ]
    for name, blob in ents:
        lines.append("//   %-22s %6d bayt" % (name, len(blob)))
    return "\n".join(lines) + "\n"


def main():
    pack, ver, ents = build()
    text = header(pack, ver, ents)
    if "--check" in sys.argv:
        cur = open(HDR, encoding="utf-8").read() if os.path.exists(HDR) else ""
        if cur != text:
            sys.exit("src/core/varlik.h varlıklarla uyuşmuyor: python3 tools/make_assets.py --out /tmp/varlik.bin")
        if open(KV_HDR, encoding="utf-8").read() != klavye_header():
            sys.exit("src/klavye/kv_fonts.h yazı tipleriyle uyuşmuyor: python3 tools/make_assets.py --out /tmp/varlik.bin")
        if open(GOLGE_HDR, encoding="utf-8").read() != golge_header():
            sys.exit("src/os/golge_veri.h assets/golge/golge.bin ile uyuşmuyor: python3 tools/make_assets.py --out /tmp/varlik.bin")
        print("varlik.h güncel (%d bayt, sürüm %08x)" % (len(pack), ver))
        return
    out = sys.argv[sys.argv.index("--out") + 1] if "--out" in sys.argv else None
    open(HDR, "w", encoding="utf-8").write(text)
    gh = golge_header()
    if not os.path.exists(GOLGE_HDR) or open(GOLGE_HDR, encoding="utf-8").read() != gh:
        open(GOLGE_HDR, "w", encoding="utf-8").write(gh)
    kv = klavye_header()
    if not os.path.exists(KV_HDR) or open(KV_HDR, encoding="utf-8").read() != kv:  # her derlemede yeniden derlenmesin
        open(KV_HDR, "w", encoding="utf-8").write(kv)
    if out:
        os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
        open(out, "wb").write(pack)
    print("varlık paketi: %d bayt, sürüm %08x%s" % (len(pack), ver, (" → " + out) if out else ""))


if __name__ == "__main__":
    main()
