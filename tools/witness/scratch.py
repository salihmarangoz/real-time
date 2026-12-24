"""Scratches that all run (nearly) along x, on a tile: the shader turns copies of it into every direction and shows those that catch the light.
-> assets/craft/scratch.rg8, 1024 x 1024: strength, direction (+-.09 rad about x, times the strength)   python tools/witness/scratch.py [OUT]"""
import sys
import numpy as np
N = 1024; r = np.random.default_rng(7); T = np.zeros((N, N), np.float32); D = np.zeros((N, N), np.float32)
for _ in range(1700):
    l = int(np.clip(np.exp(r.normal(5.0, .9)), 16, 1000)); x0, y0 = r.random(2) * N; a, c = r.uniform(-.085, .085), r.normal() * .03 / l; x = np.arange(l); y = y0 + a * x + c * x * x; I = min(.03 + r.pareto(1.35) * .055, 1.) * np.clip(np.minimum(x, l - x) / (.25 * l + 1), 0, 1) ** .5 * (1 - .4 * r.random(l) ** 4)
    i = np.floor(y).astype(int); f = y - i; X = ((x + x0).astype(int)) % N
    for k, w in ((0, 1 - f), (1, f)): Y = (i + k) % N; v = (I * w).astype(np.float32); on = v > T[Y, X]; T[Y[on], X[on]] = v[on]; D[Y[on], X[on]] = (a + 2 * c * x)[on]
s = np.clip(T, 0, 1) ** .5; o = np.stack([s, s * np.clip(D / .18 + .5, 0, 1)], -1); (o * 255 + .5).astype(np.uint8).tofile(sys.argv[1] if len(sys.argv) > 1 else "assets/craft/scratch.rg8"); print("mean", T.mean(), "max", T.max())
