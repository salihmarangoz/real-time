"""The column base: the Gorgon's head in high relief on a block, sawn, broken and worn like the ones in the Basilica Cistern.
Works on a distance field in the sculpture's own frame (metres, x right, y up, z to the viewer, origin under the chin on the face's axis).
  block.py SCANS OUT [voxel in mm]      SCANS: folder of fetch.py/check.py; writes OUT_{v,n,f,m}.npy (m: masks per vertex: skin, chip, crack, block)"""
import numpy as np, numba as nb, sys, time
from sdf import signed, _perlin, _worley, _P, _G
S, X0, Y0 = 3.6e-3, 5., 0.                                 # metres per scan millimetre, the face's axis and the zero height in the scan
W, TOP, BOT, FRONT, BACK = .68, 1.43, -.012, .020, -.70    # the block: half width, sculpture's top (stands on the cistern's floor), chin side, front plane, back
mm = lambda x, y, z: ((x - X0) * S, (y - Y0) * S, z * S)

# breaks: place (scan mm), direction of the lost piece, radius of the wound, how deep below the old surface (metres)
CHIPS = [((7, 120, 115), (.35, -.62, .70), .060, .017), ((-27, 131, 92), (-.75, -.45, .5), .034, .008), ((34, 91, 80), (.5, -.55, .67), .034, .008), ((-20, 47, 62), (-.4, -.75, .55), .075, .016), ((-66, 236, 100), (-.45, .45, .77), .080, .010),
         ((-118, 62, 24), (-.5, .1, .86), .075, .036), ((132, 96, 28), (.4, .2, .9), .060, .030), ((158, 130, 30), (.8, -.3, .6), .070, .030), ((-150, 146, 25), (-.7, -.2, .7), .080, .036), ((-150, 205, 40), (-.8, .1, .6), .070, .030),
         ((160, 205, 38), (.8, .2, .6), .075, .030), ((152, 168, 60), (.5, -.2, .85), .050, .022), ((-100, 20, 34), (-.3, -.7, .65), .060, .018), ((60, 12, 24), (.2, -.8, .6), .070, .020), ((-60, 330, 130), (-.4, .3, .85), .080, .030),
         ((20, 385, 95), (0, .7, .7), .110, .030), ((-8, 303, 147), (0, .1, 1), .060, .022), ((112, 262, 120), (.7, -.4, .6), .055, .016), ((-128, 268, 115), (-.8, -.2, .6), .060, .020)]
# wounds of the block itself: corners and edges
SPALLS = [((-W, BOT, FRONT), (-.7, -.45, .55), .30, .075), ((W, BOT, FRONT), (.6, -.6, .5), .22, .050), ((-W, .62, FRONT), (-.8, .1, .6), .20, .040), ((W, .45, FRONT), (.8, -.1, .55), .24, .046), ((W, 1.1, FRONT), (.7, .3, .6), .3, .06), ((-W, 1.25, FRONT), (-.7, .5, .5), .3, .07), ((.30, BOT, FRONT), (0, -.8, .6), .13, .022), ((-.36, BOT, FRONT), (.1, -.85, .5), .10, .016),
          ((-W, .235, FRONT), (-.75, .15, .6), .11, .026), ((-W, .36, FRONT), (-.65, -.2, .7), .055, .012), ((-W, .455, FRONT), (-.8, .1, .55), .075, .019), ((-W, .80, FRONT), (-.7, -.15, .65), .15, .034), ((-W, .905, FRONT), (-.8, .2, .5), .07, .017), ((W, .24, FRONT), (.75, .1, .6), .10, .022), ((W, .76, FRONT), (.7, .1, .65), .12, .028)]
# cracks: a point (scan mm), the plane's normal, the direction it runs in, how far to both sides (metres), half width at the surface, depth
CRACKS = [((-60, 118, 60), (.62, .76, .10), (.76, -.62, 0), (.52, .36), .0022, .030), ((-88, 168, 50), (.93, .33, .10), (.33, -.93, 0), (.02, .20), .0013, .015), ((120, 40, 10), (.35, -.93, 0), (.93, .35, 0), (.30, .16), .0016, .02)]


def pack(l): return np.array([(*mm(*c[0]), *(np.array(c[1]) / np.linalg.norm(c[1])), *c[2:]) for c in l], np.float64)
CH = pack(CHIPS); SP = np.array([(*c[0], *(np.array(c[1]) / np.linalg.norm(c[1])), *c[2:]) for c in SPALLS], np.float64)
CR = np.array([(*mm(*c[0]), *(np.array(c[1]) / np.linalg.norm(c[1])), *(np.array(c[2]) / np.linalg.norm(c[2])), *c[3], *c[4:]) for c in CRACKS], np.float64)


