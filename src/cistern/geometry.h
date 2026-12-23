// The Basilica Cistern as instanced modules: columns, arches (ribs), groin vault webs, walls, floor, the well.
// Origin: on the water surface, under the well, in the middle of the middle bay. y up, metres.
// 28 x 12 columns and brick groin vaults like the real one (138 x 65 m). The columns stand 4.93 m apart, which light crosses in one
// eighth note when slowed 13 000 000 times; seen from the middle of a bay the rows light up on the off 16ths, the end walls at 3.25 beats.
#pragma once
#include "../core/world.h"

namespace cis {
const float PITCH = 4.92832f, FLOOR = -.6f, SPRING = 8.f, HALF = 2.f, RIBW = PITCH / 2 - HALF, R0 = 2.f, R1 = 2.37f, WELLR = .62f, WELLTOP = 15.f;
const int NX = 28, NZ = 12;
enum Mat { BRICK = 0, WALLBRICK = 1, STONE = 2, FLOORMAT = 3 };

struct Vtx { f3 p; u32 n, t; f2 uv, lm; u32 mat; };            // n, t: smooth base normal and tangent, octahedral; lm: texel position in the module's light map
struct LmTexel { f3 p, n; u32 mat; };
struct Module {
  struct Lod { std::vector<Vtx> v; std::vector<u32> i; } lod[3];
  std::vector<LmTexel> lm; int lmW = 48, lmH = 0;              // light map texels, row by row; mat ~0u: unused
};
struct Inst { int module; float yaw; f3 pos; };                // yaw in quarter turns
struct Scene { std::vector<Module> mod; std::vector<Inst> inst; };
struct Heights { std::vector<u16> h[4]; float tile[4]; };      // 2048^2 height maps per material and their size in metres
const f3 TEARS{1.5f * PITCH, 0, .5f * PITCH};                   // the Column of Tears stands here
void build(Scene&, const Heights&);
u32 packNormal(f3 n);
}  // namespace cis
