// Offline DSP: stereo buffers, filters, FFT, oversampling, the generator (ring), clouds, files. Header only.
// Buffers are 48 kHz floats. Everything nonlinear runs at 8x (384 kHz) and returns through one linear-phase filter.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

constexpr int SR = 48000, S16 = 5129, OS = 8;                        // sample rate, samples per sixteenth, oversampling
constexpr double PI = 3.14159265358979323846, TAU = 2 * PI, SR8 = double(SR) * OS;
using V = std::vector<float>;
using cd = std::complex<double>;
inline double db(double x) { return std::pow(10., x / 20); }          // decibels -> factor
inline double todb(double x) { return 20 * std::log10(std::max(x, 1e-12)); }
inline double clamp(double x, double a, double b) { return std::min(std::max(x, a), b); }
inline double mix(double a, double b, double x) { return a + (b - a) * x; }
inline double smooth(double a, double b, double x) { x = clamp((x - a) / (b - a), 0, 1); return x * x * (3 - 2 * x); }
inline double glide(double a, double b, double x) { return a * std::pow(b / a, x); }   // from a to b along an exponential

struct St {                                                          // a stereo buffer
  V l, r; St(size_t n = 0) : l(n), r(n) {} St(const V& m) : l(m), r(m) {}
  int n() const { return int(l.size()); }
  V& operator[](int c) { return c ? r : l; } const V& operator[](int c) const { return c ? r : l; }
};
struct Rng {
  uint64_t s; Rng(uint64_t seed = 1) { s = (seed + 1) * 0x9E3779B97F4A7C15ull; for (int i = 0; i < 4; i++) next(); }
  uint64_t next() { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return s * 0x2545F4914F6CDD1Dull; }
  double u() { return double(next() >> 11) * 0x1p-53; }               // 0..1
  double b() { return 2 * u() - 1; }                                  // -1..1
  double in(double a, double c) { return a + (c - a) * u(); }
  double g() { return std::sqrt(-2 * std::log(u() + 1e-300)) * std::cos(TAU * u()); }   // normal
};
inline int threads() { static const int n = getenv("THREADS") ? std::max(1, atoi(getenv("THREADS"))) : 6; return n; }
inline thread_local bool atWork = false;                              // true inside par(): a par() in a par() runs in its own thread, so there are never more than threads()
template <class F> void par(int n, F f) {                            // f(0) .. f(n-1), side by side
  if (atWork || threads() == 1 || n < 2) { for (int i = 0; i < n; i++) f(i); return; }
  std::atomic<int> next{0}; std::vector<std::thread> t;
  for (int k = 0; k < std::min(n, threads()); k++) t.emplace_back([&] { atWork = true; for (int i; (i = next++) < n;) f(i); });
  for (auto& x : t) x.join();
}

// ---- buffers
inline void add(V& to, const V& x, long at, double g = 1) { for (long i = std::max(0l, -at); i < long(x.size()) && i + at < long(to.size()); i++) to[i + at] += float(x[i] * g); }
inline void add(St& to, const St& x, long at, double g = 1, double pan = 0) {   // pan -1..1, constant power, 0 leaves both as they are
  add(to.l, x.l, at, g * std::cos((pan + 1) * PI / 4) * std::sqrt(2.)); add(to.r, x.r, at, g * std::sin((pan + 1) * PI / 4) * std::sqrt(2.)); }
inline void scale(V& x, double g) { for (auto& a : x) a = float(a * g); }
inline void scale(St& x, double g) { scale(x.l, g); scale(x.r, g); }
inline void mul(V& x, const V& g) { for (size_t i = 0; i < x.size(); i++) x[i] *= g[i]; }
inline void mul(St& x, const V& g) { mul(x.l, g); mul(x.r, g); }
inline double peak(const V& x) { double p = 0; for (float a : x) p = std::max(p, double(std::abs(a))); return p; }
inline double peak(const St& x) { return std::max(peak(x.l), peak(x.r)); }
template <class B> B norm(B x, double to = 1) { scale(x, to / std::max(peak(x), 1e-9)); return x; }
inline double rms(const V& x) { double e = 0; for (float a : x) e += double(a) * a; return std::sqrt(e / std::max<size_t>(x.size(), 1)); }
inline void fadeEnd(V& x, double ms) { int n = std::min(int(ms * SR / 1000), int(x.size())), N = int(x.size()); for (int i = 0; i < n; i++) x[N - 1 - i] *= float(.5 - .5 * std::cos(PI * i / n)); }
inline void fadeEnd(St& x, double ms) { fadeEnd(x.l, ms); fadeEnd(x.r, ms); }
template <class F> void width(St& x, F w) {                          // w(i): 0 mono, 1 as it is
  for (int i = 0; i < x.n(); i++) { float m = (x.l[i] + x.r[i]) * .5f, s = (x.l[i] - x.r[i]) * .5f * float(w(i)); x.l[i] = m + s; x.r[i] = m - s; } }

