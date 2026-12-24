"""trees.bin: every tree as float32 x, y, z, height, crown radius, yaw, kind (0 broad, 1 pine, 2 cypress), tint 0..1; sorted by distance from the origin.
tree_broad / pine / cypress.rtm: models 1 m high, foot at 0, crown radius RAD, for instancing: scale (radius / RAD, height, radius / RAD), turn by yaw.
The same with _1 (from about 250 m on) and _2 (from 1200 m on) are lighter. No tree is baked into another file.
Trees stand where OSM has them: single trees, rows, parks, cemeteries, woods; the rest in yards and along streets."""
import pickle, cv2
from ground import *
from sites import CLEAR_IDS, MOSQUES, TREES
from scipy.ndimage import distance_transform_edt
rng = np.random.default_rng(21); gr = Ground(); O = pickle.load(open(f"{TMP}/osm.pkl", "rb")); R = 4000; BROAD, PINE, CYPRESS = 0, 1, 2; RAD = {BROAD: .36, PINE: .26, CYPRESS: .11}; NAME = ("broad", "pine", "cypress"); T_BARK = T_GROUND

# ---- models
unit = lambda v: v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)
def ico(sub):
    p = (1 + 5 ** .5) / 2; v = unit(np.array([(-1, p, 0), (1, p, 0), (-1, -p, 0), (1, -p, 0), (0, -1, p), (0, 1, p), (0, -1, -p), (0, 1, -p), (p, 0, -1), (p, 0, 1), (-p, 0, -1), (-p, 0, 1)], float)); f = np.array([(0, 11, 5), (0, 5, 1), (0, 1, 7), (0, 7, 10), (0, 10, 11), (1, 5, 9), (5, 11, 4), (11, 10, 2), (10, 7, 6), (7, 1, 8), (3, 9, 4), (3, 4, 2), (3, 2, 6), (3, 6, 8), (3, 8, 9), (4, 9, 5), (2, 4, 11), (6, 2, 10), (8, 6, 7), (9, 8, 1)])
    for _ in range(sub): m = unit(np.concatenate([(v[f[:, a]] + v[f[:, b]]) / 2 for a, b in ((0, 1), (1, 2), (2, 0))])); k = len(f); i = np.arange(k) + len(v); a, b, c = i, i + k, i + 2 * k; v = np.vstack([v, m]); f = np.concatenate([np.stack(x, 1) for x in ((f[:, 0], a, c), (f[:, 1], b, a), (f[:, 2], c, b), (a, b, c))])
    u, inv = np.unique(v.round(6), axis=0, return_inverse=True); return u, inv.reshape(-1)[f]
