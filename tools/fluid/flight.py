"""flight.py RUNDIR DROP_MM: do the free drops of a run fly as they should? Follows them through the .parts files (tracks of info.py): sideways speed must stay, upward speed fall by g."""
import sys, os, numpy as np
here = os.path.dirname(os.path.abspath(__file__)); G = 9.81; run = sys.argv[1]; src = open(os.path.join(here, "info.py")).read(); exec(src[src.index("def tracks"):src.index("def describe")])
F = []
for l in open(os.path.join(run, "frames.txt")):
    t, n = l.split(); f = os.path.join(run, "rtm", n + ".parts")
    if n[0] == "v" and os.path.exists(f): F.append({"t": float(t), "drops": [[float(x) / 1000 for x in q.split()] for q in open(f) if q[0] != "b"]})
rows = []
for T in tracks(F):
    t, p = np.array(T["t"]), np.array(T["p"])
    if len(t) < 8: continue
    h = len(t) // 2; a, b = [np.array([np.polyfit(t[s] - t[s][0], p[s][:, k] + (G * (t[s] - t[s][0]) ** 2 / 2 if k == 1 else 0), 1)[0] for k in range(3)]) for s in (slice(0, h), slice(h, None))]; dt = t[h] - t[0]
    rows.append((len(t), np.median(T["r"]) * 1000, np.hypot(a[0], a[2]), np.hypot(b[0], b[2]), a[1], b[1] + G * dt, np.hypot(p[-1][0], p[-1][2]) * 1000 / float(sys.argv[2])))
rows.sort(key=lambda r: -r[0]); print("frames radius/mm | sideways m/s: first, second half | upward, second corrected by g | last distance/D"); [print("%4d %6.3f | %6.3f %6.3f | %6.3f %6.3f | %5.2f" % r) for r in rows[:22]]
R = np.array(rows); print("%d drops; median loss of sideways speed %.1f %%, of upward speed %.3f m/s" % (len(R), 100 * np.median(1 - R[:, 3] / R[:, 2]), np.median(R[:, 4] - R[:, 5])))
