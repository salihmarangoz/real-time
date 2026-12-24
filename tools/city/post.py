"""Haze and film curve for the previews: post.py IN.exr OUT.png [--haze per_metre] [--col r,g,b] [--exp stops] [--night]"""
import sys, numpy as np, OpenEXR, cv2
A = sys.argv
def opt(n, d): return A[A.index(n) + 1] if n in A else d
f = OpenEXR.File(A[1]); ch = {}
for p in f.parts:
    for k, c in p.channels.items(): ch[(p.name() + "." if len(f.parts) > 1 else "") + k] = np.asarray(c.pixels)
rgb = next(v for k, v in ch.items() if "Combined" in k and v.ndim == 3)[..., :3].astype(np.float32) if any("Combined" in k and v.ndim == 3 for k, v in ch.items()) else np.stack([next(v for k, v in ch.items() if k.endswith("Combined." + c)) for c in "RGB"], -1).astype(np.float32)
mk = [v for k, v in ch.items() if "Mist" in k][0].astype(np.float32); mk = mk[..., 0] if mk.ndim == 3 else mk
d = mk * 40000
hz = float(opt("--haze", ".00006")); col = np.array([float(x) for x in opt("--col", ".10,.072,.052").split(",")], np.float32)
T = np.exp(-d * hz)[..., None]; x = rgb * T + col * (1 - T)
g = x * 0
for s, w in ((2.5, .5), (9, .3), (32, .2)): g += w * cv2.GaussianBlur(np.minimum(x, 30), (0, 0), s * x.shape[1] / 1600)
x = (x * .88 + g * .12) * 2.0 ** float(opt("--exp", "0"))
a, b, c, dd, e = 2.51, .03, 2.43, .59, .14; x = x * .8; y = np.clip(x * (a * x + b) / (x * (c * x + dd) + e), 0, 1) ** (1 / 2.2)
cv2.imwrite(A[2], (y[..., ::-1] * 255 + .5).astype(np.uint8)); print(A[2], "mean", y.mean())
