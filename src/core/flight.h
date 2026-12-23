// From one view of a shot into another one without a cut: the way into Medusa's tear, round the falling splash. Everywhere else the film cuts (cuts.h).
// Both views are taken at the moment that is drawn, so each keeps its own movement and nothing starts or stops with a jerk: at w = 0 it is a, at w = 1 it is b, exactly.
// Everything else that differs between the views (exposure, fog, gain of the lamp) should go along with the same w: blend(a, b, w) for things that are factors
#pragma once
#include "math.h"

inline float blend(float a, float b, float w) { return a > 0 && b > 0 ? std::exp(mix(std::log(a), std::log(b), w)) : mix(a, b, w); }
inline f3 turn(f3 a, f3 b, float w) { float c = std::min(1.f, std::max(-1.f, dot(a, b))), o = std::acos(c); if (o < 1e-3f) return norm(mix(a, b, w)); if (o > kPi - 1e-2f) { f3 s = norm(cross(a, std::abs(a.y) < .9f ? f3(0, 1, 0) : f3(1, 0, 0))); return w < .5f ? turn(a, s, w * 2) : turn(s, b, w * 2 - 1); } return (a * std::sin((1 - w) * o) + b * std::sin(w * o)) / std::sin(o); }

// Round the point o from the view a into the view b; the distance to o grows or shrinks by equal shares in equal times, as the eye takes it.
// away: how far it has come in that distance, round: in its way round o, w: in where it looks, and in everything else (each 0..1). bank: how far it leans into its turn, as a share of the turn
inline Cam swoop(const Cam& a, const Cam& b, f3 o, float away, float round, float w, float bank) {
  Cam c; const f3 p = a.pos - o, q = b.pos - o, da = a.fwd(), db = b.fwd(), s = cross(da, db);
  c.pos = o + turn(norm(p), norm(q), round) * blend(len(p), len(q), away); c.at = c.pos + turn(da, db, w) * blend(len(a.at - a.pos), len(b.at - b.pos), w); c.up = turn(a.upv(), b.upv(), w);
  c.roll(-bank * 16 * w * w * (1 - w) * (1 - w) * float(180 / kPi) * std::asin(std::min(1.f, len(s))) * (dot(s, c.upv()) > 0 ? 1.f : -1.f));
  c.fov = 2 * 180 / kPi * std::atan(blend(std::tan(a.fov * kPi / 360), std::tan(b.fov * kPi / 360), w)); c.focus = blend(a.focus > 0 ? a.focus : len(a.at - a.pos), b.focus > 0 ? b.focus : len(b.at - b.pos), w);
  c.lens = mix(a.lens, b.lens, w); c.mirror = w < .5f ? a.mirror : b.mirror; return c;
}
