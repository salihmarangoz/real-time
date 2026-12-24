"""Vanguard 1, after the flight backup at the National Air and Space Museum (places of rods and boxes from a camera fit to its photograph).
Polar axis = y (the axis of the last rocket stage); the seam of the two half shells is the equator."""
from kit import *

mm = 1e-3; R = 81.8 * mm; LA = np.degrees(np.arcsin(3 ** -.5)); rng = np.random.default_rng(1958)
UP, LOW = [(LA, 0), (LA, 120), (LA, 240)], [(-LA, 60), (-LA, 180), (-LA, 300)]                       # rods: three perpendicular lines through the centre
BOXES = [(LA, 60, 18.4), (LA, 180, -18.4), (LA, 300, -18.4), (-LA, 0, 0), (-LA, 120, 0), (-LA, 240, 0)]   # latitude, longitude, turn about the own axis
def ball(lat, lon): a, b = np.radians(lat), np.radians(lon); return np.array([np.cos(a) * np.sin(b), np.sin(a), np.cos(a) * np.cos(b)])
def east_frame(lat, lon, turn=0): return frame(ball(lat, lon), ball(0, lon + 90)) @ rot(Z, turn)
def on(d, off=0., spin=None): d = unit(d); return T(d * (R + off), frame(d) @ rot(Z, rng.uniform(0, 360) if spin is None else spin))
def ring_at(d, r, n, a0=0.): F = frame(d); s = np.sin(r / R); return [F @ (s * np.cos(a), s * np.sin(a), np.cos(r / R)) for a in np.radians(a0) + np.arange(n) * 2 * np.pi / n]

c = Craft("vanguard1", "Vanguard 1", what="Second American satellite, launched 17 March 1958: a polished aluminium sphere of 1.46 kg with six rod antennas and the first solar cells in space. The oldest thing still in orbit.", why_still_there="Its lowest point is 650 km up: the estimate is about 240 years in orbit from its launch, so until about 2200.", size_m=[.78, .78, .78], orbit_km=dict(perigee=650, apogee=3800, inclination_deg=34.2))
c.mat("shell", "metal", (.90, .90, .91), .07, 1, "aluminium 5052 polished to a mirror by hand: fine swirling scratches in all directions, a little haze after 82 years; the shape itself has faint waves and dimples at the screws", 1); c.mats["shell"]["grain"] = dict(type="swirl", scratches=5, depth=.012, fine=5000, note="fine hand scratches in all directions, no main direction"); c.mats["shell"]["look"] = dict(haze=[.10, .42])      # polish by hand scatters a little: without it the ball is a black hole beside its highlight
c.mat("pit", "metal", (.82, .82, .81), .36, 1, "micrometeorite craters, 0.1 to 1 mm: melted, rougher than the polish, so that each throws a steady small spark in a hard light", 15)
c.mat("rod", "metal", (.86, .86, .88), .12, 1, "aluminium tube, polished along its length", 2); c.mat("frame", "metal", (.89, .89, .90), .10, 1, "drawn aluminium boxes of the solar cells, polished", 3)
c.mat("screw", "metal", (.52, .50, .47), .22, 1, "steel, slotted", 4); c.mat("rivet", "metal", (.78, .78, .78), .25, 1, "aluminium", 5); c.mat("bush", "paint", (.66, .66, .62), .38, 0, "milky white Kel-F insulator, translucent: light shines a little through it", 6)
c.mat("phenolic", "paint", (.135, .033, .017), .5, 0, "red-brown laminate frame under the glass", 7); c.mat("solder", "paint", (.50, .50, .46), .75, 0, "tin-grey crust of solder and cement round the cells", 8); c.mat("cell", "cells", (.010, .014, .030), .22, 0, "silicon cells of 1958, 20 x 5 mm, laid like roof tiles, no printed lines; blue-black, each a little different. uv: one unit per cell", 9); c.mats["cell"]["look"] = dict(busbars=0, gap=.0, corner=0., tilt=.03)
c.mats["rod"]["look"] = dict(haze=[.10, .34]); c.mats["frame"]["look"] = dict(haze=[.08, .40]); c.mat("window", "glass", (1, 1, 1), .02, 0, "flat glass over the cells", 10); c.mat("dark", "black", (.012, .012, .012), .6, 0, "empty holes, slots", 11); c.mat("plugring", "paint", (.16, .085, .045), .42, 0, "phenolic clamp of the turn-on plug", 12); c.mat("plug", "metal", (.42, .40, .36), .28, 1, "nickel plated connector", 13); c.mat("brass", "metal", (.72, .53, .28), .3, 1, "insert of the plug", 14)

