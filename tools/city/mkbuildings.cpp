// Buildings: mkbuildings buildings.in OUT_PREFIX [max triangles per chunk]
// Walls, tile and flat roofs, roof clutter, and modelled facades near the origin. Types: 0 wall with windows (uv: one floor = 3,
// one bay = 2.5, whole bays only), 15 blank wall, 1 tile roof, 2 flat roof, 3 clutter, 6 metal, 8 glass (same uv cells as walls; v in -2..-1: lit sign).
#include <CGAL/Exact_predicates_inexact_constructions_kernel.h>
#include <CGAL/create_straight_skeleton_2.h>
#include <CGAL/Polygon_2.h>
#include <CGAL/Polygon_with_holes_2.h>
#include <CGAL/create_straight_skeleton_from_polygon_with_holes_2.h>
#include <CGAL/Constrained_Delaunay_triangulation_2.h>
#include <CGAL/Triangulation_vertex_base_with_info_2.h>
#include <CGAL/mark_domain_in_triangulation.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>
typedef CGAL::Exact_predicates_inexact_constructions_kernel K;
using std::vector; using std::max; using std::min;
struct V2 { double x, z; }; struct V3 { double x, y, z; };
static V2 operator+(V2 a, V2 b) { return {a.x + b.x, a.z + b.z}; } static V2 operator-(V2 a, V2 b) { return {a.x - b.x, a.z - b.z}; } static V2 operator*(V2 a, double s) { return {a.x * s, a.z * s}; }
static double dot(V2 a, V2 b) { return a.x * b.x + a.z * b.z; } static double crs(V2 a, V2 b) { return a.x * b.z - a.z * b.x; } static double len(V2 a) { return hypot(a.x, a.z); }
static V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; } static V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; } static V3 operator*(V3 a, double s) { return {a.x * s, a.y * s, a.z * s}; }
static V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; } static double dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V3 norm(V3 a) { double l = sqrt(dot(a, a)); return l > 0 ? a * (1 / l) : V3{0, 1, 0}; }
static V3 up(V2 p, double y) { return {p.x, y, p.z}; }
typedef vector<V2> Poly;
static double area(const Poly& p) { double a = 0; for (size_t i = 0, n = p.size(); i < n; i++) a += crs(p[i], p[(i + 1) % n]); return a / 2; }
static bool inside(const Poly& p, V2 q) { bool c = false; for (size_t i = 0, j = p.size() - 1; i < p.size(); j = i++) if ((p[i].z > q.z) != (p[j].z > q.z) && q.x < (p[j].x - p[i].x) * (q.z - p[i].z) / (p[j].z - p[i].z) + p[i].x) c = !c; return c; }
static double edgeDist(const Poly& p, V2 q) { double m = 1e9; for (size_t i = 0, n = p.size(); i < n; i++) { V2 a = p[i], d = p[(i + 1) % n] - a; double t = min(1., max(0., dot(q - a, d) / dot(d, d))); m = min(m, len(q - a - d * t)); } return m; }
enum { WALL, TILE, FLAT, CLUT, STONE, LEAD, METAL, GOLD, GLASS, BLANK = 15 };

struct Mesh {
  vector<float> p, n, u; vector<uint32_t> i, t; uint32_t num = 0;
  uint32_t v(V3 a, V3 nn, double s, double q) { p.insert(p.end(), {(float)a.x, (float)a.y, (float)a.z}); n.insert(n.end(), {(float)nn.x, (float)nn.y, (float)nn.z}); u.insert(u.end(), {(float)s, (float)q}); return p.size() / 3 - 1; }
  void tri(uint32_t a, uint32_t b, uint32_t c, int ty) { i.insert(i.end(), {a, b, c}); t.push_back(num << 4 | ty); }
  // quad a b c d around, facing nn
  void quad(V3 a, V3 b, V3 c, V3 d, V3 nn, int ty, double u0 = 0, double v0 = 0, double u1 = 1, double v1 = 1) {
    uint32_t k = v(a, nn, u0, v0); v(b, nn, u1, v0); v(c, nn, u1, v1); v(d, nn, u0, v1);
    if (dot(cross(b - a, c - a), nn) >= 0) { tri(k, k + 1, k + 2, ty); tri(k, k + 2, k + 3, ty); } else { tri(k, k + 2, k + 1, ty); tri(k, k + 3, k + 2, ty); }
  }
  // planar polygon with points in order, fan or ears; uv from two axes
  void face(const vector<V3>& q, V3 nn, int ty, V3 o, V3 au, V3 av) {
    int m = q.size(); if (m < 3) return; uint32_t k = p.size() / 3; for (auto& a : q) v(a, nn, dot(a - o, au), dot(a - o, av));
    vector<int> r(m); for (int j = 0; j < m; j++) r[j] = j; V3 ax = fabs(nn.y) > .5 ? V3{1, 0, 0} : V3{0, 1, 0}; V3 e1 = norm(cross(ax, nn)), e2 = cross(nn, e1);
    Poly f(m); for (int j = 0; j < m; j++) f[j] = {dot(q[j], e1), dot(q[j], e2)}; if (area(f) < 0) std::reverse(r.begin(), r.end());
    int guard = 0; size_t s = 0;
    while (r.size() > 3 && guard++ < 4000) {
      int nr = r.size(); bool cut = false;
      for (int w = 0; w < nr; w++) {
        int j = (s + w) % nr, a = r[(j + nr - 1) % nr], b = r[j], c = r[(j + 1) % nr]; double ar = crs(f[b] - f[a], f[c] - f[a]); if (ar <= 1e-9) { if (fabs(ar) <= 1e-9) { r.erase(r.begin() + j); cut = true; break; } continue; }
        bool ok = true; for (int x : r) if (x != a && x != b && x != c && crs(f[b] - f[a], f[x] - f[a]) >= -1e-9 && crs(f[c] - f[b], f[x] - f[b]) >= -1e-9 && crs(f[a] - f[c], f[x] - f[c]) >= -1e-9 && len(f[x] - f[a]) > 1e-6 && len(f[x] - f[c]) > 1e-6) { ok = false; break; }
        if (ok) { tri(k + a, k + b, k + c, ty); r.erase(r.begin() + j); s = j; cut = true; break; }
      }
      if (!cut) break;
    }
    if (r.size() >= 3) for (size_t j = 1; j + 1 < r.size(); j++) tri(k + r[0], k + r[j], k + r[j + 1], ty);
  }
  // box: centre of the base, half sizes along d and its normal, height; sides + top
  void box(V2 c, V2 d, double hx, double hz, double y0, double y1, int side, int top, bool uvm = true) {
    V2 e{-d.z, d.x}; V2 q[4] = {c - d * hx - e * hz, c + d * hx - e * hz, c + d * hx + e * hz, c - d * hx + e * hz};
    for (int j = 0; j < 4; j++) { V2 a = q[j], b = q[(j + 1) % 4], w = b - a; double l = len(w); quad(up(a, y0), up(b, y0), up(b, y1), up(a, y1), {w.z / l, 0, -w.x / l}, side, 0, 0, l, y1 - y0); }
    quad(up(q[0], y1), up(q[1], y1), up(q[2], y1), up(q[3], y1), {0, 1, 0}, top, 0, 0, 2 * hx, 2 * hz);
  }
  void cyl(V2 c, double r, double y0, double y1, int m, int side, int top, double rt = -1) {
    if (rt < 0) rt = r; uint32_t k = p.size() / 3; double sl = (r - rt) / max(1e-6, y1 - y0);
    for (int j = 0; j <= m; j++) { double a = 2 * M_PI * j / m; V3 nn = norm({cos(a), sl, sin(a)}); v({c.x + r * cos(a), y0, c.z + r * sin(a)}, nn, a * r, 0); v({c.x + rt * cos(a), y1, c.z + rt * sin(a)}, nn, a * r, y1 - y0); }
    for (int j = 0; j < m; j++) { uint32_t q = k + 2 * j; tri(q, q + 1, q + 3, side); tri(q, q + 3, q + 2, side); }
    if (top >= 0 && rt > 0) { uint32_t o = v({c.x, y1, c.z}, {0, 1, 0}, 0, 0); for (int j = 0; j <= m; j++) { double a = 2 * M_PI * j / m; v({c.x + rt * cos(a), y1, c.z + rt * sin(a)}, {0, 1, 0}, 0, 0); } for (int j = 0; j < m; j++) tri(o, o + 2 + j, o + 1 + j, top); }
  }
};
struct Rng { uint64_t s; double f() { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return (s >> 11) * (1.0 / 9007199254740992.0); } double r(double a, double b) { return a + (b - a) * f(); } bool p(double q) { return f() < q; } };
struct Head { uint32_t num; float y0, yb, H; uint32_t floors, roof, lod, style; float slope; uint32_t nr; };
struct Ring { Poly p; vector<uint32_t> f; };

