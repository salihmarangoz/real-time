#!/usr/bin/env python3
"""Location scouting on the Moon: find spots near the south pole where the Earth stands low over dramatic relief.
ground_scout.py dem            read the 20 m LOLA map window (once)
ground_scout.py search         rank spots by their horizon, save spots.json
ground_scout.py render N       quick pictures of the best N spots (contact sheet)"""
import os, sys, json
import numpy as np
import torch
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../")

W = ROOT + "work/space/ground"
R = 1737400.0
URL = ROOT + "work/space/src/lola/LDEM_80S_20MPP_ADJ.TIF"
X0, X1, Y0, Y1, PX = -200000, 200000, -20000, 300000, 20.0
dev = "cuda"


def dem():
    import rasterio
    from rasterio.windows import from_bounds
    os.makedirs(W, exist_ok=True)
    with rasterio.open(URL) as d:
        print(d.shape, d.bounds, d.transform, d.nodata)
        w = from_bounds(X0, Y0, X1, Y1, d.transform)
        a = d.read(1, window=w).astype(np.float32)
    print(a.shape, a.min(), a.max())
    np.save(W + "/dem20.npy", a)


def load():
    a = torch.from_numpy(np.load(W + "/dem20.npy")).to(dev)
    return a


def frame(x, y):
    """map x, y [m] -> unit normal, east-like and north-like tangent vectors (world: X to lon 0, Y to lon 90 E, Z north)"""
    r = torch.hypot(x, y)
    colat = 2 * torch.atan(r / (2 * R))  # from the south pole
    lon = torch.atan2(x, y)
    n = torch.stack([torch.sin(colat) * torch.cos(lon), torch.sin(colat) * torch.sin(lon), -torch.cos(colat)], -1)
    # tangent along growing colatitude (northwards) and eastwards
    north = torch.stack([torch.cos(colat) * torch.cos(lon), torch.cos(colat) * torch.sin(lon), torch.sin(colat)], -1)
    east = torch.stack([-torch.sin(lon), torch.cos(lon), torch.zeros_like(lon)], -1)
    return n, north, east, colat, lon


def sample(a, x, y):
    u = (x - X0) / PX - 0.5
    v = (Y1 - y) / PX - 0.5
    g = torch.stack([u / (a.shape[1] - 1) * 2 - 1, v / (a.shape[0] - 1) * 2 - 1], -1)
    s = g.shape[:-1]
    return torch.nn.functional.grid_sample(a[None, None], g.reshape(1, 1, -1, 2), align_corners=True, padding_mode="border")[0, 0, 0].reshape(s)


def world(a, x, y, h=0.0):
    n = frame(x, y)[0]
    return n * (R + sample(a, x, y) + h)[..., None]


def earth(lib_lon=0.0, lib_lat=0.0):
    l, b = np.radians(lib_lon), np.radians(lib_lat)
    return torch.tensor([np.cos(b) * np.cos(l), np.cos(b) * np.sin(l), np.sin(b)], dtype=torch.float32, device=dev)


# areas (km, polar stereographic) with real terrain models at 5 m: shape from shading (Bertone et al. 2026) and LOLA (Barker et al. 2021)
AREAS = {"Malapert massif": (-11, 111, 10, 132), "Leibnitz beta": (60, 105, 86, 131), "Nobile rim 1": (74, 100, 94, 120),
         "Haworth": (-52.9, 75.6, -23.1, 105.4), "Nobile rim 2": (147, 85, 167, 105), "Amundsen rim": (154, 51.5, 174, 71.5)}


