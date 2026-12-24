"""Building blocks for the spacecraft in tools/craft. Metres, right-handed, -y toward the Earth, x along the solar wings.
A Part is a closed mesh with normals and uv. Every hard edge gets a small bevel whose normals turn smoothly from one face to the
other: a real edge always has a bright line, and one strip of quads with turning normals draws it as well as a round edge would."""
import json, os
import mapbox_earcut
import numpy as np

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../assets/craft")
X, Y, Z = np.eye(3)


# ---- small vector help
def unit(v): v = np.asarray(v, float); return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-300)
def rot(axis, deg):
    a, t = unit(axis), np.radians(deg); K = np.array([[0, -a[2], a[1]], [a[2], 0, -a[0]], [-a[1], a[0], 0]])
    return np.eye(3) + np.sin(t) * K + (1 - np.cos(t)) * K @ K
def frame(z, x=None):
    """rotation whose third column is z; x: wished direction of the first column"""
    z = unit(z); x = np.asarray(x if x is not None else (Y if abs(z[1]) < .9 else X), float); x = unit(x - z * (x @ z)); return np.stack([x, np.cross(z, x), z], 1)
def T(p=(0, 0, 0), R=None, s=1.):
    M = np.eye(4); M[:3, :3] = (np.eye(3) if R is None else R) * s; M[:3, 3] = p; return M
def place(p, z=Z, x=None, s=1.): return T(p, frame(z, x), s)


class Part:
    def __init__(s, pos, nrm, tri, uv=None):
        s.pos, s.nrm, s.tri = np.asarray(pos, float).reshape(-1, 3), np.asarray(nrm, float).reshape(-1, 3), np.asarray(tri, np.int64).reshape(-1, 3)
        s.uv = np.zeros((len(s.pos), 2)) if uv is None else np.asarray(uv, float).reshape(-1, 2)
    def at(s, M):
        """copy moved by a 4x4 matrix, or one copy per matrix"""
        M = np.asarray(M, float).reshape(-1, 4, 4); n, m = len(s.pos), len(M); A = M[:, :3, :3]; C = np.linalg.inv(A).transpose(0, 2, 1)
        p = np.einsum("mij,nj->mni", A, s.pos) + M[:, None, :3, 3]; q = unit(np.einsum("mij,nj->mni", C, s.nrm))
        t = np.repeat(s.tri[None], m, 0); t[np.linalg.det(A) < 0] = s.tri[:, ::-1]; t += (np.arange(m) * n)[:, None, None]
        return Part(p, q, t, np.tile(s.uv, (m, 1)))
    def move(s, *p): return s.at(T(p))
    def __add__(s, o): return join([s, o])
    def map(s, f, eps=1e-6):
        """bend the part with a function of points; normals follow by finite differences"""
        a = frame_field(s.nrm); p = f(s.pos); u, v = (f(s.pos + eps * a[k]) - p for k in (0, 1)); return Part(p, unit(np.cross(u, v)), s.tri, s.uv)

def frame_field(n):
    h = np.where(np.abs(n[:, 1:2]) < .9, [[0., 1, 0]], [[1., 0, 0]]); u = unit(np.cross(h, n)); return u, np.cross(n, u)
def join(ps):
    ps = [p for p in ps if p is not None and len(p.tri)]; o = np.cumsum([0] + [len(p.pos) for p in ps])
    return Part(np.concatenate([p.pos for p in ps]), np.concatenate([p.nrm for p in ps]), np.concatenate([p.tri + k for p, k in zip(ps, o)]), np.concatenate([p.uv for p in ps]))


