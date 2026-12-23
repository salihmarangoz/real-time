#include "drop.h"
#include <cstdio>
#include <cstdlib>
#include <thread>
using namespace gpu;

namespace {
struct d2 { double x, y; };
d2 operator+(d2 a, d2 b) { return {a.x + b.x, a.y + b.y}; } d2 operator-(d2 a, d2 b) { return {a.x - b.x, a.y - b.y}; } d2 operator*(d2 a, double s) { return {a.x * s, a.y * s}; }
double dot(d2 a, d2 b) { return a.x * b.x + a.y * b.y; } double crs(d2 a, d2 b) { return a.x * b.y - a.y * b.x; } double len(d2 a) { return std::sqrt(dot(a, a)); } d2 norm(d2 a) { return a * (1 / len(a)); }

// water at 20 C (Daimon and Masumura 2007), wavelength in micrometres; the group index is what light's timing follows
double water(double l) { l *= l; return std::sqrt(1 + .5684027565 * l / (l - .005101829712) + .1726177391 * l / (l - .01821153936) + .02086189578 * l / (l - .02620722293) + .1130748688 * l / (l - 10.69792721)); }
double waterG(double l) { return water(l) - l * (water(l + .001) - water(l - .001)) / .002; }
f3 spectrum(float l) {                                 // linear sRGB of a wavelength in nm (Wyman, Sloan and Shirley's fit), without the negative parts
  auto g = [&](float m, float a, float b) { float t = (l - m) / (l < m ? a : b); return std::exp(-.5f * t * t); };
  float X = 1.056f * g(599.8f, 37.9f, 31) + .362f * g(442, 16, 26.7f) - .065f * g(501.1f, 20.4f, 26.2f), Y = .821f * g(568.8f, 46.9f, 40.5f) + .286f * g(530.9f, 16.3f, 31.1f), Z = 1.217f * g(437, 11.8f, 36) + .681f * g(459, 26, 13.8f);
  return {std::max(0.f, 3.2406f * X - 1.5372f * Y - .4986f * Z), std::max(0.f, -.9689f * X + 1.8758f * Y + .0415f * Z), std::max(0.f, .0557f * X - .2040f * Y + 1.0570f * Z)};
}

struct Shape { float R, a2, a3, a4; } shape{2.4625f, -.050f, .022f, .010f};          // trace() sets R so that light needs exactly four beats along the axis
double shapeR(double c) { double q = c * c; return shape.R * (1 + shape.a2 * (1.5 * q - .5) + shape.a3 * (2.5 * q - 1.5) * c + shape.a4 * ((35 * q - 30) * q + 3) * .125); }
double shapeF(d2 p) { double l = len(p); return l - shapeR(p.x / l); }
d2 shapeN(d2 p) { const double h = 1e-5; return norm({shapeF({p.x + h, p.y}) - shapeF({p.x - h, p.y}), shapeF({p.x, p.y + h}) - shapeF({p.x, p.y - h})}); }

const double SCALE = 8e10, RATE = C0 / SCALE * 1000;                           // millimetres of light per second of demo time: 1.6017 per beat
const double S0 = 40;                                                          // the wave table starts this far before the drop
double T(double bar) { return mus::bar(bar); }
// Time in the drop: from 21.3 on it slows down further, until at 21.6 the front stands still in the middle of the drop, and the number climbs in round steps (slower()) to that of the next picture
double needle(double t) { double u = std::min((t - T(21.3)) / mus::beat(1.2), 1.); return u <= 0 ? t : T(21.3) + mus::beat(.4) * (1 - (1 - u) * (1 - u) * (1 - u)); }

struct Key { double b; f3 pos, at; float roll, fov, lens, expo; };             // bars; millimetres; at.z is ignored, the lens looks at and focuses on the veil there; lens: aperture
float veilZ(float x, float y, float twist) { float r = std::abs(y); return y * std::tan(twist * (.55f * std::sin(x * .55f + .6f) + .35f * std::sin(r * .8f - x * .31f + 2))); }     // as in drop_in.glsl
template <int N> Key path(const Key (&k)[N], double b) {                       // cubic through the keys, uneven spacing
  int i = 0; while (i < N - 2 && b >= k[i + 1].b) i++; const Key &p = k[i], &q = k[i + 1]; double h = q.b - p.b, u = std::min(std::max((b - p.b) / h, 0.), 1.); Key r = p; r.b = b;
  const float *a = &p.pos.x, *c = &q.pos.x; float* o = &r.pos.x; const int n = 10;
  for (int j = 0; j < n; j++) {
    auto tang = [&](int m) { if (m == 0 || m == N - 1) return 0.; const float *x = &k[m - 1].pos.x, *y = &k[m].pos.x, *z = &k[m + 1].pos.x; double h0 = k[m].b - k[m - 1].b, h1 = k[m + 1].b - k[m].b; return ((y[j] - x[j]) / h0 * h1 + (z[j] - y[j]) / h1 * h0) / (h0 + h1); };
    double t0 = tang(i) * h, t1 = tang(i + 1) * h, u2 = u * u, u3 = u2 * u; o[j] = float((2 * u3 - 3 * u2 + 1) * a[j] + (u3 - 2 * u2 + u) * t0 + (3 * u2 - 2 * u3) * c[j] + (u3 - u2) * t1); }
  return r;
}
struct GGlint { f3 p; float size; f3 c; };                                     // as Glint in drop_in.glsl
struct DropP {
  f3 pos, fwd, right, up; float tx, ty; int w, h, frame; Shape sh; float n; WaveRef wave, glow; float s0; int field; float x0, r1, texel; int back;
  float focus, lens, water, mist, reach, bmax; u64 gl; int ng; float exposure, roll, veil, wisp, dust, twist, inner, outer; int dye, skin, relief; f4 stone; float dusk;
};
const int SPOTS = 4096, GLINTS = 256, GRAINS = 3000;
const float INNER = 1.06f, OUTER = 5;                                          // half sizes of the pictures of sediment and fog, in radii of the drop
}  // namespace

