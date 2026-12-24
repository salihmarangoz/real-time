#!/usr/bin/env python3
"""Cloud field for the storm over the Marmara: the shape of a real storm system, from the satellite picture that storm_get.py fetched.

VIIRS sees every spot in the visible (I1, 0.64 um) and in the thermal infrared (I5, 11.45 um), 375 m apart.
  height   temperature at the cloud top through a sounding, squeezed to a November tropopause (anvils at 12 km, overshooting tops to 14.5 km)
  relief   small waves and turrets come from the shading in the visible picture (linear shape from shading, solved together with the height)
  edges    thin ice at the rim of an anvil lets warm ground shine through and looks too warm; split into its share of ice and the anvil's height
  depth    optical thickness from the reflectance (two-stream), thin ice from the infrared
storm.py          -> assets/space/storm: top, base (metres), depth (optical), cores.txt;  storm.py look -> pictures
Grid: 1200 x 1200 km, azimuthal equidistant around 41.0 N 28.98 E, row 0 in the north."""
import math, os, sys, time
import numpy as np
import torch
import torch.nn.functional as F
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../")

W = ROOT + "work/space/storm/"
OUT = ROOT + "assets/space/storm/"
KM, N, M = 1200.0, 4096, 8192
PX = KM / N
dev = "cuda"
torch.set_grad_enabled(False)
T_ = [174, 180, 185, 190, 195, 200, 205, 212, 220, 230, 240, 250, 260, 273, 283, 288, 293, 300, 320]
Z_ = [14.5, 13.6, 13.1, 12.7, 12.35, 12.05, 11.7, 11.1, 10.3, 9.2, 8.1, 6.9, 5.7, 3.9, 2.3, 1.6, 1.0, .5, 0]


def interp(x, xp, fp):
    xp, fp = torch.tensor(xp, device=dev, dtype=torch.float32), torch.tensor(fp, device=dev, dtype=torch.float32)
    i = torch.searchsorted(xp, x.contiguous()).clamp(1, len(xp) - 1)
    t = ((x - xp[i - 1]) / (xp[i] - xp[i - 1])).clamp(0, 1)
    return fp[i - 1] + t * (fp[i] - fp[i - 1])


def blur(x, km, px=PX):
    s = km / px
    if s > 10:
        q = 2 ** int(math.log2(s / 4))
        l = blur(F.avg_pool2d(x[None, None], q)[0, 0], math.sqrt(max(km * km - (.8 * q * px) ** 2, 1e-6)), px * q)
        return blur(F.interpolate(l[None, None], size=x.shape, mode="bicubic", align_corners=False)[0, 0], .7 * q * px, px)     # no lattice left
    r = max(1, int(3 * s + 1))
    k = torch.exp(-torch.arange(-r, r + 1, device=dev).float() ** 2 / (2 * s * s))
    k = k / k.sum()
    x = F.pad(x[None, None], (r, r, r, r), mode="replicate")
    return F.conv2d(F.conv2d(x, k.view(1, 1, 1, -1)), k.view(1, 1, -1, 1))[0, 0]


def fill(x, w, scales):
    """weighted mean of x around every spot, the nearest scale with enough weight wins"""
    out, left = torch.zeros_like(x), torch.ones_like(x)
    for s in scales:
        a, b = blur(x * w, s), blur(w, s)
        c = (b / .02).clamp(0, 1) if s != scales[-1] else torch.ones_like(b)
        out += left * c * a / b.clamp(min=1e-9)
        left = left * (1 - c)
    return out


def guided(x, g, km, eps):
    m = lambda v: blur(v, km)
    mg, mx = m(g), m(x)
    a = (m(g * x) - mg * mx) / (m(g * g) - mg * mg + eps)
    return m(a) * g + m(mx - a * mg)


def ss(a, b, x):
    t = ((x - a) / (b - a)).clamp(0, 1)
    return t * t * (3 - 2 * t)


def noise(n, cells, seed):
    """smooth random field, about unit variance; cells: lattice points across"""
    g = torch.Generator(device=dev).manual_seed(seed)
    return F.interpolate(torch.randn((1, 1, cells + 3, cells + 3), generator=g, device=dev), size=(n, n), mode="bicubic", align_corners=False)[0, 0] * 1.35


def planck(t):
    return 1 / (torch.exp(1256.6 / t) - 1)


