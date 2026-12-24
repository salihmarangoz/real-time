"""A little joinery: boards, turned and bent parts, wall patches with normals, uv in metres and a material per triangle."""
import numpy as np


def unit(v):
    v = np.asarray(v, float)
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-12)


class Mesh:
    def __init__(self):
        self.p, self.n, self.uv, self.t, self.id, self.count = [], [], [], [], [], 0

    def add(self, p, n, uv, t, ident):
        self.p.append(np.asarray(p, float).reshape(-1, 3)); self.n.append(unit(np.asarray(n, float).reshape(-1, 3))); self.uv.append(np.asarray(uv, float).reshape(-1, 2))
        t = np.asarray(t, int).reshape(-1, 3); self.t.append(t + self.count); self.id.append(np.full(len(t), ident)); self.count += len(self.p[-1])

    def grid(self, p, n, uv, ident, loop=False):
        """p: rows x columns x 3. Quads between neighbours; loop: the last column joins the first (which must be repeated for the uv)"""
        r, c = p.shape[:2]; i = np.arange(r * c).reshape(r, c); a, b, d, e = i[:-1, :-1].ravel(), i[:-1, 1:].ravel(), i[1:, :-1].ravel(), i[1:, 1:].ravel()
        t = np.concatenate([np.stack([a, b, d], 1), np.stack([b, e, d], 1)])
        q = p.reshape(-1, 3); f = np.cross(q[t[:, 1]] - q[t[:, 0]], q[t[:, 2]] - q[t[:, 0]]); keep = np.linalg.norm(f, axis=1) > 1e-12; t = t[keep]; f = f[keep]
        turn = np.einsum('ij,ij->i', f, n.reshape(-1, 3)[t[:, 0]]) < 0; t[turn] = t[turn][:, ::-1]; self.add(p, n, uv, t, ident)

    def patch(self, o, u, v, step, ident, uv0=(0, 0), bump=None):
        """A flat wall: corner o, edges u and v, normal u x v. bump(x, y): how far it stands out there"""
        o, u, v = (np.asarray(x, float) for x in (o, u, v)); lu, lv = np.linalg.norm(u), np.linalg.norm(v); nu, nv = max(1, round(lu / step)), max(1, round(lv / step))
        s, r = np.meshgrid(np.linspace(0, 1, nu + 1), np.linspace(0, 1, nv + 1)); n = unit(np.cross(u, v)); p = o + s[..., None] * u + r[..., None] * v; x, y = s * lu + uv0[0], r * lv + uv0[1]; nn = np.broadcast_to(n, p.shape).copy()
        if bump is not None:
            h = bump(x, y); p = p + h[..., None] * n; e = .01; nn = n - ((bump(x + e, y) - bump(x - e, y)) / (2 * e))[..., None] * unit(u) - ((bump(x, y + e) - bump(x, y - e)) / (2 * e))[..., None] * unit(v)
        self.grid(p, nn, np.stack([x, y], -1), ident)

    def sweep(self, prof, nrm, path, ident, across=None, scale=None, uv0=(0, 0), caps=True, girth=None):
        """Draws a closed outline (k x 2, its normals beside it) along a path (m x 3). across: direction of the outline's x along the way (m x 3 or one)"""
        path = np.asarray(path, float); m, k = len(path), len(prof); prof = np.asarray(prof, float); nrm = np.asarray(nrm, float); along = unit(np.gradient(path, axis=0)); a = np.asarray(across if across is not None else [1, 0, 0], float); a = np.broadcast_to(a, path.shape)
        x = unit(a - np.einsum('ij,ij->i', a, along)[:, None] * along); y = np.cross(along, x); s = np.ones((m, 1)) if scale is None else np.asarray(scale, float).reshape(m, -1); s = np.repeat(s, 2, 1) if s.shape[1] == 1 else s
        q = np.concatenate([prof, prof[:1]]); nq = np.concatenate([nrm, nrm[:1]]); P = path[:, None] + q[None, :, :1] * s[:, None, :1] * x[:, None] + q[None, :, 1:] * s[:, None, 1:] * y[:, None]; N = nq[None, :, :1] / s[:, None, :1] * x[:, None] + nq[None, :, 1:] / s[:, None, 1:] * y[:, None]
        g = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=1))]) if girth is None else girth; l = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(path, axis=0), axis=1))])
        self.grid(P, N, np.stack(np.meshgrid(g + uv0[0], l + uv0[1]), -1), ident)
        if caps:
            for e, sg in ((0, -1), (m - 1, 1)):
                c = P[e, :-1]; mid = c.mean(0); pts = np.concatenate([[mid], c]); i = np.arange(k); t = np.stack([np.zeros(k, int), 1 + i, 1 + (i + 1) % k], 1); d = along[e] * sg
                if np.dot(np.cross(c[0] - mid, c[1] - mid), d) < 0: t = t[:, ::-1]
                q = prof if girth is None else np.stack([girth[:-1], prof[:, 1]], 1); self.add(pts, np.broadcast_to(d, pts.shape), np.concatenate([q.mean(0, keepdims=True), q]) + np.array(uv0), t, ident)

    def lathe(self, prof, ident, at=(0, 0, 0), seg=64, axis=(0, 1, 0), smooth=True):
        """Turns an outline (k x 2: radius, height) round an axis. Where two points of it coincide there is a sharp edge"""
        prof = np.asarray(prof, float); d = np.gradient(prof, axis=0); same = np.linalg.norm(np.diff(prof, axis=0), axis=1) < 1e-9
        for i in np.flatnonzero(same):
            if i > 0: d[i] = prof[i] - prof[i - 1]
            if i + 2 < len(prof): d[i + 1] = prof[i + 2] - prof[i + 1]
        n = unit(np.stack([d[:, 1], -d[:, 0]], 1)); a = np.linspace(0, 2 * np.pi, seg + 1); ax = unit(axis); x = unit(np.cross(ax, [0, 0, 1]) if abs(ax[2]) < .9 else np.cross(ax, [1, 0, 0])); y = np.cross(ax, x); ring = np.cos(a)[None, :, None] * x + np.sin(a)[None, :, None] * y
        P = np.asarray(at, float) + prof[:, 0, None, None] * ring + prof[:, 1, None, None] * ax; N = n[:, 0, None, None] * ring + n[:, 1, None, None] * ax; l = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(prof, axis=0), axis=1))])
        self.grid(P, N, np.stack(np.meshgrid(a * prof[:, 0].max(), l), -1), ident)

    def board(self, c, along, across, size, ident, bevel=.003, step=.06, split=1, uv0=(0, 0), warp=None, caps=True):
        """A board with broken edges: centre, direction of its length and of its width, size (width, thickness, length). split: strips over its width. warp(s): m x 3 metres off the straight line, s: -1..1. uv: u runs from 0 to 1 over the width, whatever that is, and on over the edges"""
        w, h, l = size[0] / 2, size[1] / 2, size[2]; b = min(bevel, w * .4, h * .4); xs = np.linspace(-w + b, w - b, split + 1); prof, nrm = [], []
        for x in xs: prof.append((x, -h)); nrm.append((0, -1))
        for y in (-h + b, h - b): prof.append((w, y)); nrm.append((1, 0))
        for x in xs[::-1]: prof.append((x, h)); nrm.append((0, 1))
        for y in (h - b, -h + b): prof.append((-w, y)); nrm.append((-1, 0))
        along, across = unit(along), unit(across); m = max(2, int(round(l / step)) + 1); s = np.linspace(-1, 1, m); path = np.asarray(c, float) + s[:, None] * along * l / 2
        if warp is not None: path = path + warp(s)
        self.sweep(prof, nrm, path, ident, across, uv0=uv0, caps=caps, girth=np.array([1 + (y + h) / (2 * w) if x >= w else -(y + h) / (2 * w) if x <= -w else (x + w) / (2 * w) for x, y in prof + prof[:1]]))

    def write(self, path):
        p, n, uv, t, i = (np.concatenate(x) for x in (self.p, self.n, self.uv, self.t, self.id))
        with open(path + '.new', 'wb') as f:
            f.write(b'RTM1'); f.write(np.array([len(p), len(t), 7], '<u4').tobytes())
            for x, d in ((p, '<f4'), (n, '<f4'), (uv, '<f4'), (t, '<u4'), (i, '<u4')): f.write(x.astype(d).tobytes())
        import os; os.replace(path + '.new', path); print(f'{path}: {len(p)} corners, {len(t)} triangles')


def disc(r, seg=12):
    a = np.arange(seg) * 2 * np.pi / seg; q = np.stack([np.cos(a), np.sin(a)], 1); return q * r, q


def curve(points, n):
    """Smooth line through points (Catmull-Rom), n of them, evenly spaced"""
    q = np.asarray(points, float); q = np.concatenate([[2 * q[0] - q[1]], q, [2 * q[-1] - q[-2]]]); out = []
    for i in range(1, len(q) - 2):
        t = np.linspace(0, 1, 40, endpoint=False)[:, None]; a, b, c, d = q[i - 1:i + 3]; out.append(.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t ** 2 + (3 * b - a - 3 * c + d) * t ** 3))
    out = np.concatenate(out + [q[-2:-1]]); l = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(out, axis=0), axis=1))]); s = np.linspace(0, l[-1], n)
    return np.stack([np.interp(s, l, out[:, k]) for k in range(out.shape[1])], 1)
