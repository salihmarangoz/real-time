"""The dark room of bars 68-72: the storeroom of a house in Istanbul, closed and in good order. Writes assets/room/dark.rtm.
Metres; x from the shutter with the hole (x = 0) to the wall opposite, y up, z to the right when one faces that wall. The hole is
at (0, 1.72, 0). Triangle ids: number << 4 | material; uv: v along the grain in metres, u over the width of a board 0..1, elsewhere in metres."""
import json, os, sys
import numpy as np
import strings, textile
from kit import Mesh, disc, unit
from jars import stores
from models import load
from wardrobe import wardrobe

L, H, Z0, Z1, W0 = 4.6, 3.12, -2.9, 3.5, .12          # the picture's wall, the ceiling, the side walls, the plaster round the windows
HOLE = np.array([0, 1.72, 0.])
PLASTER, FLOOR, PAINTED, BEAM, COAT, WALNUT, GLASS, FREE, CHINA, METAL, DARK, LINEN, STORE, DRIED, SCAN, THIN = range(16)      # COAT: the wardrobe's paint; GLASS, STORE: jars.py; SCAN: has its own texture, number = 2^20 + which; THIN: a skin of glass; METAL: number + BRASS
BRASS = 1 << 18
rng = np.random.default_rng(7); M = Mesh(); num = 0


def ident(mat):
    global num
    num += 1
    return num << 4 | mat


def tone(k): return k << 24 | ident(LINEN)                                       # QUILT in room.glsl: 0 the curtain


def floor():                                           # oiled boards, laid close
    x = W0 - .02
    while x < L:
        w = min(.186, L + .02 - x); z = Z0 - rng.uniform(0, 2.)
        while z < Z1:
            l = rng.uniform(1.7, 2.6); a, b = max(z, Z0 - .01), min(z + l, Z1 + .01)
            if b - a > .1: M.board(((x + w / 2), -.011 + rng.normal() * .0002, (a + b) / 2), (0, 0, 1), (1, 0, 0), (w - .0009, .022, b - a - .0007), ident(FLOOR), .0013, .06, 3, (0, rng.uniform(0, 9)))
            z += l
        x += w
    M.patch((0, -.02, Z0), (0, 0, Z1 - Z0), (L, 0, 0), .5, ident(DARK))


def even(seed, w, h):                                  # a plasterer's straightedge leaves two millimetres over a metre; at its edges the wall is true
    r = np.random.default_rng(seed); k = [(np.exp(r.uniform(np.log(3.), np.log(14))), *r.uniform(0, 2 * np.pi, 2)) for _ in range(20)]
    return lambda x, y: np.clip(np.minimum(np.minimum(x, w - x), np.minimum(y, h - y)) / .25, 0, 1) ** 2 * sum(.0040 / q * np.sin(q * (np.cos(a) * x + np.sin(a) * y) + b) for q, a, b in k)


R, FOOT, COVE, DOOR = .008, .090, .07, (2.35, 3.25, 2.08)                         # the round of the walls' corners; the skirting's height; the cove. A corner of the mesh must never lie inside another thing: it would be black, and dark all round it (room_bake.comp)


def walls():
    n = ident(PLASTER); h = H - COVE - FOOT
    M.patch((L, FOOT, Z0 + R), (0, 0, Z1 - Z0 - 2 * R), (0, h, 0), .04, n, (R, FOOT), even(1, Z1 - Z0, H))       # the picture's wall (u x v = -x)
    side = lambda x0, x1, y: M.patch((x1, y, Z0), (0, H - COVE - y, 0), (x0 - x1, 0, 0), .05, n, (y, L - x1), even(2, H, L - W0)); side(DOOR[1] + .10, L - R, FOOT); side(DOOR[0] - .10, DOOR[1] + .10, DOOR[2] + .10); side(W0 + R, DOOR[0] - .10, FOOT)      # the far side, round the door
    M.patch((W0 + R, FOOT, Z1), (0, h, 0), (L - W0 - 2 * R, 0, 0), .05, ident(PLASTER))
    for x, z, a, b in ((L, Z0, (-1, 0, 0), (0, 0, 1)), (L, Z1, (0, 0, -1), (-1, 0, 0)), (W0, Z0, (0, 0, 1), (1, 0, 0)), (W0, Z1, (1, 0, 0), (0, 0, -1))): hollow((x, FOOT, z), (0, 1, 0), a, b, h, R, n)
    y0, y1 = .78, 2.55; edge = Z0 + R; f = .10      # one window in the wall with the shutter
    for a, b in ((-.55, .55), (Z1 - R + f, 0)):
        M.patch((W0, FOOT, edge), (0, h, 0), (0, 0, a - f - edge), .05, ident(PLASTER)); edge = b + f
        if b > a: M.patch((W0, FOOT, a - f), (0, y0 - f - FOOT, 0), (0, 0, b - a + 2 * f), .05, ident(PLASTER)); M.patch((W0, y1 + f, a - f), (0, H - COVE - y1 - f, 0), (0, 0, b - a + 2 * f), .05, ident(PLASTER)); window(a, b, y0, y1)


