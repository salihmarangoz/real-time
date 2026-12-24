#!/usr/bin/env python3
"""LUFS of every bar, eight in a row, of one or two renders of the whole piece.   bars.py FILE [OLD]"""
import sys, numpy as np; from wav import load
from scipy.signal import lfilter
B = 82064; R = []
for f in sys.argv[1:]:
    x = load(f)[0]; k = lfilter([1, -2, 1], [1, -1.99004745483398, .99007225036621], lfilter([1.53512485958697, -2.69169618940638, 1.19839281085285], [1, -1.69065929318241, .73248077421585], x, axis=0), axis=0)
    R.append([-.691 + 10 * np.log10((k[i * B:(i + 1) * B] ** 2).sum(1).mean() + 1e-12) for i in range(len(x) // B)])
for i in range(0, len(R[0]), 8): print(f"{i:4}  " + "    ".join(" ".join(f"{v:5.1f}" for v in r[i:i + 8]) for r in R))
