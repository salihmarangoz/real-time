#!/usr/bin/env python3
"""Find big, compact thunderstorm systems in daily VIIRS imagery (NASA GIBS): scan boxes at low resolution, rank by cold area.
Usage: storm_scout.py scan OUT.json | storm_scout.py sheet OUT.json N SHEET.jpg"""
import sys, json, io, datetime as dt, urllib.request, xml.etree.ElementTree as ET
from concurrent.futures import ThreadPoolExecutor
import numpy as np
from PIL import Image, ImageDraw

WMS = "https://gibs.earthdata.nasa.gov/wms/epsg4326/best/wms.cgi?SERVICE=WMS&REQUEST=GetMap&VERSION=1.1.1&SRS=EPSG:4326&STYLES="
CMAP = "https://gibs.earthdata.nasa.gov/colormaps/v1.3/VIIRS_Brightness_Temp_BandI5.xml"
# name: lat, lon, months
BOXES = {"splains": (33, -98, "3456789"), "nplains": (42, -96, "5678"), "gulf": (32, -88, "3456789"),
         "midwest": (40, -87, "5678"), "arg": (-32, -60, "ABC123"), "parag": (-26, -56, "9ABC1234"),
         "europe": (47, 10, "5678"), "balkan": (45, 22, "5678"), "turkey": (40, 31, "456789AB"),
         "sahelw": (13, -2, "6789"), "sahele": (13, 22, "6789"), "safr": (-27, 28, "ABC123"),
         "ausn": (-18, 131, "BC123"), "ause": (-28, 149, "ABC123"), "china": (31, 116, "5678"), "bengal": (24, 90, "456789")}


def get(url, tries=4):
    for k in range(tries):
        try:
            return urllib.request.urlopen(url, timeout=60).read()
        except Exception:
            if k == tries - 1:
                return None


def palette():
    """RGB -> brightness temperature [K]"""
    lut = {}
    for e in ET.fromstring(get(CMAP)).iter("ColorMapEntry"):
        v = e.get("value")
        if e.get("transparent") == "true" or not v:
            continue
        a = [float(x) for x in v.strip("[]()").replace("INF", "0").replace("+", "").replace("-0", "0").split(",")]
        lut[tuple(int(x) for x in e.get("rgb").split(","))] = a[0] if len(a) == 1 else (a[0] + a[1]) / 2 if a[0] and a[1] else max(a)
    return lut


def box(lat, lon, km=1600):
    h = km / 111.2 / 2
    w = h / np.cos(np.radians(lat))
    return lon - w, lat - h, lon + w, lat + h


def bt(lut, lat, lon, day, n=160, sat="NOAA20"):
    b = get(f"{WMS}&LAYERS=VIIRS_{sat}_Brightness_Temp_BandI5_Day&FORMAT=image/png&BBOX={','.join('%.3f' % v for v in box(lat, lon))}"
            f"&WIDTH={n}&HEIGHT={n}&TIME={day}")
    if not b:
        return None
    im = np.asarray(Image.open(io.BytesIO(b)).convert("RGBA"))
    t = np.full((n, n), np.nan, np.float32)
    for c, v in lut.items():
        t[(im[..., 0] == c[0]) & (im[..., 1] == c[1]) & (im[..., 2] == c[2]) & (im[..., 3] > 0)] = v
    return t


def scan(out):
    lut = palette()
    print(len(lut), "colours", min(lut.values()), max(lut.values()), flush=True)
    from scipy import ndimage
    jobs = []
    d = dt.date(2022, 1, 1)
    while d < dt.date(2026, 12, 1):
        m = "123456789ABC"[d.month - 1]
        jobs += [(n, d.isoformat()) for n, (la, lo, ms) in BOXES.items() if m in ms]
        d += dt.timedelta(1)

    def one(j):
        la, lo, _ = BOXES[j[0]]
        t = bt(lut, la, lo, j[1])
        if t is None or np.isfinite(t).mean() < 0.9:
            return None
        cell = (1600 / t.shape[0]) ** 2
        lab, k = ndimage.label(t < 223)  # below -50 C
        if not k:
            return None
        a = ndimage.sum_labels(np.ones_like(t), lab, range(1, k + 1)) * cell
        i = int(np.argmax(a)) + 1
        cy, cx = ndimage.center_of_mass(lab == i)
        # compactness: area against the area of its bounding box; sharp cold core
        sl = ndimage.find_objects(lab)[i - 1]
        fill = (lab[sl] == i).mean()
        x0, y0, x1, y1 = box(la, lo)
        return dict(box=j[0], day=j[1], area=float(a[i - 1]), fill=float(fill), tmin=float(np.nanmin(t)), cold=float((t < 205).sum() * cell),
                    lat=float(y1 - (cy + .5) / t.shape[0] * (y1 - y0)), lon=float(x0 + (cx + .5) / t.shape[1] * (x1 - x0)),
                    edge=float(min(cx, cy, t.shape[0] - cx, t.shape[0] - cy) / t.shape[0]), clear=float((t > 283).mean()))
    res = []
    with ThreadPoolExecutor(10) as ex:
        for k, r in enumerate(ex.map(one, jobs)):
            if r:
                res.append(r)
            if k % 500 == 0:
                print(k, len(jobs), len(res), flush=True)
                json.dump(res, open(out, "w"))
    json.dump(res, open(out, "w"))


