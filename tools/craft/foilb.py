"""Insulation blankets. A blanket is a real sheet: cut a little too large, crumpled once (the creases stay), pulled flat, held by tape
at its rim and by buttons in between, lying on whatever is below it. It is solved flat in (u, v, w), w being the height above its
base, and only then laid on the body: planes, cylinders and cones unroll without stretching, so the folds stay true."""
import multiprocessing as mp
import numpy as np
import numba as nb
import fast_simplification
import shapely
import shapely.geometry as sg
from scipy.interpolate import LinearNDInterpolator, NearestNDInterpolator
from scipy.spatial import Delaunay, cKDTree
from kitb import Part, join, resample, shell, unit


# ---- the sheet's own mesh: evenly spaced points without a direction, so that folds may run anywhere
def rings(shape): return [np.asarray(r.coords)[:-1] for g in (shape.geoms if hasattr(shape, "geoms") else [shape]) for r in (g.exterior, *g.interiors)]
def sheet(shape, a, rng):
    B = np.concatenate([resample(r, a, True) for r in rings(shape)]); x0, y0, x1, y1 = shape.bounds; h = a * .866; ny, nx = int((y1 - y0) / h) + 2, int((x1 - x0) / a) + 2
    g = np.stack(np.meshgrid(np.arange(nx) * a, np.arange(ny) * h, indexing="xy"), -1); g[1::2, :, 0] += a / 2; g = g.reshape(-1, 2) + (x0, y0) + rng.uniform(-.24, .24, (nx * ny, 2)) * a; inner = shape.buffer(-a * .55); g = g[shapely.contains_xy(inner, g[:, 0], g[:, 1])] if not inner.is_empty else g[:0]
    p = np.concatenate([B, g]); t = Delaunay(p).simplices; c = p[t].mean(1); t = t[shapely.contains_xy(shape, c[:, 0], c[:, 1])]; q = p[t]; s = (q[:, 1, 0] - q[:, 0, 0]) * (q[:, 2, 1] - q[:, 0, 1]) - (q[:, 1, 1] - q[:, 0, 1]) * (q[:, 2, 0] - q[:, 0, 0]); t[s < 0] = t[s < 0][:, ::-1]; return p, t[np.abs(s) > a * a * 1e-3], len(B)
def links(t):
    """edges, and for every inner edge the two points across it"""
    e = np.concatenate([t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]]); o = np.concatenate([t[:, 2], t[:, 0], t[:, 1]]); k = np.sort(e, 1); i = np.lexsort((k[:, 1], k[:, 0])); k, o = k[i], o[i]; same = (k[1:] == k[:-1]).all(1); return np.unique(k, axis=0), np.stack([o[1:][same], o[:-1][same]], 1)

@nb.njit(cache=True, fastmath=True)
def _solve(x, w, ci, cj, L, ks, kc, steps, iters, damp, H, hx, hy, ha, top, poke, seed, grav):
    """position-based dynamics. ks: stiffness against stretching, kc: against shortening (foil buckles, it does not shrink; a crease is weaker)"""
    np.random.seed(seed); n, m = len(x), len(ci); v = np.zeros_like(x); old = x.copy(); ny, nx = H.shape
    for s in range(steps):
        fade = max(0., 1 - 1.6 * s / steps)
        for i in range(n):
            for k in range(3): old[i, k] = x[i, k]; x[i, k] += v[i, k] if w[i] > 0 else 0.
            if w[i] > 0: x[i, 2] += poke * fade * (np.random.random() - .5) - grav
        for it in range(iters):
            for q in range(m):
                i, j = ci[q], cj[q]; wi, wj = w[i], w[j]; ws = wi + wj
                if ws == 0: continue
                d0, d1, d2 = x[i, 0] - x[j, 0], x[i, 1] - x[j, 1], x[i, 2] - x[j, 2]; l = (d0 * d0 + d1 * d1 + d2 * d2) ** .5 + 1e-12; e = l - L[q]; c = e * (ks[q] if e > 0 else kc[q]) / (l * ws)
                x[i, 0] -= wi * c * d0; x[i, 1] -= wi * c * d1; x[i, 2] -= wi * c * d2; x[j, 0] += wj * c * d0; x[j, 1] += wj * c * d1; x[j, 2] += wj * c * d2
            for i in range(n):
                if w[i] == 0: continue
                fx, fy = (x[i, 0] - hx) / ha, (x[i, 1] - hy) / ha; a = min(max(int(fx), 0), nx - 2); b = min(max(int(fy), 0), ny - 2); fx, fy = min(max(fx - a, 0.), 1.), min(max(fy - b, 0.), 1.)
                g = (H[b, a] * (1 - fx) + H[b, a + 1] * fx) * (1 - fy) + (H[b + 1, a] * (1 - fx) + H[b + 1, a + 1] * fx) * fy
                if x[i, 2] < g: x[i, 2] = g
                elif x[i, 2] > g + top: x[i, 2] += .5 * (g + top - x[i, 2])
        for i in range(n):
            for k in range(3): v[i, k] = (x[i, k] - old[i, k]) * damp
    return x


