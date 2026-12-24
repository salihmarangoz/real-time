"""The imperial mosques: one parametric builder, fed with plan data measured from OSM and with heights from the literature.
Local axes: u towards the prayer wall (qibla), v to the right; y = 0 at the threshold of the court."""
from geo import *
PI = np.pi

def main_dome(G, c, R, crown, hd, n, q=2, rise=None, ribs=0):
    """dome on a drum with n windows between small buttresses; returns the height of the drum's foot"""
    rise = rise or .68 * R; yd = crown - rise; yb = yd - hd; w = TAU * R / n
    G.drum(c, R, yb, yd, n, win=(w * .44, hd * .16, hd * .68, 1), pier=R * .085, piery=yd - hd * .08, depth=.4, bars=.55 if q > 1 else False)
    G.lathe(c, [(R, yd - .5), (R * 1.045, yd - .12), (R * 1.045, yd + .18), (R * .985, yd + .32)], n * 2, T_STONE)
    G.dome(c, R * .985, yd + .25, rise - .25, n * (4 if q > 1 else 2), 13 if q > 1 else 8, ribs=(ribs or n) if q > 1 else 0, rib=.004); G.finial(c, crown - .1, R * .36, 12); return yb
def half_dome(G, c, a, r, top, q=2, ex=(-1, 0, 1), rex=.46, n=13, rise=None, wh=.30, span=1.02):
    """half dome towards angle a with its crown of windows, and smaller exedrae below it; returns the height of its foot"""
    rise = rise or .64 * r; ys = top - rise; yb = ys - wh * r; w = PI * r / n; a0, a1 = a - PI / 2 * span, a + PI / 2 * span
    G.drum(c, r, yb, ys, n, win=(w * .42, wh * r * .16, wh * r * .66, 1), a0=a0, a1=a1, pier=r * .06, piery=ys - .25, depth=.35, bars=.55 if q > 1 else False)
    G.lathe(c, [(r, ys - .4), (r * 1.05, ys - .1), (r * 1.05, ys + .14), (r * .985, ys + .25)], 40, T_STONE, a0, a1); G.dome(c, r * .985, ys + .2, rise - .2, 40 if q > 1 else 24 if q else 14, 8 if q > 1 else 5, a0=a0, a1=a1, ribs=0)
    for k in ex:
        b = a + k * (1.02 if len(ex) == 3 else 1.55); e = (c[0] + r * .80 * np.cos(b), c[1] + r * .80 * np.sin(b)); re = r * rex; t = yb + .25; rs = .58 * re; y1 = t - rs; y0 = y1 - .5 * re - .6
        G.drum(e, re, y0, y1, 9, win=(re * .30, re * .16, re * .42 + .2, 1), a0=b - 1.75, a1=b + 1.75, depth=.3); G.lathe(e, [(re, y1 - .3), (re * 1.07, y1), (re * 1.07, y1 + .15), (re * .98, y1 + .22)], 24, T_STONE, b - 1.75, b + 1.75); G.dome(e, re * .98, y1 + .18, rs, 22 if q > 1 else 12, 5 if q > 1 else 4, a0=b - 1.75, a1=b + 1.75)
    return yb
def tiers(L, y0, y1, step=3.7, tier=4.3, w=1.25, margin=1.2):
    """rows of windows: rectangular with iron grilles below, pointed above"""
    n = max(1, int((L - 2 * margin) / step)); m = max(1, int((y1 - y0 - 1.0) / tier)); h = (y1 - y0 - .8) / m; r = []
    for j in range(m): r += row(L, n, w, y0 + .8 + j * h + h * .12, min(2.7, h * .62), 0 if j == 0 else 2, margin)
    return r
def stone_box(G, r, y0, y1, yw, q=2, roof=T_LEAD, corn=.45, **k):
    """hall walls with window tiers from yw up, cornice and lead roof; r = (u0, u1, v0, v1)"""
    b = shapely.box(r[0], r[2], r[1], r[3]); G.prism(b, y0, y1, T_STONE, roof, wins=lambda i, L: tiers(L, .5 if i == 0 else yw, y1, **k), bars=.45 if q > 1 else False); G.cornice(shapely.geometry.polygon.orient(b), y1 - .45, .55, corn)
