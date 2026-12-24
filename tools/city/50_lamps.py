"""lamps.bin, floods.bin, traffic.bin, street.rtm (lamp posts near the origin).
lamps:   float32 x y z  r g b  strength        point light; intensity = colour * strength (kcd, linear sRGB), sorted by distance from the origin
floods:  float32 x y z  dx dy dz  r g b  strength  cosInner cosOuter; in groups by place, listed in meta.json
traffic: float32 x y z  dirx dirz  speed        cars on the main roads (y = road, speed in m/s)"""
import pickle, json
from ground import *
from geo import Geo, arr
from scipy.sparse.csgraph import connected_components
rng = np.random.default_rng(31); gr = Ground(); S = gr.G["streets"]; land = gr.G["land"]; shapely.prepare(land)
SODIUM, WARM, NEUTRAL, COOL = (1.0, .36, .07), (1.0, .64, .34), (1.0, .82, .62), (.92, .96, 1.0); lum = lambda c: np.asarray(c) @ (.2126, .7152, .0722)
# class: spacing, height, luminous intensity in kcd, share of LED, probability of a lamp
C = {"motorway": (36, 12, 9, .5, 1), "trunk": (36, 12, 9, .5, 1), "primary": (31, 10, 6.5, .42, 1), "secondary": (30, 9.5, 5, .34, 1), "tertiary": (29, 9, 3.6, .25, .97), "residential": (29, 7.4, 2.5, .15, .93), "unclassified": (32, 7.6, 2.5, .15, .85), "living_street": (27, 6.4, 2.0, .3, .95), "service": (44, 6.4, 1.6, .3, .5), "pedestrian": (21, 4.4, .85, .55, .95), "footway": (27, 4.2, .6, .5, .5), "steps": (14, 5, .8, .3, .8), "busway": (36, 10, 5, .6, .7)}
cl = np.array([s[2].replace("_link", "") for s in S], object); L = np.array([s[0] for s in S]); w = np.array([s[1] for s in S], float); br = np.array([s[4] for s in S]); mid = shapely.line_interpolate_point(L, .5, normalized=True); r = np.hypot(shapely.get_x(mid), shapely.get_y(mid)); ln = shapely.length(L); one = np.array([s[3].get("oneway") == "yes" for s in S])
def noise(x, z, s): return .5 + .25 * (np.sin(x / s + 1.7 * np.sin(z / s * .7)) + np.sin(z / s * 1.13 + 2.1 * np.sin(x / s * .53 + 1)))
out, posts = [], []
for k, (sp, h, I, led, pr) in C.items():
    for a, b, f, g in ((0, 3400, 1, 1), (3400, 9000, 1.35, 1.3), (9000, 16000, 2.4, 2.2), (16000, 34000, 5.5, 4.6)):                    # further out: fewer, stronger
        if a >= 3400 and k in ("footway", "steps", "service", "pedestrian"): continue
        m = np.flatnonzero((cl == k) & (r >= a) & (r < b) & (ln > (8 if a < 9000 else 40))); st = sp * f
        if not len(m): continue
        n = np.floor(ln[m] / st + rng.uniform(.3, .7, len(m))).astype(int); n = np.where((n == 0) & (rng.random(len(m)) < ln[m] / st), 1, n); i = np.repeat(m, n); j = np.concatenate([np.arange(q) for q in n]) if n.sum() else np.zeros(0, int); s = (j + .5) * ln[i] / np.repeat(n, n) + rng.normal(0, .06 * st, len(i))
        p = shapely.get_coordinates(shapely.line_interpolate_point(L[i], s)); q = shapely.get_coordinates(shapely.line_interpolate_point(L[i], np.minimum(s + .8, ln[i]))); q0 = shapely.get_coordinates(shapely.line_interpolate_point(L[i], np.maximum(s - .8, 0))); t = q - q0; t /= np.maximum(np.hypot(*t.T), 1e-6)[:, None]; nn = np.stack([t[:, 1], -t[:, 0]], 1)
        side = np.where((w[i] > 8.5) & ~one[i], 1 - 2 * (j % 2), np.where(i % 2, 1, -1)); foot = p + nn * (side * (w[i] / 2 + .7))[:, None]; arm = min(1.8, h * .2); head = foot - nn * (side * (arm + .3))[:, None]
        keep = (rng.random(len(i)) < pr) & shapely.contains_xy(land, head[:, 0], head[:, 1]) & ~br[i]; z = noise(head[:, 0], head[:, 1], 420.0); isled = (rng.random(len(i)) * .55 + z * .75) > (1.12 - led * .95) ; u = rng.random(len(i)); col = np.where(isled[:, None], np.where((u < .45)[:, None], NEUTRAL, np.where((u < .8)[:, None], WARM, COOL)), np.asarray(SODIUM) * np.stack([np.ones(len(i)), rng.uniform(.88, 1.16, len(i)), rng.uniform(.6, 1.6, len(i))], 1))
        v = I * g * rng.uniform(.75, 1.2, len(i)) / lum(col); hh = h * rng.uniform(.95, 1.05, len(i)); out.append(np.c_[head, hh, col, v, foot, np.full(len(i), list(C).index(k))][keep]); print(k, a, keep.sum(), flush=True)
