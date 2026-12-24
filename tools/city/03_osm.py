"""Read the OSM extract once; keep what the later steps use as pickles of (WKB in local metres, tags)."""
import osmium, pickle, os, sys, collections
import numpy as np, shapely
from common import *

fab = osmium.geom.WKBFactory()
layers = collections.defaultdict(list)
AREA = ("building", "building:part", "landuse", "leisure", "natural", "man_made", "amenity", "historic",
        "tourism", "area:highway", "place", "waterway", "railway", "public_transport", "water", "barrier", "highway")
LINE = ("highway", "railway", "barrier", "man_made", "natural", "historic", "waterway", "aeroway")

class H(osmium.SimpleHandler):
    def node(s, o):
        if len(o.tags) and any(k in o.tags for k in ("natural", "highway", "man_made", "historic", "amenity", "tower:type",
                "building:part", "barrier", "tourism", "place", "ele", "railway", "shop", "leisure", "building")):
            if o.tags.get("highway") in ("crossing", "stop", "give_way"): return
            layers["node"].append(((o.location.lon, o.location.lat), dict(o.tags), o.id))
    def way(s, o):
        if any(k in o.tags for k in LINE):
            try: layers["line"].append((bytes.fromhex(fab.create_linestring(o)), dict(o.tags), o.id))
            except Exception: pass
    def area(s, o):
        if any(k in o.tags for k in AREA):
            try: layers["area"].append((bytes.fromhex(fab.create_multipolygon(o)), dict(o.tags), o.orig_id()))
            except Exception: pass

H().apply_file(f"{TMP}/osm/Istanbul.osm.pbf", locations=True)
out = {}
for k in ("line", "area"):
    g = geom_to_local(shapely.from_wkb([r[0] for r in layers[k]]))
    out[k] = [(gg, r[1], r[2]) for gg, r in zip(g, layers[k])]
ll = np.array([r[0] for r in layers["node"]])
x, z = to_local(ll[:, 0], ll[:, 1])
out["node"] = [((float(a), float(b)), r[1], r[2]) for a, b, r in zip(x, z, layers["node"])]
pickle.dump(out, open(f"{TMP}/osm.pkl", "wb"), protocol=5)
print({k: len(v) for k, v in out.items()})