def build():
    t0 = time.time()
    d = np.load(W + "car.npz")
    bt, r, sun = torch.from_numpy(d["bt"]).to(dev), torch.from_numpy(d["refl"]).to(dev).clamp(0, 1.4), d["sun"]
    # clear ground: warm and dark compared with what is around
    rl = blur(r, .5)
    low = -F.max_pool2d(-F.avg_pool2d(rl[None, None], 8), 9, 1, 4)
    low = F.interpolate(low, size=(N, N), mode="bilinear", align_corners=False)[0, 0]
    clear = ((bt > 288) & (rl < low + .05) & (rl < .42)).float()
    Tg, Rg = fill(bt, clear, (12, 40, 120)), fill(rl, clear, (6, 20, 60, 120))
    R = ((r - Rg) / (1 - Rg)).clamp(0, .97)                         # reflectance of the cloud alone
    T = guided(bt, blur(r, .25), 1.0, .03 ** 2)
    T = torch.where(bt < 235, .75 * T + .25 * blur(bt, .45), torch.minimum(T, bt + 3))
    # the anvil's own temperature near its rim
    cold = (T < 222).float() * torch.exp((222 - T) / 10)
    near = blur((T < 222).float(), 9)
    Ta = torch.maximum(fill(T, cold, (6, 18, 60)), T.clamp(max=215) * 0 + 196)
    e = ((planck(Tg) - planck(T)) / (planck(Tg) - planck(Ta)).clamp(min=1e-4)).clamp(0, .995)
    ti = 2.1 * -torch.log(1 - e)                                    # thin ice: optical depth in the visible
    Ri = .2 * ti / (2 + .2 * ti)
    thin = ss(.24, .08, blur(R, .6) - Ri) * ss(.002, .02, near) * ss(Ta + 4, Ta + 14, T) * ss(.02, .06, e)
    grow = lambda x: ss(.03, .12, blur(x, 2.2))
    thin = torch.maximum(thin, (1 - grow(1 - grow(thin))) * ss(.0, .05, e))         # low clouds under the ice don't punch holes in it
    zT = interp(T, T_, Z_)
    # relief from shading, on opaque high cloud
    sx, sy, sz = (float(v) for v in sun)
    high = ss(7.5, 10, zT) * (1 - thin) * ss(.45, .65, R)
    hb = blur(high, .8)
    mean = fill(r, high + 1e-4, (3.5,))
    I = ((r / mean.clamp(min=.2) - 1) * hb).clamp(-.35, .35)
    f = torch.fft.fftfreq(N, PX, device=dev)
    fe, fn = f[None, :], -f[:, None]                                # row 0 is north
    D = 2j * math.pi * (sx * fe + sy * fn)
    f2 = fe ** 2 + fn ** 2
    lam = (2 * math.pi * math.hypot(sx, sy)) ** 2 * f2 * .05
    cover = D.abs() ** 2 / (D.abs() ** 2 + lam + 1e-9)
    hp = f2 / (f2 + 1 / 9. ** 2)
    ZI = torch.fft.fft2(-I * sz / .62) * D.conj() / (D.abs() ** 2 + lam + 1e-9)
    ZT = torch.fft.fft2(zT)
    zH = torch.fft.ifft2(ZT * (1 - hp * cover * .8) * torch.exp(-f2 * (2 * math.pi * .28) ** 2 / 2) + hp * ZI).real
    z = torch.lerp(zT, zH, hb)
    print("relief from shading: rms %.0f m on the anvils" % (1000 * float(((zH - blur(zH, 3)) ** 2 * high).sum() / high.sum()) ** .5))
    # low clouds: brighter is thicker is higher
    lowc = ss(6.5, 4.5, zT) * (1 - thin)
    z = torch.lerp(z, torch.maximum(zT, .95 + 2.6 * R.clamp(max=.8) ** 1.2), lowc)
    # the rim goes on at the height where the thick part ends, and sinks a little
    thick = (1 - thin) * ss(8.5, 10, zT) * ss(.35, .6, R)
    zI = fill(z, thick + 1e-6, (2.5, 6, 18, 60)).clamp(9, 12.6) - .30 * ss(.75, .1, blur(e, .8))
    z = torch.lerp(z, zI, blur(thin, .6))
    # optical depth
    core = ss(8, 10.5, z) * (1 - thin)
    Rs = torch.lerp(R, blur(R, 1.6), core * .85).clamp(0, .93)
    tau = 2 * Rs / (.15 * (1 - Rs))
    tau = torch.where(z > 7, torch.maximum(tau, 1.2 * ti.clamp(max=9)), tau) * ss(.035, .11, torch.maximum(R, e * .5 * (near > .002)))
    tau = torch.lerp(tau, ti.clamp(max=12), thin)
    # base: rain falls from the cold cores and from the ice around them; an anvil hangs free
    cc = ss(204, 196, blur(T, 5)) * ss(20, 45, blur(tau, 3))
    sheet = .5 + 2.4 * (1 - torch.exp(-blur(tau, 1.5) / 18))
    anv = z - sheet
    base = torch.where(z > 6, torch.lerp(anv, torch.full_like(z, 1.1), cc), torch.minimum(z - .25, .85 + .5 * ss(2, 5, z)))
    base = torch.minimum(base, z - .15).clamp(min=.6)
    # twice as fine: carry the roughness of the smallest seen waves on to the next octaves, as billows on rising tops
    up = lambda x, m="bicubic": F.interpolate(x[None, None], size=(M, M), mode=m, align_corners=False)[0, 0]
    rough = blur((z - blur(z, .55)).abs(), 1.0)
    Z, R2, B, Q = up(z), up(rough, "bilinear"), up(base), up(tau.clamp(min=0).sqrt())
    soft = up(1 - thin, "bilinear")
    for k, (lamkm, g) in enumerate(((.95, .55), (.52, .34), (.31, .2))):
        x = noise(M, int(KM / lamkm), 10 + k)
        Z += R2 * soft * g * (.85 - 1.5 * x.abs())
        Q *= 1 + .10 * g * x * soft * (Z < 6).float()
    # soft, ragged border: the world map goes on from here. The ice thins out in the logarithm, as at the rim of an anvil
    ax = (torch.arange(M, device=dev) + .5) / M * KM - KM / 2
    d = KM / 2 - torch.maximum(ax.abs()[None, :], ax.abs()[:, None])
    k = ss(18, 100, d + 34 * noise(M, 11, 3) + 15 * noise(M, 37, 4) + 6 * noise(M, 130, 5) + 3 * noise(M, 420, 6)) * ss(0, 25, d)
    Q = torch.expm1(k * torch.log1p(Q * Q)).sqrt()
    Q = torch.where(Q < .05, torch.zeros_like(Q), Q)
    os.makedirs(OUT, exist_ok=True)

    def save(name, a, dt):
        a.cpu().numpy().astype(dt).tofile(OUT + name + ".part")
        os.rename(OUT + name + ".part", OUT + name)
        print(f"  {name}: {M} x {M} {dt}, {os.path.getsize(OUT + name) / 1e6:.0f} MB")
    save("top_lin.r16", (Z.clamp(0, 16) * 4000 + .5).to(torch.int32), "<u2")                    # metres = texel * 65535 / 4
    save("base_lin.r8", (B.clamp(0, 16) / 16 * 255 + .5).to(torch.int32), "u1")                  # metres = texel * 16000
    save("depth_sqrt.r8", ((Q / math.sqrt(200)).clamp(0, 1) * 255 + .5).to(torch.int32), "u1")   # optical depth = 200 * texel^2
    # rising towers: tops that stand above their anvil
    s = blur(Z, 1.2, KM / M)
    p = s - blur(Z, 14, KM / M)
    pk = (F.max_pool2d(s[None, None], 61, 1, 30)[0, 0] == s) & (s > 10) & (p > .35) & (Q > 4)
    j, i = torch.nonzero(pk, as_tuple=True)
    c = torch.stack([ax[i], -ax[j], s[j, i], p[j, i]], 1)
    c = c[torch.argsort(-c[:, 3])].cpu().numpy()
    with open(OUT + "cores.txt", "w") as h:
        h.write("# rising towers, tallest first: km east, km north of the centre, top [km], height over the anvil [km]\n")
        for v in c:
            h.write("%.1f %.1f %.2f %.2f\n" % tuple(v))
    print(f"{len(c)} towers; at the centre: top {float(Z[M // 2, M // 2]):.2f} km, base {float(B[M // 2, M // 2]):.2f}, depth {float(Q[M // 2, M // 2] ** 2):.0f}; "
          f"9 km west: {float(Z[M // 2 + 14, M // 2 - 61]):.2f} km; highest {float(Z.max()):.2f}; covered (depth > 1) {float((Q > 1).float().mean()):.2f}; {time.time() - t0:.0f} s, {torch.cuda.max_memory_allocated() / 1e9:.1f} GB")


