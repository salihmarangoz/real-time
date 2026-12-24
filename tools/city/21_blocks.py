"""Beyond 8.6 km: neighbouring houses melt into blocks with their mean height, towers stay single."""
import pickle, shapely, time
from shapely import STRtree
from ground import *
t0 = time.time()
g, area, H, f, cx, cz = pickle.load(open(f"{TMP}/far.pkl", "rb")); gr = Ground()
tall = f >= 12; out = []
def simp(p, t):
    q = p.simplify(t); return q if q.geom_type == "Polygon" and q.is_valid and q.area > 0 else p.minimum_rotated_rectangle
for p, h in zip(g[tall], H[tall]):
    for q in shapely.get_parts(p):
        if q.geom_type == "Polygon" and q.area > 60: out.append((simp(shapely.Polygon(q.exterior), 1.5), h))
print("towers", len(out)); ix = np.flatnonzero(~tall)
key = (np.floor(cx / 1500).astype(int) * 1000 + np.floor(cz / 1500).astype(int))[ix]
for k in np.unique(key):                                       # tile by tile, so the unions stay small
    j = ix[key == k]; b = shapely.buffer(g[j], 5.0, quad_segs=1, join_style="mitre", mitre_limit=2)
    u = shapely.buffer(shapely.union_all(b), -4.0, quad_segs=1, join_style="mitre", mitre_limit=2)
    ps = [p for p in shapely.get_parts(u) if p.geom_type == "Polygon" and p.area > 260]
    if not ps: continue
    a, c = STRtree(ps).query(shapely.points(cx[j], cz[j]), predicate="within"); w = np.bincount(c, area[j][a], len(ps)); v = np.bincount(c, (area[j] * H[j])[a], len(ps))
    for p, w_, v_ in zip(ps, w, v):
        if w_ <= 0: continue
        q = simp(shapely.Polygon(p.exterior, [r for r in p.interiors if shapely.Polygon(r).area > 2500]), 11.0 + p.area ** .5 * .09); out.append((q, v_ / w_))
print("blocks", len(out), "vertices", sum(shapely.get_num_coordinates(p) for p, _ in out), round(time.time() - t0), "s")
# --- mesh: walls with the same window cells as the other buildings, flat roofs
import mapbox_earcut as earcut
n0 = int(np.load(f"{TMP}/bld_info.npz")["num"].max()) + 1; P, N, U, I, T = [], [], [], [], []; nv = 0; ctr = np.array([p.representative_point().coords[0] for p, _ in out]); gy = gr.h(ctr[:, 0], ctr[:, 1])
for k, ((p, h), y) in enumerate(zip(out, gy)):
    rings = [np.asarray(r.coords)[:-1] for r in (shapely.geometry.polygon.orient(p).exterior, *shapely.geometry.polygon.orient(p).interiors)]; fl = max(1, round(h / 3.15)); ext = np.vstack(rings); lo = y - 6 - .04 * p.area ** .5
    for r in rings:
        a, b = r, np.roll(r, -1, 0); d = b - a; L = np.maximum(np.hypot(*d.T), 1e-6); n = len(r); nb = np.maximum(1, np.round(L / 2.7)) * 2.5; v0 = (lo - y) / h * 3 * fl
        P.append(np.stack([np.stack([a[:, 0], np.full(n, lo), a[:, 1]], 1), np.stack([b[:, 0], np.full(n, lo), b[:, 1]], 1), np.stack([b[:, 0], np.full(n, y + h), b[:, 1]], 1), np.stack([a[:, 0], np.full(n, y + h), a[:, 1]], 1)], 1).reshape(-1, 3))
        N.append(np.repeat(np.stack([d[:, 1] / L, 0 * L, -d[:, 0] / L], 1), 4, 0)); U.append(np.stack([np.stack([0 * L, 0 * L + v0], 1), np.stack([nb, 0 * L + v0], 1), np.stack([nb, 0 * L + 3 * fl], 1), np.stack([0 * L, 0 * L + 3 * fl], 1)], 1).reshape(-1, 2))
        j = nv + 4 * np.arange(n)[:, None]; I.append(np.concatenate([j + [0, 2, 1], j + [0, 3, 2]])); T.append(np.full(2 * n, (n0 + k) << 4 | T_WALL)); nv += 4 * n
    t = np.asarray(earcut.triangulate_float64(ext, np.cumsum([len(r) for r in rings]).astype(np.uint32))).reshape(-1, 3).astype(np.int64); q = ext[t]; c = (q[:, 1, 0] - q[:, 0, 0]) * (q[:, 2, 1] - q[:, 0, 1]) - (q[:, 1, 1] - q[:, 0, 1]) * (q[:, 2, 0] - q[:, 0, 0]); t[c > 0] = t[c > 0][:, ::-1]
    P.append(np.stack([ext[:, 0], np.full(len(ext), y + h), ext[:, 1]], 1)); N.append(np.tile([0, 1, 0], (len(ext), 1))); U.append(ext); I.append(t + nv); T.append(np.full(len(t), (n0 + k) << 4 | T_FLAT)); nv += len(ext)
P, N, U, I = map(np.vstack, (P, N, U, I)); q = P[I]; f = (np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]) * N[I[:, 0]]).sum(1) < 0; I[f] = I[f][:, ::-1]
write_rtm(f"{OUT}/buildings_far.rtm", P, I, N, U, np.concatenate(T)); print("buildings_far.rtm", len(P), "vertices", len(I), "triangles, flipped", f.sum())
