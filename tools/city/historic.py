"""Historic buildings from their footprints: tombs, baths, madrasas and bazaars with rows of lead domes, the palace kitchens,
and every mosque of the city from its outline (detail follows the distance from the origin)."""
import pickle
from geo import *
from scipy.ndimage import distance_transform_edt
from sites import BYZANTINE
PI = np.pi; QIBLA = 61.6                                                                    # degrees from +x towards +z (azimuth 151.6)

def biggest(p): return shapely.geometry.polygon.orient(max(shapely.get_parts(p), key=shapely.area))
def frame(p, near=None):
    """centre and rotation of the smallest rectangle around p; with near = degrees: the side closest to it becomes +u"""
    r = np.asarray(shapely.minimum_rotated_rectangle(p).exterior.coords)[:4]; e = r[1] - r[0]; f = r[2] - r[1]; e = e if np.hypot(*e) >= np.hypot(*f) else f; a = np.degrees(np.arctan2(e[1], e[0]))
    if near is not None: a = min((a + 90 * k for k in range(4)), key=lambda d: abs((d - near + 180) % 360 - 180))
    return r.mean(0), a
def to_own(p, c, a): t = np.radians(a); R = np.array([[np.cos(t), np.sin(t)], [-np.sin(t), np.cos(t)]]); return shapely.transform(p, lambda q: (q - c) @ R.T)
def pack(p, rmax, rmin=1.25, gap=.35, s=.25, wall=.45, first=None):
    """dome centres inside p: rows along the walls, touching each other, big ones first"""
    x0, y0, x1, y1 = p.bounds; X, Y = np.meshgrid(np.arange(x0, x1, s) + s / 2, np.arange(y0, y1, s) + s / 2); m = shapely.contains_xy(p, X, Y); d0 = distance_transform_edt(np.pad(m, 1))[1:-1, 1:-1] * s - wall; f = d0.copy(); out = []
    r = min(rmax, f.max()); last = first
    while r >= rmin:
        c = f >= r - 1e-6
        if not c.any(): r = min(r * .82, f.max()) if f.max() < r else r * .82; continue
        cost = np.where(c, d0 + (0 if last is None else .35 * np.hypot(X - last[0], Y - last[1])), 1e9); k = np.unravel_index(np.argmin(cost), cost.shape); last = (X[k], Y[k]); out.append((*last, r)); f = np.minimum(f, np.hypot(X - last[0], Y - last[1]) - r - gap)
    return out
def openings(L, h, kind=1): return row(L, max(1, int(L / 3.4)), 1.05, 1.2, min(2.0, h * .4), 0) + (row(L, max(1, int(L / 3.4)), .8, h * .66, 1.0, 2) if h > 5.4 else [])
def chimney(G, c, y, h, r=.42):
    """stone chimney with a pointed cap, as on madrasas and kitchens"""
    G.lathe(c, [(r, y - .5), (r, y + h * .72), (r * 1.25, y + h * .74), (r * 1.25, y + h * .8), (.05, y + h * 1.12)], 8, T_STONE, phase=PI / 8)

def domed(G, p, y, h, rmax, chim=.5, rng=None, drum=.45, fin=.9, gnd=None):
    c, a = frame(p); far = np.hypot(*c); G.win = 2 if far < 650 else 1; ns, ms = (14, 4) if far < 1000 else (9, 3); fin = fin if far < 1000 else 0; G.place(c[0], c[1], y, a); q = biggest(to_own(p, c, a).simplify(.25)); G.flat(q, h, T_LEAD); G.ring_walls(np.asarray(q.exterior.coords)[:-1], -5, h, wins=lambda i, L: openings(L, h) if L > 2.4 else ())
    for k in q.interiors:                                                                   # arcades around the paved court
        r = np.asarray(k.coords)[:-1]; f = shapely.geometry.polygon.orient(shapely.Polygon(r)); yf = .05 if gnd is None else max(float(gnd(*G.world(u, 0, v)[[0, 2]])) for u, v in (*r, f.centroid.coords[0])) - y + .06; G.flat(f, yf, T_PAVING)
        for i in range(len(r)):
            A, B = r[i], r[(i + 1) % len(r)]; L = np.hypot(*(B - A)); n = int(L / 3.6) if far < 2000 else 0
            G.wall(A, B, -5, h, [(L * (j + .5) / n, yf, L / n - .7, h - 1.1 - yf, 2) for j in range(n)] if n and h - yf > 3 else (), depth=2.3, glass=T_STONE if far < 1500 else T_GLASS)
    G.cornice(shapely.Polygon(q.exterior), h - .3, .4, .35)
    for u, v, r in pack(q, rmax): G.kubbe((u, v), r * .97, h, drum, r * .72, ns + (6 if r > 3.2 else 0), fin if r > 1.8 else 0, m=ms)
    if chim and rng is not None:
        e = np.asarray(shapely.segmentize(q.buffer(-.8).exterior, 6.0).coords) if q.buffer(-.8).geom_type == "Polygon" else np.zeros((0, 2))
        for z in e[:-1]:
            if far < 1500 and rng.random() < chim: chimney(G, z, h, rng.uniform(2.6, 3.4))
