"""A spent Centaur III upper stage with one RL10C-1, left in its transfer orbit. Built in the engine's own frame: axis z, throat at 0, exit toward +z;
set() turns that into the body frame (exit toward -y, origin in the middle of the ring at the end of the tank)."""
import sys
from scipy.interpolate import PchipInterpolator
from kit import *
from parts import *
from cloth import *

rng = np.random.default_rng(541); RING = -1.98                       # z of the ring at the tank's end
SET = T((0, 0, 0), np.stack([X, Z, -Y], 1)) @ T((0, 0, -RING)); add = lambda part, mat, M=None: c.add(part if M is None else part.at(M), mat, SET)
def addg(g, M=None): g.into(c, M=SET if M is None else SET @ M)
def pol(r, deg, z): a = np.radians(deg); return np.stack(np.broadcast_arrays(r * np.cos(a), r * np.sin(a), z), -1)

c = Craft("stage", "Spent upper stage (Centaur III)", what="Upper stage of an Atlas V 541, launched 19 November 2016 with the weather satellite GOES-16: stainless steel balloon tank with foam, one RL10C-1 hydrogen engine with a brazed tube nozzle and a carbon extension.", why_still_there="It was left in its high transfer orbit; with a lowest point of about 7 500 km there is no air to bring it down.", size_m=[3.1, 12.7, 3.1], orbit_km=dict(perigee=7470, apogee=34970, inclination_deg=10.4))
def metal(n, col, r, note, grain=None): c.mat(n, "metal", col, r, 1, note); grain and c.mats[n].update(grain=grain)
metal("tubes", (.60, .585, .56), .34, "outside of the bell: 360 brazed stainless tubes, dull silver; uv = tube number, metres from the throat"); metal("tubes_in", (.50, .47, .44), .38, "inside of the bell and chamber: the same tubes, matt from the flame; colour runs along uv.y (metres from the throat) as in 'tint'")
c.mats["tubes_in"]["tint"] = [[-.34, [.23, .20, .19]], [-.10, [.30, .25, .23]], [0., [.34, .25, .19]], [.12, [.36, .30, .34]], [.25, [.50, .42, .33]], [.45, [.55, .50, .45]], [.92, [.47, .45, .43]]]
c.mat("carbon", "ablative", (.055, .056, .052), .55, 0, "carbon-carbon extension, dark olive grey, matt with a silky sheen along the cloth; uv = metres around and along, weave of 2.5 mm"); c.mats["carbon"]["look"] = dict(weave=.005)
metal("band", (.55, .54, .52), .24, "stiffening hoops round the bell, rolled stainless"); metal("steel", (.60, .59, .57), .27, "stainless parts"); metal("bolt", (.50, .49, .46), .25, "bolts"); metal("tube", (.66, .65, .63), .20, "pipes, drawn stainless"); metal("fitting", (.50, .52, .55), .30, "tube nuts"); metal("casting", (.50, .50, .49), .46, "cast and milled housings, sand grey"); metal("dcast", (.17, .165, .16), .50, "dark castings of the turbine side"); metal("jacket", (.57, .55, .52), .30, "welded sheet round chamber and throat, wavy, with rows of spot welds")
c.mat("box", "paint", (.52, .53, .52), .42, 0, "electronics boxes, light grey paint"); c.mat("strut", "paint", (.66, .65, .61), .45, 0, "struts, white paint")
c.mat("blanket", "foil", (.66, .63, .56), .34, 0, "outer skin of the insulation: off-white, half gloss, crisp creases; uv.x = soot, 0 clean .. 1 black"); c.mat("tape", "foil", (.70, .68, .63), .26, 0, "tape on seams of the blankets; uv.x = soot"); c.mats["blanket"]["soot"] = c.mats["tape"]["soot"] = "uv.x"
c.mat("cover", "foil", (.68, .67, .63), .62, 0, "loose white cloth covers of the pressure bottles: matt, soft small creases, stitched"); c.mats["cover"]["look"] = dict(crinkle=.55); c.mat("covertape", "paint", (.74, .73, .70), .45, 0, "white tape on the covers"); c.mat("bottle", "black", (.018, .018, .02), .32, 0, "black carbon fibre bottle seen in the openings of the cover, glossy resin"); c.mat("label", "paint", (.60, .60, .57), .5, 0, "plates on the boxes")
c.mat("foam", "paint", (.40, .205, .055), .92, 0, "sprayed foam on the tank, browned and pitted by sunlight; uv in metres"); c.mat("race", "paint", (.64, .64, .61), .45, 0, "white painted cable ducts and front cone"); metal("hot", (.30, .25, .22), .35, "small nozzles, brown and blue from heat")
c.mat("dark", "black", (.012, .012, .012), .6, 0, "gaps and openings"); metal("conn", (.34, .33, .28), .38, "cable plugs, olive cadmium"); c.mat("wire", "paint", (.56, .54, .48), .5, 0, "cables, off-white sleeves"); c.mat("wire2", "paint", (.05, .05, .052), .5, 0, "black cables"); c.mat("wire3", "paint", (.50, .30, .06), .45, 0, "amber tape wound cables"); c.mat("tie", "paint", (.62, .62, .58), .5, 0, "lacing ties")

# ---- contour of the inner wall
RT, RTUBE, ZEND = .0635, .5575, 1.54; A37, A10 = np.tan(np.radians(37)), np.tan(np.radians(10)); N_, Q_, E_ = np.array([.0191, .0699]), np.array([.6893, .5750]), np.array([1.54, .725]); t_ = np.linspace(0, 1, 60)[:, None]; bz = (1 - t_) ** 2 * N_ + 2 * t_ * (1 - t_) * Q_ + t_ ** 2 * E_
knots = np.r_[[(-.34, .1302), (-.175, .1302), (-.125, .1225), (-.065, .0905), (-.028, .0690), (0, RT), (.011, .0655)], bz]; wall = PchipInterpolator(knots[:, 0], knots[:, 1]); ZT = float(np.interp(RTUBE, bz[:, 1], bz[:, 0])); ZS = .155     # end of the tubes; start of the short tubes between the long ones

def tube_wall(zs, side, seg=4):
    """180 long tubes and 180 short ones that begin at ZS between them. side +1: seen from outside, -1: from inside"""
    n = 180; r = wall(zs) + (.0005 if side < 0 else .0042); f = np.clip((zs - ZS) / .07, 0, 1); f = f * f * (3 - 2 * f) * .5; u = np.linspace(-.5, .5, seg + 1); step = 2 * np.pi / n; h = lambda w: (.40 * np.minimum(w * r, .011))[:, None] * np.sqrt(1 - (2 * u) ** 2 * .93)[None]; out = []
    for mid, w in ((0 * f, (1 - f) * step), (0 * f + step / 2, f * step)):       # width of long and short tubes as angles
        a = mid[:, None] + w[:, None] * u[None]; rr = r[:, None] + side * h(w); p = np.stack([rr * np.cos(a), rr * np.sin(a), np.broadcast_to(zs[:, None], a.shape)], -1); dz, du = np.gradient(p, axis=0), np.gradient(p, axis=1); q = np.cross(du, dz) * side; L = np.linalg.norm(q, axis=-1, keepdims=True); q = np.where(L > 1e-13, q / np.maximum(L, 1e-13), np.stack([np.cos(a), np.sin(a), 0 * a], -1) * side); uv = np.stack([np.broadcast_to(u[None] + .5, a.shape), np.broadcast_to(zs[:, None], a.shape)], -1)
        g = grid(p, q, uv, flip=side < 0); out.append(clean(g, 1e-11))
    o = join(out).at(np.array([T((0, 0, 0), rot(Z, 360 * k / n)) for k in range(n)])); m = len(o.pos) // n; o.uv[:, 0] += np.repeat(np.arange(n) * 2, m) + (np.arange(len(o.pos)) % m >= len(out[0].pos)); return o
def zrow(a, b, n, p=1.): return a + (b - a) * np.linspace(0, 1, n) ** p

