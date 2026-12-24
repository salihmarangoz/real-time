"""check.py NAME...: does a finished craft keep the rules (file, ids, kinds, limits, notes)? Prints its head, asserts the rest"""
import json, os, sys
import numpy as np
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../")
A = ROOT + "assets/craft/"; KINDS = set("foil cells mirror metal paint black glass retro mesh ablative".split())
for n in sys.argv[1:]:
    d = json.load(open(A + n + ".json")); f = open(A + n + ".rtm", "rb"); assert f.read(4) == b"RTM1"; v, t, fl = (int(k) for k in np.fromfile(f, "<u4", 3)); assert fl == 7
    P, N, U, I, K = (np.fromfile(f, c, m) for c, m in (("<f4", 3 * v), ("<f4", 3 * v), ("<f4", 2 * v), ("<u4", 3 * t), ("<u4", t))); assert f.read() == b"" and len(K) == t and I.max() < v; P, N, I = P.reshape(-1, 3), N.reshape(-1, 3), I.reshape(-1, 3)
    assert np.isfinite(P).all() and np.isfinite(U).all() and abs(np.linalg.norm(N, axis=1) - 1).max() < 1e-3; g = np.cross(P[I[:, 1]] - P[I[:, 0]], P[I[:, 2]] - P[I[:, 0]]); against = int((np.einsum("ij,ij->i", g, N[I].sum(1)) < 0).sum()); assert against == 0, against
    ids = set(int(k) for k in np.unique(K)); mats = {int(k): m for k, m in d["materials"].items()}; base = d.get("retro", {}).get("id_base", 10 ** 9); lost = [k for k in ids if k not in mats and k < base]; assert not lost, lost; assert all(m["kind"] in KINDS for m in mats.values()), [m["kind"] for m in mats.values() if m["kind"] not in KINDS]
    assert 100_000 <= t <= 900_000, t; lo, hi = np.array(d["box"]); far = [k for k, p in d["points"].items() if ((np.array(p) < lo - .1) | (np.array(p) > hi + .1)).any()]; assert not far, far; assert d["sources"] and d["what"] and d["why_still_there"] and d["orbit_km"]; q = np.unique(np.round(P * 1e5).astype(np.int64), axis=0, return_inverse=True)[1].ravel()[I]; q = np.sort(q[(q[:, 0] != q[:, 1]) & (q[:, 1] != q[:, 2]) & (q[:, 0] != q[:, 2])], axis=1); same = len(q) - len(np.unique(q, axis=0))      # the same three corners twice: coincident faces
    print(f"== {n}: {t} triangles, {os.path.getsize(A + n + '.rtm') / 1e6:.1f} MB, {len(mats)} materials, {same} doubled triangles\n  size {d['size_m']} m, orbit {d['orbit_km']}\n  what: {d['what']}\n  why: {d['why_still_there']}\n  frame: {d.get('frame', '-')}\n  note: {d.get('note', '-')}\n  points: {', '.join(d['points'])}")
    for k, q in d["shots"].items(): print(f"  shot {k}: {q.get('idea', '-')}")
    print("  materials: " + ", ".join(f"{m['name']}/{m['kind']}" for m in mats.values()) + "\n  sources: " + "; ".join(f"{s['url']} ({s['licence']})" for s in d["sources"]))