def rooms(G, p, y, rng, h0=7.5):
    """a palace grown over centuries: rooms of all sizes, each with its own height, dome or lead-covered hipped roof, chimneys between them"""
    c, a = frame(p); G.win = 1; G.place(c[0], c[1], y, a); q = biggest(to_own(p, c, a).simplify(.3)); G.prism(q, -7, h0, T_STONE, T_LEAD, wins=lambda i, L: openings(L, h0) if L > 2.4 else ()); G.cornice(shapely.Polygon(q.exterior), h0 - .3, .4, .4); x0, z0, x1, z1 = q.bounds
    def split(b):
        w, d = b[2] - b[0], b[3] - b[1]
        if max(w, d) > rng.uniform(8, 19): s = rng.uniform(.36, .64); return split((b[0], b[1], b[0] + w * s, b[3])) + split((b[0] + w * s, b[1], b[2], b[3])) if w > d else split((b[0], b[1], b[2], b[1] + d * s)) + split((b[0], b[1] + d * s, b[2], b[3]))
        return [b]
    for b in split((x0, z0, x1, z1)):
        r = shapely.box(b[0] + .05, b[1] + .05, b[2] - .05, b[3] - .05).intersection(q)
        if r.area < .8 * (b[2] - b[0]) * (b[3] - b[1]) or r.area < 14 or r.geom_type != "Polygon": continue
        w, d = b[2] - b[0], b[3] - b[1]; h = h0 + rng.choice([0, .8, 1.6, 2.8, 4.5], p=[.25, .25, .25, .15, .10]); m = ((b[0] + b[2]) / 2, (b[1] + b[3]) / 2); u = rng.random()
        if h > h0: G.prism(r, h0 - .2, h, T_STONE, T_LEAD, wins=lambda i, L: row(L, max(1, int(L / 2.6)), .9, h0 + .5, h - h0 - .9, 1) if h - h0 > 2 else ()); G.cornice(shapely.geometry.polygon.orient(r), h - .22, .25, .35)
        if u < .42 and max(w, d) < 1.45 * min(w, d): s = min(w, d) * .43; G.kubbe(m, s, h, .5 + .1 * s, s * rng.uniform(.6, .8), 24 if s > 3 else 16, 1.2 if s > 2.2 else 0, m=5)
        elif u < .80: hip(G, r, h, rng.uniform(.24, .40), T_LEAD, .5)
        elif max(w, d) > 9: [G.kubbe((e[0], e[1]), e[2] * .95, h, .4, None, 14, 0, m=4) for e in pack(r, 2.4, 1.6)]
        if rng.random() < .55: chimney(G, (b[0] + rng.uniform(.6, w - .6), b[1] + .7), h, rng.uniform(2.8, 4.4), .5)
def tomb(G, p, y, rng):
    c = shapely.maximum_inscribed_circle(p); r = c.length; m = np.asarray(c.coords[0]); near = np.hypot(*m) < 1600; G.win = 2 if np.hypot(*m) < 700 else 1; G.place(m[0], m[1], y, 0); q = biggest(shapely.transform(p, lambda z: z - m).simplify(.25)); h = 4.2 + .72 * r
    G.prism(q, -4, h * (.62 if q.area > 5.5 * r * r else 1), T_STONE, T_LEAD, wins=lambda i, L: row(L, max(1, int(L / 2.6)), 1.0, 1.1, 1.9, 0) if L > 1.8 else ())
    if q.area > 5.5 * r * r: G.drum((0, 0), r * .95, -4, h, 8, phase=PI / 8, win=None)
    n = 8; G.drum((0, 0), r * .92, h - .1, h + .16 * r + .4, 16, win=(.7, .25, .16 * r - .2, 1) if r > 5 else None); G.lathe((0, 0), [(r * .92, h + .16 * r + .2), (r * .99, h + .16 * r + .4), (r * .9, h + .16 * r + .6)], 24 if near else 12, T_LEAD); G.dome((0, 0), r * .9, h + .16 * r + .45, r * .74, 28 if near else 14, 6 if near else 4); G.finial((0, 0), h + .9 * r + .3, 1.6) if near else None