def bell():
    add(tube_wall(np.r_[zrow(-.338, -.18, 3), zrow(-.158, .02, 12), zrow(.038, .36, 11), zrow(.43, ZT, 8)], -1), "tubes_in"); add(tube_wall(np.r_[zrow(.112, .34, 11), zrow(.40, ZT, 8)], 1), "tubes")
    ro = lambda z: float(wall(z)) + .0042 + .40 * min(float(wall(z)) * 2 * np.pi / 180 * (1 - .5 * min(max((z - ZS) / .07, 0), 1)), .011) - .0004      # top of the tubes
    for k, z in enumerate((.235, .305, .455, .61, .68, .75, .82)):             # rolled hoops: a flat with two lips, closed by a clip
        s = float(wall(z + .01) - wall(z - .01)) / .02; w = .0105; q = np.array([(-w, .0002), (w, .0002), (w, .0030), (w - .0016, .0042), (w - .0030, .0030), (-w + .0030, .0030), (-w + .0016, .0042), (-w, .0030)]); pts = np.stack([ro(z) + q[:, 1] + q[:, 0] * s, z + q[:, 0] - q[:, 1] * s], 1)[::-1]; o = lathe(pts, 144, closed=True, smooth=20); add(o, "band")
        a = rng.uniform(0, 360); M = T(pol(ro(z) + .004, a, z), frame(pol(1, a, -s), Z)); g = Group()
        for d in (-1, 1): g.put(prism(rect(.024, .012), .011, .0008, r=.002), "steel", T((0, d * .0095, -.001)))
        g.put(capscrew(.0045).at(T((0, .0155, .0055), frame(Y, X))), "bolt"); g.put(nut(.0045, .005).at(T((0, -.0155, .0055), frame(-Y, X))), "bolt"); g.put(tube([(0, -.004, .0055), (0, .004, .0055)], .0022, 8), "bolt"); addg(g, M)
    # big ring that takes the two steering rods, with ribs
    z = .535; r = ro(z); add(lathe([(r - .004, z - .024), (r + .003, z - .024), (r + .034, z - .013), (r + .034, z - .010), (r + .006, z - .010), (r + .006, z + .012), (r + .040, z + .012), (r + .040, z + .015), (r + .010, z + .026), (r + .004, z + .026)], 144, r=.0006, n=1, closed=True), "band")
    rib = prism([(r + .005, z - .0105), (r + .033, z - .0105), (r + .039, z + .0125), (r + .005, z + .0125)], .0022, .0004, z=-.0011).at(T((0, 0, 0), np.stack([X, Z, -Y], 1))); add(rib.at(np.array([T((0, 0, 0), rot(Z, a)) for a in np.arange(0, 360, 10)])), "band")
    # where the coolant turns round: end manifold of the tubes, flange with ribs, clamp ring of the extension
    z = ZT; r = RTUBE; add(lathe([(r - .0045, z - .024), (r + .0055, z - .026), (r + .017, z - .024), (r + .022, z - .014), (r + .022, z + .006), (r + .048, z + .008), (r + .048, z + .0115), (r + .003, z + .0115), (r - .0045, z + .003)], 200, r=.0008, n=1, closed=True), "band")
    rib = prism([(r + .021, z - .013), (r + .047, z + .0085), (r + .021, z + .0085)], .002, .0003, z=-.001).at(T((0, 0, 0), np.stack([X, Z, -Y], 1))); add(rib.at(np.array([T((0, 0, 0), rot(Z, a + 3)) for a in np.arange(0, 360, 6)])), "band")
    # inlet manifold just behind the throat, fed by the fuel pump
    a = np.linspace(0, 2 * np.pi, 97)[:-1]; rm = ro(ZS + .02) + .024; add(tube(np.stack([rm * np.cos(a), rm * np.sin(a), 0 * a + ZS + .012], 1), .0265, 20, closed=True), "steel"); add(lathe([(ro(ZS + .035) - .004, ZS + .038), (rm + .012, ZS + .034), (rm + .012, ZS + .031), (ro(ZS + .03) - .006, ZS + .030)][::-1], 120, closed=True), "band")

def extension():
    zs = np.linspace(ZT + .0125, ZEND, 20); ri = wall(zs) + .0012; th = np.full(20, .0042); th[-3:] = [.006, .010, .0125]; seg = 200
    prof = np.r_[np.stack([ri + th, zs], 1), [(ri[-1] + .0115, ZEND + .003), (ri[-1] + .002, ZEND + .003)], np.stack([ri, zs], 1)[::-1]]; o = lathe(prof, seg, closed=True, smooth=40); o.uv = o.uv * [.7, 1]; add(o, "carbon")
    # plies of cloth end in thin steps: overlaps that run a little askew. Their ends run out: a step there throws a shadow like a crack
    for k in range(9):
        a = 40 * k + rng.uniform(-8, 8); u = np.linspace(0, 1, 30); sk = rng.uniform(-9, 9)
        for side in (1, -1):
            z = ZT + .06 + u * (ZEND - ZT - .10); thick = .0004 * np.interp(u, [0, .05, .95, 1], [-1.5, 1, 1, -1.5]); r = wall(z) + (.0054 + thick if side > 0 else .0012 - thick); w = np.radians(np.array([-3.0, -2.9, 2.6, 2.7])); h = np.array([-.0004, 0, 0, -.0004]) * side; A = np.radians(a + sk * u)[:, None] + w[None] * .56 / r[:, None]; rr = r[:, None] + h[None]; p = np.stack([rr * np.cos(A), rr * np.sin(A), np.broadcast_to(z[:, None], A.shape)], -1); uv = np.stack([A * .7 + .0012, np.broadcast_to(z[:, None], A.shape) + .0013], -1); add(grid(p, None, uv, flip=side < 0) if False else sheet(p, np.stack([np.cos(A), np.sin(A), 0 * A], -1) * side, uv), "carbon")
    z, r = ZT + .0115, RTUBE; add(lathe([(r + .006, z), (r + .046, z), (r + .046, z + .004), (r + .020, z + .004), (r + .013, z + .030), (r + .0085, z + .030)], 240, r=.0006, n=1, closed=True), "steel"); n = 72; add(ringbolts(r + .035, n, .0048, z + .004, washer=False), "bolt"); add(nut(.0048, .005).at(np.array([T(pol(r + .035, 5 * k, z - .0035), frame(-Z, X)) for k in range(n) if k % 5])), "bolt")
    s = prism(rect(.018, .026), .0016, .0003, r=.003); 
    for k in range(18): a = 20 * k + 6; add(s.at(T(pol(r + .0165, a, z + .022), frame(pol(1, a, .28), Z))), "steel"); add(rivet(.0045, .3, 10).at(T(pol(r + .0183, a, z + .024), frame(pol(1, a, .28), Z))), "bolt")

