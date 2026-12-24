"""join.py CROWN.rts JETDIR OUTDIR: the jet's pictures of bars 60.0 to 62.0, one mesh each, at the times that `times.py jet frames` gives. JETDIR/rtm holds every field as a mesh.
A drop falls into the water that the crown has left: so the crown's last waves go on in the jet's pool until they have run out (waves on deep water, exact for small ones) and are swept away where the
crater opens; the crown's last free drops fly on, fall in and leave rings. Between two fields each vertex goes its way along the normal; after the last field the free drop goes on swinging as it did."""
import os; os.environ["OMP_NUM_THREADS"] = "2"
import sys, subprocess, numpy as np
from multiprocessing import get_context
from scipy.ndimage import map_coordinates, gaussian_filter
from scipy.interpolate import LinearNDInterpolator
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components
from scipy.spatial import cKDTree
from scipy.special import sph_harm_y
from rtm import read_rtm, write_rtm
here = os.path.dirname(os.path.abspath(__file__)); G, D = 9.81, .0085; UNIT = D / np.sqrt(150 * G * D); crown, jet, out = sys.argv[1:4]; pack = here + "/../../work/fluid/bin/pack"
fields = np.array([float(x) for x in open(os.path.join(jet, "times.txt"))]); frames = [float(x) for x in subprocess.run([sys.executable, os.path.join(here, "times.py"), "jet", "frames"], capture_output=True, text=True, check=True).stdout.split()]
SIZE, N, NU, SIGMA = .144, 512, 1.2e-5, 7.1e-5; STEP = SIZE / N; WAVES = 30                       # the map of the waves: metres, cells; viscosity as in the runs, surface tension of water over its density; until when (t*) there are any
unit = lambda v: v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-20)
smooth = lambda a, b, x: (lambda k: k * k * (3 - 2 * k))(np.clip((x - a) / (b - a), 0, 1))

def field(i): m = read_rtm(os.path.join(jet, "rtm", "v_%04d.rtm" % i)); return m["pos"].astype(float), m["nrm"].astype(float), m["tri"].astype(np.int64)
def bodies(P, T):                                          # number of the body each vertex belongs to; the pool is body 0
    n, l = connected_components(coo_matrix((np.ones(2 * len(T), np.int8), (np.r_[T[:, 0], T[:, 1]], np.r_[T[:, 1], T[:, 2]])), (len(P), len(P))), directed=False); pool = l[np.argmax(np.abs(P[:, 0]) + np.abs(P[:, 2]))]; q = l.copy(); q[l == pool] = 0; q[l == 0] = pool if pool else 0; return n, q
def middle(P, T): a, b, c = P[T[:, 0]], P[T[:, 1]], P[T[:, 2]]; v = (a * np.cross(b, c)).sum(1); return ((a + b + c) * v[:, None]).sum(0) / 4 / v.sum(), v.sum() / 6          # centre of mass, volume

