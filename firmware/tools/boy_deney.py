#!/usr/bin/env python3
"""Derleyici seçeneklerinin main.cpp'nin boyuna etkisi (CI'da; compile_commands.json ister, yalnız derler, bağlamaz).

Kullanım: python3 tools/boy_deney.py compile_commands.json
"""
import json
import shlex
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor

DENEY = {
    "bugünkü": "",
    "no-inline-small": "-fno-inline-small-functions",
    "no-inline-once": "-fno-inline-functions-called-once",
    "no-partial-inlining": "-fno-partial-inlining",
    "no-ipa-cp": "-fno-ipa-cp",
    "no-ipa-sra": "-fno-ipa-sra",
    "no-ivopts": "-fno-ivopts",
    "no-gcse": "-fno-gcse",
    "no-tree-pre": "-fno-tree-pre",
    "no-move-loop": "-fno-move-loop-invariants",
    "no-caller-saves": "-fno-caller-saves",
    "no-threadsafe-statics": "-fno-threadsafe-statics",
    "no-unwind": "-fno-asynchronous-unwind-tables -fno-unwind-tables",
    "merge-all": "-fmerge-all-constants",
    "no-math-errno": "-fno-math-errno",
    "no-reorder": "-fno-reorder-blocks -fno-reorder-functions",
    "no-tree-dom": "-fno-tree-dominator-opts",
    "jump-tables": "-fjump-tables",
    "no-jump-tables": "-fno-jump-tables",
    "switch-conv": "-ftree-switch-conversion",
    "no-align": "-fno-align-functions -fno-align-jumps -fno-align-loops -fno-align-labels",
    "no-rtti": "-fno-rtti",
    "no-stack-protector": "-fno-stack-protector",
    "havuz-ayrı": "-mno-text-section-literals",
}


def main():
    db = json.load(open(sys.argv[1], encoding="utf-8"))
    e = next(x for x in db if x["file"].endswith("src/main.cpp"))
    cmd = shlex.split(e.get("command") or shlex.join(e["arguments"]))
    print(shlex.join(cmd[:60]))
    size = cmd[0].replace("-g++", "-size").replace("-gcc", "-size")
    tmp = tempfile.mkdtemp()

    def bir(it):
        i, (ad, ek) = it
        c = list(cmd)
        c[c.index("-o") + 1] = f"{tmp}/{i}.o"
        c += shlex.split(ek)
        r = subprocess.run(c, cwd=e["directory"], capture_output=True, text=True)
        if r.returncode:
            return ad, None, r.stderr[-300:]
        t = {"kod": 0, "sabit": 0, "havuz": 0, "eh": 0}
        for ln in subprocess.run([size, "-A", f"{tmp}/{i}.o"], capture_output=True, text=True).stdout.splitlines():
            p = ln.split()
            if len(p) < 2 or not p[1].isdigit():
                continue
            n = int(p[1])
            if p[0].startswith(".text"): t["kod"] += n
            elif p[0].startswith(".rodata"): t["sabit"] += n
            elif p[0].startswith(".literal"): t["havuz"] += n
            elif p[0].startswith((".eh_frame", ".gcc_except")): t["eh"] += n
        return ad, t, ""

    with ThreadPoolExecutor(4) as ex:
        rows = list(ex.map(bir, enumerate(DENEY.items())))
    taban = sum(rows[0][1].values())
    for ad, t, hata in rows:
        if t is None:
            print(f"{ad:24} derlenmedi: {hata}")
        else:
            print(f"{ad:24} {sum(t.values()):>8} B  fark {sum(t.values()) - taban:>+7}  {t}")


if __name__ == "__main__":
    main()
