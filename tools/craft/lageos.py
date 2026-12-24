"""LAGEOS-1 from the flight unit's drawings and its table of cube corners (NASA TP-3400, appendix C and table G).
Polar axis = y. Every cell (well, plastic seat, glass, retainer ring, three screws) is built once around z and set 426 times.
Also writes lageos_cubes.f32 (place and axis of every cube) and, for a renderer that can instance, lageos_cell.rtm + lageos_shell.rtm."""
import sys
from scipy.spatial import ConvexHull
from kit import *

mm = 1e-3; R = 299.936 * mm
RINGS = [(90, 1, 0, 5), (79.88, 6, 0, 89), (70.15, 12, 0, 17), (60.42, 18, 0, 29), (50.69, 23, 0, 31), (40.96, 27, 0, 49), (31.23, 31, 0, 83), (22.983, 31, 5.8, 117), (13.253, 32, 0, 5), (4.863, 32, 5.623, 13),   # latitude, cubes, first longitude,
         (-4.863, 32, 5.623, 86), (-13.253, 32, 0, 78), (-22.983, 31, 5.8, 70), (-31.23, 31, 0, 36), (-40.96, 27, 0, 2), (-50.69, 23, 0, 104), (-60.42, 18, 0, 102), (-70.15, 12, 0, 90), (-79.88, 6, 0, 42), (-90, 1, 0, 78)]  # clocking of the first
RHOLE, BORE, WELL = 24.02 * mm, 23.845 * mm, 19.27 * mm         # chamfer's outer edge, outer bore, inner bore
ZFACE, APEX, RG, RTAB = 298.07 * mm, 270.232 * mm, 19.05 * mm, 20.575 * mm; ID0 = 1000

def on_ball(lat, lon): a, b = np.radians(lat), np.radians(lon); return np.array([np.cos(a) * np.cos(b), np.sin(a), -np.cos(a) * np.sin(b)])
def cubes():
    """frames (columns: direction of the first back edge, a second direction, axis), latitude ring, clocking, germanium"""
    F, ring, gam, ge = [], [], [], []
    for r, (lat, n, l0, g0) in enumerate(RINGS):
        for k in range(n):
            lon, g = l0 + 360 * k / n, (g0 + 26 * k) % 120; a = on_ball(lat, lon); b = np.radians(lon); north = np.array([-np.sin(np.radians(lat)) * np.cos(b), np.cos(np.radians(lat)), np.sin(np.radians(lat)) * np.sin(b)]); east = np.cross(north, a); t = np.radians(g)
            x = np.cos(t) * north + np.sin(t) * east; F.append(np.stack([x, np.cross(a, x), a], 1)); ring.append(r); gam.append(g); ge.append(r == 0 or (r == 12 and k in (0, 10, 21)))
    return np.array(F), np.array(ring), np.array(gam), np.array(ge)