def chamber():
    """jacket of sheet round chamber and throat, injector with its elements, manifold at the head"""
    zs = np.r_[np.linspace(-.325, .13, 30)]; a = np.linspace(0, 2 * np.pi, 121); R_ = wall(zs) + .0105 + .004 * np.exp(-(zs / .035) ** 2); w = np.random.default_rng(3).normal(size=(12, 2)); wob = sum(np.sin(np.outer(np.ones(30), a * np.round(q[0] * 6)) + zs[:, None] * q[1] * 60 + k) for k, q in enumerate(w)) * .00045; rr = R_[:, None] + wob; rr[:, -1] = rr[:, 0]; p = np.stack([rr * np.cos(a), rr * np.sin(a), np.broadcast_to(zs[:, None], rr.shape)], -1); add(loft(p[:, :-1]), "jacket")
    for k in range(8):                                        # welds along the sheets, dotted like in the photograph
        i = 7 + 15 * k; pts = p[2:-1, i] * [1, 1, 1]; o = np.linalg.norm(pts[:, :2], axis=1, keepdims=True); q = pts.copy(); q[:, :2] *= 1 + .0004 / o; add(tube(q, .0011, 5), "steel")
        L = curve(q, 4)[::1]; aa = np.degrees(a[i]); add(rivet(.0030, .18, 6, 1).at(np.array([T(v * [1, 1, 1] + pol(.0005, aa + s, 0) + np.cross(Z, pol(1, aa, 0)) * s * .006, frame(pol(1, aa, 0), Z)) for v in L[::5] for s in (-1, 1)])), "jacket")
    f = lathe([(.1290, -.3395), (.1290, -.3375), (0, -.3375)][::-1], 96); f = lathe([(.1295, -.3405), (.1295, -.3385), (.012, -.3385), (.012, -.352), (0, -.352)], 96, r=[0, .0004, .0008, 0, 0], n=2); add(f, "steel")
    e = join([lathe([(.0043, 0), (.0043, .0020), (.0031, .0020), (.0031, -.004)], 8, smooth=0), lathe([(.0026, -.003), (.0026, .0012), (.0017, .0012), (.0017, -.006)], 6)]); M = [pol(r, 360 * k / n + 7 * i, -.3385) for i, (r, n) in enumerate(((.022, 8), (.036, 14), (.050, 20), (.064, 26), (.078, 32), (.092, 38), (.106, 44), (.119, 50))) for k in range(n)]; add(e.at(np.array([T(q) for q in M])), "steel"); add(lathe([(.0031, -.0038), (0, -.0038)], 10).at(np.array([T(q) for q in M])), "dark")
    add(lathe([(.012, -.3515), (.006, -.3500), (.0045, -.356), (0, -.356)], 24), "dark")
    # head manifold (coolant comes out of the long tubes), flange, dome
    b = np.linspace(0, 2 * np.pi, 97)[:-1]; add(tube(np.stack([.158 * np.cos(b), .158 * np.sin(b), 0 * b - .318], 1), .023, 18, closed=True), "steel"); addg(flange(.182, .10, .011, 36, .007, 120, rng=rng), T((0, 0, -.352)))
    add(lathe([(.168, -.360), (.150, -.392), (.128, -.402), (.118, -.430), (.085, -.452), (.060, -.462), (.052, -.52), (0, -.52)][::-1], 96, r=[0, .004, .006, .006, .010, .006, .006, 0]), "casting")


