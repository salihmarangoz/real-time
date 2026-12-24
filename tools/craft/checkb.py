"""Reads finished crafts (NAME.rtm) and tells what could show: python checkb.py [-v] NAME...
open edges (parts that are not closed), parts turned inside out, normals against their faces, and faces that lie in one plane, look the same way and overlap (they would flicker)."""
import json, os, sys
import numpy as np, shapely
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components
A = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../assets/craft")
for name in [a for a in sys.argv[1:] if a != "-v"]:
    info = json.load(open(f"{A}/{name}.json")); mats = {int(k): v["name"] for k, v in info["materials"].items()}
    with open(f"{A}/{name}.rtm", "rb") as f: assert f.read(4) == b"RTM1"; nv, nt, fl = (int(v) for v in np.fromfile(f, "<u4", 3)); P, N = (np.fromfile(f, "<f4", 3 * nv).reshape(-1, 3).astype(float) for _ in range(2)); U = np.fromfile(f, "<f4", 2 * nv).reshape(-1, 2); I = np.fromfile(f, "<u4", 3 * nt).reshape(-1, 3).astype(np.int64); K = np.fromfile(f, "<u4", nt); assert not f.read(1)
    print(f"{name}: {nt} triangles, {nv} vertices, flags {fl}, ids {K.min()}..{K.max()} of {len(mats)}, all known: {set(np.unique(K)) <= set(mats)}, finite: {np.isfinite(P).all() and np.isfinite(N).all() and np.isfinite(U).all()}, indices in range: {I.max() < nv}")
    # weld by place, find the parts
    _, w = np.unique(np.round(P * 2e5).astype(np.int64), axis=0, return_inverse=True); w = w.ravel(); t = w[I]; n = w.max() + 1; g = coo_matrix((np.ones(2 * nt), (np.r_[t[:, 0], t[:, 1]], np.r_[t[:, 1], t[:, 2]])), (n, n)); nc, lab = connected_components(g, False); L = lab[t[:, 0]]
    ok = (t[:, 0] != t[:, 1]) & (t[:, 1] != t[:, 2]) & (t[:, 0] != t[:, 2]); e = np.concatenate([t[ok][:, [0, 1]], t[ok][:, [1, 2]], t[ok][:, [2, 0]]]); el = np.tile(L[ok], 3); k, r = e[:, 0] * n + e[:, 1], e[:, 1] * n + e[:, 0]; op = ~np.isin(k, r); opened = np.bincount(el[op], minlength=nc)
    q = P[I]; fn = np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]); area = np.linalg.norm(fn, axis=1) / 2; c0 = np.zeros((nc, 3)); cnt = np.bincount(L, minlength=nc)
    for j in range(3): c0[:, j] = np.bincount(L, q[:, 0, j], nc) / np.maximum(cnt, 1)
    a, b, c = (q[:, j] - c0[L] for j in range(3)); vol = np.bincount(L, np.einsum("ij,ij->i", a, np.cross(b, c)) / 6, nc); mat = np.zeros(nc, int); mat[L] = K
    def names(sel): m, k_ = np.unique(mat[sel], return_counts=True); return ", ".join(f"{mats[i]} {j}" for i, j in sorted(zip(m, k_), key=lambda x: -x[1])[:9])
    bad = (opened > 0) & (cnt > 0); inside = (vol < -1e-13) & ~bad; print(f"  {nc} parts; not closed: {bad.sum()} ({names(bad)}); edges open {op.sum()}; inside out: {inside.sum()} ({names(inside)}); against normals: {(np.einsum('ij,ij->i', fn, N[I].sum(1)) < 0).sum()}; needles below 1e-12 m2: {(area < 1e-12).sum()}")
    # faces in one plane that look the same way and overlap
    u = fn / np.maximum(2 * area[:, None], 1e-30); d = np.einsum("ij,ij->i", u, q[:, 0]); big = np.flatnonzero(area > 2e-8); hits, seen = {}, set()
    for s in (0, .5):
        key = np.c_[np.floor(u[big] * 700 + s), np.floor(d[big] / 3e-5 + s)].astype(np.int64); _, v, m = np.unique(key, axis=0, return_inverse=True, return_counts=True); v = v.ravel(); o = np.argsort(v, kind="stable"); st = np.r_[0, np.cumsum(m)]
        for j in np.flatnonzero(m > 1):
            f_ = big[o[st[j]:st[j + 1]]]
            if len(np.unique(L[f_])) < 2: continue
            z = u[f_[0]]; x = np.cross(z, (1, 0, 0) if abs(z[0]) < .8 else (0, 1, 0)); x /= np.linalg.norm(x); y = np.cross(z, x); T = shapely.polygons(np.stack([q[f_] @ x, q[f_] @ y], -1)); tr = shapely.STRtree(T); i0, i1 = tr.query(T, predicate="intersects"); s_ = (i0 < i1) & (L[f_[i0]] != L[f_[i1]]); i0, i1 = i0[s_], i1[s_]
            if len(i0):
                g_ = shapely.intersection(T[i0], T[i1]); ar = shapely.area(g_); m_ = shapely.get_coordinates(shapely.centroid(g_)); ok_ = len(m_) == len(g_); fr = np.stack([x, y, z]); up = lambda f__: (lambda nn, p0: p0[:, 2] - (nn[:, 0] * (m_[:, 0] - p0[:, 0]) + nn[:, 1] * (m_[:, 1] - p0[:, 1])) / nn[:, 2])(u[f__] @ fr.T, q[f__, 0] @ fr.T); s_ = (ar > 2e-8) & ((np.abs(up(f_[i0]) - up(f_[i1])) < 1e-5) if ok_ else True);      # no more than a hundredth of a millimetre apart
                [hits.setdefault(tuple(sorted((mats[K[f_[p]]], mats[K[f_[r_]]]))), {}).__setitem__((min(f_[p], f_[r_]), max(f_[p], f_[r_])), (h, q[f_[p]].mean(0))) for p, r_, h in zip(i0[s_], i1[s_], ar[s_])]
    if "-v" in sys.argv:                                                    # which parts: size of the box around each, and where
        lo, hi = np.full((nc, 3), 9e9), np.full((nc, 3), -9e9); np.minimum.at(lo, np.repeat(L, 3), q.reshape(-1, 3)); np.maximum.at(hi, np.repeat(L, 3), q.reshape(-1, 3)); say = lambda j: f"{mats[mat[j]]} {cnt[j]} tri {np.round((hi[j] - lo[j]) * 1000, 1).tolist()} mm at {np.round((hi[j] + lo[j]) / 2, 3).tolist()}"
        for j in np.flatnonzero(inside)[:14]: print("    inside out:", say(j), f"{vol[j] * 1e9:.2f} mm3")
        for (a_, b_), v in sorted(hits.items(), key=lambda x: -sum(h for h, _ in x[1].values())):
            pr = {}
            for (x_, y_), (h, p_) in v.items(): k_ = tuple(sorted((L[x_], L[y_]))); e_ = pr.setdefault(k_, [0, 0, p_, u[x_]]); e_[0] += h; e_[1] += 1
            for (j0, j1), (h, m_, p_, u_) in sorted(pr.items(), key=lambda x: -x[1][0])[:4]: print(f"    {h * 1e6:8.1f} mm2, {m_} pairs at {np.round(p_, 4).tolist()} facing {np.round(u_, 2).tolist()} ({len(pr)} such): {say(j0)} | {say(j1)}")
    print("  same plane, same way, overlapping: " + (", ".join(f"{a_}/{b_} {len(v)} pairs {sum(h for h, _ in v.values()) * 1e6:.1f} mm2 at {np.round(next(iter(v.values()))[1], 3).tolist()}" for (a_, b_), v in sorted(hits.items(), key=lambda x: -sum(h for h, _ in x[1].values()))[:12]) or "none"))
