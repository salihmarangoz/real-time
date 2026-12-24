"""Sampling times in D/U: `times.py crown|jet fields` for the simulator (dense), `times.py crown|jet frames` for the sequence.
The crown: segments (start, end, step of the frames, fields per frame), every frame is a field; the engine shows one mesh per picture where the steps are even, from its hero on at 1 : 31.
The jet: one frame for each of the 206 pictures from bar 60.0 to 62.0. TIME comes back in it: the first step is as long as the crown's last ones, and until picture COME it grows evenly, so slow motion falls from 1 : 31 to 1 : 16 and
stays there. Its drop lets go at t* 39.9: that is picture FREE, on bar 61.0. The frames lie between the fields, join.py makes them."""
import sys
SEG = {"crown": [(0, 1.5, .05, 2), (1.5, 10, .1, 2), (10, 36, .18, 2)], "jet": [(0, 3, .2, 2), (3, 10.2, .6, 2), (10.2, 22.2, .3, 1), (22.2, 66.12, .24, 2)]}[sys.argv[1]]
COME, FREE, FIRST = 42, 103, .18 * 2.944 / 2.4034
t = []
if sys.argv[1:] == ["jet", "frames"]:
    last = (39.96 - FIRST * COME / 2) / (FREE - COME / 2); t = [FIRST * i + (last - FIRST) * i * i / 2 / COME if i < COME else (FIRST + last) / 2 * COME + last * (i - COME) for i in range(206)]
else:
    for k, (a, b, s, m) in enumerate(SEG): s, n = (s / m, round((b - a) / s) * m) if sys.argv[2] == "fields" else (s, round((b - a) / s)); t += [a + s * i for i in range(n + (k == len(SEG) - 1))]
print("\n".join("%.4f" % x for x in t))