// ---- filters
struct Bq {                                                          // biquad, transposed direct form II
  double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
  double operator()(double x) { double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
  static Bq of(double b0, double b1, double b2, double a0, double a1, double a2) { Bq q; q.b0 = b0 / a0; q.b1 = b1 / a0; q.b2 = b2 / a0; q.a1 = a1 / a0; q.a2 = a2 / a0; return q; }
  static Bq lp(double f, double q, double sr = SR) { double w = TAU * f / sr, c = std::cos(w), a = std::sin(w) / 2 / q; return of((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + a, -2 * c, 1 - a); }
  static Bq hp(double f, double q, double sr = SR) { double w = TAU * f / sr, c = std::cos(w), a = std::sin(w) / 2 / q; return of((1 + c) / 2, -1 - c, (1 + c) / 2, 1 + a, -2 * c, 1 - a); }
  static Bq bp(double f, double q, double sr = SR) { double w = TAU * f / sr, c = std::cos(w), a = std::sin(w) / 2 / q; return of(a, 0, -a, 1 + a, -2 * c, 1 - a); }
  static Bq bell(double f, double q, double gdb, double sr = SR) { double A = std::sqrt(db(gdb)), w = TAU * f / sr, c = std::cos(w), a = std::sin(w) / 2 / q; return of(1 + a * A, -2 * c, 1 - a * A, 1 + a / A, -2 * c, 1 - a / A); }
  static Bq shelf(double f, double gdb, bool high, double sr = SR) {
    double A = std::sqrt(db(gdb)), w = TAU * f / sr, c = std::cos(w), a = std::sin(w) / 2 * std::sqrt(2.), k = 2 * std::sqrt(A) * a, s = high ? 1 : -1;
    return of(A * ((A + 1) + s * (A - 1) * c + k), -2 * s * A * ((A - 1) + s * (A + 1) * c), A * ((A + 1) + s * (A - 1) * c - k),
              (A + 1) - s * (A - 1) * c + k, 2 * s * ((A - 1) - s * (A + 1) * c), (A + 1) - s * (A - 1) * c - k); }
};
struct Lr4 { Bq a, b; Lr4(double f, bool high, double sr = SR) { a = high ? Bq::hp(f, .70710678, sr) : Bq::lp(f, .70710678, sr); b = a; } double operator()(double x) { return b(a(x)); } };  // 24 dB/oct; low + high = allpass
struct Svf {                                                         // state variable filter that may be moved at audio rate
  double s1 = 0, s2 = 0, g = 0, k = 1, lp = 0, bp = 0, hp = 0;
  void set(double f, double q, double sr = SR) { g = std::tan(PI * std::min(f, sr * .49) / sr); k = 1 / q; }
  void operator()(double x) { hp = (x - (g + k) * s1 - s2) / (1 + g * (g + k)); double v = g * hp; bp = v + s1; s1 = bp + v; v = g * bp; lp = v + s2; s2 = lp + v; }
};
struct One { double z = 0, a = 1; void set(double f, double sr = SR) { a = 1 - std::exp(-TAU * f / sr); } double operator()(double x) { return z += a * (x - z); } };   // one-pole lowpass
struct Env { double z = 0, up, dn; Env(double msUp, double msDn, double sr = SR) : up(1 - std::exp(-1000 / msUp / sr)), dn(1 - std::exp(-1000 / msDn / sr)) {} double operator()(double x) { return z += (x > z ? up : dn) * (x - z); } };
template <class Q> void run(V& x, Q q) { for (auto& a : x) a = float(q(a)); }
template <class Q> void run(St& x, Q q) { run(x.l, q); run(x.r, q); }

// ---- FFT, zero-phase equaliser, convolution
struct Fft {
  int n; std::vector<cd> w; std::vector<int> rev;
  explicit Fft(int n) : n(n), w(n / 2), rev(n) { for (int i = 0; i < n / 2; i++) w[i] = std::polar(1., -TAU * i / n); int b = __builtin_ctz(n); for (int i = 0; i < n; i++) { int r = 0; for (int k = 0; k < b; k++) r |= (i >> k & 1) << (b - 1 - k); rev[i] = r; } }
  static const Fft& of(int n) { static std::mutex m; static std::map<int, std::unique_ptr<Fft>> c; std::lock_guard<std::mutex> g(m); auto& p = c[n]; if (!p) p = std::make_unique<Fft>(n); return *p; }
  void operator()(std::vector<cd>& a, bool inv = false) const {
    for (int i = 0; i < n; i++) if (i < rev[i]) std::swap(a[i], a[rev[i]]);
    for (int h = 1; h < n; h *= 2) { int s = n / 2 / h; for (int i = 0; i < n; i += 2 * h) for (int k = 0; k < h; k++) {
      double wr = w[k * s].real(), wi = inv ? -w[k * s].imag() : w[k * s].imag(), br = a[i + k + h].real(), bi = a[i + k + h].imag(); cd t(br * wr - bi * wi, br * wi + bi * wr); a[i + k + h] = a[i + k] - t; a[i + k] += t; } }
    if (inv) for (auto& x : a) x /= n; }
};
inline int pow2(long n) { int p = 1; while (p < n) p *= 2; return p; }
template <class G> void eq(St& x, G gain) {                          // zero-phase: gain(Hz) -> factor
  int N = pow2(x.n() + SR / 2); auto& F = Fft::of(N); std::vector<cd> a(N); for (int i = 0; i < x.n(); i++) a[i] = cd(x.l[i], x.r[i]);
  F(a); for (int k = 0; k <= N / 2; k++) { double g = gain(double(k) * SR / N); a[k] *= g; if (k && k < N / 2) a[N - k] *= g; } F(a, true);
  for (int i = 0; i < x.n(); i++) { x.l[i] = float(a[i].real()); x.r[i] = float(a[i].imag()); } }
template <class G> void eq(V& x, G gain) { St s(x); eq(s, gain); x = s.l; }
inline double hpGain(double f, double fc, double order) { return 1 / std::sqrt(1 + std::pow(fc / std::max(f, 1e-3), 2 * order)); }     // order 2 = 12 dB/oct
inline double lpGain(double f, double fc, double order) { return 1 / std::sqrt(1 + std::pow(f / fc, 2 * order)); }
inline V convolve(const V& x, const V& h, int nOut) {
  int B = pow2(std::max<long>(h.size(), 4096)), N = 2 * B; auto& F = Fft::of(N); std::vector<cd> H(N), a(N); V y(nOut); for (size_t i = 0; i < h.size(); i++) H[i] = h[i]; F(H);
  for (long p = 0; p < long(x.size()); p += 2 * B) {                   // two blocks per transform: real and imaginary part
    std::fill(a.begin(), a.end(), 0.); bool any = false; for (int i = 0; i < B; i++) { double u = p + i < long(x.size()) ? x[p + i] : 0, v = p + B + i < long(x.size()) ? x[p + B + i] : 0; a[i] = cd(u, v); any |= u || v; }
    if (!any) continue;
    F(a); for (int i = 0; i < N; i++) a[i] *= H[i]; F(a, true);
    for (int i = 0; i < N; i++) { if (p + i < nOut) y[p + i] += float(a[i].real()); if (p + B + i < nOut) y[p + B + i] += float(a[i].imag()); } }
  return y; }
inline St convolve(const St& x, const St& h, int nOut = 0) { St y; int n = nOut ? nOut : x.n(); par(2, [&](int c) { y[c] = convolve(x[c], h[c], n); }); return y; }

// ---- 8x oversampling: 385-tap Kaiser sinc, flat to 18.6 kHz, -90 dB from 24.3 kHz, no delay
inline const V& fir8() { static const V h = [] { const int H = 192; V c(2 * H + 1); double s = 0; auto I0 = [](double x) { double r = 1, t = 1; for (int k = 1; k < 40; k++) { t *= x / 2 / k * (x / 2 / k); r += t; } return r; };
    for (int i = -H; i <= H; i++) { double f = 21500 / SR8, x = TAU * f * i, w = I0(9 * std::sqrt(std::max(0., 1 - double(i) * i / H / H))) / I0(9); double v = (i ? std::sin(x) / (PI * i) : 2 * f) * w; c[i + H] = float(v); s += v; }
    for (auto& v : c) v = float(v / s); return c; }(); return h; }
inline V down8(const V& x) { const V& h = fir8(); const int H = 192, n = int(x.size() / OS); V y(n), p(x.size() + 2 * H + 8); std::copy(x.begin(), x.end(), p.begin() + H);
  for (int i = 0; i < n; i++) { const float* a = &p[size_t(i) * OS]; float s = 0; for (int k = 0; k <= 2 * H; k++) s += h[k] * a[k]; y[i] = s; } return y; }
inline V up8(const V& x) { const V& h = fir8(); const int H = 192, n = int(x.size()); V y(size_t(n) * OS), p(n + 2 * H / OS + 4); const int P = H / OS; std::copy(x.begin(), x.end(), p.begin() + P + 1);
  float c[OS][2 * P + 2] = {}; for (int j = 0; j < OS; j++) for (int k = -P; k <= P + 1; k++) { int t = j - k * OS + H; c[j][k + P] = t >= 0 && t <= 2 * H ? h[t] * OS : 0; }
  for (int i = 0; i < n; i++) for (int j = 0; j < OS; j++) { const float* a = &p[i + 1]; float s = 0; for (int k = 0; k < 2 * P + 2; k++) s += c[j][k] * a[k]; y[size_t(i) * OS + j] = s; } return y; }
template <class F> void at8(V& x, F f) { V y = up8(x); for (auto& a : y) a = float(f(a)); x = down8(y); }          // a memoryless curve, oversampled

// ---- the generator: one damped ring. A bubble, a formant of a throat, a mode of a stone, a partial of a bell
struct Ring { double f, tau, a, ph = 0, att = 2e-4, bend = 0, bt = .02; };     // Hz, s, level, phase, rise s, pitch bend (fraction, decays with bt)
inline void ring(float* out, long n, double t0, const Ring& r, double g = 1, double sr = SR) {   // t0 in samples, may be fractional
  if (r.f <= 0 || r.f > sr * .48) return; long i = long(std::ceil(std::max(t0, 0.))); double x = (i - t0) / sr;
  double w = TAU * r.f, a = g * r.a, d1 = 1 / r.tau, d2 = d1 + 1 / r.att; long e = std::min(n, i + long(r.tau * 7.5 * sr));
  if (r.bend) { for (; i < e; i++) { x = (i - t0) / sr; double p = w * (x + r.bend * r.bt * (1 - std::exp(-x / r.bt))) + r.ph; out[i] += float(a * std::sin(p) * (std::exp(-x * d1) - std::exp(-x * d2))); } return; }
  cd p = std::polar(a, w * x + r.ph), c1 = std::polar(std::exp(-d1 / sr), w / sr), c2 = std::polar(std::exp(-d2 / sr), w / sr), z1 = p * std::exp(-x * d1), z2 = p * std::exp(-x * d2);
  double r1 = z1.real(), i1 = z1.imag(), r2 = z2.real(), i2 = z2.imag(), a1 = c1.real(), b1 = c1.imag(), a2 = c2.real(), b2 = c2.imag(); long m = std::min(e, i + long(r.att * 14 * sr) + 1);
  for (; i < m; i++) { out[i] += float(i1 - i2); double t = r1 * a1 - i1 * b1; i1 = r1 * b1 + i1 * a1; r1 = t; t = r2 * a2 - i2 * b2; i2 = r2 * b2 + i2 * a2; r2 = t; }
  for (; i < e; i++) { out[i] += float(i1); double t = r1 * a1 - i1 * b1; i1 = r1 * b1 + i1 * a1; r1 = t; } }

// ---- sound from a picture: mag(Hz, s) -> level per bin at random phases, long Hann windows. Both sides share their phases below `mono` Hz
template <class M> St cloud(double seconds, M mag, uint64_t seed, int N = 32768, double mono = 180) {
  int n = int(seconds * SR), hop = N / 4; St y(n + N); auto& F = Fft::of(N); std::vector<double> w(N); for (int i = 0; i < N; i++) w[i] = .5 - .5 * std::cos(TAU * i / N);
  int K = (n + N) / hop; std::vector<St> part(K); par(K, [&](int j) { Rng r(seed * 7919 + j); std::vector<cd> L(N), R(N); double t = (j * hop - N * .5) / SR;   // centre of this window
    for (int k = 1; k < N / 2; k++) { double f = double(k) * SR / N, m = mag(f, std::max(t, 0.)), a = r.u() * TAU, b = r.u() * TAU; if (f < mono) b = a; if (m <= 0) continue; L[k] = std::polar(m, a); R[k] = std::polar(m, b); L[N - k] = std::conj(L[k]); R[N - k] = std::conj(R[k]); }
    F(L, true); F(R, true); part[j] = St(N); for (int i = 0; i < N; i++) { part[j].l[i] = float(L[i].real() * w[i] * std::sqrt(N)); part[j].r[i] = float(R[i].real() * w[i] * std::sqrt(N)); } });
  for (int j = 0; j < K; j++) add(y, part[j], long(j) * hop - N, 1); y.l.resize(n); y.r.resize(n); return y; }

// ---- files
inline void save(const std::string& path, const St& x, bool f32 = false) {   // 24 bit stereo, or 32 bit float (stems, which may pass 1)
  FILE* f = fopen(path.c_str(), "wb"); if (!f) { perror(path.c_str()); exit(1); } const int by = f32 ? 4 : 3; uint32_t d = uint32_t(x.n()) * 2 * by;
  auto u4 = [&](uint32_t v) { fwrite(&v, 4, 1, f); }; auto u2 = [&](uint16_t v) { fwrite(&v, 2, 1, f); };
  fwrite("RIFF", 4, 1, f); u4(36 + d); fwrite("WAVEfmt ", 8, 1, f); u4(16); u2(f32 ? 3 : 1); u2(2); u4(SR); u4(SR * 2 * by); u2(2 * by); u2(8 * by); fwrite("data", 4, 1, f); u4(d);
  std::vector<uint8_t> b(d); uint8_t* o = b.data(); for (int i = 0; i < x.n(); i++) for (int c = 0; c < 2; c++) { if (f32) { float v = x[c][i]; memcpy(o, &v, 4); o += 4; } else { int q = int(std::lrint(clamp(x[c][i], -1, 1) * 8388607)); for (int k = 0; k < 3; k++) *o++ = uint8_t(q >> (8 * k)); } }
  fwrite(b.data(), 1, d, f); fclose(f); }
inline St load(const std::string& path) {                             // stereo, 32 bit float: the hall's impulse responses
  FILE* f = fopen(path.c_str(), "rb"); if (!f) { perror(path.c_str()); exit(1); } std::vector<uint8_t> b; { uint8_t t[65536]; size_t n; while ((n = fread(t, 1, sizeof t, f)) > 0) b.insert(b.end(), t, t + n); } fclose(f);
  size_t i = 12; while (i + 8 <= b.size() && memcmp(&b[i], "data", 4)) { uint32_t n; memcpy(&n, &b[i + 4], 4); i += 8 + n + (n & 1); } i += 8; if (i >= b.size()) { fprintf(stderr, "%s: no data\n", path.c_str()); exit(1); }
  St y((b.size() - i) / 8); for (int k = 0; k < y.n(); k++) { memcpy(&y.l[k], &b[i + size_t(k) * 8], 4); memcpy(&y.r[k], &b[i + size_t(k) * 8 + 4], 4); } return y; }
