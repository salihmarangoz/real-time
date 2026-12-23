#include "room.h"
#include <cstdio>
#include <filesystem>
#include <unistd.h>
using namespace gpu;

namespace city {
namespace {
const f3 HOLE(0, 1.72f, 0), PLACE(690, 10.7f, 400), OUT(-.8169f, 0, -.5768f);      // the hole in the room; from where the city is seen that stands on the wall (metres), and where one looks from there
const f3 HOME(2627, 22.4f, -1206), HOUT = norm(f3(-.9877f, 0, .1564f)), HX = HOUT * -1.f, HZ = cross(f3(0, 1, 0), HOUT);      // where the hole's house stands, on the slope of Uskudar across the water; where its front looks; the room's x and z there
const float RADIUS = .004f, TILT = 18, TY = .70f; const int NA = 2048, NB = 1024, LEVELS = 6, TILES = 16 * 9, WAYS = 48, STRIDE = WAYS + 4, TURNS = 64, RING = 64, SETS = city::Room::SETS, HOUSE = city::Room::HOUSE;      // of the hole; its widest camera looks up by so many degrees; half height of its picture; rows and columns of the map of planes through hole and camera; per corner of the mesh, see room.glsl; steps of the bake
struct Params {                                                // RoomParams in shaders/city/room.glsl
  f3 pos, fwd, right, up; float tx, ty; int w, h, frame, tlas; u64 idx, nrm, uv, id, move, glow, lamp; u32 clear; f3 hole; float radius; f3 pf, pr, pu; float ptx, pty; f3 wf, wr, wu; float wtx, wty; int pic, bright, noise;
  f3 a, q1, q2; float base, al0, al1, be0, be1; int polar[LEVELS], gone[LEVELS], veil, tex[SETS * 2]; float gain, air, bounce, blaze, exposure, open, focus, halo, zoom; f3 place, ex, ez, bulb;
  int house[HOUSE * 2]; f3 lane[4];
};
f3 atHome(f3 p) { p = p - HOLE; return HOME + HX * p.x + f3(0, p.y, 0) + HZ * p.z; }
f3 homeDir(f3 c) { return {dot(c, HX), c.y, dot(c, HZ)}; }
f3 roomDir(f3 c) { return {-dot(c, OUT), c.y, dot(c, cross(f3(0, 1, 0), OUT))}; }      // a direction of the city in the room
Cam looking(float tilt, float tall) { Cam c; tilt *= kPi / 180; c.pos = PLACE; c.at = PLACE + OUT * std::cos(tilt) + f3(0, std::sin(tilt), 0); c.fov = 2 * std::atan(tall) * 180 / kPi; return c; }
typedef _Float16 half;
// Per corner 144 numbers say how much light of each tile of the picture gets there. For light this faint two dozen mixtures of tiles
// will do: basis holds those that matter most (principal components, every corner as important as the surface round it is large), way the share of each per corner
void squeeze(const std::vector<half>& x, const std::vector<float>& size, u32 n, std::vector<float>& basis, std::vector<half>& way) {
  const int T = TILES, R = T + 4; std::vector<double> A(T * T), V(T * T); std::vector<float> f(T);
  for (u32 i = 0; i < n; i++) { float l = 0; for (int k = 0; k < T; k++) { f[k] = x[size_t(i) * R + k]; l += f[k] * f[k]; } if (l > 0) for (int a = 0; a < T; a++) { float g = f[a] / l * size[i]; for (int b = 0; b < T; b++) A[a * T + b] += g * f[b]; } }
  for (int i = 0; i < T; i++) V[i * T + i] = 1;
  for (int sweep = 0; sweep < 12; sweep++) for (int p = 0; p < T; p++) for (int q = p + 1; q < T; q++) {      // Jacobi: turns the axes until none of them has to do with another
    double h = A[p * T + q]; if (std::abs(h) < 1e-12) continue; double w = (A[q * T + q] - A[p * T + p]) / (2 * h), t = (w < 0 ? -1 : 1) / (std::abs(w) + std::sqrt(w * w + 1)), c = 1 / std::sqrt(t * t + 1), s = t * c; auto turn = [&](double& a, double& b) { double u = c * a - s * b; b = s * a + c * b; a = u; };
    for (int k = 0; k < T; k++) turn(A[k * T + p], A[k * T + q]); for (int k = 0; k < T; k++) turn(A[p * T + k], A[q * T + k]); for (int k = 0; k < T; k++) turn(V[k * T + p], V[k * T + q]); }
  std::vector<int> o(T); for (int i = 0; i < T; i++) o[i] = i; std::sort(o.begin(), o.end(), [&](int a, int b) { return A[a * T + a] > A[b * T + b]; }); double kept = 0, all = 0; for (int i = 0; i < T; i++) (i < WAYS ? kept : all) += A[o[i] * T + o[i]]; fprintf(stderr, "room: light over the walls baked, %.2f %% lost in %d ways\n", 100 * std::sqrt(all / (kept + all)), WAYS);
  basis.resize(WAYS * T); for (int w = 0; w < WAYS; w++) for (int t = 0; t < T; t++) basis[w * T + t] = float(V[t * T + o[w]]); way.assign(size_t(n) * STRIDE, 0);
  for (u32 i = 0; i < n; i++) { const half* a = &x[size_t(i) * R]; half* b = &way[size_t(i) * STRIDE]; for (int w = 0; w < WAYS; w++) { float g = 0; for (int t = 0; t < T; t++) g += float(a[t]) * basis[w * T + t]; b[w] = half(g); } for (int k = 0; k < 3; k++) b[WAYS + k] = a[T + k]; }
}
Img surface(const std::string& name) {
  std::vector<u8> d; if (!readFile(assetPath("room/" + name + ".tex"), d) || d.size() < 20) quit("assets/room/" + name + ".tex is missing."); u32 h[4]; memcpy(h, &d[4], 16); Img im = image2(h[0], h[1], h[3] ? VK_FORMAT_BC5_UNORM_BLOCK : VK_FORMAT_BC7_SRGB_BLOCK, h[2]);
  size_t at = 20; for (u32 m = 0; m < h[2]; m++) { size_t n = size_t(std::max(1u, (h[0] >> m) / 4)) * std::max(1u, (h[1] >> m) / 4) * 16; write(im, &d[at], n, 0, m); at += n; } return im;
}
}  // namespace

Cam Room::eye(const RoomShot& s) const { return looking(s.tilt, s.tall); }
Cam Room::there(Cam c) { c.pos = atHome(c.pos); c.at = atHome(c.at); return c; }
const f3 LANE[4] = {{-6.95f, -5.60f, -29.5f}, {-6.95f, -5.62f, -8.6f}, {-6.95f, -5.27f, 11.8f}, {-6.95f, -4.55f, 32}};
float lampsAt(f3 p) { p = homeDir(p - HOME); return mix(.16f, 1.f, sat(std::max(std::abs(p.z) - 50, std::max(-52 - p.x, p.x - 9)) / 9)); }
bool onSite(f3 p) { p = homeDir(p - HOME); return p.x < 11.5f && (p.x > -9 ? std::abs(p.z) < 45 : p.x > -17 && std::abs(p.z) < 27); }

void Room::load(Model& M) {
  Mesh m; if (!loadRtm(assetPath("room/dark.rtm"), m)) quit("assets/room/dark.rtm is missing."); std::vector<u32> n, order; for (auto& q : m.n) n.push_back(packN(q)); auto see = [&](u32 k) { u32 t = m.id[k] & 15; return t == 6 || t == 15; };
  for (int c = 0; c < 2; c++) { if (c) clear = u32(order.size()); for (u32 k = 0; k < m.id.size(); k++) if (see(k) == bool(c)) order.push_back(k); }      // what one sees through comes last, in an acceleration structure of their own: light goes through them
  std::vector<u32> tri, ids; for (u32 k : order) { ids.push_back(m.id[k]); for (int j = 0; j < 3; j++) tri.push_back(m.idx[k * 3 + j]); } corners = u32(m.p.size());
  // the house round it, from outside: a third structure, for rays from out there only
  Mesh h; if (!loadRtm(assetPath("room/house.rtm"), h)) quit("assets/room/house.rtm is missing."); u32 outer = u32(ids.size()); std::vector<f3> all = m.p; std::vector<f2> uvs = m.uv; std::vector<u32> kind; all.insert(all.end(), h.p.begin(), h.p.end()); uvs.insert(uvs.end(), h.uv.begin(), h.uv.end()); for (auto& q : h.n) n.push_back(packN(q)); for (u32 i : h.idx) tri.push_back(i + corners); ids.insert(ids.end(), h.id.begin(), h.id.end());
  pos = buffer(all); idx = buffer(tri); nrm = buffer(n); uv = buffer(uvs); id = buffer(ids);
  tl = tlas(3); std::vector<Inst> in(3); const u32 cut[4] = {0, clear, outer, u32(ids.size())}; for (int c = 0; c < 3; c++) { u32 from = cut[c]; bl[c] = blas({{pos.a, 12, u32(all.size()), idx.a + 12ull * from, cut[c + 1] - from}}); float I[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0}; memcpy(in[c].m, I, 48); in[c].blas = bl[c].a; in[c].custom = from; in[c].mask = 1u << c; } now([&](VkCommandBuffer c) { gpu::build(c, tl, in); });
  { const u8 paint[16] = {12, 1, 5, 4, 13, 2, 1, 1, 0, 2, 6, 3, 4, 2, 0, 2}; for (u32 i : h.id) { u32 t = i & 15, r = hash1(i >> 4) * 65535; kind.push_back(t == 8 ? 7 << 4 | 4 : (1u << 27 | r << 5 | paint[t]) << 4 | 3); }      // the city's own materials (surface.glsl), for the picture in the water: stone, and the paints of thing()
    kinds = buffer(kind); Inst q; const f3 o = atHome({}); float I[12] = {HX.x, 0, HZ.x, o.x, HX.y, 1, HZ.y, o.y, HX.z, 0, HZ.z, o.z}; memcpy(q.m, I, 48); q.blas = bl[2].a; q.custom = u32(M.tile.size()); q.mask = 2; M.tile.push_back({idx.a + 12ull * outer, nrm.a, uv.a, kinds.a}); M.inst.push_back(q); }
  pic = image2(g.w, g.h, VK_FORMAT_R16G16B16A16_SFLOAT, 9, true); bright = image2(g.w / 2, g.h / 2, VK_FORMAT_R16G16B16A16_SFLOAT, 8, true); for (int i = 0; i < LEVELS; i++) { polar[i] = image2(NA >> i, NB, VK_FORMAT_R32G32B32A32_SFLOAT); gone[i] = image2(NA >> i, NB, VK_FORMAT_R32G32_SFLOAT); } veil = image2(2048, 1152, VK_FORMAT_R16G16B16A16_SFLOAT, 8); params = buffer(1024 * 2, UPLOAD); move = buffer(2ull * STRIDE * corners); glow = buffer(12ull * corners); lamp = buffer(12 * (TILES + RING + WAYS)); mix = buffer(4 * TILES * WAYS); aa.init(g.w, g.h);
  const std::vector<std::string> sets[] = {{"plaster", "floor", "painted", "beam", "cream", "shelf", "", "", "", "", "walnut", "linen", "", "", ""},      // in the order of the materials in room.glsl; from the sixth on a SCAN thing's number is its place less five
    {"basket"}, {}}; const int first[] = {0, 15, 23};              // each at its own place, so that work on one doesn't move the others: the room, what stands in it (15), its stores (23)
  for (int j = 0; j < 3; j++) { int k = first[j]; for (const std::string& s : sets[j]) { if (!s.empty()) { tex[k * 2] = surface(s + "_a"); tex[k * 2 + 1] = surface(s + "_n"); } k++; } }
  int k = 0; for (const char* s : {"plaster", "tiles", "cobble", "stone", "cedar", "car", "aircon", "lamp"}) for (const char* e : {"_a", "_n"}) house[k++] = surface(std::string("house_") + s + e);
  pTake = comp("city/room_take.comp"); pLamp = comp("city/room_lamp.comp"); pGlow = comp("city/room_glow.comp"); pPolar = comp("city/room_polar.comp"); pHalve = comp("city/room_halve.comp"); pMain = comp("city/room.comp"); pEdge = comp("city/room_edge.comp"); pFront = comp("city/room_front.comp"); pFrontEdge = comp("city/room_front_edge.comp"); { GfxDesc q; q.vs = "city/room_dust.vert"; q.fs = "city/room_dust.frag"; q.color = {VK_FORMAT_R16G16B16A16_SFLOAT}; q.blend = 1; q.topo = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP; pDust = gfx(q); }
  Params p{}; Cam w = looking(TILT, TY); p.tlas = tl.as.idx; p.idx = idx.a; p.nrm = nrm.a; p.id = id.a; p.move = move.a; p.clear = clear; p.hole = HOLE; p.wf = roomDir(w.fwd()); p.wr = roomDir(w.right()); p.wu = roomDir(w.upv()); p.wty = TY; p.wtx = TY * g.w / g.h; memcpy(params.p, &p, sizeof p);
  { struct { u64 b; int dst, w, h; } q = {params.a, veil.u[0], veil.w, veil.hgt}; now([&](VkCommandBuffer c) { runPx(c, comp("city/room_veil.comp"), q, veil.w, veil.hgt); barrier(c); genMips(c, veil); }); }
  // the way of the light over the walls, worked out once per model and kept
  u64 key = 14695981039346656037ull; auto hash = [&](const void* p, size_t n) { for (size_t i = 0; i < n; i++) key = (key ^ ((const u8*)p)[i]) * 1099511628211ull; }; hash(m.p.data(), m.p.size() * 12); hash(m.id.data(), m.id.size() * 4); hash(&HOLE, 12); hash(&TILT, 4); hash(&TY, 4); hash(&WAYS, 4); const u32 baker = 4; hash(&baker, 4);      // baker: count up when room_bake.comp or what goes into it changes
  char name[64]; snprintf(name, sizeof name, "room/light_%016llx.bin", (unsigned long long)key); std::string cache = assetPath(name); std::vector<u8> d; std::vector<half> way; std::vector<float> basis;
  if (hook("REBAKE") || !readFile(cache, d) || d.size() != mix.size + move.size) {
    // light is looked up a little way in from the edge of a surface: right at it a corner may lie in the plane of the next thing, or a hair inside it, and be black
    std::vector<f3> in_ = m.p, sum(corners); std::vector<int> cnt(corners); std::vector<float> size(corners); for (size_t t = 0; t < m.idx.size(); t += 3) { const float a = len(cross(m.p[m.idx[t + 1]] - m.p[m.idx[t]], m.p[m.idx[t + 2]] - m.p[m.idx[t]])); const f3 c = (m.p[m.idx[t]] + m.p[m.idx[t + 1]] + m.p[m.idx[t + 2]]) * (1 / 3.f); for (int j = 0; j < 3; j++) { sum[m.idx[t + j]] = sum[m.idx[t + j]] + c; cnt[m.idx[t + j]]++; size[m.idx[t + j]] += a; } }
    for (u32 i = 0; i < corners; i++) if (cnt[i]) { const f3 d = sum[i] * (1.f / cnt[i]) - m.p[i]; const float l = len(d); if (l > 1e-5f) in_[i] = m.p[i] + d * std::min(.007f / l, .35f); } Buf from = buffer(in_);
    const int R = TILES + 4; Buf raw = buffer(2ull * R * corners); p.move = raw.a; memcpy(params.p, &p, sizeof p);
    for (u32 t = 0; t < TURNS; t++) for (u32 at = 0; at < corners; at += 32768) { struct { u64 b, pos; u32 n, first, turn, turns; } q = {params.a, from.a, corners, at, t, u32(TURNS)}; now([&](VkCommandBuffer c) { run(c, comp("city/room_bake.comp"), q, 1024); }); }
    std::vector<half> x(size_t(R) * corners); read(raw, x.data(), raw.size); free(raw); free(from); squeeze(x, size, corners, basis, way); d.resize(mix.size + move.size); memcpy(d.data(), basis.data(), mix.size); memcpy(&d[mix.size], way.data(), move.size);
    std::string part = cache + ".part" + std::to_string(getpid()); if (FILE* f = fopen(part.c_str(), "wb")) { fwrite(d.data(), 1, d.size(), f); fclose(f); std::filesystem::rename(part, cache); }
  }
  write(mix, d.data(), mix.size); write(move, &d[mix.size], move.size);
}

namespace {
Params common(const Room& r, const Frame& f, const RoomShot& s, float exposure, int noise) {
  Params p{}; const Cam &m = s.cam, e = r.eye(s), w = looking(TILT, TY); float wide = float(f.w) / f.h;
  p.pos = m.pos; p.fwd = m.fwd(); p.right = m.right(); p.up = m.upv(); p.ty = std::tan(m.fov * kPi / 360); p.tx = p.ty * wide; p.w = f.w; p.h = f.h; p.frame = int(f.t * 60); p.tlas = r.tl.as.idx; p.idx = r.idx.a; p.nrm = r.nrm.a; p.uv = r.uv.a; p.id = r.id.a; p.move = r.move.a; p.glow = r.glow.a; p.lamp = r.lamp.a; p.clear = r.clear;
  p.hole = HOLE; p.radius = RADIUS; p.pf = roomDir(e.fwd()); p.pr = roomDir(e.right()); p.pu = roomDir(e.upv()); p.pty = s.tall; p.ptx = s.tall * wide; p.wf = roomDir(w.fwd()); p.wr = roomDir(w.right()); p.wu = roomDir(w.upv()); p.wty = TY; p.wtx = TY * wide; p.pic = r.pic.s; p.bright = r.bright.s; p.noise = noise;
  for (int i = 0; i < SETS * 2; i++) p.tex[i] = r.tex[i].s; for (int i = 0; i < HOUSE * 2; i++) p.house[i] = r.house[i].s; std::copy(LANE, LANE + 4, p.lane); p.gain = s.gain; p.air = s.air; p.bounce = s.bounce; p.blaze = s.blaze; p.exposure = exposure; p.open = m.lens; p.focus = m.focus > 0 ? m.focus : len(m.at - m.pos);
  p.halo = s.halo; p.zoom = 1; p.place = HOME; p.ex = HX; p.ez = HZ; p.bulb = f3(1, .69f, .40f) * (s.bulb / exposure); return p;
}
}  // namespace

void Room::front(Frame& f, const RoomShot& s, float exposure, u64 city, int noise) {
  VkCommandBuffer c = f.c; Params p = common(*this, f, s, exposure, noise); memcpy((u8*)params.p + 1024 * f.slot, &p, sizeof p); VkImageCopy r{}; r.srcSubresource = r.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}; r.extent = {u32(f.w), u32(f.h), 1}; vkCmdCopyImage(c, f.hdr.h, VK_IMAGE_LAYOUT_GENERAL, pic.h, VK_IMAGE_LAYOUT_GENERAL, 1, &r); barrier(c);
  struct { u64 b; int hdr, depth, id; u64 list, city; int back; } q = {params.a + 1024 * u64(f.slot), f.hdr.u[0], f.depth.u[0], aa.id.u[0], aa.list.a, city, pic.s}; aa.begin(c); runPx(c, pFront, q, f.w, f.h); barrier(c); aa.find(c, f.hdr, exposure); aa.more(c, pFrontEdge, q); barrier(c); stamp(c, "house");
}

