"""What an eye sees in TESS's lens: for every pixel one path per glass face (in through the faces before it, mirrored there, out again), from the table "lens" in tess.json alone.
python ghosts.py tess.json out.png [--eye .52 (m)] [--earth 2.8 (radius in degrees)] [--flash 1] [--strike .25 (degrees off its middle)] [--tilt 0 (degrees between lens and Earth)]
[--over picture.png --half .1053 (what half its height shows, m)]. A shader needs the same loop: 14 faces, no triangles."""
import json, sys
import numpy as np

def trace(L, o, d, k):
    """follow rays from the sky to face k and back. o, d: (n, 3), z toward the sky, 0 at the front vertex. Gives the way out, the colour kept, and who got through"""
    f = L["faces"]; n0 = 1.; o, d = o.copy(), d.copy(); c = np.ones((len(o), 3)); ok = np.ones(len(o), bool); st = L["stop"]
    def meet(q, up):
        """to the sphere of face q; its normal against the ray"""
        nonlocal o, ok
        z, R = -q["depth"], q["radius"]; p = o - [0, 0, z]
        if R == 0: t = -p[:, 2] / d[:, 2]; nn = np.tile([0, 0, 1.], (len(o), 1))
        else: m = p + [0, 0, R]; b = np.einsum("ij,ij->i", m, d); h = b * b - np.einsum("ij,ij->i", m, m) + R * R; ok &= h > 0; t = -b + np.where((R > 0) ^ up, -1, 1) * np.sqrt(np.maximum(h, 0)); nn = (m + d * t[:, None]) / R
        o = o + d * t[:, None]; ok &= np.hypot(o[:, 0], o[:, 1]) < q["semi"]; return nn * -np.sign(np.einsum("ij,ij->i", nn, d))[:, None]
    def bend(nn, a, b): nonlocal d, ok; e = a / b; ci = -np.einsum("ij,ij->i", nn, d); s = 1 - e * e * (1 - ci * ci); ok &= s > 0; d = e * d + (e * ci - np.sqrt(np.maximum(s, 0)))[:, None] * nn
    def coat(q, nn): ci = np.clip(-np.einsum("ij,ij->i", nn, d), 0, 1); r = np.array(q["coat"]); return r + (1 - r) * ((1 - ci) ** 5)[:, None]
    def stop(z0, z1):
        nonlocal ok
        if min(z0, z1) < -st["depth"] < max(z0, z1): t = (-st["depth"] - o[:, 2]) / d[:, 2]; p = o + d * t[:, None]; ok &= np.hypot(p[:, 0], p[:, 1]) < st["radius"]
    media = [1.] + [q["n"] for q in f]
    for i in range(k): stop(-f[i - 1]["depth"] if i else 1, -f[i]["depth"]); nn = meet(f[i], False); c *= 1 - coat(f[i], nn); bend(nn, media[i], media[i + 1])
    if k < len(f): stop(-f[k - 1]["depth"] if k else 1, -f[k]["depth"]); nn = meet(f[k], False); c *= coat(f[k], nn)
    else: t = (-L["detector"]["depth"] - o[:, 2]) / d[:, 2]; o = o + d * t[:, None]; ok &= np.abs(o[:, :2]).max(1) < L["detector"]["half"]; nn = np.tile([0, 0, 1.], (len(o), 1)); c *= [.10, .07, .12]
    d = d - 2 * np.einsum("ij,ij->i", nn, d)[:, None] * nn
    for i in range(k - 1, -1, -1): stop(-f[i + 1]["depth"] if i + 1 < len(f) else -L["detector"]["depth"], -f[i]["depth"]); nn = meet(f[i], True); c *= 1 - coat(f[i], nn); bend(nn, media[i + 1], media[i])
    return d, c, ok

def sky(d, R, flash, off, tilt=0.):
    """the Earth at night straight ahead: dark, a few towns, a thin blue ring of twilight; the strike as a small hot point"""
    t = np.radians(tilt); d = np.stack([d[:, 0] * np.cos(t) - d[:, 2] * np.sin(t), d[:, 1], d[:, 0] * np.sin(t) + d[:, 2] * np.cos(t)], 1); a = np.degrees(np.arctan2(np.hypot(d[:, 0], d[:, 1]), d[:, 2])); ring = np.exp(-((a - R) / (.02 * R)) ** 2) * (a < R) + np.exp(-np.maximum(a - R, 0) / (.018 * R)) * (a >= R); q = np.degrees(np.hypot(d[:, 0] - np.radians(off), d[:, 1])); return ring[:, None] * np.array([.35, .62, 1.]) * 2.2 + flash * (np.exp(-(q / .05) ** 2) * 60 + .05 / (1 + (q / .12) ** 2) ** 1.5 * 3)[:, None] * np.array([.93, .96, 1.])

if __name__ == "__main__":
    import cv2
    opt = lambda n, v: type(v)(sys.argv[sys.argv.index(n) + 1]) if n in sys.argv else v; L = json.load(open(sys.argv[1]))["lens"]; D, R, fl, off, tilt, over = opt("--eye", .52), opt("--earth", 2.8), opt("--flash", 1.), opt("--strike", .25), opt("--tilt", 0.), opt("--over", ""); W, H, S = 1280, 720, 2; r0 = L["faces"][0]["semi"]; half = opt("--half", r0 * 540 / 370)      # the rim of the glass on the circle of the film: 370 of 1080 lines
    x, y = np.meshgrid((np.arange(W * S) + .5) / S - W / 2, H / 2 - (np.arange(H * S) + .5) / S); p = np.stack([x.ravel(), y.ravel(), 0 * x.ravel()], 1) * half / (H / 2); eye = np.array([0, 0, D]); d = p - eye; d /= np.linalg.norm(d, axis=1, keepdims=True); I = np.zeros((len(p), 3)); keep = np.hypot(p[:, 0], p[:, 1]) < r0 * 1.02
    for k in range(len(L["faces"]) + 1):
        o_ = np.tile(eye, (keep.sum(), 1)); dd, c, ok = trace(L, o_, d[keep], k); I[keep] += np.where(ok[:, None], c * sky(dd, R, fl, off, tilt), 0)
    I = cv2.resize(I.reshape(H * S, W * S, 3), (W, H), interpolation=cv2.INTER_AREA)
    if over: B = (cv2.imread(over)[..., ::-1] / 255.) ** 2.2; q = np.hypot(*np.meshgrid(np.arange(W) - W / 2 + .5, np.arange(H) - H / 2 + .5)) * half / (H / 2); I += -np.log(1 - np.minimum(B, .97)) / 1.6 * np.clip((q - r0 * .80) / (r0 * .06), 0, 1)[..., None]
    g = sum(cv2.GaussianBlur(I, (0, 0), s) * w for s, w in ((3, .06), (12, .03), (40, .012))); I = 1 - np.exp(-(I + g) * 1.6); cv2.imwrite(sys.argv[2], (np.clip(I, 0, 1) ** (1 / 2.2) * 255).astype(np.uint8)[..., ::-1])