# ---- fasteners, first as places, because the shell gets a dimple under every one
S_, V_ = [], []                                               # screws, rivets
seam = 5.9 * mm / R; deg = np.degrees(seam)
for k in range(24):
    if k % 8: S_.append(ball(deg, 15 * k + rng.normal(0, .25)))
    V_.append(ball(-deg * .97, 15 * k + 7.5 + rng.normal(0, .2)))
for l in (0, 120, 240): S_ += [ball(deg, l + d) for d in (-3.1, 3.1)] + [ball(-deg, l + d) for d in (-2.7, 2.7)]; V_.append(ball(deg * 1.08, l))
rods = [ball(*a) for a in UP + LOW]
for k, d in enumerate(rods): S_ += ring_at(d, 16.4 * mm, 8, 11 + 7 * k)
V_ += ring_at(-Y, 28 * mm, 15, 4); S_ += [d for d in ring_at(Y, 9 * mm, 2, 25)]

# ---- the two half shells: faint waves from forming, dimples, an edge that dips a little, a hairline between them
W = rng.normal(size=(40, 3)); W *= rng.uniform(1.5, 9, (40, 1)) / np.linalg.norm(W, axis=1, keepdims=True); PH = rng.uniform(0, 6.28, 40); AM = .010 * mm / np.linalg.norm(W, axis=1) ** .6
spots = np.array(S_ + V_)
def height(d):
    h = np.zeros(d.shape[:-1])
    for w, p, a in zip(W, PH, AM): h += a * np.sin(d @ w * 2 + p)
    for s in spots: q = np.maximum(1 - (d @ s), 0) * 2 * R * R; near = q < (6 * mm) ** 2; h[near] -= .055 * mm * np.exp(-q[near] / (2.3 * mm) ** 2)
    return h - .05 * mm * np.exp(-np.abs(d[..., 1]) * R / (3 * mm))
def half(sign, n=512, m=128):
    y = np.r_[(np.linspace(0, 1, m) ** 1.0) * (np.pi / 2 - 1e-9)]; y = np.maximum(y, .10 * mm / R); a = np.linspace(0, 2 * np.pi, n + 1); a[-1] = 0; d = np.stack([np.cos(y)[:, None] * np.sin(a), np.broadcast_to(np.sin(y)[:, None], (m, n + 1)), np.cos(y)[:, None] * np.cos(a)], -1); d[..., 1] *= sign
    f = lambda q: q * (R - (.07 * mm if sign < 0 else 0) + height(q))[..., None]; p = f(d); u, v = frame_field(d.reshape(-1, 3)); u, v = u.reshape(d.shape), v.reshape(d.shape); e = 1e-4; q = unit(np.cross(f(unit(d + u * e)) - p, f(unit(d + v * e)) - p)); o = grid(p, q, flip=sign < 0)
    edge = p[0] * (1 - .10 * mm / R) ; edge[:, 1] = sign * .035 * mm; deep = edge * [.985, 1, .985]; r = unit(d[0] * [1, 0, 1]); dn = np.tile([0, -sign, 0.], (n + 1, 1))
    return join([o, grid(np.stack([edge, p[0]]), np.stack([unit(r * .5 + dn * .9), unit(r + dn * .15)]), flip=sign < 0), grid(np.stack([deep, edge]), np.stack([dn, dn]), flip=sign < 0)])
c.add(half(1), "shell"); c.add(half(-1), "shell"); c.add(lathe([(R * .988, -.3 * mm), (R * .988, .3 * mm)], 128).at(frame_y := T((0, 0, 0), rot(X, -90))), "dark")

