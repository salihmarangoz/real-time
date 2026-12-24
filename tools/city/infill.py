"""Houses where a block is built up but the map has none. Free ground in blocks tagged residential, commercial or retail is filled, on a
raster of half a metre, with rectangles that follow the direction of the houses around them; some yards stay open."""
import cv2, numpy as np, shapely
from scipy.ndimage import distance_transform_edt
from scipy.spatial import cKDTree
R, K = 3300, 2                                                  # half size in metres, cells per metre
SIZES = ((17, 15), (14, 12), (11.5, 11), (10, 9), (8.5, 7.5), (7, 6))      # metres, biggest first
OPEN = ("leisure", "amenity", "historic", "railway", "natural", "tourism", "man_made", "highway")

def heading(h):
    """direction of the longer side of a house"""
    e = np.diff(np.asarray(h.minimum_rotated_rectangle.exterior.coords), axis=0); e = e[np.argmax(np.hypot(*e.T))]; return np.arctan2(e[1], e[0])
def infill(G, areas, houses, clear):
    """G: ground polygons; areas: OSM (polygon, tags, id); houses: polygons that stand; clear: ground of the landmarks -> new footprints"""
    n = 2 * R * K; free = np.zeros((n, n), np.uint8); rng = np.random.default_rng(17)
    def fill(gs, v):
        for p in shapely.get_parts(np.asarray(gs, object)):
            if p.geom_type == "Polygon" and p.bounds[0] < R and p.bounds[1] < R and p.bounds[2] > -R and p.bounds[3] > -R: cv2.fillPoly(free, [np.round((np.asarray(r.coords) + R) * K * 16).astype(np.int32) for r in (p.exterior, *p.interiors)], v, cv2.LINE_8, 4)
    fill([p for p, t, i in areas if t.get("landuse") in ("residential", "commercial", "retail")], 1); fill([p for p, t, i in areas if any(t.get(a, "no") != "no" for a in OPEN) or t.get("landuse") in ("grass", "cemetery", "religious", "forest", "construction", "military", "railway", "recreation_ground", "flowerbed")], 0)
    for k in ("asphalt", "paving", "green", "pond"): fill([shapely.buffer(p, .5, quad_segs=1) for p in shapely.get_parts(G[k])], 0)
    fill([clear], 0); fill(houses, 0); free = cv2.erode(free, np.ones((3, 3), np.uint8))
    c = np.arange(n) / K - R + .25; free[np.hypot(c[:, None], c[None]) > R - 20] = 0; dist = distance_transform_edt(free).astype(np.float32) / K
    near = [h for h in houses if h.area > 40]; q = np.array([heading(h) for h in near]); kd = cKDTree(np.array([h.centroid.coords[0] for h in near])); out = []
    iy, ix = np.nonzero(dist[::4, ::4] > 3.0); P = np.stack([c[ix * 4], c[iy * 4]], 1) + rng.uniform(-.6, .6, (len(ix), 2)); ang = q[kd.query(P)[1]]; o = rng.permutation(len(P)); P, ang = P[o], ang[o]; g = np.stack(np.meshgrid(np.linspace(-.5, .5, 9), np.linspace(-.5, .5, 9)), -1).reshape(-1, 2)
    for w, d in SIZES:
        for p, a in zip(P, ang):
            if dist[int((p[1] + R) * K), int((p[0] + R) * K)] < d * .42 or rng.random() < .12: continue
            s = np.array([w, d]) * rng.uniform(.88, 1.12, 2); t = np.array([[np.cos(a), np.sin(a)], [-np.sin(a), np.cos(a)]]); s = s if rng.random() < .5 else s[::-1]; u = (g * s) @ t + p; j = ((u + R) * K).astype(int)
            if not free[j[:, 1], j[:, 0]].all(): continue
            b = (np.array([(-.5, -.5), (.5, -.5), (.5, .5), (-.5, .5)]) * s) @ t + p; out.append(shapely.Polygon(b)); cv2.fillPoly(free, [np.round((b + R) * K * 16).astype(np.int32)], 0, cv2.LINE_8, 4)
        dist = distance_transform_edt(free).astype(np.float32) / K
    return out
