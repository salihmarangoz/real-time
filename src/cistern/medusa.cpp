#include "medusa.h"
#include "drop.h"
#include <cstdio>
#include <cstdlib>
using namespace gpu;
using cis::PITCH;

static u64 hash(u64 key, const void* p, size_t n) { for (size_t k = 0; k < n; k += 8) { u64 w = 0; memcpy(&w, (const u8*)p + k, std::min<size_t>(8, n - k)); key = (key ^ w) * 1099511628211ull; key ^= key >> 29; } return key; }
struct HeadV { f3 p; u32 n, att, vis, spread, pad, ir[8]; };                         // as in medusa_head.glsl
static const float WATER = .93f;                                                     // the sculpture's height at the waterline
static const f3 LAMP(0, 1.6f, 0);
static const u64 REF = 1024; static_assert(sizeof(Medusa::Ref) <= REF);

void Medusa::load(Hall& h) {
  hall = &h; Mesh m; std::vector<u8> att; if (!loadRtm(assetPath("cistern/medusa_0.rtm"), m) || !readFile(assetPath("cistern/medusa_0.att"), att) || att.size() != m.p.size() * 4) { fprintf(stderr, "medusa: no mesh\n"); return; }
  // she stands under the second column from the lamp, turned a little towards it (its mirror image on the other side of the lamp is the Column of Tears)
  const float yaw = 21 * kPi / 180; front = {std::sin(yaw), 0, std::cos(yaw)}; side = {std::cos(yaw), 0, -std::sin(yaw)}; foot = f3(-1.5f * PITCH, 0, -.5f * PITCH) + front * .60f;
  r.at = foot; r.water = WATER; r.R[0] = -side; r.R[1] = {0, -1, 0}; r.R[2] = front; r.tear = seen(-.165f, .1800f, .3430f);
  { const float a = .43f, e = .07f; const f3 c = (side * -std::sin(a) + front * std::cos(a)) * std::cos(e) + f3(0, std::sin(e), 0); dropX = norm(r.tear - LAMP); const f3 p = norm(c - dropX * dot(c, dropX)), q = cross(dropX, p); dropY = p * .10607f + q * .99436f; dropZ = p * .99436f - q * .10607f; }      // so that the flight comes in half from the side and a little from above; the two numbers: the first camera of 18 stands 1.6 mm up and 15 mm before the drop
  std::vector<HeadV> v(m.p.size()); for (size_t k = 0; k < v.size(); k++) { v[k] = {}; v[k].p = m.p[k]; v[k].n = cis::packNormal(m.n[k]); memcpy(&v[k].att, &att[k * 4], 4); }
  vb = buffer(v); ib = buffer(m.idx); r.v = vb.a; r.i = ib.a; as = blas({{vb.a, sizeof(HeadV), u32(v.size()), ib.a, u32(m.idx.size() / 3)}});
  const f3 *R = r.R, o = foot + f3(0, WATER, 0); const float t[12] = {R[0].x, R[1].x, R[2].x, o.x, R[0].y, R[1].y, R[2].y, o.y, R[0].z, R[1].z, R[2].z, o.z}; memcpy(inst.m, t, 48); inst.custom = 0xfffffe; inst.mask = 1; inst.blas = as.a;
  own = tlas(1); now([&](VkCommandBuffer c) { build(c, own, {inst}); }); r.tlas = own.as.idx; refs = buffer(REF * 2, UPLOAD); glow.init(); emission(); bake(hash(1469598103934665603ull, v.data(), v.size() * sizeof(HeadV)));
}
float Medusa::reach(f3 p) const { return len(p - LAMP); }
Cam Medusa::atTear(Cam c) const { auto to = [&](f3 v) { return (dropX * v.x + dropY * v.y + dropZ * v.z) * .001f; }; c.pos = r.tear + to(c.pos); c.at = r.tear + to(c.at); c.up = norm(to(c.up)); c.mirror = true; return c; }
// Metres of light per second of the film, by bars from 17 on: straight lines between their logarithms
static const double PACE[][2] = {{0, 1.5}, {.25, .756}, {.5, .223}, {.625, .193}, {.75, .040}, {.96, .040}, {1, .020}}; static const int PACES = sizeof PACE / sizeof *PACE - 1;
double Medusa::way(double t) {
  double x = mus::bars(t) - 17, s = PACE[0][1] * mus::bar(1 + std::min(x, 0.)); for (int i = 0; i < PACES && x > PACE[i][0]; i++) { double a = PACE[i][1], b = PACE[i + 1][1], k = std::log(b / a) / (PACE[i + 1][0] - PACE[i][0]), u = std::min(x, PACE[i + 1][0]) - PACE[i][0]; s += mus::bar(1) * a * (std::abs(k) < 1e-9 ? u : (std::exp(k * u) - 1) / k); } return s;
}
double Medusa::needle(double t) const { return reach(seen(.30f, .42f, .10f)) + .258 + way(t); }          // when bar 16 begins, the light has come over the edge of the block; on 16.5 the water begins to answer
// The source stands still, so everything but its emission is worked out once: medusa_bake.comp per vertex (cached on disk), medusa_maps.comp two maps
void Medusa::bake(u64 key) {
  const float RADIUS = .05f; const u32 nv = u32(vb.size / sizeof(HeadV)); memcpy(refs.p, &r, sizeof r); std::vector<u8> d; std::vector<HeadV> v(nv);
  // the cache: a key made of the mesh, her place and the lamp, then 40 bytes per vertex
  std::string cache = assetPath("cistern/medusa_bake.bin"); key = hash(hash(hash(key, &r.at, 52), &LAMP, 12), &RADIUS, 4);
  if (!gpu::hook("REBAKE") && readFile(cache, d) && d.size() == nv * 40ull + 8 && !memcmp(d.data(), &key, 8)) {
    read(vb, v.data(), vb.size); for (u32 k = 0; k < nv; k++) { const u8* q = &d[k * 40ull + 8]; memcpy(&v[k].vis, q, 8); memcpy(v[k].ir, q + 8, 32); } write(vb, v.data(), vb.size);
  } else {
    Buf tmp = buffer(nv * 32ull); struct { u64 h; f3 L; float radius; u32 first, count; int mode, pass; u64 tmp; } pc = {refs.a, LAMP, RADIUS, 0, 0, 0, 0, tmp.a}; Pipe* p = comp("cistern/medusa_bake.comp");
    for (int step = 0; step < 4; step++) { pc.mode = std::min(step, 2); pc.pass = step == 3; const u32 n = step < 2 ? 1 << 17 : 1 << 14; for (pc.first = 0; pc.first < nv; pc.first += n) { pc.count = std::min(n, nv - pc.first); now([&](VkCommandBuffer c) { run(c, p, pc, (pc.count + 63) / 64); }); } }
    free(tmp); read(vb, v.data(), vb.size); d.resize(nv * 40ull + 8); memcpy(d.data(), &key, 8); for (u32 k = 0; k < nv; k++) { u8* q = &d[k * 40ull + 8]; memcpy(q, &v[k].vis, 8); memcpy(q + 8, v[k].ir, 32); }
    if (FILE* f = fopen(cache.c_str(), "wb")) { fwrite(d.data(), 1, d.size(), f); fclose(f); }
  }
  shore = image2(1024, 1024, VK_FORMAT_R16_SFLOAT); mask = image2(1024, 1024, VK_FORMAT_R32_SFLOAT); r.shore = shore.s; r.mask = mask.s; r.shoreO = {-.80f, -.80f}; r.shoreS = 1 / 1.6f;
  r.mF = norm(seen(0, .1f, -.3f) - LAMP); r.mR = norm(cross(r.mF, {0, 1, 0})); r.mU = cross(r.mR, r.mF); r.mTan = .16f; memcpy(refs.p, &r, sizeof r);
  struct { u64 h; f3 L; int dst, n, mode; } mc = {refs.a, LAMP, shore.u[0], 1024, 0}; now([&](VkCommandBuffer c) { Pipe* p = comp("cistern/medusa_maps.comp"); runPx(c, p, mc, 1024, 1024); mc.dst = mask.u[0]; mc.mode = 1; runPx(c, p, mc, 1024, 1024); });
}
// One flash, a metre thick, and then a light that stays: it goes with us to her tear. The needle runs in metres of light. Its edge falls off by a power
// of its age, so that from 2 m away and from 4 cm it looks the same: white, and warm behind it
void Medusa::emission() {
  const f3 warm(1.f, .80f, .57f), ember(1.f, .50f, .21f); flash.init(-1, 5, .00025);
  flash.add(0, 2, [&](double q) { float x = float(q), end = 1 - smooth(.55f, 1.9f, x); return mix(warm, ember, smooth(.4f, 1.8f, x)) * (30 * (1 + .7f * std::exp(-x / .05f)) * smooth(0, .007f, x) * end * end); }); 
  const double last = needle(mus::bar(17.83)) - reach(r.tear); flash.add(last, 5, [&](double q) { float x = float(q - last), edge = std::pow(1 + x / .004f, -.7f); return mix(warm, f3(1, .97f, .92f), edge) * (8 * (1 + 2 * edge) * smooth(0, .001f, x)); }); flash.done();
  // Marble gives light back late: most of it at once, a little after a way of centimetres to a metre inside the stone (t^-1.5, red lives longest)
  late.init(-1, 5, .00025); const float life[3] = {.71f, .37f, .21f}; auto ch = [](f3& c, int k) -> float& { return k == 0 ? c.x : k == 1 ? c.y : c.z; };
  for (int k = 0; k < 3; k++) { float sum = 0; for (int pass = 0; pass < 2; pass++) for (int j = 0; j < 6; j++) { double t0 = .0015 * std::pow(3.6, j), t = 1 / (1 / t0 + 1 / life[k]), w = std::pow(t0, -.5) * t / t0; if (!pass) { sum += float(w); continue; }
      double y = 0, a = std::exp(-late.dx / t); for (size_t i = 0; i < flash.e.size(); i++) { y = y * a + (1 - a) * ch(flash.e[i], k); ch(late.e[i], k) += float(y * w / sum); } } }
  late.done();
}

