"""Chandra X-ray Observatory. Built in the telescope's own frame (a, b, c): c runs aft along the optical axis, a along the wings, b toward the
two big engines; c = 0 is the origin of NASA's model, the central plate that carries the mirrors lies at c = .358, the focus 10.0548 m behind it.
At the end everything is turned into the body frame: the telescope looks along -y, at the Earth."""
import sys, time
from kitb import *
import foilb as F
F.THIN = .71

A, B, C = np.eye(3); FULL = "heart" not in sys.argv; t0 = time.time()
c = Craft("chandra", "Chandra X-ray Observatory", what="X-ray telescope of NASA, launched 23 July 1999 on Columbia (STS-93)", still="Its orbit is so high that nothing brakes it: it stays up for centuries, long after it is switched off",
          size=[19.5, 13.8, 5.1], perigee_km=16000, apogee_km=139000, boresight=[0, -1, 0])
IR = c.mat("mirror iridium", "mirror", (.80, .79, .76), .015, 1, "polished to a few atoms, coated with 33 nm of iridium; exact Wolter surfaces with exact normals: keep it a perfect mirror", clean=1)
BR = c.mat("mirror back", "mirror", (.50, .43, .32), .06, 1, "outside of the glass barrels: the metal seen through 2 cm of amber Zerodur", clean=1)
GL = c.mat("mirror rim", "paint", (.36, .42, .46), .38, 0, "finely ground end faces of the glass")
CF = c.mat("carbon", "black", (.012, .012, .013), .38, 0, "graphite epoxy, a little shiny")
BK = c.mat("black", "black", (.020, .020, .021), .62, 0, "black paint on the plates between the mirrors")
ST = c.mat("steel", "metal", (.62, .60, .56), .33, 1, "Invar blocks, screws"); AL = c.mat("aluminium", "metal", (.72, .72, .73), .42, 1); CP = c.mat("copper", "metal", (.78, .44, .28), .35, 1)
WH = c.mat("wire white", "paint", (.72, .71, .66), .42); BL = c.mat("wire blue", "paint", (.05, .10, .35), .4); RD = c.mat("wire red", "paint", (.32, .02, .015), .4)
GR, GF = c.mat("grating frame", "black", (.014, .014, .015), .5), c.mat("grating facets", "mirror", (.80, .62, .30), .12, 1, "gold bars 200 and 400 nm apart on polyimide: iridescent")
PO, PS = c.mat("post collimator", "black", (.026, .026, .027), .55, 0, "optional group: the baffle plates behind the mirrors"), c.mat("post screws", "metal", (.62, .60, .56), .33, 1)
PR, PQ = c.mat("pre collimator", "paint", (.10, .105, .11), .5, 0, "optional group: the baffle plates in front of the mirrors, grey on their sky side"), c.mat("pre screws", "metal", (.62, .60, .56), .33, 1); PB = c.mat("pre black", "black", (.010, .010, .011), .62)
RR, RS = c.mat("rrc body", "metal", (.55, .54, .52), .4, 1, "optional group: the retro-reflector in the middle of the mirrors with its three arms and the periscope"), c.mat("rrc glass", "glass", (.9, .95, .95), .01, 0)
SI = c.mat("silver blanket", "foil", (.93, .93, .91), .13, 1, "silver-Teflon outer layer", crinkle=.5); GO = c.mat("gold blanket", "foil", (.94, .55, .16), .17, 1, "Kapton, aluminised behind", crinkle=.6); BF = c.mat("black blanket", "foil", (.03, .03, .032), .35, 0, "black Kapton", crinkle=.7)

