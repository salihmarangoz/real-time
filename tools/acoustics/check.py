# Measures the finished impulse responses and draws them: python3 check.py [DIR with the .wav and index.json] [raw data]; pictures go to DIR/check/
import json, os, sys, numpy as np, scipy.fft as sf, soundfile, matplotlib; matplotlib.use('Agg'); import matplotlib.pyplot as plt
from scipy.special import erfc; from hall import bands, curve, fit
D = sys.argv[1] if len(sys.argv) > 1 else 'assets/acoustics'; I = json.load(open(D + '/index.json')); SR = 48000; C = 341.; B = I['bay_m']; F = [63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000]; WANT = [None, 11, 10, 8, 6.5, 4.5, 2.5, 1.2, None]; os.makedirs(D + '/check', exist_ok=True)
def density(x, w=960): k = np.hanning(2 * w + 1); k /= k.sum(); c = lambda a: sf.irfft(sf.rfft(a, len(a) + 2 * w) * sf.rfft(k, len(a) + 2 * w))[w:w + len(a)]; s = np.sqrt(np.maximum(c(x * x), 1e-30)); n = np.arange(0, len(x), 240); return n / SR, np.array([np.sum(k[max(0, w - i):w + 1 + min(w, len(x) - 1 - i)] * (np.abs(x[max(0, i - w):i + w + 1]) > s[i])) for i in n]) / erfc(1 / 2 ** .5)