def search(areas=False):
    a = load()
    st = 100.0 if areas else 200.0
    gx = torch.arange(-110000, 175001, st, device=dev)
    gy = torch.arange(50000, 235001, st, device=dev)
    keep = torch.full((gy.numel(), gx.numel()), not areas, dtype=torch.bool, device=dev)
    for x0, y0, x1, y1 in AREAS.values() if areas else []:
        keep |= ((gy > y0 * 1000 + 1500) & (gy < y1 * 1000 - 1500))[:, None] & ((gx > x0 * 1000 + 1500) & (gx < x1 * 1000 - 1500))
    iy, ix = torch.nonzero(keep, as_tuple=True)
    PX_, PY_ = gx[ix], gy[iy]
    E = earth()
    az = torch.deg2rad(torch.arange(-60, 61, 2.5, device=dev))
    d = torch.exp(torch.linspace(np.log(60.0), np.log(120000.0), 150, device=dev))
    out = []
    for x, y in zip(PX_.split(8000), PY_.split(8000)):
        n, north, east, colat, lon = frame(x, y)
        h0 = sample(a, x, y)
        el = torch.asin((n * E).sum(-1))
        # azimuth of the Earth against local north (map direction away from the pole)
        aE = torch.atan2((E * east).sum(-1), (E * north).sum(-1))
        hor = torch.full((x.numel(), az.numel()), -9.0, device=dev)
        dist = torch.zeros_like(hor)
        for i in range(az.numel()):
            t = aE + az[i]
            # map direction: north = outwards (x,y)/r, east = perpendicular
            ox, oy = torch.sin(lon), torch.cos(lon)
            dx = torch.cos(t) * ox + torch.sin(t) * oy
            dy = torch.cos(t) * oy - torch.sin(t) * ox
            px = x[:, None] + dx[:, None] * d
            py = y[:, None] + dy[:, None] * d
            hh = sample(a, px, py)
            ang = torch.atan2(hh - h0[:, None] - 1.7 - d ** 2 / (2 * R), d.expand_as(hh))
            m, k = ang.max(1)
            hor[:, i] = m
            dist[:, i] = d[k]
        e = 20.0
        gx = (sample(a, x + e, y) - sample(a, x - e, y)) / (2 * e)
        gy = (sample(a, x, y + e) - sample(a, x, y - e)) / (2 * e)
        slope = torch.rad2deg(torch.atan(torch.hypot(gx, gy)))
        out.append(torch.cat([torch.stack([x, y, h0, torch.rad2deg(el), slope], 1), torch.rad2deg(hor), dist], 1).cpu())
    o = torch.cat(out).numpy()
    np.save(W + "/horizons.npy", o)
    rank(o)


def rank(o=None):
    if o is None:
        o = np.load(W + "/horizons.npy")
    na = (o.shape[1] - 5) // 2
    az = np.arange(-60, 60.1, 2.5)
    x, y, h, el, slope = o[:, :5].T
    H, D = o[:, 5:5 + na], o[:, 5 + na:]
    c = np.abs(az) <= 2.6
    gap = el - H[:, c].max(1)          # free sky below the Earth
    far = D[:, c].min(1)
    L, Rr = H[:, (az >= -45) & (az <= -7)], H[:, (az >= 7) & (az <= 45)]
    dL, dR = D[:, (az >= -45) & (az <= -7)], D[:, (az >= 7) & (az <= 45)]
    # mountains count when they are far enough to be mountains, not a near bank
    mL = np.where(dL > 1500, L, 0).max(1)
    mR = np.where(dR > 1500, Rr, 0).max(1)
    nearbank = np.where(D < 700, H, -9).max(1)
    ok = (gap > 0.8) & (gap < 5) & (slope < 9) & (nearbank < el + 1)
    s = (np.minimum(mL, 16) + np.minimum(mR, 16) + 1.2 * np.minimum(np.minimum(mL, mR), 10) - 0.8 * np.abs(gap - 1.8) + np.minimum(far, 40000) / 10000) * ok
    order = np.argsort(-s)
    pick = []
    for i in order:
        if s[i] <= 0 or len(pick) >= 60:
            break
        if all(np.hypot(x[i] - x[j], y[i] - y[j]) > 4000 for j in pick):
            pick.append(i)
    spots = []
    for i in pick:
        r = np.hypot(x[i], y[i])
        lat = -90 + 2 * np.degrees(np.arctan(r / (2 * R)))
        spots.append(dict(x=float(x[i]), y=float(y[i]), h=float(h[i]), lat=float(lat), lon=float(np.degrees(np.arctan2(x[i], y[i]))),
                          el=float(el[i]), gap=float(gap[i]), mL=float(mL[i]), mR=float(mR[i]), far=float(far[i]), slope=float(slope[i]), score=float(s[i])))
        if len(spots) <= 25:
            print(len(spots) - 1, " ".join(f"{k}={v:.2f}" if abs(v) < 1000 else f"{k}={v:.0f}" for k, v in spots[-1].items()))
    json.dump(spots, open(W + "/spots.json", "w"))


