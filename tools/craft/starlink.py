"""A flat internet satellite in the manner of the present second generation, without marks. Own design after public pictures and filings:
a tray of 4.1 x 2.7 m that flies flat over the Earth, phased arrays under mirror film, three laser terminals, four small dishes, one electric thruster, two wings of 12.7 m.
Body frame: x along the wings, -y toward the Earth, z = the edge with the thruster. Parts are built in their own frames, z away from what they stand on."""
from scipy.spatial import Delaunay
from kit import *
from parts import *
from cloth import ribbon, wrap

rng = np.random.default_rng(12); S_ = np.stack
c = Craft("starlink", "Flat-panel internet satellite", what="One of several thousand internet satellites of the present second generation: flat tray with phased arrays, laser links to its neighbours, two folding solar wings.", why_still_there="Each lives about five years and is replaced; in 2040 their successors still fill the shells at 480 to 560 km. This one stands for all of them: it may well be a late sister with the same bones.",
          size_m=[32.6, .75, 4.1], orbit_km=dict(perigee=525, apogee=530, inclination_deg=53.0))
def metal(n, col, r, note, **look): c.mat(n, "metal", col, r, 1, note); look and c.mats[n].update(look=look)
def paint(n, col, r, note, kind="paint", size=.18, a=.10, b=.09, **k): c.mat(n, kind, col, r, 0, note); c.mats[n]["look"] = dict(mottle=dict(size=size, color=a, rough=b)); c.mats[n].update(k)
paint("frame", (.36, .37, .385), .36, "silver-grey satin coat on the aluminium tray"); paint("panel", (.13, .135, .145), .42, "dark grey lids and covers"); paint("lidw", (.70, .70, .68), .46, "white radiator paint on thin sheet, handled", a=.05); paint("dish", (.50, .50, .49), .50, "light grey dishes", a=.06)
metal("lidm", (.70, .71, .73), .22, "bare clad aluminium sheet, scuffed", haze=[.40, .50], scuff=1., scale=26.); metal("gold", (.70, .53, .30), .33, "tan chromated actuators and housings", scuff=.8, scale=40.); metal("alum", (.62, .62, .62), .34, "machined aluminium, clear coat", haze=[.35, .55]); metal("casting", (.52, .52, .52), .42, "milled housings", scuff=.6, scale=50.)
metal("steel", (.55, .54, .52), .26, "stainless parts"); metal("bolt", (.50, .49, .47), .28, "screws"); metal("copper", (.62, .36, .22), .32, "stacking cups, chromated and heat stained", scuff=.8, scale=30.); metal("tube", (.62, .61, .59), .22, "propellant lines"); metal("fitting", (.45, .47, .50), .30, "nuts"); metal("conn", (.40, .39, .34), .36, "plugs")
paint("blackp", (.020, .020, .021), .45, "black coat of laser terminals and wheels", "black", .1, .15, .10); paint("anod", (.026, .026, .029), .28, "black anodised, silkier", "black", .1, .1, .06); c.mat("dark", "black", (.008, .008, .008), .7, 0, "openings"); paint("graphite", (.034, .034, .036), .50, "graphite poles of the thruster", "black"); paint("ceramic", (.50, .47, .42), .62, "boron nitride channel of the thruster, browned and dusty", size=.02, a=.2)
paint("shield", (.20, .20, .205), .46, "shield plate round the thruster, darker where its own dust settled (uv.x)", soot="uv.x")
c.mat("film", "mirror", (.93, .94, .96), .03, 1, "dielectric mirror film under the tray: a perfect mirror with a trace of blue, laid in sheets 0.29 m wide; uv in sheets"); c.mats["film"]["look"] = dict(gap=.0014, tilt=.0035, gapcolor=[.25, .26, .28])
paint("array", (.050, .052, .055), .36, "face of the phased arrays; uv in antenna elements of 10.4 mm: a round copper-grey patch in every cell"); c.mats["array"]["look"] = dict(patch=dict(radius=.33, color=[.20, .165, .13], rough=.30))
c.mat("cells", "cells", (.012, .018, .045), .28, 0, "silicon half cells 182 x 91 mm, blue-black, nine thin silver lines"); c.mats["cells"]["look"] = dict(gap=.012, aspect=2., corner=.0, busbars=9, buswidth=.045, tilt=.006, gapcolor=[.30, .31, .33])
paint("wingback", (.30, .31, .33), .40, "back of the solar panels: grey composite in which the cells show through (uv in cells)"); c.mats["wingback"]["look"]["grid"] = dict(gap=.020, aspect=2., tone=.16, gapcolor=[.17, .175, .185]); paint("strut", (.06, .06, .062), .38, "thin struts"); paint("box", (.10, .10, .105), .40, "electronics boxes", size=.08); c.mat("wire", "paint", (.62, .62, .60), .45, 0, "white cables"); c.mat("wire2", "paint", (.022, .022, .024), .42, 0, "black cables"); c.mat("wire3", "paint", (.50, .25, .04), .38, 0, "cables in amber film"); c.mat("tie", "paint", (.55, .55, .52), .5, 0, "ties")
c.mat("ktape", "foil", (.72, .32, .05), .20, 1, "amber tape"); c.mats["ktape"]["look"] = dict(crinkle=.3); c.mat("silver", "foil", (.82, .83, .85), .12, 1, "silver tape and wraps"); c.mats["silver"]["look"] = dict(crinkle=.45, haze=[.30, .42]); c.mat("lens", "glass", (1, 1, 1), 0., 0, "lenses"); c.mat("coat", "mirror", (.10, .16, .22), .02, 1, "coated optics seen from outside: dark blue-green mirror")
add = c.add
def addg(g, M=None): g.into(c, M=M)
def fr(p, u, v, n): return T(p, S_([np.asarray(q, float) for q in (u, v, n)], 1))
def pol(r, deg, z=0.): a = np.radians(deg); return np.array([r * np.cos(a), r * np.sin(a), z])
def many(P, spin=None): return np.array([T(p, rot(Z, rng.uniform(0, 360) if spin is None else spin)) for p in P])
def screws(P, d=.004, kind=capscrew, **k): return kind(d, **k).at(many(P))
def flush(P, d=.006): return phillips(d, 10).at(many(P))
def row(a, b, pitch): a, b = np.asarray(a, float), np.asarray(b, float); n = max(2, int(round(np.linalg.norm(b - a) / pitch)) + 1); return [a + (b - a) * t for t in np.linspace(0, 1, n)]
def loop(pts, pitch): q = np.asarray(pts, float); return [p for i in range(len(q)) for p in row(q[i], q[(i + 1) % len(q)], pitch)[:-1]]
def on(M, u, v, h=0., spin=0.): return M @ T((u, v, h), rot(Z, spin))

LX, LZ, HY = 2.05, 1.35, .090                                 # half length, half width, half height of the tray
DOWN, UP = fr((0, -HY, 0), X, Z, -Y), fr((0, HY, 0), X, -Z, Y); EDGE = dict(front=fr((0, 0, LZ), X, Y, Z), back=fr((0, 0, -LZ), -X, Y, -Z), right=fr((LX, 0, 0), -Z, Y, X), left=fr((-LX, 0, 0), Z, Y, -X))

# ---- plates and lids
def skin(border, P, t=.0024, r=.014, d=.0045, amp=.0009, spread=.011, wave=.0010, mesh=.072):
    """thin sheet screwed down at P: it dents at every screw and bulges between them, which is what raking light shows on all real sheet metal -> part, height function"""
    B, N = outline(border, r, 4)[:2]; L = np.linalg.norm(np.roll(B, -1, 0) - B, axis=1); q, m = [], []
    for i in range(len(B)): k = max(1, int(np.ceil(L[i] / .035))); f = np.arange(k)[:, None] / k; j = (i + 1) % len(B); q.append(B[i] + (B[j] - B[i]) * f); m.append(unit(N[i] + (N[j] - N[i]) * f))
    B, N = np.concatenate(q), np.concatenate(m); P = np.asarray(P, float)[:, :2]; w = [(rng.uniform(0, 6.28), 6.28 / rng.uniform(.16, .60), rng.uniform(0, 6.28), rng.uniform(.4, 1)) for _ in range(6)]
    def edge(p): v = np.roll(B, -1, 0) - B; e = p[:, None] - B[None]; s = np.clip((e * v).sum(-1) / np.maximum((v * v).sum(-1), 1e-12), 0, 1); return np.linalg.norm(e - v * s[..., None], axis=-1).min(1)
    def h(p): e = np.minimum(edge(p) / .10, 1); D = ((p[:, None] - P[None]) ** 2).sum(-1); return t + wave * e * sum(a * np.sin((p[:, 0] * np.cos(o) + p[:, 1] * np.sin(o)) * k + f) for f, k, o, a in w) / 2 - amp * np.exp(-D / (2 * spread ** 2)).sum(1)
    I = B - N * .0014; lo, hi = B.min(0), B.max(0); gx, gy = np.meshgrid(np.arange(lo[0], hi[0], mesh), np.arange(lo[1], hi[1], mesh * .87)); gx = gx + (np.arange(len(gx)) % 2)[:, None] * mesh / 2; G = np.c_[gx.ravel(), gy.ravel()] + rng.normal(0, mesh * .08, (gx.size, 2)); R = np.concatenate([P + pol(ra, 45 * k + a0)[:2] for ra, a0 in ((d * .62, 0), (.0105, 22), (.021, 0)) for k in range(8)])
    inside = lambda p, e: (((B[:, 1] > p[:, None, 1]) != (np.roll(B[:, 1], -1) > p[:, None, 1])) & (p[:, None, 0] < (np.roll(B[:, 0], -1) - B[:, 0]) * (p[:, None, 1] - B[:, 1]) / (np.roll(B[:, 1], -1) - B[:, 1] + 1e-15) + B[:, 0])).sum(1) % 2 == 1
    ok = lambda p, e: p[inside(p, e) & (edge(p) > e)]; G = ok(G, .030); G = G[np.sqrt(((G[:, None] - P[None]) ** 2).sum(-1)).min(1) > .034]; Q = np.concatenate([I, P, ok(R, .0045), G]); f = Delaunay(Q).simplices; f = f[inside(Q[f].mean(1), 0) & (edge(Q[f].mean(1)) > .0012)]; p, q = Q[f[:, 1]] - Q[f[:, 0]], Q[f[:, 2]] - Q[f[:, 0]]; f = np.where((p[:, 0] * q[:, 1] < p[:, 1] * q[:, 0])[:, None], f[:, ::-1], f)
    e = 1e-4; n = unit(np.c_[-(h(Q + (e, 0)) - h(Q - (e, 0))) / (2 * e), -(h(Q + (0, e)) - h(Q - (0, e))) / (2 * e), np.ones(len(Q))]); z = h(Q); top = Part(np.c_[Q, z], n, f, Q); k = len(B); zb = z[:k]; i = np.arange(k); j = (i + 1) % k; F = np.concatenate([np.stack([i, i + k, j + k], 1), np.stack([i, j + k, j], 1)])
    b = Part(np.r_[np.c_[I, zb], np.c_[B, zb - .0010]], np.r_[n[:k], unit(np.c_[N, np.full(k, .35)])], F, np.r_[I, B]); s = Part(np.r_[np.c_[B, zb - .0010], np.c_[B, 0 * zb - .0015]], np.r_[unit(np.c_[N, np.full(k, .35)]), np.c_[N, 0 * zb]], F, np.r_[B, B]); return join([top, b, s]), h
