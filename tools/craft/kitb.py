"""Building blocks for chandra, tdrs, gps and tess. Metres, right-handed, -y toward the Earth, x along the solar wings.
A Part is a triangle mesh with one material id per triangle. Shapes are made with small bevels; shade() then averages normals
by area, so flat faces stay flat and the bevel alone turns: that is the bright line every real edge has."""
import json, os
import mapbox_earcut
import numba as nb
import numpy as np
import shapely
import shapely.geometry as sg

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../assets/craft")
X, Y, Z = np.eye(3)
TAU = 2 * np.pi


# ---- vectors and frames
def unit(v): v = np.asarray(v, float); return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-300)
def rot(axis, deg):
    a, t = unit(axis), np.radians(deg); K = np.array([[0, -a[2], a[1]], [a[2], 0, -a[0]], [-a[1], a[0], 0]]); return np.eye(3) + np.sin(t) * K + (1 - np.cos(t)) * K @ K
def frame(z, x=None):
    """rotation whose third column is z and whose first is as near to x as possible"""
    z = unit(z); x = np.asarray(x if x is not None else (Y if abs(z[1]) < .9 else X), float); x = unit(x - z * (x @ z)); return np.stack([x, np.cross(z, x), z], 1)
def T(p=(0, 0, 0), R=None, s=1.):
    M = np.eye(4); M[:3, :3] = (np.eye(3) if R is None else R) @ np.diag(np.broadcast_to(np.asarray(s, float), 3)); M[:3, 3] = p; return M
def place(p, z=Z, x=None, s=1., spin=0.): return T(p, frame(z, x) @ rot(Z, spin), s)
def ring(n, r, z=0., a0=0., out=False):
    """n places on a circle round z; out: the part's own z points away from the axis, else along it, its x outward"""
    o = []
    for a in np.radians(a0 + np.arange(n) * 360 / n):
        d = np.array([np.cos(a), np.sin(a), 0]); o.append(place(d * r + Z * z, d if out else Z, Z if out else d))
    return np.array(o)


# ---- normals
@nb.njit(cache=True)
def _corners(tri, fu, fa, start, items, cosc):
    out = np.empty((len(tri), 3, 3))
    for f in range(len(tri)):
        for c in range(3):
            v = tri[f, c]; s0 = s1 = s2 = 0.
            for k in range(start[v], start[v + 1]):
                g = items[k]
                if fu[f, 0] * fu[g, 0] + fu[f, 1] * fu[g, 1] + fu[f, 2] * fu[g, 2] >= cosc: s0 += fa[g, 0]; s1 += fa[g, 1]; s2 += fa[g, 2]
            l = (s0 * s0 + s1 * s1 + s2 * s2) ** .5
            if l < 1e-300: s0, s1, s2, l = fu[f, 0], fu[f, 1], fu[f, 2], 1.
            out[f, c, 0] = s0 / l; out[f, c, 1] = s1 / l; out[f, c, 2] = s2 / l
    return out


