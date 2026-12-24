"""The house of bars 67-68 from outside, and its street: a row of houses on a lane above the shore road of Uskudar, across the water from the old town. Writes assets/room/house.rtm, and
green.bin, the trees and bushes on the slope below the lane, in the format of assets/city/trees.bin (metres of the city).
The room's metres (room.py): the hole is at (0, 1.72, 0), in the middle plank of the shutter of a small window; x goes into the house, z to the right as one faces it from the sea. The lane slopes: lane(z).
Triangle ids: number << 4 | material, as in shaders/city/room_front.glsl; uv in metres, on planks 0..1 across"""
import os
import cv2
import numpy as np
from kit import Mesh, curve, disc, unit
from models import load

WALL, TRIM, WOOD, ROOF, IRON, PANE, BULB, ENAMEL, STONE, PAVE, LEAF, PETAL, CLAY, SCAN, CAR, WIRE = range(16)
X, Y, Z = np.eye(3); rng = np.random.default_rng(5); M = Mesh(); num = 0; EDGE = -7.4            # EDGE: the lane's side towards the sea
lane = lambda z: -9.2 + .016 * z + .00045 * z * z           # as in room_front.glsl; everywhere over the city's own ground


def ident(mat, n=None):
    global num
    num += 1
    return (num if n is None else n) << 4 | mat


def bar(a, b, w, t, mat, across=Y, bevel=.003, uv=0.):      # a straight piece from a to b, w wide along 'across', t thick
    a, b = np.array(a, float), np.array(b, float); M.board((a + b) / 2, b - a, across, (w, t, np.linalg.norm(b - a)), ident(mat) if np.isscalar(mat) and mat < 16 else mat, bevel, 9., 1, (0, uv))


def box(lo, hi, mat):
    lo, hi = np.array(lo, float), np.array(hi, float); d = hi - lo; i = ident(mat) if mat < 16 else mat
    for a in range(3):
        u, v = np.roll(np.eye(3), a, 0)[1] * 1., np.roll(np.eye(3), a, 0)[2] * 1.; u, v = u * (u @ d), v * (v @ d); M.patch(hi - u - v, u, v, 99, i); M.patch(lo, v, u, 99, i)


def tube(points, r, mat=IRON, n=60, seg=10): q, nr = disc(1, seg); M.sweep(q, nr, curve(points, n), ident(mat), (.3, .2, 1), np.full(n, r))


def rod(a, b, r, mat, seg=6): q, nr = disc(r, seg); M.sweep(q, nr, np.array([a, b], float), mat, (.3, .2, 1) if abs(unit(np.subtract(b, a)) @ unit([.3, .2, 1])) < .9 else X, caps=False)


def front(x, z0, z1, y0, y1, holes, i):                    # a wall towards the sea with openings: (z0, z1, y0, y1)
    zs, ys = (sorted({a, b, *(q[k + j] for q in holes for j in (0, 1) if a < q[k + j] < b)}) for a, b, k in ((z0, z1, 0), (y0, y1, 2)))
    for a, b in zip(zs, zs[1:]):
        for c, d in zip(ys, ys[1:]):
            if not any(q[0] < (a + b) / 2 < q[1] and q[2] < (c + d) / 2 < q[3] for q in holes): M.patch((x, c, a), (0, 0, b - a), (0, d - c, 0), 99, i, (a, c))


def window(z, y0, w, h, x, i, floor, lit=0, cols=2, transom=False, dep=.15, surround=True, net=1, door=False):
    """Its reveal in the wall's plaster, a white surround and sill, white sashes and the pane, behind which the shader puts a room. lit: 0..3; net: 0 none, 1 a net curtain, 2 curtains drawn aside, 3 a blind"""
    a, b, y1 = z - w / 2, z + w / 2, y0 + h; f = .052
    M.patch((x, y0, a), (dep, 0, 0), (0, h, 0), 99, i); M.patch((x, y0, b), (0, h, 0), (dep, 0, 0), 99, i); M.patch((x, y1, a), (dep, 0, 0), (0, 0, w), 99, i); M.patch((x, y0, a), (0, 0, w), (dep, 0, 0), 99, i)
    if surround:
        for s in (a - .055, b + .055): bar((x - .008, y0, s), (x - .008, y1 + .11, s), .11, .036, TRIM, Z)
        bar((x - .008, y1 + .055, a), (x - .008, y1 + .055, b), .11, .036, TRIM); bar((x - .030, y1 + .128, a - .15), (x - .030, y1 + .128, b + .15), .040, .080, TRIM)
        if not door: bar((x - .035, y0 - .022, a - .14), (x - .035, y0 - .022, b + .14), .046, .100, TRIM)
    q = x + dep - .030
    for s in (a + f / 2, b - f / 2): bar((q, y0, s), (q, y1, s), f, .060, TRIM, Z)
    for s in (y0 + f / 2, y1 - f / 2): bar((q, s, a + f), (q, s, b - f), f, .060, TRIM)
    top = y1 - .30 * h if transom else y1
    if transom: bar((q - .004, top, a + f), (q - .004, top, b - f), .062, .066, TRIM)
    for k in range(1, cols): s = a + w * k / cols; bar((q - .006, y0 + f, s), (q - .006, y1 - f, s), .074, .064, TRIM, Z)
    for k in range(cols):                                      # the sashes themselves, set back a little
        c, d = a + w * k / cols + .040, a + w * (k + 1) / cols - .040
        for s in (c + .018, d - .018): bar((q + .012, y0 + f, s), (q + .012, top - .03, s), .036, .040, TRIM, Z)
        for s in (y0 + f + .018, top - .048) + ((y0 + .30 * h,) if door else ()): bar((q + .012, s, c), (q + .012, s, d), .036, .040, TRIM)
    seed = int(rng.integers(256)); M.patch((x + dep, y0, a), (0, 0, w), (0, h, 0), 99, ident(PANE, seed | lit << 8 | net << 10 | int(round(w * 20)) << 12), (-w / 2, y0 - floor))
    return a, b, y0, y1


