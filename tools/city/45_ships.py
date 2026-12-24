"""ships.rtm + ship_lights.npy: city ferries at the piers and under way, tour boats, freighters at anchor in the Marmara, two ships in the strait."""
import json, pickle
from ground import *
from geo import *
from bridges import deck
rng = np.random.default_rng(12); gr = Ground(); land = gr.G["land"]; shapely.prepare(land); G = Geo(); NUM = json.load(open(f"{OUT}/numbers.json"))
def num(name, alb, emit=None):
    if name not in NUM: NUM[name] = dict(num=max(v["num"] for v in NUM.values()) + 1, albedo=alb)
    if emit: NUM[name]["emit"] = emit
    return NUM[name]["num"]
WHITE, RED, GREEN = (1.0, .92, .80), (1.0, .03, .02), (.02, 1.0, .25)
def outline(L, B, fine=.42, stern=.82, y=0., k=1.0):
    """deck plan of a hull: square stern, pointed bow at +u"""
    u = np.linspace(0, 1, 9); f = B / 2 * k * (1 - u ** 2.2); x = L / 2 - L * fine * (1 - u); a = np.concatenate([[(-L / 2, B / 2 * stern * k), (-L * .38, B / 2 * k)], np.stack([x, f], 1)]); b = a[::-1][1:] * [1, -1]; p = np.vstack([a, b]); return np.stack([p[:, 0], np.full(len(p), y), p[:, 1]], 1)
def hull(L, B, h, low, col_low, col_up):
    """hull from below the water to deck height h with a boot top at height low"""
    G.num = col_low; r0, r1 = outline(L * .94, B, y=-2.0, k=.86), outline(L * .97, B, y=low, k=.97); G.loft([r0, r1], T_METAL); G.num = col_up; r2 = outline(L, B, y=h, k=1.0); G.loft([r1, r2], T_METAL); G.flat(shapely.Polygon(r2[:, [0, 2]]), h, T_CLUTTER); r3 = outline(L, B, y=h + 1.0); G.loft([r2, r3], T_METAL)
def cabin(u0, u1, B, y, h, c_wall, c_glass, sill=.9, wh=1.05, pitch=1.6, nose=1.5):
    """deck house with a band of lit windows"""
    p = shapely.Polygon([(u0, -B / 2), (u1 - nose, -B / 2), (u1, -B * .22), (u1, B * .22), (u1 - nose, B / 2), (u0, B / 2)]); G.num = c_wall; G.prism(p, y, y + h, T_METAL, T_METAL); c = np.asarray(p.exterior.coords); c = c if shapely.Polygon(c).exterior.is_ccw else c[::-1]; G.num = c_glass
    for a, b in zip(c[:-1], c[1:]):
        L = np.hypot(*(b - a)); n = int((L - .3) / pitch); d = (b - a) / max(L, 1e-6); o = np.array([d[1], -d[0]]) * .025
        for i in range(n): p0 = a + d * (L * (i + .5) / n - pitch * .38) + o; p1 = p0 + d * pitch * .76; G.quad((p0[0], y + sill, p0[1]), (p1[0], y + sill, p1[1]), (p1[0], y + sill + wh, p1[1]), (p0[0], y + sill + wh, p0[1]), (o[0], 0, o[1]), T_GLASS)
def nav(L, B, ym, way):
    if way: G.light(L * .30, ym, 0, WHITE, .35); G.light(L * .28, ym - 3, B * .5, GREEN, .12); G.light(L * .28, ym - 3, -B * .5, RED, .12); G.light(-L * .49, 5, 0, WHITE, .12)
    else: G.light(L * .42, ym * .7, 0, WHITE, .25); G.light(-L * .45, ym * .55, 0, WHITE, .2)
