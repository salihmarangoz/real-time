"""Small hardware that real spacecraft are full of: fittings, flanges, wire bundles, clamps, connectors, boxes, valves.
A Group is a list of (part, material name); the names are roles that each craft maps to its own materials."""
from kit import *

class Group(list):
    def put(s, part, mat, M=None): s.append((part if M is None else part.at(M), mat)); return s
    def at(s, M): return Group((p.at(M), m) for p, m in s)
    def add(s, g, M=None): s.extend(g if M is None else g.at(M)); return s
    def into(s, craft, names={}, M=None):
        by = {}
        for p, m in (s if M is None else s.at(M)): by.setdefault(names.get(m, m), []).append(p)
        for m, p in by.items(): craft.add(join(p), m)

def dot(d, seg=8): return knob(circle(d * .86, seg), d * .9, d * .12, down=d * .05)     # a screw head too small to show its socket
def ringbolts(r, n, d, z=0., a0=0., rng=None, kind=hexbolt, **kw):
    """n screws in a circle, heads up"""
    b = kind(d, **kw); a = np.radians(a0) + np.arange(n) * 2 * np.pi / n; return b.at(np.array([T((r * np.cos(t), r * np.sin(t), z), rot(Z, rng.uniform(0, 360) if rng is not None else np.degrees(t))) for t in a]))
def flange(ro, ri, t, n=8, d=.005, seg=48, bolts=2, rng=None):
    """pair of rings bolted together; z = 0 is the joint"""
    g = Group(); b = min(t * .12, .0006); ring = lambda z0, z1: lathe([(ri, z0), (ro, z0), (ro, z1), (ri, z1)], seg, r=[0, b, b, 0], n=1, closed=True); g.put(ring(-t, -t * .03), "steel"); g.put(ring(t * .03, t), "steel"); g.put(lathe([(ro * .985, -t * .1), (ro * .985, t * .1)], seg), "dark"); rb = ro - d * 1.45
    small = dict(washer=False) if d < .0068 else {}; g.put(ringbolts(rb, n, d, t, rng=rng, **small), "bolt")
    if bolts > 1: g.put(ringbolts(rb, n, d, 0, rng=rng, **small).at(T((0, 0, -t), rot(X, 180))), "bolt")
    return g
def bellows(r, l, n, amp=.12, seg=48):
    """corrugated piece along z, middle at 0"""
    k = 8 * n + 1; z = np.linspace(-l / 2, l / 2, k); return lathe(np.stack([r * (1 + amp * .5 * (1 - np.cos(np.linspace(0, 2 * np.pi * n, k)))), z], 1), seg, smooth=180)
def nut(d, l=None):
    """tube fitting for a tube of diameter d, along z from 0"""
    l = l or d * 1.5; h = knob(circle(d * .98, 6), l * .62, d * .07); s = lathe([(d * .78, l * .5), (d * .72, l), (d * .50, l)], 14, r=[0, d * .06, 0], n=1); return join([h, s])
def pipe(pts, d, bend_r=None, seg=12, nuts=(True, True), mat="tube", step=14):
    p = bend(pts, bend_r or d * 2.2, step); g = Group().put(tube(p, d / 2, seg), mat)
    for k, (q, t) in enumerate(((p[0], p[1] - p[0]), (p[-1], p[-2] - p[-1]))):
        if nuts[k]: g.put(nut(d).at(place(q, t)), "fitting")
    return g
def strap_clamp(d, w=.012, bolt=.004, h=.0):
    """band clamp round a pipe along z, ears and bolt toward +x; h: length of a standoff toward -x"""
    r = d / 2; t = .0011; g = Group().put(lathe([(r + .0002, -w / 2), (r + t, -w / 2), (r + t, w / 2), (r + .0002, w / 2)], 28, r=.0002, n=1, closed=True), "steel")
    for s in (-1, 1): g.put(box(bolt * 3.2, t, w, .0002).move(r + bolt * 1.5, s * (t * .5 + .0009), 0), "steel")
    g.put(hexbolt(bolt).at(T((r + bolt * 1.8, t + .0009, 0), frame(Y, X))), "bolt"); g.put(nut(bolt, bolt * .9).at(T((r + bolt * 1.8, -t - .0009, 0), frame(-Y, X))), "bolt")
    if h: g.put(box(h, w * .55, w * .9, .0004).move(-r - h / 2, 0, 0), "steel")
    return g