def sheet(src, n, out, key="area"):
    r = [x for x in json.load(open(src)) if 6e4 < x["area"] < 5e5 and x["edge"] > 0.2 and x["fill"] > 0.45]
    r.sort(key=lambda x: -(x["cold"] * 2 + x["area"]) * x["fill"] * (0.3 + x["clear"]))
    r = r[:n]
    S = 400
    cols = 6
    im = Image.new("RGB", (cols * S, (len(r) + cols - 1) // cols * S))

    def tile(x):
        b = get(f"{WMS}&LAYERS=VIIRS_NOAA20_CorrectedReflectance_TrueColor&FORMAT=image/jpeg&BBOX="
                f"{','.join('%.3f' % v for v in box(x['lat'], x['lon'], 1200))}&WIDTH={S}&HEIGHT={S}&TIME={x['day']}")
        return Image.open(io.BytesIO(b)).convert("RGB") if b else None
    with ThreadPoolExecutor(8) as ex:
        for k, (x, t) in enumerate(zip(r, ex.map(tile, r))):
            if t:
                im.paste(t, (k % cols * S, k // cols * S))
            ImageDraw.Draw(im).text((k % cols * S + 5, k // cols * S + 5), f"{k} {x['box']} {x['day']} {x['lat']:.1f} {x['lon']:.1f} {x['tmin']:.0f}K", fill=(255, 60, 0))
            print(k, x)
    im.save(out, quality=85)


def crisp(src, n, out):
    """second pass: rank by sharp anvil edges, several cells and clear surroundings; pictures from the temperature band"""
    from scipy import ndimage
    lut = palette()
    r = [x for x in json.load(open(src)) if 4e4 < x["area"] < 6e5 and x["edge"] > 0.15]
    print(len(r), "candidates")
    S = 400

    def one(x):
        t = bt(lut, x["lat"], x["lon"], x["day"], S)
        if t is None:
            return None
        # bt() uses 1600 km boxes; keep the middle 1200 km
        c = S // 8
        t = np.nan_to_num(t[c:-c, c:-c], nan=300.0)
        gy, gx = np.gradient(ndimage.gaussian_filter(t, 0.7))
        g = np.hypot(gx, gy) / 4.0  # K per km
        rim = (t > 228) & (t < 245)
        lab, k = ndimage.label(ndimage.gaussian_filter(t, 1) < 215)
        big = int((ndimage.sum_labels(np.ones_like(t), lab, range(1, k + 1)) * 16 > 1500).sum()) if k else 0
        x.update(sharp=float(np.median(g[rim])) if rim.any() else 0, cells=big, clear=float((t > 285).mean()))
        x["score"] = x["sharp"] * min(big, 8) ** 0.5 * (0.2 + x["clear"]) * min(x["area"], 2e5) ** 0.5
        return x, t
    with ThreadPoolExecutor(10) as ex:
        q = [y for y in ex.map(one, r) if y]
    q.sort(key=lambda y: -y[0]["score"])
    q = q[:n]
    cols, P = 6, 400
    im = Image.new("L", (cols * P, (len(q) + cols - 1) // cols * P))
    for k, (x, t) in enumerate(q):
        g = np.clip((300 - t) / 100, 0, 1)
        g = np.where(t < 225, 1 - np.clip((225 - t) / 45, 0, 1) * 0.85, g * 0.9)  # overshooting tops turn dark
        im.paste(Image.fromarray((g * 255).astype(np.uint8)).resize((P, P), Image.BICUBIC), (k % cols * P, k // cols * P))
        ImageDraw.Draw(im).text((k % cols * P + 5, k // cols * P + 5), f"{k} {x['box']} {x['day']} {x['lat']:.1f} {x['lon']:.1f} {x['tmin']:.0f}K", fill=255)
        print(k, x["box"], x["day"], *(round(x[v], 2) for v in ("lat", "lon", "area", "tmin", "sharp", "cells", "clear", "score")))
    im.save(out, quality=88)


if __name__ == "__main__":
    if sys.argv[1] == "scan":
        scan(sys.argv[2])
    elif sys.argv[1] == "crisp":
        crisp(sys.argv[2], int(sys.argv[3]), sys.argv[4])
    else:
        sheet(sys.argv[2], int(sys.argv[3]), sys.argv[4])
