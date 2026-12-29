#!/usr/bin/env python3
"""Yazılımın flaş ve bellek payını kaynağına göre özetler (bağlayıcının .map dosyasından).

Kullanım: python3 tools/size_report.py .pio/build/cyd/firmware.map [--top 40]

Bölümler: flaş = .flash.text + .flash.rodata (+ .flash.appdesc), IRAM = .iram0.*, DRAM = .dram0.*
Her girdi, onu getiren nesneye (kütüphane.a(nesne.o) ya da kaynak dosya) yazılır; bizim kodumuz
tek çeviri birimi olduğu için main.cpp.o'da toplanır, onun içi ayrıca sembollere göre dökülür.
"""
import re
import sys
from collections import defaultdict

OUT_SECTIONS = {
    ".flash.text": "flaş kod",
    ".flash.rodata": "flaş veri",
    ".flash.appdesc": "flaş veri",
    ".iram0.text": "IRAM",
    ".iram0.vectors": "IRAM",
    ".dram0.data": "DRAM",
    ".dram0.bss": "DRAM (bss)",
    ".flash.rodata_noload": None,
}
ENTRY = re.compile(r"^\s+(\S+)?\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(.+)$")
HEAD = re.compile(r"^\s+(\S+)$")


def owner(path):
    path = path.strip()
    m = re.search(r"([^/\\]+\.a)\(([^)]+)\)$", path)
    if m:
        lib = m.group(1)
        return lib, m.group(2)
    base = re.split(r"[/\\]", path)[-1]
    return base, base


def prefix_of(sec):
    """'.text._ZL7klBuildRK6KlGameb' -> 'kl'; ad çözülemezse bölüm türü ('.rodata.str1.1' -> '(dizgeler)')."""
    parts = sec.split(".", 2)
    name = parts[2] if len(parts) > 2 else sec
    m = re.match(r"_Z+L?(\d+)", name)
    if m:
        n = int(m.group(1))
        name = name[m.end():m.end() + n]
    elif name.startswith("str1") or name.startswith("cst"):
        return "(dizgeler/sabitler)"
    m = re.match(r"[a-z]+", name)
    if m:
        return m.group(0)
    m = re.match(r"[A-Z]+", name)
    return m.group(0) if m else name[:12]


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    top = 40
    if "--top" in sys.argv:
        top = int(sys.argv[sys.argv.index("--top") + 1])
    lines = open(sys.argv[1], encoding="utf-8", errors="replace").read().splitlines()
    if "--why" in sys.argv:  # bu kütüphanelerin hangi parçası, kimin isteğiyle bağlandı
        want = sys.argv[sys.argv.index("--why") + 1].split(",")
        print("== Neden bağlandı (" + ", ".join(want) + ") ==")
        for i, ln in enumerate(lines):
            if ln.startswith("Linker script and memory map"):
                break
            if ln and not ln[0].isspace() and any(w + "(" in ln for w in want):
                member = re.split(r"[/\\]", ln.strip())[-1]
                by = lines[i + 1].strip() if i + 1 < len(lines) else ""
                print(f"{member}\n    <- {re.split(r'[/\\]', by)[-1]}")
        print()
    by_lib = defaultdict(lambda: defaultdict(int))
    by_obj = defaultdict(lambda: defaultdict(int))
    ours = defaultdict(int)
    cur = None
    pending = None
    started = False
    for ln in lines:
        if ln.startswith("Linker script and memory map"):
            started = True
            continue
        if not started:
            continue
        if ln and not ln[0].isspace():
            name = ln.split()[0]
            cur = OUT_SECTIONS.get(name, "")
            pending = None
            continue
        if not cur:
            continue
        m = ENTRY.match(ln)
        if m:
            sec = m.group(1) or pending
            size = int(m.group(3), 16)
            src = m.group(4)
            pending = None
            if size == 0 or src.startswith("0x") or "*fill*" in ln:
                continue
            lib, obj = owner(src)
            by_lib[lib][cur] += size
            by_obj[lib + ":" + obj][cur] += size
            if "main.cpp.o" in obj and sec:
                ours[(cur, sec)] += size
            continue
        h = HEAD.match(ln)
        if h and h.group(1).startswith("."):
            pending = h.group(1)

    def total(d, keys):
        return sum(v for k, v in d.items() if k in keys)

    flash = ("flaş kod", "flaş veri")
    print("== Flaşta en çok yer kaplayanlar (kütüphane/nesne) ==")
    rows = sorted(by_lib.items(), key=lambda kv: -total(kv[1], flash))
    grand = sum(total(v, flash) for _, v in rows)
    print(f"toplam flaş (kod+veri): {grand} B")
    for lib, d in rows[:top]:
        print(f"{total(d, flash):>9} B  kod {d['flaş kod']:>8}  veri {d['flaş veri']:>7}  iram {d['IRAM']:>6}  {lib}")
    if "--nesne" in sys.argv:  # bu kütüphanelerin içindeki nesneler tek tek (en az 200 B)
        want = sys.argv[sys.argv.index("--nesne") + 1].split(",")
        print("\n== Nesneler (" + ", ".join(want) + ") ==")
        for key, d in sorted(by_obj.items(), key=lambda kv: -total(kv[1], flash)):
            if key.split(":")[0] in want and total(d, flash) >= 200:
                print(f"{total(d, flash):>8} B  kod {d['flaş kod']:>7}  veri {d['flaş veri']:>6}  {key}")
    print("\n== main.cpp.o içinde en büyük 60 bölüm (bizim kodumuz) ==")
    for (cur, sec), size in sorted(ours.items(), key=lambda kv: -kv[1])[:60]:
        print(f"{size:>8} B  {cur:<10} {sec}")
    kinds = defaultdict(int)
    for (cur, sec), size in ours.items():
        parts = sec.split(".")
        kinds[(cur, "." + parts[1] if len(parts) > 1 else sec)] += size
    # Ön eklere göre: uygulamalar adlarını kısa bir küçük harf önekiyle başlatır (kl Gölge Kılıcı, bn
    # Test, ag Radar...). Bölüm adındaki sembolün baştaki küçük harfleri grup olur.
    groups = defaultdict(int)
    for (cur, sec), size in ours.items():
        if not cur.startswith("flaş"):
            continue
        groups[prefix_of(sec)] += size
    print("\n== main.cpp.o önek gruplarına göre (flaş) ==")
    for g, size in sorted(groups.items(), key=lambda kv: -kv[1])[:top * 2]:
        print(f"{size:>8} B  {g}")
    print("\n== main.cpp.o bölüm türlerine göre ==")
    for (cur, kind), size in sorted(kinds.items(), key=lambda kv: -kv[1]):
        print(f"{size:>8} B  {cur:<10} {kind}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