# ---- outlines: closed or open polylines in a plane, solid on the left, normals to the right
def outline(pts, r=0., n=3, closed=True, smooth=32.):
    """round the corners with radius r (one number or one per corner), n steps each. -> points, normals, edges (index pairs), mitre directions"""
    p = np.asarray(pts, float); m = len(p); r = np.broadcast_to(np.asarray(r, float), m); P, N, Mi, corner = [], [], [], []
    for i in range(m):
        if not closed and i in (0, m - 1):
            d = unit(p[1] - p[0]) if i == 0 else unit(p[-1] - p[-2]); q = np.array([d[1], -d[0]]); P.append(p[i]); N.append(q); Mi.append(q); corner.append(0); continue
        a, b = p[i] - p[i - 1], p[(i + 1) % m] - p[i]; la, lb = np.linalg.norm(a), np.linalg.norm(b); a, b = a / la, b / lb; na, nb = np.array([a[1], -a[0]]), np.array([b[1], -b[0]])
        th = np.arctan2(a[0] * b[1] - a[1] * b[0], a @ b)
        if r[i] > 0 and abs(th) > np.radians(3):
            t = min(r[i] * np.tan(abs(th) / 2), .49 * min(la, lb)); R = t / np.tan(abs(th) / 2); s = np.sign(th); c = p[i] - a * t - s * na * R
            for k in range(n + 1):
                f = th * k / n; q = np.array([na[0] * np.cos(f) - na[1] * np.sin(f), na[0] * np.sin(f) + na[1] * np.cos(f)]); P.append(c + s * R * q); N.append(q); Mi.append(q); corner.append(0)
        elif abs(th) < np.radians(smooth): q = unit(na + nb); P.append(p[i]); N.append(q); Mi.append((na + nb) / (1 + na @ nb)); corner.append(0)
        else:
            mi = (na + nb) / max(1 + na @ nb, .2)
            for q, c in ((na, 1), (nb, 0)): P.append(p[i]); N.append(q); Mi.append(mi); corner.append(c)
    P, N, Mi = np.array(P), np.array(N), np.array(Mi); k = len(P); E = [(i, (i + 1) % k) for i in range(k if closed else k - 1) if not corner[i]]
    return P, N, np.array(E), Mi

def rect(w, h, x=0., y=0.): return np.array([(x - w / 2, y - h / 2), (x + w / 2, y - h / 2), (x + w / 2, y + h / 2), (x - w / 2, y + h / 2)])
def circle(r, n=32, x=0., y=0., a0=0.): t = np.radians(a0) + np.arange(n) * 2 * np.pi / n; return np.stack([x + r * np.cos(t), y + r * np.sin(t)], 1)
def slot(l, w, n=8, x=0., y=0.):
    t = np.linspace(-np.pi / 2, np.pi / 2, n + 1); a = np.stack([np.cos(t), np.sin(t)], 1) * w / 2; return np.concatenate([a + (l / 2 - w / 2, 0), -a - (l / 2 - w / 2, 0)]) + (x, y)

def fill(loops):
    """triangles of a flat area: the first loop is the border, the others are holes. -> indices into the joined loops"""
    v = np.concatenate(loops); t = mapbox_earcut.triangulate_float64(v, np.cumsum([len(l) for l in loops]).astype(np.uint32)).reshape(-1, 3).astype(np.int64); a, b, c = v[t[:, 0]], v[t[:, 1]], v[t[:, 2]]
    s = (b[:, 0] - a[:, 0]) * (c[:, 1] - a[:, 1]) - (b[:, 1] - a[:, 1]) * (c[:, 0] - a[:, 0]); t[s < 0] = t[s < 0][:, ::-1]; return t[np.abs(s) > 1e-14]

def prism(border, h, bevel=.0005, holes=(), r=0., n=3, z=0., hr=0.):
    """plate from z to z + h with bevelled rims. border and holes: polygons (any direction); r, hr: rounding of their corners"""
    pos, nrm, uv, tri, k, caps = [], [], [], [], 0, []
    for i, b in enumerate([border, *holes]):
        b = np.asarray(b, float); area = .5 * np.sum(b[:, 0] * np.roll(b[:, 1], -1) - np.roll(b[:, 0], -1) * b[:, 1]); b = b if (area > 0) == (i == 0) else b[::-1]
        P, N, E, M = outline(b, r if i == 0 else hr, n); m = len(P); B = min(bevel, h * .45); I = P - M * B; L = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))])
        o = np.zeros(m)
        for q, zz, nn in ((I, z, np.stack([o, o, o - 1], 1)), (P, z + B, np.c_[N, o]), (P, z + h - B, np.c_[N, o]), (I, z + h, np.stack([o, o, o + 1], 1))): pos.append(np.c_[q, o + zz]); nrm.append(nn); uv.append(np.c_[L, o + zz])
        for j in range(3): a, b_ = E[:, 0] + k + j * m, E[:, 1] + k + j * m; tri += [np.stack([a, b_, b_ + m], 1), np.stack([a, b_ + m, a + m], 1)]
        _, keep = np.unique(np.round(I, 9), axis=0, return_index=True); keep.sort(); caps.append((I[keep], keep + k, m)); k += 4 * m
    t = fill([c[0] for c in caps]); lo = np.concatenate([c[1] for c in caps]); hi = np.concatenate([c[1] + 3 * c[2] for c in caps]); tri += [lo[t][:, ::-1], hi[t]]
    return Part(np.concatenate(pos), np.concatenate(nrm), np.concatenate(tri), np.concatenate(uv))
