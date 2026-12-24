"""Every building block once: closed, facing out. Writes kit.rtm, a table of samples to look at."""
from kit import *
rr = [np.c_[rrect(a, b, c), np.full(4 * 6 + 32, z)] for a, b, c, z in ((.02, .015, .004, 0), (.02, .015, .004, .006), (.019, .014, .0035, .007), (.008, .008, .003, .012))]
S = dict(loft=loft(rr, caps=(1, 1)),
    box=box(.03, .02, .01, .001), plate=prism(rect(.04, .03), .004, .0006, [circle(.004, 24), slot(.012, .004, x=.0, y=.009)], r=.004), ell=prism([(0, 0), (.03, 0), (.03, .008), (.008, .008), (.008, .03), (0, .03)], .01, .0008),
    knob=lathe([(0, 0), (.01, 0), (.01, .006), (.006, .012), (0, .012)], 40, r=[0, .001, .001, .001, 0]), ring=lathe([(.008, 0), (.012, 0), (.012, .004), (.008, .004)], 40, r=.0005, closed=True), cut=lathe([(.008, 0), (.012, 0), (.012, .004), (.008, .004)], 20, r=.0005, closed=True, a0=20, a1=250),
    pipe=tube(bend([(0, 0, 0), (.02, 0, 0), (.02, .02, 0), (.02, .02, .02)], .006), .003, 14), loop=tube(curve([(.012, 0, 0), (0, .012, .004), (-.012, 0, 0), (0, -.012, .004)], 8, True), .002, 10, closed=True),
    hexbolt=hexbolt(.004), capscrew=capscrew(.004), rivet=rivet(.006), slotscrew=slotscrew(.007), phillips=phillips(.007))
c = Craft("kit", "samples"); c.mat("metal", "metal", (.8, .8, .82), .3, 1)
for k, (n, p) in enumerate(S.items()): check(p, n); c.add(p.at(place((.05 * (k % 5), .045 * (k // 5), 0))), "metal")
c.save()