def load():
    a = np.fromfile(OUT + "top_lin.r16", "<u2").reshape(M, M).astype(np.float32) / 4000
    q = (np.fromfile(OUT + "depth_sqrt.r8", "u1").reshape(M, M).astype(np.float32) / 255) ** 2 * 200
    b = np.fromfile(OUT + "base_lin.r8", "u1").reshape(M, M).astype(np.float32) / 255 * 16
    return a, b, q


def look():
    from PIL import Image
    z, b, q = (torch.from_numpy(x).to(dev) for x in load())
    h = KM / M
    s = torch.zeros_like(z)
    zz = z * (q > .3)
    gx = (torch.roll(zz, -1, 1) - torch.roll(zz, 1, 1)) / (2 * h)
    gy = (torch.roll(zz, 1, 0) - torch.roll(zz, -1, 0)) / (2 * h)
    L = np.array([.75, .35, .56])
    c = ((-gx * L[0] - gy * L[1] + L[2]) / torch.sqrt(1 + gx ** 2 + gy ** 2)).clamp(0)
    a = 1 - torch.exp(-q / 4)
    im = c * a * .95 + .02
    P = lambda x, n: Image.fromarray((x.clamp(0, 1).cpu().numpy() * 255).astype(np.uint8)).save(W + n, quality=92)
    P(F.avg_pool2d(im[None, None], 4)[0, 0], "look_all.jpg")
    P(F.avg_pool2d(im[None, None, 2700:5500, 2300:5100], 2)[0, 0], "look_mid.jpg")
    P(torch.cat([F.avg_pool2d((v / m)[None, None], 8)[0, 0] for v, m in ((z, 14.5), (b, 14.5), (q.sqrt(), 14))], 1), "look_maps.jpg")


if __name__ == "__main__":
    look() if sys.argv[1:] == ["look"] else build()
