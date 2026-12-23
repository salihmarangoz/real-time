// A spacecraft of the countdown (assets/craft): its mesh, its materials, and the light that wanders about in it.
#pragma once
#include "../core/world.h"
#include <map>
#include <string>
#include <utility>
#include <vector>

struct Json {                          // just enough to read the spacecraft's files
  std::string s; double n = 0; bool set = false; std::vector<Json> a; std::vector<std::pair<std::string, Json>> o;
  static Json parse(const std::string& text);
  const Json& operator[](const char* key) const;
  const Json& operator[](size_t i) const;
  float num(float missing) const { return set ? float(n) : missing; }
  f3 vec(f3 missing) const { return a.size() == 3 ? f3(float(a[0].n), float(a[1].n), float(a[2].n)) : missing; }
};

struct Craft {
  enum Kind { FOIL, CELLS, MIRROR, METAL, PAINT, BLACK, GLASS, RETRO, MESH, ABLATIVE };
  enum Grain { NONE, TURNED, DISC, ALONG_U };                       // which way the grooves of a machined metal run
  struct Vtx { f3 p; u32 n; f2 uv; u32 bounce, rest; };            // bounce: light of the stroke that comes by way of the craft itself (for a stroke of 1), rest: what the sky sends; both irradiance, rgb9e5
  struct Mat {                         // matches Mat in shaders/space/witness.glsl
    f3 color; float rough, metal; int kind, grain; f3 axis; float crinkle, tilt, gap, aspect, corner, bus, busw; f3 gapColor; float stretch, scratches, wire, weave, ior, seed, haze, hazeA, through; int tints; f4 tint[8];      // tint: colour along uv.y, (metres, rgb); tints < 0: uv.x is soot; through: light that a thin sheet lets pass; haze, hazeA: share and width of a second, dull highlight: creases and scuffs too small to see
  };
  Json info; std::vector<Mat> mats; std::vector<bool> bent; Mesh mesh;                     // mesh.id: material's place in mats, for corner cubes with the cube and its part above the low byte; bent: wires, which refine() makes as round as their normals say
  gpu::Buf v, i, m, mat; gpu::Accel as; gpu::Tlas tl; u32 nv = 0, nt = 0; f3 lo, hi;

  bool describe(const std::string& name);                          // NAME.json -> info, mats
  bool read(const std::string& name);                              // NAME.rtm -> mesh
  void drop(const char* group);                                    // takes a group of parts away ("groups" in the file)
  void refine(f3 eye, f3 fwd, float cone, float angle, float least, size_t most);        // splits edges longer than angle (radians, seen from eye) and least (metres), out of sight (cone: cosine) only the very long ones: the light in it is kept per vertex
  std::vector<float> cubes(const Vtx*, const u32* idx, const u32* id, u32 nt) const;       // its corner cubes, read off the mesh: middle of the face, 0, axis, radius, direction of a back edge, 0
  std::vector<Vtx> vertices() const;
  void upload(const Vtx*, u32 nv, const u32* idx, const u32* id, u32 nt);      // and builds its acceleration structures
  Mat& of(u32 id) { return mats[place[id]]; }                      // by the id in the file
  void bend(u32 id) { bent.resize(mats.size()); bent[place[id]] = true; }
  f3 point(const char* name, f3 missing = {}) const { return info["points"][name].vec(missing); }
private:
  std::map<u32, u32> place; u32 base = ~0u;                         // the file's material ids -> mats; from base on: corner cubes
};
u32 rgb9e5(f3 c);