def lid(w, h, mat="panel", r=.016, pitch=.080, d=.0045, rim=.013, ribs=0, **k):
    """bolted cover of thin sheet, maybe with pressed stiffening beads"""
    g = Group(); P = np.array(loop([(-w / 2 + rim, -h / 2 + rim), (w / 2 - rim, -h / 2 + rim), (w / 2 - rim, h / 2 - rim), (-w / 2 + rim, h / 2 - rim)], pitch)); s, f = skin(rect(w, h), P, r=r, d=d, **k); g.put(s, mat); g.put(screws(np.c_[P, f(P) - .0002], d, washer=False, seg=8), "bolt")
    for i in range(ribs): y = (i + .5) / ribs * (h - .06) - (h - .06) / 2; g.put(prism(slot(w - .09, .016, 6), .0046, .0014, z=.0008).move(0, y, 0), mat)
    g.top = f; return g
def bracket(w, d, h, mat="alum"):
    """milled shelf on a wall: w along the wall (x), d outward (z), its top at y = 0; holes, a stiff rim, two gussets below, a foot plate with bolts"""
    g = Group(); t = .004; q = [(-w / 2, 0), (w / 2, 0), (w / 2 - .018, d), (-w / 2 + .018, d)]; k = max(2, int(w / .085)); H = [np.array([(x - a, .030), (x + a, .030), (x + a * .8, d - .026), (x - a * .8, d - .026)]) for a, x in [((w - .05) / k / 2 - .006, (i + .5) * (w - .05) / k - (w - .05) / 2) for i in range(k)]]
    K = fr((0, 0, 0), X, Z, -Y); g.put(prism(q, t, .0008, H, r=.008, hr=.010), mat, K); g.put(prism(q, .011, .0008, [np.array([(-w / 2 + .005, .0), (w / 2 - .005, .0), (w / 2 - .022, d - .005), (-w / 2 + .022, d - .005)])], r=.008, hr=.006), mat, K @ T((0, 0, .0002)))
    for s in (-1, 1): g.put(prism([(0, 0), (d * .86, 0), (.012, h), (0, h)], .005, .0008, [np.array([(.016, .012), (d * .50, .012), (.016, h * .62)])], r=.004, hr=.005).at(fr((s * (w / 2 - .030), -.002, 0), Z, -Y, X) @ T((0, 0, -.0025))), mat)
    g.put(prism(rect(w * .92, h + .030), .005, .0008, r=.006).move(0, -h / 2 + .012, 0), mat); g.put(hexbolt(.006, True, 8).at(many([(x, y, .005) for x in np.linspace(-w * .40, w * .40, 4) for y in (.014, -h + .010)])), "bolt"); return g
def pocketed(w, h, t, wall_=.006, floor=.002, nx=2, ny=2, r=.008, mat="casting"):
    """milled plate: floor with ribs between pockets"""
    g = Group().put(prism(rect(w, h), floor + .0002, .0002, r=r * 1.3), mat); a, b = (w - wall_ * (nx + 1)) / nx, (h - wall_ * (ny + 1)) / ny; H = [rect(a, b, -w / 2 + wall_ + a / 2 + i * (a + wall_), -h / 2 + wall_ + b / 2 + j * (b + wall_)) for i in range(nx) for j in range(ny)]; g.put(prism(rect(w, h), t - floor, .0006, H, r=r * 1.3, hr=min(r, a * .3, b * .3), z=floor), mat); return g
def finned(w, h, d, n, mat="blackp"):
    """power box with cooling fins"""
    g = Group().put(prism(rect(w, h), d * .45, .0012, r=.004), mat)
    for x in np.linspace(-w / 2 + .004, w / 2 - .004, n): g.put(prism(rect(.0026, h - .006, x, 0), d * .56, .0006, z=d * .44), mat)
    for x in (-1, 1):
        for y in (-1, 1): g.put(prism(rect(.020, .016), .0045, .0005, r=.003).move(x * (w / 2 - .016), y * (h / 2 + .007), 0), mat); g.put(hexbolt(.0045, True, 8).at(T((x * (w / 2 - .016), y * (h / 2 + .0085), .0045))), "bolt")
    return g
def cable(pts, r, n=1, mats=("wire2",), tie=.09, clip=0, M=None, curve_n=8, seg=6):
    """loom through points, all in the frame M; clip: a clamp every so many metres, screwed to the wall at z = 0 -> its path"""
    p = curve(np.asarray(pts, float), curve_n); g = bundle(p, r, n, tie=tie, rng=rng, mats=mats, seg=seg if n > 1 else 8)
    if clip:
        L = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]
        for s in np.arange(clip * .5, L[-1], clip): i = min(int(np.searchsorted(L, s)), len(p) - 2); d = unit(p[i + 1] - p[i]); q = p[i]; K = T((q[0], q[1], 0), frame(Z, np.cross(Z, d))); g.put(box(.026 + r, .010, .0014, .0004).move(.006, 0, .0007), "steel", K); g.put(lathe([(r + .0002, -.005), (r + .0014, -.005), (r + .0014, .005), (r + .0002, .005)], 14, r=.0002, n=1, closed=True).at(T((0, 0, q[2]), frame(Y, X))), "steel", K); g.put(dot(.0042, 8).move(r + .010, 0, .0012), "bolt", K)
    addg(g, M); return p
def branch(M, loom, p0, out, r=.0035, n=1, mats=("wire2",), tie=.11):
    """from a plug at p0 that looks along `out` to the nearest place of a loom: one easy bend that ends in the loom's direction"""
    p0, out = np.asarray(p0, float), unit(out); a = p0 + out * max(.018, 4 * r); i = int(np.argmin(np.linalg.norm(loom - (a + out * .05), axis=1))); i = min(max(i, 2), len(loom) - 3); t = unit(loom[i + 1] - loom[i - 1]); t = t if t @ (loom[i] - a) > 0 or i < 6 else -t; q = loom[i] + unit(np.cross(t, Z)) * rng.uniform(-.3, .3) * r; L = np.linalg.norm(q - a); f = np.linspace(0, 1, max(7, int(L / .016)))[:, None]
    B = a * (1 - f) ** 3 + 3 * (a + out * min(.55 * L, .16)) * f * (1 - f) ** 2 + 3 * (q - t * min(.60 * L, .20)) * f ** 2 * (1 - f) + q * f ** 3; B[:, 2] += L * .05 * np.sin(f[:, 0] * np.pi) * rng.uniform(-.2, 1); addg(bundle(np.r_[[p0 - out * .004], B, [q + t * .030]], r, n, tie=tie, rng=rng, mats=mats), M)
def device(M, K, g, plugs, loom, mats=(("wire2",), ("wire",), ("wire3",))):
    """put a box with plugs at K on the wall M and lead every plug to the loom"""
    addg(g, M @ K)
    for i, (p, r) in enumerate(plugs): branch(M, loom, (K @ np.r_[p, 1])[:3], (K @ np.r_[0, 1, 0, 0])[:3], min(max(r * .55, .0026), .0050), 1, mats[i % len(mats)])
def facing(x, y, loom): p = loom[np.argmin(np.linalg.norm(loom[:, :2] - (x, y), axis=1))][:2] - (x, y); return round((np.degrees(np.arctan2(p[1], p[0])) - 90) / 90) * 90.
def strip(M, u, v, l, w, mat="ktape", a=0.): add(prism(rect(l, w), .0004, .0001, z=0), mat, on(M, u, v, .0, a))
def heater(M, u, v, loom, a=0., w=.11, h=.06):
    """foil heater and its two wires"""
    K = on(T(), u, v, 0, a); add(prism(rect(w, h), .0005, .0001, r=.004, z=.0030), "ktape", M @ K); add(prism(rect(w * .16, h * .4), .0012, .0003, r=.002, z=.0033).move(w * .36, 0, 0), "wire3", M @ K)
    for s in (-1, 1): branch(M, loom, (K @ (w * .43, s * h * .1, .0046, 1))[:3], (K @ (1, s * .1, 0, 0))[:3], .0011, 1, ("wire",), 9)
