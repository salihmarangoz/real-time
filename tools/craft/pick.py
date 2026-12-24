"""What is at this pixel?  blender -b -P tools/craft/pick.py -- NAME SHOT PX PY [PX PY ...]   pixels of a 1280 x 720 preview -> material, place in metres (then: weigh.py NAME x,y,z)"""
import json, os, sys
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
A = sys.argv[sys.argv.index("--") + 1:]; D = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../assets/craft/") + A[0]; info = json.load(open(D + ".json"))
with open(D + ".rtm", "rb") as f: f.read(4); v, t, _ = (int(k) for k in np.fromfile(f, "<u4", 3)); P = np.fromfile(f, "<f4", 3 * v).reshape(-1, 3); f.seek(20 * v, 1); I = np.fromfile(f, "<u4", 3 * t).reshape(-1, 3); K = np.fromfile(f, "<u4", t)
q = info["extra"]["shots"][A[1]] if "extra" in info else info["shots"].get(A[1]) if A[1] in info.get("shots", {}) else None
if q is None: e, a, mm = A[1].split("/")[:3]; q = dict(eye=[float(x) for x in e.split(",")], at=[float(x) for x in a.split(",")], mm=float(mm))
tree = BVHTree.FromPolygons(P.tolist(), I.tolist(), all_triangles=True); e = np.array(q["eye"], float); w = np.array(q["at"], float) - e; w /= np.linalg.norm(w); r = np.cross(w, (0, 1, 0)); r /= np.linalg.norm(r); u = np.cross(r, w)
for x, y in zip(A[2::2], A[3::2]):
    d = w + (r * (float(x) - 640) + u * (360 - float(y))) / 1280 * 36 / q["mm"]; h = tree.ray_cast(Vector(e), Vector(d / np.linalg.norm(d))); print(f"pick {x} {y}:", "nothing" if h[0] is None else f"{info['materials'].get(str(int(K[h[2]])), {}).get('name', K[h[2]])} at {h[0][0]:.4f},{h[0][1]:.4f},{h[0][2]:.4f}")
