# 4K scans -> 2K packed raw textures: *_a.raw rgba8 (sRGB colour, ao), *_b.raw rgba8 (normal xy, rough, height), *_h.raw u16 height
import sys, numpy as np
from concurrent.futures import ProcessPoolExecutor
try:
    import cv2; rd = lambda p: cv2.imread(p, cv2.IMREAD_UNCHANGED)
except ImportError:
    sys.exit('needs cv2')
D = 'assets/cistern/'
SETS = {'brick': 'church_bricks_03', 'wall': 'medieval_red_brick', 'stone': 'grey_plaster_02'}
def box(a):
    a = a.astype(np.float32); a = a[..., None] if a.ndim == 2 else a
    while a.shape[0] > 2048: a = (a[::2, ::2] + a[1::2, ::2] + a[::2, 1::2] + a[1::2, 1::2]) / 4
    return a
def one(kv):
    out, k = kv; import os
    f = lambda m: next(D + k + m + e for e in ('.png', '.jpg') if os.path.exists(D + k + m + e))
    norm = lambda a: a.astype(np.float32) / (65535 if a.dtype == np.uint16 else 255)
    s2l = lambda x: np.where(x <= .04045, x / 12.92, ((x + .055) / 1.055) ** 2.4); l2s = lambda x: np.where(x <= .0031308, x * 12.92, 1.055 * np.maximum(x, 0) ** (1 / 2.4) - .055)
    col = l2s(box(s2l(norm(rd(f('_col'))[..., :3][..., ::-1])))); ao = box(norm(rd(f('_ao_lin'))))[..., :1]
    n = box(norm(rd(f('_nor_lin'))[..., :3][..., ::-1]))[..., :2]; r = box(norm(rd(f('_rough_lin'))))[..., :1]; h = box(norm(rd(f('_height_lin'))))[..., :1]
    lo, hi = np.percentile(h, .1), np.percentile(h, 99.9); hh = np.clip((h - lo) / (hi - lo), 0, 1); q = lambda a: (np.clip(a, 0, 1) * 255 + .5).astype(np.uint8)
    q(np.concatenate([col, ao], -1)).tofile(D + out + '_a.raw'); q(np.concatenate([n, r, hh], -1)).tofile(D + out + '_b.raw'); (hh * 65535 + .5).astype(np.uint16).tofile(D + out + '_h.raw')
    return f'{out}: height range {hi - lo:.3f}, mean colour (linear) {s2l(col).mean((0, 1)).round(3)}, rough {r.mean():.2f}, mean height {hh.mean():.2f}'
if __name__ == '__main__':
    with ProcessPoolExecutor(3) as p:
        for s in p.map(one, SETS.items()): print(s)
