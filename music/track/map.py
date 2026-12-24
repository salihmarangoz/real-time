#!/usr/bin/env python3
"""The piece as a page of music: a spectrogram in rows of 8 or 16 bars over log frequency, with the loudness as a line.   map.py OUT.png FILE [--start BAR] [--from BAR] [--to BAR] [--row BARS]"""
import argparse, numpy as np, soundfile as sf, matplotlib; matplotlib.use("Agg"); import matplotlib.pyplot as plt
from scipy.ndimage import map_coordinates, maximum_filter1d
a = argparse.ArgumentParser(); a.add_argument("out"); a.add_argument("file"); a.add_argument("--start", type=float, default=0); a.add_argument("--from", dest="b0", type=float, default=0); a.add_argument("--to", type=float, default=120); a.add_argument("--row", type=float, default=16); a = a.parse_args()
BAR = 82064; x, sr = sf.read(a.file, always_2d=True); m = x.mean(1); s = (x[:, 0] - x[:, 1]) / 2; rows = int(np.ceil((a.to - a.b0) / a.row)); H = 260; F = np.geomspace(30, 14000, H); W = 1700
fig, ax = plt.subplots(rows, 1, figsize=(26, 3.1 * rows), dpi=68, squeeze=False); fig.patch.set_facecolor("#111")
def spec(b0, b1):
    out = np.zeros((H, W)); t = (np.linspace(b0, b1, W) - a.start) * BAR
    for N, lo, hi in ((16384, 0, 160), (4096, 160, 1200), (1024, 1200, 1e9)):                # long windows for the low notes, short ones for the high
        w = np.hanning(N); sel = (F >= lo) & (F < hi)
        for i in range(W):
            c = int(t[i]) - N // 2; seg = np.zeros(N); p, q = max(0, c), min(len(m), c + N)
            if q > p: seg[p - c:q - c] = m[p:q]
            A = np.abs(np.fft.rfft(seg * w)) / w.sum() * 2; out[sel, i] = np.interp(F[sel], np.arange(len(A)) * sr / N, maximum_filter1d(A, 3))
    return 20 * np.log10(out + 1e-6)
for r in range(rows):
    b0 = a.b0 + r * a.row; b1 = b0 + a.row; X = ax[r, 0]; S = spec(b0, b1) + 3 * np.log2(F / 100)[:, None]; X.imshow(S, origin="lower", aspect="auto", extent=(b0, b1, 0, H), cmap="magma", vmin=-72, vmax=-14); X.set_facecolor("#111")
    n = 5129; i0 = int((b0 - a.start) * BAR); L = [20 * np.log10(np.sqrt((x[max(0, i0 + k * n):max(1, i0 + (k + 1) * n)] ** 2).mean() + 1e-9)) if 0 <= i0 + k * n < len(x) else -80 for k in range(int(a.row * 16))]
    X.plot(b0 + (np.arange(len(L)) + .5) / 16, np.clip((np.array(L) + 50) / 45 * H, 0, H - 1), color="#5cf", lw=1.1, alpha=.9)
    for b in np.arange(b0, b1 + .01, 1): X.axvline(b, color="w", lw=.8 if b % 4 else 1.8, alpha=.45)
    X.set_yticks([np.interp(f, F, np.arange(H)) for f in (43.6, 87, 175, 349, 700, 1400, 2800, 5600, 11200)], ["F1", "F2", "F3", "F4", "700", "1.4k", "2.8k", "5.6k", "11k"], color="w", fontsize=9); X.set_xticks(np.arange(b0, b1 + .01, 1)); X.tick_params(axis="x", colors="w", labelsize=10)
plt.subplots_adjust(left=.025, right=.998, top=.995, bottom=.025, hspace=.13); fig.savefig(a.out, facecolor="#111")
