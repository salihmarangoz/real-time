"""Single towers and monuments. Sizes from the literature, positions from OSM."""
from geo import *
PI = np.pi
def site(G, x, z, y, a=0.): G.win = 2; return G.place(x, z, y, a)
def decals(G, r, y, n, w, h, k=1, off=0., ty=T_GLASS):
    """n little windows around a round shaft"""
    for i in range(n):
        t = off + TAU * i / n; e, q = arr(np.cos(t), np.sin(t)), arr(-np.sin(t), np.cos(t)); G.poly(shapely.Polygon(arch(0, y, w, h, k, 6)), lambda p: np.stack([e[0] * (r + .02) + q[0] * p[:, 0], p[:, 1], e[1] * (r + .02) + q[1] * p[:, 0]], 1), arr(e[0], 0, e[1]), ty)
def rail(G, r, y, n=48, h=1.05, ty=T_METAL):
    G.lathe((0, 0), [(r, y + h - .06), (r + .04, y + h), (r, y + h + .02), (r - .04, y + h), (r, y + h - .06)], n, ty); G.lathe((0, 0), [(r, y + h * .5), (r + .02, y + h * .5 + .03), (r - .02, y + h * .5 + .03), (r, y + h * .5)], n, ty)
    for i in range(n): t = TAU * i / n; G.beam((r * np.cos(t), y, r * np.sin(t)), (r * np.cos(t), y + h, r * np.sin(t)), .04, .04, ty)
def galata_tower(G, num, gnd):
    G.num = num("Galata Tower", (.46, .41, .34)); site(G, -312.6, -1918.4, 41.0); c = (0, 0); n = 56
    G.lathe(c, [(8.95, -6), (8.95, .8), (8.55, 1.3), (8.35, 13.6), (8.62, 13.9), (8.62, 14.4), (8.32, 14.7), (8.12, 33.0), (8.5, 33.4), (8.5, 34.0), (8.1, 34.3)], n, T_STONE); [decals(G, r, y, k, .55, 1.5, 1, o) for r, y, k, o in ((8.48, 6, 5, .3), (8.38, 11, 6, .9), (8.3, 18, 7, .2), (8.22, 24, 7, .7), (8.16, 29.2, 14, 0))]
    G.drum(c, 8.1, 34.3, 40.2, 14, win=(2.0, .7, 4.3, 1), depth=.9, pier=.18); G.lathe(c, [(8.1, 39.9), (8.5, 40.4), (9.3, 41.0), (9.45, 41.3), (9.45, 41.5), (6.9, 41.5)], n, T_STONE); rail(G, 9.35, 41.5, 60)
    G.drum(c, 7.0, 41.5, 46.2, 14, win=(1.5, .5, 3.3, 1), depth=.4); G.lathe(c, [(7.0, 45.8), (7.7, 46.3), (8.05, 46.5), (8.05, 46.9)], n, T_STONE); G.lathe(c, [(8.15, 46.8), (7.2, 48.4), (.35, 62.4)], n, T_LEAD, flute=lambda t: 1 + .012 * np.abs(np.sin(t * 14)) ** 9); G.finial(c, 62.2, 4.7, 12)
    for i in range(8): t = TAU * i / 8 + .2; e = arr(np.cos(t), np.sin(t)); p = e * 6.2; G.dome((p[0], p[1]), .8, 50.4, 1.0, 10, 3)
    am = (1.0, .60, .24)
    for i in range(10): t = TAU * i / 10; e = arr(np.cos(t), np.sin(t)); G.flood((e[0] * 13, .8, e[1] * 13), (e[0] * 7.6, 26, e[1] * 7.6), am, 14, 22)
    for i in range(14): t = TAU * (i + .5) / 14; e = arr(np.cos(t), np.sin(t)); G.flood((e[0] * 9.1, 41.8, e[1] * 9.1), (e[0] * 4.0, 56, e[1] * 4.0), am, 3.2, 30); G.light(e[0] * 7.6, 43.6, e[1] * 7.6, am, .12)