def box(sx, sy, sz, bevel=.0005, edge=None, n=2): return prism(rect(sx, sy), sz, bevel, r=bevel * 1.5 if edge is None else edge, n=n, z=-sz / 2)

def lathe(prof, seg=48, r=0., n=3, closed=False, a0=0., a1=360., smooth=32.):
    """turn a profile of (radius, z) around z. Going up on the outside gives normals pointing out; r rounds the corners"""
    P, N, E, _ = outline(prof, r, n, closed, smooth); full = abs(a1 - a0) >= 360; a = np.radians(np.linspace(a0, a1, seg + 1)); c, s = np.cos(a), np.sin(a); m = len(P)
    pos = np.stack([P[None, :, 0] * c[:, None], P[None, :, 0] * s[:, None], np.broadcast_to(P[None, :, 1], (seg + 1, m))], -1); nrm = np.stack([N[None, :, 0] * c[:, None], N[None, :, 0] * s[:, None], np.broadcast_to(N[None, :, 1], (seg + 1, m))], -1)
    if full: pos[-1] = pos[0]
    L = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(P, axis=0), axis=1))]); uv = np.stack(np.broadcast_arrays(a[:, None], L[None]), -1)
    i, j = np.arange(seg)[:, None] * m, np.arange(1, seg + 1)[:, None] * m; p, q = E[None, :, 0], E[None, :, 1]
    t = np.concatenate([np.stack([i + p, j + p, j + q], -1).reshape(-1, 3), np.stack([i + p, j + q, i + q], -1).reshape(-1, 3)])
    o = Part(pos, nrm, t, uv)
    if not full:                                       # close the two cut faces
        _, keep = np.unique(np.round(P, 9), axis=0, return_index=True); keep.sort(); f = fill([P[keep]])
        for k, sg in ((0, -1), (seg, 1)): q = pos[k][keep]; d = np.array([-np.sin(a[k]), np.cos(a[k]), 0]) * sg; o = o + Part(q, np.tile(d, (len(q), 1)), f if sg < 0 else f[:, ::-1])
    return clean(o)

def clean(p, eps=1e-15):
    a, b, c = (p.pos[p.tri[:, k]] for k in range(3)); keep = np.linalg.norm(np.cross(b - a, c - a), axis=1) > eps; return Part(p.pos, p.nrm, p.tri[keep], p.uv)


# ---- tubes and wires
def bend(pts, r, step=12.):
    """a polyline whose corners are bent with radius r (a pipe); step: degrees per piece"""
    p = np.asarray(pts, float); o = [p[0]]; r = np.broadcast_to(np.asarray(r, float), len(p))
    for i in range(1, len(p) - 1):
        a, b = p[i] - p[i - 1], p[i + 1] - p[i]; la, lb = np.linalg.norm(a), np.linalg.norm(b); a, b = a / la, b / lb; th = np.arccos(np.clip(a @ b, -1, 1))
        if th < .02: o.append(p[i]); continue
        t = min(r[i] * np.tan(th / 2), .49 * min(la, lb)); R = t / np.tan(th / 2); s = p[i] - a * t; q = unit(b - a * (a @ b)); k = max(2, int(np.ceil(np.degrees(th) / step)))
        o += [s + a * R * np.sin(f) + q * R * (1 - np.cos(f)) for f in np.linspace(0, th, k + 1)]
    return np.array(o + [p[-1]])