def notch():
    """spots where two mountains leave a gap right under the Earth. The Moon's libration in longitude (up to 7.9 deg) may turn the Earth's azimuth."""
    a = load()
    lit = sunmap(a)
    o = np.load(W + "/horizons.npy")
    na = (o.shape[1] - 5) // 2
    az = np.arange(-60, 60.1, 2.5)
    x, y, h, el, slope = o[:, :5].T
    H, D = o[:, 5:5 + na], o[:, 5 + na:]
    best = np.zeros(len(o), np.float32)
    turn = np.zeros(len(o), np.float32)
    for t in np.arange(-7.5, 7.6, 2.5):
        r = az - t
        n = H[:, np.abs(r) < 2.6].max(1)
        L = np.where(D[:, (r <= -7) & (r >= -32)] > 1200, H[:, (r <= -7) & (r >= -32)], -5).max(1) - n
        Rr = np.where(D[:, (r >= 7) & (r <= 32)] > 1200, H[:, (r >= 7) & (r <= 32)], -5).max(1) - n
        gap = el - n
        near = np.where(D < 600, H, -9)[:, np.abs(r) < 35].max(1)
        s = (np.minimum(L, 9) + np.minimum(Rr, 9) + 2 * np.minimum(np.minimum(L, Rr), 6)) * (gap > 1.2) * (gap < 4.0) * (slope < 9) * (near < 2)
        k = s > best
        best[k], turn[k] = s[k], t
    lm = sample(lit, torch.tensor(x, device=dev), torch.tensor(y, device=dev)).cpu().numpy()
    best *= (lm > 0.12)
    order = np.argsort(-best)
    pick = []
    for i in order:
        if len(pick) >= 36 or best[i] <= 0:
            break
        if all(np.hypot(x[i] - x[j], y[i] - y[j]) > 2500 for j in pick):
            pick.append(i)
    spots = []
    for i in pick:
        lat = -90 + 2 * np.degrees(np.arctan(np.hypot(x[i], y[i]) / (2 * R)))
        spots.append(dict(x=float(x[i]), y=float(y[i]), h=float(h[i]), lat=float(lat), lon=float(np.degrees(np.arctan2(x[i], y[i]))), el=float(el[i]),
                          turn=float(turn[i]), gap=0.0, mL=0.0, mR=0.0, yaw=0.0, score=float(best[i])))
        print(len(spots) - 1, " ".join(f"{k}={v:.2f}" if abs(v) < 1000 else f"{k}={v:.0f}" for k, v in spots[-1].items() if k not in ("gap", "mL", "mR", "yaw")))
    json.dump(spots, open(W + "/spots.json", "w"))