def hip(G, q, y, slope, ty, over=.45):
    """hipped roof on the smallest rectangle of q (own axes)"""
    r = np.asarray(shapely.minimum_rotated_rectangle(q).buffer(over, join_style="mitre").exterior.coords)[:4]; L0, L1 = np.hypot(*(r[1] - r[0])), np.hypot(*(r[2] - r[1])); r = r if L0 >= L1 else np.roll(r, -1, 0); L0, L1 = max(L0, L1), min(L0, L1); d = (r[1] - r[0]) / L0; h = L1 / 2 * slope
    a, b = (r[0] + r[3]) / 2 + d * L1 / 2, (r[1] + r[2]) / 2 - d * L1 / 2; f = lambda z, t: (z[0], t, z[1]); o = arr(-d[1], d[0]); w = np.hypot(L1 / 2, h); s0 = np.sign((r[0] - r[3]) @ o)
    G.quad(f(r[0], y), f(r[1], y), f(b, y + h), f(a, y + h), (o[0] * s0 * h, L1 / 2, o[1] * s0 * h), ty, [(0, 0), (L0, 0), (L0 - L1 / 2, w), (L1 / 2, w)]); G.quad(f(r[2], y), f(r[3], y), f(a, y + h), f(b, y + h), (-o[0] * s0 * h, L1 / 2, -o[1] * s0 * h), ty, [(0, 0), (L0, 0), (L0 - L1 / 2, w), (L1 / 2, w)])
    for p0, p1, t, s in ((r[3], r[0], a, -1), (r[1], r[2], b, 1)): n = np.array([d[0] * s * h, L1 / 2, d[1] * s * h]); G.add([f(p0, y), f(p1, y), f(t, y + h)], np.tile(n / np.linalg.norm(n), (3, 1)), [(0, 0), (L1, 0), (L1 / 2, w)], [(0, 1, 2)], ty)
    return h

