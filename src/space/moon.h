// The ground near the Moon's south pole in the Earth's shadow. Metres; x and z along the ground, y up.
#pragma once
#include "../core/aa.h"
#include "../core/world.h"

struct MoonLook {                    // what a shot on the Moon decides
  Cam cam; float exposure = 1;
  float ring = 1, ringSee = 2e-3f;   // light of the ring of sunsets; and how much of its own brightness the film gets (it is ten million times brighter than the dust)
  f3 flash;                          // what the flash in the Earth's disc sends to the ground now (irradiance facing it, against the ring's 1)
  float point = 0;                   // the flash as the lens sees it
  std::vector<f4> far;               // other lightning on the night side: direction, strength
  float corona = 1, milky = 0, cities = 1; double t = 0;
  bool ridge = false;                // a long lens, that sees nothing nearer than 22 km: the mountains there in full, and only they
};
struct MoonSky {                     // the sky over the site, unit vectors in the frame above
  f3 earth, ex, ey;                  // the Earth's centre, and two axes across its disc (ey: its north)
  float radius = 0;                  // half its width, radians
  f3 sun, flash;                     // the Sun behind it; the storm over Istanbul
  f2 ecliptic;                       // direction of the ecliptic in ex, ey
  float icrs[9], ecef[9];            // columns: axes of the star catalogue, and of the Earth-fixed frame
};
struct Moon {
  void load(const MoonSky&, const gpu::Img& night, const gpu::Img& noise, const gpu::Img& milky);
  void render(Frame&, const MoonLook&, const MoonLook& open);       // open: the same shot when the shutter opened
  struct Impl; Impl* p = nullptr;
};
