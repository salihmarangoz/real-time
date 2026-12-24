"""Ground heights: Copernicus GLO-30 is a surface model, so take buildings and trees out of it.

On a 20 m grid over +-46 km:
  1. coverage C of the building footprints, blurred like the radar product sees it;
  2. local fit DSM = plane + h * C in a moving window -> h = mean building height of the district (kept, it also
     drives the heights of buildings without tags);
  3. DSM - h * C, then an asymmetric smooth surface under it (stiffer and lower where houses or trees stand).
Writes dtm.npz (dtm, land coverage, district height h, coverage) in the local frame."""
import rasterio, glob, duckdb, shapely, cv2, torch, torch.nn.functional as F
from common import *

R, S = 46000.0, 20.0
N = int(2 * R / S) + 1
ax = np.linspace(-R, R, N)
dev = "cuda"

if not os.path.exists(f"{TMP}/dsm.npy"):                    # one mosaic of the four tiles
    from rasterio.merge import merge
    m_, t_ = merge([rasterio.open(f) for f in sorted(glob.glob(f"{TMP}/dem/*.tif"))]); np.save(f"{TMP}/dsm.npy", m_[0].astype(np.float32)); np.save(f"{TMP}/dsm_t.npy", np.array(t_[:6]))
# --- resample the DSM at the grid nodes (bicubic on the 1 arcsec grid)
dsm = torch.from_numpy(np.load(f"{TMP}/dsm.npy")).to(dev)[None, None]
t = np.load(f"{TMP}/dsm_t.npy")
X, Z = np.meshgrid(ax, ax)
lon, lat = to_lonlat(X, Z)
gx = (lon - t[2]) / t[0]; gy = (lat - t[5]) / t[4]           # pixel units, pixel centre at .5
H, Wd = dsm.shape[-2:]
g = torch.from_numpy(np.stack([gx / Wd * 2 - 1, gy / H * 2 - 1], -1).astype(np.float32)).to(dev)[None]
D = F.grid_sample(dsm, g, mode="bicubic", align_corners=False)[0, 0]
del dsm, g

# --- masks, drawn at 5 m and averaged
SS = 4; M = N * SS
def raster(geoms):
    m = np.zeros((M, M), np.uint8); k = SS / S; o = R + S / 2
    for q in shapely.get_parts(geoms):
        if q.geom_type != "Polygon": continue
        cv2.fillPoly(m, [np.round((np.asarray(r.coords) + o) * k * 256).astype(np.int32) for r in (q.exterior, *q.interiors)], 1, cv2.LINE_8, 8)
    return cv2.resize(m.astype(np.float32), (N, N), interpolation=cv2.INTER_AREA)
con = duckdb.connect(); con.execute("LOAD spatial")
def q(sql):
    return geom_to_local(shapely.from_wkb([bytes(r[0]) for r in con.execute(sql).fetchall()]))
O = f"{TMP}/overture"
land = shapely.union_all(shapely.make_valid(q(f"SELECT ST_AsWKB(geometry) FROM '{O}/land.parquet' WHERE subtype='land' AND class='land'")), grid_size=0.01)
np.save(f"{TMP}/land.npy", np.frombuffer(shapely.to_wkb(land), np.uint8))
Lm = raster(np.array([land]))
Cb = raster(q(f"SELECT ST_AsWKB(geometry) FROM '{O}/building.parquet'"))
Tr = np.maximum(raster(q(f"SELECT ST_AsWKB(geometry) FROM '{O}/land.parquet' WHERE subtype='forest'")),
     0.6 * raster(q(f"SELECT ST_AsWKB(geometry) FROM '{O}/land_use.parquet' WHERE subtype IN ('park','cemetery') OR class='garden'")))
print("masks", Lm.mean(), Cb.mean(), Tr.mean(), flush=True)
L = torch.from_numpy(Lm).to(dev); C = torch.from_numpy(Cb).to(dev); T = torch.from_numpy(Tr).to(dev)

