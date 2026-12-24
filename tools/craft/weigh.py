"""Where do the triangles go?  weigh.py CRAFT [LINES]: runs a craft's script and lists the lines that add most of them
  weigh.py CRAFT x,y,z [RADIUS]: which lines put something within RADIUS (0.01) of this place?"""
import runpy, sys, traceback
import numpy as np
import kit
name, a = sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else "25"; at = np.array([float(v) for v in a.split(",")]) if "," in a else None; r = float(sys.argv[3]) if len(sys.argv) > 3 else .01; W = {}; add = kit.Craft.add
def spy(s, part, mat, M=None):
    o = add(s, part, mat, M)
    if part is not None:
        p = s.parts[-1][0]; f = [q for q in traceback.extract_stack() if q.filename.endswith(name + ".py") and q.name not in ("<lambda>", "addg")]; k = (" < ".join(f"{q.lineno} {q.name}" for q in f[::-1][:3 if at is not None else 1]), mat if isinstance(mat, str) else "ids")
        W[k] = W.get(k, 0) + (len(p.tri) if at is None else int((np.linalg.norm(p.pos - at, axis=1) < r).sum()))
    return o
kit.Craft.add = spy; kit.Craft.save = lambda *a, **k: None; sys.argv = [name + ".py"]; runpy.run_path(name + ".py", run_name="__main__")
for k, v in sorted(W.items(), key=lambda x: -x[1])[:25 if at is not None else int(a)]:
    if v: print(v, *k)
