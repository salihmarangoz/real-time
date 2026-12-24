#!/usr/bin/env python3
"""The sky without the Earth's air. Files in assets/space/sky and assets/space/moon.

  sky.py stars      stars.bin: float32 x y z, r g b for every star down to V 10, brightest first (ICRS, positions of 1991)
  sky.py milkyway   milkyway_lin.rgba16f: the glow of the faint stars, 8192 x 4096
  sky.py moon       moon/color.rgba8 and moon/height_lin.r16, the whole Moon, 8192 x 4096 and 11520 x 5760
  sky.py frames     rotation matrices for a place and time

Frame: ICRS. x to right ascension 0h on the equator, y to 6h, z to the north celestial pole.
Stars: Hipparcos and Tycho-2 (ESA). Flux: 1.0 is a star of magnitude 0 in V, white as the Sun."""
import csv, glob, os, sys
import numpy as np
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../")

S = ROOT + "work/space/src/"
A = ROOT + "assets/space/"
TABLES = ROOT + "work/orbit/"        # hip[0-9].csv and tyc[0-9]*.csv, fetched from ESA's archive by tools/orbit/catalogues.py stars


def catalogue():
    """RA, Dec [deg], B, V of all stars: Hipparcos, and Tycho-2 without the Hipparcos stars"""
    g = lambda r, k: float(r[k]) if r[k] else np.nan
    rows = lambda pat: (r for f in sorted(glob.glob(TABLES + pat)) for r in csv.DictReader(open(f)))
    h = [(g(r, "ra"), g(r, "de"), g(r, "vmag") + (g(r, "b_v") if r["b_v"] else .6), g(r, "vmag")) for r in rows("hip[0-9].csv")]
    t = [(g(r, "ra_deg"), g(r, "de_deg"), g(r, "bt_mag"), g(r, "vt_mag")) for r in rows("tyc[0-9]*.csv")]
    t = np.array(t)
    bv = np.where(np.isfinite(t[:, 2]), t[:, 2] - t[:, 3], .7)                     # Tycho's own bands -> Johnson
    t[:, 3] -= .09 * bv
    t[:, 2] = t[:, 3] + .85 * bv
    print(len(h), "Hipparcos,", len(t), "Tycho-2")
    return np.concatenate([np.array(h), t])


def black_body_rgb(T):
    """linear sRGB of a black body, luminance 1 (Planck times CIE 1931, fit by Wyman et al. 2013)"""
    l = np.arange(380, 781, 5.0)
    g = lambda x, m, a, b: np.exp(-.5 * ((x - m) / np.where(x < m, a, b)) ** 2)
    X = 1.056 * g(l, 599.8, 37.9, 31.0) + .362 * g(l, 442.0, 16.0, 26.7) - .065 * g(l, 501.1, 20.4, 26.2)
    Y = .821 * g(l, 568.8, 46.9, 40.5) + .286 * g(l, 530.9, 16.3, 31.1)
    Z = 1.217 * g(l, 437.0, 11.8, 36.0) + .681 * g(l, 459.0, 26.0, 13.8)
    B = l[None] ** -5.0 / np.expm1(1.4388e7 / (l[None] * np.asarray(T, float)[:, None]))
    xyz = np.stack([(B * c).sum(1) for c in (X, Y, Z)], 1)
    xyz /= xyz[:, 1:2]
    return xyz @ np.array([[3.2406, -1.5372, -.4986], [-.9689, 1.8758, .0415], [.0557, -.2040, 1.0570]]).T