def fin2(G, p0, p1, w, y0, ya, yb, steps=3):
    """stepped buttress wall from the weight tower at p0 (height ya) out to p1 (height yb)"""
    p0, p1 = arr(*p0), arr(*p1); d = (p1 - p0); L = np.hypot(*d); d /= L; o = arr(-d[1], d[0]) * w / 2
    for i in range(steps):
        a, b = p0 + d * L * i / steps, p0 + d * L * (i + 1) / steps; y = ya + (yb - ya) * (i + .35) / (steps - .3); G.prism(shapely.Polygon([a - o, b - o, b + o, a + o]), y0, y, T_STONE, T_LEAD)
def great_arch(G, a, b, y0, ys, r, top, rows, deep=.9, q=2, step=True):
    """wall under a great arch between two piers: a -> b in plan, arch of radius r springing at ys, window tiers inside, stepped top"""
    a, b = arr(*a), arr(*b); L = np.hypot(*(b - a)); d = (b - a) / L; o = arr(d[1], -d[0]); k = 8
    if step: t = np.linspace(0, PI, 2 * k + 1); prof = [(0, ys + r * .35)] + [(L / 2 - (r + 1.5) * np.cos(x), min(top, ys + (r + 1.6) * np.sin(x))) for x in t[1:-1] if ys + (r + 1.6) * np.sin(x) > ys + r * .35 and 0 < L / 2 - (r + 1.5) * np.cos(x) < L] + [(L, ys + r * .35)]
    else: prof = top
    G.wall(a, b, y0, prof, [(L / 2, ys - r * .9, 2 * r, r * 1.9, 1)], depth=deep, glass=None); w = []
    for y, n, ww, h in rows:                                                              # window rows; those that would cross the arch are left out
        s = min(1, np.sqrt(max(.02, 1 - (max(0, y + h - ys) / r) ** 2))) * r * .93; w += [(L / 2 + x, y, ww, h, 1) for x in (np.arange(n) - (n - 1) / 2) * (2 * s / n) if abs(x) + ww / 2 < s]
    G.wall(a - o * deep, b - o * deep, y0, ys + r, w, depth=.4, bars=.5 if q > 1 else False)
    if step:
        for (x0, y_0), (x1, y_1) in zip(prof[:-1], prof[1:]): p, s_ = a + d * x0, a + d * x1; G.quad((p[0], y_0, p[1]), (s_[0], y_1, s_[1]), (s_[0] - o[0] * 2.6, y_1, s_[1] - o[1] * 2.6), (p[0] - o[0] * 2.6, y_0, p[1] - o[1] * 2.6), (-d[0] * (y_1 - y_0), x1 - x0, -d[1] * (y_1 - y_0)), T_LEAD)

