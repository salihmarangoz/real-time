#!/usr/bin/env python3
"""Fetch the VIIRS I1 (0.64 um) and I5 (11.45 um) granules of one storm from NOAA's public archive and grid them.
storm_get.py NAME DAY LAT LON [n20|snpp|n21]   ->  work/space/storm/NAME.npz  (4096 x 4096 over 1200 x 1200 km, local azimuthal grid)
bt: brightness temperature [K], refl: reflectance factor / cos(sun zenith), sun: unit vector to the sun in the grid's (east, north, up), view: same for the satellite"""
import os, sys
import numpy as np
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../")

W = ROOT + "work/space/storm"
KM, N = 1200.0, 4096
SAT = {"n20": ("noaa-nesdis-n20-pds", "j01"), "snpp": ("noaa-nesdis-snpp-pds", "npp"), "n21": ("noaa-nesdis-n21-pds", "j02")}


def granules(name, day, lat, lon, sat):
    import boto3
    import fsspec, h5py
    from botocore import UNSIGNED
    from botocore.config import Config
    b, sid = SAT[sat]
    s3 = boto3.client("s3", region_name="us-east-1", config=Config(signature_version=UNSIGNED))

    def keys(prod):
        out = []
        for p in s3.get_paginator("list_objects_v2").paginate(Bucket=b, Prefix=f"{prod}/{day.replace('-', '/')}/"):
            out += [o["Key"] for o in p.get("Contents", [])]
        return out
    geo = keys("VIIRS-IMG-GEO-TC")
    # daytime pass: about 13:30 local solar time; look one hour around it
    utc = (13.5 - lon / 15) % 24
    hour = lambda k: int(k.split("_t")[1][:2]) + int(k.split("_t")[1][2:4]) / 60
    near = sorted([k for k in geo if min(abs(hour(k) - utc), 24 - abs(hour(k) - utc)) < 1.3], key=lambda k: k.split("_t")[1])
    print(len(geo), "granules that day,", len(near), "near", round(utc, 2), "UTC")
    fs = fsspec.filesystem("s3", anon=True, client_kwargs={"region_name": "us-east-1"})
    pick = []
    for k in near:
        with fs.open(f"{b}/{k}", block_size=2 ** 18) as f, h5py.File(f, "r") as h:
            g = h["Data_Products/VIIRS-IMG-GEO-TC/VIIRS-IMG-GEO-TC_Gran_0"].attrs
            la, lo = np.asarray(g["G-Ring_Latitude"]).ravel(), np.asarray(g["G-Ring_Longitude"]).ravel()
        dla = KM / 2 / 111.2
        dlo = dla / np.cos(np.radians(lat))
        if la.min() < lat + dla and la.max() > lat - dla and lo.max() - lo.min() < 180 and lo.min() < lon + dlo and lo.max() > lon - dlo:
            pick.append(k)
            print(k.split("/")[-1][:40], la.min().round(1), la.max().round(1), lo.min().round(1), lo.max().round(1))
    d = f"{W}/{name}"
    os.makedirs(d, exist_ok=True)
    res = []
    lists = {"I1": keys("VIIRS-I1-SDR"), "I5": keys("VIIRS-I5-SDR")}
    for k in pick:
        t = k.split("_d")[1][:18]
        row = {}
        for tag, key in [("geo", k)] + [(c, next(x for x in lists[c] if "_d" + t in x)) for c in ("I1", "I5")]:
            p = f"{d}/{tag}_{t}.h5"
            if not os.path.exists(p):
                s3.download_file(b, key, p)
            row[tag] = p
        res.append(row)
    return res


def load(rows):
    import h5py
    out = {k: [] for k in ("lat", "lon", "bt", "rf", "sza", "saa", "vza", "vaa")}
    for r in rows:
        with h5py.File(r["geo"]) as h:
            g = h["All_Data/VIIRS-IMG-GEO-TC_All"]
            for a, k in (("lat", "Latitude"), ("lon", "Longitude"), ("sza", "SolarZenithAngle"), ("saa", "SolarAzimuthAngle"),
                         ("vza", "SatelliteZenithAngle"), ("vaa", "SatelliteAzimuthAngle")):
                out[a].append(g[k][...].astype(np.float32))
        for c, a, key in (("I5", "bt", "BrightnessTemperature"), ("I1", "rf", "Reflectance")):
            with h5py.File(r[c]) as h:
                g = h[f"All_Data/VIIRS-{c}-SDR_All"]
                v = g[key][...]
                f = g[key + "Factors"][...] if key + "Factors" in g else [1, 0]
                x = v.astype(np.float32)
                if v.dtype.kind in "ui":
                    x = np.where(v >= 65527, np.nan, x * f[0] + f[1])
                else:
                    x[x < -900] = np.nan
                out[a].append(x)
    return {k: np.concatenate(v) for k, v in out.items()}


