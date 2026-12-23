// Bars 21.8-30.5, SLOW MOTION 220 000 000 000 000 x: light is a wave. Its crests run through dark water, through two doors, through three panes of coloured glass; then time speeds up until the eye sees only their mean.
#pragma once
#include "hall.h"

struct Waves {
  void load(const Hall&);                                                            // its walls are made of the hall's stone
  // hall: the picture of 30.5 is in hdr already, the bands turn into it. dawn < 1: the last of the drop is there, and so far the crests have come out of its light; before: the exposure it was made for
  void render(Frame&, bool hall, float dawn = 1, float before = 1);
  gpu::Img air;                                                                      // as large as the picture: what shines in the water, which brings its own blur. The script borrows it at 18.0
private:
  gpu::Img table, bands; int skin = 0, relief = 0; gpu::Buf par; gpu::Pipe* dust = nullptr;             // table: the wave behind one opening, per wavelength (waves_table.comp); bands: what white light leaves on the last wall
};
