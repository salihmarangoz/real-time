"""Bridges: the 15 July Martyrs (Bosphorus) and Fatih Sultan Mehmet suspension bridges, Galata, Atatürk, metro and Haliç bridges."""
from geo import *
PI = np.pi
def along(G, A, B, y=0): A, B = arr(*A), arr(*B); G.win = 2; G.place(A[0], A[1], y, np.degrees(np.arctan2(*(B - A)[::-1]))); return float(np.hypot(*(B - A)))
def deck(G, us, ys, sec, top, side=T_METAL, tops=None):
    """sweep a cross-section [(v, dy)...] (closed, the first two points are the top edge) along u with heights ys; tops = [(v0, v1, type, lift)] paints lanes"""
    us, ys = np.asarray(us, float), np.asarray(ys, float); k = len(sec); arc = np.r_[0, np.cumsum(np.hypot(np.diff(us), np.diff(ys)))]
    for i in range(k):
        a, b = sec[i], sec[(i + 1) % k]; ty = top if i == 0 else side
        if i == 0 and tops: continue
        n = arr(0, a[0] - b[0], b[1] - a[1]); m = arr(0, (a[1] + b[1]) / 2 - np.mean([p[1] for p in sec]), (a[0] + b[0]) / 2); n = -n if n @ m < 0 else n; n = n / np.linalg.norm(n); P = np.concatenate([np.stack([us, ys + a[1], np.full(len(us), a[0])], 1), np.stack([us, ys + b[1], np.full(len(us), b[0])], 1)]); w = np.hypot(b[0] - a[0], b[1] - a[1]); j = np.arange(len(us) - 1); N = len(us)
        G.add(P, np.tile(n, (2 * N, 1)), np.concatenate([np.stack([arc, 0 * arc], 1), np.stack([arc, 0 * arc + w], 1)]), np.concatenate([np.stack([j, j + 1, N + j + 1], 1), np.stack([j, N + j + 1, N + j], 1)]), ty)
    for v0, v1, ty, lift in tops or ():
        P = np.concatenate([np.stack([us, ys + lift, np.full(len(us), v0)], 1), np.stack([us, ys + lift, np.full(len(us), v1)], 1)]); j = np.arange(len(us) - 1); N = len(us); G.add(P, np.tile([0, 1, 0], (2 * N, 1)), np.concatenate([np.stack([arc, 0 * arc + v0], 1), np.stack([arc, 0 * arc + v1], 1)]), np.concatenate([np.stack([j, j + 1, N + j + 1], 1), np.stack([j, N + j + 1, N + j], 1)]), ty)
def rails(G, us, ys, v, h=1.1, w=.08, posts=0.):
    for dy in (h, h * .5): deck(G, us, np.asarray(ys) + dy, [(v - w / 2, 0), (v + w / 2, 0), (v + w / 2, -w), (v - w / 2, -w)], T_METAL)
    if posts:
        for u in np.arange(us[0], us[-1], posts): y = float(np.interp(u, us, ys)); G.beam((u, y, v), (u, y + h, v), .06, .06)
def ramps(G, gnd, L, f, slope=.05, reach=420):
    """profile over the bridge, continued at both ends until it meets the ground"""
    u = list(np.linspace(0, L, 121)); y = [f(x) for x in u]; g = lambda x: float(gnd(*G.world(x, 0, 0)[[0, 2]]))
    for s, e in ((-1, 0.), (1, L)):
        x, h = e, f(e)
        while h > g(x) + .15 and abs(x - e) < reach: x += s * 12; h -= 12 * slope; (u.insert(0, x), y.insert(0, h)) if s < 0 else (u.append(x), y.append(h))
    return np.array(u), np.array(y)
def cars(G, us, ys, lanes, gap, speed, rng=np.random.default_rng(4)):
    """traffic on a deck: lanes = [(v, direction)]; collected in CARS as x y z dirx dirz speed"""
    for v, d in lanes:
        u = us[0]
        while u < us[-1]:
            u += rng.exponential(gap) + 7
            if u < us[-1]: a, b = G.world(u, float(np.interp(u, us, ys)), v), G.world(u + d, 0, v); CARS.append((*a, b[0] - a[0], b[2] - a[2], speed * rng.uniform(.7, 1.15)))
