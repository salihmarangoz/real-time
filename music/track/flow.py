#!/usr/bin/env python3
"""Does the music flow? Where it lets go of the listener, and what carries it.   flow.py FILE [--start BAR] [--to BAR] [--bars]
steps   the 100 ms level (K-weighted) falls by more than 12 dB within a tenth of a second
hollows it stays more than 12 dB under the level of the bars around it (a bar before to a bar after) for longer than 250 ms
quiet   seconds under -45 LUFS;  zeros: seconds of digital silence
--bars  for every bar: loudness, bass below 110 Hz (LUFS-like dB, unweighted), how even the bass is (its quietest quarter of a beat against its mean), pulse (how much more begins on the beats than between the sixteenths, dB)"""
import os, sys, numpy as np; from wav import load
from scipy import signal
from scipy.ndimage import uniform_filter1d
f = sys.argv[1]; opt = lambda k, d: float(sys.argv[sys.argv.index(k) + 1]) if k in sys.argv else d
SR, S = 48000, 5129; BAR = 16 * S; b0 = opt("--start", 0); x = load(f)[0].astype(np.float64); x = x[:int((opt("--to", 1e9) - b0) * BAR)] if "--to" in sys.argv else x
db = lambda v: 10 * np.log10(np.maximum(v, 1e-12)); H = 480                                      # one frame is 10 ms
k = signal.lfilter([1.53512485958697, -2.69169618940638, 1.19839281085285], [1, -1.69065929318241, .73248077421585], x, axis=0); k = signal.lfilter([1, -2, 1], [1, -1.99004745483398, .99007225036621], k, axis=0)
n = len(x) // H; p = (k[:n * H] ** 2).sum(1).reshape(n, H).mean(1); L = db(uniform_filter1d(p, 10, mode="nearest")) - .691; at = lambda i: b0 + i * H / BAR
name = lambda b: f"{int(b + 1e-9):3d}.{int((b % 1) * 4)}.{(b % 1) * 16 % 4:3.1f}"
# ---- steps: from one frame to the one 100 ms later. The window itself is 100 ms long, so a hard cut shows as a fall within that time
d = L[:-10] - L[10:]; steps = []; i = 0
while i < len(d):
    if d[i] > 12 and L[i] > -50:
        j = i
        while j + 1 < len(d) and d[j + 1] > 12: j += 1
        q = i + int(np.argmax(d[i:j + 1])); steps.append((at(q + 5), d[q], L[q], L[min(n - 1, q + 10)])); i = j + 10
    else: i += 1
# ---- hollows
w = 2 * BAR // H; around = db(uniform_filter1d(p, w, mode="nearest")) - .691; low = (L < around - 12) | (L < -60); hollows = []; i = 0
while i < n:
    if low[i]:
        j = i
        while j < n and low[j]: j += 1
        if j - i > 25: hollows.append((at(i), (j - i) / 100, L[i:j].min(), around[i:j].max()))
        i = j
    else: i += 1
zero = (np.abs(x[:n * H]).max(1).reshape(n, H).max(1) == 0).sum() / 100
print(f"{os.path.basename(f)}: {len(steps)} steps down of more than 12 dB, {len(hollows)} hollows ({sum(h[1] for h in hollows):.1f} s), {(L < -45).sum() / 100:.1f} s under -45 LUFS, {zero:.1f} s of digital zero")
for b, dd, a, c in steps: print(f"  step   {name(b)}  {b * BAR / SR:6.2f} s  {dd:5.1f} dB  ({a:.0f} to {c:.0f})")
for b, t, m, a in hollows: print(f"  hollow {name(b)}  {b * BAR / SR:6.2f} s  for {t:4.2f} s, down to {m:.0f} among {a:.0f}")
if "--bars" in sys.argv:
    m = x.mean(1); lo = signal.sosfilt(signal.butter(4, 110, "low", fs=SR, output="sos"), m); q = S; e = db(np.array([(lo[i * q:(i + 1) * q] ** 2).mean() for i in range(len(m) // q)]))
    fl = np.zeros(n)                                                                             # what begins: rises of the level in five bands, frame by frame
    for a, b in ((30, 110), (110, 400), (400, 1500), (1500, 5000), (5000, 12000)):
        y = signal.sosfilt(signal.butter(2, [a, b], "bandpass", fs=SR, output="sos"), m); r = db((y[:n * H] ** 2).reshape(n, H).mean(1) + 1e-7); fl[1:] += np.maximum(0, np.diff(r)) * (r[1:] > -62)
    print("bar    LUFS  bass  even  pulse")
    for b in range(len(m) // BAR):
        c = e[b * 16:(b + 1) * 16]; t = (np.arange(n) * H + H / 2) / S - b * 16; on = lambda grid: fl[[int(round((b * 16 + g) * S / H)) + v for g in grid for v in (-1, 0, 1, 2) if 0 <= int(round((b * 16 + g) * S / H)) + v < n]].sum() / len(grid)
        beat = on([0, 4, 8, 12]); off = on([s + .5 for s in range(16)]); tot = db(p[b * BAR // H:(b + 1) * BAR // H].mean()) - .691
        print(f"{int(b0 + b):3d}  {tot:6.1f} {db(np.mean(10 ** (c / 10))):5.0f} {c.min() - db(np.mean(10 ** (c / 10))):5.0f}  {db((beat + 1) / (off + 1)):5.1f}")
