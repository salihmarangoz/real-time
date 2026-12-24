#!/usr/bin/env python3
"""Streets and lit places of OpenStreetMap as a map of where lamps stand (weight for earth.py inner).
streets.py extract COUNTRY    one country's file -> lines and areas
streets.py weight             all of them -> work/space/streets/weight.npy, metres of lit street per pixel, weighted by how bright its lamps are"""
import glob, os, sys, time
import numpy as np
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../")

S = ROOT + "work/space/src/osm/"
T = ROOT + "work/space/streets/"
BOX, N = (23, 36.5, 35, 45.5), 8192
#        light per metre against a residential street (lamps, wattage, both sides)
ROAD = dict(motorway=3.2, motorway_link=3.0, trunk=2.8, trunk_link=2.6, primary=2.4, primary_link=2.2, secondary=1.9, secondary_link=1.7, tertiary=1.5, tertiary_link=1.4,
            residential=1.0, living_street=1.0, pedestrian=1.6, unclassified=.6, service=.45)
#        light per square metre, as metres of residential street per 100 x 100 m
AREA = dict(industrial=170, commercial=260, retail=300, port=420, harbour=420, apron=380, terminal=500, stadium=500, residential=35, works=250, plant=250, construction=60)


def extract(name):
    import osmium
    t = time.time()
    fp = osmium.FileProcessor(glob.glob(f"{S}{name}*.pbf")[0], osmium.osm.NODE | osmium.osm.WAY).with_locations("flex_mem").with_filter(osmium.filter.EntityFilter(osmium.osm.WAY)) \
        .with_filter(osmium.filter.KeyFilter("highway", "landuse", "aeroway", "harbour", "leisure", "man_made", "power", "industrial"))
    wkb = osmium.geom.WKBFactory()
    pts, lens, val, area = [], [], [], []
    rk, ak = ROAD, AREA
    for w in fp:
        g = w.tags
        h = g.get("highway")
        v, a = rk.get(h, 0), 0
        if v:
            if g.get("tunnel") == "yes" or g.get("lit") == "no" or g.get("access") == "private":
                continue
            if g.get("lit") == "yes":
                v *= 1.5
        elif h is None and w.is_closed():
            for k in (g.get("landuse"), g.get("aeroway"), "harbour" if g.get("harbour") == "yes" else None, g.get("leisure"), g.get("man_made"), g.get("power"), "port" if g.get("industrial") == "port" else None):
                a = max(a, ak.get(k, 0))
            v = a
        if not v:
            continue
        try:
            p = np.frombuffer(bytes.fromhex(wkb.create_linestring(w)), "<f8", offset=9).reshape(-1, 2)
        except Exception:
            continue
        if p[:, 0].max() < BOX[0] or p[:, 0].min() > BOX[2] or p[:, 1].max() < BOX[1] or p[:, 1].min() > BOX[3]:
            continue
        pts.append(p.astype(np.float32))
        lens.append(len(p))
        val.append(v)
        area.append(a > 0)
    os.makedirs(T, exist_ok=True)
    np.savez(T + name + ".npz", p=np.concatenate(pts), n=np.array(lens, np.int32), v=np.array(val, np.float32), a=np.array(area))
    print(name, len(lens), "ways,", sum(area), "areas,", round(time.time() - t), "s", flush=True)


def weight():
    from rasterio.features import rasterize
    from rasterio.transform import from_bounds
    W = np.zeros(N * N, np.float64)
    kx, ky = N / (BOX[2] - BOX[0]), N / (BOX[3] - BOX[1])
    px = 111195 / ky                                                  # metres, both ways alike at 41 N
    polys = []
    for f in sorted(glob.glob(T + "*.npz")):
        d = np.load(f)
        p, n, v, a = d["p"].astype(np.float64), d["n"], d["v"], d["a"]
        e = np.cumsum(n)
        way = np.repeat(np.arange(len(n)), n)
        x, y = (p[:, 0] - BOX[0]) * kx, (BOX[3] - p[:, 1]) * ky
        i = np.nonzero((way[1:] == way[:-1]) & ~a[way[1:]])[0]
        L = np.hypot((x[i + 1] - x[i]) * px * np.cos(np.radians(p[i, 1])) / np.cos(np.radians(41)), (y[i + 1] - y[i]) * px)
        k = np.maximum(1, np.ceil(L / 40)).astype(int)
        q = np.repeat(np.arange(len(i)), k)
        s = (np.arange(len(q)) - np.repeat(np.cumsum(k) - k, k) + .5) / k[q]
        X, Y = x[i][q] * (1 - s) + x[i + 1][q] * s, y[i][q] * (1 - s) + y[i + 1][q] * s
        m = (X >= 0) & (X < N) & (Y >= 0) & (Y < N)
        W += np.bincount(Y[m].astype(int) * N + X[m].astype(int), (L / k * v[way[i]])[q][m], N * N)
        for j in np.nonzero(a)[0]:
            polys.append((float(v[j]), p[e[j] - n[j]:e[j]]))
        print(os.path.basename(f), len(L), "pieces, %.0f km" % (L.sum() / 1000), flush=True)
    polys.sort(key=lambda t: t[0])                                    # brighter areas over dimmer ones
    A = rasterize((({"type": "Polygon", "coordinates": [q.tolist()]}, v) for v, q in polys if len(q) > 3), (N, N), transform=from_bounds(*BOX, N, N), dtype=np.float32)
    W = W.reshape(N, N) + A * (px / 100) ** 2
    np.save(T + "weight.npy", W.astype(np.float32))
    print("weight: mean", W.mean(), "largest", W.max(), "lit pixels", (W > 0).mean())


if __name__ == "__main__":
    extract(sys.argv[2]) if sys.argv[1] == "extract" else weight()