ICO = [ico(0), ico(1), ico(2)]
class Model:
    def __init__(s, seed): s.g = np.random.default_rng(seed); s.P, s.N, s.I, s.T, s.n = [], [], [], [], 0
    def put(s, p, n, i, t): s.P.append(p); s.N.append(n); s.I.append(i + s.n); s.T.append(np.full(len(i), t, np.uint32)); s.n += len(p)
    def branch(s, p, r, k):
        """tapered tube through the points p with radii r"""
        p = np.asarray(p, float); d = unit(np.gradient(p, axis=0)); ref = np.array([.31, .2, .93]); a = unit(np.cross(d, ref)); b = np.cross(d, a); w = np.arange(k) * 2 * np.pi / k; n = np.cos(w)[None, :, None] * a[:, None] + np.sin(w)[None, :, None] * b[:, None]; v = p[:, None] + n * np.asarray(r)[:, None, None]; m = len(p); j = np.arange(k); q = np.concatenate([np.concatenate([np.stack([j, k + j, k + (j + 1) % k], 1), np.stack([j, k + (j + 1) % k, (j + 1) % k], 1)]) + i * k for i in range(m - 1)]); s.put(v.reshape(-1, 3), n.reshape(-1, 3), q, T_BARK)
    def limb(s, a, b, r0, r1, k=5, m=5, sag=.10):
        """a curved branch from a up to b"""
        t = np.linspace(0, 1, m)[:, None]; a, b = np.asarray(a, float), np.asarray(b, float); L = np.linalg.norm(b - a); s.branch(a + (b - a) * t + np.array([0, -1, 0]) * sag * L * 4 * t * (1 - t) + s.g.normal(0, .02 * L, (m, 3)) * t * (1 - t) * 4, r0 + (r1 - r0) * t[:, 0], k)
    def blob(s, c, r, sub, rough=.14):
        v, f = ICO[sub]; m = v * (1 + s.g.uniform(-rough, rough, len(v)))[:, None]; s.put(np.asarray(c) + m * r, v, f, T_FOLIAGE)
    def sprays(s, c, out, L, W, up=0., spread=.6, fold=.3):
        """leaf sprays: two triangles folded along the rib; out: direction out of the crown, it bends the normals"""
        g, n = s.g, len(c); nn = unit(out + g.normal(0, spread, (n, 3))); t = g.normal(size=(n, 3)) + np.array([0, up, 0]); t = unit(t - nn * (t * nn).sum(1, keepdims=True)); b = np.cross(nn, t); l = L * g.uniform(.65, 1.4, (n, 1)) / 2; w = W * g.uniform(.7, 1.35, (n, 1)) / 2
        v = np.stack([c - t * l, c + b * w + nn * fold * w - t * l * .15, c + t * l, c - b * w + nn * fold * w - t * l * .15], 1); sn = unit(out + .4 * nn + np.array([0, .2, 0])); i = np.arange(n)[:, None] * 4; s.put(v.reshape(-1, 3), np.repeat(sn, 4, 0), np.concatenate([i + [0, 1, 2], i + [0, 2, 3]]), T_FOLIAGE)
    def crown(s, C, S, n, mid, L, W, **kw):
        """n sprays on and just under the surface of the blobs (centres C, half axes S), none deep inside another blob"""
        g = s.g; w = (S[:, 0] * S[:, 1]); j = g.choice(len(C), int(n * 1.7), p=w / w.sum()); d = unit(g.normal(size=(len(j), 3))); p = C[j] + d * S[j] * (1.06 - .42 * g.random(len(j)) ** 1.6)[:, None]; q = np.sqrt((((p[:, None] - C[None]) / S[None]) ** 2).sum(2)); q[np.arange(len(j)), j] = 9; ok = np.flatnonzero(q.min(1) > .62)[:n]; p, d = p[ok], d[ok]; s.sprays(p, unit(d * .7 + unit(p - mid) * .8), L, W, **kw)
    def done(s, rad):
        P, N, I, T = np.vstack(s.P), unit(np.vstack(s.N)), np.vstack(s.I), np.concatenate(s.T); f = np.unique(I[T == T_FOLIAGE]); k = rad / np.percentile(np.hypot(P[f, 0], P[f, 2]), 97); P[:, [0, 2]] *= k; P[:, 1] /= P[f, 1].max(); q = P[I]; fl = (np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]) * N[I].sum(1)).sum(1) < 0; I[fl] = I[fl][:, ::-1]; return P, N, I, T
def broad(lod, seed):
    """plane, lime or chestnut: a short trunk, five or six rising limbs, a crown of clumps"""
    m = Model(seed); g = m.g; n = 17; a = np.arange(n) * 2.39996 + g.uniform(0, 6); h = 1 - 2 * (np.arange(n) + .5) / n; q = np.sqrt(1 - h * h); C = np.stack([np.cos(a) * q * .245, .655 + h * .20, np.sin(a) * q * .245], 1) + g.normal(0, .022, (n, 3)); C = np.vstack([C, [[0, .64, 0], [.04, .80, -.03]]]); C[:, 1] = np.maximum(C[:, 1], .43); r = g.uniform(.085, .135, len(C)); r[-2:] = .17, .12; S = np.stack([r, r * .86, r], 1); mid = np.array([0, .58, 0]); fork = np.array([.012, .27, -.008])
    if lod == 2: [m.blob(c, s, 0, .2) for c, s in ((np.array([0, .63, 0]), np.array([.33, .30, .33])), (np.array([.10, .80, .06]), np.array([.20, .18, .20])), (np.array([-.12, .56, -.13]), np.array([.22, .17, .22])))]; m.branch([[0, -.02, 0], [0, .42, 0]], [.026, .018], 3); return m.done(RAD[BROAD])
    m.branch([[0, -.03, 0], [.002, .02, 0], [.006, .12, -.004], fork, [.008, .40, 0], [.02, .52, .01], [.01, .66, 0]], [.040, .026, .021, .019, .011, .006, .001], 10 if lod == 0 else 4)
    if lod == 1: [m.blob(c, s * .80, 0) for c, s in zip(C, S)]; m.crown(C, S, 700, mid, .085, .050); return m.done(RAD[BROAD])
    main = g.permutation(n)[:7]
    for i in range(len(C)):
        if i in main: m.limb(fork + [0, g.uniform(-.02, .08), 0], C[i] - [0, S[i, 1] * .2, 0], .0105, .003, 6, 6)
        else: j = main[np.argmin(np.linalg.norm(C[main] - C[i], axis=1))]; m.limb(fork + (C[j] - fork) * g.uniform(.45, .7), C[i], .006, .002, 5, 4, .05)
        for _ in range(4): d = unit(g.normal(size=3) + [0, .3, 0]); m.limb(C[i] - d * S[i] * .1, C[i] + d * S[i] * .85, .0024, .0008, 3, 3, 0)
    [m.blob(c, s * .50, 1, .25) for c, s in zip(C, S)]; m.crown(C, S, 22000, mid, .0220, .0135); return m.done(RAD[BROAD])
