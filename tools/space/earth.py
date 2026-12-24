#!/usr/bin/env python3
"""The Earth's maps for the night side: city lights, land and sea, relief, water, clouds. Files in assets/space/earth.

  earth.py world     night, day, height, water, clouds of the whole globe
  earth.py clouds    the world's clouds with the storm in them (after storm.py)
  earth.py water_inner   share of water at 122 m (needed by boats.py)
  earth.py region    10E..50E, 28N..52N at 15 arc seconds (after boats.py get)
  earth.py inner     23E..35E, 36.5N..45.5N at 122 m: the lights moved onto the streets of OpenStreetMap (after streets.py, boats.py get)
All maps are equirectangular, row 0 in the north, raw little endian without header. Sizes and scales: meta.json."""
import os, sys, time
import numpy as np
import rasterio
from rasterio.enums import Resampling
from rasterio.transform import from_bounds
from rasterio.warp import reproject
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../")

S = ROOT + "work/space/src/"
T = ROOT + "work/space/earth/"
OUT = ROOT + "assets/space/earth/"
WORLD, REGION, INNER = (-180, -90, 180, 90), (10, 28, 50, 52), (23, 36.5, 35, 45.5)     # west, south, east, north
NW = 655.35                       # night lights: 1.0 of the texture is this many nW / cm2 / sr
SEA = 11000.0                     # heights: metres = texel * 65535 - SEA


def save(name, a):
    os.makedirs(OUT, exist_ok=True)
    a.tofile(OUT + name + ".part")
    os.rename(OUT + name + ".part", OUT + name)
    print(f"  {name}: {a.shape[1]} x {a.shape[0]} {a.dtype} x {a.shape[2] if a.ndim > 2 else 1}, {a.nbytes / 1e6:.0f} MB", flush=True)


def warp(src, box, w, h, how=Resampling.average, band=1, dtype=np.float32, nodata=None, bounds=None):
    """a source file (or array with bounds) on a lon/lat grid"""
    out = np.zeros((h, w), dtype)
    kw = dict(dst_transform=from_bounds(*box, w, h), dst_crs="EPSG:4326", resampling=how, num_threads=10, src_nodata=nodata, dst_nodata=0 if nodata is not None else None)
    if isinstance(src, str):
        with rasterio.open(src) as d:
            tr = d.transform if d.crs else from_bounds(*bounds, d.width, d.height)
            reproject(rasterio.band(d, band) if d.crs else d.read(band), out, src_transform=tr, src_crs="EPSG:4326", **kw)
    else:
        reproject(src, out, src_transform=from_bounds(*bounds, src.shape[1], src.shape[0]), src_crs="EPSG:4326", **kw)
    return out


