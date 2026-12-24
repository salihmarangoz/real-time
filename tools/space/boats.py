#!/usr/bin/env python3
"""Real lights at sea: fishing fleets and ships from one clear, moonless night of the VIIRS day/night band.
boats.py scan              rank the nights around new moon by points of light on open water (NASA GIBS pictures)
boats.py get 2025-11-24    fetch that night's radiances from NOAA's public archive, find the lights -> earth/boats_DAY.npz for earth.py"""
import io, os, sys, urllib.request
from concurrent.futures import ThreadPoolExecutor
from datetime import date, timedelta
import numpy as np
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../")

T = ROOT + "work/space/earth/"
BOX = (23, 36.5, 35, 45.5)
WMS = "https://gibs.earthdata.nasa.gov/wms/epsg4326/best/wms.cgi?SERVICE=WMS&REQUEST=GetMap&VERSION=1.1.1&SRS=EPSG:4326&STYLES=&FORMAT=image/png"
MOONS = ["2018-11-07", "2018-12-07", "2019-11-26", "2019-12-26", "2020-11-15", "2020-12-14", "2021-11-04", "2021-12-04", "2022-11-23", "2022-12-23", "2023-11-13", "2023-12-12",
         "2024-11-01", "2024-12-01", "2025-11-20", "2025-12-20", "2026-11-09", "2026-12-09"]


def sea():
    w = np.load(T + "water_inner.npy")[4::8, 4::8]
    from scipy.ndimage import minimum_filter
    return minimum_filter(w, 7) > .97                     # 3 km off any shore


def picture(day):
    from PIL import Image
    u = f"{WMS}&LAYERS=VIIRS_NOAA20_DayNightBand&BBOX={BOX[0]},{BOX[1]},{BOX[2]},{BOX[3]}&WIDTH=1024&HEIGHT=1024&TIME={day}"
    for _ in range(3):
        try:
            b = urllib.request.urlopen(urllib.request.Request(u, headers={"User-Agent": "asset-pipeline"}), timeout=60).read()
            return np.asarray(Image.open(io.BytesIO(b)).convert("L"), np.float32)
        except Exception as e:
            err = e
    print(day, err)
    return None