def pine(lod, seed):
    """the umbrella pine of the Bosphorus: a long bare trunk, limbs like the ribs of an umbrella, a flat dense crown"""
    m = Model(seed); g = m.g; n = 22; q = np.sqrt((np.arange(n) + .5) / n); a = np.arange(n) * 2.39996 + 1; C = np.stack([np.cos(a) * q * .205, .885 - .13 * q ** 2.4 + g.normal(0, .012, n), np.sin(a) * q * .205], 1) + np.array([.035, 0, .01]); r = g.uniform(.052, .074, n); S = np.stack([r, r * .66, r], 1); mid = np.array([.035, .70, .01]); top = np.array([.03, .60, .01])
    if lod == 2: m.blob([.035, .85, .01], np.array([.25, .125, .25]), 0, .15); m.blob([.09, .90, -.05], np.array([.14, .09, .14]), 0, .15); m.branch([[0, -.02, 0], [.03, .8, .01]], [.021, .013], 3); return m.done(RAD[PINE])
    m.branch([[0, -.03, 0], [0, .02, 0], [.012, .25, .006], [.02, .45, .01], top, [.034, .72, .01], [.036, .86, .01]], [.030, .0215, .0185, .017, .015, .008, .001], 9 if lod == 0 else 4)
    if lod == 1: [m.blob(c, s * .85, 0) for c, s in zip(C, S)]; m.crown(C, S, 650, mid, .062, .020, up=.7); return m.done(RAD[PINE])
    for i in range(n): m.limb(top + [0, g.uniform(-.06, .10), 0], C[i] - [0, S[i, 1] * .5, 0], .0075 if i % 3 == 0 else .0045, .0022, 5, 6, .12)
    [m.blob(c, s * .74, 1, .22) for c, s in zip(C, S)]; m.crown(C, S, 20000, mid, .0185, .0056, up=.9, spread=.9); return m.done(RAD[PINE])
def cypress(lod, seed):
    """the cemetery cypress: a spindle of upright sprays"""
    m = Model(seed); g = m.g; prof = lambda y: .11 * (np.clip((y - .035) / .965, 0, 1) ** .42 * np.clip(1.004 - (y - .035) / .965, 0, 1) ** .60) / .490; lump = lambda a, y: 1 + .10 * np.sin(3 * a + 14 * y) + .07 * np.sin(7 * a - 31 * y + 1) + .05 * np.sin(2 * a + 60 * y); K, ys = ((14, np.linspace(.04, .985, 26)), (7, np.linspace(.04, .98, 9)), (5, np.array([.04, .2, .5, .8, .98])))[lod]; w = np.arange(K) * 2 * np.pi / K
    A, Y = np.meshgrid(w, ys); rr = prof(Y) * lump(A, Y) * (.80 if lod < 2 else 1); V = np.stack([rr * np.cos(A), Y, rr * np.sin(A)], -1).reshape(-1, 3); nn = np.stack([np.cos(A), 0 * A + .2, np.sin(A)], -1).reshape(-1, 3); j = np.arange(K); q = np.concatenate([np.concatenate([np.stack([j, K + j, K + (j + 1) % K], 1), np.stack([j, K + (j + 1) % K, (j + 1) % K], 1)]) + i * K for i in range(len(ys) - 1)]); m.put(V, nn, q, T_FOLIAGE); tip = len(ys) - 1; m.put(np.vstack([V[tip * K:], [[0, 1, 0]]]), np.vstack([nn[tip * K:], [[0, 1, 0]]]), np.stack([j, np.full(K, K), (j + 1) % K], 1), T_FOLIAGE); m.branch([[0, -.02, 0], [0, .08, 0]], [.016, .012], 6 if lod == 0 else 3)
    if lod < 2: k = (13000, 420)[lod]; y = g.random(k * 3) * .97 + .035; y = y[g.random(len(y)) < prof(y) / .112][:k]; a = g.uniform(0, 2 * np.pi, len(y)); r = prof(y) * lump(a, y) * g.uniform(.80, 1.10, len(y)); c = np.stack([r * np.cos(a), y, r * np.sin(a)], 1); m.sprays(c, unit(np.stack([np.cos(a), np.full(len(y), .15), np.sin(a)], 1)), (.0300, .10)[lod], (.0095, .032)[lod], up=2.6, spread=.35)
    return m.done(RAD[CYPRESS])