class Part:
    def __init__(s, pos, tri, uv=None, nrm=None, mat=0):
        s.pos, s.tri = np.asarray(pos, float).reshape(-1, 3), np.asarray(tri, np.int64).reshape(-1, 3); s.uv = np.zeros((len(s.pos), 2)) if uv is None else np.asarray(uv, float).reshape(-1, 2)
        s.nrm = None if nrm is None else np.asarray(nrm, float).reshape(-1, 3); s.mat = np.broadcast_to(np.asarray(mat, np.int64), len(s.tri)).copy()
    def m(s, i): s.mat[:] = i; return s
    def shade(s, crease=50.):
        """drop needles without area, then normals: the area-weighted mean of all neighbours that turn less than the crease angle"""
        p = s.pos[s.tri]; fa = np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]); l = np.linalg.norm(fa, axis=1); ok = l > 1e-13; s.tri, s.mat, fa, l = s.tri[ok], s.mat[ok], fa[ok], l[ok]
        if not len(s.tri): s.nrm = np.zeros_like(s.pos); return s
        _, w = np.unique(np.round(s.pos * 1e6).astype(np.int64), axis=0, return_inverse=True); w = w.ravel(); t = w[s.tri]; n = w.max() + 1
        o = np.argsort(t.ravel(), kind="stable"); start = np.zeros(n + 1, np.int64); np.add.at(start, t.ravel() + 1, 1); start = np.cumsum(start)
        c = _corners(t, fa / l[:, None], fa, start, o // 3, np.cos(np.radians(crease))).reshape(-1, 3); q = np.round((c + 1) * 1000).astype(np.int64); _, one, same = np.unique(np.c_[np.round(s.pos * 1e6), np.round(s.uv * 1e5)].astype(np.int64), axis=0, return_index=True, return_inverse=True); own = one[same.ravel()][s.tri.ravel()]; key = own << 33 | q[:, 0] << 22 | q[:, 1] << 11 | q[:, 2]      # corners alike in all things become one vertex: engines look at who shares it
        _, first, inv = np.unique(key, return_index=True, return_inverse=True); v = own[first]; s.pos, s.uv, s.nrm, s.tri = s.pos[v], s.uv[v], c[first], inv.reshape(-1, 3); return s
    def at(s, M):
        """copy moved by a 4x4 matrix, or one copy per matrix"""
        M = np.asarray(M, float).reshape(-1, 4, 4); n, k = len(s.pos), len(M); A = M[:, :3, :3]; C = np.linalg.inv(A).transpose(0, 2, 1)
        p = np.einsum("mij,nj->mni", A, s.pos) + M[:, None, :3, 3]; q = None if s.nrm is None else unit(np.einsum("mij,nj->mni", C, s.nrm))
        t = np.repeat(s.tri[None], k, 0); t[np.linalg.det(A) < 0] = s.tri[:, ::-1]; t += (np.arange(k) * n)[:, None, None]
        return Part(p, t, np.tile(s.uv, (k, 1)), q, np.tile(s.mat, k))
    def move(s, *p): return s.at(T(p))
    def turn(s, axis, deg): return s.at(T(R=rot(axis, deg)))
    def bend(s, f, eps=1e-5):
        """push the points through a function; normals follow by finite differences"""
        n = s.nrm; h = np.where(np.abs(n[:, 1:2]) < .9, [[0., 1, 0]], [[1., 0, 0]]); a = unit(np.cross(h, n)); b = np.cross(n, a); p = f(s.pos); return Part(p, s.tri, s.uv, unit(np.cross(f(s.pos + eps * a) - p, f(s.pos + eps * b) - p)), s.mat)
    def __add__(s, o): return join([s, o])

def join(ps):
    ps = [p if p.nrm is not None else p.shade() for p in ps if p is not None and len(p.tri)]
    if not ps: return Part(np.zeros((0, 3)), np.zeros((0, 3), int), nrm=np.zeros((0, 3)))
    o = np.cumsum([0] + [len(p.pos) for p in ps]); return Part(np.concatenate([p.pos for p in ps]), np.concatenate([p.tri + k for p, k in zip(ps, o)]), np.concatenate([p.uv for p in ps]), np.concatenate([p.nrm for p in ps]), np.concatenate([p.mat for p in ps]))


# ---- flat outlines
def rect(w, h, x=0., y=0.): return np.array([(x - w / 2, y - h / 2), (x + w / 2, y - h / 2), (x + w / 2, y + h / 2), (x - w / 2, y + h / 2)], float)
def circle(r, n=32, x=0., y=0., a0=0.): t = np.radians(a0) + np.arange(n) * TAU / n; return np.stack([x + r * np.cos(t), y + r * np.sin(t)], 1)
def slot(l, w, x=0., y=0., deg=0., n=6):
    t = np.linspace(-np.pi / 2, np.pi / 2, n + 1); a = np.stack([np.cos(t), np.sin(t)], 1) * w / 2; p = np.concatenate([a + (l / 2 - w / 2, 0), -a - (l / 2 - w / 2, 0)]); c, s = np.cos(np.radians(deg)), np.sin(np.radians(deg)); return p @ np.array([[c, s], [-s, c]]) + (x, y)
def arcslot(r0, r1, a0, a1, step=2.):
    t = np.radians(np.linspace(a0, a1, max(2, int(np.ceil((a1 - a0) / step)) + 1))); c = np.stack([np.cos(t), np.sin(t)], 1); return np.concatenate([c * r1, c[::-1] * r0])
def rounded(p, r, n=3):
    """round the corners of a polygon"""
    p = np.asarray(p, float); m = len(p); r = np.broadcast_to(np.asarray(r, float), m); o = []
    for i in range(m):
        a, b = p[i] - p[i - 1], p[(i + 1) % m] - p[i]; la, lb = np.linalg.norm(a), np.linalg.norm(b); a, b = a / la, b / lb; th = np.arctan2(a[0] * b[1] - a[1] * b[0], a @ b)
        if r[i] <= 0 or abs(th) < .05: o.append(p[i][None]); continue
        t = min(r[i] * np.tan(abs(th) / 2), .48 * min(la, lb)); R = t / np.tan(abs(th) / 2); s = np.sign(th); c = p[i] - a * t + s * R * np.array([-a[1], a[0]]); f = np.linspace(0, th, n + 1)[:, None]; q = -s * R * np.array([-a[1], a[0]]); o.append(c + q * np.cos(f) + np.array([-q[1], q[0]]) * np.sin(f))
    return np.concatenate(o)
def chamfer(p, b, closed=True, sharp=25.):
    """cut the corners of a polyline: two points in the place of one"""
    p = np.asarray(p, float); m = len(p); o = []
    for i in range(m):
        if not closed and i in (0, m - 1): o.append(p[i]); continue
        a, c = p[i - 1] - p[i], p[(i + 1) % m] - p[i]; la, lc = np.linalg.norm(a), np.linalg.norm(c)
        if la < 1e-12 or lc < 1e-12: continue
        if np.degrees(np.arccos(np.clip(-(a @ c) / la / lc, -1, 1))) < sharp: o.append(p[i]); continue
        k = min(b, .4 * la, .4 * lc); o += [p[i] + a / la * k, p[i] + c / lc * k]
    return np.array(o)
def ccw(p, want=True): a = np.sum(p[:, 0] * np.roll(p[:, 1], -1) - np.roll(p[:, 0], -1) * p[:, 1]); return p if (a > 0) == want else p[::-1]
def inset(p, b):
    """move a closed outline to its left by b"""
    d = unit(np.roll(p, -1, 0) - p); n = np.stack([-d[:, 1], d[:, 0]], 1); q = np.roll(n, 1, 0); return p + (n + q) / np.maximum(1 + np.sum(n * q, 1), .3)[:, None] * b
def _area(p): return .5 * np.sum(p[:, 0] * np.roll(p[:, 1], -1) - np.roll(p[:, 0], -1) * p[:, 1])
def fill(loops):
    """triangles of a flat area: first loop the border, the others holes. -> indices into the joined loops, counter-clockwise.
    The ear cutter sometimes bridges a hole when many share a coordinate; the area tells, and another angle helps"""
    v0 = np.concatenate(loops); ends = np.cumsum([len(l) for l in loops]).astype(np.uint32); want = abs(_area(loops[0])) - sum(abs(_area(l)) for l in loops[1:]); best = None
    for deg in (0, 11.3, 37.7, 71.9, 103.1, 151.7, 5.21, 23.17):
        c, s = np.cos(np.radians(deg)), np.sin(np.radians(deg)); v = v0 @ np.array([[c, s], [-s, c]]); t = mapbox_earcut.triangulate_float64(v, ends).reshape(-1, 3).astype(np.int64); a, b, d = v[t[:, 0]], v[t[:, 1]], v[t[:, 2]]
        q = (b[:, 0] - a[:, 0]) * (d[:, 1] - a[:, 1]) - (b[:, 1] - a[:, 1]) * (d[:, 0] - a[:, 0]); err = abs(np.abs(q).sum() / 2 - want); t[q < 0] = t[q < 0][:, ::-1]; t = t[np.abs(q) > 1e-15]
        if best is None or err < best[0]: best = (err, t)
        if err < 1e-7 + 1e-6 * want: break
    if best[0] > 1e-6 + 1e-4 * want: print(f"  fill: area off by {best[0] / want:.2%} with {len(loops) - 1} holes")
    return best[1]


# ---- solids
def _quads(a, b, c, d): return np.concatenate([np.stack([a, b, c], -1).reshape(-1, 3), np.stack([a, c, d], -1).reshape(-1, 3)])
def _band(k0, k1, n, wrap=True): i = np.arange(n if wrap else n - 1); j = (i + 1) % n; return _quads(k0 + i, k0 + j, k1 + j, k1 + i)
def prism(border, h, b=.0006, holes=(), z=0., crease=50., twist=None):
    """plate from z to z + h; every rim, holes too, has a bevel b"""
    P, tri, k, caps, UV = [], [], 0, [], []; b = min(b, h * .42)
    for i, q in enumerate([border, *holes]):
        q = ccw(np.asarray(q, float), i == 0); n = len(q); I = inset(q, b)
        R = ((I, z), (q, z + b), (q, z + h - b), (I, z + h)) if b > 0 else ((q, z), (q, z + h)); N = len(R) - 1
        for v, zz in R: P.append(np.c_[v, np.full(n, zz)]); UV.append(v)
        for j in range(N): tri.append(_band(k + j * n, k + (j + 1) * n, n))
        caps.append((I, k, n)); k += (N + 1) * n
    f = fill([c[0] for c in caps]); lo = np.concatenate([np.arange(c[2]) + c[1] for c in caps]); hi = np.concatenate([np.arange(c[2]) + c[1] + N * c[2] for c in caps])
    o = Part(np.concatenate(P), np.concatenate(tri + [lo[f][:, ::-1], hi[f]]), np.concatenate(UV)).shade(crease); p = o.pos[o.tri]; n = np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]); flat = np.abs(n[:, 2]) > .9999 * np.linalg.norm(n, axis=1)
    o.nrm[o.tri[flat]] = np.sign(n[flat, 2])[:, None, None] * Z; return o                                 # a flat face is flat: thin triangles at the rims must not pick up the tilt of the bevel