def clean(v, block=32):
    """airglow, snow, haze and moonlit clouds go to black, villages (0.6 nW and up) stay: first the even veil of the area is taken off
    (the darkest tenth of every 15 km, at most 0.9 nW), then what is under the threshold"""
    from scipy.ndimage import gaussian_filter, zoom
    v = np.nan_to_num(np.maximum(v, 0), nan=0)
    h, w = (n // block * block for n in v.shape)
    q = np.partition(v[:h, :w].reshape(h // block, block, w // block, block).transpose(0, 2, 1, 3).reshape(h // block, w // block, -1), block * block // 10, axis=2)[..., block * block // 10]
    q = zoom(gaussian_filter(np.minimum(q, .9), 1.2), block, order=1)
    q = np.pad(q, ((0, max(0, v.shape[0] - q.shape[0])), (0, max(0, v.shape[1] - q.shape[1]))), mode="edge")[:v.shape[0], :v.shape[1]]
    v = np.maximum(v - q, 0)
    t = np.clip((v - .30) / .45, 0, 1)
    return np.maximum(v - .25, 0) * t * t * (3 - 2 * t)


def boats(box, w, h, water):
    """lights at sea (fishing fleets, platforms) from Black Marble 2016; the radiance composite hides the oceans.
    Its 8 bit scale is about the square root of the radiance, 255 at 60 nW or so"""
    f = S + ("blackmarble/BlackMarble_2016_3km_gray_geo.tif" if box == WORLD else "blackmarble/BlackMarble_2016_C1_geo_gray.tif")
    g = warp(f, box, w, h, Resampling.average)
    v = np.maximum(g - 12, 0) / 243
    return v * v * 60 * water


def ships(box, w, h):
    """ships and fishing boats of one real night (boats.py), each as a small spot that holds the light the satellite measured"""
    a = np.load(T + "boats_2025-11-24.npz")["a"]
    out = np.zeros((h, w), np.float32)
    kx, ky = w / (box[2] - box[0]), h / (box[3] - box[1])
    area = (111.2 / ky) * (111.2 * np.cos(np.radians(41)) / kx)                      # km2 of a pixel
    for lo, la, e in a:
        e = min(float(e), 250.0) * .742 ** 2 / area
        s = max(.55, np.sqrt(e / (2 * np.pi * 420)))
        x, y, r = (lo - box[0]) * kx - .5, (box[3] - la) * ky - .5, int(4 * s) + 2
        i, j = np.arange(int(x) - r, int(x) + r + 1), np.arange(int(y) - r, int(y) + r + 1)
        i, j = i[(i >= 0) & (i < w)], j[(j >= 0) & (j < h)]
        g = np.exp(-((j[:, None] - y) ** 2 + (i[None, :] - x) ** 2) / (2 * s * s))
        if g.size:
            out[j[0]:j[-1] + 1, i[0]:i[-1] + 1] += e * g / (2 * np.pi * s * s)
    return out


def u16(v, scale):
    return np.clip(v * scale + .5, 0, 65535).astype("<u2")


def mask(box, w, h, over=4):
    """share of water, Natural Earth 1:10m coast and lakes"""
    import shapefile
    from rasterio.features import rasterize
    out = np.zeros((h, w), np.float32)
    shapes = lambda n: [s.__geo_interface__ for s in shapefile.Reader(f"{S}{n}/{n}.shp").iterShapes() if s.points]
    land, lakes = shapes("ne_10m_land") + shapes("ne_10m_minor_islands"), shapes("ne_10m_lakes")
    n = 8
    for i in range(n):
        a, b = h * i // n, h * (i + 1) // n
        y1, y0 = box[3] - (box[3] - box[1]) * a / h, box[3] - (box[3] - box[1]) * b / h
        tr = from_bounds(box[0], y0, box[2], y1, w * over, (b - a) * over)
        m = rasterize(((g, 1) for g in land), ((b - a) * over, w * over), transform=tr, dtype=np.uint8)
        m &= 1 - rasterize(((g, 1) for g in lakes), m.shape, transform=tr, dtype=np.uint8)
        out[a:b] = 1 - m.reshape(b - a, over, w, over).mean((1, 3))
    return out


def look(name, a, gamma=1.0):
    from PIL import Image
    os.makedirs(T, exist_ok=True)
    Image.fromarray((np.clip(a, 0, 1) ** gamma * 255).astype(np.uint8)).save(T + name + ".jpg", quality=90)


def world():
    t = time.time()
    w = mask(WORLD, 16384, 8192, 2)
    save("water_world_lin.r8", (w.reshape(4096, 2, 8192, 2).mean((1, 3)) * 255 + .5).astype(np.uint8))
    v = clean(warp(S + "mvnl/SVDNB_npp_2025.tif", WORLD, 16384, 8192, nodata=-9999.0))
    b = boats(WORLD, 16384, 8192, (w > .9).astype(np.float32))
    v = np.maximum(v, b)
    print(f"  night: max {v.max():.0f}, over {NW:.0f}: {(v > NW).sum()}, lit {np.mean(v > .05):.3f}, at sea {np.mean(b > .05):.4f}, {time.time() - t:.0f} s")
    save("night_world_lin.r16", u16(v, 65535 / NW))
    look("night", np.sqrt(v[::4, ::4] / 60))
    im = np.stack([warp(S + "bmng/world.200412.3x21600x10800.jpg", WORLD, 8192, 4096, band=k, bounds=WORLD) for k in (1, 2, 3)], -1)
    save("day_world.rgba8", np.concatenate([np.clip(im + .5, 0, 255), np.full(im.shape[:2] + (1,), 255)], -1).astype(np.uint8))
    look("day", im[::2, ::2] / 255)
    z = warp(S + "etopo/ETOPO_2022_v1_60s_N90W180_surface.tif", WORLD, 8192, 4096)
    save("height_world_lin.r16", u16(z + SEA, 1))
    c = np.concatenate([rasterio.open(f"{S}clouds/cloud.{k}.2001210.21600x21600.png").read(1) for k in "WE"], 1)
    c = warp(c.astype(np.float32), WORLD, 16384, 8192, bounds=WORLD)
    np.save(T + "clouds.npy", c.astype(np.float32))
    print(f"  {time.time() - t:.0f} s")


def clouds():
    """NASA's cloud picture without its seam at Greenwich and its empty poles, thinner, and with our storm in its place"""
    from scipy.ndimage import gaussian_filter, map_coordinates
    import storm
    c = np.load(T + "clouds.npy") / 255
    H, W = c.shape
    lat = 90 - (np.arange(H) + .5) * 180 / H
    # where the two halves disagree at the seam, both thin out towards it: a gap between two cloud fields, ragged like any other
    rng = np.random.default_rng(3)
    m, n = W // 2, 1100
    step = gaussian_filter(np.abs(c[:, m] - c[:, m - 1]), 25)
    usual = gaussian_filter(np.abs(c[:, m - 40:m + 40][:, 1:] - c[:, m - 40:m + 40][:, :-1]).mean(1), 25)
    bad = np.clip((step - 1.6 * usual - .004) / .012, 0, 1)
    bad = gaussian_filter(bad, 60)[:, None]
    wob = sum(w * (lambda q: q / q.std())(gaussian_filter(rng.normal(size=(H, 2 * n)), sg)) for w, sg in ((150, 60), (80, 22), (40, 8), (16, 3)))
    x = np.abs(np.arange(2 * n) - n + .5)
    t = np.clip((x - 60 + wob * np.clip(x / 200, 0, 1)) / 520, 0, 1)
    c[:, m - n:m + n] *= 1 - np.clip(bad * 1.5, 0, 1) * (1 - t * t * (3 - 2 * t))
    print("  seam repaired in", round(float((bad > .3).mean() * 180), 1), "degrees of latitude")
    # the poles, which the picture leaves empty: the sky of the nearest known latitude, turned and faded
    for s in (1, -1):
        for edge, off in ((66, 2900), (61, 7300)):
            i = np.nonzero(s * lat > edge)[0]
            src = np.clip((90 - s * (2 * edge - s * lat[i])) / 180 * H, 0, H - 1).astype(int)
            fill = np.roll(c[src], off, 1)
            t = np.clip((s * lat[i] - edge) / 14, 0, 1)[:, None]
            c[i] = np.maximum(c[i], fill * t * .8 * np.clip((92 - s * lat[i]) / 12, 0, 1)[:, None])
    # contrast: haze goes, so that city lights stay visible between the clouds
    c = np.clip((c - .10) / .82, 0, 1) ** 1.25
    # the storm: its optical depth as this map would show it
    z, b, q = storm.load()
    q = q.reshape(4096, 2, 4096, 2).mean((1, 3))
    a = .15 * q / (2 + .15 * q)
    p0, l0 = np.radians(41.0), np.radians(28.98)
    j0, j1, i0, i1 = [int(v) for v in ((90 - 47.6) / 180 * H, (90 - 34.2) / 180 * H, (180 + 19) / 360 * W, (180 + 39) / 360 * W)]
    la, lo = np.radians(lat[j0:j1])[:, None], np.radians((np.arange(i0, i1) + .5) * 360 / W - 180)[None, :]
    cc = np.sin(p0) * np.sin(la) + np.cos(p0) * np.cos(la) * np.cos(lo - l0)
    g = np.arccos(np.clip(cc, -1, 1))
    f = 6371.0 * g / np.maximum(np.sin(g), 1e-9)
    e, nn = f * np.cos(la) * np.sin(lo - l0), f * (np.cos(p0) * np.sin(la) - np.sin(p0) * np.cos(la) * np.cos(lo - l0))
    s = map_coordinates(gaussian_filter(a, 2.4), [(.5 - nn / 1200) * 4096 - .5, (e / 1200 + .5) * 4096 - .5], order=1, cval=0)
    d = np.clip((600 - np.maximum(np.abs(e), np.abs(nn))) / 90, 0, 1)
    d = d * d * (3 - 2 * d)
    c[j0:j1, i0:i1] = np.maximum(c[j0:j1, i0:i1] * (1 - d), s)
    save("clouds_world_lin.r8", np.clip(c * 255 + .5, 0, 255).astype(np.uint8))
    look("clouds", c[::4, ::4])
    look("clouds_med", c[j0 - 500:j1 + 500, i0 - 900:i1 + 900])


def sea_region():
    """share of water at 15 arc seconds from the 30 m Landsat record; the open sea, which it leaves out, from the coast line"""
    f = T + "water_region.npy"
    if not os.path.exists(f):
        os.makedirs(T, exist_ok=True)
        out = np.zeros((5760, 9600), np.float32)
        known = np.zeros((5760, 9600), np.float32)
        for lon in (10, 20, 30, 40):
            for top in (30, 40, 50, 60):
                with rasterio.open(f"{S}gsw/occurrence_{lon}E_{top}Nv1_4_2021.tif") as d:
                    y1, y0 = min(top, 52), max(top - 10, 28)
                    rows = round((y1 - y0) * 240)
                    if rows <= 0:
                        continue
                    a = d.read(1, window=((round((top - y1) * 4000), round((top - y0) * 4000)), (0, 40000)))
                    n = a.shape[0]
                    r = (np.arange(n) * rows // n)
                    q = (np.arange(40000) * 2400 // 40000)
                    cnt = np.add.reduceat(np.add.reduceat((a <= 100).astype(np.float32), np.searchsorted(r, np.arange(rows)), 0), np.searchsorted(q, np.arange(2400)), 1)
                    wet = np.add.reduceat(np.add.reduceat(((a >= 50) & (a <= 100)).astype(np.float32), np.searchsorted(r, np.arange(rows)), 0), np.searchsorted(q, np.arange(2400)), 1)
                    s = (slice(round((52 - y1) * 240), round((52 - y1) * 240) + rows), slice((lon - 10) * 240, (lon - 10) * 240 + 2400))
                    out[s], known[s] = wet / np.maximum(cnt, 1), cnt / cnt.max()
        ne = mask(REGION, 9600, 5760)
        out = np.where((known < .5) | (ne > .97), np.maximum(ne, out), out)
        np.save(f, out)
    return np.load(f)


def region():
    t = time.time()
    W, H = 9600, 5760
    w = sea_region()
    save("water_region_lin.r8", (w * 255 + .5).astype(np.uint8))
    v = clean(warp(S + "mvnl/SVDNB_npp_2025.tif", REGION, W, H, Resampling.cubic, nodata=-9999.0))
    b = boats(REGION, W, H, (w > .95).astype(np.float32))
    v = np.maximum(np.maximum(v, b), ships(REGION, W, H))
    save("night_region_lin.r16", u16(v, 65535 / NW))
    look("night_region", np.sqrt(v[::3, ::3] / 60))
    with rasterio.open(S + "bmng/world.200412.3x21600x21600.C1.jpg") as d:
        im = d.read(window=((9120, 14880), (2400, 12000))).transpose(1, 2, 0)
    save("day_region.rgba8", np.concatenate([im, np.full(im.shape[:2] + (1,), 255, np.uint8)], -1))
    look("day_region", im[::3, ::3] / 255)
    z = np.zeros((H, W), np.float32)
    for top in (30, 45, 60):
        for lon in (0, 15, 30, 45):
            with rasterio.open(f"{S}etopo15/ETOPO_2022_v1_15s_N{top}E{lon:03d}_surface.tif") as d:
                a = d.read(1)
            for (y0, y1, x0, x1) in [(max(28, top - 15), min(52, top), max(10, lon), min(50, lon + 15))]:
                if y1 > y0 and x1 > x0:
                    z[round((52 - y1) * 240):round((52 - y0) * 240), round((x0 - 10) * 240):round((x1 - 10) * 240)] = a[round((top - y1) * 240):round((top - y0) * 240), round((x0 - lon) * 240):round((x1 - lon) * 240)]
    save("height_region_lin.r16", u16(z + SEA, 1))
    look("height_region", np.clip(z[::3, ::3] / 3000, 0, 1), .6)
    print(f"  height {z.min():.0f}..{z.max():.0f} m, {time.time() - t:.0f} s")


def water_inner():
    """share of water at 122 m, from the 30 m Landsat record; open sea from the coast line"""
    f = T + "water_inner.npy"
    if not os.path.exists(f):
        N = 8192
        wet, known = np.zeros((N, N), np.float32), np.zeros((N, N), np.float32)
        for lon in (20, 30):
            for top in (40, 50):
                with rasterio.open(f"{S}gsw/occurrence_{lon}E_{top}Nv1_4_2021.tif") as d:
                    a = d.read(1)
                box = (lon, top - 10, lon + 10, top)
                for out, m in ((wet, (a >= 50) & (a <= 100)), (known, a <= 100)):
                    out += warp(m.astype(np.uint8) * 100, INNER, N, N, Resampling.average, bounds=box) / 100
        ne = mask(INNER, N, N, 2)
        w = wet / np.maximum(known, .01)
        np.save(f, np.where(known < .5, ne, np.clip(w, 0, 1)).astype(np.float32))
    return np.load(f)


def inner():
    """the satellite sees 460 m spots; the lamps stand along streets. Start from the streets, ask what the satellite would have seen, correct,
    repeat (Richardson and Lucy): the light of every quarter stays as measured, only its place within the spot becomes sharp"""
    import storm
    import torch
    t, N = time.time(), 8192
    px = 111195 * (INNER[3] - INNER[1]) / N / 1000                                    # km
    dev = "cuda"
    G = lambda x: x.to(dev)
    w = G(torch.from_numpy(water_inner()))
    save("water_inner_lin.r8", (w * 255 + .5).to(torch.uint8).cpu().numpy())
    raw = warp(S + "mvnl/SVDNB_npp_2025.tif", INNER, N, N, Resampling.cubic, nodata=-9999.0)
    R = G(torch.from_numpy(clean(raw, 128)))
    K = lambda x: storm.blur(x, .42, px)
    # the source hides water and with it a strip of the shore: nothing was measured there, so nothing is asked for there
    sea = torch.nn.functional.max_pool2d((storm.blur(w, .15, px) > .4).float()[None, None], 13, 1, 6)[0, 0]
    seen = 1 - ((G(torch.from_numpy(raw)) < .02).float() * sea)
    seen = seen * (w < .6).float()
    W = G(torch.from_numpy(np.load(ROOT + "work/space/streets/weight.npy")))
    W = W * torch.exp(.38 * storm.noise(N, int(N * px / .33), 1) + .30 * storm.noise(N, int(N * px / 1.3), 2))      # no two streets have the same lamps
    g = torch.Generator(device=dev).manual_seed(5)
    rnd = lambda p: (torch.rand((N, N), generator=g, device=dev) < p).float()
    W = W * (1 + 5 * rnd(.004))                                                       # squares, petrol stations, floodlights
    farm = rnd(.02) * 50 + .15                                                        # light without a street on the map: single lamps
    x = W + (.04 * storm.blur(W, .9, px) + farm) * (1 - w).clamp(min=0) ** 2 + 1e-5
    norm = K(seen).clamp(min=.03)
    for _ in range(12):
        x = x * K(seen * R / K(x).clamp(min=1e-4)) / norm * (K(seen) > .03).float()
    err = ((K(x) - R).abs() * seen).sum() / (R * seen).sum()
    x = x * storm.ss(.02, .25, storm.blur(R * seen, .6, px) / storm.blur(seen, .6, px).clamp(min=.05))
    print(f"  light kept: {float((x * (1 - w)).sum() / (R * seen).sum()):.3f}, satellite's view differs by {float(err):.3f}, brightest {float(x.max()):.0f}, over {NW:.0f}: {int((x > NW).sum())}")
    v = np.maximum(x.cpu().numpy(), ships(INNER, N, N))
    save("night_inner_lin.r16", u16(v, 65535 / NW))
    i, j = int((INNER[3] - 41.03) / 9 * N), int((29.0 - INNER[0]) / 12 * N)
    look("inner_ist", np.sqrt(v[i - 540:i + 540, j - 960:j + 960] / 160))
    r = warp(clean(warp(S + "mvnl/SVDNB_npp_2025.tif", INNER, N, N, Resampling.nearest, nodata=-9999.0)), INNER, N, N, Resampling.nearest, bounds=INNER)
    look("inner_ist_raw", np.sqrt(r[i - 540:i + 540, j - 960:j + 960] / 160))
    look("inner_all", np.sqrt(v.reshape(N // 4, 4, N // 4, 4).mean((1, 3)) / 60))
    print(f"  {time.time() - t:.0f} s, {torch.cuda.max_memory_allocated() / 1e9:.1f} GB")


if __name__ == "__main__":
    os.makedirs(T, exist_ok=True)
    for c in sys.argv[1:]:
        globals()[c]()
