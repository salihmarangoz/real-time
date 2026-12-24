"""Hagia Sophia and the buildings of its precinct, after the OSM building parts and photographs. Heights above the church floor."""
from geo import *

def shed(G, u0, u1, v0, v1, yb, y0, y1, axis, ty=T_STONE, wins=None):
    """block whose lead roof rises from y0 at the low side to y1 at the high side; axis '+u' = high side at u1, ..."""
    c = [(u0, v0), (u1, v0), (u1, v1), (u0, v1)]; hi = {"+u": lambda u, v: u == u1, "-u": lambda u, v: u == u0, "+v": lambda u, v: v == v1, "-v": lambda u, v: v == v0}[axis]
    y = [y1 if hi(*p) else y0 for p in c]
    for i in range(4):
        j = (i + 1) % 4; L = np.hypot(c[j][0] - c[i][0], c[j][1] - c[i][1]); G.wall(c[i], c[j], yb, [(0, y[i]), (L, y[j])], wins(i, L) if wins else (), ty)
    G.quad(*[(p[0], q, p[1]) for p, q in zip(c, y)], (0, 1, 0), T_LEAD)
def fin(G, u0, u1, vc, w, y_out, y_in, out_low=True, yb=-3, op=True, ty=T_STONE):
    """sloping buttress along u, high at u1 (or u0 when out_low is False), with an arch through it"""
    L = abs(u1 - u0); lo, hi = (y_out, y_in) if out_low else (y_in, y_out); ar = [(L * .52, yb, L * .5, (min(lo, hi) - yb) * .72, 1)] if op else []
    G.wall((u0, vc - w / 2), (u1, vc - w / 2), yb, [(0, lo), (L, hi)], ar, ty, back=.01 if op else None, glass=None); G.wall((u1, vc + w / 2), (u0, vc + w / 2), yb, [(0, hi), (L, lo)], ar, ty, back=.01 if op else None, glass=None)
    if op:
        q = np.asarray(arch(*ar[0])); q[:, 0] += u0
        for i in range(1, len(q)): a, b = q[i], q[(i + 1) % len(q)]; m = (a + b) / 2 - q.mean(0); G.quad((a[0], a[1], vc - w / 2), (b[0], b[1], vc - w / 2), (b[0], b[1], vc + w / 2), (a[0], a[1], vc + w / 2), (-m[0], -m[1], 0), ty)
    G.wall((u1, vc - w / 2), (u1, vc + w / 2), yb, hi, (), ty); G.wall((u0, vc + w / 2), (u0, vc - w / 2), yb, lo, (), ty); G.quad((u0, lo, vc - w / 2), (u1, hi, vc - w / 2), (u1, hi, vc + w / 2), (u0, lo, vc + w / 2), (0, 1, 0), T_LEAD)