def curve(pts, n=8, closed=False):
    """smooth curve through the points (centripetal Catmull-Rom)"""
    p = np.asarray(pts, float); q = np.concatenate([p[-1:], p, p[:2]]) if closed else np.concatenate([2 * p[:1] - p[1:2], p, 2 * p[-1:] - p[-2:-1]]); o = []
    for i in range(1, len(q) - 2):
        a, b, c, d = q[i - 1:i + 3]; t = np.cumsum([0] + [max(np.linalg.norm(v - u), 1e-9) ** .5 for u, v in ((a, b), (b, c), (c, d))]); x = np.linspace(t[1], t[2], n, endpoint=False)[:, None]
        A = [(u * (t[j + 1] - x) + v * (x - t[j])) / (t[j + 1] - t[j]) for j, (u, v) in enumerate(((a, b), (b, c), (c, d)))]; B = [(A[j] * (t[j + 2] - x) + A[j + 1] * (x - t[j])) / (t[j + 2] - t[j]) for j in (0, 1)]; o.append((B[0] * (t[2] - x) + B[1] * (x - t[1])) / (t[2] - t[1]))
    return np.concatenate(o + ([] if closed else [p[-1:]]))

def frames(path, closed=False):
    """axes along a path that turn as little as possible. -> tangents, u, v"""
    p = np.asarray(path, float); d = unit(np.diff(p, axis=0, append=p[:1] if closed else p[-1:] * 2 - p[-2:-1])); t = unit(d + np.concatenate([d[-1:] if closed else d[:1], d[:-1]])); u = np.zeros_like(p); u[0] = frame(t[0])[:, 0]
    for i in range(1, len(p)): w = u[i - 1] - t[i] * (u[i - 1] @ t[i]); u[i] = w / np.linalg.norm(w)
    return t, u, np.cross(t, u)

def tube(path, r, seg=10, cap=True, closed=False, twist=None):
    """round bar along a path; r: radius, or one per point. Ends are flat with a small bevel"""
    p = np.asarray(path, float); n = len(p); r = np.broadcast_to(np.asarray(r, float), n).copy(); t, u, v = frames(p, closed)
    if closed:                                          # spread the leftover turn over the loop
        w = u[-1] - t[0] * (u[-1] @ t[0]); a = np.arctan2(np.cross(w, u[0]) @ t[0], w @ u[0]) * np.arange(n) / n; c, s = np.cos(a)[:, None], np.sin(a)[:, None]; u, v = u * c + v * s, v * c - u * s
    a = np.arange(seg + 1) * 2 * np.pi / seg; q = np.cos(a)[None, :, None] * u[:, None] + np.sin(a)[None, :, None] * v[:, None]; L = np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))])
    P, N, UV = [p[:, None] + q * r[:, None, None]], [q], [np.stack(np.broadcast_arrays(a[None] * r.mean(), L[:, None]), -1)]; rows = np.arange(n)[:, None] * (seg + 1); k = np.arange(seg)
    def quads(A, B): return [np.stack([A + k, A + k + 1, B + k + 1], -1).reshape(-1, 3), np.stack([A + k, B + k + 1, B + k], -1).reshape(-1, 3)]
    tri = quads(rows[:-1], rows[1:]) + (quads(rows[-1:], rows[:1]) if closed else []); m = n * (seg + 1)
    if cap and not closed:
        for i, sg in ((0, -1), (n - 1, 1)):
            b = r[i] * .18; ring = p[i] + q[i] * (r[i] - b) + t[i] * sg * b * .7; P.append(ring[None]); N.append(np.broadcast_to(t[i] * sg, (1, seg + 1, 3))); UV.append(np.zeros((1, seg + 1, 2))); e = i * (seg + 1); tri += quads(np.array([[e]]), np.array([[m]])) if sg > 0 else quads(np.array([[m]]), np.array([[e]]))
            f = np.stack([np.full(seg - 2, m), m + 1 + np.arange(seg - 2), m + 2 + np.arange(seg - 2)], 1); tri.append(f if sg > 0 else f[:, ::-1]); m += seg + 1
    return clean(Part(np.concatenate([x.reshape(-1, 3) for x in P]), np.concatenate([x.reshape(-1, 3) for x in N]), np.concatenate(tri), np.concatenate([x.reshape(-1, 2) for x in UV])))


