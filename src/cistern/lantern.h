// The body of a laser lamp (laser.cpp): a ship's lantern. A drum of ringed glass between two iron caps, six bars and two hoops around it, on a chain. Looks the same from every side, so a pulse may leave it in any direction.
// The origin is the middle of the glass, where the light is; metres.
#pragma once
#include <functional>
#include "geometry.h"

namespace lantern {
struct Part { std::vector<cis::Vtx> v; std::vector<u32> i; };
const float SIZE = 1.15f, GLASS = .143f * SIZE, DRUM = .150f * SIZE;          // half its height, and its radius where the rings are thickest: laser.glsl draws the light in it by these
inline void quad(Part& m, u32 a, u32 b, u32 c, u32 d) { for (u32 k : {a, b, c, a, c, d}) m.i.push_back(k); }
inline void put(Part& m, f3 p, f3 n, f3 t, u32 mat) { m.v.push_back({p * SIZE, cis::packNormal(norm(n)), cis::packNormal(norm(t)), {0, 0}, {0, 0}, mat}); }
// a profile (radius, height) from bottom to top, turned round the axis; its corners stay sharp where they are sharper than 40 degrees
inline void turned(Part& m, const std::vector<f2>& r, int n, u32 mat) {
  auto side = [&](int k) { f2 a = r[k], b = r[k + 1]; float x = b.y - a.y, y = a.x - b.x, l = std::hypot(x, y); return f2(x / l, y / l); }; const int N = int(r.size()) - 1;
  for (int k = 0; k < N; k++) { f2 s = side(k), e[2] = {s, s}; for (int j = 0; j < 2; j++) { int o = j ? k + 1 : k - 1; if (o < 0 || o >= N) continue; f2 q = side(o); if (q.x * s.x + q.y * s.y > .77f) e[j] = f2(s.x + q.x, s.y + q.y); }
    const u32 b = u32(m.v.size()); for (int i = 0; i <= n; i++) { float a = 2 * kPi * i / n, c = std::cos(a), d = std::sin(a); for (int j = 0; j < 2; j++) put(m, f3(r[k + j].x * c, r[k + j].y, r[k + j].x * d), f3(e[j].x * c, e[j].y, e[j].x * d), f3(-d, 0, c), mat); } for (int i = 0; i < n; i++) quad(m, b + 2 * i, b + 2 * i + 1, b + 2 * i + 3, b + 2 * i + 2); }
}
// a wire along points; up: square to all of them; closed: back to the first
inline void wire(Part& m, const std::vector<f3>& p, f3 up, float r, bool closed, u32 mat, int sides = 8) {
  const int n = int(p.size()), rows = closed ? n + 1 : n; const u32 b = u32(m.v.size()); for (int i = 0; i < rows; i++) { const f3 q = p[i % n], t = norm(closed ? p[(i + 1) % n] - p[(i + n - 1) % n] : p[std::min(i + 1, n - 1)] - p[std::max(i - 1, 0)]), s = cross(up, t); for (int j = 0; j <= sides; j++) { float a = 2 * kPi * j / sides; f3 o = s * std::cos(a) + up * std::sin(a); put(m, q + o * r, o, t, mat); } }
  for (int i = 0; i + 1 < rows; i++) for (int j = 0; j < sides; j++) { u32 a = b + i * (sides + 1) + j; quad(m, a, a + 1, a + sides + 2, a + sides + 1); }
}
inline std::vector<f3> loop(int n, const std::function<f3(float)>& f) { std::vector<f3> p; for (int i = 0; i < n; i++) p.push_back(f(2 * kPi * i / n)); return p; }
inline Part iron(float chain) {                         // the cap and the chain, which throw shadows; chain: metres from the middle of the glass up to where it hangs
  Part m; turned(m, {{0, .144f}, {.10f, .144f}, {.181f, .144f}, {.192f, .151f}, {.192f, .170f}, {.180f, .180f}, {.132f, .206f}, {.094f, .254f}, {.078f, .274f}, {.062f, .280f}, {.062f, .334f}, {.088f, .340f}, {.093f, .352f}, {.070f, .374f}, {.032f, .390f}, {.013f, .398f}, {0, .399f}}, 72, 0);
  wire(m, loop(24, [](float a) { return f3(.028f * std::cos(a), .424f + .028f * std::sin(a), 0); }), f3(0, 0, 1), .0060f, true, 0);
  int k = 1; for (float y = .468f; y * SIZE < chain; y += .0465f, k++) { const f3 u = k & 1 ? f3(0, 0, 1) : f3(1, 0, 0), n = k & 1 ? f3(1, 0, 0) : f3(0, 0, 1); wire(m, loop(16, [&](float a) { float c = std::cos(a), s = std::sin(a); return u * (.0155f * c) + f3(0, y + .0165f * (s > 0 ? 1 : -1) + .0145f * s, 0); }), n, .0047f, true, 0, 6); }
  return m;
}
inline Part glass() {                                   // rings, each a lens of its own; the one in the middle is the largest. With the wires around it and the foot below, which throw no shadows: the glass shines from all of its height, and the water below should have some of it
  std::vector<f2> r; const float edge[] = {-.143f, -.1115f, -.080f, -.048f, .048f, .080f, .1115f, .143f}; for (int k = 0; k < 7; k++) for (int j = 0; j <= 8; j++) { float x = j / 4.f - 1; r.push_back({.132f + (k == 3 ? .018f : .012f) * std::sqrt(std::max(1 - x * x, 0.f)), mix(edge[k], edge[k + 1], .5f + .5f * x)}); }
  std::vector<f2> q; for (auto& a : r) if (q.empty() || std::hypot(a.x - q.back().x, a.y - q.back().y) > 1e-5f) q.push_back(a); Part m; turned(m, q, 72, 1); turned(m, {{0, -.302f}, {.016f, -.300f}, {.026f, -.287f}, {.017f, -.272f}, {.034f, -.264f}, {.078f, -.250f}, {.136f, -.206f}, {.180f, -.180f}, {.190f, -.171f}, {.190f, -.151f}, {.181f, -.144f}, {.10f, -.144f}, {0, -.144f}}, 72, 0);
  for (int k = 0; k < 6; k++) { float a = 2 * kPi * (k + .5f) / 6; f3 o(.181f * std::cos(a), 0, .181f * std::sin(a)); wire(m, {o + f3(0, -.158f, 0), o + f3(0, .158f, 0)}, norm(o), .0066f, false, 0, 10); }
  for (float y : {-.052f, .052f}) wire(m, loop(72, [&](float a) { return f3(.183f * std::cos(a), y, .183f * std::sin(a)); }), f3(0, 1, 0), .0046f, true, 0);
  return m;
}
}  // namespace lantern
