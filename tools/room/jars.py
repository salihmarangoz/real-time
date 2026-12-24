"""The storeroom's stores: a long low shelf and the jars on it, as every family here fills them in autumn. Metres, y up.
Triangle ids: number << 4 | material. A GLASS number: chance (6 bits), then what is behind that surface: 0 glass, else a liquid, right to the outside, for the glass before a liquid
is not to be seen; jars of dry things are THIN. A STORE number: chance (6 bits), then what it is (6 bits). The colours of both are in shaders/city/room.glsl"""
import numpy as np
from kit import curve, unit

GLASS, STORE, THIN, WALNUT, SHELF = 6, 12, 15, 5, 1 << 20                                             # materials as in room.py; SHELF: number of the wood that is the shelf's
(CUCUMBER, PEPPER, RED, CHERRY, APRICOT, OLIVE, GREEN, WHITE, CARROT, CHICKPEA, BEAN, LENTIL, BULGUR, PASTE, LEAF, COMB,
 QUINCE, TAPE, BEET, GOLD, ENAMEL, LACQUER, TIN, CHECK, RUBBER, CLOTH, PAPER, CORK, STRING, STEEL, FIG, ROSE, OILY) = range(33)
DRY, BRINE, SOUR, SYRUP, HONEY, OIL, MOLASSES, PINK = range(8)
#         body, height, mouth, lid's radius, its height, shoulder
JARS = {'jam': (.0375, .100, .0305, .0335, .010, .016), 'mid': (.0440, .140, .0380, .0410, .011, .022), 'litre': (.0500, .172, .0380, .0410, .011, .032),
        'big': (.0750, .238, .0510, .0550, .016, .045), 'huge': (.0880, .290, .0510, .0550, .016, .055), 'swing': (.0500, .150, .0430, .0450, .012, .014), 'bottle': (.0390, .275, .0140, .0165, .022, .085)}


