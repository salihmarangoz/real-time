# Measures a room: octave bands and how long they ring (48 kHz; x: channels, samples). For synth.py and check.py
import numpy as np, scipy.fft as sf
SR = 48000; F = [63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000]

def bands(x):                                                   # octave bands, smooth edges, no phase shift; a second of silence on both sides, half of it is returned in front
    n = x.shape[-1] + 2 * SR; X = sf.rfft(np.pad(x, ((0, 0), (SR, SR))), workers=8); lf = np.log2(np.maximum(sf.rfftfreq(n, 1 / SR), 1)); return [sf.irfft(X * np.cos(np.pi / 2 * np.clip((np.abs(lf - np.log2(c)) - .4) / .2, 0, 1)), n, workers=8)[:, SR // 2:-SR] for c in F]
def curve(y): s = np.cumsum((y ** 2).sum(0)[::-1])[::-1]; return 10 * np.log10(s / s[0] + 1e-30)      # energy still to come, dB
def fit(d, hi=-5, lo=-35): i = np.flatnonzero((d < hi) & (d > lo)); return -60 / np.polyfit(i / SR, d[i], 1)[0] if len(i) > 50 else float('nan')
def t60s(x): return np.array([fit(curve(y)) for y in bands(x)])