# ---- the crown's end: its surface as a map, how fast that moves, and what still flies
def ends():
    c = {}; count = np.fromfile(crown, "<u4", 2)[1]; time = np.frombuffer(open(crown, "rb").read(8 + 60 * int(count))[8:], np.dtype([("t", "<f4"), ("x", "V56")]))["t"]
    for k in (0, 1, 2): f = os.path.join(out, "crown%d.rtm" % k); subprocess.run([pack, "-get", crown, str(count - 1 - k), f], check=True); m = read_rtm(f); c[k] = m["pos"].astype(float), m["nrm"].astype(float), m["tri"].astype(np.int64)
    dt = float(time[-1] - time[-2]); g = (np.arange(N) - N / 2) * STEP; X, Z = np.meshgrid(g, g, indexing="ij"); H, drops = [], []
    for k in (0, 1, 2):
        P, M, T = c[k]; n, b = bodies(P, T); up = (b == 0) & (M[:, 1] > .1); H.append(np.nan_to_num(LinearNDInterpolator(P[up][:, [0, 2]], P[up, 1])(X, Z)) * smooth(.066, .056, np.hypot(X, Z)))
        L = []; o = b[T[:, 0]]
        for j in np.unique(b)[1:]: t = T[o == j]; L.append((*middle(P, t), t))
        drops.append(L)
    fly = []
    for q, V, t in drops[0]:                                # its speed from where it was one mesh before
        if V <= 0: continue
        near = [(np.linalg.norm(q - p), p) for p, W, _ in drops[1] if .7 < W / V < 1.4]; d, p = min(near, key=lambda x: x[0], default=(1, q)); v = (q - p) / dt - np.array([0, G * dt / 2, 0]) if d < .0016 else np.array([0, -.5, 0]); i, T = np.unique(t, return_inverse=True); fly.append((q, v, (V * .75 / np.pi) ** (1 / 3), c[0][0][i] - q, c[0][1][i], T.reshape(-1, 3)))
    t = float(time[-1]) - 7.5 * D / np.sqrt(100 * G * D); S, F = ball(48); fly.append((np.array([.010, .040 - G / 2 * t * t, .022]), np.array([0, -G * t, 0]), .0015, S * .0015, S, F))           # the drop that made the rainbow (crown.cpp) falls with them
    return gaussian_filter(H[0], .8), gaussian_filter(np.clip((3 * H[0] - 4 * H[1] + H[2]) / (2 * dt), -.8, .8), 1.5), fly
def ball(n):                                               # octahedron split into n edges a side: unit vectors, triangles
    i, j = np.array([(i, j) for i in range(n + 1) for j in range(n + 1 - i)]).T; k = n - i - j; at = {(a, b): q for q, (a, b) in enumerate(zip(i.tolist(), j.tolist()))}; t = np.array([q for (a, b) in at if a + b < n for q in ([(at[a, b], at[a + 1, b], at[a, b + 1])] + ([(at[a + 1, b], at[a + 1, b + 1], at[a, b + 1])] if a + b < n - 1 else []))]); V, F = [], []
    for s in range(8): g = np.array([1 - 2 * (s & 1), 1 - (s & 2), 1 - (s >> 1 & 2)]); v = unit(np.sin(np.pi / 2 * np.stack([k, i, j], 1) / n)) * g; F.append((t if g.prod() > 0 else t[:, ::-1]) + len(V) * len(i)); V.append(v)
    V = np.concatenate(V); q, inv = np.unique(np.round(V * 1e6).astype(np.int64), axis=0, return_inverse=True); w = np.zeros((len(q), 3)); w[inv.ravel()] = V; return w, inv.ravel()[np.concatenate(F)]

k1 = 2 * np.pi * np.fft.fftfreq(N, STEP); KX, KZ = np.meshgrid(k1, k1, indexing="ij"); K = np.hypot(KX, KZ); W = np.sqrt((G * K + SIGMA * K ** 3) * np.tanh(K * .027)); W[0, 0] = 1
def waves(t, H0, V0, fall):                                # height and slopes t seconds after the crown's last mesh; fall: (when, x, z, volume, speed) of what has fallen in since
    go = lambda h, v, s: (h * np.cos(W * s) + v * np.sin(W * s) / W) * np.exp(-2 * NU * K * K * s); F = go(H0, V0, t)
    for at, x, z, r, v in fall:
        if t > at: g = np.exp(-(K * .9 * r) ** 2 / 2 - 1j * (KX * (x + SIZE / 2) + KZ * (z + SIZE / 2))) / STEP ** 2 * (4.19 * r ** 3); F = F + go(.5 * g, -.45 * K * v * g, t - at)
    F[0, 0] = 0; return [np.fft.ifft2(q).real for q in (F, 1j * KX * F, 1j * KZ * F)]
def look(maps, P): q = np.stack([P[:, 0], P[:, 2]]) / STEP + N / 2; return [map_coordinates(m, q, order=1, mode="nearest") for m in maps]