def hagia_sophia(G, num, gnd):
    pl = num("Hagia Sophia, pink plaster", (.62, .43, .35)); st = num("Hagia Sophia, stone", (.50, .45, .38)); br = num("Hagia Sophia, brick minaret", (.34, .15, .10)); rd = num("Hagia Sophia, red apse", (.52, .23, .15))
    G.place(178.2, -18.0, 36.7, 32.55); G.num = pl; Pi = np.pi; G.win = 2
    # aisles and galleries: outer walls with two tiers of windows, wavy lead roofs that rise to the nave
    U0, U1, V0, V1 = -39.0, 38.4, -38.0, 36.2; body = [(U0, V0), (U1, V0), (U1, V1), (U0, V1)]
    def bw(i, L):
        if i in (0, 2): return row(L, 13, 1.7, 5.0, 3.0) + row(L, 13, 1.9, 13.2, 3.6)
        if i == 1: return [(c, 10.6, 8.4, 8.6, 1) for c in (8.2, L - 7.8)] + [(c, 2.5, 1.6, 3.2, 1) for c in (4, 8.2, 12.4, L - 4, L - 8, L - 12)] + [(c, 12.0, 1.7, 4.2, 1) for c in (24.5, L - 24.5)]
        return ()
    for i in range(4): a, b = body[i], body[(i + 1) % 4]; L = np.hypot(b[0] - a[0], b[1] - a[1]); G.wall(a, b, -4, 20.8, bw(i, L), depth=.55, bars=1.1 if i == 1 else 0)
    G.cornice(shapely.box(U0, V0, U1, V1), 20.5, .4, .35)
    for sg, v_out, v_in in ((1, V1, 22.3), (-1, V0, -22.6)):
        G.quad((U0, 20.9, v_out), (U1, 20.9, v_out), (U1, 25.6, v_in), (U0, 25.6, v_in), (0, 1, 0), T_LEAD)
        for e in (U0, U1): G.quad((e, 20.8, v_out), (e, 20.8, v_in), (e, 25.6, v_in), (e, 25.6, v_in), (np.sign(e), 0, 0), T_STONE)
        for u, r in ((-30, 6.2), (-4.5, 5.4), (5.2, 4.6), (27, 6.4)): G.dome((u, (v_out + v_in) / 2), r, 22.0, 2.9, 24, 5)
    # nave: clerestory block between the conches
    for a, b in (((U0 + .3, 22.3), (U0 + .3, -22.6)), ((U1 - .3, -22.6), (U1 - .3, 22.3))): G.wall(a, b, 20, 25.8)
    G.flat(shapely.box(U0 + .3, -22.6, U1 - .3, 22.3), 25.7, T_LEAD)
    # half domes east and west with their window crowns, and four conches
    for u, a in ((19.0, -Pi / 2), (-18.4, Pi / 2)):
        G.drum((u, -.2), 17.3, 24.5, 30.0, 13, win=(1.9, 1.4, 3.2, 1), a0=a, a1=a + Pi, pier=.8, bars=.6); G.lathe((u, -.2), [(17.3, 29.8), (17.75, 30.0), (17.75, 30.25), (16.7, 30.35)], 40, T_STONE, a, a + Pi)
        G.dome((u, -.2), 16.8, 30.2, 9.7, 48, 10, a0=a, a1=a + Pi, ribs=0)
    for u, v in ((25.9, 14.3), (26.4, -14.3), (-25.8, 13.5), (-25.4, -14.9)):
        s_ = np.sign(u); a = np.arctan2(np.sign(v) * 1.0, s_ * .9); G.drum((u, v), 6.9, 20.5, 26.2, 9, win=(1.5, 2.1, 2.7, 1), a0=a - Pi * .55, a1=a + Pi * .55, pier=.5); G.lathe((u, v), [(6.9, 26.0), (7.25, 26.2), (7.25, 26.4), (6.6, 26.5)], 24, T_STONE, a - Pi * .6, a + Pi * .6); G.dome((u, v), 6.7, 26.4, 4.6, 32, 7)
    # the cube under the dome: great arches north and south with their window walls
    c0, c1, d0, d1 = -19.9, 19.9, -22.8, 22.4; W = c1 - c0
    for a, b, sg in (((c1, d1), (c0, d1), 1), ((c0, d0), (c1, d0), -1)):
        G.wall(a, b, 20, 41.2, [(W / 2, 21.5, 30.4, 18.0, 1)], depth=4.3, glass=None); q = np.linspace(0, Pi, 33); ya, ra = 21.5 + 18 - 14.4, 14.4
        for r0, r1, out in ((15.2, 16.4, .35),):                                                    # archivolt
            for i in range(32): A = [(r * np.cos(t) * sg * -1, ya + (r - .8) * np.sin(t), (d1 if sg > 0 else d0) + sg * out) for t in (q[i], q[i + 1]) for r in (r0, r1)]; G.quad(A[0], A[1], A[3], A[2], (0, 0, sg), T_STONE); o = lambda p: (p[0], p[1], p[2] - sg * out); m = (np.array(A[1]) + A[3]) / 2; G.quad(A[1], A[3], o(A[3]), o(A[1]), (m[0], m[1] - ya, 0), T_STONE); G.quad(A[0], A[2], o(A[2]), o(A[0]), (-m[0], ya - m[1], 0), T_STONE)
        v = (d1 - 4.3) if sg > 0 else (d0 + 4.3); G.num = rd; G.wall((15.3 * sg, v), (-15.3 * sg, v), 20.5, 40.2, row(30.6, 7, 1.7, 25.2, 2.9, 1, 2.2) + row(30.6, 5, 1.9, 30.6, 3.8, 1, 5.4) , depth=.6, bars=.6); G.num = pl
    G.wall((c1, d0), (c1, d1), 20, 41.2, [(x, 36.2, 1.1, 1.9, 1) for x in (4.5, W + 5.5 - 4.7)]); G.wall((c0, d1), (c0, d0), 20, 41.2, [(x, 36.2, 1.1, 1.9, 1) for x in (4.5, W + 5.5 - 4.7)])
    G.cornice(shapely.box(c0, d0, c1, d1), 40.7, .5, .45); G.flat(shapely.box(c0, d0, c1, d1), 41.2, T_LEAD)
    # ring of forty windows between forty lead-clad ribs, and the dome
    G.drum((0, -.2), 17.2, 41.1, 45.9, 40, T_LEAD, win=(1.45, .7, 3.3, 1), pier=1.75, piery=46.3, depth=.45, bars=.5)
    G.lathe((0, -.2), [(17.2, 45.8), (17.7, 46.0), (17.7, 46.3), (16.8, 46.5)], 80, T_LEAD); G.dome((0, -.2), 17.0, 46.3, 10.1, 160, 16, ribs=40, rib=.011); G.finial((0, -.2), 56.2, 5.6, 14)
    # buttress towers either side of the great arches, stair turrets with barrel roofs at their outer ends
    for u0, u1 in ((11.3, 18.5), (-19.1, -11.9)):
        for v0, v1, sg in ((22.3, 36.2, 1), (-38.0, -22.6, -1)):
            vo = v1 if sg > 0 else v0; vi = vo - sg * 5.2; lo, hi = min(v0, v1), max(v0, v1)
            G.prism(shapely.box(u0, lo, u1, hi), 19, 37.6, T_STONE, T_LEAD, wins=lambda i, L: [(L / 2, 28, .7, 1.8, 1), (L / 2, 33, .7, 1.6, 1)]); G.cornice(shapely.box(u0, lo, u1, hi), 37.3, .35, .3)
            a, b = min(vo, vi), max(vo, vi); r = (u1 - u0) / 2 - .5; uc = (u0 + u1) / 2; t = np.linspace(0, Pi, 13); p = np.stack([uc + r * np.cos(t), 39.6 + r * .62 * np.sin(t)], 1)
            for x, y in ((u0 + .5, -1), (u1 - .5, 1)): G.quad((x, 37.6, a), (x, 37.6, b), (x, 39.6, b), (x, 39.6, a), (y, 0, 0), T_STONE)
            for x, y in ((a, -1), (b, 1)): G.poly(shapely.Polygon([(uc + r, 37.6), *map(tuple, p), (uc - r, 37.6)]), lambda q, x=x: np.stack([q[:, 0], q[:, 1], np.full(len(q), x)], 1), arr(0, 0, y), T_STONE)
            for i in range(12): m = (p[i] + p[i + 1]) / 2; G.quad((p[i][0], p[i][1], a - .2), (p[i + 1][0], p[i + 1][1], a - .2), (p[i + 1][0], p[i + 1][1], b + .2), (p[i][0], p[i][1], b + .2), (m[0] - uc, (m[1] - 39.6) * 1.6, 0), T_LEAD)
    # west front: great window gable with its two turrets, gallery over the inner narthex, outer narthex, flying buttresses
    g0, g1 = -39.6, -31.5; Rg = 8.6; t = np.linspace(0, Pi, 21); p = np.stack([-.2 + Rg * np.cos(t), 24.6 + Rg * np.sin(t)], 1); L = 2 * Rg
    G.wall((g0, -.2 + Rg), (g0, -.2 - Rg), 20, [(Rg + .0 - Rg * np.cos(x), 24.6 + Rg * np.sin(x)) for x in np.linspace(0, Pi, 21)], [(Rg, 21.4, 13.4, 9.6, 1)], depth=.9, bars=1.5)
    for i in range(20): m = (p[i] + p[i + 1]) / 2; G.quad((g0 - .3, p[i][1] + .1, p[i][0]), (g0 - .3, p[i + 1][1] + .1, p[i + 1][0]), (g1, p[i + 1][1] + .1, p[i + 1][0]), (g1, p[i][1] + .1, p[i][0]), (0, m[1] - 24.6, m[0] + .2), T_LEAD)
    for v in (10.2, -10.8): G.tower8((-35.6, v), 1.9, 25, 32.6, fin=1.4)
    shed(G, -50.0, U0, V0 + .2, V1 - .5, -4, 17.2, 21.4, "+u", wins=lambda i, L: row(L, 9, 2.6, 9.5, 5.0, 1) + row(L, 9, 1.5, 3.0, 2.6, 1) if i == 3 else ())
    G.num = st; shed(G, -57.5, -50.0, -36.3, 28.4, -4, 9.2, 10.8, "+u", wins=lambda i, L: row(L, 9, 1.8, 1.0, 5.0, 1) if i == 3 else ())
    for v in (22.4, 8.5, 1.4, -6.0, -13.1, -27.9): fin(G, -62.0, -50, v, 2.5, 10.0, 15.5)
    # apse: three tall red faces, lead half dome
    G.num = rd; G.drum((37.6, -.2), 7.6, -4, 26.4, 5, win=(2.3, 17.2, 6.2, 1), a0=-Pi / 2, a1=Pi / 2, depth=.6, bars=.6); th = np.linspace(-Pi / 2, Pi / 2, 6); p = np.stack([37.6 + 7.62 * np.cos(th), -.2 + 7.62 * np.sin(th)], 1)
    for i in range(5):
        a, b = p[i], p[i + 1]; L = np.hypot(*(b - a)); e = (b - a) / L; o = np.array([e[1], -e[0]])
        for y, h in ((3.2, 4.6), (10.0, 0),):
            if h: q = shapely.Polygon(arch(L / 2, y, 2.2, h, 1)); G.poly(q, lambda z: np.stack([a[0] + e[0] * z[:, 0] + o[0] * .03, z[:, 1], a[1] + e[1] * z[:, 0] + o[1] * .03], 1), arr(o[0], 0, o[1]), T_GLASS)
        for x in (a + e * .35, b - e * .35): c = x + o * .25; G.prism(shapely.Polygon([x - e * .35, x - e * .35 + o * .5, x + e * .35 + o * .5, x + e * .35]), -4, 26.4, T_STONE, T_LEAD)
    G.lathe((37.6, -.2), [(7.6, 26.2), (8.2, 26.5), (8.2, 26.9), (7.3, 27.1)], 5, T_STONE, -Pi / 2, Pi / 2); G.num = pl; G.dome((37.6, -.2), 7.4, 27.0, 4.6, 32, 7, a0=-Pi / 2, a1=Pi / 2)
    # stone: buttresses on the east side, the imperial gate, blocks north and south
    G.num = st; fin(G, 38.4, 46.5, 11.6, 4.2, 15.0, 20.5, False, op=False); shed(G, 38.4, 48.5, -18.5, -9.0, -4, 14.5, 17.5, "-u"); shed(G, 38.4, 51.0, 13.5, 36.0, -4, 6.2, 7.4, "-u")
    G.prism(shapely.box(54, -36, 63.3, -14.8), -5, 7.4, T_STONE, T_LEAD, wins=lambda i, L: row(L, 4, 3.0, 2.8, 3.2, 1) + row(L, 4, 1.3, -.5, 2.6, 0) if i == 1 else ()); G.cornice(shapely.box(54, -36, 63.3, -14.8), 7.2, .5, .6); shed(G, 38.4, 54, -36, -20, -5, 5.6, 7.6, "-u"); G.box(46, 64, -14.8, 36.5, -5, 2.6, T_STONE)
    for u0, u1, vo, y0, y1 in ((-20.2, -12.0, 49.7, 15.5, 20.0), (-6.8, 1.5, 47.9, 13.5, 18.0), (8.6, 18.6, 47.4, 15.5, 20.0), (25.6, 37.9, 47.5, 10.5, 12.5)): shed(G, u0, u1, 36.0, vo, -4, y0, y1, "-v", wins=lambda i, L: [(L / 2, 6, .8, 2, 1)])
    for u0, u1, vo, y0, y1 in ((-21.6, -7.0, -50.5, 15.0, 19.5), (-3.9, 10.5, -47.4, 12.0, 14.5), (10.6, 21.0, -55.5, 15.5, 20.0), (-40.1, -33.4, -50.3, 9.0, 11.0)): shed(G, u0, u1, vo, -37.8, -4, y0, y1, "+v", wins=lambda i, L: [(L / 2, 6, .8, 2, 1)])
    shed(G, -49, -40, 36, 47, -4, 7, 9, "-v"); shed(G, -34, -21, 36, 45, -4, 8, 10.5, "-v"); shed(G, 21.5, 38, -47, -37.8, -4, 6.5, 8.5, "+v")
    # baptistery and treasury
    o8 = lambda c, r: shapely.Polygon([(c[0] + r * np.cos(Pi / 8 + k * Pi / 4), c[1] + r * np.sin(Pi / 8 + k * Pi / 4)) for k in range(8)])
    G.num = pl; G.prism(o8((-28.2, 53.5), 8.6), -4, 9.4, T_STONE, T_LEAD, wins=lambda i, L: [(L / 2, 5.0, 1.5, 2.6, 1)]); G.cornice(shapely.geometry.polygon.orient(o8((-28.2, 53.5), 8.6)), 9.2, .3, .3); G.kubbe((-28.2, 53.5), 7.3, 9.4, .9, 4.6, 32, 2.0, m=8)
    G.num = st; G.drum((30.6, -51), 7.9, -4, 10.5, 24); G.dome((30.6, -51), 7.9, 10.5, 3.0, 32, 6, lip=.3)
    # minarets: two stout ones by Sinan in the west, slender stone and brick ones in the east
    for c in ((-53.9, 32.1), (-53.3, -40.2)): G.minaret(c, -5, 71.0, 2.35, [50.2], 18.5, 3.75, 4, 16, 10.5, flute=.035, detail=2, foot=12.5, taper=.05, fin=3.2)
    G.minaret((53.0, -39.6), -5, 66.5, 1.95, [47.0], 12.0, 3.9, 4, 16, 10.0, detail=2, foot=17.0, flute=.03, taper=.06, fin=2.8); G.num = br; G.minaret((42.9, 32.9), -5, 63.0, 2.0, [45.0], 20.5, 3.6, 4, 12, 9.5, detail=2, foot=4.0, taper=.05, fin=2.8)