# ---- the mirrors: Wolter I pairs after VanSpeybroeck & Chase, exit cones from the observatory guide
CAP, ZF, SEG = .358, 10.0548, 240; FOCUS = CAP + ZF; LEN, GAP = .84, .020
SHELL = [(3.42, .024), (2.75, .021), (2.42, .0195), (1.80, .016)]        # angle of the exit cone in degrees, wall
class Wolter:
    def __init__(s, deg, wall):
        s.r0 = ZF * np.tan(np.radians(deg)); a = np.radians(deg) / 4; q = np.tan(4 * a); s.P, s.d, s.e, s.wall = ZF * q * np.tan(a), ZF * q * np.tan(a), np.cos(4 * a) * (1 + q * np.tan(3 * a)), wall
    def r(s, cc):
        z = FOCUS - np.asarray(cc, float); p = np.sqrt(np.maximum(s.P ** 2 + 2 * s.P * z + 4 * s.e ** 2 * s.P * s.d / (s.e ** 2 - 1), 0)); h = np.sqrt(np.maximum(s.e ** 2 * (s.d + z) ** 2 - z ** 2, 0)); return np.where(z > ZF, p, h)
    def slope(s, cc, e=1e-4): return (s.r(cc + e) - s.r(cc - e)) / (2 * e)
W = [Wolter(*q) for q in SHELL]
def revolve_exact(cc, r, dr, seg=SEG, inward=True):
    """surface of revolution with the true normals of its curve"""
    t = np.arange(seg + 1) * TAU / seg; cs, sn = np.cos(t)[:, None], np.sin(t)[:, None]; l = np.sqrt(1 + dr ** 2)[None]; s = -1 if inward else 1
    pos = np.stack([r[None] * cs, r[None] * sn, np.broadcast_to(cc[None], (seg + 1, len(cc)))], -1); n = np.stack([s * cs / l, s * sn / l, np.broadcast_to(-s * dr[None] / l, (seg + 1, len(cc)))], -1); o = surface(pos, np.stack(np.broadcast_arrays(t[:, None] * r.mean(), cc[None]), -1), flip=not inward); o.nrm = n.reshape(-1, 3); return o

def barrels():
    for i, w in enumerate(W):
        for front in (True, False):
            c0, c1 = (CAP - GAP - LEN, CAP - GAP) if front else (CAP + GAP, CAP + GAP + LEN); b = .0016; cc = np.linspace(c0 + b, c1 - b, 8); r = w.r(cc); dr = w.slope(cc); c.add(revolve_exact(cc, r, dr), IR, tag="mirrors"); ro = lambda q: np.interp(q, cc, r) + w.wall
            q = lathe([(r[0], c0 + b), (r[0] + b, c0), (ro(c0) - b, c0), (ro(c0), c0 + b), (ro((c0 + c1) / 2), (c0 + c1) / 2), (ro(c1), c1 - b), (ro(c1) - b, c1), (r[-1] + b, c1), (r[-1], c1 - b)], SEG, 0); n = np.cross(q.pos[q.tri[:, 1]] - q.pos[q.tri[:, 0]], q.pos[q.tri[:, 2]] - q.pos[q.tri[:, 0]]); q.mat[:] = np.where(np.abs(unit(n)[:, 2]) > .2, GL, BR); c.add(q, tag="mirrors")
            side = -1 if front else 1; mid = (c0 + c1) / 2; rm = ro(mid); rs = rm + .015; end = mid + side * .028; root = CAP + side * .015
            lo, hi = sorted((root, end)); c.add(lathe([(rs, lo), (rs + .005, lo), (rs + .005, hi), (rs, hi)], 120, .0006, closed=True), CF, tag="sleeves")                              # the sleeve that carries the barrel at its middle
            fl = join([prism(chamfer(rect(.052, .075), .003), .0016, 0, [circle(.0058, 8, 0, .008)]).m(ST), stud(.004).m(ST).move(-.018, .028, .0016), stud(.004).m(ST).move(.018, .028, .0016)]); n_ = 12; blk = block()
            blk = blk if not front else block(False); a = np.radians(np.arange(n_) * 30.); M = [place(np.array([np.cos(t) * (rs + .005), np.sin(t) * (rs + .005), mid]), (np.cos(t), np.sin(t), 0), np.array([-np.sin(t), np.cos(t), 0]) * -side) for t in a]; front or c.add(blk, None, M, "flexures")
            for off in () if front else (-.062 / rs * 1.12, .062 / rs * 1.12) if i in (1, 2, 3) else (-.17, -.085, .085, .17): c.add(fl, None, [place(np.array([np.cos(t) * (rs + .0055), np.sin(t) * (rs + .0055), mid - side * .012]), (np.cos(t), np.sin(t), 0), np.array([-np.sin(t), np.cos(t), 0]) * -side) for t in a + off], "flexures")
            front or c.add(cyl(.0165, .006, 12, .001).m(ST) + cyl(.007, .015, 6, 0, .005).m(ST), None, [place(np.array([np.cos(t) * (rm - .0002), np.sin(t) * (rm - .0002), mid]), (np.cos(t), np.sin(t), 0)) for t in a], "flexures")                                       # Invar pads glued to the glass
            z = c1 if side > 0 else c0; clip = join([box(.007, .0334, .010, .0008).m(BK), box(.0072, .009, .0106, .0008, (0, .0125, 0)).m(ST), box(.0072, .009, .0106, .0008, (0, -.0125, 0)).m(ST), stud(.003).m(ST).move(0, .0125, .005), stud(.003).m(ST).move(0, -.0125, .005)])
            rr = np.interp(z, cc, r) + w.wall * .55; c.add(clip, None, [place(np.array([np.cos(t) * rr, np.sin(t) * rr, z + side * .0048]), C * side, (np.cos(t), np.sin(t), 0)) for t in a], "clips")