def refine(P, M, T, L, R):                                 # splits every edge longer than L within R of the axis; the new vertices lie on the curve that the normals of both ends ask for
    for _ in range(9):
        n = len(P); E = np.sort(np.concatenate([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]]), 1); u, inv = np.unique(E[:, 0] * n + E[:, 1], return_inverse=True); a, b = u // n, u % n; d = P[b] - P[a]; mid = (P[a] + P[b]) / 2
        s = (np.linalg.norm(d, axis=1) > L) & (np.hypot(mid[:, 0], mid[:, 2]) < R)
        if not s.any(): break
        i = np.full(len(u), -1); i[s] = n + np.arange(s.sum()); a, b, d = a[s], b[s], d[s]; P = np.r_[P, mid[s] - ((d * M[a]).sum(1)[:, None] * M[a] - (d * M[b]).sum(1)[:, None] * M[b]) / 8]; M = np.r_[M, unit(M[a] + M[b])]
        e = i[inv].reshape(3, -1).T; c = (e >= 0).sum(1); new = [T[c == 0]]; t, m = T[c == 3], e[c == 3]; new += [np.stack(x, 1) for x in ((t[:, 0], m[:, 0], m[:, 2]), (m[:, 0], t[:, 1], m[:, 1]), (m[:, 2], m[:, 1], t[:, 2]), (m[:, 0], m[:, 1], m[:, 2]))]
        for n_ in (1, 2):
            q = c == n_; t, m = T[q], e[q]; r = np.argmax(m >= 0, 1) if n_ == 1 else (np.argmax(m < 0, 1) + 1) % 3; o = (r[:, None] + np.arange(3)) % 3; t, m = np.take_along_axis(t, o, 1), np.take_along_axis(m, o, 1)
            new += [np.stack(x, 1) for x in (((t[:, 0], m[:, 0], t[:, 2]), (m[:, 0], t[:, 1], t[:, 2])) if n_ == 1 else ((t[:, 0], m[:, 0], t[:, 2]), (m[:, 0], m[:, 1], t[:, 2]), (m[:, 0], t[:, 1], m[:, 1])))]
        T = np.concatenate(new)
    return P, M, T

def between(t):                                            # the surface at a moment between two fields: the nearer one's mesh, each vertex moved its share of the way to the other surface
    i = min(max(np.searchsorted(fields, t + 1e-6, "right") - 1, 0), len(fields) - 2); f = (t - fields[i]) / (fields[i + 1] - fields[i]); a, b = (i, i + 1) if f < .5 else (i + 1, i); f = min(f, 1 - f); P, M, T = field(a)
    if f < .02: return P, M, T
    Q, O, _ = field(b); d, j = cKDTree(Q).query(P, k=4); c = (M[:, None] * O[j]).sum(2); w = np.maximum(c - .3, 0) / (d * d + 1e-10); s = ((P[:, None] - Q[j]) * O[j]).sum(2); W = w.sum(1); s = (w * s).sum(1) / np.maximum(W, 1e-20); ok = (W > 0) & (np.abs(s) < .0025) & (d[:, 0] < .003); m = unit((w[:, :, None] * O[j]).sum(1)); m[~ok] = M[~ok]
    way = np.where(ok[:, None], -s[:, None] * unit(M + m), 0); n = len(P); A = coo_matrix((np.ones(6 * len(T)), (np.r_[T[:, 0], T[:, 1], T[:, 2], T[:, 1], T[:, 2], T[:, 0]], np.r_[T[:, 1], T[:, 2], T[:, 0], T[:, 0], T[:, 1], T[:, 2]])), (n, n)).tocsr(); g = np.maximum(A.sum(1).A1 if hasattr(A.sum(1), "A1") else np.asarray(A.sum(1)).ravel(), 1)[:, None]
    for _ in range(20 if not ok.all() else 0): way[~ok] = (A @ way / g)[~ok]                  # where both have nothing in common a vertex goes with its neighbours
    return P + f * way, unit(M * (1 - f) + m * f), T

