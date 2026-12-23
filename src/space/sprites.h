// Sprites: discharges between 40 and 90 km above a storm, as trees of streamers. Every node knows how far the discharge has
// run when it gets there, so a sprite can be shown at any moment of its growth.
#pragma once
#include "../core/math.h"
#include <vector>

struct SpriteNode { f3 p; float w, I, s, hue; uint32_t line; };      // place [km: east, north, height], radius [km], brightness, run [km], 0 red .. 1 blue, line number; matches space/streamer.vert
enum SpriteKind { CARROT, JELLY, COLUMN };
std::vector<SpriteNode> makeSprite(SpriteKind, uint32_t seed, float size = 1);