def pano():
    """second pass: for spots with a free Earth, how much lit relief stands above eye level in the frame around it"""
    a = load()
    o = np.load(W + "/horizons.npy")
    na = (o.shape[1] - 5) // 2
    azh = np.arange(-60, 60.1, 2.5)
    H, D = o[:, 5:5 + na], o[:, 5 + na:]
    gap = o[:, 3] - H[:, np.abs(azh) <= 2.6].max(1)
    near = np.where(D < 500, H, -9).max(1)
    m = (gap > 0.7) & (gap < 4.5) & (o[:, 4] < 10) & (near < o[:, 3] + 1) & (H.max(1) > 6)
    o = o[m]
    print(len(o), "spots with a free Earth")
    x = torch.tensor(o[:, 0], device=dev)
    y = torch.tensor(o[:, 1], device=dev)
    az = torch.deg2rad(torch.arange(-88, 89, 4.0, device=dev))
    el = torch.deg2rad(torch.arange(0.25, 18, 0.5, device=dev))
    d = torch.exp(torch.linspace(np.log(200.0), np.log(120000.0), 220, device=dev))
    E = earth()
    lit = sunmap(a)
    res = []
    for i in range(0, len(o), 256):
        X, Y = x[i:i + 256], y[i:i + 256]
        n, north, east, colat, lon = frame(X, Y)
        h0 = sample(a, X, Y) + 1.7
        aE = torch.atan2((E * east).sum(-1), (E * north).sum(-1))
        t = aE[:, None] + az
        ox, oy = torch.sin(lon)[:, None], torch.cos(lon)[:, None]
        dx, dy = torch.cos(t) * ox + torch.sin(t) * oy, torch.cos(t) * oy - torch.sin(t) * ox
        px, py = X[:, None, None] + dx[..., None] * d, Y[:, None, None] + dy[..., None] * d
        ang = torch.atan2(sample(a, px, py) - h0[:, None, None] - d ** 2 / (2 * R), d.expand(px.shape))
        run = torch.cummax(ang, -1)[0]
        # first distance where the running horizon exceeds each elevation
        k = torch.searchsorted(run.contiguous(), el.expand(*run.shape[:2], -1).contiguous())
        hit = k < d.numel()
        k = k.clamp(max=d.numel() - 1)
        hx, hy = torch.gather(px, 2, k), torch.gather(py, 2, k)
        b = torch.where(hit, sample(lit, hx, hy), 0.0)
        res.append(torch.cat([b.sum(2), hit.float().sum(2), d[k].mul(hit).sum(2) / hit.sum(2).clamp(min=1)], 1).cpu())
    r = torch.cat(res).numpy()
    n = az.numel()
    B, C, F = r[:, :n], r[:, n:2 * n], r[:, 2 * n:]
    A = np.rad2deg(az.cpu().numpy())
    wF = (np.abs(A) < 34)
    wL, wR = (A <= -26) & (A >= -70), (A >= 26) & (A <= 70)
    side = np.maximum(B[:, wL].mean(1), B[:, wR].mean(1))
    sil = C[:, wF].mean(1)
    s = side + 0.6 * B[:, wF].mean(1) + 0.15 * np.minimum(sil, 14)
    np.savez(W + "/pano.npz", o=o, B=B, C=C, s=s)
    order = np.argsort(-s)
    pick = []
    for i in order:
        if len(pick) >= 60:
            break
        if all(np.hypot(o[i, 0] - o[j, 0], o[i, 1] - o[j, 1]) > 1500 for j in pick):
            pick.append(i)
    spots = []
    g = gap[m]
    for i in pick:
        lat = -90 + 2 * np.degrees(np.arctan(np.hypot(o[i, 0], o[i, 1]) / (2 * R)))
        left = B[i, wL].mean() > B[i, wR].mean()
        spots.append(dict(x=float(o[i, 0]), y=float(o[i, 1]), h=float(o[i, 2]), lat=float(lat), lon=float(np.degrees(np.arctan2(o[i, 0], o[i, 1]))),
                          area=next((k for k, (x0, y0, x1, y1) in AREAS.items() if x0 <= o[i, 0] / 1000 <= x1 and y0 <= o[i, 1] / 1000 <= y1), ""),
                          el=float(o[i, 3]), gap=float(g[i]), mL=float(B[i, wL].mean()), mR=float(B[i, wR].mean()), yaw=-26.0 if left else 26.0, score=float(s[i])))
        if len(spots) <= 30:
            print(len(spots) - 1, " ".join(f"{k}={v}" if isinstance(v, str) else f"{k}={v:.2f}" if abs(v) < 1000 else f"{k}={v:.0f}" for k, v in spots[-1].items()))
    json.dump(spots, open(W + "/spots.json", "w"))


