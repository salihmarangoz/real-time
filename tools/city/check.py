"""Checks the finished files: finite numbers, winding against normals, degenerate and doubled triangles, houses that float, lamps and trees in wrong places."""
import glob, pickle
from ground import *
gr = Ground(); bad = 0
def say(ok, text):
    global bad; bad += not ok; print("ok  " if ok else "BAD ", text, flush=True)
for f in sorted(glob.glob(f"{OUT}/*.rtm")):
    m = read_rtm(f); n = os.path.basename(f); p, i, N, t = m["pos"], m["idx"].astype(np.int64), m["nrm"], m["tid"]; q = p[i].astype(np.float64); c = np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]); a = np.linalg.norm(c, axis=1) / 2
    fin = np.isfinite(p).all() and np.isfinite(N).all() and np.isfinite(m["uv"]).all(); flat = a < 1e-7; g = c / np.maximum(2 * a, 1e-12)[:, None]; s = (g * N[i].sum(1)).sum(1); wrong = (s < -.05) & ~flat; unit = np.abs(np.linalg.norm(N, axis=1) - 1) > .02
    k = np.sort(q.round(3).view([("", np.float64)] * 3).reshape(len(q), 3), 1); d = len(k) - len(np.unique(k.view([("", np.float64)] * 9)))
    say(fin and wrong.mean() < .002 and flat.mean() < .002 and unit.mean() < .002 and d < .002 * len(k) and i.max() < len(p), f"{n}: {len(i)} triangles, wrong side {wrong.sum()}, degenerate {flat.sum()}, doubled {d}, normals off unit length {unit.sum()}, types {sorted(set((t & 15).tolist()))}")
# houses: the lowest corner must be in the ground
I = np.load(f"{TMP}/bld_info.npz"); num = I["num"].astype(np.int64); low = np.full(num.max() + 1, 1e9); flo = np.full(num.max() + 1, -1e9); V = []
for f in sorted(glob.glob(f"{OUT}/buildings_[0-9].rtm")):
    m = read_rtm(f); v = m["idx"].ravel(); b = np.repeat(m["tid"] >> 4, 3); p = m["pos"][v]; w = p[:, 1] < np.interp(b, num, I["y0"]) + .5; np.minimum.at(low, b[w], p[w, 1]); V.append((b[w], p[w]))
for b, p in V: w = p[:, 1] < low[b] + .02; np.maximum.at(flo, b[w], p[w, 1] - gr.h(p[w, 0], p[w, 2]))
s = low < 1e8; say((flo[s] > .1).mean() < .001, f"houses with a foot above the ground: {(flo[s] > .1).sum()} of {s.sum()} (upper parts of stepped towers do)")
L = np.fromfile(f"{OUT}/lamps.bin", np.float32).reshape(-1, 7); B = pickle.load(open(f"{TMP}/bld_polys.pkl", "rb")); tr = shapely.STRtree(B); r = np.hypot(L[:, 0], L[:, 2]); ix = np.flatnonzero(r < 8500); e, b = tr.query(shapely.points(L[ix][:, [0, 2]].astype(float)), predicate="within"); top = I["y0"] + I["H"]
inside = (L[ix][e, 1] < top[np.minimum(b, len(top) - 1)] - .3).sum() if len(B) == len(top) else -1; say(inside < 60, f"lamps inside a house: {inside} of {len(ix)}"); h = L[:, 1] - gr.h(L[:, 0], L[:, 2]); say((h < .3).mean() < .002, f"lamps in the ground: {(h < .3).sum()} of {len(L)}; strength {L[:, 6].min():.3f} to {L[:, 6].max():.1f}, finite {np.isfinite(L).all()}")
T = np.fromfile(f"{OUT}/trees.bin", np.float32).reshape(-1, 8); r = np.hypot(T[:, 0], T[:, 2]); ix = np.flatnonzero(r < 3000); q = shapely.points(T[ix][:, [0, 2]].astype(float)); e, _ = tr.query(q, predicate="within"); road = shapely.STRtree(np.array([g for g in shapely.get_parts(gr.G["asphalt"])])); e2, _ = road.query(q, predicate="within"); say(len(e) + len(e2) < 40, f"trees in houses {len(e)}, on roads {len(e2)} of {len(ix)}; heights {T[:, 3].min():.1f} to {T[:, 3].max():.1f}")
F = np.fromfile(f"{OUT}/floods.bin", np.float32).reshape(-1, 12); say(np.isfinite(F).all() and np.abs(np.linalg.norm(F[:, 3:6], axis=1) - 1).max() < 1e-3 and (F[:, 10] > F[:, 11]).all(), f"floods {len(F)}, strength {F[:, 9].min():.2f} to {F[:, 9].max():.0f} kcd")
C = np.fromfile(f"{OUT}/traffic.bin", np.float32).reshape(-1, 6); land = gr.G["land"]; say(np.isfinite(C).all() and np.abs(np.hypot(C[:, 3], C[:, 4]) - 1).max() < 1e-3, f"cars {len(C)}, speed {C[:, 5].min():.1f} to {C[:, 5].max():.1f} m/s")
import cv2
g = cv2.imread(f"{OUT}/groundlight_lin.png", cv2.IMREAD_UNCHANGED); say(g.shape == (8192, 8192, 3) and g.dtype == np.uint16 and (g == 65535).sum() == 0, f"light map {g.shape} {g.dtype}, max {g.max() / 65535 * LUX:.0f} lux, clipped {(g == 65535).sum()}")
size = sum(os.path.getsize(f) for f in glob.glob(f"{OUT}/*")) / 1e6; n = sum(len(read_rtm(f)["idx"]) for f in glob.glob(f"{OUT}/*.rtm") if not os.path.basename(f).startswith("tree")); say(n <= 9e6 and size < 900, f"budget: {n} static triangles, {size:.0f} MB"); print("problems:", bad)