def geraniums(at, size, n, seed, colour):                     # leaves like coins, umbels of small flowers over them
    r = np.random.default_rng(seed); at, size = np.array(at, float), np.array(size, float); L, F = ident(LEAF, seed * 8), ident(PETAL, colour)
    def coins(c, nn, rad, k, i, cup=.25):
        a = np.arange(k) * 2 * np.pi / k; s = unit(np.cross(nn, r.normal(size=nn.shape))); t = np.cross(nn, s); ring = c[:, None] + rad[:, None, None] * (np.cos(a)[None, :, None] * s[:, None] + np.sin(a)[None, :, None] * t[:, None]) + (cup * rad)[:, None, None] * nn[:, None]; P = np.concatenate([c[:, None], ring], 1); m = len(c); j = np.arange(k)
        T = np.stack([np.zeros(k, int), 1 + j, 1 + (j + 1) % k], 1)[None] + (np.arange(m) * (k + 1))[:, None, None]; N = np.repeat(nn[:, None], k + 1, 1); M.add(P, N, np.broadcast_to(np.concatenate([[[0, 0]], np.stack([np.cos(a), np.sin(a)], 1)]), (m, k + 1, 2)), T.reshape(-1, 3), i)
    e = unit(r.normal(size=(n, 3))) * r.random((n, 1)) ** .4; e[:, 1] = abs(e[:, 1]); c = at + e * size; coins(c, unit(e * [1, 1, 1] + [0, .9, 0] + r.normal(size=(n, 3)) * .45), r.uniform(.020, .038, n), 7, L)
    m = max(3, n // 16); e = unit(r.normal(size=(m, 3)) * [1, .5, 1] + [0, .9, 0]); c = at + e * size * r.uniform(1.02, 1.30, (m, 1)); q = unit(r.normal(size=(m, 16, 3)) + [0, .5, 0]); coins((c[:, None] + q * r.uniform(.020, .030, (m, 1, 1))).reshape(-1, 3), q.reshape(-1, 3), r.uniform(.010, .015, m * 16), 5, F, .15)


def pot(at, r, h, seed, colour): M.lathe([(0, 0), (r * .70, 0), (r * .96, h * .80), (r * .96, h * .82), (r * 1.08, h * .82), (r * 1.08, h), (r * .93, h), (r * .90, h * .88), (0, h * .88)], ident(CLAY), at, 28); geraniums(np.add(at, (0, h, 0)), (r * 1.35, r * 1.6, r * 1.35), 170, seed, colour)


def planter(x, y, z0, z1, seed, colour):                      # hung on the rail
    box((x - .10, y, z0), (x + .08, y + .17, z1), CLAY); n = max(1, round((z1 - z0) / .22))
    for k in range(n): geraniums((x - .01, y + .17, z0 + (k + .5) * (z1 - z0) / n), (.13, .20, .14), 120, seed * 9 + k, colour)


def balcony(z0, z1, y, x, d=.92, plants=True, seed=1):
    box((x - d, y - .15, z0), (x + .02, y, z1), TRIM); bar((x - d - .012, y - .035, z0 - .02), (x - d - .012, y - .035, z1 + .02), .07, .028, TRIM); a = x - d + .05; i = ident(IRON); H = 1.0
    for p, q in (((a, z0 + .04), (a, z1 - .04)), ((a, z0 + .04), (x, z0 + .04)), ((a, z1 - .04), (x, z1 - .04))):
        p, q = (np.array((v[0], y, v[1])) for v in (p, q)); u = unit(q - p); l = np.linalg.norm(q - p); side = np.cross(Y, u)
        for s, w, t in ((H, .026, .050), (H - .12, .014, .024), (.09, .018, .026)): M.board((p + q) / 2 + Y * s, u, side, (t, w, l + .02), i, .003, 9)
        n = max(2, round(l / .115))
        for k in range(n + 1): b = p + u * l * k / n; r = .012 if k % n == 0 else .0065; rod(b + Y * .02, b + Y * (H - .005), r, i)
        for k in range(n): M.sweep(*disc(.0045, 5), (p + u * l * (k + .5) / n + Y * (H - .060))[None] + np.stack([np.cos(t := np.linspace(0, 2 * np.pi, 13)), np.sin(t)], 1) @ np.stack([u * .050, Y * .050]), i, side, caps=False)      # a row of rings under the rail
    if plants:
        for k, s in enumerate(np.arange(z0 + .30, z1 - .75, .86)): planter(a - .07, y + H - .16, s, s + .62, seed * 10 + k, (seed + k) % 3)
        pot((x - .28, y, z1 - .32), .17, .30, seed + 70, 2)


def tiles(o, u, v, L, H, scan, fine=(.022, .05)):            # a slope of the roof, its relief from the scan (SIZE metres wide): o its lower corner, u along the eaves, v up the slope
    o, u, v = (np.array(q, float) for q in (o, u, v)); n = unit(np.cross(u, v)); n = n if n[1] > 0 else -n; s, t = np.meshgrid(np.linspace(0, L, int(L / fine[0]) + 1), np.linspace(0, H, int(H / fine[1]) + 1)); S = scan.shape[0]; h = scan[np.minimum((((-t / SIZE) % 1) * S).astype(int), S - 1), np.minimum(((s / SIZE % 1) * S).astype(int), S - 1)] * .06; h[0] *= .3
    p = o + s[..., None] * u + t[..., None] * v + h[..., None] * n; M.grid(p, np.broadcast_to(n, p.shape), np.stack([s, t], -1), ident(ROOF))


SIZE = 2.5
_h = cv2.imread('work/room/clay_roof_tiles_02_height.png', -1); _h = (_h if _h.ndim == 2 else _h[..., 0]).astype(np.float32); _h = cv2.resize(_h, (512, 512), interpolation=cv2.INTER_AREA); _h = (_h - _h.min()) / np.ptp(_h)


def house(z0, z1, x, eaves, i, holes, depth=10.5, rise=2.1, roof='tiles', fine=(.022, .05), over=.46):
    """Walls, eaves with their boards, gutter and pipe, and a roof of tiles whose ridge runs along the street"""
    foot = min(lane(z0), lane(z1)) - 1; front(x, z0, z1, foot, eaves, holes, i); back = x + depth
    for z, s in ((z0, -1), (z1, 1)):
        M.patch((x, foot, z), (depth, 0, 0) if s > 0 else (0, eaves - foot, 0), (0, eaves - foot, 0) if s > 0 else (depth, 0, 0), 99, i, (0, foot) if s > 0 else (foot, 0))
        if roof == 'tiles': p = np.array([(x, eaves, z), (back, eaves, z), (x + depth / 2, eaves + rise, z)]); M.add(p, np.broadcast_to(Z * s, (3, 3)), p[:, [0, 1]], [[0, 1, 2]] if s > 0 else [[0, 2, 1]], i)
    M.patch((back, foot, z0), (0, eaves - foot, 0), (0, 0, z1 - z0), 99, i)
    if roof == 'flat':
        box((x - .10, eaves, z0 - .02), (x + .16, eaves + .55, z1 + .02), WALL | (i & ~15)); box((x - .15, eaves + .55, z0 - .05), (x + .21, eaves + .62, z1 + .05), TRIM); box((x - .13, eaves - .16, z0), (x + .02, eaves, z1), TRIM); M.patch((x, eaves + .02, z0), (0, 0, z1 - z0), (depth, 0, 0), 99, ident(STONE)); return
    run = depth / 2; l = np.hypot(run, rise); v = np.array([run, rise, 0]) / l; a, b = z0 - .10, z1 + .10; low = np.array([x - over, eaves - over * rise / run + .07, a])
    tiles(low, Z, v, b - a, l + over * l / run, _h, fine); w = v * [-1, 1, 1]; tiles((back + over, low[1], b), -Z, w, b - a, l + over * l / run, _h, (.2, .2))
    q, nr = disc(1, 12); r = np.linspace((x + run, eaves + rise + .08, a), (x + run, eaves + rise + .08, b), int((b - a) / .16)); M.sweep(q, nr, r, ident(ROOF), Y, np.where(np.arange(len(r)) % 2, .088, .108))      # the ridge
    M.patch((x - over, low[1] - .03, a), (over + .02, 0, 0), (0, 0, b - a), 99, ident(TRIM)); bar((x - over, low[1] - .01, a), (x - over, low[1] - .01, b), .15, .026, TRIM)      # soffit and fascia
    for z in np.arange(a + .25, b, .62): bar((x - over + .04, low[1] - .065, z), (x, low[1] - .065, z), .07, .07, TRIM, Z)
    bar((x - .03, low[1] - .12, z0), (x - .03, low[1] - .12, z1), .10, .05, TRIM)
    t = np.linspace(0, np.pi, 9); pr = np.concatenate([np.stack([-np.cos(t) * .062, -np.sin(t) * .062], 1), np.stack([np.cos(t) * .056, -np.sin(t) * .056], 1)]); nn = np.concatenate([np.stack([-np.cos(t), -np.sin(t)], 1), np.stack([-np.cos(t), np.sin(t)], 1)]); gy = low[1] + .065; M.sweep(pr, nn, np.array([(x - over - .075, gy, a), (x - over - .075, gy - .02, b)]), ident(TRIM), X)
    e = z1 - .16; f = lane(e); tube([(x - over - .075, gy - .07, e), (x - over - .06, gy - .18, e), (x - .16, gy - .46, e), (x - .075, gy - .62, e), (x - .075, gy - 1.6, e), (x - .075, f + 1.2, e), (x - .075, f + .2, e), (x - .13, f + .08, e)], .044, TRIM, 90)
    for y in np.arange(f + 1, eaves - 1, 2.0): M.lathe([(.045, -.016), (.052, -.016), (.052, .016), (.045, .016)], ident(TRIM), (x - .075, y, e), 14)


def storeroom(x):
    """Its small window: one leaf of five planks on short strap hinges, painted, closed; the hole is in the middle of the middle one. Over it an enamel lamp on a bent arm: LAMPS in room_front.glsl"""
    a, b, y0, y1 = -.42, .42, 1.14, 2.30; w = (b - a - .012) / 5; dep = .075 - .006
    for k in range(5): M.board((.006 - .012, (y0 + y1) / 2, a + .006 + (k + .5) * w), Y, Z, (w - .003, .024 if k != 2 else .0235, y1 - y0 - .014), ident(WOOD, 40 + k), .0035, .1, 2, (0, rng.uniform(0, 4)))
    for y in (y0 + .19, y1 - .19):
        s = np.linspace(0, 1, 26); p = np.stack([np.full(26, -.0215), np.full(26, y), a - .045 + s * .27], 1); M.sweep([(-.017, -.0025), (.017, -.0025), (.017, .0025), (-.017, .0025)], [(0, -1), (1, 0), (0, 1), (-1, 0)], p, ident(IRON, 4), Y, np.stack([np.interp(s, [0, .8, .92, 1], [1, .8, 1.1, .1]), np.ones(26)], 1)); M.lathe([(0, -.026), (.0095, -.026), (.0095, .026), (0, .026)], ident(IRON, 4), (-.026, y, a - .050), 14)
        for z in (.03, .11, .19): M.lathe([(0, .0045), (.0045, .0035), (.0075, 0)], ident(IRON, 4), (-.024, y, a + z), 10, (-1, 0, 0))
    M.lathe([(0, .012), (.012, .011), (.017, .004), (.017, 0)], ident(IRON, 4), (-.020, 1.70, b - .075), 20, (-1, 0, 0)); bar((-.030, 1.70, b - .078), (-.030, 1.70, b + .02), .016, .008, IRON)      # a turning latch
    x -= .02; tube([(x, 2.62, 0), (x - .12, 2.67, 0), (x - .34, 2.78, 0), (x - .48, 2.75, 0), (x - .52, 2.66, 0), (x - .52, 2.60, 0)], .0105, ident(ENAMEL, 1)); M.lathe([(0, .012), (.042, .012), (.047, 0)], ident(IRON), (x, 2.62, 0), 24, (-1, 0, 0))
    M.lathe([(.012, .085), (.026, .080), (.030, .055), (.036, .050), (.060, .044), (.115, .018), (.150, -.012), (.156, -.022), (.153, -.024), (.147, -.014), (.112, .013), (.058, .038), (.030, .043), (0, .043)], ident(ENAMEL), (-.60, 2.53, 0), 64); M.lathe([(0, -.062), (.012, -.060), (.024, -.050), (.029, -.036), (.026, -.020), (.016, -.002), (.014, .020), (0, .020)], ident(BULB), (-.60, 2.53, 0), 32)
    return a, b, y0, y1


def model(k, at, yaw, which, s=1., parts=None):                # a scan of somebody else's (models.py) with its own picture: which, in HOUSE of room.cpp
    c, n = np.cos(yaw) * s, np.sin(yaw) * s; R = np.array([[c, 0, n], [0, s, 0], [-n, 0, c]]); p = [q for j, q in enumerate(load(k)[0]) if parts is None or j in parts]; lo = np.concatenate([q[0] for q in p]); mid = (lo.min(0) + lo.max(0)) / 2 * [1, 0, 1] + [0, lo[:, 1].min(), 0]
    for P, N, uv, t, _ in p: M.add((P - mid) @ R.T + at, N @ R.T, uv, t, ident(SCAN, which))


def street():
    """The lane: cobbles, a pavement along the houses, a wall of stone towards the sea with a coping, two lamps, cars, a few pots"""
    a, b = -45.5, 45.5; n = 60; z = np.linspace(a, b, n + 1); g = lambda x0, x1, dy, i: M.grid(np.stack([np.stack([np.full(n + 1, x), lane(z) + dy, z], 1) for x in (x0, x1)]), np.broadcast_to(Y, (2, n + 1, 3)), np.stack([np.stack([np.full(n + 1, x), z], 1) for x in (x0, x1)]), i)
    g(EDGE, -1.35, 0, ident(PAVE)); g(-1.35, .5, .13, ident(PAVE, 1)); M.grid(np.stack([np.stack([np.full(n + 1, -1.35), lane(z) + d, z], 1) for d in (0, .13)]), np.broadcast_to(-X, (2, n + 1, 3)), np.stack([np.stack([z, np.full(n + 1, d)], 1) for d in (0, .13)]), ident(STONE))
    for x, s in ((EDGE - .45, -1), (EDGE, 1)): M.grid(np.stack([np.stack([np.full(n + 1, x), y, z], 1) for y in (np.full(n + 1, -14.), lane(z) + .85)]), np.broadcast_to(X * s, (2, n + 1, 3)), np.stack([np.stack([z, y], 1) for y in (np.full(n + 1, -14.), lane(z) + .85)]), ident(STONE))
    for k in range(int((b - a) / 1.1)): c = a + (k + .5) * 1.1; M.board((EDGE - .225, lane(c) + .90, c), (0, .02, 1), X, (.58, .10, 1.09), ident(STONE, 1), .012, 9)
    for c in LAMPS: at = (EDGE + .45, lane(c), c); model('street_lamp_01', at, .5 * np.pi, 7, 1.108, (0,)); M.lathe([(0, 3.46), (.085, 3.48), (.165, 3.86), (.10, 3.90), (0, 3.90)], ident(BULB, 2), at, 4)


LAMPS = (-29.5, -8.6, 11.8, 32.)                          # as LANE in src/city/room.cpp


def car(x, z, yaw, paint, y=0.):                               # a parked hatchback; uv as vehicle() in shaders/city/house.glsl wants them
    L, H = 4.1, 1.46; hull = [(-.5, .30, .78), (-.5, .60, .83), (-.492, .76, .84), (-.47, .93, .83), (.10, .95, .85), (.24, .91, .85), (.40, .82, .82), (.475, .70, .79), (.5, .52, .76), (.495, .30, .74)]; top = [(-.485, .92, .80), (-.44, 1.22, .72), (-.385, H - .05, .655), (-.30, H - .012, .66), (-.10, H, .675), (.03, H - .055, .665), (.13, 1.20, .73), (.25, .90, .81)]; c, s = np.cos(yaw), np.sin(yaw); R = np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]]); at = np.array((x, lane(z) + y, z))
    def skin(q, side, body):
        q = np.array(q); d = np.diff(q, axis=0); fn = np.stack([0 * d[:, 0], d[:, 0] * L, -d[:, 1]], 1); fn = unit(fn); vn = unit(np.concatenate([fn[:1], fn[:-1] + fn[1:], fn[-1:]]))
        for i in range(len(q) - 1):
            k = body if side == body or abs(d[i, 1]) < .13 and i not in (len(q) - 2,) else side; far = 20 if q[i, 0] + q[i + 1, 0] < 0 else 30; e = np.linspace(-1, 1, 7); bow = 1 - .10 * abs(e) ** 5
            P = np.stack([np.stack([e * q[j, 2], np.full(7, q[j, 1]) - .02 * abs(e) ** 3, q[j, 0] * L * bow], 1) for j in (i, i + 1)]); N = np.stack([np.stack([.5 * e ** 5, np.full(7, vn[j, 1]), np.full(7, vn[j, 2])], 1) for j in (i, i + 1)]); M.grid(P @ R.T + at, unit(N) @ R.T, np.stack([np.stack([far + e * q[j, 2], np.full(7, q[j, 1])], 1) for j in (i, i + 1)]), k)
        for g in (-1, 1):
            m = len(q); y0 = q[:, 1].min(); P = np.stack([np.stack([g * q[:, 2] * (1 if j else 1), q[:, 1] if j else np.minimum(q[:, 1], y0), q[:, 0] * L], 1) for j in (0, 1)]); w = np.interp(P[..., 1], [.3, .6, .95, 1.46], [.76, .85, .84, .66]); P[..., 0] = g * np.minimum(w, .86); N = np.stack([np.full(P.shape[:2], g * 1.), .9 * np.clip(P[..., 1] - .62, -.3, .5), 0 * P[..., 0]], -1); M.grid(P @ R.T + at, unit(N) @ R.T, np.stack([P[..., 2], P[..., 1]], -1), side)
    body, glass = ident(CAR, paint), ident(CAR, paint | 8); skin(hull, body, body); skin(top, glass, body)
    for g in (-1, 1):
        for w in (-.31, .315): M.lathe([(0, .02), (.19, .035), (.20, .005), (.225, .012), (.30, .010), (.315, -.03), (.315, -.20)], ident(IRON, 3), R @ np.array((g * .80, .315, w * L)) + at, 28, R @ np.array((g, 0, 0.)))
        box_ = R @ np.array((g * .93, 1.0, .155 * L)) + at; M.lathe([(0, .10), (.06, .09), (.085, .04), (.085, -.03), (.05, -.06), (0, -.06)], body, box_, 12, R @ np.array((0, 0, 1.)))