def beyazit_tower(G, num, gnd):
    G.num = num("Beyazıt Tower", (.63, .61, .56)); site(G, -1096.4, -491.6, 63.6); c = (0, 0); n = 48
    G.lathe(c, [(6.8, -4), (6.8, 1.6), (6.3, 2.0), (6.1, 6.6), (6.45, 7.0), (6.45, 7.5), (5.6, 8.6), (5.15, 10.2), (4.95, 25.6), (5.15, 25.8), (5.15, 26.3), (4.9, 26.6), (4.7, 42.6), (5.0, 43.0), (5.0, 43.6), (4.8, 44.0), (5.1, 45.4), (5.8, 47.4), (6.5, 49.0), (6.75, 49.4), (6.75, 50.0), (6.3, 50.2)], n, T_STONE); [decals(G, r, y, 4, .5, 1.6, 1, o) for r, y, o in ((5.15, 14, 0), (5.05, 21, .8), (4.95, 30, .4), (4.85, 37, 1.1))]
    G.drum(c, 6.2, 50.2, 55.4, 20, win=(1.15, .8, 2.9, 1), depth=.35); G.lathe(c, [(6.2, 55.0), (6.6, 55.5), (7.3, 55.9), (7.3, 56.3), (4.5, 57.4)], n, T_STONE); rail(G, 7.0, 56.3, 40, .9); y = 57.0
    for r, h in ((4.1, 4.6), (3.3, 4.3), (2.55, 4.0)): G.drum(c, r, y, y + h, 8, win=(1.15, h * .32, 1.2, 1), depth=.3, phase=PI / 8); G.lathe(c, [(r, y + h - .3), (r * 1.18, y + h), (r * 1.18, y + h + .25), (r * .8, y + h + .6)], 8, T_STONE, phase=PI / 8); y += h + .35
    rail(G, 2.6, y, 18, .9); G.lathe(c, [(1.5, y), (1.4, y + 2.0), (.5, y + 2.6), (.18, y + 3), (.05, 85)], 12, T_METAL); [G.beam((x, y, z), (x, y + 4.5, z), .05, .05) for x, z in ((1.6, 1.2), (-1.5, 1.4), (-1.2, -1.7), (1.5, -1.5))]
    gr = (.12, 1.0, .30)                                                                             # the tower tells the weather: green = rain
    for i in range(8): t = TAU * i / 8; e = arr(np.cos(t), np.sin(t)); G.flood((e[0] * 11, .6, e[1] * 11), (e[0] * 4.8, 30, e[1] * 4.8), (1.0, .78, .50), 9, 20); G.flood((e[0] * 7.0, 56.5, e[1] * 7.0), (e[0] * 2.6, 66, e[1] * 2.6), gr, 2.6, 32); G.light(e[0] * 5.6, 53, e[1] * 5.6, gr, .5)
