#!/usr/bin/env python3
"""Does the picture get what it reads? Checks events.txt against the job's table.   events.py [EVENTS.txt [OLD_EVENTS.txt]]   Positions are bars (24.25 = beat 1 of bar 24)."""
import sys
BAR = 82064 / 48000; rd = lambda f: [(l.split()[1], float(l.split()[2]) / BAR, float(l.split()[3])) for l in open(f) if l.startswith("E ")]
E = rd(sys.argv[1] if len(sys.argv) > 1 else "music/out/events.txt"); at = lambda tr, b: any(t in tr and abs(p - b) < 1e-3 for t, p, v in E); bad = 0
def need(what, tr, bars):
    global bad; miss = [b for b in bars if not at(tr, b)]; bad += len(miss); print(f"{'ok  ' if not miss else 'MISS'} {what}: {', '.join(tr)} on {len(bars)} places" + (f"; missing {[round(b, 4) for b in miss]}" if miss else ""))
need("light lands on the water", ["kick", "boom"], [4]); need("light from the side, dark again, four rings", ["boom"], [6, 8, 10, 10 + 1 / 16, 10 + 2 / 16, 10 + 3 / 16]); need("first beat", ["kick"], [12, 13, 14, 15, 16, 17]); need("first beat", ["snare"], [12.5, 13.5, 14.5, 16.5, 17.5]); need("fronts in the drop", ["pad"], [18, 19, 20, 21])
if len(sys.argv) > 2:
    s = lambda e: [(round(p, 5)) for t, p, v in e if t == "snare" and 27.999 < p < 30.45]; a, b = s(rd(sys.argv[2])), s(E); same = len(a) == len(b) == 20 and all(abs(x - y) < 1e-4 for x, y in zip(a, b)); bad += not same; print("ok   the roll: twenty snares where they were" if same else f"MISS the roll: {len(b)} snares, {len(a)} before")
for b in range(32, 48): need(f"drop {b}", ["wob"], [b])
need("the drop", ["kick"], [32, 41.75, 42, 43, 44, 44.5, 45, 45.5, 47]); need("lasers", ["kick", "snare"], [46 + s / 16 for s in (0, 2, 4, 6, 9, 11, 13)]); need("the burst", ["flash"], [56.5, 62.30, 62.36, 62.47, 62.62]); need("the climb", ["strike"], [64, 64.75]); need("surges", ["kick"], [66 + q / 4 for q in range(48)]); need("strokes", ["strike"], [68.5, 69.5, 70, 70.5, 71] + [72 + q / 4 for q in range(24)] + [79.25, 79.5, 79.75, 80])
need("space", ["strike"], [88, 91, 91.25, 91.5, 92, 92.25, 92.5, 94.5, 95 + 10 / 16, 96.5, 97 + 10 / 16, 98.5, 99.5, 100.25, 100.75] + [101 + q / 4 for q in range(4)] + [102 + q / 8 for q in range(8)] + [103.5 + q / 16 for q in range(8)]); need("red ring", ["pad"], [88.75, 90, 92]); need("Earth to Moon", ["strike"], [105.25]); need("Earth to Moon", ["answer"], [106])
for k in (0, 2, 4):      # the turns the Earth plays; the Moon shows the same ones again
    n = sum(1 for t, p, v in E if t in ("strike", "kick", "snare", "stab", "thud") and 108 + .75 * k - 1e-4 <= p < 108.75 + .75 * k - 1e-4); bad += n < 5; print(f"{'ok  ' if n >= 5 else 'MISS'} turn {k} of the wheel: {n} events")
need("REAL", ["real"], [115.25]); need("TIME", ["time"], [116]); print("tape gestures:", [(round(p, 3), v) for t, p, v in E if t == "tape"] or "none"); print("all there" if not bad else f"{bad} missing")