def box(sx, sy, sz, b=.0006, c=(0, 0, 0)):
    """box round c with bevelled edges and corners"""
    h = np.array([sx, sy, sz]) / 2; b = min(b, *(h * .45)); S = np.array([(i & 1, i >> 1 & 1, i >> 2 & 1) for i in range(8)]) * 2 - 1; v = np.stack([S * (h - b * (np.arange(3) != a)) for a in range(3)], 1).reshape(-1, 3); q = []
    for a in range(3):
        e, f = (a + 1) % 3, (a + 2) % 3
        for s in (0, 7): i = [c_ for c_ in range(8) if (c_ >> a & 1) == (s & 1)]; q += [(3 * i[0] + a, 3 * i[1] + a, 3 * i[3] + a), (3 * i[0] + a, 3 * i[3] + a, 3 * i[2] + a)]
        for i in range(8):
            if not i >> f & 1: j = i | 1 << f; q += [(3 * i + a, 3 * j + a, 3 * j + e), (3 * i + a, 3 * j + e, 3 * i + e)]
    q += [(3 * i, 3 * i + 1, 3 * i + 2) for i in range(8)]; q = np.array(q); p = v[q]; s = np.einsum("ij,ij->i", np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]), p.mean(1)) < 0; q[s] = q[s][:, ::-1]
    return Part(v + c, q, np.stack([v[:, 0] + v[:, 1], v[:, 2]], 1)).shade(60)
