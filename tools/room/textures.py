"""Surfaces of the dark room out of scans (fetch.py): the walls' paint as one piece without repeats, and planks cut into strips. Writes assets/room/*.tex:
"RTEX", u32 width, height, mips, format (0: BC7 of rgba, 1: BC5 of rg), then the blocks of all mips. NAME_a: colour (sRGB) and roughness; NAME_n: slope of the surface."""
import os, sys
import cv2, etcpak, numpy as np
from concurrent.futures import ThreadPoolExecutor
from models import load
D = 'work/room/'; O = 'assets/room/'; os.makedirs(O, exist_ok=True); rng = np.random.default_rng(3)
lin = lambda x: np.where(x <= .04045, x / 12.92, ((x + .055) / 1.055) ** 2.4).astype(np.float32); srgb = lambda x: np.where(x <= .0031308, x * 12.92, 1.055 * np.maximum(x, 1e-9) ** (1 / 2.4) - .055).astype(np.float32)
smooth = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1)); lum = lambda c: c @ np.array([.2126, .7152, .0722], np.float32)


def scan(k, m):
    a = cv2.imread(D + k + '_' + m + ('.png' if m == 'height' else '.jpg'), -1); a = a[..., 2::-1] if a.ndim == 3 and m != 'height' else a if a.ndim == 2 else a[..., 0]
    a = a.astype(np.float32) / (65535 if a.dtype == np.uint16 else 255); return lin(a) if m == 'col' else a


def halve(a): return (a[::2, ::2] + a[1::2, ::2] + a[::2, 1::2] + a[1::2, 1::2]) / 4