@nb.njit(fastmath=True, cache=True)
def st(a, b, x): x = min(1., max(0., (x - a) / (b - a))); return x * x * (3 - 2 * x)
@nb.njit(fastmath=True, cache=True)
def smin(a, b, k): h = max(k - abs(a - b), 0.) / k; return min(a, b) - h * h * k * .25
@nb.njit(fastmath=True, cache=True)
def smax(a, b, k): return -smin(-a, -b, k)


@nb.njit(fastmath=True, cache=True)
def tooth(x, y, P, G):
    """marks of a toothed chisel: patches of parallel grooves, each patch struck in its own direction; -1 (groove) .. 0"""
    f = 9.; X, Y = np.floor(x * f), np.floor(y * f); d1 = d2 = 1e9; a = b = 0.
    for i in range(-1, 2):
        for j in range(-1, 2):
            g = G[P[P[(int(X) + i) & 255] + ((int(Y) + j) & 255)]]; dx, dy = X + i + .5 + .55 * g[0] - x * f, Y + j + .5 + .55 * g[1] - y * f; d = dx * dx + 1.9 * dy * dy
            if d < d1: d2 = d1; d1 = d; a = .55 + .55 * g[2]; b = g[0]
            elif d < d2: d2 = d
    u = x * np.cos(a) + y * np.sin(a); v = -x * np.sin(a) + y * np.cos(a); w = u + .0045 * _perlin(v * 11, u * 11, 3.3, P, G) + .0016 * _perlin(v * 37, u * 37, 5.3, P, G); q = w / (.0088 + .0022 * b); q -= np.floor(q); q = abs(q - .5) * 2
    return -(.5 + .5 * np.cos(np.pi * q)) * st(-.05, .40, np.sqrt(d2) - np.sqrt(d1)) * min(1.2, max(0., .55 + 1.0 * _perlin(v * 13 + 5, u * 21, 1.7, P, G)))