def lathe(prof, seg=48, b=.0006, closed=False, a0=0., a1=360., crease=50., exact=False):
    """turn a profile of (radius, z) round z. Going up on the outside gives a face pointing out. closed: a ring; b: bevel"""
    p = np.asarray(prof, float); p = p[::-1] if closed and np.sum(p[:, 0] * np.roll(p[:, 1], -1) - np.roll(p[:, 0], -1) * p[:, 1]) < 0 else p; p = chamfer(p, b, closed) if b > 0 else p; n = len(p); full = abs(a1 - a0) >= 360 - 1e-9; t = np.radians(np.linspace(a0, a1, seg + 1)); c, s = np.cos(t), np.sin(t)
    if full: c[-1], s[-1] = c[0], s[0]
    P = np.stack([p[None, :, 0] * c[:, None], p[None, :, 0] * s[:, None], np.broadcast_to(p[None, :, 1], (seg + 1, n))], -1); q = np.concatenate([p, p[:1]]) if closed else p; L = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
    uv = np.stack(np.broadcast_arrays((t - t[0])[:, None] * p[:, 0].max(), L[None]), -1); i = np.arange(seg)[:, None] * n; j = np.arange(n if closed else n - 1)[None]; e = (j + 1) % n; tri = [_quads(i + j, i + n + j, i + n + e, i + e)]
    o = Part(P, tri[0], uv)
    if not full:
        f = fill([p]); f = f if np.sum(p[:, 0] * np.roll(p[:, 1], -1) - np.roll(p[:, 0], -1) * p[:, 1]) > 0 else f
        o.tri = np.concatenate([o.tri, f, f[:, ::-1] + seg * n]); g = o.pos[o.tri[-len(f) * 2]]; k = o.pos[f[0]]; w = np.cross(k[1] - k[0], k[2] - k[0]) @ np.array([s[0], -c[0], 0])
        if w < 0: o.tri[-2 * len(f):] = o.tri[-2 * len(f):, ::-1]
    o.mat = np.zeros(len(o.tri), np.int64); return o.shade(crease)
def cyl(r, h, seg=24, b=.0006, z=0., hole=0.): return lathe([(hole, z), (r, z), (r, z + h), (hole, z + h)], seg, b, closed=True) if hole else lathe([(0, z), (r, z), (r, z + h), (0, z + h)], seg, b)
def dome(r, h, seg=20, n=5, z=0.): a = np.linspace(0, np.pi / 2, n + 1); return lathe([(0, z - h * .15), (r, z - h * .15), *np.stack([r * np.cos(a), z + h * np.sin(a)], 1)], seg, 0, crease=60)
def torus(R, r, seg=48, n=10): a = np.arange(n) * TAU / n; return lathe(np.stack([R + r * np.cos(a), r * np.sin(a)], 1), seg, 0, closed=True, crease=70)
def surface(p, uv=None, flip=False, wrapu=False):
    """open sheet from a grid of points (rows, columns, 3)"""
    a, b = p.shape[:2]; i = np.arange(a - 1)[:, None] * b; j = np.arange(b if wrapu else b - 1)[None]; e = (j + 1) % b; t = _quads(i + j, i + e, i + b + e, i + b + j); return Part(p, t[:, ::-1] if flip else t, uv)
def shell(top, bottom):
    """closed sheet between two grids of points of the same size (top: seen from outside, columns x rows = out)"""
    a, b = top.shape[:2]; k = a * b; o = surface(top); t = [o.tri, o.tri[:, ::-1] + k]; e = np.r_[np.arange(b), np.arange(1, a) * b + b - 1, (a - 1) * b + np.arange(b - 2, -1, -1), np.arange(a - 2, 0, -1) * b]; n = np.roll(e, -1); t.append(_quads(e + k, n + k, n, e)); P = np.concatenate([top.reshape(-1, 3), bottom.reshape(-1, 3)]); t = np.concatenate(t); q = P[o.tri]; w = np.sum(np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]) * (q[:, 0] - P[o.tri[:, 0] + k])); return Part(P, t if w > 0 else t[:, ::-1])


# ---- pipes, wires, straps
def curve(pts, n=8, closed=False):
    """smooth curve through the points (centripetal Catmull-Rom)"""
    p = np.asarray(pts, float); q = np.concatenate([p[-1:], p, p[:2]]) if closed else np.concatenate([2 * p[:1] - p[1:2], p, 2 * p[-1:] - p[-2:-1]]); o = []
    for i in range(1, len(q) - 2):
        a, b, c, d = q[i - 1:i + 3]; t = np.cumsum([0] + [max(np.linalg.norm(v - u), 1e-9) ** .5 for u, v in ((a, b), (b, c), (c, d))]); x = np.linspace(t[1], t[2], n, endpoint=False)[:, None]
        A = [(u * (t[j + 1] - x) + v * (x - t[j])) / (t[j + 1] - t[j]) for j, (u, v) in enumerate(((a, b), (b, c), (c, d)))]; B = [(A[j] * (t[j + 2] - x) + A[j + 1] * (x - t[j])) / (t[j + 2] - t[j]) for j in (0, 1)]; o.append((B[0] * (t[2] - x) + B[1] * (x - t[1])) / (t[2] - t[1]))
    return np.concatenate(o + ([] if closed else [p[-1:]]))