def save(name, a, n):                                     # a: linear colour + roughness; n: slopes, -1..1 for -SLOPE..SLOPE
    for ext, img, fmt in (('a', a, 0), ('n', n, 1)):
        h, w = img.shape[:2]; out = []; m = 0
        while min(img.shape[:2]) >= 4:
            q = np.concatenate([srgb(np.clip(img[..., :3], 0, 1)), img[..., 3:]], -1) if fmt == 0 else img * .5 + .5; q = (np.clip(q, 0, 1) * 255 + .5).astype(np.uint8); H = q.shape[0]; rows = max(4, (H // 16) // 4 * 4)
            if fmt: q = np.concatenate([q, np.zeros_like(q[..., :1]), np.full_like(q[..., :1], 255)], -1)
            par = etcpak.BC7CompressBlockParams() if fmt == 0 else None
            f = (lambda s: etcpak.compress_bc7(s.tobytes(), s.shape[1], s.shape[0], par)) if fmt == 0 else (lambda s: etcpak.compress_bc5(s.tobytes(), s.shape[1], s.shape[0]))
            with ThreadPoolExecutor(12) as ex: out.append(b''.join(ex.map(f, [np.ascontiguousarray(q[i:i + rows]) for i in range(0, H, rows)])))
            img = halve(img); m += 1
        with open(f'{O}{name}_{ext}.tex', 'wb') as f: f.write(b'RTEX' + np.array([w, h, m, fmt], '<u4').tobytes() + b''.join(out))
        print(name, ext, w, h, m, sum(map(len, out)) >> 20, 'MB', flush=True)


SLOPE = 1.5
def slopes(h, metres):                                    # of a height map in metres, metres: size of a texel
    return np.stack([cv2.Sobel(h, cv2.CV_32F, 1, 0, scale=1 / (8 * metres)), cv2.Sobel(h, cv2.CV_32F, 0, 1, scale=1 / (8 * metres))], -1) / SLOPE


def noise(w, h, cell, oct=4, seed=0):                     # soft noise, 0..1, first octave 'cell' texels wide
    r = np.random.default_rng(seed); s = np.zeros((h, w), np.float32); a = 1; t = 0
    for i in range(oct):
        c = max(cell / 2 ** i, 2); g = r.random((int(h / c) + 4, int(w / c) + 4)).astype(np.float32); s += a * cv2.warpAffine(g, np.float32([[c, 0, -c], [0, c, -c]]), (w, h), flags=cv2.INTER_CUBIC); t += a; a *= .5
    return s / t


def plaster():
    """6.4 x 3.12 m, u from the far corner (z = -2.9) to the near one, v upwards from the floor. White emulsion on smooth plaster, as a painter leaves it: rolled in upright lanes, cut in with a brush along ceiling, corners and floor. Even, for the picture needs a calm wall"""
    W, H, px = 8192, 4096, 6.4 / 8192; t = int(1.35 / px); fit = lambda m: cv2.resize(scan('white_stucco', m), (t, t), interpolation=cv2.INTER_AREA); yy, xx = np.mgrid[0:H, 0:W]; X, Y = xx * px, (yy + .5) * px
    g, h = lum(fit('col')), fit('height'); g /= g.mean(); G, PH = g[yy % t, xx % t], h[yy % t, xx % t]; big, mid = noise(W, H, 1300, 4, 21), noise(W, H, 260, 4, 22)
    edge = np.minimum(np.minimum(X, 6.4 - X), np.minimum(Y, 3.12 - Y)) + .02 * (mid - .5); cut = smooth(.075, .055, edge); lane = X / .225 + .10 * (noise(W, H, 900, 2, 25) - .5); lap = np.exp(-((lane % 1 - .5) / .035) ** 2) * (1 - cut)      # where two lanes of the roller meet the coat is a little thicker
    b = np.random.default_rng(8); brush = cv2.resize(b.random((H // 200, W // 4)).astype(np.float32), (W, H), interpolation=cv2.INTER_CUBIC) - .5
    col = np.array([.665, .65, .61], np.float32) * (1 + .10 * (G - 1) + .030 * (big - .5) + .020 * (mid - .5) + .008 * lap + .012 * cut * brush)[..., None]; height = .00042 * (PH - .5) * (1 - .6 * cut) + .0011 * (big - .5) + .00022 * (mid - .5) + .00003 * lap + .00006 * cut * brush
    save('plaster', np.concatenate([col, (.80 - .05 * lap + .04 * (mid - .5))[..., None]], -1).astype(np.float32), slopes(height.astype(np.float32), px)); prev('plaster', col[::-1])


def strips(name, k, cuts, turn, W, H, colour=None, relief=1.):
    """Planks of a scan side by side, 256 texels each: a board takes one of the eight"""
    c, nn, r = scan(k, 'col'), scan(k, 'nor'), cv2.resize(scan(k, 'rough'), (4096, 4096)); r = r if r.ndim == 2 else r[..., 0]; s = -(nn[..., :2] * 2 - 1) / np.maximum(nn[..., 2:] * 2 - 1, .2); s[..., 1] *= -1                 # slopes along columns and rows
    if turn: c, r, s = c.transpose(1, 0, 2), r.T, s.transpose(1, 0, 2)[..., ::-1]
    A, N = [], []
    for i in range(8):
        a, b = cuts[i % len(cuts)]; j = np.arange(a, b) % 4096; f = i >= len(cuts); cc, rr, ss = c[:, j], r[:, j], s[:, j].copy()
        if f: cc, rr, ss = cc[::-1, ::-1], rr[::-1, ::-1], -ss[::-1, ::-1]
        z = lambda x: cv2.resize(x, (W // 8, H), interpolation=cv2.INTER_AREA); A.append(np.concatenate([z(cc), z(rr)[..., None]], -1)); N.append(z(ss))
    A, N = np.concatenate(A, 1), np.concatenate(N, 1) * relief / SLOPE
    if colour: A[..., :3] = colour(A[..., :3])
    save(name, A.astype(np.float32), N.astype(np.float32)); prev(name, A[..., :3])


def model(name, files, S, tint=1.):                       # of models.py: their own maps, half as large
    im = lambda p: cv2.resize(cv2.imread(p, cv2.IMREAD_COLOR)[..., ::-1].astype(np.float32) / 255, (S, S), interpolation=cv2.INTER_AREA); c, n, a = lin(im(files['col'])), im(files['nor']) * 2 - 1, im(files['arm']); s = -n[..., :2] / np.maximum(n[..., 2:], .2); s[..., 1] *= -1
    save(name, np.concatenate([c * tint, a[..., 1:2]], -1).astype(np.float32), (s / SLOPE).astype(np.float32)); prev(name, c)


def tiled(S, n, seed):                                    # soft noise that repeats after S texels, n cells wide
    g = np.random.default_rng(seed).random((n, n)).astype(np.float32); g = np.pad(g, 2, 'wrap'); c = S / n; return cv2.warpAffine(g, np.float32([[c, 0, -1.5 * c], [0, c, -1.5 * c]]), (S, S), flags=cv2.INTER_CUBIC)


def painted(name, tone, W, H, wide, long, gloss, seed):
    """Oil paint on planed boards, sound and even, eight strips of them: the brush went along the grain, and the grain still shows a little through two coats. wide, long: metres of a strip"""
    w = W // 8; r = np.random.default_rng(seed); A, N = [], []; grain, gh = lum(scan('oak_veneer_01', 'col')), scan('oak_veneer_01', 'height'); grain /= cv2.blur(grain, (301, 301))
    for i in range(8):
        x0, y0 = r.integers(0, 4096 - 420), r.integers(0, 4096); rows = (np.arange(4096) + y0) % 4096; z = lambda a: cv2.resize(a[rows][:, x0:x0 + 420], (w, H), interpolation=cv2.INTER_LINEAR); g, h = z(grain), z(gh); s = np.zeros((H, w), np.float32)
        for mm, cm, a in ((.45, 7, .5), (1.1, 16, .8), (2.8, 34, 1.), (9, 60, .9)): q = r.random((max(4, int(long / (cm * .01))) + 3, max(3, int(wide / (mm * .001))) + 3)).astype(np.float32); s += a * (cv2.resize(q, (w, H), interpolation=cv2.INTER_CUBIC) - .5)      # the bristles' strokes: long and thin
        slow = noise(w, H, int(w * .9), 3, seed + i); c = np.array(tone, np.float32) * (1 + .035 * s + .05 * (slow - .5) + .10 * (g - 1))[..., None]; hh = .000024 * s + .00005 * (h - h.mean()); sl = np.stack([cv2.Sobel(hh, cv2.CV_32F, 1, 0, scale=w / (8 * wide)), cv2.Sobel(hh, cv2.CV_32F, 0, 1, scale=H / (8 * long))], -1) / SLOPE
        A.append(np.concatenate([c, (gloss + .10 * s + .06 * (slow - .5))[..., None]], -1)); N.append(sl)
    A, N = np.concatenate(A, 1), np.concatenate(N, 1); save(name, A.astype(np.float32), N.astype(np.float32)); prev(name, A[..., :3])


def linen():
    """Heavy linen, washed and ironed: the weave of a scan, .5 m, in the colour of undyed flax bleached by the sun"""
    S = 2048; z = lambda a: cv2.resize(a, (S, S), interpolation=cv2.INTER_AREA); c, n = lum(z(scan('rough_linen', 'col'))), z(scan('rough_linen', 'nor')) * 2 - 1; c /= c.mean(); s = -n[..., :2] / np.maximum(n[..., 2:], .3); s[..., 1] *= -1
    c = np.array([.66, .605, .51], np.float32) * (1 + .55 * (c - 1) + .05 * (tiled(S, 5, 3) - .5))[..., None]; save('linen', np.concatenate([c, np.full((S, S, 1), .92)], -1).astype(np.float32), (.8 * s / SLOPE).astype(np.float32)); prev('linen', c)


def prev(name, c):
    os.makedirs('out/t', exist_ok=True); h, w = c.shape[:2]; f = max(1, w // 2048); cv2.imwrite(f'out/t/tex_{name}.jpg', (np.clip(srgb(cv2.resize(c, (w // f, h // f), interpolation=cv2.INTER_AREA)), 0, 1)[..., ::-1] * 255).astype(np.uint8)); print(name, 'mean', c.reshape(-1, 3).mean(0).round(3))


def walnut(c): l = lum(c)[..., None]; return 2.7 * (.55 * c * np.array([.95, 1.0, 1.25], np.float32) + .45 * l * np.array([1.15, .95, .75], np.float32))


def pine(c): l = lum(c)[..., None]; q = l / np.median(l); return np.array([.44, .30, .17], np.float32) * q ** 1.25                       # the storeroom's shelf: clean, oiled wood


def oiled(c): l = lum(c)[..., None]; return (.35 * l + .65 * c) * np.array([1.10, 1.08, .92], np.float32)              # boards that are scrubbed and oiled once a year
def beams(c): l = lum(c)[..., None]; return (.45 * l + .55 * c) * np.array([.92, .90, .92], np.float32)              # the ceiling's: a little greyer


def plain(name, k, S, colour=None):                       # a scan that repeats, as it is, S texels wide
    f = lambda m: cv2.resize(scan(k, m), (S, S), interpolation=cv2.INTER_AREA); c, n, r = f('col'), f('nor'), f('rough'); r = r if r.ndim == 2 else r[..., 0]; s = -(n[..., :2] * 2 - 1) / np.maximum(n[..., 2:] * 2 - 1, .2); s[..., 1] *= -1
    c = colour(c) if colour else c; save(name, np.concatenate([c, r[..., None]], -1).astype(np.float32), (s / SLOPE).astype(np.float32)); prev(name, c)


def cedar(c): l = lum(c)[..., None]; return .62 * (l / np.median(l)) ** 1.15 * np.array([.48, .265, .125], np.float32) + .10 * c * np.array([1, 1, 8], np.float32)      # cedar with an oiled, not an orange coat


def even(c): l = lum(c)[..., None]; return np.repeat(.5 * l / l.mean(), 3, -1)                # paint: the house has the colour


what = sys.argv[1:] or ['plaster', 'floor', 'beam', 'painted', 'cream', 'walnut', 'shelf', 'linen', 'basket', 'house']
if 'plaster' in what: plaster()
if 'floor' in what: strips('floor', 'wood_floor', [(10 + 455 * i, 445 + 455 * i) for i in range(8)], False, 2048, 4096, oiled)
if 'beam' in what: strips('beam', 'oak_wood_planks', [(10, 410), (420, 640), (970, 1300), (1310, 1640), (1650, 1890), (2280, 2560), (2590, 2830), (3170, 3440)], True, 2048, 2048, beams)
if 'painted' in what: painted('painted', (.60, .58, .52), 4096, 4096, .15, 1.5, .42, 5)
if 'cream' in what: painted('cream', (.59, .565, .50), 2048, 2048, .15, 2., .38, 6)
if 'walnut' in what: strips('walnut', 'wood_cabinet_worn_long', [(165, 930), (970, 1350), (1382, 1762), (1794, 2166), (2198, 2571), (2603, 2984), (3016, 3397), (3429, 3809)], False, 2048, 2048, walnut)
if 'shelf' in what: strips('shelf', 'oak_veneer_01', [(i * 512 + 20, i * 512 + 480) for i in range(8)], False, 2048, 2048, pine)
if 'linen' in what: linen()
if 'basket' in what: model('basket', load('wicker_basket_01')[1][0], 1024, np.array([1.25, 1.15, 1.], np.float32))
if 'house' in what:                                        # outside: HOUSE in src/city/room.cpp
    plain('house_plaster', 'white_stucco', 2048, even); plain('house_tiles', 'clay_roof_tiles_02', 2048); plain('house_cobble', 'cobblestone_pavement', 2048); plain('house_stone', 'old_stone_wall_02', 1024)
    strips('house_cedar', 'japanese_cedar_planks', [(28, 288), (318, 582), (611, 874), (901, 1165), (1193, 1451), (1478, 1750), (2365, 2629), (3260, 3520)], False, 2048, 2048, cedar)
    for name, k, S in (('house_car', 'covered_car', 1024), ('house_aircon', 'exterior_aircon_unit', 1024), ('house_lamp', 'street_lamp_01', 1024)): model(name, load(k)[1][0], S)