class Stores:
    def __init__(self, M, seed=11):
        self.M, self.r, self.known = M, np.random.default_rng(seed), {}
        self.seen, self.wall = 9., None                                                                  # pieces farther back than this x are left out, nobody sees them; the glass from inside: heights and radii

    def ident(self, what, kind=0): return (int(self.r.integers(64)) | kind << 6) << 4 | what

    def turned(self, prof, ident, at, seg, wave=0., flat=False):
        """An outline turned round the y axis; wave: the unevenness of pressed glass, as a slope; flat: uv is the place seen from above, for what is printed on a lid"""
        prof = np.asarray(prof, float); d = np.gradient(prof, axis=0); n = unit(np.stack([d[:, 1], -d[:, 0]], 1)); a = np.linspace(0, 2 * np.pi, seg + 1); r = self.r
        ring = np.stack([np.cos(a), 0 * a, np.sin(a)], 1); side = np.stack([-np.sin(a), 0 * a, np.cos(a)], 1); up = np.array([0, 1, 0]); P = np.asarray(at, float) + prof[:, 0, None, None] * ring + prof[:, 1, None, None] * up; N = n[:, 0, None, None] * ring + n[:, 1, None, None] * up
        if wave:
            wall = np.abs(n[:, 0])[:, None]
            for _ in range(5): k, m, f = r.integers(1, 6), r.uniform(25, 110), r.uniform(0, 6.3, 2); y = prof[:, 1, None]; N = N + wave * wall[..., None] * (np.cos(k * a + m * y + f[0])[..., None] * side + np.cos(k * a - m * y + f[1])[..., None] * up)
            N[:, -1] = N[:, 0]
        self.M.grid(P, unit(N), prof[:, 0, None, None] * ring[:, ::2] if flat else np.stack(np.meshgrid(a * prof[:, 0].max(), prof[:, 1]), -1), ident)

    def pieces(self, c, ax, half, long, kind, rings=7, seg=9, power=1., bend=0., taper=0., rough=.05, seam=0.):
        """Fruit and vegetables: c: middles, ax: their long axes, half: half as thick, long: half as long. power < 1: blunt ends; taper: how much thinner towards the end; bend: metres off the straight line; seam: the furrow of a stone fruit, a share of its thickness"""
        c, ax = np.asarray(c, float).reshape(-1, 3), unit(np.asarray(ax, float).reshape(-1, 3)); n = len(c); r = self.r; on = c[:, 0] < self.seen; c, ax, half, long = c[on], ax[on], np.broadcast_to(half, n)[on], np.broadcast_to(long, n)[on]; n = len(c)
        if n == 0: return
        t = np.linspace(0, np.pi, rings); a = np.linspace(0, 2 * np.pi, seg + 1); u = unit(np.cross(ax, r.normal(size=(n, 3)))); v = np.cross(ax, u); z = -np.cos(t); q = np.sin(t) ** power * (1 - taper * (z * .5 + .5))
        lump = 1 + rough * (np.cos(2 * a + r.uniform(0, 6.3, (n, 1)))[:, None] * r.normal(size=(n, 1, 1)) + np.cos(3 * a + r.uniform(0, 6.3, (n, 1)))[:, None] * np.cos(z * 2 + r.uniform(0, 6.3, (n, 1)))[..., None]); lump[:, :, [0, -1]] *= 1 - seam; lump[:, :, [1, -2]] *= 1 - .2 * seam; R = half[:, None, None] * q[None, :, None] * lump      # n, rings, seg
        P = c[:, None, None] + (long[:, None] * z)[..., None, None] * ax[:, None, None] + (R * np.cos(a))[..., None] * u[:, None, None] + (R * np.sin(a))[..., None] * v[:, None, None] + (np.broadcast_to(bend, n)[:, None] * (z * z - .4))[..., None, None] * u[:, None, None]
        A = np.empty_like(P); A[:, :, :-1] = np.roll(P[:, :, :-1], -1, 2) - np.roll(P[:, :, :-1], 1, 2); A[:, :, -1] = A[:, :, 0]; N = np.cross(A, np.gradient(P, axis=1)); N[:, 0], N[:, -1] = -ax[:, None], ax[:, None]; N = unit(N)
        i = np.arange(rings * (seg + 1)).reshape(rings, seg + 1); a0, b0, a1, b1 = i[:-1, :-1].ravel(), i[:-1, 1:].ravel(), i[1:, :-1].ravel(), i[1:, 1:].ravel(); T = np.concatenate([np.stack([a0, b0, a1], 1), np.stack([b0, b1, a1], 1)]); T = T[None] + (np.arange(n) * rings * (seg + 1))[:, None, None]
        uv = np.broadcast_to(np.stack(np.meshgrid(a / (2 * np.pi), z * .5 + .5), -1), P.shape[:3] + (2,)); ids = ((r.integers(0, 64, n) | kind << 6) << 4 | STORE).astype(int); self.M.add(P, N, uv, T.reshape(-1, 3), np.repeat(ids, T.shape[1]))

    def packed(self, n, r0, R, y0, y1, steps=70):
        """Places for n round things of radius r0 in a cylinder: thrown in, then each pushes its neighbours away and all sink a little"""
        r = self.r; key = (n, r0, R, round(y1 - y0, 2)); turn = r.uniform(0, 6.3); T = np.array([[np.cos(turn), 0, np.sin(turn)], [0, 1, 0], [-np.sin(turn), 0, np.cos(turn)]])
        if key in self.known: return np.clip(self.known[key] @ T + [0, y0, 0], [-9, y0 + r0, -9], [9, y1 - r0, 9])                                    # the same places, turned, serve the next jar
        a = r.uniform(0, 2 * np.pi, n); q = (R - r0) * np.sqrt(r.uniform(0, 1, n)); p = np.stack([np.cos(a) * q, r.uniform(y0 + r0, y1 - r0, n), np.sin(a) * q], 1)
        room = lambda y: np.interp(y, *self.wall) - r0 - .0006
        for s in range(steps):
            d = p[:, None] - p[None]; l = np.sqrt((d ** 2).sum(-1)) + np.eye(n) * 9; over = np.maximum(2 * r0 - l, 0); p = p + ((over / l)[..., None] * d).sum(1) * .42; p[:, 1] -= .0004; q = np.hypot(p[:, 0], p[:, 2]); f = np.minimum(1, room(p[:, 1]) / np.maximum(q, 1e-9)); p[:, 0] *= f; p[:, 2] *= f; p[:, 1] = np.clip(p[:, 1], y0 + r0, y1 - r0)
        self.known[key] = p - [0, y0, 0]; return p

    # ---- what is in them. R: how wide it is inside, y0, y1: from the bottom to the level
    def round_(self, at, R, y0, y1, kind, size, full=.60, oval=1., **k):
        n = int(full * R * R * (y1 - y0) / (4 / 3 * size ** 3 * oval)); p = self.packed(n, size * oval ** .33, R, y0, y1); inner = np.hypot(p[:, 0], p[:, 2]) < R - 3.4 * size; p = p[~inner]; self.pieces(p + at, self.r.normal(size=(len(p), 3)), size * self.r.uniform(.80, 1.08, len(p)), size * oval * self.r.uniform(.82, 1.10, len(p)), kind, **k)

    def grains(self, at, R, y0, y1, kind, size, long, fine, **k):
        """Peas and beans: one layer behind the glass and one on top, close together; behind them the rest as one body"""
        r = self.r; rows = int((y1 - y0) / (1.70 * size)); m = int(2 * np.pi * (R - size) / (2.02 * size)); a, y = np.meshgrid(np.arange(m) * 2 * np.pi / m, y0 + size + np.arange(rows) * 1.70 * size); a = a + (np.arange(rows) % 2)[:, None] * np.pi / m + r.normal(size=a.shape) * .16 * 2 * np.pi / m; y = y + r.normal(size=y.shape) * .22 * size; q = np.interp(y, *self.wall) - .0006 - size * (1 + np.abs(r.normal(size=y.shape)) * .35)
        t = np.arange(-int(R / (1.9 * size)), int(R / (1.9 * size)) + 1) * 1.9 * size; u, v = np.meshgrid(t, t); u, v = (u + r.normal(size=u.shape) * .3 * size).ravel(), (v + r.normal(size=v.shape) * .3 * size).ravel(); on = np.hypot(u, v) < np.interp(y1, *self.wall) - size; c = np.concatenate([np.stack([np.cos(a) * q, y, np.sin(a) * q], -1).reshape(-1, 3), np.stack([u[on], y1 + r.uniform(-.8, .3, on.sum()) * size, v[on]], 1)])
        self.pieces(c + at, r.normal(size=(len(c), 3)), size * r.uniform(.88, 1.06, len(c)), long * r.uniform(.9, 1.06, len(c)), kind, **k); self.solid(at, R - size * 1.3, y0, y1 - size * .8, kind, fine)

    def standing(self, at, R, y0, y1, kind, half, long, loose=.1, **k):
        """Upright round the glass, storey over storey, a few in the middle; loose: the share of those that have slipped and lean"""
        r = self.r; storeys = max(1, round((y1 - y0) / (long * 1.84))); long = (y1 - y0) / storeys / 1.84
        for y in y0 + np.arange(storeys) * long * 1.84:
            R_ = min(R, np.interp(y + long * 1.6, *self.wall) - .0006)
            for ring, m in ((R_ - half * 1.02, int(np.pi * (R_ - half) / half * .97)), (R_ - half * 3.1, int(np.pi * (R_ - half * 3) / half * .9))):
                if m < 2: continue
                a = np.arange(m) * 2 * np.pi / m + r.uniform(0, 6) + r.normal(size=m) * .04; h = half * r.uniform(.84, 1.05, m); l = np.minimum(long * r.uniform(.84, 1.1, m), (y1 - y) / 2 - .001); tilt = np.where(r.random(m) < loose, r.choice([-1, 1], m) * r.uniform(.21, .49, m), r.normal(size=m) * .08); q = ring + half - h - np.abs(r.normal(size=m)) * .0008 - (l * np.sin(tilt)) ** 2 / (2 * ring); c = np.stack([np.cos(a) * q, y + l + r.uniform(0, .010, m), np.sin(a) * q], 1)
                lean = np.stack([-np.sin(a), 0 * a, np.cos(a)], 1) * np.tan(tilt)[:, None] + [0, 1, 0]; self.pieces(c + at, lean * r.choice([-1, 1], (m, 1)), h, l, kind, **k)

    def solid(self, at, R, y0, y1, kind, seg):                                                           # what fills the jar to the glass: paste, grain
        r = self.r; self.turned([(0, y0), (R - .004, y0), (R - .0006, y0 + .004), (R, y0 + .010)] + [(min(R, np.interp(y, *self.wall) - .0006), y) for y in np.linspace(y0 + .02, y1 - .004, 9)] + [(min(R, np.interp(y1, *self.wall) - .0006) - .001, y1), (R * .4, y1 + .001 + r.uniform(0, .003)), (0, y1 + r.uniform(-.002, .003))], self.ident(STORE, kind), at, seg)

    def fill(self, what, at, R, y0, y1, seg):
        r = self.r; high = y1 - y0; self.seen = at[0] + R * (.05 if what in ('chickpea', 'bean', 'mixed', 'beet') else .45)
        if what == 'cucumber': self.standing(at, R, y0, y1 - .008, CUCUMBER, min(.0145, R * .27), min(.042, high * .30), rings=9, seg=9, power=.55, bend=r.uniform(.0, .003), loose=.35); self.lying(at, R, y1, CUCUMBER, .012, .030); self.near(at, R, y0, y0 + .5 * high, WHITE, .0085, 12); self.near(at, R, y0, y1, RED, .006, 2)
        elif what == 'pepper': self.standing(at, R, y0, y1 - .006, PEPPER, min(.0110, R * .24), min(.045, high * .32), rings=9, seg=8, power=.6, taper=.72, bend=.004); self.near(at, R, y0, y1, WHITE, .0075, 4); self.near(at, R, y0, y1, RED, .009, 4)
        elif what == 'red pepper': self.round_(at, R, y0, y1, RED, .0125, .62, 1.0, rough=.09)
        elif what == 'mixed':                                                                            # cabbage, carrot, cucumber, pepper, garlic, as it comes
            n = int(.62 * R * R * high / (4 / 3 * .0125 ** 3)); p = self.packed(n, .0125, R, y0, y1); p = p[np.hypot(p[:, 0], p[:, 2]) > R - .028]; k = r.choice(5, len(p), p=[.20, .22, .27, .19, .12]); ax = r.normal(size=(len(p), 3))
            for i, (kind, h, l) in enumerate(((WHITE, .0135, .0075), (CARROT, .0125, .0045), (CUCUMBER, .0115, .018), (PEPPER, .009, .021), (RED, .0115, .012))): s = k == i; out = unit(p[s] * [1, 0, 1]); self.pieces(p[s] + at, ax[s] if i > 1 else out + .5 * ax[s], h, l, kind, 6, 8, power=.5 if i < 3 else .7, rough=.17)
            self.cabbage(at, y0, y1, int(high * 90))
        elif what == 'cherry': self.round_(at, R, y0, y1 - .008, CHERRY, .0095, .50)
        elif what == 'apricot': self.round_(at, R, y0, y1, APRICOT, .0170, .58, .92, rings=8, seg=14, rough=.03, seam=.13)
        elif what == 'fig': self.round_(at, R, y0, y1, FIG, .0145, .60, 1.05, rough=.07)
        elif what == 'quince': self.round_(at, R, y0, y1, QUINCE, .0085, .60, 1.2, rough=.20, power=.45)
        elif what == 'rose': self.round_(at, R, y0, y1, ROSE, .0085, .62, .5, rough=.22)
        elif what == 'olive': self.round_(at, R, y0, y1, OLIVE, .0092, .62, 1.22, rings=6, seg=8, rough=.02)
        elif what == 'green olive': self.round_(at, R, y0, y1, GREEN, .0092, .60, 1.25, rings=6, seg=8, rough=.02)
        elif what == 'leaf': self.standing(at, R, y0, y1, LEAF, .0105, min(.040, high * .30), rings=7, seg=8, power=.35, rough=.10)
        elif what == 'beet': n = int(.62 * R * R * high / (4 / 3 * .012 ** 3)); p = self.packed(n, .012, R, y0, y1); p = p[np.hypot(p[:, 0], p[:, 2]) > R - .028]; self.pieces(p + at, unit(p * [1, 0, 1]) + .6 * r.normal(size=(len(p), 3)), .0135, .0065, BEET, 5, 8, power=.45, rough=.14)
        elif what == 'chickpea': self.grains(at, R, y0, y1, CHICKPEA, .0048, .0050, seg, rings=4, seg=5, rough=.07)
        elif what == 'bean': self.grains(at, R, y0, y1, BEAN, .0046, .0072, seg, rings=4, seg=5, rough=.03)
        elif what == 'comb': self.pieces([at + np.array([r.uniform(-.006, .006), y0 + .030, r.uniform(-.006, .006)])], [r.normal() * .1, 1, r.normal() * .1], R * .62, .034, COMB, rings=9, seg=12, power=.25, rough=.05)
        elif what: self.solid(at, R, y0, y1, {'paste': PASTE, 'lentil': LENTIL, 'bulgur': BULGUR, 'oil': OILY}[what], seg)
        if what in ('cucumber', 'pepper', 'leaf', 'cherry', 'red pepper', 'olive', 'beet', 'mixed', 'quince'): self.turned([(0, y0 + .01), (R * .45, y0 + .01), (R * .45, y1 - .02), (0, y1 - .02)], self.ident(STORE, {'cucumber': CUCUMBER, 'pepper': PEPPER, 'leaf': LEAF, 'cherry': CHERRY, 'red pepper': RED, 'olive': OLIVE, 'beet': BEET, 'mixed': CUCUMBER, 'quince': QUINCE}[what]), at, 14)      # in the middle, for what nobody can tell apart

    def cabbage(self, at, y0, y1, m):                                                                    # leaves torn by hand, pressed against the glass, their rims folded in
        r = self.r; f = np.linspace(0, 2 * np.pi, 15); s = np.linspace(0, 1, 6)[:, None]
        for _ in range(m):
            size = r.uniform(.013, .023); g = r.uniform(0, 6.3, 5); rim = size * (1 + .28 * np.cos(2 * f + g[0]) + .16 * np.cos(3 * f + g[1])); u, v = s * rim * np.cos(f), s * rim * np.sin(f); y = np.clip(r.uniform(y0 + .01, y1 - .02) + v, y0 + .002, y1 - .002); a = np.pi + r.uniform(-1.7, 1.7)
            q = np.interp(y, *self.wall) - .0012 - .0035 * (.5 + .5 * np.sin((u * np.cos(g[2]) + v * np.sin(g[2])) * r.uniform(160, 300) + g[3])) * (.3 + s) - .008 * s ** 3 * (.5 + .5 * np.cos(f + g[4])); w = a + u / q; P = np.stack([q * np.cos(w), y, q * np.sin(w)], -1)
            A = np.empty_like(P); A[:, :-1] = np.roll(P[:, :-1], -1, 1) - np.roll(P[:, :-1], 1, 1); A[:, -1] = A[:, 0]; N = np.cross(A, np.gradient(P, axis=0)); N[0] = N[1].mean(0); N *= np.where((N * P * [1, 0, 1]).sum(-1) < 0, -1, 1)[..., None]; self.M.grid(P + at, unit(N), np.stack([u, v], -1), self.ident(STORE, WHITE))

    def lying(self, at, R, y1, kind, half, long): r = self.r; m = 4; a = r.uniform(0, 6.3, m); q = r.uniform(.2, .6, m) * (np.interp(y1 - half, *self.wall) - half); self.pieces(np.stack([np.cos(a) * q, np.full(m, y1 - half * 1.1), np.sin(a) * q], 1) + at, np.stack([-np.sin(a), .1 * r.normal(size=m), np.cos(a)], 1), half, min(long, R * .6), kind, power=.55)

    def near(self, at, R, y0, y1, kind, size, m): r = self.r; a = r.uniform(0, 6.3, m); y = r.uniform(y0 + size, y1 - size, m); q = np.interp(y, *self.wall) - size; self.pieces(np.stack([np.cos(a) * q, y, np.sin(a) * q], 1) + at, r.normal(size=(m, 3)), size, size * 1.5, kind, taper=.4)

    # ---- the jar
    def lid(self, at, r0, h, kind, seg):                                                                  # at: the middle of its lower edge
        self.turned([(r0 - .0014, .0003), (r0, .0002), (r0 + .0003, .0012), (r0, .0028), (r0, h - .0030), (r0 - .0008, h - .0009), (r0 - .0026, h), (r0 - .0050, h - .0002), (r0 - .0066, h - .0012), (r0 * .55, h - .0013), (0, h - .0011)], self.ident(STORE, kind), at, seg, flat=kind == ENAMEL)

    def cover(self, at, r0, h, seg=60):                                                                    # a round of cloth over the lid, tied with string, its rim in pleats
        r = self.r; m = 24; s = np.linspace(0, 1, m); a = np.linspace(0, 2 * np.pi, seg + 1); f = r.uniform(0, 6.3, 3); down = h + .006; edge = r0 + .0012; over = r.uniform(.009, .030); wide = (over / .021) ** .6; l = np.concatenate([np.linspace(0, edge, 8), edge + np.linspace(.002, down, 6), edge + down + np.linspace(.002, over, m - 14)])
        R = np.where(l < edge, l, edge); Y = np.where(l < edge, h + .0012 - .0012 * (l / edge) ** 6, h - (l - edge)); skirt = np.clip((l - edge - down) / over, 0, 1); tie = np.exp(-((l - edge - down) / .004) ** 2); fold = np.cos(13 * a + 1.2 * np.cos(2 * a + f[0]) + f[1]) * .6 + .4 * np.cos(7 * a + f[2])
        R = R[:, None] - .0012 * tie[:, None] + skirt[:, None] * wide * (.007 + .0042 * fold) + (np.clip((l - edge) / down, 0, 1) * (1 - skirt))[:, None] * .0006 * fold; Y = Y[:, None] + skirt[:, None] * (.004 + .002 * fold + .2 * over * np.cos(a + f[2])); P = np.stack([R * np.cos(a), Y, R * np.sin(a)], -1) + at
        A = np.empty_like(P); A[:, :-1] = np.roll(P[:, :-1], -1, 1) - np.roll(P[:, :-1], 1, 1); A[:, -1] = A[:, 0]; N = np.cross(A, np.gradient(P, axis=0)); N[0] = [0, 1, 0]; N *= np.where(np.einsum('ijk,ijk->ij', N, np.stack([np.cos(a) * np.ones((m, 1)), np.full((m, seg + 1), .3), np.sin(a) * np.ones((m, 1))], -1)) < 0, -1, 1)[..., None]
        self.M.grid(P, unit(N), np.stack([l[:, None] * np.cos(a), l[:, None] * np.sin(a)], -1), self.ident(STORE, CLOTH)); t = np.linspace(0, 2 * np.pi, 9); q = np.stack([edge + .0004 + .0010 * np.cos(t), h - down + .0010 * np.sin(t)], 1)[::-1]; self.turned(q, self.ident(STORE, STRING), at, 28)

    def label(self, at, R, y, facing):                                                                   # a slip of paper or a strip of tape, written by hand
        tape = self.r.random() < .4; w, tall = (.038, .014) if tape else (.036, .024); a = facing + np.linspace(-.5, .5, 7) * w / R; a = a + self.r.normal() * .1; tilt = self.r.normal() * .06; s = np.linspace(-.5, .5, 3) * tall; A, S = np.meshgrid(a, s); n = np.stack([np.cos(A), 0 * A, np.sin(A)], -1); P = np.array(at) + n * (R + .0004) + np.array([0, 1, 0]) * (y + S + tilt * (A - facing) * R)[..., None]
        self.M.grid(P, n, np.stack(np.meshgrid(np.linspace(1, 0, 7), np.linspace(0, 1, 3)), -1), self.ident(STORE, TAPE if tape else PAPER))

    def jar(self, shape, what, liquid, at, lid=GOLD, level=.93, label=None, fine=1.):
        """at: where its middle stands. what, liquid: its contents. fine: how finely it is cut"""
        R, H, mouth, r0, h, shoulder = JARS[shape]; r = self.r; at = np.array(at, float); seg = max(18, int((26 + 180 * R) * fine)); s = H - .013 - shoulder; d = R - mouth; g = .003; wave = .007 if shape == 'bottle' else .016; wall = np.linspace(.013, s, max(5, int(9 * fine)))
        neck = lambda o: [(R - o - .10 * d, s + .30 * shoulder), (R - o - .42 * d, s + .62 * shoulder), (mouth - o + .16 * d, s + .87 * shoulder), (mouth - o, s + shoulder)]
        if shape == 'bottle': neck = lambda o: [(R - o - .06 * d, s + .16 * shoulder), (R - o - .30 * d, s + .36 * shoulder), (mouth - o + .30 * d, s + .56 * shoulder), (mouth - o + .06 * d, s + .80 * shoulder), (mouth - o, s + shoulder)]
        out = curve([(R, wall[-2]), (R, s)] + neck(0), 13 if shape != 'bottle' else 18)[3:]; ins = curve([(R - g, wall[-2]), (R - g, s)] + neck(g), 13 if shape != 'bottle' else 18)[3:]
        outer = np.array([(0, .0042), (R * .80, .0038), (R - .0075, .0002), (R - .0058, 0), (R - .0022, .0016), (R - .0004, .0058)] + [(R, y) for y in wall[:-1]] + list(out) + [(mouth + .0014, H - .0115), (mouth + .0014, H - .0095), (mouth, H - .008), (mouth, H - .0008), (mouth - g * .5, H), (mouth - g, H - .001)])
        inner = [(mouth - g, H - .002)] + list(ins[::-1]) + [(R - g, y) for y in wall[:-1][::-1]] + [(R - g - .0012, .0095), (R - g - .0050, .0074), (R * .5, .0070), (0, .0072)]; inner = np.array(inner); top = .0075 + (H - .0135 - .0075) * level * (r.uniform(.84, 1.0) if shape == 'bottle' else r.uniform(.955, 1.015)); solid = what in ('paste', 'lentil', 'bulgur', 'oil')
        if liquid:                                                                                       # up to its level the liquid, above it glass with a skin inside
            k = 6 + int(np.argmax(outer[6:, 1] > top)); cut = np.array([[np.interp(top, outer[6:k + 1, 1], outer[6:k + 1, 0]), top]]); self.turned(np.concatenate([outer[:k], cut]), self.ident(GLASS, liquid), at, seg, wave); self.turned(np.concatenate([cut, outer[k:]]), self.ident(GLASS), at, seg, wave)
            k = int(np.argmax(inner[:, 1] < top)); q = np.interp(top, inner[k::-1, 1], inner[k::-1, 0]); self.turned(np.concatenate([inner[:k], [[q, top]]]), self.ident(GLASS), at, seg, wave); self.turned([(q + g, top), (q, top), (q - .0015, top - .0009), (q - .004, top - .0012), (0, top - .0012)], self.ident(GLASS, liquid), at, seg)      # it climbs the glass a little
        else: self.turned(outer, self.ident(THIN), at, seg, wave)
        self.wall = (inner[::-1, 1], inner[::-1, 0]); self.fill(what, at, R - g - .0007, .0082, top - (.0 if solid else .003), seg)
        if lid == CORK: self.turned([(mouth - g - .0004, H - .016), (mouth - g, H - .002), (mouth - .0012, H + .009), (mouth - .0024, H + .010), (0, H + .010)], self.ident(STORE, CORK), at, 20)
        elif lid == CLOTH: self.lid(at + [0, H - .0095, 0], r0, h, GOLD, seg); self.cover(at + [0, H - .0095, 0], r0 + .0004, h)
        elif shape == 'swing': self.swing(at, R, H, mouth, seg)
        else: self.lid(at + [0, H - .0095, 0], r0, h, lid, seg)
        if label is not None: self.label(at, R, .0082 + (s - .0082) * .52, label)

    def tin(self, at, w=.236, d=.140, h=.300):                                                            # five litres of olive oil, as they come from the village: plain tinplate, no print
        def box(w, d, y0, y1, kind=GOLD, c=.014):
            a = np.linspace(0, .5 * np.pi, 5); q = np.concatenate([np.stack([sx * (w / 2 - c) + c * np.cos(a + t), sz * (d / 2 - c) + c * np.sin(a + t)], 1) for t, sx, sz in ((0, 1, 1), (.5 * np.pi, -1, 1), (np.pi, -1, -1), (1.5 * np.pi, 1, -1))]); n = np.concatenate([np.stack([np.cos(a + t), np.sin(a + t)], 1) for t in (0, .5 * np.pi, np.pi, 1.5 * np.pi)])
            y = np.linspace(y0, y1, max(2, int((y1 - y0) / .004))); self.M.sweep(q, n, at + y[:, None] * [0, 1, 0], self.ident(STORE, kind), (0, 0, 1), 1 + .016 * sum(np.exp(-((y - c) / .005) ** 2) for c in (.075, .150, .225)))      # three beads run round it
        box(w, d, .002, h - .002); box(w + .005, d + .005, 0, .005); box(w + .005, d + .005, h - .005, h)      # body, and the seams where lid and bottom are folded on
        self.turned([(.021, h - .002), (.021, h + .003), (.017, h + .004), (.017, h + .016), (.0155, h + .018), (0, h + .018)], self.ident(STORE, LACQUER), at + [.02, 0, -.075], 24)
        t = np.linspace(0, 2 * np.pi, 7)[:-1]; k = np.stack([np.cos(t), np.sin(t)], 1); self.M.sweep(k, k, at + curve([(0, h - .002, .015), (0, h + .012, .020), (0, h + .014, .055), (0, h + .012, .090), (0, h - .002, .095)], 24), self.ident(STORE, STEEL), (1, 0, 0), np.full(24, .0022))

    def bucket(self, at):                                                                                # a yoghurt bucket with its lid: everybody here keeps something in one
        self.turned([(0, .002), (.078, .002), (.080, .004), (.082, .010), (.093, .178), (.095, .180), (.095, .186), (.093, .188)], self.ident(STORE, BEAN), at, 48)
        self.turned([(.093, .176), (.0985, .176), (.0990, .178), (.0985, .190), (.0965, .193), (.0925, .193), (.0910, .189), (.080, .188), (0, .1885)], self.ident(STORE, BEAN), at, 48)
        a = np.linspace(.12 * np.pi, .88 * np.pi, 30) + np.pi / 2; t = np.linspace(0, 2 * np.pi, 7)[:-1]; k = np.stack([np.cos(t), np.sin(t)], 1); self.M.sweep(k, k, at + np.stack([.1000 * np.cos(a), .182 - .075 * np.sin(a - np.pi / 2) ** 2, .1000 * np.sin(a)], 1), self.ident(STORE, STEEL), (0, 1, 0), np.full(30, .0016))

    def swing(self, at, R, H, mouth, seg):                                                               # a glass lid, a rubber ring under it, a wire that holds it
        self.turned([(mouth - .004, H - .0004), (mouth + .0035, H - .0006), (mouth + .0042, H + .0012), (mouth + .0035, H + .0030), (mouth - .004, H + .0030)], self.ident(STORE, RUBBER), at, seg); q = H + .0032
        self.turned([(0, q), (mouth, q), (mouth + .0022, q + .0010), (mouth + .0026, q + .0060), (mouth + .0010, q + .0088), (mouth * .72, q + .0100), (mouth * .62, q + .0140), (mouth * .5, q + .0150), (0, q + .0150)], self.ident(GLASS), at, seg, .012)
        a = self.r.uniform(2.6, 3.7); u, v = np.array([np.cos(a), 0, np.sin(a)]), np.array([-np.sin(a), 0, np.cos(a)]); up = np.array([0, 1, 0]); ring = [(np.cos(t) * u + np.sin(t) * v) * (R - .0020) + up * (H - .021) for t in np.linspace(0, 2 * np.pi, 25)]; o = self.ident(STORE, STEEL)
        t = np.arange(6) * 2 * np.pi / 6; k = np.stack([np.cos(t), np.sin(t)], 1); tube = lambda p, across=(0, 1, 0): self.M.sweep(k, k, np.array(p) + at, o, across, np.full(len(p), .0011)); tube(ring)
        tube(curve([u * (R + .001) + v * .017 + up * (H - .021), u * (R + .004) + v * .017 + up * (H - .004), u * (mouth + .004) + v * .016 + up * (q + .009), u * mouth * .4 + v * .010 + up * (q + .0165), -u * mouth * .4 + v * .010 + up * (q + .0165), -u * (mouth + .004) + v * .016 + up * (q + .008), -u * (R + .001) + v * .016 + up * (H - .021)], 30), v)
        tube(curve([u * (R + .001) - v * .017 + up * (H - .021), u * (R + .004) - v * .017 + up * (H - .004), u * (mouth + .004) - v * .016 + up * (q + .009), u * mouth * .4 - v * .010 + up * (q + .0165), -u * mouth * .4 - v * .010 + up * (q + .0165), -u * (mouth + .004) - v * .016 + up * (q + .008), -u * (R + .001) - v * .016 + up * (H - .021)], 30), v)