def bends(pts, r, step=15.):
    """polyline whose corners are bent with radius r, like a pipe"""
    p = np.asarray(pts, float); o = [p[0]]
    for i in range(1, len(p) - 1):
        a, b = p[i] - p[i - 1], p[i + 1] - p[i]; la, lb = np.linalg.norm(a), np.linalg.norm(b); a, b = a / la, b / lb; th = np.arccos(np.clip(a @ b, -1, 1))
        if th < .03: o.append(p[i]); continue
        t = min(r * np.tan(th / 2), .48 * min(la, lb)); R = t / np.tan(th / 2); s = p[i] - a * t; q = unit(b - a * (a @ b)); k = max(2, int(np.ceil(np.degrees(th) / step))); o += [s + a * R * np.sin(f) + q * R * (1 - np.cos(f)) for f in np.linspace(0, th, k + 1)]
    return np.array(o + [p[-1]])
def resample(p, step, closed=False):
    p = np.asarray(p, float); p = np.concatenate([p, p[:1]]) if closed else p; L = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]; n = max(2, int(round(L[-1] / step)) + 1); x = np.linspace(0, L[-1], n); q = np.stack([np.interp(x, L, p[:, k]) for k in range(p.shape[1])], 1); return q[:-1] if closed else q
def axes(p, closed=False, up=None):
    """frame along a path that turns as little as possible, or keeps its u near up"""
    d = np.diff(p, axis=0, append=p[:1] if closed else 2 * p[-1:] - p[-2:-1]); d = unit(d); t = unit(d + np.concatenate([d[-1:] if closed else d[:1], d[:-1]])); u = np.zeros_like(p)
    if up is not None: up = np.broadcast_to(np.asarray(up, float), p.shape); u = unit(up - t * np.sum(up * t, 1)[:, None]); return t, u, np.cross(t, u)
    u[0] = frame(t[0])[:, 0]
    for i in range(1, len(p)): w = u[i - 1] - t[i] * (u[i - 1] @ t[i]); u[i] = w / max(np.linalg.norm(w), 1e-12)
    if closed: w = u[-1] - t[0] * (u[-1] @ t[0]); a = np.arctan2(np.cross(w, u[0]) @ t[0], w @ u[0]) * np.arange(len(p)) / len(p); v = np.cross(t, u); u = u * np.cos(a)[:, None] + v * np.sin(a)[:, None]
    return t, u, np.cross(t, u)
def sweep(path, sect, closed=False, up=None, cap=True, crease=50., scale=None):
    """drag a closed outline (m, 2) along a path: first coordinate along u, second along v"""
    p = np.asarray(path, float); n, m = len(p), len(sect); t, u, v = axes(p, closed, up); q = np.asarray(sect, float)[None] * (1 if scale is None else np.asarray(scale, float).reshape(-1, 1, 1)); P = p[:, None] + u[:, None] * q[..., :1] + v[:, None] * q[..., 1:]
    L = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]; W = np.r_[0, np.cumsum(np.linalg.norm(np.diff(sect, axis=0), axis=1))]; uv = np.stack(np.broadcast_arrays(L[:, None], W[None]), -1)
    i = np.arange(n if closed else n - 1)[:, None]; j = np.arange(m)[None]; e = (j + 1) % m; k = (i + 1) % n; tri = [_quads(i * m + j, i * m + e, k * m + e, k * m + j)]
    if cap and not closed: f = fill([np.asarray(sect, float)]); tri += [f[:, ::-1], f + (n - 1) * m]
    o = Part(P, np.concatenate(tri), uv); a = np.sum(sect[:, 0] * np.roll(sect[:, 1], -1) - np.roll(sect[:, 0], -1) * sect[:, 1]); o.tri = o.tri if a > 0 else o.tri[:, ::-1]; return o.shade(crease)
def tube(path, r, seg=8, closed=False, cap=True):
    """round bar or wire; r: one radius or one per point. Ends have a small bevel"""
    p = np.asarray(path, float); r = np.broadcast_to(np.asarray(r, float), len(p)).copy()
    if cap and not closed and seg > 5:
        t0, t1 = unit(p[1] - p[0]), unit(p[-1] - p[-2]); b0, b1 = r[0] * .22, r[-1] * .22; p = np.concatenate([p[:1], p[:1] + t0 * b0, p[1:-1], p[-1:] - t1 * b1, p[-1:]]); r = np.r_[r[0] - b0, r, r[-1] - b1]
    return sweep(p, circle(1., seg), closed, scale=r, cap=cap, crease=62)
