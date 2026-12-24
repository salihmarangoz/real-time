#!/usr/bin/env python3
"""moon_ridge.rtm: the mountains 22 to 47 km away, as the 200 mm lens of bar 111.75 sees them. The ground of ground.py is thinned out for a wide lens; through
this one its triangles were 300 pixels long. Here the same real relief (LOLA, 20 m) and the same craters stand on a grid as fine as this lens's pixels (2.6 m
at 28 km), with smaller craters added. Kept is only what the lens sees, and 300 m behind that, for the shadows.
Needs dem_coeff.npz, crat_13.npy and origin.txt of ground.py; 20 s and 3 GB on the card.    ridge.py OUT.rtm"""
import math, sys, time
import numpy as np
import torch
import ground as G
import rtm

dev, PAN, HALF, STEP = G.dev, -1.2, 6.2, 1.25 * 36 / 200 / 1920        # where the lens looks from the Earth's azimuth, half the sector (degrees); a column (radians)
NEAR, FAR, ROW, EYE = 22000.0, 47000.0, 20.0, 1.7


def craters(f, rt):
    """x, y, diameter, age (kappa*t), depth/D, 3 random: the list of the big ground from 36 m on; smaller ones by the same law, in the sector only"""
    a = torch.from_numpy(np.load(G.W + "/crat_13.npy")).to(dev)
    g = torch.Generator(device=dev).manual_seed(111)
    out = [a]
    for D0 in (18.0, 12.7):
        n = int(G.P0 * G.LIFE * 1.5 / D0 ** 2 * math.radians(2 * HALF) * (FAR ** 2 - NEAR ** 2) / 2)
        u = lambda: torch.rand(n, generator=g, device=dev)
        D = D0 * (1 - u() * (.75 if D0 > 15 else .5)) ** -.5
        r, az = torch.sqrt(NEAR ** 2 + u() * (FAR ** 2 - NEAR ** 2)), torch.deg2rad(torch.tensor(PAN, device=dev) + (u() * 2 - 1) * HALF)
        x, y = r * (torch.cos(az) * f[0] + torch.sin(az) * rt[0]), r * (torch.cos(az) * f[1] + torch.sin(az) * rt[1])
        depth = torch.where(u() < .55, .075 + .05 * u(), .13 + .07 * u())
        out.append(torch.stack([x, y, D, u() * G.LIFE * D * D, depth, u(), u(), u()], 1))
    return torch.cat([o.float() for o in out])


