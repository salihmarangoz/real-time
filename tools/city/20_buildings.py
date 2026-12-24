"""Clean footprints + heights + roof types -> buildings.in for mkbuildings.cpp.

Footprints: Overture (OpenStreetMap first, Microsoft ML where OSM has nothing). Heights: tags, else a believable number of
floors from the district's mean height (GHS-BUILT-H), footprint size, use, and noise that is shared by neighbours."""
import duckdb, shapely, shapely.affinity, pickle, time, sys
from shapely import STRtree
from ground import *
from sites import CLEAR_IDS, CLEAR_ZONES, MOSQUES, FOCUS, KIOSK, kind_of
from infill import infill
t0 = time.time()
def log(*a): print(f"[{time.time()-t0:5.0f}s]", *a, flush=True)
R_FULL, R_BLOCK = 8600.0, 15500.0
gr = Ground(); G = gr.G
con = duckdb.connect(); con.execute("LOAD spatial")
q = con.execute(f"""SELECT ST_AsWKB(geometry), sources[1].dataset, sources[1].record_id, height, num_floors, class, subtype, roof_shape, names."primary", coalesce(level, 0), coalesce(is_underground, false)
    FROM '{TMP}/overture/building.parquet' WHERE bbox.xmin > 28.78 AND bbox.xmax < 29.18 AND bbox.ymin > 40.865 AND bbox.ymax < 41.152""").fetchall()
g = shapely.make_valid(geom_to_local(shapely.from_wkb([bytes(r[0]) for r in q])))
osm = np.array([r[1] == "OpenStreetMap" for r in q]); oid = np.array([int(r[2][1:].split("@")[0]) if o and r[2] else 0 for r, o in zip(q, osm)])
H_tag = np.array([r[3] or np.nan for r in q], float); F_tag = np.array([r[4] or np.nan for r in q], float)
cls = np.array([r[5] or r[6] or "" for r in q], object); rsh = np.array([r[7] or "" for r in q], object); nam = np.array([r[8] or "" for r in q], object)
under = np.array([r[9] < 0 or r[10] for r in q])
c = shapely.centroid(g); cx, cz = shapely.get_x(c), shapely.get_y(c); rad = np.hypot(cx, cz); area = shapely.area(g)
log("read", len(g))

# --- what to leave out
O = pickle.load(open(f"{TMP}/osm.pkl", "rb"))
mosque_ids = {i for p, t, i in O["area"] if t.get("building") == "mosque" or (t.get("amenity") == "place_of_worship" and t.get("religion", "muslim") == "muslim" and "building" in t)}
canopy = np.isin(cls, ["roof", "carport"]); mosque = np.isin(oid, list(mosque_ids)) | (cls == "mosque")
clear = np.isin(oid, list(CLEAR_IDS)) | np.isin(oid, G["moles"]) | under
for zone in CLEAR_ZONES: clear |= shapely.contains_xy(zone, cx, cz)
clear |= np.isin(cls, ["bridge_structure"])
gx = [shapely.simplify(p, .3) for p in g[(rad < 4300) & osm]]; kind = np.full(len(g), None, object)
for i, p in zip(np.flatnonzero((rad < 4300) & osm), gx):
    p = max(shapely.get_parts(p), key=shapely.area); kind[i] = kind_of(oid[i], area[i], shapely.get_num_coordinates(p) - 1, 4 * np.pi * p.area / p.length ** 2, rad[i])
