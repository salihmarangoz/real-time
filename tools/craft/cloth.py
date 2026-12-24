"""Blankets: a sheet with more material than its seat needs, held down at seams and buttons, finds its own folds.
Position based dynamics on a grid. The seat is given per grid point by a place and a normal; the sheet may only lift off it."""
import numba as nb
import numpy as np
from scipy.interpolate import LinearNDInterpolator
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components      # scraps that a cut leaves behind are dropped
from scipy.ndimage import distance_transform_edt
from scipy.spatial import Delaunay
from kit import *

@nb.njit(fastmath=True, parallel=True, cache=True)
def _solve(x, w, b, n, lo, hi, ru, rv, rd, re, bu, bv, bend, shear, steps, push, damp):
    R, C = x.shape[:2]; v = np.zeros_like(x)
    def link(i, j, k, l, rest, s):
        a = w[i, j] + w[k, l]
        if a == 0: return
        d0, d1, d2 = x[k, l, 0] - x[i, j, 0], x[k, l, 1] - x[i, j, 1], x[k, l, 2] - x[i, j, 2]; L = np.sqrt(d0 * d0 + d1 * d1 + d2 * d2) + 1e-12; f = s * (L - rest) / (L * a); p, q = f * w[i, j], f * w[k, l]
        x[i, j, 0] += d0 * p; x[i, j, 1] += d1 * p; x[i, j, 2] += d2 * p; x[k, l, 0] -= d0 * q; x[k, l, 1] -= d1 * q; x[k, l, 2] -= d2 * q
    for step in range(steps):
        old = x.copy(); f = push * (1 - step / steps)
        for i in nb.prange(R):
            for j in range(C):
                if w[i, j] > 0:
                    for c in range(3): x[i, j, c] += v[i, j, c] * damp + n[i, j, c] * f
        for it in range(6):
            for col in range(2):
                for i in nb.prange(R):
                    for j in range(col, C - 1, 2): link(i, j, i, j + 1, ru[i, j], 1.)
                for k in nb.prange((R - 1 - col + 1) // 2):
                    i = 2 * k + col
                    for j in range(C): link(i, j, i + 1, j, rv[i, j], 1.)
                for k in nb.prange((R - 1 - col + 1) // 2):
                    i = 2 * k + col
                    for j in range(C - 1): link(i, j, i + 1, j + 1, rd[i, j], shear)
                    for j in range(C - 1): link(i, j + 1, i + 1, j, re[i, j], shear)
            for col in range(4):                              # stiffness: the length over two cells
                for i in nb.prange(R):
                    for j in range(col, C - 2, 4): link(i, j, i, j + 2, bu[i, j], bend)
                for k in nb.prange((R - 2 - col + 3) // 4):
                    i = 4 * k + col
                    for j in range(C): link(i, j, i + 2, j, bv[i, j], bend)
            for i in nb.prange(R):
                for j in range(C):
                    if w[i, j] > 0:
                        d = (x[i, j, 0] - b[i, j, 0]) * n[i, j, 0] + (x[i, j, 1] - b[i, j, 1]) * n[i, j, 1] + (x[i, j, 2] - b[i, j, 2]) * n[i, j, 2]; e = min(max(d, lo[i, j]), hi[i, j]) - d
                        if e != 0:
                            for c in range(3): x[i, j, c] += n[i, j, c] * e
        for i in nb.prange(R):
            for j in range(C):
                for c in range(3): v[i, j, c] = x[i, j, c] - old[i, j, c]
    return x

def smooth_noise(shape, cells, rng):
    """noise with about `cells` waves over the longer side"""
    f = np.fft.rfft2(rng.normal(size=shape)); k = np.hypot(np.fft.fftfreq(shape[0])[:, None] * max(shape), np.fft.rfftfreq(shape[1])[None] * max(shape)); q = np.fft.irfft2(f * np.exp(-(k / cells) ** 2), shape); return q / max(q.std(), 1e-12)

def facets(P, spacing, rng, jitter=.5):
    """a crumpled sheet: flat pieces between sharp creases. P: (rows, columns, 2) places in metres -> height, about one unit high"""
    lo, hi = P.reshape(-1, 2).min(0) - spacing * 2, P.reshape(-1, 2).max(0) + spacing * 2; k = max(12, int(np.prod(hi - lo) / spacing ** 2)); q = rng.uniform(lo, hi, (k, 2)); h = np.clip(rng.normal(size=k), -1.3, 1.3); f = LinearNDInterpolator(Delaunay(q), h, 0.)(P.reshape(-1, 2)).reshape(P.shape[:2]); return f - f.mean()

def drape(base, normal, pin=None, excess=.02, thick=.004, lift=.05, bend=.3, shear=.5, steps=260, seed=0, creases=((.16, .012), (.055, .0028)), uneven=.5, push=None, margin=.035, waves=9, along=(1, 1)):
    """base, normal: (rows, columns, 3) the seat and its direction. pin: 0 free, 1 held at `thick`, 2 held on the seat. excess: how much longer the sheet is than its seat; creases: (distance, height) of sharp folds the sheet
    brings along from handling: they are part of its rest shape; along: scale of the pattern over columns and rows, below 1 makes long folds. -> positions of the sheet"""
    rng = np.random.default_rng(seed); b, n = np.asarray(base, float), unit(normal); R, C = b.shape[:2]; pin = np.zeros((R, C), int) if pin is None else np.asarray(pin, int); w = (pin == 0).astype(float); g = lambda a, c: np.linalg.norm(a - c, axis=-1); s = np.s_
    cu, cv = g(b[:, 1:], b[:, :-1]).mean(), g(b[1:], b[:-1]).mean(); far = distance_transform_edt(pin == 0, sampling=(cv, cu)); soft = np.clip(far / margin, 0, 1); soft = soft * soft * (3 - 2 * soft); more = 1 + excess * soft * np.maximum(1 + uneven * smooth_noise((R, C), waves, rng), .1); m = lambda a, c: (more[a] + more[c]) / 2
    P = np.stack(np.meshgrid(np.arange(C) * cu * along[0], np.arange(R) * cv * along[1]), -1); h = sum((amp * facets(P, sp, rng) for sp, amp in creases), np.zeros((R, C))); h = (h - min(h.min(), 0)) * soft; q = b + n * (thick * np.where(pin == 2, 0, 1) + h)[..., None]
    ru, rv = g(q[:, 1:], q[:, :-1]) * m(s[:, 1:], s[:, :-1]), g(q[1:], q[:-1]) * m(s[1:], s[:-1]); rd, re = g(q[1:, 1:], q[:-1, :-1]) * m(s[1:, 1:], s[:-1, :-1]), g(q[1:, :-1], q[:-1, 1:]) * m(s[1:, :-1], s[:-1, 1:]); bu, bv = g(q[:, 2:], q[:, :-2]) * m(s[:, 2:], s[:, :-2]), g(q[2:], q[:-2]) * m(s[2:], s[:-2])
    x = q + n * (np.abs(smooth_noise((R, C), max(R, C) / 7, rng)) * cu * .15 * (pin == 0))[..., None]; lo = np.full((R, C), thick * .6); hi = np.full((R, C), lift); return _solve(x, w, b, n, lo, hi, ru, rv, rd, re, bu, bv, bend, shear, steps, cu * .006 if push is None else push, .9)

def crisp(x, n, pin, seed=0, creases=((.07, .0035), (.028, .0013)), margin=.03, along=(1, 1)):
    """sharp small creases on top of the simulated folds, none where the sheet is held"""
    R, C = x.shape[:2]; cu, cv = np.linalg.norm(x[:, 1:] - x[:, :-1], axis=-1).mean(), np.linalg.norm(x[1:] - x[:-1], axis=-1).mean(); P = np.stack(np.meshgrid(np.arange(C) * cu * along[0], np.arange(R) * cv * along[1]), -1); g = np.random.default_rng(seed); w = np.clip(distance_transform_edt(pin == 0, sampling=(cv, cu)) / margin, 0, 1); return unfold(x + n * (w * sum(h * facets(P, s, g) for s, h in creases))[..., None], n)
def facet(x, pin, spacing=.05, amount=.7, seed=0, margin=.03, step=None):
    """metal foil doesn't wave like cloth: between a random set of its own points the sheet becomes flat, with straight sharp creases. amount: 0 as simulated .. 1 all flat"""
    R, C = x.shape[:2]; cu, cv = step or (np.linalg.norm(x[:, 1:] - x[:, :-1], axis=-1).mean(), np.linalg.norm(x[1:] - x[:-1], axis=-1).mean()); g = np.random.default_rng(seed); far = distance_transform_edt(pin == 0, sampling=(cv, cu)); k = int(R * C * cu * cv / spacing ** 2); i, j = g.integers(0, R, k), g.integers(0, C, k); b = np.argwhere(pin > 0); b = b[g.permutation(len(b))[:k * 2]]; e = [(a, c) for a in (0, R - 1) for c in (0, C - 1)]
    q = np.unique(np.r_[np.c_[i, j], b, e], axis=0); I, J = np.mgrid[0:R, 0:C]; f = LinearNDInterpolator(Delaunay(q * [cv, cu] + g.normal(0, 1e-6, q.shape)), x[q[:, 0], q[:, 1]])(np.c_[I.ravel() * cv, J.ravel() * cu]).reshape(x.shape); f = np.where(np.isfinite(f), f, x); w = amount * np.clip(far / margin, 0, 1)[..., None]; return x * (1 - w) + f * w
def flatten(x, n, pin, flat, fine, seed, along=(1, 1), step=None):
    """what the simulation leaves out: flat pieces of falling size and small sharp creases"""
    for i, (a, b) in enumerate(flat): x = facet(x, pin, a, b, seed + 7 + i, step=step)
    return crisp(x, n, pin, seed + 1, fine, along=along)
def unfold(x, n, rounds=30):
    """no cell of the sheet may lie face down: such places are smoothed until they lie right again"""
    x = x.copy()
    for _ in range(rounds):
        a, b = x[1:, 1:] - x[:-1, :-1], x[:-1, 1:] - x[1:, :-1]; m = np.cross(a, b); m = m / np.maximum(np.linalg.norm(m, axis=-1, keepdims=True), 1e-15); d = (m * n[:-1, :-1]).sum(-1); d = d * np.sign(np.median(d)); bad = d < .12
        if not bad.any(): break
        w = np.zeros(x.shape[:2], bool); w[:-1, :-1] |= bad; w[1:, 1:] |= bad; w[1:, :-1] |= bad; w[:-1, 1:] |= bad; w[[0, -1]] = False; w[:, [0, -1]] = False; q = x.copy(); q[1:-1, 1:-1] = (x[:-2, 1:-1] + x[2:, 1:-1] + x[1:-1, :-2] + x[1:-1, 2:]) / 4; x[w] = q[w]
    return x
def thin(p, keep=.5):
    """fewer triangles where the sheet is flat; normals and uv come from the nearest old point"""
    import fast_simplification as fs; from scipy.spatial import cKDTree
    v, t = fs.simplify(p.pos.astype(np.float32), p.tri.astype(np.int32), 1 - keep, agg=3); j = cKDTree(p.pos).query(v)[1]; o = Part(v, p.nrm[j], t, p.uv[j]); g = np.cross(v[t[:, 1]] - v[t[:, 0]], v[t[:, 2]] - v[t[:, 0]]); bad = np.einsum("ij,ij->i", g, o.nrm[t].sum(1)) < 0; return clean(Part(o.pos, o.nrm, o.tri[~bad] if bad.mean() < .01 else o.tri, o.uv), 1e-12)
def creased(P, tri, uv, inset=(.0006, .0020), sharp=17., rng=None, down=None):
    """foil as pieces between creases: every triangle of a coarse mesh is pulled in a little from its edges. Where two of them meet at less than `sharp` degrees the surface stays round (they share their normals),
    elsewhere each side keeps its own normal, and the narrow strip between them is the crease, where the normal turns.
    down: vector from a point to the back of the foil; open edges then get a rim. The mesh stays connected and closed except at its rim"""
    rng = rng or np.random.default_rng(0); t = np.asarray(tri); F = len(t); p = P[t]; e = unit(np.roll(p, -1, 1) - p); g = np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]); area = np.linalg.norm(g, axis=1); per = np.linalg.norm(np.roll(p, -1, 1) - p, axis=2).sum(1); nf = unit(g)
    d = np.minimum(rng.uniform(*inset, F), .30 * area / per); back = -np.roll(e, 1, 1); s = np.maximum(np.linalg.norm(np.cross(e, back), axis=2), .05); q = p + (e + back) * (d[:, None] / s)[..., None]; 
    U = uv[t]; A = np.stack([p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]], 2); w = np.einsum("fij,fkj->fki", np.linalg.pinv(A), q - p[:, :1]); U = U[:, :1] + w[..., :1] * (U[:, 1] - U[:, 0])[:, None] + w[..., 1:] * (U[:, 2] - U[:, 0])[:, None]
    M = len(P); a, b = t.ravel(), np.roll(t, -1, 1).ravel(); key = a * M + b; o = np.argsort(key); find = lambda k: (lambda i: np.where(key[o[np.minimum(i, len(o) - 1)]] == k, o[np.minimum(i, len(o) - 1)], -1))(np.searchsorted(key[o], k)); c = np.arange(3 * F); after = lambda i: i - i % 3 + (i + 1) % 3; twin = find(b * M + a); T_ = [np.arange(3 * F).reshape(-1, 3)]
    k = c[(twin >= 0) & (a < b)]; m = twin[k]; T_ += [np.stack([k, after(m), m], 1), np.stack([k, m, after(k)], 1)]                                        # strips along the edges: a, b on this side, b, a on the other
    nxt = find(a * M + t[:, [2, 0, 1]].ravel()); start = np.full(M, 3 * F); np.minimum.at(start, a, c); lone = c[twin < 0]; start[a[lone]] = lone; f_ = c // 3; soft = c[(nxt >= 0)]; soft = soft[np.einsum("ij,ij->i", nf[f_[soft]], nf[f_[nxt[soft]]]) > np.cos(np.radians(sharp))]; lab = c.copy()
    while True:                                               # corners round a point that belong to one smooth piece get one label
        m_ = np.minimum(lab[soft], lab[nxt[soft]]); l2 = lab.copy(); np.minimum.at(l2, soft, m_); np.minimum.at(l2, nxt[soft], m_)
        if (l2 == lab).all(): break
        lab = l2
    ns = np.zeros((3 * F, 3)); np.add.at(ns, lab, g[f_]); N = unit(ns)[lab]; ok = (nxt >= 0) & (c != start[a]) & (nxt != start[a]); T_.append(np.stack([start[a][ok], c[ok], nxt[ok]], 1)); V, NN, UV = q.reshape(-1, 3), N, U.reshape(-1, 2); out = [Part(V, NN, np.concatenate(T_), UV)]
    if down is not None: i, j = lone, after(lone); h = np.broadcast_to(down, P.shape); r = np.stack([V[j], V[i], V[i] + h[a[i]], V[j] + h[t.ravel()[j]]], 1); m = unit(np.cross(r[:, 1] - r[:, 0], r[:, 2] - r[:, 0])); z = np.arange(len(r))[:, None] * 4; out.append(Part(r.reshape(-1, 3), np.repeat(m, 4, 0), np.concatenate([z + [0, 1, 2], z + [0, 2, 3]]), np.stack([UV[j], UV[i], UV[i], UV[j]], 1).reshape(-1, 2)))
    o = clean(join(out), 1e-13); v = o.pos[o.tri]; bad = np.einsum("ij,ij->i", np.cross(v[:, 1] - v[:, 0], v[:, 2] - v[:, 0]), o.nrm[o.tri].sum(1)) < 0; o.tri[bad] = o.tri[bad][:, ::-1]; return o      # slivers in tight folds
