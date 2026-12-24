// Looks for the ways of the second and the third laser through the drop (bars 52-55, src/cistern/trio.cpp): their planes, their sense and the camera's flight, so that
// on every beat the hits lie so far apart on the picture that the balls of light they send out grow into each other, and that the three come from different sides, at first and on 55.0.
//   g++ -O3 -march=native -std=c++20 -pthread tools/trio/stars.cpp -o build/stars && build/stars SECONDS
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <random>
#include <thread>
#include <vector>
struct V { double x, y, z; }; V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; } V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; } V operator*(V a, double s) { return {a.x * s, a.y * s, a.z * s}; }
double dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; } V cross(V a, V b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; } V norm(V a) { return a * (1 / std::sqrt(dot(a, a))); }
const double PI = 3.14159265358979, AIR = 4.2712098, NG[3] = {1.34845, 1.35696, 1.36917}, N[3] = {1.33197, 1.33538, 1.33961}, R = 1.70;
struct Way { double start; int K, half, turn; double plane, th, part, tau, a0; };
struct Set { double m; Way w[3]; double cam[6]; double score; };              // cam: azimuth, elevation, roll on 52 and on 55
bool solve(double m, int i, Way& w) {
  auto at = [&](double th) { double s = std::sin(th), k = std::cos(th), y = (m * m - R * R * s * s) / (R * R * k * k); return y < 0 ? .5 : .5 + w.half * .5 * std::sqrt(y); }; auto late = [&](double th) { return (w.K + at(th)) * 2 * R * std::cos(th) * NG[i] / AIR - (12 - w.start); };
  double lo = .02, hi = std::asin(std::min(1 / N[i], m / R)) - .004; if (late(lo) < 0 || late(hi) > 0) return false; for (int q = 0; q < 50; q++) { double c = .5 * (lo + hi); (late(c) > 0 ? lo : hi) = c; } w.th = .5 * (lo + hi); w.part = at(w.th); w.tau = 2 * R * std::cos(w.th) * NG[i] / AIR;
  double mid = -w.turn * std::atan((2 * w.part - 1) / std::tan(w.th)), turn = w.turn * (PI - 2 * w.th); w.a0 = mid - .5 * turn - w.K * turn; return true; }
struct View { V C, X, Y; double D; void see(V p, double& u, double& v) const {      // where a point in the water is seen, in radii of the drop's outline
  double z = dot(p, C), a = dot(p, X), b = dot(p, Y), r = std::sqrt(a * a + b * b); if (r < 1e-9) { u = v = 0; return; } double lo = 0, hi = std::acos(R / D) - 1e-4;
  for (int i = 0; i < 22; i++) { double be = .5 * (lo + hi), sx = R * std::cos(be), sy = R * std::sin(be), dx = sx - D, dy = sy, l = std::hypot(dx, dy); dx /= l; dy /= l; double nx = std::cos(be), ny = std::sin(be), c = -(dx * nx + dy * ny), e = 1 / 1.3354, g = std::sqrt(1 - e * e * (1 - c * c)), tx = dx * e + nx * (e * c - g), ty = dy * e + ny * (e * c - g); double cr = tx * (r - sy) - ty * (z - sx); (cr < 0 ? lo : hi) = be; }
  double be = .5 * (lo + hi), t = R * std::sin(be) / (D - R * std::cos(be)) / std::tan(std::asin(R / D)); u = a / r * t; v = b / r * t; } };
