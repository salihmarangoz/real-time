"""info.py RUNROOT DROP_MM OUT.json: what happens when, from the lists of free drops the mesher writes (*.parts) and the meshes.
Follows every free drop from frame to frame; all lengths metres, times seconds (0: contact), y up."""
import sys, os, re, json, math, numpy as np
root, mm, out = sys.argv[1], float(sys.argv[2]), sys.argv[3]; here = os.path.dirname(os.path.abspath(__file__)); G = 9.81
sys.path.insert(0, here); from rtm import read_rtm
def par(name): return dict(re.findall(r"-(\w+) ([\d.]+)", re.search(r'SIM_%s="(.*)"' % name, open(os.environ.get("PARAMS", os.path.join(here, "params.sh"))).read())[1]))
def load(name):
    F = []
    for line in open(os.path.join(root, name, "frames.txt")):
        t, n = line.split(); f = {"t": float(t), "name": n, "drops": [], "h": 0., "r": 0., "top": 0., "wide": 0.}
        m = read_rtm(os.path.join(root, name, "rtm", n + ".rtm")); f["low"] = float(m["pos"][:, 1].min())
        if n[0] == "v":
            for l in open(os.path.join(root, name, "rtm", n + ".parts")):
                w = l.split()
                if w[0] == "body": f["h"], f["top"], f["r"], f["wide"] = [float(w[i]) / 1000 for i in (2, 4, 6, 8)]
                else: f["drops"].append([float(x) / 1000 for x in w])
        F.append(f)
    return F
def tracks(F):
    live, done = [], []
    for i, f in enumerate(F):
        P = [np.array(d) for d in f["drops"]]; used = set(); pairs = []
        for a, T in enumerate(live):
            dt = f["t"] - T["t"][-1]; q = T["p"][-1] + T["v"] * dt - np.array([0, G * dt * dt / 2, 0])
            for b, p in enumerate(P):
                d = np.linalg.norm(p[:3] - q); k = p[3] / T["r"][-1]
                if d < max(1.2 * p[3], 6e-4 + (3 * dt if len(T["t"]) == 1 else .3 * dt)) and .75 < k < 1.33: pairs.append((d, a, b))
        hit = {}
        for d, a, b in sorted(pairs):
            if a in hit or b in used: continue
            hit[a] = b; used.add(b)
        nxt = []
        for a, T in enumerate(live):
            if a not in hit: done.append(T); continue
            p = P[hit[a]]; dt = f["t"] - T["t"][-1]; v = (p[:3] - T["p"][-1]) / dt - np.array([0, G * dt / 2, 0]); T["v"] = v if len(T["t"]) == 1 else .6 * T["v"] + .4 * v; T["p"].append(p[:3]); T["r"].append(p[3]); T["t"].append(f["t"]); nxt.append(T)
        for b, p in enumerate(P):
            if b not in used: nxt.append({"p": [p[:3]], "r": [p[3]], "t": [f["t"]], "v": np.zeros(3), "frame": i})
        live = nxt
    return done + live
def describe(T, F):
    n = min(len(T["t"]), 9); t, p = np.array(T["t"][:n]), np.array(T["p"][:n]); s = t - t[0]; q = p + np.outer(G * s * s / 2, [0, 1, 0])
    v = np.array([np.polyfit(s, q[:, k], 1)[0] for k in range(3)]) if n > 2 else np.zeros(3); top = T["p"][-1] if v[1] <= 0 else p[0] + v * v[1] / G - np.array([0, v[1] ** 2 / G / 2, 0]); R = lambda a: [round(float(x), 5) for x in a]
    return {"detached_frame": T["frame"], "detached_time": round(float(t[0]), 6), "position": R(p[0]), "velocity": R(v), "speed": round(float(np.linalg.norm(v)), 4), "radius": round(float(np.median(T["r"])), 6), "followed_frames": len(T["t"]), "seen_until": round(float(T["t"][-1]), 6), "last_position": R(T["p"][-1]),
            "highest_time": round(float(t[0] + max(v[1], 0) / G), 6), "highest_y": round(float(p[0][1] + max(v[1], 0) ** 2 / G / 2), 5)}
