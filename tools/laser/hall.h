// The cistern as formulas, as in src/cistern/geometry.cpp, for searches that need millions of rays. Heights over the raised water (Laser::LIFT).
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <random>
#include <thread>
#include <vector>
struct V { double x = 0, y = 0, z = 0; };
V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; } V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; } V operator*(V a, double s) { return {a.x * s, a.y * s, a.z * s}; }
double dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; } double len(V a) { return std::sqrt(dot(a, a)); } V norm(V a) { return a * (1 / len(a)); } V cross(V a, V b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
const double P = 4.92832, LIFT = 3, S16 = P / 2;
enum { AIR, WATER, COLUMN, CAPITAL, ARCH, VAULT, WALL };
double bay(double x) { return x - P * std::round(x / P); }                      // from the middle of the bay
double shaft(double h) { return .465 - .055 * (h / 6.42) * (h / 6.42); }
double web(double x, double z) { double a = std::abs(bay(x)), b = std::abs(bay(z)), v = std::min(a, b); return 8 + std::sqrt(std::max(2.37 * 2.37 - v * v, 0.)) + .38 * std::max(0., 1 - a * a / 4) * std::max(0., 1 - b * b / 4) - .02; }
int solid(V p) {
  if (p.y < 0) return WATER; if (std::abs(p.x) > 71 || std::abs(p.z) > 31.6) return WALL; double h = p.y + LIFT, a = std::abs(bay(p.x)), b = std::abs(bay(p.z)), cx = P / 2 - a, cz = P / 2 - b;
  if (h < 8) { double r = std::hypot(cx, cz); return h < 6.42 ? r < shaft(h) ? COLUMN : AIR : std::max(cx, cz) < .69 ? CAPITAL : AIR; }
  const bool rx = cx < .464, rz = cz < .464; if (rx && rz) return ARCH; if (rx) return b * b + (h - 8) * (h - 8) > 4 ? ARCH : AIR; if (rz) return a * a + (h - 8) * (h - 8) > 4 ? ARCH : AIR; return h > web(p.x, p.z) ? VAULT : AIR;
}
V normal(V p, int what, V d) {
  double x = bay(p.x), z = bay(p.z), h = p.y + LIFT; if (what == WATER) return {0, 1, 0}; if (what == COLUMN) { V n{x - std::copysign(P / 2, x), 0, z - std::copysign(P / 2, z)}; return norm(n); }
  if (what == ARCH) { const bool rx = P / 2 - std::abs(x) < .464; V n = rx ? V{0, 8 - h, -z} : V{-x, 8 - h, 0}; return norm(n); }
  const double e = 1e-3; return norm({(web(p.x + e, p.z) - web(p.x - e, p.z)) / (2 * e), -1, (web(p.x, p.z + e) - web(p.x, p.z - e)) / (2 * e)});
}
// first thing on the way, at most far metres off
int meet(V o, V d, double far, double& t) { int w = AIR; for (t = .05; t < far; t += .05) if ((w = solid(o + d * t))) break; if (!w) return AIR; double lo = t - .05, hi = t; for (int i = 0; i < 14; i++) { double m = .5 * (lo + hi); if (int k = solid(o + d * m)) hi = m, w = k; else lo = m; } t = lo; return w; }
bool sees(V c, V p) { V d = p - c; double l = len(d), t; d = d * (1 / l); return meet(c, d, l - .12, t) == AIR; }
