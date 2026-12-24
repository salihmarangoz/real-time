#!/usr/bin/env python3
"""Is 32.0 the hardest moment? The loudest beats of a render, and the deepest ones (below 120 Hz).   top.py FILE [--start BAR] [N]"""
import sys, numpy as np; from wav import load
from scipy.signal import lfilter, butter, sosfilt
a = sys.argv[1:]; b0 = float(a[a.index("--start") + 1]) if "--start" in a else 0; N = int(a[-1]) if a[-1].isdigit() and a[-2] != "--start" else 14; W = 4 * 5129; x = load(a[0])[0]
k = lfilter([1, -2, 1], [1, -1.99004745483398, .99007225036621], lfilter([1.53512485958697, -2.69169618940638, 1.19839281085285], [1, -1.69065929318241, .73248077421585], x, axis=0), axis=0); lo = sosfilt(butter(4, 120, output="sos", fs=48000), x, axis=0); n = len(x) // W
L = [-.691 + 10 * np.log10((k[i * W:(i + 1) * W] ** 2).sum(1).mean() + 1e-12) for i in range(n)]; D = [10 * np.log10((lo[i * W:(i + 1) * W] ** 2).mean() + 1e-12) for i in range(n)]
at = lambda i: f"{int(b0 + i / 4)}.{i % 4}"; r = int((32 - b0) * 4)
if 0 <= r < n: print(f"32.0: {L[r]:.1f} LUFS, {D[r]:.1f} dB below 120 Hz")
print("loudest: " + "  ".join(f"{at(i)} {L[i]:.1f}" for i in np.argsort(L)[::-1][:N])); print("deepest: " + "  ".join(f"{at(i)} {D[i]:.1f}" for i in np.argsort(D)[::-1][:N]))
