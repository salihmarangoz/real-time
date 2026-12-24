# Raw data of the tracer (out/acoustics) -> impulse responses: assets/acoustics/*.wav, 48 kHz, 32 bit float, stereo, and index.json.
# above 220 Hz: exact early reflections, each at its own time with its own colour, plus the grains of all other sound paths; below: the wave equation
import json, os, sys, numpy as np, scipy.fft as sf, soundfile
from scipy.interpolate import PchipInterpolator; from hall import t60s

D, OUT = (sys.argv + ['out/acoustics', 'assets/acoustics'][len(sys.argv) - 1:])[1:3]
M = json.load(open(D + '/meta.json')); SR = 48000; C = M['c']; F = np.array(M['freq']); NB = len(F); N = 720000; f = np.arange(N // 2 + 1) * SR / N; W = 8
GUARD = 16                                                      # samples in front of the first arrival, room for the interpolation of fractions of a sample
CROSS, LEN, FADE = 220., 12.6, 1.4                              # Hz; seconds; the last FADE seconds go to zero
PATH = np.dtype([('d', '<f4', 3), ('len', '<f4'), ('det', '<f4'), ('rough', '<f4'), ('src', '<u4'), ('solid', '<u4'), ('water', '<u4'), ('brick', '<u4'), ('caustics', '<u4'), ('miss', '<f4')])

def air(f, T=288.15, rh=90.):                                   # ISO 9613-1, energy, 1/m
    r = T / 293.15; h = rh * 10 ** (-6.8346 * (273.16 / T) ** 1.261 + 4.6151); o = 24 + 4.04e4 * h * (.02 + h) / (.391 + h); n = r ** -.5 * (9 + 280 * h * np.exp(-4.170 * (r ** (-1 / 3) - 1)))
    return 2 * f * f * (1.84e-11 * r ** .5 + r ** -2.5 * (.01275 * np.exp(-2239.1 / T) / (o + f * f / o) + .1068 * np.exp(-3352 / T) / (n + f * f / n)))
def loginterp(y, x): return np.interp(np.log(np.maximum(x, 1.)), np.log(F), y)
def ramp(f, fc, octaves): return np.clip(np.log2(np.maximum(f, 1e-3) / fc) / octaves + .5, 0, 1)     # 0..1 across fc
# decay of the pressure in nepers per second: the walls' part changes smoothly between the octaves, the air's part is known at every frequency
walls = None
def decays(T): global walls; walls = PchipInterpolator(np.log(F), 6.9078 / np.array(T) - air(F) * C / 2)
def rate(x): x = np.asarray(x, float); return walls(np.log(np.clip(x, F[0], F[-1]))) + air(x) * C / 2

# ---- exact reflections
def early(p, L, gain):
    n = 4096; q = np.arange(n // 2 + 1) * SR / n; k = 2 * np.pi * q / C; out = np.zeros((2, int((M['spec_time'] + .1) * SR) + n)); br, st, wa = (loginterp(M[x], q) for x in ('brick', 'marble', 'water')); s0 = M['scatter']; a = air(q); lam = np.maximum(C / np.maximum(q, 20.), .25)
    for i in range(0, len(p), 512):
        c = p[i:i + 512]; nb, ns, nw = c['brick'][:, None], (c['solid'] - c['brick'])[:, None], c['water'][:, None]; ln, det = c['len'][:, None].astype(float), np.abs(c['det'])[:, None].astype(float)
        det = np.where(det < ln * ln, np.minimum(ln * ln, np.hypot(det, lam * ln ** 3 / 36)), det)       # a vault 3 m wide can't focus long waves to a point, and rough bricks no short ones
        lg = .5 * (nb * np.log((1 - br) * (1 - s0[0])) + ns * np.log((1 - st) * (1 - s0[2])) + nw * np.log(1 - wa) - 4 * k * k * c['rough'][:, None] - a * ln - np.log(det))
        lg += np.log(np.cos(np.pi / 2 * np.clip((q - 19000) / 5000, 0, .999)))                          # towards 24 kHz
        cp = sf.irfft(np.maximum(lg, lg.max(1, keepdims=True) - 12), axis=1, workers=W); cp[:, 1:n // 2] *= 2; cp[:, n // 2 + 1:] = 0; H = np.exp(sf.rfft(cp, axis=1, workers=W))      # minimum phase
        H *= np.exp(.5j * np.pi * (c['caustics'][:, None] % 4))                                         # behind a focus the wave has turned by a quarter
        for e in range(2):
            g = .5 + .5 * c['d'] @ L['axis'][e]; t = (c['len'] - c['d'] @ L['off'][e]) / C * SR; t0 = np.floor(t).astype(int); h = sf.irfft(H * np.exp(-2j * np.pi * q / SR * ((t - t0)[:, None] + n // 2)), axis=1, workers=W) * (g * gain)[:, None]
            for j in range(len(c)): out[e, t0[j]:t0[j] + n] += h[j]
    return out                                                  # sample n / 2 is time 0

# ---- the grains: octave noise from the tracer, cut into sixths of an octave that each get the right decay
def tail(name, g, gain):
    Y = np.zeros((2, len(f)), np.complex64); lf = np.log2(np.maximum(f, 1.))
    for b in range(NB):
        x = np.memmap('%s/grains_%s_%d.f32' % (D, name, F[b]), '<f4', 'r'); ns = len(x) // 2 // (len(M['rows']) // 2 if name == 'rows' else 1); x = np.array(x.reshape(-1, 2, ns)[g]); t = np.arange(ns) / SR; own = 6.9078 / M['t60_traced'][b]; x[:, -9600:] *= np.linspace(1, 0, 9600, dtype='f4')
        lo = np.sqrt(F[b] * F[b - 1]) if b else 1e-3; hi = np.sqrt(F[b] * F[b + 1]) if b < NB - 1 else 1e9; H = np.sin(np.pi / 2 * ramp(f, lo, .5)) * np.cos(np.pi / 2 * ramp(f, hi, .5))
        for c in np.arange(np.floor(6 * np.log2(max(lo, 15.)) - 2), 6 * np.log2(min(hi, 24000.)) + 2) / 6:
            w = np.cos(np.pi / 2 * np.clip(np.abs(lf - c) * 6, 0, 1)) ** 2 * H; i = np.flatnonzero(w)
            if len(i): i = slice(i[0], i[-1] + 1); Y[:, i] += (w[i] * gain).astype(np.float32) * sf.rfft((x * np.exp(-(rate(2 ** c) - own) * t)).astype(np.float32), N, axis=1, workers=W)[:, i]
    return Y

# ---- the wave solution as spectra on the grid f, up to 400 Hz
def waves():
    if 'wave' not in M: return None
    w = M['wave']; dt = 1 / w['rate']; sig = w['sigma']; nf = int(round(N * w['rate'] / SR)); hi = int(400 * N / SR); om = 2j * np.pi * f[1:hi]
    def spec(file, n):
        x = np.fromfile(D + '/' + file, '<f4').reshape(-1, n).T.astype(float); m = int(.5 / dt); x[:, -m:] *= np.cos(np.linspace(0, np.pi / 2, m)) ** 2; T = np.arange(x.shape[1]) * dt; u = (T - 6 * sig) / sig
        S = sf.rfft(-u / sig * np.exp(-.5 * u * u), nf)[1:hi]; return sf.rfft(x, nf, axis=1, workers=W)[:, 1:hi] * np.exp(-om * dt) / S
    a = spec('wave_drop.f32', w['probes'][0]).reshape(2, 2, 3, -1); q = om / (2 * np.pi * w['near']); card = .5 * (a[:, :, 0] + C * (a[:, :, 1] - a[:, :, 2]) / (2 * w['dx']) / om * q * q / (q * q + 2 ** .5 * q + 1))
    r = np.stack([spec('wave_ear%d.f32' % e, w['probes'][1]) for e in (0, 1)]); return {'far': card[0], 'close': card[1], 'far2': r[:, 0], 'rows': (r[:, 1::2] + r[:, 2::2]) / 2 ** .5}
def low(X, first):                                              # the wave solution of one source: right the decay in slices of 3 Hz, so that no single mode hums on; then the crossover
    sr = 1200; n = N * sr // SR; q = f[:n // 2 + 1]; t = np.arange(n) / sr; Y = np.zeros((2, len(q)), complex); Y[:, 1:X.shape[1] + 1] = X; out = np.zeros((2, n)); ts = []
    for c in np.arange(15., 420., 3.):
        z = sf.irfft(Y * np.cos(np.pi / 2 * np.clip(np.abs(q - c) / 3, 0, 1)) ** 2, axis=1); a = np.arange(int((first + .3) * sr), int((first + .7 * 6.9078 / rate(c)) * sr), sr // 2); e = [10 * np.log10((z[:, k:k + sr // 2] ** 2).sum()) for k in a]
        r = -np.polyfit(a / sr, e, 1)[0] / 8.6859; ts.append(6.9078 / r); out += z * np.exp(np.clip(r - rate(c), -9, .1) * t)
    k = np.sin(np.pi / 2 * np.clip((t - first - .025) / .05, 0, 1)) ** 2; u = np.pi / 2 * ramp(q, CROSS, .6); Z = np.zeros((2, len(f)), complex); Z[:, :len(q)] = sf.rfft(out * (1 - k), axis=1) * np.cos(u) ** 2 + sf.rfft(out * k, axis=1) * np.cos(u); return Z, np.array(ts)      # early sound is the same in waves and rays and adds up as pressure, late sound as energy

def make(name, g, L, wv, gain):
    p = np.fromfile('%s/paths_%s.bin' % (D, name), PATH); p = p[(p['src'] >> 1) // (2 if name == 'rows' else 1) == g]; first = min((p['len'] - p['d'] @ L['off'][e]).min() for e in (0, 1)) / C; direct = bool((p['solid'] == 0).any())
    e = early(p, L, gain); E = sf.rfft(np.pad(e, ((0, 0), (0, N - e.shape[1]))), axis=1, workers=W) * np.exp(2j * np.pi * f / SR * 2048); T = tail(name, g, gain); u = ramp(f, CROSS, .6); ts = None
    if wv is None: Y = E + T
    else: X, ts = low(wv, first); Y = E * np.sin(np.pi / 2 * u) ** 2 + T * np.sin(np.pi / 2 * u) + X
    y = sf.irfft(Y * np.cos(np.pi / 2 * np.clip((f - 20500) / 3500, 0, 1)), axis=1, workers=W)
    a = int(np.floor(first * SR)) - GUARD; y = np.roll(y, -a, 1)[:, :int(LEN * SR)]; m = GUARD - 4; y[:, :m] *= np.sin(np.linspace(0, np.pi / 2, m)) ** 2; m = int(FADE * SR); y[:, -m:] *= np.cos(np.linspace(0, np.pi / 2, m)) ** 2
    s = 1j * f / 22.; y = sf.irfft(sf.rfft(y, N, axis=1, workers=W) * s ** 4 / (s ** 4 + 2.6131 * s ** 3 + 3.4142 * s * s + 2.6131 * s + 1), axis=1, workers=W)[:, :y.shape[1]]      # nothing below 22 Hz (Butterworth, 4th order); after the cut, so that no DC is left
    return y, {'delay_ms': round(first * 1000, 3), 'direct': direct, 'source': [r['p'] for r in M['rows'] if r['group'] == g] if name == 'rows' else [M['drop']], 'listener': L['c'], 'look': L['look'], 'paths': len(p), 'wave_t60': None if ts is None else np.percentile(ts[10:68], [5, 50, 95]).round(1).tolist()}

if __name__ == '__main__':
    for L in M['listeners']: L['axis'] = np.array(L['axis']).reshape(2, 3); L['off'] = np.array(L['off']).reshape(2, 3)
    os.makedirs(OUT, exist_ok=True); w = waves(); far, close = M['listeners']; idx = {}; G = len(M['rows']) // 2; files = {}
    T = np.array(M['t60'])
    for _ in range(3): decays(T); y, _i = make('far', 0, far, w and w['far'], 1.); got = t60s(y); T = T * np.array(M['t60']) / got      # what an octave band shows is what counts
    print('T60 at the far listener', got.round(2)); files['drop_far'] = y, _i; files['drop_close'] = make('close', 0, close, w and w['close'], 1.)
    for g in range(G) if '--norows' not in sys.argv else []: files['row_%s%02d' % ('ew'[g // (G // 2)], g % (G // 2) + 1)] = make('rows', g, far, w and w['rows'][:, g], 2 ** .5); print(g, end=' ', flush=True)       # 2: stone behind the source, 1 / sqrt 2: two columns
    mid = lambda y: float((np.abs(sf.rfft(y, axis=1, workers=W)[:, slice(*(np.array([250, 4000]) * y.shape[1] // SR))]) ** 2).mean()) ** .5
    for k, (y, i) in files.items():
        s = 1 / mid(y); y = (y * s).astype(np.float32); soundfile.write('%s/%s.wav' % (OUT, k), y.T, SR, 'FLOAT'); i.update(gain_db=round(20 * np.log10(s), 2), peak=round(float(np.abs(y).max()), 4), onset=GUARD); idx[k] = i
    json.dump({'about': 'Each file has unit energy between 250 and 4000 Hz. gain_db: what was added to the physical level (0 dB = the pressure the source makes in the open at 1 m); delay_ms: travel time that was cut off; onset: sample of the first arrival; source, listener, look: metres in the demo\'s coordinates', 'bay_m': M['pitch'], 'files': idx}, open(OUT + '/index.json', 'w'), indent=1); print('\n%d files in %s' % (len(files), OUT))