J = {"units": "metres, seconds, y up; time 0 is the contact, frames count from 0", "drop_diameter": mm / 1000}
for name in ("crown", "jet"):
    if not os.path.exists(os.path.join(root, name, "frames.txt")): continue
    F, P = load(name), par(name); Fr, We, Re = [float(P[k]) for k in ("Fr", "We", "Re")]; U = math.sqrt(Fr * G * mm / 1000); T = [t for t in tracks(F) if t["t"][0] >= 0 and F[t["frame"]]["name"] != "v_0000" and len(t["t"]) >= 3]; T.sort(key=lambda t: t["t"][0]); D = [describe(t, F) for t in T]
    k = {"file": name + ".rts", "frames": len(F), "first_time": F[0]["t"], "last_time": F[-1]["t"], "contact_frame": next(i for i, f in enumerate(F) if f["t"] >= 0), "impact_speed": round(U, 4), "D_over_U": round(mm / 1000 / U, 6), "We": We, "Re": Re, "Fr": Fr, "film_depth_in_D": float(P["h"]),
         "per_frame": {"time": [round(f["t"], 6) for f in F], "height": [round(f["h"], 5) for f in F], "radius": [round(f["r"], 5) for f in F], "highest_point": [round(f["top"], 5) for f in F], "lowest_point": [round(f["low"], 5) for f in F], "free_drops": [len(f["drops"]) for f in F]}}
    if name == "crown":
        a = max(range(len(F)), key=lambda i: F[i]["h"]); hero = re.search(r"HERO=(\w+)", open(os.environ.get("PARAMS", os.path.join(here, "params.sh"))).read())[1]; h = next(i for i, f in enumerate(F) if f["name"] == hero)
        say = lambda i: {"frame": i, "time": round(F[i]["t"], 6), "height": round(F[i]["h"], 5), "diameter": round(2 * F[i]["r"], 5), "widest_diameter": round(2 * F[i]["wide"], 5), "highest_point": round(F[i]["top"], 5), "free_drops": len(F[i]["drops"])}
        flying = []
        for q in tracks(F):
            for i in range(len(q["t"])):
                if q["t"][i] == F[h]["t"]:
                    lo, hi = max(i - 1, 0), min(i + 1, len(q["t"]) - 1); v = (q["p"][hi] - q["p"][lo]) / (q["t"][hi] - q["t"][lo]) if hi > lo else np.zeros(3)
                    flying.append({"at": [round(float(x), 5) for x in q["p"][i]], "radius": round(float(q["r"][i]), 6), "velocity": [round(float(x), 3) for x in v]})
        k["hero"] = {**say(h), "mesh": "crown_hero.rtm", "drops": sorted(flying, key=lambda d: -d["radius"])}; k["tallest"] = say(a); big = [d for d in D if d["radius"] > .02 * mm / 1000]; k["first_drops_pinch_off"] = big[:12]; k["drops_followed"] = len(big)
    else:
        c = min(range(len(F)), key=lambda i: F[i]["low"]); a = max(range(c, len(F)), key=lambda i: F[i]["top"]); up = next(i for i in range(c, len(F)) if F[i]["top"] > .5 * mm / 1000 and i > c)
        k["cavity_deepest"] = {"frame": c, "time": round(F[c]["t"], 6), "depth": round(-F[c]["low"], 5)}; k["jet_rises_through_half_a_drop"] = {"frame": up, "time": round(F[up]["t"], 6)}; k["jet_highest"] = {"frame": a, "time": round(F[a]["t"], 6), "height": round(F[a]["top"], 5)}
        k["droplets"] = [d for d in D if d["detached_frame"] > c and math.hypot(d["position"][0], d["position"][2]) < mm / 1000 and d["radius"] > .04 * mm / 1000]
    J[name] = k
json.dump(J, open(out, "w"), indent=1); s = json.loads(json.dumps(J)); [s[k].pop("per_frame", 0) for k in s if isinstance(s[k], dict)]; print(json.dumps(s, indent=1))