def sunmap(a):
    """brightness of the ground lit from the Earth, with cast shadows (1 = fully lit, facing the light), on the map grid"""
    f = W + "/lit20.npy"
    if os.path.exists(f):
        return torch.from_numpy(np.load(f)).to(dev)
    E = earth()
    out = torch.zeros_like(a)
    for r0 in range(0, a.shape[0], 400):
        yy = Y1 - (torch.arange(r0, min(r0 + 400, a.shape[0]), device=dev) + .5) * PX
        xx = X0 + (torch.arange(a.shape[1], device=dev) + .5) * PX
        y, x = torch.meshgrid(yy, xx, indexing="ij")
        n, north, east, colat, lon = frame(x, y)
        h0 = sample(a, x, y)
        e = 30.0
        gx = (sample(a, x + e, y) - sample(a, x - e, y)) / (2 * e)
        gy = (sample(a, x, y + e) - sample(a, x, y - e)) / (2 * e)
        En, Ee, Eu = (E * north).sum(-1), (E * east).sum(-1), (E * n).sum(-1)
        ox, oy = torch.sin(lon), torch.cos(lon)
        lx, ly = En * ox + Ee * oy, En * oy - Ee * ox  # light in map axes
        nl = (-gx * lx - gy * ly + Eu) / torch.sqrt(1 + gx ** 2 + gy ** 2)
        hl = torch.hypot(lx, ly)
        s = torch.ones_like(nl)
        for d in torch.exp(torch.linspace(np.log(40.0), np.log(90000.0), 110)).tolist():
            hh = sample(a, x + lx / hl * d, y + ly / hl * d) - d * d / (2 * R)
            s = torch.minimum(s, ((Eu / hl * d + h0 - hh) / d / 0.012 + 0.5).clamp(0, 1))
        out[r0:r0 + 400] = nl.clamp(0) ** 0.6 * s
    np.save(f, out.cpu().numpy())
    return out