// ---- the fan
void Drop::trace() {
  double ngm = waterG(.55); shape.R = 1; double axis = shapeR(1) + shapeR(-1); shape.R = float(4 * C0 / SCALE * 1000 * mus::beat(1) / ngm / axis);
  seg.assign(size_t(NL) * NS * (NB + 1), {}); b.resize(NB + 1); col.resize(NL); f3 sum;
  double lo = 0, hi = kPi; auto entry = [&](double a) { double r = shapeR(-std::cos(a)); return d2{-r * std::cos(a), r * std::sin(a)}; };
  lo = .5; for (int i = 0; i < 60; i++) { double m = .5 * (lo + hi); if (shapeN(entry(m)).x < 0) lo = m; else hi = m; }                          // the ray that just touches
  for (int i = 0; i <= NB; i++) b[i] = float(entry(lo * i / NB).y);
  // the wavelengths lie at even steps of the refractive index: the violet, which water spreads most, gets the most of them
  double lam[NL + 1]; const double n0 = water(.400), n1 = water(.690); for (int j = 0; j <= NL; j++) { double p = .39, q = .70, m = 0; for (int i = 0; i < 40; i++) { m = .5 * (p + q); if (water(m) > mix(n0, n1, double(j) / NL)) p = m; else q = m; } lam[j] = m; }
  for (int j = 0; j < NL; j++) { f3 c; for (int i = 0; i < 8; i++) c += spectrum(float(mix(lam[j], lam[j + 1], (i + .5) / 8) * 1000)) * float(lam[j + 1] - lam[j]); sum += c; col[j] = f4(c, 0); }
  for (auto& c : col) c = {c.x / sum.x, c.y / sum.y, c.z / sum.z, 0};
  std::vector<std::thread> th; for (int j = 0; j < NL; j++) th.emplace_back([&, j] {
    double l = .5 * (lam[j] + lam[j + 1]), n = water(l), ng = waterG(l); const double FAR = 60;
    for (int i = 0; i <= NB; i++) {
      auto put = [&](int k, d2 p, d2 d, double s, double len, double g, double w) { seg[(size_t(j) * NS + k) * (NB + 1) + i] = {{float(p.x), float(p.y)}, {float(d.x), float(d.y)}, float(s), float(len), float(g), float(w)}; };
      d2 p = entry(lo * i / NB), d{1, 0}, N = shapeN(p); double c = std::max(-dot(d, N), 1e-6), g = std::sqrt(1 - (1 - c * c) / (n * n)), rs = (c - n * g) / (c + n * g), rp = (n * c - g) / (n * c + g), s = p.x, as = 1 - rs * rs, ap = 1 - rp * rp;    // the two polarisations go through separately
      put(0, p, d + N * (2 * c), s, FAR, 1, .5 * (rs * rs + rp * rp)); d = norm(d * (1 / n) + N * (c / n - g));
      for (int k = 0; k < CHORDS; k++) {
        double t = -2 * dot(p, d); for (int q = 0; q < 8; q++) { d2 x = p + d * t; t -= shapeF(x) / std::max(dot(shapeN(x), d), .02); } put(1 + k, p, d, s, t, ng, .5 * (as + ap));
        p = p + d * t; s += t * ng; N = shapeN(p); c = std::max(dot(d, N), 1e-6); double q = 1 - n * n * (1 - c * c), e = std::sqrt(std::max(q, 0.)); rs = q > 0 ? (n * c - e) / (n * c + e) : 1; rp = q > 0 ? (c - n * e) / (c + n * e) : 1;
        if (k < EXITS) put(1 + CHORDS + k, p, q > 0 ? norm(d * n + N * (e - n * c)) : d, s, FAR, 1, q > 0 ? .5 * (as * (1 - rs * rs) + ap * (1 - rp * rp)) : 0);
        as *= rs * rs; ap *= rp * rp; d = norm(d - N * (2 * c)); } } });
  for (auto& t : th) t.join();
}

