"""The storeroom's cloth, all of it from numbers: a linen curtain on rings, folded quilts, a sack with its top rolled down. Each function adds its things to a kit.Mesh; ident(tone) gives the number of a new piece, tone as in QUILT in room.glsl"""
import numpy as np
from kit import unit

step = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))


def soft(seed, lo, hi, n=14):                            # smooth noise, mostly within -1..1: waves of lo to hi radians a metre in all directions
    r = np.random.default_rng(seed); k = [(np.exp(r.uniform(np.log(lo), np.log(hi))), *r.uniform(0, 2 * np.pi, 2)) for _ in range(n)]
    return lambda x, y: sum(np.sin(q * (np.cos(a) * x + np.sin(a) * y) + b) for q, a, b in k) * (2 / n) ** .5


def across(P, towards):                                  # the normals of a grid of points
    n = np.cross(np.gradient(P, axis=0), np.gradient(P, axis=1)); return unit(n) * np.sign((n * np.asarray(towards, float)).sum(-1).mean())


def drape(M, i, x, z0, y0, y1, folds):
    """Heavy linen from height y1 down to y0, from z0 to the right, before a wall in +x. x: the rail's; folds: width and depth of each. It is held between the folds; on their way down they wander, the fourth one dies out, two run together, one divides. Returns z of the rings"""
    w, d = np.array(folds).T; n = len(w); z = z0 + np.concatenate([[0], np.cumsum(w)]); r = np.random.default_rng(5); skew, blunt = r.uniform(-.34, .34, n), r.uniform(.86, 1.12, n); wander, deep, minor, fine = soft(1, 1.2, 4.5), soft(2, 2, 6), soft(3, 24, 62), soft(4, 60, 170)
    up = np.array([0, .0012, .02, .05, .0745, .0775, .0790, .0802, .0815, .085, .10]); tall = y1 - y0; h = 1 - np.concatenate([up, np.linspace(.118, tall - .16, 112), tall - np.linspace(.147, 0, 13)])[::-1] / tall; H = h[:, None]      # rows: from the rings to the hem with its seam 8 cm above the edge
    f, k = [], []
    for j in range(n): q = np.linspace(0, 1, max(12, int(w[j] * 1.25 / .0085)), endpoint=j == n - 1); q = np.sort(np.concatenate([q, np.array([.0165, .0185, .0200, .0215, .0235]) / (w[0] * 1.2)])) if j == 0 else q; f.append(q); k.append(np.full(len(q), j))
    f, k = np.concatenate(f), np.concatenate(k); half = step(.22, .72, H); e = z + .072 * H ** .9 * wander(z * 1.2, H * tall) * np.minimum(1, .15 + (z - z0) / .25); e[:, 3:4] += .30 * w[3] * half; e[:, 4:5] -= .30 * w[3] * half; e[:, 1:2] += .020 * half; e[:, 3:4] -= .020 * half
    wide = np.diff(e, axis=1); D = np.minimum(d * (.55 + .45 * step(0, .16, H) + .10 * H) * (1 + .22 * deep(z[:-1] * 9, H * tall)), .43 * wide); D[:, 3:4] *= 1 - .8 * half; B = np.concatenate([D[:, :1], (D[:, 1:] + D[:, :-1]) / 2, D[:, -1:]], 1); joint = np.zeros((len(h), n + 1)); joint[:, 2:3] = .85 * step(.35, .85, H); joint[:, 7:8] = .8 * (1 - step(.25, .75, H))      # two folds that run together on their way down, one that divides
    near = np.abs(2 * f - 1) ** 3; at = lambda q: q[:, k] * (1 - f) + q[:, k + 1] * f; base, D = at(B), D[:, k] * (1 - near) + at(B) * near; g = f + skew[k] * np.sin(2 * np.pi * f) / (2 * np.pi); S = (.5 - .5 * np.cos(2 * np.pi * g)) ** blunt[k]; S = 1 - (1 - S) * (1 - np.where(f < .5, joint[:, k], joint[:, k + 1]))
    arc = np.concatenate([[0], np.cumsum(np.hypot(np.diff((z[k] + f * w[k])), np.diff(d[k] * S[len(h) // 2])))]); Z = e[:, k] + f * wide[:, k]; top = y1 - .016 * np.sin(np.pi * f) ** .8 * w[k] / .17; low = y0 + .003 * soft(6, 5, 20)(arc, 0 * arc) + .005 * S[-1]; Y = top + (low - top) * H; b = Y - low
    X = np.minimum(x + .55 * base * step(0, .15, H), 4.589) - D * S - .0024 * minor(arc, Y * .10) * step(0, .1, H) - .0005 * fine(arc, Y * .6); side = arc * 1.0
    pull = np.minimum(np.abs(f), np.abs(1 - f)) * w[k]; X = X - .005 * np.exp(-np.hypot(pull, (top - Y) * .6) / .035) * np.cos(9 * np.arctan2(pull, top - Y + .004)) * step(0, .01, top - Y); X = X + .0022 * np.exp(-((b - .0790) / .0014) ** 2) + .0018 * np.exp(-((side - .0200) / .0013) ** 2) - .0014 * ((b < .079) | (side < .0195))      # tense where the rings hold it; seams
    P = np.stack([X, Y, Z], -1); M.grid(P, across(P, (-1, 0, 0)), np.stack([np.broadcast_to(arc, X.shape), Y], -1), i); back = np.array([.0045, 0, 0])
    for q, m in ((P[-1], (0, -1, 0)), (P[:, 0], (0, 0, -1))): s = np.stack([q, q + back]); M.grid(s, np.broadcast_to(np.array(m, float), s.shape), np.stack([s[..., 0], s[..., 1] + s[..., 2]], -1), i)      # as thick as a hem at its edges
    return z


def quilts(M, ident, at, right, front, wide, deep, pile, seed=8):
    """Quilts and sheets folded and piled up, their folds to the front. at: the front's lower left corner; pile: (tone, heights of its folds) for each of them from below"""
    at, right, front = (np.asarray(q, float) for q in (at, right, front)); r = np.random.default_rng(seed); u = np.linspace(0, wide, int(wide / .008)); a = np.linspace(-np.pi / 2, np.pi / 2, 23); sag, out, crease = soft(seed, 5, 16), soft(seed + 1, 5, 18), soft(seed + 2, 60, 190, 20)
    folds = [(tone, h, j, len(hs), ident(tone)) for tone, hs in pile for j, h in enumerate(hs)]; y, lift = 0., lambda k, y: y + np.minimum(1, k) * (.0115 * sag(u, y * 1.5 + 0 * u) - .007 * (2 * u / wide - 1) ** 2)
    for k, (tone, h, j, m, i) in enumerate(folds):
        lo, hi = lift(k, y) + .0008, lift(k + 1, y + h) - .0008; y += h; half = (hi - lo) / 2; b = half * r.uniform(1.0, 1.35); face = -.012 - .011 * (j % 2) - r.uniform(0, .020) + .0105 * out(u, k * .7 + 0 * u); stitch = (u - r.uniform(0, .09)) / .088; near = np.abs(stitch - np.round(stitch)) * .088      # quilted: a seam every 9 cm, the wadding stands up between them; what is thin is a sheet
        s, c = np.sin(a)[:, None], np.cos(a)[:, None]; fat = step(.04, .075, h); puff = fat * (.0085 * (1 - np.exp(-near / .014)) - .0060 * np.exp(-(near / .0045) ** 2)); w = puff * c ** .5 + (.0007 + .0012 * fat * (.3 + .7 * np.exp(-near / .02))) * crease(u, a[:, None] * .035 + k) * c ** .3
        Y = (lo + hi) / 2 + half * np.sign(s) * np.abs(s) ** .78 + w * s * .3; Z = face - b + (b + w) * c ** .72; rear = np.linspace(-deep, -.004, 6)[:, None]; Y = np.concatenate([np.broadcast_to(Y[:1], (6, len(u))), Y, np.broadcast_to(Y[-1:], (6, len(u)))]); Z = np.concatenate([Z[:1] + rear, Z, Z[-1:] + rear[::-1]])
        L = np.stack(np.broadcast_arrays(u, Y, Z), -1); N = across(L, (0, 0, 1)); g = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(L[:, len(u) // 2], axis=0), axis=1))])[:, None]; M.grid(L[..., :1] * right + L[..., 1:2] * [0, 1, 0] + L[..., 2:] * front + at, N[..., :1] * right + N[..., 1:2] * [0, 1, 0] + N[..., 2:] * front, np.stack(np.broadcast_arrays(u, g + k), -1), i)
    return y


def sack(M, ident, at, r=.20, h=.50, seed=3):
    """A cotton sack that stands by itself, full, its top rolled down; tone 1: the cloth, 5: the flour in it"""
    at = np.asarray(at, float); a = np.linspace(0, 2 * np.pi, 145); s = np.linspace(0, 1, 60)[:, None]; big, small = soft(seed, 1.0, 2.4), soft(seed + 1, 5, 15, 20); ring = lambda q, v, k: q(np.cos(a) * k, np.sin(a) * k + v)
    R = r * (np.minimum(1, .78 + .9 * s ** .55) - .24 * step(.45, 1, s) - .22 * np.exp(-s / .035)) * (1 + .035 * ring(big, s * 1.5, 1.2)); R = R + .0045 * ring(small, s * 2.2, 1.) * (1 - .5 * step(.2, .5, s)) + .004 * np.abs(np.sin(11 * a + 2.5 * ring(big, 0 * s + 3, 1.))) * step(.6, 1, s)      # it sags over its foot, and is gathered below the roll
    y = h * s * (1 + .02 * ring(big, 9 + 0 * s, .8)); P = np.stack([R * np.cos(a), y * np.ones_like(a), R * np.sin(a)], -1); q = np.stack([np.cos(a), 0 * a, np.sin(a)], -1); i = ident(1)
    def put(P, towards, v, i): n = across(P, (0, 1, 0)); n = n * np.where((n * towards).sum(-1, keepdims=True).mean() < 0, -1, 1); n[:, 0] = n[:, -1] = unit(n[:, 0] + n[:, -1]); M.grid(P + at, n, np.stack(np.broadcast_arrays(a * r, v), -1), i)
    put(P, q[None], y, i); t = np.linspace(-1.9, 2.6, 20)[:, None]; fat = .021 * (1 + .16 * ring(small, 5 + 0 * t, .7)); edge = P[-1]; out = np.linalg.norm(edge[:, [0, 2]], axis=1); C = out - .004 + fat * np.cos(t); T = np.stack([C * np.cos(a), edge[:, 1] - .004 + fat * np.sin(t) + 0 * a, C * np.sin(a)], -1); put(T, np.cos(t)[..., None] * q[None] + np.sin(t)[..., None] * np.array([0, 1, 0]), t * .02, i)      # the roll
    c = np.linspace(1, 0, 24)[:, None]; F = np.stack([c * (out - .012) * np.cos(a), h - .012 + .050 * (1 - c ** 2) + .004 * soft(9, 14, 40)(c * .2 * np.cos(a), c * .2 * np.sin(a)) * (c > 0), c * (out - .012) * np.sin(a)], -1); put(F, np.array([0, 1., 0]), c * .2, ident(5))
