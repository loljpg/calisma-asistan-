#!/usr/bin/env python3
"""Elle yazı klavyesinin eğitim verisini hazırlar (sonrası: egit.py, ../hw_export.py).

  python3 tools/harf/hazirla.py emnist_all.sqlite /gecici/klasor

emnist_all.sqlite: TensorFlow Federated'ın yazan kişiye göre ayrılmış EMNIST'i
  https://storage.googleapis.com/tff-datasets-public/emnist_all.sqlite.lzma  (açılınca sqlite)
Kaynağı NIST Special Database 19: ABD hükümetinin verisi, kamu malı. Klasöre nist.npz (resimlerden çıkan
özellikler; 0. sütun bozmasız, ötekiler bozmalı) ve bicim.npz (bicim.py'nin yazılışları) yazılır.
"""
import ctypes
import multiprocessing as mp
import os
import sqlite3
import subprocess
import sys

import numpy as np

from bicim import FORMS, dev, make, parse

HERE = os.path.dirname(os.path.abspath(__file__))
PER_CLASS = int(os.environ.get("ADET", 12000))  # sınıf başına NIST örneği
SYN = int(os.environ.get("BICIM", 12000))       # harf başına biçim örneği
VIEWS = 4
LIB = None


def lib(out):
    global LIB
    so = os.path.join(out, "iskelet.so")
    if not os.path.exists(so):
        subprocess.check_call(["g++", "-O2", "-std=gnu++17", "-shared", "-fPIC", os.path.join(HERE, "iskelet.cpp"), "-o", so])
    LIB = ctypes.CDLL(so)
    return LIB


def ptr(a):
    return a.ctypes.data_as(ctypes.c_void_p)


def nist(db):
    """Resimler (koyu yazı 255), sınıf (0-9, A-Z, a-z) ve yazan kişinin sırası."""
    con = sqlite3.connect(db)
    x, y, w, who = [], [], [], {}
    q = "select client_id, serialized_example_proto from examples where split_name in ('all_train', 'all_test')"
    for cid, b in con.execute(q):
        j = b.find(b"\n\xc0\x18", b.find(b"pixels")) + 3
        lab = b[b.find(b"\x05label\x12\x05\x1a\x03\n\x01") + 12]
        x.append(np.clip((1 - np.frombuffer(b, np.float32, 784, j)) * 255, 0, 255).astype(np.uint8))
        y.append(lab)
        w.append(who.setdefault(cid, len(who)))
    return np.array(x), np.array(y), np.array(w)


def feats(a):
    x, aug = a
    nf = LIB.nfeat()
    f, m = np.zeros((len(x), nf), np.uint8), np.zeros(len(x), np.int8)
    LIB.prepmany(ptr(x), len(x), ptr(f), ptr(m), aug)
    return f


def ink(st):
    p = np.ascontiguousarray(np.concatenate(st)[:320].astype(np.int16))
    at = np.minimum(np.cumsum([0] + [len(t) for t in st]), len(p)).astype(np.int32)
    f = np.zeros(LIB.nfeat(), np.uint8)
    LIB.inkfeat(ptr(p), ptr(at), min(len(st), 10), ptr(f), 0)
    return f


def synth(a):
    c, seed, n = a
    rng = np.random.default_rng(seed)
    forms = [parse(s) for s in FORMS[c]]
    out = []
    for _ in range(n):
        st = make(forms[rng.integers(len(forms))], rng, rng.uniform(2, 7))
        out.append(ink(dev(st, size=rng.uniform(60, 140), noise=rng.uniform(0, 1.3), rng=rng)))
    return np.array(out)


def main():
    db, out = sys.argv[1:3]
    os.makedirs(out, exist_ok=True)
    lib(out)
    x, y, w = nist(db)
    rng = np.random.default_rng(1)
    idx = np.sort(np.concatenate([rng.permutation(np.flatnonzero(y == c))[:PER_CLASS] for c in range(62)]))
    x, y, w = x[idx], y[idx], w[idx]
    with mp.Pool() as p:
        v = [np.concatenate(p.map(feats, [(q, 0 if k == 0 else k * 100003 + i * 1009) for i, q in enumerate(np.array_split(x, 200))]))
             for k in range(VIEWS)]
        np.savez(os.path.join(out, "nist.npz"), Y=y, W=w, **{f"F{k}": f for k, f in enumerate(v)})
        ks = sorted(FORMS)
        s = p.map(synth, [(c, 100 + i * 10 + j, SYN // 4) for i, c in enumerate(ks) for j in range(4)], chunksize=2)
        np.savez(os.path.join(out, "bicim.npz"), X=np.concatenate(s), Y=np.repeat([ord(c) for c in ks], SYN // 4 * 4))
    print("nist:", x.shape[0], "biçim:", len(ks) * (SYN // 4 * 4))


if __name__ == "__main__":
    main()