def blur(a, s):
    r = max(1, int(3 * s + .5)); k = torch.exp(-.5 * (torch.arange(-r, r + 1, device=dev, dtype=torch.float32) / s) ** 2); k /= k.sum()
    a = F.pad(a[None, None], (r, r, r, r), mode="replicate")
    return F.conv2d(F.conv2d(a, k[None, None, None]), k[None, None, :, None])[0, 0]

# --- 2. district building height: GHS-BUILT-H (mean net building height per 100 m cell)
import pyproj
d = rasterio.open(glob.glob(f"{TMP}/ghs/*.tif")[0]); tr = pyproj.Transformer.from_crs(4326, d.crs, always_xy=True)
e, n = tr.transform(lon, lat)
c0, r0 = int((e.min() - d.transform[2]) / 100) - 2, int((n.max() - d.transform[5]) / -100) - 2
win = rasterio.windows.Window(c0, r0, int((e.max() - e.min()) / 100) + 5, int((n.max() - n.min()) / 100) + 5)
a = torch.from_numpy(d.read(1, window=win).astype(np.float32)).to(dev)
ok = (a > 2.5).float()
sm = lambda s: blur(a * ok, s) / blur(ok, s).clamp(min=1e-4)
a = torch.where(blur(ok, .8) > .05, sm(.8), torch.where(blur(ok, 6) > 1e-3, sm(6), torch.tensor(9., device=dev)))
gc = ((e - d.transform[2]) / 100 - c0) / a.shape[1] * 2 - 1; gr = ((n - d.transform[5]) / -100 - r0) / a.shape[0] * 2 - 1
hs = F.grid_sample(a[None, None], torch.from_numpy(np.stack([gc, gr], -1).astype(np.float32)).to(dev)[None], mode="bilinear", align_corners=False)[0, 0]
Cs = blur(C, 0.75)                                            # the product's own blur, about 15 m
def at(a, x, z): return float(a[int((z + R) / S + .5), int((x + R) / S + .5)])
for n, x, z in (("Sultanahmet", -100, 100), ("Eminonu", -500, -800), ("Laleli", -1500, 0), ("Fatih", -2300, -1300), ("Beyoglu", 0, -2600), ("Kadikoy", 4300, 2200), ("Sisli", 900, -5600), ("Gaziosmanpasa", -5000, -6000), ("Levent", 2900, -8200)):
    print(f"district height {n}: {at(hs, x, z):.1f} m, coverage {at(blur(C, 5), x, z):.2f}")

# --- 3. asymmetric smoothing, after cutting off single towers (built cells far above the median of 180 m around them)
med = torch.empty_like(D)
for r in range(0, N, 200):
    a_ = D[max(0, r - 4):min(N, r + 204)]; p_ = F.pad(a_[None, None], (4, 4, 4, 4), mode="replicate")[0, 0].unfold(0, 9, 1).unfold(1, 9, 1)
    med[r:r+200] = p_.reshape(*p_.shape[:2], 81).median(-1).values[min(r, 4):min(r, 4) + min(200, N - r)]