# ---- the machinery round the chamber. x to the right, y toward the viewer of the maker's portrait, z down to the exit
def cyl_x(prof, seg=64, **k): return lathe(prof, seg, **k)
AX = lambda p, d=X, up=Z: place(p, d, up)
def powerhead():
    # gimbal: cone with ribs, cross piece, block that bolts to the thrust structure
    add(lathe([(.088, -.498), (.080, -.51), (.040, -.645), (.046, -.652), (.046, -.668), (0, -.668)][::-1], 64, r=[0, .003, .003, .006, .004, 0]), "casting"); fin = prism([(.05, -.51), (.092, -.51), (.092, -.522), (.047, -.655), (.036, -.655)], .006, .0008, z=-.003).at(T((0, 0, 0), np.stack([X, Z, -Y], 1))); add(fin.at(np.array([T((0, 0, 0), rot(Z, a)) for a in range(0, 360, 45)])), "casting"); add(ringbolts(.070, 12, .008, 0, rng=rng).at(T((0, 0, -.512), rot(X, 180))), "bolt")
    for ax in (0, 90): R_ = rot(Z, ax); add(tube([R_ @ (-.052, 0, -.688 - ax * .0001), R_ @ (.052, 0, -.688 - ax * .0001)], .014, 24), "steel"); [add(box(.018, .05, .05, .003).move(s * .046, 0, -.69 + (.012 if ax else -.012)).at(T((0, 0, 0), R_)), "casting") for s in (-1, 1)]
    add(box(.15, .15, .022, .003, .02).move(0, 0, -.727), "casting"); add(hexbolt(.009).at(np.array([T((x * .058, y * .058, -.716)) for x in (-1, 1) for y in (-1, 1)])), "bolt")
    # turbopump: axis x in front of the throat. Fuel pump on the left, turbine on the right, gearbox behind, oxygen pump at the back
    o = np.array([0, .252, -.265]); P = AX(o)
    add(lathe([(.10, .012), (.112, .03), (.112, .075), (.100, .092), (.100, .135), (.080, .150), (.052, .156), (.052, .175), (0, .175)], 72, r=[0, .008, .008, .006, .006, .01, .004, .004, 0]), "dcast", P); addg(flange(.127, .09, .012, 26, .0065, 96, rng=rng), P); add(ringbolts(.089, 14, .006, .150, rng=rng).at(P @ T((0, 0, -.013))), "bolt")
    add(lathe([(0, -.300), (.046, -.300), (.046, -.262), (.060, -.245), (.074, -.205), (.090, -.185), (.092, -.115), (.102, -.100), (.102, -.045), (.112, -.028), (.112, -.012)], 72, r=[0, .003, .008, .01, .01, .006, .006, .006, .006, .004, 0]), "casting", P); addg(flange(.112, .07, .009, 20, .006, 72, rng=rng), P @ T((0, 0, -.108))); addg(flange(.072, .045, .008, 12, .006, 48, rng=rng), P @ T((0, 0, -.300)))
    for x, R0, ra in ((-.070, .100, (.012, .034)), (-.150, .088, (.010, .028))):             # spiral casings: tubes that grow round the pump
        a = np.linspace(0, 1.9 * np.pi, 60); add(tube(np.stack([0 * a + x, R0 * np.cos(a + .6), R0 * np.sin(a + .6)], 1) + o, np.linspace(*ra, 60), 18), "casting")
    for k in range(18): a = np.radians(20 * k); add(box(.030, .0035, .016, .0007).at(T(o + (-.200, .083 * np.cos(a), .083 * np.sin(a)), np.stack([X, np.r_[0, -np.sin(a), np.cos(a)], np.r_[0, np.cos(a), np.sin(a)]], 1))), "casting")
    add(prism(rect(.235, .30), .059, .004, r=.045, hr=.01).at(T((.005, .144, -.275), frame(Y, X))), "casting"); add(capscrew(.0065).at(np.array([T((.005 + x, .2035, -.275 + z), frame(Y, X)) for x, z in [(s * .098, t) for s in (-1, 1) for t in np.linspace(-.115, .115, 6)] + [(t, s * .132) for s in (-1, 1) for t in np.linspace(-.06, .06, 4)]])), "bolt")
    b = np.array([.02, -.235, -.255]); Q = AX(b); add(lathe([(0, -.16), (.050, -.16), (.052, -.10), (.072, -.085), (.078, -.02), (.090, -.012), (.090, .012), (.078, .02), (.070, .085), (.056, .11), (.040, .19), (.040, .24)], 64, r=[0] + [.005] * 10 + [0]), "casting", Q); add(ringbolts(.084, 16, .0055, .012, rng=rng), "bolt", Q); addg(flange(.064, .040, .008, 10, .006, 48, rng=rng), Q @ T((0, 0, .245))); a = np.linspace(0, 1.8 * np.pi, 50); add(tube(np.stack([0 * a + .045, .074 * np.cos(a), .074 * np.sin(a)], 1) + b, np.linspace(.010, .026, 50), 16), "casting"); add(box(.16, .06, .20, .004, .01).move(.0, -.165, -.275), "casting")
    # big ducts
    add(tube(curve([(.176, .252, -.265), (.225, .236, -.275), (.262, .222, -.330), (.235, .200, -.405), (.165, .185, -.432), (.110, .150, -.430), (.07, .095, -.425)], 9), np.interp(np.linspace(0, 1, 55), [0, .5, 1], [.050, .040, .046]), 28), "dcast"); addg(flange(.070, .05, .009, 14, .006, 56, rng=rng), AX((.180, .252, -.265))); addg(flange(.062, .042, .008, 12, .006, 48, rng=rng), place((.165, .185, -.432), (-1, -.3, 0), Z))
    add(tube(curve([(.062, .300, -.195), (.066, .300, -.150), (.070, .290, -.080), (.072, .282, -.012)], 8), np.interp(np.linspace(0, 1, 25), [0, .35, 1], [.052, .046, .025]), 28), "dcast"); addg(flange(.055, .026, .0085, 10, .006, 48, rng=rng), place((.072, .281, .0), (0, -.08, 1), X))
    U = bend([(.072, .280, .008), (.074, .272, .215), (-.262, .282, .215), (-.300, .235, -.085), (-.215, .235, -.180)], [.0, .085, .085, .07, 0], 6); add(tube(U, .031, 28), "tube"); addg(flange(.050, .031, .007, 10, .005, 48, rng=rng), place(U[len(U) // 2], U[len(U) // 2 + 1] - U[len(U) // 2], Z))
    V = bend([(-.150, .225, -.175), (-.185, .20, -.02), (-.155, .165, .115), (-.128, .135, .165)], .06, 8); add(tube(V, .023, 24), "tube"); addg(flange(.040, .024, .006, 8, .005, 40, rng=rng), place(V[len(V) // 2 + 2], V[len(V) // 2 + 3] - V[len(V) // 2 + 2]))
    W_ = bend([(.137, -.079, -.318), (.235, -.135, -.330), (.300, .02, -.300), (.285, .16, -.215), (.17, .25, -.20)], .07, 8); add(tube(W_, .027, 24), "tube"); addg(flange(.044, .027, .007, 8, .0055, 40, rng=rng), place(W_[4], W_[5] - W_[4]))
    L = bend([(.262, -.235, -.255), (.335, -.235, -.255), (.345, -.22, -.42), (.20, -.17, -.47), (.10, -.075, -.44)], .065, 8); add(tube(L, .024, 22), "tube")
    # valves and regulators, each on a cast stem that grows out of the machine
    for p, d, r, h, foot in (((-.150, .125, -.415), (-.1, .25, -1), .050, .19, (-.080, .115, -.365)), ((.105, .155, -.455), (.1, .35, -1), .052, .17, (.05, .08, -.40)), ((.300, .075, -.375), (.8, .3, -.8), .047, .15, (.20, .20, -.33)), ((-.300, .150, -.330), (-1, .55, .15), .058, .13, (-.20, .20, -.29)), ((.06, -.255, -.40), (.1, -.5, -1), .050, .17, (.03, -.20, -.29)), ((-.205, -.120, -.40), (-.6, -.4, -1), .044, .16, (-.12, -.06, -.35)), ((-.175, -.215, -.20), (-1, -.5, .2), .042, .14, (-.06, -.20, -.24)), ((.235, -.09, -.13), (1, -.2, .35), .036, .12, (.128, -.056, -.20))):
        d = unit(d); addg(valve(r, h, rng), place(p, d, X if abs(d[0]) < .7 else Y)); q = np.array(p); add(tube(curve([q + d * .004, q - d * .03, (q - d * .05) * .45 + np.array(foot) * .55, foot], 7), np.linspace(r * .80, r * .62, 22), 20), "casting")
    def boxed(w, h, t, n, M, L, **k):
        addg(unit_box(w, h, t, rng, n, **k), M); post = lathe([(.0075, -L), (.0075, -.004), (.011, -.004), (.011, .001)], 12, r=[0, .0005, .0005, 0], n=1); add(post.at(np.array([T((x * (w / 2 - .02), y * (h / 2 - .02), 0)) for x in (-1, 1) for y in (-1, 1)])), "steel", M)
    boxed(.20, .14, .085, 5, place((-.225, .015, -.20), (-1, .05, .05), Z), .090, mat="casting"); boxed(.13, .10, .06, 3, place((.150, -.170, -.135), (.8, -1, .1), Z), .078, mat="casting"); boxed(.11, .075, .05, 3, place((-.02, .372, -.40), (0, 1, -.15), X), .19)
    # small pipes from fitting to fitting: out, round the engine in an arc of their own, in again
    S = [np.array(p) for p in ((-.15, .20, -.55), (-.20, .12, -.50), (.13, .22, -.56), (.17, .13, -.52), (.36, .10, -.44), (.34, .13, -.36), (-.38, .20, -.31), (-.36, .13, -.36), (.08, -.33, -.50), (-.27, -.18, -.52), (-.28, -.26, -.18), (.31, -.10, -.09), (-.05, .345, -.27), (.10, .345, -.28), (.02, .32, -.34), (-.12, .33, -.20), (.12, .24, -.40), (-.02, -.16, -.45), (.18, -.10, -.40), (-.12, -.09, -.44), (.0, .19, -.44), (-.21, .28, -.27), (.14, -.24, -.18), (-.08, -.30, -.22))]
    inv = np.linalg.inv(SET); V = np.concatenate([q.pos for q, m in c.parts]) @ inv[:3, :3].T + inv[:3, 3]; rv, av, zv = np.hypot(V[:, 0], V[:, 1]), np.degrees(np.arctan2(V[:, 1], V[:, 0])) % 360, V[:, 2]; ok = (zv > -.60) & (zv < .16) & (rv < .44); H = np.zeros((72, 38)); np.maximum.at(H, ((av[ok] // 5).astype(int) % 72, ((zv[ok] + .60) // .02).astype(int)), rv[ok])
    def hug(a_, z, wa=3, wz=2): i, j = int(a_ % 360 // 5), int(np.clip((z + .60) // .02, 0, 37)); return max(H[np.arange(i - wa, i + wa + 1) % 72][:, max(j - wz, 0):j + wz + 1].max(), .16)
    used = 0
    for k in range(260):
        i, j = rng.choice(len(S), 2, replace=False); p, q = S[i] + rng.normal(0, .012, 3), S[j] + rng.normal(0, .012, 3); ap, aq = np.degrees(np.arctan2(p[1], p[0])), np.degrees(np.arctan2(q[1], q[0])); da = (aq - ap + 180) % 360 - 180
        if abs(da) > 80 or np.linalg.norm(p - q) < .08: continue
        d = rng.choice([.0064, .0095, .0127], p=[.55, .32, .13]); lay = .006 + .011 * (used % 3); zm = rng.choice([p[2], q[2], rng.uniform(-.50, -.14)]); m = max(1, int(np.ceil(abs(da) / 26))); at = lambda a_, z: pol(hug(a_, z) + lay + d / 2, a_, z); arc = [at(ap + da * t, zm) for t in np.linspace(0, 1, m + 1)]
        pts = [p, at(ap, p[2])] + ([] if abs(zm - p[2]) < .03 else [arc[0]]) + arc[1:-1] + ([] if abs(zm - q[2]) < .03 else [arc[-1]]) + [at(aq, q[2]), q]; addg(pipe(pts, d, d * 2.8, 10)); used += 1
        if rng.uniform() < .4: addg(valve(.013, .042, rng, 16, 4), place(p, rng.normal(size=3) * .5 + unit(np.r_[p[:2], 0]) * 1.5))
        if used > 12: break
    # cables: from plugs on valves and boxes up to a trunk that leaves for the tank
    trunk = [np.array(v) for v in ((-.20, .30, -.62), (.22, .24, -.66), (.05, -.33, -.62))]
    for k in range(14):
        p = S[rng.integers(len(S))] + rng.normal(0, .03, 3); p[:2] *= max(1, .19 / np.hypot(p[0], p[1])); tr = trunk[rng.integers(3)] + rng.normal(0, .02, 3); r0 = unit(np.r_[p[:2], 0]); path = curve([p, p + r0 * .05 + (0, 0, .015), p + r0 * .085 + (0, 0, -.05), np.r_[unit((p + tr)[:2]) * max(np.linalg.norm((p + tr)[:2]) / 2 + rng.uniform(.05, .11), .24), (p + tr)[2] / 2], tr, tr + (0, 0, -.12)], 10); r = rng.choice([.003, .0045, .006]); addg(bundle(path, r, int(rng.choice([1, 3, 4])), tie=.10, rng=rng, mats=("wire", "wire", "wire2", "wire3")[rng.integers(3):][:2])); addg(connector(max(.012, r * 3)), place(p, r0))
    # rods that steer the bell: electric cylinders from the tank to the big ring
    for a, b0 in ((232, 226), (308, 314)):
        p, q = pol(.452, a, .532), DOME(b0, .80, .10); d = unit(q - p); L_ = np.linalg.norm(q - p); up = np.cross(d, Z); g = Group(); M = place(p, d, up); g.add(rod_end(.015), M); g.put(lathe([(.0125, .03), (.0125, .40)], 28), "tube", M); g.put(lathe([(0, .38), (.019, .38), (.023, .385), (.030, .41), (.030, .46), (.036, .465), (.036, .63), (.033, .635), (.033, .70), (.038, .705), (.038, .735), (.026, .75), (.0165, .79), (.0165, L_ - .03), (0, L_ - .03)], 40, r=.002, n=2), "casting", M); g.put(ringbolts(.033, 8, .005, .7355, rng=rng), "bolt", M); g.put(ringbolts(.0265, 6, .004, 0, rng=rng).at(T((0, 0, .408), rot(X, 180))), "bolt", M); g.add(rod_end(.018), M @ T((0, 0, L_), rot(X, 180))); g.put(box(.062, .072, .15, .004, .01), "casting", M @ T((.056, 0, .56))); g.add(connector(.022), M @ T((.065, 0, .485), rot(X, 180))); g.put(capscrew(.004).at(np.array([T((.087, y * .028, .56 + z), frame(X)) for y in (-1, 1) for z in (-.06, 0, .06)])), "bolt", M); addg(g); addg(clevis(.016, .015), place(p, unit(d - Z * .0), up) @ T((0, 0, 0), rot(X, 180))); addg(clevis(.019, .018), place(q, -d, up) @ T((0, 0, 0), rot(X, 180)))

RD, DD = 1.505, .98
def DOME(phi, r, h=0.):
    """point over the bottom of the tank: azimuth, distance from the axis, height off the skin"""
    phi, r, h = np.broadcast_arrays(np.asarray(phi, float), np.asarray(r, float), np.asarray(h, float)); s = np.sqrt(np.maximum(1 - (r / RD) ** 2, 1e-4)); n = np.stack([r / RD ** 2, s / DD], -1); n /= np.linalg.norm(n, axis=-1, keepdims=True); rr = r + h * n[..., 0]; return np.stack([rr * np.cos(np.radians(phi)), rr * np.sin(np.radians(phi)), RING + .04 + DD * s + h * n[..., 1]], -1)
def DN(phi, r): return unit(DOME(phi, r, 1.) - DOME(phi, r, 0.))


SOOT = [(DOME(p, 1.30, .05), .34, .9) for p in (45, 135, 225, 315)] + [(np.array([0, 0, -.75]), .55, .55)]
def soot(p):
    """0 clean, 1 black: under the small thrusters and round the engine, in streaks"""
    v = np.zeros(p.shape[:-1])
    for q, r, a in SOOT: v = np.maximum(v, a * np.exp(-(np.linalg.norm(p - q, axis=-1) / r) ** 2))
    n = np.sin(p[..., 0] * 23 + 3 * np.sin(p[..., 1] * 9)) * np.sin(p[..., 1] * 19 + 2) * .3 + .75; return np.clip(v * n, 0, 1)
def with_soot(g): g.uv = np.stack([soot(g.pos), 0 * g.pos[:, 0]], 1); return g

def dome():
    q = np.r_[np.linspace(.05, 1.49, 14)][::-1]; add(lathe(np.stack([q, DOME(0, q)[:, 2] - .02], 1), 72, smooth=60), "steel"); add(lathe([(1.484, RING + .035), (1.466, float(DOME(0, 1.466)[2]) + .002)], 144), "steel"); G = []; n = 6
    for k in range(n):                                        # six blankets of the outer skin
        rr = np.linspace(.30, 1.465, 86); ph = np.linspace(360 / n * k, 360 / n * (k + 1), 100) + 8; b = DOME(ph[None], rr[:, None]); nn = DN(ph[None], rr[:, None]); pin = np.zeros(b.shape[:2], int); pin[[0, 1, -1, -2]] = 1; pin[:, [0, -1]] = 1
        for i, j in ((30, 33), (30, 66), (58, 25), (58, 50), (58, 75)): i += rng.integers(-5, 5); j += rng.integers(-6, 6); pin[i - 1:i + 2, j - 1:j + 2] = 1
        cut = 34 + (k * 11) % 22; pin[cut] = 1; x = drape(b, nn, pin, excess=.007, thick=.012, lift=.045, bend=.5, seed=60 + k, creases=((.30, .015), (.11, .005)), steps=220); x = crisp(x, nn, pin, k, ((.085, .0052), (.034, .0021))); add(with_soot(thin(sheet(x, nn), .55)), "blanket"); G.append((x, nn)); q = x[cut - 2:cut + 3] + nn[cut - 2:cut + 3] * .0008; add(with_soot(sheet(q, nn[cut - 2:cut + 3])), "tape")
        for _ in range(5): i, j = rng.uniform(8, 74), rng.uniform(12, 88); a_ = rng.uniform(0, 6.28); l_ = rng.uniform(3, 9); add(with_soot(tape(x, nn, (i, j), (i + l_ * np.sin(a_), j + l_ * np.cos(a_)), rng.choice([.038, .05, .075]), .0010, rng=rng)), "tape")
        for i, j in zip(*np.where(pin[4:-4, 4:-4][1:-1, 1:-1] == 1)): 
            if pin[i + 4, j + 5] and pin[i + 6, j + 5] and pin[i + 5, j + 4] and pin[i + 5, j + 6]: add(button(.022), "steel", place(x[i + 5, j + 5] + nn[i + 5, j + 5] * .0005, nn[i + 5, j + 5]))
    for k in range(n):                                        # tape over the seams
        (l, nl), (r, nr) = G[k], G[(k + 1) % n]; w = 3; p = np.concatenate([l[:, -1 - w:], r[:, 1:w + 1]], 1); m = np.concatenate([nl[:, -1 - w:], nr[:, 1:w + 1]], 1); p = p + m * .0009; add(with_soot(sheet(p, m)), "tape")
    a = np.linspace(0, 360, 241); prof = [(1.448, .000), (1.448, .016), (1.470, .018), (1.470, .002)]                 # hoop that holds the edge of the blankets
    z0 = float(DOME(0, 1.46)[2]) - .003; add(lathe([(1.444, z0 + .004), (1.470, z0 - .014), (1.472, z0 + .006), (1.448, z0 + .024)], 180, r=.001, n=1, closed=True), "steel"); add(ringbolts(1.459, 72, .006, 0, washer=False).at(T((0, 0, z0 + .0155))), "bolt")
    # frame that carries the engine: cone of ribs from the tank to the gimbal
    zt, r1 = -.738, .34; zb = float(DOME(0, r1)[2]) + .01; add(lathe([(.075, zt), (.115, zt), (r1, zb), (r1 + .045, zb), (r1 + .045, zb - .006)][::-1], 96, r=[0, .002, .01, .006, 0], n=2), "casting"); add(ringbolts(r1 + .030, 48, .007, zb, rng=rng), "bolt")
    u = np.linspace(0, 1, 46)[:, None]; ph = np.linspace(0, 360, 140)[None]; r_ = .118 + u * (r1 + .004 - .118); z_ = zt - .008 + u * (zb + .012 - zt); b = pol(r_, ph, z_ + 0 * ph); nn = np.broadcast_to(unit(np.stack([np.cos(np.radians(ph)) * (zt - zb), np.sin(np.radians(ph)) * (zt - zb), 0 * ph + (r1 - .118)], -1)), b.shape) * 1.; nn[..., :2] = np.abs(nn[..., :2]) * np.sign(b[..., :2]); nn[..., 2] = np.abs(nn[..., 2]); pin = np.zeros(b.shape[:2], int); pin[[0, 1, -1, -2]] = 1; pin[:, [0, -1]] = 1; pin[22] = 1      # the cone wears a blanket too
    x = drape(b, nn, pin, excess=.014, thick=.006, lift=.032, bend=.45, seed=90, creases=((.12, .010), (.05, .003)), steps=200); x = crisp(x, nn, pin, 91, ((.045, .0022), (.02, .0008))); add(with_soot(thin(sheet(x, nn), .6)), "blanket")
    for row, w in ((1, .02), (22, .022), (44, .02)): i = max(row - 1, 0); q = x[i:i + 3] + nn[i:i + 3] * .0012; add(with_soot(sheet(q, nn[i:i + 3])), "tape")
    q = np.concatenate([x[:, -4:], x[:, 1:4]], 1) + np.concatenate([nn[:, -4:], nn[:, 1:4]], 1) * .0011; add(with_soot(sheet(q, np.concatenate([nn[:, -4:], nn[:, 1:4]], 1))), "tape")

def cover(R_, rng_seed, window=None):
    """loose white cover round a pressure bottle; axis z through its bosses; window: (lat0, lat1, lon0, lon1) left open"""
    la, lo = np.radians(np.linspace(-84, 84, 60)), np.radians(np.linspace(0, 360, 118)); n = np.stack([np.cos(la)[:, None] * np.cos(lo), np.cos(la)[:, None] * np.sin(lo), np.broadcast_to(np.sin(la)[:, None], (60, 118))], -1); pin = np.zeros((60, 118), int); pin[[0, 1, -1, -2]] = 1; pin[:, [0, -1]] = 1; pin[29:31] = 1; pin[:, 58:60] = 1
    x = drape(n * R_, n, pin, excess=.012, thick=.006, lift=.03, bend=.5, seed=rng_seed, creases=((.20, .007), (.07, .003)), steps=200); x = crisp(x, n, pin, rng_seed, ((.055, .0048), (.022, .0018))); o = sheet(x, n); g = Group()
    if window:                                                # cut along the cells of the grid, and turn the edge in
        i0, i1 = (int(round((v + 84) / 168 * 59)) for v in window[:2]); j0, j1 = (int(round(v / 360 * 117)) for v in window[2:]); I_, J_ = np.meshgrid(np.arange(59), np.arange(117), indexing="ij"); keep = ~((I_ >= i0) & (I_ < i1) & (J_ >= j0) & (J_ < j1)); i, j = I_[keep], J_[keep]; k = i * 118 + j; q = sheet(x, n); up = q.tri[0][1] == 1; t = np.concatenate([np.stack([k, k + 1, k + 119], 1), np.stack([k, k + 119, k + 118], 1)]); o = Part(q.pos, q.nrm, t if up else t[:, ::-1])
        rim = [(i0, j) for j in range(j0, j1)] + [(i, j1) for i in range(i0, i1)] + [(i1, j) for j in range(j1, j0, -1)] + [(i, j0) for i in range(i1, i0, -1)]; e = np.array([x[a] for a in rim]); d = unit(e); low = d * (R_ - .001); m = unit(e.mean(0) - e); g_ = np.stack([e, low]); g_ = np.concatenate([g_, g_[:, :1]], 1); g.put(sheet(g_, np.broadcast_to(np.concatenate([m, m[:1]]), g_.shape)), "cover")
    g.put(o, "cover"); g.put(lathe(np.stack([(R_ - .002) * np.cos(np.radians(np.linspace(-90, 90, 26))), (R_ - .002) * np.sin(np.radians(np.linspace(-90, 90, 26)))], 1), 52, smooth=60), "bottle")
    def strip(lat, lon, w, off=.0012): c_, s_ = np.radians(lat), np.radians(lon); p = np.stack([np.cos(c_) * np.cos(s_), np.cos(c_) * np.sin(s_), np.sin(c_)], -1); t = np.gradient(p, axis=0); b = unit(np.cross(p, t)); q = np.stack([(p + b * f * w / R_) for f in np.linspace(-.5, .5, 5)], 1); q = unit(q) * (R_ + .0085 + off); return sheet(q, unit(q))
    for l0 in (0, 178): t = np.linspace(-82, 82, 60); g.put(strip(t, 0 * t + l0, .05), "covertape")
    t = np.linspace(0, 360, 118); g.put(strip(0 * t, t, .05, .0018), "covertape")
    if window:
        for l in np.linspace(window[2], window[3], 5): t = np.linspace(window[0] - 3, window[1] + 3, 16); g.put(strip(t, 0 * t + l, .022, -.0020), "covertape")
        for l in np.linspace(window[0], window[1], 3): t = np.linspace(window[2] - 3, window[3] + 3, 26); g.put(strip(0 * t + l, t, .022, -.0010), "covertape")
    for s_ in (-1, 1): g.add(Group().put(lathe([(.055, -.02), (.055, .012), (.030, .016), (.030, .045), (.018, .047), (.018, .06), (0, .06)], 32, r=[0] + [.002] * 5 + [0]), "steel").put(ringbolts(.044, 8, .006, .012, rng=rng), "bolt").put(nut(.0127, .03).at(T((0, 0, .06))), "fitting"), T((0, 0, s_ * R_), rot(X, 0 if s_ > 0 else 180)))
    return g

def wrapped(path, r, seed, mat="blanket", seg=26):
    """pipe in crumpled foil with tape wound round it"""
    p = np.asarray(path, float); L = np.r_[0, np.cumsum(np.linalg.norm(np.diff(p, axis=0), axis=1))]; n = int(L[-1] / .013); s_ = np.linspace(0, L[-1], n); p = np.stack([np.interp(s_, L, p[:, k]) for k in range(3)], 1); g = np.random.default_rng(seed); a = np.linspace(0, 2 * np.pi, seg + 1); P_ = np.stack(np.meshgrid(a * r, s_), -1); f = sum(h * facets(P_, sp, g) for sp, h in ((.06, .0035), (.025, .0016))); f[:, -1] = f[:, 0]; f[:, -2] = f[:, 1] * .5 + f[:, -2] * .5; t, u, v = frames(p); rr = r + f; q = p[:, None] + (u[:, None] * np.cos(a)[None, :, None] + v[:, None] * np.sin(a)[None, :, None]) * rr[..., None]; add(with_soot(loft(q[:, :-1])), mat)
    for z in np.arange(.10, L[-1], .23): i = int(z / L[-1] * n); w = q[max(i - 1, 0):i + 3]; c_ = p[max(i - 1, 0):i + 3][:, None]; add(with_soot(loft((c_ + (w - c_) * (1 + .0012 / r))[:, :-1])), "tape")

def on_dome(phi, r, h=0., spin=0.): return T(DOME(phi, r, h), frame(DN(phi, r), np.cross(DN(phi, r), pol(1, phi, 0))) @ rot(Z, spin))
def equipment():
    # helium bottles left and right in front, hydrazine bottle behind
    for phi, r, seed, win in ((52, .97, 7, (-38, 24, 205, 318)), (126, .95, 8, (-24, 38, 190, 300))):
        R_ = .325; q = DOME(phi, r, R_ + .075); ax = unit(np.cross(DN(phi, r), pol(1, phi, 0))); M = place(q, ax, -DN(phi, r)); addg(cover(R_, seed, win), M)
        for s_ in (-1, 1):
            e = q + ax * s_ * (R_ + .03)
            for d in (-.17, .17): f = DOME(phi + np.degrees(d / r) + s_ * np.degrees((R_ - .05) / r), r + d * .5, .012); addg(strut(f, e, .013, up=DN(phi, r)))
        for s_ in (-1, 1): f = DOME(phi + s_ * 12, 1.40, .01); addg(strut(f, q + ax * s_ * (R_ + .02) + DN(phi, r) * .02, .014, up=DN(phi, r)))
    q = DOME(212, .86, .40); addg(cover(.29, 9), place(q, DN(212, .86), Z)); 
    for k in range(6): a = 60 * k; F = place(q, DN(212, .86), Z)[:3, :3]; addg(strut(DOME(212 + 22 * np.cos(np.radians(a)), .86 + .33 * np.sin(np.radians(a)), .012), q + F @ (pol(.305, a + (15 if k % 2 else -15) + 90, -.02)), .012))
    add(lathe([(.300, -.012), (.312, -.012), (.312, .012), (.300, .012)], 72, r=.001, n=1, closed=True).at(place(q, DN(212, .86), Z)), "steel")
    # feed ducts: hydrogen in foil from the tank's side, oxygen bare with bellows from the middle
    pump = np.array([-.318, .252, -.265]); H2 = curve([DOME(172, 1.49, .12), DOME(172, 1.30, .15), DOME(170, 1.02, .17), DOME(165, .80, .22), (-.60, .25, -.72), (-.55, .245, -.50), (-.50, .240, -.33), (-.425, .252, -.268)], 12); wrapped(H2, .066, 4); M = place(H2[-1], (1, 0, 0), Z); add(with_soot(lathe([(.070, -.03), (.0705, -.004), (.055, .010), (.046, .010)], 40, r=.002, n=2).at(M)), "tape"); add(bellows(.050, .075, 7, .16), "steel", M @ T((0, 0, .045))); addg(flange(.072, .046, .008, 12, .006, 48, rng=rng), M @ T((0, 0, .092)))
    O2 = curve([DOME(318, .42, .0), DOME(318, .43, .10), (.40, -.30, -.70), (.41, -.27, -.50), (.40, -.245, -.36), (.345, -.235, -.262)], 10); add(tube(O2[14:], .047, 28), "tube"); add(bellows(.047, .10, 9, .15), "steel", place(O2[9], O2[10] - O2[8])); addg(flange(.066, .046, .008, 12, .006, 48, rng=rng), place(O2[15], O2[16] - O2[14])); add(tube(O2[:16], .046, 24), "steel"); add(tube([(.350, -.235, -.262), (.268, -.235, -.255)], .046, 28), "steel")
    # grey boxes on brackets
    B = []
    for phi, r, w, h, t, n, spin in ((90, 1.27, .26, .17, .09, 6, 0), (20, 1.22, .30, .20, .10, 6, 12), (4, .92, .22, .20, .08, 5, -20), (335, 1.18, .34, .24, .12, 7, 5), (284, 1.05, .28, .22, .11, 6, 0), (262, 1.30, .22, .16, .10, 5, 8), (150, 1.30, .20, .15, .08, 4, 0), (190, 1.27, .24, .18, .10, 5, 10), (242, .55, .2, .16, .09, 5, 0), (88, .70, .18, .14, .08, 4, 0)):
        M = on_dome(phi, r, .070, spin); pl = []; addg(unit_box(w, h, t, rng, n, mat="box", plugs=pl), M); B.append((M, h, pl)); post = lathe([(.012, -.062), (.012, .001)], 14); add(post.at(np.array([T((x * (w / 2 - .03), y * (h / 2 - .03), 0)) for x in (-1, 1) for y in (-1, 1)])), "steel", M); add(prism(rect(w * .5, h * .4), .0006, .0002, z=t + .0016), "label", M)
    for M, h, pl in B:                                        # from every plug a cable down to the skin, where they gather
        end = np.array([rng.uniform(-.05, .05), h / 2 + rng.uniform(.14, .20), -.030])
        for q, r_ in pl: r_ = min(max(r_, .003), .006); e = end + rng.normal(0, .010, 3); k_ = curve([q, q + (0, .022, 0), (q + e) / 2 + (0, .025, .018), e + (0, 0, .010), e + (rng.uniform(-.09, .09), .06, -.004), e + (rng.uniform(-.16, .16), .13, -.012)], 7); addg(bundle(k_, r_, int(rng.choice([1, 1, 3])), tie=.10, rng=rng, mats=[("wire",), ("wire", "wire2"), ("wire3",), ("wire2",)][rng.integers(4)], seg=6), M)
    # cables on the tank: looms from box to box and to the engine, clamped to the skin
    P_ = [(90, 1.12), (20, 1.08), (4, .78), (335, 1.02), (284, .90), (262, 1.17), (150, 1.18), (190, 1.13), (242, .45), (88, .60), (60, 1.40), (120, 1.42), (300, 1.42), (240, 1.41), (178, 1.42), (350, 1.40), (75, .42), (280, .42)]; near = lambda a_, b_: abs((a_ - b_ + 180) % 360 - 180)
    done = 0
    for k in range(300):
        i, j = rng.choice(len(P_), 2, replace=False); (a0, r0), (a1, r1) = P_[i], P_[j]; da = (a1 - a0 + 180) % 360 - 180
        if abs(da) > 95 or abs(da) + abs(r1 - r0) * 40 < 14: continue
        m = 9; f = np.linspace(0, 1, m); w = rng.normal(0, .035, m); w[[0, -1]] = 0; mid = rng.uniform(-.12, .12); rr = np.clip(r0 + (r1 - r0) * f + w + mid * np.sin(np.pi * f), .4, 1.44); aa = a0 + da * f + rng.normal(0, 1.2, m); r_ = rng.choice([.006, .009, .013, .018], p=[.3, .35, .25, .1]); hh = np.full(m, .045) + rng.uniform(0, .018, m); hh[[0, -1]] = .085; path = curve(DOME(aa, rr, hh), 9); addg(bundle(path, r_, int({.006: 1, .009: 3, .013: 5, .018: 7}[r_]), tie=.16, rng=rng, mats=[("wire", "wire", "wire2"), ("wire3", "wire3", "wire"), ("wire2", "wire"), ("wire",)][rng.integers(4)], seg=5)); done += 1
        for z in range(1, m - 1, 2): q = DOME(aa[z], rr[z], 0.); l_ = hh[z] - r_ * .6 + .014; add(box(.022, .014, l_, .001), "steel", T(q + DN(aa[z], rr[z]) * (l_ / 2 - .014), frame(DN(aa[z], rr[z]))))
        if done >= 16: break
    # gas lines, bare
    for k in range(9):
        a0, a1 = rng.uniform(0, 360), rng.uniform(40, 110) * rng.choice([-1, 1]); r0, r1 = rng.uniform(.9, 1.42), rng.uniform(.5, 1.42); f = np.linspace(0, 1, 6); d = rng.choice([.0095, .0127, .019]); hh = np.r_[.03, .05, .055, .055, .05, .03]; g = pipe(DOME(a0 + a1 * np.round(f * 2.5) / 2.5, r0 + (r1 - r0) * f, hh), d, d * 3.5, 10); addg(g)
    # vent pipe, open
    V = bend([DOME(28, 1.0, .02), DOME(28, 1.0, .16), (.62, .30, -.60), (.66, .31, -.34)], .09, 8); add(tube(V, .029, 24), "tube"); M = place(V[-1], V[-1] - V[-2]); add(lathe([(.029, -.002), (.036, .0), (.036, .012), (.027, .012), (.027, -.10)], 32, r=.0008, n=1), "steel", M); add(lathe([(.027, -.09), (0, -.09)], 24), "dark", M)
    # small hydrazine thrusters, four groups on the rim
    for phi in (45, 135, 225, 315):
        M = on_dome(phi, 1.385, .05); addg(unit_box(.20, .13, .07, rng, 3, lid=False, mat="box"), M); g = Group()
        for x, tilt in ((-.06, (0, 24)), (0, (0, 0)), (.06, (0, -24)), (.03, (-40, 0))):
            N1 = T((x, .015, .07), rot(Y, -tilt[1]) @ rot(X, tilt[0])); g.put(lathe([(.016, 0), (.016, .018), (.010, .022), (.009, .040), (.007, .046), (.012, .060), (.0205, .095), (.0225, .110), (.0215, .110), (.0115, .062), (.0055, .046), (0, .044)], 20, r=[0, .001, .001, .001] + [0] * 8, smooth=50), "hot", N1); g.put(ringbolts(.0135, 4, .003, .018), "bolt", N1)
        addg(g, M)

def tank():
    # ring where the booster's adapter was cut off, rows of bolts, torn edge of the separation joint
    z = RING; add(lathe([(1.462, z + .062), (1.488, z + .062), (1.488, z + .040), (1.520, z + .036), (1.520, z + .012), (1.545, z + .008), (1.545, z - .022), (1.532, z - .026), (1.532, z - .085), (1.542, z - .090), (1.542, z - .105), (1.50, z - .105)][::-1], 180, r=.0012, n=1), "steel")
    for zz, n, d in ((-.040, 120, .007), (-.070, 120, .007)): add(rivet(.011, .42, 7, 1).at(np.array([T(pol(1.532, 3 * k, z + zz), frame(pol(1, 3 * k, 0), Z)) for k in range(n)])), "bolt")
    e = np.random.default_rng(12); a = np.linspace(0, 2 * np.pi, 721); lip = .062 + .012 + .004 * e.random(721) + .003 * np.sin(a * 60); lip[-1] = lip[0]; ro, ri = 1.4865, 1.4835; ring_ = lambda r, h: np.stack([r * np.cos(a), r * np.sin(a), z + h], -1); add(loft(np.stack([ring_(ro, 0 * a + .055), ring_(ro, lip), ring_(ri, lip - .0004), ring_(ri, 0 * a + .055)])[:, :-1]), "steel")
    # foam on the tank: sprayed, a little uneven, browned by the sun; raceways, vent, front end
    zs = np.linspace(z - .105, z - 8.10, 54); a = np.linspace(0, 2 * np.pi, 161); nz = smooth_noise((54, 161), 30, e) * .0016 + smooth_noise((54, 161), 8, e) * .002; nz[:, -1] = nz[:, 0]; nz[[0, -1]] = 0; R_ = 1.526 + nz + .006 * (np.abs((zs + 9.2) % 2.3 - 1.15) < .05)[:, None]; p = np.stack([R_ * np.cos(a), R_ * np.sin(a), np.broadcast_to(zs[:, None], R_.shape)], -1)[::-1]; add(loft(p[:, :-1], uv=np.stack([np.broadcast_to(a * 1.526, R_.shape), p[..., 2]], -1)), "foam")
    for phi, w, h in ((63, .26, .085), (243, .16, .06), (190, .11, .05)):
        q = [(-w / 2 - .03, 0), (w / 2 + .03, 0), (w / 2 + .03, .004), (w / 2 + .003, .006), (w / 2 - .010, h), (-w / 2 + .010, h), (-w / 2 - .003, .006), (-w / 2 - .03, .004)]; rq = [0, 0, .001, .004, .016, .016, .004, .001]; L_ = 7.55; M = T(pol(1.524, phi, z - .3), np.stack([np.cross(pol(1, phi, 0), -Z), pol(1, phi, 0), -Z], 1)); add(prism(q, L_, .0015, r=rq), "race", M); xs = (w / 2 + .018); add(rivet(.006, .3, 6, 1).at(np.array([T((s_ * xs, .0042, zz), frame(Y, X)) for s_ in (-1, 1) for zz in np.arange(.05, L_, .16)])), "bolt", M)
        for zz in np.arange(.9, L_, 1.1): add(prism([(x * 1.01, y * 1.03 + (.001 if y else 0)) for x, y in q], .05, .001, r=rq, z=zz), "steel", M)
    for k in range(20):                                      # closed-out places in the foam, pads under brackets
        w, h = e.uniform(.08, .42), e.uniform(.06, .30); phi, zz = e.uniform(0, 360), z - e.uniform(.4, 7.65); q = rrect(w / 2, h / 2, .02, 4, (5, 3)); rows = []
        for g_, o_ in ((0, -.016), (0, .004), (.004, .0065), (.03, .0068)): v = q * (1 - g_ / max(np.abs(q).max(), .02)); r_ = 1.529 + o_; rows.append(np.stack([r_ * np.cos(np.radians(phi) + v[:, 0] / 1.529), r_ * np.sin(np.radians(phi) + v[:, 0] / 1.529), zz + v[:, 1]], -1))
        add(loft(rows, caps=(False, True)), "foam")
    zf = z - 8.10; add(lathe([(1.526, zf), (1.545, zf - .01), (1.545, zf - .07), (1.52, zf - .08), (.86, zf - .98), (.86, zf - 1.05), (.80, zf - 1.05), (.80, zf - .98), (1.44, zf - .10), (0, zf - .35)][::-1], 144, r=.004, n=1, smooth=20), "race"); add(ringbolts(.83, 60, .008, 0).at(T((0, 0, zf - 1.05), rot(X, 180))), "bolt")

if __name__ == "__main__":
    bell(); extension(); chamber(); powerhead(); dome(); equipment(); tank()
    inv = np.linalg.inv(SET)                                  # nothing but its own parts may stand inside the bell
    for q, m in c.parts:
        v = q.pos @ inv[:3, :3].T + inv[:3, 3]; k = (v[:, 2] > -.336) & (v[:, 2] < ZEND) & (np.hypot(v[:, 0], v[:, 1]) < wall(np.clip(v[:, 2], -.34, ZEND)) - .008)
        if k.any(): print("  inside the bell:", m, int(k.sum()), v[k].mean(0).round(3))
    W = lambda *p: [round(float(v), 4) for v in (SET @ np.r_[p, 1.])[:3]]
    for k, v in dict(throat=(0, 0, 0), exit_centre=(0, 0, ZEND), exit_rim=(0, .73, ZEND), chamber_eye=(0, 0, -.27), injector=(0, 0, -.338), joint_of_extension=(0, RTUBE + .02, ZT), turbopump=(0, .25, -.265), gimbal=(0, 0, -.69), helium_bottle=(SET[:3, :3].T @ (0, 0, 0)) + DOME(52, .97, .4), thruster_group=DOME(45, 1.385, .12), tank_ring=(0, 1.53, RING)).items(): c.point(k, W(*v))
    c.extra["frame"] = "y is the long axis: the nozzle opens toward -y (the Earth), the tank goes up to y = 9.16; the origin is the middle of the ring at the tank's end"
    c.extra["shots"] = dict(chamber=dict(eye=W(.012, .004, -.27), at=W(0, 0, 1.5), mm=35, f=16, light=[-.3, -1, .2], idea="from inside the combustion chamber out through the throat: the whole Earth stands in a round iris of tubes, the flash runs up the tubes toward the lens"),
        inside=dict(eye=W(.10, .08, .10), at=W(-.02, -.02, 1.5), mm=24, f=11, light=[-.9, -.8, .3], idea="from the throat along the bell: rings of tubes, then dark carbon, the Earth in the opening"), into=dict(eye=W(.5, .7, 3.3), at=W(0, 0, .7), mm=50, f=11, light=[-.7, -.8, .4], idea="up into the dead engine: grey carbon skirt, the fan of tubes, the black throat, and the rim's shadow cut across them"), aft=dict(eye=W(1.6, 5.2, 3.0), at=W(0, 0, -.6), mm=50, f=16, light=[-1, -.4, .8], idea="the whole tail: wrapped bottles, tank's end and engine, white on one side and gone on the other"), low=dict(eye=W(.9, 2.9, .55), at=W(.05, .25, -.75), mm=35, f=11, light=[-1, -.2, .7], idea="close under the tank's end, among pipes and blankets"),
        portrait=dict(eye=W(.35, 3.4, -.25), at=W(0, 0, .15), mm=50, f=16, light=[-1, .3, .6], idea="engine alone against the city lights: pump, pipes, hoops round the tubes"), head=dict(eye=W(.55, 1.35, -.45), at=W(0, .1, -.27), mm=50, f=11, light=[-1, .3, .6], idea="the turbopump: castings, flanges, pipes, a hundred small different things"), rim=dict(eye=W(.75, 1.05, 1.95), at=W(.12, .42, 1.15), mm=50, f=11, light=[-.5, -.5, 1], idea="along the outside of the carbon skirt to the joint with its bolts"), outside=dict(eye=W(1.6, 2.6, -.2), at=W(0, 0, .72), mm=50, f=11, light=[-1, .3, .5], idea="the bell from outside: hoops over the tubes, joint, carbon"), whole=dict(eye=[16, -8, 27], at=[0, 2.8, 0], mm=50, f=16, light=[-1, -.5, .6], idea="all 12.7 m of it, for scale"))
    for u, w, l, q in (("https://images.nasa.gov/details/KSC-20160812-PH_DNG01_0078", "NASA/Dimitri Gerondidakis (KSC)", "NASA media guidelines", "RL10 on its test stand: tubes, hoops, pipes"), ("https://images.nasa.gov/details/KSC-20160812-PH_DNG01_0258", "NASA/Dimitri Gerondidakis (KSC)", "NASA media guidelines", "bare chamber and bell"), ("https://commons.wikimedia.org/wiki/File:Centaur_upper_stage_being_lifted.jpg", "NASA (17 June 2005)", "public domain", "the tank's end: bottles, blankets, struts, ducts, cables"),
        ("http://l3harris.com/all-capabilities/rl10-engine", "L3Harris, data of the RL10C-1", "reference only", "86 in long, nozzle 57 in"), ("https://ulalaunch.com/docs/default-source/rockets/abc_users_guide_2014.pdf", "ULA, Aft Bulkhead Carrier users' guide", "reference only", "what stands on the tank's end"), ("https://en.wikipedia.org/wiki/Centaur_(rocket_stage)", "Wikipedia", "facts only", "tank 3.05 x 12.68 m"), ("https://www.satcat.com/sats/41867", "Satcat", "facts only", "today's orbit")): c.source(u, w, l, q)
    c.save()