def block(screws=True):
    """one of the machined blocks that hold a flexure: z away from the axis"""
    o = [prism(chamfer(rect(.036, .046), .0025), .011, .0009, [circle(.0085, 16)]).m(ST), cyl(.0082, .006, 16, .0006, .001).m(ST)]; o += [stud(.004).m(ST).move(x, y, .011) for x in (-.013, .013) for y in (-.0165, .0165)] if screws else []; return join(o)

def beam(i, cc):
    """inner and outer radius of the light of shell i at c: parallel in front of the mirrors, a cone behind"""
    w = W[i]
    if cc < CAP: return w.r0, float(w.r(CAP - GAP - LEN))
    if abs(cc - CAP) < GAP: f = CAP - GAP - LEN; return float(w.r(f) + np.tan(2 * np.arctan(w.slope(f))) * (cc - f)), w.r0      # what fell on the front end of a mirror has come 12 mm nearer to the axis here
    e = CAP + GAP + LEN; x = (FOCUS - cc) / (FOCUS - e); return w.r0 * (FOCUS - cc) / ZF if cc > e else float(w.r(e)), float(w.r(e)) * x if cc > e else w.r0
def slots(cc, m=.0028, strut=.013, step=2.5, a0=0.):
    o = []
    for i in range(4):
        r0, r1 = beam(i, cc); r0, r1 = r0 - m, r1 + m; h = np.degrees(strut / 2 / ((r0 + r1) / 2)); o += [arcslot(r0, r1, a0 + 30 * k + h, a0 + 30 * k + 30 - h, step) for k in range(12)]
    return o
def plate(cc, r1, th, mat, hole, side=1, step=2.5, screws=None, bevel=.0006):
    p = prism(circle(r1, 180), th, bevel, [circle(hole, 144), *slots(cc, step=step)], cc); c.add(p, mat, tag="collimators")
    if screws is not None:
        z = cc + th if side > 0 else cc; M = [place((r * np.cos(t), r * np.sin(t), z), C * side, spin=17 * k) for k, (r, t) in enumerate(screws)]; c.add(screw(.0042, 12), PS if side > 0 else PQ, M, "collimators")
