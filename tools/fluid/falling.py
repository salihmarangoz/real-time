"""Frames before the contact: a round drop over the flat pool. falling.py OUTDIR DROP_MM SPEED_M_S GAP_MM TIME... (seconds, <= 0; at 0 the drop's
lowest point is GAP_MM above the water). Writes OUTDIR/f_%04d.rtm."""
import sys, os, numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from rtm import write_rtm
out, d, u, gap = sys.argv[1], float(sys.argv[2]) * 1e-3, float(sys.argv[3]), float(sys.argv[4]) * 1e-3; times = [float(x) for x in sys.argv[5:]]; OUTER, N, G = .072, 128, 9.81
V, I = [], {}                                              # sphere: octahedron split into N edges a side
def vert(p):
    k = tuple(p)
    if k not in I: q = np.sin(np.pi / 2 * np.array(p) / N); I[k] = len(V); V.append(q / np.linalg.norm(q))
    return I[k]
T = []
for s in range(8):
    g = np.array([1 - 2 * (s & 1), 1 - (s & 2), 1 - (s >> 1 & 2)]); f = g.prod() < 0
    for i in range(N):
        for j in range(N - i):
            W = lambda a, b: vert((int(g[0]) * (N - a - b), int(g[1]) * a, int(g[2]) * b)); t = [W(i, j), W(i + 1, j), W(i, j + 1)]; T.append(t[::-1] if f else t)
            if i + j < N - 1: t = [W(i + 1, j), W(i + 1, j + 1), W(i, j + 1)]; T.append(t[::-1] if f else t)
S = np.array(V, np.float32); T = np.array(T, np.uint32); M = 24; g = np.linspace(-OUTER, OUTER, M + 1)
Q = np.stack([np.repeat(g, M + 1), np.zeros((M + 1) ** 2), np.tile(g, M + 1)], 1).astype(np.float32); a = (np.arange(M)[:, None] * (M + 1) + np.arange(M)).ravel()
F = np.concatenate([np.stack([a, a + 1, a + M + 2], 1), np.stack([a, a + M + 2, a + M + 1], 1)]).astype(np.uint32)
for k, t in enumerate(times):
    c = d / 2 + gap - u * t - G * t * t / 2 if t < 0 else d / 2 + gap          # speed u at t = 0, falling freely
    write_rtm(os.path.join(out, "f_%04d.rtm" % k), np.concatenate([S * d / 2 + np.array([0, c, 0], np.float32), Q]), np.concatenate([S, np.tile(np.array([[0, 1, 0]], np.float32), (len(Q), 1))]), np.concatenate([T, F + len(S)]))
