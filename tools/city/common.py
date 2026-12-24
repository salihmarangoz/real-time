"""Shared bits of the city pipeline: local frame, .rtm files, id packing."""
import json, os, struct
import numpy as np

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../..")
TMP = f"{ROOT}/work/city"
OUT = f"{ROOT}/assets/city"
LUX = 400.0                                    # value 1.0 of the ground light map, in lux; constant, so that a new bake never changes anybody's factor
os.makedirs(OUT, exist_ok=True)

def put(path, write):
    """write(name) makes the file beside its place, one rename puts it there: the engine may be loading the old one"""
    write(path + ".part"); os.replace(path + ".part", path)
def save(path, a): put(path, lambda t: np.ascontiguousarray(a, np.float32).tofile(t))
def save_json(path, d):
    def w(t):
        with open(t, "w") as f: json.dump(d, f, indent=1)
    put(path, w)
def save_png(path, img, level=4):
    import cv2
    def w(t):
        with open(t, "wb") as f: f.write(cv2.imencode(".png", img, [cv2.IMWRITE_PNG_COMPRESSION, level])[1].tobytes())
    put(path, w)

# Local frame: metres, x east, y up (0 = sea level), z south; origin = Basilica Cistern entrance.
LAT0, LON0 = 41.00836, 28.97793
PROJ = f"+proj=tmerc +lat_0={LAT0} +lon_0={LON0} +k=1 +ellps=WGS84 +units=m"

# triangle types (low 4 bits of the triangle id)
T_WALL, T_TILE, T_FLAT, T_CLUTTER = 0, 1, 2, 3
T_STONE, T_LEAD, T_METAL, T_GOLD, T_GLASS = 4, 5, 6, 7, 8
T_ASPHALT, T_PAVING, T_GREEN, T_GROUND, T_WATER = 9, 10, 11, 12, 13
T_FOLIAGE, T_BLANK = 14, 15

_t = None
def _tr():
    global _t
    if _t is None:
        import pyproj
        _t = (pyproj.Transformer.from_crs(4326, PROJ, always_xy=True),
              pyproj.Transformer.from_crs(PROJ, 4326, always_xy=True))
    return _t

def to_local(lon, lat):
    """lon, lat (degrees) -> x, z"""
    e, n = _tr()[0].transform(lon, lat)
    return np.asarray(e), -np.asarray(n)

def to_lonlat(x, z):
    return _tr()[1].transform(np.asarray(x), -np.asarray(z))

def geom_to_local(g):
    """shapely lon/lat geometry (or array of them) -> plane geometry with coordinates (x, z)"""
    import shapely
    return shapely.transform(g, lambda c: np.stack(to_local(c[:, 0], c[:, 1]), 1))

def write_rtm(path, pos, idx, nrm=None, uv=None, tid=None):
    """writes the mesh without triangles that have no area and without vertices nobody uses"""
    pos = np.asarray(pos, np.float32); idx = np.asarray(idx, np.int64); q = pos[idx].astype(np.float64); keep = np.linalg.norm(np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]), axis=1) > 2e-7
    used, idx = np.unique(idx[keep], return_inverse=True); idx = idx.reshape(-1, 3).astype(np.uint32); pos = pos[used]; nrm = None if nrm is None else np.asarray(nrm)[used]; uv = None if uv is None else np.asarray(uv)[used]; tid = None if tid is None else np.asarray(tid)[keep]
    fl = (nrm is not None) | (uv is not None) << 1 | (tid is not None) << 2
    def w(t):
        with open(t, "wb") as f:
            f.write(b"RTM1" + struct.pack("<III", len(pos), len(idx), fl))
            pos.tofile(f)
            if nrm is not None: np.asarray(nrm, np.float32).tofile(f)
            if uv is not None: np.asarray(uv, np.float32).tofile(f)
            idx.tofile(f)
            if tid is not None: np.asarray(tid, np.uint32).tofile(f)
    put(path, w)


def read_rtm(path):
    with open(path, "rb") as f:
        assert f.read(4) == b"RTM1"
        v, t, fl = struct.unpack("<III", f.read(12))
        r = {"pos": np.fromfile(f, np.float32, 3 * v).reshape(-1, 3)}
        r["nrm"] = np.fromfile(f, np.float32, 3 * v).reshape(-1, 3) if fl & 1 else None
        r["uv"] = np.fromfile(f, np.float32, 2 * v).reshape(-1, 2) if fl & 2 else None
        r["idx"] = np.fromfile(f, np.uint32, 3 * t).reshape(-1, 3)
        r["tid"] = np.fromfile(f, np.uint32, t) if fl & 4 else None
    return r