#        what, liquid, level; the lids it may have
KIND = {'cherry': ('cherry', SOUR, .95), 'apricot': ('apricot', SYRUP, .95), 'cucumber': ('cucumber', BRINE, .97), 'pepper': ('pepper', BRINE, .96), 'red pepper': ('red pepper', BRINE, .95), 'mixed': ('mixed', BRINE, .96), 'olive': ('olive', BRINE, .95), 'green olive': ('green olive', BRINE, .95),
        'leaf': ('leaf', BRINE, .95), 'beet': ('beet', PINK, .95), 'fig': ('fig', SYRUP, .94), 'quince': ('quince', SOUR, .93), 'rose': ('rose', PINK, .92), 'honey': ('comb', HONEY, .93), 'clear honey': (None, HONEY, .94), 'molasses': (None, MOLASSES, .92), 'oil': ('oil', DRY, .90),
        'paste': ('paste', DRY, .90), 'lentil': ('lentil', DRY, .90), 'bulgur': ('bulgur', DRY, .88), 'chickpea': ('chickpea', DRY, .90), 'bean': ('bean', DRY, .92)}
X0, X1, FROM, TO, BOARDS, THICK = 4.085, 4.345, .02, 3.44, (.08, .455, .83), .027                        # the shelf: front, back (the folds of the curtain hang behind it), along the wall; its boards' upper sides