def latch():
    """hold-down of a folded wing, now open: ears, pin, hook, spring, switch. Foot z = 0"""
    g = Group(); g.put(prism(rect(.080, .052), .005, .0008, r=.005), "alum"); g.put(screws([(a * .031, b * .018, .005) for a in (-1, 1) for b in (-1, 1)], .005), "bolt")
    for s in (-1, 1): g.put(prism([(-.014, 0), (.014, 0), (.009, .030), (0, .036), (-.009, .030)], .004, .0006, r=.003).at(fr((s * .013, 0, .0045), Y, Z, X) @ T((0, 0, -.002))), "alum")
    g.put(tube([(-.020, 0, .029), (.020, 0, .029)], .0035, 12), "steel"); hook = [(-.006, -.004), (.006, -.006), (.010, .030), (.022, .040), (.020, .047), (.004, .044), (-.004, .034)]; g.put(prism(hook, .010, .001, r=.0025).at(T((0, 0, .029)) @ fr((0, 0, 0), Y, Z, X) @ T((0, 0, -.005), rot(Z, -38))), "gold")
    a = np.linspace(0, 6 * 2 * np.pi, 72); g.put(tube(np.c_[np.linspace(.0155, .0215, 72) - .037 + .0, .0055 * np.cos(a), .029 + .0055 * np.sin(a)], .0008, 5), "steel"); g.put(box(.018, .012, .010, .0008).move(.026, .012, .010), "blackp"); return g

# ---- the tray
def tray():
    q = rrect(LX, LZ, .055, 6, (30, 20)); sec = [(-.030, -HY + .0012), (-.0016, -HY + .0012), (0, -HY + .0028), (0, -HY + .024), (-.006, -HY + .030), (-.006, HY - .030), (0, HY - .024), (0, HY - .0028), (-.0016, HY - .0012), (-.030, HY - .0012)]; d = np.roll(q, -1, 0) - np.roll(q, 1, 0); nn = unit(np.c_[d[:, 1], -d[:, 0]]); add(loft(np.array([[(p[0] + m[0] * o, y, -(p[1] + m[1] * o)) for p, m in zip(q, nn)] for o, y in sec])), "frame"); add(prism(q * [(LX - .007) / LX, (LZ - .007) / LZ], 2 * HY - .009, .001, z=-HY + .0045).at(fr((0, 0, 0), X, -Z, Y)), "frame")
    for k, (name, M) in enumerate(EDGE.items()):              # flange rivets, stiffeners, small lids, tape over the joints
        L = LX if k < 2 else LZ; w = L - .075; g = Group()
        for y in (-HY + .013, HY - .013): g.put(rivet(.0062, .30, 6, 1).at(many([(x, y, 0) for x in np.arange(-w, w + .001, .0415)])), "frame")
        for x in np.arange(-L + .24, L - .1, .345 if k < 2 else .39): g.put(box(.0045, 2 * HY - .058, .0052, .0008).move(x + rng.uniform(-.03, .03), 0, -.0030), "frame")
        for i, x in enumerate(np.arange(-L + .40, L - .2, .52)):
            if abs(x) > .75 or k > 1: g.add(lid(.15, .075, ("lidm", "lidw", "panel")[i % 3], .006, .05, .0032, .007, wave=.0004, amp=.0005, spread=.006, mesh=.03), T((x + rng.uniform(-.06, .06), rng.uniform(-.01, .01), -.0058)))
        addg(g, M)
        for x in rng.uniform(-w, w, 9 if k < 2 else 5): strip(M @ T((0, 0, .0001)), x, rng.choice([-1, 1]) * (HY - .0115), rng.uniform(.04, .16), .0185, rng.choice(["silver", "ktape", "silver"]))

def belly():
    """six bays of mirror film in a thin frame; some hold the stepped octagon of a phased array, one an open slot with the flat gateway antenna"""
    bx, bz = 1.985, .866; X_, Z_ = (-1.010, 1.010), (-.884, 0, .884); H = [rect(bx, bz, x, z) for x in X_ for z in Z_]; add(prism(rect(2 * LX - .062, 2 * LZ - .062), .0050, .0008, H, r=.03, hr=.006, z=-.0012), "frame", DOWN); P = [(x, z, .0038) for z in (-1.312, -.442, .442, 1.312) for x in np.arange(-1.95, 1.96, .130)] + [(x, z, .0038) for x in (-2.010, 0, 2.010) for z in np.arange(-1.23, 1.24, .123)]; add(flush(P, .0056), "bolt", DOWN)
    e = .0104; R = 29 * e; q = []                             # outline of an array in steps of four elements, like the tiles it's built from
    for (a, b), s in zip(((0, 13), (13, 17), (17, 21), (21, 25), (25, 29)), (29, 25, 21, 17, 13)): q += [(s, a), (s, b)]
    q = np.array(q, float); q = np.concatenate([q[1:], (q * [-1, 1])[::-1], (q * [-1, -1])[1:], (q * [1, -1])[::-1]]); O = np.array([p for i, p in enumerate(q) if np.hypot(*(p - q[i - 1])) > 1e-6]) * e; A = {(-1, 1): [(-.47, 0), (.50, 0)], (-1, 0): [(-.47, 0)], (1, 1): [(.40, 0)]}
    for x in X_:
        for j, z in enumerate(Z_):
            key = (int(np.sign(x)), j - 1); arr = A.get(key, []); M = DOWN @ T((x, z, 0))
            for a, b, d_, e_ in ([(-.9913, -.4318, -.62, .4318), (.03, -.4318, .9913, .4318)] if key == (1, -1) else [(-.9913, -.4318, .9913, .4318)]): p = prism(np.array([(a, b), (d_, b), (d_, e_), (a, e_)]), .0016, .0004, [O * 1.018 + uv for uv in arr], r=.004, z=-.0006); p.uv = p.pos[:, :2] / (.29, 1.0) + rng.uniform(0, 1, 2); add(p, "film", M)
            for u, v in arr: f = prism(O, .0050, .0003, z=-.0048); f.uv = f.pos[:, :2] / e; K = M @ T((u, v, 0)); add(f, "array", K); add(flush([(a * R, b * R, .0012) for a, b in ((.93, .93), (-.93, .93), (-.93, -.93), (.93, -.93), (.99, .70), (-.99, .70), (.99, -.70), (-.99, -.70), (.70, .99), (-.70, .99), (.70, -.99), (-.70, -.99))], .005), "bolt", K)
    M = DOWN @ T((X_[1], Z_[0], 0)); add(prism(rect(.645, .862), .0010, .0002, z=-.0040).move(-.297, 0, 0), "dark", M); g = Group(); g.put(prism(rect(.44, .80), .030, .002, r=.012).move(-.205, 0, .022), "lidw"); K = T((-.205, 0, .052)); g.add(lid(.415, .775, "panel", .012, .09, .0035, .012), K)
    for y in (-.415, .415): g.put(box(.50, .016, .020, .002).move(-.20, y, .012), "alum"); g.put(box(.060, .034, .018, .002).move(-.33, y * .975, .020), "gold"); g.put(box(.060, .034, .018, .002).move(-.08, y * .975, .020), "gold"); g.put(screws([(-.40 + .09 * k, y, .022) for k in range(5)], .0045), "bolt")
    addg(g, M); loom = cable([(-.50, -.41, .012), (-.462, -.25, .018), (-.470, 0, .014), (-.458, .22, .018), (-.50, .41, .012)], .007, 7, ("wire", "wire2", "wire3"), .06, M=M)
    for k, y in enumerate(np.linspace(-.34, .34, 5)): plugs = []; b = unit_box(.115, .052, .016, rng, 2, feet=False, mat=("box", "gold")[k % 2], cd=(.010, .013), plugs=plugs); device(M, T((-.565, y, -.0032), rot(Z, -90)), b, plugs, loom)

LIDS = []                                                     # x, y, w, h, height function of the deck's lids
def top(x, y):
    """height of the deck's surface over the lids' foot, or None beside them"""
    for a, b, w, h, f in LIDS:
        if abs(x - a) < w / 2 - .03 and abs(y - b) < h / 2 - .03: return float(f(np.array([[x - a, y - b]]))[0])
