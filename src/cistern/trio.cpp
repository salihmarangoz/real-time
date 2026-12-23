#include "trio.h"
#include <cstdio>
#include <cstdlib>
#include <thread>
using namespace gpu;

namespace {
struct d2 { double x, y; };
d2 operator+(d2 a, d2 b) { return {a.x + b.x, a.y + b.y}; } d2 operator-(d2 a, d2 b) { return {a.x - b.x, a.y - b.y}; } d2 operator*(d2 a, double s) { return {a.x * s, a.y * s}; }
double dot(d2 a, d2 b) { return a.x * b.x + a.y * b.y; }
struct d3 { double x, y, z; };
d3 operator+(d3 a, d3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; } d3 operator-(d3 a, d3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; } d3 operator*(d3 a, double s) { return {a.x * s, a.y * s, a.z * s}; }
double dot(d3 a, d3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; } d3 norm(d3 a) { return a * (1 / std::sqrt(dot(a, a))); } d3 cross(d3 a, d3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
f3 f(d3 a) { return {float(a.x), float(a.y), float(a.z)}; }

// water at 20 C (Daimon and Masumura 2007), wavelength in micrometres; the group index is what a pulse's timing follows
double water(double l) { l *= l; return std::sqrt(1 + .5684027565 * l / (l - .005101829712) + .1726177391 * l / (l - .01821153936) + .02086189578 * l / (l - .02620722293) + .1130748688 * l / (l - 10.69792721)); }
double waterG(double l) { return water(l) - l * (water(l + .001) - water(l - .001)) / .002; }

const double SCALE = 3e10, RATE = C0 / SCALE * 1000;                           // millimetres of light per second of demo time: 4.2712 per beat
const double S0 = 27, AWAY = 26, GLOW = 2.9;                                             // the wave tables start this far before the drop; how far light outside is followed; how long, in seconds, water glows after a pulse
double T(double bar) { return mus::bar(bar); }

// The drop and the three ways through it. In a round drop a ray stays in the plane through the middle, and all its chords are equally long: that length, over the speed of light in water, is the
// rhythm. The three planes share one diameter (x), and on it lies the point where all three are on 55.0. So per laser: when it enters, how many whole chords it has behind it on 55.0, and whether
// it comes to the point in the first or the second half of the next one; the angle in the water follows from that
const double R = 1.70; double MEET = .69 * R;
struct Laser { double bar; int chords, half; int turn; double plane, nm, wide; f3 col; } lasers[3] = {
  {52, 11, 1, 1, 12, .638, .038, {1.f, .035f, .012f}}, {53, 8, -1, 1, 150, .532, .038, {.05f, .86f, .10f}}, {54, 4, 1, 1, 198, .450, .038, {.05f, .16f, 1.15f}}};          // turn: which way round; plane: degrees about x, chosen so that each comes in from a side of the picture where its lamp can be seen; wide: of the beam where it enters (standard deviation, mm)
const double AWAYLAMP[3] = {1.35, 1.0, 1.2};                                                    // millimetres from the drop back along the needle's way to where its lamp is shown when it fires

const float BLUR = .0145f, HALL = 13, COLD = 1.3f;    // radius of the disc that the lens makes of a far point (radians); the hall behind the drop: brightness, how cold (as MacroView::cold)
struct TrioP {
  f3 pos, fwd, right, up; float tx, ty; int w, h, frame; float R, n; u64 beams, threads, list; int nIn, nOut, nHit; WaveRef pulse; float s0; float core, fine, halo, haloR, ball, wall, spot; f3 cold, front; float front1, step1, shell, glint, born; f3 squash; float flat;
  int field, dye; float x0, r1, texel, white; f3 grown; float meet; f4 bead[Trio::NBEAD]; float lit[Trio::NBEAD]; float focus, lens, water, mist, exposure, roll, veil, wisp, dust, twist, inner, outer;
  f3 ax[3]; int env; float hall, blur; f3 mouth; f4 lamp[3]; float lampSize; int under; float over, underGain, spray; f4 hue;
};
template <int N, class K> K path(const K (&k)[N], double b) {                  // cubic through the keys, uneven spacing, at rest at both ends
  int i = 0; while (i < N - 2 && b >= k[i + 1].b) i++; const K &p = k[i], &q = k[i + 1]; double h = q.b - p.b, u = std::min(std::max((b - p.b) / h, 0.), 1.); K r = p; r.b = b; const float *a = &p.az, *c = &q.az; float* o = &r.az;
  for (int j = 0; j < 9; j++) {
    auto tang = [&](int m) { if (m == 0 || m == N - 1) return 0.; const float *x = &k[m - 1].az, *y = &k[m].az, *z = &k[m + 1].az; double h0 = k[m].b - k[m - 1].b, h1 = k[m + 1].b - k[m].b; return ((y[j] - x[j]) / h0 * h1 + (z[j] - y[j]) / h1 * h0) / (h0 + h1); };
    double t0 = tang(i) * h, t1 = tang(i + 1) * h, u2 = u * u, u3 = u2 * u; o[j] = float((2 * u3 - 3 * u2 + 1) * a[j] + (u3 - 2 * u2 + u) * t0 + (3 * u2 - 2 * u3) * c[j] + (u3 - u2) * t1); }
  return r;
}
}  // namespace

// ---- the three lasers: each a bundle of 17 x 17 rays, followed from wall to wall
void Trio::trace() {
  if (const char* e = gpu::hook("MEET")) MEET = atof(e) * R;
  if (const char* e = gpu::hook("LASERS")) for (int c = 0; c < 3; c++) { Laser& q = lasers[c]; sscanf(e, "%lf,%d,%d,%d,%lf,%lf", &q.bar, &q.chords, &q.half, &q.turn, &q.plane, &q.wide); if (!(e = strchr(e, '/'))) break; e++; }          // for exploring
  const double air = RATE * mus::beat(1);
  for (int c = 0; c < 3; c++) {
    const Laser& q = lasers[c]; const double n = water(q.nm), ng = waterG(q.nm), beats = (55 - q.bar) * 4;
    auto at = [&](double th) { double s = std::sin(th), k = std::cos(th), y = (MEET * MEET - R * R * s * s) / (R * R * k * k); return y < 0 ? 0. : .5 + q.half * .5 * std::sqrt(y); };          // where on its chord the point lies
    auto late = [&](double th) { return (q.chords + at(th)) * 2 * R * std::cos(th) * ng / air - beats; };
    double lo = .02, hi = std::asin(std::min(1 / n, MEET / R)) - .004; for (int i = 0; i < 60; i++) { double m = .5 * (lo + hi); if (late(m) > 0) lo = m; else hi = m; } const double th = .5 * (lo + hi), part = at(th), chord = 2 * R * std::cos(th), turn = q.turn * (kPi - 2 * th);
    fprintf(stderr, "trio: laser %d, %.1f degrees in the water, a chord takes %.3f beats, meets at %.3f of chord %d (%.3f beats late)\n", c, th * 180 / kPi, chord * ng / air, part, q.chords, late(th));
    // the angle of the first hit: going back from the chord that crosses +x at the point
    const double mid = -q.turn * std::atan((2 * part - 1) / std::tan(th)), a0 = mid - .5 * turn - q.chords * turn; const d3 X{1, 0, 0}, Y{0, std::cos(q.plane * kPi / 180), std::sin(q.plane * kPi / 180)}, Z = cross(X, Y);
    auto rim = [&](double a) { return X * std::cos(a) + Y * std::sin(a); };
    struct Ray { d3 p, d; double w, way = 0, late = 0; }; const d3 N0 = rim(a0), T0 = rim(a0 + q.turn * kPi / 2), P0 = N0 * R; const double si = n * std::sin(th), ci = std::sqrt(1 - si * si); const d3 D0 = N0 * -ci + T0 * si, U0 = cross(Z, D0);
    // the laser comes focused, so that the star stays fine: in the plane and square to it with a focus of its own, both set so that all its light is gathered in the point where the three meet
    const double W = q.wide; const int H = 8; double F[2]; auto aim = [&](d3 p, double f0, double f1) { d3 x = p - P0; return norm(D0 - U0 * (dot(x, U0) / f0) - Z * (dot(x, Z) / f1)); };
    for (int m = 0; m < 2; m++) { double best = 1e9; for (double f = .5 * R; f < 6 * R; f *= 1.004) {
      double miss = 0; for (int i = 1; i <= 3; i++) { d3 p = P0 + (m ? Z : U0) * (.6 * i * W), d = aim(p, m ? 1e9 : f, m ? f : 1e9), x = p; auto wall = [&] { x = x - d * (dot(x, d) + std::sqrt(std::max(dot(x, d) * dot(x, d) - dot(x, x) + R * R, 0.))); }; wall(); d3 N = norm(x); double k = -dot(d, N); d = norm(d * (1 / n) + N * (k / n - std::sqrt(1 - (1 - k * k) / (n * n))));
        for (int c = 0; c < q.chords; c++) { x = x - d * (2 * dot(x, d)); N = norm(x); d = d - N * (2 * dot(d, N)); } d3 to = X * MEET - x, g = to - d * dot(to, d); miss += dot(g, g) / (i * i); } if (miss < best) best = miss, F[m] = f; } }
    std::vector<Ray> rays; rays.push_back({P0, D0, 0}); double sum = 0;
    for (int i = -H; i <= H; i++) for (int j = -H; j <= H; j++) { double a = 2.4 * i / H, b = 2.4 * j / H, w = std::exp(-.5 * (a * a + b * b)); d3 p = P0 + (U0 * a + Z * b) * W; rays.push_back({p, aim(p, F[0], F[1]), w}); sum += w; } for (auto& r : rays) r.w /= sum; const size_t many = rays.size();
    for (int i = 0; i < TH; i++) { double r = 2 * std::sqrt((i + .2 + .6 * hash1(u32(i * 3 + c * 77))) / TH), a = 2.39996 * i + c + 1.1 * hash1(u32(i * 5 + c * 131)); d3 p = P0 + (U0 * (r * std::cos(a)) + Z * (r * std::sin(a))) * W; rays.push_back({p, aim(p, F[0], F[1]), 0, 0, .035 * r * r}); }          // and the fine rays that one sees in it; the outer ones come later, so the pulse has a point
    fprintf(stderr, "trio: focus %.2f and %.2f mm\n", F[0], F[1]);
    // rays: the bundle on a piece of the way that starts at the middle ray's place
    auto put = [&](std::vector<Beam>& to, std::vector<Thread>& fine, double s, double len, double idx, double strength) {
      const d3 p = rays[0].p, d = rays[0].d, t = cross(Z, d); f3 v[2]; for (auto& r : rays) { double k = dot(r.d, d); d3 e = r.p + r.d * (dot(p - r.p, d) / k) - p; for (int m = 0; m < 2; m++) { d3 ax = m ? cross(d, t) : t; double x = dot(e, ax), y = dot(r.d, ax) / k; v[m] += f3(float(x * x), float(2 * x * y), float(y * y)) * float(r.w); } }
      const float least = .006f * .006f; for (auto& x : v) x.x += least; to.push_back({f(p), float(s), f(d), float(len), q.col * float(strength), float(idx), f(t), c, v[0], v[1]});
      for (size_t i = many; i < rays.size(); i++) { auto& r = rays[i]; double k = dot(p - r.p, d) / dot(r.d, d); fine.push_back({f(r.p + r.d * k), float(r.way + r.late + k * idx), f(r.d), .25f + 2.6f * std::pow(hash1(u32(i - many) * 7 + c * 91), 2.2f)}); } };
    from[c] = f(P0); way[c] = f(D0); const double lamp = AWAYLAMP[c];
    auto keep = rays; const double KEEP = .87;                                // what a wall throws back: in truth 2 to 10 %, and nobody would see the star
    for (auto& r : rays) { r.p = r.p - r.d * lamp; r.way = -lamp; } put(out, thOut, -lamp, lamp, 1, 1); out.back().hue |= 8; rays = keep;          // it begins at its lamp
    auto hit = [&](Ray& r) { double b = dot(r.p, r.d), D = b * b - dot(r.p, r.p) + R * R; double k = -b - std::sqrt(std::max(D, 0.)); r.p = r.p + r.d * k; r.way = k; }; for (auto& r : rays) hit(r); keep = rays;
    for (auto& r : rays) { d3 N = norm(r.p); r.d = r.d - N * (2 * dot(r.d, N)); } put(out, thOut, 0, AWAY, 1, .16); rays = keep;                 // a part bounces off
    for (auto& r : rays) { d3 N = norm(r.p); double k = -dot(r.d, N), g = std::sqrt(1 - (1 - k * k) / (n * n)); r.d = norm(r.d * (1 / n) + N * (k / n - g)); }
    double s = 0, e = 1;
    for (int k = 0; k <= q.chords; k++) {
      put(in, thIn, s, k < q.chords ? chord : part * chord, ng, e); if (k == q.chords) { in.back().hue |= 4; break; } s += chord * ng;
      for (auto& r : rays) { double k = -2 * dot(r.p, r.d); r.p = r.p + r.d * k; r.way += k * ng; } keep = rays;
      for (auto& r : rays) { d3 N = norm(r.p); double co = dot(r.d, N), g = std::sqrt(std::max(1 - n * n * (1 - co * co), 0.)); r.d = norm(r.d * n + N * (g - n * co)); } put(out, thOut, s, AWAY, 1, e * .34); rays = keep;          // a part leaves
      for (auto& r : rays) { d3 N = norm(r.p); r.d = r.d - N * (2 * dot(r.d, N)); } e *= KEEP; }
  }
}
// ---- the white ball: light from the point where the three met, in a half plane through that point and the middle of the drop
void Trio::fan() {
  seg.assign(size_t(NL) * NS * (NB + 1), {}); b.resize(NB + 1); col.resize(NL); f3 sum; for (auto& q : lasers) sum += q.col; for (int j = 0; j < NL; j++) { f3 c = lasers[j].col; col[j] = f4(c.x / sum.x, c.y / sum.y, c.z / sum.z, 0); }
  for (int i = 0; i <= NB; i++) b[i] = float(std::sqrt(2 * (1 - std::cos(kPi * i / NB))));              // so that a strip carries the light of its ring of directions
  for (int j = 0; j < NL; j++) { const double mean = water(.532), n = mean + 2 * (water(lasers[j].nm) - mean), ng = waterG(.532) + 2 * (waterG(lasers[j].nm) - waterG(.532));
    for (int i = 0; i <= NB; i++) {
      auto put = [&](int k, d2 p, d2 d, double s, double len, double g, double w) { seg[(size_t(j) * NS + k) * (NB + 1) + i] = {{float(p.x), float(p.y)}, {float(d.x), float(d.y)}, float(s), float(len), float(g), float(w)}; };
      double a = kPi * i / NB, s = 0, as = 1, ap = 1; d2 p{MEET, 0}, d{std::cos(a), std::sin(a)}; if (i == NB) d = {-1, 1e-9};
      for (int k = 0; k < CHORDS; k++) {
        double h = dot(p, d), t = -h + std::sqrt(std::max(h * h - dot(p, p) + R * R, 0.)); put(k, p, d, s, t, ng, .5 * (as + ap)); p = p + d * t; s += t * ng; d2 N = p * (1 / R); double c = std::max(dot(d, N), 1e-6), q = 1 - n * n * (1 - c * c), e = std::sqrt(std::max(q, 0.)), rs = q > 0 ? (n * c - e) / (n * c + e) : 1, rp = q > 0 ? (c - n * e) / (c + n * e) : 1;
        d2 o = d * n + N * (e - n * c); put(CHORDS + k, p, q > 0 ? o * (1 / std::sqrt(dot(o, o))) : d, s, AWAY, 1, q > 0 ? .5 * (as * (1 - rs * rs) + ap * (1 - rp * rp)) : 0); as *= rs * rs; ap *= rp * rp; d = d - N * (2 * c); } } }
}

void Trio::load() {
  aa.init(g.w, g.h); trace(); fan(); spray(); std::vector<Beam> all = in; all.insert(all.end(), out.begin(), out.end()); beamB = buffer(all); std::vector<Thread> fine = thIn; fine.insert(fine.end(), thOut.begin(), thOut.end()); threadB = buffer(fine); segB = buffer(seg); bB = buffer(b); colB = buffer(col); par = buffer(2048 * 2, UPLOAD); wPulse.init(); wFlash.init();
  field = image2(FW, FH, VK_FORMAT_R16G16B16A16_SFLOAT, mipCount(FW, FH), true);
  if (g.w > FW || g.h > FH) below = image2(g.w, g.h, VK_FORMAT_R16G16B16A16_SFLOAT);          // the picture before this scene lies in the light field for a moment; one that is larger than it needs a place of its own
  dye = image2(2048, 2048, VK_FORMAT_R16G16_SFLOAT, 12); { struct { int dst, n; float in, out; } p = {dye.u[0], dye.w, 1.06f, 5}; now([&](VkCommandBuffer c) { runPx(c, comp("cistern/drop_dye.comp"), p, dye.w, dye.w); }); genMips(dye); }
  GfxDesc d; d.vs = "cistern/drop_cells.vert"; d.fs = "cistern/drop_cells.frag"; d.color = {VK_FORMAT_R16G16B16A16_SFLOAT}; d.blend = 1; d.topo = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP; cells = gfx(d); d.vs = "cistern/trio_dust.vert"; d.fs = "cistern/drop_spot.frag"; grains = gfx(d);
  // one needle of light per laser, in a channel of its own; what it leaves behind glows on for a while, or nobody could follow the star
  pulse.init(T(51), T(57)); for (int c = 0; c < 3; c++) { f3 k; (&k.x)[c] = 1; double t = T(lasers[c].bar); pulse.flash(t, k * 2.2f, .001, .006, .008); pulse.flash(t, k * 1.1f, .002, .012, .042); pulse.flash(t, k * .008f, .004, .05, .22); pulse.add(t, t + GLOW, [=](double x) { return k * float(.0010 * (1 - (x - t) / GLOW) * (1 - (x - t) / GLOW)); }); } pulse.done();
  flash.init(T(54), T(58)); flash.flash(T(55), f3(130), .001, .002, .006); flash.flash(T(55), f3(1.6f), .002, .006, .020); flash.flash(T(55), f3(.12f), .004, .03, .10);
  flash.add(T(55), T(56.2), [&](double x) { return f3(1) * float(mix(.045f, .010f, smooth(float(T(55.25)), float(T(55.75)), float(x))) * smooth(0.f, .05f, float(x - T(55)))); }); flash.done();          // and a weak light after it, in which the drop's inside is still seen until the cut
}

// ---- the camera: seen from the drop's middle, one move
Cam Trio::view(double x, Key& k, float aspect) {
  static const Key keys[] = {{52, 64, 0, 60, 9.4f, 18.5f, .06f, -.10f, .06f, 1}, {53, 56, 4, 54, 9.2f, 16.5f, .06f, .0f, .06f, 1}, {54, 48, 8, 48, 9.0f, 16.5f, -.02f, 0, .06f, 1}, {55, 40, 11, 42, 9.2f, 17.5f, -.06f, 0, .06f, 1}, {56, 34, 13, 77, 14.92f, 38, .0177f, .139f, .06f, 1}};
  k = path(keys, x); if (const char* e = gpu::hook("TCAM")) sscanf(e, "%f,%f,%f,%f,%f,%f,%f,%f,%f", &k.az, &k.el, &k.roll, &k.dist, &k.fov, &k.x, &k.y, &k.lens, &k.expo); float a = k.az * kPi / 180, e = k.el * kPi / 180, ty = std::tan(k.fov * kPi / 360), tx = ty * aspect; Cam c;
  c.pos = f3(std::cos(e) * std::cos(a), std::sin(e), std::cos(e) * std::sin(a)) * k.dist; c.fov = k.fov; f3 to = norm(c.pos * -1), fw = to; for (int i = 0; i < 8; i++) { c.at = c.pos + fw; c.up = {0, 1, 0}; c.roll(k.roll); fw = norm(to / dot(to, fw) - c.right() * (k.x * tx) - c.upv() * (k.y * ty)); } c.at = c.pos + fw * k.dist; return c;
}
// ---- the drop in its place: it is the one that hangs over the splash. At 56.0 the splash's own picture goes on (crown.cpp), and from the two cameras of that moment follows how this scene stands there
void Trio::hang(Crown& c, const Groove& g) {
  crown = &c; hallGroove = &g; ball = c.ball; unit = c.ballR / float(R); Key k; const Cam a = view(56, k, 16 / 9.f), b = c.at(T(56) + 1e-6).cam;
  for (int i = 0; i < 3; i++) { auto of = [&](f3 v) { return (&v.x)[i]; }; ax[i] = b.right() * of(a.right()) + b.upv() * of(a.upv()) + b.fwd() * of(a.fwd()); }
  c.toDrop = [this](double t, Crown::MacroView& s) { lead(t, s); };
}
// The way up, 51.3-52: the splash's camera leaves the rim and ends where this scene's camera is on 52.0. It turns first and goes after; the way that is left shrinks by equal shares in equal times, so the drop grows evenly
void Trio::lead(double t, Crown::MacroView& s) {
  const float b = float(mus::bars(t)), turn = smoother(float(UP), 51.88f, b), go = smoother(float(UP) + .04f, 51.98f, b), to = smooth(51.5f, float(OVER), b); if (b < UP) return;
  Key k; const Cam z = view(52, k, 16 / 9.f); const f3 a = s.cam.pos - ball, e = out3(z.pos) * unit, p = norm(mix(norm(a), norm(e), go)) * std::exp(mix(std::log(len(a)), std::log(len(e)), go)), fw = norm(mix(s.cam.fwd(), out3(z.fwd()), turn)), up = norm(mix(s.cam.upv(), out3(z.upv()), turn));
  s.cam.lens *= len(p) / len(a) * (1 - smooth(51.72f, float(OVER), b)); s.cam.focus = mix(s.cam.focus, len(p), turn); s.cam.pos = ball + p; s.cam.at = s.cam.pos + fw; s.cam.up = up; s.cam.fov = mix(s.cam.fov, k.fov, turn);
  const Look own; s.look.contrast = mix(s.look.contrast, own.contrast, to); s.look.saturation = mix(s.look.saturation, own.saturation, to); s.look.glare = mix(s.look.glare, own.glare, to);
  s.bow = true; s.bowMilk = s.bowMist = 0; s.far = BLUR; s.cold = mix(s.cold, COLD, turn); s.envGain = mix(s.envGain, hall(b) / s.exposure, smooth(51.3f, 51.6f, b));          // the splash's light has not come up to the drop yet: it is dark, and shows the hall upside down
  Cam c; c.pos = in3(p) * (1 / unit); const Lamps l = lamps(t, c); s.lampSize = l.size; for (int i = 0; i < 3; i++) s.lamp[i] = f4(ball + out3({l.at[i].x, l.at[i].y, l.at[i].z}) * unit, l.at[i].w / s.exposure);
}
Cam Trio::camera(double t, Key& k, float aspect) {
  const double b = mus::bars(t); Cam c = view(std::max(b, 52.), k, aspect); if (b >= 52 || !crown) return c;
  const Cam w = crown->at(t).cam; c.pos = in3(w.pos - ball) * (1 / unit); c.at = c.pos + in3(w.fwd()); c.up = in3(w.up); c.fov = k.fov = w.fov; return c;
}
// How bright the hall stands behind the drop (radiance times exposure): it comes up while the splash's light sinks out of the picture, and the eye loses it again as soon as the needles fly
float Trio::hall(double bar) { const float b = float(bar); return HALL * mix(1.f, .28f, smooth(51.68f, 51.93f, b)) * mix(1.f, .40f, smooth(51.93f, 52.12f, b)) * mix(1.f, .4f, smooth(52.4f, 53.f, b)) * mix(1.f, .3f, smooth(54.8f, 55.f, b)) + BACK * smooth(55.45f, 56.f, b); }
// The three laser lamps, millimetres of this scene. Each is shown on the way its needle comes by, at the edge of the picture; on the flight up it is so much farther away in the same direction that it stays where it is, as far lamps do.
// It waits, grows brighter, flares as it fires, and is dim afterwards
Trio::Lamps Trio::lamps(double t, const Cam& c) {
  Key k; const float b = float(mus::bars(t)), far = 1 + 40 * (1 - smoother(51.6f, 52.f, b)); const f3 c0 = view(52, k, 16 / 9.f).pos; Lamps l; l.size = BLUR;
  for (int i = 0; i < 3; i++) {
    const f3 p = from[i] - way[i] * float(AWAYLAMP[i] * (i == 2 ? mix(.46f, 1.f, smooth(52.1f, 53.6f, b)) : 1)); const double x = t - (T(lasers[i].bar) - AWAYLAMP[i] / RATE); double on = 0; for (int j = 0; j < 8; j++) { const double y = x - (j + .5) / 8 * (1 / 120.); on += (y < 0 ? .8 + 1.2 * std::pow(smooth(-.5f, 0.f, float(y)), 2) : .10 + .8 * std::exp(-y / .30) + 14 * std::exp(-y / .040)) / 8; }
    l.at[i] = f4(b < 52 ? c.pos + (p - c0) * far : p, float(on) * smooth(51.35f, 51.70f, b) * smooth(55.05f, 54.6f, b)); }
  return l;
}
// ---- small drops round the big one. When the white light leaves it, it runs from one to the next, and each lies where it arrives at its time (bar) and is then seen at its place (-1..1): behind the big drop or before it
void Trio::spray() {
  const struct { double bar; float x, y; bool behind; float r; } at[NBEAD] = {{55.25, .70f, .42f, true, .19f}, {55.375, -.66f, .52f, true, .12f}, {55.5, .60f, -.20f, false, .10f}, {55.625, -.72f, -.30f, true, .25f}, {55.75, .30f, .78f, true, .17f}, {55.875, -.40f, .80f, true, .30f}, {56, .84f, .10f, true, .24f}, {55.4375, .10f, -.80f, true, .08f}};
  for (int i = 0; i < NBEAD; i++) { Key k; const Cam c = view(at[i].bar, k, 16 / 9.f); const float ty = std::tan(k.fov * kPi / 360); const f3 d = norm(c.fwd() + c.right() * (at[i].x * ty * 16 / 9) + c.upv() * (at[i].y * ty)), M(float(MEET), 0, 0); const double want = (T(at[i].bar) - T(55)) * RATE;
    auto way = [&](double z) { f3 u = c.pos + d * float(z) - M; double L = len(u), h = dot(u, M) / L, in = -h + std::sqrt(h * h - MEET * MEET + R * R); return L > in ? in * waterG(.532) + L - in : L * waterG(.532); };          // the light's way there, straight
    double z0 = dot(M - c.pos, d), z1 = z0 + (at[i].behind ? 60 : -z0 + .5); for (int j = 0; j < 50; j++) { double m = .5 * (z0 + z1); (way(m) < want ? z0 : z1) = m; } bead[i] = f4(c.pos + d * float(z0), at[i].r); late[i] = float(way(z0) / RATE); }
}

// ---- bars 52-56
void Trio::render(Frame& f) {
  VkCommandBuffer c = f.c; const double t = f.t, bar = mus::bars(t);
  Key k, k0; const float aspect = float(f.w) / f.h; const Cam cam0 = camera(t - f.shutter, k0, aspect), cam = camera(t, k, aspect); const float ty = std::tan(k.fov * kPi / 360), tx = ty * f.w / f.h;
  const double mv = f.shutter; wPulse.update(c, f.slot, pulse, t + S0 / RATE - .5 * mv, mv, RATE, float(S0 + 12 * RATE * mus::beat(1) + AWAY)); wFlash.update(c, f.slot, flash, t + S0 / RATE - .5 * mv, mv, RATE, float(S0 + 40)); stamp(c, "trio waves");
  const bool white = bar >= 55; const float r1 = 4.2f, texel = 2 * r1 / FW, x1 = -r1;
  if (white) { struct { u64 seg, b, col; WaveRef w; float x0, r1, texel, s0, soft, lo, hi; int nb, ns, pieces, stepL; float gain[10]; } p = {segB.a, bB.a, colB.a, ref(wFlash), x1, r1, texel, float(S0), texel * 1.5f, 0, 0, NB, NS, 8, 1, {1, 6, 14, 24, 1, 6, 14, 24}};
    const double x = (t - T(55)) * RATE, m = 14 * texel; p.lo = float(std::max(x - 2. * RATE, -m)); p.hi = float(x + m); beginRender(c, {{&field}}); bind(c, cells); push(c, &p, sizeof p); vkCmdDraw(c, 2 * (p.pieces + 1), NL * NS * NB * 2, 0, 0); endRender(c); barrier(c); stamp(c, "trio light");
    for (int l = 1; l < field.mips; l++) { struct { int src, dst, level, w, h; } m = {field.s, field.u[l], l, std::max(1, FW >> l), std::max(1, FH >> l)}; runPx(c, comp("cistern/drop_mips.comp"), m, m.w, m.h); barrier(c); } stamp(c, "trio mips"); }
  TrioP p{}; p.pos = cam.pos; p.fwd = cam.fwd(); p.right = cam.right(); p.up = cam.upv(); p.tx = tx; p.ty = ty; p.w = f.w; p.h = f.h; p.frame = int(f.t * 60); p.R = float(R); p.n = float(water(.55)); p.beams = beamB.a; p.threads = threadB.a;  p.pulse = ref(wPulse); p.s0 = float(S0);
  p.core = .06f; p.fine = 1.1f; p.halo = .05f; p.haloR = .15f; p.ball = .32f; p.front1 = 72.f; p.shell = .5f; p.glint = 1.f; p.step1 = float(.5 * f.shutter * RATE / waterG(.532)); p.wall = .02f; p.spot = .035f; for (int c = 0; c < 3; c++) (&p.front.x)[c] = float((t - T(lasers[c].bar)) * RATE); p.cold = f3(.62f, .78f, 1.f) * mix(.20f, .08f, smooth(55.05f, 55.35f, float(bar))); p.field = field.s; p.dye = dye.s; p.x0 = x1; p.r1 = r1; p.texel = texel; p.white = white ? 1.f : 0.f;
  p.focus = k.dist - .3f; p.lens = k.lens; p.water = .0016f; p.mist = .002f; p.exposure = k.expo; p.roll = .7f; p.veil = .25f; p.wisp = .03f; p.dust = 2.5f; p.twist = .5f; p.inner = 1.06f * p.R; p.outer = 5 * p.R;
  auto ov = [](const char* n, float& v) { if (const char* e = gpu::hook(n)) v = float(atof(e)); }; ov("CORE", p.core); ov("FINE", p.fine); ov("BALL", p.ball); ov("HALO", p.halo); ov("HALOR", p.haloR); ov("WALL", p.wall); ov("SPOT", p.spot); ov("DUST", p.dust); ov("FRONT", p.front1); ov("SHELL", p.shell); ov("GLINT", p.glint); ov("VEIL", p.veil); ov("WATER", p.water); ov("MIST", p.mist);      // for exploring
  p.born = smooth(55.04f, 55.2f, float(bar)); { const float a = 1.05f; Key q; const Cam m = view(53.5, q, aspect); p.squash = norm(m.upv() * std::cos(a) + m.right() * std::sin(a)); p.flat = .075f * smooth(51.94f, 52.6f, float(bar)) * (1 - smooth(55.15f, 55.8f, float(bar))); if (const char* e = gpu::hook("FLAT")) p.flat = float(atof(e)); }          // no drop in flight is a perfect ball; at the end it is one, as in the next shot
  p.meet = float(MEET); for (int c = 0; c < 3; c++) (&p.grown.x)[c] = float((t - T(55)) * RATE / waterG(lasers[c].nm));
  for (int i = 0; i < NBEAD; i++) { double x = t - T(55) - late[i], e = 0; for (int j = 0; j < 8; j++) { double y = x - f.shutter * (j + .5) / 8 + .5 * f.shutter; if (y > 0) e += (std::exp(-y / .035) + .12 * std::exp(-y / .25)) / 8; } p.bead[i] = bead[i]; p.lit[i] = float(e); }
  // the pieces that shine now: reached by the front, and the glow at their end not yet gone; for the walls: hit so lately that the ball of light is still in the drop
  const u64 off = 2048 * f.slot; int* list = (int*)((u8*)par.p + off + 1024); int n = 0; p.list = par.a + off + 1024; const size_t many = in.size(); auto shines = [&](size_t i, int base) { const Beam& b = base ? out[i] : in[i]; const float x = (&p.front.x)[b.hue & 3]; if (x > b.s - .1f && x < b.s + b.n * b.len + float(GLOW * RATE)) list[n++] = int(base + i); };
  for (size_t i = 0; i < many; i++) shines(i, 0); p.nIn = n; for (size_t i = 0; i < out.size(); i++) shines(i, int(many)); p.nOut = n - p.nIn; for (size_t i = 0; i < many; i++) { const float x = ((&p.front.x)[in[i].hue & 3] - in[i].s) / in[i].n; if (x > -.1f && x < 2.4f * float(R)) list[n++] = int(i); } p.nHit = n - p.nIn - p.nOut;
  // what is behind the drop, and until 51.94 the splash's own picture under this one
  for (int i = 0; i < 3; i++) p.ax[i] = ax[i]; p.env = -1; p.under = -1; p.over = 1; if (crown) { crown->around(f, T(49.5), *hallGroove); p.env = crown->env.s; p.hall = hall(bar) / k.expo; p.blur = mix(BLUR, .032f, smooth(55.45f, 56.f, float(bar))); p.hue = f4(mix(1.f, .66f, COLD), mix(1.f, .92f, COLD), mix(1.f, 1.30f, COLD), mix(1.f, .40f, COLD)); p.mouth = f3(82, 112, 150) * (.45f / k.expo * hall(bar) / HALL); }          // at 56.0 blur and brightness are those of the next shot
  { const Lamps l = lamps(t, cam); p.lampSize = l.size; for (int i = 0; i < 3; i++) p.lamp[i] = f4(l.at[i].x, l.at[i].y, l.at[i].z, l.at[i].w / k.expo); }
  p.spray = crown ? smooth(52.1f, 52.5f, float(bar)) : 1; if (bar < 52 && crown) { p.over = smooth(float(OVER), 51.94f, float(bar)); if (p.over < 1) { VkImageCopy r{}; r.srcSubresource = r.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}; const gpu::Img& to = below.h ? below : field; r.extent = {u32(f.w), u32(f.h), 1}; vkCmdCopyImage(c, f.hdr.h, VK_IMAGE_LAYOUT_GENERAL, to.h, VK_IMAGE_LAYOUT_GENERAL, 1, &r); barrier(c); p.under = to.s; p.underGain = f.look.exposure / k.expo; } }          // the light field of the white ball is not needed yet
  static_assert(sizeof p <= 1024); memcpy((u8*)par.p + off, &p, sizeof p);
  struct { u64 b; int hdr, depth, id; u64 list; } pc = {par.a + off, f.hdr.u[0], f.depth.u[0], aa.id.u[0], aa.list.a}; aa.begin(c); runPx(c, comp("cistern/trio.comp"), pc, f.w, f.h); barrier(c); stamp(c, "trio");
  aa.find(c, f.hdr, k.expo); aa.more(c, comp("cistern/trio_edge.comp"), pc); barrier(c); stamp(c, "trio edges");
  beginRender(c, {{&f.hdr, false}}); bind(c, grains); push(c, &pc, sizeof pc); vkCmdDraw(c, 4, GRAINS, 0, 0); endRender(c); barrier(c); stamp(c, "trio dust");
  f.apart = false; f.over = {}; f.cam = cam; f.cam0 = cam0; f.look = Look(); f.look.exposure = k.expo; f.look.scale = SCALE;                   // in millimetres, as is the depth
}