def hagia_lights(G, num, gnd):
    G.place(178.2, -18.0, 36.7, 32.55); am, wh, go = (1.0, .60, .23), (1.0, .82, .60), (1.0, .60, .17)
    for u in np.arange(-46, 46, 15.5):                                                    # body, from the ground on all sides
        G.flood((u, -1, 66), (u, 14, 36), am, 20, 34); G.flood((u, -1, -72), (u, 14, -38), am, 14, 34)
    for v in np.arange(-32, 34, 13): G.flood((-78, -1, v), (-50, 13, v), am, 18, 34); G.flood((72, 3.5, v), (40, 14, v), am, 16, 34)
    for s, r in ((1, 33.5), (-1, -34.5)):                                                 # great arches, buttress towers, from the aisle roofs
        for u in (-6.5, 0, 6.5): G.flood((u, 23.2, r), (u * .8, 34, 19 * s), am, 8, 42)
        for u in (15, -15.5): G.flood((u, 22.0, s * 48), (u, 31, 36 * s), am, 5, 36)
    for u in (-17.5, 17.5):
        for v in (-20.5, 20): G.flood((u, 42.0, v), (u * .30, 52.5, v * .30), am, 13, 48)
    for u, v in ((-6, -21.5), (6, -21.5), (-6, 21), (6, 21)): G.flood((u, 42.0, v), (u * .3, 52, v * .3), am, 9, 46)
    for s in (-1, 1):                                                                     # half domes and conches
        for v in (-19, -7, 7, 19): G.flood((s * 41.5, 27.2, v), (s * 27, 35, v * .5), am, 10, 44)
    for (u, v), b, H in (((-53.9, 32.1), 50.2, 71), ((-53.3, -40.2), 50.2, 71), ((53.0, -39.6), 47, 66.5), ((42.9, 32.9), 45, 63)):
        for a in (.5, 2.1, 3.7, 5.3): e = arr(np.cos(a), np.sin(a)); G.flood((u + 7.5 * e[0], 1.0, v + 7.5 * e[1]), (u + e[0], b * .72, v + e[1]), wh, 11, 15); G.flood((u + 3.3 * e[0], b + .9, v + 3.3 * e[1]), (u, H - 4, v), go, 3.0, 24)
    ice = (.52, .74, 1.0)
    for x, z, R, t in ((162.0, 68.4, 9.6, 11.5), (148.1, 51.5, 9.9, 9.8), (125.7, 53.0, 9.5, 11.5)):
        G.place(x, z, gnd(x, z), 0)
        for a in np.arange(8) * TAU / 8: e = arr(np.cos(a), np.sin(a)); G.flood((R * 1.0 * e[0], t + .5, R * 1.0 * e[1]), (R * .45 * e[0], t + 6.5, R * .45 * e[1]), ice, 1.5, 52)
        for a in np.arange(5) * TAU / 5: e = arr(np.cos(a), np.sin(a)); G.flood((R * 1.75 * e[0], .4, R * 1.75 * e[1]), (R * .9 * e[0], 7, R * .9 * e[1]), wh, 1.3, 42)
    G.place(280.2, 12.4, gnd(280, 12), 36.5); [G.flood((x, .4, z), (x * .5, 5, z * .5), wh, 1.1, 46) for x, z in ((9, 9), (-9, 9), (9, -9), (-9, -9))]