def maiden_tower(G, num, gnd):
    G.num = num("Maiden's Tower", (.62, .59, .53)); site(G, 2198.0, -1416.4, 1.5, 80.8); w = lambda n, y, h=1.7, ww=1.0, k=0: lambda i, L: row(L, max(1, int(L / n)), ww, y, h, k)
    G.prism([(-10.5, -13), (10.5, -13), (10.5, 8), (-10.5, 8)], -3, .8, T_STONE, T_PAVING); hall = shapely.box(-9, -11.5, 9, 6.5); G.prism(hall, .5, 5.6, T_STONE, None, wins=w(3.0, 1.6, 2.0, 1.3)); G.cornice(shapely.geometry.polygon.orient(hall), 5.3, .3, .3)
    from historic import hip
    G.num = num("Maiden's Tower, tiles", (.36, .15, .09)); hip(G, hall, 5.6, .42, T_TILE, .7); G.num = num("Maiden's Tower", None)
    t = shapely.box(-4.6, -2.6, 4.6, 6.6); G.prism(t, .5, 17.2, T_STONE, T_LEAD, wins=lambda i, L: [(L / 2, 10.2, 1.0, 1.9, 1), (L / 2, 14.0, .9, 1.5, 1)]); G.cornice(shapely.geometry.polygon.orient(t), 11.9, .35, .22); G.cornice(shapely.geometry.polygon.orient(t), 16.8, .5, .75); c = (0, 2.0)
    for a, b in (((-5.2, -3.2), (5.2, -3.2)), ((5.2, -3.2), (5.2, 7.2)), ((5.2, 7.2), (-5.2, 7.2)), ((-5.2, 7.2), (-5.2, -3.2))):
        G.beam((a[0], 18.3, a[1]), (b[0], 18.3, b[1]), .06, .06); [G.beam((a[0] + (b[0] - a[0]) * k / 14, 17.3, a[1] + (b[1] - a[1]) * k / 14), (a[0] + (b[0] - a[0]) * k / 14, 18.3, a[1] + (b[1] - a[1]) * k / 14), .04, .04) for k in range(14)]
    G.num = num("Maiden's Tower, white storey", (.74, .72, .67)); G.drum(c, 4.35, 17.3, 22.4, 8, win=(1.15, 1.1, 2.5, 0), depth=.25, phase=PI / 8); G.lathe(c, [(4.35, 22.0), (4.95, 22.5), (4.95, 22.9)], 8, T_STONE, phase=PI / 8); G.lathe(c, [(4.9, 22.8), (4.5, 23.6), (4.2, 25.0), (3.4, 26.8), (2.3, 27.9), (2.1, 28.3)], 24, T_LEAD, smooth=True); G.lathe(c, [(2.7, 28.2), (2.7, 28.45), (0, 28.5)], 16, T_METAL)
    for i in range(12): a = TAU * i / 12; G.beam((2.6 * np.cos(a), 28.4, 2 + 2.6 * np.sin(a)), (2.6 * np.cos(a), 29.4, 2 + 2.6 * np.sin(a)), .05, .05)
    G.lathe(c, [(2.65, 29.35), (2.7, 29.4), (2.65, 29.45)], 16, T_METAL); G.lathe(c, [(.8, 28.4), (.7, 30.2), (.22, 30.6), (.16, 35), (.08, 42)], 10, T_METAL); G.finial(c, 41.9, 1.0, 6)
    G.num = num("Islet beacon", (.75, .72, .68)); G.lathe((-13.0, 0.5), [(1.5, .2), (.75, 5.2)], 8, T_STONE); G.lathe((-13.0, 0.5), [(.95, 5.2), (.95, 5.4), (.45, 5.5), (.45, 6.3), (.05, 6.8)], 8, T_METAL); G.light(-13.0, 6.1, .5, (.1, 1.0, .35), .35)
    wh = (1.0, .80, .55)
    for x in (-8.7, 8.7): [G.flood((x, 6.7, z), (np.sign(x) * 4.6, 12.5, z * .7 + .6), wh, .9, 44) for z in (-.5, 4.6)]              # on the roof of the hall, up the shaft
    for x in (-3, 3): G.flood((x, 7.6, -8.4), (x * .7, 12.5, -2.6), wh, 1.1, 42); G.flood((x * 1.2, 1.0, 8.1), (x * .8, 11, 6.6), wh, 1.3, 36)
    for x, z, a, b in ((-12.5, -8, -9, -7), (-12.5, 2, -9, 1.5), (12.5, -8, 9, -7), (12.5, 2, 9, 1.5), (-4.5, -15, -4, -11.5), (4.5, -15, 4, -11.5)): G.flood((x, .9, z), (a, 3.2, b), wh, .3, 50)
    for i in range(8): a = TAU * i / 8 + .2; G.flood((5.3 * np.cos(a), 17.6, 2 + 5.3 * np.sin(a)), (2.8 * np.cos(a), 25, 2 + 2.8 * np.sin(a)), wh, .55, 40)
    for v in (-10.5, -5, 0): G.light(-10.6, 3.6, v, (1.0, .7, .38), .06); G.light(10.6, 3.6, v, (1.0, .7, .38), .06)