// Where the drop shows the light source to an eye: for every wavelength, the rays of the fan that leave through it.
void Drop::glints(f3 eye, int stepL, int stepB, std::vector<Glint>& out) const {
  double rc = std::hypot(eye.y, eye.z); if (rc < 1e-3) return; f3 e(0, float(eye.y / rc), float(eye.z / rc)); const double SUN = .004;            // angular radius of the source
  for (int j = 0; j < NL; j += stepL) for (int k : {0, 1 + CHORDS, 2 + CHORDS, 3 + CHORDS}) { const Seg* q = &seg[(size_t(j) * NS + k) * (NB + 1)];
    f3 c; for (int m = j; m < std::min(j + stepL, NL); m++) c += f3(col[m].x, col[m].y, col[m].z);
    for (int sg = -1; sg <= 1; sg += 2) { d2 C{eye.x, sg * rc}; auto G = [&](int i) { return crs({q[i].d.x, q[i].d.y}, C - d2{q[i].p.x, q[i].p.y}); }; double g0 = G(0);
      for (int i = 0; i + stepB <= NB; i += stepB) { double g1 = G(i + stepB); if ((g0 < 0) != (g1 < 0)) { double f = g0 / (g0 - g1); auto &u = q[i], &v = q[i + stepB]; d2 p{mix(double(u.p.x), double(v.p.x), f), mix(double(u.p.y), double(v.p.y), f)}, d{u.d.x, u.d.y};
          if (dot(d, C - p) > 0) { double D = len(C - p), E = .5 * std::abs(double(b[i + stepB]) * b[i + stepB] - double(b[i]) * b[i]) / (rc * std::max(std::abs(g1 - g0), SUN * D * .3)) * mix(double(u.w), double(v.w), f);
            if (E > 0) out.push_back({f3(float(p.x), 0, 0) + e * float(p.y * sg), c * float(E), float(mix(double(u.s), double(v.s), f))}); } } g0 = g1; } } }
}