def helix(r, pitch, turns, a0=0., step=12., z=0., taper=0.): n = int(abs(turns) * 360 / step) + 1; f = np.linspace(0, 1, n); t = np.radians(a0) + f * turns * TAU; q = r + taper * f; return np.stack([q * np.cos(t), q * np.sin(t), z + f * abs(turns) * pitch], 1)
def strap(path, w, h, up, b=None, closed=False): b = min(w, h) * .25 if b is None else b; return sweep(path, chamfer(rect(h, w), b), closed, up=up)
def bundle(path, n, r, wires=0, tie=1, every=.1, lay=.25, seg=6, rng=None, knot=True):
    """n wires laid together along a path, laced every few centimetres. wires: material or one per wire; tie: material of the lacing"""
    p = np.asarray(path, float); t, u, v = axes(p); L = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]; g = [(0., 0.)] + [(2.04 * r * k * np.cos(a), 2.04 * r * k * np.sin(a)) for k in (1, 2, 3) for a in np.arange(6 * k) * TAU / (6 * k)]; g = np.array(g[:n] if n > 2 else [(-r, 0), (r, 0)][:n]); wires = np.resize(wires, n); o = []
    rng = rng or np.random.default_rng(n); a = L / max(lay, 1e-6) * .9; c, s = np.cos(a), np.sin(a); R = np.abs(np.hypot(*g.T)).max() + r
    for k in range(n): wob = .35 * r * np.sin(L[:, None] * rng.uniform(20, 50, 2) + rng.uniform(0, 6, 2)); x, y = g[k, 0] * c - g[k, 1] * s + wob[:, 0], g[k, 0] * s + g[k, 1] * c + wob[:, 1]; o.append(tube(p + u * x[:, None] + v * y[:, None], r, seg).m(int(wires[k])))
    for q in np.arange(every * rng.uniform(.3, .7), L[-1], every):
        i = np.clip(np.searchsorted(L, q), 1, len(L) - 1); f = (q - L[i - 1]) / (L[i] - L[i - 1]); c0 = p[i - 1] * (1 - f) + p[i] * f; M = T(c0, np.stack([u[i], v[i], t[i]], 1)); h = max(r * .9, .0009); o.append(lathe([(R * .9, -h), (R * 1.12, -h * .8), (R * 1.12, h * .8), (R * .9, h)], 10 if knot else 6, 0, closed=True).m(tie).at(M)); knot and o.append(box(h * 2.6, h * 1.6, h * 2.2, h * .4, (R * 1.15, 0, 0)).m(tie).at(M @ T(R=rot(Z, rng.uniform(0, 360)))))
    return join(o)

def sleeve(path, r, step=.014, seg=9, amp=.32, every=.085, rng=None, crease=24.):
    """foil wrapped round a bar and tied every few centimetres: sharp little facets, pinched at the ties. r: radius of the bar, one or per point"""
    rng = rng or np.random.default_rng(1); p0 = np.asarray(path, float); r0 = np.broadcast_to(np.asarray(r, float), len(p0)); L = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p0, axis=0), axis=1))]; n = max(4, int(L[-1] / step)); x = np.linspace(0, L[-1], n); p = np.stack([np.interp(x, L, p0[:, k]) for k in range(3)], 1); q = np.interp(x, L, r0); t, u, v = axes(p)
    a = np.arange(seg) * TAU / seg + rng.uniform(-.16, .16, (n, seg)) + (np.arange(n)[:, None] % 2) * TAU / seg / 2; puff = np.abs(np.sin(np.pi * x / every + rng.uniform(0, 3)))[:, None] ** .5; R = q[:, None] * (1.05 + amp * puff * rng.uniform(.35, 1.45, (n, seg))); s = rng.uniform(-.24, .24, (n, seg)) * step; s[[0, -1]] = 0
    P = p[:, None] + (u[:, None] * np.cos(a)[..., None] + v[:, None] * np.sin(a)[..., None]) * R[..., None] + t[:, None] * s[..., None]; i, j = np.arange(n - 1)[:, None], np.arange(seg)[None]; e = (j + 1) % seg; tri = _quads(i * seg + j, i * seg + e, (i + 1) * seg + e, (i + 1) * seg + j); return Part(P, tri, np.stack(np.broadcast_arrays(a * q.mean(), x[:, None]), -1)).shade(crease)


# ---- fasteners, seated at z = 0, head along +z. d: diameter of the thread
def washer(d, seg=16): return lathe([(d * .53, 0), (d * 1.05, 0), (d * 1.05, d * .16), (d * .53, d * .16)], seg, d * .035 if seg > 12 else 0, closed=True)
def hexbolt(d=.005, wash=True, seg=16):
    z = d * .16 if wash else 0; h = prism(circle(d * .92, 6), d * .62, d * .07, z=z); return join([washer(d, seg), h, cyl(d * .3, d * .06, 10, d * .02, z + d * .6)]) if wash else h
def capscrew(d=.004, wash=True, seg=16):
    """round head with a hexagon socket"""
    z = d * .16 if wash else 0; o = [prism(circle(d * .84, seg), d, d * .09, [circle(d * .46, 6)], z), prism(circle(d * .5, 6), d * .35, d * .02, z=z)]; return join(o + [washer(d, seg)] if wash else o)
def panhead(d=.003, seg=16, cross=True):
    """low rounded head with a cross recess"""
    w, l = d * .13, d * .5; q = np.concatenate([np.array([(l, -w), (l, w), (w, w)]) @ rot(Z, -90 * k)[:2, :2] for k in range(4)]); t = d * .5
    o = lathe([(0, 0), (d * .98, 0), (d * .98, d * .16), (d * .9, d * .36), (d * .72, t)], seg, 0, crease=40); rim = circle(d * .72, seg); i = np.arange(12); j = (i + 1) % 12
    if not cross: return join([o, Part(np.c_[rim, np.full(seg, t)], fill([rim]))])
    f = fill([rim, q]); lo = q * .8; g = fill([lo]); return join([o, Part(np.r_[np.c_[rim, np.full(seg, t)], np.c_[q, np.full(12, t)]], f), Part(np.r_[np.c_[q, np.full(12, t)], np.c_[lo, np.full(12, d * .2)]], np.r_[_quads(i, j, j + 12, i + 12), g + 12])])