def small_mosque(G, p, name, y, q, rng, mins, tag=np.nan):
    """a mosque from its outline: low mescit with a tiled roof, one dome on a square, or a dome with half domes; minarets at the tagged places or at the entry corners"""
    G.win = [0, 1, 2][q]; A = p.area; c, a = frame(p, QIBLA); G.place(c[0], c[1], y, a); w = biggest(to_own(p, c, a).simplify(.3 if q else 1.2)); mc = shapely.maximum_inscribed_circle(w); m, r = np.asarray(mc.coords[0]), mc.length
    x0, z0, x1, z1 = w.bounds; byz = any(b in name for b in BYZANTINE); K = [8, 10, 16][q]; W = (lambda i, L: tiers(L, .3, h, 3.2, 3.6, 1.0, .8)) if q else (lambda i, L: row(L, max(1, int(L / 4)), 1.2, h * .3, h * .4, 2) if L > 4 else ())
    from mosques import tiers, half_dome, main_dome
    if A < 230 and not byz and rng.random() < .62:                                            # neighbourhood mescit
        h = rng.uniform(4.6, 6.6); G.prism(w, -4, h, T_STONE, None if q == 0 else T_TILE, wins=W); hip(G, w, h, rng.uniform(.30, .42), T_TILE, .5); top = h + 2.5
    elif A < 520 or byz or r < 6.5:
        R = min(r * .86, 11.0) * (.62 if byz else 1); h = (5.0 + .62 * R) * (1.35 if byz else 1); G.prism(w, -5, h, T_STONE, T_LEAD, wins=W)
        if q: G.cornice(shapely.geometry.polygon.orient(shapely.Polygon(w.exterior)), h - .35, .45, .35)
        hd = R * (.62 if byz else .30) + .3; n = 12; G.drum(m, R, h - .1, h + hd, n if q else 8, win=(R * .20, hd * .2, hd * .6, 1) if q else None, pier=R * .07 if q == 2 else 0, depth=.25); G.lathe(m, [(R, h + hd - .2), (R * 1.05, h + hd), (R * .98, h + hd + .15)], [8, 20, 24][q], T_LEAD); G.dome(m, R * .98, h + hd + .1, R * (.70 if not byz else .62), [10, 20, 32][q], [3, 5, 8][q], ribs=n if q == 2 else 0, rib=.006)
        if q: G.finial(m, h + hd + R * .7, 1.5)
        top = h + hd + R * .7; rest = w.difference(shapely.Point(m).buffer(R * 1.12)).buffer(-.3).buffer(.3)
        for g in shapely.get_parts(rest):
            if g.area > 14 and q and g.geom_type == "Polygon":
                for u, v, s in pack(g, min(2.9, R * .5), 1.4, s=.4)[:9]: G.kubbe((u, v), s * .95, h, .35, None, 14 if q > 1 else 8, .8 if q == 2 else 0, m=4 if q > 1 else 3)
    else:                                                                                   # dome and half domes after the classical plan
        R = min(r * .56, 15.0); h = 6.5 + .55 * R; G.prism(w, -5, h, T_STONE, T_LEAD, wins=W); b = R * 1.10; crown = h + R * 2.05
        if q: G.cornice(shapely.geometry.polygon.orient(shapely.Polygon(w.exterior)), h - .35, .45, .4)
        yb = main_dome(G, m, R, crown, .32 * R, 20 if q else 12, q, ribs=20 if q else 12) if q else None
        if q == 0: yb = crown - 1.0 * R; G.drum(m, R, yb, yb + .32 * R, 10); G.dome(m, R, yb + .32 * R, R * .68, 14, 4)
        G.box(m[0] - b, m[0] + b, m[1] - b, m[1] + b, h - .3, yb + .02, T_STONE, T_LEAD)
        for k in range(4):
            t = k * PI / 2; e = m + b * .97 * arr(np.cos(t), np.sin(t)); rh = R * .88
            if q: half_dome(G, e, t, rh, yb - .4, min(q, 1), (), n=9)
            else: G.dome(e, rh, h, (yb - h) * .9, 8, 3, a0=t - PI / 2, a1=t + PI / 2)
            e = m + (b + R * .42) * arr(np.sign(np.cos(t + PI / 4)), np.sign(np.sin(t + PI / 4)))
            if shapely.contains_xy(w, e[0], e[1]): G.kubbe(e, R * .33, h, R * .2, None, 14, 1.2 if q > 1 else 0, m=4) if q else G.dome(e, R * .36, h, R * .42, 6, 2)
        top = crown
        rest = w.difference(shapely.box(m[0] - b * 1.95, m[1] - b * 1.95, m[0] + b * 1.95, m[1] + b * 1.95)).buffer(-.3).buffer(.3)
        for g in shapely.get_parts(rest):
            if g.area > 30 and q and g.geom_type == "Polygon":
                for u, v, s in pack(g, 2.9, 1.6, s=.5)[:26]: G.kubbe((u, v), s * .95, h, .4, None, 14 if q > 1 else 8, .8 if q == 2 else 0, m=4 if q > 1 else 3)
    H = float(np.clip((14 + .85 * np.sqrt(A)) * rng.uniform(.92, 1.12), top + 7, 62)); nb = 1 if H < 36 else 2 if H < 52 else 3
    if not mins:
        k = 1 if A < 750 else 2 if A < 2600 else 4; o = .4; cor = [(x0 + 1.2, z1 + o), (x0 + 1.2, z0 - o), (x1 - 1.2, z1 + o), (x1 - 1.2, z0 - o)]; cor = cor[::-1] if rng.random() < .2 else cor; bd = w.exterior
        mins = [np.asarray(bd.interpolate(bd.project(shapely.Point(z))).coords[0]) * 1.0 for z in cor[:k]]; mins = [(z + (z - m) / max(1e-6, np.hypot(*(z - m))) * .2, H) for z in mins]
    else: mins = [(np.asarray(to_own(shapely.Point(z), c, a).coords[0]), t if t == t else H) for z, t in mins]
    for z, H_ in mins:
        rs = max(.85, H_ * .027); b = {1: (.62,), 2: (.52, .69), 3: (.44, .57, .70)}[1 if H_ < 36 else 2 if H_ < 52 else 3]; G.minaret(z, -5, H_, rs, [H_ * k for k in b], min(h, H_ * .27), rs * 1.6, 4, K, H_ * .2, detail=q, foot=rs * 2.6, fin=1.8 if q else .9); gl = (.25, 1.0, .45) if rng.random() < .10 else (1.0, .74, .42)
        for k in b: [G.light(z[0] + rs * 1.7 * np.cos(t), H_ * k + 1.0, z[1] + rs * 1.7 * np.sin(t), gl, .22 if q else .5) for t in ((0, 2.1, 4.2) if q else (.8,))]

def tiny_mosque(G, p, y, rng):
    """beyond the detailed city: a block, a dome, one or two minarets"""
    c, a = frame(p, QIBLA); G.win = 0; G.place(c[0], c[1], y, a); x0, z0, x1, z1 = to_own(p, c, a).bounds; w = min(x1 - x0, z1 - z0); R = min(.42 * w, 15); h = 5 + .5 * R; G.box(x0, x1, z0, z1, -6, h, T_STONE, T_LEAD); G.lathe((0, 0), [(R, h), (R, h + .3 * R)], 8, T_STONE); G.dome((0, 0), R, h + .3 * R, .75 * R, 10, 3); H = float(np.clip(14 + .85 * np.sqrt(p.area), h + R + 8, 60))
    for v in (z0 - .4, z1 + .4)[: 1 if p.area < 750 else 2]: r = H * .027; G.lathe((x0 + 1, v), [(r * 1.8, -5), (r * 1.6, h * .8), (r, h), (r * .9, H * .8)], 6, T_STONE); G.lathe((x0 + 1, v), [(r * 1.5, H * .62), (r * 1.5, H * .65)], 6, T_STONE); G.lathe((x0 + 1, v), [(r * 1.1, H * .8), (.05, H)], 6, T_LEAD); G.light(x0 + 1 + r * 1.7, H * .66, v, (1.0, .74, .42), .6)
