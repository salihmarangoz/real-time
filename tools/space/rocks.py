#!/usr/bin/env python3
"""moon_ground, rocks: turn NASA's 3D scans of 22 Apollo samples into rock variants.

Every variant is centred on its centre of mass, has the largest diameter 1, stands in a stable pose (y up; sawn faces of the samples down)
and exists in three sizes: rock_XX_a (60k triangles), _b (5k), _c (500). Eight large boulders come from the full scans in other proportions,
with extra roughness below the scan's own detail (boulder_X_a, 160k triangles, _b 12k, _c 1.2k).
uv = (albedo, openness): linear reflectance, and how open the spot is to the sky (1 = fully open).
rocks.py scans | rocks.py boulders"""
import glob, json, os, sys
import numpy as np
import rtm
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../")

SRC = ROOT + "work/space/src/apollo"
OUT = ROOT + "assets/space/moon_ground"
# highland breccias and anorthosites first: they fit the south polar highlands; mare basalts are rare guests
KIND = {"14305-18": 1, "14316-0": 1, "14321-1404": 1, "60019-4": 1, "60025-241": 1, "60639-0": 1, "65035-0": 1, "67016-2": 1, "70175-0": .6, "70295-0": 1,
        "76535-0": 1, "78236-0": 1, "79115-0": 1, "10021-79": .6, "12013-11": .6, "10017-15": .3, "10022-53": .3, "12019-0": .4, "12038-7": .4,
        "15016-0": .15, "15556-0": .15, "70017-8": .2}


def weld(v, t):
    q = np.round((v - v.min(0)) / np.ptp(v) * 2e6).astype(np.int64)
    _, i, inv = np.unique(q, axis=0, return_index=True, return_inverse=True)
    t = inv.reshape(-1)[t]
    t = t[(t[:, 0] != t[:, 1]) & (t[:, 1] != t[:, 2]) & (t[:, 0] != t[:, 2])]
    return v[i], t, i


def volume_centre(v, t):
    a, b, c = v[t[:, 0]], v[t[:, 1]], v[t[:, 2]]
    d = np.einsum("ij,ij->i", a, np.cross(b, c)) / 6
    return (d[:, None] * (a + b + c) / 4).sum(0) / d.sum(), d.sum()


def rot_to(a, b=(0, -1, 0)):
    """rotation matrix that turns unit vector a onto b"""
    a, b = np.asarray(a, float), np.asarray(b, float)
    v, c = np.cross(a, b), a @ b
    if c < -0.99999:
        o = np.cross(a, [1, 0, 0]) if abs(a[0]) < .9 else np.cross(a, [0, 0, 1])
        o /= np.linalg.norm(o)
        return 2 * np.outer(o, o) - np.eye(3)
    k = np.array([[0, -v[2], v[1]], [v[2], 0, -v[0]], [-v[1], v[0], 0]])
    return np.eye(3) + k + k @ k / (1 + c)


def sawn(v, t):
    """largest flat face: (area share, outward normal)"""
    p = v[t]
    n = np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0])
    a = np.linalg.norm(n, axis=1)
    n = n / np.maximum(a[:, None], 1e-30)
    q = np.round(n * 6).astype(int)
    best = (0, None)
    u, inv = np.unique(q, axis=0, return_inverse=True)
    w = np.bincount(inv.reshape(-1), a)
    for i in np.argsort(-w)[:12]:
        m = (n * a[:, None])[inv.reshape(-1) == i].sum(0)
        m /= np.linalg.norm(m)
        near = n @ m > 0.985
        d = p.mean(1) @ m
        h, e = np.histogram(d[near], 200, weights=a[near])
        j = int(np.argmax(h))
        on = near & (np.abs(d - (e[j] + e[j + 1]) / 2) < 0.008 * np.ptp(v))
        s = a[on].sum() / a.sum()
        if s > best[0]:
            m2 = (n * a[:, None])[on].sum(0)
            best = (s, m2 / np.linalg.norm(m2))
    return best


def stable(v, c):
    """facet of the convex hull on which the body rests best: outward normal"""
    from scipy.spatial import ConvexHull
    h = ConvexHull(v)
    n = h.equations[:, :3]
    d = -h.equations[:, 3] - n @ c            # height of the centre over the facet
    u = np.round(n * 25).astype(int)
    k, inv = np.unique(u, axis=0, return_inverse=True)
    area = np.bincount(inv.reshape(-1), h.area_facets_ if hasattr(h, "area_facets_") else facet_area(v, h.simplices))
    s = [area[i] / max(d[inv.reshape(-1) == i].mean(), 1e-9) ** 2 for i in range(len(k))]
    i = int(np.argmax(s))
    m = n[inv.reshape(-1) == i].mean(0)
    return m / np.linalg.norm(m)


def facet_area(v, s):
    return np.linalg.norm(np.cross(v[s[:, 1]] - v[s[:, 0]], v[s[:, 2]] - v[s[:, 0]]), axis=1) / 2


