"""away.py NAME: where are the triangles that face away from their own normals? -> material, count, places"""
import sys, os, json, numpy as np
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../")
A = ROOT + "assets/craft/" + sys.argv[1]; f = open(A + ".rtm", "rb"); f.read(4); v, t, _ = (int(k) for k in np.fromfile(f, "<u4", 3)); P = np.fromfile(f, "<f4", 3 * v).reshape(-1, 3); N = np.fromfile(f, "<f4", 3 * v).reshape(-1, 3); np.fromfile(f, "<f4", 2 * v); I = np.fromfile(f, "<u4", 3 * t).reshape(-1, 3); K = np.fromfile(f, "<u4", t); M = json.load(open(A + ".json"))["materials"]
g = np.cross(P[I[:, 1]] - P[I[:, 0]], P[I[:, 2]] - P[I[:, 0]]); L = np.linalg.norm(g, axis=1); bad = np.where(np.einsum("ij,ij->i", g, N[I].sum(1)) < 0)[0]
for k in np.unique(K[bad]):
    b = bad[K[bad] == k]; q = np.round(P[I[b]].mean(1) / .1) * .1; u, n = np.unique(q, axis=0, return_counts=True); o = np.argsort(-n)[:6]; print(f"{M.get(str(k), {}).get('name', k):10} {len(b):5}  largest {L[b].max() / 2 * 1e6:.2f} mm2 ", " ".join(f"({u[i][0]:.1f} {u[i][1]:.1f} {u[i][2]:.1f})x{n[i]}" for i in o))