def ferry(x, z, a, way, big=True):
    L, B = (66, 12.6) if big else (44, 9.2); G.place(x, z, 0, a); w = num("Ferry, white", (.72, .72, .70)); d = num("Ferry, dark hull", (.05, .10, .16) if big else (.30, .06, .05)); g = num("Ferry windows", (.3, .25, .2), (.22, .17, .11)); f = num("Ferry funnel", (.75, .52, .08)); s = L / 66
    hull(L, B, 2.6 * s ** .5, .9, d, w); y = 2.6 * s ** .5; cabin(-L * .42, L * .30, B * .92, y, 2.6, w, g); cabin(-L * .36, L * .22, B * .84, y + 2.6, 2.5, w, g); G.num = w; G.box(-L * .40, L * .26, -B * .47, B * .47, y + 5.1, y + 5.3, T_METAL, T_CLUTTER, True); cabin(L * .10, L * .20, B * .55, y + 5.3, 2.5, w, g, 1.0, .9, 1.2, .8)
    if big: G.num = f; G.lathe((-L * .06, 0), [(1.7, y + 5.2), (1.5, y + 9.0), (1.55, y + 9.0), (1.55, y + 9.6), (0, y + 9.6)], 14, T_METAL)
    G.num = f; G.lathe((L * .12, 0), [(.16, y + 7.5), (.07, y + 14.5)], 6, T_METAL); G.lathe((-L * .28, 0), [(.16, y + 5.2), (.07, y + 11.5)], 6, T_METAL)
    for u in np.linspace(-L * .38, L * .24, 7 if big else 5): [G.light(u, y + 4.9, v * B * .48, (1.0, .86, .66), .10) for v in (-1, 1)]
    nav(L, B, y + 13, way)
def cargo(x, z, a, way, L=170, tanker=False):
    B = L * .155; h = L * .052; k = int(rng.integers(0, 3)); G.place(x, z, 0, a); red = num("Ship, antifouling", (.24, .05, .04)); up = num(f"Ship, hull {k}", [(.05, .07, .11), (.17, .05, .04), (.06, .13, .10)][k]); w = num("Ship, superstructure", (.66, .65, .60)); g = num("Ship windows", (.3, .28, .25), (.10, .085, .06)); c = num("Ship, deck gear", (.45, .30, .08)); hull(L, B, h, 3.2, red, up); u0 = -L * .47; y = h
    for i in range(4): cabin(u0 + i * .8, u0 + L * .10 - i * .6, B * (.86 - .06 * i), y, 2.9, w, g, 1.0, .9, 2.4, .2); y += 2.9
    G.num = w; G.box(u0 + L * .055, u0 + L * .085, -B * .54, B * .54, y, y + 2.8, T_METAL, T_METAL, True); G.num = g; G.quad((u0 + L * .0855, y + 1.1, -B * .5), (u0 + L * .0855, y + 1.1, B * .5), (u0 + L * .0855, y + 2.2, B * .5), (u0 + L * .0855, y + 2.2, -B * .5), (1, 0, 0), T_GLASS); G.num = up; G.box(u0 + 1.5, u0 + 6.5, -2.4, 2.4, y - 2, y + 6.5, T_METAL, T_METAL); G.num = w; G.lathe((u0 + L * .07, 0), [(.35, y + 2.8), (.12, y + 11)], 6, T_METAL)
    if tanker: G.num = c; [G.beam((-L * .34, h + 1.6, v), (L * .36, h + 1.6, v), .5, .5) for v in (-1.8, -.6, .6, 1.8)]; G.lathe((0, 5), [(.5, h), (.4, h + 11)], 8, T_METAL); G.beam((0, h + 10, 5), (14, h + 13, 5), .5, .5)
    else:
        for i in range(5): u = -L * .33 + i * L * .148; G.num = c if i % 2 else up; G.box(u, u + L * .115, -B * .34, B * .34, h, h + 2.1, T_METAL, T_METAL)
        G.num = c
        for i in range(4): u = -L * .20 + i * L * .148; G.lathe((u, 0), [(1.1, h), (.9, h + 15)], 8, T_METAL); G.beam((u, h + 14.5, 0), (u + L * .11, h + 11, 0), .8, .9)
    for i in range(7): u = -L * .36 + i * L * .13; G.light(u, h + 9, (-1) ** i * B * .3, (1.0, .80, .52) if i % 3 else (.95, .97, 1.0), .9 if not way else .02)
    for v in (-.5, .5): G.light(u0 + L * .11, h + 11.5, B * v, (1.0, .72, .40), 1.4 if not way else .1)
    nav(L, B, h + 24, way)
