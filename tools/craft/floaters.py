"""Find pieces that touch nothing: every connected piece of the mesh must have another piece within REACH metres of one of its points.
  blender -b -P tools/craft/floaters.py -- NAME [REACH=0.002]"""
import json, os, sys
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

A = sys.argv[sys.argv.index("--") + 1:]; D = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../assets/craft"); reach = float(A[1]) if len(A) > 1 else .002
with open(f"{D}/{A[0]}.rtm", "rb") as f:
    f.read(4); nv, nt, _ = (int(v) for v in np.fromfile(f, "<u4", 3)); P = np.fromfile(f, "<f4", 3 * nv).reshape(-1, 3); f.seek(20 * nv, 1); I = np.fromfile(f, "<u4", 3 * nt).reshape(-1, 3).astype(np.int64); K = np.fromfile(f, "<u4", nt)
names = {int(k): m["name"] for k, m in json.load(open(f"{D}/{A[0]}.json"))["materials"].items()}
_, w = np.unique(np.round(P, 6), axis=0, return_inverse=True); t = w.ravel()[I]; par = np.arange(t.max() + 1)          # connected pieces: the smallest label wins until nothing changes
while True:
    m = par[t].min(1); q = par.copy(); [np.minimum.at(q, t[:, j], m) for j in range(3)]; q = q[q]
    if (q == par).all(): break
    par = q
piece = par[t[:, 0]]; tree = BVHTree.FromPolygons(P.tolist(), I.tolist(), all_triangles=True); order = np.argsort(piece, kind="stable"); cut = np.flatnonzero(np.diff(piece[order])) + 1; r = np.random.default_rng(0); alone = []
def near(p, me, d): return any(piece[h[2]] != me for h in tree.find_nearest_range(Vector(p), d))
G = np.split(order, cut)
for g in G:
    me = piece[g[0]]; v = np.unique(I[g]); s = P[r.permutation(v)[:60]]; c = P[I[g]].mean(1)[r.permutation(len(g))[:40]]
    if not any(near(p, me, reach) for p in np.r_[s, c]):
        # a piece may also be pierced by another one between its points: look along its edges
        q = I[g][r.permutation(len(g))[:300]]; a, b = P[q].reshape(-1, 3), P[np.roll(q, -1, 1)].reshape(-1, 3); hit = False
        for p, q in zip(a, b):
            d = q - p; L = float(np.linalg.norm(d))
            if L < 1e-7: continue
            h = tree.ray_cast(Vector(p + d * 1e-3), Vector(d / L), L)
            while h[2] is not None and piece[h[2]] == me: s0 = np.array(h[0]) + d / L * 1e-5; l = float(np.linalg.norm(q - s0)); h = tree.ray_cast(Vector(s0), Vector(d / L), l) if l > 2e-5 and (q - s0) @ d > 0 else (None, None, None, None)
            if h[2] is not None: hit = True; break
        if not hit: alone.append((len(g), names.get(int(K[g[0]]), str(K[g[0]])), tuple(np.round(P[v].mean(0), 3).tolist()), round(float(np.ptp(P[v], axis=0).max()), 4)))
print(f"{A[0]}: {len(G)} pieces, {len(alone)} touch nothing within {reach * 1000:.1f} mm"); by = {}
for n, m, c, s in alone: by.setdefault(m, []).append((c, s, n))
for m, q in sorted(by.items(), key=lambda x: -len(x[1])): print(f"  {m:12s} {len(q):5d}", *[f"{c} size {s}" for c, s, n in q[:: max(1, len(q) // 5)][:6]], sep="  ")