def openness(v, n, t, rays=48, dist=0.35):
    """share of the outer hemisphere that is not blocked nearby, by ray casting on the GPU-free way: Embree through trimesh is not
    needed, a voxel march is enough for a soft term"""
    import torch
    G = 96
    lo, hi = v.min(0) - .05, v.max(0) + .05
    s = (hi - lo).max() / G
    occ = torch.zeros((G, G, G), device="cuda")
    p = v[t]
    w = np.random.default_rng(1).dirichlet([1, 1, 1], (len(t), 6 if len(t) > 20000 else 40))
    q = np.einsum("nkj,njc->nkc", w, p).reshape(-1, 3)
    i = torch.from_numpy(((q - lo) / s).astype(np.int64)).cuda().clamp(0, G - 1)
    occ[i[:, 2], i[:, 1], i[:, 0]] = 1
    occ = torch.nn.functional.avg_pool3d(occ[None, None], 3, 1, 1)
    d = torch.randn(rays, 3, generator=torch.Generator().manual_seed(3)).cuda()
    d = d / d.norm(dim=1, keepdim=True)
    V, Nn = torch.from_numpy(v.astype(np.float32)).cuda(), torch.from_numpy(n.astype(np.float32)).cuda()
    L = torch.tensor(lo, dtype=torch.float32, device="cuda")
    vis, tot = torch.zeros(len(v), device="cuda"), torch.zeros(len(v), device="cuda")
    for k in range(rays):
        c = (Nn @ d[k]).clamp(0)
        o = torch.zeros(len(v), device="cuda")
        for r in torch.linspace(2.6 * s, dist, 9).tolist():
            g = ((V + d[k] * r - L) / (s * G) * 2 - 1)
            o = torch.maximum(o, torch.nn.functional.grid_sample(occ, g.view(1, 1, 1, -1, 3), align_corners=False)[0, 0, 0, 0])
        vis += c * (1 - (o * 2.2).clamp(0, 1))
        tot += c
    return (vis / tot.clamp(min=1e-6) / 0.75).clamp(0, 1).cpu().numpy()


def texture_albedo(d, v, t, vt, tt, keep):
    """reflectance per welded vertex from the scan's photo texture, scaled to a plausible rock albedo"""
    from PIL import Image
    Image.MAX_IMAGE_PIXELS = None
    f = [x for x in glob.glob(d + "/*") if x.lower().endswith((".jpg", ".png"))]
    if not f or not len(vt):
        return np.full(len(keep), 0.22, np.float32)
    im = np.asarray(Image.open(f[0]).convert("RGB").resize((2048, 2048), Image.BOX), np.float32) / 255
    im = (im ** 2.2) @ np.array([.2126, .7152, .0722], np.float32)
    first = np.zeros(t.max() + 1, np.int64)
    first[t.reshape(-1)] = tt.reshape(-1)
    uv = vt[first[keep]]
    a = im[((1 - uv[:, 1] % 1) * 2047).astype(int), (uv[:, 0] % 1 * 2047).astype(int)]
    a = (a + 0.004) / np.median(a + 0.004)
    return (0.21 * np.clip(a ** 0.3, 0.55, 1.6)).astype(np.float32)     # the photos hold flash shading too: compress


def simplify(v, t, n):
    import fast_simplification
    if len(t) <= n:
        return v, t
    return fast_simplification.simplify(v.astype(np.float32), t.astype(np.int32), target_reduction=1 - n / len(t))


def save(name, v, t, alb_src):
    """alb_src = (positions, albedo) to pick from"""
    from scipy.spatial import cKDTree
    n = rtm.normals(v, t)
    al = alb_src[1][cKDTree(alb_src[0]).query(v, workers=8)[1]]
    op = openness(v, n, t)
    rtm.write(f"{OUT}/{name}.rtm", v, t, n, np.stack([al, op], 1))
    return dict(file=f"moon_ground/{name}.rtm", triangles=int(len(t)), min=v.min(0).round(4).tolist(), max=v.max(0).round(4).tolist())


def scans():
    os.makedirs(OUT, exist_ok=True)
    res = []
    for i, (s, w) in enumerate(KIND.items()):
        d = f"{SRC}/{s}"
        v0, t0, vt, tt = rtm.read_obj(glob.glob(d + "/*.obj")[0])
        v, t, keep = weld(v0, t0)
        al = texture_albedo(d, v0, t0, vt, tt, keep)
        c, vol = volume_centre(v, t)
        if vol < 0:
            t = t[:, ::-1]
        share, m = sawn(v, t)
        down = m if share > 0.027 else stable(v, c)
        M = rot_to(down)
        v = (v - c) @ M.T
        # widest horizontal direction along x
        e = np.linalg.eigh(np.cov(v[:, [0, 2]].T))[1][:, 1]
        a = np.arctan2(e[1], e[0])
        v = v @ np.array([[np.cos(a), 0, -np.sin(a)], [0, 1, 0], [np.sin(a), 0, np.cos(a)]])
        v /= np.ptp(v, axis=0).max()
        r = dict(sample=s.replace("-", ","), weight=w, sawn=round(float(share), 3), albedo=float(al.mean().round(3)), lod=[])
        for q, tri in (("a", 60000), ("b", 5000), ("c", 500)):
            vv, ti = simplify(v, t, tri)
            r["lod"].append(save(f"rock_{i:02d}_{q}", vv, ti, (v, al)))
        res.append(r)
        print(i, s, "sawn %.3f" % share, "size", np.ptp(v, axis=0).round(2), [x["triangles"] for x in r["lod"]], flush=True)
    json.dump(res, open(ROOT + "work/space/rocks_scans.json", "w"), indent=1)