def berth(x, z, off):
    """place beside the nearest quay: position off the shore, parallel to it"""
    c = shapely.boundary(land.intersection(shapely.Point(x, z).buffer(600))); c = shapely.union_all([g for g in shapely.get_parts(c) if g.length > 0]); p = shapely.Point(x, z); q = shapely.get_coordinates(shapely.shortest_line(p, c))[1]; d = c.interpolate(c.project(shapely.Point(q)) + 4).coords[0] - q; a = np.degrees(np.arctan2(d[1], d[0])); n = np.array([-d[1], d[0]]) / np.hypot(*d); n = n if not land.contains(shapely.Point(q + n * 3)) else -n; e = q + n * off; return e[0], e[1], a + 180 * rng.integers(0, 2)
sea = lambda x, z, m=30: not land.intersects(shapely.Point(x, z).buffer(m)); used = []
def go(f, x, z, a, *k, room=45, **kw):
    if sea(x, z, 4) and all(np.hypot(x - u[0], z - u[1]) > room for u in used): used.append((x, z)); f(x, z, a, *k, **kw); return 1
    return 0
n = 0
for x, z in ((-250, -1040), (-150, -1055), (-330, -1010), (-60, -1060), (-60, -1560), (40, -1600), (-150, -1540), (2760, -1990), (2830, -1880), (2260, -3480), (2350, -3430), (1420, -2680), (1500, -2760), (3720, 1890), (3640, 1960), (3520, 1300)): b = berth(x, z, 9.5); n += go(ferry, *b, False, bool(rng.random() < .7))
for x, z in ((-560, -1130), (-600, -1170), (-640, -1200), (-690, -1230), (-480, -1550), (-540, -1590), (260, -1010), (330, -1000)): b = berth(x, z, 7.5); n += go(ferry, *b, False, False)
for x, z, a, big in ((250, -1290, -20, True), (820, -1450, 165, True), (1330, -760, 60, True), (1780, -2050, -48, True), (2450, -2650, 130, False), (1150, -1900, 200, False), (640, -1750, 35, False), (2050, 350, 62, True), (2750, 1100, 240, True), (1900, -2950, -50, False), (3350, -3300, -38, True), (-150, -1330, 150, False), (3100, -2700, 140, True), (1450, 200, 245, True)): n += go(ferry, x, z, a, True, big)
wind = 135.0                                                                                          # at anchor the ships lie head to the south-westerly storm
for _ in range(400):
    x, z = rng.uniform(-9500, 900), rng.uniform(1500, 8200)
    if len(used) - n > 28: break
    if sea(x, z, 420) and z > 1700 - .12 * x - 900: go(cargo, x, z, wind + rng.normal(0, 7), False, room=620, L=rng.uniform(95, 215), tanker=bool(rng.random() < .3))
for x, z, a, L, t in ((3050, -3150, -42, 235, True), (1050, 900, 292, 180, False), (5250, -5650, -58, 165, False), (900, 3600, 285, 200, True)): go(cargo, x, z, a, True, L=L, tanker=t)
p, i, nn, u, t = G.arrays(); write_rtm(f"{OUT}/ships.rtm", p, i, nn, u, t); np.save(f"{TMP}/ship_lights.npy", np.array(G.lights, np.float32)); save_json(f"{OUT}/numbers.json", NUM); print("ships", len(used), "triangles", len(i), "lights", len(G.lights))