CARS = []
def pier(G, u, v, y0, y1, r=1.1, n=10, ty=T_STONE): G.lathe((u, v), [(r, y0), (r, y1)], n, ty)
def suspension(G, num, gnd, name, A, B, t0, t1, ytow, ymid, yend, hw, legs, beams, sag_low, lamps, led=None, hang=17.9):
    st = num(f"{name}, steel", (.44, .45, .47)); G.num = st; L = along(G, A, B); c = (t0 + t1) / 2; sp = t1 - t0; g = lambda x: float(gnd(*G.world(x, 0, 0)[[0, 2]])); f = lambda u: float(np.interp(u, [0, t0, c - sp * .25, c, c + sp * .25, t1, L], [yend[0], ymid - 5.2, ymid - 1.3, ymid, ymid - 1.3, ymid - 5.2, yend[1]]))
    us, ys = ramps(G, gnd, L, f); deck(G, us, ys, [(-hw, 0), (hw, 0), (hw, -.45), (hw - 5.6, -3.0), (-hw + 5.6, -3.0), (-hw, -.45)], T_ASPHALT, tops=[(-hw, -hw + 2.7, T_PAVING, .12), (-hw + 2.7, -.6, T_ASPHALT, 0), (-.6, .6, T_PAVING, .25), (.6, hw - 2.7, T_ASPHALT, 0), (hw - 2.7, hw, T_PAVING, .12)])
    for v in (-hw + .1, hw - .1): rails(G, us, ys, v, 1.35, .10, 3.0)
    for v in (-hw + 2.7, -.45, .45, hw - 2.7): rails(G, us, ys, v, .8, .22)
    vl, wl, ul = legs
    for t in (t0, t1):
        gy = min(0., g(t)) if g(t) < 3 else g(t) - 2
        for s in (-1, 1):
            lo = arr(s * (vl + 2.2), wl * 1.0, ul * 1.12); hi = arr(s * vl, wl * .82, ul * .8); r = [[(t + k * a[2] / 2, y, a[0] + m * a[1] / 2) for k, m in ((-1, -1), (1, -1), (1, 1), (-1, 1))] for a, y in ((lo, gy - 3), (hi, ytow))]; G.loft([np.array(r[0]), np.array(r[1])], T_METAL); G.flat(shapely.Polygon([(p[0], p[2]) for p in r[1]]), ytow, T_METAL); G.prism(shapely.box(t - ul, s * (vl + 2.2) - wl, t + ul, s * (vl + 2.2) + wl), gy - 6, max(gy + 1.5, 3.5), T_STONE, T_STONE); G.box(t - 2.2, t + 2.2, s * vl - 1.4, s * vl + 1.4, ytow, ytow + 2.6, T_METAL)
            G.light(t, ytow + 3.2, s * vl, (1.0, .04, .03), 1.6)
        for y, h in beams: w = vl + 2.2 * (ytow - y) / ytow - wl * .3; G.box(t - ul * .36, t + ul * .36, -w, w, y, y + h, T_METAL, T_METAL, True)
    for s in (-1, 1):
        u = np.linspace(t0, t1, 73); y = sag_low + (ytow + 1.6 - sag_low) * ((u - c) / (sp / 2)) ** 2; G.tube(np.stack([u, y, np.full(73, s * vl)], 1), .33, 6)
        for t, e, ye in ((t0, us[0] * .55 if us[0] < -30 else -40, None), (t1, L + (us[-1] - L) * .55 if us[-1] > L + 30 else L + 40, None)): ye = max(g(e), float(np.interp(e, us, ys)) - 1) + 1.5; q = np.linspace(0, 1, 13); G.tube(np.stack([t + (e - t) * q, (ytow + 1.6) + (ye - ytow - 1.6) * q - 9 * q * (1 - q), np.full(13, s * vl)], 1), .33, 6)
        n = int(sp / hang)
        for x in t0 + (np.arange(1, n)) * sp / n:
            yc = sag_low + (ytow + 1.6 - sag_low) * ((x - c) / (sp / 2)) ** 2; yd = f(x)
            if yc - yd > 1.5: G.tube([(x, yd - .3, s * vl), (x, yc, s * vl)], .07, 3)
            if led and yc - yd > 3: k = max(2, int((yc - yd) / 6)); [G.light(x, yd + (yc - yd) * (j + .5) / k, s * vl, led[int(abs(x - c) / 60) % len(led)], .7) for j in range(k)]
        for x in np.linspace(t0, t1, 91): yc = sag_low + (ytow + 1.6 - sag_low) * ((x - c) / (sp / 2)) ** 2; G.light(x, yc + .5, s * vl, (.80, .88, 1.0), .5)
    G.num = num(f"{name}, concrete", (.40, .39, .37))                                          # approach viaducts
    for u in np.r_[np.arange(us[0] + 30, t0 - 25, 42), np.arange(t1 + 30, us[-1] - 20, 42)]:
        y = float(np.interp(u, us, ys)); h = g(u)
        if y - h > 5: [pier(G, u, v, h - 3, y - 2.9, 1.5) for v in (-hw * .55, hw * .55)]; G.box(u - 1.3, u + 1.3, -hw * .8, hw * .8, y - 4.6, y - 2.9, T_STONE, T_STONE, True)
    G.num = st
    for u in np.arange(us[0] + 12, us[-1], 36):
        y = float(np.interp(u, us, ys))
        for s in (-1, 1): G.beam((u, y, s * (hw - 2.4)), (u, y + 11.5, s * (hw - 2.4)), .22, .22); G.beam((u, y + 11.5, s * (hw - 2.4)), (u, y + 12.1, s * (hw - 5.2)), .14, .10); G.light(u, y + 12.0, s * (hw - 5.2), lamps[0], lamps[1])
    n = int((hw - 3.6) / 3.6); cars(G, us, ys, [(s * (2.3 + 3.6 * k), s) for k in range(n) for s in (-1, 1)], 24, 13); return us, ys, f