def justice_tower(G, num, gnd):
    G.num = num("Topkapı, Tower of Justice", (.58, .53, .46)); site(G, 455.2, -455.1, 49.0, -62.8); b = shapely.box(-4.3, -4.3, 4.3, 4.3); o = shapely.geometry.polygon.orient(b); G.prism(b, -4, 24.2, T_STONE, T_LEAD, wins=lambda i, L: [(L / 2, 12, .8, 1.6, 1), (L / 2, 18.5, .8, 1.6, 1)]); G.cornice(o, 23.8, .6, .6)
    t = shapely.box(-3.6, -3.6, 3.6, 3.6); G.prism(t, 24.2, 33.6, T_STONE, None, wins=lambda i, L: row(L, 3, 1.15, 25.6, 5.8, 1), depth=.5); G.cornice(shapely.geometry.polygon.orient(t), 33.2, .7, .55); G.lathe((0, 0), [(5.6, 33.9), (4.2, 35.4), (2.2, 38.4), (.12, 43.6)], 4, T_LEAD, phase=PI / 4); G.finial((0, 0), 43.4, 2.4, 10)
    for x, z in ((7, 7), (-7, 7), (7, -7), (-7, -7)): G.flood((x, 12, z), (x * .3, 28, z * .3), (1.0, .70, .36), 3.0, 30)
def hippodrome(G, num, gnd):
    """obelisk of Theodosius, walled obelisk, serpent column, German Fountain"""
    G.num = num("Obelisk of Theodosius", (.52, .34, .27)); site(G, -212.8, 270.1, float(gnd(-212.8, 270.1)), 50.3); q = lambda r: [r * 2 ** .5 for _ in (0,)][0]
    G.lathe((0, 0), [(q(2.0), 5.6), (q(1.95), 5.7), (q(1.12), 4.9 + 18.2), (.02, 25.4)], 4, T_STONE, phase=PI / 4); G.num = num("Obelisk of Theodosius, marble base", (.60, .57, .52)); G.box(-2.9, 2.9, -2.9, 2.9, -2, 1.3, T_STONE); G.box(-1.9, 1.9, -1.9, 1.9, 1.3, 2.6, T_STONE); G.box(-1.6, 1.6, -1.6, 1.6, 2.6, 5.0, T_STONE); [G.box(x - .28, x + .28, z - .28, z + .28, 5.0, 5.7, T_GOLD) for x in (-1.2, 1.2) for z in (-1.2, 1.2)]
    G.num = num("Walled Obelisk", (.44, .39, .32)); site(G, -259.8, 328.1, float(gnd(-259.8, 328.1)), 50.3); [G.box(-r, r, -r, r, -2 if i == 0 else .55 * i, .55 * (i + 1), T_STONE) for i, r in enumerate((3.8, 3.3, 2.8))]; G.lathe((0, 0), [(q(1.75), 1.6), (q(.95), 30.6), (.02, 32)], 4, T_STONE, phase=PI / 4)
    G.num = num("Serpent Column", (.16, .20, .14)); site(G, -237.0, 299.0, float(gnd(-237, 299)) - .4)
    for k in range(3): t = np.linspace(0, 1, 60); a = t * TAU * 6 + k * TAU / 3; G.tube(np.stack([.22 * np.cos(a), t * 5.3, .22 * np.sin(a)], 1), .19, 7, T_METAL)
    G.num = num("German Fountain", (.55, .54, .47)); site(G, -106.0, 138.0, float(gnd(-106, 138)), 0); o8 = lambda r: shapely.Polygon([(r * np.cos(PI / 8 + k * PI / 4), r * np.sin(PI / 8 + k * PI / 4)) for k in range(8)])
    [G.prism(o8(r), -2 if i == 0 else i * .35, (i + 1) * .35, T_STONE, T_STONE) for i, r in enumerate((5.6, 5.1, 4.6))]
    for k in range(8): a = PI / 8 + k * PI / 4; G.lathe((3.9 * np.cos(a), 3.9 * np.sin(a)), [(.42, 1.0), (.42, 1.5), (.27, 1.6), (.25, 4.6), (.42, 4.9)], 10, T_STONE)
    G.drum((0, 0), 4.3, 4.9, 7.6, 8, win=(2.5, 0.01, 1.7, 1), depth=.7, glass=None, phase=PI / 8); G.lathe((0, 0), [(4.3, 7.2), (4.9, 7.6), (4.9, 7.9), (4.2, 8.1)], 8, T_STONE, phase=PI / 8); G.num = num("German Fountain, copper dome", (.17, .33, .27)); G.lathe((0, 0), [(4.2, 8.0), (4.0, 9.4), (3.0, 11.0), (1.5, 12.0), (.25, 12.4)], 32, T_LEAD, smooth=True); G.finial((0, 0), 12.2, 1.6, 8)
    G.num = num("Column of Constantine", (.40, .24, .19)); site(G, -559.2, -21.5, float(gnd(-559, -21)), 5); G.lathe((0, 0), [(q(4.6), -2), (q(4.6), 2.4), (q(3.4), 4.2), (q(2.7), 9.6), (q(2.2), 10.4)], 4, T_STONE, phase=PI / 4); y = 10.4
    for i in range(7): G.lathe((0, 0), [(1.62, y), (1.55, y + 2.5), (1.72, y + 2.55), (1.72, y + 2.8), (1.6, y + 2.85)], 24, T_STONE); y += 2.85
    G.lathe((0, 0), [(1.6, y), (1.9, y + .5), (1.9, y + 4.0), (2.1, y + 4.3), (2.1, y + 4.7), (0, y + 4.8)], 20, T_STONE)
    for (x, z), h in (((-212.8, 270.1), 15), ((-259.8, 328.1), 18), ((-559.2, -21.5), 20)):
        site(G, x, z, float(gnd(x, z)), 0); [G.flood((6 * np.cos(a), .5, 6 * np.sin(a)), (0, h, 0), (1.0, .72, .40), 3.0, 18) for a in (.6, 2.2, 3.7, 5.3)]