@nb.njit(fastmath=True, cache=True)
def sculpt(x, y, z, dh, s2, P, G, CH, SP, CR, out):
    """the sculpture's distance at a point; dh: distance to the scan, s2: distance to its outline in the plane of the picture. out: masks"""
    n1 = _perlin(x * 2.6, y * 2.6, z * 2.6, P, G); n2 = _perlin(x * 8, y * 8 + 4, z * 8, P, G); n3 = _perlin(x * 26, y * 26, z * 26 + 9, P, G); n4 = _perlin(x * 70, y * 70, z * 70, P, G)
    ex, ey = x / .385, (y - .50) / .375; skin = 1 - st(.82, 1.02, np.sqrt(ex * ex + ey * ey)); skin *= st(.05, .09, z)
    hy = y - .84; skin = max(skin, (1 - st(.60, .85, np.sqrt((x / .36) ** 2 + (hy / .24) ** 2))) * st(.30, .34, z) * st(.93, .86, y))                     # the forehead belongs to the face
    # block: front plane with the drilled channel round the head, tooth-chisel work, sides and top left rough from the quarry
    ch = -.034 * np.exp(-max(s2, 0.) / (.026 + .010 * n1)) * (.75 + .6 * n2) * st(.55, .30, abs(s2)); tc = tooth(x, y, P, G) * st(-.10, .32, _perlin(x * 3.1 + 3, y * 3.1, 2.2, P, G) + .25 * n2)          # most marks have been eaten away
    fr = FRONT + .011 * n1 + .0050 * n2 + .0016 * n3 + ch + .0019 * tc * st(.0, .03, s2)
    sd = abs(x) - (W + .006 * _perlin(x * 3, y * 4, z * 4 + 7, P, G) + .004 * n2 + .0014 * tooth(z + 3 * np.sign(x), y, P, G)); db = smax(z - fr, sd, .016); db = smax(db, smax(y - TOP, BOT + .004 * n2 - y, .01), .016); db = max(db, BACK - z)
    # head: whatever stood over the block's sides (the wings) is sawn off, roughly
    saw = _perlin(x * 5, y * 30, z * 5, P, G); d = smax(dh, abs(x) - (W + .010 + .006 * n2 + .0016 * saw), .004); d = max(d, y - TOP); inblock = 1. if db < d else 0.; d = smin(d, db, .010)
    # hand finish: a polished face still swells and dips by fractions of a millimetre, the rest is left coarser
    d += (.00030 * n3 + .00010 * n4) * skin + (1 - skin) * (.0010 * n3 + .00055 * n4)
    chip = 0.
    if abs(d) < .09:
        fa = _perlin(x * 19, y * 19, z * 19 + 2, P, G); w1, _ = _worley(x * 21, y * 21, z * 21, P, G); w2, _ = _worley(x * 58, y * 58 + 3, z * 58, P, G); fc = _perlin(x * 140, y * 140, z * 140 + 5, P, G)          # scoops with sharp ridges between them: that is how marble breaks
        for k in range(len(CH) + len(SP)):
            c = CH[k] if k < len(CH) else SP[k - len(CH)]; qx, qy, qz = x - c[0], y - c[1], z - c[2]; r2 = qx * qx + qy * qy + qz * qz
            if r2 > (c[6] * 1.5) ** 2: continue
            a = qx * c[3] + qy * c[4] + qz * c[5]; rough = min(c[6], .09) * (.10 * fa - .16 * w1 * w1) - .0045 * w2 * w2 + .0005 * fc; shell = .5 * r2 / c[6]                      # conchoidal: the wound is slightly hollow
            rem = smax(-(a + c[7] - shell * .35 + rough), np.sqrt(r2) - c[6] * (1 + .25 * fa), .006); chip = max(chip, st(.004, -.001, rem)); d = smax(d, -rem, .0025)
    crack = 0.
    for k in range(len(CR)):
        c = CR[k]; qx, qy, qz = x - c[0], y - c[1], z - c[2]; a = qx * c[6] + qy * c[7] + qz * c[8]
        if a > c[9] or a < -c[10]: continue
        f = qx * c[3] + qy * c[4] + qz * c[5] + .024 * _perlin(x * 5 + k, y * 5, z * 5, P, G) + .009 * _perlin(x * 17, y * 17 + k, z * 17, P, G) + .0035 * _perlin(x * 48, y * 48, z * 48 + k, P, G)
        e = st(0, .12, min(c[9] - a, a + c[10])) * (.75 + .5 * n2); w = c[11] * (.45 + .55 * e) * (.40 + 1.0 * st(-.30, .38, _perlin(x * 8 + 3 * k, y * 8, z * 8 + 5, P, G))) * st(0, .02, e)
        if d > -c[12] and d < .02 and w > 1e-5: g = w * (1 + min(d, 0.) / c[12]) - abs(f); d = smax(d, g, .0012); crack = max(crack, e * np.exp(-(max(abs(f) - w, 0.) / .004) ** 2))
    # water has eaten into the parts it reached: pits in clusters, most of them in the lower half of the standing block
    wet = st(.30, .80, y + .12 * n1); cl = st(.05, .45, _perlin(x * 6, y * 6, z * 6 + 21, P, G) + .25 * wet)
    if abs(d) < .012 and cl > 0:
        jx, jy, jz = .3 * _perlin(x * 90, y * 90, z * 90, P, G), .3 * _perlin(x * 90 + 7, y * 90, z * 90, P, G), .3 * _perlin(x * 90, y * 90 + 7, z * 90, P, G); s1 = .75 + .9 * _perlin(x * 45, y * 45 + 11, z * 45, P, G)
        a, _ = _worley(x * 85 + jx, y * 85 + jy, z * 85 + jz, P, G); b, _ = _worley(x * 38 + 9 + jx, y * 38 + jy, z * 38 + jz, P, G); keep = 1 - .93 * skin
        d += keep * cl * (.0020 * st(.42 * s1, .10 * s1, a) + .0044 * wet * st(.42 * s1, .06 * s1, b))
    out[0] = skin; out[1] = chip; out[2] = crack; out[3] = inblock
    return d


@nb.njit(parallel=True, fastmath=True, cache=True)
def field(d, s2, lo, h, P, G, CH, SP, CR):
    for k in nb.prange(d.shape[0]):
        o = np.empty(4)
        for j in range(d.shape[1]):
            for i in range(d.shape[2]):
                x, y, z = lo[0] + i * h, lo[1] + j * h, lo[2] + k * h; dh = d[k, j, i]
                if min(dh, max(abs(x) - W, z - FRONT)) > .06: d[k, j, i] = .05; continue                    # far outside
                if max(max(abs(x) - W, z - FRONT), max(y - TOP, BOT - y)) < -.10: d[k, j, i] = -.05; continue      # deep inside
                d[k, j, i] = sculpt(x, y, z, dh, s2[j, i], P, G, CH, SP, CR, o)