class Foil:
    """shape: polygon in metres. a: edge of the final mesh. slack: how much too large the sheet is, one number, (along u, along v) or f(points, directions).
    tabs: (spacing, half width) of the tape that holds the rim, None: the whole rim is held, 0: loose. pins: geometry whose neighbourhood is held.
    uneven: how much the slack differs from place to place (0: nowhere), over patches of the size patchy. fine: how strongly the smallest folds are stirred.
    facet: size of the flat pieces between the creases; the creases are the borders of random cells, soft hinges that keep a fold; plate: stiffness of the pieces. bed: unevenness of what the sheet lies on, a part of the facet size.
    under: f(u, v) -> height of what lies below. crumple: how much further it was squeezed before. top: how far it may stand off."""
    def __init__(s, shape, a=.012, slack=.02, tabs=(.12, .012), pins=None, under=None, seed=0, crumple=.05, top=.06, levels=3, stiff=.12, keep=.45, steps=26, iters=22, skip=(), lift=0., uneven=.8, patchy=.35, fine=.12, facet=.18, plate=.5, bed=.016):
        rng = np.random.default_rng(seed); wave = [(rng.normal(0, 1 / patchy, 2), rng.uniform(0, 6.3), rng.uniform(.6, 1.)) for _ in range(9)]; loose = lambda p: np.exp(uneven * (sum(a * np.sin(p @ k * 2 + f) for k, f, a in wave) / 1.75 - .35 * uneven)); shape = shapely.make_valid(sg.Polygon(shape) if not hasattr(shape, "bounds") else shape); s.shape, s.a, prev = shape, a, None; x0, y0, x1, y1 = shape.bounds; ha = max(a * .7, max(x1 - x0, y1 - y0) / 900); gx, gy = np.arange(x0 - ha, x1 + 2 * ha, ha), np.arange(y0 - ha, y1 + 2 * ha, ha)
        n1 = int((x1 - x0) * (y1 - y0) / facet ** 2) + 4; site = np.c_[rng.uniform(x0, x1, n1), rng.uniform(y0, y1, n1)]; many = site[loose(site) > 1.15]; many = np.concatenate([many + rng.normal(0, facet * .3, many.shape) for _ in range(4)]) if len(many) else many; site = np.concatenate([site, many]); cells = cKDTree(site); s.H = np.zeros((len(gy), len(gx))) if under is None else np.asarray(under(*np.meshgrid(gx, gy)), float); s.hg = (gx[0], gy[0], ha); hold = []; mx, my = np.meshgrid(gx, gy); s.H = s.H + bed * max(facet, a * 6) * (1 + .5 * sum(np.sin((mx * k[0] + my * k[1]) * 2.2 * patchy / facet + q) * z for k, q, z in wave[:7]) / 2.2)
        for r in rings(shape):
            if tabs is None or tabs == 0: continue
            c = np.concatenate([r, r[:1]]); L = np.r_[0, np.cumsum(np.linalg.norm(np.diff(c, axis=0), axis=1))]; n = max(3, int(round(L[-1] / tabs[0]))); q = (np.arange(n) + rng.uniform(-.22, .22, n)) * L[-1] / n; hold += [(np.interp(z, L, c[:, 0], period=L[-1]), np.interp(z, L, c[:, 1], period=L[-1]), tabs[1] * rng.uniform(.8, 1.3)) for z in q]
        s.tabs = np.array([h for h in hold if not any(g.distance(sg.Point(h[:2])) < 1e-3 for g in skip)]).reshape(-1, 3)
        for l in range(levels - 1, -1, -1):
            al = a * 2 ** l; uv, t, nb_ = sheet(shape, al, rng); e, b = links(t); w = np.ones(len(uv)); x = np.c_[uv, s.height(uv) + rng.uniform(0, .25, len(uv)) * al * (1 if l == levels - 1 else fine) + lift]
            if tabs is None: w[:nb_] = 0
            elif len(s.tabs): D, i = cKDTree(s.tabs[:, :2]).query(uv[:nb_]); w[:nb_][D < np.maximum(s.tabs[i, 2], al * .55)] = 0
            if pins is not None:
                for g in (pins if isinstance(pins, (list, tuple)) else [pins]): w[shapely.distance(shapely.points(uv), g) < al * .6] = 0
            if prev is not None:
                q = np.c_[LinearNDInterpolator(prev[0], prev[1])(uv)]; bad = ~np.isfinite(q[:, 0]); q[bad] = NearestNDInterpolator(prev[0], prev[1])(uv[bad]) if bad.any() else 0; x = np.c_[uv, np.zeros(len(uv))] + q
            hold_ = w == 0; x[hold_] = np.c_[uv, s.height(uv)][hold_]
            d = uv[e[:, 1]] - uv[e[:, 0]]; L = np.linalg.norm(d, axis=1); f = s.over(slack, uv[e].mean(1), d) * loose(uv[e].mean(1)); db = uv[b[:, 1]] - uv[b[:, 0]]; Lb = np.linalg.norm(db, axis=1); fb = s.over(slack, uv[b].mean(1), db) * loose(uv[b].mean(1))
            warp = uv + .12 * facet * np.stack([np.sin(uv[:, 1] * 9 / facet + 1), np.sin(uv[:, 0] * 8 / facet + 2)], 1); cell = cells.query(warp)[1]; crease = cell[b[:, 0]] != cell[b[:, 1]]          # a hinge whose two sides lie in different pieces is a crease
            q = cKDTree(uv).query_pairs(al * 5.2, output_type="ndarray") if plate else np.zeros((0, 2), int); q = q[rng.random(len(q)) < .16]; q = q[cell[q[:, 0]] == cell[q[:, 1]]]; dq = uv[q[:, 1]] - uv[q[:, 0]]; q, dq = q[np.linalg.norm(dq, axis=1) > al * 2.6], dq[np.linalg.norm(dq, axis=1) > al * 2.6]; Lq = np.linalg.norm(dq, axis=1); fq = s.over(slack, uv[q].mean(1), dq) * loose(uv[q].mean(1))      # long ties keep a piece flat
            ci, cj = np.r_[e[:, 0], b[:, 0], q[:, 0]], np.r_[e[:, 1], b[:, 1], q[:, 1]]; o = rng.permutation(len(ci)); run = lambda x, g, kb, st, poke: _solve(x, w, ci[o], cj[o], np.r_[L * (1 + g * f), g_b * (1 + g * fb), Lq * (1 + g * fq)][o], np.r_[np.ones(len(e)), np.zeros(len(b) + len(q))][o], np.r_[np.ones(len(e)), kb, np.full(len(q), plate)][o], st, iters, .86, s.H, *s.hg, top, poke, int(rng.integers(1 << 30)), al * .002)
            g_b = np.where(crease, Lb * (1 - rng.uniform(0, .05, len(b)) * np.minimum(loose(uv[b].mean(1)), 1.5)), Lb); kb = np.where(crease, stiff * .25, np.minimum(stiff * 2.5, .9)); flat = g_b.copy()
            if crumple and l <= 1 or l == levels - 1:             # squeezed harder: where it folds now it keeps a crease
                x = run(x, 1 + crumple / max(np.mean(f), 1e-3), kb * .4, steps, al * .5 * (1 if l == levels - 1 else fine)); now = np.linalg.norm(x[b[:, 0]] - x[b[:, 1]], axis=1); g_b = np.where(now < Lb * .985, np.minimum(Lb + (now - Lb) * keep, flat), flat)
            x = run(x, 1., kb, steps, al * .06); prev = (uv, x - np.c_[uv, np.zeros(len(uv))])
        s.x, s.t, s.nb = x, t, nb_; s.free = w > 0
    @staticmethod
    def over(slack, p, d):
        if callable(slack): return np.asarray(slack(p, d), float)
        u, v = np.broadcast_to(np.asarray(slack, float), 2); q = d / np.maximum(np.linalg.norm(d, axis=1, keepdims=True), 1e-12); return np.sqrt((q[:, 0] * (1 + u)) ** 2 + (q[:, 1] * (1 + v)) ** 2) - 1
    def height(s, uv): return s._sample(uv[:, 0], uv[:, 1])
    def _sample(s, u, v):
        x0, y0, h = s.hg; H = s.H; fx, fy = (u - x0) / h, (v - y0) / h; a, b = np.clip(fx.astype(int), 0, H.shape[1] - 2), np.clip(fy.astype(int), 0, H.shape[0] - 2); fx, fy = np.clip(fx - a, 0, 1), np.clip(fy - b, 0, 1); return (H[b, a] * (1 - fx) + H[b, a + 1] * fx) * (1 - fy) + (H[b + 1, a] * (1 - fx) + H[b + 1, a + 1] * fx) * fy
    def thin(s, keep=.5):
        """fewer triangles where the sheet is flat"""
        if keep < 1: p, t = fast_simplification.simplify(s.x.astype(np.float32), s.t.astype(np.int32), 1 - keep, agg=4); s.x, s.t = p.astype(float), t.astype(np.int64)
        return s
    def part(s, base, mat=0, thick=.004, lip=.02, crease=38.):
        """lay the sheet on its base, base(u, v) -> points, normals. The rim turns down by thick and a little way back under: a blanket is a pad, not a skin"""
        P, N = base(s.x[:, 0], s.x[:, 1]); p = P + N * s.x[:, 2:]; way = -1 if _mirrored(base, s.x[len(s.x) // 2, :2]) else 1; o = [Part(p, s.t[:, ::way], s.x[:, :2]).shade(crease)]; e = np.concatenate([s.t[:, [0, 1]], s.t[:, [1, 2]], s.t[:, [2, 0]]]); n = len(s.x); k = e[:, 0] * n + e[:, 1]; r = e[~np.isin(k, e[:, 1] * n + e[:, 0])]
        if thick and len(r):
            i, inv = np.unique(r, return_inverse=True); inv = inv.reshape(-1, 2); d = s.x[r[:, 1], :2] - s.x[r[:, 0], :2]; q = np.zeros((len(i), 2)); g = unit(np.stack([-d[:, 1], d[:, 0]], 1)); np.add.at(q, inv[:, 0], g); np.add.at(q, inv[:, 1], g); q = unit(q); x = s.x[i]; L = [x + np.c_[q * 0, np.zeros(len(i))], x + np.c_[-q * thick * .3, np.full(len(i), -thick * .35)], x + np.c_[-q * thick * .2, np.full(len(i), -thick * .85)], x + np.c_[q * lip, np.full(len(i), -thick)]]; V = []
            for y in L: a, b = base(y[:, 0], y[:, 1]); V.append(a + b * y[:, 2:])
            m = len(i); t = np.concatenate([np.concatenate([np.stack([inv[:, 1] + j * m, inv[:, 0] + j * m, inv[:, 0] + j * m + m], 1), np.stack([inv[:, 1] + j * m, inv[:, 0] + j * m + m, inv[:, 1] + j * m + m], 1)]) for j in range(3)]); o.append(Part(np.concatenate(V), t[:, ::way], np.concatenate([y[:, :2] for y in L])).shade(crease + 20))
        s.done = o[0]; s.base = base; return Part(*(lambda j: (j.pos, j.tri, j.uv, j.nrm))(join(o)), mat)
    def on(s, uv, lift=.0005):
        """points on the finished blanket above (u, v), and its normals"""
        uv = np.asarray(uv, float); w = _heights(uv, s.x, s.t, *_bins(s.x, s.t, s.a * 2.5)); bad = ~np.isfinite(w); w[bad] = cKDTree(s.x[:, :2]).query(uv[bad])[1] if False else np.where(bad, s.height(uv), 0)[bad]; P, N = s.base(uv[:, 0], uv[:, 1]); return P + N * (w[:, None] + lift), N
    def tape(s, path, width=.025, mat=0, lift=.0006, step=None, smooth=1):
        """a strip of tape along a line in (u, v), pressed onto the folds"""
        c = resample(np.asarray(path, float), step or s.a); d = unit(np.gradient(c, axis=0)); q = np.stack([-d[:, 1], d[:, 0]], 1); k = max(3, int(width / (s.a * 1.4)) + 1); f = np.linspace(-.5, .5, k); g = c[:, None] + q[:, None] * (f * width)[None, :, None]; P, N = s.on(g.reshape(-1, 2), lift); h = np.sum((P - s.base(g[..., 0].ravel(), g[..., 1].ravel())[0]) * N, 1).reshape(len(c), k)
        for _ in range(smooth): h[1:-1] = np.maximum(h[1:-1], (h[:-2] + h[2:]) / 2); h[:, 1:-1] = np.maximum(h[:, 1:-1], (h[:, :-2] + h[:, 2:]) / 2)
        B, N = s.base(g[..., 0].ravel(), g[..., 1].ravel()); top = (B + N * h.reshape(-1, 1)).reshape(len(c), k, 3)
        o = shell(top[:, ::-1], (B + N * (h.reshape(-1, 1) - lift * 2.2)).reshape(len(c), k, 3)[:, ::-1]); o.uv[:] = np.tile(g[:, ::-1].reshape(-1, 2), (2, 1)); return Part(*(lambda j: (j.pos, j.tri, j.uv, j.nrm))(o.shade(40)), mat)
    def patch(s, uv, size, deg=0., mat=0, lift=.0008):
        """a square of tape or velcro"""
        c, q = np.cos(np.radians(deg)), np.sin(np.radians(deg)); w, h = np.broadcast_to(np.asarray(size, float), 2); d = np.array([c, q]) * w / 2; uv = np.asarray(uv, float); return s.tape([uv - d, uv + d], h, mat, lift, step=max(s.a * 1.1, w / 4), smooth=2)

def _mirrored(base, uv):
    """on a wall seen from inside, u and v turn the other way about the normal"""
    e = 1e-4; P, N = base(np.array([uv[0], uv[0] + e, uv[0]]), np.array([uv[1], uv[1], uv[1] + e])); return np.cross(P[1] - P[0], P[2] - P[0]) @ N[0] < 0
def _bins(x, t, h):
    p = x[t][:, :, :2]; lo = x[:, :2].min(0) - h; n = np.ceil((x[:, :2].max(0) - lo) / h).astype(int) + 2; a = ((p.min(1) - lo) / h).astype(int); b = ((p.max(1) - lo) / h).astype(int); c, k = _binfill(a, b, n[0], n[1]); return lo, h, n, c, k
@nb.njit(cache=True)
def _binfill(a, b, nx, ny):
    c = np.zeros(nx * ny + 1, np.int64)
    for i in range(len(a)):
        for y in range(a[i, 1], b[i, 1] + 1):
            for x in range(a[i, 0], b[i, 0] + 1): c[y * nx + x + 1] += 1
    c = np.cumsum(c); k = np.empty(c[-1], np.int64); f = c[:-1].copy()
    for i in range(len(a)):
        for y in range(a[i, 1], b[i, 1] + 1):
            for x in range(a[i, 0], b[i, 0] + 1): q = y * nx + x; k[f[q]] = i; f[q] += 1
    return c, k
@nb.njit(cache=True)
def _heights(uv, x, t, lo, h, n, c, k):
    out = np.full(len(uv), np.nan)
    for i in range(len(uv)):
        a, b = int((uv[i, 0] - lo[0]) / h), int((uv[i, 1] - lo[1]) / h)
        if a < 0 or b < 0 or a >= n[0] or b >= n[1]: continue
        for q in range(c[b * n[0] + a], c[b * n[0] + a + 1]):
            t0, t1, t2 = t[k[q], 0], t[k[q], 1], t[k[q], 2]; ax, ay, bx, by, cx, cy = x[t0, 0], x[t0, 1], x[t1, 0], x[t1, 1], x[t2, 0], x[t2, 1]; D = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax)
            if abs(D) < 1e-14: continue
            u = ((uv[i, 0] - ax) * (cy - ay) - (uv[i, 1] - ay) * (cx - ax)) / D; v = ((bx - ax) * (uv[i, 1] - ay) - (by - ay) * (uv[i, 0] - ax)) / D
            if u >= -1e-6 and v >= -1e-6 and u + v <= 1 + 1e-6:
                z = x[t0, 2] * (1 - u - v) + x[t1, 2] * u + x[t2, 2] * v
                if not (out[i] > z): out[i] = z
    return out


# ---- bases a blanket can lie on
def plane(o, u, v):
    o, u, v = (np.asarray(a, float) for a in (o, u, v)); n = unit(np.cross(u, v)); return lambda a, b: (o + a[:, None] * u + b[:, None] * v, np.broadcast_to(n, (len(a), 3)).copy())
def turned(prof, r0, a0=0., out=True, z=None):
    """round body: u = arc length at radius r0, v = the way along a profile [(radius, z), ...]"""
    p = np.asarray(prof, float); L = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
    def f(u, v):
        t = np.radians(a0) + u / r0; v = np.clip(v, 0, L[-1]) if len(p) > 1 else v; r, h = np.interp(v, L, p[:, 0]), np.interp(v, L, p[:, 1]); e = 1e-4; dr, dz = np.interp(np.minimum(v + e, L[-1]), L, p[:, 0]) - np.interp(np.maximum(v - e, 0), L, p[:, 0]), np.interp(np.minimum(v + e, L[-1]), L, p[:, 1]) - np.interp(np.maximum(v - e, 0), L, p[:, 1]); l = np.hypot(dr, dz) + 1e-15; s = 1 if out else -1
        return np.stack([r * np.cos(t), r * np.sin(t), h], 1), np.stack([np.cos(t) * dz / l, np.sin(t) * dz / l, -dr / l], 1) * s
    return f
def folded(o, u, v, path, r=.012):
    """a sheet bent over edges: path is a polyline (x along v, y along the normal of u, v) whose corners are rounded; u runs along the edges"""
    o, u, v = (np.asarray(a, float) for a in (o, u, v)); n = unit(np.cross(u, v)); from kitb import bends
    p = bends(np.c_[np.asarray(path, float), np.zeros(len(path))], r, 9.)[:, :2]; L = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]; d = unit(np.gradient(p, L, axis=0))
    def f(a, b): x, y = np.interp(b, L, p[:, 0]), np.interp(b, L, p[:, 1]); q = unit(np.stack([np.interp(b, L, d[:, 0]), np.interp(b, L, d[:, 1])], 1)); return o + a[:, None] * u + x[:, None] * v + y[:, None] * n, q[:, :1] * n - q[:, 1:] * v
    f.length = L[-1]; f.at = lambda i: L[np.argmin(np.abs(p - np.asarray(path[i], float)).sum(1))]; return f