spike = (D - med > 15) & (blur(C, 1.0) > .06)
print("tower cells", int(spike.sum())); Draw = D.clone(); D = torch.where(spike, med, D)
Dc = D - Cs * hs * 0.5                                        # 0.5: how much of a house the radar surface shows (fitted)
obst = torch.maximum(blur(C, 1.5).clamp(0, 1), 0.6 * blur(T, 1.0)).clamp(0, 1)
Dc = Dc * (L > .02) + 0 * D
# how far the ground may lie under the samples: houses, trees, and more under big single buildings (mosques, halls)
rmax = 2 + 0.6 * Cs * hs + 9 * blur(T, 1.0) + 30 * ((C - .85) / .1).clamp(0, 1)
def solve(Dc, L, obst, rmax, x0, it, outer):
    lam = 0.15 + 30.0 * obst ** 1.4                           # stiffness, in units of (20 m cells)
    sea = (L < .02)
    x = x0
    def lap(u):
        p = F.pad(u[None, None], (1, 1, 1, 1), mode="replicate")[0, 0]
        return p[:-2, 1:-1] + p[2:, 1:-1] + p[1:-1, :-2] + p[1:-1, 2:] - 4 * u
    for k in range(outer):
        r = Dc - x
        up = 0.06 + 0.5 * (1 - obst) ** 3                     # weight of samples above the surface
        W_ = torch.where(r > 0, up, torch.ones_like(up))
        far = r > rmax                                        # a hill, not a house: pull up
        W_ = torch.where(far, torch.ones_like(W_), W_)
        W_ = torch.where(sea, torch.full_like(W_, 30.0), W_)
        tg = torch.where(far & ~sea, Dc - rmax, Dc)
        Aop = lambda u: W_ * u + lap(lam * lap(u))
        M_ = 1 / (W_ + 20 * lam)
        res = W_ * tg - Aop(x); zv = M_ * res; p = zv.clone(); rz = (res * zv).sum()
        for _ in range(it):
            q_ = Aop(p); a = rz / (p * q_).sum(); x = x + a * p; res = res - a * q_
            zv = M_ * res; rn = (res * zv).sum(); p = zv + rn / rz * p; rz = rn
    return x
x = blur(Dc, 3)
for f in (8, 4, 2, 1):                                        # coarse to fine start values
    if f > 1:
        dn = lambda a: F.avg_pool2d(a[None, None], f, ceil_mode=True)[0, 0]
        s_ = solve(dn(Dc), dn(L), dn(obst), dn(rmax), dn(x), 80, 8)
        x = F.interpolate(s_[None, None], size=(s_.shape[0] * f, s_.shape[1] * f), mode="bilinear")[0, 0][:N, :N]
    else: x = solve(Dc, L, obst, rmax, x, 120, 14)
dtm = torch.where(L < .02, torch.zeros_like(x), x)
np.savez_compressed(f"{TMP}/dtm.npz", dtm=dtm.cpu().numpy().astype(np.float32), land=Lm, h=hs.cpu().numpy().astype(np.float32),
                    cov=Cb, tree=Tr, dsm=Draw.cpu().numpy().astype(np.float32), R=R, S=S)
pts = dict(origin=(0, 0), hippodrome=(-190, 270), HSdome=(178, -18), bluemosque=(-100, 340), topkapi2=(490, -370), suleym=(-1180, -860), beyazit_sq=(-1095, -240), byz_tower=(-1110, -505), fatih=(-2370, -1260), galata=(-320, -1916), taksim=(600, -3180), eminonu=(-620, -960), camlica=(7660, -2180), kcamlica=(7900, -1500), sarayburnu=(720, -870), gulhane=(270, -515), levent=(2820, -8510))
for k, (a, c) in pts.items(): print(k, "dsm %.1f dtm %.1f" % (at(D, a, c), at(dtm, a, c)))
def save(n, a, lo, hi, cm=cv2.COLORMAP_TURBO):
    a = a.cpu().numpy() if torch.is_tensor(a) else a
    c = slice(int((R - 9000) / S), int((R + 9000) / S))
    v = (np.clip((a[c, c] - lo) / (hi - lo), 0, 1) * 255).astype(np.uint8)
    cv2.imwrite(f"{ROOT}/out/city/{n}.png", cv2.resize(v if cm is None else cv2.applyColorMap(v, cm), None, fx=2, fy=2))
os.makedirs(f"{ROOT}/out/city", exist_ok=True)
save("dtm", dtm, 0, 150); save("bh", hs, 0, 30)
for nm, q_ in (("shade", dtm), ("shade_dsm", D)):
    gy_, gx_ = torch.gradient(q_, spacing=S); save(nm, .5 + 3.0 * gx_ + 3.0 * gy_, 0, 1, None)