def bundle(path, r, wires=7, wire_r=None, tie=.07, rng=None, mats=("wire",), seg=6, turns=.35, ties=True, loose=.25):
    """cable harness: wires that wander round each other along a path, held by ties. r: radius of the bundle"""
    rng = rng or np.random.default_rng(0); p = np.asarray(path, float); L = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]; wr = wire_r or r / (1 + np.sqrt(max(wires - 1, 0)) * .85) ; n = max(8, int(L[-1] / (.0130 if L[-1] < .6 else max(r * 2.0, .016)))); s = np.linspace(0, L[-1], n); p = np.stack([np.interp(s, L, p[:, k]) for k in range(3)], 1); t, u, v = frames(p); g = Group()
    if wires == 1: g.put(tube(p, r, 6 if r < .003 else max(seg, 8)), mats[0]); wr = r
    else:
        ring = max(1, wires - 1); a0 = np.r_[0, np.arange(ring) * 2 * np.pi / ring]; rad = np.r_[0, np.full(ring, r - wr)]
        if wires > 8: k = int(wires * .32); a0 = np.r_[np.arange(k) * 2 * np.pi / k, np.arange(wires - k) * 2 * np.pi / (wires - k)]; rad = np.r_[np.full(k, (r - wr) * .42), np.full(wires - k, r - wr)]
        for i in range(wires):
            f = s / L[-1] * 2 * np.pi * L[-1] * turns / .25 * .25 + a0[i] + loose * np.sin(s / (12 * r) + rng.uniform(0, 6.28)) * 1.2; rr = rad[i] * (1 + loose * .35 * np.sin(s / (7 * r) + rng.uniform(0, 6.28))); g.put(tube(p + (u * np.cos(f)[:, None] + v * np.sin(f)[:, None]) * rr[:, None], wr * rng.uniform(.8, 1.05), seg), mats[rng.integers(len(mats))])
    if ties and L[-1] > tie:
        band = lathe([(r * 1.0, -.5), (r * 1.06 + .0009, -.5), (r * 1.06 + .0009, .5), (r * 1.0, .5)], 7, smooth=0); w = min(.004, r * .5); k0 = knob(rect(.0024, .0032), .0016, .0003, down=.0006).at(T((r * 1.06 + .0009, 0, 0), frame(X, Y)))
        for z in np.arange(tie * rng.uniform(.3, .7), L[-1], tie): q = np.array([np.interp(z, s, p[:, k]) for k in range(3)]); d = np.array([np.interp(z, s, t[:, k]) for k in range(3)]); M = place(q, d) @ T((0, 0, 0), rot(Z, rng.uniform(0, 360))); g.put(band.at(np.diag([1, 1, w, 1.])).at(M), "tie"); r > .005 and g.put(k0.at(M), "tie")
    return g
def connector(d, l=None, seg=12, angle=0.):
    """round plug on z = 0, cable leaves at the top: shell, ribbed coupling ring, backshell"""
    l = l or d * 1.7; r = d / 2; g = Group(); g.put(lathe([(0, 0), (r * 1.16, 0), (r * 1.16, l * .06), (r * .96, l * .06), (r * .96, l * .12)], seg, r=[0, r * .04, r * .04, 0, 0], n=1), "conn")
    n = 9; a = np.arange(2 * n) * np.pi / n; rr = np.where(np.arange(2 * n) % 2, r * 1.1, r * 1.02); g.put(knob(np.stack([rr * np.cos(a), rr * np.sin(a)], 1), l * .36, r * .05, z=l * .12, down=l * .01), "conn"); g.put(lathe([(r * .94, l * .48), (r * .94, l * .62), (r * .8, l * .66), (r * .62, l * .84), (r * .62, l), (r * .5, l)], seg, r=[0, r * .05, r * .05, r * .05, r * .05, 0], n=1), "conn"); return g
