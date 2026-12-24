# Is the scan closed, how fine is it, where are its features? Writes the triangles as npy for the next steps.
import numpy as np, sys, time
D = sys.argv[1]; t = time.time(); V, F = [], []
for l in open(f'{D}/rondanini/medusa.obj', 'rb'):
    if l[:2] == b'v ': V.append(l[2:].split()[:3])
    elif l[:2] == b'f ': f = [int(x.split(b'/')[0]) for x in l[2:].split()]; F += [(f[0], f[i], f[i + 1]) for i in range(1, len(f) - 1)]
V = np.array(V, np.float64).astype(np.float32); F = np.array(F, np.int32) - 1; np.save(f'{D}/rondanini/v.npy', V); np.save(f'{D}/rondanini/f.npy', F)
print('loaded', V.shape, F.shape, f'{time.time() - t:.1f} s', V.min(0), V.max(0))
e = np.sort(np.concatenate([F[:, [0, 1]], F[:, [1, 2]], F[:, [2, 0]]]), 1).astype(np.int64); k = e[:, 0] * len(V) + e[:, 1]; u, c = np.unique(k, return_counts=True)
print('edges', len(u), 'open', (c == 1).sum(), 'more than two faces', (c > 2).sum(), 'euler', len(V) - len(u) + len(F))
l = np.linalg.norm(V[F[:, 0]] - V[F[:, 1]], axis=1); print('edge length mm: median', np.median(l), 'p5', np.percentile(l, 5), 'p95', np.percentile(l, 95))