def dish(x, y, z):                                          # looks south to the satellite, as all of them do
    f = unit([-.25, .55, .85]); M.lathe([(0, 0), (.14, .010), (.28, .042), (.37, .080), (.375, .078), (.28, .034), (.14, .002), (0, -.008)], ident(TRIM), (x, y, z), 28, f); rod((x, y, z) + f * .02, (x, y, z) + f * .34 - Y * .10, .010, ident(IRON)); M.lathe([(0, .03), (.025, .03), (.025, -.03), (0, -.03)], ident(TRIM), (x, y, z) + f * .35 - Y * .10, 10, f); rod((x, y - .7, z - .06), (x, y, z - .06), .022, ident(IRON))


def green():
    d = np.memmap('assets/city/terrain.rtm', np.uint8, 'r'); nv, nt, _ = (int(v) for v in np.frombuffer(d[4:16].tobytes(), '<u4')); p = np.frombuffer(d[16:16 + nv * 12], '<f4').reshape(-1, 3); t = np.frombuffer(d[16 + nv * 32:16 + nv * 32 + nt * 12], '<u4').reshape(-1, 3); T = p[t[(abs(p[t[:, 0]] - [HOME[0], 0, HOME[2]]) < [120, 999, 120]).all(1)]]
    def ground(x, z):
        a, b, c = T[:, 0], T[:, 1], T[:, 2]; k = (b[:, 2] - c[:, 2]) * (a[:, 0] - c[:, 0]) + (c[:, 0] - b[:, 0]) * (a[:, 2] - c[:, 2]); k = np.where(abs(k) < 1e-9, 1e-9, k); u = ((b[:, 2] - c[:, 2]) * (x - c[:, 0]) + (c[:, 0] - b[:, 0]) * (z - c[:, 2])) / k; v = ((c[:, 2] - a[:, 2]) * (x - c[:, 0]) + (a[:, 0] - c[:, 0]) * (z - c[:, 2])) / k; w = 1 - u - v; m = (u > -1e-6) & (v > -1e-6) & (w > -1e-6); return (u * a[:, 1] + v * b[:, 1] + w * c[:, 1])[m].max(initial=0)
    r = np.random.default_rng(4); out = []
    for z in np.arange(-56, 60, 2.9):
        for x in (-9.6, -13.2, -17.5, -21.5):
            if r.random() < .30: continue
            q = HOME + HX * (x + r.uniform(-1.2, 1.2)) + HZ * (z + r.uniform(-1.3, 1.3)); y = ground(q[0], q[2]); tall = x < -12 and r.random() < .40; h = r.uniform(5, 7.5) if tall else r.uniform(1.7, 3.4); h = min(h, 17.2 - y)      # below the line from the lens to the ground floors
            if y > .5 and h > 1.2: out.append((q[0], y - .1, q[2], h, h * (r.uniform(.34, .44) if tall else r.uniform(.55, .70)), r.uniform(0, 6.28), 0, r.random()))
    np.array(out, '<f4').tofile('assets/room/green.bin'); print(len(out), 'trees and bushes')