def dsub(w=.031, h=.0085, d=.012):
    """rectangular plug with two screws, on z = 0"""
    g = Group().put(prism(rect(w + .014, h + .004), .0022, .0003, r=.0012), "steel"); g.put(prism([(-w / 2, -h / 2 + .001), (w / 2, -h / 2 + .001), (w / 2 + .0012, h / 2), (-w / 2 - .0012, h / 2)], d, .0005, r=.0015, z=.0022), "conn")
    for s in (-1, 1): g.put(capscrew(.0022, False).at(T((s * (w / 2 + .0042), 0, .0022))), "bolt")
    return g
def unit_box(w, h, d, rng, conns=4, feet=True, lid=True, mat="box", cd=(.014, .022), plugs=None):
    """electronics box on z = 0: housing with bolted lid and feet, connectors on the +y side"""
    g = Group(); b = .0012; g.put(prism(rect(w, h), d, b, r=.004), mat)
    if lid:
        g.put(prism(rect(w - .004, h - .004), .0022, .0004, r=.003, z=d - .0004), mat); nx, ny = max(2, int(w / .045)), max(2, int(h / .045)); x, y = np.linspace(-1, 1, nx) * (w / 2 - .008), np.linspace(-1, 1, ny) * (h / 2 - .008); pts = [(a, s * (h / 2 - .008)) for a in x for s in (-1, 1)] + [(s * (w / 2 - .008), a) for a in y[1:-1] for s in (-1, 1)]; g.put(dot(.003).at(np.array([T((a, c, d + .0018), rot(Z, rng.uniform(0, 60))) for a, c in pts])), "bolt")
    for s, L_, n_ in ((1, w, X), (-1, w, X)):                    # shallow ribs on the long walls, as milled from a block
        for x in np.linspace(-.5, .5, max(3, int(L_ / .05)))[1:-1] * L_:
            if s < 0: g.put(knob(rect(.003, d * .72), .0022, .0005, down=.0004).at(T((x, -h / 2, d * .47), frame(-Y, X))), mat)
    g.put(knob(rect(w * .42, h * .34), .0018, .0005, z=d + .0016, down=.0004).move(-w * .12, h * .08, 0), mat)
    if feet:
        k = max(2, int(w / .09)); f = prism(rect(.018, .016), .004, .0005, holes=[], r=.003); xs = np.linspace(-1, 1, k) * (w / 2 - .014)
        for x in xs:
            for s in (-1, 1): g.put(f.move(x, s * (h / 2 + .007), 0), mat); g.put(hexbolt(.0045, True, 8).at(T((x, s * (h / 2 + .0085), .004), rot(Z, rng.uniform(0, 60)))), "bolt")
    x = -w / 2 + .02
    for k in range(conns):
        c = rng.uniform(*cd); x += c * .8
        if x > w / 2 - .016: break
        z = d * (.5 + (.18 if k % 2 else -.12) * (d > .07)); round_ = rng.uniform() < .7; g.add(connector(c) if round_ else dsub(c * 1.3), T((x, h / 2, z), frame(Y, X)))
        if plugs is not None: plugs.append((np.array([x, h / 2 + c * (1.65 if round_ else .9), z]), c * .3))
        x += c * .8 + .006
    return g
def valve(r, h, rng, seg=30, legs=6):
    """valve or regulator along z: flanged body, bonnet, cap with a plug at the side"""
    g = Group(); g.put(lathe([(0, 0), (r, 0), (r, h * .10), (r * .82, h * .12), (r * .78, h * .42), (r * .98, h * .45), (r * .98, h * .58), (r * .62, h * .62), (r * .58, h * .88), (r * .45, h * .95), (r * .45, h), (0, h)], seg, r=[0] + [r * .035] * 10 + [0], n=1), "casting"); g.put(ringbolts(r * .84, legs, r * .13, h * .58, rng=rng, washer=False), "bolt"); g.put(ringbolts(r * .9, legs, r * .11, h * .10, a0=20, rng=rng, washer=False), "bolt"); g.put(nut(r * .5).at(T((r * .75, 0, h * .27), frame(X))), "fitting"); g.add(connector(r * .55, r * .9), T((-r * .55, 0, h * .75), frame(-X))); return g
