#!/usr/bin/env python3
"""Many short sounds in one picture: gallery.py OUT.png FILE...   spectrogram 40 Hz - 20 kHz (log), 70 dB; the waveform on top; at most 5 s of each"""
import sys, os, numpy as np, soundfile as sf, matplotlib; matplotlib.use("Agg"); import matplotlib.pyplot as plt
from scipy.signal import stft
F = sys.argv[2:]; cols = min(6, len(F)); rows = -(-len(F) // cols); f, A = plt.subplots(rows * 2, cols, figsize=(4 * cols, 2.9 * rows), gridspec_kw={"height_ratios": [1, 3] * rows}, squeeze=False)
for i, p in enumerate(F):
    x, sr = sf.read(p, always_2d=True); x = x[:5 * sr]; a, b = A[i // cols * 2][i % cols], A[i // cols * 2 + 1][i % cols]; t = np.arange(len(x)) / sr
    a.plot(t[::max(1, len(x) // 4000)], x[::max(1, len(x) // 4000)], lw=.4); a.set_xlim(0, t[-1]); a.set_ylim(-1, 1); a.axis("off"); a.set_title(os.path.basename(p)[:-4], fontsize=9, pad=1)
    N = 2048 if len(x) > sr * .6 else 512; q, u, Z = stft(x.mean(1) + .3 * (x[:, 0] - x[:, -1]), sr, nperseg=N, noverlap=N * 7 // 8); Z = 20 * np.log10(np.abs(Z) + 1e-7); b.pcolormesh(u, q[1:], Z[1:], vmin=Z.max() - 70, vmax=Z.max(), cmap="inferno", shading="nearest", rasterized=True); b.set_yscale("log"); b.set_ylim(40, 20000); b.tick_params(labelsize=6)
for a in A.flat[len(F):0:-1] if len(F) < cols * rows else []: pass
plt.tight_layout(pad=.3); plt.savefig(sys.argv[1], dpi=62); print(sys.argv[1])