def hollow(c, along, a, b, l, r, n):                   # the round in a corner; a, b: from the corner along the two walls
    c, along, a, b = (np.asarray(q, float) for q in (c, along, a, b)); t = np.linspace(0, np.pi / 2, 7)[:, None]; q = r * (a + b) - r * (a * np.sin(t) + b * np.cos(t)); s = np.linspace(0, l, max(2, int(l / .06))); P = c + q[None] + s[:, None, None] * along
    M.grid(P, np.broadcast_to(a * np.sin(t) + b * np.cos(t), P.shape), np.zeros(P.shape[:2] + (2,)), n)


def loop(prof, x0, x1, y0, y1, put, n, floor_=False):
    """A profile drawn round a rectangle, its corners mitred, every face flat. prof: (how far inside the rectangle, how far out from the wall); floor_: a flat piece fills the middle. put(x, y, z): the place in the room"""
    o = np.array(put(0, 0, 0), float); X, Y, Z = (np.array(put(*e), float) - o for e in np.eye(3)); C = lambda d: [(x0 + d, y0 + d), (x1 - d, y0 + d), (x1 - d, y1 - d), (x0 + d, y1 - d)]; total = sum(np.hypot(*(np.subtract(q, p))) for p, q in zip(prof, prof[1:])); at = 0
    for (d0, z0), (d1, z1) in zip(prof, prof[1:]):
        w = np.hypot(d1 - d0, z1 - z0)
        for k in range(4):
            a, b, c, d = C(d0)[k], C(d0)[(k + 1) % 4], C(d1)[k], C(d1)[(k + 1) % 4]; m = max(2, int(np.hypot(*np.subtract(b, a)) / .06)); s = np.linspace(0, 1, m)[:, None]; p, q = np.array(a) + s * np.subtract(b, a), np.array(c) + s * np.subtract(d, c); in_ = [Y, -X, -Y, X][k]
            P = np.stack([o + e[:, :1] * X + e[:, 1:] * Y + z * Z for e, z in ((p, z0), (q, z1))], 1); g = np.stack([p, q], 1)[..., k % 2]; M.grid(P, np.broadcast_to(unit((d1 - d0) * Z - (z1 - z0) * in_), P.shape), np.stack([np.broadcast_to([at / total, (at + w) / total], g.shape), g], -1), n)
        at += w
    if floor_: d, z = prof[-1]; u, v = (x1 - x0 - 2 * d) * X, (y1 - y0 - 2 * d) * Y; M.patch(o + (x0 + d) * X + (y0 + d) * Y + z * Z, *((u, v) if np.cross(X, Y) @ Z > 0 else (v, u)), .06, n)


CASING = [(0, 0), (0, .020), (.003, .023), (.052, .023), (.055, .020), (.055, .017), (.058, .015)] + [(.090 + .010 * np.sin(t), .005 + .010 * np.cos(t)) for t in np.linspace(0, np.pi / 2, 6)] + [(.100, 0)]      # a frame's board: from outside towards the opening


