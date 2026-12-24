"""Ground polygons in the plane: land with quays and piers, streets, paving, green, still water.
Writes ground.pkl (shapely polygons in local metres) for the terrain mesh, the lamps and the maps."""
import pickle, shapely, duckdb, time
from shapely import STRtree
from common import *
from sites import LAWNS

t0 = time.time()
def log(*a): print(f"[{time.time()-t0:5.0f}s]", *a, flush=True)
R_NEAR = 3300.0
D = pickle.load(open(f"{TMP}/osm.pkl", "rb"))
Z = np.load(f"{TMP}/dtm.npz"); R, S = float(Z["R"]), float(Z["S"]); DSM = Z["dsm"]
def dsm(x, z): return DSM[np.clip(((np.asarray(z) + R) / S + .5).astype(int), 0, 4600), np.clip(((np.asarray(x) + R) / S + .5).astype(int), 0, 4600)]
polys = lambda g: [p for p in shapely.get_parts(g) if p.geom_type == "Polygon"] if g is not None else []
U = lambda gs: shapely.union_all(np.array([g for g in gs if g is not None and not g.is_empty], dtype=object), grid_size=0.01)
con = duckdb.connect(); con.execute("LOAD spatial")
def ov(sql): return shapely.make_valid(geom_to_local(shapely.from_wkb([bytes(r[0]) for r in con.execute(sql).fetchall()])))

# --- land: coastline, minus sea-level waters, plus piers and breakwaters
land = shapely.from_wkb(np.load(f"{TMP}/land.npy").tobytes())
water, ponds = [], []
for g in ov(f"SELECT ST_AsWKB(geometry) FROM '{TMP}/overture/water.parquet' WHERE subtype IN ('river','lake','reservoir','canal','water','pond','stream') AND ST_Dimension(geometry)=2"):
    for p in polys(g):
        if p.area < 60: continue
        c = np.asarray(p.exterior.coords)
        low = np.median(dsm(c[:, 0], c[:, 1]))
        if low < 2.5 and p.area > 3000: water.append(p.buffer(1.0))   # the sea plane shows here
        elif np.hypot(*c[0]) < 25000 and p.area > (60 if np.hypot(*c[0]) < 3000 else 4000): ponds.append(p)
piers = []
for g, t, i in D["area"]:
    if t.get("man_made") in ("pier", "breakwater", "groyne", "quay") and np.hypot(*g.representative_point().coords[0]) < 14000: piers.append(g)
for g, t, i in D["line"]:
    if t.get("man_made") in ("pier", "breakwater", "groyne", "quay") and not g.is_closed and np.hypot(*g.coords[0]) < 14000:
        piers.append(g.buffer({"pier": 1.6, "quay": 2.5}.get(t["man_made"], 5.0), cap_style="flat"))
sea_piers = U(piers).difference(land.buffer(0.3))
# long thin "buildings" standing in the sea are breakwaters
mole = []
for g, t, i in D["area"]:
    if "building" in t and g.area > 1500 and np.hypot(*g.representative_point().coords[0]) < 12000:
        if 4 * np.pi * g.area / g.length ** 2 < 0.06 and not land.intersects(g.representative_point()): mole.append((i, g))
log("moles", [(i, round(g.length / 2)) for i, g in mole])
land2 = U([land.difference(U(water)), sea_piers, *[g for _, g in mole]])
log("land", len(polys(land2)), "water bodies", len(water), "ponds", len(ponds))

# --- streets near the origin
WID = dict(motorway=11.5, trunk=10.5, primary=9.0, secondary=8.0, tertiary=7.0, residential=5.2, unclassified=5.5, living_street=4.4,
           service=3.6, busway=7.0, motorway_link=6.0, trunk_link=6.0, primary_link=5.5, secondary_link=5.5, tertiary_link=5.0, rest_area=5)