made = np.isin(kind, ["tomb", "bath", "domed", "kitchen", "harem"]) & ~clear                # these are built by historic.py
pickle.dump([(g[i], kind[i], int(oid[i]), str(nam[i])) for i in np.flatnonzero(made)], open(f"{TMP}/historic.pkl", "wb"))
mosque &= ~made; clear |= np.isin(oid, list(MOSQUES)) | made; stone = np.isin(kind, ["tile", "lead"])
pickle.dump([(g[i], str(nam[i]), int(oid[i]), float(H_tag[i])) for i in np.flatnonzero(mosque & ~clear & (rad < R_BLOCK))], open(f"{TMP}/mosques.pkl", "wb"))
keep = ~clear & ~mosque & (rad < R_BLOCK) & (area > np.where(rad > 5000, 36, 9)) & ~(canopy & (rad > 1500))
# ML shapes in the well mapped old town are mostly buses, trees and kiosks
kd = cKDTree(np.stack([cx[osm], cz[osm]], 1)); dens = np.array([len(a) for a in kd.query_ball_point(np.stack([cx, cz], 1)[~osm], 120)])
ml = np.zeros(len(g), int); ml[~osm] = dens
keep &= ~(~osm & (((ml > 12) & (area < 130)) | (area < 45) | (rad < 1300)))
road = G["asphalt"]; st = STRtree(np.array([p for p in shapely.get_parts(road)]))
i, _ = st.query(c, predicate="within"); onroad = np.zeros(len(g), bool); onroad[i] = True; keep &= ~(onroad & ~osm)
# --- overlaps: drop doubles, cut the rest
ix = np.flatnonzero(keep & (rad < R_FULL + 300)); t = STRtree(g[ix]); a, b = t.query(g[ix], predicate="overlaps"); a2, b2 = t.query(g[ix], predicate="contains")
pa, pb = np.r_[ix[a], ix[a2]], np.r_[ix[b], ix[b2]]; m = pa < pb; n = pa > pb
s = (pa != pb); pa, pb = pa[s], pb[s]; lohi = np.unique(np.sort(np.stack([pa, pb], 1), 1), axis=0); pa, pb = lohi[:, 0], lohi[:, 1]
ov = shapely.area(shapely.intersection(g[pa], g[pb])); cut = 0
for i, j, o in sorted(zip(pa, pb, ov), key=lambda r: -r[2]):
    if o < .3 or not (keep[i] and keep[j]): continue
    pi, pj = (osm[i], area[i]), (osm[j], area[j]); lo_, hi_ = (i, j) if pi < pj else (j, i)
    if o > .35 * area[lo_]: keep[lo_] = False; continue
    g[lo_] = shapely.difference(g[lo_], g[hi_]); cut += 1
log("overlapping pairs", len(pa), "cut", cut, "left", keep.sum())
# --- blocks the map leaves empty
near = rad < 3700; new = infill(G, O["area"], [p for q_ in g[near & (keep | made | mosque)] for p in shapely.get_parts(q_) if p.geom_type == "Polygon"], shapely.union_all([p for p, t, i in O["area"] if i in CLEAR_IDS or i in MOSQUES] + list(CLEAR_ZONES)).buffer(2)); k_ = len(new)
if k_:
    c_ = shapely.centroid(np.array(new)); x_, z_ = shapely.get_x(c_), shapely.get_y(c_); more = lambda a, v: np.r_[a, v if np.ndim(v) else np.full(k_, v, dtype=a.dtype)]
    g, cx, cz, rad, area = more(g, np.array(new)), more(cx, x_), more(cz, z_), more(rad, np.hypot(x_, z_)), more(area, shapely.area(np.array(new))); osm, oid, H_tag, F_tag = more(osm, True), more(oid, 0), more(H_tag, np.nan), more(F_tag, np.nan); cls, rsh, nam, kind = more(cls, ""), more(rsh, ""), more(nam, ""), more(kind, None); keep, stone = more(keep, True), more(stone, False)
log("houses for empty blocks", k_)

# --- heights
def hsh(x, z, k):                                             # smooth value noise, 0..1
    xi, zi = np.floor(x), np.floor(z); fx, fz = x - xi, z - zi; fx, fz = fx * fx * (3 - 2 * fx), fz * fz * (3 - 2 * fz)
    h = lambda a, b: np.modf(np.abs(np.sin(a * 127.1 + b * 311.7 + k * 74.7) * 43758.5453))[0]
    return (h(xi, zi) * (1 - fx) + h(xi + 1, zi) * fx) * (1 - fz) + (h(xi, zi + 1) * (1 - fx) + h(xi + 1, zi + 1) * fx) * fz