def court(G, outer, opening, h, pitch, q=2, portal=True, fountain=4.0, hall_side=None, yb=-6):
    """courtyard: outer walls with two rows of windows, domed arcades around the opening, portals, ablution fountain"""
    U0, U1, V0, V1 = outer; u0, u1, v0, v1 = opening; o = shapely.box(U0, V0, U1, V1); i = shapely.box(u0, v0, u1, v1)
    c = [(U0, V0), (U1, V0), (U1, V1), (U0, V1)]
    for k in range(4):
        if k != 1: a, b = c[k], c[(k + 1) % 4]; L = abs(a[0] - b[0]) + abs(a[1] - b[1]); G.wall(a, b, yb, h, [w for w in tiers(L, 0, h, 3.9, (h - 1.1) / 2) if not (k == 3 and abs(w[0] - L / 2) < 4.2)], bars=.45 if q > 1 else False)
    G.cornice(shapely.geometry.polygon.orient(o), h - .4, .5, .35); G.flat(o.difference(i), h, T_LEAD); r = [(u0, v0), (u0, v1), (u1, v1), (u1, v0)]     # inner ring runs clockwise: outside is the open court
    for k in range(4):
        a, b = arr(*r[k]), arr(*r[(k + 1) % 4]); L = np.hypot(*(b - a)); n = max(2, round(L / pitch)); s = L / n; hh = h + (1.6 if k == 2 else 0)
        G.wall(a, b, yb, hh, [(s * (j + .5), 0.02, s - .75, hh - 1.2, 2) for j in range(n)], back=.6, glass=None); d = (b - a) / L; out = arr(d[1], -d[0])
        if k == 2: e0, e1 = a - out * .6, b - out * .6; G.quad((a[0], hh, a[1]), (b[0], hh, b[1]), (e1[0], hh, e1[1]), (e0[0], hh, e0[1]), (0, 1, 0), T_LEAD)
        depth = {0: u0 - U0, 1: V1 - v1, 2: U1 - u1, 3: v0 - V0}[k]
        for j in range(n + (1 if k in (0, 2) else 0) * 0):
            m = a + d * s * (j + .5) - out * depth * .5; big = k == 2 and n % 2 and j == n // 2; G.kubbe(m, min(s, depth) * .42 * (1.08 if big else 1), h, .55 + (1.4 if k == 2 else 0) + (.8 if big else 0), None, 18 if q > 1 else 10, 1.0 if q > 1 else 0, m=5 if q > 1 else 3)
        w0 = b - d * 0; m = arr(w0[0] - out[0] * depth * .5 + d[0] * depth * .5, w0[1] - out[1] * depth * .5 + d[1] * depth * .5) if k in (0, 3) else None
        G.wall(a - out * (depth - .4) - d * depth * .9, b - out * (depth - .4) + d * depth * .9, yb, h - .2, tiers(L + depth * 1.8, 0, h - 1, 4.4, 4.4) if q > 1 else ())     # inner face of the outer wall
    for a in ((u0 - (u0 - U0) / 2, v0 - (v0 - V0) / 2), (u0 - (u0 - U0) / 2, v1 + (V1 - v1) / 2), (u1 + (U1 - u1) / 2, v0 - (v0 - V0) / 2), (u1 + (U1 - u1) / 2, v1 + (V1 - v1) / 2)): G.kubbe(a, min(u0 - U0, V1 - v1) * .40, h, .55, None, 20, 1.0 if q > 1 else 0)
    if portal:
        vc = (V0 + V1) / 2; w = 3.7; H = h * 1.42; G.wall((U0 - 1.3, vc + w), (U0 - 1.3, vc - w), yb, H, [(w, 0, 3.6, H * .72, 2)], depth=2.0, glass=T_STONE); G.box(U0 - 1.29, U0 + 3.2, vc - w, vc + w, h - .3, H, T_STONE, T_LEAD)
        for s_ in (-1, 1): G.wall(*(((U0 - 1.3, vc - w), (U0 + .1, vc - w)) if s_ < 0 else ((U0 + .1, vc + w), (U0 - 1.3, vc + w))), yb, H)
        G.cornice(shapely.geometry.polygon.orient(shapely.box(U0 - 1.3, vc - w, U0 + 3.2, vc + w)), H - .35, .5, .35); G.kubbe((U0 + 1, vc), 2.5, H, .9, None, 20, 1.6)
    if fountain:
        m = ((u0 + u1) / 2, (v0 + v1) / 2); r = fountain; G.drum(m, r, -1, 5.2, 6, win=(r * .62, 1.0, 3.6, 2), depth=.5); G.lathe(m, [(r, 5.0), (r * 1.22, 5.2), (r * 1.22, 5.4), (r * .8, 5.9)], 6, T_LEAD); G.dome(m, r * .8, 5.8, r * .6, 24, 6); G.finial(m, 5.8 + r * .58, 1.6)