def bumps(boxes, soft=.012):
    """what lies under a blanket: boxes (u, v, width, height, deg, how high), sides sloped a little"""
    def f(u, v):
        h = np.zeros_like(u)
        for x, y, w, l, deg, z in boxes: c, s = np.cos(np.radians(deg)), np.sin(np.radians(deg)); a, b = np.abs((u - x) * c + (v - y) * s) - w / 2, np.abs((v - y) * c - (u - x) * s) - l / 2; h = np.maximum(h, z * np.clip(1 - np.maximum(a, b) / soft, 0, 1))
        return h
    return f
def quad(p00, p10, p11, p01):
    """a four-cornered face, not quite flat perhaps; u and v in metres along its mean width and height. -> base, width, height"""
    q = [np.asarray(p, float) for p in (p00, p10, p11, p01)]; W, H = (np.linalg.norm(q[1] - q[0]) + np.linalg.norm(q[2] - q[3])) / 2, (np.linalg.norm(q[3] - q[0]) + np.linalg.norm(q[2] - q[1])) / 2
    def f(u, v): a, b = (u / W)[:, None], (v / H)[:, None]; P = (q[0] * (1 - a) + q[1] * a) * (1 - b) + (q[3] * (1 - a) + q[2] * a) * b; return P, unit(np.cross((q[1] - q[0]) * (1 - b) + (q[2] - q[3]) * b, (q[3] - q[0]) * (1 - a) + (q[2] - q[1]) * a))
    return f, W, H


