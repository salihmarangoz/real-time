"""The fine crinkle of insulation foil as a tileable map of slopes. A thin sheet that is squeezed doesn't bend everywhere: it breaks into flat facets that
meet in straight sharp creases, large and small ones side by side. So: random points with random heights, joined to triangles, on four scales; the finer
scales live in patches; creases are a little round, facets a little hollow. -> assets/craft/foil.rgba16f, 2048 x 2048: slope x, y, square of the slope, height
  python tools/witness/foil.py [OUT [PICTURE]]"""
import sys
import numpy as np
from scipy.ndimage import gaussian_filter
from scipy.spatial import Delaunay

N = 2048
def noise(r, sigma): q = gaussian_filter(r.normal(size=(N, N)).astype(np.float32), sigma, mode="wrap"); return q / q.std()
def facets(r, n, stretch=1.):
    """slopes and height of a sheet folded along the edges of a random triangulation of n points; the domain is the unit square, periodic"""
    p = r.random((n, 2)); h = r.normal(size=n) * .5 + np.sign(r.normal(size=n)) * .6; s = 1 / np.sqrt(n); q = (np.arange(N, dtype=np.float32) + .5) / N; o = np.array([(i, j) for i in (-1, 0, 1) for j in (-1, 0, 1)]); m = 6 * s
    P = (p[None] + o[:, None]).reshape(-1, 2); H = np.tile(h, 9); k = ((P > -m) & (P < 1 + m)).all(1); P, H = P[k], H[k] * s; P2 = P * (1, stretch); t = Delaunay(P2); a, b, c = (t.simplices[:, i] for i in range(3)); e, f = P[b] - P[a], P[c] - P[a]; D = e[:, 0] * f[:, 1] - e[:, 1] * f[:, 0]; D = np.where(np.abs(D) < 1e-12, 1e-12, D)
    u, v = H[b] - H[a], H[c] - H[a]; gx, gy = (u * f[:, 1] - v * e[:, 1]) / D, (v * e[:, 0] - u * f[:, 0]) / D; l = np.hypot(gx, gy); lim = np.minimum(1, 2.2 / np.maximum(l, 1e-9)); gx, gy = gx * lim, gy * lim
    out = np.zeros((3, N, N), np.float32)
    for y in range(0, N, 256):
        X = np.stack(np.meshgrid(q, q[y:y + 256]), -1).reshape(-1, 2); i = t.find_simplex(X * (1, stretch)); out[0, y:y + 256] = gx[i].reshape(-1, N); out[1, y:y + 256] = gy[i].reshape(-1, N); d = X - P[a[i]]; out[2, y:y + 256] = (H[a[i]] + gx[i] * d[:, 0] + gy[i] * d[:, 1]).reshape(-1, N)
    return out

if __name__ == "__main__":
    out = sys.argv[1] if len(sys.argv) > 1 else "assets/craft/foil.rgba16f"; r = np.random.default_rng(4); S = np.zeros((2, N, N), np.float32); h0 = None
    for n, w, patchy in ((70, 1.0, 0), (420, .75, .35), (2600, .5, .8), (15000, .28, 1.)):
        f = facets(r, n); m = 1. if not patchy else np.clip(1 + patchy * (noise(r, 90) * .9 - .25), 0, 2.2); h0 = f[2] if h0 is None else h0
        for k in (0, 1): g = f[k]; soft = gaussian_filter(g, N / np.sqrt(n) * .16, mode="wrap"); S[k] += w * m * (.72 * gaussian_filter(g, .8, mode="wrap") + .28 * soft)      # facets are a little hollow
    S /= np.sqrt(np.mean(S ** 2) * 2); m = np.stack([S[0], S[1], S[0] ** 2 + S[1] ** 2, h0 / h0.std()], -1).astype(np.float16); m.tofile(out); print("slope rms 1, largest", np.abs(S).max(), "->", out)
    if len(sys.argv) > 2:                                # a look at it: a lamp from the side
        from PIL import Image
        g = .22 * S; nz = 1 / np.sqrt(1 + (g ** 2).sum(0)); nx, ny = -g[0] * nz, -g[1] * nz; hv = np.array([.5, .3, .81]) + (0, 0, 1); hv /= np.linalg.norm(hv); d = np.clip(nx * hv[0] + ny * hv[1] + nz * hv[2], 0, 1); al = .05; D = al ** 2 / (np.pi * (d * d * (al ** 2 - 1) + 1) ** 2); rx = 2 * nz * nx
        img = 1 - np.exp(-(D * .12 + .25 * np.clip(rx * 1.5 + .1, 0, 1)))[..., None] * [1, 1, 1]; Image.fromarray((np.clip(img[:1024, :1024], 0, 1) ** (1 / 2.2) * 255).astype(np.uint8)).save(sys.argv[2])