def grid(name, lat0, lon0, rows):
    from scipy.interpolate import LinearNDInterpolator
    from scipy.spatial import cKDTree
    d = load(rows)
    la, lo = np.radians(d["lat"]), np.radians(d["lon"])
    p0, l0 = np.radians(lat0), np.radians(lon0)
    # azimuthal equidistant around the storm, km
    cosc = np.clip(np.sin(p0) * np.sin(la) + np.cos(p0) * np.cos(la) * np.cos(lo - l0), -1, 1)
    c = np.arccos(cosc)
    k = 6371.0 * np.where(c < 1e-6, 1, c / np.maximum(np.sin(c), 1e-9))
    x = k * np.cos(la) * np.sin(lo - l0)
    y = k * (np.cos(p0) * np.sin(la) - np.sin(p0) * np.cos(la) * np.cos(lo - l0))
    m = (np.abs(x) < KM / 2 + 15) & (np.abs(y) < KM / 2 + 15) & (d["lat"] > -900) & np.isfinite(d["bt"])
    print("samples", m.sum(), "of", m.size)
    pts = np.stack([x[m], y[m]], 1)
    tree = cKDTree(pts)
    g = (np.arange(N) + .5) / N * KM - KM / 2
    out = {n: np.zeros((N, N), np.float32) for n in ("bt", "refl")}
    val = {"bt": d["bt"][m], "refl": (d["rf"][m] / np.maximum(np.cos(np.radians(d["sza"][m])), 0.05))}
    for j in range(0, N, 128):  # inverse distance weighting over the nearest samples: the bow-tie overlap makes the grid irregular
        yy, xx = np.meshgrid(-g[j:j + 128], g, indexing="ij")
        dist, i = tree.query(np.stack([xx.ravel(), yy.ravel()], 1), k=6, workers=12)
        w = np.exp(-(dist / 0.30) ** 2 / 2) + 1e-12
        for n in out:
            v = val[n][i]
            ww = np.where(np.isfinite(v), w, 0)
            out[n][j:j + 128] = (np.nansum(v * ww, 1) / np.maximum(ww.sum(1), 1e-20)).reshape(xx.shape)

    def vec(z, a):
        z, a = np.radians(d[z][m]), np.radians(d[a][m])
        v = np.array([(np.sin(z) * np.sin(a)).mean(), (np.sin(z) * np.cos(a)).mean(), np.cos(z).mean()])
        return v / np.linalg.norm(v)
    cover = (cKDTree(pts).query(np.stack([[0, -590, 590, -590, 590], [0, -590, -590, 590, 590]], 1).astype(float))[0]).round(1)
    print("corner coverage [km]", cover, "sun", vec("sza", "saa").round(3), "view", vec("vza", "vaa").round(3))
    np.savez(f"{W}/{name}.npz", bt=out["bt"], refl=out["refl"], sun=vec("sza", "saa"), view=vec("vza", "vaa"), lat=lat0, lon=lon0)
    from PIL import Image
    b, r = out["bt"], out["refl"]
    Image.fromarray((np.clip(r[::4, ::4] / 1.15, 0, 1) ** (1 / 1.6) * 255).astype(np.uint8)).save(f"{W}/{name}_refl.jpg", quality=90)
    e = np.clip((300 - b) / 100, 0, 1)
    e = np.where(b < 225, 1 - np.clip((225 - b) / 45, 0, 1) * .85, e * .9)
    Image.fromarray((e[::4, ::4] * 255).astype(np.uint8)).save(f"{W}/{name}_bt.jpg", quality=90)
    print("bt", np.nanmin(b), np.nanmax(b), "refl", np.nanpercentile(r, [1, 50, 99, 99.9]))


if __name__ == "__main__":
    name, day, lat, lon = sys.argv[1], sys.argv[2], float(sys.argv[3]), float(sys.argv[4])
    rows = granules(name, day, lat, lon, sys.argv[5] if len(sys.argv) > 5 else "n20")
    grid(name, lat, lon, rows)