def collimators():
    HOLE = .2935; ps = [(r, np.radians(30 * k + o)) for r, off in ((.655, (0, 10, 20)), (.545, (7.5, 22.5)), (.455, (15,)), (.372, (4, 26)), (.292, (0, 15))) for k in range(12) for o in off]
    pa = [(r, np.radians(30 * k + o)) for r, off in ((.60, (0, 10, 20)), (.480, (7.5, 22.5)), (.402, (15,)), (.332, (4, 26)), (.268, (0,))) for k in range(12) for o in off]
    for k in range(9): plate(-1.132 + .0686 * k, .668, .0045 if k else .008, PR if k < 2 else PB, HOLE, -1, 2.5 if k == 0 else 3.75 if k == 1 else 6., ps if k == 0 else None, .0006 if k < 1 else 0)
    c.add(lathe([(.668, -1.132), (.6745, -1.132), (.6745, -.50), (.668, -.50)], 144, .0006, True), PR, tag="collimators"); c.add(lathe([(HOLE - .004, -1.134), (HOLE, -1.134), (HOLE, -.52), (HOLE - .004, -.52)], 144, .0006, True), PR, tag="collimators")
    plate(CAP - GAP - LEN - .024, .668, .008, PB, HOLE, -1, 3.75, None, 0); plate(CAP + GAP + LEN + .014, .668, .008, PO, .272, 1, 3., None, .0006)
    for k in range(5): plate(1.300 + .066 * k + (.004 if k == 4 else 0), .640, .008 if k == 4 else .0045, PO, .268, 1, 2.5 if k > 3 else 7.5, [(r if r < .59 else .632, t) for r, t in pa] if k == 4 else None, .0006 if k > 3 else 0)
    c.add(lathe([(.640, 1.225), (.646, 1.225), (.646, 1.576), (.640, 1.576)], 144, .0006, True), PO, tag="collimators"); c.add(lathe([(.264, 1.236), (.268, 1.236), (.268, 1.579), (.264, 1.579)], 144, .0006, True), PO, tag="collimators")
    rods = [(r, np.radians(30 * k + o)) for r, o in ((.56, 3), (.45, 12), (.36, 18)) for k in range(12)]; c.add(cyl(.004, .55, 10, .0004), PB, [T((r * np.cos(t), r * np.sin(t), -1.126)) for r, t in rods], "collimators"); c.add(cyl(.004, .262, 10, .0004), PO, [T((r * .94 * np.cos(t), r * .94 * np.sin(t), 1.302)) for r, t in rods], "collimators")

def cap():
    """the central plate: rings between the beams joined by twelve webs, knife edges at the light"""
    ext = [arcslot(r0, r1, 30 * k + 6, 30 * k + 24, 3.) for r0, r1 in ((.352, .392), (.528, .575)) for k in range(12)]; c.add(prism(circle(.700, 180), .024, .0012, [circle(.292, 120), *slots(CAP, .004, .018, 3.75), *ext], CAP - .012), CF, tag="cap")
    for i in range(4):
        for r in (beam(i, CAP)[0] - .0052, W[i].r0 + .0052): c.add(lathe([(r - .0008, CAP - .0165), (r + .0008, CAP - .0165), (r + .0008, CAP + .0165), (r - .0008, CAP + .0165)], 144, 0, True), BK, tag="cap")
    a = np.radians(np.arange(12) * 30); c.add(stud(.006, 8), ST, [place((r * np.cos(t + d), r * np.sin(t + d), CAP + s * .012), C * s) for t in a for r, d in ((.455, 0), (.512, .1), (.512, -.1), (.338, .12), (.338, -.12)) for s in (1, -1)], "cap")
