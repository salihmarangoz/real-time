#!/usr/bin/env python3
"""Storm simulation -> assets/sky/storm.bin: signed distance to the cloud's surface, in the frame of the city.

  pack.py work/sky/b_040.npz assets/sky/storm.bin [--iso .12] [--x 0 --z 0] [--turn 0] [--env 0] [--least .6] [--top 13200]
env: how much of what was cloud a while ago is still there (softer, fuller). least: smaller lumps go, km3. top: height it is squeezed to. x, z: which place of the simulation (metres from its middle) stands over the cistern; turn: quarter turns. The file: "SKY1", 3 x i32 size
(x y z), 4 x f32 (x0, y0, z0, cell), then f16 per cell, x fastest: metres, negative inside.
"""
import argparse, os, struct
import numpy as np, torch, torch.nn.functional as F
from scipy import ndimage as nd
a = argparse.ArgumentParser(); a.add_argument('src'); a.add_argument('dst'); a.add_argument('--iso', type=float, default=.12); a.add_argument('--x', type=float, default=0); a.add_argument('--z', type=float, default=0); a.add_argument('--turn', type=int, default=0)
a.add_argument('--close', type=float, default=130); a.add_argument('--env', type=float, default=0); a.add_argument('--least', type=float, default=.6); a.add_argument('--top', type=float, default=13200); A = a.parse_args()
CELL, NX, NY, NZ, Y0, BASE = 50., 512, 264, 512, 900., 1281.
s = np.load(A.src); h = float(s['cell']); q = torch.tensor(np.maximum(s['qc'] + .35 * s['qr'], A.env * s['env']).astype(np.float32)).cuda(); print(q.shape, h)
area = (q[:, :, :] > A.iso).float().mean((1, 2)).cpu().numpy(); top = int(np.nonzero(area > 1e-4)[0].max())
qc = (torch.tensor(s['qc'].astype(np.float32)) > A.iso).float().mean((1, 2)).numpy(); j = int(np.argmax(qc[:int(3000 / h)] > .3 * qc[:int(3000 / h)].max())); base = (j + .5) * h; print('cloud base in the simulation', base, 'top', (top + .5) * h)
if A.turn: q = torch.rot90(q, A.turn, (1, 2))
q = torch.roll(q, (-round(A.z / h), -round(A.x / h)), (1, 2))
# three passes of a binomial filter: what the simulation can't resolve is left to the billows of storm.comp
p = q[None, None]; k = torch.tensor([.25, .5, .25], device='cuda')
for ax in range(3): sh = [1, 1, 1, 1, 1]; sh[2 + ax] = 3; pad = [0] * 6; pad[4 - 2 * ax] = pad[5 - 2 * ax] = 1; p = F.conv3d(F.pad(p, pad, mode='circular' if ax else 'replicate'), k.view(sh))
f = torch.log(p.clamp(min=1e-4) / A.iso)
ny, n = f.shape[2], f.shape[3]; yy = ((torch.arange(NY, device='cuda') + .5) * CELL + Y0 - BASE) * (((top + .5) * h - base) / (A.top - BASE)) + base; gy = (yy / h - .5) / (ny - 1) * 2 - 1; gx = ((torch.arange(NX, device='cuda') + .5) * CELL / h - .5 + 2) / (n + 3) * 2 - 1
f = F.pad(f, (2, 2, 2, 2, 0, 0), mode='circular'); out = np.zeros((NY, NZ, NX), np.float32)
for i in range(NY): G = torch.stack(torch.meshgrid(gy[i:i + 1], gx, gx, indexing='ij')[::-1], -1)[None]; out[i] = F.grid_sample(f, G, align_corners=True, padding_mode='border')[0, 0, 0].cpu().numpy()
del f, p, q; inside = nd.binary_fill_holes(out > 0); lab, n = nd.label(inside[::2, ::2, ::2]); vol = np.bincount(lab.ravel()) * (2 * CELL / 1000) ** 3; keep = vol > A.least; keep[0] = False; mid = nd.center_of_mass(np.ones_like(lab), lab, range(1, n + 1)); keep[1:] &= [abs(m[1] / lab.shape[1] - .5) < .3 and abs(m[2] / lab.shape[2] - .5) < .3 for m in mid]; print('km3', vol[1:].round(1)); inside &= np.repeat(np.repeat(np.repeat(keep[lab], 2, 0), 2, 1), 2, 2); print(n, 'lumps, kept', keep.sum()); D = nd.distance_transform_edt(~inside).astype(np.float32) * CELL; r = A.close; E = nd.distance_transform_edt(D < r).astype(np.float32) * CELL; d = np.where(D < r, r - E, D)
d = np.where(d > 0, d - CELL / 2, d + CELL / 2); d = nd.gaussian_filter(d, 1.1, mode=('nearest', 'wrap', 'wrap')); print('filled', (d < 0).mean())
b = np.clip(d, -4000, 4000).astype(np.float16).transpose(1, 0, 2)      # z y x
os.makedirs(os.path.dirname(A.dst) or '.', exist_ok=True)
with open(A.dst, 'wb') as o: o.write(b'SKY1' + struct.pack('<3i4f', NX, NY, NZ, -NX * CELL / 2, Y0, -NZ * CELL / 2, CELL)); o.write(b.tobytes());
print('written', A.dst, b.nbytes >> 20, 'MB')
