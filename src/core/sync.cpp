#include "sync.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>

namespace mus {
static std::map<std::string, std::vector<Event>> ev;
struct Curve { double rate; std::vector<float> v; };
static std::map<std::string, Curve> cv;

// stand-in so that pictures can be made before there is music
static void placeholder() {
  auto put = [](const char* k, double b, float v) { ev[k].push_back({bar(b), v, 40, .3f}); };
  for (double b : {4., 6., 8., 10.}) put("boom", b, 1);
  for (int b = 12; b < 31; b++) if (b < 18 || b > 23) { put("kick", b, 1); put("snare", b + .5, .9f); if (b & 1) put("kick", b + .375, .7f); }      // 18-22: no drums
  for (int b = 32; b < 48; b++) { put("kick", b, 1); put("kick", b + .3125, .8f); put("snare", b + .5, 1); if (b % 2) put("kick", b + .8125, .7f); for (int k = 0; k < 8; k++) put("bass", b + k / 8., .6f + .3f * (k % 3 == 0)); }
  for (int b = 48; b < 64; b++) for (int k = 0; k < 4; k++) if ((b * 4 + k) % 3 == 0) put("lead", b + k / 4., .8f);
  for (int b = 64; b < 88; b++) { for (int k = 0; k < 4; k++) put("kick", b + k / 4., 1); put("strike", b, 1); if (b % 2) put("strike", b + .625, .8f); }
  for (int b = 88; b < 104; b += 2) put("strike", b, 1);
  for (double b : {106., 108.25, 112.}) put("flash", b, 1);
}

bool load(const std::string& path) {
  std::ifstream f(path); if (!f) { placeholder(); return false; }
  std::string line;
  while (std::getline(f, line)) {
    std::istringstream s(line); char k = 0; s >> k;
    if (k == 'E') { std::string tr; Event e{}; s >> tr >> e.t >> e.vel >> e.pitch >> e.dur; ev[tr].push_back(e); }
    if (k == 'C') { std::string n; size_t c; Curve q; s >> n >> q.rate >> c; q.v.resize(c); for (auto& x : q.v) f >> x; std::getline(f, line); cv[n] = q; }
  }
  for (auto& t : ev) std::stable_sort(t.second.begin(), t.second.end(), [](const Event& a, const Event& b) { return a.t < b.t; });
  return true;
}
const std::vector<Event>& events(const std::string& t) { static const std::vector<Event> none; auto i = ev.find(t); return i == ev.end() ? none : i->second; }      // read only: worlds that load side by side ask at once
float curve(const std::string& n, double t, float missing) {
  auto i = cv.find(n); if (i == cv.end() || i->second.v.empty()) return missing; auto& v = i->second.v; double u = t * i->second.rate; if (u <= 0) return v[0]; size_t k = size_t(u); if (k + 1 >= v.size()) return v.back(); return v[k] + (v[k + 1] - v[k]) * float(u - k);
}
static int lastIndex(const std::vector<Event>& v, double t) { int a = 0, b = int(v.size()); while (a < b) { int m = (a + b) / 2; if (v[m].t <= t) a = m + 1; else b = m; } return a - 1; }
float pulse(const std::string& k, double t, float d) { auto& v = events(k); float s = 0; for (int i = lastIndex(v, t); i >= 0; i--) { double q = (t - v[i].t) / d; if (q > 12) break; s += v[i].vel * float(std::exp(-q)); } return s; }
double since(const std::string& k, double t, int* index, Event* e) { auto& v = events(k); int i = lastIndex(v, t); if (index) *index = i; if (i < 0) return 1e9; if (e) *e = v[i]; return t - v[i].t; }

// Tape gestures. While the tape stands or runs back, light does the same.
double needle(double t) {
  struct G { double b, len, x, r0, r1; };                          // from b (in 16ths) for len 16ths: the tape is at x (16ths, relative to b) and runs with speed r0 .. r1
  static const std::vector<G> g = [] {
    std::vector<G> v; auto at = [](int bar, int beat) { return bar * 16. + beat * 4.; };
    v.push_back({at(11, 1), 2, 0, 0, 0}); v.push_back({at(11, 1) + 2, 10, -2, -2, -2});                      // back from where it stood, into the lamp of 10.0
    for (int i = 0; i < 4; i++) v.push_back({at(35, 3) + i, 1, double(-i), 1, 1});
    double b = at(39, 1), x = 0, len[5] = {2, 3, 2, 2, 3}, r[5] = {-1, 1, -2, 2, -1}, u = 0; for (int i = 0; i < 5; i++) { v.push_back({b + u, len[i], x - u, r[i], r[i]}); x += len[i] * r[i]; u += len[i]; }
    b = at(43, 3); v.push_back({b, 1, 0, 1, 1}); v.push_back({b + 1, 1, -1, 1, 1}); for (int i = 0; i < 4; i++) v.push_back({b + 2 + i * .5, .5, -2 - i * .5, 1, 1});
    return v; }();
  double u = t * SR / SPB * 4; for (auto& q : g) if (u >= q.b && u < q.b + q.len) { double d = u - q.b; return beat((q.b + q.x + q.r0 * d + (q.r1 - q.r0) * d * d / (2 * q.len)) / 4); }
  return t;
}
}  // namespace mus

