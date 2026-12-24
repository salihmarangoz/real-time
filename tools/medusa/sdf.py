"""Signed distances of a closed mesh on a regular grid (metres, positive outside), and tileable noise. Used by block.py."""
import numpy as np, numba as nb, edt as _edt
nb.set_num_threads(min(20, nb.get_num_threads()))


@nb.njit(fastmath=True, cache=True)
def _tri2(p, a, b, c):
    """squared distance from a point to a triangle (Ericson)"""
    ab = b - a; ac = c - a; ap = p - a; d1 = ab @ ap; d2 = ac @ ap
    if d1 <= 0 and d2 <= 0: return ap @ ap
    bp = p - b; d3 = ab @ bp; d4 = ac @ bp
    if d3 >= 0 and d4 <= d3: return bp @ bp
    vc = d1 * d4 - d3 * d2
    if vc <= 0 and d1 >= 0 and d3 <= 0: q = ap - ab * (d1 / (d1 - d3)); return q @ q
    cp = p - c; d5 = ab @ cp; d6 = ac @ cp
    if d6 >= 0 and d5 <= d6: return cp @ cp
    vb = d5 * d2 - d1 * d6
    if vb <= 0 and d2 >= 0 and d6 <= 0: q = ap - ac * (d2 / (d2 - d6)); return q @ q
    va = d3 * d6 - d5 * d4
    if va <= 0 and (d4 - d3) >= 0 and (d5 - d6) >= 0: q = bp - (c - b) * ((d4 - d3) / ((d4 - d3) + (d5 - d6))); return q @ q
    k = 1 / (va + vb + vc); q = ap - ab * (vb * k) - ac * (vc * k); return q @ q


@nb.njit(parallel=True, fastmath=True, cache=True)
def _band(V, F, order, start, n, h, band, out):
    """narrow band of unsigned distances; one thread per slab of z layers, triangles are listed per slab"""
    S = len(start) - 1; L = (n[2] + S - 1) // S
    for s in nb.prange(S):
        z0, z1 = s * L, min(n[2], s * L + L); p = np.empty(3, np.float32); a = np.empty(3, np.float32); b = np.empty(3, np.float32); c = np.empty(3, np.float32)
        for k in range(start[s], start[s + 1]):
            f = F[order[k]]
            for j in range(3): a[j] = V[f[0], j]; b[j] = V[f[1], j]; c[j] = V[f[2], j]
            lo = [max(0, int(np.floor(min(a[j], b[j], c[j]) / h - band))) for j in range(3)]; hi = [min(n[j] - 1, int(np.ceil(max(a[j], b[j], c[j]) / h + band))) for j in range(3)]
            for z in range(max(lo[2], z0), min(hi[2] + 1, z1)):
                p[2] = z * h
                for y in range(lo[1], hi[1] + 1):
                    p[1] = y * h
                    for x in range(lo[0], hi[0] + 1):
                        p[0] = x * h; d = _tri2(p, a, b, c)
                        if d < out[z, y, x]: out[z, y, x] = d


@nb.njit(cache=True)
def _slabs(lo, hi, S):
    cnt = np.zeros(S + 1, np.int64)
    for i in range(len(lo)): cnt[lo[i] + 1:hi[i] + 2] += 1
    st = np.cumsum(cnt); pos = st.copy(); o = np.empty(st[-1], np.int32)
    for i in range(len(lo)):
        for s in range(lo[i], hi[i] + 1): o[pos[s]] = i; pos[s] += 1
    return o, st


@nb.njit(cache=True)
def _cross(V, F, n, h, cnt, zs, cap):
    """where columns of voxels along z pierce the surface"""
    ex, ey = 1.7e-3 * h, 2.3e-3 * h                       # off the vertices, so no edge is hit exactly
    for f in F:
        ax, ay, az = V[f[0]]; bx, by, bz = V[f[1]]; cx, cy, cz = V[f[2]]; area = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax)
        if area == 0: continue
        for y in range(max(0, int(np.ceil((min(ay, by, cy) - ey) / h))), min(n[1] - 1, int(np.floor((max(ay, by, cy) - ey) / h))) + 1):
            py = y * h + ey
            for x in range(max(0, int(np.ceil((min(ax, bx, cx) - ex) / h))), min(n[0] - 1, int(np.floor((max(ax, bx, cx) - ex) / h))) + 1):
                px = x * h + ex; u = ((bx - px) * (cy - py) - (by - py) * (cx - px)) / area; v = ((cx - px) * (ay - py) - (cy - py) * (ax - px)) / area; w = 1 - u - v
                if u >= 0 and v >= 0 and w >= 0:
                    k = cnt[y, x]
                    if k < cap: zs[y, x, k] = u * az + v * bz + w * cz; cnt[y, x] = k + 1


@nb.njit(parallel=True, cache=True)
def _fill(cnt, zs, h, inside):
    for y in nb.prange(cnt.shape[0]):
        for x in range(cnt.shape[1]):
            k = cnt[y, x]; s = np.sort(zs[y, x, :k])
            for i in range(0, k - 1, 2):
                for z in range(max(0, int(np.ceil(s[i] / h))), min(inside.shape[0] - 1, int(np.floor(s[i + 1] / h))) + 1): inside[z, y, x] = True