@nb.njit(parallel=True, fastmath=True, cache=True)
def nets(d):
    """naive surface nets: one vertex per cell the surface passes through, at the mean of its edge crossings (grid units, x y z)"""
    nz, ny, nx = d.shape; cnt = np.zeros(nz + 1, np.int64)
    for k in nb.prange(nz - 1):
        c = 0
        for j in range(ny - 1):
            for i in range(nx - 1):
                s = d[k, j, i] < 0
                if (d[k, j, i + 1] < 0) != s or (d[k, j + 1, i] < 0) != s or (d[k, j + 1, i + 1] < 0) != s or (d[k + 1, j, i] < 0) != s or (d[k + 1, j, i + 1] < 0) != s or (d[k + 1, j + 1, i] < 0) != s or (d[k + 1, j + 1, i + 1] < 0) != s: c += 1
        cnt[k + 1] = c
    for k in range(nz): cnt[k + 1] += cnt[k]
    V = np.empty((cnt[nz], 3), np.float32); idx = np.full((nz, ny, nx), -1, np.int32); fc = np.zeros(nz + 1, np.int64)
    for k in nb.prange(nz - 1):
        c = cnt[k]
        for j in range(ny - 1):
            for i in range(nx - 1):
                s = 0
                for q in range(8): s += d[k + (q >> 2), j + (q >> 1 & 1), i + (q & 1)] < 0
                if s == 0 or s == 8: continue
                X = Y = Z = 0.; m = 0
                for q in range(8):
                    a = d[k + (q >> 2), j + (q >> 1 & 1), i + (q & 1)]
                    for e in range(3):
                        if q >> e & 1: continue
                        r = q | 1 << e; b = d[k + (r >> 2), j + (r >> 1 & 1), i + (r & 1)]
                        if (a < 0) == (b < 0): continue
                        t = a / (a - b); X += (q & 1) + (t if e == 0 else 0); Y += (q >> 1 & 1) + (t if e == 1 else 0); Z += (q >> 2) + (t if e == 2 else 0); m += 1
                V[c, 0] = i + X / m; V[c, 1] = j + Y / m; V[c, 2] = k + Z / m; idx[k, j, i] = c; c += 1
    for k in nb.prange(1, nz - 1):
        c = 0
        for j in range(1, ny - 1):
            for i in range(1, nx - 1):
                s = d[k, j, i] < 0; c += ((d[k, j, i + 1] < 0) != s) + ((d[k, j + 1, i] < 0) != s) + ((d[k + 1, j, i] < 0) != s)
        fc[k + 1] = c
    for k in range(nz): fc[k + 1] += fc[k]
    F = np.empty((fc[nz] * 2, 3), np.int32)
    for k in nb.prange(1, nz - 1):
        c = fc[k] * 2
        for j in range(1, ny - 1):
            for i in range(1, nx - 1):
                s = d[k, j, i] < 0
                for e in range(3):
                    t = d[k, j, i + 1] if e == 0 else d[k, j + 1, i] if e == 1 else d[k + 1, j, i]
                    if (t < 0) == s: continue
                    if e == 0: q0, q1, q2, q3 = idx[k - 1, j - 1, i], idx[k - 1, j, i], idx[k, j, i], idx[k, j - 1, i]
                    elif e == 1: q0, q1, q2, q3 = idx[k - 1, j, i - 1], idx[k, j, i - 1], idx[k, j, i], idx[k - 1, j, i]
                    else: q0, q1, q2, q3 = idx[k, j - 1, i - 1], idx[k, j - 1, i], idx[k, j, i], idx[k, j, i - 1]
                    if not s: q1, q3 = q3, q1
                    u = V[q0] - V[q2]; v = V[q1] - V[q3]
                    if u @ u <= v @ v: F[c] = (q0, q1, q2); F[c + 1] = (q0, q2, q3)
                    else: F[c] = (q0, q1, q3); F[c + 1] = (q1, q2, q3)
                    c += 2
    return V, F