def mosque(G, num, gnd, name, cx, cz, deg, hall, dome, crown, sys, yh, low=None, crt=None, mins=(), hd=None, n=28, side=(), q=2, col=(.55, .52, .46), y0=None, weight=True, corner=True, mbase=None):
    """hall = (u0, u1, v0, v1); dome = (u, v, R); sys: 4 = four half domes, 2 = two half domes on the axis, 1 = dome on four great arches.
    yh = top of the hall walls; low = (depth, height) of the galleries along both sides; crt = (outer, opening, wall height, pitch)"""
    G.win = 2 if q > 1 else 1; G.num = num(name, col); G.place(cx, cz, y0 if y0 is not None else float(gnd(cx, cz)), deg); u, v, R = dome; U0, U1, V0, V1 = hall; c = (u, v); hd = hd or .36 * R; B = -7
    yb = main_dome(G, c, R, crown, hd, n, q); a = R * 1.10; rh = R * .90; dy = min(1.0, R * .05)
    lo = low[0] if low else 0; r = (U0, U1, V0 + lo, V1 - lo); stone_box(G, r, B, yh, (low[1] + .5) if low else .5, q)
    if low:
        for s in (-1, 1):
            w0, w1 = (V1 - lo, V1) if s > 0 else (V0, V0 + lo); L = U1 - U0; m = max(3, int(L / 4.6)); wn = lambda i, l, s=s: [(l * (j + .5) / m, y, l / m - .9, h, 2) for j in range(m) for y, h in ((.4, low[1] * .5), (low[1] * .58, low[1] * .33))] if l > L * .8 and i == (1 if s > 0 else 3) else tiers(l, 0, low[1], 2.6)
            b = shapely.box(U0, w0, U1, w1); G.prism(b, B, low[1], T_STONE, T_LEAD, wins=wn, depth=1.0, glass=T_STONE); G.cornice(shapely.geometry.polygon.orient(b), low[1] - .4, .5, .6)
    G.box(u - a, u + a, v - a, v + a, yh - .5, yb + .02, T_STONE, T_LEAD) if sys != 1 else None
    G.cornice(shapely.geometry.polygon.orient(shapely.box(u - a, v - a, u + a, v + a)), yb - .4, .5, .3)
    if sys in (4, 2):
        for ang in ((0, PI / 2, PI, -PI / 2) if sys == 4 else (0, PI)): e = (u + a * .97 * np.cos(ang), v + a * .97 * np.sin(ang)); half_dome(G, e, ang, rh, yb - dy, q, (-1, 0, 1) if sys == 4 else (-.72, .72), n=13 if q else 9)
    if sys == 2:
        for s in (-1, 1):
            p, qv = ((u + a, v + a), (u - a, v + a)) if s > 0 else ((u - a, v - a), (u + a, v - a)); e = arr(0, .9 * s); ys = yh + .5; ra = a * .86; h = yb - .6 - ys
            great_arch(G, arr(*p) + e, arr(*qv) + e, yh - 1, yb - 1.2 - ra, ra, yb - .3, [(yh + 1.0, 7, 1.35, 2.6), (yh + 1.0 + h * .30, 7, 1.35, 2.8), (yh + 1.0 + h * .60, 5, 1.35, 2.7)], q=q)
    if sys == 1:
        ys = yb - 1.0 - a * .88; h = yb - yh
        for k in range(4): t = -PI / 2 + k * PI / 2; d0, d1 = arr(np.cos(t), np.sin(t)), arr(-np.sin(t), np.cos(t)); p0 = arr(u, v) + d0 * (a + 1.0) - d1 * a * (1.0); p1 = arr(u, v) + d0 * (a + 1.0) + d1 * a * 1.0; great_arch(G, p0, p1, yh - .5, max(ys, yh - 1), a * .86, yb + .3, [(yh + .6 + j * 3.4, m, 1.3, 2.5) for j, m in enumerate((9, 9, 7, 5)) if yh + .6 + j * 3.4 < yb - 3], q=q, deep=1.2)
        G.box(u - a, u + a, v - a, v + a, yb - 1.2, yb + .02, T_STONE, T_LEAD)
    if weight:
        rt = R * .235
        for su in (-1, 1):
            for sv in (-1, 1): G.tower8((u + su * (a + rt * .15), v + sv * (a + rt * .15)), rt, yh - .5, yb + (.42 if sys != 1 else .8) * hd, 8, dome=True, fin=R * .13)
    if q and sys != 1:
        w = R * .13
        for su in (-1, 1):
            for sv in (-1, 1):
                p = (u + su * a, v + sv * a); fin2(G, p, (p[0], (V1 - lo - .4) if sv > 0 else (V0 + lo + .4)), w, yh - .5, yb - hd * .5, yh + 1.6, 4)
                if sys == 4: fin2(G, p, ((U1 - .4) if su > 0 else (U0 + .4), p[1]), w, yh - .5, yb - hd * .5, yh + 1.6, 4)
    if corner and sys == 4:
        for su in (-1, 1):
            for sv in (-1, 1): e = (u + su * (a + R * .56), v + sv * (a + R * .56)); rc = R * .36; G.drum(e, rc, yh - .3, yh + rc * .55, 8, phase=PI / 8, win=(rc * .3, .35, rc * .55 - .8, 1)); G.kubbe(e, rc * .97, yh + rc * .55, .3, rc * .72, 26 if q > 1 else 14, R * .12, m=7)
    for du, dv, rc in side: G.drum((u + du, v + dv), rc, yh - .3, yh + rc * .4, 12, win=(rc * .28, .3, rc * .4 - .6, 1) if rc > 3.5 else None); G.kubbe((u + du, v + dv), rc * .97, yh + rc * .4, .3, rc * .72, 26 if q > 1 else 14, R * .1, m=7)
    if crt: court(G, *crt, q=q)
    for mu, mv, H, nb, *x in mins:
        rs = H * .0262; b = {1: (.60,), 2: (.50, .665), 3: (.42, .555, .69)}[nb]; bh = mbase or min(yh, H * .24); G.minaret((mu, mv), B, H, rs, [H * k for k in b], bh, rs * 1.62, 4, 16 if q else 12, H * .19, detail=2 if q > 1 else 1 if q else 0, flute=.03 if q > 1 else 0, foot=rs * 2.8, fin=H * .042)
    mosque_lights(G, hall, crt, dome, yh, yb, crown, mins)
