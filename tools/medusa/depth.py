# Front view of the scan as a height field, to read off where things are (mm in the scan's own frame)
import numpy as np, sys, cv2, numba as nb
D, out = sys.argv[1], sys.argv[2]; V = np.load(f'{D}/rondanini/v.npy'); F = np.load(f'{D}/rondanini/f.npy'); h = .25
lo = V.min(0) - 2; W, H = int((V[:, 0].max() + 2 - lo[0]) / h), int((V[:, 1].max() + 2 - lo[1]) / h)
@nb.njit
def ras(V, F, z, lo, h):
    for f in F:
        a, b, c = V[f[0]], V[f[1]], V[f[2]]; A = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])
        if A == 0: continue
        for y in range(int((min(a[1], b[1], c[1]) - lo[1]) / h), int((max(a[1], b[1], c[1]) - lo[1]) / h) + 2):
            for x in range(int((min(a[0], b[0], c[0]) - lo[0]) / h), int((max(a[0], b[0], c[0]) - lo[0]) / h) + 2):
                if x < 0 or y < 0 or x >= z.shape[1] or y >= z.shape[0]: continue
                p, q = lo[0] + x * h, lo[1] + y * h; u = ((b[0] - p) * (c[1] - q) - (b[1] - q) * (c[0] - p)) / A; v = ((c[0] - p) * (a[1] - q) - (c[1] - q) * (a[0] - p)) / A; w = 1 - u - v
                if u >= -1e-4 and v >= -1e-4 and w >= -1e-4: z[y, x] = max(z[y, x], u * a[2] + v * b[2] + w * c[2])
z = np.full((H, W), -1e9, np.float32); ras(V.astype(np.float64), F, z, lo.astype(np.float64), h); np.save(f'{D}/rondanini/depth.npy', z); print('size', z.shape, 'lo', lo)
m = z > -1e8; j, i = np.unravel_index(np.argmax(np.where(m, z, -1e9)), z.shape); print('nose tip x, y, z:', lo[0] + i * h, lo[1] + j * h, z[j, i])
gy, gx = np.gradient(np.where(m, z, -40), h); n = np.stack([-gx, -gy, np.ones_like(gx)], -1); n /= np.linalg.norm(n, axis=-1, keepdims=True); l = np.array([.75, .35, .55]); l /= np.linalg.norm(l); s = np.clip((n * l).sum(-1), 0, 1) * m * .85 + .08 * m
img = (np.clip(s, 0, 1) ** (1 / 2.2) * 255).astype(np.uint8)[::-1]; img = cv2.cvtColor(img, cv2.COLOR_GRAY2BGR)
for mm in range(int(np.ceil(lo[0] / 20) * 20), 250, 20): cv2.line(img, (int((mm - lo[0]) / h), 0), (int((mm - lo[0]) / h), H), (90, 60, 0) if mm % 100 else (0, 0, 220), 1); cv2.putText(img, str(mm), (int((mm - lo[0]) / h) + 2, 14), 0, .45, (0, 220, 220), 1)
for mm in range(0, 400, 20): y = H - 1 - int((mm - lo[1]) / h); cv2.line(img, (0, y), (W, y), (90, 60, 0) if mm % 100 else (0, 0, 220), 1); cv2.putText(img, str(mm), (2, y - 2), 0, .45, (0, 220, 220), 1)
cv2.imwrite(out, img)
d = np.where(m, z, -40); d8 = ((d + 40) / 190 * 255).clip(0, 255).astype(np.uint8)[::-1]; cv2.imwrite(out.replace('.png', '_z.png'), cv2.applyColorMap(d8, cv2.COLORMAP_TURBO))