def stars():
    a = catalogue()
    a = a[np.isfinite(a).all(1)]
    ra, de = np.radians(a[:, 0]), np.radians(a[:, 1])
    p = np.stack([np.cos(de) * np.cos(ra), np.cos(de) * np.sin(ra), np.sin(de)], 1)
    b = np.clip(a[:, 2] - a[:, 3], -.4, 2.0)
    T = 4600 * (1 / (.92 * b + 1.7) + 1 / (.92 * b + .62))                      # Ballesteros 2012
    c = black_body_rgb(T) / black_body_rgb(np.array([5772.0]))                  # the Sun is white
    c = np.maximum(c, .02)
    c /= (c @ np.array([.2126, .7152, .0722]))[:, None]
    F = 10 ** (-.4 * a[:, 3])[:, None] * c
    o = np.argsort(a[:, 3])
    os.makedirs(A + "sky", exist_ok=True)
    np.concatenate([p, F], 1)[o].astype("<f4").tofile(A + "sky/stars.bin")
    m = a[o, 3]
    print(len(m), "stars, brightest", m[:4], "faintest", m[-1], "to V 6:", (m < 6).sum(), "to V 9:", (m < 9).sum(), "T", T.min().round(), T.max().round())
    i = o[0]
    print("brightest at RA %.3f Dec %.3f (Sirius: 101.28 -16.72)" % (np.degrees(ra[i]) % 360, np.degrees(de[i])), "colour", c[i].round(2))


def exr(f):
    import OpenEXR
    with OpenEXR.File(f) as e:
        c = e.channels()
        return np.asarray(c["RGB"].pixels, np.float32) if "RGB" in c else np.stack([np.asarray(c[k].pixels, np.float32) for k in "RGB"], -1)


def milkyway():
    m = exr(S + "starmap/milkyway_2020_8k.exr")
    print("milky way", m.shape, "min", m.min((0, 1)), "mean", m.mean((0, 1)), "99.9 %", np.percentile(m, 99.9), "max", m.max())
    os.makedirs(A + "sky", exist_ok=True)
    np.concatenate([m, np.ones(m.shape[:2] + (1,), np.float32)], -1).astype("<f2").tofile(A + "sky/milkyway_lin.rgba16f")
    from PIL import Image
    v = np.clip(m[::4, ::4] / np.percentile(m, 99.7), 0, 1) ** (1 / 2.2) * 255
    Image.fromarray(v.astype(np.uint8)).save(ROOT + "work/space/milkyway.jpg", quality=90)


def moon():
    import tifffile
    from scipy.ndimage import zoom
    c = tifffile.imread(S + "moonkit/lroc_color_16bit_srgb_8k.tif")[..., :3]
    print("moon colour", c.shape, c.dtype, np.percentile(c, [0, 1, 50, 99, 100]))
    os.makedirs(A + "moon", exist_ok=True)
    c8 = np.clip(c / 257 + .5, 0, 255).astype(np.uint8)
    np.concatenate([c8, np.full(c8.shape[:2] + (1,), 255, np.uint8)], -1).tofile(A + "moon/color.rgba8")
    h = tifffile.imread(S + "moonkit/ldem_64_uint.tif")
    print("moon height", h.shape, h.dtype, h.min(), h.max())
    h = h[:h.shape[0] // 2 * 2, :h.shape[1] // 2 * 2].astype(np.float32)
    h = (h[0::2, 0::2] + h[1::2, 0::2] + h[0::2, 1::2] + h[1::2, 1::2]) / 4
    np.clip(h + .5, 0, 65535).astype("<u2").tofile(A + "moon/height_lin.r16")
    print("saved", h.shape)


def frames(lat=41.0, lon=28.98, when=(2026, 12, 23, 0, 0)):
    """rows: ICRS -> east, up, south at the place"""
    from skyfield.api import load, wgs84
    t = load.timescale(builtin=True).utc(*when)
    R = wgs84.latlon(lat, lon).rotation_at(t)                                   # ICRS -> north, east, up
    M = np.stack([R[1], R[2], -R[0]])
    pole = M @ np.array([0, 0, 1.0])
    print("ICRS -> (east, up, south), %s, %.2f N %.2f E" % (when, lat, lon))
    print(np.round(M, 8).tolist())
    print("check: height of the celestial pole %.2f deg" % np.degrees(np.arcsin(pole[1])))
    return M


if __name__ == "__main__":
    for c in sys.argv[1:]:
        globals()[c]()