def shelf(M, ident, rng):
    n = 3; wood = lambda: ident(WALNUT) + (SHELF << 4); w = (X1 - X0) / 2
    for y in BOARDS:
        for i in range(2): M.board((X0 + (i + .5) * w - (.012 if y == BOARDS[-1] else 0), y - THICK / 2, (FROM + TO) / 2), (0, 0, 1), (1, 0, 0), (w - .0008, THICK, TO - FROM + (.03 if y == BOARDS[-1] else -.002)), wood(), .0042, .04, 4, (0, rng.uniform(0, 5)))
    ends = np.linspace(FROM + THICK / 2, TO - THICK / 2, n + 1)
    for z in ends:
        for i in range(2): M.board((X0 + .002 + (i + .5) * w, (BOARDS[-1] - THICK) / 2, z), (0, 1, 0), (1, 0, 0), (w - .0008, THICK - .001, BOARDS[-1] - THICK), wood(), .002, .04, 4, (0, rng.uniform(0, 5)))
    M.board((X0 + .03, .036, (FROM + TO) / 2), (0, 0, 1), (0, 1, 0), (.072, .02, TO - FROM - .05), wood(), .002, .06, 2, (0, rng.uniform(0, 5)))
    return [(a + THICK / 2, b - THICK / 2) for a, b in zip(ends[:-1], ends[1:])]