def deck():
    """the side toward the sky: lids, radiators, looms, boxes with their cables, stacking cups"""
    z = -.0012; U = UP @ T((0, 0, z)); TOP_ = z + .0024
    L = [(-1.53, .88, .92, .80, 3, "panel"), (-.55, .92, .96, .72, 0, "lidm"), (.46, .92, .96, .72, 2, "panel"), (1.50, .88, .92, .80, 0, "lidm"), (-1.60, 0, .78, .84, 0, "lidw"), (-.72, -.02, .86, .98, 4, "panel"), (.70, -.02, .92, .98, 0, "frame"), (1.62, 0, .74, .84, 3, "panel"), (-1.53, -.88, .92, .80, 0, "lidm"), (-.50, -.92, 1.04, .70, 2, "lidw"), (.56, -.92, .96, .70, 0, "panel"), (1.53, -.88, .86, .80, 2, "frame")]
    for x, y, w, h, r, m in L: g = lid(w, h, m, ribs=r, pitch=.092); LIDS.append((x, y, w, h, g.top)); addg(g, on(U, x, y))
    W = UP @ T((0, 0, TOP_)); a = cable([(-2.0, .46, .014), (-1.5, .465, .016), (-1.07, .45, .015), (-1.05, .10, .016), (-1.06, -.35, .014), (-.9, -.52, .016), (-.2, -.53, .015), (.2, -.50, .014)], .013, 9, ("wire2", "wire2", "wire", "wire3"), .13, .36, W); b = cable([(2.0, -.44, .014), (1.5, -.455, .016), (1.2, -.45, .015), (1.19, .1, .016), (1.18, .44, .014), (.6, .52, .016), (0, .515, .015), (-.02, .9, .014), (-.02, 1.28, .012)], .012, 8, ("wire2", "wire", "wire2", "wire3"), .13, .36, W)
    d = cable([(-.24, -.53, .012), (-.20, -.2, .013), (-.215, .2, .014), (-.24, .50, .012), (-.6, .53, .013), (-1.0, .52, .012)], .008, 5, ("wire", "wire3"), .10, .28, W); every = np.concatenate([a, b, d]); near = lambda x, y: min((a, b, d), key=lambda q: np.linalg.norm(q[:, :2] - (x, y), axis=1).min())
    for x, y, w, h, t, n, m in ((-.86, .24, .24, .17, .055, 5, "box"), (-.47, -.30, .20, .15, .045, 4, "gold"), (.58, -.30, .26, .16, .06, 6, "box"), (.98, -.20, .16, .12, .04, 3, "alum"), (-1.62, .24, .18, .13, .05, 4, "gold"), (.35, .72, .15, .11, .04, 3, "box"), (1.66, -.70, .20, .16, .05, 4, "alum"), (.95, .36, .13, .10, .035, 3, "gold"), (-1.38, -.68, .17, .12, .045, 4, "box"), (-.62, .74, .15, .11, .04, 3, "alum"), (1.55, .22, .19, .12, .05, 4, "box"), (-.30, -.72, .16, .12, .04, 3, "alum")):
        q = near(x, y); plugs = []; g = unit_box(w, h, t, rng, n, mat=m, plugs=plugs); device(W, on(T(), x, y, 0, facing(x, y, q)), g, plugs, q)
    for x, y, w, h, t, n in ((.46, 1.00, .26, .18, .05, 15), (-1.62, .92, .22, .20, .06, 13), (1.52, .98, .20, .16, .045, 12)): addg(finned(w, h, t, n), on(W, x, y, 0, 90 if x < 0 else 0)); q = near(x, y); [branch(W, q, (x + s * .05, y - h / 2 - .004 if y > .6 else y + h / 2, t * .22), (0, -1 if y > .6 else 1, 0), .0045, 1, ("wire2",)) for s in (-1, 1)]
    for x, y, w, h, nx, ny, m in ((.52, .10, .40, .30, 4, 3, "casting"), (.62, -.92, .50, .32, 4, 2, "box")): addg(pocketed(w, h, .014, .005, .002, nx, ny, .010, m), on(W, x, y)); add(screws([(x + s * (w / 2 - .0025), y + v * (h / 2 - .0025), .0138) for s in (-1, 0, 1) for v in (-1, 1)], .0028, washer=False), "bolt", W)
    for x, y in ((-1.93, 1.23), (1.93, 1.23), (-1.93, -1.23), (1.93, -1.23)): K = on(UP, x, y); add(lathe([(.0, .004), (.040, .004), (.046, .010), (.052, .052), (.060, .056), (.066, .052), (.062, .008), (.078, .004), (.080, -.002)][::-1], 44, r=[0, .002, .004, .003, .003, .003, .004, .004, 0]), "copper", K); add(screws([pol(.0715, 60 * k, .0045) for k in range(6)], .005), "bolt", K)      # cups on which the next satellite of the stack stood
    addg(pipe([(-.10, 1.30, .010), (-.10, .56, .010), (.17, .54, .010), (.17, -.50, .010), (.02, -.56, .010), (.02, -1.30, .010)], .0064, .03, 8), W); [addg(strap_clamp(.0064, .012, .0035), W @ T((x, y, .010), frame(Y, X))) for x, y in ((-.10, 1.1), (-.10, .75), (.17, .3), (.17, 0), (.17, -.3), (.02, -.8), (.02, -1.1))]
    for x, y in ((-.02, .19), (1.30, .56), (-1.24, .56), (.35, -.55)): add(prism(rect(.085, .085), .012, .003, r=.012), "lidw", on(W, x, y)); add(prism(rect(.050, .050), .002, .0006, r=.004, z=.012), "ceramic", on(W, x, y)); add(flush([(s * .036, v * .036, .012) for s in (-1, 1) for v in (-1, 1)], .0045), "bolt", on(W, x, y)); branch(W, near(x, y), (x, y + .042, .005), (0, 1, 0), .0020, 1, ("wire3",), 9)       # flat navigation antennas
    for x, y, s in ((-1.75, -.18, 0), (-1.45, -.22, 90), (-.72, -.80, 180), (-.30, -1.05, 90), (1.30, .80, 90), (-1.2, -.95, 0), (.88, .05, 90)): heater(U, x, y, near(x, y), s)
    for _ in range(60):                                       # tape, lying on the lids where they really are
        x, y, t = rng.uniform(-1.9, 1.9), rng.uniform(-1.2, 1.2), rng.uniform(.03, .09); z_ = [top(x + e * t, y + v * t) for e, v in ((0, 0), (.6, 0), (-.6, 0), (0, .6), (0, -.6))]
        if None not in z_ and np.linalg.norm(every[:, :2] - (x, y), axis=1).min() > .04: strip(U @ T((0, 0, min(z_) - .0001)), x, y, t, .0185, rng.choice(["ktape", "silver", "ktape"]), rng.choice([0, 90, 0, 90, 30]))
    for x, y, s in [(-1.06, .75, 0), (-.05, .97, 0), (.97, .92, 0), (-1.20, -.10, 0), (-.27, .06, 0), (1.20, -.18, 0), (-1.04, -.92, 0), (.05, -.90, 0), (1.07, -.90, 0), (-1.5, .455, 90), (1.6, .455, 90)]:      # braided earth straps across the gaps
        K = on(W, x, y + .13, 0, s); add(ribbon([(-.055, 0, .002), (-.040, 0, .002), (-.018, 0, .010), (.018, 0, .011), (.040, 0, .002), (.055, 0, .002)], Z, .012, .0014, .0006, rng, .008), "copper", K); add(screws([(-.048, 0, .003), (.048, 0, .003)], .004), "bolt", K)

# ---- laser terminal. z = line of sight, y up, x to the side; stands on y = 0
def laser(turn=0., tilt=0.):
    g = Group(); g.put(prism([(-.175, -.12), (.175, -.12), (.175, .10), (.13, .135), (-.13, .135), (-.175, .10)], .012, .0015, [circle(.055, 24), rect(.05, .10, -.125, -.03), rect(.05, .10, .125, -.03)], r=.018, hr=.010).at(T((0, .012, 0), frame(-Y, X))), "alum")
    for x, z in ((-.155, -.10), (.155, -.10), (-.155, .085), (.155, .085)): g.put(lathe([(.017, -.004), (.017, .020), (.010, .022), (0, .022)], 18, r=[0, .002, .001, 0]).at(T((x, .004, z), frame(Y, X))), "blackp"); g.put(hexbolt(.007).at(T((x, .026, z), frame(Y, X))), "bolt")
    A = T((0, .012, 0), frame(Y, X)); g.put(lathe([(0, -.0010), (.112, -.0010), (.112, .010), (.104, .012), (.104, .030), (.112, .032), (.112, .044), (.090, .047), (.074, .047), (.074, .058), (.0, .058)], 64, r=[0, 0] + [.0014] * 8 + [0]), "gold", A); g.put(screws([pol(.101, 30 * k, .0455) for k in range(12)], .004), "bolt", A); g.add(connector(.020), A @ T((-.100, -.034, .021), frame(unit((-1, -.34, 0)), Z)))
    Yk = T((0, .066, 0), rot(Y, turn)); g.put(prism(slot(.292, .150, 10), .010, .0015).at(T((0, .010, 0), frame(-Y, X))), "alum", Yk)
    for s in (-1, 1):                                         # fork: milled cheeks with pockets
        cheek = [(-.070, 0), (.070, 0), (.052, .085), (.050, .135), (.030, .165), (-.030, .165), (-.050, .135), (-.052, .085)]; K = Yk @ fr((s * .133, .004, 0), Z * -s, Y, X * s); g.put(prism(cheek, .012, .0014, [[(-.040, .020), (.040, .020), (.030, .070), (-.030, .070)]], r=.012, hr=.008), "alum", K); g.put(lathe([(.044, .010), (.044, .026), (.038, .030), (.016, .030), (.014, .024), (0, .024)], 40, r=[0, .002, .002, .001, .001, 0]), "anod", K @ T((0, .118, 0))); g.put(flush([(*pol(.034, 45 * k)[:2] + np.array([0, .118]), .0300) for k in range(8)], .0056), "bolt", K); g.put(screws([(x, .012, .012) for x in (-.05, 0, .05)], .0045), "bolt", K)
    H = Yk @ T((0, .122, 0), rot(X, -tilt)); g.put(prism(rrect(.112, .096, .016, 4, (3, 3)), .200, .003, z=-.120), "blackp", H)      # telescope box with ribs
    for z in np.linspace(-.105, .045, 6): g.put(prism(rrect(.1165, .1005, .017, 4, (3, 3)), .0045, .0009, [rrect(.105, .09, .012, 4, (3, 3))], z=z), "blackp", H)
    g.put(prism(rrect(.080, .080, .014, 5, (3, 3)), .018, .0016, [circle(.0595, 48)], z=.078), "anod", H); g.put(lathe([(.0595, .070), (.0595, .092), (.0625, .0965), (.0665, .0965), (.0680, .0955)][::-1], 72, r=.0006, n=1), "alum", H); g.put(lathe([(.056, .062), (.056, .084), (.0595, .084)][::-1], 64), "dark", H); g.put(lathe([(.0560, .078), (.040, .0815), (.020, .0833), (0, .0838)], 56, smooth=80), "lens", H); g.put(lathe([(.0560, .0765), (0, .0765)], 48), "coat", H); g.put(screws([(a * .067, b * .067, .096) for a in (-1, 1) for b in (-1, 1)], .006), "bolt", H); g.put(flush([pol(.0725, 30 * k + 15, .0960) for k in range(12) if k % 3 != 1], .0032), "bolt", H)
    o, i = slot(.300, .150, 14), slot(.126, .042, 10); Q = H @ T((-.010, .1005, -.030), frame(Y, X)); g.put(prism(o, .0030, .0008), "lidw", Q); g.put(prism(o, .0090, .0010, [slot(.288, .138, 14)]), "lidw", Q); g.put(prism(slot(.138, .054, 10), .0085, .0010, [i]), "lidw", Q); g.put(prism(i, .0034, .0002), "dark", Q)      # oval lid with spokes on top
    for a, b in ((-.105, .045), (-.045, .062), (.045, .062), (.105, .045)):
        for s in (-1, 1): p, q = np.array([a * .52, s * .024]), np.array([a * 1.18, s * b * 1.12]); d = q - p; g.put(box(np.hypot(*d) * .98, .0034, .0062, .0008).at(T((*(p + q) / 2, .0055), rot(Z, np.degrees(np.arctan2(d[1], d[0]))))), "lidw", Q)
    g.put(flush([(x, s * .0715, .0092) for x in (-.07, 0, .07) for s in (-1, 1)], .0050), "bolt", Q); g.add(unit_box(.12, .09, .032, rng, 3, mat="gold", cd=(.012, .017)), H @ T((0, -.020, -.120), rot(Y, 180)))
    for k, (r_, m) in enumerate(((.0062, "wire2"), (.0048, "wire2"), (.0040, "wire"), (.0034, "wire3"))): a = (-1) ** k; g.add(bundle(curve([(a * .125, .03, -.09 + .02 * k), (a * (.17 + .01 * k), .055, -.06), (a * (.178 + .012 * k), .13 + .02 * k, -.045 - .02 * k), (a * .13, .205, -.095), (a * .055, .175, -.150)], 8), r_, 1, rng=rng, mats=(m,)))
    return g