for i, d in enumerate(S_): c.add(slotscrew(3.5 * mm, .26, m=5, n=4), "screw", on(d, -.09 * mm))
for d in V_: c.add(rivet(3.2 * mm, .30, 16), "rivet", on(d, -.08 * mm))

# ---- rods in milky bushings
TIP = 388 * mm
for k, d in enumerate(rods):
    M = place(d * R, d); r = 3.97 * mm; w = rng.normal(0, .5 * mm, 4)
    c.add(lathe([(7.1 * mm, -1.5 * mm), (7.1 * mm, 5.3 * mm), (5.5 * mm, 5.5 * mm), (5.5 * mm, 8 * mm), (r + .12 * mm, 8.2 * mm), (r + .12 * mm, 6.5 * mm)], 48, r=[0, .5 * mm, .4 * mm, .5 * mm, .15 * mm, 0], n=3), "bush", M)
    z = np.linspace(0, 1, 25); path = np.stack([w[0] * np.sin(np.pi * z) + w[1] * z * z, w[2] * np.sin(np.pi * z) + w[3] * z * z, 5 * mm + z * (TIP - R - 5 * mm)], 1); c.add(tube(path, r, 40, cap=False), "rod", M)
    t = unit(path[-1] - path[-2]); c.add(lathe([(r, 0), (r, .05 * mm), (r - .5 * mm, .05 * mm), (r - .62 * mm, -.12 * mm), (r - .74 * mm, .02 * mm), (0, .12 * mm)], 40, r=[0, .05 * mm, .1 * mm, .05 * mm, .05 * mm, 0], n=2), "rod", M @ place(path[-1], t))      # closed end: a plug pressed into the tube

# ---- solar boxes: flange that follows the ball, sloping walls, a rolled rim, laminate frame, cells laid like tiles, glass
H, A, B = 89.6 * mm, 26.3 * mm, 23.4 * mm; NC, SD = 7, (12, 10)
def sit(a, b, r, off): q = rrect(a, b, r, NC, SD); return np.c_[q, np.sqrt((R + off) ** 2 - (q ** 2).sum(1))]
def flat(a, b, r, z): return np.c_[rrect(a, b, r, NC, SD), np.full(4 * NC + 2 * sum(SD), z)]
def box_shell():
    a, b, k = A + 6.6 * mm, B + 6.6 * mm, 7.2 * mm; rows = [sit(a, b, k, -.5 * mm), sit(a, b, k, .45 * mm), sit(a - .06 * mm, b - .06 * mm, k, .65 * mm), sit(a - .2 * mm, b - .2 * mm, k, .78 * mm), sit(a - .4 * mm, b - .4 * mm, k, .82 * mm), sit(a - 2.6 * mm, b - 2.6 * mm, k - 1.4 * mm, .82 * mm)]
    rows += [sit(A + d * mm, B + d * mm, 4.6 * mm, o * mm) for d, o in ((1.95, .84), (1.6, .95), (1.35, 1.25), (1.2, 1.7))]; low = rows[-1]; top = flat(A, B, 4.0 * mm, H - 1.5 * mm); rows += [low + (top - low) * f for f in (.33, .66)]
    s = 1.45 * mm; rows += [flat(A - s + s * np.cos(t), B - s + s * np.cos(t), 4.0 * mm - (s - s * np.cos(t)) * .8, H - s + s * np.sin(t)) for t in np.linspace(0, np.pi, 9)]; e = 2 * s; rows += [flat(A - e, B - e, 4.0 * mm - e * .8, H - 3.2 * mm), flat(A - e, B - e, 4.0 * mm - e * .8, H - 6 * mm)]; return loft(rows)
