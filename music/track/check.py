#!/usr/bin/env python3
"""Measures a render with its stems:   check.py NAME --start BAR   (out/track/NAME.wav, .events.txt, stems/NAME_*.wav)
tune: is the written note the strongest pitch class at 110-330 Hz? events: does the sound begin where events.txt says? air: what the 25 ms before a full kick or snare leave free; front: how fast the hit rises; mono: eighths that lose more than 3.6 dB in mono, per band"""
import sys, os, glob, numpy as np; from wav import load
from scipy import signal
N = sys.argv[1]; b0 = float(sys.argv[sys.argv.index("--start") + 1]); SR = 48000; S = 5129; BAR = 16 * S; O = "out/track/"
x = load(N if N.endswith(".wav") else O + N + ".wav")[0].astype(float); m = x.mean(1); db = lambda v: 10 * np.log10(np.maximum(v, 1e-12)); ev = O + N + ".events.txt"
E = [l.split() for l in open(ev)] if os.path.exists(ev) else []; E = [(e[1], float(e[2]) * SR / S - b0 * 16, float(e[3])) for e in E if e and e[0] == "E"]
SCRATCH = [(35 * 16 + 12, 36 * 16), (39 * 16 + 4, 40 * 16), (43 * 16 + 12, 44 * 16), (47 * 16, 48 * 16), (38 * 16 + 8, 39 * 16)]; ok = lambda s: not any(a <= s + b0 * 16 < b for a, b in SCRATCH)
bp = lambda y, a, b: signal.sosfilt(signal.butter(4, [a, b], "bandpass", fs=SR, output="sos"), y)
F1 = 43.673; R = {"F": 1, "Gb": 16 / 15, "A": 5 / 4, "Bb": 4 / 3, "C": 3 / 2, "Db": 8 / 5}; idx = {"F": 0, "Gb": 1, "A": 4, "Bb": 5, "C": 7, "Db": 8}
M = [(0, 6, "F"), (6, 3, "C"), (9, 4, "Db"), (13, 3, "A"), (16, 4, "Bb"), (20, 12, "Gb")]; M2 = [(0, 6, "F"), (6, 3, "C"), (9, 4, "Db"), (13, 3, "Gb"), (16, 4, "F"), (20, 12, "Gb")]
def pcp(y, lo, hi):
    n = len(y); f = np.fft.rfftfreq(max(n, 32768), 1 / SR); P = np.abs(np.fft.rfft(y * np.hanning(n), max(n, 32768))) ** 2; k = (f > lo) & (f < hi); c = 1200 * np.log2(f[k] / F1) % 1200; p = P[k]; cents = [1200 * np.log2(R[n]) if (n := {0: "F", 1: "Gb", 4: "A", 5: "Bb", 7: "C", 8: "Db"}.get(i)) else i * 100 for i in range(12)]
    return np.array([p[np.abs((c - q + 600) % 1200 - 600) < 35].sum() for q in cents])