def tracker():
    """star tracker: tube with a rounded flange on a milled bracket. z = line of sight, foot on y = 0. Its plugs are behind it"""
    g = Group(); K = T((0, .085, 0)); g.put(lathe([(0, -.075), (.040, -.075), (.040, -.035), (.044, -.030), (.044, .020), (.050, .034), (.062, .082), (.066, .110)], 72, r=[0, .002, .003, .003, .006, .006, .01, 0], n=2), "lidw", K); g.put(lathe([(.064, .108), (.066, .110), (.082, .116), (.0835, .122), (.080, .128), (.050, .1285), (.0385, .126), (.0375, .120), (.044, .085), (.034, .030), (.034, .012), (0, .012)], 72, r=[0, .001, .003, .002, .003, .002, .002, .002, .003, .002, .001, 0], n=2), "blackp", K); g.put(lathe([(.034, .014), (.022, .018), (0, .0195)], 40, smooth=80), "lens", K); g.put(lathe([(.0335, .0128), (0, .0128)], 32), "coat", K)
    for z in (.045, .068, .090): r = np.interp(z, [.03, .085], [.034, .044]); g.put(lathe([(r - .006, z), (r + .001, z - .0008), (r + .001, z + .0008)], 48, closed=True, smooth=0), "dark", K)
    g.put(box(.105, .095, .050, .003, .008).move(0, 0, -.085), "gold", K); g.put(screws([(a * .044, b * .039, -.0600) for a in (-1, 1) for b in (-1, 1)], .004), "bolt", K); g.add(connector(.020), K @ T((0, -.012, -.110), rot(X, 180))); g.add(connector(.013), K @ T((.030, .020, -.110), rot(X, 180)))
    B = T((0, .010, 0), frame(-Y, X)); g.put(prism([(-.150, -.090), (.060, -.105), (.085, -.060), (.080, .075), (-.030, .100), (-.150, .060)], .010, .0016, [[(-.130, -.066), (-.080, -.070), (-.075, .030), (-.125, .036)], [(.020, .040), (.055, .034), (.055, .060), (.015, .068)]], r=.016, hr=.010), "alum", B); F = ((-.140, -.078), (-.135, .050), (.062, -.086), (.066, .060)); [g.put(lathe([(.015, -.002), (.015, .012), (.0085, .013), (0, .0125)], 20, r=[0, .0014, .001, 0]), "alum", T((x, .008, -y), frame(Y, X))) for x, y in F]; g.put(hexbolt(.006).at(np.array([T((x, .020, -y), frame(Y, X)) for x, y in F])), "bolt")
    for s in (-1, 1): g.put(prism([(-.045, 0), (.045, 0), (.030, .070), (-.030, .070)], .008, .001, r=.004).at(fr((s * .046, .006, -.050), Z, Y, -X)), "alum")
    return g
def wheel(r=.098, h=.110):
    g = Group().put(lathe([(0, 0), (r * .93, 0), (r, .008), (r, h - .016), (r * .93, h - .004), (r * .60, h), (r * .58, h + .006), (.0, h + .006)], 72, r=[0, .004, .004, .012, .006, .002, .002, 0]), "casting"); g.put(lathe([(r + .0005, .030), (r + .0012, .031), (r + .0012, .062), (r + .0005, .063)], 72, smooth=60), "blackp"); g.put(flush([pol(r * .80, 40 * k + 10, h - .0018) for k in range(9)], .006), "bolt"); g.put(lathe([(r - .010, -.002), (r + .012, -.002), (r + .012, .006), (r - .002, .007)], 72, r=[0, .001, .001, 0]), "casting"); g.put(screws([pol(r + .006, 60 * k, .0062) for k in range(6)], .0036, washer=False), "bolt"); g.add(connector(.024), T((r * .985, 0, h * .42), frame(X, Z)))
    g.put(prism(rect(.036, .020), .0006, .0002, r=.002).at(T((0, 0, h + .0058))), "lidm"); return g

# ---- small dish with its two-axis gimbal
def dish(R=.245, f=.26):
    """z = where it looks; the hub is at the origin, ribs behind"""
    g = Group(); z = lambda r: r * r / (4 * f); q = np.linspace(0, R, 13); t = .0024; p = [(r, z(r)) for r in q]; g.put(lathe(np.r_[[(r, z(r) - t) for r in q], [(R + .001, z(R) - .016), (R + .0065, z(R) - .016), (R + .0065, z(R) + .003), (R + .004, z(R) + .0045), (R, z(R) + .003)], p[::-1][1:]], 72, smooth=24), "dish")
    for k in range(6): rr = np.linspace(.030, R - .002, 9); lo = [(r, z(r) - t + .0006) for r in rr]; hi = [(r, z(r) - t - .030 * (1 - (r / R) ** 2.2) - .008) for r in rr[::-1]]; g.put(prism(np.array(lo + hi), .0032, .0006, z=-.0016).at(T((0, 0, 0), rot(Z, 60 * k + 30)) @ fr((0, 0, 0), X, Z, -Y)), "dish")
    g.put(lathe([(0, -.052), (.030, -.052), (.036, -.046), (.036, -.004)], 40, r=[0, .003, .003, 0]), "gold"); g.put(screws([pol(.024, 60 * k) for k in range(6)], .0036).at(T((0, 0, -.052), rot(X, 180))), "bolt"); g.add(connector(.014), T((.034, 0, -.028), frame(X, Z)))
    for k in range(8): a = 45 * k + 12; g.put(box(.013, .026, .012, .0012), "alum", T(pol(R + .0085, a, z(R) - .006), rot(Z, a))); g.put(dot(.0040), "bolt", T(pol(R + .0145, a, z(R) - .006), frame(pol(1, a), Z)))
    g.put(lathe([(.030, -.002), (.030, .010), (.022, .014), (.019, .070), (.023, .078), (.023, .084), (.018, .084), (.015, .070), (0, .066)], 40, r=[0] + [.001] * 7 + [0]), "casting"); s = .165; g.put(lathe([(0, s + .014), (.012, s + .014), (.034, s + .006), (.036, s), (.034, s - .002), (.016, s - .012), (0, s - .018)][::-1], 48, r=[0, .004, .001, .001, .002, .003, 0]), "alum")
    for k in range(3): a = 120 * k + 90; g.put(tube([pol(.036, a, .004), pol(.034, a, s + .001)], .0026, 8), "strut")
    return g