void Drop::load(const Hall& hall) {
  skin = hall.texA[2].s; relief = hall.texB[2].s;
  aa.init(g.w, g.h); trace(); segB = buffer(seg); bB = buffer(b); colB = buffer(col); par = buffer(1024 * 2, UPLOAD); spots = buffer((sizeof(Spot) * SPOTS + sizeof(GGlint) * GLINTS) * 2, UPLOAD);
  field = image2(FW, FH, VK_FORMAT_R16G16B16A16_SFLOAT, mipCount(FW, FH), true); back = image2(g.w / 2, g.h / 2, VK_FORMAT_R16G16B16A16_SFLOAT, 1, true); away = image2(g.w, g.h, VK_FORMAT_R32_SFLOAT); waveFlash.init(); waveGlow.init();
  dye = image2(2048, 2048, VK_FORMAT_R16G16_SFLOAT, 12); { struct { int dst, n; float in, out; } p = {dye.u[0], dye.w, INNER, OUTER}; now([&](VkCommandBuffer c) { runPx(c, comp("cistern/drop_dye.comp"), p, dye.w, dye.w); }); genMips(dye); }
  GfxDesc d; d.vs = "cistern/drop_cells.vert"; d.fs = "cistern/drop_cells.frag"; d.color = {VK_FORMAT_R16G16B16A16_SFLOAT}; d.blend = 1; d.topo = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP; cells = gfx(d);
  d.vs = "cistern/drop_spot.vert"; d.fs = "cistern/drop_spot.frag"; spot = gfx(d); d.vs = "cistern/drop_dust.vert"; grains = gfx(d);
  { u32 x = 7; auto r = [&] { x = x * 1664525u + 1013904223u; return float(x >> 8) / 16777216; }; for (int i = 0; i < 1600; i++) dust.push_back({mix(-13.f, 14.f, r()), mix(-9.f, 9.f, r()), mix(-14.f, 8.f, r()), .03f + std::pow(r(), 6.f)}); }
  // what the source sends, one front for every note of the pad
  for (Groove* q : {&flash, &glow, &direct}) q->init(T(17), T(23)); std::vector<mus::Event> pad; float loud = 0; for (auto& e : mus::events("pad")) if (e.t > T(17.9) && e.t < T(21.9) && (pad.empty() || e.t > pad.back().t + .05)) pad.push_back(e), loud = std::max(loud, e.vel); for (auto& e : pad) e.vel /= loud;
  if (pad.empty()) for (int k = 0; k < 4; k++) pad.push_back({T(18 + k), 1, k & 1 ? 58.f : 57.f, float(mus::beat(4))});
  const double RISE = .001, HOLD = .004, TAIL = .003; flashLen = float(RISE + HOLD + 6 * TAIL);
  for (auto& e : pad) { f3 c = e.pitch > 57.5f ? f3(.92f, .98f, 1.06f) : f3(1.06f, .99f, .92f); notes.push_back(e.t); flash.flash(e.t, c * (80 * e.vel), RISE, HOLD, TAIL); glow.flash(e.t, c * (.06f * e.vel), .004, .05, .45); direct.flash(e.t, c * (34 * e.vel), .002, .02, .20); }
  for (Groove* q : {&flash, &glow, &direct}) q->done();
  fprintf(stderr, "drop: %.3f mm, light crosses it in %.3f beats\n", (shapeR(1) + shapeR(-1)), (shapeR(1) + shapeR(-1)) * waterG(.55) / (RATE * mus::beat(1)));
}