def window(a, b, y0, y1):
    n = ident(PAINTED); m = (a + b) / 2; put = lambda x, y, z: (W0 + z, y, -x)                          # x towards the left as one faces the shutters
    loop(CASING, -b - .10, -a + .10, y0 - .10, y1 + .10, put, n)
    M.patch((W0, y0, a), (0, y1 - y0, 0), (.006 - W0, 0, 0), .06, n); M.patch((.006, y0, b), (0, y1 - y0, 0), (W0 - .006, 0, 0), .06, n)      # the reveal
    M.patch((.006, y1, a), (W0 - .005, 0, 0), (0, 0, b - a), .06, n); M.board((W0 / 2 + .028, y0 - .004, m), (0, 0, 1), (1, 0, 0), (W0 + .05, .030, b - a + .13), n, .012, .06, 3)      # head and sill
    w = (b - a) / 7                                                                                    # the shutter: seven boards, their edges broken, on two battens; the hole is in the middle one
    for i in range(7):
        z = a + (i + .5) * w; M.board((0, (y0 + y1) / 2, z), (0, 1, 0), (0, 0, 1), (w - .0008, .012, y1 - y0 - .012), ident(PAINTED), .0026, .05, 3, (0, rng.uniform(0, 5)))
    for y in (y0 + .22, y1 - .22):
        M.board((.018, y, m), (0, 0, 1), (0, 1, 0), (.085, .024, b - a - .05), ident(PAINTED), .006, .05, 2, (0, rng.uniform(0, 5)))
        for i in range(7):
            for d in (-.022, .022): M.lathe([(0, .0016), (.0030, .0013), (.0046, 0)], ident(METAL) + (BRASS << 4), (.030, y + d, a + (i + .5) * w + (.012 if d > 0 else -.012)), 14, (1, 0, 0))
    M.patch((.001, y0, a), (0, y1 - y0, 0), (0, 0, b - a), .5, ident(DARK))                              # keeps the gaps between the boards dark


def flat(prof, c, along, x, y, l, n, step=.06):        # an outline drawn along a straight line, every face flat: mouldings with crisp edges
    prof = np.asarray(prof, float); g = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(prof, axis=0), axis=1))]); s = np.linspace(-l / 2, l / 2, max(2, int(round(l / step)) + 1))
    for i in range(len(prof) - 1):
        d = prof[i + 1] - prof[i]; P = np.stack([c + q[0] * x + q[1] * y + s[:, None] * along for q in prof[i:i + 2]], 1); M.grid(P, np.broadcast_to(unit(-d[1] * x + d[0] * y), P.shape), np.stack(np.meshgrid(g[i:i + 2] / g[-1], s + l / 2), -1), n)


def ceiling():                                         # flat and white, with a plain cove
    n = ident(PLASTER); r = COVE; M.patch((W0 + r, H, Z0 + r), (L - W0 - 2 * r, 0, 0), (0, 0, Z1 - Z0 - 2 * r), .06, n); down = (0, -1, 0)
    for c, al, a, l in (((L, H, Z0), (0, 0, 1), (-1, 0, 0), Z1 - Z0), ((W0, H, Z0), (0, 0, 1), (1, 0, 0), Z1 - Z0), ((W0, H, Z0), (1, 0, 0), (0, 0, 1), L - W0), ((W0, H, Z1), (1, 0, 0), (0, 0, -1), L - W0)): hollow(c, al, down, a, l, r, n)


def trim():
    n = ident(PAINTED); prof = [(0, 0), (.016, 0), (.016, .074), (.012, .080), (.012, .084), (.007, .090), (0, .090)][::-1]      # skirting boards
    skirt = lambda c, a, out, l: flat(prof, np.array(c, float), np.array(a, float), np.array(out, float), np.array([0, 1., 0]), l, n); m, zm = (L + W0) / 2, (Z0 + Z1) / 2; d0, d1, top = DOOR
    skirt((L, 0, zm), (0, 0, 1), (-1, 0, 0), Z1 - Z0); skirt((W0, 0, zm), (0, 0, -1), (1, 0, 0), Z1 - Z0); skirt((m, 0, Z1), (-1, 0, 0), (0, 0, -1), L - W0)
    for a, b in ((W0, d0 - .1), (d1 + .1, L)): skirt(((a + b) / 2, 0, Z0), (1, 0, 0), (0, 0, 1), b - a)
    put = lambda x, y, z: (x, y, Z0 + z); loop(CASING, d0 - .10, d1 + .10, -.12, top + .10, put, n)       # the door in the far side: a frame, in it four panels between stiles and rails
    q = lambda x0, x1, y0, y1: M.patch((x0, y0, Z0 + .010), (x1 - x0, 0, 0), (0, y1 - y0, 0), .06, ident(PAINTED)); x = [d0, d0 + .105, (d0 + d1) / 2 - .05, (d0 + d1) / 2 + .05, d1 - .105, d1]; y = [.004, .205, .86, 1.02, top - .11, top]
    q(x[0], x[1], y[0], y[5]); q(x[4], x[5], y[0], y[5]); [q(x[1], x[4], a, b) for a, b in ((y[0], y[1]), (y[2], y[3]), (y[4], y[5]))]; [q(x[2], x[3], a, b) for a, b in ((y[1], y[2]), (y[3], y[4]))]
    for a, b in ((y[1], y[2]), (y[3], y[4])):
        for l, r in ((x[1], x[2]), (x[3], x[4])): loop([(0, .010), (.003, .009), (.010, .004), (.013, .0), (.034, .0), (.052, .006), (.054, .008)], l, r, a, b, put, ident(PAINTED), True)
    M.lathe([(0, .058), (.012, .057), (.021, .051), (.025, .042), (.023, .033), (.014, .026), (.009, .020), (.009, .006), (.026, .005), (.027, .002), (.026, 0)], ident(METAL) + (BRASS << 4), (d0 + .055, 1.04, Z0 + .010), 36, (0, 0, 1))


