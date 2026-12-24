#!/usr/bin/env python3
"""Close-up of sounds, one row per file: waveform, spectrogram, spectrum.   look.py OUT.png [--t A B] [--fmax HZ] [--win SAMPLES] [--range DB] [--lin] FILE...
Times are seconds in the file; --grid draws sixteenths."""
import argparse, numpy as np, soundfile as sf, matplotlib
matplotlib.use("Agg"); import matplotlib.pyplot as plt
a = argparse.ArgumentParser(); a.add_argument("out"); a.add_argument("files", nargs="+"); a.add_argument("--t", nargs=2, type=float); a.add_argument("--fmax", type=float, default=20000)
a.add_argument("--fmin", type=float, default=25); a.add_argument("--win", type=int, default=2048); a.add_argument("--range", type=float, default=80); a.add_argument("--lin", action="store_true"); a.add_argument("--grid", action="store_true"); a = a.parse_args()
n = len(a.files); fig, ax = plt.subplots(n, 3, figsize=(24, max(4.2 * n, 7)), dpi=75, squeeze=False, width_ratios=[4, 9, 3.2]); fig.patch.set_facecolor("#191919")
for k, f in enumerate(a.files):
    x, sr = sf.read(f, always_2d=True); t0 = 0
    if a.t: t0 = a.t[0]; x = x[int(t0 * sr):int(a.t[1] * sr)]
    m = x.mean(1); T = len(m) / sr; N = a.win; Z = max(N, 8192); hop = max(len(m) // 1400, 8); w = np.hanning(N); p = np.pad(m, (N // 2, N))
    S = np.array([np.fft.rfft(p[i:i + N] * w, Z) for i in range(0, len(m), hop)]); fr = np.fft.rfftfreq(Z, 1 / sr); L = 20 * np.log10(np.abs(S) / w.sum() * 2 + 1e-9)
    A, B, C = ax[k]; g = np.arange(len(m)) / sr + t0; A.plot(g, x[:, 0], lw=.5, color="#5aa9f5"); A.plot(g, x[:, -1], lw=.5, color="#f58a5a", alpha=.6); A.set_ylim(-1, 1); A.set_xlim(t0, t0 + T); A.set_title(f"{f.split('/')[-1]}  peak {np.abs(x).max():.2f}  rms {20*np.log10(np.sqrt((x**2).mean())+1e-9):.1f} dB", color="w", fontsize=10)
    e = np.linspace(a.fmin if a.lin else np.log(a.fmin), a.fmax if a.lin else np.log(a.fmax), 500); q = e if a.lin else np.exp(e); idx = np.clip(np.searchsorted(fr, q), 0, len(fr) - 1); im = L[:, idx].T; top = np.percentile(im, 99.9)
    B.imshow(im, origin="lower", aspect="auto", cmap="magma", vmin=top - a.range, vmax=top, extent=(t0, t0 + T, 0, 500))
    tk = np.arange(0, a.fmax + 1, a.fmax / 10) if a.lin else np.array([v for v in (30, 50, 87, 175, 300, 500, 1000, 2000, 3000, 5000, 10000, 16000) if a.fmin <= v <= a.fmax]); B.set_yticks(np.interp(tk if a.lin else np.log(tk), e, np.arange(500)), [f"{v:.0f}" for v in tk])
    if a.grid:
        for v in np.arange(0, T, 5129 / 48000): B.axvline(t0 + v, color="w", alpha=.25, lw=.7); A.axvline(t0 + v, color="w", alpha=.2, lw=.5)
    P = np.abs(np.fft.rfft(m * np.hanning(len(m)))) ** 2; ff = np.fft.rfftfreq(len(m), 1 / sr); ed = np.geomspace(a.fmin, 20000, 160); c = np.array([P[(ff >= u) & (ff < v)].sum() for u, v in zip(ed[:-1], ed[1:])]) + 1e-12; d = 10 * np.log10(c / c.max()); C.semilogx(np.sqrt(ed[1:] * ed[:-1]), d, color="#5aa9f5", lw=1); C.set_ylim(-60, 3); C.set_xlim(a.fmin, 20000); C.grid(color="#444", which="both", lw=.4)
    for z in (A, B, C): z.set_facecolor("#191919"); z.tick_params(colors="#bbb", labelsize=8)
fig.tight_layout(); fig.savefig(a.out, facecolor="#191919")