def stores(M, ident):
    """The whole of it. Same things stand together, as people put them away, but nobody lines them up with a ruler"""
    r = np.random.default_rng(23); S = Stores(M); bays = shelf(M, ident, r)
    def row(y, z0, z1, groups, back=True):
        z = z0 + .012; i = 0
        for name, shape, n, lids in groups:
            for _ in range(n):
                R = JARS[shape][0]; z += R + r.choice([.002, .006, .013, .021])
                if z + R > z1 - .004: return
                what, liquid, level = KIND[name]; lid = lids[r.integers(len(lids))]; far = z > 2.05; fine = .7 if far else 1.; x = X0 + .016 + R + (r.uniform(0, .042) if R < .06 else r.uniform(0, .046)); S.jar(shape, what, liquid, (x, y, z), lid, level, np.pi + .5 * (z < 2.2) + r.normal() * .25 if r.random() < .55 and name not in ('oil', 'cucumber') else None, fine)
                if back and x + 3 * R + .01 < X1 + .004: S.jar(shape, what, liquid, (x + 2 * R + r.uniform(.004, .012), y, z + r.normal() * .008), GOLD if lids[-1] == CLOTH else lids[-1], level, None, .6)
                z += R; i += 1
    a, b, c = bays; low, mid, top = BOARDS; gold, red, white, any_ = [GOLD], [LACQUER], [ENAMEL], [GOLD, GOLD, ENAMEL, LACQUER]
    row(top, FROM, a[1], [('honey', 'mid', 1, gold), ('clear honey', 'mid', 1, gold), ('cherry', 'mid', 4, any_), ('apricot', 'mid', 4, [GOLD, ENAMEL]), ('quince', 'jam', 1, [CLOTH])])      # low jars from here to 1.5: a stroke comes down behind them
    row(top, a[1], b[1] + .03, [('rose', 'jam', 2, [CLOTH]), ('fig', 'jam', 3, [GOLD, ENAMEL]), ('red pepper', 'mid', 2, red), ('olive', 'swing', 2, gold), ('paste', 'mid', 3, gold), ('green olive', 'mid', 2, white), ('cherry', 'mid', 3, gold)])
    row(top, b[1] + .03, TO, [('apricot', 'mid', 4, any_), ('molasses', 'mid', 2, gold), ('leaf', 'mid', 3, white), ('paste', 'mid', 4, gold)])
    row(mid, *a, [('cucumber', 'big', 2, white), ('leaf', 'big', 1, white), ('pepper', 'big', 1, gold), ('mixed', 'big', 1, red), ('cucumber', 'big', 2, white)], False)
    row(mid, *b, [('paste', 'litre', 5, gold), ('leaf', 'litre', 3, any_), ('beet', 'big', 2, red), ('red pepper', 'litre', 2, gold)], False)
    row(mid, *c, [('mixed', 'big', 3, white), ('cucumber', 'big', 3, red), ('pepper', 'big', 2, white)], False)
    S.tin(np.array([X0 + .105, low, a[0] + .14])); S.bucket(np.array([X0 + .115, low, a[1] - .115])); row(low, a[0] + .262, a[1] - .21, [('oil', 'bottle', 2, [CORK]), ('chickpea', 'big', 1, [TIN]), ('bean', 'big', 1, [TIN]), ('lentil', 'mid', 1, [TIN])], False)
    row(low, *b, [('mixed', 'huge', 2, red), ('cucumber', 'huge', 2, white), ('bulgur', 'big', 2, [TIN])], False)
    row(low, *c, [('beet', 'huge', 2, white), ('oil', 'bottle', 4, [CORK]), ('bean', 'big', 2, [TIN])], False)