def picture(a, x, y, w=640, h=360, fov=60.0, yaw=0.0, pitch=0.0, lift=1.7, amb=0.03, turn=0.0):
    """heightfield ray march from a spot towards the Earth, lit by the Earth direction, with shadows"""
    x = torch.tensor([x], device=dev, dtype=torch.float32)
    y = torch.tensor([y], device=dev, dtype=torch.float32)
    n, north, east, colat, lon = [v[0] for v in frame(x, y)]
    E = earth(lib_lon=turn)
    aE = torch.atan2((E * east).sum(), (E * north).sum()) + np.radians(yaw)
    f = torch.cos(aE) * north + torch.sin(aE) * east
    s = torch.linalg.cross(f, n)
    fp = f * np.cos(np.radians(pitch)) + n * np.sin(np.radians(pitch))
    up = torch.linalg.cross(s, fp)
    t = np.tan(np.radians(fov / 2))
    u = (torch.arange(w, device=dev) + .5) / w * 2 - 1
    v = 1 - (torch.arange(h, device=dev) + .5) / h * 2
    vv, uu = torch.meshgrid(v, u, indexing="ij")
    rd = torch.nn.functional.normalize(fp + uu[..., None] * t * s + vv[..., None] * t * h / w * up, dim=-1).reshape(-1, 3).double()
    ro = (n.double() * (R + sample(a, x, y)[0].double() + lift))

    def height(p):
        r = p.norm(dim=-1)
        q = p / r[..., None]
        colat = torch.acos((-q[..., 2]).clamp(-1, 1))
        lo = torch.atan2(q[..., 1], q[..., 0])
        rr = 2 * R * torch.tan(colat / 2)
        mx, my = rr * torch.sin(lo), rr * torch.cos(lo)
        return r - R - sample(a, mx.float(), my.float()).double(), mx, my

    def march(o, d, t0, t1, steps):
        T = torch.exp(torch.linspace(np.log(t0), np.log(t1), steps, device=dev, dtype=torch.float64))
        hit = torch.full((d.shape[0],), float("inf"), device=dev, dtype=torch.float64)
        prev = None
        tp = torch.zeros(d.shape[0], device=dev, dtype=torch.float64)
        for k in range(steps):
            c, _, _ = height(o + d * T[k])
            if prev is not None:
                new = (c < 0) & (prev >= 0) & torch.isinf(hit)
                hit = torch.where(new, tp + (T[k] - tp) * prev / (prev - c + 1e-9), hit)
            else:
                hit = torch.where(c < 0, T[k] * torch.ones_like(hit), hit)
            prev, tp = c, T[k] * torch.ones_like(hit)
        return hit
    th = march(ro, rd, 2.0, 200000.0, 1400)
    ok = torch.isfinite(th)
    p = ro + rd * torch.where(ok, th, torch.ones_like(th))[:, None]
    _, mx, my = height(p)
    e = torch.clamp(th * 0.002, 10, 200).nan_to_num(10, 10, 10)
    P = lambda ax, ay: world(a, ax.float(), ay.float()).double()
    N = torch.linalg.cross(P(mx + e, my) - P(mx - e, my), P(mx, my + e) - P(mx, my - e))
    N = torch.nn.functional.normalize(N, dim=-1)
    N = N * torch.sign((N * p).sum(-1, keepdim=True))
    L = E.double()
    lit = torch.isinf(march(p + N * 3.0, L.expand_as(p), 15.0, 100000.0, 500))
    nl = (N * L).sum(-1).clamp(0)
    nv = (N * -rd).sum(-1).clamp(1e-3)
    # Lommel-Seeliger, the Moon's scattering law
    c = lit * nl / (nl + nv) * 1.0 + amb * (0.5 + 0.5 * (N * n.double()).sum(-1))
    c = torch.where(ok, c, 0.0)
    # Earth disc, 1.9 degrees wide with a bright rim
    ca = torch.rad2deg(torch.acos((rd * L).sum(-1).clamp(-1, 1)))
    c = torch.where(~ok & (ca < 0.95), torch.where(ca > 0.85, 1.0, 0.0), c)
    return (c.clamp(0, 1) ** (1 / 2.2)).reshape(h, w).float()


def render(n, fov=60.0):
    from PIL import Image, ImageDraw
    a = load()
    sp = json.load(open(W + "/spots.json"))[:n]
    cols = 3
    im = Image.new("L", (cols * 640, (len(sp) + cols - 1) // cols * 360))
    for k, s in enumerate(sp):
        g = (picture(a, s["x"], s["y"], fov=fov, pitch=4, yaw=s.get("yaw", 0), turn=s.get("turn", 0)).cpu().numpy() * 255).astype(np.uint8)
        t = Image.fromarray(g)
        ImageDraw.Draw(t).text((5, 5), f"{k} {s.get('area', '')} lat {s['lat']:.2f} lon {s['lon']:.2f} el {s['el']:.1f} gap {s['gap']:.1f} L {s['mL']:.1f} R {s['mR']:.1f}", fill=255)
        im.paste(t, (k % cols * 640, k // cols * 360))
    im.save(W + "/spots.jpg", quality=88)


if __name__ == "__main__":
    c = sys.argv[1]
    if c == "render":
        render(int(sys.argv[2]), float(sys.argv[3]) if len(sys.argv) > 3 else 60.0)
    else:
        {"dem": dem, "search": search, "rank": rank, "pano": pano, "areas": lambda: search(True), "notch": notch}[c]()