# ---- the free drop after the last field: its shape in spherical harmonics, each swinging on at its own rate, its centre on its parabola
DEG = 8; LM = [(l, m) for l in range(DEG + 1) for m in range(-l, l + 1)]
def harm(d): th, ph = np.arccos(np.clip(d[:, 1], -1, 1)), np.arctan2(d[:, 2], d[:, 0]); return np.stack([(sph_harm_y(l, abs(m), th, ph).real if m >= 0 else sph_harm_y(l, abs(m), th, ph).imag) * (1 if m == 0 else 2 ** .5) for l, m in LM], 1)
def flying(i): P, _, T = field(i); n, b = bodies(P, T); top = b[np.argmax(P[:, 1])]; t = T[b[T[:, 0]] == top]; c, V = middle(P, t); v = P[np.unique(t)] - c; r = np.linalg.norm(v, axis=1); return fields[i], c, np.linalg.lstsq(harm(v / r[:, None]), r, rcond=None)[0]
def flight(pool):
    at = [i for i in range(len(fields)) if fields[i] > 44][::2]; q = pool.map(flying, at); t = np.array([x[0] for x in q]); c = np.array([x[1] for x in q]); a = np.array([x[2] for x in q]); s = (t - t[-1]) * UNIT; way = [np.polyfit(s, c[:, k] + (G / 2 * s * s if k == 1 else 0), 1) for k in range(3)]; rows = []
    for l in range(DEG + 1):
        k = [j for j, x in enumerate(LM) if x[0] == l]; y = a[:, k]
        if l < 2: rows.append((k, y[-8:].mean(0) if l == 0 else 0 * y[0], None, 0, 0)); continue
        best = min(((lambda B: (lambda x: (((B @ x - y) ** 2).sum(), w, g, x))(np.linalg.lstsq(B, y, rcond=None)[0]))(np.stack([np.exp(-g * s) * np.cos(w * s), np.exp(-g * s) * np.sin(w * s), np.ones_like(s)], 1)) for w in np.linspace(.6, 1.3, 71) * np.sqrt(l * (l - 1) * (l + 2) * .3 / 1000 / .0035 ** 3) for g in np.linspace(0, 120, 13)), key=lambda x: x[0]); rows.append((k, *best[1:], y[-1]))
    return t[-1], way, rows, a[np.argmin(np.abs(t - 64.44))]
def swung(t, F):                                           # centre and shape at t (D/U)
    t0, way, rows, end = F; s = (t - t0) * UNIT; a = np.zeros(len(LM)); c = np.array([np.polyval(way[k], s) - (G / 2 * s * s if k == 1 else 0) for k in range(3)])
    for k, *r in rows:
        if r[1] is None: a[k] = r[0]; continue
        w, g, x, last = r; f = lambda s: np.exp(-g * s) * (np.cos(w * s) * x[0] + np.sin(w * s) * x[1]) + x[2]; a[k] = f(s) + (last - f(0)) * np.exp(-s / .006)
    e = smooth(frames[-1] - 14, frames[-1] - .5, t); return c, a * (1 - e) + end * e                      # it ends as the shape that the next shot begins with