def precinct(G, num, gnd):
    """tombs of the sultans, primary school, ablution fountain, soup kitchen, fountain of Ahmed III"""
    st = num("Hagia Sophia, stone", None); lg = num("Hagia Sophia, tombs (marble)", (.60, .57, .52)); rd = num("Hagia Sophia, red apse", None); Pi = np.pi; G.num = lg
    def tomb(x, z, R, h, rise, porch, deg=32.55, drum=1.6, wr=2):
        G.place(x, z, gnd(x, z) - .1, deg); o = shapely.Polygon([(R * np.cos(Pi / 8 + k * Pi / 4), R * np.sin(Pi / 8 + k * Pi / 4)) for k in range(8)])
        G.prism(o, -3, h, T_STONE, T_LEAD, wins=lambda i, L: row(L, 2, 1.25, 1.2, 2.4, 0) + row(L, 2, 1.2, 5.4, 2.3, 2) + (row(L, 2, 1.1, 8.8, 1.6, 2) if h > 11 else []), bars=.45); G.cornice(o, h - .3, .5, .45); G.drum((0, 0), R * .93, h, h + drum, 16, win=(1.1, .3, drum - .5, 1)); G.lathe((0, 0), [(R * .93, h + drum - .1), (R * .98, h + drum), (R * .98, h + drum + .2), (R * .9, h + drum + .25)], 32, T_STONE); G.dome((0, 0), R * .92, h + drum + .1, rise, 64, 10, ribs=32, rib=.008); G.finial((0, 0), h + drum + rise, 3.0)
        if porch: u, w, d = porch; G.box(u - w / 2, u + w / 2, -R - d, -R * .85, -3, 5.6, T_STONE, T_LEAD)
    tomb(162.0, 68.4, 9.6, 11.5, 7.6, (0, 11, 5)); tomb(148.1, 51.5, 9.9, 9.8, 6.6, (0, 12, 5.5)); tomb(125.7, 53.0, 9.5, 11.5, 7.6, (0, 10, 4.5)); tomb(123.0, 38.3, 4.4, 6.0, 3.3, None, drum=.6)
    G.num = rd; G.place(97.2, 37.1, gnd(97, 37), 45); G.prism(shapely.box(-5.1, -5.1, 5.1, 5.1), -2, 5.6, T_STONE, T_LEAD, wins=lambda i, L: row(L, 3, 1.5, .8, 3.4, 1)); G.cornice(shapely.box(-5.1, -5.1, 5.1, 5.1), 5.4, .35, .5); G.drum((0, 0), 3.7, 5.6, 8.6, 8, win=(1.2, .8, 1.6, 1)); G.lathe((0, 0), [(3.7, 8.4), (4.1, 8.6), (4.1, 8.8), (3.6, 8.9)], 8, T_LEAD); G.dome((0, 0), 3.6, 8.8, 2.6, 32, 6); G.finial((0, 0), 11.3, 1.6)
    G.num = lg; G.place(89.6, 4.3, gnd(90, 4), 45); G.drum((0, 0), 3.0, -1, 5.0, 8, win=(1.6, 1.5, 3.0, 1)); G.lathe((0, 0), [(7.6, 4.6), (7.7, 4.75), (3.2, 6.8), (2.9, 7.6)], 8, T_LEAD, phase=Pi / 8); G.lathe((0, 0), [(3.0, 5.0), (7.6, 4.6)], 8, T_STONE, phase=Pi / 8); G.dome((0, 0), 2.9, 7.5, 1.9, 24, 5); G.finial((0, 0), 9.3, 1.4)
    for k in range(8): a = Pi / 8 + k * Pi / 4; G.lathe((6.3 * np.cos(a), 6.3 * np.sin(a)), [(.2, -1), (.2, 4.7)], 8, T_STONE, smooth=True)
    G.place(77.8, 21.4, gnd(78, 21), 45); G.prism(shapely.box(-5.8, -5.8, 5.8, 5.8), -2, 6.2, T_STONE, T_LEAD, wins=lambda i, L: row(L, 3, 1.4, 1.2, 2.6, 0) + row(L, 3, 1.2, 4.5, 1.1, 2)); G.cornice(shapely.box(-5.8, -5.8, 5.8, 5.8), 6.0, .3, .4); G.kubbe((0, 0), 4.6, 6.2, 1.3, 3.2, 24, 1.6, m=7)
    # soup kitchen north of the church: long hall with seven domes
    G.num = st; G.place(178.2, -18.0, gnd(215, -80), 32.55); G.prism([(-27.5, -69.4), (-25.2, -83.6), (43.0, -73.4), (41.5, -63.0), (7.9, -68.1), (7.4, -63.9)], -3, 6.0, T_STONE, T_LEAD, wins=lambda i, L: row(L, max(1, int(L / 5)), 1.2, 1.6, 2.4, 1))
    for u, v, r in ((-19, -76.3, 4.9), (-6, -73.6, 5.2), (6.2, -72.5, 3.6), (14.0, -71.8, 3.0), (20.8, -70.8, 2.9), (27.5, -69.8, 3.1), (36.3, -68.6, 3.8)): G.kubbe((u, v), r, 6.0, .8, r * .72, 24, 1.0, m=6)
    # fountain of Ahmed III: wide eaves, five little cupolas
    G.num = lg; G.place(280.2, 12.4, gnd(280, 12), 36.5); q = shapely.box(-4.9, -4.9, 4.9, 4.9); G.prism(q, -2, 6.6, T_STONE, None, wins=lambda i, L: [(L / 2, 1.0, 2.6, 4.2, 2)])
    for sx in (-1, 1):
        for sz in (-1, 1): G.drum((4.6 * sx, 4.6 * sz), 1.9, -2, 6.6, 12, win=(.7, 2.4, 3.0, 1))
    e = 8.1; G.flat(shapely.box(-e, -e, e, e), 6.6, T_STONE, -1); G.ring_walls([(-e, -e), (e, -e), (e, e), (-e, e)], 6.6, 6.95, T_LEAD); r = 3.0
    for a, b in (((-e, -e), (e, -e)), ((e, -e), (e, e)), ((e, e), (-e, e)), ((-e, e), (-e, -e))): k = r / e; G.quad((a[0], 6.95, a[1]), (b[0], 6.95, b[1]), (b[0] * k, 9.0, b[1] * k), (a[0] * k, 9.0, a[1] * k), (0, 1, 0), T_LEAD)
    G.flat(shapely.box(-r, -r, r, r), 9.0, T_LEAD); G.kubbe((0, 0), 1.7, 9.0, 1.0, 1.7, 16, 1.8, m=5)
    for sx in (-1, 1):
        for sz in (-1, 1): G.kubbe((4.3 * sx, 4.3 * sz), 1.2, 7.6, .9, 1.2, 12, 1.2, m=4)