// move every edge by its own distance (outwards > 0); empty when the shape turns over
static Poly offset(const Poly& p, const vector<double>& o) {
  int n = p.size(); Poly r(n);
  for (int i = 0; i < n; i++) {
    V2 a = p[(i + n - 1) % n], b = p[i], c = p[(i + 1) % n], d0 = b - a, d1 = c - b; double l0 = len(d0), l1 = len(d1); d0 = d0 * (1 / l0); d1 = d1 * (1 / l1);
    V2 n0{d0.z, -d0.x}, n1{d1.z, -d1.x}; double o0 = o[(i + n - 1) % n], o1 = o[i], k = crs(d0, d1);
    if (fabs(k) < .12) { double m = dot(d0, d1) > 0 ? (fabs(o0) > fabs(o1) ? o0 : o1) : 0; r[i] = b + n0 * m; continue; }
    V2 A = b + n0 * o0, B = b + n1 * o1; double t = crs(B - A, d1) / k; r[i] = A + d0 * t; if (len(r[i] - b) > 4 * (fabs(o0) + fabs(o1)) + .01) return {};
  }
  for (int i = 0; i < n; i++) if (dot(r[(i + 1) % n] - r[i], p[(i + 1) % n] - p[i]) <= 1e-3) return {};
  return r;
}
static Poly offset(const Poly& p, double o) { return offset(p, vector<double>(p.size(), o)); }
static bool simple(const Poly& p) { int n = p.size(); for (int i = 0; i < n; i++) for (int j = i + 2; j < n; j++) { if (i == 0 && j == n - 1) continue; V2 a = p[i], b = p[i + 1], c = p[j], d = p[(j + 1) % n]; if (crs(b - a, c - a) * crs(b - a, d - a) < 0 && crs(d - c, a - c) * crs(d - c, b - c) < 0) return false; } return true; }
static bool convex(const Poly& p) { int n = p.size(); for (int i = 0; i < n; i++) if (crs(p[(i + 1) % n] - p[i], p[(i + 2) % n] - p[(i + 1) % n]) < -1e-3 * len(p[(i + 1) % n] - p[i])) return false; return true; }