def galata(G, num, gnd):
    st = num("Galata Bridge, steel", (.30, .34, .36)); bl = num("Galata Bridge, towers", (.42, .58, .64)); cc = num("Galata Bridge, concrete", (.38, .37, .35)); lit = num("Galata Bridge, restaurants", (.30, .20, .13)); NUM_EMIT[lit] = (.16, .092, .040)
    L = along(G, (-509.5, -1094.5), (-289.0, -1499.5)); hw = 21.0; m = L / 2; f = lambda u: float(np.interp(u, [0, 60, m - 44, m, m + 44, L - 60, L], [2.3, 6.3, 8.2, 8.7, 8.2, 6.3, 2.3])); us = np.linspace(0, L, 93); ys = np.array([f(u) for u in us]); G.num = st
    deck(G, us, ys, [(-hw, 0), (hw, 0), (hw, -.5), (hw - 1.5, -1.3), (-hw + 1.5, -1.3), (-hw, -.5)], T_ASPHALT, tops=[(-hw, -hw + 5, T_PAVING, .15), (-hw + 5, -3.6, T_ASPHALT, 0), (-3.6, 3.6, T_PAVING, .06), (3.6, hw - 5, T_ASPHALT, 0), (hw - 5, hw, T_PAVING, .15)])
    for v in (-hw + .1, hw - .1): rails(G, us, ys + .15, v, 1.15, .09, 1.5)
    for v in (-1.75, -.3, .3, 1.75): deck(G, us, ys + .075, [(v - .04, 0), (v + .04, 0), (v + .04, -.03), (v - .04, -.03)], T_METAL)
    for u0, u1 in ((44, m - 46), (m + 46, L - 44)):                                             # lower level: walkways and restaurants
        x = np.linspace(u0, u1, 41); top = np.array([f(u) for u in x])
        for s in (-1, 1):
            G.num = cc; a, b = sorted((s * 7.0, s * 25.0)); deck(G, x, np.full(41, 1.55), [(a, 0), (b, 0), (b, -.9), (a, -.9)], T_PAVING, T_STONE); G.num = st; rails(G, x, np.full(41, 1.55), s * 24.9, 1.05, .08, 2.0); G.num = lit
            for v in (9.2, 19.0):
                for i in range(40):
                    y = min(top[i], top[i + 1]) - 1.35; w = x[i + 1] - x[i]; sg = s if v > 10 else -s; G.quad((x[i], 1.55, s * v), (x[i + 1], 1.55, s * v), (x[i + 1], 2.35, s * v), (x[i], 2.35, s * v), (0, 0, sg), T_CLUTTER); G.quad((x[i], 2.35, s * v), (x[i + 1], 2.35, s * v), (x[i + 1], y, s * v), (x[i], y, s * v), (0, 0, sg), T_GLASS, [(0, -2), (w, -2), (w, -1), (0, -1)])
                    G.beam((x[i], 1.55, s * v), (x[i], y, s * v), .14, .14, T_CLUTTER)
            for i in range(0, 40, 1): G.light(x[i], 3.6, s * 20.6, (1.0, .66, .34), .10)
            G.num = cc
            for u in np.arange(u0 + 8, u1, 21): [pier(G, u, s * v, -6, .7, .9, 10) for v in (9.5, 17, 23)]
    G.num = cc; [pier(G, u, v, -6, f(u) - 1.2, 1.2) for u in (18, 34, L - 34, L - 18) for v in (-15, -5, 5, 15)]; G.box(m - 52, m - 44, -20, 20, -6, 5.6, T_STONE); G.box(m + 44, m + 52, -20, 20, -6, 5.6, T_STONE)
    for u in (m - 53, m + 53):
        for s in (-1, 1):
            G.num = cc; pier(G, u, s * 26.5, -6, 1.5, 10.5, 24); G.lathe((u, s * 26.5), [(10.5, 1.5), (0, 1.52)], 24, T_PAVING); G.num = bl; v0, v1 = sorted((s * 22.0, s * 29.5)); G.win = 2
            w = [(5.6, 6.2, 6.2, 7.4, 1)]; G.wall((u - 5.6, v0), (u + 5.6, v0), 1.5, 15.8, w, T_METAL, back=7.5, glass=None); G.box(u - 5.6, u + 5.6, v0, v1, 15.4, 15.8, T_METAL); [G.quad((x, 1.5, v0), (x, 1.5, v1), (x, 15.8, v1), (x, 15.8, v0), (sg, 0, 0), T_METAL) for x, sg in ((u - 5.6, -1), (u + 5.6, 1))]; G.box(u - 3.4, u + 3.4, v0 + 1, v1 - 1, 15.8, 18.6, T_METAL)
            for z in np.arange(2.8, 6.0, 1.1): G.quad((u - 4.6, z, v1 + .03 if s > 0 else v0 - .03), (u + 4.6, z, v1 + .03 if s > 0 else v0 - .03), (u + 4.6, z + .55, v1 + .03 if s > 0 else v0 - .03), (u - 4.6, z + .55, v1 + .03 if s > 0 else v0 - .03), (0, 0, s), T_GLASS)
            G.flood((u + 9, 2, s * 33), (u, 11, s * 27), (.55, .80, 1.0), 2.6, 38); G.light(u, 19, s * 26, (1.0, .05, .03) if s > 0 else (.1, 1.0, .35), .4)
    cars(G, us, ys, [(s * (5.6 + 3.4 * k), s) for k in range(3) for s in (-1, 1)], 20, 9); G.num = st
    for u in np.arange(10, L - 5, 30):
        for s in (-1, 1): y = f(u); G.beam((u, y, s * 16.3), (u, y + 10, s * 16.3), .2, .2); G.beam((u, y + 10, s * 16.3), (u, y + 10.4, s * 13.6), .12, .1); G.light(u, y + 10.2, s * 13.6, (1.0, .58, .22), 2.4)
    for u in np.arange(25, L, 40): y = f(u); G.beam((u, y, 0), (u, y + 7.5, 0), .22, .22); G.beam((u, y + 6.4, -2.4), (u, y + 6.4, 2.4), .08, .08)
    for v in (-1.0, 1.0): G.tube(np.stack([us, ys + 5.6, np.full(len(us), v)], 1), .02, 3)