@nb.njit(parallel=True, fastmath=True, cache=True)
def settle(V, d, it):
    """pulls the vertices onto the zero level and returns normals: the field's gradient"""
    N = np.empty_like(V); nz, ny, nx = d.shape
    def tri(x, y, z):
        i, j, k = min(max(int(x), 0), nx - 2), min(max(int(y), 0), ny - 2), min(max(int(z), 0), nz - 2); a, b, c = x - i, y - j, z - k; r = 0.
        for q in range(8): r += (a if q & 1 else 1 - a) * (b if q >> 1 & 1 else 1 - b) * (c if q >> 2 else 1 - c) * d[k + (q >> 2), j + (q >> 1 & 1), i + (q & 1)]
        return r
    for v in nb.prange(len(V)):
        x, y, z = V[v]
        for t in range(it + 1):
            e = .75; gx, gy, gz = tri(x + e, y, z) - tri(x - e, y, z), tri(x, y + e, z) - tri(x, y - e, z), tri(x, y, z + e) - tri(x, y, z - e); g = gx * gx + gy * gy + gz * gz + 1e-20
            if t == it: break
            s = tri(x, y, z) * 2 * e / g; s = max(-.5 / np.sqrt(g), min(.5 / np.sqrt(g), s)); x -= gx * s; y -= gy * s; z -= gz * s
        V[v] = (x, y, z); g = 1 / np.sqrt(g); N[v] = (gx * g, gy * g, gz * g)
    return N


@nb.njit(parallel=True, fastmath=True, cache=True)
def masks(V, s2, lo, h, P, G, CH, SP, CR):
    M = np.empty((len(V), 4), np.float32)
    for v in nb.prange(len(V)):
        o = np.empty(4); x, y, z = V[v]; i, j = min(max(int((x - lo[0]) / h + .5), 0), s2.shape[1] - 1), min(max(int((y - lo[1]) / h + .5), 0), s2.shape[0] - 1); sculpt(x, y, z, .002 if z < FRONT + .004 else 0., s2[j, i], P, G, CH, SP, CR, o)
        for q in range(4): M[v, q] = o[q]
    return M


if __name__ == '__main__':
    D, out = sys.argv[1], sys.argv[2]; h = float(sys.argv[3]) * 1e-3 if len(sys.argv) > 3 else 1.6e-3; T = time.time(); tick = lambda s: print(f'{time.time() - T:6.1f} s  {s}', flush=True)
    V = np.load(f'{D}/rondanini/v.npy'); F = np.load(f'{D}/rondanini/f.npy'); V = (V - np.array([X0, Y0, 0], np.float32)) * np.float32(S)
    lo = np.array([-W - .05, BOT - .04, BACK - .02]); hi = np.array([W + .05, TOP + .03, .57]); n = np.ceil((hi - lo) / h).astype(int) + 1; print('grid', n, f'{np.prod(n.astype(float)) * 1e-6:.0f} M voxels')
    zc = -.14; k0 = int((zc - lo[2]) / h)                                          # the scan ends at z = -.137: nothing of it behind that
    d = np.empty((n[2], n[1], n[0]), np.float32); d[:k0] = .05; d[k0:] = signed(V, F, (lo[0], lo[1], lo[2] + k0 * h), (n[0], n[1], n[2] - k0), h); tick('scan voxelised')
    import cv2
    zi = int((FRONT - lo[2]) / h); m = (d[zi:] < 0).any(0).astype(np.uint8); s2 = (cv2.distanceTransform(1 - m, cv2.DIST_L2, 5) - cv2.distanceTransform(m, cv2.DIST_L2, 5)) * h
    field(d, s2, lo, h, _P, _G, CH, SP, CR); tick('sculpted')
    v, f = nets(d); tick(f'surface: {len(v)} vertices, {len(f)} triangles'); nn = settle(v, d, 2); v = v * np.float32(h) + lo.astype(np.float32); m = masks(v.astype(np.float64), s2, lo, h, _P, _G, CH, SP, CR); tick('settled')
    from scipy.sparse import coo_matrix; from scipy.sparse.csgraph import connected_components
    _, l = connected_components(coo_matrix((np.ones(len(f) * 2, np.int8), (f[:, [0, 1]].ravel(), f[:, [1, 2]].ravel())), shape=(len(v), len(v))), directed=False); k = l == np.argmax(np.bincount(l)); f = f[k[f[:, 0]]]; r = np.cumsum(k) - 1; v, nn, m, f = v[k], nn[k], m[k], r[f].astype(np.int32); tick(f'{int((~k).sum())} vertices of loose crumbs dropped')
    np.save(out + '_v.npy', v); np.save(out + '_n.npy', nn); np.save(out + '_f.npy', f); np.save(out + '_m.npy', m); tick('saved')
