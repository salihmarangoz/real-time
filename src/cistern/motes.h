// Light made of points. The hall's air is full of the finest dust, and where light on its way passes, every mote lights up. Nothing is
// stored: places and sizes come out of numbers. Every frame a few compute passes find the motes that are lit now and stand in the
// picture, straight or in the water, and draw them as what a lens makes of a point.
#pragma once
#include "hall.h"

struct Motes {
  void load(Hall&);
  void find(Frame&, const View&, const Params&, u64 params, const char* lamps);      // after Hall::draw, with the same parameters. lamps: "" the source, "_drips" (drips.glsl), "_laser" (Laser). The drawing hangs itself behind the focus (Frame::after)
private:
  struct Push { u64 b, motes, blocks, chunks; f3 pos0, fwd0, right0, up0; int depth, deep, deepW, open, drift, crowd, pulse, crest, disc; float lens, focus, many, gain, tail, see, grain, most, reach, near; u32 cap, capList; float web; int sum, picture; float blaze, rich; };          // matches PC in motes.glsl
  static const u32 CAP = 1 << 21, LIST = 1 << 18;                 // motes drawn at once; blocks, and chunks of up to 1024 motes, that are looked through
  static constexpr float REACH = 100;                          // how far from the lamp there is light, metres
  Hall* hall = nullptr; gpu::Buf motes, blocks, chunks, counter; gpu::Img drift, crowd, pulse, crest, disc, deep, deepW, open, sum; gpu::Pipe* draw = nullptr; float openY = -1;
  Push push(const Frame&, const View&, const Dust&, u64 params) const;
};