def gable(G, S, v0, v1, y0, slope, base, ty, wall=T_STONE):
    """roof with its ridge along u between v0 and v1, cut out by the polygon S (own coordinates), on walls that reach down to base"""
    r, h = (v0 + v1) / 2, (v1 - v0) / 2; top = lambda q: y0 + slope * (h - np.abs(q[:, 1] - r)); up = lambda q: np.stack([q[:, 0], top(q), q[:, 1]], 1)
    for lo, hi, s in ((v0 - 9, r, -1), (r, v1 + 9, 1)): G.poly(S.intersection(shapely.box(-1e4, lo, 1e4, hi)), up, arr(0, 1, s * slope) / np.hypot(1, slope), ty)
    for p in shapely.get_parts(S):
        if p.geom_type != "Polygon": continue
        p = shapely.geometry.polygon.orient(p)
        for ring in (p.exterior, *p.interiors):
            q = []
            for a, b in zip(np.asarray(ring.coords)[:-1], np.asarray(ring.coords)[1:]):
                q.append(a)
                if (a[1] - r) * (b[1] - r) < -1e-9: q.append(a + (b - a) * (r - a[1]) / (b[1] - a[1]))              # a corner where the ridge crosses
            a = np.array(q); b = np.roll(a, -1, 0); L = np.hypot(*(b - a).T); k = L > .05; a, b, L = a[k], b[k], L[k]
            if not len(a): continue
            n = np.stack([(b - a)[:, 1] / L, 0 * L, -(b - a)[:, 0] / L], 1); lo = np.full(len(a), base); P = np.stack([np.stack([a[:, 0], lo, a[:, 1]], 1), np.stack([b[:, 0], lo, b[:, 1]], 1), up(b), up(a)], 1); i = np.arange(len(a))[:, None] * 4
            G.add(P.reshape(-1, 3), np.repeat(n, 4, 0), np.stack([np.stack([0 * L, lo], 1), np.stack([L, lo], 1), np.stack([L, P[:, 2, 1]], 1), np.stack([0 * L, P[:, 3, 1]], 1)], 1).reshape(-1, 2), np.concatenate([i + [0, 1, 2], i + [0, 2, 3]]), wall)
    return top