# ---------------------------------------------------------------- boulders
def lattice_noise(p, freq, seed):
    """smooth 3D noise (cubic B-spline over a random lattice) at points p"""
    import torch
    g = torch.Generator(device="cuda").manual_seed(seed)
    n = 64
    lat = torch.randn((n, n, n), generator=g, device="cuda")
    q = p * freq + 1000.37
    j = torch.floor(q)
    f = q - j
    j = j.long()
    w = torch.stack([(1 - f) ** 3 / 6, (3 * f ** 3 - 6 * f ** 2 + 4) / 6, (-3 * f ** 3 + 3 * f ** 2 + 3 * f + 1) / 6, f ** 3 / 6], 0)
    o = torch.zeros(len(p), device="cuda")
    for x in range(4):
        for y in range(4):
            for z in range(4):
                o += lat[(j[:, 0] + x) % n, (j[:, 1] + y) % n, (j[:, 2] + z) % n] * w[x, :, 0] * w[y, :, 1] * w[z, :, 2]
    return o * 1.9


def boulders():
    """full resolution scans in other proportions, with fracture-like roughness added below the scan's own detail"""
    import torch
    base = [("14321-1404", (1.2, .95, 1.0), 0), ("67016-2", (1.0, .95, 1.1), 180), ("60025-241", (1.05, 1.0, .9), 0), ("70175-0", (1.0, .85, 1.0), 180),
            ("65035-0", (1.0, 1.1, 1.0), 0), ("12019-0", (1.05, 1.15, 1.0), 180), ("60019-4", (.9, 1.1, 1.05), 0), ("10017-15", (1.15, .9, 1.0), 180)]
    res = []
    for b, (s, sc, flip) in enumerate(base):
        d = f"{SRC}/{s}"
        v0, t0, vt, tt = rtm.read_obj(glob.glob(d + "/*.obj")[0])
        v, t, keep = weld(v0, t0)
        al = texture_albedo(d, v0, t0, vt, tt, keep)
        c, vol = volume_centre(v, t)
        if vol < 0:
            t = t[:, ::-1]
        share, m = sawn(v, t)
        v = (v - c) @ rot_to(m if share > 0.027 else stable(v, c)).T
        if flip:
            v = v * np.array([1, -1, -1])
        v = v * np.array(sc)
        v /= np.ptp(v, axis=0).max()
        n = rtm.normals(v, t)
        P, Nn = torch.from_numpy(v.astype(np.float32)).cuda(), torch.from_numpy(n).cuda()
        h = torch.zeros(len(v), device="cuda")
        for k, (f, amp) in enumerate(((9, .0060), (19, .0040), (41, .0026), (85, .0016), (150, .0010))):
            x = lattice_noise(P + 0.02 * torch.stack([lattice_noise(P, 7, 900 + 9 * b + q) for q in range(3)], 1), f, 100 * b + k)
            h += amp * (x if k % 2 else 0.8 - 1.7 * x.abs())      # billows and ridges in turn: broken rock, not dough
        v = (P + Nn * h[:, None]).cpu().numpy()
        c, _ = volume_centre(v.astype(float), t)
        v = v - c
        v = (v / np.ptp(v, axis=0).max()).astype(np.float32)
        al = al * 0.85 * (1 + 0.10 * lattice_noise(P, 6, 7000 + b).cpu().numpy()).clip(.7, 1.3)
        r = dict(sample="boulder, from " + s.replace("-", ","), weight=0, albedo=round(float(al.mean()), 3), lod=[])
        for l, tri in (("a", 160000), ("b", 12000), ("c", 1200)):
            a, bb = simplify(v, t, tri)
            r["lod"].append(save(f"boulder_{b}_{l}", a, bb, (v, al.astype(np.float32))))
        res.append(r)
        print("boulder", b, s, "size", np.ptp(v, axis=0).round(2), [x["triangles"] for x in r["lod"]], flush=True)
    json.dump(res, open(ROOT + "work/space/rocks_boulders.json", "w"), indent=1)


if __name__ == "__main__":
    {"scans": scans, "boulders": boulders}[sys.argv[1]]()
