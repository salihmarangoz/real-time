#!/usr/bin/env python3
"""moon_ground, step 1: nested height maps around one camera spot on the Moon.

Real terrain: LOLA 20 m map (Barker et al. 2023), cubic B-spline between its samples. What it can't resolve is grown on top of it:
a crater population in equilibrium, simulated in time. Craters fall with a steep production law (cumulative ~ D^-4), every new one
wipes out what was there, and small impacts smooth the ground like diffusion. That gives the observed equilibrium, about 0.08 D^-2
craters per square metre deeper than D/20, with all states of decay, from sharp bowls to faint dimples. Levels k = 0..13 are 8192 x 8192 and double in size:
half width 6 m * 2^k (1.5 mm to 12 m a pixel); all of them see the same craters. The finest levels get the clumpy skin of real regolith
simulant scans (Poly Haven, CC0).

Steps, in this order (all: ground.py all):
ground.py craters   the crater list            ground.py levels     craters on the height maps
ground.py place     where the rocks lie        ground.py final      real terrain + craters + skin + soil banked against rocks, albedo
ground.py mesh      moon_ground.rtm: a polar grid around the camera, thinned out by what the camera can see (watertight)
ground.py stones    instances.bin and variants.txt
ground.py shade [syn|H]   hillshades to look at

Frames: map axes u, v = polar stereographic metres from the camera; the mesh has x east, y up, z south and its origin on the ground
under the camera. The Earth is where it will be on 18 November 2040, 19:11 UTC, in total eclipse: 0.89 deg east of north, 7.74 deg high."""
import json, math, os, sys, time
import numpy as np
import torch
import torch.nn.functional as F
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../")

W = ROOT + "work/space/ground"
SRC = ROOT + "work/space/src"
R = 1737400.0
CAM = (16300.0, 232100.0)      # camera spot in south polar stereographic metres (82.33 S, 4.02 E)
EARTH = (388149.3, 33257.7, -2279.8)   # km, Moon's ME axes, 2040-11-18 19:11 UTC (JPL DE440, see tools/orbit/catalogues.py)
N, S0, K = 8192, 6.0, 14
DMIN = 3 * 2 * S0 / N          # smallest crater of level 0 [m]
P0, LIFE = 0.75, 0.30          # production over diffusivity; a crater of diameter D lives for kappa*t = LIFE * D^2
dev = "cuda"
torch.set_grad_enabled(False)


def half(k):
    return S0 * 2 ** k


def dx(k):
    return 2 * half(k) / N


# ---------------------------------------------------------------- real terrain
def dem_coeff(margin=66000):
    """B-spline coefficients of the LOLA window around the camera, heights relative to the camera's ground"""
    f = W + "/dem_coeff.npz"
    if not os.path.exists(f):
        from scipy.ndimage import spline_filter, map_coordinates
        import ground_scout as g
        a = np.load(g.W + "/dem20.npy", mmap_mode="r")
        c0, r0 = int((CAM[0] - margin - g.X0) / g.PX), int((g.Y1 - CAM[1] - margin) / g.PX)
        n = int(2 * margin / g.PX)
        z = np.array(a[r0:r0 + n, c0:c0 + n], np.float64)[::-1]           # row 0 = smallest y
        x0, y0 = g.X0 + (c0 + .5) * g.PX - CAM[0], g.Y1 - (r0 + n - .5) * g.PX - CAM[1]
        h0 = map_coordinates(z, [[-y0 / g.PX], [-x0 / g.PX]], order=3)[0]
        np.savez(f, c=spline_filter(z - h0, order=3).astype(np.float32), x0=x0, y0=y0, px=g.PX, h0=h0)
    d = np.load(f)
    return torch.from_numpy(d["c"]).to(dev), float(d["x0"]), float(d["y0"]), float(d["px"]), float(d["h0"])


def bspline_axis(n_out, o0, step, i0, ipx, n_in):
    """indices and weights of the 4 cubic B-spline taps for output samples o0 + step*i on an input axis i0 + ipx*j"""
    t = ((o0 + step * torch.arange(n_out, dtype=torch.float64, device=dev)) - i0) / ipx
    j = torch.floor(t)
    f = (t - j).float()
    w = torch.stack([(1 - f) ** 3 / 6, (3 * f ** 3 - 6 * f ** 2 + 4) / 6, (-3 * f ** 3 + 3 * f ** 2 + 3 * f + 1) / 6, f ** 3 / 6], 1)
    idx = (j.long()[:, None] + torch.arange(-1, 3, device=dev)).clamp(0, n_in - 1)
    return idx, w


def bspline(c, xo, yo, step, nx, ny, x0, y0, px):
    """evaluate spline coefficients c on a regular grid (row = y)"""
    ix, wx = bspline_axis(nx, xo, step, x0, px, c.shape[1])
    iy, wy = bspline_axis(ny, yo, step, y0, px, c.shape[0])
    out = torch.zeros(c.shape[0], nx, device=dev)
    lo, hi = int(iy.min()), int(iy.max()) + 1
    sub = torch.zeros(hi - lo, nx, device=dev)
    for a in range(4):
        sub += c[lo:hi][:, ix[:, a]] * wx[:, a]
    out = torch.zeros(ny, nx, device=dev)
    for a in range(4):
        out += sub[iy[:, a] - lo] * wy[:, a, None]
    return out


def prefilter(h):
    """cubic B-spline prefilter as a short FIR (the pole is -0.268, 12 taps are plenty)"""
    z = math.sqrt(3) - 2
    k = torch.arange(-12, 13, device=dev)
    f = (-6 * z / (1 - z * z)) * torch.tensor(z, device=dev) ** k.abs()
    return conv2(h, f)


def conv2(h, f):
    r = len(f) // 2
    h = h[None, None]
    h = F.conv2d(F.pad(h, (r, r, 0, 0), mode="replicate"), f.view(1, 1, 1, -1).to(h.dtype))
    h = F.conv2d(F.pad(h, (0, 0, r, r), mode="replicate"), f.view(1, 1, -1, 1).to(h.dtype))
    return h[0, 0]


def blur(h, s):
    """Gaussian of s pixels; wide ones on a reduced grid"""
    if s < 0.05:
        return h
    if s > 12:
        q = 2 ** int(math.floor(math.log2(s / 4)))
        l = F.avg_pool2d(h[None, None], q)
        l = blur(l[0, 0], math.sqrt(max(s * s - (q * q - 1) / 12 - q * q / 4, 0.01)) / q)
        return F.interpolate(l[None, None], size=h.shape, mode="bicubic", align_corners=False)[0, 0]
    r = max(1, int(math.ceil(3.2 * s)))
    x = torch.arange(-r, r + 1, device=dev, dtype=torch.float32)
    f = torch.exp(-x * x / (2 * s * s))
    if s < 0.6:  # integrate over the pixel, otherwise a narrow kernel smooths too little
        e = lambda v: torch.erf(v / (s * math.sqrt(2)))
        f = e(x + .5) - e(x - .5)
    return conv2(h, f / f.sum())