def bazaar(G, num, gnd):
    """The Grand Bazaar on its real plan (OSM): every covered lane is a gable with skylights, the cells between the lanes are rows of small
    tiled gables of all heights, some hans have a court, the two bedestens carry lead domes. Every roof has a number of its own, from 900000."""
    O = pickle.load(open(f"{TMP}/osm.pkl", "rb")); A = {i: biggest(p) for p, t, i in O["area"] if i in (303807317, 303807318, 303803642)}; rng = np.random.default_rng(3); G.win = 1; k = [900000]; whole = A[303807317].buffer(0)
    def own(): k[0] += 1; G.num = k[0]
    wide = ("Kalpakç", "Yağlıkç", "Halıcı", "Keseci", "Fesçi", "Kuyumcu", "Kavaflar", "Terlikç"); lanes = []
    for g, t, i in O["line"]:
        if "highway" in t and t.get("tunnel") in ("building_passage", "covered") and g.intersects(whole.buffer(8)): n = t.get("name", ""); lanes.append((g.intersection(whole.buffer(1.5)), 7.2 if n.startswith("Kalpakç") else 5.6 if n.startswith(wide) else 4.4))
    halls = [(A[303807318], 5, 3, 11.6), (A[303803642], 5, 4, 10.2)]; hall = shapely.union_all([h[0] for h in halls]); cells = whole.difference(shapely.union_all([g.buffer(w / 2, cap_style="flat") for g, w in lanes])).difference(hall.buffer(.4, join_style="mitre")); inner = [p for p in pickle.load(open(f"{TMP}/bld_polys.pkl", "rb")) if p.intersects(whole)]; cells = cells.difference(shapely.union_all(inner).buffer(.15, join_style="mitre")).buffer(-.05, join_style="mitre")
    for p, nx, nz, h in halls:
        c, a = frame(p); y = float(gnd(*c)); G.place(c[0], c[1], y, a); G.num = num("Bedestens", (.46, .40, .32)); q = biggest(to_own(p, c, a).minimum_rotated_rectangle); G.prism(q, -5, h, T_STONE, T_LEAD, wins=lambda i, L: row(L, max(1, int(L / 7)), 1.2, h - 2.6, 1.6, 1)); G.cornice(q, h - .3, .4, .4); x0, z0, x1, z1 = q.bounds
        for i in range(nx):
            for j in range(nz): px, pz = (x1 - x0 - 2) / nx, (z1 - z0 - 2) / nz; G.kubbe((x0 + 1 + (i + .5) * px, z0 + 1 + (j + .5) * pz), min(px, pz) * .44, h, .8, min(px, pz) * .34, 24, .9, m=6)
        for u, v in ((x0 - 2.6, 0), (x1 + 2.6, 0)): G.box(u - 2.6, u + 2.6, -3.2, 3.2, -4, h - 3.4, T_STONE, T_LEAD)                    # gate houses
    for g, w in lanes:                                                                                                             # lanes: a gable that steps down the hill, a pair of skylights every few metres
        for l in shapely.get_parts(g):
            if l.geom_type != "LineString": continue
            for a_, b_ in zip(np.asarray(l.coords)[:-1], np.asarray(l.coords)[1:]):
                L = np.hypot(*(b_ - a_))
                if L < .8: continue
                m = max(1, round(L / 17)); d = (b_ - a_) / L; an = np.degrees(np.arctan2(d[1], d[0])); wl = w * rng.uniform(.98, 1.03)
                for j in range(m):
                    l0, l1 = L * j / m - (.6 if j == 0 else 0), L * (j + 1) / m + (.6 if j == m - 1 else 0); c = a_ + d * (l0 + l1) / 2; e = (l1 - l0) / 2; y = float(gnd(*c)); G.place(c[0], c[1], y, an); own(); y0 = 7.3 + .25 * (w > 5) + rng.uniform(-.12, .12); sl = rng.uniform(.50, .60); f = gable(G, shapely.box(-e, -wl / 2, e, wl / 2), -wl / 2, wl / 2, y0, sl, -4, T_TILE if rng.random() < .8 else T_LEAD)
                    for u in np.arange(-e + 1.6, e - 1.2, 3.4):
                        for s in (-1, 1): v = s * wl * .27; yy = float(f(np.array([[u, v]]))[0]); G.box(u - .55, u + .55, v - .35, v + .35, yy - .3, yy + .55, T_GLASS, T_LEAD)
    for cell in shapely.get_parts(cells):
        if cell.geom_type != "Polygon" or cell.area < 9: continue
        c, a = frame(cell); y = float(gnd(*c)); a += 90 * (cell.area > 260 and rng.random() < .4); q = biggest(to_own(cell, c, a)); r_ = q.minimum_rotated_rectangle
        if q.area > 1100: x0, z0, x1, z1 = q.bounds; cu, cv = q.representative_point().coords[0]; q = q.difference(shapely.box(cu - (x1 - x0) * .17, cv - (z1 - z0) * .17, cu + (x1 - x0) * .17, cv + (z1 - z0) * .17))      # a han with its court
        G.place(c[0], c[1], y, a); G.num = num("Grand Bazaar", (.44, .37, .30)); G.flat(q, 5.0, T_FLAT); x0, z0, x1, z1 = q.bounds; v = z0; lift = rng.uniform(-.5, .7)
        while v < z1 - .5:
            w = min(rng.uniform(4.4, 7.4), z1 - v); w = z1 - v if z1 - v - w < 2.4 else w; u = x0
            while u < x1 - .5:
                l = rng.uniform(7, 21); l = x1 - u if x1 - u - l < 3 else l; S = shapely.box(u + .04, v + .04, u + l - .04, v + w - .04).intersection(q); own(); t = rng.random(); y0 = 5.7 + lift + rng.uniform(0, 1.5)
                if S.area > 4:
                    if t < .88: f = gable(G, S, v + .04, v + w - .04, y0, rng.uniform(.30, .44), -5, T_TILE if t < .80 else T_METAL)
                    else: f = lambda k, y0=y0: np.full(len(k), y0); [G.prism(p, -5, y0, T_STONE, T_FLAT) for p in shapely.get_parts(S) if p.geom_type == "Polygon"]; e = S.buffer(-.22, join_style="mitre"); [G.prism(p, y0 - .1, y0 + .35, T_STONE, T_STONE) for p in shapely.get_parts(S.difference(e)) if p.geom_type == "Polygon" and p.area > .2]
                    for _ in range(int(rng.integers(1, 5)) if min(l, w) > 1.8 else 0):                                          # vents, chimneys, air conditioners, hatches
                        p = np.array([rng.uniform(u + .7, u + l - .7), rng.uniform(v + .7, v + w - .7)])
                        if not shapely.contains_xy(S.buffer(-.4), *p): continue
                        yy = float(f(p[None])[0]); b = rng.random(); s = (.22, .22, rng.uniform(.7, 1.5)) if b < .45 else (.55, .35, .6) if b < .75 else (.8, .6, .3); G.box(p[0] - s[0], p[0] + s[0], p[1] - s[1], p[1] + s[1], yy - .5, yy + s[2], T_CLUTTER if b < .45 else T_METAL if b < .75 else T_CLUTTER, T_CLUTTER if b < .75 else T_GLASS)
                    if t < .10 and l > 9: r = v + w / 2; yy = float(f(np.array([[u, r]]))[0]); [G.quad((u + 1, yy - .22, r + s * .75), (u + l - 1, yy - .22, r + s * .75), (u + l - 1, yy + .06, r), (u + 1, yy + .06, r), (0, 1, s * .3), T_GLASS) for s in (-1, 1)]      # a ridge of glass
                u += l
            v += w
    print("bazaar:", len(lanes), "lanes,", k[0] - 900000, "roofs")