def gimbal(M, sx, az, el, loom):
    """arm from the tank to a drum, a fork of cut-out plates that carries the dish. M: wall, z = out"""
    g = Group(); L = .40; K = T((sx * .16, 0, .085), frame(X * sx, Y)); g.put(prism([(-.055, -.048), (.055, -.048), (.055, .048), (-.055, .048)], L, .003, r=.012), "frame", K); g.put(prism(rect(.15, .125), .012, .0016, r=.012), "alum", K); g.put(screws([(a * .062, b * .050, .012) for a in (-1, 0, 1) for b in (-1, 1)], .006), "bolt", K); g.put(prism(rect(.150, .115), .010, .0016, r=.012, z=L - .008), "alum", K)
    for s in (-1, 1): g.put(prism([(0, 0), (.085, 0), (0, .040)], .004, .0008, z=-.002), "frame", K @ fr((0, s * .046, .010), Z, Y * s, np.cross(Z, Y * s))); [g.put(prism([(0, 0), (.070, 0), (0, .030)], .0035, .0007), "frame", K @ fr((x, s * .047, L - .004), -Z, Y * s, np.cross(-Z, Y * s))) for x in (-.040, 0, .040)]
    for x in (-.02, .02): g.put(prism(slot(.12, .012, 6), .003, .0008, z=-.0008).at(K @ fr((x, .0478, L * .5), Z, X, Y)), "frame")      # pressed beads on the arm
    D = T((sx * (.16 + L + .060), 0, .085), frame(Y, X)); g.put(lathe([(0, -.075), (.070, -.075), (.082, -.068), (.082, -.030), (.074, -.026), (.074, .030), (.084, .034), (.084, .060), (.076, .070), (.055, .070), (.052, .050), (0, .050)], 52, r=[0] + [.003] * 10 + [0]), "gold", D); g.put(flush([pol(.0655, 30 * k, .0700) for k in range(12)], .0066), "bolt", D); g.put(box(.060, .120, .100, .003, .008).move(-sx * .062, 0, -.004), "alum", D); g.put(lathe([(.0835, -.030), (.0850, -.031), (.0850, -.058), (.0835, -.059)][::-1], 64), "blackp", D)
    F = D @ T((0, 0, -.092), rot(Z, az)); g.put(lathe([(0, -.014), (.060, -.014), (.060, .006), (.050, .018), (0, .018)], 48, r=[0, .002, .003, .003, 0]), "anod", F); w = .285; g.put(prism(slot(2 * w + .05, .060, 10), .012, .0014, [rect(.11, .026, x, 0) for x in (-.17, .17)], hr=.008, z=-.026), "alum", F)      # yoke and two legs down to the dish's axis
    for s in (-1, 1):
        leg = [(-.028, 0), (.028, 0), (.019, .210), (.016, .240), (-.016, .240), (-.019, .210)]; Q = F @ fr((s * w, 0, -.020), Y, -Z, np.cross(Y, -Z)) @ T((0, 0, -.0045)); g.put(prism(leg, .009, .0012, [[(-.018, .020), (.018, .020), (.0165, .062), (-.0165, .062)], [(-.0160, .078), (.0160, .078), (.0145, .118), (-.0145, .118)], [(-.0140, .134), (.0140, .134), (.0125, .172), (-.0125, .172)]], r=.006, hr=.004), "alum", Q); g.put(lathe([(0, -.016), (.021, -.016), (.021, .016), (.012, .020), (0, .020)], 28, r=[0, .002, .002, .001, 0]), "gold", F @ T((s * (w - .004), 0, -.250), frame(X * s, Y))); g.put(box(.030, .040, .012, .0014).move(s * (w - .010), 0, -.030), "alum", F); g.put(screws([(s * (w - .012), y, -.036) for y in (-.012, .012)], .004).at(np.eye(4)), "bolt", F @ np.diag([1., 1, 1, 1]))
    P = F @ T((0, 0, -.250), rot(X, 180 + el)); g.add(dish(), P @ T((0, 0, -.060))); [g.put(box(.030, .034, .014, .0014).move(s * (w - .0225), 0, -.009), "alum", P) for s in (-1, 1)]; at = lambda K_, *p: (K_ @ np.r_[p, 1])[:3]
    g.add(bundle(curve([at(F, .03, .045, -.004), at(F, .10, .040, -.040), at(F, w - .05, .036, -.040), at(F, w + .016, .030, -.060), at(F, w + .018, .0, -.150), at(F, w + .024, -.010, -.225), at(P, w - .02, -.05, .012), at(P, .20, -.06, -.080), at(P, .10, -.02, -.110), at(P, .060, .0, -.088)], 8), .0042, 2, rng=rng, tie=.05, mats=("wire2", "wire")))      # coax down one leg to the feed
    a, b = np.array([sx * .20, .058, .10]), at(D, 0, 0, .072); g.add(bundle(curve([a, a + (sx * .12, .012, .004), a + (sx * .26, .008, -.006), b + (-sx * .06, .022, .01), b + (0, .024, 0), b + (sx * .05, .004, .03), b + (sx * .085, -.06, .035), at(F, sx * .04, .045, .0)], 8), .0085, 7, rng=rng, tie=.06, mats=("wire2", "wire2", "wire"))); addg(g, M); branch(M, loom, a + (sx * .03, 0, -.004), (-sx, .1, -.6), .0070, 5, ("wire2", "wire", "wire2"))

def thruster(loom):
    M = on(EDGE["front"], 0, -.010); g = Group(); r = .142      # tank, half sunk into the tray, in a crumpled wrap, with a rolled end ring
    g.put(lathe([(r - .02, -.02), (r, -.012), (r, .270), (r + .004, .276), (r + .004, .286), (r, .292), (r + .013, .300), (r + .016, .312), (r + .013, .336), (r - .002, .346), (r - .022, .344), (r - .030, .336), (r - .060, .358), (r - .100, .372), (.030, .378), (.030, .398), (.022, .402), (.022, .420), (0, .420)], 96, r=[0, .002, .002, .001, .001, .002, .004, .004, .006, .004, .004, .003, .01, .01, .003, .002, .001, .002, 0], n=2), "lidm")
    g.put(wrap([(0, 0, .004), (0, 0, .272)], .1432, rng, 13, .10, .010, .0016, (1., 1.), .06), "silver"); [g.put(lathe([(.1440, z), (.1462, z + .0004), (.1462, z + .0186), (.1440, z + .019)], 80, smooth=60), "ktape") for z in (.012, .250)]
    g.put(join([dot(.0046).at(T(pol(r + .0155, 15 * k, .318), frame(pol(1, 15 * k), Z))) for k in range(24)]), "bolt"); g.put(nut(.022, .030).at(T((0, 0, .415))), "fitting"); g.add(pipe([(0, 0, .440), (0, .035, .470), (.09, .045, .470), (.13, -.03, .455), (.10, -.10, .50)], .0064, .018, 10))
    for s in (-1, 1): g.put(prism([(-.060, 0), (.060, 0), (.050, .150), (-.050, .150)], .0060, .0012, r=.01).at(fr((s * (r + .016), 0, .055), Y, Z, X) @ T((0, 0, -.003))), "alum"); g.put(screws([(s * .006, y, z_) for y in (-.04, .04) for z_ in (0, .10)], .005).at(fr((s * (r + .0185), 0, .075), Y * s, Z, X * s) @ fr((0, 0, 0), Y, Z, X)) if False else hexbolt(.006).at(np.array([T((s * (r + .019), y, z_), frame(X * s, Z)) for y in (-.040, .040) for z_ in (.075, .175)])), "bolt")
    P = T((0, -.075, .560)); q = rrect(.215, .165, .045, 7, (6, 5)); o = np.array([0, -.018]); i = o + .079 * unit(q - o)       # shield plate with the thruster in it: rings of points, so that the dust can fade outward
    f = np.array([0, .10, .28, .55, 1.]); rows = [np.c_[i + (q - .0010 * unit(q) - i) * a, np.full(len(q), .0045)] for a in f] + [np.c_[q, np.full(len(q), .0035)], np.c_[q, np.full(len(q), .0008)]] + [np.c_[i + (q - .0010 * unit(q) - i) * a, np.zeros(len(q))] for a in f[::-1]]; soot = np.r_[.85, .62, .34, .12, 0, 0, 0, 0, .05, .1, .1, .1]
    for a, b in ((0, 5), (4, 7), (6, 12)): R_ = np.array(rows[a:b]); uv = np.zeros((*R_.shape[:2], 2)); uv[..., 0] = soot[a:b, None]; uv = np.concatenate([uv, uv[:, :1]], 1); g.put(loft(R_, flip=True, uv=uv), "shield", P)
    g.put(hexbolt(.0055).at(many([(x, y, .0045) for x in (-.185, .185) for y in (-.125, 0, .125)] + [(x, y, .0045) for x in (-.07, .07) for y in (-.145, .145)])), "bolt", P)
    for s in (-1, 1):                                         # V of flat bars, creased, from the tray to the plate
        for y in (.060, -.150): a, b = np.array([s * .235, y * .35, .002]), np.array([s * .150, -.075 + (y + .045) * .75, .556]); d = unit(b - a); m = unit(X * s - d * (d @ X) * s); g.put(prism([(0, -.019), (np.linalg.norm(b - a), -.014), (np.linalg.norm(b - a), .014), (0, .019)], .0045, .0009, r=.003).at(fr(a, d, np.cross(m, d), m)), "alum"); [g.put(hexbolt(.006).at(T(a + d * t + m * .0045, frame(m, d))), "bolt") for t in (.020, np.linalg.norm(b - a) - .020)]; g.put(box(.050, .046, .010, .0014).at(T(a + (0, 0, -.001))), "alum")
    Q = P @ T((0, -.018, 0)); g.put(lathe([(.045, -.060), (.082, -.060), (.082, -.002), (.0785, .000), (.0785, .038), (.0760, .043), (.0560, .043), (.0560, .040)], 96, r=[0, .002, .001, .0005, .003, .002, .0006, 0]), "graphite", Q); g.put(lathe([(.0560, .0405), (.0530, .0425), (.0520, .0405), (.0520, -.010), (.0360, -.010), (.0360, .0405), (.0350, .0425), (.0320, .0405)], 96, r=[0, .0008, .0008, .002, .002, .0008, .0008, 0]), "ceramic", Q); g.put(lathe([(.0320, .0400), (.0300, .0435), (.0150, .0435), (.0135, .0410), (.0135, .0160)], 72, r=[0, .001, .001, .0006, 0]), "graphite", Q)
    g.put(lathe([(.0140, .018), (.0125, .022), (.0110, .0235), (.0110, .0480), (.0095, .0500), (.0030, .0500), (.0022, .0460), (0, .0460)], 40, r=[0, .0005, .0008, .001, .001, .0006, .0004, 0]), "steel", Q); g.put(join([knob(circle(.0024, 12), .0002, .00005).at(T(pol(.0440, 30 * k, -.0099))) for k in range(12)]), "dark", Q); g.put(flush([pol(.0670, 45 * k + 22, .0431) for k in range(8)], .0086), "bolt", Q); g.put(flush([pol(.0225, 90 * k + 45, .0436) for k in range(4)], .0062), "bolt", Q)
    g.put(lathe([(.040, -.062), (.060, -.066), (.060, -.090), (.030, -.100), (0, -.100)][::-1], 48, r=[0, .003, .003, .002, 0]), "gold", Q); addg(g, M)
    addg(bundle(curve([(-.035, -.09, .468), (-.07, -.05, .44), (-.10, .03, .40), (-.170, .066, .30), (-.186, .05, .15), (-.21, .035, .01)], 8), .0095, 5, rng=rng, tie=.05, mats=("wire", "wire2", "wire2")), M); addg(bundle(curve([(.03, -.09, .468), (.08, -.02, .43), (.12, .05, .36), (.174, .064, .25), (.186, .045, .10), (.22, .040, .01)], 8), .0060, 3, rng=rng, tie=.05, mats=("wire3", "wire")), M)
    gimbal(M, 1, 24, 28, loom[1] + (0, .010, 0)); gimbal(M, -1, -16, -22, loom[0] + (0, .010, 0))