View view(const Set& s, double beat) { double k = beat / 12; k = std::min(k, 1.); double a = (s.cam[0] + (s.cam[3] - s.cam[0]) * k) * PI / 180, e = (s.cam[1] + (s.cam[4] - s.cam[1]) * k) * PI / 180, r = (s.cam[2] + (s.cam[5] - s.cam[2]) * k) * PI / 180; View v; v.C = {std::cos(e) * std::cos(a), std::sin(e), std::cos(e) * std::sin(a)}; V f = v.C * -1, x = norm(cross(f, {0, 1, 0})), y = cross(x, f); v.Y = y * std::cos(r) + x * std::sin(r); v.X = cross(f, v.Y); v.D = 5.4 * R; return v; }
V rim(const Way& w, double a) { double p = w.plane * PI / 180; return V{std::cos(a), std::sin(a) * std::cos(p), std::sin(a) * std::sin(p)} * R; }
V place(const Way& w, double beat) { double k = beat / w.tau; int n = std::min(int(k), w.K); double u = k - n, turn = w.turn * (PI - 2 * w.th); V a = rim(w, w.a0 + n * turn), b = rim(w, w.a0 + (n + 1) * turn); return a + (b - a) * u; }
V comes(const Way& w, int i) { double p = w.plane * PI / 180; V Y{0, std::cos(p), std::sin(p)}, n = V{std::cos(w.a0), 0, 0} + Y * std::sin(w.a0); double b = w.a0 + w.turn * PI / 2, si = N[i] * std::sin(w.th), ci = std::sqrt(1 - si * si); V t = V{std::cos(b), 0, 0} + Y * std::sin(b); return n * -ci + t * si; }
double run(const Set& s, bool talk) {
  double score = 0; const double from[3] = {s.w[0].start, s.w[1].start, s.w[2].start}; double hx[3][16], hy[3][16], ht[3][16]; int cnt[3];
  // where the hits are seen, laser by laser
  for (int i = 0; i < 3; i++) { cnt[i] = s.w[i].K + 1; for (int k = 0; k <= s.w[i].K; k++) { ht[i][k] = from[i] + k * s.w[i].tau; View v = view(s, ht[i][k]); v.see(rim(s.w[i], s.w[i].a0 + k * s.w[i].turn * (PI - 2 * s.w[i].th)) * .985, hx[i][k], hy[i][k]); } }
  // on every beat the balls of light that the hits send out should grow into each other: neither on top of each other nor out of reach
  auto pair = [](double d) { return std::exp(-std::pow((d - 1.05) / .42, 2)); }; double two = 0, three = 0;
  for (int beat = 4; beat < 8; beat++) { int r = beat, g = beat - 4; two += pair(std::hypot(hx[0][r] - hx[1][g], hy[0][r] - hy[1][g])) / 4; }
  for (int beat = 8; beat < 12; beat++) { int r = beat, g = beat - 4, b = beat - 8; if (r >= cnt[0] || g >= cnt[1] || b >= cnt[2]) continue; double x = pair(std::hypot(hx[0][r] - hx[1][g], hy[0][r] - hy[1][g])), y = pair(std::hypot(hx[1][g] - hx[2][b], hy[1][g] - hy[2][b])), z = pair(std::hypot(hx[0][r] - hx[2][b], hy[0][r] - hy[2][b])); three += std::cbrt(x * y * z) / 4; }
  score += 7 * two + 10 * three;
  // hits right at the outline are only slivers
  double in = 0; int n = 0; for (int i = 0; i < 3; i++) for (int k = 0; k < cnt[i]; k++) in += std::hypot(hx[i][k], hy[i][k]) < .9, n++; score += 3 * in / n;
  // the point of white is seen in the water, in the upper half; and they come to it from three sides
  View v = view(s, 12); double mu, mv; v.see({s.m, 0, 0}, mu, mv); score -= 9 * std::max(std::hypot(mu, mv) - .66, 0.) + 3 * std::max(.05 - mv, 0.) + 3 * std::max(.25 - std::hypot(mu, mv), 0.);
  { double a[3]; for (int i = 0; i < 3; i++) { V p = place(s.w[i], 12 - from[i] - .02), q = place(s.w[i], 12 - from[i] - .5); double u, w, x, y; v.see(p, u, w); v.see(q, x, y); a[i] = std::atan2(w - y, u - x); } auto gap = [](double p, double q) { return std::abs(std::remainder(p - q, 2 * PI)); }; score += 3 * std::min(std::min(gap(a[0], a[1]), std::min(gap(a[1], a[2]), gap(a[0], a[2]))) / .9, 1.); }
  // the sides from which they come: red from the left, green from the right, blue from above or below; across the view, not along it
  const double want[3][2] = {{1, 0}, {-1, 0}, {0, 1}}; for (int i = 0; i < 3; i++) { View q = view(s, from[i]); V d = comes(s.w[i], i); double x = dot(d, q.X), y = dot(d, q.Y), c = x * want[i][0] + y * want[i][1]; if (i == 2) c = std::abs(c); score += (i ? 2.5 : 4) * (std::min(c, .85) - .85) - 4 * std::max(std::abs(dot(d, q.C)) - .5, 0.); }
  // we look at the red star
  score -= 6 * std::max(.8 - std::abs(view(s, 2).C.z), 0.) + 3 * std::max(.6 - std::abs(v.C.z), 0.);
  if (talk) { printf("score %.2f (two %.2f three %.2f in %.2f)  azimuth, elevation, roll %.0f %.0f %.0f on 52, %.0f %.0f %.0f on 55  MEET=%.3f  the point at %.2f %.2f, away %.2f\n   LASERS=", score, two, three, in / n, s.cam[0], s.cam[1], s.cam[2], s.cam[3], s.cam[4], s.cam[5], s.m / R, mu, mv, -s.m / R * v.C.x); for (int i = 0; i < 3; i++) printf("%s%.3f,%d,%d,%d,%.0f,.038", i ? "/" : "", 52 + s.w[i].start / 4, s.w[i].K, s.w[i].half, s.w[i].turn, s.w[i].plane); puts("");
    for (int i = 0; i < 3; i++) { View q = view(s, from[i]); V d = comes(s.w[i], i); printf("   angle %.1f tau %.3f  flies along %.2f %.2f, away %.2f  hits", s.w[i].th * 180 / PI, s.w[i].tau, dot(d, q.X), dot(d, q.Y), -dot(d, q.C)); for (int k = 0; k < cnt[i]; k++) printf(" (%.1f %.1f)", hx[i][k], hy[i][k]); puts(""); } }
  return score; }
