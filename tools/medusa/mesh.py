"""From the sculpted surface to what the demo loads: 1500 years of dripping water (limescale and wet streaks), masks, normals, levels of detail.
  mesh.py IN OUT      IN: prefix of block.py's arrays; writes OUT_{0,1,2}.rtm (metres, sculpture's frame) and OUT_{0,1,2}.att (4 bytes per vertex: skin, wound, flow, cavity)
The block stands on its head: down in the world is +y here, the water stands at y = WATER."""
import ctypes as C, numpy as np, numba as nb, sys, time, meshoptimizer as mo
from meshoptimizer._loader import lib
from sdf import fbm, _perlin, _P, _G
WATER = .93
DEEP = 2.3                                                 # the block is drawn out to the back so that the shaft of the hall's column disappears in it


def rtm(path, pos, nrm, tri):
    with open(path, 'wb') as f: f.write(b'RTM1' + np.array([len(pos), len(tri), 1], '<u4').tobytes() + np.asarray(pos, '<f4').tobytes() + np.asarray(nrm, '<f4').tobytes() + np.asarray(tri, '<u4').tobytes())


@nb.njit(cache=True)
def adjacency(F, n):
    """neighbours of every vertex (both directions of every edge; closed mesh, so every neighbour appears once per direction)"""
    c = np.zeros(n + 1, np.int64)
    for f in F:
        for k in range(3): c[f[k] + 1] += 1
    c = np.cumsum(c); p = c.copy(); A = np.empty(c[n], np.int32)
    for f in F:
        for k in range(3): A[p[f[k]]] = f[(k + 1) % 3]; p[f[k]] += 1
    return c, A


@nb.njit(parallel=True, fastmath=True, cache=True)
def smooth(X, c, A, it, lam):
    for _ in range(it):
        Y = np.empty_like(X)
        for v in nb.prange(len(X)):
            k = c[v + 1] - c[v]
            for q in range(X.shape[1]):
                s = 0.
                for e in range(c[v], c[v + 1]): s += X[A[e], q]
                Y[v, q] = X[v, q] + lam * (s / max(k, 1) - X[v, q])
        X = Y
    return X


@nb.njit(cache=True)
def flow(V, order, c, A, w):
    """every vertex hands its water on to the lower neighbours, more to the steeper ones"""
    for v in order:
        s = 0.
        for e in range(c[v], c[v + 1]):
            u = A[e]; d = V[u, 1] - V[v, 1]
            if d > 0: s += (d / (np.sqrt(((V[u] - V[v]) ** 2).sum()) + 1e-9)) ** 5
        if s <= 0: continue
        for e in range(c[v], c[v + 1]):
            u = A[e]; d = V[u, 1] - V[v, 1]
            if d > 0: w[u] += w[v] * .9992 * (d / (np.sqrt(((V[u] - V[v]) ** 2).sum()) + 1e-9)) ** 5 / s
    return w


@nb.njit(cache=True)
def normals(V, F):
    N = np.zeros((len(V), 3), np.float64)
    for f in F:
        a, b, c = V[f[0]], V[f[1]], V[f[2]]; ux, uy, uz = b[0] - a[0], b[1] - a[1], b[2] - a[2]; vx, vy, vz = c[0] - a[0], c[1] - a[1], c[2] - a[2]; x, y, z = uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx
        for k in range(3): N[f[k], 0] += x; N[f[k], 1] += y; N[f[k], 2] += z
    for v in range(len(N)): N[v] /= np.sqrt((N[v] ** 2).sum()) + 1e-30
    return N.astype(np.float32)


@nb.njit(parallel=True, fastmath=True, cache=True)
def folded(V, F, N, lim):
    o = np.zeros(len(F), np.bool_)
    for i in nb.prange(len(F)):
        a, b, c = V[F[i, 0]], V[F[i, 1]], V[F[i, 2]]; u = b - a; v = c - a; x, y, z = u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]; m = N[F[i, 0]] + N[F[i, 1]] + N[F[i, 2]]
        o[i] = x * m[0] + y * m[1] + z * m[2] < lim * np.sqrt((x * x + y * y + z * z) * (m[0] ** 2 + m[1] ** 2 + m[2] ** 2)) + 1e-14
    return o


def unfold(V, F, rounds=30):
    """features finer than the grid leave folded triangles: relax those places until they lie flat"""
    c, A = adjacency(F, len(V)); V = np.ascontiguousarray(V, np.float32).copy()
    for r in range(rounds):
        k = folded(V, F, normals(V, F), .35)
        if r == 0: n0 = int(k.sum())
        if not k.any(): break
        m = np.zeros(len(V), np.bool_); m[F[k].ravel()] = True; q = np.unique(F[k]); m[np.concatenate([A[c[v]:c[v + 1]] for v in q])] = True; S = smooth(V, c, A, 1, .6); V[m] = S[m]
    print(f'   folded triangles {n0} -> {int(k.sum())}'); return V


