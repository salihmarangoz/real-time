// The city's static geometry: every assets/city/*.rtm, cut into tiles, one acceleration structure per tile.
// Metres, x east, y up (0 = the sea), z south; origin = the entrance of the Basilica Cistern.
#pragma once
#include "../core/world.h"
#include <map>

namespace city {
struct Tile { u64 idx, nrm, uv, id; };                         // addresses; matches Tile in shaders/city/scene.glsl
struct Lamp { f3 p, c; float i; };                               // place, colour, strength; negative: a lit facade, seen in the water only
struct Line { f3 a, b; float r; };                             // a hanger of a bridge
struct Wire { f3 a, b, up; float r; u32 kind; };              // thinner than a pixel: matches Wire in shaders/city/wires.vert
struct Tree { float x, y, z, h, r, yaw, kind, tint; };
struct Part { std::vector<f3> p; std::vector<u32> n, idx, id; std::vector<f2> uv; };      // the triangles of one tile, normals packed
struct View { f3 pos, fwd, right, up; float tx, ty, px; int shot; };      // what a camera sees; tx, ty: tangents to the picture's edges; px: pixels per radian; shot: in the order of the script
struct Model { std::map<u32, Part> part; std::vector<Tile> tile; struct { u64 blas = 0; u32 tile = 0; } tree[9]; std::vector<Tree> trees; gpu::Tlas tl; gpu::Buf tiles, idx, nrm, uv, id; std::vector<gpu::Accel> bl; std::vector<gpu::Inst> inst; std::vector<Lamp> facades; std::vector<Line> lines; std::vector<Wire> wires; std::vector<std::pair<u32, u32>> wiresOf; };     // facades: c is the normal; wiresOf: for every shot the first of its wires and how many
void build(Model&);
u32 packN(f3 n);
u32 tileOf(f3);                                                  // the key in Model::part
void plant(Model&, const std::vector<View>&);                    // the trees, each as detailed as the camera that comes nearest needs it, and all that people put on their houses (things.cpp)
void dress(Model&, const std::vector<View>&);
}  // namespace city