def cistern_corner(G, num, gnd):
    """the well over the cistern at the origin, the Milion stone and the old water tower beside it"""
    y = float(gnd(0, 0)); G.num = num("Well head, marble", (.62, .60, .55)); site(G, 0, 0, y); G.lathe((0, 0), [(1.75, -.3), (1.75, .16), (1.05, .16), (1.05, .30), (.93, .36), (.88, .82), (.98, .92), (.98, 1.04), (.62, 1.04)], 24, T_STONE); G.lathe((0, 0), [(.62, 1.04), (.62, .02)], 24, T_STONE)
    G.num = num("Well shaft, dark", (.004, .004, .004)); G.flat(shapely.Point(0, 0).buffer(.66, 6), .05, T_STONE)
    G.num = num("Milion, marble", (.55, .52, .46)); site(G, 7.2, 31.5, float(gnd(7.2, 31.5)), 12); G.box(-.9, .9, -.9, .9, -.4, .35, T_STONE); G.lathe((0, 0), [(.52, .3), (.46, 3.1), (.60, 3.25), (.60, 3.5), (0, 3.5)], 4, T_STONE, phase=PI / 4)
    G.num = num("Water tower, brick and stone", (.42, .36, .28)); site(G, -1.2, 38.2, float(gnd(-1.2, 38.2)), 14); G.lathe((0, 0), [(2.25, -1), (2.25, .7), (2.05, .8), (1.45, 9.6), (1.62, 9.7), (1.62, 10.0), (0, 10.1)], 4, T_STONE, phase=PI / 4)
def camlica_tower(G, num, gnd):
    G.num = num("Çamlıca Tower", (.62, .63, .65)); site(G, 7370, -889, float(gnd(7370, -889)), 20); g = lambda y: np.interp(y, [0, 8, 30, 70, 105, 125, 150, 175, 196, 210, 221], [21, 14.5, 10.5, 8.2, 8.6, 11.5, 15.2, 16.0, 13.4, 8.0, 4.2]); ys = np.r_[-6, np.linspace(0, 221, 60)]
    G.lathe((0, 0), [(g(max(0, y)), y) for y in ys], 40, T_METAL, smooth=True, flute=lambda t: 1 + .16 * np.cos(2 * t))
    for y in np.arange(112, 206, 5.2): r = g(y); G.lathe((0, 0), [(r * 1.0 + .25, y), (r * 1.0 + .25, y + 2.6)], 40, T_GLASS, flute=lambda t: 1 + .16 * np.cos(2 * t))
    G.lathe((0, 0), [(3.6, 219), (3.2, 245), (2.4, 246), (2.0, 285), (1.3, 286), (1.0, 325), (.5, 326), (.25, 369)], 12, T_METAL)
    for y, k in ((222, 3), (285, 2), (325, 1.5), (369, 1.5)): G.light(0, y, 0, (1.0, .05, .03), k)
    for a in np.arange(12) * TAU / 12: G.flood((24 * np.cos(a), 1, 24 * np.sin(a)), (9 * np.cos(a), 110, 9 * np.sin(a)), (.75, .85, 1.0), 60, 16)
