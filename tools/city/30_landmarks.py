"""landmarks.rtm (modelled one by one), historic.rtm (tombs, baths, madrasas, bazaars, all other mosques), numbers.json (number -> name, albedo, emission)."""
import json, sys, time, pickle
from ground import Ground
from geo import *
import hagia, mosques, historic, towers, bridges
t0 = time.time(); gr = Ground(); NUM, BASE = {}, 1 << 20
def num(name, albedo):
    """building number of a landmark (or of one of its materials); numbers from 2^20 up"""
    if name not in NUM: NUM[name] = dict(num=BASE + len(NUM), albedo=albedo)
    return NUM[name]["num"]
gnd = lambda x, z: float(gr.h(np.array([x]), np.array([z]))[0])
FILES = {"landmarks": (hagia.hagia_sophia, hagia.hagia_lights, hagia.precinct, mosques.all_mosques, mosques.nuru_court, towers.all_towers, bridges.all_bridges), "historic": (historic.historic, historic.bazaar, historic.city_mosques)}
lamps, floods, BRIGHT = [], [], 2.2                             # floodlit walls outshine the streets
GROUP = []
for f, parts in FILES.items():
    G = Geo()
    for q in parts: n = G.tris(); t = time.time(); q(G, num, gnd); print(f"{q.__name__}: {G.tris() - n} triangles, {time.time()-t:.1f} s", flush=True)
    p, i, n, u, t = G.arrays(); write_rtm(f"{OUT}/{f}.rtm", p, i, n, u, t); lamps += G.lights; floods += [(*q[:9], q[9] * BRIGHT, *q[10:]) for q in G.floods]; print(f"{f}.rtm", len(p), "vertices", len(i), "triangles", round(time.time() - t0), "s", flush=True)
for v in NUM.values():
    if v["num"] in bridges.NUM_EMIT: v["emit"] = bridges.NUM_EMIT[v["num"]]
np.savez(f"{TMP}/lm_lights.npz", lamps=np.array(lamps, np.float32), floods=np.array(floods, np.float32)); np.save(f"{TMP}/bridge_traffic.npy", np.array(bridges.CARS, np.float32)); print("lights", len(lamps), "floods", len(floods), "cars", len(bridges.CARS))
save_json(f"{OUT}/numbers.json", NUM)
