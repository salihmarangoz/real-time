#!/usr/bin/env python3
"""Who is how loud where: LUFS of every bus of a render with stems, bar by bar (before the master).   buses.py NAME --start BAR [--every BARS]"""
import sys, os, glob, numpy as np; from wav import load
from scipy.signal import lfilter
N = sys.argv[1]; b0 = float(sys.argv[sys.argv.index("--start") + 1]); E = float(sys.argv[sys.argv.index("--every") + 1]) if "--every" in sys.argv else 1; W = int(E * 16 * 5129); rows = []
def bars(f):
    x = load(f)[0]; k = lfilter([1.53512485958697, -2.69169618940638, 1.19839281085285], [1, -1.69065929318241, .73248077421585], x, axis=0); k = lfilter([1, -2, 1], [1, -1.99004745483398, .99007225036621], k, axis=0)
    return [-.691 + 10 * np.log10((k[i * W:(i + 1) * W] ** 2).sum(1).mean() + 1e-12) for i in range(len(x) // W)]
for f in sorted(glob.glob(f"out/track/stems/{N}_*.wav")): rows.append((os.path.basename(f)[len(N) + 1:-4], bars(f)))
rows.sort(key=lambda r: -max(r[1])); rows.append(("= master", bars(f"out/track/{N}.wav")))
print(f"{'':10}" + "".join(f"{b0 + i * E:5g}" for i in range(len(rows[-1][1]))))
for n, r in rows: print(f"{n[:10]:10}" + "".join("    ." if v < -50 else f"{v:5.0f}" for v in r))