rng = np.random.default_rng(11); Zd = np.load(f"{TMP}/dtm.npz"); hD, dsm, dtm = Zd["h"], Zd["dsm"], Zd["dtm"]
def grid(a, x, z): return map_coordinates(a, [(z + gr.R) / gr.S, (x + gr.R) / gr.S], order=1, mode="nearest")
mu = grid(hD, cx, cz) / 3.25                                   # mean floors around here
old = shapely.contains_xy(shapely.Polygon([(-900, -200), (-420, -80), (-60, -260), (60, -520), (330, -650), (900, -900), (1100, 200), (400, 900), (-500, 700), (-700, 350)]), cx, cz)
mu = np.where(old, np.minimum(mu * .82, 3.7), mu)              # Sultanahmet is protected: three to four floors
nz = 1.5 * (hsh(cx / 70, cz / 70, 1) - .5) + .9 * (hsh(cx / 25, cz / 25, 2) - .5) + rng.normal(0, .62, len(g))
f = mu + nz * np.clip(mu / 4.5, .7, 1.4)
f = np.where(area < 25, 1, np.where(area < 45, np.minimum(f * .55, 2.4), np.where(area < 70, f * .85, f)))
f = np.where(area > 2500, np.minimum(f, 4.2), f)
for k, lo, hi in (("school", 2, 4), ("industrial", 1.6, 2.6), ("warehouse", 1.6, 2.6), ("hangar", 2.4, 3), ("shed", 1, 1), ("kiosk", 1, 1), ("roof", 1, 1.4), ("house", 1.6, 3.2), ("detached", 2, 3), ("garage", 1, 1), ("garages", 1, 1),
                  ("service", 1, 1.5), ("church", 3.5, 4.5), ("train_station", 2, 3), ("sports_centre", 2.5, 4), ("stadium", 5, 7), ("grandstand", 4, 5), ("hospital", 3, 8), ("university", 2.5, 5), ("greenhouse", 1, 1), ("toilets", 1, 1), ("shelter", 1, 1)):
    m = cls == k; f[m] = np.clip(f[m], lo, hi)
f = np.clip(np.round(f), 1, 14)
# towers the radar saw: big footprints that stand far above their surroundings
bump = grid(dsm, cx, cz) - grid(dtm, cx, cz)                     # GLO-30 shows houses up to about 30 m; the towers are missing in it, their heights come from tags
for k_, v_ in {224412493: 19, 26970154: 11, 180968739: 14, 324067247: 14, 833971804: 20, 403175738: 18, 463142182: 23, 503242837: 14, 572392195: 12, 1236230: 16}.items(): F_tag[oid == k_] = v_
known = ~np.isnan(F_tag) & (F_tag <= 80); f[known] = F_tag[known]
f[stone] = np.where(area[stone] > 900, 2, np.clip(f[stone], 1, 2)); f[oid == 319020883] = 3; f[oid == 1395779278] = 1; known |= stone | (oid == 1395779278)
big = shapely.union_all([p for p, t, i in O["area"] if i in MOSQUES or i in (18055570, 1564032, 7574356, 1661399, 18161438)]); garth = (kind == None) & (area < 480) & (rad < 4300) & (shapely.distance(g, big) < 62); f[garth] = 1; known |= garth; stone |= garth; kind[garth] = "tile"      # what stands in a mosque's garden is low and of stone
ki = oid == KIOSK; g[ki] = shapely.transform(g[ki], lambda q: q + [-3.2, -3.0]); f[ki] = 1; known |= ki; stone |= ki; kind[ki] = "tile"
tow = ~known & np.isnan(H_tag) & (area > 300) & (area < 12000) & (bump > 17) & (bump > 1.25 * 3.2 * f); f[tow] = np.round(bump[tow] / 3.2)
fh = np.clip(rng.normal(3.06, .11, len(g)), 2.8, 3.4); fh = np.where((area > 900) & (f < 12), 3.5, fh); fh = np.where(f >= 15, 3.7, fh)
fh[np.isin(cls, ["industrial", "warehouse", "hangar", "stadium", "grandstand", "church", "sports_centre", "train_station"])] = 4.2
H = f * fh; ht = ~np.isnan(H_tag) & (H_tag > 2) & (H_tag < 330)
fh[stone] = np.where(area[stone] < 480, 5.0, 4.4); H[stone] = f[stone] * fh[stone]; H[ht] = H_tag[ht]; f[ht & ~known] = np.maximum(1, np.round(H_tag[ht & ~known] / 3.3)); bad = ht & known & ((H / f > 5.5) | (H / f < 2.4)) & (f > 1); H[bad] = f[bad] * 3.2
log("raised to the surface model", tow.sum(), "tagged", known.sum(), ht.sum(), "median floors r<3k", np.median(f[keep & (rad < 3000)]))

