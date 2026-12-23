// Bars 67-72: a house in Istanbul, in it a dark storeroom with a hole in its shutter, outside the storm. What the hole sees of the city
// falls, upside down, on the wall opposite, on a wardrobe and a curtain, and stands in the dusty air.
// The room's metres: x from the hole to the wall opposite, y up, z to the right when one faces that wall. The hole is at (0, 1.72, 0).
#pragma once
#include "../core/aa.h"
#include "geometry.h"

namespace city {
extern const f3 LANE[4];                                         // the street lamps before that house, in the room's metres
float lampsAt(f3);                                             // how much of the map's lamplight stays on the ground there: the slope below the house lies dark
bool onSite(f3);                                                // is this place on the ground where the house of bars 67-68 stands? Nothing of the map's own stays there
struct RoomShot {
  bool on = false, far = false; Cam cam; float bulb = 0;       // in the room's metres; far: from outside, the house in the picture of the city, else what the hole's own camera sees is made first; bulb: the lamp over the window
  float tilt = 18, tall = .70f;                                // the camera in the hole: how many degrees it looks up, half the height of its picture (tangent). Narrower: sharper on the wall
  float gain = 60, air = .03f, bounce = 1, blaze = 1, sheet = 20, knee = .004f, dust = 1, deep = 1.35f, halo = .03f;      // light on the wall against light in the hole's picture; scattering per metre; light from the walls, 1: as much as there is; the hole itself as seen from inside; the strokes' channels in the air, 1: as in the picture; knee: nothing in the picture on the wall gets brighter; dust: how much a mote shines; deep: contrast of the picture that comes in; halo: what the dust near the hole throws back on the shutter
};
struct Room {
  static const int SETS = 48, HOUSE = 8;                       // surfaces with textures, inside (room for so many) and outside
  gpu::Accel bl[3]; gpu::Tlas tl; gpu::Buf pos, idx, nrm, uv, id, params, move, glow, lamp, mix, kinds; gpu::Img pic, bright, polar[6], gone[6], veil, tex[SETS * 2], house[HOUSE * 2]; u32 corners = 0, clear = 0; Aa aa; gpu::Pipe *pTake, *pLamp, *pGlow, *pPolar, *pHalve, *pMain, *pEdge, *pFront, *pFrontEdge, *pDust;
  void load(Model&);                                           // puts the house into the city, too: for the water's mirror and the far view
  Cam eye(const RoomShot& = {}) const;                         // the camera in the hole, in the city's metres
  static Cam there(Cam);                                       // a camera given in the room's metres, in the city's: outside, where the house stands (HOME)
  void front(Frame&, const RoomShot&, float exposure, u64 city, int noise);      // the house from farther away, painted over f.hdr, which holds the city as RoomShot::cam sees it
  void render(Frame&, const RoomShot&, const RoomShot& before, float exposure, u64 city, int span, int noise);      // f.hdr holds the hole's picture; leaves the room there. city: the parameters it was made with; span: how far away its surfaces are
};
}  // namespace city