def ataturk(G, num, gnd):
    G.num = num("Atatürk Bridge", (.36, .37, .38)); L = along(G, (-1292.5, -1626.0), (-858.0, -1892.0)); hw = 12.6; f = lambda u: float(np.interp(u, [0, 45, 70, L - 70, L - 45, L], [2.4, 4.6, 5.0, 5.0, 4.6, 3.8])); us = np.linspace(0, L, 60); ys = np.array([f(u) for u in us])
    deck(G, us, ys, [(-hw, 0), (hw, 0), (hw, -.6), (hw - 1, -1.5), (-hw + 1, -1.5), (-hw, -.6)], T_ASPHALT, tops=[(-hw, -hw + 2.6, T_PAVING, .15), (-hw + 2.6, hw - 2.6, T_ASPHALT, 0), (hw - 2.6, hw, T_PAVING, .15)]); [rails(G, us, ys + .15, v, 1.1, .08, 2.0) for v in (-hw + .1, hw - .1)]
    cars(G, us, ys, [(s * (2 + 3.4 * k), s) for k in range(3) for s in (-1, 1)], 26, 12)
    for u in np.arange(62, L - 55, 20.5): G.box(u - 4.5, u + 4.5, -12, 12, -1.5, 1.9, T_METAL); [G.box(u - 3, u + 3, v - .5, v + .5, 1.9, 3.6, T_METAL) for v in (-8, 0, 8)]
    for u in np.arange(12, L, 27):
        for s in (-1, 1): y = f(u); G.beam((u, y, s * 10.2), (u, y + 9, s * 10.2), .18, .18); G.beam((u, y + 9, s * 10.2), (u, y + 9.4, s * 7.8), .12, .1); G.light(u, y + 9.2, s * 7.8, (1.0, .56, .20), 2.2)