def aqueduct(G, num, gnd):
    """aqueduct of Valens: two tiers of arches; the crown is level, the ground falls to a saddle"""
    G.num = num("Aqueduct of Valens", (.43, .37, .30)); A, B = arr(-2156, -1037), arr(-1673, -695); L = np.hypot(*(B - A)); a = np.degrees(np.arctan2(*(B - A)[::-1])); y0 = 36.0; G.win = 1; G.place(*A, y0, a); top = 28.0; s = 7.85; n = int(L / s)
    g = lambda u: float(gnd(*G.world(u, 0, 0)[[0, 2]])) - y0; dep = 5.2
    for w0 in range(0, n, 6):                                                                     # six bays per wall piece
        u0, u1 = w0 * s, min(n, w0 + 6) * s; lo = min(g(u0), g((u0 + u1) / 2), g(u1)) - 2; b = []
        for i in range(w0, min(n, w0 + 6)):
            c = (i + .5) * s - u0; gg = g(u0 + c); m = 15.2
            if top - 3 - max(gg, m) > 4: b.append((c, max(gg + .1, m + 1.0), 4.1, top - 3.4 - max(gg + .1, m + 1.0), 1))
            if m - gg > 4.5: b.append((c, gg - .2, 4.6, m - gg - .8, 1))
        if g((u0 + u1) / 2) > top - 2.5: continue
        # open arches: wall() makes front, back and reveals
        G.wall((u0, -dep / 2), (u1, -dep / 2), lo, top, b, back=dep, glass=None); G.quad((u0, top, -dep / 2), (u1, top, -dep / 2), (u1, top, dep / 2), (u0, top, dep / 2), (0, 1, 0), T_STONE)
    for u in np.arange(14, L - 14, 23.5):
        for v in (-6, 6): G.flood((u, max(0, g(u)) + .6, v), (u, 20, v * .4), (1.0, .62, .27), 2.2, 45)
def irene(G, num, gnd):
    """Hagia Irene in the first court of the palace"""
    G.num = num("Hagia Irene", (.45, .27, .20)); site(G, 252.1, -163.2, float(gnd(252, -163)), 40.96); G.win = 1; from hagia import shed
    G.prism(shapely.box(-48, -16.4, -22, 16.4), -4, 9.5, T_STONE, T_LEAD, wins=lambda i, L: row(L, max(1, int(L / 5)), 1.5, 4.5, 2.6, 1)); body = shapely.box(-22, -16.4, 38, 16.4); G.prism(body, -4, 13.0, T_STONE, None, wins=lambda i, L: row(L, max(1, int(L / 5.4)), 1.7, 6.0, 4.0, 1) + row(L, max(1, int(L / 5.4)), 1.7, .8, 3.4, 1))
    for v0, v1 in ((16.4, 9.2), (-16.4, -9.2)): G.quad((-22, 13.0, v0), (38, 13.0, v0), (38, 16.6, v1), (-22, 16.6, v1), (0, 1, 0), T_LEAD); [G.quad((u, 13, v0), (u, 13, v1), (u, 16.6, v1), (u, 16.6, v1), (np.sign(u), 0, 0), T_STONE) for u in (-22, 38)]
    G.prism(shapely.box(-22, -9.2, 38, 9.2), 12, 20.0, T_STONE, T_LEAD, wins=lambda i, L: row(L, max(1, int(L / 5)), 1.6, 17.0, 2.0, 1)); G.box(8.5, 27.5, -10.5, 10.5, 12, 24.0, T_STONE, T_LEAD); G.win = 2
    G.drum((18, 0), 8.6, 23.9, 29.6, 20, win=(1.35, .9, 3.6, 1), pier=.5); G.lathe((18, 0), [(8.6, 29.3), (9.1, 29.6), (9.1, 29.9), (8.5, 30.0)], 40, T_LEAD); G.dome((18, 0), 8.5, 29.9, 4.6, 48, 8, ribs=20, rib=.008); G.finial((18, 0), 34.4, 1.6, 6); G.dome((-3, 0), 8.0, 19.9, 4.4, 36, 7); G.drum((38, 0), 7.6, -4, 14.5, 5, win=(1.8, 8.5, 4.2, 1), a0=-PI / 2, a1=PI / 2); G.dome((38, 0), 7.6, 14.5, 5.0, 28, 6, a0=-PI / 2, a1=PI / 2)
