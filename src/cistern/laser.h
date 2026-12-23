// Bars 44-48: laser pulses fly through the cistern, a red, a green and a blue one. Where they meet the water a part goes on above it and a part below; every hit is a ball of light.
#pragma once
#include "crown.h"
#include "motes.h"

struct Laser {
  static constexpr float LIFT = 3;                    // the water stands that much higher than in the rest of the film (the hall is lowered), so that one can look under it
  void load(Hall&, Crown&, Motes&);
  void render(Frame&);
  // matches laser.glsl
  struct Leg { f3 a; float at; f3 d; float len; f3 col; float n, power; };
  struct Lamp { f3 p; float at; f3 col; float crest, thin, hold, wide, after, soft; f2 fog; int cube; u64 echo; int from[2]; };
  struct Lantern { f3 p; float fire0; f3 col; float fire1; };
  struct Beams { float now, motion; int legs, lamps; float dust, glow, air, wet; f3 sink; float bounce, port; int split; float beam; int bounced[3], before[3], crown; u64 cv, ci; float glass; Leg leg[32]; Lamp lamp[32]; Lantern lantern[3]; float aura, lens; f4 star; float net; };
private:
  Hall* hall = nullptr; Crown* crown = nullptr; Motes* motes = nullptr; gpu::Tlas tl; gpu::Buf params, beams, rays; std::vector<Leg> legs; std::vector<Lamp> lamps; std::vector<gpu::Img> cubes; Lantern lanterns[3]; gpu::Accel iron[3], glass; std::vector<gpu::Buf> keep; gpu::Buf recs, echo; gpu::Img bounced[6];
  float cast(f3 o, f3 d);                             // how far a ray flies until it meets stone
  void leg(f3 a, f3 b, float at, f3 col, float power); void hit(f3 p, float at, f3 col, float power, bool white = false);
  void shot(const Lantern&, float at); void dive(int lamp, f3 p, double bar); void paths(); void echoes(); void bodies();
};