end = b0 + len(x) / BAR
for lo, hi in ((110, 330), (400, 1600)):
    first, line = [], []
    for b in range(max(32, int(np.ceil(b0))) // 2 * 2, 46, 2):
        if b == 38 or b < b0 or b + 2 > end: continue
        for s, l, k in (M2 if b // 2 % 2 else M):
            if not ok(b * 16 + s - b0 * 16): continue
            i = int(((b - b0) * 16 + s) * S); p = pcp(m[i + 1200:i + int(min(l, 6) * S) - 200], lo, hi); r = 1 + (p > p[idx[k]]).sum(); first.append(r == 1); line.append(f"{k}{r}" if r > 1 else k)
    print(f"tune {lo}-{hi} Hz: written note strongest {np.mean(first):.0%}   " + " ".join(line)) if first else None
for track in ("kick", "snare"):
    H = [s for t, s, v in E if t == track and v > .99 and ok(s) and s > 1 and not (b0 * 16 + s) in (32 * 16,)]
    if not H: continue
    air = lambda y, d0, d1: [db((y[int(s * S) + int(d0 * 48):int(s * S) + int(d1 * 48)] ** 2).mean()) for s in H]; mid = bp(m, 300, 5000); top = bp(m, 2000, 6000); f = [db((top[int(s * S):int(s * S) + 576] ** 2).mean()) - db((top[int(s * S) - 1440:int(s * S) - 48] ** 2).mean()) for s in H]
    print(f"{track:<6} {len(H):3d} full hits   300-5000 Hz in the 25 ms before against 25-75 ms before {np.median(np.array(air(mid, -25, 0)) - np.array(air(mid, -75, -25))):+5.1f} dB, first 25 ms after against before {np.median(np.array(air(mid, 0, 25)) - np.array(air(mid, -25, 0))):+5.1f} dB, 2-6 kHz jump in 12 ms {np.median(f):+5.1f} dB")
    st = O + f"stems/{N}_{track}.wav"
    if os.path.exists(st):
        y = np.abs(load(st)[0].astype(float).mean(1)); rise = []
        for s in H: q = y[int(s * S) - 2:int(s * S) + 960]; pk = q.max(); a = np.argmax(q > .1 * pk); rise.append((np.argmax(q > .9 * pk) - a) / 48)
        print(f"{'':6} the stem rises from 10 to 90 % in {np.median(rise):.2f} ms")
for track, stem in (("kick", "kick"), ("snare", "snare"), ("hat", "hats"), ("hat", "water"), ("ghost", "ghosts")):
    st = O + f"stems/{N}_{stem}.wav"; d = []
    if not os.path.exists(st): continue
    y = np.abs(load(st)[0]).max(1)
    for t, s, v in E:
        i = int(round(s * S))
        if t != track or not ok(s) or i < 960 or i + 960 > len(y): continue
        q = y[i - 480:i + 720]; pk = q.max()
        if pk > .02 and y[i - 960:i - 480].max() < .1 * pk: d.append((np.argmax(q > .15 * pk) - 480) / 48)
    if d: print(f"events: {stem:<7} {len(d):3d} heard alone, sound minus event: median {np.median(d):+.2f} ms, from {min(d):+.2f} to {max(d):+.2f}")
E8 = 2 * S; n = len(x) // E8
for lo, hi in ((250, 1000), (1000, 2000), (2000, 4000), (4000, 9000)):
    L, Rr = bp(x[:, 0], lo, hi), bp(x[:, 1], lo, hi); a = np.array([((L[i * E8:(i + 1) * E8] ** 2).mean() + (Rr[i * E8:(i + 1) * E8] ** 2).mean()) / 2 for i in range(n)]); c = np.array([(((L + Rr)[i * E8:(i + 1) * E8] / 2) ** 2).mean() for i in range(n)]); d = db(a) - db(c); loud = a > np.median(a) * .1; w = int(np.argmax(np.where(loud, d, -9)))
    print(f"mono {lo}-{hi} Hz: {np.mean(d[loud] > 3.6):4.0%} of the eighths lose over 3.6 dB, median {np.median(d[loud]):.1f}, worst {d[w]:.1f} at {int(b0 + w // 8)}.{w % 8 // 2}.{w % 2 * 2}")
k, u = [O + f"stems/{N}_{q}.wav" for q in ("kick", "sub")]
if os.path.exists(k) and os.path.exists(u):
    lo = [bp(load(f)[0].astype(float).mean(1), 35, 75) for f in (k, u)]; e = lambda y: db(np.array([(y[i * S:(i + 1) * S] ** 2).mean() for i in range(len(y) // S)])); A, B, C = e(lo[0]), e(lo[1]), e(lo[0] + lo[1]); big = np.maximum(A, B) > -40; d = (C - np.maximum(A, B))[big]; w = np.where(big)[0][int(np.argmin(d))]; print(f"kick + sub against the louder of the two, 35-75 Hz: median {np.median(d):+.1f}, worst {d.min():+.1f} dB at {int(b0 + w // 16)}.{w % 16 // 4}.{w % 4}")