def mosque_lights(G, r, crt, dome, yh, yb, crown, mins, warm=(1.0, .64, .30)):
    """floodlights: walls from the garden, domes from the roofs, minarets from their feet and from the balconies"""
    U0, U1, V0, V1 = r; u, v, R = dome; O = crt[0] if crt else r; k = np.clip(yh / 15, .6, 1.8); I = 11 * k * k; d = 15 * k; h = crown - yh
    for x in np.arange(U0 + 7, U1, 16 * k): G.flood((x, -.5, V1 + d), (x, yh * .7, V1), warm, I, 36); G.flood((x, -.5, V0 - d), (x, yh * .7, V0), warm, I, 36)
    for z in np.arange(V0 + 6, V1, 16 * k): G.flood((U1 + d, -.5, z), (U1, yh * .7, z), warm, I, 36); (G.flood((O[0] - d, -.5, z), (O[0], 6, z), warm, I * .7, 36) if crt else None)
    if crt: [G.flood((x, -.5, s), (x, 6, t), warm, I * .6, 36) for x in np.arange(O[0] + 7, O[1] - 4, 18) for s, t in ((O[3] + d, O[3]), (O[2] - d, O[2]))]
    for a in np.arange(8) * TAU / 8 + TAU / 16: e = arr(np.cos(a), np.sin(a)); G.flood((np.clip(u + e[0] * R * 2.3, U0 + 1, U1 - 1), yh + 1, np.clip(v + e[1] * R * 2.3, V0 + 1, V1 - 1)), (u + e[0] * R * .6, yh + h * .62, v + e[1] * R * .6), warm, .034 * h * h + 1, 40)
    for a in np.arange(8) * TAU / 8 + TAU / 16: e = arr(np.cos(a), np.sin(a)); G.flood((u + e[0] * R * 1.8, yb + .14 * R, v + e[1] * R * 1.8), (u + e[0] * R * .55, yb + .6 * (crown - yb), v + e[1] * R * .55), (1.0, .74, .46), .034 * R * R + .4, 40)
    for mu, mv, H, nb, *_ in mins:
        b = {1: (.60,), 2: (.50, .665), 3: (.42, .555, .69)}[nb]; rs = H * .0262
        for a in (.6, 2.7, 4.8): e = arr(np.cos(a), np.sin(a)); G.flood((mu + e[0] * rs * 6.5, max(0, yh * .6), mv + e[1] * rs * 6.5), (mu, H * .55, mv), (1.0, .80, .56), .0042 * H * H, 15)
        q = arr(u - mu, v - mv); L_ = np.hypot(*q); yd = (yb + crown) / 2; q = q / L_                    # from the lowest balcony on the great dome
        if L_ < R * 5: G.flood((mu + q[0] * rs * 2.2, H * b[0] + 1.4, mv + q[1] * rs * 2.2), (u, yd, v), (1.0, .72, .42), .022 * (L_ ** 2 + (H * b[0] - yd) ** 2), np.degrees(np.arctan(R * .95 / L_)))
        for f in b: [G.flood((mu + rs * 1.35 * np.cos(a), H * f + 1.0, mv + rs * 1.35 * np.sin(a)), (mu, H * (f + .15), mv), (1.0, .70, .34), .55 * (H / 60) ** 2, 26) for a in (0, 2.1, 4.2)]