def edges():
    """what hangs on the rim of the tray: lasers, trackers, wheels, dishes at the back, side plates; a loom runs behind all of it"""
    F, B = EDGE["front"], EDGE["back"]; mm = ("wire2", "wire", "wire2", "wire3"); run = lambda M, a, b: cable([(a + (b - a) * t, y, z) for t, y, z in ((0, .030, .013), (.25, .022, .015), (.5, .030, .014), (.75, .020, .016), (1, .028, .012))], .0105, 7, mm, .12, .36, M); fl, frt, bl, br = run(F, -1.94, -.27), run(F, 1.94, .27), run(B, -1.94, -.27), run(B, 1.94, .27); thruster((fl, frt)); at = lambda K, *p: (K @ np.r_[p, 1])[:3]; to = lambda K, *p: (K @ np.r_[p, 0])[:3]
    for M, loom, x, turn, tilt in ((F, fl, -1.70, -14, 6), (F, frt, 1.70, 22, -9), (B, bl, -1.30, 38, 4)): K = T((x, -.085, .150)); addg(laser(turn, tilt), M @ K); addg(bracket(.31, .150, .046), M @ T((x, -.0855, .0005))); branch(M, loom, at(K, -.135, .033, .046), (-.6, .1, -.6), .0060, 3, ("wire2", "wire")); branch(M, loom, at(K, .10, .200, -.11), (.1, .1, -1), .0045, 1, ("wire2",))
    for M, loom, x, sp in ((F, fl, -1.245, -14), (F, frt, 1.255, 12), (B, br, 1.42, 10)): addg(bracket(.27, .245, .050), M @ T((x, -.0745, .0005))); K = T((x, -.073, .205), rot(Y, sp)); addg(tracker(), M @ K); [branch(M, loom, at(K, *p, -.143 if r > .003 else -.132), to(K, 0, .05, -1), r, 1, (m,)) for p, r, m in (((0, .073), .0042, "wire2"), ((.030, .105), .0028, "wire"))]
    for M, loom, x in ((F, fl, -1.00), (F, frt, 1.00), (B, br, 1.13), (B, bl, -.98)): addg(bracket(.25, .225, .050), M @ T((x, -.0605, .0005))); K = T((x, -.060, .125), frame(Y, X)); addg(wheel(), M @ K); branch(M, loom, at(K, .098 + .040, 0, .046), (1, .1, -.3), .0055, 3, ("wire2", "wire"))
    W = on(B, 0, -.010); g = Group(); g.put(lathe([(.11, -.02), (.130, -.01), (.130, .170), (.120, .185), (.040, .200), (.030, .220), (0, .220)], 72, r=[0, .003, .003, .01, .006, .003, 0]), "lidm"); g.put(wrap([(0, 0, .004), (0, 0, .135)], .1312, rng, 12, .08, .010, .0014, (1., 1.), .06), "silver"); g.put(join([dot(.0046).at(T(pol(.1305, 20 * k, .150), frame(pol(1, 20 * k), Z))) for k in range(18)]), "bolt"); g.put(nut(.018, .026).at(T((0, 0, .218))), "fitting"); g.add(pipe([(0, 0, .24), (0, .05, .27), (.10, .06, .25), (.17, .05, .12), (.17, .03, .0)], .0064, .02, 10)); addg(g, W); gimbal(W, 1, 38, -30, br + (0, .010, 0)); gimbal(W, -1, 12, 24, bl + (0, .010, 0))
    for name in ("right", "left"):                            # side plates: radiators on hinges, two on each side; latches of the folded wings
        M = EDGE[name]; loom = cable([(-1.22, .034, .012), (-.8, .026, .014), (-.36, .034, .012)], .008, 5, mm, .10, .30, M); loom2 = cable([(1.22, .034, .012), (.8, .026, .014), (.36, .034, .012)], .008, 5, mm, .10, .30, M)
        for u in (-1.12, -.52, .52, 1.12): K = T((u, .062, .0005)); addg(latch(), M @ K); branch(M, loom if u < 0 else loom2, at(K, .034, .012, .010), (1, -.4, 0), .0018, 1, ("wire",), 9)
        for u, w, d, tilt, lm in ((-.80, .90, .62, 4, loom), (.82, .84, .56, -3, loom2)):
            K = M @ T((u, -.050, .018), rot(X, 90 + tilt)); g = Group(); poly = [(-w / 2, 0), (w / 2, 0), (w / 2, -d * .82), (w / 2 - .11, -d), (-w / 2, -d)]; P = np.array([p[:2] for p in loop([(-w / 2 + .014, -.014), (w / 2 - .014, -.014), (w / 2 - .014, -d * .81), (w / 2 - .118, -d + .014), (-w / 2 + .014, -d + .014)], .055)]); g.put(prism(poly, .0085, .0012, r=.012, z=-.005), "lidw"); s, f = skin(poly[::-1], P, .0022, .012, .0045); g.put(s, "lidw", T((0, 0, .0034))); g.put(rivet(.0060, .28, 8, 1).at(many(np.c_[P, f(P) + .0032])), "bolt")
            for x in (-w * .36, 0, w * .36): g.put(box(.055, .050, .004, .0008).move(x, -.022, -.007), "alum"); g.put(tube([(x - .030, .006, -.004), (x + .030, .006, -.004)], .0065, 14), "steel"); g.put(screws([(x + a, .028, .009) for a in (-.016, .016)], .0045).at(T((0, 0, 0), rot(X, 180))), "bolt"); g.put(box(.055, .012, .034, .001).move(x, .014, .006), "alum")
            addg(g, K); cable([(-w * .30, -.012, -.010), (-w * .32, -d * .3, -.013), (-w * .05, -d * .45, -.012), (w * .10, -d * .75, -.012)], .0042, 3, ("wire", "wire3"), .06, M=K)
    for x, y, z, l in ((1.70, .0, -1.42, .42), (-.62, .0, -1.40, .38)): add(tube(curve([(x, y, z), (x + .02, y - .02, z - l * .4), (x + .05, y - .07, z - l)], 10), np.linspace(.0024, .0010, 21), 7), "steel"); add(lathe([(.012, 0), (.012, .04), (.006, .055), (.003, .09)], 16, r=.001).at(place((x, y, z + .076), -Z)), "blackp")

# ---- the wings: rows of thin panels that unfolded like a road map, two booms of lattice, knees in the middle
ROW, COL, GAPX, N = 1.045, 2.010, .016, 12
def lattice(a, b, up, w=.075, h=.030, pitch=.080):
    """flat truss from a to b: two channels and a zigzag of bent strip"""
    a, b = np.asarray(a, float), np.asarray(b, float); L = np.linalg.norm(b - a); M = place(a, b - a, up); g = Group()
    for s in (-1, 1): g.put(prism([(-.0075, -h / 2), (.0075, -h / 2), (.0075, -h / 2 + .0016), (-.0059, -h / 2 + .0016), (-.0059, h / 2 - .0016), (.0075, h / 2 - .0016), (.0075, h / 2), (-.0075, h / 2)], L, .0004), "alum", M @ T((s * w / 2, 0, 0), rot(Z, 0 if s < 0 else 180)))
    n = int(L / pitch); z = np.linspace(.02, L - .02, n + 1)
    for k in range(n): p, q = np.array([w / 2 * (-1) ** k * 1.17, 0, z[k]]), np.array([-w / 2 * (-1) ** k * 1.17, 0, z[k + 1]]); g.put(box(np.linalg.norm(q - p), .009, .0030, .0005), "alum", M @ T((p + q) / 2 + (0, .004 * (-1) ** k, 0), frame(Y, q - p)))
    g.put(rivet(.0052, .3, 6, 1).at(np.array([M @ T((s * w / 2, sg * (h / 2), z_), frame(Y * sg, X)) for z_ in z[::2] for s in (-1, 1) for sg in (-1, 1)])), "steel"); return g