def foil(x, n, pin, uv, spacing=.036, seed=0, cells=None, depth=.004, vary=.5, step=None, near=2., must=None, dens=None, **k):
    """a simulated sheet (grid) as creased foil: points are picked at random, closer together near studs and edges, and joined to flat pieces. cells: which cells of the grid exist; dens: true width of a grid column at every point, 1 = full: where a grid runs together, fewer points"""
    R, C = x.shape[:2]; g = np.random.default_rng(seed); cu, cv = step or (np.linalg.norm(x[:, 1:] - x[:, :-1], axis=-1).mean(), np.linalg.norm(x[1:] - x[:-1], axis=-1).mean()); cells = np.ones((R - 1, C - 1), bool) if cells is None else cells; far = distance_transform_edt(pin == 0, sampling=(cv, cu)); there = np.zeros((R, C), bool); full = np.ones((R, C), bool)
    for i in (0, 1):
        for j in (0, 1): there[i:R - 1 + i, j:C - 1 + j] |= cells; full[i:R - 1 + i, j:C - 1 + j] &= cells
    full[[0, -1]] = False; full[:, [0, -1]] = False; rim = there & ~full; d = np.exp(vary * smooth_noise((R, C), max(2, max(R * cv, C * cu) / spacing / 5), g)) * (1 + near * np.exp(-far / spacing)) * full * (1 if dens is None else dens ** 1.5); k_ = int(full.sum() * cu * cv / spacing ** 2); order = g.choice(R * C, min(int(k_ * 2.2), int((d > 0).sum())), replace=False, p=(d / d.sum()).ravel())
    ij = np.c_[order // C, order % C]; free = np.zeros((R, C), int); r0 = spacing * .62 / np.sqrt(np.clip(d / np.median(d[full]), .4 if dens is None else .02, 6)); pick = []      # keep a distance that follows the density
    grid_ = {}; cell = spacing
    for i, j in ij:
        y, z, r = i * cv, j * cu, r0[i, j]; a, b = int(y / cell), int(z / cell)
        if all((y - q[0]) ** 2 + (z - q[1]) ** 2 > r * r for m in (-1, 0, 1) for l in (-1, 0, 1) for q in grid_.get((a + m, b + l), ())): grid_.setdefault((a, b), []).append((y, z)); pick.append((i, j))
    pick += [(int(a), int(b)) for a, b in (must if must is not None else ())]; e = np.argwhere(rim); every = max(1, int(round(spacing * .55 / max(cu, cv)))); turn = np.zeros((R, C), bool); q = rim.astype(int); pad = np.pad(q, 1); turn = rim & ~((pad[1:-1, :-2] & pad[1:-1, 2:]) | (pad[:-2, 1:-1] & pad[2:, 1:-1])).astype(bool); every = every if dens is None else np.maximum(1, np.round(every / np.maximum(dens[e[:, 0], e[:, 1]], .05))).astype(int); e = e[((e.sum(1) % every) == 0) | turn[e[:, 0], e[:, 1]]]
    q = np.unique(np.r_[np.array(pick), e], axis=0); at = q * [cv, cu]; D = Delaunay(at + g.normal(0, 1e-7, at.shape) * 0).simplices; mid = at[D].mean(1); I, J = np.minimum((mid[:, 0] / cv).astype(int), R - 2), np.minimum((mid[:, 1] / cu).astype(int), C - 2); D = D[cells[I, J]]; m_ = coo_matrix((np.ones(3 * len(D)), (np.repeat(np.arange(len(D)), 3), D.ravel())), shape=(len(D), len(q))).tocsr(); lab = connected_components(m_ @ m_.T)[1]; k_ = np.bincount(lab); D = D[k_[lab] >= min(40, k_.max())]; P = x[q[:, 0], q[:, 1]]; nn = np.broadcast_to(n, x.shape)[q[:, 0], q[:, 1]]; f = np.cross(P[D[:, 1]] - P[D[:, 0]], P[D[:, 2]] - P[D[:, 0]]); D = D if (f * nn[D[:, 0]]).sum() > 0 else D[:, ::-1]
    return creased(P, D, np.asarray(uv)[q[:, 0], q[:, 1]], rng=g, down=-nn * depth if depth else None, **k)
def sheet(x, n, uv=None):
    """grid of points -> part whose normals look along n"""
    p = np.asarray(x); du, dv = np.gradient(p, axis=1), np.gradient(p, axis=0); q = unit(np.cross(du, dv)); flip = (q * n).sum() < 0; return grid(p, -q if flip else q, uv, flip)
def sample(x, s, t):
    """points on the sheet at grid coordinates s (row), t (column)"""
    R, C = x.shape[:2]; s, t = np.clip(s, 0, R - 1.001), np.clip(t, 0, C - 1.001); i, j = s.astype(int), t.astype(int); a, c = (s - i)[..., None], (t - j)[..., None]; return (x[i, j] * (1 - a) + x[i + 1, j] * a) * (1 - c) + (x[i, j + 1] * (1 - a) + x[i + 1, j + 1] * a) * c
def tape(x, n, a, b, width, off=.0004, across=5, step=1., rng=None, ends=True):
    """strip of tape laid on the sheet from grid place a to b (row, column); width in metres"""
    a, b = np.array(a, float), np.array(b, float); cell = np.linalg.norm(x[1:] - x[:-1], axis=-1).mean(), np.linalg.norm(x[:, 1:] - x[:, :-1], axis=-1).mean(); d = (b - a) * cell; L = np.linalg.norm(d); d /= L; k = max(4, int(L / np.mean(cell) / step)); q = np.array([-d[1], d[0]]); u = np.linspace(0, 1, k); v = np.linspace(-.5, .5, across) * width
    if rng is not None: a = a + 0
    jag = np.zeros((k, across)); 
    if rng is not None: jag[0], jag[-1] = rng.normal(0, .06 * width, across), rng.normal(0, .06 * width, across)
    S = (a[0] + (b[0] - a[0]) * u)[:, None] + (q[0] * v[None] + d[0] * jag) / cell[0]; T_ = (a[1] + (b[1] - a[1]) * u)[:, None] + (q[1] * v[None] + d[1] * jag) / cell[1]
    p = sample(x, S, T_); nn = np.gradient(p, axis=1), np.gradient(p, axis=0); m = unit(np.cross(*nn)); m0 = sample(n, S, T_); m *= np.sign((m * m0).sum(-1, keepdims=True) + 1e-9); h = np.full((k, across, 1), off); p = p + m * h; edge = p.copy(); uv = np.stack(np.broadcast_arrays(u[:, None] * L, v[None]), -1); return sheet(p, m, uv)
def button(d=.016, t=.0012):
    """washer with a stud that holds a blanket"""
    return join([lathe([(0, 0), (d / 2, 0), (d / 2, t * .7), (d * .30, t), (d * .28, t * 2.1), (0, t * 2.1)][1:], 10, r=[0, t * .3, 0, t * .3, 0], n=1)])


# ---- foil sewn for a flat wall, and the strips, tabs and wrappings that go with it
def spans(a, b, cuts, step):
    """grid lines from a to b, about `step` apart, that run exactly through every cut"""
    k = np.unique(np.round(np.r_[a, b, [v for v in cuts if a < v < b]], 5)); return np.concatenate([np.linspace(p, q, max(2, int(np.ceil((q - p) / step)) + 1))[:-1] for p, q in zip(k[:-1], k[1:])] + [[b]])
class Blanket:
    """foil over a wall. In its own frame u and v run along the wall and z away from it; M puts that frame into the craft.
    holes: rectangles (u0, v0, u1, v1) left open, discs: (u, v, radius) left open, pins: places held by a stud, folds: ("u" or "v", place) lines held down,
    shape: convex outline (counterclockwise) if it isn't the whole rectangle, relief: height of what stands under the foil"""
    def __init__(s, M, u, v, step=.01, holes=(), discs=(), pins=(), folds=(), shape=None, relief=None, seed=0, thick=.005, fine=((.05, .0022), (.02, .0008)), excess=.014, lift=.06, creases=((.22, .02), (.08, .006), (.03, .0015)), steps=240, bend=.5, flat=((.06, .75), (.03, .5)), border=.034, **k):
        s.M, s.holes, s.discs, s.thick, s.seed = M, holes, discs, thick, seed; s.U, s.V = spans(*u, [h[i] for h in holes for i in (0, 2)], step), spans(*v, [h[i] for h in holes for i in (1, 3)], step); uu, vv = np.meshgrid(s.U, s.V); mu, mv = np.meshgrid((s.U[1:] + s.U[:-1]) / 2, (s.V[1:] + s.V[:-1]) / 2)
        s.base = np.stack([uu, vv, 0 * uu if relief is None else relief(uu, vv)], -1); s.n = np.broadcast_to(Z, s.base.shape); pin = np.zeros(uu.shape, int); far_ = np.minimum(np.minimum(uu - u[0], u[1] - uu), np.minimum(vv - v[0], v[1] - vv)); pin[far_ < border] = 1; s.keep = np.ones(mu.shape, bool); e = 1.5 * step
        for a, b, c, d in holes: pin[(uu > a - e) & (uu < c + e) & (vv > b - e) & (vv < d + e)] = 1; s.keep &= ~((mu > a) & (mu < c) & (mv > b) & (mv < d))
        for a, b, r in discs: pin[np.hypot(uu - a, vv - b) < r + e] = 1; s.keep &= np.hypot(mu - a, mv - b) > r
        if shape is not None:
            q = np.asarray(shape, float); d = unit(np.roll(q, -1, 0) - q); far = lambda x, y: np.min([(y - a[1]) * t[0] - (x - a[0]) * t[1] for a, t in zip(q, d)], 0); pin[far(uu, vv) < max(e, border)] = 1; s.keep &= far(mu, mv) > 0
        for w, x in folds: pin[:, np.abs(s.U - x).argmin()] |= w == "u"; pin[np.abs(s.V - x).argmin()] |= w == "v"
        s.pins = pins
        for a, b in pins: i, j = s.cell(a, b); pin[i - 1:i + 2, j - 1:j + 2] = 1
        s.pin = pin; x = drape(s.base, s.n, pin, excess, thick, lift, bend, seed=seed, creases=creases, steps=steps, **k)
        s.x = flatten(x, s.n, pin, flat, fine, seed)
    def cell(s, a, b): return int(np.abs(s.V - b).argmin()), int(np.abs(s.U - a).argmin())
    def part(s, spacing=.036, **k):
        """the foil itself with its edges turned down; uv = metres on the unfolded sheet"""
        return foil(s.x, s.n, s.pin, s.base[..., :2], spacing, s.seed, s.keep, s.thick * .9, must=[(i + a, j + b) for i, j in (s.cell(*p) for p in s.pins) for a, b in ((0, 0), (1, 1), (1, -1), (-1, 1), (-1, -1))], **k).at(s.M)
    def hems(s, w=.012, t=.0014, rng=None, rects=None, off=.0008):
        """folded edges round the openings"""
        o = []
        for a, b, c, d in (s.holes if rects is None else rects):
            h = w * .32; z = s.thick + off
            for p, q in (((a - h, b), (c + h, b)), ((c, b - h), (c, d + h)), ((c + h, d), (a - h, d)), ((a, d + h), (a, b - h))): o.append(ribbon([(*p, z), (*q, z)], Z, w, t, rng=rng))
        return join(o).at(s.M)
    def studs(s, d=.013, only=None):
        q = s.pins if only is None else only; return join([button(d).at(s.M @ T(s.x[i, j] - (0, 0, .0004))) for i, j in (s.cell(a, b) for a, b in q)]) if len(q) else None
    def tape(s, a, b, w, rng=None, off=.0009):
        """strip of tape from (u, v) to (u, v), it follows the folds"""
        f = lambda p: (np.interp(p[1], s.V, np.arange(len(s.V))), np.interp(p[0], s.U, np.arange(len(s.U)))); return tape(s.x, s.n, f(a), f(b), w, off, rng=rng).at(s.M)

def ribbon(path, up, w, t=.0012, sink=.003, rng=None, step=.03, wav=.35, uv=None):
    """flat strip with bevelled edges (hem, strap, seam) along a path; up: away from the surface, one direction or one per point; rng makes it a little uneven"""
    p = np.asarray(path, float); up = np.broadcast_to(np.asarray(up, float), p.shape); L = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]; n = max(2, int(L[-1] / step) + 1, 0 if len(p) < 3 else len(p)); s = np.linspace(0, L[-1], n); p = np.stack([np.interp(s, L, p[:, k]) for k in range(3)], 1); up = unit(np.stack([np.interp(s, L, up[:, k]) for k in range(3)], 1)); d = unit(np.gradient(p, axis=0)); a = unit(np.cross(d, up)); b = min(t * .45, w * .12)
    e = np.zeros(n) if rng is None else np.interp(s, np.linspace(0, L[-1], max(3, n // 2)), rng.normal(size=max(3, n // 2))); tt = t * (1 + wav * np.abs(e)); m = np.zeros(n) if rng is None else e[::-1] * w * .03
    f = lambda x, h: p + a * (m + x)[:, None] + up * np.broadcast_to(h, n)[:, None]; q = np.stack([f(-w / 2, -sink), f(-w / 2, tt - b), f(-w / 2 + b, tt), f(w / 2 - b, tt), f(w / 2, tt - b), f(w / 2, -sink)], 1); lo = lambda r, k: (r + up[k] * (((q[k, 0] - r) @ up[k])[:, None] if 1 else 0)); ends = [lo(q[k], k)[None] for k in (0, -1)]
    return loft(np.concatenate([ends[0], q, ends[1]]), closed=False)
def flap(w, l, lift, rng, seg=8, hem=.0030):
    """tab of folded foil, held by a stud in its middle: its root is at y = 0 and `lift` above the wall, it comes down in a short bend, lies flat toward +y and curls a little at its free corners. -> foil, stud"""
    v, u = np.meshgrid(np.r_[0, .08, .18, np.linspace(.30, 1, seg - 3)], np.linspace(-.5, .5, seg), indexing="ij"); a, b, c = rng.normal(0, 1, 3); k = np.clip(1 - v / .30, 0, 1); d = np.hypot(u * w, (v - .60) * l)
    h = lift * k ** 1.6 + .0016 + .0030 * (1 - np.exp(-(d / .022) ** 2)) + .010 * np.maximum(0, v - .72) * np.maximum(0, u * np.sign(a) - .05) * np.minimum(abs(a) + .4, 1.6) + .006 * np.maximum(0, v - .75) * np.maximum(0, -u * np.sign(a) - .15) * np.minimum(abs(b), 1.5) + .0022 * np.abs(u - .20 * c) * (1 - v)
    W = w * (1 + .05 * a * (v - .5)); p = np.stack([u * W + .06 * b * w * v, v * l * (1 + .05 * c * u), h], -1); q, t = p.reshape(-1, 3), []
    for i in range(seg - 1):                                  # triangles, their diagonal along the shorter fold
        for j in range(seg - 1): m = i * seg + j; t += [(m, m + 1, m + seg + 1), (m, m + seg + 1, m + seg)] if (i + j) % 2 else [(m, m + 1, m + seg), (m + 1, m + seg + 1, m + seg)]
    o = [creased(q, np.array(t), q[:, :2].copy(), (.0004, .0012), 14., rng)]
    for r in (p[:, 0], p[-1], p[::-1, -1]): o.append(ribbon(r + (0, 0, .0004), Z, hem, .0011, .0008, step=.012))
    i = int(np.argmin(np.abs(v[:, 0] - .60))); return join(o), button(.012).move(*(p[i, seg // 2] + (0, 0, .0002)))
def wrap(path, radius, rng, corners=6, knot=.07, step=.008, fine=.0012, round_=(0., 0.), twist=.12):
    """foil folded round something long and thin: flat faces between sharp edges that wander. radius: one per point of the path; round_: how round it is at both ends (1 = a circle)"""
    p = np.asarray(path, float); L = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]; n = max(6, int(L[-1] / step)); s = np.linspace(0, L[-1], n); R = np.interp(s, L, np.broadcast_to(radius, len(p))); p = np.stack([np.interp(s, L, p[:, k]) for k in range(3)], 1); t, u, v = frames(p); K = max(3, int(L[-1] / knot) + 1); at = np.sort(np.r_[0, rng.uniform(0, L[-1], K - 2), L[-1]])
    a0 = np.arange(corners) * 2 * np.pi / corners + rng.normal(0, .5 / corners, corners); A = a0[None] + rng.normal(0, twist, (K, corners)); Q = 1.06 + rng.normal(0, .05, (K, corners)); g = np.array([0, .07, .3, .5, .7, .93]); f = lambda M: np.stack([np.interp(s, at, M[:, i]) for i in range(corners)], 1); A, Q = f(A), f(Q); C = np.stack([Q * np.cos(A), Q * np.sin(A)], -1); N = np.roll(C, -1, 1); q = (C[:, :, None] * (1 - g[None, None, :, None]) + N[:, :, None] * g[None, None, :, None]).reshape(n, -1, 2)
    w = np.interp(s, [0, L[-1]], round_)[:, None, None]; q = q * (1 - w) + unit(q) * w; F = np.stack(np.meshgrid(np.arange(q.shape[1]) * 2 * np.pi * R.mean() / q.shape[1], s), -1); q = q * (R[:, None] + fine * facets(F, .03, rng) + fine * .5 * facets(F, .013, rng))[..., None]; return loft(p[:, None] + u[:, None] * q[..., :1] + v[:, None] * q[..., 1:])
