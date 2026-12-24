#!/usr/bin/env python3
"""The real sky of 18 November 2040, 19:11 UTC, for src/space.
Everything is in the Earth-fixed frame of that moment (x to longitude 0, y to 90 E, z north), in km.

  catalogues.py ephem    -> ephem.txt        Sun, Moon, planets, orientation of the Moon, places
  catalogues.py stars    -> cat_stars.bin    Hipparcos, and Tycho-2 to VT 10: float dir[3], mag, colour temperature
  catalogues.py maps     -> cat_milky, cat_moon, cat_day_region: smaller versions of the maps of tools/space, as large as this part needs them
Run it with the Python of tools/space (README.md there):  work/venv-space/bin/python tools/orbit/catalogues.py ephem stars maps"""
import csv, os, sys, time, urllib.error, urllib.parse, urllib.request
import numpy as np
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../")

SRC = ROOT + "work/orbit"
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../assets/space")
NAIF = "https://naif.jpl.nasa.gov/pub/naif/generic_kernels/"
CISTERN, ODYSSEUS = (41.00838, 28.97788, 0.0), (-80.13, 1.44)
RE, RM = 6378.137, 1737.4


def fetch(url, name, tries=1):
    """One request, kept on disk"""
    p = f"{SRC}/{name}"
    if os.path.exists(p):
        return p
    os.makedirs(SRC, exist_ok=True)
    for k in range(tries):
        try:
            d = urllib.request.urlopen(url, timeout=600).read()
            open(p + ".part", "wb").write(d)
            os.rename(p + ".part", p)
            return p
        except urllib.error.HTTPError as e:
            print(name, e.code, e.read()[:300].decode(errors="replace"), flush=True)
            if e.code != 503 or k + 1 == tries:          # 503: ESA's archive is full and asks to come back later
                sys.exit(1)
            time.sleep(90)


def moment():
    from skyfield.api import load
    from skyfield.framelib import itrs
    ts = load.timescale(builtin=True)
    t = ts.utc(2040, 11, 18, 19, 11, 0)
    return t, itrs.rotation_at(t)                        # ICRS -> Earth-fixed


def ephem():
    from skyfield.api import load_file, PlanetaryConstants, wgs84
    t, R = moment()
    e = load_file(fetch(NAIF + "spk/planets/de440s.bsp", "de440s.bsp"))
    pc = PlanetaryConstants()
    pc.read_text(open(fetch(NAIF + "fk/satellites/moon_de440_250416.tf", "moon_de440_250416.tf"), "rb"))
    pc.read_text(open(fetch(NAIF + "pck/pck00011.tpc", "pck00011.tpc"), "rb"))
    pc.read_binary(open(fetch(NAIF + "pck/moon_pa_de440_200625.bpc", "moon_pa_de440_200625.bpc"), "rb"))
    for s in pc._binary_files[0].segments:               # the file covers two spans; Skyfield would take the last
        if s.initial_jd <= t.tdb <= s.final_jd:
            pc._segment_map[s.body] = s
    frame = pc.build_frame_named("MOON_ME_DE440_ME421")
    M = R @ frame.rotation_at(t).T                       # Moon-fixed -> Earth-fixed
    earth = e["earth"]
    pos = lambda b: R @ (e[b] - earth).at(t).position.km
    app = lambda b: R @ earth.at(t).observe(e[b]).apparent().position.km
    moon, sun = pos("moon"), app("sun")
    ist = wgs84.latlon(*CISTERN[:2], CISTERN[2]).itrs_xyz.km
    la, lo = np.radians(ODYSSEUS)
    n = np.array([np.cos(la) * np.cos(lo), np.cos(la) * np.sin(lo), np.sin(la)])
    site = moon + M @ (n * (RM + 2.58))
    up = M @ n
    toE = -site / np.linalg.norm(site)
    f = open(f"{OUT}/ephem.txt", "w")

    def put(k, *v):
        f.write(k + " " + " ".join("%.9g" % x for x in np.ravel(v)) + "\n")
        print(k, *("%.7g" % x for x in np.ravel(v)))
    put("moon", moon), put("sun", sun), put("istanbul", ist), put("odysseus", site)
    put("moonframe", M), put("icrs", R)
    for k, b, mag in (("mercury", "mercury", 0.), ("venus", "venus", -3.9), ("mars", "mars barycenter", 1.6), ("jupiter", "jupiter barycenter", -1.8),
                      ("saturn", "saturn barycenter", .8)):
        d = app(b)
        put(k, [*(d / np.linalg.norm(d)), mag])
    d = np.linalg.norm(site - ist)
    ang = lambda a, b: np.degrees(np.arccos(np.dot(a, b) / np.linalg.norm(a) / np.linalg.norm(b)))
    f.write("# checks\n")
    print("cistern to lander %.1f km = %.5f s; three beats %.1f km" % (d, d / 299792.458, 299792.458 * 3 * 20516 / 48000))
    print("Moon's altitude over the cistern %.1f deg" % (90 - ang(ist, moon - ist)))
    print("Earth above the lander's horizon %.2f deg, width %.3f deg" % (90 - ang(up, toE), 2 * np.degrees(np.arcsin(6371 / np.linalg.norm(site)))))
    print("Sun behind the Earth, off centre by %.3f deg seen from the lander" % ang(sun - site, toE))
    print("cistern on the Earth's disc: %.2f radii from its centre" % (np.linalg.norm(np.cross(ist, toE)) / 6371))
    for k, b in (("sun", sun), ("moon", moon)):
        print("sub-%s point lat %.2f lon %.2f" % (k, np.degrees(np.arcsin(b[2] / np.linalg.norm(b))), np.degrees(np.arctan2(b[1], b[0]))))


