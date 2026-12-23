// A lightning channel as polylines with a hierarchy: the main channel from the ground up into the cloud, then its branches,
// each from its root outwards. The return stroke runs through all of them: s says when.
#pragma once
#include "sky.h"

namespace sky {
struct Node { f3 p; float s, w; };                  // s: climb in metres (the light of this place is 3 s metres late), w: brightness, main channel 1
struct Seg { f3 a, b; float sa, sb, wa, wb; };      // matches BoltSeg in shaders/sky/bolt.glsl
struct Channel {
  std::vector<std::vector<Node>> line; size_t airNodes = 0; float perArc = 1;      // airNodes: nodes of line[0] below the cloud base; perArc: climb per metre of arc
  f3 at(float s, float smooth = 0) const;
  std::vector<Seg> fine() const;                    // every kink
  std::vector<Seg> coarse(int nAir, int nCloud) const;      // straight pieces of the main channel that carry the light of all the rest: for lighting
};
Channel makeChannel(const Stroke&);
}  // namespace sky
