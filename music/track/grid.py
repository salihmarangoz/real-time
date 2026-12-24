#!/usr/bin/env python3
"""The level of every sixteenth as a table of digits, bar by bar: where are the holes, where is a wall that just goes on?   grid.py FILE --start BAR
Each cell: loudness of the 16th in LUFS-like dB (K-weighted). The bar's columns at the end: loudness, crest, and the share of 16ths more than 12 dB below its loudest."""
import sys, numpy as np; from wav import load
from scipy.signal import lfilter
f = sys.argv[1]; b0 = int(sys.argv[sys.argv.index("--start") + 1]); x = load(f)[0]; S = 5129
k = lfilter([1.53512485958697, -2.69169618940638, 1.19839281085285], [1, -1.69065929318241, .73248077421585], x, axis=0); k = lfilter([1, -2, 1], [1, -1.99004745483398, .99007225036621], k, axis=0)
print("bar   " + "".join(f"{s // 4}.{s % 4:<3}" for s in range(16)) + "  LUFS crest holes")
for b in range(len(x) // (16 * S)):
    seg = [k[(b * 16 + s) * S:(b * 16 + s + 1) * S] for s in range(16)]; L = [-.691 + 10 * np.log10((q ** 2).sum(1).mean() + 1e-12) for q in seg]; bar = x[b * 16 * S:(b + 1) * 16 * S]; tot = -.691 + 10 * np.log10(np.mean([(q ** 2).sum(1).mean() for q in seg]) + 1e-12)
    print(f"{b0 + b:<5} " + "".join(f"{'  .  ' if v < -60 else f'{v:<5.0f}'}" for v in L) + f"  {tot:5.1f} {20 * np.log10(np.abs(bar).max() / np.sqrt((bar ** 2).mean()) + 1e-9) if tot > -60 else 0:5.1f} {sum(v < max(L) - 12 for v in L):4d}")
