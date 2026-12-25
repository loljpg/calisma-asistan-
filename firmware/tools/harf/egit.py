#!/usr/bin/env python3
"""Elle yazı klavyesinin ağını eğitir (veri: hazirla.py; sonuç: ../hw_export.py). numpy ve jax gerekir.

  python3 tools/harf/egit.py /gecici/klasor harf  16,48,128 14 harf.npz
  python3 tools/harf/egit.py /gecici/klasor rakam 12,32,64  14 rakam.npz
  python3 tools/hw_export.py harf.npz rakam.npz

Büyük ve küçük harf aynı sınıftır (büyük harfi kullanıcı shift ile seçer). Doğrulama, eğitimde hiç bulunmayan
kişilerin yazısıyla yapılır (yazanların 20'de 1'i). ORAN: her adımda bicim.py yazılışlarının payı.
"""
import os
import sys
import time

import jax
import jax.numpy as jnp
import numpy as np

DIR, WHICH = sys.argv[1:3]
C1, C2, D1 = [int(v) for v in sys.argv[3].split(",")]
EPOCHS, OUT = int(sys.argv[4]), sys.argv[5]
SHARE = float(os.environ.get("ORAN", 0.5 if WHICH == "harf" else 0.45))
BATCH = 256

d = np.load(os.path.join(DIR, "nist.npz"))
y = d["Y"].astype(int)
if WHICH == "rakam":
    sel, lab, K = y < 10, y, 10
else:
    sel, lab, K = y >= 10, np.where(y >= 36, y - 36, y - 10), 26
held = d["W"] % 20 == 0
tr, va = np.flatnonzero(sel & ~held), np.flatnonzero(sel & held)[::2]
views = [d[f"F{k}"] for k in range(4)]
Xt, yt = [f[tr] for f in views], lab[tr]
Xv, yv = views[0][va], lab[va]
s = np.load(os.path.join(DIR, "bicim.npz"))
sk = np.array([chr(c).isdigit() == (WHICH == "rakam") for c in s["Y"]])
Sx, Sy = s["X"][sk], np.array([int(chr(c)) if WHICH == "rakam" else c - 97 for c in s["Y"][sk]])

cnt = np.bincount(y[tr], minlength=62).astype(float)
cum = np.cumsum(1 / np.maximum(cnt[y[tr]], 1)**0.7)
cum /= cum[-1]

ks = jax.random.split(jax.random.PRNGKey(0), 4)
key = jax.random.PRNGKey(0)
he = jax.nn.initializers.he_normal()
P = {"c1": he(ks[0], (3, 3, 4, C1)), "b1": jnp.zeros(C1), "c2": he(ks[1], (3, 3, C1, C2)), "b2": jnp.zeros(C2),
     "d1": he(ks[2], (16 * C2, D1)), "e1": jnp.zeros(D1), "d2": he(ks[3], (D1, K)), "e2": jnp.zeros(K)}


def pool(x):
    return x.reshape(x.shape[0], x.shape[1] // 2, 2, x.shape[2] // 2, 2, x.shape[3]).max((2, 4))


def conv(x, w):
    return jax.lax.conv_general_dilated(x, w, (1, 1), "SAME", dimension_numbers=("NHWC", "HWIO", "NHWC"))


def net(P, x, key=None):
    x = x.reshape(-1, 16, 16, 4).astype(jnp.float32) / 255
    x = pool(jax.nn.relu(conv(x, P["c1"]) + P["b1"]))
    x = pool(jax.nn.relu(conv(x, P["c2"]) + P["b2"]))
    x = x.reshape(x.shape[0], -1)
    if key is not None:
        k1, k2 = jax.random.split(key)
        x = x * jax.random.bernoulli(k1, 0.8, x.shape) / 0.8
    h = jax.nn.relu(x @ P["d1"] + P["e1"])
    if key is not None:
        h = h * jax.random.bernoulli(k2, 0.85, h.shape) / 0.85
    return h @ P["d2"] + P["e2"]


def loss(P, x, y, key):
    t = jax.nn.one_hot(y, K) * 0.95 + 0.05 / K
    return -(jax.nn.log_softmax(net(P, x, key)) * t).sum(1).mean() + 1e-5 * sum((v**2).sum() for k, v in P.items() if k[0] in "cd")


@jax.jit
def step(P, A, B, x, y, key, lr, k):  # Adam
    g = jax.grad(loss)(P, x, y, key)
    A = jax.tree.map(lambda a, g: 0.9 * a + 0.1 * g, A, g)
    B = jax.tree.map(lambda b, g: 0.999 * b + 0.001 * g * g, B, g)
    P = jax.tree.map(lambda p, a, b: p - lr * (a / (1 - 0.9**k)) / (jnp.sqrt(b / (1 - 0.999**k)) + 1e-7), P, A, B)
    return P, A, B


run = jax.jit(net)
A = B = jax.tree.map(jnp.zeros_like, P)
rng = np.random.default_rng(3)
steps = len(tr) // BATCH
k, t0 = 0, time.time()
for e in range(EPOCHS):
    ix = np.searchsorted(cum, rng.random(steps * BATCH)).clip(0, len(tr) - 1)
    for i in range(steps):
        j = np.sort(ix[i * BATCH:(i + 1) * BATCH])
        bx, by = Xt[rng.integers(4)][j], yt[j].copy()
        n = int(BATCH * SHARE)
        js, w = rng.integers(0, len(Sx), n), rng.permutation(BATCH)[:n]
        bx[w], by[w] = Sx[js], Sy[js]
        k += 1
        key, kk = jax.random.split(key)
        lr = 1e-3 * min(1, k / 300) * (1 + np.cos(np.pi * k / (EPOCHS * steps))) + 1e-6
        P, A, B = step(P, A, B, bx, by, kk, lr, float(k))
    o = np.concatenate([np.array(run(P, Xv[i:i + 2000])) for i in range(0, len(Xv), 2000)])
    print(e, round(time.time() - t0), "sn, eğitimde olmayan kişiler:", round(float((o.argmax(1) == yv).mean()), 4), flush=True)
    np.savez(OUT, **{a: np.array(b) for a, b in P.items()})
