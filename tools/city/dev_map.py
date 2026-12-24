"""Debug map of the OSM data: dev_map.py X Z HALF PX OUT.png"""
import sys, pickle, numpy as np, shapely, cv2
from common import *
cx, cz, half, px, out = float(sys.argv[1]), float(sys.argv[2]), float(sys.argv[3]), int(sys.argv[4]), sys.argv[5]
D = pickle.load(open(f"{TMP}/osm.pkl", "rb"))
k = px / (2 * half); img = np.full((px, px, 3), 250, np.uint8)
box = shapely.box(cx - half, cz - half, cx + half, cz + half)
def pt(c): c = np.asarray(c); return ((c - [cx - half, cz - half]) * k * 16).astype(np.int32)
def poly(g, col, line=(60, 60, 60), w=1):
    for p in (g.geoms if hasattr(g, "geoms") else [g]):
        r = [pt(x.coords) for x in [p.exterior, *p.interiors]]
        if col: cv2.fillPoly(img, r, col, cv2.LINE_AA, 4)
        cv2.polylines(img, r, True, line, w, cv2.LINE_AA, 4)
A = [(g, t, i) for g, t, i in D["area"] if g.intersects(box)]
for g, t, i in A:
    if t.get("landuse") in ("grass", "forest", "flowerbed") or t.get("leisure") in ("park", "garden") or t.get("natural") in ("wood", "scrub"): poly(g, (190, 235, 190), (150, 200, 150))
for g, t, i in A:
    if t.get("natural") == "water" or t.get("amenity") == "fountain": poly(g, (250, 210, 160))
    if "highway" in t or "area:highway" in t: poly(g, (225, 225, 240), (200, 200, 220))
for g, t, i in D["line"]:
    if "highway" in t and g.intersects(box): cv2.polylines(img, [pt(g.coords)], False, (120, 170, 255), 2, cv2.LINE_AA, 4)
    if t.get("railway") == "tram" and g.intersects(box): cv2.polylines(img, [pt(g.coords)], False, (200, 60, 200), 1, cv2.LINE_AA, 4)
    if "barrier" in t and g.intersects(box): cv2.polylines(img, [pt(g.coords)], False, (60, 60, 160), 1, cv2.LINE_AA, 4)
for g, t, i in A:
    if "building" in t: poly(g, (205, 205, 205))
for g, t, i in A:
    if "building:part" in t: poly(g, (160, 200, 250) if t.get("roof:shape") != "dome" else (250, 170, 170))
for (x, z), t, i in D["node"]:
    if abs(x - cx) < half and abs(z - cz) < half:
        p = (int((x - cx + half) * k), int((z - cz + half) * k))
        if t.get("natural") == "tree": cv2.circle(img, p, 3, (40, 140, 40), -1)
        elif t.get("highway") == "street_lamp": cv2.circle(img, p, 3, (0, 200, 255), -1)
        elif "minaret" in str(t): cv2.circle(img, p, 6, (0, 0, 255), -1)
        elif "man_made" in t or "historic" in t: cv2.circle(img, p, 4, (255, 0, 0), -1); cv2.putText(img, t.get("name", t.get("man_made", t.get("historic")))[:24], p, 0, .35, (120, 0, 0), 1, cv2.LINE_AA)
if len(sys.argv) > 6:
    for g, t, i in A:
        if "building" in t or "building:part" in t:
            s = {a: b for a, b in t.items() if a in ("name", "building", "building:part", "height", "min_height", "building:levels", "roof:shape", "roof:height", "building:colour", "tower:type", "man_made", "ele")}
            c = g.representative_point(); b = g.bounds
            print(f"{i} c=({c.x:.1f},{c.y:.1f}) size={b[2]-b[0]:.1f}x{b[3]-b[1]:.1f} area={g.area:.0f} n={shapely.get_num_coordinates(g)} {s}")
    for (x, z), t, i in D["node"]:
        if abs(x - cx) < half and abs(z - cz) < half and ("man_made" in t or "historic" in t or "tower:type" in t): print("node", i, f"({x:.1f},{z:.1f})", t)
cv2.imwrite(out, img)