# ---------------------------------------------------------------- craters
def craters():
    """octave j: diameters DMIN * 2^j .. 2^(j+1), over the window of level j. Columns: x, y, D, birth (kappa*t before now), depth/D, 3 random"""
    g = torch.Generator(device=dev).manual_seed(20261223)
    c, x0, y0, px, _ = dem_coeff()
    for j in range(K):
        Dj = DMIN * 2 ** j
        A = (2 * half(j) * 1.03) ** 2
        n = int(P0 * LIFE * 1.5 * Dj ** -2 * A)
        u = lambda: torch.rand(n, generator=g, device=dev)
        D = Dj * (1 - u() * 0.75) ** -0.5                     # cumulative D^-2 inside the octave: births that are still alive
        x, y = (u() * 2 - 1) * half(j) * 1.03, (u() * 2 - 1) * half(j) * 1.03
        t = u() * LIFE * D * D
        depth = torch.where(u() < 0.55, 0.075 + 0.05 * u(), 0.13 + 0.07 * u())   # shallow secondaries, deep primaries
        q = torch.stack([x, y, D, t, depth, u(), u(), u()], 1)
        # steep slopes creep and lose small craters faster
        sx, sy = ((x - x0) / px).long().clamp(2, c.shape[1] - 3), ((y - y0) / px).long().clamp(2, c.shape[0] - 3)
        sl = torch.rad2deg(torch.atan(torch.hypot(c[sy, sx + 1] - c[sy, sx - 1], c[sy + 1, sx] - c[sy - 1, sx]) / (2 * px)))
        keep = u() > ((sl - 14) / 16).clamp(0, 1) * 0.75
        keep &= u() < (0.35 + 0.65 * ((torch.log(D) - math.log(0.04)) / math.log(10)).clamp(0, 1))   # soil clods hide most of the smallest
        q = q[keep]
        q = q[torch.argsort(q[:, 3], descending=True)]
        np.save(f"{W}/crat_{j}.npy", q.cpu().numpy())
        print(j, f"D {Dj:.3f}..{2 * Dj:.3f} m", len(q), flush=True)


def profile(r, d, rim):
    """fresh crater in units of its diameter; r = distance / radius"""
    ins = -d + (d + rim) * r ** 2.3
    out = rim * r.clamp(min=1) ** -3.0 - rim * 0.045
    return torch.where(r < 1, ins, out.clamp(min=0) * ((2.8 - r) / 0.8).clamp(0, 1))


