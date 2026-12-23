// Medusa, bars 16-18: her head of stone, upside down in the water as the foot of a column (medusa.glsl).
#pragma once
#include "hall.h"

struct Medusa {
  Hall* hall = nullptr;
  // matches Head in medusa_head.glsl
  struct Ref { u64 v, i; f3 at; float water; f3 R[3]; WaveRef glow; int shore, mask; f2 shoreO; float shoreS; int tlas; f3 mR, mU, mF; float mTan; float gain, wet, bounce, ripple; f3 tear; float end, night, neck; };
  Ref r{}; gpu::Buf vb, ib, refs; gpu::Accel as; gpu::Tlas own; gpu::Inst inst; gpu::Img shore, mask; Wave glow; Groove flash, late;       // flash: what the source plays in the stone's shot; late: the same as marble gives it back
  f3 foot, side, front;                             // where her axis meets the water at the face; the viewer's right; out of the stone
  f3 seen(float right, float up, float out) const { return foot + side * right + f3(0, up, 0) + front * out; }     // metres, as one stands before her
  float reach(f3 p) const;                          // how far light has to go from the lamp
  f3 dropX, dropY, dropZ;                           // the axes of bars 18-22 (drop.h: light goes along x) at her eye, left for right as her picture is
  Cam atTear(Cam) const;                            // where a camera of those bars, in millimetres from the drop's middle, stands here
  // Bars 16-18. Time slows down on the way to the tear: how many metres the light has gone since bar 16 (way), and since it left the lamp (needle). At 17.83 the light that the lamp sends last reaches the tear
  static double way(double t); double needle(double t) const;
  void load(Hall&);
  void stone(Frame&, const View&);                   // a picture of her instead of Hall::draw
private:
  void bake(u64 mesh); void emission();
};
