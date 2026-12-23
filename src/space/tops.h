// The storm seen from above, bars 88-93: a soft sea of cloud that is marched as a volume, with lightning inside it.
// Places are kilometres on a flat map: x east, y north of the middle of the storm, z altitude. See shaders/space/tops.glsl.
#pragma once
#include "../core/gpu.h"
#include "../core/math.h"
#include <vector>

struct Flash { double t; float e, n, z, gain = 1, dir = 0, run = 5, over = 0, wide = 1; };      // lightning inside the cloud: when, where, how bright; its channel runs so many km that way (degrees from north); over: how bright its light runs over the tops around; wide: how many times faster than usual it gets through the ice
struct RedGlow { f2 at; double t; float gain, up, rise, fade, fall; };      // red light on the cloud from a ring or a sprite: over which place, since when, how high; comes up and fades over so many km of its way; fall: how fast it gets weaker to the side
struct TopsLook { f3 pos, fwd, right, up; float tx, ty; double t, scale, shutter; float sky, city; int cityTex; f2 mid; f4 region; std::vector<RedGlow> red; };      // cityTex: map of the city lights, its borders; mid: longitude and latitude of the middle of our map, radians
struct Tops {
  gpu::Img view;                                                            // the picture of the cloud: its light, and what it lets through
  void load(const std::vector<Flash>& flashes, int w, int h);
  void render(VkCommandBuffer, int slot, const TopsLook&);
private:
  struct Box { f3 lo, size, lamp[3]; gpu::Img way; }; std::vector<Flash> flash; std::vector<Box> box; std::vector<gpu::Img> lit; gpu::Img grain, high, low, flow, fibre; gpu::Buf cells, buf;
};