def main(path):
    t0 = time.time()
    f, rt = G.heading()
    n = int(2 * math.radians(HALF) / STEP)
    az = math.radians(PAN) + (torch.arange(n, device=dev, dtype=torch.float64) - (n - 1) / 2) * STEP
    ds = torch.arange(NEAR, FAR, ROW, device=dev, dtype=torch.float64)
    du, dv = torch.cos(az) * f[0] + torch.sin(az) * rt[0], torch.cos(az) * f[1] + torch.sin(az) * rt[1]
    m = len(ds)
    c, x0, y0, px, _ = G.dem_coeff()
    H = torch.zeros(m, n, device=dev)
    for q in torch.arange(m, device=dev).split(128):
        H[q] = G.spline_at(c, ((ds[q, None] * du - x0) / px).float(), ((ds[q, None] * dv - y0) / px).float())
    # craters: each on the few grid points around it. Age has made the bowl wider and flatter, as diffusion does
    q = craters(f, rt)
    along, side = q[:, 0].double() * f[0] + q[:, 1].double() * f[1], q[:, 0].double() * rt[0] + q[:, 1].double() * rt[1]
    d, a = torch.hypot(along, side), torch.atan2(side, along)
    s = torch.sqrt(1 + 32 * q[:, 3] / q[:, 2] ** 2)
    reach = 1.25 * q[:, 2] * s
    inside = (d > NEAR - 200) & (d < FAR + 200) & ((a - math.radians(PAN)).abs() < math.radians(HALF) + .004)
    q, d, a, s, reach = (z[inside] for z in (q, d, a, s, reach))
    add = torch.zeros(m * n, device=dev)
    wr, wc = torch.ceil(reach / ROW).long() + 1, torch.ceil(reach / d / STEP).long() + 1
    size = torch.ceil(torch.log2(wc.float())).long()
    for k in torch.unique(size).tolist():
        i = torch.nonzero(size == k)[:, 0]
        R, C = int(wr[i].max()), 2 ** k
        for i in i.split(max(1, int(3e7 // ((2 * R + 1) * (2 * C + 1))))):
            j0, i0 = torch.round((d[i] - NEAR) / ROW).long(), torch.round((a[i] - az[0]) / STEP).long()
            jj, ii = j0[:, None] + torch.arange(-R, R + 1, device=dev), i0[:, None] + torch.arange(-C, C + 1, device=dev)
            fy, fx = ((NEAR + jj * ROW) - d[i, None]).float(), ((az[0] + ii * STEP - a[i, None]) * d[i, None]).float()
            r = torch.sqrt(fy[:, :, None] ** 2 + fx[:, None, :] ** 2) / (q[i, 2] / 2 * s[i])[:, None, None]
            th = torch.atan2(fy[:, :, None].expand_as(r), fx[:, None, :].expand_as(r))
            u1, u2, u3 = (q[i, e][:, None, None] * 2 * math.pi for e in (5, 6, 7))
            r = r * (1 + .055 * torch.cos(2 * th + u1) + .035 * torch.cos(3 * th + u2) + .025 * torch.cos(5 * th + u3))
            rim = .036 * (q[i, 4] / .18).clamp(.5, 1.1)[:, None, None] * (1 + .35 * torch.cos(th + u3) + .25 * torch.cos(4 * th + u1))
            z = G.profile(r, q[i, 4][:, None, None], rim) * (q[i, 2] / s[i] ** 2)[:, None, None]
            ok = ((jj >= 0) & (jj < m))[:, :, None] & ((ii >= 0) & (ii < n))[:, None, :]
            add.index_add_(0, (jj.clamp(0, m - 1)[:, :, None] * n + ii.clamp(0, n - 1)[:, None, :]).reshape(-1), torch.where(ok, z, 0.).reshape(-1))
    H += add.view(m, n)
    print(f"{m} x {n} points, {len(q)} craters, {time.time() - t0:.0f} s", flush=True)
    P = torch.empty(m, n, 3, device=dev)
    for j in torch.arange(m, device=dev).split(128):
        P[j] = G.to_world(ds[j, None] * du, ds[j, None] * dv, H[j])
    dr, dt = torch.empty_like(P), torch.empty_like(P)
    dr[1:-1], dr[0], dr[-1] = P[2:] - P[:-2], P[1] - P[0], P[-1] - P[-2]
    dt[:, 1:-1], dt[:, 0], dt[:, -1] = P[:, 2:] - P[:, :-2], P[:, 1] - P[:, 0], P[:, -1] - P[:, -2]
    N = torch.linalg.cross(dt, dr)
    N = N / N.norm(dim=-1, keepdim=True)
    N = torch.where(N[..., 1:2] < 0, -N, N)
    # what the lens sees: nothing nearer stands higher
    el = torch.atan2(P[..., 1] - EYE, torch.hypot(P[..., 0], P[..., 2]))
    seen = (el >= torch.cummax(el, 0)[0] - 4e-5) & (el > math.radians(4.0))
    keep = torch.nn.functional.max_pool2d(seen[None, None].float(), (1, 5), 1, (0, 2))[0, 0]
    keep = torch.nn.functional.max_pool2d(torch.nn.functional.pad(keep[None, None], (0, 0, 15, 2)), (18, 1), 1)[0, 0] > 0
    cell = keep[:-1, :-1] | keep[1:, :-1] | keep[:-1, 1:] | keep[1:, 1:]
    j, i = torch.nonzero(cell, as_tuple=True)
    v = lambda dj, di: (j + dj) * n + i + di
    T = torch.cat([torch.stack([v(0, 0), v(1, 1), v(1, 0)], 1), torch.stack([v(0, 0), v(0, 1), v(1, 1)], 1)])
    x = P.view(-1, 3)
    if float(torch.linalg.cross(x[T[:9, 1]] - x[T[:9, 0]], x[T[:9, 2]] - x[T[:9, 0]])[:, 1].mean()) < 0:
        T = T[:, [0, 2, 1]]
    ids, T = torch.unique(T, return_inverse=True)
    # steep ground is a little brighter, hollows see less of the sky. All that we see of these slopes lies in shadow, before the light: dark, or the crest would not glow
    slope = torch.hypot(N[..., 0], N[..., 2])
    hollow = (torch.nn.functional.avg_pool2d(torch.nn.functional.pad(H[None, None], (12, 12, 4, 4), mode="replicate"), (9, 25), 1)[0, 0] - H) / 8
    uv = torch.stack([.135 * (1 + .35 * ((slope - .3) / .35).clamp(0, 1)), .3 * torch.exp(-1.6 * hollow.clamp(-.4, 1.5))], -1).view(-1, 2)
    rtm.write(path, x[ids].cpu().numpy(), T.cpu().numpy(), N.view(-1, 3)[ids].cpu().numpy(), uv[ids].cpu().numpy())
    print(f"{len(ids)} vertices, {len(T)} triangles, highest at {math.degrees(float(el.max())):.2f} degrees, {time.time() - t0:.0f} s, {torch.cuda.max_memory_allocated() / 1e9:.1f} GB")


if __name__ == "__main__":
    main(sys.argv[1])
