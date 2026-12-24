#!/usr/bin/env python3
"""A cumulonimbus from first principles: deep moist convection on a grid, for the shape of the storm over Istanbul.

Anelastic flow (FFT in the plane, tridiagonal in height), semi-Lagrangian advection with MacCormack correction, Kessler
rain, latent heat of water and ice, the sounding of Weisman and Klemp (1982). Periodic in x and z.

  storm.py --cell 160 --minutes 60 --out work/sky/a      quick look (about a minute)
  storm.py --cell 80  --minutes 60 --out work/sky/b      the real one
Writes OUT_MMM.npz every five minutes (qc, qr in g/kg as float16, order y z x) and a picture of each.
"""
import argparse, math, os, time
import numpy as np, torch
import torch.nn.functional as F

a = argparse.ArgumentParser(); a.add_argument('--cell', type=float, default=160); a.add_argument('--size', type=float, default=25600); a.add_argument('--height', type=float, default=17600)
a.add_argument('--minutes', type=float, default=60); a.add_argument('--seed', type=int, default=1); a.add_argument('--shear', type=float, default=9); a.add_argument('--qv', type=float, default=14.5)
a.add_argument('--out', default='storm'); a.add_argument('--every', type=float, default=5); a.add_argument('--force', type=float, default=1); A = a.parse_args()
dev = 'cuda'; torch.manual_seed(A.seed); torch.set_grad_enabled(False)
h = A.cell; N = int(round(A.size / h)); NY = int(round(A.height / h)); g = 9.81; cp = 1004.; Rd = 287.; Rv = 461.; LV = 2.5e6; LS = 2.83e6
Y = (torch.arange(NY, device=dev, dtype=torch.float32) + .5) * h
print(f'{N} x {NY} x {N} = {N * N * NY / 1e6:.1f} M cells')

# ---- sounding
zt = 12000.; y = Y.double().cpu().numpy(); th0 = np.where(y < zt, 300 + 43 * (y / zt) ** 1.25, 343 * np.exp(g * (y - zt) / (cp * 213)))
rh = np.where(y < zt, 1 - .75 * (y / zt) ** 1.25, .25); pi0 = np.zeros(NY); yy, t0, p = 0., 300., 1.
for j in range(NY): p -= g / (cp * .5 * (t0 + th0[j])) * (y[j] - yy); pi0[j] = p; yy, t0 = y[j], th0[j]
P0 = 1e5 * pi0 ** (cp / Rd); T0 = th0 * pi0; es = 611.2 * np.exp(17.67 * (T0 - 273.15) / (T0 - 29.65)); qv0 = np.minimum(rh * .622 * es / (P0 - es), A.qv * 1e-3); rho0 = P0 / (Rd * T0)
prof = lambda v: torch.tensor(v, device=dev, dtype=torch.float32)[:, None, None]
TH0, PI0, PR0, QV0, RHO = map(prof, (th0, pi0, P0, qv0, rho0)); rf = np.concatenate([[0], .5 * (rho0[1:] + rho0[:-1]), [0]]); RF = prof(rf)
sponge = torch.clamp((Y - 14500) / 2500, 0, 1)[:, None, None] ** 2 / 60
up_ = torch.clamp((Y - 3500) / 8000, 0, 1); up_ = up_ * up_ * (3 - 2 * up_); U0 = (A.shear * up_)[:, None, None]; W0 = (-.45 * A.shear * up_)[:, None, None]      # calm below, the anvil drifts

# ---- fields: u (x), w (z), v (up), theta', qv', qc, qr     indices y, z, x
X = (torch.arange(N, device=dev) + .5) * h - A.size / 2
def noise(k):                                                           # smooth random field over the plane and height
    n = torch.randn(1, 1, max(4, int(A.height / k)), int(A.size / k), int(A.size / k), device=dev); n = F.pad(n, (1, 1, 1, 1, 0, 0), mode='circular'); f = F.interpolate(n, scale_factor=1, mode='nearest')
    s = int(A.size / k); gy = torch.linspace(-1, 1, NY, device=dev); gx = ((torch.arange(N, device=dev) + .5) / N * s + 1) / (s + 1) * 2 - 1; G = torch.stack(torch.meshgrid(gy, gx, gx, indexing='ij')[::-1], -1)[None]; return F.grid_sample(f, G, align_corners=True)[0, 0]