def scan(k, sets, at, X, Y, Z, pick=None, tall=1., glass=None):
    """A model of models.py with its axes along X, Y, Z. sets: texture number per material"""
    A = np.array([X, Y, Z], float); A = A / np.linalg.norm(A, axis=1, keepdims=True); up = np.array([1, tall, 1])
    for n, (p, nr, uv, t, m) in enumerate(load(k)[0]):
        if pick is None or n in pick: M.add(p * up @ A + at, unit(nr / up) @ A, uv, t, ident(THIN) if m == glass else (1 << 20 | sets[m]) << 4 | SCAN)


def turn(deg): a = np.radians(deg); return np.array([np.cos(a), 0, -np.sin(a)]), np.array([np.sin(a), 0, np.cos(a)])       # directions of x and z after a turn round y


def cupboard(corner, yaw, left, right):
    """The wardrobe (wardrobe.py). corner: where its right front edge stands (x, z); yaw: how far its right side is turned towards the hole. It stands straight, its back at the wall"""
    mats = {'paint': COAT, 'raw': WALNUT, 'brass': METAL, 'iron': METAL, 'dark': DARK}
    def part(m): return ident(mats[m]) + ((BRASS << 4) if mats[m] == METAL else 0)
    a = np.radians(yaw); w = np.array([-np.sin(a), 0, np.cos(a)]); f = np.array([-np.cos(a), 0, -np.sin(a)]); A = np.array([w, [0, 1, 0], f]); W = wardrobe(part, left, right); at = np.array([corner[0], 0, corner[1]]) - .67 * w
    for p, n, uv, t, i in zip(W.p, W.n, W.uv, W.t, W.id): M.p.append(p @ A + at); M.n.append(n @ A); M.uv.append(uv); M.t.append(t + M.count); M.id.append(i)
    M.count += W.count
    textile.quilts(M, tone, at + .4015 * np.array([0, 1, 0]) - .548 * w - .030 * f, w, f, .62, .30, ((3, (.090, .096)), (1, (.080, .086)), (2, (.098, .090)), (4, (.078, .083)), (1, (.030, .027, .031, .028)), (3, (.034, .036)), (1, (.029, .031, .027)), (2, (.033, .035))))


def curtain():
    """Heavy linen on small brass rings and a rail, close before the right part of the picture's wall: farther out it would hide Hagia Sophia from the camera. Its broad folds are where the strokes of 70 and 70.5 come down; to the right it is pushed together"""
    x, y, brass = 4.546, 2.428, lambda: ident(METAL) + (BRASS << 4)
    rings = textile.drape(M, ident(LINEN), x, .765, .030, y - .021, ((.172, .052), (.118, .048), (.176, .076), (.084, .036), (.150, .064), (.178, .078), (.108, .046), (.156, .066), (.066, .026), (.092, .038), (.145, .058)))
    M.lathe([(0, -.012), (.011, -.012), (.014, -.008), (.014, -.002), (.0095, 0), (.0095, 1.545), (.014, 1.547), (.014, 1.553), (.011, 1.557), (0, 1.557)], brass(), (x, y, .715), 28, (0, 0, 1))
    for z in (.742, 2.232): M.board(((x + L) / 2, y - .006, z), (1, 0, 0), (0, 0, 1), (.016, .010, L - x), brass(), .002, .03); M.lathe([(0, .006), (.018, .006), (.020, .003), (.020, 0)], brass(), (L, y - .006, z), 24, (-1, 0, 0))
    a = np.linspace(0, 2 * np.pi, 37); q, nr = disc(1, 8); r = .0165
    for z in rings + [.004, *[0] * (len(rings) - 2), -.004]: M.sweep(q, nr, np.array([x, y + .0095 - r + .0016, z]) + np.stack([np.sin(a) * r, np.cos(a) * r, .25 * r * np.sin(a)], 1), brass(), (0, 0, 1), np.full(37, .0014), caps=False)