lib.meshopt_simplifyWithAttributes.argtypes = [C.c_void_p, C.c_void_p, C.c_size_t, C.c_void_p, C.c_size_t, C.c_size_t, C.c_void_p, C.c_size_t, C.c_void_p, C.c_size_t, C.c_void_p, C.c_size_t, C.c_float, C.c_uint, C.c_void_p]; lib.meshopt_simplifyWithAttributes.restype = C.c_size_t
def simplify(V, N, F, target, err, lock=True):
    if len(F) <= target: return F
    ix = np.ascontiguousarray(F.ravel(), np.uint32); o = np.empty_like(ix); e = np.zeros(1, np.float32); w = np.full(3, .001, np.float32); V, N = np.ascontiguousarray(V, np.float32), np.ascontiguousarray(N, np.float32)
    n = lib.meshopt_simplifyWithAttributes(o.ctypes.data, ix.ctypes.data, len(ix), V.ctypes.data, len(V), 12, N.ctypes.data, 12, w.ctypes.data, 3, None, int(target) * 3, err, (mo.SIMPLIFY_LOCK_BORDER if lock else 0) | mo.SIMPLIFY_ERROR_ABSOLUTE, e.ctypes.data)
    print(f'   {len(F)} -> {n // 3} triangles, error {e[0] * 1e3:.2f} mm'); return o[:n].reshape(-1, 3).astype(np.int32)


if __name__ == '__main__':
    src, out = sys.argv[1], sys.argv[2]; T = time.time(); tick = lambda s: print(f'{time.time() - T:6.1f} s  {s}', flush=True)
    V, F, M = np.load(src + '_v.npy'), np.load(src + '_f.npy'), np.load(src + '_m.npy'); c, A = adjacency(F, len(V)); V = unfold(V, F); N = normals(V, F); tick('loaded')
    # water comes down from the shaft: a little everywhere, much of it from a few places along the upper edge
    rng = np.random.default_rng(5); w = np.full(len(V), .02); top = V[:, 1] < .03
    for x, z, a in [(-.52, .02, 1.), (-.33, .03, 1.6), (-.16, .12, 1.2), (.02, .16, 2.2), (.13, .14, 1.2), (.30, .05, 1.5), (.47, .02, 1.), (.60, .02, .8)]: w += a * 6 * np.exp(-((V[:, 0] - x) ** 2 + (V[:, 2] - z) ** 2) / (2 * .012 ** 2)) * top
    w *= 1 + 1.5 * np.maximum(fbm(V, 40, 2), 0); w = flow(V.astype(np.float64), np.argsort(V[:, 1], kind='stable'), c, A, w); f = np.log1p(w * .055); f = smooth(f[:, None].astype(np.float32), c, A, 4, .6)[:, 0]
    q = np.percentile(f, [50, 90, 97, 99.5]); print('   flow percentiles', q.round(2)); f = np.clip((f - q[0]) / (q[3] - q[0]), 0, 1); tick('flow')
    # limescale: a soft crust along the streams, thicker towards the water, and a rim where the water has stood
    yw = V[:, 1] - WATER; n1 = fbm(V, 24, 3); lime = .0016 * f ** 1.5 * (.5 + 1.1 * np.clip(1 + yw / .5, 0, 1)) * np.clip(.6 + n1, 0, 1.4) * np.clip(1 - 1.2 * M[:, 2], 0, 1); rim = .0024 * np.exp(-((yw + .012 + .012 * fbm(V, 6, 2)) / .011) ** 2) * np.clip(.75 + 1.2 * fbm(V, 60, 3), 0, 1.5); d = smooth((lime + rim)[:, None].astype(np.float32), c, A, 3, .6)
    V = unfold(V + N * d, F); N = normals(V, F); tick(f'limescale up to {d.max() * 1e3:.1f} mm')
    a = ((smooth(V, c, A, 14, .7) - V) * N).sum(1) / .0011; b = ((smooth(V, c, A, 260, .7) - V) * N).sum(1) / .0062; cav = np.clip(.5 + .22 * a + .30 * b, 0, 1); tick('cavities')          # 0: ridge, .5: flat, 1: hollow
    att = np.stack([M[:, 0], np.maximum(M[:, 1] * .5, M[:, 2]), f, cav], 1); att = (np.clip(att, 0, 1) * 255 + .5).astype(np.uint8)
    # the camera sees the front above the water: that part keeps its millimetres
    cen = V[F].mean(1); see = (cen[:, 1] < WATER + .10) & (cen[:, 2] > -.02); print('   triangles in view', int(see.sum()))
    F0 = np.concatenate([simplify(V, N, F[see], 1_080_000, .004), simplify(V, N, F[~see], 330_000, .02)]); F1 = simplify(V, N, F0, 260_000, .02, False); F2 = simplify(V, N, F1, 40_000, .05, False); tick('simplified')
    for l, G in enumerate((F0, F1, F2)):
        u, i = np.unique(G, return_inverse=True); G = i.reshape(-1, 3).astype(np.uint32); g = np.ascontiguousarray(G.ravel()); o = np.empty_like(g); mo.optimize_vertex_cache(o, g, len(g), len(u)); r = np.empty(len(u), np.uint32); k = mo.optimize_vertex_fetch_remap(r, o, len(o), len(u)); inv = np.empty(len(u), np.int64); inv[r] = np.arange(len(u)); G = r[o].reshape(-1, 3); s = u[inv]; P = unfold(V[s], G.astype(np.int32)); P[:, 2] = np.where(P[:, 2] < -.3, -.3 + (P[:, 2] + .3) * DEEP, P[:, 2])
        rtm(f'{out}_{l}.rtm', P, N[s], G); att[s].tofile(f'{out}_{l}.att'); print(f'   level {l}: {len(s)} vertices, {len(G)} triangles')
    tick('done')