def metro(G, num, gnd):
    G.num = num("Golden Horn Metro Bridge", (.66, .67, .68)); L = along(G, (-1217.0, -1218.5), (-677.0, -1961.5)); m = L / 2 + 8; hw = 6.3; us = np.linspace(0, L, 80); ys = np.full(80, 13.2); deck(G, us, ys, [(-hw, 0), (hw, 0), (hw, -.5), (2.2, -3.8), (-2.2, -3.8), (-hw, -.5)], T_CLUTTER); [rails(G, us, ys, v, 1.2, .1, 4.0) for v in (-hw + .1, hw - .1)]
    for v in (-2.9, -1.5, 1.5, 2.9): deck(G, us, ys + .16, [(v - .04, 0), (v + .04, 0), (v + .04, -.16), (v - .04, -.16)], T_METAL)
    for u in (m - 90, m + 90):
        y = np.linspace(-6, 65, 15); r = np.interp(y, [-6, 13, 40, 65], [2.6, 2.3, 1.5, .35]); G.lathe((u, 0), list(zip(r, y)), 14, T_METAL, smooth=True); G.box(u - 5, u + 5, -9, 9, -6, 2.0, T_STONE); G.light(u, 65.6, 0, (1.0, .05, .03), .8)
        for k in range(9):
            for s in (-1, 1): h = 62 - k * 3.4; e = u + s * (82 - k * 7.6); [G.tube([(u, h, 0), (e, 13.2, v)], .07, 3) for v in (-5.8, 5.8)]
        for a in (.8, 2.4, 3.9, 5.5): G.flood((u + 7 * np.cos(a), 14, 5.4 * np.sin(a)), (u, 44, 0), (.82, .90, 1.0), 2.4, 22)
    G.box(m - 60, m + 60, -8.5, 8.5, 12.8, 13.3, T_PAVING); us2 = np.linspace(m - 60, m + 60, 25); deck(G, us2, np.full(25, 18.6), [(-8.6, 0), (8.6, 0), (8.6, -.35), (-8.6, -.35)], T_METAL); [G.beam((u, 13.2, v), (u, 18.4, v), .16, .16) for u in us2[::2] for v in (-8, 8)]; [G.light(u, 17.9, v, (.92, .96, 1.0), .35) for u in us2[::2] for v in (-5, 5)]
    for u in np.r_[np.arange(35, m - 110, 38), np.arange(m + 128, L - 20, 38)]: pier(G, u, 0, -6, 9.8, 1.5, 12)