A = np.vstack(out)
# doubles where streets meet: the first (bigger) street keeps its lamp
o = np.lexsort((np.arange(len(A)),)); d = np.hypot(A[:, 0], A[:, 1]); tol = np.where(d < 3400, 9., np.where(d < 9000, 13., np.where(d < 16000, 30., 80.))); kd = cKDTree(A[:, :2]); drop = np.zeros(len(A), bool)
for rad, sel in ((9., d < 3400), (13., (d >= 3400) & (d < 9000)), (30., (d >= 9000) & (d < 16000)), (80., d >= 16000)):
    ix = np.flatnonzero(sel); pr = cKDTree(A[ix, :2]).query_pairs(rad, output_type="ndarray"); pr = np.sort(pr, 1)
    if len(pr): drop[ix[pr[:, 1]]] = True
A = A[~drop]; 
# not inside a house: such lamps hang over the middle of the lane instead
B = pickle.load(open(f"{TMP}/bld_polys.pkl", "rb")); tr = shapely.STRtree(B); d = np.hypot(A[:, 0], A[:, 1]); ix = np.flatnonzero(d < 8600); e, b = tr.query(shapely.points(A[ix, :2]), predicate="within"); hit = np.zeros(len(A), bool); hit[ix[e]] = True; e, b = tr.query(shapely.points(A[ix, 7:9]), predicate="within"); wall = np.zeros(len(A), bool); wall[ix[e]] = True
A = A[~hit]; wall = wall[~hit]; y = gr.h(A[:, 0], A[:, 1]); lamps = np.c_[A[:, 0], y + A[:, 2], A[:, 1], A[:, 3:6], A[:, 6]]
# lamps mapped one by one
lm = np.load(f"{TMP}/lm_lights.npz"); extra = [lm["lamps"].reshape(-1, 7)]
if os.path.exists(f"{TMP}/ship_lights.npy"): extra.append(np.load(f"{TMP}/ship_lights.npy").reshape(-1, 7))
allp = np.vstack([lamps, *extra]).astype(np.float32); src = np.r_[np.zeros(len(lamps), int), np.full(len(allp) - len(lamps), 1)]; o = np.argsort(np.hypot(allp[:, 0], allp[:, 2])); allp = allp[o]; save(f"{OUT}/lamps.bin", allp); F = lm["floods"].reshape(-1, 12); t = cKDTree(F[:, [0, 2]]); k = connected_components(t.sparse_distance_matrix(t, 60.0))[1]; k = np.unique(k, return_inverse=True)[1]; near_ = np.array([np.hypot(*F[k == j][:, [0, 2]].mean(0)) for j in range(k.max() + 1)]); o = np.lexsort((np.arange(len(F)), k, near_[k])); F, k = F[o], k[o]; save(f"{OUT}/floods.bin", F); c = np.flatnonzero(np.r_[True, np.diff(k) != 0]); groups = [dict(first=int(a), count=int(b - a), min=F[a:b, :3].min(0).astype(float).round(1).tolist(), max=F[a:b, :3].max(0).astype(float).round(1).tolist()) for a, b in zip(c, np.r_[c[1:], len(F)])]
D = np.hypot(allp[:, 0], allp[:, 2]); rings = {str(q): int((D < q).sum()) for q in (500, 1500, 3400, 9000, 16000, 34000)}; print("lamps", len(allp), rings, "floods", len(F), "in", len(groups), "groups"); json.dump(dict(count=len(allp), within=rings, floods=groups), open(f"{TMP}/lamps.json", "w"))

# --- lamp posts within 420 m, lanterns on the squares
G = Geo(); NUM = json.load(open(f"{OUT}/numbers.json")); top = max(v["num"] for v in NUM.values() if v["num"] < (1 << 20) + 5000)
def num(name, alb, emit=None):
    if name not in NUM: NUM[name] = dict(num=max(v["num"] for v in NUM.values()) + 1, albedo=alb)
    if emit: NUM[name]["emit"] = emit
    return NUM[name]["num"]