# ---- fasteners: head on +z, seated at z = 0
def knob(poly, h, bevel, z=0., down=.0):
    """upright of a convex outline without a bottom, for small things that sit on a surface"""
    P, N, E, M = outline(poly, 0); m = len(P); o = np.zeros(m); I = P - M * bevel; pos = [np.c_[P, o + z - down], np.c_[P, o + z + h - bevel], np.c_[I, o + z + h]]; nrm = [np.c_[N, o], np.c_[N, o], np.stack([o, o, o + 1], 1)]; tri = []
    for j in (0, 1): a, b_ = E[:, 0] + j * m, E[:, 1] + j * m; tri += [np.stack([a, b_, b_ + m], 1), np.stack([a, b_ + m, a + m], 1)]
    _, keep = np.unique(np.round(I, 9), axis=0, return_index=True); keep.sort(); k = len(keep); tri.append(np.stack([np.full(k - 2, keep[0]), keep[1:-1], keep[2:]], 1) + 2 * m); return Part(np.concatenate(pos), np.concatenate(nrm), np.concatenate(tri))
def hexbolt(d=.004, washer=True, seg=12):
    """hexagon head on a washer; d: thread"""
    w = knob(circle(d * 1.08, seg), d * .16, d * .03, down=d * .06) if washer else None; return join([w, knob(circle(d * .98, 6), d * .66, d * .07, z=d * .16 if washer else 0., down=d * .02)])
def capscrew(d=.003, washer=True, seg=12):
    """round head with a hexagon socket"""
    z = d * .15 if washer else 0.; w = knob(circle(d * 1.05, seg), z, d * .03, down=d * .06) if washer else None; r, t, q = d * .86, z + d * .95, d * .46; b = d * .08
    c1, c2, c3, hx = circle(r, seg), circle(r - b, seg), None, circle(q, 6); side = lathe([(r, z - d * .02), (r, t - b), (r - b, t)], seg, smooth=0); f = fill([c2, hx[::-1]]); top = Part(np.c_[np.r_[c2, hx[::-1]], np.full(seg + 6, t)], np.tile(Z, (seg + 6, 1)), f); o = [w, side, top]; n = np.arange(6); k = (n + 1) % 6
    for i in range(6): e0, e1 = hx[i], hx[k[i]]; m = -unit(np.r_[(e0 + e1) / 2, 0]); o.append(Part([np.r_[e0, t], np.r_[e1, t], np.r_[e1, t - d * .5], np.r_[e0, t - d * .5]], np.tile(m, (4, 1)), [(0, 1, 2), (0, 2, 3)]))
    o.append(Part(np.c_[hx, np.full(6, t - d * .5)], np.tile(Z, (6, 1)), [(0, 1, 2), (0, 2, 3), (0, 3, 4), (0, 4, 5)])); return join(o)
def rivet(d=.0035, h=.35, seg=12, n=4): a = np.linspace(0, np.pi / 2, n + 1); return lathe([(0, -d * .05), (d * .5, -d * .05), *np.stack([d * .5 * np.cos(a), d * h * np.sin(a)], 1)], seg, smooth=60)
def slotscrew(d=.0045, h=.32, slotw=.15, depth=.55, below=.1, m=6, n=5):
    """domed head with a straight slot along x; d: width of the head. The dome is a grid of rows along the slot, and the slot is a lowered strip of it"""
    R, w = d / 2, d * slotw / 2; H = d * h; f = lambda x, y: H * np.maximum(1 - ((x * x + y * y) / R ** 2) ** 1.4, 0); g = np.sin(np.linspace(-1, 1, 2 * m + 1) * np.pi / 2); y = w + (R - w) * np.sin(np.linspace(0, 1, n + 1) * np.pi / 2); y[-1] = R; out = []
    row = lambda y: (np.sqrt(np.maximum(R * R - y * y, 0))[..., None] * g, np.broadcast_to(np.asarray(y)[..., None], np.shape(y) + (len(g),)))
    def skin(x, y, z): p = np.stack([x, y, z], -1); e = d * 1e-4; s = lambda q: np.maximum(1e-9, q); r2 = s((x * x + y * y) / R ** 2); k = H * 1.4 * r2 ** .4 * 2 / R ** 2; return p, unit(np.stack([x * k, y * k, np.ones_like(x)], -1))
    for sg in (1, -1): x, yy = row(sg * y); out.append(grid(*skin(x, yy, f(x, yy)), flip=sg < 0))
    x, _ = row(np.array(w)); top = f(x, w); low = np.minimum(top, H * (1 - depth)); fl = np.stack([np.stack([x, 0 * x + s_ * w, low], -1) for s_ in (-1, 1)]); out.append(grid(fl, np.broadcast_to(Z, fl.shape)))
    for sg in (1, -1): p = np.stack([np.stack([x, 0 * x + sg * w, q], -1) for q in (low, top)]); out.append(grid(p, np.broadcast_to([0, -sg, 0.], p.shape), flip=sg < 0))
    ys = np.r_[-y[::-1], y]; xs = np.sqrt(np.maximum(R * R - ys ** 2, 0)); rim = np.r_[np.c_[xs, ys], np.c_[-xs, ys][::-1][1:-1]]; k = len(rim); b = -d * below; q = unit(np.c_[rim, 0 * rim[:, 0]]); i = np.arange(k); j = (i + 1) % k
    out.append(Part(np.r_[np.c_[rim, 0 * i + b], np.c_[rim, 0. * i]], np.r_[q, q], np.r_[np.stack([i, j, j + k], 1), np.stack([i, j + k, i + k], 1)])); out.append(Part(np.c_[rim, 0 * i + b], np.tile(-Z, (k, 1)), fill([rim])[:, ::-1])); return clean(join(out))