def rod_end(d, w=None):
    """eye of a strut around y, at the origin, shaft toward +z"""
    w = w or d * .8; e = lathe([(d * .42, -w / 2), (d, -w / 2), (d, w / 2), (d * .42, w / 2)], 16, r=d * .06, n=1, closed=True).at(T((0, 0, 0), frame(Y, X))); s = lathe([(d * .55, d * .7), (d * .55, d * 2.0), (d * .48, d * 2.1)], 16); g = Group().put(join([e, s]), "steel"); g.put(hexbolt(d * .72).at(T((0, w * .62, 0), frame(Y, X))), "bolt"); g.put(nut(d * .72, d * .6).at(T((0, -w * .62, 0), frame(-Y, X))), "bolt"); return g
def strut(a, b, r, mat="strut", ends=True, up=None, taper=.75):
    """tubular strut with necked ends and eyes at a and b"""
    a, b = np.asarray(a, float), np.asarray(b, float); L = np.linalg.norm(b - a); M = place(a, b - a, up); d = r * .75; g = Group(); e = d * 2 if ends else 0; g.put(lathe([(r * taper * .8, e), (r * taper, e + r * .4), (r * taper, e + r * 1.2), (r, e + r * 3), (r, L - e - r * 3), (r * taper, L - e - r * 1.2), (r * taper, L - e - r * .4), (r * taper * .8, L - e)], 24, smooth=40), mat, M)
    if ends: g.add(rod_end(d), M); g.add(rod_end(d), M @ T((0, 0, L), rot(X, 180)))
    return g
def clevis(d, w):
    """fork for an eye of size d at the origin (pin along y), base plate at z = -2.4 d"""
    g = Group(); c = prism(np.r_[[(-d * 1.2, -d * 2.2), (d * 1.2, -d * 2.2)], circle(d * 1.05, 24)[0:13]], w * .35, d * .06)
    for s in (-1, 1): g.put(c.at(T((0, s * w * .85 + w * .17, 0), frame(-Y, X) @ rot(X, 0)) @ np.diag([1., -1, 1, 1])), "steel")
    g.put(box(d * 3.4, w * 3.2, d * .35, d * .06).move(0, 0, -d * 2.35), "steel"); g.put(hexbolt(d * .42).at(np.array([T((x * d * 1.45, y * w * 1.25, -d * 2.18)) for x in (-1, 1) for y in (-1, 1)])), "bolt"); return g

if __name__ == "__main__":
    c = Craft("parts", "hardware samples"); rng = np.random.default_rng(5); M_ = dict(steel=("metal", (.62, .61, .59), .28, 1), dark=("black", (.02, .02, .02), .6, 0), bolt=("metal", (.55, .54, .52), .25, 1), tube=("metal", (.7, .69, .67), .2, 1), fitting=("metal", (.55, .57, .62), .3, 1), wire=("paint", (.72, .70, .64), .45, 0), wire2=("paint", (.05, .05, .05), .5, 0), tie=("paint", (.75, .75, .72), .5, 0), conn=("metal", (.42, .41, .36), .35, 1), box=("paint", (.05, .05, .052), .55, 0), casting=("metal", (.66, .66, .65), .42, 1), strut=("paint", (.7, .7, .68), .5, 0))
    for k, (a, b, r, m) in M_.items(): c.mat(k, a, b, r, m)
    S = [flange(.05, .035, .008, 10, rng=rng), Group().put(bellows(.03, .08, 7), "tube"), pipe([(0, 0, 0), (.08, 0, 0), (.08, .06, .03), (.02, .08, .03)], .012), strap_clamp(.03, h=.02), bundle(curve([(-.06, 0, 0), (0, .03, .01), (.05, 0, 0), (.1, .04, 0)], 10), .008, 12, mats=("wire", "wire2"), rng=rng, tie=.04), connector(.02), dsub(), unit_box(.18, .12, .05, rng), valve(.03, .09, rng), strut((-.08, 0, 0), (.08, 0, 0), .012, up=Y), Group().add(clevis(.012, .012)).add(rod_end(.012))]
    for k, g in enumerate(S): check(join([p for p, m in g]), str(k)); g.into(c, M=place((.24 * (k % 4), .2 * (k // 4), 0)))
    c.extra["shots"] = dict(all=dict(eye=[.36, -.2, 1.1], at=[.36, .18, 0], mm=45, f=16, light=[-1, .7, 1])); c.save()