P0 = num("Lamp posts", (.10, .11, .11)); H = {n: num(f"Lamp head, {n}", (.8, .8, .8), [round(q * k_, 2) for q in c]) for n, c, k_ in (("sodium", SODIUM, 40), ("warm", WARM, 26), ("neutral", NEUTRAL, 22), ("cool", COOL, 20))}
near = np.flatnonzero(np.hypot(A[:, 0], A[:, 1]) < 420)
for i in near:
    a = A[i]; k = list(C)[int(a[9])]; c = min(H, key=lambda n: np.abs(np.array(dict(sodium=SODIUM, warm=WARM, neutral=NEUTRAL, cool=COOL)[n]) - a[3:6]).sum()); hx, hz, h, fx, fz = a[0], a[1], a[2], a[7], a[8]; yb = y[i]
    if k in ("pedestrian", "footway", "steps"):                                                                    # cast-iron lantern
        G.place(hx, hz, yb, 0); G.num = P0; G.lathe((0, 0), [(.16, -.2), (.16, .35), (.10, .5), (.06, .9), (.045, h - .55), (.09, h - .45), (.09, h - .38)], 8, 6); G.lathe((0, 0), [(.24, h + .20), (.05, h + .42), (.02, h + .55)], 6, 6); G.num = H[c]; G.lathe((0, 0), [(.12, h - .38), (.22, h + .20)], 6, 8)
    elif wall[i]: G.place(hx, hz, yb, 0); G.num = P0; G.box(-.22, .22, -.1, .1, h, h + .12, 6); G.num = H[c]; G.flat(shapely.box(-.2, -.09, .2, .09), h - .01, 8, -1); d = np.array([fx - hx, fz - hz]) * 1.0; G.num = P0; G.beam((0, h + .1, 0), (d[0] * 2.2, h + .5, d[1] * 2.2), .02, .02, 6)
    else: G.place(fx, fz, yb, np.degrees(np.arctan2(hz - fz, hx - fx))); l = np.hypot(hx - fx, hz - fz); G.num = P0; G.lathe((0, 0), [(.13, -.3), (.13, .9), (.09, 1.0), (.055, h)], 8, 6); G.beam((0, h - .05, 0), (l, h + .18, 0), .06, .06, 6); G.box(l - .15, l + .5, -.13, .13, h + .10, h + .22, 6); G.num = H[c]; G.flat(shapely.box(l - .1, -.10, l + .45, .10), h + .09, 8, -1)
p, i, n, u, t = G.arrays(); write_rtm(f"{OUT}/street.rtm", p, i, n, u, t); save_json(f"{OUT}/numbers.json", NUM); print("street.rtm", len(i), "triangles,", len(near), "posts")

# --- traffic: cars on the main roads, driving on the right
T = []
for k, sp, v in (("motorway", 34, 24), ("trunk", 34, 21), ("primary", 26, 12), ("secondary", 38, 10), ("tertiary", 75, 8), ("residential", 420, 5)):
    m = np.flatnonzero((cl == k) & (r < 9500) & (ln > 12)); lanes = np.maximum(1, np.round(w[m] / 3.4)); exp = ln[m] * lanes / sp / 1.6; n = rng.poisson(exp); i = np.repeat(m, n); s = rng.random(len(i)) * ln[i]; p = shapely.get_coordinates(shapely.line_interpolate_point(L[i], s)); q = shapely.get_coordinates(shapely.line_interpolate_point(L[i], np.minimum(s + 1, ln[i]))) - shapely.get_coordinates(shapely.line_interpolate_point(L[i], np.maximum(s - 1, 0))); q /= np.maximum(np.hypot(*q.T), 1e-6)[:, None]; dr = np.where(one[i], 1, rng.choice([-1, 1], len(i))); q *= dr[:, None]; rt = np.stack([-q[:, 1], q[:, 0]], 1); lat = np.where(one[i], (np.floor(rng.random(len(i)) * np.repeat(lanes, n)) + .5) * 3.4 - w[i] / 2, 1.7 + 3.4 * np.floor(rng.random(len(i)) * np.maximum(1, np.repeat(lanes, n) // 2)))
    g = p + rt * lat[:, None]; ok = shapely.contains_xy(land, g[:, 0], g[:, 1]) & ~br[i]; T.append(np.c_[g[:, 0], gr.h(g[:, 0], g[:, 1]), g[:, 1], q, v * rng.uniform(.6, 1.2, len(i))][ok])
if os.path.exists(f"{TMP}/bridge_traffic.npy"): T.append(np.load(f"{TMP}/bridge_traffic.npy"))
T = np.vstack(T).astype(np.float32); T = T[np.argsort(np.hypot(T[:, 0], T[:, 2]))]; save(f"{OUT}/traffic.bin", T); print("traffic", len(T))