def scan():
    from PIL import Image, ImageDraw
    from scipy.ndimage import maximum_filter, median_filter
    days = [str(date.fromisoformat(m) + timedelta(k)) for m in MOONS for k in range(-5, 6)]
    with ThreadPoolExecutor(6) as ex:
        im = list(ex.map(picture, days))
    s, res = sea(), []
    for d, a in zip(days, im):
        if a is None or (a == 0).mean() > .5:
            continue
        m = median_filter(a, 9)
        p = (a == maximum_filter(a, 5)) & (a - m > 26) & s
        res.append((int(p.sum()), float(m[s].mean()), d, a))
    res.sort(key=lambda r: -r[0])
    for r in res[:30]:
        print(r[2], "points", r[0], "sea level %.1f" % r[1])
    sh = Image.new("L", (4 * 640, 3 * 640))
    for i, r in enumerate(res[:12]):
        t = Image.fromarray(r[3].astype(np.uint8)).resize((640, 640), Image.LANCZOS)
        ImageDraw.Draw(t).text((8, 8), f"{r[2]}  {r[0]}", fill=255)
        sh.paste(t, (i % 4 * 640, i // 4 * 640))
    sh.save(T + "boats_scan.jpg", quality=88)


def get(day, sat="n20"):
    import boto3, fsspec, h5py
    from botocore import UNSIGNED
    from botocore.config import Config
    from scipy.ndimage import maximum_filter, median_filter, uniform_filter
    b = {"n20": "noaa-nesdis-n20-pds", "snpp": "noaa-nesdis-snpp-pds", "n21": "noaa-nesdis-n21-pds"}[sat]
    s3 = boto3.client("s3", region_name="us-east-1", config=Config(signature_version=UNSIGNED))

    def keys(prod):
        out = []
        for p in s3.get_paginator("list_objects_v2").paginate(Bucket=b, Prefix=f"{prod}/{day.replace('-', '/')}/"):
            out += [o["Key"] for o in p.get("Contents", []) if o["Key"].endswith(".h5")]
        return out
    hour = lambda k: int(k.split("_t")[1][:2]) + int(k.split("_t")[1][2:4]) / 60
    geo = [k for k in keys("VIIRS-DNB-GEO") if hour(k) > 22 or hour(k) < 2]
    sdr = keys("VIIRS-DNB-SDR")
    fs = fsspec.filesystem("s3", anon=True, client_kwargs={"region_name": "us-east-1"})
    d = ROOT + f"work/space/src/dnb/{day}/"
    os.makedirs(d, exist_ok=True)

    def inside(k):
        with fs.open(f"{b}/{k}", block_size=2 ** 18) as f, h5py.File(f, "r") as h:
            g = h["Data_Products/VIIRS-DNB-GEO/VIIRS-DNB-GEO_Gran_0"].attrs
            la, lo = np.asarray(g["G-Ring_Latitude"]).ravel(), np.asarray(g["G-Ring_Longitude"]).ravel()
        return la.min() < BOX[3] and la.max() > BOX[1] and lo.max() - lo.min() < 180 and lo.min() < BOX[2] and lo.max() > BOX[0]
    with ThreadPoolExecutor(8) as ex:
        geo = [k for k, i in zip(geo, ex.map(inside, geo)) if i]
    print(day, len(geo), "granules", sorted({k.split("_t")[1][:4] for k in geo}))
    w = np.load(T + "water_inner.npy")
    from scipy.ndimage import minimum_filter
    open_sea = minimum_filter(w, 13) > .95                 # 700 m off any shore
    H, W = w.shape
    out, pic = [], np.zeros((H // 4, W // 4), np.float32)
    for k in geo:
        t = k.split("_d")[1][:18]
        f = []
        for q in (k, next(x for x in sdr if "_d" + t in x)):
            p = d + os.path.basename(q)
            if not os.path.exists(p):
                s3.download_file(b, q, p)
            f.append(p)
        with h5py.File(f[0]) as h:
            g = h["All_Data/VIIRS-DNB-GEO_All"]
            n = {x.lower(): x for x in g}
            la, lo = g[n.get("latitude_tc", "Latitude")][...], g[n.get("longitude_tc", "Longitude")][...]
            moon = float(np.nanmean(g["LunarZenithAngle"][...]))
        with h5py.File(f[1]) as h:
            r = h["All_Data/VIIRS-DNB-SDR_All/Radiance"][...] * 1e9
        r = np.where(r < -100, np.nan, r)
        x, y = ((lo - BOX[0]) / (BOX[2] - BOX[0]) * W), ((BOX[3] - la) / (BOX[3] - BOX[1]) * H)
        ok = (x >= 0) & (x < W) & (y >= 0) & (y < H) & np.isfinite(r)
        if not ok.any():
            continue
        i, j = np.where(ok, y, 0).astype(int), np.where(ok, x, 0).astype(int)
        at = ok & open_sea[i, j]
        q = np.nan_to_num(r, nan=0)
        m = median_filter(q, 9)
        sg = np.sqrt(np.maximum(uniform_filter((q - m) ** 2 * (np.abs(q - m) < 1), 41), 1e-4))
        p = at & (q == maximum_filter(q, 5)) & (q - m > np.maximum(.9, 5 * sg))
        e = uniform_filter(q - m, 3) * 9                   # the light of one ship falls on a few pixels
        out.append(np.stack([lo[p], la[p], np.maximum(e, q - m)[p]], 1))
        ii, jj = i[ok] // 4, j[ok] // 4
        for dy in (0, 1):
            for dx in (0, 1):
                np.maximum.at(pic, (np.minimum(ii + dy, H // 4 - 1), np.minimum(jj + dx, W // 4 - 1)), r[ok])
        print("  ", os.path.basename(f[0])[11:36], "Moon's zenith distance %.0f" % moon, "sea level %.2f nW" % np.median(q[at]) if at.any() else "", int(p.sum()), "lights at sea", flush=True)
    a = np.concatenate(out)
    # the same ship seen by two overlapping granules or orbits once only
    a = a[np.argsort(-a[:, 2])]
    keep = []
    for v in a:
        if all(np.hypot((v[0] - u[0]) * 84, (v[1] - u[1]) * 111) > 2.0 for u in keep):
            keep.append(v)
    a = np.array(keep)
    print(day, len(a), "ships, brightest", a[:8, 2].round(1), "median", np.median(a[:, 2]).round(2))
    np.savez(T + f"boats_{day}.npz", a=a.astype(np.float32))
    from PIL import Image, ImageDraw
    im = Image.fromarray((np.clip(pic / 25, 0, 1) ** .4 * 255).astype(np.uint8)).convert("RGB")
    g = ImageDraw.Draw(im)
    for lo_, la_, v in a:
        x, y = (lo_ - BOX[0]) / 12 * im.width, (BOX[3] - la_) / 9 * im.height
        g.ellipse([x - 7, y - 7, x + 7, y + 7], outline=(255, 80, 0))
    im.save(T + f"boats_{day}.jpg", quality=88)


if __name__ == "__main__":
    scan() if sys.argv[1] == "scan" else get(*sys.argv[2:])
