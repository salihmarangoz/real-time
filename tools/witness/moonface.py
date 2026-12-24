"""The near side of the Moon for bar 103, from the maps of tools/space: seen from above the middle of the near side, equidistant (distance from the middle of
the picture is the angle on the ground, 105 degrees at its edge). -> assets/craft/moonface.rgba16f, 2048 x 2048: slope to the east, slope to the north,
brightness of the ground, its redness (red / blue)   python tools/witness/moonface.py [OUT]"""
import sys
import numpy as np
from scipy.ndimage import gaussian_filter, map_coordinates
N = 2048; A = "assets/space/moon/"
def srgb(v): v = v / 255; return np.where(v <= .04045, v / 12.92, ((v + .055) / 1.055) ** 2.4)
c = np.fromfile(A + "color.rgba8", np.uint8).reshape(4096, 8192, 4)[..., :3].astype(np.float32); c = srgb(c).astype(np.float32); h = np.fromfile(A + "height_lin.r16", "<u2").reshape(5760, 11520).astype(np.float32) * .5
y, x = np.mgrid[0:N, 0:N].astype(np.float32); x = (x + .5) / N * 2 - 1; y = 1 - (y + .5) / N * 2; r = np.hypot(x, y); a = np.minimum(r, 1.) * np.radians(105); s = np.where(r > 1e-6, np.sin(a) / np.maximum(r, 1e-6), 1.)
v = np.stack([np.cos(a), x * s, y * s], -1); lat = np.arcsin(np.clip(v[..., 2], -1, 1)); lon = np.arctan2(v[..., 1], v[..., 0])      # x to the Earth, z north
def look(m, blur=0):
    H, W = m.shape; m = gaussian_filter(m, blur, mode=("nearest", "wrap")) if blur else m; return map_coordinates(m, [(.5 - lat / np.pi) * H - .5, (lon / (2 * np.pi) + .5) * W - .5], order=1, mode="grid-wrap")
R = 1737400.; H, W = h.shape; h = gaussian_filter(h, .7, mode=("nearest", "wrap")); clat = np.cos((.5 - (np.arange(H) + .5) / H) * np.pi)[:, None]; e = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) / (2 * 2 * np.pi * R / W * np.maximum(clat, .02)); n = -np.gradient(h, axis=0) / (np.pi * R / H)
L = c @ np.array([.2126, .7152, .0722], np.float32); red = np.clip(c[..., 0] / np.maximum(c[..., 2], 1e-3), .5, 3)
o = np.stack([look(e), look(n), look(L, .6), look(red, 3)], -1).astype(np.float16); f = sys.argv[1] if len(sys.argv) > 1 else "assets/craft/moonface.rgba16f"; o.tofile(f); print(f, "slopes", o[..., :2].astype(float).std(), "brightness", o[..., 2].astype(float).mean(), o[..., 2].max(), "redness", o[..., 3].astype(float).mean())