def signed(V, F, lo, n, h, band=2.5):
    """V, F: closed mesh; grid points at lo + h * index, n = (nx, ny, nz). Returns float32 [z, y, x]"""
    V = (V - np.asarray(lo, np.float32)).astype(np.float32); n = np.asarray(n, np.int64); d = np.full((n[2], n[1], n[0]), 1e9, np.float32); S = 64; L = (n[2] + S - 1) // S
    z = V[:, 2][F] / h; a = np.clip(np.floor((z.min(1) - band - 1) / L), 0, S - 1).astype(np.int64); b = np.clip(np.floor((z.max(1) + band + 1) / L), 0, S - 1).astype(np.int64); o, st = _slabs(a, b, S)
    _band(V, F, o, st, n, np.float32(h), band, d); d = np.sqrt(d)
    cnt = np.zeros((n[1], n[0]), np.int32); zs = np.zeros((n[1], n[0], 24), np.float32); _cross(V.astype(np.float64), F, n, h, cnt, zs, 24); inside = np.zeros(d.shape, np.bool_); _fill(cnt, zs, h, inside)
    print('  odd columns', int((cnt & 1).sum()), 'most crossings', int(cnt.max()))
    far = d > band * h * .999
    for m, sgn in ((inside, -1), (~inside, 1)):
        e = _edt.edt(m, anisotropy=(h, h, h), black_border=False, parallel=16) - .5 * h; k = far & m; d[k] = np.maximum(e[k], band * h * .9)
    d[inside] *= -1; return d


# ---- noise: gradient noise at any points, periodic over 256 cells
_P = np.random.default_rng(7).permutation(256).astype(np.int32); _P = np.concatenate([_P, _P, _P]); _G = np.random.default_rng(8).normal(size=(256, 3)).astype(np.float32); _G /= np.linalg.norm(_G, axis=1, keepdims=True)


@nb.njit(fastmath=True, cache=True)
def _perlin(x, y, z, P, G):
    X, Y, Z = np.floor(x), np.floor(y), np.floor(z); fx, fy, fz = x - X, y - Y, z - Z; ix, iy, iz = int(X) & 255, int(Y) & 255, int(Z) & 255
    ux, uy, uz = fx * fx * fx * (fx * (fx * 6 - 15) + 10), fy * fy * fy * (fy * (fy * 6 - 15) + 10), fz * fz * fz * (fz * (fz * 6 - 15) + 10); r = 0.
    for k in range(8):
        i, j, l = k & 1, k >> 1 & 1, k >> 2; g = G[P[P[P[(ix + i) & 255] + ((iy + j) & 255)] + ((iz + l) & 255)]]
        r += (ux if i else 1 - ux) * (uy if j else 1 - uy) * (uz if l else 1 - uz) * (g[0] * (fx - i) + g[1] * (fy - j) + g[2] * (fz - l))
    return r * 1.6


@nb.njit(fastmath=True, cache=True)
def _worley(x, y, z, P, G):
    """distances to the nearest and second nearest of one random point per cell"""
    X, Y, Z = np.floor(x), np.floor(y), np.floor(z); d1 = d2 = 1e9
    for i in range(-1, 2):
        for j in range(-1, 2):
            for l in range(-1, 2):
                g = G[P[P[P[(int(X) + i) & 255] + ((int(Y) + j) & 255)] + ((int(Z) + l) & 255)]]; dx, dy, dz = X + i + .5 + .5 * g[0] - x, Y + j + .5 + .5 * g[1] - y, Z + l + .5 + .5 * g[2] - z; d = dx * dx + dy * dy + dz * dz
                if d < d1: d2 = d1; d1 = d
                elif d < d2: d2 = d
    return np.sqrt(d1), np.sqrt(d2)


@nb.njit(parallel=True, fastmath=True, cache=True)
def _fbmv(p, f, oct, gain, P, G, out, mode):
    for i in nb.prange(len(p)):
        a, s, r, k = 1., 0., 0., f
        for o in range(oct):
            v = _perlin(p[i, 0] * k + o * 17.3, p[i, 1] * k + o * 9.1, p[i, 2] * k + o * 5.7, P, G); r += a * (v if mode == 0 else 1 - 2 * abs(v)); s += a; a *= gain; k *= 2.03
        out[i] = r / s


@nb.njit(parallel=True, fastmath=True, cache=True)
def _worleyv(p, f, P, G, out):
    for i in nb.prange(len(p)): out[i, 0], out[i, 1] = _worley(p[i, 0] * f, p[i, 1] * f, p[i, 2] * f, P, G)


def fbm(p, f, oct=4, gain=.5, ridged=False):
    p = np.asarray(p, np.float32); s = p.shape[:-1]; o = np.empty(int(np.prod(s)), np.float32); _fbmv(p.reshape(-1, 3), f, oct, gain, _P, _G, o, int(ridged)); return o.reshape(s)


def worley(p, f):
    p = np.asarray(p, np.float32); s = p.shape[:-1]; o = np.empty((int(np.prod(s)), 2), np.float32); _worleyv(p.reshape(-1, 3), f, _P, _G, o); return o.reshape(s + (2,))
