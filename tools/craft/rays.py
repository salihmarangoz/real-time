"""Shoot rays at a finished craft from all around: a first hit on the back of a triangle means a hole or a face turned inside out.
  blender -b -P tools/craft/rays.py -- NAME [COUNT]"""
import json, os, sys
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

A = sys.argv[sys.argv.index("--") + 1:]; D = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../assets/craft"); n = int(A[1]) if len(A) > 1 else 300000
with open(f"{D}/{A[0]}.rtm", "rb") as f:
    f.read(4); nv, nt, _ = (int(v) for v in np.fromfile(f, "<u4", 3)); P = np.fromfile(f, "<f4", 3 * nv).reshape(-1, 3); N = np.fromfile(f, "<f4", 3 * nv).reshape(-1, 3); f.seek(8 * nv, 1); I = np.fromfile(f, "<u4", 3 * nt).reshape(-1, 3); K = np.fromfile(f, "<u4", nt)
names = {int(k): m["name"] for k, m in json.load(open(f"{D}/{A[0]}.json"))["materials"].items()}
g = np.cross(P[I[:, 1]] - P[I[:, 0]], P[I[:, 2]] - P[I[:, 0]]); g /= np.maximum(np.linalg.norm(g, axis=1, keepdims=True), 1e-30); t = BVHTree.FromPolygons(P.tolist(), I.tolist(), all_triangles=True); r = np.random.default_rng(1); pick = r.choice(nt, n, p=(a := np.linalg.norm(np.cross(P[I[:, 1]] - P[I[:, 0]], P[I[:, 2]] - P[I[:, 0]]), axis=1)) / a.sum())
w = r.dirichlet((1, 1, 1), n); aim = np.einsum("ni,nij->nj", w, P[I[pick]]); d = r.normal(size=(n, 3)); d /= np.linalg.norm(d, axis=1, keepdims=True); R = np.ptp(P, axis=0).max() * 2; bad, hits, where = {}, 0, []
for k in range(n):
    h = t.ray_cast(Vector(aim[k] - d[k] * R), Vector(d[k]))
    if h[2] is None: continue
    hits += 1
    if g[h[2]] @ d[k] > 1e-3: i = int(K[h[2]]); bad[i] = bad.get(i, 0) + 1; where.append((i, tuple(round(float(v), 3) for v in h[0])))
print(f"{A[0]}: {hits} hits, {sum(bad.values())} on the back of a triangle", {names.get(k, str(k)) if k in names else k: v for k, v in sorted(bad.items(), key=lambda x: -x[1])[:12]})
for k, v in sorted(bad.items(), key=lambda x: -x[1])[:6]: q = [p for i, p in where if i == k]; print(f"    {names.get(k, k)}:", *q[:: max(1, len(q) // 5)][:5])
sh = np.einsum("ij,ij->i", g, N[I].sum(1)); print(f"  {int((sh < 0).sum())} triangles against their normals; shortest edges: {np.sort(np.linalg.norm(P[I] - P[np.roll(I, 1, 1)], axis=2).min(1))[::max(1, nt // 4)][:4]}")
