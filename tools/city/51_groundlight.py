"""groundlight_lin.png: light of all lamps on the ground, 16 bit, linear: lux = value / 65535 * 400 (LUX in common.py). Up to 150 lux it is exact, above
that it bends over softly and never reaches 400. groundlight.png: the same in 8 bit sRGB (1.0 is 400 lux, too). A lux map as .exr stays in tmp for the preview.
8192 x 8192 over 16 x 16 km: column = (x + 8000) / 16000 * 8192, row = (z + 8000) / 16000 * 8192; row 0 is the northern edge."""
import ctypes, glob, subprocess, cv2, OpenEXR, time
from common import *
t0 = time.time(); so = f"{TMP}/libgroundlight.so"; subprocess.run(["g++", "-O3", "-march=native", "-ffast-math", "-shared", "-fPIC", "-std=c++17", os.path.join(os.path.dirname(os.path.abspath(__file__)), "groundlight.cpp"), "-o", so, "-lpthread"], check=True)
lib = ctypes.CDLL(so); fp = ctypes.POINTER(ctypes.c_float); P = lambda a: a.ctypes.data_as(fp); N, CELL = 8192, 16000 / 8192; new = lambda v: np.full((N, N), v, np.float32); lib.raster.argtypes = [ctypes.c_char_p, fp, ctypes.c_int, ctypes.c_float, ctypes.c_uint32]; lib.splat.argtypes = [fp, ctypes.c_int, fp, fp, fp, fp, ctypes.c_int, ctypes.c_float, ctypes.c_int]
g, top, tree = new(0), new(-50), new(-50); lib.raster(f"{OUT}/terrain.rtm".encode(), P(g), N, CELL, 0xFFFF); lib.raster(f"{OUT}/landmarks.rtm".encode(), P(g), N, CELL, 1 << T_ASPHALT | 1 << T_PAVING)      # bridge decks are ground, too
for f in sorted(glob.glob(f"{OUT}/buildings_*.rtm")) + [f"{OUT}/landmarks.rtm", f"{OUT}/historic.rtm"]: lib.raster(f.encode(), P(top), N, CELL, 0xFFFF & ~(1 << T_ASPHALT | 1 << T_PAVING))
q = np.fromfile(f"{OUT}/trees.bin", np.float32).reshape(-1, 8); q = q[np.argsort(q[:, 1] + q[:, 3])]; c = np.round(((q[:, [0, 2]] + 8000) / CELL - .5) * 16).astype(int)
for (a, b), t in zip(c.tolist(), q): cv2.circle(tree, (a, b), max(8, int(t[4] * .85 / CELL * 16)), float(t[1] + .85 * t[3]), -1, cv2.LINE_8, 4)
print("height maps", round(time.time() - t0), "s", flush=True)
L = np.fromfile(f"{OUT}/lamps.bin", np.float32).reshape(-1, 7); F = np.fromfile(f"{OUT}/floods.bin", np.float32).reshape(-1, 12); spill = np.c_[F[:, 0], F[:, 1] + 3.0, F[:, 2], F[:, 6:9], F[:, 9] * .012].astype(np.float32); L = np.ascontiguousarray(np.vstack([L, spill]).astype(np.float32)); E = np.zeros((N, N, 3), np.float32); lib.splat(P(L), len(L), P(g), P(top), P(tree), P(E), N, CELL, 12); print("lamps", len(L), round(time.time() - t0), "s", flush=True)
house = (top > g + 2.2).astype(np.float32); w = 1 - house
def blur(a, s): return cv2.GaussianBlur(a, (0, 0), s, borderType=cv2.BORDER_REPLICATE)
E = E * w[..., None]; E = E + .14 * blur(E, 5.0) / np.maximum(blur(w, 5.0), .25)[..., None]                    # light thrown back by walls and paving
near = blur(E * w[..., None], 1.3) / np.maximum(blur(w, 1.3), .02)[..., None]; E = E * w[..., None] + near * (house * np.clip(blur(w, 1.3) * 6, 0, 1))[..., None]      # the edge of a footprint takes the light in front of it, so walls can read the map
E = blur(E, .75).astype(np.float32); m = E.max(2); soft = np.where(m > 150, 150 + 250 * (1 - np.exp(-(m - 150) / 250)), m) / np.maximum(m, 1e-6); print("lux: max %.0f, mean over lit ground %.1f, 99 %% %.0f, share above 150: %.5f" % (m.max(), E[m > .1].mean(), np.percentile(m[::4, ::4], 99), (m > 150).mean())); E *= soft[..., None]
s = E / LUX; save_png(f"{OUT}/groundlight_lin.png", np.round(s[..., ::-1] * 65535).astype(np.uint16)); s = np.where(s <= .0031308, 12.92 * s, 1.055 * np.maximum(s, 1e-8) ** (1 / 2.4) - .055); save_png(f"{OUT}/groundlight.png", np.round(s[..., ::-1] * 255).astype(np.uint8))
OpenEXR.File({"compression": OpenEXR.ZIP_COMPRESSION, "type": OpenEXR.scanlineimage}, {"RGB": OpenEXR.Channel(E.astype(np.float16))}).write(f"{TMP}/groundlight_lin.exr")

cv2.imwrite(f"{ROOT}/out/city/gl.png", cv2.resize(np.round(255 * np.clip(E / 40, 0, 1) ** (1 / 2.2)).astype(np.uint8)[..., ::-1], (1600, 1600), interpolation=cv2.INTER_AREA)); c = slice(3796, 4396); cv2.imwrite(f"{ROOT}/out/city/gl0.png", cv2.resize(np.round(255 * np.clip(E[c, c] / 40, 0, 1) ** (1 / 2.2)).astype(np.uint8)[..., ::-1], (1500, 1500), interpolation=cv2.INTER_CUBIC)); print("done", round(time.time() - t0), "s")