def stamp(H, q, k, budget=3e7):
    """add the craters q (rows of the list) to level k: wipe the ground inside, then add bowl, rim and ejecta"""
    if not len(q):
        return H
    h = dx(k)
    cx, cy = (q[:, 0] + half(k)) / h - 0.5, (q[:, 1] + half(k)) / h - 0.5
    rad = q[:, 2] / 2 / h
    P = 2 ** torch.ceil(torch.log2(2.8 * 1.12 * rad * 2 + 3)).long()   # patch width
    for p in torch.unique(P).tolist():
        m = P == p
        a, X, Y, Rr = q[m], cx[m], cy[m], rad[m]
        big = p > N
        ox = torch.zeros_like(X).long() if big else torch.floor(X).long() - p // 2
        oy = torch.zeros_like(Y).long() if big else torch.floor(Y).long() - p // 2
        w = N if big else p
        step = max(1, int(budget // (w * w)))
        sig = float(Rr.mean()) * 0.55
        add = torch.zeros(N * N, device=dev)
        wipe = torch.zeros(N * N, device=dev)
        g = torch.arange(w, device=dev)
        for i in range(0, len(a), step):
            s = slice(i, i + step)
            px_, py_ = ox[s, None] + g, oy[s, None] + g                  # (n, w)
            fx, fy = (px_ - X[s, None]) / Rr[s, None], (py_ - Y[s, None]) / Rr[s, None]
            r = torch.sqrt(fx[:, None, :] ** 2 + fy[:, :, None] ** 2)
            th = torch.atan2(fy[:, :, None].expand_as(r), fx[:, None, :].expand_as(r))
            u1, u2, u3 = (a[s, c][:, None, None] * 2 * math.pi for c in (5, 6, 7))
            wob = 1 + 0.055 * torch.cos(2 * th + u1) + 0.035 * torch.cos(3 * th + u2) + 0.025 * torch.cos(5 * th + u3) + 0.015 * torch.cos(8 * th + u1 + u2)
            r = r * wob
            rim = 0.036 * (a[s, 4] / 0.18).clamp(0.5, 1.1)[:, None, None] * (1 + 0.35 * torch.cos(th + u3) + 0.25 * torch.cos(4 * th + u1))
            z = profile(r, a[s, 4][:, None, None], rim) * a[s, 2][:, None, None]
            e = ((1.12 - r) / 0.25).clamp(0, 1)
            ok = ((px_ >= 0) & (px_ < N))[:, None, :] & ((py_ >= 0) & (py_ < N))[:, :, None]
            idx = (py_.clamp(0, N - 1)[:, :, None] * N + px_.clamp(0, N - 1)[:, None, :]).expand_as(r)
            z, e = torch.where(ok, z, 0.0), torch.where(ok, e, 0.0)
            add.index_add_(0, idx.reshape(-1), z.reshape(-1))
            wipe.index_add_(0, idx.reshape(-1), e.reshape(-1))
        wipe = wipe.clamp_(0, 1).view(N, N)
        H = torch.lerp(H, blur(H, sig), wipe) + add.view(N, N)
    return H


def simulate(k, start):
    """run level k from its starting snapshot to the present; returns the state now and the snapshot for level k-1"""
    q = []
    for j in range(k, K):
        a = torch.from_numpy(np.load(f"{W}/crat_{j}.npy"))
        t0 = LIFE * (2 * DMIN * 2 ** k) ** 2
        m = (a[:, 3] <= t0) & (a[:, :2].abs().amax(1) < half(k) + 1.5 * a[:, 2])
        q.append(a[m])
    q = torch.cat(q).to(dev)
    q = q[torch.argsort(q[:, 3], descending=True)]
    t = LIFE * (2 * DMIN * 2 ** k) ** 2
    snap_t, snap = t / 4, None
    H, i, h = start, 0, dx(k)
    while t > 0:
        t1 = t * 2 ** -0.5
        if t1 < 0.02 * h * h:
            t1 = 0.0
        if snap is None and t1 < snap_t * 1.0001:
            pass
        e = int((q[:, 3] > t1).sum()) if t1 > 0 else len(q)
        H = stamp(H, q[i:e], k)
        H = blur(H, math.sqrt(2 * (t - t1)) / h)
        i, t = e, t1
        if snap is None and t <= snap_t * 1.0001:
            snap = H.clone()
    return H, snap, len(q)


def finer(h):
    """middle half of a level, twice as fine"""
    c = prefilter(h)
    step = 0.5
    o = N / 4 - 0.5 + 0.25          # first fine sample centre in coarse pixel units
    return bspline(c, o, o, step, N, N, 0.0, 0.0, 1.0)


def levels():
    snap = torch.zeros(N, N, device=dev)
    for k in range(K - 1, -1, -1):
        t = time.time()
        H, snap, n = simulate(k, snap)
        np.save(f"{W}/syn_{k}.npy", H.cpu().numpy())
        g = torch.hypot(H[1:, :-1] - H[:-1, :-1], H[:-1, 1:] - H[:-1, :-1]) / dx(k)
        print(f"level {k}: +-{half(k):.0f} m, {dx(k) * 1000:.1f} mm, {n} craters, rms slope {torch.rad2deg(torch.atan(g.square().mean().sqrt())):.1f} deg, "
              f"height {H.min():.3f}..{H.max():.3f}, {time.time() - t:.1f} s, {torch.cuda.max_memory_allocated() / 1e9:.1f} GB", flush=True)
        if k:
            snap = finer(snap)


def terrain(k):
    c, x0, y0, px, _ = dem_coeff()
    return bspline(c, -half(k) + dx(k) / 2, -half(k) + dx(k) / 2, dx(k), N, N, x0, y0, px)


def frame():
    """the site: origin on the ground, east, up, south, and the direction to the Earth's centre, all in the Moon's body axes"""
    import ground_scout as g
    x, y = (torch.tensor([v], dtype=torch.float64, device=dev) for v in CAM)
    n, north, east, colat, lon = [v[0] for v in g.frame(x, y)]
    f = W + "/origin.txt"                              # height of the finished ground at the camera spot over the plain LOLA terrain
    o = n * (R + dem_coeff()[4] + (float(open(f).read()) if os.path.exists(f) else 0))
    e = torch.tensor(EARTH, dtype=torch.float64, device=dev) * 1000 - o
    return o, east, n, -north, e / e.norm(), lon


def earth():
    """unit vector to the Earth in mesh axes"""
    o, X, Y, Z, e, _ = frame()
    return np.array([float(e @ X), float(e @ Y), float(e @ Z)])


def light():
    """unit vector to the Earth in map axes (x, y, up)"""
    o, X, Y, Z, e, lon = frame()
    en, ee, ox, oy = float(-e @ Z), float(e @ X), math.sin(float(lon)), math.cos(float(lon))
    return np.array([en * ox + ee * oy, en * oy - ee * ox, float(e @ Y)])


def heading():
    """unit vectors of the view towards the Earth and of its right hand side in map axes"""
    L = light()
    f = np.array([L[0], L[1]]) / np.hypot(L[0], L[1])
    return f, np.array([f[1], -f[0]])


def to_world(u, v, h):
    """map offsets [m] and height over the camera's ground -> mesh coordinates, curvature included"""
    import ground_scout as g
    o, X, Y, Z, _, _ = frame()
    n = g.frame(u.double() + CAM[0], v.double() + CAM[1])[0]
    p = n * (R + dem_coeff()[4] + h.double())[..., None] - o
    return torch.stack([p @ X, p @ Y, p @ Z], -1).float()


# ---------------------------------------------------------------- rocks
HERO = [  # azimuth from the Earth's direction [deg, + right], distance, diameter [m], boulder, yaw, share buried
    # for the lens at 1.7 m that looks 13 deg left of the Earth
    (-27.0, 15.5, 2.7, 2, 200, .20), (-21.5, 13.4, .72, 0, 40, .3), (-31.0, 18.8, 1.15, 5, 10, .35), (-24.0, 11.6, .33, 3, 80, .3),
    (12.0, 27.0, 1.55, 1, 120, .3), (15.5, 22.0, .62, 4, 300, .4), (-8.5, 47.0, 1.9, 0, 160, .35), (4.5, 34.0, .85, 7, 250, .3),
    (-39.5, 31.0, 1.5, 6, 30, .3), (-5.5, 5.4, .23, 3, 20, .35), (8.5, 6.8, .34, 5, 200, .35), (-36.0, 7.8, .40, 2, 330, .4),
    # for the lens at 0.5 m that looks 10 deg right of it
    (24.0, 9.5, .85, 0, 75, .3), (31.0, 5.6, .36, 7, 140, .35), (28.0, 19.0, 1.3, 4, 220, .3)]


def vnoise(u, v, scale, seed):
    """smooth 2D value noise, about unit variance"""
    g = torch.Generator(device=dev).manual_seed(seed)
    lat = torch.randn((256, 256), generator=g, device=dev)
    x, y = u / scale + 1000.3, v / scale + 1000.7
    i, j = torch.floor(x), torch.floor(y)
    f, e = x - i, y - j
    w = lambda t: ((1 - t) ** 3 / 6, (3 * t ** 3 - 6 * t ** 2 + 4) / 6, (-3 * t ** 3 + 3 * t ** 2 + 3 * t + 1) / 6, t ** 3 / 6)
    wx, wy = w(f), w(e)
    o = 0
    for a in range(4):
        for b in range(4):
            o = o + lat[(j.long() + b) % 256, (i.long() + a) % 256] * wx[a] * wy[b]
    return o * 2.2


def place():
    """rocks: a thin cover everywhere (Surveyor counts), more around fresh craters, a few boulders set by hand.
    Columns: u, v, D, buried share, yaw, tilt seed, boulder variant (-1: choose by size)"""
    g = torch.Generator(device=dev).manual_seed(77)
    U = lambda n: torch.rand(n, generator=g, device=dev)
    f, rt = heading()
    out = []

    def seen(u, v, D):
        r = torch.hypot(u, v)
        az = (torch.rad2deg(torch.atan2(u * rt[0] + v * rt[1], u * f[0] + v * f[1])) - FRONT).abs()
        need = torch.where(az < 50, 0.0009, torch.where(az < 100, 0.0015, 0.0035))
        return (D > need * r) & (r > 0.9 + 2 * D)
    # cover: N(>D) = A D^-2.2 per m2 up to 25 cm (as Surveyor 3 counted), steeper above
    A, Dk = 2.4e-3, 0.25
    for D0 in 0.012 * 2 ** np.arange(0, 9):
        D1 = 2 * D0
        rmax = min(D1 / 0.0009, 9000.0)
        N0 = lambda d: A * d ** -2.2 if d < Dk else A * Dk ** -2.2 * (d / Dk) ** -3.2
        n = int((N0(D0) - N0(D1)) * 3.0 * (2 * rmax) ** 2)
        n = min(n, 40_000_000)
        u, v = (U(n) * 2 - 1) * rmax, (U(n) * 2 - 1) * rmax
        q = 2.2 if D0 < Dk else 3.2
        D = D0 * (1 - U(n) * (1 - 2 ** -q)) ** (-1 / q)
        M = torch.exp(0.75 * vnoise(u, v, 23.0, 5) + 0.6 * vnoise(u, v, 4.1, 6) - 0.45) / 3.0
        k = seen(u, v, D) & (U(n) < M.clamp(max=1))
        out.append(torch.stack([u, v, D], 1)[k])
    n0 = sum(len(x) for x in out)
    # blocks thrown out by fresh craters
    for j in range(K):
        a = torch.from_numpy(np.load(f"{W}/crat_{j}.npy")).to(dev)
        r = torch.hypot(a[:, 0], a[:, 1])
        a = a[(a[:, 2] > 1.0) & (a[:, 3] < 0.028 * a[:, 2] ** 2) & (a[:, 4] > 0.12) & (r < 260 * a[:, 2]) & (U(len(a)) < 0.55)]
        if not len(a):
            continue
        r = torch.hypot(a[:, 0], a[:, 1])
        dmax = 0.085 * a[:, 2] ** 0.82
        dmin = torch.maximum(torch.full_like(r, 0.012), 0.0009 * (r - 2 * a[:, 2]).clamp(min=0))
        num = (1.6 * (dmax / dmin).clamp(min=0) ** 2.35 * (dmax > dmin)).clamp(max=6000)
        num = torch.poisson(num, generator=g).long()
        i = torch.repeat_interleave(torch.arange(len(a), device=dev), num)
        n = len(i)
        D = dmin[i] * (1 - U(n) * (1 - (dmin[i] / dmax[i]) ** 2.35)) ** (-1 / 2.35)
        rho = 0.75 * (1 - U(n) * 0.95) ** (-1 / 1.7)
        th = U(n) * 2 * math.pi
        ray = 0.5 + 0.5 * torch.cos(3 * th + a[i, 5] * 6.28) * torch.cos(5 * th + a[i, 6] * 6.28)
        u = a[i, 0] + rho * a[i, 2] / 2 * torch.cos(th)
        v = a[i, 1] + rho * a[i, 2] / 2 * torch.sin(th)
        k = seen(u, v, D) & (U(n) < 0.25 + 0.75 * ray) & (rho < 5)
        out.append(torch.stack([u, v, D], 1)[k])
    q = torch.cat(out)
    n = len(q)
    bury = 0.08 + 0.55 * U(n) ** 1.3
    q = torch.cat([q, bury[:, None], U(n)[:, None] * 2 * math.pi, U(n)[:, None], torch.full((n, 1), -1.0, device=dev)], 1)
    hero = []
    for az, d, D, b, yaw, bu in HERO:
        t = math.radians(az)
        w = f * math.cos(t) + rt * math.sin(t)
        hero.append([w[0] * d, w[1] * d, D, bu, math.radians(yaw), .5, b])
    hero = torch.tensor(hero, dtype=torch.float32, device=dev)
    # nothing grows through the boulders
    dd = torch.stack([torch.hypot(q[:, 0] - h[0], q[:, 1] - h[1]) - 0.55 * h[2] for h in hero]).amin(0)
    q = torch.cat([hero, q[dd > 0]])
    np.save(W + "/rocks.npy", q.cpu().numpy())
    D = q[:, 2]
    print(f"{len(q)} rocks ({n0} cover); > 5 cm {(D > .05).sum()}, > 20 cm {(D > .2).sum()}, > 1 m {(D > 1).sum()}, largest {D.max():.2f} m")


# ---------------------------------------------------------------- final height and albedo
SKIN = 0.8            # strength of the clumpy skin
SCANS = [("moon_meteor_02", 3.2, .100), ("moon_03", 3.2, .100), ("moon_04", 3.2, .130), ("moon_02", 3.1, .075), ("moon_meteor_01", 3.2, .120)]


def scan_stack(h):
    """high-passed regolith scans, resampled to at least the pixel size h: heights [m] and relative albedo"""
    import OpenEXR
    from PIL import Image
    Z, C, size = [], [], []
    for n, w, amp in SCANS:
        d = f"{SRC}/polyhaven/{n}/{n}"
        with OpenEXR.File(f"{d}_disp_8k.exr") as e:
            c = e.channels()
            a = np.asarray(c[list(c)[0]].pixels, np.float32)
        a = torch.from_numpy(a if a.ndim == 2 else a[..., 0].copy()).to(dev) * amp
        c = torch.from_numpy(np.asarray(Image.open(f"{d}_diff_8k.jpg").convert("L"), np.float32)).to(dev) / 255
        c = c ** 2.2
        q = max(1, int(round(h / (w / a.shape[0]))))
        a, c = (F.avg_pool2d(x[None, None], q)[0, 0] for x in (a, c))
        px = w / a.shape[0]
        a = a - blur(a, 0.075 / px)
        c = c / blur(c, 0.15 / px) - 1
        Z.append(a)
        C.append(c.clamp(-.5, .5))
        size.append(w)
    return Z, C, size


def skin(k, H, A):
    """adds a clumpy surface from real scans without repetition: hexagonal patches with random place, turn and source, blended so that the
    roughness stays the same (Heitz and Neyret 2018)"""
    h = dx(k)
    Z, C, size = scan_stack(h)
    T = 0.62
    g = torch.Generator(device=dev).manual_seed(99)
    tab = torch.rand((512, 512, 4), generator=g, device=dev)
    ax = -half(k) + h / 2 + h * torch.arange(N, device=dev)
    for r0 in range(0, N, 512):
        v, u = torch.meshgrid(ax[r0:r0 + 512], ax, indexing="ij")
        oz, oc = torch.zeros_like(u), torch.zeros_like(u)
        a, b = u / T - v / (T * math.sqrt(3)), v / T * 2 / math.sqrt(3)
        ia, ib = torch.floor(a), torch.floor(b)
        fa, fb = a - ia, b - ib
        up = (fa + fb) < 1
        W3 = [torch.where(up, 1 - fa - fb, fa + fb - 1), torch.where(up, fa, 1 - fb), torch.where(up, fb, 1 - fa)]
        P3 = [(torch.where(up, ia, ia + 1), torch.where(up, ib, ib + 1)), (torch.where(up, ia + 1, ia + 1), torch.where(up, ib, ib)),
              (torch.where(up, ia, ia), torch.where(up, ib + 1, ib + 1))]
        # order check: third corner of the lower triangle is (ia, ib+1), second (ia+1, ib)
        ww = [w.clamp(min=0) ** 5 for w in W3]
        s1, s2 = sum(ww), torch.sqrt(sum(w * w for w in ww))
        for w, (pa, pb) in zip(ww, P3):
            t = tab[pb.long() % 512, pa.long() % 512]
            src = (t[..., 0] * len(Z)).long()
            ca, sa = torch.cos(t[..., 1] * 6.2832), torch.sin(t[..., 1] * 6.2832)
            cu, cv = (pa + pb / 2) * T, pb * T * math.sqrt(3) / 2
            du, dv = u - cu, v - cv
            x, y = ca * du - sa * dv, sa * du + ca * dv
            for i in range(len(Z)):
                m = src == i
                if not m.any():
                    continue
                gx = ((x[m] / size[i] + t[..., 2][m]) % 1) * 2 - 1
                gy = ((y[m] / size[i] + t[..., 3][m]) % 1) * 2 - 1
                gr = torch.stack([gx, gy], -1)[None, None]
                oz[m] += w[m] / s2[m] * F.grid_sample(Z[i][None, None], gr, align_corners=False, padding_mode="border")[0, 0, 0]
                oc[m] += w[m] / s1[m] * F.grid_sample(C[i][None, None], gr, align_corners=False, padding_mode="border")[0, 0, 0]
        H[r0:r0 + 512] += SKIN * oz * torch.exp(0.35 * vnoise(u, v, 1.9, 61) + 0.25 * vnoise(u, v, 9.0, 62))
        A[r0:r0 + 512] += 0.30 * oc


def splat_radial(H, x, y, rad, fn, k, budget=3e7):
    """add fn(distance / rad, dx/rad, dy/rad, index) around points; rad in metres is the reach"""
    h = dx(k)
    cx, cy, R_ = (x + half(k)) / h - .5, (y + half(k)) / h - .5, rad / h
    P = 2 ** torch.ceil(torch.log2(2 * R_ + 3)).long()
    H = H.reshape(-1)
    for p in torch.unique(P).tolist():
        m = torch.nonzero(P == p)[:, 0]
        big = p > N
        w = N if big else p
        g = torch.arange(w, device=dev)
        for i in m.split(max(1, int(budget // (w * w)))):
            ox = torch.zeros_like(i) if big else torch.floor(cx[i]).long() - p // 2
            oy = torch.zeros_like(i) if big else torch.floor(cy[i]).long() - p // 2
            px, py = ox[:, None] + g, oy[:, None] + g
            fx, fy = ((px - cx[i, None]) / R_[i, None])[:, None, :], ((py - cy[i, None]) / R_[i, None])[:, :, None]
            r = torch.sqrt(fx ** 2 + fy ** 2)
            z = fn(r, fx, fy, i) * (r < 1)
            ok = ((px >= 0) & (px < N))[:, None, :] & ((py >= 0) & (py < N))[:, :, None]
            idx = (py.clamp(0, N - 1)[:, :, None] * N + px.clamp(0, N - 1)[:, None, :]).expand_as(z)
            H.index_add_(0, idx.reshape(-1), torch.where(ok, z, 0.0).reshape(-1))
    return H.view(N, N)


def track(k, q):
    """the furrow of the big boulder that rolled down to its place: overlapping dents, uphill from it"""
    c, x0, y0, px, _ = dem_coeff()
    u, v, D = (float(t) for t in q[0, :3])
    g = torch.Generator(device=dev).manual_seed(4)
    r = lambda: float(torch.rand(1, generator=g, device=dev))
    pts, s = [], 0.0
    H = lambda a, b: float(bspline(c, a, b, 1.0, 1, 1, x0, y0, px))
    while s < 75 * D / 3:
        e = 40.0
        gx, gy = H(u + e, v) - H(u - e, v), H(u, v + e) - H(u, v - e)
        n = math.hypot(gx, gy)
        w = 0.20 * math.sin(s * 0.11 + .4) + 0.10 * math.sin(s * 0.37 + 1)
        st = D * (0.20 + 0.10 * r())
        gx, gy = gx / n, gy / n
        u, v, s = u + st * (gx * math.cos(w) - gy * math.sin(w)), v + st * (gy * math.cos(w) + gx * math.sin(w)), s + st
        if s > .35 * D:                                      # every half turn the flat side digs in less
            pts.append([u + .05 * D * (r() - .5), v + .05 * D * (r() - .5), D * (.62 + .12 * r()), .030 * D * (.75 + .45 * math.sin(s / D * 2.6) + .3 * r()) * min(1, (75 * D / 3 - s) / 20)])
    p = torch.tensor(pts, device=dev)
    fn = lambda r, fx, fy, i: p[i, 3][:, None, None] * (-(1 - (r * 1.9) ** 2).clamp(min=0) + 0.22 * torch.exp(-((r - .62) / .15) ** 2))
    return lambda H: splat_radial(H, p[:, 0], p[:, 1], p[:, 2], fn, k)


def final():
    q = torch.from_numpy(np.load(W + "/rocks.npy")).to(dev)
    for k in range(K):
        t = time.time()
        h = dx(k)
        H = torch.from_numpy(np.load(f"{W}/syn_{k}.npy")).to(dev)
        # albedo: fresh craters are bright, with rays; steep ground a little brighter; old ground mottled
        A = torch.zeros(N, N, device=dev)
        cs = []
        for j in range(k, K):
            a = torch.from_numpy(np.load(f"{W}/crat_{j}.npy"))
            m = (a[:, 3] < 0.05 * a[:, 2] ** 2) & (a[:, 2] > 5 * h) & (a[:, :2].abs().amax(1) < half(k) + 2 * a[:, 2])
            cs.append(a[m])
        a = torch.cat(cs).to(dev)
        if len(a):
            fr = torch.exp(-a[:, 3] / (0.012 * a[:, 2] ** 2)) * (0.4 + 0.6 * a[:, 6])
            fn = lambda r, fx, fy, i: 0.30 * fr[i][:, None, None] * torch.where(r < .25, 1.0, (.25 / r.clamp(min=.01)) ** 1.6) * (1 - r).clamp(0) \
                * (0.8 + 0.35 * torch.cos(5 * torch.atan2(fy.expand_as(r), fx.expand_as(r)) + a[i, 5][:, None, None] * 6.28) * (r > .25))
            A = splat_radial(A, a[:, 0], a[:, 1], a[:, 2] * 2, fn, k)
        ax = -half(k) + h / 2 + h * torch.arange(N, device=dev)
        for r0 in range(0, N, 512):
            v, u = torch.meshgrid(ax[r0:r0 + 512], ax, indexing="ij")
            A[r0:r0 + 512] += sum(w * vnoise(u, v, sc, 40 + i) for i, (sc, w) in enumerate(((700., .03), (90., .03), (11., .025), (1.7, .02))) if sc > 3 * h)
        if h < 0.05:
            skin(k, H, A)
        # soil banked up against rocks
        m = (q[:, 2] > 5 * h) & (q[:, :2].abs().amax(1) < half(k) + 2 * q[:, 2])
        b = q[m]
        if len(b):
            hf = b[:, 2] * (0.05 + 0.20 * b[:, 3])
            fn = lambda r, fx, fy, i: hf[i][:, None, None] * (1 - ((r - .30) / .62).clamp(0, 1) ** 2 * (3 - 2 * ((r - .30) / .62).clamp(0, 1))) \
                * (1 + 0.25 * torch.cos(torch.atan2(fy.expand_as(r), fx.expand_as(r)) * 2 + b[i, 4][:, None, None]))
            H = splat_radial(H, b[:, 0], b[:, 1], b[:, 2] * 1.05, fn, k)
        if half(k) < 400:
            H = track(k, q)(H)
        H += terrain(k)
        np.save(f"{W}/H_{k}.npy", H.cpu().numpy())
        if k == 0:
            open(W + "/origin.txt", "w").write(repr(float(H[N // 2 - 1:N // 2 + 1, N // 2 - 1:N // 2 + 1].mean())))
        # openness: how little a spot lies below its surroundings, over several sizes
        occ = torch.zeros_like(H)
        for sg in (3, 9, 27, 81):
            occ += ((blur(H, sg) - H) / (sg * h) * 1.1).clamp(-.05, .6)
        np.save(f"{W}/O_{k}.npy", (torch.exp(-occ.clamp(min=0)) * 255).to(torch.uint8).cpu().numpy())
        del occ
        gx = (H[1:-1, 2:] - H[1:-1, :-2]) / (2 * h)
        gy = (H[2:, 1:-1] - H[:-2, 1:-1]) / (2 * h)
        s2 = gx ** 2 + gy ** 2
        A[1:-1, 1:-1] += 0.10 * ((torch.sqrt(s2) - .35) / .35).clamp(0, 1)
        A = 0.135 * torch.exp(A.clamp(-.5, .8))
        np.save(f"{W}/A_{k}.npy", (A.clamp(0, 1) * 65535).to(torch.int32).cpu().numpy().astype(np.uint16))
        print(f"level {k}: rms slope {torch.rad2deg(torch.atan(s2.mean().sqrt())):.1f} deg, albedo {A.mean():.3f} ({A.min():.3f}..{A.max():.3f}), {len(b)} rocks banked, {time.time() - t:.1f} s, "
              f"{torch.cuda.max_memory_allocated() / 1e9:.1f} GB", flush=True)
        del H, A, gx, gy, s2
        torch.cuda.empty_cache()


# ---------------------------------------------------------------- mesh
NA, NR = 8192, 16384           # columns (azimuth, closed) and rows (distance)
RINGS = (0.30, 45.0, 64000.0)  # distance of row 0, row NR/2 and row NR [m]
FRONT = -4.5                   # the lens looks here most, degrees from the Earth's azimuth (+ right); +-50 deg around it get full detail
PXA = 5.5e-4                   # radians a pixel: about a 32 mm lens at 1920
TRIS = 5_950_000


def azimuths():
    """azimuth of the columns from FRONT [rad], dense in front, 8 times coarser behind"""
    a = np.linspace(-180, 180, 72001)
    t = np.clip((90 - np.abs(a)) / 40, 0, 1)
    c = np.cumsum(1 / 8 + 7 / 8 * t * t * (3 - 2 * t))
    return np.radians(np.interp(np.arange(NA) / NA, (c - c[0]) / (c[-1] - c[0]), a))


def distances():
    j = np.arange(NR + 1) / (NR / 2)
    return np.where(j < 1, RINGS[0] * (RINGS[1] / RINGS[0]) ** j, RINGS[1] * (RINGS[2] / RINGS[1]) ** (j - 1))


def cubic(H, x, y):
    """Catmull-Rom sampling of a level at pixel coordinates (row = y)"""
    i, j = torch.floor(x), torch.floor(y)
    f, e = x - i, y - j
    i, j = i.long(), j.long()
    w = lambda t: (((-.5 * t + 1) * t - .5) * t, (1.5 * t - 2.5) * t * t + 1, ((-1.5 * t + 2) * t + .5) * t, (.5 * t - .5) * t * t)
    wx, wy, o = w(f), w(e), 0
    H = H.reshape(-1)
    for b in range(4):
        r = (j + b - 1).clamp(0, N - 1) * N
        o = o + wy[b] * sum(wx[a] * H[r + (i + a - 1).clamp(0, N - 1)] for a in range(4))
    return o


def share(m, k):
    """weight of level k at the largest coordinate m: the finest level that reaches there, blended at its border"""
    s = lambda q: (lambda t: t * t * (3 - 2 * t))(((m / half(q) - .80) / .17).clamp(0, 1))
    return (1 - s(k)) * (s(k - 1) if k else 1.0)


def sample_levels(name, u, v, scale=1.0, smooth=True):
    """a stack of level maps at points (map axes)"""
    o = torch.zeros(u.shape, device=dev)
    m = torch.maximum(u.abs(), v.abs())
    for k in range(K):
        w = share(m, k)
        i = torch.nonzero(w > 0, as_tuple=True)
        if not len(i[0]):
            continue
        H = torch.from_numpy(np.load(f"{W}/{name}_{k}.npy").astype(np.float32)).to(dev)
        for q in range(0, len(i[0]), 20_000_000):
            z = tuple(a[q:q + 20_000_000] for a in i)
            o[z] += w[z] * cubic(H, (u[z] + half(k)) / dx(k) - .5, (v[z] + half(k)) / dx(k) - .5) * scale
        del H
    return o


def polar_heights():
    """heights on the polar grid; beyond the last level the plain LOLA terrain"""
    f, rt = heading()
    az = torch.from_numpy(azimuths()).to(dev) + math.radians(FRONT)
    ds = torch.from_numpy(distances()).to(dev)
    du, dv = (torch.cos(az) * f[0] + torch.sin(az) * rt[0]).float(), (torch.cos(az) * f[1] + torch.sin(az) * rt[1]).float()
    H = torch.zeros(NR + 1, NA, device=dev)
    c, x0, y0, px, _ = dem_coeff()
    for k in range(K + 1):
        L = torch.from_numpy(np.load(f"{W}/H_{k}.npy")).to(dev) if k < K else None
        lo, hi = (half(k - 1) * .80 if k else 0), (half(k) * .97 * 1.4143 if k < K else 1e9)
        rows = torch.nonzero((ds >= lo) & (ds <= hi))[:, 0]
        for q in rows.split(512):
            u, v = ds[q, None].float() * du, ds[q, None].float() * dv
            m = torch.maximum(u.abs(), v.abs())
            w = share(m, k) if k < K else 1 - share(m, k - 1) - share(m, k - 2) - (m < half(k - 2) * .8).float()
            if k == K:
                w = w.clamp(min=0) * (m > half(K - 1) * .8)
                h = spline_at(c, (u - x0) / px, (v - y0) / px)
            else:
                h = cubic(L, (u + half(k)) / dx(k) - .5, (v + half(k)) / dx(k) - .5)
            H[q] += w * h
        del L
    return H, ds, du, dv


def spline_at(c, x, y):
    """cubic B-spline with coefficients c at any points"""
    i, j = torch.floor(x), torch.floor(y)
    f, e = x - i, y - j
    i, j = i.long(), j.long()
    w = lambda t: ((1 - t) ** 3 / 6, (3 * t ** 3 - 6 * t ** 2 + 4) / 6, (-3 * t ** 3 + 3 * t ** 2 + 3 * t + 1) / 6, t ** 3 / 6)
    wx, wy, o = w(f), w(e), 0
    for b in range(4):
        r = (j + b - 1).clamp(0, c.shape[0] - 1)
        o = o + wy[b] * sum(wx[a] * c[r, (i + a - 1).clamp(0, c.shape[1] - 1)] for a in range(4))
    return o


def mesh():
    """right-triangulated irregular network on the polar grid: a vertex stays if leaving it out would be seen from the camera, as a
    shift of the surface or as a change of the light on it. Every edge is decided once for both its sides, so the mesh has no cracks"""
    import rtm
    t0 = time.time()
    H, ds, du, dv = polar_heights()
    assert torch.isfinite(H).all()
    P = torch.empty(NR + 1, NA, 3, device=dev)
    for q in torch.arange(NR + 1, device=dev).split(1024):
        P[q] = to_world(ds[q, None].float() * du, ds[q, None].float() * dv, H[q])
    n = torch.empty(NR + 1, NA, 3, device=dev, dtype=torch.float16)
    for q in torch.arange(NR + 1, device=dev).split(1024):
        a, b = (q - 1).clamp(min=0), (q + 1).clamp(max=NR)
        dr = P[b] - P[a]
        dt = torch.roll(P[q], -1, 1) - torch.roll(P[q], 1, 1)
        x = torch.linalg.cross(dt, dr)
        x = x / x.norm(dim=-1, keepdim=True)
        n[q] = torch.where(x[..., 1:2] < 0, -x, x).half()
    print(f"grid ready, {time.time() - t0:.0f} s, height {H.min():.0f}..{H.max():.0f} m", flush=True)
    # what the camera can see
    eye = torch.tensor([0, 1.9, 0], device=dev)
    el = torch.empty(NR + 1, NA, device=dev)
    for q in torch.arange(NR + 1, device=dev).split(1024):
        el[q] = torch.atan2(P[q][..., 1] - eye[1], torch.hypot(P[q][..., 0], P[q][..., 2]))
    top = torch.cummax(el, 0)[0]
    az = torch.from_numpy(np.degrees(np.abs(azimuths()))).to(dev)
    side = 0.15 + 0.85 * (lambda t: t * t * (3 - 2 * t))(((85 - az) / 33).clamp(0, 1)).float()
    vis = torch.where(el > top - 1.2e-3, 1.0, 0.12)
    # a hidden strip next to a visible one stays fine
    vis = F.max_pool2d(vis[None, None], (9, 5), 1, (4, 2))[0, 0] * side
    vis *= (0.12 + 0.88 * ((ds - 1.7) / .4).clamp(0, 1)).float()[:, None]        # nearer than any lens looks
    del el, top
    LE = torch.tensor(earth(), dtype=torch.float32, device=dev)

    def metric(m, a, b, nm, na, nb, w):
        d = m - (a + b) / 2
        D = (m - eye).norm(dim=-1).clamp(min=1)
        nm, na, nb = nm.float(), na.float(), nb.float()
        geo = (d * nm).sum(-1).abs() / D / PXA
        L2 = ((a - b) ** 2).sum(-1)
        fac = ((m - eye) * nm).sum(-1).abs() / D
        size = torch.sqrt(L2 / 2 * fac.clamp(min=.02)) / D / PXA
        c = lambda x: (x @ LE).clamp(min=0)
        sh = ((c(nm) - (c(na) + c(nb)) / 2).abs() / .25).clamp(max=1.5) + 0.25 * (nm - (na + nb) / 2).norm(dim=-1)
        return torch.maximum(geo, .5 * sh * size) * w

    E = torch.zeros(NR + 1, NA, device=dev)
    prev = None
    s = 2
    while s <= NA:
        h = s // 2
        nr, nc = NR // s, NA // s
        out = {}
        for nm_, (ro, co) in (("h", (0, h)), ("v", (h, 0)), ("c", (h, h))):
            rows = nr + 1 if nm_ == "h" else nr
            e = torch.empty(rows, nc, device=dev)
            for q in torch.arange(rows, device=dev).split(max(1, 2 ** 23 // nc)):
                r = q * s + ro
                take = lambda X: X[r, co::s]
                cor = lambda X, dj, di: torch.roll(X[q * s + dj, 0::s], -di, 1)
                if nm_ == "h":
                    a, b = (0, 0), (0, 1)
                    pa, pb, na, nb = cor(P, *a), cor(P, *b), cor(n, *a), cor(n, *b)
                elif nm_ == "v":
                    pa, pb, na, nb = cor(P, 0, 0), cor(P, s, 0), cor(n, 0, 0), cor(n, s, 0)
                else:
                    even = ((q[:, None] + torch.arange(nc, device=dev)) % 2 == 0)[..., None]
                    pa, pb = torch.where(even, cor(P, 0, 0), cor(P, 0, 1)), torch.where(even, cor(P, s, 1), cor(P, s, 0))
                    na, nb = torch.where(even, cor(n, 0, 0), cor(n, 0, 1)), torch.where(even, cor(n, s, 1), cor(n, s, 0))
                e[q] = metric(take(P), pa, pb, take(n), na, nb, take(vis))
            out[nm_] = e
        if prev is not None:                           # children of the edges: the centres of the next finer cells around them
            c = torch.maximum(prev[:, 0::2], prev[:, 1::2])
            z = torch.zeros(1, nc, device=dev)
            out["h"] = torch.maximum(out["h"], torch.maximum(torch.cat([z, c[1::2]]), torch.cat([c[0::2], z])))
            c = torch.maximum(prev[0::2], prev[1::2])
            out["v"] = torch.maximum(out["v"], torch.maximum(c[:, 0::2], torch.roll(c[:, 1::2], 1, 1)))
        c = torch.maximum(out["h"][:-1], out["h"][1:])
        c = torch.maximum(c, torch.maximum(out["v"], torch.roll(out["v"], -1, 1)))
        out["c"] = torch.maximum(out["c"], c)
        E[0::s, h::s], E[h::s, 0::s], E[h::s, h::s] = out["h"], out["v"], out["c"]
        prev = out["c"]
        s *= 2
    print(f"errors ready, {time.time() - t0:.0f} s, {torch.cuda.max_memory_allocated() / 1e9:.1f} GB", flush=True)

    def extract(tau, count=False):
        t = []
        for J in range(NR // NA):
            r0, r1 = J * NA, J * NA + NA
            t += [[(r0, 0), (r1, NA), (r0, NA)], [(r1, NA), (r0, 0), (r1, 0)]] if J % 2 == 0 else [[(r0, NA), (r1, 0), (r1, NA)], [(r1, 0), (r0, NA), (r0, 0)]]
        T = torch.tensor(t, dtype=torch.int32, device=dev)            # (n, 3 corners, 2)
        done, total = [], 0
        while len(T):
            a, b, c = T[:, 0], T[:, 1], T[:, 2]
            m = a + b
            ok = (m % 2 == 0).all(1)
            m = m // 2
            sp = ok & (E[m[:, 0].long(), (m[:, 1] % NA).long()] > tau)
            total += int((~sp).sum())
            if not count:
                done.append(T[~sp])
            T, m = T[sp], m[sp]
            T = torch.cat([torch.stack([T[:, 2], T[:, 0], m], 1), torch.stack([T[:, 1], T[:, 2], m], 1)])
            if count and total + len(T) > 3 * TRIS:
                return 3 * TRIS
        return total if count else torch.cat(done)

    lo, hi = 1e-3, 1e3
    for _ in range(24):
        mid = math.sqrt(lo * hi)
        lo, hi = (mid, hi) if extract(mid, True) > TRIS else (lo, mid)
    T = extract(hi)
    print(f"{len(T)} triangles at an error of {hi:.3f} pixels, {time.time() - t0:.0f} s", flush=True)
    del E, vis, prev, out
    j, i = T[..., 0].long(), T[..., 1].long() % NA
    ids, idx = torch.unique(j * NA + i, return_inverse=True)
    j, i = ids // NA, ids % NA
    pos, nr = P[j, i], n[j, i].float()
    u, v = ds[j].float() * du[i], ds[j].float() * dv[i]
    del P, n, H
    # the hole under the camera
    h0 = sample_levels("H", torch.zeros(1, device=dev), torch.zeros(1, device=dev))
    ring = torch.nonzero(j == 0)[:, 0]
    ring = ring[torch.argsort(i[ring])]
    apex = len(pos)
    pos = torch.cat([pos, to_world(torch.zeros(1, device=dev), torch.zeros(1, device=dev), h0)])
    nr = torch.cat([nr, nr[ring].mean(0, keepdim=True)])
    u, v = torch.cat([u, u.new_zeros(1)]), torch.cat([v, v.new_zeros(1)])
    fan = torch.stack([torch.full_like(ring, apex), torch.roll(ring, -1), ring], 1)
    idx = torch.cat([idx, fan])
    # all triangles counterclockwise from above
    a, b, c = (pos[idx[:, q]].double() for q in range(3))
    up = torch.linalg.cross(b - a, c - a)[:, 1]
    print("facing down:", int((up < 0).sum()), "of", len(idx))
    if (up < 0).float().mean() > .5:
        idx = idx[:, [0, 2, 1]]
    al = sample_levels("A", u, v, 1 / 65535)
    al = torch.where(torch.maximum(u.abs(), v.abs()) > half(K - 1) * .9, torch.full_like(al, .135), al)
    op = sample_levels("O", u, v, 1 / 255)
    op = torch.where(torch.maximum(u.abs(), v.abs()) > half(K - 1) * .9, torch.full_like(op, .95), op)
    nr = nr / nr.norm(dim=1, keepdim=True)
    f = ROOT + "assets/space/moon_ground.rtm"
    rtm.write(f + ".part", pos.cpu().numpy(), idx.cpu().numpy(), nr.cpu().numpy(), torch.stack([al.clamp(.05, .5), op.clamp(0, 1)], 1).cpu().numpy())
    os.rename(f + ".part", f)
    r = pos[:, [0, 2]].norm(dim=1)
    print(f"{len(pos)} vertices, {len(idx)} triangles, bounds {pos.amin(0).tolist()} {pos.amax(0).tolist()}")
    for q in (2, 5, 15, 50, 200, 1000, 5000, 20000, 70000):
        print(f"  within {q} m: {int((r[idx[:, 0]] < q).sum())} triangles")
    print(f"{time.time() - t0:.0f} s, {torch.cuda.max_memory_allocated() / 1e9:.1f} GB, Earth {earth()}")


def stones():
    """instances.bin: float32 pos[3], scale, quaternion x y z w, u32 variant; variants.txt: the file of each variant, one a line"""
    A = ROOT + "assets/space/moon_ground"
    shapes = json.load(open(ROOT + "work/space/rocks_scans.json")) + json.load(open(ROOT + "work/space/rocks_boulders.json"))
    ns = sum(x["weight"] > 0 for x in shapes)
    q = torch.from_numpy(np.load(W + "/rocks.npy")).to(dev)
    g = torch.Generator(device=dev).manual_seed(5)
    U = lambda n: torch.rand(n, generator=g, device=dev)
    n = len(q)
    u, v, D, bury, yaw, _, hero = q.unbind(1)
    wt = torch.tensor([x["weight"] for x in shapes[:ns]], device=dev)
    shape = torch.multinomial(wt, n, True, generator=g)
    big = U(n) < ((D - .3) / .7).clamp(.12, .9)
    shape = torch.where(big, ns + (U(n) * (len(shapes) - ns)).long(), shape)
    shape = torch.where(hero >= 0, ns + hero.long(), shape)
    r = torch.hypot(u, v)
    px = D / r / PXA
    lod = torch.where(px > 80, 0, torch.where(px > 12, 1, 2))
    lo = torch.tensor([x["lod"][0]["min"][1] for x in shapes], device=dev)[shape]
    hi = torch.tensor([x["lod"][0]["max"][1] for x in shapes], device=dev)[shape]
    # the ground without the soil banked against the rock itself
    e = (D * .8).clamp(min=.01)
    h = sample_levels("H", u, v) - torch.where(D > 5 * r.clamp(min=3) * 5e-4, D * (0.05 + 0.20 * bury), 0)
    s = [sample_levels("H", u + a * e, v + b * e) for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1))]
    w = [to_world(u + a * e, v + b * e, z) for (a, b), z in zip(((1, 0), (-1, 0), (0, 1), (0, -1)), s)]
    nrm = torch.linalg.cross(w[0] - w[1], w[2] - w[3])
    nrm = nrm * torch.sign(nrm[:, 1:2])
    nrm = nrm / nrm.norm(dim=1, keepdim=True)
    a, t = U(n) * 2 * math.pi, (torch.randn(n, generator=g, device=dev) * .16).clamp(-.45, .45) * (hero < 0)
    nrm = nrm * .75 + torch.stack([torch.cos(a) * t, .25 + 0 * t, torch.sin(a) * t], 1)
    nrm = nrm / nrm.norm(dim=1, keepdim=True)
    # shortest turn from y to nrm, after a turn about y
    q1 = torch.stack([nrm[:, 2], 0 * a, -nrm[:, 0], 1 + nrm[:, 1]], 1)
    q1 = q1 / q1.norm(dim=1, keepdim=True)
    q2 = torch.stack([0 * a, torch.sin(yaw / 2), 0 * a, torch.cos(yaw / 2)], 1)
    ax, ay, az, aw = q1.unbind(1)
    bx, by, bz, bw = q2.unbind(1)
    Q = torch.stack([aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx, aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz], 1)
    p = to_world(u, v, h) + nrm * (-(lo + bury * (hi - lo)) * D)[:, None]
    out = np.zeros(n, np.dtype([("p", "<f4", 3), ("s", "<f4"), ("q", "<f4", 4), ("v", "<u4")]))
    out["p"], out["s"], out["q"], out["v"] = p.cpu(), D.cpu(), Q.cpu(), (shape * 3 + lod).cpu()
    out = out[np.argsort(-(D / r).cpu().numpy())]                   # largest in the picture first
    out.tofile(A + "/instances.bin")
    files = [l["file"].split("/")[-1] for x in shapes for l in x["lod"]]
    open(A + "/variants.txt", "w").write("\n".join(files) + "\n")
    tri = np.array([l["triangles"] for x in shapes for l in x["lod"]])
    print(f"{n} instances, {len(files)} variants, sizes a/b/c {[(lod == k).sum().item() for k in range(3)]}, {tri[out['v']].sum() / 1e6:.0f} M triangles as instances")


def hillshade(H, h, L):
    gx = (H[1:-1, 2:] - H[1:-1, :-2]) / (2 * h)
    gy = (H[2:, 1:-1] - H[:-2, 1:-1]) / (2 * h)
    return ((-gx * L[0] - gy * L[1] + L[2]) / torch.sqrt(1 + gx ** 2 + gy ** 2)).clamp(0)


def shade(pre="syn", ks=(0, 1, 2, 3, 4, 6, 8, 10, 12)):
    from PIL import Image
    L = light()
    print("light", L, "elevation", math.degrees(math.asin(L[2])))
    im = []
    for k in ks:
        H = torch.from_numpy(np.load(f"{W}/{pre}_{k}.npy")).to(dev)
        if pre == "syn":
            H = H + terrain(k)
        s = hillshade(H, dx(k), L)
        s = F.avg_pool2d(s[None, None, 512:-510, 512:-510], 8)[0, 0]
        im.append((s.flip(0).cpu().numpy() / 0.45).clip(0, 1) ** (1 / 2.2) * 255)
    n = im[0].shape[0]
    cols = 3
    out = np.zeros(((len(im) + cols - 1) // cols * n, cols * n), np.uint8)
    for i, a in enumerate(im):
        out[i // cols * n:i // cols * n + n, i % cols * n:i % cols * n + n] = a
    Image.fromarray(out).save(f"{W}/shade_{pre}.jpg", quality=88)


if __name__ == "__main__":
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    c = {"craters": craters, "levels": levels, "place": place, "final": final, "mesh": mesh, "stones": stones}
    if sys.argv[1] == "all":
        for f in c.values():
            f()
    elif sys.argv[1] == "shade":
        shade(*sys.argv[2:3])
    else:
        c[sys.argv[1]]()
