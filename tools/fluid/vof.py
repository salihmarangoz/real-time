"""Read the simulator's frames (VOF2: fill levels of the 8x8x8 bricks near the surface, list of bricks full of water)."""
import numpy as np, zstandard


class Frame:
    def __init__(self, path):
        with open(path, "rb") as f:
            h = np.frombuffer(f.read(20), "<u4"); assert h[0] == 0x32464F56, path
            self.D, self.H, self.ax, self.ay, self.t, self.U = np.frombuffer(f.read(24), "<f4").tolist()
            raw = np.frombuffer(zstandard.ZstdDecompressor().decompress(f.read(int(h[4])), max_output_size=int(h[3])), np.uint8)
        n, m = int(h[1]), int(h[2]); o = 6 * n
        self.pos = raw[:o].view("<i2").reshape(n, 3).astype(np.int32)              # brick coordinates x, y, z (8 cells each)
        self.bulk = raw[o:o + 6 * m].view("<i2").reshape(m, 3).astype(np.int32); o += 6 * m
        k = n * 512
        self.fill = (raw[o:o + k].astype(np.uint16) | (raw[o + k:o + 2 * k].astype(np.uint16) << 8)).reshape(n, 8, 8, 8)  # z, y, x

    def dense(self, lo, hi):
        """Fill levels as float32 [z, y, x] for the cells lo <= (x, y, z) < hi (multiples of 8)."""
        lo, hi = np.asarray(lo) // 8, np.asarray(hi) // 8; n = hi - lo
        v = np.zeros((n[2], 8, n[1], 8, n[0], 8), np.float32)
        p = self.bulk - lo; p = p[((p >= 0) & (p < n)).all(1)]; v[p[:, 2], :, p[:, 1], :, p[:, 0], :] = 1
        p = self.pos - lo; ok = ((p >= 0) & (p < n)).all(1); p = p[ok]
        v[p[:, 2], :, p[:, 1], :, p[:, 0], :] = self.fill[ok].astype(np.float32) / 65535
        return v.reshape(n[2] * 8, n[1] * 8, n[0] * 8)

    def box(self, pad=1):
        a = self.pos; return (a.min(0) - pad) * 8, (a.max(0) + 1 + pad) * 8