// ---- bars 18-22
void Drop::meet(Frame& f, const Frame& own, const Frame& flight, float k) {
  struct { int a, depth, b, dstDepth, w, h; float ea, eb, k; } p = {flight.hdr.u[0], flight.depth.u[0], own.hdr.u[0], away.u[0], f.w, f.h, flight.look.exposure, own.look.exposure, k}; barrier(f.c); runPx(f.c, comp("cistern/drop_meet.comp"), p, f.w, f.h); barrier(f.c); stamp(f.c, "drop meets the flight");
  f.hdr = own.hdr; f.depth = away; f.look = own.look; f.look.bokeh = flight.look.bokeh; f.look.contrast = mix(flight.look.contrast, own.look.contrast, k); f.look.saturation = mix(flight.look.saturation, own.look.saturation, k); f.look.glare = mix(flight.look.glare, own.look.glare, k);
  f.apart = flight.apart; f.cam = flight.cam; f.cam0 = flight.cam0; f.cam.lens *= (1 - k) * (1 - k * k);      // the stone behind her tear is blurred by the focus pass, the drop brings its blur along
}
// The camera. Until 18.0 it rides at the end of the flight to Medusa's eye (cistern.cpp), so that both see the drop from the same place through the same lens
static const float TWIST = .5f;
static Key keyAt(double bar) {
  static const Key keys[] = {
    {17.75, {-2.4f, 1.6f, 15.f}, {0, 0, 0}, 16, 27.53f, 1.1f, 1.5f}, {17.8, {-2.4f, 1.6f, 15.f}, {-.02f, -.05f, 0}, 16, 27.4f, 1.1f, 1.5f}, {17.85, {-2.4f, 1.6f, 15.f}, {-.08f, -.22f, 0}, 16, 25.2f, 1.1f, 1.5f}, {17.9, {-2.4f, 1.6f, 15.f}, {-.17f, -.45f, 0}, 16, 21.5f, 1.1f, 1.5f}, {17.95, {-2.4f, 1.6f, 15.f}, {-.25f, -.62f, 0}, 16, 17.2f, 1.1f, 1.5f}, {18.0, {-2.4f, 1.6f, 15.f}, {-.29f, -.68f, 0}, 16, 13.6f, 1.1f, 1.5f}, {18.05, {-2.38f, 1.62f, 15.f}, {-.32f, -.68f, 0}, 15.9f, 11.7f, 1.1f, 1.5f}, {18.12, {-2.3f, 1.7f, 15.f}, {-.34f, -.62f, 0}, 15.8f, 10.9f, 1.1f, 1.5f},      // into the belly of the tear: its neck goes out at the top of the picture
    {18.5, {-1.7f, 2.3f, 15.f}, {-.38f, -.26f, 0}, 15, 13, 1.1f, 1.6f}, {18.85, {-1.9f, 2.f, 17}, {.8f, .5f, 0}, 13, 17, 1.05f, 1.05f}, {19.15, {-2.17f, 1.78f, 18.26f}, {.99f, .09f, 0}, 11.6f, 20.9f, 1.01f, .76f}, {19.4, {-1.45f, 1.35f, 17}, {.71f, .07f, 0}, 9, 21, .9f, .7f}, {19.75, {-.8f, .9f, 15.5f}, {.2f, .1f, 0}, 5, 20, .8f, .6f}, {20.4, {-1.6f, .9f, 14}, {-1.0f, .5f, 0}, -4, 11.5f, .7f, .42f},
    {21.05, {-1.f, .7f, 13}, {-.75f, .5f, 0}, -7, 10.5f, .7f, .4f}, {21.21, {-.36f, .6f, 12.92f}, {-.32f, .51f, 0}, -6.3f, 10.5f, .7f, .4f},      // and then into the golden edge of the front
    {21.35, {-.1f, .55f, 12.9f}, {-.2f, .5f, 0}, -4.5f, 9.4f, .6f, .4f}, {21.5, {-.3f, .62f, 12.9f}, {-.44f, .62f, 0}, -1, 5.4f, .4f, .42f}, {21.65, {-.48f, .73f, 12.9f}, {-.52f, .74f, 0}, 3, 2.4f, .2f, .43f}, {21.78, {-.527f, .75f, 12.9f}, {-.527f, .75f, 0}, 4.4f, 1, .08f, .36f}, {21.9, {-.527f, .75f, 12.9f}, {-.527f, .75f, 0}, 4.4f, .38f, .02f, .21f}, {22.0, {-.527f, .75f, 12.9f}, {-.527f, .75f, 0}, 4.4f, .13f, 0, .14f}, {22.06, {-.527f, .75f, 12.9f}, {-.527f, .75f, 0}, 4.4f, .06f, 0, .13f}};
  Key k = path(keys, bar); if (const char* e = gpu::hook("DCAM")) sscanf(e, "%f,%f,%f,%f,%f,%f,%f,%f,%f,%f", &k.pos.x, &k.pos.y, &k.pos.z, &k.at.x, &k.at.y, &k.at.z, &k.roll, &k.fov, &k.lens, &k.expo);
  k.at.z = len(k.at) < shape.R * .98f ? veilZ(k.at.x, k.at.y, TWIST) : 0; return k;
}
float Drop::dusk(double bar) { return track(bar, {{17.80, -32}, {17.86, -22}, {17.93, -12}, {18.0, -6}, {18.1, -2}, {18.25, 1.5f}, {18.5, 4.5f}, {18.8, 9}, {19.1, 15}}); }
Cam Drop::eye(double bar) { const Key k = keyAt(bar); Cam c; c.pos = k.pos; c.at = k.at; c.fov = k.fov; c.roll(k.roll); return c; }
void Drop::inside(Frame& f) {
  VkCommandBuffer c = f.c; double t = f.t, b_ = mus::bars(t), x = needle(t), x0 = needle(t - f.shutter);
  const Key k = keyAt(b_); const Cam cam0 = eye(mus::bars(t - f.shutter)), cam = eye(b_); f3 fw = cam.fwd(), rt = cam.right(), up = cam.upv(); float ty = std::tan(k.fov * kPi / 360), tx = ty * f.w / f.h, D = len(k.pos), focus = len(k.at - k.pos);
  { float h = dot(k.at, fw), r2 = shape.R * shape.R - dot(k.at, k.at) + h * h; if (r2 > 0) focus -= (h + std::sqrt(r2)) * (1 - 1 / 1.334f); }                        // what lies in water looks nearer

  // the wave: optical length 0 in the table lies S0 before the middle of the drop; the front reaches its near pole on the note
  double pole = shapeR(-1), mv = x - x0; waveFlash.update(c, f.slot, flash, x + (S0 - pole) / RATE - .5 * mv, mv, RATE, float(S0 + 35)); waveGlow.update(c, f.slot, glow, x + (S0 - pole) / RATE - .5 * mv, mv, RATE, float(S0 + 35)); stamp(c, "drop wave");
  // the light field: what the camera sees, and always the whole drop, because of the reflections
  float seen = D * tx, r1 = std::min(std::max(seen * 1.2f, shape.R * 1.5f), 11.f), texel = 2 * r1 / FW, room = r1 - shape.R * 1.05f, x1 = -r1 + std::min(std::max(k.at.x, -room), room); 
  { struct { u64 seg, b, col; WaveRef w; float x0, r1, texel, s0, soft, lo, hi; int nb, ns, pieces, stepL; float gain[10]; } p = {segB.a, bB.a, colB.a, ref(waveGlow), x1, r1, texel, float(S0), texel * 1.5f, 0, 0, NB, NS, 8, 2, {}};
    // every reflection inside loses nine tenths or more of the light; brought up here so that one exposure shows them all. The third one is a
    // curtain of colours until it comes to a focus at 21.5, which would burn a hole into the picture
    const float g0[10] = {1, 1, 6, 14, mix(24.f, 4.f, smooth(21.42f, 21.55f, float(b_))), 30, 1, 6, 14, 24}; for (int i = 0; i < 10; i++) p.gain[i] = g0[i];
    auto strips = [&](double t0, double t1) { const double m = 14 * texel; p.lo = float((x - t1) * RATE - pole - m); p.hi = float((x - t0 + mv) * RATE - pole + m); if (p.hi < -pole) return; push(c, &p, sizeof p); vkCmdDraw(c, 2 * (p.pieces + 1), NL / p.stepL * NS * NB * 2, 0, 0); };
    beginRender(c, {{&field}}); bind(c, cells); strips(notes[0], x); p.w = ref(waveFlash); p.pieces = 2; p.stepL = 1; for (double n : notes) strips(n, n + flashLen); endRender(c); barrier(c); stamp(c, "drop light");
    for (int l = 1; l < field.mips; l++) { struct { int src, dst, level, w, h; } m = {field.s, field.u[l], l, std::max(1, FW >> l), std::max(1, FH >> l)}; runPx(c, comp("cistern/drop_mips.comp"), m, m.w, m.h); barrier(c); } stamp(c, "drop mips"); }

  // glints of the source on this drop and on others, far out of focus
  Spot* sp = (Spot*)((u8*)spots.p + (sizeof(Spot) * SPOTS + sizeof(GGlint) * GLINTS) * f.slot); GGlint* gl = (GGlint*)(sp + SPOTS); u64 spA = spots.a + (sizeof(Spot) * SPOTS + sizeof(GGlint) * GLINTS) * f.slot; int nb = 0, ns = 0, ng = 0;
  float px = 2 * ty / f.h; auto shown = [&](float s) { return direct.mean(x - mv - (s + pole) / RATE, x - (s + pole) / RATE); };
  auto disc = [&](f3 p, f3 e, float rim, int& n) { f3 v = p - k.pos; float z = dot(v, fw); if (z < .2f || n >= SPOTS || std::max(e.x, std::max(e.y, e.z)) < 1e-9f) return; float r = std::max(1.1f, .5f * k.lens * std::abs(z - focus) / (z * focus) / px), om = kPi * r * r * px * px;
    f2 q{(dot(v, rt) / (z * tx) * .5f + .5f) * f.w, (.5f - dot(v, up) / (z * ty) * .5f) * f.h}; if (q.x < -r || q.y < -r || q.x > f.w + r || q.y > f.h + r) return; sp[n++] = {q, r, rim, e / om, std::max(1.f, r * .03f)}; };
  const float DUST = 1e-3f;
  static const f4 others[] = {{-3, 5, -18, 2.0f}, {1, 7.5f, -26, 2.4f}, {2, -5.5f, -22, 1.9f}, {3, 2.8f, -36, 2.5f}, {4, -9, -44, 2.2f}, {5, 7, -30, 2.0f}, {6, -3, -27, 2.2f}, {7, 12, -52, 2.4f}, {8, 1.5f, -40, 2.2f}, {10, -8, -60, 2.5f}, {-1, -11, -48, 2.3f}, {-6, -4, -40, 2.6f},
    {-4.5f, 11, -56, 1.8f}, {-2.5f, -2, -64, 2.0f}, {-.5f, 15, -72, 2.3f}, {.5f, 4.5f, -58, 1.7f}, {1.5f, -14, -66, 2.2f}, {2.5f, 9, -48, 1.6f}, {3.5f, -5, -70, 2.4f}, {4.5f, 17, -80, 2.2f}, {5.5f, -1.5f, -52, 1.6f}, {6.5f, 6, -76, 2.3f}, {8.5f, -12, -62, 1.9f}, {9.5f, 3, -84, 2.5f}, {11.5f, 10, -68, 2.0f}, {12, -6, -46, 1.8f}};      // x: the beat after the note on which the front gets there
  std::vector<Glint> v; for (auto& o : others) { float m = o.w / shape.R; f3 at(float(o.x * RATE * mus::beat(1) - pole + o.w), o.y, o.z); v.clear(); glints((k.pos - at) / m, 4, 4, v); for (auto& q : v) { f3 e = q.c * shown(at.x + q.s * m), w = at + q.p * m; disc(w, e * .5f, 1.2f, nb); if (ng < GLINTS && e.x + e.y + e.z > 1e-7f) gl[ng++] = {w, o.w * .08f, e * .5f}; } }
  for (auto& m : dust) if (m.x < 0 || std::hypot(m.y, m.z) > b.back()) { f3 at(m.x, m.y, m.z); disc(at, shown(m.x) * (m.w * DUST / dot(at - k.pos, at - k.pos)), 1.2f, nb); }          // the drop's shadow stays dark
  ns = nb; v.clear(); glints(k.pos, 1, 1, v); for (auto& q : v) { f3 e = q.c * shown(q.s) * (.15f * smooth(19.8f, 19.f, float(b_))); const int n = ns; disc(q.p * .5f, e, 0, ns); if (ns > n) { const double u = x - (q.s + pole) / RATE; f3& s = sp[ns - 1].col; s = s / std::max(1.f, s.y / 60) * std::min(1.f, direct.mean(u - .08, u).y / std::max(direct.mean(u - mv, u).y, 1e-9f)); } }        // a convex mirror shows a far source half a radius below its surface. It is a point, which the front reaches at once: it takes .08 s to light up, else it pops
  struct { u64 s; f2 res; } sc = {spA, {float(f.w), float(f.h)}}; beginRender(c, {{&back}}); if (nb) { bind(c, spot); push(c, &sc, sizeof sc); vkCmdDraw(c, 4, nb, 0, 0); } endRender(c); barrier(c); stamp(c, "drop bokeh");

  DropP p{}; p.pos = k.pos; p.fwd = fw; p.right = rt; p.up = up; p.tx = tx; p.ty = ty; p.w = f.w; p.h = f.h; p.frame = int(f.t * 60); p.sh = shape; p.n = float(water(.55)); p.wave = ref(waveFlash); p.glow = ref(waveGlow); p.s0 = float(S0); p.field = field.s; p.x0 = x1; p.r1 = r1; p.texel = texel; p.back = back.s;
  p.focus = focus; p.lens = k.lens; p.water = .012f; p.mist = .0005f; p.reach = 25; p.bmax = b.back(); p.gl = spA + sizeof(Spot) * SPOTS; p.ng = ng; p.exposure = k.expo; p.roll = .7f; p.veil = .25f; p.wisp = .03f; p.dust = 4; p.twist = TWIST; p.inner = INNER * shape.R; p.outer = OUTER * shape.R; p.dye = dye.s;
  p.skin = skin; p.relief = relief; p.stone = f4(f3(1, .77f, .52f) * (.41f * smoother(19.15f, 18.3f, float(b_))), 16); p.dusk = dusk(b_);      // her stone, still lit when we come; that light goes on, and the dark that follows it goes over the stone while the front crosses the drop
  u64 off = 1024 * f.slot; static_assert(sizeof p <= 1024); memcpy((u8*)par.p + off, &p, sizeof p);
  struct { u64 b; int hdr, depth, id; u64 list; } pc = {par.a + off, f.hdr.u[0], f.depth.u[0], aa.id.u[0], aa.list.a}; aa.begin(c); runPx(c, comp("cistern/drop_in.comp"), pc, f.w, f.h); barrier(c); stamp(c, "drop");
  aa.find(c, f.hdr, k.expo); aa.more(c, comp("cistern/drop_in_edge.comp"), pc); barrier(c); stamp(c, "drop edges");
  beginRender(c, {{&f.hdr, false}}); bind(c, grains); push(c, &pc, sizeof pc); vkCmdDraw(c, 4, GRAINS, 0, 0); if (ns > nb) { bind(c, spot); push(c, &sc, sizeof sc); vkCmdDraw(c, 4, ns - nb, 0, nb); } endRender(c); barrier(c); stamp(c, "drop dust");
  f.cam = cam; f.cam0 = cam0; f.look = Look(); f.look.exposure = k.expo; f.look.scale = b_ < 21.5 ? SCALE : slower(b_);                   // in millimetres, as is the depth
}