def grid(p, q=None, uv=None, flip=False):
    """open sheet from a grid of points (rows, columns, 3); normal = columns x rows direction"""
    a, b = p.shape[:2]; i = (np.arange(a - 1)[:, None] * b + np.arange(b - 1)[None]).ravel(); t = np.concatenate([np.stack([i, i + 1, i + b + 1], 1), np.stack([i, i + b + 1, i + b], 1)]); t = t[:, ::-1] if flip else t
    if q is None: q = unit(np.cross(np.gradient(p, axis=1), np.gradient(p, axis=0))) * (-1 if flip else 1)
    return clean(Part(p, q, t, uv))
def rrect(a, b, c, n=6, sides=(8, 8)):
    """points of a rounded rectangle (half sizes a, b, corner radius c), counterclockwise from (a, -b + c), always the same number, so that several can be joined by loft()"""
    q = []
    for k, (cx, cy) in enumerate(((a - c, b - c), (-a + c, b - c), (-a + c, -b + c), (a - c, -b + c))):
        t = np.radians(90 * k + np.linspace(0, 90, n + 1)); p0 = np.array([(a, -b + c), (a - c, b), (-a, b - c), (-a + c, -b)][k]); arc = np.stack([cx + c * np.cos(t), cy + c * np.sin(t)], 1); m = sides[k % 2]; q += [p0 + (arc[0] - p0) * i / m for i in range(m)] + list(arc)[:-1]
    return np.array(q)
def loft(rows, closed=True, flip=False, uv=None, caps=(False, False)):
    """skin over rows of points (rows, columns, 3); normals are weighted by length, so flat parts stay flat and narrow rounding rows turn. Counterclockwise rows going up face outward"""
    p = np.asarray(rows, float); q = np.concatenate([p, p[:, :1]], 1) if closed else p; du = (np.roll(p, -1, 1) - np.roll(p, 1, 1)) if closed else np.gradient(p, axis=1); du = np.concatenate([du, du[:, :1]], 1) if closed else du
    dv = np.gradient(q, axis=0); n = np.cross(du, dv); L = np.linalg.norm(n, axis=-1, keepdims=True); n = np.where(L > 1e-16, n / np.maximum(L, 1e-16), 0); bad = L[..., 0] <= 1e-16
    if bad.any(): n[bad] = unit(np.broadcast_to(np.nanmean(np.where(bad[..., None], np.nan, n), axis=1, keepdims=True), n.shape))[bad]
    if uv is None: s = np.concatenate([np.zeros((1, q.shape[1])), np.cumsum(np.linalg.norm(np.diff(q, axis=0), axis=-1), 0)]); t = np.concatenate([np.zeros((q.shape[0], 1)), np.cumsum(np.linalg.norm(np.diff(q, axis=1), axis=-1), 1)], 1); uv = np.stack([t, s], -1)
    o = [grid(q, -n if flip else n, uv, flip)]
    for k, (row, sg) in enumerate(((p[0], -1), (p[-1], 1))):
        if caps[k]: c = row.mean(0); m = len(row); nn = unit(np.cross(row - c, np.roll(row, -1, 0) - c).sum(0)) * sg * (-1 if flip else 1); i = np.arange(m); f = np.stack([i, (i + 1) % m, 0 * i + m], 1); o.append(Part(np.r_[row, [c]], np.tile(nn, (m + 1, 1)), f if (sg > 0) != flip else f[:, ::-1]))
    return join(o)