# ---- whole blankets, several at a time
class Jobs:
    """blankets are slow: collect them as functions that return parts, then run them side by side"""
    def __init__(s): s.f = []
    def add(s, f, *a, **k): s.f.append((f, a, k))
    def run(s, craft, n=8, tag="blankets"):
        global _todo; _todo = s.f
        with mp.get_context("fork").Pool(n) as p:
            for o in p.imap(_one, range(len(s.f)), chunksize=1): craft.add(o, tag=tag)
        s.f = []
def _one(i): f, a, k = _todo[i]; return f(*a, **k)

def pulled(tabs, more=.03):
    """a sheet held at points and pulled between them: too wide across the pull, not along it, so its folds run out from the points"""
    q = np.asarray(tabs, float)
    def f(p, d): w = p[:, None] - q[None]; i = np.linalg.norm(w, axis=2).argmin(1); e = w[np.arange(len(p)), i]; e = e / (np.linalg.norm(e, axis=1, keepdims=True) + 1e-9); d = d / (np.linalg.norm(d, axis=1, keepdims=True) + 1e-12); return np.sqrt((d * e).sum(1) ** 2 + ((d[:, 0] * e[:, 1] - d[:, 1] * e[:, 0]) * (1 + more)) ** 2) - 1
    return f
THIN = 1.                                                        # a craft over its budget thins all its blankets with this
def blanket(base, shape, mat, a=.014, thin=.45, tape=None, tapes=(), strips=(), patches=(), thick=.004, seed=0, crease=38., **k):
    """one finished blanket. tape: material of all strips; tapes: (path, width); strips: (path, every, length, width) short pieces across a seam; patches: (u, v, size, deg, material)"""
    f = Foil(shape, a, seed=seed, **k).thin(thin * THIN); o = [f.part(base, mat, thick, crease=crease)]; rng = np.random.default_rng(seed + 1000)
    for p, w in tapes: o.append(f.tape(p, w, tape))
    for p, every, l, w in strips:
        p = np.asarray(p, float); L = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
        for q in np.arange(every * rng.uniform(.3, .7), L[-1], every):
            q += rng.normal(0, every * .05); c = np.array([np.interp(q, L, p[:, 0]), np.interp(q, L, p[:, 1])]); d = unit(np.array([np.interp(q + 1e-3, L, p[:, 0]), np.interp(q + 1e-3, L, p[:, 1])]) - np.array([np.interp(q - 1e-3, L, p[:, 0]), np.interp(q - 1e-3, L, p[:, 1])])); o.append(f.patch(c + rng.normal(0, .003, 2), (l * rng.uniform(.8, 1.15), w), np.degrees(np.arctan2(d[1], d[0])) + 90 + rng.normal(0, 4), tape))
    for u, v, size, deg, m in patches: o.append(f.patch((u, v), size, deg, m))
    return join(o)