RB = lambda z: .2790 + .0125 * (1.222 - z) / 1.722                          # a hair wider in front: light along the axis then grazes the whole wall
def bore():
    """the inner cylinder: carbon, a copper ring at each end, terminal strips and their wires, small screws"""
    c.add(lathe([(RB(-.500), -.500), (RB(-.500) + .0045, -.500), (RB(1.222) + .0045, 1.222), (RB(1.222), 1.222)], 180, .0006, True), CF, tag="bore")
    for z in (-.503, 1.219): c.add(lathe([(RB(z) - .0003, z), (RB(z) + .0075, z), (RB(z) + .0075, z + .006), (RB(z) - .0003, z + .006)], 180, .001, True), CP, tag="bore")
    at = lambda t, z, q=0.: place(((RB(z) - .0002) * np.cos(np.radians(t)), (RB(z) - .0002) * np.sin(np.radians(t)), z), (-np.cos(np.radians(t)), -np.sin(np.radians(t)), 0), C, spin=q); strip = join([box(.150, .013, .006, .0006, (0, 0, .003)).m(BK)] + [prism(rect(.0026, .0112), .0030, 0, z=.0049).m(ST).move(x, 0, 0) for x in np.linspace(-.057, .057, 11)] + [box(.0032, .0136, .0094, 0, (x, 0, .0049)).m(BK) for x in (-.0665, .0665)] + [panhead(.003).m(ST).move(x, 0, .006) for x in (-.0715, .0715)])
    c.add(strip, None, [at(t, z) for t in (78, 92, 106, 258, 271) for z in (.62, .84, 1.06)] + [at(t, z) for t in (84, 100, 262) for z in (-.36, -.14, .08)], "bore")
    rng = np.random.default_rng(4)
    for t0_, t1_, z0, z1, m, n in ((78, 92, .52, 1.15, [WH, BL, WH, WH, BL], 5), (92, 106, .5, 1.12, [WH, WH, BL], 3), (258, 271, .5, 1.13, [WH, BL, WH], 3), (106, 190, 1.10, .46, [BL, WH, WH, WH], 4), (258, 205, .56, .47, [WH, BL], 2), (78, 20, .55, .46, [WH, WH, BL], 3), (84, 100, -.44, .15, [WH, BL, WH], 3), (100, 160, .14, .25, [WH, WH], 2)):
        k = 9; f = np.linspace(0, 1, k); t = np.radians(t0_ + (t1_ - t0_) * (f * f * (3 - 2 * f)) + rng.normal(0, 1.2, k)); z = z0 + (z1 - z0) * f + rng.normal(0, .012, k); q = RB(z) - .004 - .0016 * (n > 2); p = curve(np.stack([q * np.cos(t), q * np.sin(t), z], 1), 7); c.add(bundle(p, n, .00095, m, WH, .055, .2, 5, rng), tag="bore")
    c.add(stud(.0026, 6), ST, [at(t + o, z) for t in range(0, 360, 15) for z, o in ((-.48, 0), (-.30, 7), (-.02, 3), (.20, 0), (.52, 7), (.75, 2), (.98, 9), (1.20, 0))], "bore")
def rrc():
    """retro-reflector in the middle of the central plate: three thin arms, and the periscope that leads its light away behind one web"""
    arm = join([box(.235, .0045, .034, .0006, (.158, 0, 0)).m(RR), box(.018, .020, .040, .001, (.268, 0, 0)).m(RR), box(.012, .018, .036, .001, (.044, 0, 0)).m(RR)]); c.add(arm, None, [T((0, 0, CAP), rot(C, a)) for a in (30, 150, 270)], "rrc")
    c.add(lathe([(.026, -.030), (.038, -.030), (.038, -.018), (.034, -.014), (.034, .022), (.040, .026), (.040, .034), (.027, .034)], 48, .001, True).move(0, 0, CAP), RR, tag="rrc"); c.add(lathe([(0, .018), (.0262, .0205), (.0262, .027), (0, .0305)], 40, 0, crease=30).move(0, 0, CAP), RS, tag="rrc"); c.add(lathe([(0, -.027), (.0262, -.0245), (.0262, -.019), (0, -.0165)], 40, 0, crease=30).move(0, 0, CAP), RS, tag="rrc")
    c.add(capscrew(.003, seg=10), RR, [place((.0335 * np.cos(t), .0335 * np.sin(t), CAP + .034)) for t in np.radians(np.arange(6) * 60 + 30)], "rrc"); c.add(tube([(.04, 0, CAP + .002), (.275, 0, CAP + .002)], .011, 16), RR, M=T(R=rot(C, 210)), tag="rrc")

