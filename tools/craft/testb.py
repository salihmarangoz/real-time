"""Every building block once, closed and facing out; with `foil` three blankets as well. Writes a table of samples to look at: out/craftb/kitb.*"""
import os, sys, time
from kitb import *
import foilb as F

c = Craft("kitb", "samples"); AL = c.mat("aluminium", "metal", (.80, .80, .82), .3, 1); FO = c.mat("silver foil", "foil", (.90, .90, .88), .14, 1); GO = c.mat("gold foil", "foil", (.95, .62, .22), .2, 1); TA = c.mat("tape", "metal", (.85, .55, .2), .25, 1); WI = c.mat("wire", "paint", (.8, .8, .78), .45); CU = c.mat("copper", "metal", (.9, .5, .3), .3, 1)
S = dict(box=box(.03, .02, .012, .001), plate=prism(rounded(rect(.04, .03), .004), .004, .0006, [circle(.004, 24), slot(.012, .004, 0, .009)]), ell=prism([(0, 0), (.03, 0), (.03, .008), (.008, .008), (.008, .03), (0, .03)], .01, .0008), knob=lathe([(0, 0), (.01, 0), (.01, .006), (.006, .012), (0, .012)], 40, .001),
    ring=lathe([(.008, 0), (.012, 0), (.012, .004), (.008, .004)], 40, .0005, closed=True), cut=lathe([(.008, 0), (.012, 0), (.012, .004), (.008, .004)], 20, .0005, closed=True, a0=20, a1=250), pipe=tube(bends([(0, 0, 0), (.02, 0, 0), (.02, .02, 0), (.02, .02, .02)], .006), .003, 14), loop=tube(curve([(.012, 0, 0), (0, .012, .004), (-.012, 0, 0), (0, -.012, .004)], 8, True), .002, 10, True),
    hexbolt=hexbolt(.006), capscrew=capscrew(.006), panhead=panhead(.006), nut=nut(.006), insert=insert(.006), stake=stake(.006), plug=plug(.018, .04), strap=strap(curve([(0, 0, 0), (.015, 0, .006), (.03, 0, 0)], 8), .006, .001, Z),
    cyl=cyl(.008, .01), torus=torus(.012, .003), dome=join([dome(.008, .005), cyl(.0079, .002, z=-.0025)]), washer=washer(.006), rivet=rivet(.006), screw=screw(.006), stud=stud(.006), helix=tube(helix(.01, .005, 4), .0008, 8), sleeve=sleeve([(0, 0, 0), (.03, 0, 0)], .004), text=text("KIT 1", .008, up=.0004))
for i, (n, p) in enumerate(S.items()): check(p, n); c.add(p, AL, place((.05 * (i % 8), .045 * (i // 8), 0)))
c.add(bundle(curve([(0, .1, .01), (.15, .12, .01), (.3, .09, .01), (.4, .11, .01)], 14), 7, .0012, [WI, WI, CU, WI, GO, WI, WI], WI, .05))
if "foil" in sys.argv:
    t = time.time(); f = F.Foil(sg.box(0, 0, .5, .4), .008, .02, (.12, .012), under=F.bumps([(.3, .2, .12, .09, 20, .03)]), seed=3); print("foil", len(f.t), f"{time.time() - t:.1f} s"); f.thin(.5); c.add(f.part(F.plane((0, .2, 0), X, Y), FO)); c.add(f.tape([(.02, .05), (.48, .06)], .02, TA)); c.add(f.patch((.12, .3), .05, 10, TA))
    t = time.time(); f = F.Foil(sg.box(0, 0, .5, .4), .008, (.035, .01), (.10, .01), seed=5, crumple=.03); f.thin(.5); c.add(f.part(F.plane((.55, .2, 0), X, Y), GO)); print(f"{time.time() - t:.1f} s")
    t = time.time(); d = sg.Point(0, 0).buffer(.25, 48) - sg.Point(0, 0).buffer(.08, 32); f = F.Foil(d, .008, .02, (.08, .01), seed=7); f.thin(.5); c.add(f.part(F.plane((1.35, .4, 0), X, Y), FO)); print(f"{time.time() - t:.1f} s")
c.shot("table", (.2, -.1, .3), (.2, .06, 0), 50, 11); c.shot("foils", (.7, -.5, .9), (.8, .38, 0), 50, 16, (-.8, .3, .5)); c.save(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../out/craftb"), "kitb")