HOME = np.array([2627, 22.4, -1206]); HX = unit([.9877, 0, -.1564]); HZ = np.cross(HX, Y); HZ = HZ if HZ[2] > 0 else -HZ      # as in src/city/room.cpp


def ours():
    """Three storeys over the ground floor, pale blue: on top the storeroom between a lit window and a balcony"""
    z0, z1, x = -4.7, 5.0, -.075; i = ident(WALL, 0); H = [storeroom(x)]
    M.patch((x, 1.14, -.42), (.069, 0, 0), (0, 1.16, 0), 99, i); M.patch((x, 1.14, .42), (0, 1.16, 0), (.069, 0, 0), 99, i); M.patch((x, 2.30, -.42), (.069, 0, 0), (0, 0, .84), 99, i); M.patch((x, 1.14, -.42), (0, 0, .84), (.069, 0, 0), 99, i); M.patch((.012, 1.0, -.5), (0, 0, 1.), (0, 1.4, 0), 99, ident(IRON))
    for s in (-.475, .475): bar((x - .008, 1.14, s), (x - .008, 2.41, s), .11, .036, TRIM, Z)
    bar((x - .008, 2.355, -.42), (x - .008, 2.355, .42), .11, .036, TRIM); bar((x - .028, 2.428, -.57), (x - .028, 2.428, .57), .036, .076, TRIM); bar((x - .034, 1.118, -.56), (x - .034, 1.118, .56), .046, .098, TRIM)
    for y, lit in ((0., (3, 2)), (-3., (0, 1)), (-6., (2, 0))):
        H.append(window(-2.75, y + .86, 1.30, 1.50, x, i, y, lit[0], 2, True, net=1 if y != -3 else 2)); H.append(window(2.95, y + .06, 1.50, 2.28, x, i, y, lit[1], 2, False, net=2 if y == 0 else 1, door=True)); balcony(1.75, 4.45, y, x, plants=y != -6, seed=int(3 - y))
        if y: H.append(window(0, y + .86, 1.0, 1.50, x, i, y, 0 if y == -3 else 1, 2, True, net=1))
        bar((x - .012, y - .13, z0), (x - .012, y - .13, z1), .16, .05, TRIM) if y else None
    g = lane(0) + .13; H.append(window(-2.9, g + 1.0, 1.3, 1.35, x, i, g, 2, 3, False, net=1)); H.append(window(2.9, g + 1.0, 1.3, 1.35, x, i, g, 0, 3, False, net=1)); H.append(window(0, g + .02, 1.2, 2.45, x, i, g, 1, 2, True, net=1, door=True))
    house(z0, z1, x, 3.05, i, H); box((4.2, 4.2, 2.6), (4.9, 5.9, 3.2), i); box((4.12, 5.9, 2.52), (4.98, 6.0, 3.28), STONE)