far = keep & (rad >= R_FULL) & (area > 35)
pickle.dump((g[far], area[far], H[far], f[far], cx[far], cz[far]), open(f"{TMP}/far.pkl", "wb"))

# --- polygons near the origin: clean, simplify, split
tol = np.where(rad < 1600, .12, np.where(rad < 3400, .22, np.where(rad < 5500, .5, .9))); N = []
sel = np.flatnonzero(keep & (rad < R_FULL))
gs = shapely.simplify(shapely.buffer(g[sel], -.03, join_style="mitre", quad_segs=1), tol[sel])
def ring(r, ta, tl):
    """drop short edges and nearly straight corners"""
    p = np.asarray(r.coords)[:-1]
    for _ in range(3):
        d = np.hypot(*(np.roll(p, -1, 0) - p).T); k = d > tl; 
        if k.sum() < 3: return None
        p = p[k]; a = p - np.roll(p, 1, 0); b = np.roll(p, -1, 0) - p
        s = np.abs(a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0]) / (np.hypot(*a.T) * np.hypot(*b.T) + 1e-9); dt = (a * b).sum(1); k2 = (s > ta) | (dt < 0)
        if k2.sum() < 3: return None
        if k2.all(): break
        p = p[k2]
    return p
polys, own = [], []
for i, q_ in zip(sel, gs):
    for p in shapely.get_parts(q_):
        if p.geom_type != "Polygon" or p.area < 7: continue
        if rad[i] > 5500 and p.area < 600 and not p.interiors:                       # far away a small house is a rectangle of the same size
            r = p.minimum_rotated_rectangle
            if r.geom_type == "Polygon" and p.area > .76 * r.area: s_ = (p.area / r.area) ** .5; p = shapely.affinity.scale(r, s_, s_)
        ta, tl = (.045, .28) if rad[i] < 3400 else (.09, .6) if rad[i] < 5500 else (.13, 1.1)
        e = ring(p.exterior, ta, tl)
        if e is None: continue
        hs = [h for h in (ring(shapely.Polygon(r).exterior, ta, tl) for r in p.interiors if shapely.Polygon(r).area > (6 if rad[i] < 3400 else 30)) if h is not None]
        r = shapely.Polygon(e, hs)
        if not r.is_valid:
            r = max(shapely.get_parts(shapely.make_valid(r)), key=lambda s: s.area if s.geom_type == "Polygon" else 0)
            if r.geom_type != "Polygon" or r.area < 7: continue
        polys.append(shapely.Polygon(shapely.geometry.polygon.orient(r))); own.append(i)
polys = np.array(polys); own = np.array(own); log("polygons", len(polys))

# --- OSM building parts (stepped towers, podiums): volumes that start at their own level
def num(v, d=np.nan):
    try: return float(str(v).split(";")[0].split()[0].replace(",", "."))
    except Exception: return d
clear_geo = shapely.union_all([p for p, t, i in O["area"] if i in CLEAR_IDS] + list(CLEAR_ZONES)); parts = []
for p, t, i in O["area"]:
    if "building:part" not in t or "building" in t or p.area < 30: continue
    c_ = p.representative_point(); r_ = np.hypot(c_.x, c_.y)
    if r_ > R_FULL or t.get("building:part") in ("column", "roof", "steps", "no") or t.get("roof:shape") in ("dome", "cone") or clear_geo.contains(c_): continue
    lv, ml_ = num(t.get("building:levels")), num(t.get("building:min_level"), 0); h_, b_ = num(t.get("height")), num(t.get("min_height"))
    k_ = 3.7 if (lv if lv == lv else 0) > 14 else 3.3; h_ = h_ if h_ == h_ else lv * k_; b_ = b_ if b_ == b_ else ml_ * k_
    if h_ == h_ and h_ - b_ > 2.5: parts.append((p, h_, b_, i))
tr_ = STRtree(polys); cover = np.zeros(len(polys)); base = np.zeros(len(polys)); Hx = {}; add = []
for p, h_, b_, i in parts:
    for k in tr_.query(p.representative_point(), predicate="within"): cover[k] += p.area if b_ < 4 else 0
    for q_ in shapely.get_parts(shapely.buffer(p, -.12, join_style="mitre")):
        if q_.geom_type != "Polygon": continue
        e = ring(q_.exterior, .045, .3)
        if e is not None and shapely.Polygon(e).is_valid: add.append((shapely.Polygon(shapely.geometry.polygon.orient(shapely.Polygon(e))), h_, b_))