def all_mosques(G, num, gnd):
    M = lambda *a, **k: mosque(G, num, gnd, *a, **k)
    M("Sultanahmet Mosque", -107.3, 327.8, 43.8, (-1.9, 57, -32.8, 32.8), (25.8, -.6, 12.5), 43.5, 4, 15.5, (4.3, 9.0), ((-57, -1.9, -32.6, 32.6), (-48.3, -10.2, -23.1, 23.7), 8.6, 6.7),
      [(.7, -29.6, 64, 3), (54, -30.8, 64, 3), (55.2, 30.9, 64, 3), (.45, 30.7, 64, 3), (-56.3, 31.4, 54, 2), (-56.2, -31.4, 54, 2)])
    M("Süleymaniye Mosque", -1186.5, -875.2, 47.7, (-5, 57.2, -32.4, 32.4), (26.8, 0, 14.0), 53, 2, 20.5, (5.2, 12.0), ((-57.2, -5, -32.4, 32.4), (-44.4, -14.3, -23.1, 20.5), 10.0, 7.2),
      [(-5.2, 34.8, 76, 3), (-4.9, -34.5, 76, 3), (-51.4, 34.7, 56, 2), (-50.9, -34.6, 56, 2)], n=32, side=[(du, s * 21.3, r) for s in (-1, 1) for du, r in ((-21.5, 5.0), (-10.8, 3.3), (0, 5.0), (10.8, 3.3), (21.5, 5.0))], y0=54.5)
    M("New Mosque", -493.6, -957.2, 49.1, (-2.4, 38.6, -27.3, 27.3), (18.3, .2, 9.3), 36, 4, 14.5, (6.0, 8.5), ((-38.9, -2.4, -17.6, 22.8), (-33, -8.2, -9.7, 12.7), 8.5, 5.6), [(-2.0, -21.8, 52, 3), (-1.6, 22.4, 52, 3)], n=24)
    M("Fatih Mosque", -2369.2, -1265.1, 52.9, (-4.5, 48.3, -27.8, 27.8), (21.6, -.5, 13.0), 44, 4, 16.0, None, ((-48.3, -4.5, -27.8, 27.8), (-39, -11.5, -16.5, 20.9), 8.5, 7.4), [(-3.0, -27.4, 62, 2), (-3.2, 27.6, 62, 2)], n=24, q=1)
    M("Şehzade Mosque", -1753, -614.8, 48.1, (.5, 42, -23.9, 23.9), (21.6, 0, 10.2), 37, 4, 14.5, (3.4, 8.0), ((-42, .5, -23.9, 23.9), (-34, -7.5, -15.5, 15.5), 8.0, 6.2), [(.4, -23.0, 55, 2), (.4, 23.0, 55, 2)], n=24, q=1)
    M("Nuruosmaniye Mosque", -634, -220, 46.0, (-6, 28.2, -15.6, 17.6), (11, 1.0, 13.0), 43.5, 1, 13.5, None, None, [(-11.0, -21.0, 60, 2), (-11.0, 22.5, 60, 2)], n=32, q=2)
    M("Beyazıt Mosque", -1067.3, -212.2, 50.6, (2, 42, -20.5, 20.0), (20.6, -.3, 9.0), 36, 2, 13.5, None, ((-38, 2, -20.5, 20.0), (-31, -5, -13, 12.5), 8.0, 6.0), [(.3, 37.2, 52, 1), (-1.8, -44.1, 52, 1)], n=20, side=[(du, s * 14.6, 3.9) for s in (-1, 1) for du in (-13.5, -4.5, 4.5, 13.5)])
    M("Yavuz Selim Mosque", -2227, -2030, 50, (0, 27, -13.5, 13.5), (13.5, 0, 12.3), 33.5, 0, 18.0, None, ((-36, 0, -21, 21), (-28.5, -7, -14, 14), 8.0, 7.0), [(0, -15.6, 48, 1), (0, 15.6, 48, 1)], n=24, weight=False, corner=False, q=1)
    M("Mihrimah Mosque (Edirnekapı)", -3550, -2330, 48.2, (0, 27, -20, 20), (13.5, 0, 10.4), 37, 1, 13.0, None, ((-33, 0, -20, 20), (-26, -6.5, -13, 13), 7.5, 6.5), [(1, 22.0, 46, 1)], n=24, side=[(du, s * 16.2, 3.6) for s in (-1, 1) for du in (-8.5, 0, 8.5)], q=1)
    M("Laleli Mosque", -1797, -191, 44.4, (0, 25, -12.5, 12.5), (11.5, 0, 6.8), 27, 1, 12.5, None, ((-26.5, 0, -14, 14), (-20, -5, -8.5, 8.5), 8.0, 5.0), [(0, -15, 42, 1), (0, 15, 42, 1)], n=20, q=1)
    M("Rüstem Paşa Mosque", -771, -1032, 45.8, (-4, 17, -13.2, 13.2), (6.5, 0, 7.9), 24.5, 1, 12.0, None, None, [(-3, 14.5, 40, 1)], n=20, q=1, weight=True)
    M("Dolmabahçe Mosque", 1452.8, -3151.7, 57.6, (-10, 14, -12.2, 12.2), (2, 0, 9.0), 30, 1, 10.0, None, None, [(-13.4, -24.6, 42, 1), (-13.4, 8.95, 42, 1)], n=20, q=1)
    M("Ortaköy Mosque", 4110.6, -4324.6, 51.2, (0, 19, -9.5, 9.5), (9.5, 0, 7.2), 27, 1, 9.0, None, None, [(-1, -10.5, 38, 1), (-1, 10.5, 38, 1)], n=20, q=1)
    M("Çamlıca Mosque", 7768.9, -2901.1, 61.6, (-5, 87.9, -51, 51), (42.3, .8, 18.5), 72, 4, 24.0, (8.5, 14.0), ((-87.9, -5, -47, 47), (-65.1, -11.6, -30.8, 31.8), 14.0, 12.0), [(79.6, 45.5, 107.1, 3), (79.8, -43.2, 107.1, 3), (-1.5, -42.5, 107.1, 3), (-5.2, 45.1, 107.1, 3), (-79.2, 42.8, 90, 2), (-75.5, -42.8, 90, 2)], q=1, col=(.62, .60, .56))