int main(int n, char** a) {
  double secs = n > 1 ? atof(a[1]) : 20; std::vector<Set> top; std::mutex m; std::vector<std::thread> th; auto t0 = std::chrono::steady_clock::now(); int T = std::thread::hardware_concurrency();
  for (int k = 0; k < T; k++) th.emplace_back([&, k] { std::mt19937 g(k * 77 + 5); auto r = [&](double a, double b) { return std::uniform_real_distribution<>(a, b)(g); }; auto pick = [&](int n) { return int(g() % n); }; std::normal_distribution<> z;
    auto make = [&](Set& s) { for (int i = 0; i < 3; i++) if (!solve(s.m, i, s.w[i])) return false; s.score = run(s, false); return true; };
    std::vector<Set> mine; while (std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() < secs) {
      Set s{}; s.m = R * r(.68, .82); int kr = pick(2); s.w[0] = {0, kr ? 12 : 11, kr ? -1 : 1, 1, 0}; int kg = pick(2); s.w[1] = {4, kg ? 8 : 7, kg ? -1 : 1, pick(2) ? 1 : -1, r(-180, 180)}; int kb = pick(2); s.w[2] = {8, kb ? 4 : 3, kb ? -1 : 1, pick(2) ? 1 : -1, r(-180, 180)}; double c[6] = {r(50, 130), r(-25, 28), r(-40, 40), r(50, 145), r(-25, 28), r(-40, 40)}; std::copy(c, c + 6, s.cam); if (!make(s)) continue;
      for (int it = 0, bad = 0; it < 900 && bad < 160; it++) { Set q = s; double st = std::exp(r(-5, -.5)); q.m = std::clamp(q.m / R + st * .1 * z(g), .66, .84) * R; q.w[1].plane += st * 60 * z(g); q.w[2].plane += st * 60 * z(g); const double lo[6] = {40, -35, -60, 40, -35, -60}, hi[6] = {140, 35, 60, 145, 35, 60}; for (int c = 0; c < 6; c++) q.cam[c] = std::clamp(q.cam[c] + st * 25 * z(g), lo[c], hi[c]); auto apart = [](double a, double b) { return std::abs(std::remainder(a - b, 180.)); }; if (std::abs(q.cam[0] - q.cam[3]) > 45 || std::abs(q.cam[1] - q.cam[4]) > 14 || std::abs(q.cam[2] - q.cam[5]) > 22 || apart(q.w[1].plane, 0) < 24 || apart(q.w[2].plane, 0) < 24 || apart(q.w[1].plane, q.w[2].plane) < 24) { bad++; continue; } if (make(q) && q.score > s.score) s = q, bad = 0; else bad++; }
      mine.push_back(s); std::sort(mine.begin(), mine.end(), [](auto& a, auto& b) { return a.score > b.score; }); if (mine.size() > 12) mine.resize(12); }
    std::lock_guard<std::mutex> l(m); top.insert(top.end(), mine.begin(), mine.end()); });
  for (auto& t : th) t.join(); std::sort(top.begin(), top.end(), [](auto& a, auto& b) { return a.score > b.score; }); std::vector<Set> shown;
  for (auto& s : top) { bool same = false; for (auto& q : shown) if (q.w[1].turn == s.w[1].turn && q.w[2].turn == s.w[2].turn && q.w[1].half == s.w[1].half && q.w[2].K == s.w[2].K && std::abs(q.w[1].plane - s.w[1].plane) < 25 && std::abs(q.w[2].plane - s.w[2].plane) < 25) same = true; if (same) continue; shown.push_back(s); run(s, true); if (shown.size() >= 9) break; }
}
