#!/usr/bin/env python3
"""Müzik yazılımında ses paketi düzeltmesi (src/music/btpaket.c) gerçekten devrede mi?

Derlenmiş ELF'te, Bluetooth kitaplığının ses paketini hazırlayan işlevi __wrap_malloc'u, kodek ayarını yapan
işlevleri __wrap_SBC_Encoder_Init'i çağırmalı. Kitaplık ya da bağlayıcı ayarı değişip düzeltme sessizce devre dışı
kalırsa derleme burada durur.

Kullanım: check_btpaket.py <firmware.elf> <xtensa-esp32-elf-objdump'ın yolu>
"""
import re
import struct
import subprocess
import sys

WANT = [  # işlev, çağırması gereken, çağırmaması gereken
    ("btc_a2dp_source_handle_timer", "__wrap_malloc", "malloc"),
    ("btc_a2dp_source_enc_init_req", "__wrap_SBC_Encoder_Init", "SBC_Encoder_Init"),
    ("btc_a2dp_source_enc_update_req", "__wrap_SBC_Encoder_Init", "SBC_Encoder_Init"),
    ("btc_a2dp_source_audio_feeding_init_req", "__wrap_SBC_Encoder_Init", "SBC_Encoder_Init"),
]


def symbols(elf):
    """ad → [(adres, boy)] ve adres → 32 bitlik değer okuyan işlev"""
    d = open(elf, "rb").read()
    if d[:5] != b"\x7fELF\x01":
        sys.exit("32 bit ELF değil: " + elf)
    shoff, = struct.unpack_from("<I", d, 32)
    shsz, shn = struct.unpack_from("<HH", d, 46)
    secs = [struct.unpack_from("<10I", d, shoff + i * shsz) for i in range(shn)]
    syms = {}
    for s in secs:
        if s[1] != 2:  # SHT_SYMTAB
            continue
        stro = secs[s[6]][4]
        for o in range(s[4], s[4] + s[5], 16):
            n, v, sz = struct.unpack_from("<III", d, o)
            if n:
                e = d.index(b"\0", stro + n)
                syms.setdefault(d[stro + n:e].decode("latin-1"), []).append((v, sz))

    def word(a):
        for s in secs:
            if s[1] == 1 and s[3] <= a and a + 4 <= s[3] + s[5]:  # SHT_PROGBITS
                return struct.unpack_from("<I", d, s[4] + a - s[3])[0]
        return None

    return syms, word


def refs(text, word):
    """Dökümdeki çağrı hedefleri ve yüklenen sabitler (bağlayıcı uzak çağrıyı call8'e çevirmiş olabilir)"""
    r = set()
    for ln in text.splitlines():
        m = re.search(r"\bl32r\s+a\d+,\s*(?:0x)?([0-9a-f]+)", ln)
        if m:
            r.add(word(int(m.group(1), 16)))
        m = re.search(r"\b(?:call\d+|j)\s+(?:0x)?([0-9a-f]+)\b", ln)
        if m:
            r.add(int(m.group(1), 16))
    return r


def main():
    elf, objdump = sys.argv[1:3]
    syms, word = symbols(elf)
    bad = 0
    for fn, want, no in WANT:
        if fn not in syms or want not in syms:
            print(f"HATA {fn} ya da {want} yazılımda yok")
            bad += 1
            continue
        a, sz = syms[fn][0]
        text = subprocess.run([objdump, "-d", f"--start-address={a:#x}", f"--stop-address={a + sz:#x}", elf], capture_output=True, text=True,
                              check=True).stdout
        r = refs(text, word)
        ok = any(v in r for v, _ in syms[want]) and not any(v in r for v, _ in syms.get(no, []))
        if fn == "btc_a2dp_source_handle_timer":
            ok = ok and 0x1010 in r  # paketin boyu hâlâ 4.112 mi (btpaket.h, BP_BLOCK)
        print(("tamam " if ok else "HATA  ") + f"{fn} → {want}")
        if not ok:
            bad += 1
            print(text)
    sys.exit(1 if bad else 0)


main()