def nuru_court(G, num, gnd):
    """horseshoe court of Nuruosmaniye"""
    G.num = num("Nuruosmaniye Mosque", None); G.place(-634, -220, float(gnd(-634, -220)), 46.0); c = (-17.5, .8); n = 14; t = np.linspace(PI / 2 - .12, 3 * PI / 2 + .12, n + 1); h = 7.5
    ro, ri = 20.5, 13.6; P = lambda r: np.stack([c[0] + r * 1.05 * np.cos(t), c[1] + r * .93 * np.sin(t)], 1); o, i = P(ro), P(ri); ring = shapely.Polygon(np.vstack([o, i[::-1]]))
    for k in range(n): L = np.hypot(*(o[k + 1] - o[k])); G.wall(o[k], o[k + 1], -6, h, [(L / 2, 1, 1.3, 2.4, 0), (L / 2, 4.3, 1.2, 1.9, 1)]); L = np.hypot(*(i[k + 1] - i[k])); G.wall(i[k + 1], i[k], -6, h, [(L / 2, .02, L - .6, h - 1.4, 1)], back=.5, glass=None); m = (o[k] + o[k + 1] + i[k] + i[k + 1]) / 4; G.kubbe(m, 2.35, h, .7, None, 20, 1.0, m=6)
    G.flat(ring, h, T_LEAD); u = np.array([-7.5, -5.2]); G.box(-11.5, -6, -15.6, 17.6, -6, 9.0, T_STONE, T_LEAD)
    for v in (-11, -4.5, 1, 6.5, 13): G.kubbe((-8.8, v), 2.4, 9.0, .8, None, 20, 1.0)
    G.box(28.2, 34, -5.5, 7.5, -6, 13.0, T_STONE, None); G.dome((28.2, 1), 6.3, 13.2, 4.0, 32, 7, a0=-PI / 2, a1=PI / 2); G.box(28.0, 34.2, -5.7, 7.7, 12.6, 13.2, T_STONE, T_LEAD)