void Medusa::stone(Frame& f, const View& q) {
  Params p; hall->prepare(f, q, flash, p, {inst}); const double mv = q.needle - q.needle0; glow.update(f.c, f.slot, late, q.needle - .5 * mv, mv, lightRate(q.scale), q.range); barrier(f.c);
  Ref h = r; h.glow = ref(glow); h.gain = .55f; h.wet = 1; h.bounce = 1.8f; h.ripple = q.waves; const float b = float(mus::bars(f.t)); h.end = b < 17.8f ? 0 : reach(r.tear) + .001f * Drop::dusk(b); h.night = 1 - .8f * smooth(17.8f, 18, b); h.neck = 1 - smooth(17.88f, 17.98f, b); memcpy((u8*)refs.p + REF * f.slot, &h, sizeof h);
  struct { u64 b; int hdr, depth, id; u64 list, own; } pc = {hall->put(f, p), f.hdr.u[0], f.depth.u[0], hall->aa.id.u[0], hall->aa.list.a, refs.a + REF * f.slot};
  hall->aa.begin(f.c); runPx(f.c, comp("cistern/medusa.comp"), pc, f.w, f.h); barrier(f.c); stamp(f.c, "medusa"); hall->aa.find(f.c, f.hdr, q.exposure, q.cam.focus < .4f ? .05f : .16f);          // near the drop: fine lines in the water, and little else that is sharp
  hall->aa.more(f.c, comp("cistern/medusa_edge.comp"), pc); barrier(f.c); stamp(f.c, "her edges");
}