def bay(z0, z1, y0, y1, x, i, d=.85):                          # a cumba: the upper rooms stand out over the lane on brackets, under a little roof of their own
    q = x - d; M.patch((q, y0, z0), (0, y1 - y0, 0), (d, 0, 0), 99, i, (y0, 0)); M.patch((q, y0, z1), (d, 0, 0), (0, y1 - y0, 0), 99, i, (0, y0)); M.patch((q, y0, z0), (d, 0, 0), (0, 0, z1 - z0), 99, ident(TRIM))
    for z in (z0 + .055, z1 - .055): bar((q - .010, y0, z), (q - .010, y1, z), .12, .036, TRIM, Z)
    for z, s in ((z0, -1), (z1, 1)): bar((q + .060, y0, z + s * .010), (q + .060, y1, z + s * .010), .12, .036, TRIM, X)
    bar((q - .020, y0 + .10, z0 - .02), (q - .020, y0 + .10, z1 + .02), .20, .05, TRIM); bar((q - .035, y1 - .06, z0 - .03), (q - .035, y1 - .06, z1 + .03), .12, .08, TRIM)
    a = np.array([(q - .14, y1, z0 - .12), (q - .14, y1, z1 + .12), (x, y1 + .34, z1 + .12), (x, y1 + .34, z0 - .12)]); M.add(a, np.broadcast_to(unit([-.34, d + .14, 0]), (4, 3)), [(0, 0), (z1 - z0 + .24, 0), (z1 - z0 + .24, 1.05), (0, 1.05)], [[0, 1, 2], [0, 2, 3]], ident(ROOF)); bar((q - .14, y1 - .02, z0 - .12), (q - .14, y1 - .02, z1 + .12), .07, .03, TRIM)
    for z in np.linspace(z0 + .22, z1 - .22, 3):
        p = curve([(x, y0 - .82, z), (x - .10, y0 - .62, z), (x - .40, y0 - .34, z), (x - d + .06, y0 - .06, z)], 20); M.sweep([(-.05, -.06), (.05, -.06), (.05, .06), (-.05, .06)], [(0, -1), (1, 0), (0, 1), (-1, 0)], p, ident(TRIM), Z)