def nut(d=.005, stub=.6, seg=14): return join([washer(d, seg), prism(circle(d * .92, 6), d * .8, d * .08, z=d * .16), cyl(d * .5, d * (.96 + stub), seg, d * .08)])
def rivet(d=.0035, seg=10): return dome(d * .9, d * .5, seg, 3)
def insert(d=.005, seg=16):
    """potted insert of a honeycomb panel: a flush rim, a shallow ring of glue, a hole"""
    return lathe([(d * 1.7, -d * .1), (d * 1.6, d * .07), (d * 1.05, d * .05), (d * .98, d * .16), (d * .62, d * .16), (d * .5, -d * .2), (0, -d * .9)], seg, d * .02, crease=35)
def screw(d=.004, seg=10): return lathe([(d * .9, 0), (d * .9, d * .5), (d * .72, d * .66), (d * .36, d * .66), (d * .3, d * .42), (0, d * .42)], seg, 0, crease=38)
def stud(d=.004, seg=7): return lathe([(d * .9, 0), (d * .9, d * .5), (d * .68, d * .66), (0, d * .66)], seg, 0, crease=38)
GLYPH = {k: [[(int(p[0]) / 4, int(p[1]) / 6) for p in q.split()] for q in v.split(",")] for k, v in dict(A="00 26 40,12 32", B="00 06 36 45 34 04,34 43 41 30 00", C="45 36 16 05 01 10 30 41", D="00 06 26 44 42 20 00", E="40 00 06 46,03 33", F="00 06 46,03 33", G="45 36 16 05 01 10 30 41 43 23", H="00 06,40 46,03 43", I="20 26", L="06 00 40", M="00 06 23 46 40", N="00 06 40 46", O="10 01 05 16 36 45 41 30 10", P="00 06 36 45 44 33 03", R="00 06 36 45 44 33 03,23 40", S="45 36 16 05 04 13 33 42 41 30 10 01", T="20 26,06 46", U="06 01 10 30 41 46", V="06 20 46", X="00 46,06 40", Y="06 23 46,23 20").items()}
GLYPH.update({k: [[(int(p[0]) / 4, int(p[1]) / 6) for p in q.split()] for q in v.split(",")] for k, v in {"0": "10 01 05 16 36 45 41 30 10,01 45", "1": "14 26 20,10 30", "2": "05 16 36 45 44 00 40", "3": "05 16 36 45 44 33 23,33 42 41 30 10 01", "4": "30 36 02 42", "5": "46 06 03 33 42 41 30 10 01", "6": "36 16 04 01 10 30 41 42 33 03", "7": "06 46 20", "8": "13 04 05 16 36 45 44 33 13 02 01 10 30 41 42 33", "9": "43 13 04 05 16 36 45 42 30 10", "-": "13 33", "+": "13 33,22 24"}.items()})
def text(w, h, line=.13, up=.00004):
    """small lettering of strokes, height h, lying on z = 0, centred: marks and numbers on real hardware"""
    o, x = [], 0.
    for ch in w:
        for i, q in enumerate(GLYPH.get(ch, [])): o.append(sweep(np.c_[np.array(q) * (h * .62, h) + (x, 0), np.full(len(q), up / 2 + i * 2e-5)], rect(up, h * line), up=Z))
        x += h * .92
    return join(o).move(-x / 2 + h * .15, -h / 2, 0)
def stake(d, seg=8): return dome(d * .55, d * .4, seg, 3)
def plug(d=.02, l=.045, seg=24, teeth=True):
    """round connector with a knurled ring and a clamp; cable leaves along +z"""
    k = lathe([(d * .3, 0), (d * .62, 0), (d * .62, d * .18), (d * .5, d * .2), (d * .5, d * .32), (d * .3, d * .32)], seg, d * .02, closed=True); a = np.arange(48) * TAU / 48; r = d * (.60 + .035 * (np.arange(48) % 2)); g = prism(np.stack([r * np.cos(a), r * np.sin(a)], 1), d * .7, d * .05, z=d * .3, crease=30) if teeth else cyl(d * .62, d * .7, seg, d * .05, d * .3)
    return join([k, g, lathe([(0, d), (d * .5, d), (d * .46, d * 1.35), (d * .36, d * 1.45), (d * .36, l), (0, l)], seg, d * .03)])