def with_court(p, name):
    """madrasas have a courtyard even where the map shows none: two rows of domes around it, one row if it is small; returns the plan and the domes' radius"""
    if p.interiors or p.area < 470 or not any(w in str(name) for w in ("edrese", "ülliye", "Tekke", "Kervansaray", "Hat Sanat")): return p, None
    w = float(np.clip(.23 * p.area ** .5, 5.8, 9.4)); e = p.buffer(-w - 1.5, join_style="mitre").buffer(1.5, join_style="mitre"); return (p.difference(biggest(e)), 2.15 if w > 8.4 else min(2.7, (w - .9) / 2)) if e.area > 45 else (p, None)
def ahmed_tomb(G, num, gnd):
    """Sultan Ahmed's tomb after aerial photographs: domed cube behind a porch, a smaller domed room, a walled court and a house with a tiled roof; u runs south-west"""
    B = shapely.box; W = lambda n, *w: lambda i, L: [r for q in w for r in row(L, max(1, int(L / n)), *q)]; G.win = 2; G.place(-68.5, 159.4, float(gnd(-68.5, 159.4)), 128.5)
    G.prism(B(-9.7, -9.7, 9.3, 9.7), -4, 11.6, T_STONE, T_LEAD, wins=W(4.2, (1.35, 1.3, 2.5, 0), (1.25, 5.0, 2.4, 1), (1.0, 8.6, 1.6, 1))); G.cornice(shapely.geometry.polygon.orient(B(-9.7, -9.7, 9.3, 9.7)), 11.3, .35, .4); G.kubbe((-.2, 0), 7.5, 11.6, 1.7, 5.7, 32, 1.9, m=9)
    G.prism(B(-17.9, -10.3, -9.6, 10.3), -4, 6.6, T_STONE, T_LEAD); G.cornice(shapely.geometry.polygon.orient(B(-17.9, -10.3, -9.6, 10.3)), 6.3, .3, .5); [G.kubbe((-13.9, v), 2.35, 6.6, .5, 1.7, 18, .9) for v in (-6.7, 6.7)]; G.kubbe((-13.9, 0), 2.5, 7.0, .7, 1.9, 18, .9)
    G.wall((-17.97, 10.1), (-17.97, -10.1), -1, 6.2, [(20.2 * (j + .5) / 5, .1, 3.2, 5.2, 2) for j in range(5)], depth=2.4, glass=T_STONE)
    G.prism(B(9.2, -5.6, 21.5, 4.7), -4, 7.6, T_STONE, T_LEAD, wins=W(3.6, (1.1, 1.3, 2.1, 0), (.9, 5.0, 1.4, 1))); G.cornice(shapely.geometry.polygon.orient(B(9.2, -5.6, 21.5, 4.7)), 7.3, .3, .35); G.kubbe((15.6, -.4), 4.3, 7.6, .9, 3.2, 24, 1.3, m=6)
    G.prism(B(12.5, -14.6, 25.5, -5.6), -4, 4.4, T_STONE, T_LEAD, wins=W(3.0, (1.0, 1.2, 1.8, 0)))
    yard = B(21.4, -14.8, 53.0, 3.0); G.prism(yard.difference(B(20, -14.1, 52.3, 2.3)), -4, 3.3, T_STONE, T_STONE)
    h = shapely.geometry.polygon.orient(shapely.union(B(34.5, -14.9, 53.2, 6.4), B(45.6, 6, 53.2, 10.9))); G.prism(h, -4, 5.6, T_STONE, None, wins=W(2.9, (1.1, 1.2, 1.9, 0))); G.cornice(h, 5.35, .25, .3); G.num = num("Sultan Ahmed's precinct, tiles", (.40, .17, .10)); hip(G, B(34.5, -14.9, 53.2, 6.4), 5.6, .42, T_TILE, .6); hip(G, B(45.6, 3, 53.2, 10.9), 5.55, .42, T_TILE, .5)