kp = cover < .6 * shapely.area(polys); polys, own = polys[kp], own[kp]; n0 = len(polys)
c_ = shapely.centroid(np.array([a[0] for a in add])); ax_, az_ = shapely.get_x(c_), shapely.get_y(c_)
polys = np.r_[polys, np.array([a[0] for a in add])]; own = np.r_[own, np.full(len(add), -1)]; log("parts", len(add), "outlines replaced", (~kp).sum())
cx, cz, rad, oid = np.r_[cx, ax_], np.r_[cz, az_], np.r_[rad, np.hypot(ax_, az_)], np.r_[oid, np.zeros(len(add), int)]
cls = np.r_[cls, np.full(len(add), "")]; kind = np.r_[kind, np.full(len(add), None, object)]; rsh = np.r_[rsh, np.full(len(add), "flat")]; old = np.r_[old, np.zeros(len(add), bool)]
H = np.r_[H, [a[1] - a[2] for a in add]]; f = np.r_[f, [max(1, round((a[1] - a[2]) / (3.7 if a[1] > 50 else 3.2))) for a in add]]; own[n0:] = len(cx) - len(add) + np.arange(len(add))
lift = np.r_[np.zeros(n0), [a[2] for a in add]]
# --- edges: party walls, hidden walls, street fronts
Hp, fp, ap, rp = H[own], f[own], shapely.area(polys), rad[own]
P, S_, B, L_ = [], [], [], []                                  # points, ring starts, building of ring
for k, p in enumerate(polys):
    for r in (p.exterior, *p.interiors): c_ = np.asarray(r.coords)[:-1]; S_.append(len(c_)); B.append(k); P.append(c_)
S_ = np.array(S_); B = np.array(B); P = np.vstack(P); st = np.r_[0, np.cumsum(S_)[:-1]]; eb = np.repeat(B, S_)
nx = np.arange(len(P)) + 1; nx[st + S_ - 1] = st; D = P[nx] - P; Le = np.hypot(*D.T); nrm = np.stack([D[:, 1], -D[:, 0]], 1) / Le[:, None]
y0v = gr.h(P[:, 0], P[:, 1]); ymin = np.minimum.reduceat(y0v, st); ymx = np.maximum.reduceat(y0v, st)
first = np.r_[True, B[1:] != B[:-1]]; o = np.flatnonzero(first); emin = np.minimum.reduce([y0v, *(gr.h(P[:, 0] + D[:, 0] * u, P[:, 1] + D[:, 1] * u) for u in np.arange(1, 12) / 12)]); bmin = np.minimum.reduceat(y0v, st[o]); foot = np.minimum.reduceat(emin, st[o]) - 1.0; med = np.add.reduceat(y0v, st[o]) / np.diff(np.r_[st[o], len(P)])
Y0 = bmin + .35 * (med - bmin) * 2 * .5 + .15                    # ground reference: a little above the lowest corner
Y0 = np.where(ap > 1500, bmin + .5 * (med - bmin), Y0)
Y0 = Y0 + lift; foot = np.where(lift > 0, Y0 - .3, foot)
top = Y0 + Hp; tr = STRtree(polys); inside = np.zeros((len(P), 3), np.int8); ntop = np.full((len(P), 3), -1e9)
for k, u in enumerate((.18, .5, .82)):
    pt = P + D * u + nrm * .32; e, b = tr.query(shapely.points(pt), predicate="within"); m = eb[e] != b; e, b = e[m], b[m]
    np.maximum.at(ntop[:, k], e, top[b]); inside[e, k] = 1
party = inside.sum(1) >= 2; hidden = (inside.sum(1) == 3) & (ntop.min(1) >= top[eb] - .15)
party &= (fp[eb] < 8) | (top[eb] - ntop.max(1) < 10)              # a tower over its podium has windows, a house over a lower neighbour a blank fire wall
# street front: something paved or a street within 7 m in front of the middle of the edge
fr = np.zeros(len(P), bool); near = np.flatnonzero(rp[eb] < 3400); so = STRtree(np.array([p for p in shapely.get_parts(shapely.union(G["asphalt"], G["paving"]))]))
i, _ = so.query(shapely.points(P[near] + D[near] * .5 + nrm[near] * 1.6), predicate="within"); fr[near[i]] = True
flag = party * 1 + hidden * 2 + fr * 4
log("edges", len(P), "party", party.mean().round(3), "hidden", hidden.mean().round(3))

