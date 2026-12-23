// Cuts are hard. But where the new picture belongs to the old one and would come with a bang, the old one stays in the eye for a moment: it fades and blurs while the new light opens
// over it (shaders/post/afterimage.comp). A hit is still a hit: what is brighter in the new picture is there at once.
// A row for each of these places, in order. beats: how long until the old picture is gone. grow: how much larger it gets on its way out, by equal shares in equal times,
// round x, y (-1..1, right and up), where the old camera was going. round: how much sooner it is gone far away from x, y. both: the two pictures show the same things, and
// the one goes over into the other evenly, so that nothing gets brighter or darker
#pragma once
struct Cut { double bar; float beats, grow, x, y, round; bool both; };
inline constexpr Cut cuts[] = {
  // the cistern
  {32, 1.2f, .5f},
  {56, .8f, 0, 0, 0, 0, true}, {62, 1},
  // space: the white shrinks into the cloud that is lit there
  {88, .9f, .1f, .22f, -.34f, 7},
};
