"""jumps.py RUNDIR T0 T1 [REGION]: does the picture jump anywhere? For each pair of frames between T0 and T1 (D/U): how much the surface's acceleration-like change (position against the mean of its neighbours in time) is, in micrometres."""
import sys, os, numpy as np
from scipy.spatial import cKDTree
from rtm import read_rtm
run, a, b = sys.argv[1], float(sys.argv[2]), float(sys.argv[3]); times = [float(x) for x in open(os.path.join(run, "times.txt"))]
F = [(times[int(n[2:])], n) for n in (l.split()[1] for l in open(os.path.join(run, "frames.txt"))) if n[0] == "v" and a <= times[int(n[2:])] <= b]; prev = None
for t, n in F:
    m = read_rtm(os.path.join(run, "rtm", n + ".rtm")); P, N = m["pos"].astype(float), m["nrm"].astype(float); r = np.hypot(P[:, 0], P[:, 2]); k = r < .034; P, N = P[k], N[k]
    if prev is not None:
        Q, M, vq = prev; d, i = cKDTree(Q).query(P, workers=8); s = ((P - Q[i]) * M[i]).sum(1); ok = (d < 6e-4) & ((N * M[i]).sum(1) > .8); v = np.where(ok, s, np.nan)   # way along the normal since the frame before
        if vq is not None: e = v - vq[i]; e = e[np.isfinite(e)]; print("t* %6.2f  way per frame: median %5.1f um | change of that way: rms %5.2f  99%% %5.1f um" % (t, np.nanmedian(np.abs(v)) * 1e6, np.sqrt(np.mean(e ** 2)) * 1e6, np.percentile(np.abs(e), 99) * 1e6))
    else: v = None
    prev = (P, N, v)