def phillips(d=.0038, seg=20, depth=.45, taper=.0, below=0.):
    """flat countersunk head with a cross recess, d: head width; its top lies at z = -below"""
    R = d / 2; a, b = R * .62, R * .17; c = R * .30; star = []
    for k in range(4): R2 = rot(Z, 90 * k)[:2, :2]; star += [R2 @ (a, -b), R2 @ (a, b), R2 @ (c * .8, c * .8)]
    star = np.array(star); P, N, E, M = outline(circle(R, seg), 0, smooth=75.); rim = P * .955; dz = -d * .02
    pos = [np.c_[rim, 0 * rim[:, 0]], np.c_[P, 0 * P[:, 0] + dz], np.c_[P * .55, 0 * P[:, 0] - R * .9]]; k = seg; f = fill([rim, star[::-1]]); tri = [f]; v = np.concatenate([np.c_[rim, np.zeros(k)], np.c_[star[::-1], np.zeros(12)]]); o = [Part(v, np.tile(Z, (len(v), 1)), f)]
    i = np.arange(k); j = (i + 1) % k; n1, n2 = np.tile(Z, (k, 1)), unit(np.c_[P, 0 * P[:, 0] + R * .8]); o.append(Part(np.concatenate(pos[:2]), np.concatenate([n1, n2]), np.concatenate([np.stack([i + k, j + k, j], 1), np.stack([i + k, j, i], 1)])))
    n3 = unit(np.c_[P, 0 * P[:, 0] - R]); o.append(Part(np.concatenate(pos[1:]), np.concatenate([n3, n3]), np.concatenate([np.stack([i + k, j + k, j], 1), np.stack([i + k, j, i], 1)]))); o.append(Part(pos[2], np.tile(-Z, (k, 1)), np.stack([np.zeros(k - 2, int), i[2:], i[1:-1]], 1)))
    low = np.c_[star * .62, np.full(12, -d * depth)]; top = np.c_[star, np.zeros(12)]
    for m in range(12): q = (m + 1) % 12; w = np.array([top[m], top[q], low[q], low[m]]); nn = unit(np.cross(w[1] - w[0], w[3] - w[0])); o.append(Part(w, np.tile(nn, (4, 1)), [(0, 1, 2), (0, 2, 3)]))
    g = fill([star * .62]); o.append(Part(low, np.tile(Z, (12, 1)), g)); return clean(join(o)).move(0, 0, -below)