# ---- one cell, axis z, centre of the ball at the origin, first back edge toward +x
def polar(az, r, z): a = np.radians(az); return np.stack(np.broadcast_arrays(r * np.cos(a), r * np.sin(a), z), -1)
def glass(tab=6, rest=8, w=.16 * mm, ch=.28 * mm):
    """fused silica cube corner -> part, part number of every triangle: 0 face, 1..3 back facets, 4 ground edges, 5 barrel and tabs"""
    H = ZFACE - APEX; s, c = np.sqrt(2 / 3), np.sqrt(1 / 3); e = np.array([(s * np.cos(np.radians(120 * k)), s * np.sin(np.radians(120 * k)), c) for k in range(3)]); wa = np.degrees(w / RG / np.cos(np.radians(30))) * .87
    azs = np.r_[np.linspace(-25, 0, tab // 2 + 1)[:-1], -wa, wa, np.linspace(0, 25, tab // 2 + 1)[1:], np.linspace(25, 95, rest + 1)[1:-1]]; az = np.concatenate([azs + 120 * k for k in range(3)]); m = len(az); mid = (az + wa * 0) % 120 - 60; low = RG * np.sqrt(2) * np.cos(np.radians(mid))
    P, N, I, K, k0 = [], [], [], [], 0
    def put(p, n, t, k):
        nonlocal k0
        p = np.asarray(p, float).reshape(-1, 3); P.append(p + (0, 0, APEX)); N.append(np.broadcast_to(n, p.shape)); t = np.asarray(t).reshape(-1, 3); I.append(t + k0); K.append(np.full(len(t), k)); k0 += len(p)
    i = np.arange(m); j = (i + 1) % m; radial = polar(az, 1., 0.)
    put(np.r_[[(0, 0, H)], polar(az, RG - ch, H)], Z, np.stack([0 * i, i + 1, j + 1], 1), 0)
    band = lambda a, b: np.r_[np.stack([a, a + 1, b + 1], 1), np.stack([a, b + 1, b], 1)]
    ring = lambda sel, lo, hi: np.r_[np.stack([sel, (sel + 1) % m, (sel + 1) % m + m], 1), np.stack([sel, (sel + 1) % m + m, sel + m], 1)]
    put(np.r_[polar(az, RG, H - ch), polar(az, RG - ch, H)], np.r_[radial, radial] * .7071 + (0, 0, .7071), ring(i, 0, 1), 4)
    zt, zb = H - 2.145 * mm, H - 5.475 * mm; rows = [np.full(m, H - ch), np.maximum(zt, low), np.maximum(zb, low), low]; intab = np.isin(i % len(azs), np.arange(tab + 1)); out = i[~intab]
    put(np.r_[polar(az, RG, rows[1]), polar(az, RG, rows[0])], np.r_[radial, radial], ring(i, 0, 1), 5); put(np.r_[polar(az, RG, rows[3]), polar(az, RG, rows[2])], np.r_[radial, radial], ring(i, 0, 1), 5)
    put(np.r_[polar(az, RG, rows[2]), polar(az, RG, rows[1])], np.r_[radial, radial], ring(out, 0, 1), 5); T_ = i[intab]
    put(np.r_[polar(az, RTAB, zb), polar(az, RTAB, zt)], np.r_[radial, radial], ring(T_, 0, 1), 5); put(np.r_[polar(az, RTAB, zt), polar(az, RG, zt)], Z, ring(T_, 0, 1), 5); put(np.r_[polar(az, RG, zb), polar(az, RTAB, zb)], -Z, ring(T_, 0, 1), 5)
    for k in range(3):
        for a, sg in ((-25, -1), (25, 1)): f = np.radians(120 * k + a); d = np.array([-np.sin(f), np.cos(f), 0]) * sg; q = polar(np.full(4, 120 * k + a), np.array([RG, RTAB, RTAB, RG]), np.array([zb, zb, zt, zt])); put(q, d, [(0, 1, 2), (0, 2, 3)] if sg < 0 else [(0, 2, 1), (0, 3, 2)], 5)
    # back facets: fans that start beside the true corner, so that the ground strips along the edges have a width
    d = w * .75; base = polar(az, RG, low); L = len(azs); tip = [d * (e[k] + e[(k + 1) % 3]) for k in range(3)]; ia = tab // 2 + 1; ib = tab // 2
    for k in range(3): arc = np.arange(k * L + ia, (k + 1) * L + ib + 1) % m; n = -np.cross(e[k], e[(k + 1) % 3]); q = np.r_[[tip[k]], base[arc]]; u = np.arange(1, len(arc)); put(q, n, np.stack([0 * u, u + 1, u], 1), k + 1)
    for k in range(3): n = -unit(e[(k + 1) % 3] + e[(k + 2) % 3]); put([tip[k], tip[k - 1], base[(k * L + ib) % m], base[(k * L + ia) % m]], n, [(0, 2, 1), (0, 3, 2)], 4)
    put(tip, -Z, [(0, 2, 1)], 4); return clean_ids(Part(np.concatenate(P), np.concatenate(N), np.concatenate(I)), np.concatenate(K))
def clean_ids(p, k): a, b, c = (p.pos[p.tri[:, j]] for j in range(3)); ok = np.linalg.norm(np.cross(b - a, c - a), axis=1) > 1e-14; return Part(p.pos, p.nrm, p.tri[ok], p.uv), k[ok]

def well(n):
    z1 = np.sqrt(R * R - RHOLE ** 2); h = n // 2; zs, zf = 288.82 * mm, 267.47 * mm; a = lathe([(BORE, zs), (BORE, z1 - .17 * mm), (RHOLE, z1)][::-1], n, smooth=0)
    t = np.arange(n) * 360 / n; o, i = polar(t, BORE, zs), polar(np.arange(h) * 360 / h, WELL, zs); k = np.arange(n); seat = Part(np.r_[o, i], np.tile(Z, (n + h, 1)), np.r_[np.stack([k, (k + 1) % n, n + ((k + 1) // 2) % h], 1), np.stack([n + k[::2] // 2, k[1::2], n + (k[::2] // 2 + 1) % h], 1)])
    seat.uv = np.c_[np.r_[np.radians(t), np.radians(np.arange(h) * 360 / h)], np.linalg.norm(seat.pos[:, :2], axis=1)]
    p = lathe([(WELL, zs), (WELL, zf), (0, zf)], h, r=[0, 1.57 * mm, 0], n=2); return join([a, seat, p])
def retainer(n, holes=10):
    ro, ri, z, b = 23.655 * mm, WELL, 298.76 * mm, .14 * mm; zb = z - .965 * mm; H = [circle(2.085 * mm, holes, *(polar(60 + 120 * k, 21.465 * mm, 0)[:2])) for k in range(3)]; loops = [circle(ro - b, n), circle(ri + b, n)[::-1], *[h[::-1] for h in H]]; v = np.concatenate(loops); top = Part(np.c_[v, np.full(len(v), z)], np.tile(Z, (len(v), 1)), fill(loops), v)
    side = lambda p: lathe(p, n, smooth=0); cs = join([lathe([(2.085 * mm, z), (1.2 * mm, zb)], holes).move(*polar(60 + 120 * k, 21.465 * mm, 0)) for k in range(3)])
    o = join([top, side([(ro, zb), (ro, z - b), (ro - b, z)]), side([(ri + b, z), (ri, z - b), (ri, zb)])]); o.uv = o.pos[:, :2].copy(); return o, cs
def seat(n): return lathe([(23.7 * mm, 297.72 * mm), (19.33 * mm, 297.72 * mm), (19.33 * mm, 296.1 * mm), (20.75 * mm, 296.1 * mm), (20.75 * mm, 288.7 * mm)], n)
def screw(seg): s = phillips(4.0 * mm, seg); keep = s.pos[s.tri][:, :, 2].min(1) > -1.9 * mm; keep &= ~((s.nrm[s.tri][:, :, 2] < -.1).all(1)); return clean(Part(s.pos, s.nrm, s.tri[keep]))
def screw_places(rng, F=np.eye(3)):
    return np.array([T(F @ (polar(60 + 120 * k, 21.465 * mm, 0) + (0, 0, 298.70 * mm - rng.uniform(0, .05) * mm)), F @ rot(Z, rng.uniform(0, 90)) @ rot(X, rng.uniform(-.8, .8))) for k in range(3)])

# ---- the ball: hull of all rims, without the lids of the holes; a hairline groove where the halves meet, four steel inserts on it
INSERTS = np.array([on_ball(0, l) for l in (0, 90, 180, 270)]); RINS = 9.65 * mm
def shell(F, n, neq=960, w=.045 * mm, b=.07 * mm):
    z1 = np.sqrt(R * R - RHOLE ** 2); rim = np.einsum("mij,nj->mni", F, polar(np.arange(n) * 360 / n, RHOLE, z1)).reshape(-1, 3); who = np.repeat(np.arange(len(F)), n); G = np.array([frame(a, Y) for a in INSERTS]); m = 32; zi = np.sqrt(R * R - RINS ** 2)
    ins = np.einsum("mij,nj->mni", G, polar(np.arange(m) * 360 / m, RINS, zi)).reshape(-1, 3); y = w + b; c = np.sqrt(R * R - y * y); d = (RINS + .12 * mm) / R
    a = np.arange(neq) * 2 * np.pi / neq; near = np.abs((a + np.pi / 4) % (np.pi / 2) - np.pi / 4); a = np.sort(np.r_[a[near > d + .004], (np.arange(4)[:, None] * np.pi / 2 + [d, -d]).ravel() % (2 * np.pi)]); neq = len(a); eq = np.stack([c * np.cos(a), 0 * a, -c * np.sin(a)], 1); free = np.ones(neq, bool)      # the seam ends at the inserts
    pts = np.r_[rim, ins, eq[free] + (0, y, 0), eq[free] - (0, y, 0)]; tag = np.r_[who, 1000 + np.repeat(np.arange(4), m), np.full(free.sum(), 2000), np.full(free.sum(), 3000)]; ang = np.r_[np.zeros(len(rim) + len(ins), int), np.arange(neq)[free], np.arange(neq)[free]]
    t = ConvexHull(pts, qhull_options="Qt").simplices.astype(np.int64); q = pts[t]; flip = np.einsum("ij,ij->i", np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]), q.sum(1)) < 0; t[flip] = t[flip][:, ::-1]; g = tag[t]; lid = (g[:, 0] == g[:, 1]) & (g[:, 1] == g[:, 2]) & (g[:, 0] < 2000)
    s = (g >= 2000).all(1) & (g.min(1) != g.max(1)) & (np.ptp(ang[t], axis=1) % (neq - 1) <= 1) & (np.abs((a[ang[t]].mean(1) + np.pi / 4) % (np.pi / 2) - np.pi / 4) > d * .9); t = t[~lid & ~s]; P = [Part(pts, unit(pts), t)]
    prof = np.array([(R * 0 + c, y), (R - b * .8, w), (R - .55 * mm, w), (R - .55 * mm, -w), (R - b * .8, -w), (c, -y)])[::-1]; nxt = np.roll(a, -1); nxt[-1] += 2 * np.pi; k = np.where(nxt - a < 1.9 * d)[0]
    P0, N0, E0, _ = outline(prof, 0, closed=False); A = np.stack([a[k], nxt[k]], 1); pos = np.stack([P0[None, None, :, 0] * np.cos(A)[..., None], np.broadcast_to(P0[None, None, :, 1], (*A.shape, len(P0))), -P0[None, None, :, 0] * np.sin(A)[..., None]], -1); nr = np.stack([N0[None, None, :, 0] * np.cos(A)[..., None], np.broadcast_to(N0[None, None, :, 1], (*A.shape, len(P0))), -N0[None, None, :, 0] * np.sin(A)[..., None]], -1)
    L = len(P0); base = np.arange(len(k))[:, None] * 2 * L; p_, q_ = E0[None, :, 0], E0[None, :, 1]; tr = np.r_[np.stack([base + p_, base + L + p_, base + L + q_], -1).reshape(-1, 3), np.stack([base + p_, base + L + q_, base + q_], -1).reshape(-1, 3)]; gr = Part(pos, nr, tr)
    v = gr.pos[gr.tri]; bad = np.einsum("ij,ij->i", np.cross(v[:, 1] - v[:, 0], v[:, 2] - v[:, 0]), gr.nrm[gr.tri].sum(1)) < 0; gr.tri[bad] = gr.tri[bad][:, ::-1]; P.append(clean(gr))
    P.append(join([lathe([(RINS, zi), (RINS - .12 * mm, zi - .15 * mm), (RINS - .12 * mm, zi - 6 * mm), (RINS - 2 * mm, zi - 6 * mm)], m, smooth=0).at(T((0, 0, 0), g_)) for g_ in G])); return join(P)
def insert(seg=48):
    r = RINS - .22 * mm; z = np.sqrt(R * R - r * r) - .05 * mm; return lathe([(r, z - 5 * mm), (r, z), (r - .3 * mm, z + .25 * mm), (7.2 * mm, z + .32 * mm), (6.9 * mm, z + .2 * mm), (2.6 * mm, z - 4.2 * mm), (2.6 * mm, z - 14 * mm), (0, z - 15 * mm)], seg, smooth=20)

def build(full=True, n=14, out=OUT):
    F, ring, gam, ge = cubes(); N3 = 52 if n == 14 else 3 * n; rng = np.random.default_rng(1976); assert len(F) == 426 and ge.sum() == 4
    c = Craft("lageos", "LAGEOS-1", what="Laser Geodynamics Satellite, launched 4 May 1976: a passive ball of brass and aluminium, 407 kg, with 426 cube corners that send light back to where it came from.", why_still_there="No air at 5 900 km: its orbit is expected to last about eight million years. It carries a plaque by Carl Sagan for whoever finds it.", size_m=[.5999, .5999, .5999], orbit_km=dict(perigee=5837, apogee=5945, inclination_deg=109.8))
    turned = dict(type="turned", axis=[0, 1, 0], scratches=3, note="the lathe's grooves run along the circles of latitude"); byuv = dict(type="uv", note="grooves along u (angle), across v (metres)")
    c.mat("ball", "metal", (.80, .80, .81), .27, 1, "aluminium 6061, turned and polished by hand; slightly warm; patches and fine scratches in all directions over the lathe's streaks", 1); c.mats["ball"]["grain"] = turned
    c.mat("ring", "metal", (.83, .84, .86), .22, 1, "retainer ring, brushed in circles", 2); c.mats["ring"]["grain"] = dict(type="disc", note="grooves are circles around uv = (0, 0); uv = metres from the ring's centre")
    c.mat("screw", "metal", (.50, .48, .46), .24, 1, "stainless, darker than the aluminium; the cross is dark", 3); c.mat("well", "metal", (.62, .62, .63), .30, 1, "bore behind the glass: seen through it as bright concentric rings", 4); c.mats["well"]["grain"] = byuv
    c.mat("seat", "paint", (.62, .62, .60), .45, 0, "Kel-F plastic, milky and translucent, only glimpsed beside and through the glass", 5); c.mat("insert", "metal", (.46, .46, .47), .30, 1, "steel insert on the parting line, turned", 6); c.mats["insert"]["grain"] = byuv
    c.mat("cube", "retro", (1., 1., 1.), 0., 0, "ids from 1000, see 'retro'", ID0)
    g, gk = glass(6 if n == 14 else 2 * (n // 5), 8 if n == 14 else n - 2 * (n // 5)); re, cs = retainer(N3); we, se, sc = well(N3 // 2 * 2), seat(N3 // 2), screw(12)
    if full:
        A = np.array([T((0, 0, 0), f) for f in F]); c.add(shell(F, N3), "ball"); c.add(we, "well", A); c.add(re, "ring", A); c.add(cs, "ring", A); c.add(se, "seat", A); c.add(sc, "screw", np.concatenate([screw_places(rng, f) for f in F])); c.add(g.at(A), (ID0 + 8 * np.arange(426)[:, None] + gk[None]).ravel()); c.add(insert(), "insert", np.array([T((0, 0, 0), frame(a, Y)) for a in INSERTS]))
    c.extra["retro"] = dict(material=str(ID0), id_base=ID0, ids="id = 1000 + 8 * cube + part; cube = (id - 1000) >> 3, part = (id - 1000) & 7", parts={"0": "round front face (flat, polished)", "1": "back facet between the back edges at 0 and 120 degrees", "2": "back facet, 120 to 240", "3": "back facet, 240 to 360", "4": "ground (frosted white) strips on the three back edges and the chamfer of the face", "5": "barrel and its three tabs (polished, always total reflection from inside)"},
        germanium=[int(i) for i in np.where(ge)[0]], ior=dict(fused_silica=1.457, germanium="opaque in visible light: draw the front face as a dark grey mirror, reflectance 0.36"),
        optics="Back facets are uncoated: total reflection when the ray inside the glass meets the facet at more than 43.3 degrees, else it passes and one sees the bore behind. The three back edges are perpendicular to each other; seen along the axis they cross as a six-armed star (three edges and their images).",
        exact=dict(sphere_radius_mm=299.936, face_centre_from_ball_centre_mm=298.07, apex_from_ball_centre_mm=270.232, face_radius_mm=19.05, note="with a = axis, e = edge (columns of the file) and h = a x e, the back edges run from the apex along sqrt(2/3) * (e cos t + h sin t) + sqrt(1/3) * a, t = 0, 120, 240 degrees; the facets are the planes through two of them"),
        array=dict(file="lageos_cubes.f32", layout="426 records of 12 little endian float32: face centre xyz (m), germanium 0/1; axis xyz, latitude ring 0..19 from the north; edge direction xyz (unit, perpendicular to the axis), clocking in degrees"))
    c.extra["instancing"] = "optional: lageos_shell.rtm (the ball with its holes and inserts) once and lageos_cell.rtm 426 times with the matrix [edge, axis x edge, axis] around the ball's centre give the same satellite with finer cells; in lageos_cell the glass ids are 1000 + part"
    face = F[:, :, 2] * ZFACE; rec = np.concatenate([face, ge[:, None], F[:, :, 2], ring[:, None], F[:, :, 0], gam[:, None]], 1).astype("<f4")
    near = lambda d: int(np.argmax(F[:, :, 2] @ unit(d))); q = near((.35, .2, 1)); c.point("centre", (0, 0, 0)); c.point("cube_near_equator", face[q]); c.point("insert_on_seam", INSERTS[0] * R); c.point("north_pole_germanium", face[0]); c.point("equator_front", (0, 0, R))
    c.source("https://ilrs.gsfc.nasa.gov/docs/nasa_tp3400.pdf", "P. Minott, T. Zagwodzki, T. Varghese, M. Seldon: NASA TP-3400, Prelaunch Optical Characterization of LAGEOS 2 (1993)", "US government work", "drawings and table of the cube corners, all dimensions; both balls are nearly identical"); c.source("https://images.nasa.gov/details/7667283", "NASA Marshall Space Flight Center", "NASA media guidelines, public domain", "photograph, compared"); c.source("https://ilrs.gsfc.nasa.gov/missions/satellite_missions/current_missions/lag1_general.html", "ILRS / NASA GSFC", "reference only", "photographs, compared")
    c.extra["shots"] = dict(whole=dict(eye=[1.1, .55, 3.1], at=[0, 0, 0], mm=135, f=5.6, light=[-1, -.25, .55], idea="the ball hangs in front of the city lights; the flash cuts a hard half moon out of it, some two hundred black glass eyes in bright rings"), close=dict(eye=[.30, .22, .72], at=[.10, .06, .28], mm=85, f=4, light=[-1, -.1, .5], idea="a field of wells to the seam: ring, three screws, glass, and in the glass the star of the three back edges"), macro=dict(eye=[.12, .16, .56], at=[.045, .02, .296], mm=100, f=5.6, light=[-.8, -.5, .6], idea="three or four cubes fill the picture: one of them looks straight at the lens"), limb=dict(eye=[1.5, .25, .9], at=[0, .10, .2], mm=135, f=4, light=[-1, -.45, 1.15], idea="three quarters of the ball stay black: at its edge the wells appear, ring by ring"))
    if full: os.makedirs(out, exist_ok=True); rec.tofile(f"{out}/lageos_cubes.f32"); c.save(out)
    return F

def instanced(out=OUT, n=36):
    """the same satellite in two files: one fine cell, and the ball with its inserts"""
    F = cubes()[0]; m = json.load(open(f"{out}/lageos.json"))["materials"]; rng = np.random.default_rng(4)
    for name, title in (("lageos_shell", "ball with holes, for instancing"), ("lageos_cell", "one cell, axis z, first back edge toward x")):
        c = Craft(name, title); c.mats = {v["name"]: {"id": int(k), **{a: b for a, b in v.items() if a not in ("name", "triangles")}} for k, v in m.items()}
        if name == "lageos_shell": c.add(shell(F, 3 * n), "ball"); c.add(insert(96), "insert", np.array([T((0, 0, 0), frame(a, Y)) for a in INSERTS]))
        else: g, gk = glass(2 * (n // 5), n - 2 * (n // 5)); re, cs = retainer(3 * n, 28); c.add(well(3 * n), "well"); c.add(re, "ring"); c.add(cs, "ring"); c.add(seat(3 * n), "seat"); c.add(screw(28), "screw", screw_places(rng)); c.add(g, ID0 + gk)
        c.save(out)

if __name__ == "__main__":
    g, k = glass(); check(g, "glass"); check(join([*retainer(42)]), "retainer"); check(well(42), "well"); build(); instanced()