# ---- checking and writing
class Craft:
    """collects parts and named materials; ids are given in the order in which the materials are declared"""
    def __init__(s, name, title, **info): s.name, s.title, s.info, s.parts, s.mats, s.points, s.shots, s.sources, s.tags, s.extra = name, title, info, [], {}, {}, {}, [], [], {}
    def mat(s, name, kind, color, rough=.5, metal=0, notes="", **look): s.mats[name] = dict(id=len(s.mats), kind=kind, color=[round(float(c), 4) for c in color], rough=rough, metal=metal, notes=notes, **(dict(look=look) if look else {})); return s.mats[name]["id"]
    def add(s, p, m=None, M=None, tag=""):
        if p is None or not len(p.tri): return p
        p = p if p.nrm is not None else p.shade(); p = p if M is None else p.at(M); p = p if m is None else Part(p.pos, p.tri, p.uv, p.nrm, m); s.parts.append(p); s.tags.append(tag); return p
    def point(s, name, p): s.points[name] = [round(float(v), 4) for v in p]
    def shot(s, name, eye, at, mm, f=4., light=None, idea="", **more): s.shots[name] = dict(eye=[round(float(v), 4) for v in eye], at=[round(float(v), 4) for v in at], mm=mm, f=f, **(dict(light=[round(float(v), 4) for v in light]) if light is not None else {}), idea=idea, **more)
    def source(s, url, author, licence, use=""): s.sources.append(dict(url=url, author=author, licence=licence, use=use))
    def report(s):
        c = {}
        for p, t in zip(s.parts, s.tags): c[t] = c.get(t, 0) + len(p.tri)
        top = {}
        for p, t in zip(s.parts, s.tags):
            for i, n in zip(*np.unique(p.mat, return_counts=True)): top[t, i] = top.get((t, i), 0) + int(n)
        name = {m["id"]: n for n, m in s.mats.items()}; print("  most: " + ", ".join(f"{t or '-'}/{name[i]} {n}" for (t, i), n in sorted(top.items(), key=lambda x: -x[1])[:int(os.environ.get("TOP", 16))]))
        print("  by group: " + ", ".join(f"{k or '-'} {v}" for k, v in sorted(c.items(), key=lambda x: -x[1])))
    def save(s, out=OUT, name=None):
        os.makedirs(out, exist_ok=True); name = name or s.name; P, N, U, I, K, k = [], [], [], [], [], 0
        for p in s.parts: P.append(p.pos); N.append(p.nrm); U.append(p.uv); I.append(p.tri + k); K.append(p.mat); k += len(p.pos)
        P, N, U, I, K = (np.concatenate(a) for a in (P, N, U, I, K)); a, b, c = (P[I[:, j]] for j in range(3)); g = np.cross(b - a, c - a); ok = np.linalg.norm(g, axis=1) > 2e-13; I, K, g = I[ok], K[ok], g[ok]; bad = np.einsum("ij,ij->i", g, N[I].sum(1)) < 0
        used = np.zeros(len(P), bool); used[I] = True; new = np.cumsum(used) - 1; P, N, U, I = P[used], N[used], U[used], new[I]; assert np.isfinite(P).all() and np.isfinite(N).all() and np.isfinite(U).all(); assert abs(np.linalg.norm(N, axis=1) - 1).max() < 1e-3
        with open(f"{out}/{name}.rtm.part", "wb") as f:                             # others may be reading: the finished file takes the old one's place in one step
            f.write(b"RTM1"); np.array([len(P), len(I), 7], "<u4").tofile(f)
            for v, d in ((P, "<f4"), (N, "<f4"), (U, "<f4"), (I, "<u4"), (K, "<u4")): v.astype(d).tofile(f)
        n = np.bincount(K, minlength=len(s.mats)); nb_ = np.bincount(K[bad], minlength=len(s.mats)); lo, hi = P.min(0), P.max(0)
        json.dump(dict(title=s.title, **s.info, triangles=len(I), box=[lo.round(4).tolist(), hi.round(4).tolist()], materials={str(m["id"]): dict(name=q, **{a: b for a, b in m.items() if a != "id"}, triangles=int(n[m["id"]])) for q, m in s.mats.items()}, points=s.points, shots=s.shots, **s.extra, sources=s.sources), open(f"{out}/{name}.json.part", "w"), indent=1, ensure_ascii=False); [os.replace(f"{out}/{name}.{e}.part", f"{out}/{name}.{e}") for e in ("json", "rtm")]
        print(f"{name}: {len(I)} triangles, {len(P)} vertices, box {lo.round(3)} .. {hi.round(3)}, {bad.sum()} triangles against their normals"); print("  by material: " + ", ".join(f"{q} {n[m['id']]}" + (f" ({nb_[m['id']]} bad)" if nb_[m["id"]] else "") for q, m in sorted(s.mats.items(), key=lambda x: -n[x[1]["id"]]) if n[m["id"]])); s.report()

def check(p, name=""):
    """open edges and volume: a closed part facing out gives 0 and a positive number"""
    _, w = np.unique(np.round(p.pos * 1e6).astype(np.int64), axis=0, return_inverse=True); w = w.ravel(); t = w[p.tri]; t = t[(t[:, 0] != t[:, 1]) & (t[:, 1] != t[:, 2]) & (t[:, 0] != t[:, 2])]; e = np.concatenate([t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]]); n = w.max() + 1; k, r = e[:, 0] * n + e[:, 1], e[:, 1] * n + e[:, 0]
    q = p.pos[p.tri]; g = np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]); print(f"{name:14s} {len(p.tri):6d} tri, open edges {int((~np.isin(k, r)).sum())}, doubled {len(k) - len(np.unique(k))}, volume {np.einsum('ij,ij->', q[:, 0], np.cross(q[:, 1], q[:, 2])) / 6:.3e}, against normals {int((np.einsum('ij,ij->i', g, p.nrm[p.tri].sum(1)) < 0).sum())}")