RIM = np.array([(0, 0), (.2, 4.3), (.8, 7), (1.2, 8.4), (2, 10.2), (2.8, 12.1), (4.8, 15.7), (7.2, 18.9), (9.6, 20.5), (12.3, 23.8), (15.9, 26.9), (30, 34)])          # radius of the crater's rim, millimetres, at t*
def picture(i):
    t = frames[i]; s = t * UNIT; f = os.path.join(out, "j_%04d.rtm" % i)
    if t > fields[-1]:
        P, M, T = field(len(fields) - 1); n, b = bodies(P, T); q, T = np.unique(T[b[T[:, 0]] != b[np.argmax(P[:, 1])]], return_inverse=True); P, M, T = P[q], M[q], T.reshape(-1, 3); c, a = swung(t, FLIGHT); S, F = ball(72); p = S * (harm(S) @ a)[:, None]; g = np.zeros_like(p); x = np.cross(p[F[:, 1]] - p[F[:, 0]], p[F[:, 2]] - p[F[:, 0]])
        for k in range(3): np.add.at(g, F[:, k], x)
        write_rtm(f, np.r_[P, p + c], np.r_[M, unit(g)], np.r_[T, F + len(P)]); return "%d t* %.2f flies at %.1f mm" % (i, t, c[1] * 1e3)
    P, M, T = between(t); more = ""
    if t < WAVES:
        H0, V0, fly, fall = CROWN; maps = waves(s, H0, V0, fall); P, M, T = refine(P, M, T, .00045, .058); n, b = bodies(P, T); pool = b == 0; r = np.maximum(np.hypot(P[:, 0], P[:, 2]), 1e-9); R = np.interp(t, *RIM.T) * 1e-3; h, hx, hz = look(maps, P); a = smooth(WAVES, 14, t); low = look(maps[:1], np.zeros((1, 3)))[0][0] * smooth(12, 0, t)
        rim = lambda r: smooth(R, 1.5 * R + .001, r); on = rim(r) * pool; dr = (rim(r + 1e-5) - rim(r - 1e-5)) / 2e-5 * pool; h *= a; up = h * on + low * (1 - on)          # outside the rim the waves; inside only how low the water stood where the drop hit it
        x = np.stack([hx * a * on + (h - low) * dr * P[:, 0] / r, 0 * h, hz * a * on + (h - low) * dr * P[:, 2] / r], 1); P = P.copy(); P[:, 1] += up; M = unit(M - np.maximum(M[:, 1:2], 0) * x); k = 0
        for (c, v, a, p, q, F), w in zip(fly, fall):
            if s < w[0] + .4 * a / w[4]: P, M, T, k = np.r_[P, p + c + v * s - np.array([0, G / 2 * s * s, 0])], np.r_[M, q], np.r_[T, F + len(P)], k + 1
        more = "waves %.2f mm, %d drops" % (np.abs(up).max() * 1e3, k)
    write_rtm(f, P, M, T); return "%d t* %.2f %d triangles %s" % (i, t, len(T), more)

def meets(fly, H0, V0):                                    # when and where each free drop touches the water
    fall = []
    for c, v, a, *_ in fly:
        s = 0
        while s < .06 and c[1] + v[1] * s - G / 2 * s * s - a > map_coordinates(H, [[(c[0] + v[0] * s) / STEP + N / 2], [(c[2] + v[2] * s) / STEP + N / 2]], order=1, mode="nearest")[0]: s += 1e-4
        fall.append((s, c[0] + v[0] * s, c[2] + v[2] * s, a, max(-(v[1] - G * s), .2)))
    return fall
if __name__ == "__main__":
    os.makedirs(out, exist_ok=True); H, V, fly = ends(); CROWN = np.fft.fft2(H), np.fft.fft2(V), fly, None; CROWN = (*CROWN[:3], meets(fly, H, V)); pick = [int(x) for x in sys.argv[4:]] or range(len(frames))
    print("the crown's end: waves of %.2f to %.2f mm, on the axis %.2f mm; %d drops fly, the last falls in after %.1f ms" % (H.min() * 1e3, H.max() * 1e3, H[N // 2, N // 2] * 1e3, len(fly), max(x[0] for x in CROWN[3]) * 1e3))
    with get_context("fork").Pool(16) as p: FLIGHT = flight(p)
    print("the free drop swings on from t* %.2f: %s" % (FLIGHT[0], ", ".join("l=%d %.0f/s, dies %.0f/s" % (l, r[1], r[2]) for l, r in enumerate(FLIGHT[2]) if l > 1)), flush=True)
    with get_context("fork").Pool(16) as p:
        for line in p.imap(picture, pick): print(line, flush=True)
    open(os.path.join(out, "list.txt"), "w").write("".join("%.7f %s\n" % (t * UNIT, os.path.join(os.path.abspath(out), "j_%04d.rtm" % i)) for i, t in enumerate(frames)))