def wing(s):
    x0 = LX + 1.02; g = Group(); n0 = np.random.default_rng(40 + s); M = EDGE["right" if s > 0 else "left"]      # root: drive with a tube along the edge, two booms with knees
    g.put(lathe([(0, -.31), (.044, -.31), (.044, -.10), (.058, -.094), (.058, .094), (.044, .10), (.044, .31), (0, .31)], 48, r=[0] + [.002] * 6 + [0]), "gold", M @ T((0, .0, .095), frame(X, Y)))
    for u in (-.27, .27): g.put(prism([(-.05, -.07), (.05, -.07), (.05, .02), (.022, .085), (-.022, .085), (-.05, .02)], .014, .002, r=.012), "casting", M @ fr((u - .007, 0, .055), Y, Z, X)); g.put(box(.055, .13, .010, .0015).move(u, 0, .004), "casting", M); g.put(screws([(u + a, b, .009) for a in (-.018, .018) for b in (-.05, .05)], .006), "bolt", M)
    g.add(unit_box(.17, .11, .07, rng, 4, mat="box"), M @ T((-.02, .062, .095), frame(Y, X)))
    for z in (-.23, .23):
        a = np.array([s * (LX + .095), .0, z]); k = np.array([s * (LX + .56), -.125, z * 1.05]); b = np.array([s * (x0 + .03), -.020, z * 1.10]); g.add(lattice(a + unit(k - a) * .04, k - unit(k - a) * .025, Z)); g.add(lattice(k + unit(b - k) * .025, b - unit(b - k) * .02, Z))
        for p, r in ((k, .026), (b, .022), (a, .047)): g.put(lathe([(0, -.056), (r, -.056), (r, .056), (0, .056)], 32, r=[0, .002, .002, 0]), "casting", T(p)); g.put(hexbolt(.010).at(np.array([T(p + (0, 0, .056)), T(p - (0, 0, .056), rot(X, 180))])), "bolt")
        g.add(bundle(curve([a + (0, .03, .03), (a + k) / 2 + (0, .024, .03), k + (0, .045, .035), (b + k) / 2 + (0, .026, .03), b + (0, .02, .02)], 8), .0085, 7, rng=rng, tie=.08, mats=("wire", "wire2", "wire3")))
    g.put(prism(rect(.044, .036), 2 * COL + .06, .002, r=.004, z=-COL - .03).at(T((s * (x0 + .03), -.022, 0))), "alum"); addg(g); p = np.array([s * (x0 + .055), 0., 0.])      # beam along the first row
    for i in range(N):
        tilt = (.55 if i % 2 else -.55) * n0.uniform(.4, 1.2) + n0.normal(0, .16); u = rot(Z, tilt * s) @ (X * s); mid = p + u * (ROW / 2)
        for j in (-1, 1): uu = rot(Z, n0.normal(0, .12)) @ u; k = np.cross(uu, Z); k = k * np.sign(k[1]); solar(fr(mid + (0, 0, j * (COL / 2 + .013)), uu, np.cross(k, uu), k), i, j)
        q = p + u * (ROW + GAPX); g = Group()                 # hinges to the next row, flat loom across the gap
        if i < N - 1:
            for z in (-COL + .10, -COL * .5, -.10, .10, COL * .5, COL - .10): e = p + u * (ROW + GAPX / 2) + (0, -.004, z); g.put(tube([e - (0, 0, .034), e + (0, 0, .034)], .0062, 8), "steel"); [g.put(box(.034, .008, .022, .0010).at(T(e + u * d * .019 + (0, -.002, d * .018), frame(Z, u))), "alum") for d in (-1, 1)]
            g.put(box(.060, .0020, .036, .0004).at(T(p + u * (ROW + GAPX / 2) + (0, .0024, .0), frame(Z, u))), "wire3")
        addg(g); p = q
    for z in (-.5, .5): add(tube([p + (0, -.004, z) - u * .03, p + (s * .42, .012, z * 1.03)], np.array([.0022, .0011]), 6), "steel")
def solar(K, i, j):
    """one panel: thin core with a frame, cells in front, hat profiles and wires behind"""
    a, b, t = ROW, COL, .011; e = prism(rect(a, b), t, .0010, r=.006, z=-t); e.uv = np.c_[e.pos[:, 1] / .1812 + .5, e.pos[:, 0] / .0923 + .5]; add(e, "wingback", K); cu, cv = 11 * .0923, 11 * .1812; e = prism(rect(cu, cv), .0009, .0003, z=-.0003); e.uv = np.c_[(e.pos[:, 1] + cv / 2) / .1812, (e.pos[:, 0] + cu / 2) / .0923]; add(e, "cells", K)
    for s in (-1, 1): add(prism(rect(a - .008, .0036, 0, s * (b / 2 - .0030)), .0030, .0008, z=-.0006), "wingback", K); add(prism(rect(.0036, b - .02, s * (a / 2 - .0030), 0), .0024, .0007, z=-.0006), "wingback", K)
    B = K @ T((0, 0, -t), rot(X, 180)); hat = prism([(-.024, 0), (-.010, 0), (-.007, .011), (.007, .011), (.010, 0), (.024, 0), (.024, .0014), (.011, .0014), (.008, .0124), (-.008, .0124), (-.011, .0014), (-.024, .0014)], b - .10, .0003, z=-(b - .10) / 2)
    for x in (-.30, .30): add(hat.at(fr((x, 0, 0), X, Z, -Y)), "wingback", B)
    if i < 2: add(rivet(.005, .28, 6, 1).at(many([(x + d, y, .0014) for x in (-.30, .30) for d in (-.0175, .0175) for y in np.linspace(-b / 2 + .08, b / 2 - .08, 16)])), "bolt", B)
    for y in (-.62, -.02, .60): add(prism(rect(.090, .050), .012, .0016, r=.006, n=1).move(.02, y, 0), "blackp", B); add(ribbon([(.02, y - .30, 0), (.02, y - .026, 0)], Z, .013, .0016, .0008, step=.15), "wire3", B)
    add(ribbon([(-a / 2 + .02, -j * (b / 2 - .035), 0), (a / 2 - .02, -j * (b / 2 - .035), 0)], Z, .020, .0030, .001, step=.2), "wire3", B)

if __name__ == "__main__":
    tray(); belly(); deck(); edges(); wing(1); wing(-1)
    c.extra["frame"] = "x along the wings, y up, -y toward the Earth, z the edge with the thruster; origin in the middle of the tray (4.10 x 0.18 x 2.70 m)"
    c.extra["note"] = "film is a real mirror over the whole underside: in the picture it shows the night side of the Earth and the hardware below it once more. ktape, silver are open sheets: two-sided. shield, array, wingback carry uv for dust, antenna elements and cells"
    c.extra["shots"] = dict(front=dict(eye=[-2.9, .50, 3.3], at=[-.35, -.10, 1.45], mm=50, f=11, light=[-.25, -.62, .74], idea="along the front edge from just above it, the tray black against the horizon; the flash from below and ahead lifts dish, gimbal, star tracker and thruster plate out of the dark"),
        belly=dict(eye=[2.6, -.45, 3.3], at=[.45, -.12, 1.5], mm=50, f=11, light=[.55, -.70, .45], idea="just under the edge: the belly is a mirror and carries the city lights upside down; the dish hangs there twice, and the flash arrives twice, from the Earth and from the mirror"),
        engine=dict(eye=[-.95, -.75, 3.1], at=[.1, -.12, 1.6], mm=50, f=11, light=[.65, -.55, .52], idea="the thruster on its plate, crumpled tank behind it, a dish cut off at the left"), below=dict(eye=[-3.6, -1.5, 2.6], at=[.3, -.05, .5], mm=35, f=16, light=[.75, -.60, -.20], idea="the whole underside: stepped arrays in the mirror, one wing running out of the picture"),
        laser=dict(eye=[-2.35, .42, 2.75], at=[-1.62, -.02, 1.55], mm=50, f=11, light=[-.45, -.45, .85], idea="face to face with a laser terminal: it lives from light, too"), deck=dict(eye=[-2.8, 1.9, 2.7], at=[-.3, .05, .1], mm=35, f=16, light=[-1, .5, .6], idea="the deck with its lids, looms and boxes (light from above: not for the lightning)"), whole=dict(eye=[-12, 7, 15], at=[1, 0, 0], mm=50, f=16, light=[-1, -.4, .8], idea="all of it, two wings of 12.7 m: mostly black, thin bright edges"))
    for k, v in dict(thruster=(0, -.103, 1.95), laser_lens=(-1.72, .10, 1.60), star_tracker=(-1.245, .012, 1.68), dish_feed=(.62, -.55, 1.44), tank=(0, .10, 1.50), slot_antenna=(.80, -.145, -.884), array=(-.51, -.09, .884), wing_knee=(2.61, -.125, .24), latch=(2.07, .09, .52), harness_bend=(-1.06, .11, .35), stacking_cup=(-1.93, .146, -1.23)).items(): c.point(k, v)
    c.source("https://starlink.com/public-files/Gen2StarlinkSatellites.pdf", "SpaceX, Second Generation Starlink Satellites (2023)", "reference only", "sizes, list of parts"); c.source("https://starlink.com/public-files/starlinkProgressReport_2024.pdf", "SpaceX, Starlink Progress 2024", "copyrighted, looked at only", "arrangement of the parts; no picture or model of it is used"); c.source("FCC file SAT-LOA-20200526-00055, letter of 4 October 2022", "SpaceX", "public filing, reference only", "size of tray and wings")
    c.save()