u = U0.expand(NY, N, N).clone(); w = W0.expand(NY, N, N).clone(); v = torch.zeros(NY, N, N, device=dev); th = noise(700) * .10 * torch.exp(-Y / 1500)[:, None, None]; dq = noise(900) * 1e-4 * torch.exp(-Y / 1500)[:, None, None]; qc = torch.zeros_like(v); qr = torch.zeros_like(v)
# where warm moist air is fed in: the main tower, and its neighbours later: x, z, radius (km), start, end (minutes), strength
FEED = [(0, 0, 3.0, 0, 70, 1.), (-1.2, 1.4, 1.6, 9, 70, .8), (1.5, -1.0, 1.5, 15, 70, .8), (5.6, -1.2, 1.5, 10, 70, .9), (1.2, -6.2, 1.5, 14, 70, .9), (-5.4, -3.2, 1.6, 12, 70, .95), (-4.6, 4.2, 1.4, 20, 70, .9), (3.6, 5.2, 1.3, 26, 70, .9), (6.6, -5.6, 1.1, 24, 70, .85)]
def feed(t):
    s = torch.zeros(N, N, device=dev)
    for x, z, r, t0, t1, k in FEED:
        if t0 <= t / 60 < t1: dx = X[None, :] - x * 1000 - 300 * math.sin(t / 310 + x); dz = X[:, None] - z * 1000 - 300 * math.cos(t / 270 + z); dx = (dx + A.size / 2) % A.size - A.size / 2; dz = (dz + A.size / 2) % A.size - A.size / 2; s += k * torch.exp(-(dx * dx + dz * dz) / (r * 1000) ** 2)
    return s[None]