def tap(q, name):
    u = "https://gea.esac.esa.int/tap-server/tap/sync?" + urllib.parse.urlencode(dict(REQUEST="doQuery", LANG="ADQL", FORMAT="csv", QUERY=q))
    r = list(csv.DictReader(open(fetch(u, name, 8))))
    assert len(r) < 50000, name + " is cut off at the archive's 50000 rows"
    return r


def stars():
    _, R = moment()
    h = [r for k in range(3) for r in tap(f"SELECT hip,ra,de,vmag,b_v FROM public.hipparcos WHERE hip>={k * 45000} AND hip<{k * 45000 + 45000}", f"hip{k}.csv")]
    y, lo = [], 0.
    for hi in (8., 8.6, 9., 9.25, 9.45, 9.6, 9.75, 9.88, 10.):
        y += tap(f"SELECT ra_deg,de_deg,bt_mag,vt_mag FROM public.tycho2 WHERE vt_mag>={lo} AND vt_mag<{hi} AND hip IS NULL", f"tyc{hi}.csv")
        lo = hi
    x = [(float(s["ra"]), float(s["de"]), float(s["vmag"]), float(s["b_v"] or .6)) for s in h if s["ra"] and s["vmag"]]
    print(len(x), "Hipparcos,", len(y), "Tycho-2")
    for s in y:
        if s["bt_mag"] and s["vt_mag"]:
            v, b = float(s["vt_mag"]), float(s["bt_mag"])
            x.append((float(s["ra_deg"]), float(s["de_deg"]), v - .09 * (b - v), .85 * (b - v)))
    a = np.array(x)
    a = a[np.argsort(a[:, 2])]
    ra, de = np.radians(a[:, 0]), np.radians(a[:, 1])
    d = np.stack([np.cos(de) * np.cos(ra), np.cos(de) * np.sin(ra), np.sin(de)], 1) @ R.T
    bv = np.clip(a[:, 3], -.35, 2)
    T = 4600 * (1 / (.92 * bv + 1.7) + 1 / (.92 * bv + .62))   # Ballesteros 2012
    np.concatenate([d, a[:, 2:3], T[:, None]], 1).astype("<f4").tofile(f"{OUT}/cat_stars.bin")
    print("stars", len(a), "brightest", a[:3, 2], "faintest", a[-1, 2], "T", T.min(), T.max())


def maps():
    half = lambda a: (a[0::2, 0::2] + a[1::2, 0::2] + a[0::2, 1::2] + a[1::2, 1::2]) / 4
    rgb = lambda f, w, h: np.fromfile(f"{OUT}/{f}", "u1").reshape(h, w, 4)[..., :3].astype(np.float32) ** 2.2      # near enough to sRGB for an average
    byte = lambda a: np.clip(a ** (1 / 2.2) + .5, 0, 255).astype("u1")
    m = half(np.fromfile(f"{OUT}/sky/milkyway_lin.rgba16f", "<f2").reshape(4096, 8192, 4).astype(np.float32))
    print("milky way", m.shape, "mean", m[..., :3].mean((0, 1)), "99 %", np.percentile(m[..., 1], 99), "max", m[..., :3].max())
    m.astype("<f2").tofile(f"{OUT}/cat_milky.rgba16f")
    c = half(half(rgb("moon/color.rgba8", 8192, 4096)))
    c *= (.12 * 255 ** 2.2) / c.mean((0, 1)).mean() * .5            # texel * 2 = albedo; the real mean is 0.12
    np.dstack([byte(c), np.full(c.shape[:2], 255, "u1")]).tofile(f"{OUT}/cat_moon.rgba8")
    d = half(rgb("earth/day_region.rgba8", 9600, 5760))
    w = half(np.fromfile(f"{OUT}/earth/water_region_lin.r8", "u1").reshape(5760, 9600).astype(np.float32))
    np.dstack([byte(d), (w + .5).astype("u1")]).tofile(f"{OUT}/cat_day_region.rgba8")
    print("moon", c.shape, "day region", d.shape)


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    for c in sys.argv[1:]:
        {"ephem": ephem, "stars": stars, "maps": maps}[c]()