for k, f in enumerate((broad, pine, cypress)):
    for lod in range(3): P, N, I, T = f(lod, 100 + k); write_rtm(f"{OUT}/tree_{NAME[k]}{('', '_1', '_2')[lod]}.rtm", P, I, N, P[:, [0, 1]], T); print(NAME[k], lod, len(I), "triangles", P.min(0).round(3), P.max(0).round(3))
if "models" in __import__("sys").argv: raise SystemExit

# ---- where they may stand: 1 m raster of what is built and paved
n = 2 * R; px = lambda c: np.round((np.asarray(c) + R) * 16).astype(np.int32); blk = np.zeros((n, n), np.uint8); lab = np.zeros((n, n), np.uint8)
def fill(m, g, v):
    for p in shapely.get_parts(g):
        if p.geom_type == "Polygon" and abs(p.bounds[0]) < 6000 and abs(p.bounds[1]) < 6000: cv2.fillPoly(m, [px(r.coords) for r in (p.exterior, *p.interiors)], v, cv2.LINE_8, 4)
near = lambda p: np.hypot(*p.representative_point().coords[0]) < R * 1.45
dens = {1: 9.5, 2: 6.6, 3: 7.4, 4: 8.6, 5: 13.5, 6: 13.0, 7: 17.0}                                          # mean spacing in metres by class
cls = lambda t: 2 if t.get("natural") == "wood" or t.get("landuse") == "forest" else 3 if t.get("landuse") == "cemetery" or t.get("amenity") == "grave_yard" else 1 if t.get("leisure") == "park" else 4 if t.get("leisure") == "garden" else 6 if t.get("landuse") == "religious" else 5 if t.get("landuse") == "grass" or t.get("natural") in ("scrub", "grassland") else 0
fill(lab, gr.G["land"], 7); A = [(p, cls(t), i) for p, t, i in O["area"]]
for k in (6, 5, 1, 4, 3, 2): [fill(lab, p, k) for p, c, i in A if c == k and near(p)]
pal = [p for p, c, i in A if i == 335415778]; [fill(lab, p, 1) for p in pal]
B = pickle.load(open(f"{TMP}/bld_polys.pkl", "rb")); H = pickle.load(open(f"{TMP}/historic.pkl", "rb")); M = pickle.load(open(f"{TMP}/mosques.pkl", "rb"))
for p in B: fill(blk, p, 1)
for r in H + M: fill(blk, r[0], 1)
for p, t, i in O["area"]:
    if (i in CLEAR_IDS and i != 303807317) or i in MOSQUES or i == 303807317 or t.get("leisure") in ("pitch", "swimming_pool"): fill(blk, p, 1)
bd = distance_transform_edt(blk == 0).astype(np.float32); pv = blk.copy(); [fill(pv, gr.G[k], 1) for k in ("asphalt", "pond")]; wd = distance_transform_edt(pv == 0).astype(np.float32); pg = np.zeros_like(blk); fill(pg, gr.G["paving"], 1)
at = lambda m, q: m[np.clip((q[:, 1] + R).astype(int), 0, n - 1), np.clip((q[:, 0] + R).astype(int), 0, n - 1)]

# ---- positions: x, z, class
Q = []
tn = np.array([p.coords[0] if hasattr(p, "coords") else p for p, t, i in O["node"] if t.get("natural") == "tree"], float); Q.append(np.c_[tn, np.full(len(tn), 11.)])
for p, t, i in O["line"]:
    if t.get("natural") == "tree_row": k = max(2, int(p.length / 7.5)); Q.append(np.c_[np.array([p.interpolate(s / (k - 1), normalized=True).coords[0] for s in range(k)]), np.full(k, 12.)])
for ln, w, c, t, br in gr.G["streets"]:                                                                              # street trees, in stretches
    if br or c not in ("primary", "secondary", "tertiary") or not near(ln) or ln.length < 40: continue
    s = np.arange(6, ln.length - 6, 11.0); u = np.array([ln.interpolate(x).coords[0] for x in s]); v = np.array([ln.interpolate(x + .5).coords[0] for x in s]) - u; v /= np.maximum(np.hypot(*v.T), 1e-6)[:, None]; k = np.sin(s / 90 + u[:, 0] / 210) + np.cos(u[:, 1] / 170) > .75; sd = rng.choice([-1, 1]); Q.append(np.c_[u + np.stack([v[:, 1], -v[:, 0]], 1) * sd * (w / 2 + 1.3), np.full(len(u), 13.)][k])
