#!/usr/bin/env python3
"""Reads the finished files back and tests what a viewer would notice: the same brightness in every map of the same place, black background,
the storm's place, unit directions of the stars, whole meshes and valid stones."""
import json, os, sys
import numpy as np
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../")

A = ROOT + "assets/space/"
g = lambda f, w, h, dt="<u2": np.memmap(A + f, dt, "r").reshape(h, w)
bad = []


def test(name, ok, text):
    print(("ok   " if ok else "WRONG"), name, text)
    ok or bad.append(name)


def cut(a, box, b):
    """the part of map a (box) that box b covers"""
    h, w = a.shape[:2]
    x = lambda lo: int(round((lo - box[0]) / (box[2] - box[0]) * w))
    y = lambda la: int(round((box[3] - la) / (box[3] - box[1]) * h))
    return a[y(b[3]):y(b[1]), x(b[0]):x(b[2])].astype(np.float64)


WORLD, REGION, INNER = (-180, -90, 180, 90), (10, 28, 50, 52), (23, 36.5, 35, 45.5)
w, r, i = g("earth/night_world_lin.r16", 16384, 8192), g("earth/night_region_lin.r16", 9600, 5760), g("earth/night_inner_lin.r16", 8192, 8192)
for n, b in (("whole box", INNER), ("Istanbul", (28.5, 40.8, 29.5, 41.3)), ("Ankara", (32.4, 39.6, 33.2, 40.2)), ("Athens", (23.4, 37.7, 24.1, 38.3))):
    v = [cut(a, x, b).mean() / 65535 * 655.35 for a, x in ((w, WORLD), (r, REGION), (i, INNER))]
    test("light " + n, max(v) / min(v) < 1.25, "world %.2f region %.2f inner %.2f nW" % tuple(v))
b = (30.5, 42.3, 34, 43.8)                                  # open Black Sea
test("black sea", (cut(r, REGION, b) == 0).mean() > .995, "%.4f of the texels are exactly 0" % (cut(r, REGION, b) == 0).mean())
t = g("storm/top_lin.r16", 8192, 8192)
test("storm", 11000 < t[4096, 4096] / 4 < 12800, "top over the cistern %.0f m, 9 km west %.0f m, highest %.0f m" % (t[4096, 4096] / 4, t[4096, 4096 - 61] / 4, t.max() / 4))
s = np.fromfile(A + "sky/stars.bin", "<f4").reshape(-1, 6)
test("stars", np.abs(np.linalg.norm(s[:, :3], axis=1) - 1).max() < 1e-5 and (s[:, 3:] >= 0).all(), "%d, brightest %.2f" % (len(s), s[:, 3:].max()))
names = open(A + "moon_ground/variants.txt").read().split()
for n in ["moon_ground.rtm"] + ["moon_ground/" + (x if x.endswith(".rtm") else x + ".rtm") for x in names]:
    p = A + n
    m, nv, nt, fl = np.fromfile(p, "<u4", 4)
    size = 16 + nv * 12 + (nv * 12 if fl & 1 else 0) + (nv * 8 if fl & 2 else 0) + nt * 12 + (nt * 4 if fl & 4 else 0)
    ix = np.memmap(p, "<u4", "r", int(size - nt * 12 - (nt * 4 if fl & 4 else 0)), (int(nt) * 3,))
    if m != 0x314D5452 or size != os.path.getsize(p) or ix.max() != nv - 1:
        test(n, False, f"{nv} {nt} {fl} {size} {os.path.getsize(p)} {ix.max()}")
q = np.fromfile(A + "moon_ground/instances.bin", np.dtype([("p", "<f4", 3), ("s", "<f4"), ("q", "<f4", 4), ("v", "<u4")]))
test("stones", q["v"].max() < len(names) and np.abs(np.linalg.norm(q["q"], axis=1) - 1).max() < 1e-4 and np.isfinite(q["p"]).all(),
     "%d of %d shapes, %.3f to %.1f m, farthest %.0f m" % (len(q), len(names), q["s"].min(), q["s"].max(), np.linalg.norm(q["p"], axis=1).max()))
json.load(open(A + "meta.json"))
print("all good" if not bad else "WRONG: " + ", ".join(bad))
sys.exit(bool(bad))