void Groove::flash(double x, f3 c, double rise, double hold, double tail) {
  add(x, x + rise + hold + tail * 9, [&](double u) { double q = u - x; float k = q < 0 ? 0.f : q < rise ? float(q / rise) : q < rise + hold ? 1.f : float(std::exp(-(q - rise - hold) / tail)); return c * k; });
}
void Groove::bad(double x) { static int n; if (n++ < 5) fprintf(stderr, "groove: not a number at bar %.4f\n", mus::bars(x)); }
void Groove::done() {
  S.assign(e.size() * 3 + 3, 0); double r = 0, g = 0, b = 0;
  for (size_t i = 0; i < e.size(); i++) { r += e[i].x * dx; g += e[i].y * dx; b += e[i].z * dx; S[i * 3 + 3] = r; S[i * 3 + 4] = g; S[i * 3 + 5] = b; }
}
void Groove::integral(double x, double o[3]) const {
  double u = std::min(std::max((x - x0) / dx, 0.), double(e.size())); size_t k = std::min(size_t(u), e.size() - 1); double f = u - k; for (int c = 0; c < 3; c++) o[c] = S[k * 3 + c] + (S[k * 3 + 3 + c] - S[k * 3 + c]) * f;
}
f3 Groove::mean(double a, double b) const { double p[3], q[3]; integral(a, p); integral(b, q); double k = 1 / std::max(1e-9, b - a); return {float((q[0] - p[0]) * k), float((q[1] - p[1]) * k), float((q[2] - p[2]) * k)}; }

void Wave::init() { img = gpu::image2(N, 1, VK_FORMAT_R32G32B32A32_SFLOAT); up = gpu::buffer(16ull * N * 2, gpu::UPLOAD); }
void Wave::update(VkCommandBuffer c, int slot, const Groove& g, double x, double motion, double rate, float rng) {
  range = rng; std::vector<f4> v(N); double df = range / double(N - 1) / rate, m = std::max(std::abs(motion), 1e-5), q[3];
  // F(f) = rate * mean over the shutter of [I(x + s) - I(x + s - f / rate)]
  const int K = 6; double a[K][3]; for (int k = 0; k < K; k++) g.integral(x + ((k + .5) / K - .5) * m, a[k]);
  double mo = 0, last = 0;                                          // alpha: the first moment, integral of f times the luminance, which tells where between two distances the light is
  for (int i = 0; i < N; i++) { double s[3] = {0, 0, 0}; for (int k = 0; k < K; k++) { g.integral(x + ((k + .5) / K - .5) * m - i * df, q); for (int j = 0; j < 3; j++) s[j] += a[k][j] - q[j]; } double l = (.2126 * s[0] + .7152 * s[1] + .0722 * s[2]) * rate / K; mo += (l - last) * (i - .5) * df * rate; last = l; v[i] = f4(float(s[0] * rate / K), float(s[1] * rate / K), float(s[2] * rate / K), float(mo)); }
  u64 off = 16ull * N * slot; memcpy((u8*)up.p + off, v.data(), 16ull * N); VkBufferImageCopy r{}; r.bufferOffset = off; r.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}; r.imageExtent = {u32(N), 1, 1};
  vkCmdCopyBufferToImage(c, up.h, img.h, VK_IMAGE_LAYOUT_GENERAL, 1, &r); gpu::barrier(c);
}
