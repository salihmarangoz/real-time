"""Small modelling kit for the landmarks. Local axes (u, y, v): y up, u along the building's axis, v to its right seen from
above with y towards the viewer; place() sets origin and rotation. Everything ends up as flat arrays for an .rtm file."""
import numpy as np, shapely
import mapbox_earcut as earcut
from common import *

TAU = 2 * np.pi
def arr(*a): return np.array(a, float)

class Geo:
    def __init__(s): s.P, s.N, s.U, s.I, s.T, s.n = [], [], [], [], [], 0; s.num = 0; s.win = 2; s.lattice = False; s.lights, s.floods = [], []; s.place(0, 0, 0, 0)
    def place(s, cx, cz, y0, deg): a = np.radians(deg); s.o = arr(cx, y0, cz); s.R = np.array([[np.cos(a), 0, -np.sin(a)], [0, 1, 0], [np.sin(a), 0, np.cos(a)]]); return s
    def world(s, u, y, v): return s.R @ arr(u, y, v) + s.o
    def light(s, u, y, v, col, kcd): s.lights.append((*s.world(u, y, v), *col, kcd))
    def flood(s, p, t, col, kcd, deg=28):
        """floodlight at p aimed at t (both local); deg = half angle of the full beam, it fades out over another half of that"""
        a, b = s.world(*p), s.world(*t); d = (b - a) / np.linalg.norm(b - a); s.floods.append((*a, *d, *col, kcd, np.cos(np.radians(deg)), np.cos(np.radians(min(88, deg * 1.5)))))
    def add(s, p, n, uv, idx, ty):
        p, n = np.asarray(p, float).reshape(-1, 3), np.asarray(n, float).reshape(-1, 3); idx = np.asarray(idx, np.int64).reshape(-1, 3)
        if not len(idx): return
        q = p[idx]; c = np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]); ok = (c ** 2).sum(1) > 1e-16; idx, c = idx[ok], c[ok]
        f = (c * n[idx].sum(1)).sum(1) < 0; idx = idx.copy(); idx[f] = idx[f][:, ::-1]
        s.P.append(p @ s.R.T + s.o); s.N.append(n @ s.R.T); s.U.append(np.asarray(uv, float).reshape(-1, 2)); s.I.append(idx + s.n)
        s.T.append(np.full(len(idx), s.num << 4 | ty, np.uint32) if np.ndim(ty) == 0 else np.uint32(s.num << 4) | np.asarray(ty, np.uint32)[ok]); s.n += len(p)
    def tris(s): return sum(len(i) for i in s.I)
    def arrays(s): return np.vstack(s.P), np.vstack(s.I), np.vstack(s.N), np.vstack(s.U), np.concatenate(s.T)
    def merge(s, o): s.P += o.P; s.N += o.N; s.U += o.U; s.I += [i + s.n for i in o.I]; s.T += o.T; s.n += o.n

    # ---- flat things
    def quad(s, a, b, c, d, out, ty, uv=None):
        a, b, c, d = map(np.asarray, (a, b, c, d)); n = np.cross(b - a, d - a); 
        if (n ** 2).sum() < 1e-14: n = np.cross(c - b, d - b)
        l = np.linalg.norm(n)
        if l < 1e-9: return
        n = n / l; n = -n if n @ np.asarray(out, float) < 0 else n
        w, h = np.linalg.norm(b - a), np.linalg.norm(d - a); s.add([a, b, c, d], [n] * 4, uv if uv is not None else [(0, 0), (w, 0), (w, h), (0, h)], [(0, 1, 2), (0, 2, 3)], ty)
    def poly(s, sh, to3, n, ty):
        """shapely polygon(s) in a plane; to3 maps (k,2) -> (k,3)"""
        for g in shapely.get_parts(sh):
            if g.geom_type != "Polygon" or g.area < 1e-5: continue
            r = [np.asarray(x.coords)[:-1] for x in (g.exterior, *g.interiors)]; q = np.vstack(r); e = np.cumsum([len(x) for x in r]).astype(np.uint32)
            t = np.asarray(earcut.triangulate_float64(q, e)).reshape(-1, 3); s.add(to3(q), np.tile(n, (len(q), 1)), q, t, ty)
    def wall(s, a, b, y0, y1, wins=(), ty=T_STONE, depth=.35, glass=T_GLASS, cut=None, back=None, bars=False, rev=None):
        """vertical wall from a to b (u, v), outside on the right-hand side walking a -> b with y up (as a counter-clockwise ring in u, v has its inside on the left).
        wins: (centre along the wall, sill, width, height, kind) kind 0 square, 1 round arch, 2 pointed arch. cut: extra shape removed. back: thickness for open arches."""
        a, b = np.asarray(a, float), np.asarray(b, float); d = b - a; L = np.hypot(*d); d = d / L; o = np.array([d[1], -d[0]]); N = arr(o[0], 0, o[1])
        to = lambda k: lambda q: np.stack([a[0] + d[0] * q[:, 0] - o[0] * k, q[:, 1], a[1] + d[1] * q[:, 0] - o[1] * k], 1)
        if s.win < 2 and not back:                                                    # far away: panes in front of an uncut wall, or no windows at all
            if s.win and glass is not None:
                for c, y, w, h, k in wins: s.poly(shapely.Polygon(arch(c, y, w, h, k, 4)), to(-.03), N, glass if glass != ty else T_GLASS)
            wins = () if glass is not None else wins
        sh = shapely.box(0, y0, L, y1) if np.ndim(y1) == 0 else shapely.Polygon([(0, y0), (L, y0)] + [(x, y) for x, y in y1][::-1]); hs = []
        for c, y, w, h, k in wins:
            hs.append(shapely.Polygon(arch(c, y, w, h, k)))
        if cut is not None: sh = sh.difference(cut)
        W_ = shapely.union_all(hs) if hs else None
        s.poly(sh.difference(W_) if hs else sh, to(0), N, ty)
        if back: s.poly(sh.difference(W_) if hs else sh, to(back), -N, ty)
        for h in hs:
            q = np.asarray(h.exterior.coords); D = back or depth; c = q.mean(0)
            for i in range(len(q) - 1):
                p0, p1 = q[i], q[i + 1]
                if back and abs(p0[1] - y0) < 1e-6 and abs(p1[1] - y0) < 1e-6: continue
                m = (p0 + p1) / 2 - c; e = p1 - p0; nn = np.array([e[1], -e[0]]); nn = nn if nn @ m < 0 else -nn
                A, B = to(0)(q[i:i + 2]); C, E = to(D)(q[i:i + 2]); s.quad(A, B, E, C, arr(d[0] * nn[0], nn[1], d[1] * nn[0]), rev if rev is not None else ty)
            if not back and glass is not None:
                s.poly(h, to(D), N, glass)
                if bars and s.lattice:
                    x0, yy0, x1, yy1 = h.bounds; nx = max(1, round((x1 - x0) / bars)); ny = max(1, round((yy1 - yy0) / bars)); t = .05
                    g = [shapely.box(x0 + (x1 - x0) * i / nx - t, yy0, x0 + (x1 - x0) * i / nx + t, yy1) for i in range(1, nx)] + [shapely.box(x0, yy0 + (yy1 - yy0) * i / ny - t, x1, yy0 + (yy1 - yy0) * i / ny + t) for i in range(1, ny)]
                    if g: s.poly(shapely.union_all(g).intersection(h), to(D - .08), N, ty)
    def ring_walls(s, pts, y0, y1, ty=T_STONE, wins=None, **k):
        """walls around a counter-clockwise ring; wins(i, length) -> window list"""
        p = np.asarray(pts, float)
        for i in range(len(p)): a, b = p[i], p[(i + 1) % len(p)]; s.wall(a, b, y0, y1, wins(i, np.hypot(*(b - a))) if wins else (), ty, **k)
    def flat(s, sh, y, ty, up=1): s.poly(sh, lambda q: np.stack([q[:, 0], np.full(len(q), float(y)), q[:, 1]], 1), arr(0, up, 0), ty)
    def prism(s, sh, y0, y1, ty=T_STONE, top=T_LEAD, bottom=False, wins=None, **k):
        sh = sh if hasattr(sh, "geom_type") else shapely.Polygon(sh)
        for g in shapely.get_parts(sh):
            g = shapely.geometry.polygon.orient(g)
            for j, r in enumerate((g.exterior, *g.interiors)): s.ring_walls(np.asarray(r.coords)[:-1], y0, y1, ty, wins if j == 0 else None, **k)
            if top is not None: s.flat(g, y1, top)
            if bottom: s.flat(g, y0, ty, -1)
    def box(s, u0, u1, v0, v1, y0, y1, ty=T_STONE, top=None, bottom=False): s.prism(shapely.box(u0, v0, u1, v1), y0, y1, ty, ty if top is None else top, bottom)
    def cornice(s, sh, y, h=.35, out=.3, ty=T_STONE):
        o = sh.buffer(out, join_style="mitre"); i = sh.buffer(-.05, join_style="mitre"); g = shapely.geometry.polygon.orient(o)
        r, q = np.asarray(g.exterior.coords)[:-1], np.asarray(shapely.geometry.polygon.orient(sh).exterior.coords)[:-1]
        s.ring_walls(r, y, y + h, ty); s.flat(o.difference(i), y + h, ty)
        if len(r) == len(q):
            k = np.argmin(((q[None] - r[0]) ** 2).sum(-1)); q = np.roll(q, -k, 0)
            for j in range(len(r)): a, b, c, d = r[j], r[(j + 1) % len(r)], q[(j + 1) % len(r)], q[j]; s.quad((a[0], y, a[1]), (b[0], y, b[1]), (c[0], y - h * .8, c[1]), (d[0], y - h * .8, d[1]), (0, -1, 0), ty)

    # ---- round things
    def lathe(s, c, prof, n=24, ty=T_LEAD, a0=0., a1=TAU, smooth=False, flute=None, phase=0.):
        """revolve a profile of (r, y) around c = (u, v); flute(angle, k) scales the radius"""
        pr = np.asarray(prof, float); th = np.linspace(a0, a1, n + 1) + phase; full = abs(a1 - a0 - TAU) < 1e-6
        f = np.ones(n + 1) if flute is None else flute(th); ct, st = np.cos(th), np.sin(th)
        d = np.diff(pr, axis=0); sn = np.stack([d[:, 1], -d[:, 0]], 1); sn /= np.maximum(np.hypot(*sn.T), 1e-9)[:, None]        # normal of every segment (r, y)
        k = len(pr); arc = np.r_[0, np.cumsum(np.hypot(*d.T))]
        if smooth: vn = np.zeros((k, 2)); vn[:-1] += sn; vn[1:] += sn; vn /= np.maximum(np.hypot(*vn.T), 1e-9)[:, None]; segs = [(range(k), vn)]
        else: segs = [((i, i + 1), np.stack([sn[i], sn[i]])) for i in range(k - 1)]
        df = np.gradient(f, th) if flute is not None else np.zeros(n + 1)
        for ii, vn in segs:
            ii = list(ii); r, y = pr[ii, 0], pr[ii, 1]; m = len(ii)
            R_ = r[:, None] * f[None]; pos = np.stack([c[0] + R_ * ct, np.repeat(y[:, None], n + 1, 1), c[1] + R_ * st], -1)
            tx, tz = ct + df / f * st, st - df / f * ct; nr = np.stack([vn[:, :1] * tx, np.repeat(vn[:, 1:], n + 1, 1), vn[:, :1] * tz], -1); nr /= np.maximum(np.linalg.norm(nr, axis=-1, keepdims=True), 1e-9)
            uv = np.stack([np.repeat((th * max(r.max(), .01))[None], m, 0), np.repeat(arc[ii][:, None], n + 1, 1)], -1)
            i, j = np.meshgrid(np.arange(m - 1), np.arange(n), indexing="ij"); q = i * (n + 1) + j; idx = np.stack([np.stack([q, q + 1, q + n + 2], -1), np.stack([q, q + n + 2, q + n + 1], -1)], 2).reshape(-1, 3)
            s.add(pos, nr, uv, idx, ty)
    def dome(s, c, r, y0, rise, n=48, m=10, ty=T_LEAD, a0=0., a1=TAU, ribs=0, rib=.012, lip=0.):
        """spherical cap of base radius r; ribs: raised seams. The sphere may bulge when rise > r."""
        R_ = (r * r + rise * rise) / (2 * rise); cy = y0 + rise - R_; t0 = np.arcsin(min(1, r / R_)) if rise <= r else np.pi - np.arcsin(min(1, r / R_))
        t = np.linspace(t0, 0, m + 1); pr = [(R_ * np.sin(a), cy + R_ * np.cos(a)) for a in t]; pr[-1] = (1e-4, y0 + rise)
        if lip: s.lathe(c, [(r, y0 - lip), (r + lip * .6, y0 - lip), (r + lip * .6, y0), (r, y0 + .02)], n, ty, a0, a1)
        fl = (lambda th: 1 + rib * np.exp(-((np.mod(th * ribs / TAU + .5, 1) - .5) / .09) ** 2)) if ribs else None
        s.lathe(c, pr, n, ty, a0, a1, True, fl)
    def drum(s, c, r, y0, y1, n, ty=T_STONE, win=None, a0=0., a1=TAU, phase=0., pier=0., piery=None, **k):
        """polygonal drum; win = (width, sill above y0, height, kind) in every facet; pier: little buttress of that depth at every corner"""
        th = np.linspace(a0, a1, n + 1) + phase; p = np.stack([c[0] + r * np.cos(th), c[1] + r * np.sin(th)], 1)
        for i in range(n):
            a, b = p[i], p[i + 1]; L = np.hypot(*(b - a)); s.wall(a, b, y0, y1, [(L / 2, y0 + win[1], min(win[0], L * .8), win[2], win[3])] if win else (), ty, **k)
        if pier:
            full = abs(a1 - a0 - TAU) < 1e-6; w = pier * .42
            for t in th[:-1] if full else th:
                e, q = np.array([np.cos(t), np.sin(t)]), np.array([-np.sin(t), np.cos(t)]); yt = piery or y1; c_ = np.array(c); i0, i1 = c_ + e * (r - .3), c_ + e * (r + pier); it = c_ + e * (r + pier * .35)
                A, B, C, D = i0 - q * w, i1 - q * w, i1 + q * w, i0 + q * w; ym = y0 + (yt - y0) * .72; f = lambda z, y: (z[0], y, z[1])
                s.quad(f(B, y0), f(C, y0), f(C, ym), f(B, ym), f(e, 0), ty); s.quad(f(A, y0), f(B, y0), f(B, ym), f(A, ym), f(-q, 0), ty); s.quad(f(D, y0), f(C, y0), f(C, ym), f(D, ym), f(q, 0), ty)
                s.quad(f(B, ym), f(C, ym), f(it + q * w, yt), f(it - q * w, yt), f(e, .8), T_LEAD); s.quad(f(A, ym), f(B, ym), f(it - q * w, yt), f(i0 - q * w, yt), f(-q, 0), ty); s.quad(f(D, ym), f(C, ym), f(it + q * w, yt), f(i0 + q * w, yt), f(q, 0), ty); s.quad(f(i0 - q * w, yt), f(it - q * w, yt), f(it + q * w, yt), f(i0 + q * w, yt), (0, 1, 0), T_LEAD)
    def finial(s, c, y, h, n=10):
        if n < 7:                                                                     # small ones: three knobs and a flat crescent
            s.lathe(c, [(.05 * h, y), (.12 * h, y + .09 * h), (.03 * h, y + .2 * h), (.10 * h, y + .28 * h), (.02 * h, y + .42 * h), (.015 * h, y + .75 * h)], 5, T_GOLD, smooth=True)
            t = np.linspace(-.38 * np.pi, 1.38 * np.pi, 8); R_ = .085 * h; o = np.stack([c[0] + R_ * np.cos(t), y + .84 * h + R_ * np.sin(t)], 1); i = np.stack([c[0] + R_ * .72 * np.cos(t), y + .86 * h + R_ * .8 * np.sin(t)], 1); i[0], i[-1] = o[0], o[-1]; p = np.vstack([o, i]); p = np.stack([p[:, 0], p[:, 1], np.full(16, c[1])], 1)
            s.add(p, np.tile([0, 0, 1], (16, 1)), p[:, :2], [(j, j + 1, 9 + j) for j in range(7)] + [(j, 9 + j, 8 + j) for j in range(7)], T_GOLD); return
        k = h; pr = [(.05, 0), (.10, .02), (.13, .08), (.08, .14), (.045, .17), (.10, .22), (.115, .27), (.09, .33), (.035, .37), (.07, .41), (.08, .45), (.055, .50), (.022, .54), (.04, .58), (.045, .61), (.018, .66), (.014, .74)]
        s.lathe(c, [(max(r * k, .02), y + q * k) for r, q in pr], n, T_GOLD, smooth=True)
        t = np.linspace(-.38 * np.pi, 1.38 * np.pi, 13); R_ = .085 * k; w = .018 * k; cy = y + .84 * k                         # crescent
        o = np.stack([c[0] + R_ * np.cos(t), cy + R_ * np.sin(t)], 1); i = np.stack([c[0] + R_ * .78 * np.cos(t), cy + .02 * k + R_ * .82 * np.sin(t)], 1); i[0], i[-1] = o[0], o[-1]
        for sd in (-1, 1):
            p = np.concatenate([np.stack([o[:, 0], o[:, 1], np.full(13, c[1] + sd * w / 2)], 1), np.stack([i[:, 0], i[:, 1], np.full(13, c[1] + sd * w / 2)], 1)]); idx = [(j, j + 1, 14 + j) for j in range(12)] + [(j, 14 + j, 13 + j) for j in range(12)]; s.add(p, np.tile([0, 0, sd], (26, 1)), p[:, :2], idx, T_GOLD)
        for j in range(12): m = (o[j] + o[j + 1]) / 2 - [c[0], cy]; s.quad((*o[j], c[1] - w / 2), (*o[j + 1], c[1] - w / 2), (*o[j + 1], c[1] + w / 2), (*o[j], c[1] + w / 2), (m[0], m[1], 0), T_GOLD)
    def kubbe(s, c, r, y, drum=.5, rise=None, n=20, fin=.0, ty=T_LEAD, m=5, ribs=0):
        """small dome on a low drum"""
        if drum: s.lathe(c, [(r * 1.04, y), (r * 1.04, y + drum)], 8 if r < 4 else n, T_STONE, phase=np.pi / 8 if r < 4 else 0); s.lathe(c, [(r * 1.12, y + drum - .12), (r * 1.12, y + drum), (r * .9, y + drum + .05)], 8 if r < 4 else n, ty, phase=np.pi / 8 if r < 4 else 0)
        s.dome(c, r, y + drum, rise or r * .78, n, m, ty, ribs=ribs)
        if fin: s.finial(c, y + drum + (rise or r * .78) - .05, fin, 6)
    def tower8(s, c, r, y0, y1, n=8, win=True, dome=True, fin=1.2, ribs=8):
        """weight tower: polygonal turret with a ribbed domelet"""
        h = y1 - y0; w = 2 * r * np.sin(np.pi / n); s.drum(c, r, y0, y1, n, phase=np.pi / n, win=(w * .42, h * .62, min(1.7, h * .25), 1) if win and h > 4 else None, depth=.2)
        s.lathe(c, [(r, y1 - .35), (r * 1.13, y1 - .05), (r * 1.13, y1 + .1), (r * .97, y1 + .16)], n, T_STONE, phase=np.pi / n)
        if dome: s.dome(c, r * .97, y1 + .12, r * 1.02, n * 4, 6, ribs=ribs, rib=.05); s.finial(c, y1 + .1 + r * 1.0, fin, 6)
    def minaret(s, c, y0, H, r, balc, base_h, base_r=None, nb=4, sides=16, cone=None, stone=T_STONE, detail=1, flute=.0, fin=2.4, taper=.06, phase=0., foot=None):
        """classical minaret: base, swelling foot, shaft, balconies on stalactites, lead cone, finial. H = tip of the cone, balc = floor heights"""
        if not detail: n = 6 if H < 45 else 8; bh = base_h; s.lathe(c, [(r * 1.9, y0), (r * 1.9, bh), (r, bh + r * 2.4)], 4, stone, phase=phase + np.pi / 4); ys = bh + r * 2.4; yc = H * .81; s.lathe(c, [(r, ys), (r * .9, yc)], n, stone); [s.lathe(c, [(r * .96, b - r), (r * 1.5, b), (r * 1.5, b + 1.1), (r * .9, b + 1.1)], n, stone) for b in balc]; s.lathe(c, [(r * 1.12, yc), (.05, H)], n, T_LEAD); s.lathe(c, [(.16, H - .3), (.10, H + fin)], 3, T_GOLD); return
        base_r = base_r or r * 1.55; cone = cone or min(.2 * H, r * 5.2); yc = H - cone; n = sides; foot = foot or r * 2.6; t0 = phase + np.pi / n
        rr = lambda y: r * (1 - taper * (y - base_h) / max(1, H - base_h))
        if base_h > 0:
            q = base_r * (1 / np.cos(np.pi / nb)); th = phase + np.pi / nb + np.arange(nb) * TAU / nb; sh = shapely.Polygon(np.stack([c[0] + q * np.cos(th), c[1] + q * np.sin(th)], 1)); s.prism(sh, y0, base_h, stone, None); s.cornice(shapely.geometry.polygon.orient(sh), base_h - .35, .35, .18, stone)
            # foot: from the base polygon to the shaft
            k = n * 2; a = phase + np.arange(k) * TAU / k; f = np.cos(np.pi / nb) / np.cos(np.mod(a - phase + np.pi / nb, TAU / nb) - np.pi / nb) * q
            r1 = np.stack([c[0] + f * np.cos(a), np.full(k, base_h), c[1] + f * np.sin(a)], 1); r2 = np.stack([c[0] + r * np.cos(a), np.full(k, base_h + foot), c[1] + r * np.sin(a)], 1); s.loft([r1, r2], stone)
        fl = (lambda th: 1 - flute * (np.abs(np.sin(th * n / 2)) ** .5 * -1 + 1)) if flute else None; m = n * (4 if flute else 1)
        ys = base_h + (foot if base_h > 0 else 0); shrink = 1.0
        for b in list(balc) + [None]:
            top = b if b is not None else yc; hc = r * .95                                         # height of the stalactites under a balcony
            y1 = top - hc if b is not None else yc; s.lathe(c, [(rr(ys) * shrink, ys), (rr(y1) * shrink, y1)], m, stone, phase=t0, flute=fl)
            if detail and y1 - ys > 5: s.lathe(c, [(rr(y1) * shrink * 1.01, y1 - .5), (rr(y1) * shrink * 1.07, y1 - .4), (rr(y1) * shrink * 1.07, y1 - .2), (rr(y1) * shrink * 1.01, y1 - .1)], n, stone, phase=t0)
            if b is not None:
                ri, ro = rr(y1) * shrink, rr(y1) * 1.52; st = 5 if detail else 2; pr = []
                for i in range(st): f0 = (i + 1) / st; rad = ri + (ro - ri) * f0 ** .8; pr += [(rad * .985 if i else ri, y1 + hc * i / st), (rad, y1 + hc * (i + .55) / st)]
                zig = (lambda th: 1 + .035 * np.sign(np.sin(th * n))) if detail > 1 else None
                s.lathe(c, pr + [(ro * 1.0, top)], n * (2 if detail > 1 else 1), stone, phase=t0, flute=zig); s.lathe(c, [(ro * 1.0, top - .12), (ro * 1.05, top - .08), (ro * 1.05, top + .1), (ro, top + .12)], n, stone, phase=t0)
                s.lathe(c, [(ro * 1.0, top + .1), (ro * 1.0, top + 1.15), (ro * .94, top + 1.15), (ro * .94, top + .1), (rr(top) * .9, top + .1)], n, stone, phase=t0); shrink *= .93; ys = top + .1
        rc = rr(yc) * shrink; s.lathe(c, [(rc, yc - .5), (rc * 1.12, yc - .3), (rc * 1.12, yc)], n, stone, phase=t0); s.lathe(c, [(rc * 1.2, yc), (rc * .62, yc + cone * .5), (.06, H)], n * 2, T_LEAD, smooth=False, phase=t0); s.finial(c, H - .1, fin, 8 if detail else 5)
    def loft(s, rings, ty):
        for A, B in zip(rings[:-1], rings[1:]):
            k = len(A); j = (np.arange(k) + 1) % k; c = A.mean(0); p = np.stack([A, A[j], B[j], B], 1); n = np.cross(p[:, 1] - p[:, 0], p[:, 3] - p[:, 0]); l = np.linalg.norm(n, axis=1); z = l < 1e-9; n[z] = np.cross(p[z, 2] - p[z, 1], p[z, 3] - p[z, 1]); n /= np.maximum(np.linalg.norm(n, axis=1), 1e-12)[:, None]
            m = p.mean(1) - (c + B.mean(0)) / 2; f = (n * m).sum(1) < 0; n[f] *= -1; w = np.linalg.norm(p[:, 1] - p[:, 0], axis=1); h = np.linalg.norm(p[:, 3] - p[:, 0], axis=1); z0 = np.zeros(k)
            uv = np.stack([np.stack([z0, z0], 1), np.stack([w, z0], 1), np.stack([w, h], 1), np.stack([z0, h], 1)], 1); b = 4 * np.arange(k)[:, None]; s.add(p.reshape(-1, 3), np.repeat(n, 4, 0), uv.reshape(-1, 2), np.concatenate([b + [0, 1, 2], b + [0, 2, 3]]), ty)
    def beam(s, a, b, w, h, ty=T_METAL, caps=False):
        """box beam from a to b (world of local axes), w wide, h high"""
        a, b = np.asarray(a, float), np.asarray(b, float); d = b - a; L = np.linalg.norm(d); d /= L; sd = np.cross(d, (0, 1, 0)); 
        if np.linalg.norm(sd) < 1e-6: sd = arr(1, 0, 0)
        sd /= np.linalg.norm(sd); up = np.cross(sd, d); c = [sd * w / 2 * i + up * h / 2 * j for i, j in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        for i in range(4): p, q = c[i], c[(i + 1) % 4]; s.quad(a + p, a + q, b + q, b + p, p + q, ty)
        if caps: s.quad(*[a + x for x in c], -d, ty); s.quad(*[b + x for x in c], d, ty)
    def tube(s, pts, r, n=6, ty=T_METAL):
        p = np.asarray(pts, float); d = np.gradient(p, axis=0); d /= np.linalg.norm(d, axis=1)[:, None]; sd = np.cross(d, (0, 1, 0)); l = np.linalg.norm(sd, axis=1); sd[l < 1e-6] = (1, 0, 0); sd /= np.linalg.norm(sd, axis=1)[:, None]; up = np.cross(sd, d)
        a = np.arange(n + 1) * TAU / n; nr = sd[:, None] * np.cos(a)[None, :, None] + up[:, None] * np.sin(a)[None, :, None]; pos = p[:, None] + nr * r; m = len(p); i, j = np.meshgrid(np.arange(m - 1), np.arange(n), indexing="ij"); q = i * (n + 1) + j
        arc = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]; uv = np.stack([np.repeat((a * r)[None], m, 0), np.repeat(arc[:, None], n + 1, 1)], -1); s.add(pos, nr, uv, np.stack([np.stack([q, q + 1, q + n + 2], -1), np.stack([q, q + n + 2, q + n + 1], -1)], 2).reshape(-1, 3), ty)

