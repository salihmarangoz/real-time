#include "bolt.h"

namespace sky {
namespace {
struct Rng {                                                          // small and the same on every machine
  uint32_t s; float u() { s = s * 747796405u + 2891336453u; uint32_t w = ((s >> ((s >> 28u) + 4u)) ^ s) * 277803737u; return float(((w >> 22u) ^ w) >> 8) / 16777216.f; }
  float n() { return std::sqrt(-2 * std::log(1 - u() * .999999f)) * std::cos(2 * kPi * u()); }
  float exp() { return -std::log(1 - u() * .999999f); }
};
// Direction of a discharge along its way. Measured channels turn by about 16 degrees on average whatever the length of the
// pieces one looks at, so every octave of length gets kinks (not waves) of the same size.
struct Walk {
  static const int K = 9; f3 g[K]; float left[K], len[K]; Rng& r; float amp, tall;      // tall: strength of kinks up and down against those to the sides. Less than 1 for upright channels, whose way is that; a level branch would look like a cable
  Walk(Rng& r_, float finest, float amp_, float tall_ = .6f) : r(r_), amp(amp_), tall(tall_) { for (int k = 0; k < K; k++) { len[k] = finest * float(1 << k); g[k] = pick(k); left[k] = len[k] * r.u() * 2; } }
  f3 pick(int k) { return f3(r.n(), r.n() * tall, r.n()) * (amp * (k == 0 ? .7f : k >= 7 ? .75f : 1.f)); }
  f3 step(f3 axis, float ds, int from = 0) { f3 d = axis; for (int k = from; k < K; k++) { left[k] -= ds; if (left[k] < 0) { g[k] = pick(k); left[k] = len[k] * (.3f + r.exp() * .8f); } d += g[k]; } return norm(d); }
};
f3 sideways(Rng& r, f3 d);
// Halves the pieces of a line until none is longer than finest: the same path, with new kinks of the usual 16 degrees. mark: a node to keep track of
std::vector<Node> sharpen(std::vector<Node> v, float finest, Rng& r, size_t* mark = nullptr) {
  for (bool more = true; more;) { more = false; std::vector<Node> o; size_t at = 0; for (size_t i = 0; i < v.size(); i++) { if (mark && i == *mark) at = o.size(); o.push_back(v[i]); if (i + 1 == v.size()) break;
      const Node &a = v[i], &b = v[i + 1]; f3 e = b.p - a.p; float l = len(e); if (l > finest) { o.push_back({(a.p + b.p) * .5f + sideways(r, e / l) * (l * .085f * std::fabs(r.n())), (a.s + b.s) / 2, (a.w + b.w) / 2}); more = more || l > 2 * finest; } }
    if (mark) *mark = at; v = o; } return v;
}
f3 sideways(Rng& r, f3 d) { f3 a; do a = f3(r.n(), r.n(), r.n()) - d * dot(d, f3(r.n(), r.n(), r.n())); while (len(a) < .1f); a = a - d * dot(a, d); return norm(a); }

struct Maker {
  Rng r; Channel& c; float floor_, low, perArc; bool near, apart;      // low: branches that start in the cloud stay above; perArc: climb per metre of arc; near: livelier kinks; apart: see Stroke
  // A branch of length L that leaves parent at node i towards out: first at the angle 'open' from the parent, then bending to lie
  // 'lean' away from the straight way down (in the cloud: up). w: brightness at its root
  void branch(const std::vector<Node>& parent, size_t i, float L, float w, f3 out, float open, float lean, int depth) {
    const Node& a = parent[i]; const bool in = a.p.y > low; if (apart && !in) lean *= 1.3f; f3 pd = norm(parent[std::min(i + 3, parent.size() - 1)].p - parent[i ? i - 1 : 0].p); const f3 way(0, in ? 1.f : -1.f, 0); if (dot(pd, way) < 0) pd = -pd; pd = norm(pd + way * .5f); f3 flat = norm(out - pd * dot(out, pd));
    std::vector<Node> v{{a.p, a.s, w}}; Walk k(r, 4, near ? .24f : .20f, in || near ? 1.f : .6f); f3 p = a.p; const float ds = 3.5f; float l = 0; f3 d0 = norm(pd * std::cos(open) + flat * std::sin(open)), d1 = norm(way * std::cos(lean) + norm(f3(out.x, 0, out.z)) * std::sin(lean));
    while (l < L) { f3 on = norm(mix(d0, d1, sat(l / (30 + .3f * L)))), d = k.step(on, ds); if (apart) d = norm(d + on * std::max(.6f - dot(d, on), 0.f)); p += d * ds; l += ds; if (p.y < floor_ + 30 || (in && p.y < low + 60)) break; v.push_back({p, a.s + l * perArc, w}); }
    if (v.size() < 4) return; float n = float(v.size() - 1); for (size_t j = 0; j < v.size(); j++) v[j].w = w * std::pow(1 - .97f * j / n, .7f);
    c.line.push_back(v); if (depth <= 0) return; const std::vector<Node> me = v; float side = r.u() < .5f ? 1 : -1;
    for (float at = 25 + 45 * r.exp(); at < l * .9f; at += 28 + 75 * r.exp()) { size_t j = std::min(size_t(at / ds), me.size() - 1); side = -side; float t = side * (.6f + .7f * r.u()); f3 o(out.x * std::cos(t) - out.z * std::sin(t), 0, out.x * std::sin(t) + out.z * std::cos(t)); if (apart) { f3 e = me[j].p - a.p; e.y = 0; o = norm(o + e * (1 / (len(e) + 1))); }
      branch(me, j, (l - at) * (.15f + .6f * r.u() * r.u()) + 12, me[j].w * (.35f + .3f * r.u()), o, .5f + .4f * r.u(), lean * (.7f + .7f * r.u()), depth - 1); }
  }
};
}  // namespace

Channel makeChannel(const Stroke& s) {
  Channel c; Rng r{s.seed * 7919u + 17u}; for (int i = 0; i < 4; i++) r.u();
  if (s.ray) { std::vector<Node> v; for (float y = 0; y <= s.top - s.ground; y += 4) { if (y <= BASE - s.ground) c.airNodes = v.size() + 1; v.push_back({f3(s.x, s.ground + y, s.z), y, 1}); } c.perArc = 1; c.line.push_back(v); return c; }
  const float ds = 3, base = std::max(BASE - s.ground, 100.f); std::vector<Node> v; const f3 up(0, 1, 0); const bool cloud = s.from > 0;
  if (!cloud) {                                                        // the main channel, grown downwards like its leader and then turned round
    Walk k(r, 4, .235f); f3 p(0, base, 0); std::vector<f3> q{p}; while (p.y > 0) { f3 d = k.step(-up, ds); if (d.y > -.12f) d = norm(f3(d.x, -.12f, d.z)); p += d * ds; q.push_back(p); }
    // shear it so that it starts and ends where it should
    f3 e = q.back(); for (auto& a : q) { float t = 1 - a.y / base; a.x += (1 - t) * s.leanX - t * e.x; a.z += (1 - t) * s.leanZ - t * e.z; } q.back().y = 0;
    for (size_t i = q.size(); i-- > 0;) v.push_back({q[i] + f3(s.x, s.ground, s.z), 0, 1});
    float arc = 0; for (size_t i = 1; i < v.size(); i++) { arc += len(v[i].p - v[i - 1].p); v[i].s = arc; } c.perArc = base / arc; for (auto& a : v) a.s *= c.perArc;
  } else { v.push_back({f3(s.x, s.from, s.z), 0, 1}); c.perArc = .8f; }
  c.airNodes = v.size();
  const bool seen = cloud && s.in >= 0, spark = seen && s.top - s.from < 600;      // in vapour one sees all of it. A short one, a spark, is seen from near: it gets the kinks and twigs of a channel below the cloud
  { Walk k(r, spark ? 4 : 12, .27f); f3 p = v.back().p, run = sideways(r, up); float ds2 = spark ? 3 : 7, S = v.back().s; while (p.y < s.top) { float h = sat((p.y - v[0].p.y) / std::max(1.f, s.top - v[0].p.y)); f3 d = k.step(norm(up + run * (.25f + .5f * h)), ds2); if (d.y < .1f) d = norm(f3(d.x, .1f, d.z)); p += d * ds2; S += ds2 * c.perArc; v.push_back({p, S, 1}); }
    if (cloud) { f3 e = v.back().p - f3(s.x + s.leanX, 0, s.z + s.leanZ); for (auto& a : v) { float t = (a.p.y - s.from) / (s.top - s.from); a.p.x -= e.x * t; a.p.z -= e.z * t; } } }      // a discharge inside the cloud ends where it's told to
  if (seen) { float all = s.top - s.from, end = std::min(.3f * all, 250.f); for (auto& a : v) a.w = .04f + .96f * smoother(0.f, end, std::min(a.p.y - s.from, s.top - a.p.y)); }      // and it thins out at both ends instead of being cut off
  c.line.push_back(v); Maker m{r, c, s.ground, cloud ? 0.f : BASE, c.perArc, s.finest < 3, s.apart}; const std::vector<Node> main = v;
  if (s.branches > 0) {
    if (!cloud) {                                                      // a tree upside down: long limbs high up, spreading to all sides, twigs everywhere
      int n = int((8 + 5 * r.u()) * s.branches + .5f); float az = r.u() * 6.28f;
      for (int i = 0; i < n; i++) { float h = base * (.16f + .80f * std::pow((i + r.u()) / n, .8f)); size_t j = 0; while (j + 1 < c.airNodes && main[j].p.y - s.ground < h) j++;
        float big = r.u(), L = h * (.12f + .75f * big * big); az += 2.4f + .9f * r.n(); f3 out(std::cos(az), 0, std::sin(az)); m.branch(main, j, L, .08f + .26f * std::sqrt(sat(L / 650)), out, .95f - .35f * big, .42f + .25f * r.u(), L > 260 ? 3 : L > 90 ? 2 : 1); }
      n = int(16 * s.branches); for (int i = 0; i < n; i++) { size_t j = size_t((c.airNodes - 2) * (.05f + .93f * r.u())); az += 2.4f + r.n(); m.branch(main, j, 18 + 60 * r.exp(), .05f + .05f * r.u(), f3(std::cos(az), 0, std::sin(az)), .9f, .7f, 0); } }
    if (spark) { int n = int(10 * s.branches); float az = r.u() * 6.28f; for (int i = 0; i < n; i++) { size_t j = size_t((main.size() - 1) * (.12f + .7f * (i + r.u()) / n)); az += 2.4f + .6f * r.n(); m.branch(main, j, 40 + 130 * r.u(), main[j].w * (.25f + .3f * r.u()), f3(std::cos(az), .2f, std::sin(az)), .8f, .9f, 1); } }
    int n = int((s.top - v[c.airNodes - 1].p.y) / 420 * s.branches); float az = r.u() * 6.28f;      // in the cloud: few, long, flat, away from each other
    for (int i = 0; i < n; i++) { size_t j = c.airNodes + size_t((main.size() - c.airNodes - 1) * (.05f + .9f * (i + r.u()) / n)); az += 2.4f + .5f * r.n(); m.branch(main, j, 350 + 1100 * r.u(), .3f + .3f * r.u(), f3(std::cos(az), .12f + .3f * r.u(), std::sin(az)), .8f, 1.35f, 2); }
  }
  for (auto& l : c.line) { float g = 0, to = 0; int left = 0; for (auto& a : l) { if (left-- <= 0) { to = .28f * r.n(); left = 2 + int(6 * r.exp()); } g += (to - g) * .35f; a.w *= std::exp(g); } }      // hot and faint spots
  Rng q{s.seed * 104729u + 5u}; size_t last = c.airNodes - 1; for (size_t i = 0; i < c.line.size(); i++) c.line[i] = sharpen(c.line[i], s.finest, q, i ? nullptr : &last); c.airNodes = last + 1;
  return c;
}
f3 Channel::at(float s, float smooth) const {
  if (smooth > 0) { f3 q; float n = 0; for (int i = -12; i <= 12; i++) { float x = i / 12.f, k = 1 - x * x; q += at(s + x * smooth, 0) * k; n += k; } return q / n; }
  auto& v = line[0]; size_t a = 0, b = v.size() - 1; if (s <= 0) return v[0].p; if (s >= v[b].s) return v[b].p; while (b - a > 1) { size_t m = (a + b) / 2; (v[m].s <= s ? a : b) = m; }
  return mix(v[a].p, v[b].p, (s - v[a].s) / std::max(1e-6f, v[b].s - v[a].s));
}
std::vector<Seg> Channel::fine() const { std::vector<Seg> o; for (auto& v : line) for (size_t i = 0; i + 1 < v.size(); i++) o.push_back({v[i].p, v[i + 1].p, v[i].s, v[i + 1].s, v[i].w, v[i + 1].w}); return o; }
std::vector<Seg> Channel::coarse(int nAir, int nCloud) const {
  std::vector<Seg> o; auto& v = line[0]; float sAir = v[airNodes - 1].s, sTop = v.back().s;
  for (int i = 0; i < nAir + nCloud; i++) { if (i < nAir && airNodes < 2) { o.push_back({v[0].p, v[0].p, 0, 0, 0, 0}); continue; }
    float a = i < nAir ? sAir * i / nAir : sAir + (sTop - sAir) * (i - nAir) / nCloud, b = i < nAir ? sAir * (i + 1) / nAir : sAir + (sTop - sAir) * (i + 1 - nAir) / nCloud; o.push_back({at(a), at(b), a, b, 0, 0}); }
  // all the light of kinks and branches goes to the straight piece that shines at the same time
  for (auto& l : line) for (size_t i = 0; i + 1 < l.size(); i++) { float s = .5f * (l[i].s + l[i + 1].s), e = len(l[i + 1].p - l[i].p) * .5f * (l[i].w + l[i + 1].w); int k = s < sAir && nAir ? std::min(nAir - 1, int(s / sAir * nAir)) : nAir + std::min(nCloud - 1, std::max(0, int((s - sAir) / std::max(1.f, sTop - sAir) * nCloud))); o[k].wa += e; }
  for (auto& q : o) { float l = len(q.b - q.a); q.wa = q.wb = l > 0 ? q.wa / l : 0; } return o;
}
}  // namespace sky

void sky::returnStroke(Groove& g, double x, double us, f3 col, float peak) {
  const f3 late(1.f, .91f, .85f);                                      // the channel cools: violet white, then warm
  g.add(x, x + 900 * us, [&](double u) { double q = (u - x) / us; if (q < 0) return f3(0);
    double rise = .20 * (1 - std::exp(-q / .25)) + .80 * std::pow(std::sin(std::min(q / 3.5, 1.) * kPi / 2), 2.), fall = q < 3.5 ? 1 : .62 * std::exp(-(q - 3.5) / 28) + .38 * std::exp(-(q - 3.5) / 230); float k = float(1 - std::exp(-q / 160));
    return mix(col, late * .75f, k) * float(rise * fall * peak); });
}