# --- roofs and style
n = len(polys); u = rng.random((n, 4)); ot = polys_old = np.hypot(cx[own] + 900, cz[own] + 200) < 3800
hsn = hsh(cx[own] / 160, cz[own] / 160, 5)
pt_ = np.where(ot, .70, .58) + .25 * (hsn - .5); roof = (u[:, 0] < pt_).astype(int)                # 1 pitched, 0 flat
roof[(ap > 700) & (u[:, 1] < .7)] = 0; roof[(ap > 2200)] = 0; roof[ap < 26] = 0; roof[fp >= 9] = 0
rs = rsh[own]; roof[np.isin(rs, ["hipped", "gabled", "pyramidal", "mansard"]) & (ap < 6000)] = 1; roof[rs == "flat"] = 0
kl = cls[own]; ind = np.isin(kl, ["industrial", "warehouse", "hangar", "train_station", "sports_centre"]); roof[ind & (ap < 5000)] = 1; roof[np.isin(kl, ["roof", "carport"])] = 0
# style: 0 apartment, 1 old masonry, 2 office with bands of glass, 3 hall, 4 timber house with a bay, 5 curtain wall tower, 6 canopy, 7 shed
sty = np.zeros(n, int); sty[ot & (u[:, 2] < .35) & (fp <= 6)] = 1; sty[(old[own]) & (u[:, 2] > .72) & (fp <= 4) & (ap < 260)] = 4
sty[(ap > 600) & (u[:, 2] < .6) & (fp > 2)] = 2; sty[np.isin(kl, ["office", "commercial", "retail"]) & (fp > 2)] = 2; sty[ind | ((ap > 1800) & (fp <= 2))] = 3; sty[(fp >= 14)] = 2; sty[((fp >= 21) | (lift > 25)) & (rad[own] > 4500)] = 5
sty[np.isin(kl, ["roof", "carport"])] = 6; sty[(ap < 26) & (fp <= 1)] = 7; sty[np.isin(kl, ["church", "chapel", "monastery"])] = 1
kd_ = kind[own]; sty[kd_ == "lead"] = 8; sty[kd_ == "tile"] = 9; roof[sty >= 8] = 1
court = np.array([len(p.interiors) > 0 for p in polys]); roof[court & (sty < 2) & (ap > 700) & (fp < 8) & (u[:, 1] < .55)] = 1      # tiled roofs around a courtyard
slope = np.clip(rng.normal(.31, .045, n), .22, .45); slope[sty == 3] = .16
lod = np.digitize(np.min([np.hypot(cx[own] - x, cz[own] - z) + o for x, z, o in FOCUS], 0), [415, 1500, 3400])
with open(f"{TMP}/buildings.in", "wb") as F:
    np.uint32(n).tofile(F)
    head = np.zeros(n, dtype=[("num", "u4"), ("y0", "f4"), ("yb", "f4"), ("H", "f4"), ("floors", "u4"), ("roof", "u4"), ("lod", "u4"), ("style", "u4"), ("slope", "f4"), ("nr", "u4")])
    head["num"] = np.arange(n) + 1; head["y0"] = Y0; head["yb"] = foot; head["H"] = Hp; head["floors"] = np.clip(fp, 1, 90); head["roof"] = roof; head["lod"] = lod; head["style"] = sty; head["slope"] = slope; head["nr"] = np.bincount(B, minlength=n)
    head.tofile(F); np.uint32(len(S_)).tofile(F); S_.astype(np.uint32).tofile(F); np.uint32(len(P)).tofile(F); P.astype(np.float64).tofile(F); flag.astype(np.uint32).tofile(F)
np.savez(f"{TMP}/bld_info.npz", num=head["num"], x=cx[own], z=cz[own], y0=Y0, H=Hp, floors=fp, style=sty, roof=roof, area=ap, oid=oid[own])
pickle.dump(polys, open(f"{TMP}/bld_polys.pkl", "wb"))
log("written", n, "lod", np.bincount(lod), "pitched", roof.mean().round(2), "style", np.bincount(sty))