# ---- pressure: one tridiagonal system per wave number
kx = 2 * math.pi * torch.fft.rfftfreq(N, h, device=dev); kz = 2 * math.pi * torch.fft.fftfreq(N, h, device=dev); KX = kx.clone(); KZ = kz.clone(); KX[-1] = 0; KZ[N // 2] = 0
k2 = kx[None, :] ** 2 + kz[:, None] ** 2; lo = [-float(rf[j]) / h ** 2 for j in range(NY)]; up = [-float(rf[j + 1]) / h ** 2 for j in range(NY)]; cc, dd = [], []
for j in range(NY):
    b = float(rho0[j]) * k2 + (float(rf[j]) + float(rf[j + 1])) / h ** 2
    if j == NY - 1: b = b + 1e-9
    d = 1 / (b - (lo[j] * cc[-1] if j else 0)); dd.append(d); cc.append(up[j] * d)
def project(u, w, v):
    U, W, V = torch.fft.rfft2(u), torch.fft.rfft2(w), torch.fft.rfft2(v); vf = torch.zeros(NY + 1, *V.shape[1:], device=dev, dtype=V.dtype); vf[1:-1] = .5 * (V[1:] + V[:-1])
    r = -(RHO * (1j * KX[None, None, :] * U + 1j * KZ[None, :, None] * W) + (RF[1:] * vf[1:] - RF[:-1] * vf[:-1]) / h); q = []
    for j in range(NY): q.append((r[j] - (lo[j] * q[-1] if j else 0)) * dd[j])
    for j in range(NY - 2, -1, -1): q[j] = q[j] - cc[j] * q[j + 1]
    q = torch.stack(q); gf = torch.zeros_like(vf); gf[1:-1] = (q[1:] - q[:-1]) / h
    return torch.fft.irfft2(U - 1j * KX[None, None, :] * q, s=(N, N)), torch.fft.irfft2(W - 1j * KZ[None, :, None] * q, s=(N, N)), torch.fft.irfft2(V - .5 * (gf[1:] + gf[:-1]), s=(N, N))

# ---- advection
PADC = 8; base = torch.stack(torch.meshgrid(torch.arange(NY, device=dev, dtype=torch.float32), torch.arange(N, device=dev, dtype=torch.float32), torch.arange(N, device=dev, dtype=torch.float32), indexing='ij'), 0); M = N + 2 * PADC
def sample(f, d):                                                       # f: C, y, z, x;  d: offsets in cells (y, z, x)
    G = torch.stack(((base[2] + d[2] + PADC) / (M - 1) * 2 - 1, (base[1] + d[1] + PADC) / (M - 1) * 2 - 1, (base[0] + d[0]) / (NY - 1) * 2 - 1), -1)[None]
    return F.grid_sample(F.pad(f[None], (PADC, PADC, PADC, PADC, 0, 0), mode='circular'), G, align_corners=True, padding_mode='border')[0]
def advect(fs, vel, dt):                                                # one field at a time: memory
    k = dt / h; d = -k * sample(vel, -.5 * k * vel); nd = torch.round(d); out = []
    for f in fs:
        f = f[None]; f1 = sample(f, d); r = f1 + .5 * (f - sample(f1, -d)); lo_ = sample(-F.max_pool3d(-f[None], 3, 1, 1)[0], nd); bad = r < lo_; del lo_; hi_ = sample(F.max_pool3d(f[None], 3, 1, 1)[0], nd); bad |= r > hi_; out.append(torch.where(bad, f1, r)[0]); del f1, hi_, r
    return out
def calm(f, c):                                                         # takes out what the grid can't carry (fourth order)
    def lap(q): p = F.pad(q[None, None], (1, 1, 1, 1, 0, 0), mode='circular')[0, 0]; r = p[:, 1:-1, 2:] + p[:, 1:-1, :-2] + p[:, 2:, 1:-1] + p[:, :-2, 1:-1] - 6 * q; r[1:] += q[:-1]; r[:1] += q[:1]; r[:-1] += q[1:]; r[-1:] += q[-1:]; return r
    return f - c / 144 * lap(lap(f))

def saturate(th, dq, qc):
    for _ in range(2):
        T = (TH0 + th) * PI0; ice = torch.clamp((263.15 - T) / 25, 0, 1); e = 611.2 * torch.exp(17.67 * (T - 273.15) / (T - 29.65)) * (1 - ice) + 611.2 * torch.exp(21.875 * (T - 273.16) / (T - 7.66)) * ice; L = LV + (LS - LV) * ice
        qs = .622 * e / (PR0 - e); c = (QV0 + dq - qs) / (1 + L * L * qs / (cp * Rv * T * T)); c = torch.maximum(c, -qc); dq = dq - c; qc = qc + c; th = th + L / (cp * PI0) * c
    return th, dq, qc
def rain(th, dq, qc, qr, dt):                                            # Kessler, with ice falling slower high up
    au = 5e-4 * torch.clamp(qc - 3e-3, min=0) + .5 * qc * torch.clamp(qr, min=0) ** .875; au = torch.minimum(au * dt, qc); T = (TH0 + th) * PI0; cold = torch.clamp((258 - T) / 20, 0, 1); au = au * (1 - .85 * cold); qc = qc - au; qr = qr + au
    e = 611.2 * torch.exp(17.67 * (T - 273.15) / (T - 29.65)); qs = .622 * e / (PR0 - e); sub = torch.clamp(1 - (QV0 + dq) / qs, 0, 1); ev = torch.minimum(sub * .0045 * (RHO * 1e3 * qr) ** .65 * dt * 1e-1, qr); qr = qr - ev; dq = dq + ev; th = th - LV / (cp * PI0) * ev
    vt = 36.34 * (1e-3 * RHO * torch.clamp(qr, min=0)) ** .1364 * torch.sqrt(RHO[0] / RHO) * (1 - .6 * cold); fl = RHO * qr * vt; fl = torch.cat([fl, torch.zeros_like(fl[:1])]); return th, dq, qc, torch.clamp(qr + (fl[1:] - fl[:-1]) / (RHO * h) * dt, min=0)

def picture(path, qc, qr):                                              # the cloud's surface, lit from the left: seen from the side (blue: rain) and from above
    from PIL import Image
    def relief(m):                                                      # m: depth in cells of the first cloud, view axis first
        hit = m > .12e-3; dep = torch.where(hit.any(0), hit.float().argmax(0).float(), torch.full(m.shape[1:], float(m.shape[0]), device=dev)); gy, gx = torch.gradient(F.avg_pool2d(F.pad(dep[None, None], (1, 1, 1, 1), mode='replicate'), 3, 1)[0, 0]); n = 1 / torch.sqrt(gx * gx + gy * gy + 1); return torch.where(dep < m.shape[0], ((.6 * gx + .35 * gy + .7) * n).clamp(.03, 1) * (1 - .6 * dep / m.shape[0]), torch.zeros_like(dep))
    side = relief(qc.permute(1, 0, 2).contiguous()).flip(0); top_ = relief(qc.flip(0)); rr = (qr.sum(1) * 1e3 * h / 4000).clamp(0, 1).flip(0); im = torch.cat([torch.stack([side, side, side + rr * .4], -1), torch.stack([top_] * 3, -1)], 0)
    Image.fromarray((im.clamp(0, 1) * 255).byte().cpu().numpy()).save(path)

os.makedirs(os.path.dirname(A.out) or '.', exist_ok=True); t = 0.; n = 0; env = torch.zeros_like(qc); nxt = A.every * 60; w0 = time.time(); u, w, v = project(u, w, v)
while t < A.minutes * 60:
    m = float(max(v.abs().max(), u.abs().max(), w.abs().max())); dt = min(4. * h / 160 if t < 300 else 1e9, 2.2 * h / max(m, 8), 5.); vel = torch.stack([v, w, u]); u, w, v, th, dq, qc, qr = advect([u, w, v, TH0 + th, QV0 + dq, qc, qr], vel, dt); th = th - TH0; dq = dq - QV0; del vel; u, w, v, th, dq = (calm(f, k) for f, k in ((u, .5), (w, .5), (v, .5), (th, .25), (dq, .25))); qc = qc.clamp(min=0); qr = qr.clamp(min=0)
    th, dq, qc = saturate(th, dq, qc); th, dq, qc, qr = rain(th, dq, qc, qr, dt)
    s = feed(t) * A.force; low = torch.exp(-(Y / 900) ** 2)[:, None, None]; th = th + dt * s * low * .0035; dq = dq + dt * s * low * 2.2e-6; th = th - dt * (th * sponge)
    B = g * (th / TH0 + .61 * dq - qc - qr); B = B - B.mean((1, 2), keepdim=True); v = v + dt * B; damp = torch.exp(-dt * sponge); v = v * damp; u = U0 + (u - U0) * damp; w = W0 + (w - W0) * damp; f0 = torch.exp(-dt * .002 * torch.exp(-Y / 200))[:, None, None]; u = u * f0; w = w * f0
    th = th - dt * (qc > 1e-6) * torch.clamp((Y[:, None, None] - 9500) / 3000, 0, 1) * 2e-4      # the anvil radiates: it turns over and gets structure
    env = torch.maximum(env * math.exp(-dt / 420), qc * (Y[:, None, None] > 0)); u, w, v = project(u, w, v); t += dt; n += 1      # env: where turrets have been in the last minutes
    if n % 50 == 0: print(f'{t / 60:5.1f} min  dt {dt:.2f}  updraft {float(v.max()):5.1f} m/s  qc {float(qc.max()) * 1e3:4.1f}  qr {float(qr.max()) * 1e3:4.1f} g/kg  top {float(Y[(qc.amax((1, 2)) > 1e-4).nonzero().max()] if (qc > 1e-4).any() else 0) / 1000:.1f} km  {time.time() - w0:.0f} s', flush=True)
    if t >= nxt: k = int(round(nxt / 60)); np.savez(f'{A.out}_{k:03d}.npz', qc=(qc * 1e3).half().cpu().numpy(), env=(env * 1e3).half().cpu().numpy(), qr=(qr * 1e3).half().cpu().numpy(), v=v.half().cpu().numpy(), cell=h); picture(f'{A.out}_{k:03d}.png', qc, qr); picture(f'{A.out}_{k:03d}e.png', env, qr); nxt += A.every * 60
print(f'{n} steps, {time.time() - w0:.0f} s, {torch.cuda.max_memory_allocated() / 2**30:.2f} GiB')