SHELL = box_shell(); s_ = 2.9 * mm; ai, bi = A - s_, B - s_
def solar_box(M, turn_cells):
    c.add(SHELL, "frame", M)
    fr = [flat(ai + .3 * mm, bi + .3 * mm, 1.7 * mm, H - 2.3 * mm), flat(ai - 1.5 * mm, bi - 1.9 * mm, 1.2 * mm, H - 2.3 * mm), flat(ai - 1.7 * mm, bi - 2.1 * mm, 1.0 * mm, H - 2.45 * mm), flat(ai - 1.75 * mm, bi - 2.15 * mm, 1.0 * mm, H - 4.6 * mm)]; c.add(loft(fr), "phenolic", M)
    # crust of solder: a rough plate, highest round the cells
    x, y = np.meshgrid(np.linspace(-ai + 1.2 * mm, ai - 1.2 * mm, 66), np.linspace(-bi + 1.6 * mm, bi - 1.6 * mm, 56)); w = rng.normal(size=(24, 2)); w *= rng.uniform(300, 2600, (24, 1)) / np.linalg.norm(w, axis=1, keepdims=True); ph = rng.uniform(0, 6.28, 24)
    hz = sum(np.sin(x * u + y * v + p) for (u, v), p in zip(w, ph)) * .035 * mm; edge = np.exp(-((np.maximum(np.abs(np.abs(x) - 19.9 * mm), 0) / (.5 * mm)) ** 2)) + np.exp(-((np.abs(y) - 15.2 * mm) / (.6 * mm)) ** 2) + np.exp(-(x / (.5 * mm)) ** 2); z = H - 4.35 * mm + hz + .42 * mm * np.minimum(edge, 1) * (.7 + 7 * hz / mm); c.add(grid(np.stack([x, y, z], -1)), "solder", M)
    pitch = 3.32 * mm
    for col in (-1, 1):                                     # two columns; in one the tiles face up, in the other down, because they are wired there and back
        for k in range(9):
            up = 1 if (col > 0) != turn_cells else -1; yk = (k - 4) * pitch; tilt = up * np.degrees(np.arcsin(.42 / 5)); t = box(19.0 * mm, 5 * mm, .38 * mm, .03 * mm, .05 * mm, 1); t.uv = t.pos[:, :2] / (19.0 * mm, 5 * mm) + .5 + (k, 9 * (col > 0)); q = T((col * 10.05 * mm + rng.normal(0, .06 * mm), yk + rng.normal(0, .05 * mm), H - 3.95 * mm + rng.normal(0, .02 * mm)), rot(X, tilt + rng.normal(0, .4)) @ rot(Z, rng.normal(0, .35))); c.add(t, "cell", M @ q)
            if up < 0 and k: continue                       # only on the column whose edges face us does the seam of solder show
            e = yk + up * -2.2 * mm; n = 26; xs = np.linspace(-9.2, 9.2, n) * mm + col * 10.05 * mm; bead = np.stack([xs, e + rng.normal(0, .03 * mm, n), np.full(n, H - 3.62 * mm) + rng.normal(0, .02 * mm, n)], 1); c.add(tube(bead, np.abs(rng.normal(.07 * mm, .045 * mm, n)) + .02 * mm, 5), "solder", M)
    c.add(box(2 * ai - 3.4 * mm, 2 * bi - 4.2 * mm, 1.2 * mm, .15 * mm, 1.0 * mm).move(0, 0, H - 3.0 * mm + .05 * mm), "window", M)
    F = M[:3, :3]; a, b = A + 4.3 * mm, B + 4.3 * mm
    for x, y, kind in [(sx * (a - .8 * mm), sy * (b - .8 * mm), "s") for sx in (-1, 1) for sy in (-1, 1)] + [(sx * 9.5 * mm, sy * b, "s") for sx in (-1, 1) for sy in (-1, 1)] + [(sx * a, sy * 8.5 * mm, "s") for sx in (-1, 1) for sy in (-1, 1)] + [(0, sy * b, "h") for sy in (-1, 1)] + [(sx * a, 0, "h") for sx in (-1, 1)]:
        d = unit((x, y, np.sqrt(R * R - x * x - y * y))); q = T(d * (R + .80 * mm), frame(d) @ rot(Z, rng.uniform(0, 360)))
        if kind == "s": c.add(slotscrew(3.5 * mm, .25, m=5, n=4), "screw", M @ q)
        else: c.add(lathe([(1.0 * mm, 0), (.78 * mm, .05 * mm), (.62 * mm, .035 * mm)], 20), "frame", M @ q); c.add(lathe([(.64 * mm, .035 * mm), (0, .034 * mm)], 20), "dark", M @ q)
