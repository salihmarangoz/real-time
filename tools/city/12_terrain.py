"""terrain.rtm: land with streets, paving, green and still water as surfaces of their own, kerbs near the origin,
quay walls along the whole shore. Triangle id = type (9 asphalt, 10 paving, 11 green, 12 ground, 13 water, 4 quay)."""
import subprocess, sys, time
from ground import *
from shapely import STRtree
t0 = time.time()
def log(*a): print(f"[{time.time()-t0:5.0f}s]", *a, flush=True)
gr = Ground(); G = gr.G; R_NEAR = G["R_NEAR"]; EDGE = 45000.0; R_KERB = 900.0
rng = np.random.default_rng(7)

# --- constraint lines, coarser with distance
def ring_lod(c):
    """simplify a ring with a tolerance that follows the distance from the origin"""
    c = np.asarray(c)[:-1]; r = np.hypot(c[:, 0], c[:, 1])
    z = np.digitize(r, [3500, 9000, 18000, 30000]); tol = [.25, 1.5, 7, 25, 60]
    cut = np.flatnonzero(np.diff(z)) + 1
    if len(cut) == 0: return np.asarray(shapely.LineString(np.vstack([c, c[:1]])).simplify(tol[z[0]]).coords)
    c = np.roll(c, -cut[0], 0); z = np.roll(z, -cut[0]); cut = np.r_[0, np.flatnonzero(np.diff(z)) + 1, len(c)]
    out = []
    for a, b in zip(cut[:-1], cut[1:]):
        q = np.vstack([c[a:b + 1], c[:1]] if b == len(c) else [c[a:b + 1]])
        q = np.asarray(shapely.LineString(q).simplify(tol[z[a]]).coords) if len(q) > 1 else q
        out.append(q[:-1])
    out = np.vstack(out); return np.vstack([out, out[:1]])
P, E, nP = [], [], 0
def add_ring(c, seg=None):
    global nP
    c = np.asarray(c)
    if seg: c = np.asarray(shapely.segmentize(shapely.LineString(c), seg).coords)
    n = len(c) - 1
    if n < 3: return
    P.append(c[:-1]); i = np.arange(n) + nP; E.append(np.stack([i, np.roll(i, -1)], 1)); nP += n
frame = shapely.Point(0, 0).buffer(EDGE, 48)
land = G["land"].intersection(frame)
def rings(g):
    for p in shapely.get_parts(g):
        if p.geom_type == "Polygon": yield from (p.exterior, *p.interiors)
for r in rings(land):
    p = shapely.Polygon(r); d = np.hypot(*r.representative_point().coords[0])
    if p.area < (25 if d < 9000 else 4000 if d < 20000 else 60000): continue
    add_ring(ring_lod(r.coords))
nc = nP
for k, seg in (("asphalt", 14), ("paving", 14), ("green", 20), ("pond", 30)):
    for r in rings(G[k]):
        if shapely.Polygon(r).area > 6: add_ring(ring_lod(r.coords) if k == "pond" else r.coords, seg)
log("constraint vertices", nP, "coast", nc)
C = np.vstack(P); kd = cKDTree(C)

# --- free points: hexagonal grids, finer near the origin
lz = [(0, 700, 10), (700, 1700, 15), (1700, 3400, 24), (3400, 9000, 50), (9000, 16000, 85), (16000, 28000, 220), (28000, EDGE, 480)]
land_near = shapely.prepare(land)
for a, b, s in lz:
    n = int(b / s) + 2; i, j = np.meshgrid(np.arange(-n, n + 1), np.arange(-int(n * 1.16), int(n * 1.16) + 1))
    q = np.stack([(i + .5 * (j & 1)) * s, j * s * .866], -1).reshape(-1, 2) + rng.uniform(-.12, .12, (i.size, 2)) * s
    r = np.hypot(q[:, 0], q[:, 1]); q = q[(r >= a) & (r < b)]
    q = q[shapely.contains_xy(land, q[:, 0], q[:, 1])]
    d, _ = kd.query(q, distance_upper_bound=.35 * s, workers=12); q = q[np.isinf(d)]
    P.append(q); log(f"grid {s} m: {len(q)}")
V = np.vstack(P); E = np.vstack(E)
with open(f"{TMP}/cdt.in", "wb") as f:
    np.uint32(len(V)).tofile(f); V.astype(np.float64).tofile(f); np.uint32(len(E)).tofile(f); E.astype(np.uint32).tofile(f)