for c, s in dens.items():
    m = int(R / s) + 1; i, j = np.meshgrid(np.arange(-m, m), np.arange(-m, m)); q = np.stack([(i + .5 * (j & 1)) * s, j * s * .9], -1).reshape(-1, 2) + rng.uniform(-.42, .42, (i.size, 2)) * s; q = q[np.abs(q).max(1) < R - 2]; q = q[at(lab, q) == c]
    if c == 7: q = q[(rng.random(len(q)) < .5) & (at(bd, q) < 16)]                                                   # yards
    if c in (1, 5, 6): q = q[(np.sin(q[:, 0] / 37) + np.sin(q[:, 1] / 29 + 1) + rng.normal(0, .8, len(q))) > (-.5 if c == 1 else .2)]   # clumps and clearings
    Q.append(np.c_[q, np.full(len(q), float(c))])
Q.append(np.c_[np.array(TREES, float) + rng.normal(0, .8, (len(TREES), 2)), np.full(len(TREES), 11.)])
Q = np.vstack(Q); q = Q[:, :2]; c = Q[:, 2]; r = np.hypot(*q.T); far = np.abs(q).max(1) >= R - 2; ok = far | ((at(bd, q) > np.where(c > 10, 1.0, 2.6)) & (at(wd, q) > np.where(c > 10, .6, 1.3)) & ((at(pg, q) == 0) | (c > 10) | (rng.random(len(q)) < .08))); ok &= r < 9000
# the clear squares in front of the great mosques, and Hagia Sophia's own yard
for x, z, rr in ((-160, 215, 42), (-225, 300, 30), (30, 95, 34)): ok &= (np.hypot(q[:, 0] - x, q[:, 1] - z) > rr) | (c > 10)
Q = Q[ok]; Q = Q[np.argsort(np.where(Q[:, 2] > 10, 0, 1), kind="stable")]; kd = cKDTree(Q[:, :2]); drop = np.zeros(len(Q), bool)
for a, b in kd.query_pairs(3.2, output_type="ndarray"): drop[max(a, b)] = True
Q = Q[~drop]; q, c = Q[:, :2], Q[:, 2].astype(int); r = np.hypot(*q.T); land = shapely.contains_xy(gr.G["land"], q[:, 0], q[:, 1]); q, c, r = q[land], c[land], r[land]; N_ = len(q)
u = rng.random(N_); pk = {1: (.56, .28), 2: (.66, .32), 3: (.12, .14), 4: (.55, .18), 5: (.62, .22), 6: (.45, .10), 7: (.82, .08), 11: (.74, .16), 12: (.86, .06), 13: (.97, .02)}; pb = np.array([pk[k][0] for k in c]); pp = np.array([pk[k][1] for k in c]); kind = np.where(u < pb, BROAD, np.where(u < pb + pp, PINE, CYPRESS))
h = np.where(kind == BROAD, rng.lognormal(2.32, .28, N_), np.where(kind == PINE, rng.lognormal(2.42, .24, N_), rng.lognormal(2.40, .22, N_))); h *= np.where(c == 7, .62, np.where(c == 13, .72, np.where(c == 12, .85, 1.))); h = np.clip(h, 3.2, 22); room = np.where(r < R - 3, at(bd, np.clip(q, -R + 3, R - 3)), 20); rc = np.array([RAD[k] for k in kind]) * h; s = np.minimum(1, (room + .8) / rc); h = np.where(kind == BROAD, h * np.maximum(.45, s), h); rc = np.minimum(rc, room + .8)
y = gr.h(q[:, 0], q[:, 1]) - .1; yaw = rng.uniform(0, 2 * np.pi, N_); tint = rng.random(N_); o = np.argsort(r); q, c, r, kind, h, rc, y, yaw, tint = (a[o] for a in (q, c, r, kind, h, rc, y, yaw, tint))
save(f"{OUT}/trees.bin", np.stack([q[:, 0], y, q[:, 1], h, rc, yaw, kind, tint], 1)); print("trees", N_, "by distance", np.histogram(r, [0, 260, 500, 1000, 2000, 4000, 9000])[0], "kinds", np.bincount(kind))