for lat, lon, turn in BOXES: solar_box(T((0, 0, 0), east_frame(lat, lon, turn)), lat < 0)

# ---- the plug that switched it on: it stayed in
M = T(ball(-13, 327) * R, east_frame(-13, 327, 90)); n = 48
c.add(lathe([(5.6 * mm, -1 * mm), (5.6 * mm, 3.2 * mm)], n), "plug", M); c.add(lathe([(5.5 * mm, 2.2 * mm), (7.5 * mm, 2.2 * mm), (7.5 * mm, 8.2 * mm), (6 * mm, 8.2 * mm)], n, r=.4 * mm), "plugring", M)
c.add(prism(rect(4.4 * mm, 5.6 * mm), 4.6 * mm, .4 * mm, r=.8 * mm).at(T((8.6 * mm, 0, 5.3 * mm), frame(Y, X))).move(0, -2.3 * mm, 0), "plugring", M); c.add(slotscrew(2.6 * mm), "screw", M @ T((8.6 * mm, 2.3 * mm, 5.3 * mm), frame(Y, X)))
c.add(lathe([(6.1 * mm, 8 * mm), (6.1 * mm, 8.9 * mm), (6.75 * mm, 9.3 * mm), (6.75 * mm, 10.2 * mm), (6.4 * mm, 10.4 * mm), (6.4 * mm, 17.6 * mm), (6.75 * mm, 17.8 * mm), (6.75 * mm, 19.4 * mm), (4.7 * mm, 19.4 * mm), (4.7 * mm, 17.9 * mm)], n, r=[0, .1 * mm, .2 * mm, .1 * mm, .1 * mm, .1 * mm, .15 * mm, .4 * mm, .3 * mm, 0]), "plug", M); c.add(lathe([(4.8 * mm, 17.9 * mm), (0, 17.95 * mm)], n), "brass", M)
rib = prism(rect(.75 * mm, .5 * mm), 6.6 * mm, .12 * mm).move(6.45 * mm, 0, 10.7 * mm); c.add(rib, "plug", M @ np.array([T((0, 0, 0), rot(X, 0) @ rot(Z, a) @ rot(Y, 0)) for a in np.arange(0, 360, 360 / 26)]))

# ---- poles: two clear guides for the strap that held it, and below the plate with three pins of the separation device
for d in ring_at(Y, 9 * mm, 2, 25): c.add(prism(rect(7.5 * mm, 5.2 * mm), 2.4 * mm, .35 * mm, r=.7 * mm, z=-.4 * mm, holes=[slot(3.4 * mm, 2.2 * mm)]), "bush", on(d, 0, 25))
P = T((0, 0, 0), frame(-Y, X)); zz = lambda r, o: np.sqrt((R + o) ** 2 - r * r)
c.add(lathe([(33.6 * mm, zz(33.6 * mm, -.5 * mm)), (33.6 * mm, zz(33.6 * mm, .55 * mm))] + [(r * mm, zz(r * mm, .62 * mm)) for r in np.linspace(33.3, 22.4, 12)] + [(22.0 * mm, zz(22 * mm, .5 * mm)), (22.0 * mm, zz(22 * mm, -.5 * mm))], 128, r=[0, .15 * mm] + [0] * 12 + [.15 * mm, 0], n=2), "frame", P)
for a in ring_at(-Y, 27.8 * mm, 15, 4): c.add(rivet(3.2 * mm, .3, 16), "rivet", T(a * (R + .56 * mm), frame(a)))
for a in ring_at(-Y, 14 * mm, 3, 50): c.add(lathe([(3.6 * mm, -.3 * mm), (3.6 * mm, 1.1 * mm), (1.9 * mm, 1.1 * mm), (1.9 * mm, -1 * mm)], 32, r=.2 * mm), "frame", on(a)); c.add(lathe([(2 * mm, .02 * mm), (0, .02 * mm)], 20), "dark", on(a))

