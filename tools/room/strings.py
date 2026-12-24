"""What hangs on the storeroom's wall and lies in its crates: red peppers, threaded to dry, a plait of garlic, apples, onions. Shapes only, all of them from numbers; colours: dried() in room.glsl.
Each function adds one string or fruit to a kit.Mesh: top, its hook; the wall lies towards -z. ident(kind) gives the number of a new thing"""
import numpy as np
from kit import curve, disc, unit

CORD, PEPPER, APPLE, GARLIC, LEAF, ONION = range(6)


def frame(d):                                            # two directions across d
    d = unit(d); u = unit(np.cross(d, [.31, .87, .38])); return u, np.cross(d, u)


def cord(M, ident, points, r=.0011, n=40):
    q, nr = disc(1, 6); p = curve(points, n); M.sweep(q, nr, p, ident(CORD), frame(p[-1] - p[0])[0], np.full(n, r))


def husk(M, i, rng, at, d, l, r, open_=.86, folds=7, thick=.0012, seg=26, rows=15):
    """A skin that has dried: a cup, its mouth at 'at' and its tip along d, l long, r wide; it has shrunk into long folds, is pressed flat on one side and a little bent"""
    u, v = frame(d); d = unit(d); a = np.linspace(0, 2 * np.pi, seg + 1)[:-1]; t = np.linspace(0, 1, rows)[:, None]; f = rng.uniform(0, 2 * np.pi, 6); k = rng.integers(folds - 2, folds + 2)
    R = r * (np.sin(np.pi * (.5 + .5 * t ** 1.25)) ** .62 * (1 - (1 - open_) * np.exp(-t / .10))); deep = np.sin(np.pi * np.clip(t * .8 + .22, 0, 1))       # its outline; how deep the folds are
    fold = 1 - deep * (.17 * np.abs(np.sin(k * .5 * a + f[0] + .9 * np.sin(3.1 * t + f[1]))) ** .7 + .09 * np.sin(2 * a + f[2] + 2.6 * t) + .05 * np.sin((2 * k + 1) * a + f[3] - 3 * t) + .05 * np.sin(17 * t + 3 * a + f[4])); flat = rng.uniform(.55, .85); bend = rng.normal() * .28
    def skin(e):
        q = np.maximum(R * fold - e, .0002); x, y = q * np.cos(a), q * np.sin(a) * flat; s = t * l * (1 - e / l); return at + (x + bend * r * np.sin(np.pi * t))[..., None] * u + y[..., None] * v + (s * np.ones_like(a))[..., None] * d
    out, in_ = skin(0), skin(thick); P = np.concatenate([out[::-1], in_]); P = np.concatenate([P, P[:, :1]], 1); n = np.cross(np.gradient(P, axis=1), np.gradient(P, axis=0)); n[:, 0] = n[:, -1] = n[:, 0] + n[:, -1]; mid = at + d * l * .5; n = unit(n); s = np.sign(((P[:rows] - mid) * n[:rows]).sum(-1).mean()); n *= s if s else 1
    g = np.concatenate([1 - t[::-1, 0], -(1 - t[:, 0])]) * l; M.grid(P, n, np.stack(np.meshgrid(np.append(a, 2 * np.pi) / (2 * np.pi) * 2, g / .05), -1), i)


def peppers(M, ident, rng, top, length, n, l=(.070, .105), r=(.0115, .0165), kind=PEPPER, clear=.075):
    """n dried skins on a loop of cord; both ways of the loop hang close together, their mouths towards the cord"""
    top = np.array(top, float); low = top - [0, length, 0]; lean = rng.normal(size=2) * .010
    for s in (-1, 1): cord(M, ident, [top, top - [.004 * s, clear * .5, .003 * s], low + [lean[0] + .012 * s, length - clear, lean[1]], low + [lean[0] + .010 * s, .02, lean[1] + .004 * s], low + [lean[0], 0, lean[1]]], n=60)
    g = np.pi * (3 - np.sqrt(5)); f = rng.uniform(0, 7)
    for i in range(n):
        h = clear + (length - clear) * (i + .5 + rng.uniform(-.3, .3)) / n; b = i * g + f + rng.normal() * .35; way = np.array([np.cos(b), -.75 - .85 * rng.uniform() - .9 * (h > length * .92), .60 * np.sin(b) + .30]); c = top - [0, h, 0] + np.array([lean[0], 0, lean[1]]) * h / length
        husk(M, ident(kind), rng, c + unit(way) * .003, way, rng.uniform(*l), rng.uniform(*r))