void Room::render(Frame& f, const RoomShot& s, const RoomShot& before, float exposure, u64 city, int span, int noise) {
  VkCommandBuffer c = f.c; Params p = common(*this, f, s, exposure, noise); const Cam &m = s.cam; if (m.pos.x > 0 && before.cam.pos.x > m.pos.x) p.zoom = m.pos.x / before.cam.pos.x;
  // Every ray of this camera lies in a plane through the camera and the hole. al: which plane, be: angle at the hole, from the camera on. The widest picture's border says which of both are needed
  p.a = m.pos - HOLE; p.base = len(p.a); p.a = p.a / p.base; f3 mid = -p.wf; p.q1 = mid - p.a * dot(mid, p.a); p.q1 = len(p.q1) > 1e-3f ? norm(p.q1) : norm(cross(p.a, p.wr)); p.q2 = cross(p.a, p.q1); p.al0 = p.be0 = 9; p.al1 = p.be1 = -9;
  for (int i = 0; i < 256; i++) { float t = (i % 64) / 32.f - 1; int k = i / 64; f2 q = k == 0 ? f2{t, -1} : k == 1 ? f2{1, t} : k == 2 ? f2{-t, 1} : f2{-1, -t}; f3 v = -norm(p.wf + p.wr * (q.x * p.wtx) + p.wu * (q.y * p.wty)); float x = dot(v, p.q1), y = dot(v, p.q2), al = std::atan2(y, x), be = std::atan2(std::hypot(x, y), dot(v, p.a)); p.al0 = std::min(p.al0, al); p.al1 = std::max(p.al1, al); p.be0 = std::min(p.be0, be); p.be1 = std::max(p.be1, be); }
  float z = -dot(p.a, p.wf); bool inside = z > 0 && std::abs(dot(p.a, p.wr)) < z * p.wtx && std::abs(dot(p.a, p.wu)) < z * p.wty; if (inside) { p.al0 = -kPi; p.al1 = kPi; p.be0 = 0; } else { float g = (p.al1 - p.al0) * .01f; p.al0 -= g; p.al1 += g; }
  for (int i = 0; i < LEVELS; i++) p.polar[i] = polar[i].s, p.gone[i] = gone[i].s; p.veil = veil.s; memcpy((u8*)params.p + 1024 * f.slot, &p, sizeof p); static_assert(sizeof p <= 1024); u64 b = params.a + 1024 * u64(f.slot); struct { u64 b, mix; int second; } k = {b, mix.a, 0};
  { struct { u64 b; int src, span, wall, air; float deep, white, knee, sheet; } q = {city, f.hdr.s, span, pic.u[0], bright.u[0], s.deep, .0018f, s.knee, s.sheet}; runPx(c, pTake, q, f.w, f.h); barrier(c); genMips(c, pic); genMips(c, bright); barrier(c); stamp(c, "room: picture"); }
  { struct { u64 b; u32 n; } q = {b, corners}; run(c, pLamp, k, 3); barrier(c); k.second = 1; run(c, pLamp, k, (WAYS + RING + 47) / 48); barrier(c); run(c, pGlow, q, 1024, corners / 65536 + 1); stamp(c, "room: light over the walls"); }
  { struct { u64 b; int dst, gone, na, nb; } q = {b, polar[0].u[0], gone[0].u[0], NA, NB}; run(c, pPolar, q, NA / 64); barrier(c); for (int i = 1; i < LEVELS; i++) { for (Img* m : {polar, gone}) { struct { int src, dst; } h = {m[i - 1].s, m[i].u[0]}; runPx(c, pHalve, h, NA >> i, NB); } barrier(c); } stamp(c, "room: light through the hole"); }
  struct { u64 b; int hdr, depth, id; u64 list, city; int back; } q = {b, f.hdr.u[0], f.depth.u[0], aa.id.u[0], aa.list.a, city, -1}; bool out = m.pos.x < 0; aa.begin(c); runPx(c, out ? pFront : pMain, q, f.w, f.h); barrier(c); stamp(c, "room"); aa.find(c, f.hdr, exposure); aa.more(c, out ? pFrontEdge : pEdge, q); barrier(c); stamp(c, "room: edges");
  f.cam = s.cam; f.cam0 = before.cam; if (std::abs(m.pos.x) < .4f) f.cam.lens = 0;      // close to the hole the shader itself does the lens
  f.after = [=, this, d0 = f.depth.s, c0 = before.cam, l = m.lens, focus = p.focus, gain = s.dust](const Img& to) { struct { u64 b; f3 pos0, fwd0, right0, up0; int depth; float lens, focus, gain; } q = {b, c0.pos, c0.fwd(), c0.right(), c0.upv(), d0, l, focus, gain * .15f}; beginRender(c, {{&to, false}}); bind(c, pDust); push(c, &q, sizeof q); vkCmdDraw(c, 4, 160000, 0, 0); endRender(c); barrier(c); };
}
}  // namespace city