def hang():
    """On hooks at the far side, between door and wardrobe, to dry and to be at hand: two strings of red peppers, a plait of garlic"""
    r = np.random.default_rng(11); dry = lambda k: k << 24 | ident(DRIED); z = Z0 + .055
    for x, y, f in ((3.55, 1.42, lambda t: strings.peppers(M, dry, r, t, .72, 74)), (3.80, 1.46, lambda t: strings.peppers(M, dry, r, t, .60, 60)), (4.08, 1.40, lambda t: strings.garlic(M, dry, r, t, 11))):
        f((x, y, z)); a = np.linspace(-.5 * np.pi, .9 * np.pi, 20); q, nr = disc(1, 8); M.sweep(q, nr, np.concatenate([[[x, y + .014, Z0]], np.stack([np.full(20, x), y + .010 - .010 * np.cos(a + .5 * np.pi), z - .010 + .012 * np.sin(a + .5 * np.pi)], 1)]), ident(METAL) + (BRASS << 4), (1, 0, 0), np.full(21, .0016))


def ground():
    """On the floor under the strings: a crate of apples, a sack of flour, a basket of onions"""
    r = np.random.default_rng(23); pine = lambda: ident(WALNUT) + (1 << 24); dry = lambda k: k << 24 | ident(DRIED); c, X, Z = np.array([3.70, 0, -2.665]), *turn(3); up = np.array([0, 1., 0]); w, d, h = .50, .33, .27
    for sx in (-1, 1):
        for sz in (-1, 1): M.board(c + sx * (w / 2 - .016) * X + sz * (d / 2 - .016) * Z + (h / 2 + .004) * up, up, X, (.030, .030, h), pine(), .002)
    for k in range(3):
        for sg in (-1, 1): y = (.042 + .089 * k + r.normal() * .0015) * up; M.board(c + sg * (d / 2 + .004) * Z + y, X, up, (.074, .008, w), pine(), .0015); M.board(c + sg * (w / 2 + .004) * X + y, Z, up, (.074, .008, d + .016), pine(), .0015)
    for k in range(4): M.board(c + (k - 1.5) * .081 * Z + .012 * up, X, Z, (.074, .008, w - .035), pine(), .0015)
    for y, m, n, off in ((.095, 6, 4, 0), (.160, 6, 4, .5), (.222, 6, 4, 0), (.281, 4, 3, .4)):
        for i in range(m):
            for j in range(n): q = r.normal(size=3) * .0045; strings.fruit(M, dry(strings.APPLE), r, c + ((i - (m - 1) / 2) * .0765 + q[0] + (off - .2) * .02) * X + ((j - (n - 1) / 2) * .0745 + q[1]) * Z + (y + q[2]) * up, r.uniform(.034, .039))
    textile.sack(M, tone, (4.205, 0, -2.655), .195, .50)
    A, B = turn(-24); b = np.array([4.02, 0, -2.255]); scan('wicker_basket_01', [10], b, A, up, B, tall=1.25)
    for y, m, n in ((.052, 5, 4), (.104, 5, 3), (.150, 3, 2)):
        for i in range(m):
            for j in range(n): q = r.normal(size=3) * .004; strings.fruit(M, dry(strings.ONION), r, b + ((i - (m - 1) / 2) * .064 + q[0]) * A + ((j - (n - 1) / 2) * .062 + q[1]) * B + (y + q[2]) * up, r.uniform(.029, .035))


S = json.loads(os.environ.get('SET', '{}')); corner, yaw = S.get('corner', (4.03, -.16)), S.get('yaw', 0)
floor(); walls(); ceiling(); trim(); cupboard(corner, yaw, S.get('left', 38), S.get('right', 0)); stores(M, ident); curtain(); hang(); ground()
os.makedirs('assets/room', exist_ok=True); M.write('assets/room/' + S.get('name', 'dark') + '.rtm')