FOOT = dict(pedestrian=5.0, footway=2.2, steps=2.6, path=1.8, cycleway=2.2, corridor=0, platform=3)
def num(s, d):
    try: return float(str(s).split(";")[0].split()[0].replace(",", "."))
    except Exception: return d
streets = []                                                         # (line, width, class, tags, over water)
for g, t, i in D["line"]:
    h = t.get("highway")
    if h not in WID and h not in FOOT or t.get("area") == "yes" or t.get("tunnel", "no") not in ("no",) or t.get("indoor") == "yes" or num(t.get("layer"), 0) < 0: continue
    w = WID.get(h) or FOOT.get(h)
    if "lanes" in t and h in WID: w = max(w * .8, min(6, num(t["lanes"], 2)) * 3.2 + .6)
    if "width" in t and 1.5 < num(t["width"], 0) < 40: w = num(t["width"], w)
    if w: streets.append((g, w, h, t, t.get("bridge", "no") != "no"))
circ = shapely.Point(0, 0).buffer(R_NEAR, 64)
near = [s for s in streets if s[0].intersects(circ)]
bld = ov(f"SELECT ST_AsWKB(geometry) FROM '{TMP}/overture/building.parquet' WHERE bbox.xmin > 28.93 AND bbox.xmax < 29.03 AND bbox.ymin > 40.97 AND bbox.ymax < 41.045")
bld = bld[shapely.area(bld) > 12]
log("near streets", len(near), "buildings", len(bld))
landn = land2.intersection(circ)
def buf(sel, extra=0): return [g.buffer(w / 2 + extra, quad_segs=3) for g, w, h, t, b in near if sel(h) and not (b and not landn.contains(g.interpolate(.5, normalized=True)))]
houses = U(bld)
log("houses joined")
clean = lambda g, r=.35: g.buffer(-r, quad_segs=1, join_style="mitre").buffer(r, quad_segs=1, join_style="mitre").simplify(.25)
asphalt = clean(U(buf(lambda h: h in WID)).intersection(landn).difference(houses.buffer(.7, quad_segs=1, join_style="mitre")))
log("asphalt", asphalt.area / 1e6, "km2", shapely.get_num_coordinates(asphalt), "vertices")
areas = lambda f: [g for g, t, i in D["area"] if f(t) and g.intersects(circ)]
squares = areas(lambda t: (t.get("highway") in ("pedestrian", "footway", "service", "living_street") or "area:highway" in t or t.get("place") == "square" or t.get("landuse") == "railway"
                or t.get("amenity") in ("parking", "bus_station", "ferry_terminal", "marketplace", "fountain") or t.get("man_made") in ("pier", "quay")) and "building" not in t)
paving = U(squares + buf(lambda h: h in FOOT) + buf(lambda h: h in WID, 2.4)).intersection(landn)
paving = clean(paving.difference(asphalt)).difference(asphalt)
log("paving", paving.area / 1e6, shapely.get_num_coordinates(paving))
green = areas(lambda t: (t.get("landuse") in ("grass", "forest", "flowerbed", "cemetery", "meadow", "recreation_ground", "village_green") or t.get("leisure") in ("park", "garden", "pitch")
              or t.get("natural") in ("wood", "scrub", "grassland", "grass", "heath")) and "building" not in t)
green = clean(U(green).intersection(landn).difference(U([asphalt, paving])), .5)
lawn = U([shapely.Polygon(p) for p in LAWNS]).difference(asphalt); paving = paving.difference(lawn); green = U([green, lawn])
log("green", green.area / 1e6, shapely.get_num_coordinates(green))
pond = U([p.simplify(.3) for p in ponds]).difference(asphalt)
pickle.dump(dict(land=land2, land_raw=land, asphalt=asphalt, paving=paving, green=green, pond=pond, streets=streets, R_NEAR=R_NEAR,
                 moles=[i for i, _ in mole]), open(f"{TMP}/ground.pkl", "wb"), protocol=5)
log("done")
