#include "laser.h"
#include "lantern.h"
#include <cstdio>
#include <cstdlib>
using namespace gpu;
using cis::PITCH;

static const double RATE = lightRate(13e6), T0 = mus::bar(44);
static const float WATER = 1.333f;
static const f3 RED(1.f, .09f, .035f), GREEN(.09f, .80f, .15f), BLUE(.08f, .22f, .97f);
static float metres(double bar) { return float((mus::bar(bar) - T0) * RATE); }          // a moment as metres of light since bar 44

void Laser::load(Hall& h, Crown& c, Motes& m) {
  hall = &h; crown = &c; motes = &m; tl = tlas(u32(h.sc.inst.size()) + 8); params = buffer(8192 * 2, UPLOAD); beams = buffer(8192 * 2, UPLOAD); rays = buffer(64, GPU); paths(); bodies();
  // free distance from every lamp in every direction
  Pipe* s = comp("cistern/shadow.comp"); ImgDesc d; d.w = d.h = 512; d.layers = 6; d.cube = true; d.f = VK_FORMAT_R16_SFLOAT;
  for (auto& q : lamps) { if (q.wide < 0) continue; Img i = image(d); struct { f3 L; int tlas, dst, n, mirror; } pc = {q.p + f3(0, LIFT, 0), h.tlFar.as.idx, i.u[0], 512, 0}; now([&](VkCommandBuffer c) { run(c, s, pc, 64, 64, 6); }); q.cube = i.s; cubes.push_back(i); }
  echoes();
}
// How the hall answers every flash: tables of laser_echo.glsl, cached on disk, and room for what they add up to in a picture
void Laser::echoes() {
  const u32 CELLS = 40 * 9 * 40, BINS = 8; const float CELL = PITCH / 4; const u64 one = u64(CELLS) * BINS * 8; echo = buffer(one * lamps.size()); u64 at = echo.a, key = 1469598103934665603ull + hall->lmH; Pipe* p = comp("cistern/laser_gather.comp"); std::vector<u8> f;
  for (auto& q : lamps) { if (q.wide < 0) continue; q.echo = at; at += one; q.from[0] = int(std::floor(q.p.x / CELL)) + 58 - 20; q.from[1] = int(std::floor(q.p.z / CELL)) + 26 - 20; for (float x : {q.p.x, q.p.y, q.p.z, q.col.x, q.col.y, q.col.z, q.soft}) key = (key ^ u64(std::lround(x * 1e4f))) * 1099511628211ull; }
  char name[64]; snprintf(name, sizeof name, "cistern/laser_echo2_%016llx.bin", (unsigned long long)key); const std::string cache = assetPath(name);
  if (readFile(cache, f) && f.size() == echo.size) write(echo, f.data(), f.size());
  else {
    for (auto& q : lamps) {
      if (!q.echo) continue; const f3 k = q.col / (q.col.x + q.col.y + q.col.z); auto rho = [&](f3 a) { return dot(a, k); }; struct { u64 to, rec; f3 L, rho; int from[2], tlas, pass; float soft; } pc = {q.echo, hall->recs.a, q.p, {rho({.55f, .36f, .26f}), rho({.42f, .31f, .25f}), rho({.47f, .46f, .44f})}, {q.from[0], q.from[1]}, hall->tlFar.as.idx, 0, q.soft};
      now([&](VkCommandBuffer c) { run(c, p, pc, CELLS / 64); barrier(c); pc.pass = 1; run(c, p, pc, CELLS / 64); }); }
    f.resize(echo.size); read(echo, f.data(), f.size()); if (FILE* o = fopen(cache.c_str(), "wb")) { fwrite(f.data(), 1, f.size(), o); fclose(o); } }
  ImgDesc d; d.w = 116; d.h = 9; d.d = 52; for (auto& i : bounced) i = image(d);
}
float Laser::cast(f3 o, f3 d) {
  f4 r[2] = {f4(o + f3(0, LIFT, 0), 0), f4(d, 0)}; write(rays, r, sizeof r); struct { u64 rays; int tlas; } pc = {rays.a, hall->tlFar.as.idx}; now([&](VkCommandBuffer c) { run(c, comp("cistern/laser_trace.comp"), pc, 1); }); read(rays, r, sizeof r); return r[0].w;
}
void Laser::leg(f3 a, f3 b, float at, f3 col, float power) { legs.push_back({a, at, norm(b - a), len(b - a), col, a.y + b.y < 0 ? WATER : 1.f, power}); }
// Light passes: a thin shell with a tail of an eighth, and black behind it. Only the white one stays for a beat
void Laser::shot(const Lantern& L, float at) { hit(L.p, at, L.col, .5f); lamps.back().fog = {.10f, .10f}; }          // the flash as a lamp fires
void Laser::hit(f3 p, float at, f3 col, float power, bool white) {          // crest, thin, hold, wide, after; how it lights the mist: at the front, behind it
  float k[7] = {20, .3f, 1.1f, 1.2f, .3f, 1, .3f}; if (white) { const float w[7] = {140, .4f, 60, 8, .3f, 1.6f, .10f}; std::copy(w, w + 7, k); }
  if (const char* e = gpu::hook(white ? "WHITE" : "SHELL")) sscanf(e, "%f,%f,%f,%f,%f,%f,%f", &k[0], &k[1], &k[2], &k[3], &k[4], &k[5], &k[6]);
  lamps.push_back({p, at, col * power, k[0], k[1], k[2], k[3], k[4], white ? 2.2f : .25f, {k[5], k[6]}, -1, 0, {0, 0}});
}
// A lamp fires so that its pulse meets the water at p at this bar. A part is thrown back up to the stone, a part goes down to the ground
void Laser::dive(int lamp, f3 p, double bar) {
  Lantern& L = lanterns[lamp]; const f3 d = norm(p - L.p), col = L.col; const float at = metres(bar); L.fire0 = at - len(p - L.p); shot(L, L.fire0); leg(L.p, p, L.fire0, col, 1); hit(p, at, col, 1);
  f3 up(d.x, -d.y, d.z); float t = cast(p + f3(0, .01f, 0), up); leg(p, p + up * t, at, col, .5f); hit(p + up * (t - .05f), at + t, col, .4f);
  f3 lo = f3(d.x, 0, d.z) / WATER; lo.y = -std::sqrt(1 - dot(lo, lo)); t = cast(p - f3(0, .01f, 0), lo); leg(p, p + lo * t, at, col, .8f); hit(p + lo * (t - .05f), at + t * WATER, col, .4f);
}
void Laser::paths() {
  const f3 at[3] = {{1.539f, 3.31f, -0.088f}, {29.718f, 3.345f, 8.581f}, {16.146f, 3.26f, 11.69f}}, col[3] = {RED, GREEN, BLUE}; for (int i = 0; i < 3; i++) { lanterns[i] = {at[i], 0, col[i], 0}; lamps.push_back({at[i], -1e3f, col[i], 0, 0, 2.2f, -1, 0, .15f, {0, 0}, -1, 0, {0, 0}}); }          // they glow all the time
  dive(0, {18.303f, 0, 9.743f}, 44.5); dive(1, {20.647f, 0, 10.5f}, 45); dive(2, {25.131f, 0, 9.282f}, 45.5);
  // 46: hits on the sixteenths 0 2 4 6 9 11 13; 47.0 all three meet over the splash, a little apart, so that every shadow has edges in colours. fire: the sixteenth on which the lamp sends the pulse
  const f3 M[3] = {{.22f, .27f, 0}, {-.11f, .34f, .19f}, {-.11f, .20f, -.19f}};
  auto path = [&](int lamp, double fire, std::initializer_list<std::pair<double, f3>> l) { Lantern& L = lanterns[lamp]; f3 o = L.p; double t = fire; L.fire1 = metres(46 + fire / 16); shot(L, L.fire1); for (auto& q : l) { leg(o, q.second, metres(46 + t / 16), L.col, 1); hit(q.second, metres(46 + q.first / 16), L.col, 1, q.first == 16); o = q.second; t = q.first; } };
  path(0, -3, {{0, {2.687f, 2.445f, 7.026f}}, {6, {16.808f, 1.36f, 2.416f}}, {13, {2.612f, 0.596f, -6.965f}}, {16, M[0]}});
  path(1, -3, {{2, {17.34f, 2.696f, 7.808f}}, {9, {2.644f, 1.545f, 16.846f}}, {16, M[1]}});
  path(2, 0, {{4, {12.189f, 2.271f, 2.876f}}, {11, {-2.217f, 0.882f, 11.946f}}, {16, M[2]}});
}
// The lamps themselves: what throws shadows (mask 4), and glass and wires, which only the eye sees (8)
void Laser::bodies() {
  struct Rec { u64 v, i; int lm[2]; u32 seed, yaw; }; std::vector<Rec> r(hall->recs.size / sizeof(Rec)); static_assert(sizeof(Rec) == 32); read(hall->recs, r.data(), r.size() * sizeof(Rec));
  auto part = [&](const lantern::Part& m, Accel& a) { Buf v = buffer(m.v), i = buffer(m.i); keep.push_back(v); keep.push_back(i); a = blas({{v.a, sizeof(cis::Vtx), u32(m.v.size()), i.a, u32(m.i.size() / 3)}}); return Rec{v.a, i.a, {0, 0}, 0, 0}; };
  for (u32 k = 0; k < 3; k++) { const f3 p = lanterns[k].p; Rec q = part(lantern::iron(cast(p + f3(0, .6f, 0), f3(0, 1, 0)) + .7f), iron[k]); q.seed = 0x4c414d50u + k; r.push_back(q); } Rec q = part(lantern::glass(), glass); for (u32 k = 0; k < 3; k++) { q.seed = 0x4c414d50u + k; r.push_back(q); } recs = buffer(r);
}
// the stage: cameras near the red lamp, half under water (looks along -z), among the ricochets; then the nave with the splash (Crown::nave)
static const float NEAR[7] = {-3.3f, 2, .45f, 1.57f, 3.05f, 1.57f, 34}, WIDE[7] = {16.2f, 1.1f, 15.81f, 14.4f, 2.23f, 11.29f, 62}, STAND[2] = {19.86f, 18.88f};
void Laser::render(Frame& f) {
  struct Shot { Cam cam; float exposure = 4; bool split = false, splash = false; }; const double T = f.t; double b = mus::bars(T);
  auto shot = [&](double t) { Shot s; double b = mus::bars(t); Cam& c = s.cam;
    auto from = [&](const float* v) { c.pos = {v[0], v[1], v[2]}; c.at = {v[3], v[4], v[5]}; c.fov = v[6]; };          // up to 47.5 the camera stands still: only light moves
    if (b < 44.25) from(NEAR); else if (b < 46) { c.pos = {STAND[0], 0, STAND[1]}; c.at = c.pos + f3(0, 0, -1); c.fov = 64; s.split = true; } else if (b < 46.5) from(WIDE); else { s.splash = true; c = Crown::nave(b); }
    return s; };
  auto clock = [&](double t) { double b = mus::bars(t); for (double cut : {44., 46.}) if (b >= cut) b += .025 * (1 - smooth(0, .125f, float(mus::bars(t) - cut)));      // in the first picture of these two cuts the lantern before us has fired already, two pictures ago, so that its light stands in the dust at once; an eighth later all is on time again
    return b < 47.5 ? metres(b) : metres(47) + metres(44.5) * float(std::max(1 - (b - 47.5) * 4, .02)); };          // 47.5 the light runs back; its last foot stays, so that the last picture before 47.75 isn't black
  Shot s = shot(T), s0 = shot(T - f.shutter); if (len(s0.cam.pos - s.cam.pos) > 2) s0 = s;
  if (const char* e = gpu::hook("CAM")) { Cam& c = s.cam; sscanf(e, "%f,%f,%f,%f,%f,%f,%f", &c.pos.x, &c.pos.y, &c.pos.z, &c.at.x, &c.at.y, &c.at.z, &c.fov); s0 = s; } if (const char* e = gpu::hook("EXPO")) s.exposure *= float(atof(e));
  const Cam& c = s.cam; auto in = hall->instances(c.pos, false); for (auto& i : in) i.m[7] -= LIFT; for (u32 k = 0; k < 6; k++) { const f3 o = lanterns[k % 3].p; Inst n; const float m[12] = {1, 0, 0, o.x, 0, 1, 0, o.y, 0, 0, 1, o.z}; memcpy(n.m, m, 48); n.custom = u32(recs.size / 32) - 6 + k; n.mask = k < 3 ? 4 : 8; n.blas = k < 3 ? iron[k].a : glass.a; in.push_back(n); } build(f.c, tl, in, f.slot); barrier(f.c); stamp(f.c, "tlas");
  Params p{}; p.pos = c.pos; p.fwd = c.fwd(); p.right = c.right(); p.up = c.upv(); p.ty = std::tan(c.fov * kPi / 360); p.tx = p.ty * f.w / f.h; p.rec = recs.a; p.tlas = tl.as.idx; p.w = f.w; p.h = f.h; p.spare = gpu::hook("AASHOW") != nullptr; p.frame = 0; for (int i = 0; i < 3; i++) { p.texA[i] = hall->texA[i].s; p.texB[i] = hall->texB[i].s; } p.tile[0] = 1.2f; p.tile[1] = 2; p.tile[2] = 1; p.noise = hall->noise.s; p.waves = .6f; p.matter = 0; p.mistTex = hall->mist.s; p.waterMeshR = s.splash ? crown->heroBox : 0; p.exposure = s.exposure;
  Beams q{}; q.motion = float(RATE * f.shutter); q.now = clock(T) - .5f * q.motion; q.dust = .16f; q.glow = b < 44.25 ? .026f : b < 46 ? .040f : .030f; { const float clear = 1 - smooth(47.52f, 47.64f, float(b)); q.air = .012f * clear; q.wet = .035f * clear; } q.sink = {.11f, .045f, .065f}; q.bounce = 2.2f; q.port = .12f; q.split = s.split; q.crown = s.splash ? crown->ts.as.idx : -1; q.cv = crown->hero.v.a; q.ci = crown->hero.i.a; q.glass = mix(3.f, .9f, smooth(47.58f, 47.72f, float(b))); q.beam = 1.8f; q.aura = .0045f; q.lens = .30f; q.star = {0, .27f, 0, 1.5e5f * (1 - .7f * smooth(47.70f, 47.75f, float(b)))}; q.net = 12; if (const char* e = gpu::hook("STAR")) sscanf(e, "%f,%f", &q.star.w, &q.net); for (int i = 0; i < 3; i++) q.lantern[i] = lanterns[i]; if (const char* e = gpu::hook("LAMPS")) sscanf(e, "%f,%f", &q.aura, &q.lens); if (const char* e = gpu::hook("BEAMS")) sscanf(e, "%f,%f,%f,%f,%f,%f", &q.dust, &q.glow, &q.air, &q.wet, &q.bounce, &q.beam); if (const char* e = gpu::hook("SINK")) sscanf(e, "%f,%f,%f", &q.sink.x, &q.sink.y, &q.sink.z);
  // only what can be seen now
  for (auto& l : legs) if (b < 47.3 && q.now > l.at - 1 && q.now < l.at + l.len * l.n + 12 && q.legs < 32) q.leg[q.legs++] = l; const float sink = smooth(47.55f, 47.74f, float(b)); q.star.y = mix(.27f, .02f, sink); for (auto& l : lamps) if (l.wide < 0 || (q.now > l.at && q.now < l.at + 4 * l.wide + 21 && (b < 47.5 || l.at >= metres(47))) && q.lamps < 32) { Lamp& k = q.lamp[q.lamps++] = l; if (l.wide < 0) k.hold *= s.split ? 1.5f : s.splash ? .45f * (1 - sink) : 1.f; if (len(k.p) < 1) k.p = mix(k.p, f3(0, .02f, 0), sink), k.crest *= 1 - sink; }
  for (int i = 0; i < 3; i++) q.bounced[i] = bounced[i].s, q.before[i] = bounced[i + 3].s;
  // the same for the points of dust (motes.glsl, LASER): flashes, and pulses in the air as lamps in their tips
  std::vector<f4> dust; auto put = [&](f3 at, float far, f3 col, int cube, f3 d, float pulse) { float c; memcpy(&c, &cube, 4); dust.push_back(f4(at, far)); dust.push_back({col.x, col.y, col.z, c}); dust.push_back(f4(d, pulse)); };
  float sp[3] = {b < 47 ? 24.f : 34 * (1 - .85f * sink), 12, 2.2f}; if (const char* e = gpu::hook("SPECKS")) sscanf(e, "%f,%f,%f", sp, sp + 1, sp + 2);
  for (int i = 0; i < q.lamps; i++) { const Lamp& l = q.lamp[i]; if (l.wide > 0 && q.now - l.at < 40) put(l.soft > 1 ? mix(l.p, f3(0, .27f, 0), .7f) : l.p, q.now + .5f * q.motion - l.at, l.col * sp[0], l.cube, f3(0), 0); } for (int i = 0; i < q.legs; i++) { const Leg& l = q.leg[i]; const float x = q.now - l.at; if (x <= 0 || x >= l.len * l.n) continue; float far = sp[2]; for (auto& k : lanterns) if (len(k.p - l.a) < .01f) far = std::min(far, x);      /* just out of its lamp, its light can't be farther than it has come */ put(l.a + l.d * (x / l.n), far, l.col * (l.power * sp[1]), -1, l.d, 1); }
  p.nDrips = int(dust.size() / 3); p.drips = params.a + 8192 * u64(f.slot) + 4096; p.fog = .006f; p.falloff = 1.6f; p.motion = q.motion; memcpy((u8*)params.p + 8192 * f.slot + 4096, dust.data(), std::min<size_t>(dust.size() * 16, 4096)); static_assert(sizeof p <= 4096); memcpy((u8*)params.p + 8192 * f.slot, &p, sizeof p);
  static_assert(sizeof q <= 8192); memcpy((u8*)beams.p + 8192 * f.slot, &q, sizeof q); const u64 pa = params.a + 8192 * u64(f.slot), ba = beams.a + 8192 * u64(f.slot); Aa& aa = hall->aa;
  struct { u64 beams; int now[3], then[3]; } bc = {ba, {}, {}}; for (int i = 0; i < 3; i++) bc.now[i] = bounced[i].u[0], bc.then[i] = bounced[i + 3].u[0]; run(f.c, comp("cistern/laser_bounce.comp"), bc, 29, 3, 13); barrier(f.c); stamp(f.c, "laser: bounces");
  struct { u64 b, beams; int hdr, depth, id; u64 list; } pc = {pa, ba, f.hdr.u[0], f.depth.u[0], aa.id.u[0], aa.list.a}; struct { u64 b, beams; int dst; } mc = {pa, ba, hall->mist.u[0]};
  runPx(f.c, comp("cistern/laser_mist.comp"), mc, (f.w + 1) / 2, (f.h + 1) / 2); aa.begin(f.c); barrier(f.c); stamp(f.c, "laser: mist"); runPx(f.c, comp("cistern/laser.comp"), pc, f.w, f.h); barrier(f.c); stamp(f.c, "laser: hall");
  aa.find(f.c, f.hdr, s.exposure); aa.spread(f.c); aa.more(f.c, comp("cistern/laser_edge.comp"), pc); barrier(f.c); stamp(f.c, "laser: edges");
  View v; v.cam = c; v.cam0 = s0.cam; v.dust = {.gain = 30, .many = 90000, .lens = .02f, .focus = 7, .tail = b < 47 ? .30f : .55f, .see = .002f, .grain = 1.2f, .blaze = .3f, .near = s.split ? 3.5f : b > 47 ? 4.5f : 2.4f, .rich = 1.5f}; motes->find(f, v, p, pa, "_laser");
  f.cam = c; f.cam0 = s0.cam; f.look.exposure = s.exposure; f.look.scale = 13e6; f.look.contrast = 1.18f; f.look.saturation = 1.06f;
}