def arch(c, y, w, h, kind=1, k=8):
    """outline of an opening; kind 0 square, 1 round, 2 pointed"""
    x0, x1 = c - w / 2, c + w / 2
    if kind == 0: return [(x0, y), (x1, y), (x1, y + h), (x0, y + h)]
    if kind == 1:
        rs = min(w / 2, h * .8); ys = y + h - rs; t = np.linspace(0, np.pi, k + 1); return [(x0, y), (x1, y)] + [(c + w / 2 * np.cos(a), ys + rs * np.sin(a)) for a in t]
    rs = w * .62; ys = y + h - w * .56; q = []                                      # pointed: two arcs
    if ys < y: ys = y + h * .35
    rise = y + h - ys; R_ = (w * w / 4 + rise * rise) / w                           # circle through springer and apex, centre on the springing line
    am = np.arcsin(min(1, rise / R_)); t = np.linspace(0, am, k // 2 + 1); right = [(x1 - R_ + R_ * np.cos(a), ys + R_ * np.sin(a)) for a in t]; left = [(x0 + R_ - R_ * np.cos(a), ys + R_ * np.sin(a)) for a in t[::-1]][1:]
    return [(x0, y), (x1, y)] + right + left

def row(L, n, w, y, h, kind=1, margin=0.):
    """n equal windows along a wall of length L"""
    return [(margin + (L - 2 * margin) * (i + .5) / n, y, w, h, kind) for i in range(n)]