# ---- a craft: parts with materials, checked and written
class Craft:
    def __init__(s, name, title, **info): s.name, s.title, s.info, s.parts, s.mats, s.points, s.sources, s.extra = name, title, info, [], {}, {}, [], {}
    def mat(s, name, kind, color, rough=.5, metal=0, notes="", id=None): s.mats[name] = dict(id=len(s.mats) if id is None else id, kind=kind, color=[round(float(c), 4) for c in color], rough=rough, metal=metal, notes=notes); return name
    def add(s, part, mat, M=None):
        """mat: a material's name, or one id per triangle"""
        if part is None or not len(part.tri): return
        part = part if M is None else part.at(M); s.parts.append((part, mat)); return part
    def point(s, name, p): s.points[name] = [round(float(v), 5) for v in p]
    def source(s, url, author, licence, use=""): s.sources.append(dict(url=url, author=author, licence=licence, use=use))
    def save(s, out=OUT):
        os.makedirs(out, exist_ok=True); P, N, U, I, K, k = [], [], [], [], [], 0; stat = {}
        for p, m in s.parts:
            n = len(p.tri); ids = np.full(n, s.mats[m]["id"]) if isinstance(m, str) else np.asarray(m); a, b, c = (p.pos[p.tri[:, j]] for j in range(3)); g = np.cross(b - a, c - a); ok = np.linalg.norm(g, axis=1) > 2e-7 * np.max([np.linalg.norm(b - a, axis=1), np.linalg.norm(c - b, axis=1), np.linalg.norm(a - c, axis=1)], 0) + 1e-15      # no triangles without height (poles)
            P.append(p.pos); N.append(p.nrm); U.append(p.uv); I.append(p.tri[ok] + k); K.append(ids[ok]); k += len(p.pos)
            key = m if isinstance(m, str) else "ids"; bad = int((np.einsum("ij,ij->i", g[ok], p.nrm[p.tri[ok]].sum(1)) < 0).sum()); q = stat.setdefault(key, [0, 0]); q[0] += int(ok.sum()); q[1] += bad
        P, N, U, I, K = np.concatenate(P), np.concatenate(N), np.concatenate(U), np.concatenate(I), np.concatenate(K); used = np.zeros(len(P), bool); used[I] = True; new = np.cumsum(used) - 1; P, N, U, I = P[used], N[used], U[used], new[I]
        lost = np.where(np.abs(np.linalg.norm(N, axis=1) - 1) > 1e-3)[0]       # points where the surface shrinks to nothing (a pole) have no normal of their own
        if len(lost): g = np.cross(P[I[:, 1]] - P[I[:, 0]], P[I[:, 2]] - P[I[:, 0]]); m = np.zeros_like(N); [np.add.at(m, I[:, j], g) for j in range(3)]; N[lost] = unit(m[lost]); print(f"  {len(lost)} normals taken from the triangles around")
        g = np.cross(P[I[:, 1]] - P[I[:, 0]], P[I[:, 2]] - P[I[:, 0]]); odd = np.where(np.einsum("ij,ij->i", g, N[I].sum(1)) < 0)[0]      # tight bends where the smooth normals contradict a triangle: it gets corners of its own
        if len(odd): v = I[odd].ravel(); k = len(P); P, N, U = np.r_[P, P[v]], np.r_[N, np.repeat(unit(g[odd]), 3, 0)], np.r_[U, U[v]]; I[odd] = k + np.arange(3 * len(odd)).reshape(-1, 3); print(f"  {len(odd)} triangles got their own normals")
        assert np.isfinite(P).all() and np.isfinite(N).all() and np.isfinite(U).all(); assert abs(np.linalg.norm(N, axis=1) - 1).max() < 1e-3, "normals must have length 1"
        with open(f"{out}/{s.name}.rtm", "wb") as f:
            f.write(b"RTM1"); np.array([len(P), len(I), 7], "<u4").tofile(f)
            for a, d in ((P, "<f4"), (N, "<f4"), (U, "<f4"), (I, "<u4"), (K, "<u4")): a.astype(d).tofile(f)
        lo, hi = P.min(0), P.max(0); count = {k_: v[0] for k_, v in stat.items()}
        json.dump(dict(title=s.title, **s.info, triangles=len(I), box=[[round(float(v), 4) for v in lo], [round(float(v), 4) for v in hi]], materials={str(m["id"]): dict(name=n, **{q: v for q, v in m.items() if q != "id"}, triangles=count.get(n, 0)) for n, m in s.mats.items()}, points=s.points, **s.extra, sources=s.sources), open(f"{out}/{s.name}.json", "w"), indent=1, ensure_ascii=False)
        print(f"{s.name}: {len(I)} triangles, {len(P)} vertices, box {np.round(lo, 3)} .. {np.round(hi, 3)}")
        for n, (t, b) in sorted(stat.items(), key=lambda x: -x[1][0]): print(f"  {n:22s} {t:8d}" + (f"   {b} mended" if b else ""))


def check(part, name=""):
    """open edges and signed volume of a part, for tests: a closed part facing out gives 0 and a positive number"""
    _, w = np.unique(np.round(part.pos, 7), axis=0, return_inverse=True); w = w.ravel(); t = w[part.tri]; t = t[(t[:, 0] != t[:, 1]) & (t[:, 1] != t[:, 2]) & (t[:, 0] != t[:, 2])]
    e = np.concatenate([t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]]); k = e[:, 0] * (w.max() + 1) + e[:, 1]; r = e[:, 1] * (w.max() + 1) + e[:, 0]; u, c = np.unique(k, return_counts=True); opened = int((~np.isin(k, r)).sum()); p = part.pos[part.tri]
    vol = np.einsum("ij,ij->i", p[:, 0], np.cross(p[:, 1], p[:, 2])).sum() / 6; bad = int((np.einsum("ij,ij->i", np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]), part.nrm[part.tri].sum(1)) < 0).sum())
    print(f"{name:14s} {len(part.tri):6d} tri, {opened} open edges, {int((c > 1).sum())} doubled, volume {vol:.3e}, {bad} against their normals"); return opened