def neighbour(z0, z1, x, eaves, colour, floors, wins, lit, roof='tiles', balconies=(), out=None, rise=2.0, cols=2, net=1):
    i = ident(WALL, colour); H = []; k = 0
    if out: q = x - .85; J = [window(c, y + .84, 1.0, 1.55, q, i, y, lit[(m * 3 + n) % len(lit)], 2, True, net=(net + n) % 3) for m, y in enumerate(floors) for n, c in enumerate((out[0] + .85, out[1] - .85))]; front(q, out[0], out[1], floors[-1] - .12, eaves - .42, J, i); bay(*out, floors[-1] - .12, eaves - .42, x, i)
    for y in floors:
        for c, w in wins:
            if out and out[0] < c < out[1]: continue
            l = lit[k % len(lit)]; k += 1; door = any(b[0] < c < b[1] for b in balconies); r = window(c, y + (.06 if door else .88), w, 2.28 if door else 1.48, x, i, y, l, cols, k % 3 == 0, net=(net + k // 2) % 4, door=door); H.append(r)
        for b in balconies: balcony(*b, y, x, plants=rng.random() < .7, seed=int(rng.integers(90)))
        bar((x - .012, y - .13, z0), (x - .012, y - .13, z1), .15, .05, TRIM)
    c = (z0 + z1) / 2; g = lane(c) + .13; H.append(window(c, g + .02, 1.15, 2.4, x, i, g, 1, 2, True, net=1, door=True))
    for s in (z0 + 1.9, z1 - 1.9): H.append(window(s, g + 1.0, 1.35, 1.35, x, i, g, int(rng.integers(0, 3)), 3, net=1))
    house(z0, z1, x, eaves, i, H, roof=roof, rise=rise, fine=(.03, .08))


ours()
neighbour(-14.0, -4.7, .10, .55, 1, (-2.6, -5.8), ((-12.2, 1.2), (-9.35, 1.5), (-6.5, 1.2)), (2, 3, 0, 0, 1, 2), balconies=((-13.4, -11.0),), rise=2.2)
neighbour(5.0, 14.3, .28, 3.95, 2, (1.0, -2.1, -5.3), ((6.9, 1.7), (9.65, 1.3), (12.4, 1.7)), (0, 3, 2, 1, 0, 0, 2, 0, 1), balconies=((5.7, 8.1), (11.2, 13.6)), rise=1.9, cols=3, net=2)
neighbour(-23.6, -14.0, .0, 2.9, 3, (0., -3.0, -6.1), ((-21.7, 1.6), (-18.8, 1.2), (-15.9, 1.6)), (1, 0, 2, 3, 0, 0, 0, 2), roof='flat', balconies=((-22.9, -20.5),), cols=3)
neighbour(14.3, 24.4, -.05, .75, 4 | 8, (-2.4, -5.5), ((16.0, 1.15), (19.3, 1.25), (22.6, 1.15)), (3, 2, 0, 2, 0, 1), rise=2.3, out=(17.4, 21.2))
neighbour(-33.2, -23.6, .15, 1.2, 6 | 8, (-1.9, -5.1), ((-31.7, 1.1), (-28.4, 1.3), (-25.1, 1.1)), (2, 0, 3, 0, 1), rise=2.0, out=(-30.3, -26.5))
neighbour(-42.6, -33.2, -.10, 3.6, 5, (.7, -2.4, -5.6), ((-40.6, 1.6), (-37.9, 1.2), (-35.2, 1.6)), (2, 0, 0, 1, 3, 0, 0, 2), balconies=((-36.4, -34.0),), cols=3)
neighbour(24.4, 33.9, .20, 3.4, 7, (.5, -2.6, -5.5), ((26.3, 1.5), (29.1, 1.2), (31.9, 1.5)), (3, 0, 1, 0, 2, 0, 0), balconies=((25.1, 27.5),), roof='flat')
neighbour(33.9, 43.2, .0, 1.6, 1, (-1.5, -4.6), ((35.9, 1.25), (38.6, 1.25), (41.3, 1.25)), (0, 2, 0, 1, 3), rise=2.1)
street(); model('covered_car', (-5.9, lane(4.6), 4.6), .02, 5)
for x, z, w, p in ((-6.05, -3.4, .01, 0), (-6.0, -14.6, np.pi, 1), (-6.05, 17.6, 0., 2), (-6.0, -20.6, 0., 3)): car(x, z, w, p)
for x, y, z in ((.13, -.62, 10.9), (.13, -3.75, 8.25), (-.0, -3.7, -7.9), (-.12, -.62, -17.3), (-.12, -3.6, -20.2), (-.18, -3.2, 17.8), (.0, -.9, 30.6), (.0, -.6, -30.0)): model('exterior_aircon_unit', (x, y, z), -np.pi / 2, 6, .82, (0,))
for x, y, z in ((3.6, 3.15, -20.5), (4.3, 6.2, 12.9), (4.6, 3.3, 21.5), (.0, 1.55, 7.75), (3.2, 4.3, 27.5)): dish(x, y, z)
os.makedirs('assets/room', exist_ok=True); M.write('assets/room/house.rtm'); green()