# ---- eighty years of dust grains: small craters with a raised lip, few large, many tiny
n = 1300; D = .12 * mm * rng.uniform(size=n) ** (-1 / 1.9); D = np.minimum(D, 1.1 * mm); d = unit(rng.normal(size=(n, 3))); keep = np.ones(n, bool)
for lat, lon, turn in BOXES: q = d @ east_frame(lat, lon, turn); keep &= ~((q[:, 2] > 0) & (np.abs(q[:, 0]) < 34 * mm / R) & (np.abs(q[:, 1]) < 31 * mm / R))
for r in rods: keep &= d @ r < np.cos(8 * mm / R)
keep &= d[:, 1] > -np.cos(35 * mm / R); keep &= np.abs(d[:, 1]) > .8 * mm / R; pit = lathe([(1.5, -.05), (1.12, .10), (.95, .11), (.72, .05), (0, .02)], 12, smooth=180); hol = pit.pos[:, 0] ** 2 + pit.pos[:, 1] ** 2 < .98 ** 2; rr = np.linalg.norm(pit.pos[:, :2], axis=1); inw = -pit.pos / np.maximum(rr, 1e-9)[:, None]; inw[:, 2] = 0
pit.nrm[hol] = unit(inw * np.minimum(rr, 1)[:, None] * 1.3 + Z)[hol]; c.add(pit, "pit", np.array([T(v * (R + float(height(v[None])[0])), frame(v), D[i] / 2) for i, v in enumerate(d) if keep[i]]))

for k, v in dict(centre=(0, 0, 0), window_front=ball(-LA, 0) * H, window_upper=ball(LA, 60) * H, rod_root=ball(LA, 0) * R, rod_tip=ball(LA, 0) * TIP, plug=ball(-13, 327) * (R + 15 * mm), seam=ball(0, 20) * R).items(): c.point(k, v)
c.source("https://airandspace.si.edu/collection-objects/satellite-vanguard-1-backup/nasm_A19761019000", "National Air and Space Museum, Smithsonian", "photographs used as reference only", "shape, places of all parts"); c.source("https://ntrs.nasa.gov/citations/19980228199", "J. T. Shea, R. C. Baumann: NASA TN D-495, Vanguard I Satellite Structure and Separation Mechanism", "US government work, public use permitted", "sphere 6.44 in, wall, rods, cells")
c.source("https://en.wikipedia.org/wiki/Vanguard_1", "Wikipedia, which cites NASA's NSSDCA catalogue, 1958-002B", "facts only", "about 240 years in orbit; last signal May 1964")
c.extra["note"] = "The tube on which the museum's spare stands is the separation device; it stayed on the rocket stage, so it is not here. What the satellite kept: the riveted plate with three pin holes at -y and two clear strap guides at +y. The rods lie on three perpendicular lines through the centre. Polished rods only light up where the flash mirrors: with V = direction from the ball to the camera and a = axis of the rod nearest to the camera (latitude 35.26: +y at longitude 0, 120, 240 from +z toward +x, -y at 60, 180, 300), a flash from 2 (a.V) a - V lights the other four along their whole length."
e_ = ball(-2.5, 41) * 1.389; c.extra["shots"] = dict(museum=dict(eye=list(e_), at=[0, .006, 0], mm=250, f=32, light=[-.35, .8, 1.], idea="the view of the museum's photograph, for comparing; light from above: not for the lightning"), whole=dict(eye=[.80, .12, 1.05], at=[0, -.01, 0], mm=70, f=8, light=[.38, -.89, -.22], idea="before the flash the ball mirrors the city lights; in it four rods burn white along their whole length at once, the fifth points at us, black, and lays its shadow across the ball"),
    close=dict(eye=[.18, .02, .42], at=[.012, -.004, .03], mm=85, f=8, light=[-.8, -.45, .60], idea="a hand's breadth away: window, rod root, pits of eighty-two years"), window=dict(eye=[.05, -.10, .30], at=[.003, -.046, .07], mm=85, f=8, light=[-.7, -.3, .7], idea="six solar cells the size of stamps, dead since 1964"), plug=dict(eye=[-.17, .02, .25], at=[-.045, -.012, .07], mm=85, f=8, light=[-1, -.4, .4], idea="the plug that switched it on in 1958, still in its place; beside it the flash stands on the polish as a small sun"))
c.save()