struct Builder {
  Mesh m; Rng g; Head h; vector<Ring> R; double top, fh; int wt = BLANK, rt = TILE;   // historic buildings: stone walls (styles 8, 9), lead roof (8)
  // ---- windows cut into a wall (modelled facades)
  void facade(V2 a, V2 b, double y0, double y1, int floors, int nb, bool front) {
    V2 d = b - a; double W = len(d); d = d * (1 / W); V2 o{d.z, -d.x}; V3 N{o.x, 0, o.z}, U{0, 1, 0}, T{d.x, 0, d.z}; double fhh = (y1 - y0) / floors, bw = W / nb;
    auto P = [&](double u, double y, double out) { return V3{a.x + d.x * u + o.x * out, y, a.z + d.z * u + o.z * out}; };
    Rng s{(uint64_t)h.num * 7919 + 13}; for (int q = 0; q < 4; q++) s.f();
    bool old = h.style == 1 || h.style == 4 || h.style >= 8; double ww = old ? s.r(.95, 1.15) : s.r(1.15, 1.75), hh = old ? s.r(1.7, 2.0) : s.r(1.35, 1.65), dep = old ? .2 : .13; ww = min(ww, bw * .72); int mull = ww > 1.05 ? (ww > 1.5 && s.p(.4) ? 2 : 1) : 1; bool band = s.p(old ? .75 : .3), sill = s.p(.7), frames = true;
    bool shop = front && h.style < 8 && h.floors > 1 && s.p(h.style == 4 ? .25 : .62), french = s.p(.3); int balc = !old && h.style < 8 && s.p(.45) ? 1 + int(s.f() * 2) : 0; double lastTop = y0 - 50;
    double yb = h.yb; auto wallq = [&](double u0, double u1, double v0, double v1) { if (v1 - v0 > .01 && u1 - u0 > .01) m.quad(P(u0, v0, 0), P(u1, v0, 0), P(u1, v1, 0), P(u0, v1, 0), N, wt, u0, v0 - y0, u1, v1 - y0); };
    double under = yb;                                                              // top of what is closed so far
    for (int f = 0; f < floors; f++) {
      double yf = y0 + f * fhh, v0 = yf + (fhh - hh) * .52, v1 = v0 + hh, w = ww, dp = dep; bool sh = shop && f == 0;
      if (sh) { v0 = yf + .35; v1 = yf + fhh - .75; w = bw * .82; dp = .22; } if (f == 0 && !sh && fhh < 2.9) { v1 = min(v1, yf + fhh - .3); }
      wallq(0, W, under, v0); under = v1;
      for (int k = 0; k <= nb; k++) { double c0 = k ? (k - .5) * bw + w / 2 : 0, c1 = k < nb ? (k + .5) * bw - w / 2 : W; wallq(c0, c1, v0, v1); }
      for (int k = 0; k < nb; k++) {
        double u0 = (k + .5) * bw - w / 2, u1 = u0 + w; bool door = f == 0 && front && !sh && k == nb / 2; double vv0 = v0; int cu = k;
        m.quad(P(u0, vv0, 0), P(u0, vv0, -dp), P(u0, v1, -dp), P(u0, v1, 0), T, wt, 0, 0, dp, v1 - vv0); m.quad(P(u1, vv0, 0), P(u1, vv0, -dp), P(u1, v1, -dp), P(u1, v1, 0), T * -1, wt, 0, 0, dp, v1 - vv0);
        m.quad(P(u0, v1, 0), P(u1, v1, 0), P(u1, v1, -dp), P(u0, v1, -dp), U * -1, wt, 0, 0, w, dp); m.quad(P(u0, vv0, 0), P(u1, vv0, 0), P(u1, vv0, -dp), P(u0, vv0, -dp), U, wt, 0, 0, w, dp);
        double cw = w / bw; m.quad(P(u0, vv0, -dp), P(u1, vv0, -dp), P(u1, v1, -dp), P(u0, v1, -dp), N, door ? CLUT : GLASS, 2.5 * (cu + .5 - cw / 2), 3 * (f + .2), 2.5 * (cu + .5 + cw / 2), 3 * (f + .85));
        if (frames && !door) {
          double e = -dp + .035, t = sh ? .05 : .055; auto bar = [&](double x0, double x1, double q0, double q1) { m.quad(P(x0, q0, e), P(x1, q0, e), P(x1, q1, e), P(x0, q1, e), N, CLUT, x0, q0, x1, q1); };
          bar(u0, u0 + t, vv0, v1); bar(u1 - t, u1, vv0, v1); bar(u0 + t, u1 - t, vv0, vv0 + t); bar(u0 + t, u1 - t, v1 - t, v1);
          int mm = sh ? max(1, int(w / 1.6)) : mull; for (int q = 1; q <= mm; q++) { double c = u0 + w * q / (mm + 1.0); bar(c - t / 2, c + t / 2, vv0 + t, v1 - t); } if (!sh && old) bar(u0 + t, u1 - t, vv0 + hh * .68, vv0 + hh * .68 + t);
        }
        if (sill && f && !sh) { double x0 = u0 - .08, x1 = u1 + .08, q0 = v0 - .07, q1 = v0, e = .07; m.quad(P(x0, q1, e), P(x1, q1, e), P(x1, q1, 0), P(x0, q1, 0), U, wt); m.quad(P(x0, q0, e), P(x1, q0, e), P(x1, q1, e), P(x0, q1, e), N, wt); m.quad(P(x0, q0, e), P(x1, q0, e), P(x1, q0, 0), P(x0, q0, 0), U * -1, wt); }
        if (band && f && old) { double q0 = v1 + .06, q1 = v1 + .2, x0 = u0 - .12, x1 = u1 + .12, e = .1; m.quad(P(x0, q0, e), P(x1, q0, e), P(x1, q1, e), P(x0, q1, e), N, wt); m.quad(P(x0, q1, e), P(x1, q1, e), P(x1, q1, 0), P(x0, q1, 0), U, wt); m.quad(P(x0, q0, e), P(x1, q0, e), P(x1, q0, 0), P(x0, q0, 0), U * -1, wt); }
        if (f && !sh && h.style < 8 && s.p(.13)) { double c = u1 + .1 + .4, q = v0 - .2; if (c + .45 < W) { V2 cc = a + d * c + o * .17; m.box(cc, d, .4, .16, q, q + .56, CLUT, CLUT); } }  // air conditioner
      }
      if (balc && f && front) for (int k = balc - 1; k < nb; k += 2) {                                                         // balconies
        double u0 = k * bw + .12, u1 = (k + 1) * bw - .12, e = .95, q = yf - .06; V2 cc = a + d * ((u0 + u1) / 2) + o * (e / 2 + .005); if (u1 - u0 < 1.2) continue;
        m.box(cc, d, (u1 - u0) / 2, e / 2, q - .13, q, wt, wt); m.quad(P(u0, q - .13, e), P(u1, q - .13, e), P(u1, q - .13, 0), P(u0, q - .13, 0), U * -1, wt);
        if (french) { double yy = q + .95; m.quad(P(u0, q, e), P(u1, q, e), P(u1, yy, e), P(u0, yy, e), N, wt); m.quad(P(u0, q, e - .07), P(u1, q, e - .07), P(u1, yy, e - .07), P(u0, yy, e - .07), N * -1, wt); m.quad(P(u0, yy, e), P(u1, yy, e), P(u1, yy, e - .07), P(u0, yy, e - .07), U, wt); m.quad(P(u0, q, 0), P(u0, q, e), P(u0, yy, e), P(u0, yy, 0), T * -1, wt); m.quad(P(u1, q, 0), P(u1, q, e), P(u1, yy, e), P(u1, yy, 0), T, wt); }
        else { double yy = q + .98; m.quad(P(u0, yy - .05, e), P(u1, yy - .05, e), P(u1, yy, e), P(u0, yy, e), N, METAL); m.quad(P(u0, yy, e), P(u1, yy, e), P(u1, yy, e - .05), P(u0, yy, e - .05), U, METAL); int nn = int((u1 - u0) / .16); for (int j = 0; j <= nn; j++) { double c = u0 + (u1 - u0 - .02) * j / nn; m.quad(P(c, q, e - .01), P(c + .02, q, e - .01), P(c + .02, yy - .05, e - .01), P(c, yy - .05, e - .01), N, METAL); } for (int side = 0; side < 2; side++) { double c = side ? u1 : u0; for (int j = 1; j < 6; j++) { double w_ = e * j / 6; m.quad(P(c, q, w_), P(c, q, w_ + .02), P(c, yy, w_ + .02), P(c, yy, w_), T * (side ? 1. : -1.), METAL); } m.quad(P(c, yy - .05, 0), P(c, yy - .05, e), P(c, yy, e), P(c, yy, 0), T * (side ? 1. : -1.), METAL); } }
      }
      if (sh) {                                                                                                                // sign band, some lit, and awnings
        double q0 = v1 + .1, q1 = yf + fhh - .08, e = .14; int k0 = 0; while (k0 < nb) { int k1 = min(nb, k0 + 1 + int(s.f() * 3)); double u0 = k0 * bw + .1, u1 = k1 * bw - .1; bool lit = s.p(.7);
          m.quad(P(u0, q0, e), P(u1, q0, e), P(u1, q1, e), P(u0, q1, e), N, lit ? GLASS : CLUT, u0, lit ? -2 : 0, u1, lit ? -1 : 1); m.quad(P(u0, q1, e), P(u1, q1, e), P(u1, q1, 0), P(u0, q1, 0), U, CLUT); m.quad(P(u0, q0, e), P(u1, q0, e), P(u1, q0, 0), P(u0, q0, 0), U * -1, CLUT); m.quad(P(u0, q0, 0), P(u0, q0, e), P(u0, q1, e), P(u0, q1, 0), T * -1, CLUT); m.quad(P(u1, q0, 0), P(u1, q0, e), P(u1, q1, e), P(u1, q1, 0), T, CLUT);
          if (s.p(.4)) { double r = s.r(.9, 1.5), z0 = q0 + .02, z1 = z0 - .45; V3 nn = norm(V3{N.x * .45, r, N.z * .45}); m.quad(P(u0, z0, .02), P(u1, z0, .02), P(u1, z1, r), P(u0, z1, r), nn, CLUT, 0, 0, u1 - u0, r); m.quad(P(u0, z1, r), P(u1, z1, r), P(u1, z1 - .22, r), P(u0, z1 - .22, r), N, CLUT); }
          k0 = k1; }
      }
    }
    wallq(0, W, under, y1);
    if (band || old || s.p(.5)) {                                                                                             // cornice
      double e = old ? .32 : .18, q1 = y1 - (h.roof ? .02 : .45), q0 = q1 - (old ? .32 : .16); m.quad(P(0, q0, e), P(W, q0, e), P(W, q1, e), P(0, q1, e), N, wt, 0, 0, W, .3); m.quad(P(0, q1, e), P(W, q1, e), P(W, q1, 0), P(0, q1, 0), U, wt, 0, 0, W, e); m.quad(P(0, q0, e), P(W, q0, e), P(W, q0 - (old ? .25 : 0), 0), P(0, q0 - (old ? .25 : 0), 0), U * -1, wt, 0, 0, W, e);
      if (h.floors > 1) { double y = y0 + fhh - .02, t = .14, ee = .12; m.quad(P(0, y, ee), P(W, y, ee), P(W, y + t, ee), P(0, y + t, ee), N, wt); m.quad(P(0, y + t, ee), P(W, y + t, ee), P(W, y + t, 0), P(0, y + t, 0), U, wt); m.quad(P(0, y, ee), P(W, y, ee), P(W, y, 0), P(0, y, 0), U * -1, wt); }
    }
    if (front) { double c = .12, e = .11; m.quad(P(c, y0 + .1, e), P(c + .1, y0 + .1, e), P(c + .1, y1, e), P(c, y1, e), N, CLUT); m.quad(P(c, y0 + .1, 0), P(c, y0 + .1, e), P(c, y1, e), P(c, y1, 0), T * -1, CLUT); m.quad(P(c + .1, y0 + .1, 0), P(c + .1, y0 + .1, e), P(c + .1, y1, e), P(c + .1, y1, 0), T, CLUT); }
  }
  void wall(V2 a, V2 b, double y0, double y1, uint32_t fl) {
    V2 d = b - a; double W = len(d); V3 N{d.z / W, 0, -d.x / W}; if (fl & 2) return;
    double bay = h.style >= 8 ? 3.1 : h.style == 2 ? 1.9 : h.style == 3 ? 5 : h.style == 1 || h.style == 4 ? 2.05 : h.style == 5 ? 1.6 : 2.3 + .6 * fmod(h.num * .618034, 1.); int nb = max(1, (int)floor(W / bay + .35)); bool blank = (fl & 1) || W < 1.7 || h.style == 6 || h.style == 7 || (h.style >= 8 && h.lod > 1) || (h.style == 3 && fmod(h.num * .37, 1.) < .5);
    if (!blank && (h.lod == 0 || h.style >= 8) && h.style != 5 && h.style != 3 && h.floors < 14) { facade(a, b, h.y0, y1, h.floors, nb, fl & 4); return; }
    double s = 3. * h.floors / (y1 - h.y0); int ty = blank ? wt : h.style == 5 ? GLASS : WALL;
    m.quad(up(a, y0), up(b, y0), up(b, y1), up(a, y1), N, ty, 0, (y0 - h.y0) * (blank ? 1 : s), blank ? W : nb * 2.5, (y1 - h.y0) * (blank ? 1 : s));
  }
  // ---- roofs
  struct Plane { V2 a, n; double off, s; bool eave; };                             // height above the eaves: s * distance inside the wall line
  bool pitched(const vector<Ring>& rs) {
    const Poly& p = rs[0].p; const vector<uint32_t>& fl = rs[0].f;
    int n = p.size(); double sl = h.slope; double oh = h.lod == 3 ? .25 : (h.style == 4 || h.style == 1 ? .65 : .45); if (h.style == 7) oh = .15;
    if (rs.size() > 1 || !convex(p) || n > 9) return skeleton(rs, sl, oh);
    int lf = -1; double lb = -1; for (int i = 0; i < n; i++) { double l = len(p[(i + 1) % n] - p[i]) * ((fl[i] & 1) ? .35 : 1) * ((fl[i] & 4) ? 1.6 : 1); if (l > lb) lb = l, lf = i; }
    vector<int> eave(n, 1); int np = 0; for (int i = 0; i < n; i++) np += fl[i] & 1; bool gab = g.p(.25);
    if (n == 4) { for (int i = 0; i < 4; i++) { bool ends = (i - lf) & 1; if (ends && ((fl[i] & 1) || gab)) eave[i] = 0; } }
    else if (np && np < n - 1) for (int i = 0; i < n; i++) if ((fl[i] & 1) && i != lf) { eave[i] = 0; }
    { int ne = 0; for (int e : eave) ne += e; if (ne < 2) std::fill(eave.begin(), eave.end(), 1); }
    auto P = [&](int i) { return p[(i + n) % n]; }; vector<double> of(n); for (int i = 0; i < n; i++) of[i] = (fl[i] & 1) ? (eave[i] ? .05 : 0.02) : eave[i] ? oh : min(oh, .25);
    Poly q = offset(p, of); if (q.empty() || !simple(q)) { q = p; std::fill(of.begin(), of.end(), 0.); }
    vector<Plane> pl(n); for (int i = 0; i < n; i++) { V2 d = P(i + 1) - P(i); double l = len(d); pl[i] = {P(i), V2{-d.z / l, d.x / l}, of[i], sl, (bool)eave[i]}; }
    auto zz = [&](int i, V2 x) { return pl[i].s * dot(x - pl[i].a, pl[i].n); }; auto env = [&](V2 x) { double v = 1e9; for (int i = 0; i < n; i++) if (eave[i]) v = min(v, zz(i, x)); return v; };
    // limit the ridge: flatter slope when the house is deep
    double hm = 0; vector<Poly> F(n);
    for (int pass = 0; pass < 2; pass++) {
      hm = 0; for (int i = 0; i < n; i++) { F[i].clear(); if (!eave[i]) continue; Poly c = q; for (int j = 0; j < n && c.size() > 2; j++) if (j != i && eave[j]) { Poly o; for (size_t k = 0; k < c.size(); k++) { V2 A = c[k], B = c[(k + 1) % c.size()]; double fa = zz(j, A) - zz(i, A), fb = zz(j, B) - zz(i, B); if (fa >= 0) o.push_back(A); if ((fa > 0 && fb < 0) || (fa < 0 && fb > 0)) o.push_back(A + (B - A) * (fa / (fa - fb))); } c = o; } if (c.size() > 2 && fabs(area(c)) > 1e-3) { F[i] = c; for (auto x : c) hm = max(hm, zz(i, x)); } }
      if (pass || hm <= 3.6) break; for (auto& x : pl) x.s *= 3.6 / hm;
    }
    double y = top;
    for (int i = 0; i < n; i++) if (F[i].size() > 2) { V2 d = P(i + 1) - P(i); double l = len(d); d = d * (1 / l); double s = pl[i].s; V3 nn = norm(V3{-pl[i].n.x * s, 1, -pl[i].n.z * s}); vector<V3> f; for (auto x : F[i]) f.push_back(up(x, y + zz(i, x))); double c = 1 / sqrt(1 + s * s); m.face(f, nn, rt, up(P(i), y), V3{d.x, 0, d.z}, V3{pl[i].n.x * c, s * c, pl[i].n.z * c}); }
    // gable walls, eaves boards
    for (int i = 0; i < n; i++) {
      V2 a = P(i), b = P(i + 1), d = b - a; double l = len(d); V3 N{d.z / l, 0, -d.x / l};
      auto line = [&](V2 A, V2 B) { vector<double> t{0, 1}; V2 D = B - A; for (int j = 0; j < n; j++) for (int k = j + 1; k < n; k++) if (eave[j] && eave[k]) { double f0 = zz(j, A) - zz(k, A), f1 = zz(j, B) - zz(k, B); if (f0 * f1 < 0) { double s = f0 / (f0 - f1); if (fabs(zz(j, A + D * s) - env(A + D * s)) < 1e-6) t.push_back(s); } } std::sort(t.begin(), t.end()); vector<V3> o; for (double s : t) { V2 x = A + D * s; o.push_back(up(x, y + env(x))); } return o; };
      if (!eave[i]) { auto o = line(a, b); vector<V3> f{up(a, y), up(b, y)}; for (int k = o.size() - 1; k >= 0; k--) f.push_back(o[k]); vector<V3> r; for (auto& v : f) if (r.empty() || dot(v - r.back(), v - r.back()) > 1e-6) r.push_back(v); if (r.size() > 2) m.face(r, N, wt, up(a, y), V3{d.x / l, 0, d.z / l}, V3{0, 1, 0}); }
      if (h.lod <= 1 && of[i] > .1) { auto o = line(q[i], q[(i + 1) % n]); double t = .17; for (size_t k = 0; k + 1 < o.size(); k++) { V3 A = o[k], B = o[k + 1], dn{0, -t, 0}; m.quad(A + dn, B + dn, B, A, N, CLUT, 0, 0, len(b - a), t); }
        if (eave[i]) m.quad(up(q[i], o[0].y - t), up(q[(i + 1) % n], o.back().y - t), up(b, y - .02), up(a, y - .02), {0, -1, 0}, BLANK, 0, 0, l, of[i]); }
    }
    if (h.lod <= 2) chimneys(p, [&](V2 x) { return y + env(x); });
    return true;
  }
  bool skeleton(const vector<Ring>& rs, double sl, double oh) {
    const Poly& p = rs[0].p; vector<Poly> q; bool ok = true; for (auto& r : rs) { q.push_back(offset(r.p, oh)); if (q.back().empty() || !simple(q.back())) ok = false; }
    if (!ok) { oh = 0; for (size_t k = 0; k < rs.size(); k++) { q[k] = rs[k].p; if (!simple(q[k])) return false; } }
    CGAL::Polygon_2<K> poly; for (auto v : q[0]) poly.push_back(K::Point_2(v.x, v.z)); if (!poly.is_simple() || !poly.is_counterclockwise_oriented()) return false; CGAL::Polygon_with_holes_2<K> pwh(poly);
    for (size_t k = 1; k < q.size(); k++) { CGAL::Polygon_2<K> h_; for (auto v : q[k]) h_.push_back(K::Point_2(v.x, v.z)); if (!h_.is_simple()) return false; if (h_.is_counterclockwise_oriented()) h_.reverse_orientation(); pwh.add_hole(h_); }
    auto ss = q.size() > 1 ? CGAL::create_interior_straight_skeleton_2(pwh) : CGAL::create_interior_straight_skeleton_2(poly.vertices_begin(), poly.vertices_end(), K()); if (!ss) return false;
    double tm = 0; for (auto v = ss->vertices_begin(); v != ss->vertices_end(); ++v) tm = max(tm, (double)v->time()); if (rs.size() > 1 && tm > 15) return false; if (tm * sl > 3.8) sl = 3.8 / tm; double y = top - oh * sl;
    for (auto f = ss->faces_begin(); f != ss->faces_end(); ++f) {
      auto e0 = f->halfedge(); auto e = e0; while (e->is_bisector()) { e = e->next(); if (e == e0) break; } V2 b{e->vertex()->point().x(), e->vertex()->point().y()}, a{e->opposite()->vertex()->point().x(), e->opposite()->vertex()->point().y()}; V2 d = b - a; double l = len(d); d = d * (1 / l); V2 in{-d.z, d.x};
      vector<V3> o; auto s = e; do { auto v = s->vertex(); o.push_back({v->point().x(), y + (double)v->time() * sl, v->point().y()}); s = s->next(); } while (s != e);
      double c = 1 / sqrt(1 + sl * sl); m.face(o, norm(V3{-in.x * sl, 1, -in.z * sl}), rt, up(a, y), V3{d.x, 0, d.z}, V3{in.x * c, sl * c, in.z * c});
    }
    for (size_t w = 0; w < rs.size(); w++) { const Poly &pp = rs[w].p, &qq = q[w]; int n = pp.size(); if (h.lod <= 1 && oh > 0) for (int i = 0; i < n; i++) { V2 a = qq[i], b = qq[(i + 1) % n], d = b - a; double l = len(d); V3 N{d.z / l, 0, -d.x / l}; double t = .17; m.quad(up(a, y - t), up(b, y - t), up(b, y), up(a, y), N, CLUT, 0, 0, l, t); m.quad(up(a, y - t), up(b, y - t), up(pp[(i + 1) % n], top - .02), up(pp[i], top - .02), {0, -1, 0}, wt, 0, 0, l, oh); } }
    if (h.lod <= 2) chimneys(p, [&](V2 x) { double e = edgeDist(p, x); for (size_t w = 1; w < rs.size(); w++) e = min(e, inside(rs[w].p, x) ? -5. : edgeDist(rs[w].p, x)); return e < .7 ? -1e6 : top + min(e, tm) * sl; });
    return true;
  }
  template <class F> void chimneys(const Poly& p, F hgt) {
    V2 d = p[1] - p[0]; d = d * (1 / len(d)); double A = fabs(area(p)); int k = h.style == 7 ? 0 : h.lod == 2 ? (g.p(.7) ? 1 : 0) : (int)min(5., 1 + A / 95 + g.f()); V2 lo{1e9, 1e9}, hi{-1e9, -1e9}; for (auto v : p) lo = {min(lo.x, v.x), min(lo.z, v.z)}, hi = {max(hi.x, v.x), max(hi.z, v.z)};
    for (int i = 0; i < k; i++) for (int t = 0; t < 20; t++) { V2 c{g.r(lo.x, hi.x), g.r(lo.z, hi.z)}; if (!inside(p, c) || edgeDist(p, c) < .7) continue; double y = hgt(c); if (y < -1e5) continue; double w = g.r(.24, .42), l = w * g.r(1, 2.4), q = g.r(1.0, 1.9); m.box(c, d, l, w, y - .6, y + q, BLANK, CLUT); if (h.lod <= 1) { if (g.p(.6)) m.box(c, d, l + .08, w + .08, y + q, y + q + .1, CLUT, CLUT); if (g.p(.5)) m.cyl(c, .11, y + q, y + q + g.r(.4, .9), 6, METAL, METAL); } break; }
    if (h.lod <= 1 && h.style < 7) { int nd = g.p(.75) ? 1 + int(g.f() * 3.2) : 0; for (int i = 0; i < nd; i++) for (int t = 0; t < 12; t++) { V2 c{g.r(lo.x, hi.x), g.r(lo.z, hi.z)}; if (!inside(p, c) || edgeDist(p, c) < .4 || hgt(c) < -1e5) continue; dish(c, hgt(c) - .1, g.r(.35, .55)); break; } }
    if (h.lod <= 1 && h.style < 7 && A > 60 && g.p(.45)) for (int t = 0; t < 10; t++) { V2 c{g.r(lo.x, hi.x), g.r(lo.z, hi.z)}; if (!inside(p, c) || edgeDist(p, c) < 1.6 || hgt(c) < -1e5) continue; double y = hgt(c); m.box(c, d, .55, .4, y - .4, y + .22, METAL, GLASS); break; }   // roof window
  }
  void dish(V2 c, double y, double r) {                                             // satellite dish: Turksat stands at azimuth 160, 41 degrees up
    bool tk = g.p(.78); double az = (tk ? 160 : 203) * M_PI / 180 + g.r(-.03, .03), el = (tk ? 41 : 38) * M_PI / 180 - .38; V3 f{sin(az) * cos(el), sin(el), -cos(az) * cos(el)}; double py = y + g.r(.7, 1.3); m.cyl(c, .035, y - .2, py, 4, METAL, -1);
    V3 o{c.x + f.x * .1, py, c.z + f.z * .1}, s = norm(cross(f, {0, 1, 0})), t = cross(s, f); int n = h.lod == 0 ? 14 : 8; uint32_t k = m.v(o, f, 0, 0); for (int j = 0; j < n; j++) { double a = 2 * M_PI * j / n; V3 q = o + s * (r * cos(a)) + t * (r * 1.08 * sin(a)) + f * (r * .32); m.v(q, norm(f - (s * cos(a) + t * sin(a)) * .5), 0, 0); }
    for (int j = 0; j < n; j++) m.tri(k, k + 1 + (j + 1) % n, k + 1 + j, METAL); if (h.lod == 0) { V3 a = o + t * (-r) + f * (r * .3), b = o + f * (r * 1.15); V3 w = s * .015; m.quad(a - w, a + w, b + w, b - w, norm(cross(w, b - a)), METAL); V2 bb{b.x, b.z}; m.box(bb, {1, 0}, .05, .05, b.y - .05, b.y + .05, METAL, METAL); }
  }
  void slab(const vector<Poly>& rs, double y, int ty) {                             // level polygon with holes, facing up
    typedef CGAL::Triangulation_vertex_base_with_info_2<int, K> Vb; typedef CGAL::Constrained_triangulation_face_base_2<K> Fb; typedef CGAL::Triangulation_data_structure_2<Vb, Fb> Tds; typedef CGAL::Constrained_Delaunay_triangulation_2<K, Tds, CGAL::Exact_predicates_tag> CDT;
    CDT t; for (auto& r : rs) { vector<CDT::Vertex_handle> v; for (auto& p : r) { v.push_back(t.insert(K::Point_2(p.x, p.z))); v.back()->info() = -1; } for (size_t i = 0; i < v.size(); i++) if (v[i] != v[(i + 1) % v.size()]) t.insert_constraint(v[i], v[(i + 1) % v.size()]); }
    std::unordered_map<CDT::Face_handle, bool> dm; boost::associative_property_map<std::unordered_map<CDT::Face_handle, bool>> pm(dm); CGAL::mark_domain_in_triangulation(t, pm);
    for (auto v = t.finite_vertices_begin(); v != t.finite_vertices_end(); ++v) v->info() = m.v({v->point().x(), y, v->point().y()}, {0, 1, 0}, v->point().x(), v->point().y());
    for (auto f = t.finite_faces_begin(); f != t.finite_faces_end(); ++f) if (get(pm, f)) m.tri(f->vertex(0)->info(), f->vertex(2)->info(), f->vertex(1)->info(), ty);
  }
  void flat(vector<Ring>& rs) {
    const Poly& p = rs[0].p; double A = fabs(area(p)), hp = h.lod >= 3 ? 0 : h.style == 7 ? 0 : g.r(.45, 1.1), w = .2; if (h.floors > 12) hp = 1.4; vector<Poly> in(rs.size()); bool ok = hp > 0;
    if (ok) for (size_t k = 0; k < rs.size() && ok; k++) { in[k] = offset(rs[k].p, -w); ok = !in[k].empty() && simple(in[k]); if (ok && k == 0 && fabs(area(in[0])) < .5 * A) ok = false; }
    double yr = ok ? top - hp : top;
    if (ok) for (size_t k = 0; k < rs.size(); k++) { int n = in[k].size(); for (int i = 0; i < n; i++) { V2 a = rs[k].p[i], b = rs[k].p[(i + 1) % n], c = in[k][(i + 1) % n], d = in[k][i], e = c - d; double l = len(e); m.quad(up(a, top), up(b, top), up(c, top), up(d, top), {0, 1, 0}, CLUT, 0, 0, l, w); m.quad(up(d, yr), up(c, yr), up(c, top), up(d, top), {-e.z / l, 0, e.x / l}, BLANK, 0, 0, l, hp); } }
    vector<Poly> sl; for (size_t k = 0; k < rs.size(); k++) sl.push_back(ok ? in[k] : rs[k].p); slab(sl, yr, h.style == 3 ? METAL : h.style == 8 ? LEAD : FLAT);
    if (h.lod == 3 && !(A > 90 && g.p(.35))) return; if (h.style >= 7) return; clutter(ok ? in[0] : p, rs, yr, A);
  }
  void clutter(const Poly& p, vector<Ring>& rs, double y, double A) {
    int li = 0; double ll = 0; for (size_t i = 0; i < p.size(); i++) { double l = len(p[(i + 1) % p.size()] - p[i]); if (l > ll) ll = l, li = i; } V2 d = (p[(li + 1) % p.size()] - p[li]) * (1 / ll), e{-d.z, d.x}; V2 lo{1e9, 1e9}, hi{-1e9, -1e9}; for (auto v : p) { V2 q{dot(v, d), dot(v, e)}; lo = {min(lo.x, q.x), min(lo.z, q.z)}; hi = {max(hi.x, q.x), max(hi.z, q.z)}; }
    vector<std::array<double, 4>> used;
    auto put = [&](double hx, double hz, V2& c) { for (int t = 0; t < 26; t++) { V2 q{g.r(lo.x, hi.x), g.r(lo.z, hi.z)}; c = d * q.x + e * q.z; bool ok = true; for (int k = 0; k < 4 && ok; k++) { V2 z = c + d * ((k & 1) ? hx : -hx) + e * ((k & 2) ? hz : -hz); ok = inside(p, z); for (size_t r = 1; r < rs.size() && ok; r++) ok = !inside(rs[r].p, z); } if (ok) ok = edgeDist(p, c) > min(hx, hz) + .1; for (auto& u : used) if (ok && fabs(u[0] - q.x) < u[2] + hx + .25 && fabs(u[1] - q.z) < u[3] + hz + .25) ok = false; if (ok) { used.push_back({q.x, q.z, hx, hz}); return true; } } return false; };
    V2 c; bool far = h.lod == 3; double yt = y;
    if (h.floors >= 2 && A > 45) { double hx = g.r(1.5, 2.6), hz = g.r(1.2, 1.7), hh = g.r(2.2, 2.9); if (A > 500) hx *= 1.7, hz *= 1.8, hh = 3.4; if (put(hx, hz, c)) { m.box(c, d, hx, hz, y, y + hh, BLANK, FLAT); if (h.lod <= 1) { m.box(c, d, hx + .2, hz + .2, y + hh, y + hh + .14, CLUT, FLAT); V2 a = c - e * (hz + .012); m.quad(up(a - d * .45, y), up(a + d * .45, y), up(a + d * .45, y + 2), up(a - d * .45, y + 2), {-e.x, 0, -e.z}, CLUT); if (g.p(.45)) { V2 t = c + d * (hx * .3); double r = g.r(.5, .75); m.cyl(t, r, y + hh + .14, y + hh + .14 + r * 2.1, 12, CLUT, CLUT); } if (g.p(.5)) dish(c - d * (hx * .5), y + hh, g.r(.4, .6)); } } }
    if (far) return;
    if (A > 420 && h.floors > 3) { int k = min(6., A / 350); for (int i = 0; i < k; i++) { double hx = g.r(1., 2.4), hz = g.r(.8, 1.5); if (put(hx, hz, c)) { m.box(c, d, hx, hz, y + .25, y + g.r(1.6, 2.4), METAL, METAL); } } if (h.lod <= 1) for (int i = 0; i < k; i++) { double hx = g.r(2, 6), hz = .3; if (put(hx, hz, c)) m.box(c, d, hx, hz, y + .3, y + .85, METAL, METAL); } }
    if (h.lod == 2) { if (g.p(.5) && put(.5, .5, c)) m.box(c, d, .45, .3, y, y + g.r(1, 1.8), BLANK, CLUT); return; }
    int nc = int(1 + A / 110 + g.f()); for (int i = 0; i < min(nc, 7); i++) if (put(.55, .45, c)) { double q = g.r(.9, 1.8), w = g.r(.22, .38), l = w * g.r(1, 2.2); m.box(c, d, l, w, y, y + q, BLANK, CLUT); if (g.p(.5)) m.cyl(c, .1, y + q, y + q + g.r(.3, .8), 6, METAL, METAL); }
    int nd = int(g.f() * 3.6 + A / 300); for (int i = 0; i < min(nd, 8); i++) if (put(.6, .6, c)) dish(c, y, g.r(.4, .65));
    int na = int(g.f() * 3 + A / 200); for (int i = 0; i < min(na, 9); i++) if (put(.45, .25, c)) m.box(c, d, .42, .18, y + .12, y + .75, CLUT, CLUT);
    if (g.p(.35)) { int k = 1 + g.f() * 2.5; for (int i = 0; i < k; i++) if (put(.7, .7, c)) { double r = g.r(.45, .65); m.cyl(c, r, y + .2, y + .2 + r * 2.2, 12, CLUT, CLUT); } }
    if (g.p(.12) && put(1.3, .9, c)) { V2 a = c - d - e * .7, b = c + d - e * .7, a2 = c - d + e * .5, b2 = c + d + e * .5; m.quad(up(a, y + .3), up(b, y + .3), up(b2, y + 1.3), up(a2, y + 1.3), norm(V3{-e.x, 1.2, -e.z}), GLASS); m.box(c + e * .62, d, 1., .22, y + 1.2, y + 1.65, METAL, METAL); }   // solar water heater
    if (A > 80 && h.floors >= 3 && g.p(.2)) { double hx = min(5.5, (hi.x - lo.x) * .32), hz = min(4., (hi.z - lo.z) * .32), hh = 2.7; if (hx > 1.8 && hz > 1.5 && put(hx, hz, c)) {   // terrace restaurant: posts, roof, glass
      for (int k = 0; k < 4; k++) m.box(c + d * ((k & 1) ? hx - .08 : .08 - hx) + e * ((k & 2) ? hz - .08 : .08 - hz), d, .06, .06, y, y + hh, METAL, METAL); m.box(c, d, hx + .3, hz + .3, y + hh, y + hh + .12, CLUT, FLAT); V2 q[4] = {c - d * hx - e * hz, c + d * hx - e * hz, c + d * hx + e * hz, c - d * hx + e * hz}; m.quad(up(q[0], y + hh - .01), up(q[1], y + hh - .01), up(q[2], y + hh - .01), up(q[3], y + hh - .01), {0, -1, 0}, CLUT);
      if (g.p(.6)) for (int k = 0; k < 4; k++) { V2 a = q[k], b = q[(k + 1) % 4], w = b - a; double l = len(w); m.quad(up(a, y + .1), up(b, y + .1), up(b, y + hh - .1), up(a, y + hh - .1), {w.z / l, 0, -w.x / l}, GLASS, 0, .6, max(1., round(l / 2.5)) * 2.5, 2.6); } } }
  }
  void build() {
    m.num = h.num; wt = h.style >= 8 ? STONE : BLANK; rt = h.style == 8 ? LEAD : TILE; g.s = 0x9E3779B97F4A7C15ull * (h.num + 77); for (int i = 0; i < 5; i++) g.f(); top = h.y0 + h.H; Poly p = R[0].p;
    if (h.style == 6) { top = h.y0 + max(3.f, min(h.H, 6.f)); vector<V3> f, f2; for (auto v : p) f.push_back(up(v, top)), f2.push_back(up(v, top - .25)); m.face(f, {0, 1, 0}, FLAT, {0, 0, 0}, {1, 0, 0}, {0, 0, 1}); m.face(f2, {0, -1, 0}, CLUT, {0, 0, 0}, {1, 0, 0}, {0, 0, 1}); for (size_t i = 0; i < p.size(); i++) { V2 a = p[i], b = p[(i + 1) % p.size()], d = b - a; double l = len(d); m.quad(up(a, top - .25), up(b, top - .25), up(b, top), up(a, top), {d.z / l, 0, -d.x / l}, CLUT, 0, 0, l, .25); V2 in = a + (d * (1 / l) + V2{-d.z / l, d.x / l}) * .3; m.box(in, {1, 0}, .09, .09, h.yb, top - .25, METAL, METAL); } return; }
    bool setb = h.lod <= 1 && h.style < 8 && h.floors >= 3 && h.style != 5 && h.style != 3 && R.size() == 1 && fmod(h.num * .7548, 1.) < (h.style == 4 ? .9 : .5);        // upper floors overhang the street
    Poly low = p; double fhh = h.H / h.floors; if (setb) { vector<double> o(p.size(), 0.); bool any = false; for (size_t i = 0; i < p.size(); i++) if ((R[0].f[i] & 5) == 4 && len(p[(i + 1) % p.size()] - p[i]) > 3.5) o[i] = h.style == 4 ? -.9 : -.65, any = true; Poly q = any ? offset(p, o) : Poly(); if (q.empty() || !simple(q)) setb = false; else low = q; }
    if (setb) {
      double ys = h.y0 + fhh, H0 = h.H; uint32_t fl = h.floors; float yb = h.yb; int n = p.size(); vector<V3> so;
      h.floors = 1; for (int i = 0; i < n; i++) wall(low[i], low[(i + 1) % n], yb, ys, R[0].f[i] & ~2u);
      for (int i = 0; i < n; i++) if (len(low[i] - p[i]) > .01 || len(low[(i + 1) % n] - p[(i + 1) % n]) > .01) m.quad(up(p[i], ys), up(p[(i + 1) % n], ys), up(low[(i + 1) % n], ys), up(low[i], ys), {0, -1, 0}, BLANK);
      h.floors = fl - 1; float oy = h.y0; h.y0 = ys; h.yb = ys; for (int i = 0; i < n; i++) wall(p[i], p[(i + 1) % n], ys, top, R[0].f[i] & ~4u); h.y0 = oy; h.yb = yb; h.floors = fl; (void)H0;
    } else for (auto& r : R) for (size_t i = 0; i < r.p.size(); i++) wall(r.p[i], r.p[(i + 1) % r.p.size()], h.yb, top, r.f[i]);
    if (h.roof && pitched(R)) return;
    flat(R);
  }
};
template <class T> static vector<T> rd(FILE* f, size_t n) { vector<T> v(n); if (fread(v.data(), sizeof(T), n, f) != n) exit(3); return v; }
int main(int c, char** a) {
  FILE* f = fopen(a[1], "rb"); uint32_t n = rd<uint32_t>(f, 1)[0]; auto H = rd<Head>(f, n); uint32_t nr = rd<uint32_t>(f, 1)[0]; auto rs = rd<uint32_t>(f, nr); uint32_t np = rd<uint32_t>(f, 1)[0]; auto P = rd<V2>(f, np); auto F = rd<uint32_t>(f, np); fclose(f);
  vector<uint32_t> r0(n + 1, 0), p0(nr + 1, 0); for (uint32_t i = 0; i < n; i++) r0[i + 1] = r0[i] + H[i].nr; for (uint32_t i = 0; i < nr; i++) p0[i + 1] = p0[i] + rs[i];
  size_t cap = c > 3 ? atol(a[3]) : 2000000; const int TH = 12; const uint32_t B = 256; vector<Mesh> out((n + B - 1) / B); vector<std::thread> th; std::atomic<uint32_t> next{0};
  for (int t = 0; t < TH; t++) th.emplace_back([&] { for (uint32_t b; (b = next++) < out.size();) { Builder w; for (uint32_t i = b * B; i < min(n, (b + 1) * B); i++) { w.h = H[i]; w.R.clear(); for (uint32_t r = r0[i]; r < r0[i + 1]; r++) { Ring q; q.p.assign(P.begin() + p0[r], P.begin() + p0[r + 1]); q.f.assign(F.begin() + p0[r], F.begin() + p0[r + 1]); w.R.push_back(q); } w.build(); } out[b] = std::move(w.m); } });
  for (auto& t : th) t.join();
  for (auto& o : out) {                                                        // triangles without area (parts squeezed to nothing) go
    size_t n = 0; for (size_t k = 0; k < o.t.size(); k++) { double v[3][3]; for (int c = 0; c < 3; c++) for (int j = 0; j < 3; j++) v[c][j] = (float)o.p[3 * o.i[3 * k + c] + j]; double a[3], e[3]; for (int j = 0; j < 3; j++) a[j] = v[1][j] - v[0][j], e[j] = v[2][j] - v[0][j];
      double x = a[1] * e[2] - a[2] * e[1], y = a[2] * e[0] - a[0] * e[2], z = a[0] * e[1] - a[1] * e[0]; if (x * x + y * y + z * z < 4e-14) continue; for (int c = 0; c < 3; c++) o.i[3 * n + c] = o.i[3 * k + c]; o.t[n++] = o.t[k]; } o.i.resize(3 * n); o.t.resize(n); }
  size_t tt = 0, byType[16] = {0}, byLod[4] = {0}; for (auto& m : out) for (uint32_t t : m.t) byType[t & 15]++, byLod[H[(t >> 4) - 1].lod]++, tt++;
  int file = 0; for (size_t b = 0; b < out.size();) {
    size_t e = b, vt = 0, tr = 0; while (e < out.size() && (e == b || tr + out[e].t.size() <= cap)) vt += out[e].p.size() / 3, tr += out[e].t.size(), e++;
    std::string name = std::string(a[2]) + std::to_string(file++) + ".rtm"; FILE* o = fopen((name + ".part").c_str(), "wb"); if (!o) return 4; uint32_t hd[3] = {(uint32_t)vt, (uint32_t)tr, 7}; fwrite("RTM1", 1, 4, o); fwrite(hd, 4, 3, o);
    for (size_t k = b; k < e; k++) fwrite(out[k].p.data(), 4, out[k].p.size(), o); for (size_t k = b; k < e; k++) fwrite(out[k].n.data(), 4, out[k].n.size(), o); for (size_t k = b; k < e; k++) fwrite(out[k].u.data(), 4, out[k].u.size(), o);
    uint32_t base = 0; for (size_t k = b; k < e; k++) { for (auto& i : out[k].i) i += base; fwrite(out[k].i.data(), 4, out[k].i.size(), o); base += out[k].p.size() / 3; } for (size_t k = b; k < e; k++) fwrite(out[k].t.data(), 4, out[k].t.size(), o); if (fclose(o) || rename((name + ".part").c_str(), name.c_str())) return 5; printf("chunk %d: %zu vertices, %zu triangles\n", file - 1, vt, tr); b = e;
  }
  for (int k = file; k < 99; k++) remove((std::string(a[2]) + std::to_string(k) + ".rtm").c_str());                 // chunks of an earlier, bigger build
  printf("total %zu triangles; by lod %zu %zu %zu %zu; by type", tt, byLod[0], byLod[1], byLod[2], byLod[3]); for (int i = 0; i < 16; i++) if (byType[i]) printf(" %d:%zu", i, byType[i]); puts("");
}
