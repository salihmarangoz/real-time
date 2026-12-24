"""thin.py NAME...: triangles without area or with a needle's shape (they break normals and cost rays), by material"""
import json, os, sys
import numpy as np
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../")
A = ROOT + "assets/craft/"
for n in sys.argv[1:]:
    f = open(A + n + ".rtm", "rb"); f.read(4); v, t, _ = (int(k) for k in np.fromfile(f, "<u4", 3)); P = np.fromfile(f, "<f4", 3 * v).reshape(-1, 3).astype(float); f.seek(20 * v, 1); I = np.fromfile(f, "<u4", 3 * t).reshape(-1, 3); K = np.fromfile(f, "<u4", t); M = {int(k): m["name"] for k, m in json.load(open(A + n + ".json"))["materials"].items()}
    a, b, c = P[I[:, 0]], P[I[:, 1]], P[I[:, 2]]; area = np.linalg.norm(np.cross(b - a, c - a), axis=1) / 2; long = np.max([np.linalg.norm(b - a, axis=1), np.linalg.norm(c - b, axis=1), np.linalg.norm(a - c, axis=1)], 0); high = 2 * area / np.maximum(long, 1e-30)
    for what, q in (("no area (height < 1 um)", high < 1e-6), ("needles (long > 200 x height, longer than 3 mm)", (long > 200 * high) & (long > .003) & (high >= 1e-6))):
        ids, k = np.unique(K[q], return_counts=True); o = np.argsort(-k)[:6]; print(f"{n}: {int(q.sum())} {what}: " + ", ".join(f"{M.get(int(ids[i]), ids[i])} {k[i]}" for i in o))