print(subprocess.run([f"{TMP}/cdt", f"{TMP}/cdt.in", f"{TMP}/cdt.out"], check=True, capture_output=True, text=True).stdout, flush=True)
with open(f"{TMP}/cdt.out", "rb") as f:
    n = np.fromfile(f, np.uint32, 1)[0]; V = np.fromfile(f, np.float64, 2 * n).reshape(-1, 2); m = np.fromfile(f, np.uint32, 1)[0]; T = np.fromfile(f, np.uint32, 3 * m).reshape(-1, 3).astype(np.int64)

# --- class of every triangle from its centroid
ctr = V[T].mean(1)
def tiles(g, s=400.0):
    """cut big polygons into tiles, so point queries are fast"""
    out = []
    for p in shapely.get_parts(g):
        if p.geom_type != "Polygon": continue
        x0, z0, x1, z1 = p.bounds
        if (x1 - x0) * (z1 - z0) < 4 * s * s: out.append(p); continue
        bx = [shapely.box(i * s, j * s, (i + 1) * s, (j + 1) * s) for i in range(int(x0 // s), int(x1 // s) + 1) for j in range(int(z0 // s), int(z1 // s) + 1)]
        c = shapely.intersection(p, np.array(bx)); out += [q for q in shapely.get_parts(c) if q.geom_type == "Polygon" and q.area > 0]
    return np.array(out)
def inside(g, pts, s=400.0):
    t = tiles(g, s); i, _ = STRtree(t).query(shapely.points(pts), predicate="within"); r = np.zeros(len(pts), bool); r[i] = True; return r
isl = inside(land, ctr, 3000.0)
T, ctr = T[isl], ctr[isl]; log("land triangles", len(T))
typ = np.full(len(T), T_GROUND, np.uint32); rr = np.hypot(ctr[:, 0], ctr[:, 1]); nr = np.flatnonzero(rr < R_NEAR + 200)
typ[rr < 450] = T_PAVING; typ[nr[inside(shapely.union(G["asphalt"], G["paving"]).buffer(6, quad_segs=1, join_style="mitre"), ctr[nr])]] = T_PAVING      # beside the streets everything is paved
for k, ty in (("green", T_GREEN), ("paving", T_PAVING), ("asphalt", T_ASPHALT)):
    typ[nr[inside(G[k], ctr[nr])]] = ty
import duckdb, cv2                                                           # further out: woods and grass from the land cover, drawn on a 10 m grid
con = duckdb.connect(); con.execute("LOAD spatial"); fr = np.flatnonzero(rr >= R_NEAR + 200); n10 = 9201; lcv = np.zeros((n10, n10), np.uint8)
for sub, ty in (("'grass','crop','shrub','wetland'", T_GREEN), ("'forest','mangrove'", T_FOLIAGE)):
    q = [shapely.from_wkb(bytes(r[0])) for r in con.execute(f"SELECT ST_AsWKB(geometry) FROM '{TMP}/overture/land_cover.parquet' WHERE subtype IN ({sub})").fetchall()]
    for p in shapely.get_parts(geom_to_local(np.array(q))):
        if p.geom_type == "Polygon": cv2.fillPoly(lcv, [np.round((np.asarray(r.coords) + 46000) / 10).astype(np.int32) for r in (p.exterior, *p.interiors)], int(ty))
v_ = lcv[np.clip(((ctr[fr, 1] + 46000) / 10).astype(int), 0, n10 - 1), np.clip(((ctr[fr, 0] + 46000) / 10).astype(int), 0, n10 - 1)]; typ[fr[v_ > 0]] = v_[v_ > 0]
pi = inside(G["pond"], ctr, 3000.0); typ[pi] = 13

# --- heights; ponds are level
y = gr.h(V[:, 0], V[:, 1]); off = np.zeros((len(V), 0))
ponds = [p for p in shapely.get_parts(G["pond"]) if p.geom_type == "Polygon"]; pt = STRtree(ponds)
wet = np.unique(T[pi]); a, b = pt.query(shapely.points(V[wet]).astype(object), predicate="dwithin", distance=.5)
lev = {}
for q, k in zip(wet[a], b):
    if k not in lev: c = np.asarray(ponds[k].exterior.coords); lev[k] = np.percentile(gr.h(c[:, 0], c[:, 1]), 15)
    y[q] = lev[k]
N = gr.normal(V[:, 0], V[:, 1])
# offset of a class at a vertex: asphalt lies lower by a kerb near the origin, water under its bank
kerb = .14 * np.clip((R_KERB - np.hypot(V[:, 0], V[:, 1])) / 250, 0, 1)
def dy(ty, v): return np.where(ty == T_ASPHALT, -kerb[v], np.where(ty == 13, -.35, 0.0))
key = np.where(typ == T_ASPHALT, 1, np.where(typ == 13, 2, 0))
lo = dy(typ[:, None], T); klass = np.where(lo != 0, key[:, None], 0)          # vertices are split where classes differ in height
uk, inv = np.unique(T * 4 + klass, return_inverse=True); vi, kc = uk // 4, uk % 4
pos = np.stack([V[vi, 0], y[vi] + np.where(kc == 1, -kerb[vi], np.where(kc == 2, -.35, 0)), V[vi, 1]], 1)
nrm = N[vi].copy(); nrm[kc == 2] = [0, 1, 0]; uv = V[vi].copy(); idx = inv.reshape(-1, 3)
# counter-clockwise from above: y is up and z points south
p = pos[idx]; f = np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0])[:, 1] < 0; idx[f] = idx[f][:, ::-1]
# --- vertical faces: kerbs, banks, quays
Tw = np.where(f[:, None], T[:, ::-1], T); kw = np.where(f[:, None], klass[:, ::-1], klass)
ea = Tw.ravel(); eb = np.roll(Tw, -1, 1).ravel(); ka = kw.ravel(); kb = np.roll(kw, -1, 1).ravel(); et = np.repeat(np.arange(len(T)), 3)
h = ea * len(V) + eb; rev = eb * len(V) + ea; o = np.argsort(h); j = np.searchsorted(h[o], rev); j[j == len(h)] = 0
twin = np.where(h[o][j] == rev, o[j], -1)
ya = pos[idx].reshape(-1, 3)[:, 1]; yb = np.roll(pos[idx][..., 1], -1, 1).ravel()
quad = []
s = twin >= 0; ta, tb = np.full(len(h), -3.0), np.full(len(h), -3.0)
ta[s] = yb[twin[s]]; tb[s] = ya[twin[s]]                                       # heights on the other side
onframe = np.hypot(V[ea, 0], V[ea, 1]) > EDGE - 30
step = ((ya - ta > .02) | (yb - tb > .02)) & ~onframe
e = np.flatnonzero(step); A, B = V[ea[e]], V[eb[e]]
L_ = np.hypot(*(B - A).T); nn = np.stack([(B - A)[:, 1], np.zeros(len(e)), -(B - A)[:, 0]], 1) / np.maximum(L_, 1e-6)[:, None]
q = np.stack([np.stack([A[:, 0], ya[e], A[:, 1]], 1), np.stack([B[:, 0], yb[e], B[:, 1]], 1), np.stack([B[:, 0], tb[e], B[:, 1]], 1), np.stack([A[:, 0], ta[e], A[:, 1]], 1)], 1)
# outward normal: away from the triangle the edge belongs to
c3 = V[T[et[e]]].mean(1); sgn = np.sign(((A - c3) * nn[:, [0, 2]]).sum(1)); nn *= sgn[:, None]
quv = np.stack([np.stack([0 * L_, ya[e]], 1), np.stack([L_, yb[e]], 1), np.stack([L_, tb[e]], 1), np.stack([0 * L_, ta[e]], 1)], 1)
b0 = len(pos) + 4 * np.arange(len(e))[:, None]
qi = np.concatenate([b0 + [0, 1, 2], b0 + [0, 2, 3]])
qt = np.where(twin[e] < 0, T_STONE, np.where(typ[et[e]] == T_GREEN, T_STONE, T_PAVING)).astype(np.uint32)
pos = np.vstack([pos, q.reshape(-1, 3)]); nrm = np.vstack([nrm, np.repeat(nn, 4, 0)]); uv = np.vstack([uv, quv.reshape(-1, 2)])
idx = np.vstack([idx, qi]); tid = np.concatenate([typ, qt, qt])
# winding of the vertical faces follows their normal
p = pos[idx]; f = (np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]) * nrm[idx[:, 0]]).sum(1) < 0; idx[f] = idx[f][:, ::-1]
write_rtm(f"{OUT}/terrain.rtm", pos, idx, nrm, uv, tid)
log("terrain.rtm", len(pos), "vertices", len(idx), "triangles", {int(k): int(v) for k, v in zip(*np.unique(tid & 15, return_counts=True))}, "y", pos[:, 1].min(), pos[:, 1].max())