def halic(G, num, gnd):
    G.num = num("Haliç Bridge", (.42, .41, .39))
    for off, hw, r0, r1 in ((0, 16.5, 0, 1), (30, 9, .16, .82), (-30, 9, .16, .82)):
        L = along(G, (-3288.5, -3504.0), (-2764.5, -4345.0)); g = lambda x: float(gnd(*G.world(x, 0, off)[[0, 2]])); us = np.linspace(L * r0, L * r1, 61); top = lambda u: float(np.interp(u, [0, L * .24, L * .76, L], [g(0) + .4, 22.0, 22.0, g(L) + .4])); ys = np.array([top(u) for u in us])
        deck(G, us, ys, [(off - hw, 0), (off + hw, 0), (off + hw, -.6), (off + hw - 3, -3.2), (off - hw + 3, -3.2), (off - hw, -.6)], T_ASPHALT, T_STONE); [rails(G, us, ys, off + v, 1.0, .12) for v in (-hw + .2, hw - .2)]
        cars(G, us, ys, [(off + s * (2.2 + 3.5 * k), s if not off else np.sign(off)) for k in range(4 if not off else 2) for s in (-1, 1)], 24, 17)
        for u in np.arange(us[0] + 25, us[-1] - 15, 62):
            if top(u) - g(u) > 5: [pier(G, u, off + v, -8, top(u) - 3.1, 1.6, 10) for v in ((-hw * .5, hw * .5))]
        for u in np.arange(us[0] + 10, us[-1], 34): y = top(u); G.beam((u, y, off), (u, y + 11, off), .25, .25); [G.light(u, y + 11, off + s * 3, (1.0, .60, .24) if off else (1.0, .80, .58), 3.2) for s in (-1, 1)]
NUM_EMIT = {}
def all_bridges(G, num, gnd):
    white = (.82, .86, 1.0)                                      # in white: its red and blue nights would break the colours of the storm
    suspension(G, num, gnd, "15 July Martyrs Bridge", (4265.5, -4734.5), (5228.5, -3515.0), 231, 1305, 165, 67, (55, 52), 16.7, (15.2, 5.2, 7.0), ((156, 5.5), (108, 5.0), (50, 6.0)), 72.0, ((.88, .94, 1.0), 3.0), (white,))
    for t in (231, 1305):
        for s in (-1, 1):
            for du in (-9, 9): G.flood((t + du, 62, s * 19), (t, 120, s * 15.5), white, 110, 20); G.flood((t + du, 4, s * 22), (t, 40, s * 17), white, 55, 22)
    suspension(G, num, gnd, "Fatih Sultan Mehmet Bridge", (6414.5, -9178.5), (7573.0, -9250.0), 36, 1126, 168, 67, (62, 60), 19.7, (18.0, 4.5, 6.0), ((160, 5), (112, 5)), 74.0, ((1.0, .62, .26), 3.6), (white,))
    galata(G, num, gnd); ataturk(G, num, gnd); metro(G, num, gnd); halic(G, num, gnd)