def historic(G, num, gnd):
    rng = np.random.default_rng(5); A = {"tomb": (.52, .49, .43), "bath": (.47, .42, .36), "domed": (.50, .45, .38), "kitchen": (.50, .44, .37), "harem": (.52, .46, .39)}; n = {}
    for p, k, i, name in pickle.load(open(f"{TMP}/historic.pkl", "rb")):
        p = biggest(p); c = p.representative_point(); y = float(gnd(c.x, c.y)); n[k] = n.get(k, 0) + 1; j = i % 3; G.num = num(f"Historic {k} {j}", tuple(round(v * (.88 + .12 * j), 3) for v in A[k]))
        if i == 103953125: ahmed_tomb(G, num, gnd)
        elif k == "tomb": tomb(G, p, y, rng)
        elif k == "bath": domed(G, p, y, 5.6, 5.4, .06, rng, .9, 1.4)
        elif i == 103953128: domed(G, with_court(shapely.Polygon([(-86.9, 210.3), (-58.6, 231.7), (-31.9, 196.9), (-60.2, 175.4)]), name)[0], y, 6.2, 2.15, .6, rng, gnd=gnd); domed(G, shapely.Polygon([(-60.3, 175.6), (-51.9, 182), (-46.4, 174.8), (-54.8, 168.4)]), y, 9.0, 3.9, 0, rng, .9, 1.3)
        elif k == "domed" and with_court(p, name)[1]: q, r = with_court(p, name); domed(G, q, y, 6.2 if p.area > 1300 else 5.2, r, .5, rng, gnd=gnd)
        elif k == "domed": domed(G, p, y, 9.5 if i == 24234971 else 6.4 if p.area > 1300 else 5.4, 3.0 if i == 24234971 else 2.75, 0 if i == 24234971 else .5, rng, gnd=gnd)
        elif k == "harem": rooms(G, p, y - 1, rng)
        else:                                                                                    # palace kitchens: twenty domes and tall chimneys
            c, a = frame(p); G.place(c[0], c[1], y, a); q = biggest(to_own(p, c, a).simplify(.3)); G.prism(q, -6, 7.0, T_STONE, T_LEAD, wins=lambda i, L: openings(L, 7) if L > 2.4 else ()); x0, z0, x1, z1 = q.bounds; e = q.buffer(-4.6); e = max(shapely.get_parts(e), key=shapely.area); zc = z1 if gnd(*(G.world(0, 0, z1)[[0, 2]])) < gnd(*(G.world(0, 0, z0)[[0, 2]])) else z0; s = np.sign(zc)
            for u in np.arange(x0 + 8, x1 - 8, 8.6):
                for v in (zc - s * 6.0, zc - s * 14.4):
                    if shapely.contains_xy(q, u, v): G.lathe((u, v), [(3.7, 6.8), (3.7, 8.4), (3.9, 8.5), (3.2, 9.4)], 8, T_LEAD, phase=PI / 8); G.dome((u, v), 3.2, 9.3, 2.2, 24, 6)
                    if shapely.contains_xy(q, u, v): G.lathe((u + (4.3 if v == zc - s * 6.0 else -4.3), v), [(1.25, 6.8), (1.05, 13.2), (1.3, 13.4), (1.3, 14.0), (.9, 14.4), (.1, 16.2)], 8, T_STONE, phase=PI / 8)
    print("historic", n)
def city_mosques(G, num, gnd):
    from mosques import mosque
    rng = np.random.default_rng(8); D = pickle.load(open(f"{TMP}/osm.pkl", "rb")); f = lambda v: float(str(v).split()[0]) if str(v or "").split() and str(v).split()[0].replace(".", "").isdigit() else np.nan
    M = [(p.centroid, f(t.get("height"))) for p, t, i in D["area"] if t.get("tower:type") == "minaret"] + [(shapely.Point(p) if not hasattr(p, "x") else p, f(t.get("height"))) for p, t, i in D["node"] if t.get("tower:type") == "minaret"]; tr = shapely.STRtree([m[0] for m in M]); L = pickle.load(open(f"{TMP}/mosques.pkl", "rb")); used = 0; cnt, tri = [0] * 3, [0] * 3
    cols = [(.55, .52, .46), (.60, .56, .49), (.50, .45, .38), (.62, .60, .56), (.46, .36, .28)]
    for i, (p, name, oid, H) in enumerate(L):
        p = biggest(p); c = p.representative_point(); d = np.hypot(c.x, c.y)
        if p.area < 34: continue
        t0 = G.tris(); q = 2 if d < 900 else 1 if d < 2100 else 0; far = d > 5600; mn = [((M[k][0].x, M[k][0].y), M[k][1]) for k in tr.query(p.buffer(9), predicate="contains")]; used += len(mn); j = 4 if any(b in name for b in BYZANTINE) else (oid or i) % 4; G.num = num(f"Mosques {j}", cols[j]); y_ = float(gnd(c.x, c.y)) + .1
        if far: tiny_mosque(G, p, y_, rng); cnt[q] += 1; tri[q] += G.tris() - t0; continue
        small_mosque(G, p, name, y_, q, rng, mn, H); cnt[q] += 1; tri[q] += G.tris() - t0
    print("by detail", [(q, cnt[q], tri[q]) for q in range(3)]); print("mosques", len(L), "tagged minarets used", used)
