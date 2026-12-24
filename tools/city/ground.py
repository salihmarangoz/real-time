"""Ground height shared by every step: filtered elevation with quays along the shore."""
import pickle, shapely
from scipy.ndimage import map_coordinates, spline_filter
from scipy.spatial import cKDTree
from common import *

class Ground:
    def __init__(s):
        z = np.load(f"{TMP}/dtm.npz"); s.R, s.S = float(z["R"]), float(z["S"])
        s.f = spline_filter(z["dtm"].astype(np.float64), order=3)
        s.G = pickle.load(open(f"{TMP}/ground.pkl", "rb"))
        co = []
        for p in shapely.get_parts(s.G["land"]):
            for r in (p.exterior, *p.interiors):
                c = np.asarray(r.coords); q = np.asarray(shapely.segmentize(r, 40.0).coords)
                n = np.hypot(q[:, 0], q[:, 1]) < 10000
                co.append(q)
                if n.any(): co.append(np.asarray(shapely.segmentize(r, 6.0).coords)[::1])
        c = np.vstack(co); m = np.abs(c).max(1) < 45500                   # not the map's own frame
        s.coast = cKDTree(c[m])
    def h(s, x, z, shore=True):
        x, z = np.asarray(x, float), np.asarray(z, float)
        g = map_coordinates(s.f, [(z.ravel() + s.R) / s.S, (x.ravel() + s.R) / s.S], order=3, prefilter=False, mode="nearest")
        if shore:
            d, _ = s.coast.query(np.stack([x.ravel(), z.ravel()], 1), distance_upper_bound=150, workers=12)
            g = np.maximum(1.5, np.minimum(g, 1.8 + 0.6 * np.minimum(d, 1e4)))
        return g.reshape(x.shape)
    def normal(s, x, z, e=6.0):
        dx = (s.h(x + e, z) - s.h(x - e, z)) / (2 * e); dz = (s.h(x, z + e) - s.h(x, z - e)) / (2 * e)
        n = np.stack([-dx, np.ones_like(dx), -dz], -1)
        return n / np.linalg.norm(n, axis=-1, keepdims=True)
