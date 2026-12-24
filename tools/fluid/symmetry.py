"""symmetry.py MESH.rtm ...: does the crown show the grid? Rim height and radius over the angle (720 steps), compared with themselves turned by 90 and 180
degrees and mirrored on the grid's axes and diagonals: correlations near 0 mean no pattern; and what share of the variance sits in the waves 4, 8, 12, 16 (a random rim: about 4 in 30)."""
import sys, os, numpy as np
from rtm import read_rtm
N = 720
for f in sys.argv[1:]:
    m = read_rtm(f); P, T = m["pos"], m["tri"]
    lab = np.arange(len(P))                                         # the pool's body only: union by repeated minima along the triangles
    while True:
        lo = lab[T].min(1); new = lab.copy(); [np.minimum.at(new, T[:, k], lo) for k in range(3)]; new = new[new]
        if (new == lab).all(): break
        lab = new
    body = lab == np.bincount(lab).argmax(); p = P[body]; r = np.hypot(p[:, 0], p[:, 2]); up = p[:, 1] > .25 * p[:, 1].max(); a = ((np.arctan2(p[:, 2], p[:, 0]) / (2 * np.pi)) % 1 * N).astype(int) % N
    h = np.zeros(N); np.maximum.at(h, a, p[:, 1]); w = np.zeros(N); np.maximum.at(w, a[up], r[up])
    out = []
    for q in (h, w):
        q = q - q.mean(); c = lambda x: float((q * x).sum() / (q * q).sum()); i = np.arange(N); s = abs(np.fft.rfft(q)) ** 2; s = s[1:31] / s[1:31].sum()
        out.append("turned 90: %+.2f 180: %+.2f mirrored: %s share of 4,8,12,16: %.2f strongest waves %s" % ((c(np.roll(q, N // 4)) + c(np.roll(q, -N // 4))) / 2, c(np.roll(q, N // 2)), " ".join("%+.2f" % c(q[(k - i) % N]) for k in (0, N // 4, N // 2, 3 * N // 4)), s[[3, 7, 11, 15]].sum(), list(np.argsort(-s)[:4] + 1)))
    print(os.path.basename(f), "| height:", out[0], "\n     | radius:", out[1])
