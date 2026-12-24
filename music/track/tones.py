# lonely lines above 2 kHz: where something rings like a beep.  tones.py FILE [FMIN]
import sys, numpy as np, soundfile as sf
from scipy.ndimage import median_filter
x, sr = sf.read(sys.argv[1], always_2d=True); m = x.mean(1); fmin = float(sys.argv[2]) if len(sys.argv) > 2 else 2000; N = 4096; hop = 1024; w = np.hanning(N)
S = np.array([np.abs(np.fft.rfft(m[i:i+N]*w)) for i in range(0, len(m)-N, hop)]); L = 20*np.log10(S/w.sum()*2+1e-9); f = np.fft.rfftfreq(N, 1/sr); bg = median_filter(L, (1, 61)); P = L-bg; P[:, f < fmin] = 0; P[L < -75] = 0
hit = P > 14; keep = []
for k in np.where(hit.any(0))[0]:
    r = np.diff(np.concatenate([[0], hit[:, k].astype(int), [0]])); a = np.where(r == 1)[0]; b = np.where(r == -1)[0]
    for i, j in zip(a, b):
        if j-i >= 4: keep.append((P[i:j, k].mean(), f[k], i*hop/sr, (j-i)*hop/sr, L[i:j, k].max()))
keep.sort(reverse=True)
for p, q, t, d, l in keep[:int(sys.argv[3]) if len(sys.argv) > 3 else 25]: print(f"{q:7.0f} Hz at {t:6.2f} s for {d:4.2f} s, {p:4.1f} dB over its surroundings, {l:5.1f} dBFS")