def garlic(M, ident, rng, top, n=11, k=1.5):
    """A plait, k times as large as a small one: heads to the left and the right by turns, their dry stems braided behind them and up to a loop"""
    top = np.array(top, float); side, front = np.array([1., 0, 0]), np.array([0, 0, 1.]); L = .16 + .034 * k * n
    for j in range(3): s = np.linspace(0, 1, 150); f = 2 * np.pi * (j / 3 + s * L / .115); w = .013 * k * np.minimum(1, s / .12 + .15); q, nr = disc(1, 8); M.sweep(q, nr, top + [0, -.05, 0] - s[:, None] * [0, L, 0] + (w * np.sin(f))[:, None] * side + (w * .55 * np.sin(2 * f))[:, None] * front, ident(LEAF), front, k * np.stack([.0085 * (.7 + .5 * s), .0045 * (.8 + .4 * s)], 1))
    cord(M, ident, [top + [0, .0, 0], top + [.004, -.03, 0], top + [0, -.075, .004]], .0016, 12)
    for i in range(n):
        y = -.17 - .034 * k * i; s = (-1, 1, 0)[i % 3]; way = unit(side * s * rng.uniform(.9, 1.2) + front * (.55 if s else 1.1) + np.array([0, -.42 + rng.normal() * .1, 0])); r = k * rng.uniform(.021, .027) * (1 - .15 * (i > n - 3)); c = top + [0, y, 0] + way * (r * 1.25); u, v = frame(way); a = np.linspace(0, 2 * np.pi, 49); m = rng.integers(8, 11); f = rng.uniform(0, 7)
        t = np.linspace(-1, 1, 26)[:, None]; prof = np.where(t < -.25, .16 + .84 * np.clip((t + 1) / .75, 0, 1) ** 1.7, np.sqrt(np.clip(1 - ((t + .25) / 1.25) ** 2, 0, 1)))      # from the neck to the round body and the roots
        lobe = 1 - .10 * np.abs(np.sin(.5 * m * a + f)) ** .5 * np.clip(prof * 1.4 - .2, 0, 1) + .03 * np.sin(2 * a + f); R = r * prof * lobe; P = c + (t * r * 1.05 * (1 + .25 * (t < -.25) * (-t - .25)))[..., None] * way + (R * np.cos(a))[..., None] * u + (R * np.sin(a))[..., None] * v
        nn = np.cross(np.gradient(P, axis=1), np.gradient(P, axis=0)); nn[:, 0] = nn[:, -1] = nn[:, 0] + nn[:, -1]; nn = unit(nn); nn *= np.sign(((P - c) * nn).sum(-1).mean()); M.grid(P, nn, np.stack(np.meshgrid(a / (2 * np.pi) * 3, t[:, 0] * .5 + .5), -1), ident(GARLIC))
        q, nr = disc(.0035 * k, 7); M.sweep(q, nr, np.array([c + way * r * 1.02, c + way * r * 1.12]), ident(CORD), u)


def fruit(M, i, rng, at, r, seg=30, rows=20):
    """An apple or an onion, i: APPLE or ONION, r: its radius; each lies as it fell"""
    k = i >> 24; ax = unit(np.array([0, 1.2, 0]) + rng.normal(size=3) * (.75 if k == APPLE else 1.1)); u, v = frame(ax); a = np.linspace(0, 2 * np.pi, seg + 1); b = np.linspace(0, np.pi, rows)[:, None]; f = rng.uniform(0, 7, 3); s, c = np.sin(b), np.cos(b)
    if k == APPLE: R = s * (1 + .08 * c) * (1 + .02 * np.sin(5 * a + f[0]) * (b > 1.2) + .03 * np.sin(2 * a + f[1])); y = .90 * c - .30 * np.exp(-(b / .42) ** 2) + .16 * np.exp(-((np.pi - b) / .40) ** 2) + .03 * np.sin(a + f[2]) * s
    else: R = s ** .92 * (1 + .012 * np.sin(9 * a + f[0]) + .02 * np.sin(2 * a + f[1])); y = .80 * c + .30 * np.exp(-(b / .26) ** 2) - .03 * np.exp(-((np.pi - b) / .2) ** 2)
    P = at + r * ((R * np.cos(a))[..., None] * u + (R * np.sin(a))[..., None] * v + (y * np.ones_like(a))[..., None] * ax); n = np.cross(np.gradient(P, axis=1), np.gradient(P, axis=0)); n[:, 0] = n[:, -1] = n[:, 0] + n[:, -1]; n = unit(n); n *= np.sign(((P - at) * n).sum(-1).mean()); n[0], n[-1] = ax, -ax
    M.grid(P, n, np.stack(np.meshgrid(a / (2 * np.pi), b[:, 0] / np.pi), -1), i)
    if k == APPLE: q, nr = disc(1, 6); w = unit(ax + .3 * u * np.sin(f[0])); M.sweep(q, nr, at + r * .5 * ax + np.linspace(0, 1, 6)[:, None] * w * r * .62, CORD << 24 | i & 0xffffff, u, np.full(6, .0011))