for f in (barrels, collimators, cap, bore, rrc): f(); print(f"{f.__name__} {time.time() - t0:.0f} s", flush=True)
if FULL: exec(open(__file__.replace("chandra.py", "chandra_body.py")).read())

# ---- into the body frame, and out
R = np.array([[1, 0, 0], [0, 0, 1], [0, -1, 0]], float); to = lambda a, b, z: R @ np.array([a, b, z], float)
c.parts = [p.at(T(R=R)) for p in c.parts]
c.source("https://github.com/nasa/NASA-3D-Resources", "NASA: model 'Chandra X-ray Observatory'", "free and without copyright", "overall proportions, measured only: no part of it is in this mesh")
c.source("https://cxc.harvard.edu/proposer/POG/html/chap4.html", "Chandra X-ray Center / SAO", "public documents", "mirror radii, lengths, focal length, coating, pre- and post-collimator")
c.source("https://cxc.harvard.edu/cal/Hrma/rsrc/Publish/Optics/UsersGuide/hrma-notes.pdf", "Chandra X-ray Center / SAO", "public document", "geometry of the mirror assembly")
c.source("https://ntrs.nasa.gov/citations/20000092095", "NASA / TRW", "public (US government report)", "thermal design: which blanket is what"); c.source("https://ntrs.nasa.gov/citations/20140011718", "NASA", "public (US government report)", "mirror mounts: Invar pads and flexures")
c.source("https://chandra.si.edu/resources/illustrations/", "NASA/CXC/SAO", "educational use; looked at only, nothing copied", "about 50 photographs of the mirrors being built")
for i in ("KSC-99pp0332", "KSC-99pp0335", "KSC-99pp0336", "KSC-99pp0351", "KSC-99pp0771", "KSC-99pp0976", "sts093-702-041"): c.source("https://images.nasa.gov/details/" + i, "NASA", "public domain", "photograph, for looking")
c.point("focus", to(0, 0, FOCUS)); c.point("mirrors, rear end", to(0, 0, CAP + GAP + LEN)); c.point("mirrors, front end", to(0, 0, CAP - GAP - LEN)); c.point("central plate", to(0, 0, CAP)); c.point("aperture", to(0, 0, -1.132))
c.shot("focus", to(0, 0, FOCUS - .02), to(0, 0, CAP), 138, 8, (0, -1, 0), "from the focus itself: every stroke fills all four rings at once"); c.shot("tunnel", to(0, 0, 2.12), to(0, 0, CAP), 14, 8, (0, -1, 0), "close behind the mirrors, without the collimators: four polished barrels, one in the other"); c.shot("behind", to(.55, .35, 3.4), to(0, 0, 1.2), 32, 8, (.3, -1, -.4)); c.point("door hinge", to(0, -.915, -1.105)); c.point("tube, middle", to(0, 0, 6.)); c.point("instrument module", to(0, 0, 10.4)); c.point("wing", to(6.46, -.26, 0)); c.shot("tube", to(-7, 8, 3), to(0, 0, 4.5), 45, 8, (-.8, -.3, .4), "the wrapped tube from the side: folds run out from every tape tab"); c.shot("front", to(0, 0, -5), to(0, 0, 0), 60, 8, (.8, -.5, -.4))
c.extra["groups"] = {g: [m["id"] for n, m in c.mats.items() if n.startswith(p)] for g, p in (("post", "post"), ("pre", "pre "), ("rrc", "rrc"), ("gratings", "grating"))}
c.save() if FULL else c.save(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../out/craftb"), "heart")