def palace_wall(G, num, gnd):
    """walls with battlements and towers: outer wall of the palace, sea walls, the land walls further out in a simpler form"""
    import pickle
    G.num = num("City walls", (.42, .36, .29)); G.win = 0; seen = set(); tot = 0
    for p, t, i in pickle.load(open(f"{TMP}/osm.pkl", "rb"))["line"]:
        if not (t.get("barrier") == "city_wall" or "wall" in str(t.get("historic", ""))) or i in seen or t.get("ruins") == "yes": continue
        seen.add(i); c = p.representative_point(); r = np.hypot(c.x, c.y)
        if r > 9000 or p.length < 30: continue
        for ln in ([p] if p.geom_type == "LineString" else shapely.get_parts(p)):
            closed = ln.is_closed and shapely.Polygon(ln).area < .25 * ln.length * 8
            if closed: continue                                                        # outlines of thick walls: use their long side only
            q = np.asarray(shapely.segmentize(ln.simplify(.8), 26 if r < 2500 else 60).coords); H, w = (8.5, 2.6) if r < 2500 else (11.0, 4.0); near = r < 2500
            if len(q) < 2: continue
            g = np.array([float(gnd(*z)) for z in q]); d = np.diff(q, axis=0); L = np.hypot(*d.T); tot += L.sum(); acc = 0
            for k in range(len(d)):
                if L[k] < .5: continue
                e = d[k] / L[k]; a = np.degrees(np.arctan2(e[1], e[0])); y = min(g[k], g[k + 1]); G.place(q[k][0], q[k][1], y, a); h0, h1 = g[k] - y + H, g[k + 1] - y + H
                for v, s in ((-w / 2, -1), (w / 2, 1)): G.quad((0, -3, v), (L[k], -3, v), (L[k], h1, v), (0, h0, v), (0, 0, s), T_STONE)
                G.quad((0, h0, -w / 2), (L[k], h1, -w / 2), (L[k], h1, w / 2), (0, h0, w / 2), (0, 1, 0), T_STONE)
                if near:
                    for u in np.arange(.8, L[k] - .8, 2.3): hh = h0 + (h1 - h0) * u / L[k]; G.box(u, u + 1.25, w / 2 - .6, w / 2, hh - .1, hh + 1.15, T_STONE); 
                acc += L[k]
                if acc > (62 if near else 70): acc = 0; s = 3.0 if near else 5.0; G.box(-s, s, -s, s, -4, h0 + (3.5 if near else 5), T_STONE); [G.box(x - .6, x + .6, z - .6, z + .6, h0 + (3.5 if near else 5), h0 + (4.6 if near else 6.2), T_STONE) for x in (-s + .6, 0, s - .6) for z in (-s + .6, 0, s - .6) if (x, z) != (0, 0)]
    print("walls", round(tot), "m")
def all_towers(G, num, gnd):
    for f in (galata_tower, beyazit_tower, maiden_tower, justice_tower, hippodrome, cistern_corner, camlica_tower, aqueduct, irene, palace_wall): f(G, num, gnd)