print('file        T60 (-5..-35 dB) at', *('%6d' % f for f in F), '  EDT 1k   D/R   peak  gain dB  corr<120  corr>1k   DC dB   before the onset')
for name, i in I['files'].items():
    x = soundfile.read('%s/%s.wav' % (D, name))[0].T; b = bands(x); t = [fit(curve(y)) for y in b]; e = (x ** 2).sum(0); on = i['onset']; k = int(.0025 * SR) + on; X = np.abs(sf.rfft(x, axis=1)) ** 2; fr = sf.rfftfreq(x.shape[1], 1 / SR)
    def corr(lo, hi): Y = sf.rfft(x, axis=1); Y[:, (fr < lo) | (fr > hi)] = 0; y = sf.irfft(Y, axis=1)[:, 4800:]; return (y[0] * y[1]).sum() / np.sqrt((y[0] ** 2).sum() * (y[1] ** 2).sum())
    print('%-12s                  ' % name, *('%6.2f' % v for v in t), '  %5.2f %5.1f %6.3f  %6.2f   %6.2f   %6.2f  %6.0f   %s' % (fit(curve(b[4]), -.1, -10), 10 * np.log10(e[:k].sum() / e[k:].sum()), np.abs(x).max(), i['gain_db'], corr(20, 120), corr(1000, 8000), 10 * np.log10(X[:, fr < 5].mean() / X[:, (fr > 100) & (fr < 1000)].mean()), '%.0f dB' % (20 * np.log10(np.abs(x[:, :on - 6]).max() / np.abs(x).max() + 1e-9))))
    if name[:4] != 'drop': continue
    fig, ax = plt.subplots(3, 2, figsize=(19, 17)); ax = ax.ravel(); T = np.arange(x.shape[1]) / SR
    for f, y in zip(F, b): d = curve(y); ax[0].plot((np.arange(len(d)) / SR - .5)[::400], d[::400], label='%g Hz' % f)
    ax[0].set(ylim=(-80, 2), xlim=(0, 12.6), title=name + ': energy still to come, dB', xlabel='s'); ax[0].grid(alpha=.3); ax[0].legend()
    m = int(.4 * SR); ax[1].plot(T[:m] * 1000, x[0, :m], lw=.5); ax[1].plot(T[:m] * 1000, x[1, :m] - .1, lw=.5); ax[1].set(title='first 400 ms, left and right', xlabel='ms after the direct sound')
    # by hand: mirror images in the flat walls and in the water; the source is S, the listener L
    S = np.array(i['source'][0]); L = np.array(i['listener']); d0 = np.linalg.norm(S - L); Xw, Zw = 14.5 * B, 6.5 * B
    img = {'east wall': S * [-1, 1, 1] + [2 * Xw, 0, 0], 'west wall': S * [-1, 1, 1] - [2 * Xw, 0, 0], 'south wall': S * [1, 1, -1] + [0, 0, 2 * Zw], 'north wall': S * [1, 1, -1] - [0, 0, 2 * Zw]}; env = np.sqrt((x ** 2).sum(0)); print('    direct sound %.4f m = %.2f ms (file: %.2f ms)' % (d0, d0 / C * 1000, i['delay_ms']))
    for w, p in img.items():
        t_ = (np.linalg.norm(np.array(p) - L) - d0) / C; j = int(round(t_ * SR)) + on; q = env[j - 60:j + 61]; r = np.sqrt((env[j - 2400:j + 2400] ** 2).mean()); print('    %-10s by hand %7.2f ms after it; strongest sample within 1.2 ms: %7.2f ms, %.1f x the rms around it' % (w, t_ * 1000, (np.argmax(q) - 60 + j - on) / SR * 1000, q.max() / r)); ax[1].axvline(t_ * 1000, color='r', lw=.6)
    for ch in (0, 1): n, dn = density(x[ch]); ax[2].plot(n[n < 2], dn[n < 2])
    ax[2].axhline(1, color='k', lw=.5); ax[2].set(title='echo density (1 = noise)', xlabel='s', ylim=(0, 1.3)); print('    echo density reaches .9 after %.0f ms' % (1000 * n[np.argmax(dn > .9)]))
    # correlation of the ears over frequency, 0.3-3 s, against theory: two cardioids at +-55 degrees, 17 cm apart, sound from everywhere
    a = int(.3 * SR); seg = 4096; w = np.hanning(seg); P = sum(np.stack([np.fft.rfft(w * x[0, s:s + seg]) * np.conj(np.fft.rfft(w * x[1, s:s + seg])), np.abs(np.fft.rfft(w * x[0, s:s + seg])) ** 2, np.abs(np.fft.rfft(w * x[1, s:s + seg])) ** 2]) for s in range(a, 3 * SR, seg // 2)); fc = np.fft.rfftfreq(seg, 1 / SR)
    u = np.random.default_rng(1).normal(size=(200000, 3)); u /= np.linalg.norm(u, axis=1)[:, None]; an = np.radians(55); g = [.5 + .5 * (u[:, 0] * np.cos(an) + s * u[:, 2] * np.sin(an)) for s in (-1, 1)]; th = [np.mean(g[0] * g[1] * np.cos(2 * np.pi * q / C * .17 * u[:, 2])) / np.mean(g[0] ** 2) for q in fc[:200]]
    ax[3].semilogx(fc[1:200], (P[0].real / np.sqrt(P[1].real * P[2].real))[1:200], label='file'); ax[3].semilogx(fc[1:200], th[1:], 'k--', label='theory, diffuse field'); ax[3].set(title='correlation of the ears', xlabel='Hz', ylim=(-1, 1)); ax[3].legend(); ax[3].grid(alpha=.3)
    for a_, (hop, seg, sec) in zip(ax[4:], ((960, 8192, 12.6), (48, 1024, .5))):
        n = int(sec * SR); y = np.pad(x[0], seg // 2)[:n + seg]; fr_ = np.stack([np.fft.rfft(y[s:s + seg] * np.hanning(seg)) for s in range(0, n, hop)]); a_.imshow(20 * np.log10(np.abs(fr_).T + 1e-9) , origin='lower', aspect='auto', extent=(0, sec, 0, SR / 2), vmin=-100, vmax=0, cmap='magma'); a_.set_yscale('symlog', linthresh=100); a_.set_ylim(20, 24000); a_.set(title='left ear, dB', xlabel='s')
    fig.tight_layout(); fig.savefig('%s/check/%s.png' % (D, name), dpi=60); plt.close(fig)

# ---- single reflections by hand (Fermat: the way is stationary) from the formulas of geometry.cpp, against the list of the tracer
def hand(raw):
    from scipy.optimize import root
    p = np.fromfile(raw + '/paths_far.bin', np.dtype([('d', '<f4', 3), ('len', '<f4'), ('x', '<f4', 2), ('src', '<u4'), ('solid', '<u4'), ('water', '<u4'), ('brick', '<u4'), ('y', '<f4', 2)])); p = p[(p['solid'] == 1) & (p['water'] == 0)]; i = I['files']['drop_far']; S = np.array(i['source'][0]); L = np.array(i['listener']); e = []; between = lambda k: range(int(np.floor(min(S[k], L[k]) / B)) - 1, int(np.ceil(max(S[k], L[k]) / B)) + 2)
    for cx in between(0):                                       # a column is an upright cylinder: shortest way round the circle, in plan
        for cz in (-.5, .5):
            c = np.array([cx + .5, cz]) * B; a = np.linspace(0, 2 * np.pi, 40001); n = np.stack([np.cos(a), np.sin(a)], 1); P = c + .4605 * n; s, l = S[[0, 2]], L[[0, 2]]; w = np.linalg.norm(P - s, axis=1) + np.linalg.norm(P - l, axis=1); w[(((s - P) * n).sum(1) < 0) | (((l - P) * n).sum(1) < 0)] = 1e9
            if w.min() < 1e8: q = P[w.argmin()] - l; t = np.hypot(w.min(), L[1] - S[1]); k = p[(p['brick'] == 0) & (np.abs(np.arctan2(p['d'][:, 2], p['d'][:, 0]) - np.arctan2(q[1], q[0])) < .01)]; m = (k['len'][np.abs(k['len'] - t).argmin()] - t) * 1000 if len(k) else np.nan; e.append(m if abs(m) < 50 else np.nan)
    print('    column reflections, traced minus by hand, mm (7.1 mm = 1 sample; nan: hidden):', *('%.1f' % v for v in e)); e = []
    def web(x, z): u, v = (abs(x), z) if abs(x) >= abs(z) else (abs(z), x); return 8 + np.sqrt(max(0, 2.37 ** 2 - v * v)) + .38 * max(0, 1 - x * x / 4) * max(0, 1 - z * z / 4) - .017
    for cx in between(0):
        for cz in between(2):
            way = lambda q: sum(np.linalg.norm(np.array([cx * B + q[0], web(*q), cz * B + q[1]]) - o) for o in (S, L)); g = lambda q: [(way([q[0] + 1e-4, q[1]]) - way([q[0] - 1e-4, q[1]])) / 2e-4, (way([q[0], q[1] + 1e-4]) - way([q[0], q[1] - 1e-4])) / 2e-4]
            for x0 in np.linspace(-1.7, 1.7, 7):
                for z0 in np.linspace(-1.7, 1.7, 7):
                    r = root(g, [x0, z0], tol=1e-10); q = r.x
                    if r.success and max(abs(q)) < 1.9 and abs(abs(q[0]) - abs(q[1])) > .02:
                        k = p[(p['brick'] == 1) & (np.linalg.norm(p['d'] - (lambda v: v / np.linalg.norm(v))(np.array([cx * B + q[0], web(*q), cz * B + q[1]]) - L), axis=1) < .02)]; t = way(q)
                        if len(k) and not any(abs(t - o[0]) < 1e-3 for o in e): e.append((t, (k['len'][np.abs(k['len'] - t).argmin()] - t) * 1000))
    print('    vault reflections, traced minus by hand:', *('%.4f m: %.1f mm,' % v for v in sorted(e)))
raw = sys.argv[2] if len(sys.argv) > 2 else 'out/acoustics'
if os.path.exists(raw + '/paths_far.bin'): hand(raw)
