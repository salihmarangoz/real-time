// The motes of one chunk: where each is on the picture, how much light passes it at this moment, and what of it reaches the lens. Lit ones go
// on the list. First a cheap look at all of them, as if there were no shadows; the few that pass fill the lanes again for the exact answer.
#define AIR
#include "motes.glsl"
layout(local_size_x = 64) in;
shared uint kept, list[CHUNK];
struct Place { vec3 x; float crowd, share; uint seed; };
// Places are evenly spread, whatever share of them is used: a lattice that never repeats, turned and shaken differently in every box
bool place(uint box, uint n, out Place p) {
  uvec3 h = pcg3(uvec3(box, 0u, 4711u)), j = pcg3(uvec3(box, n, 815u)); const bool block = (box & 64u) != 0u; p.seed = j.y; p.share = (float(n) + float(j.x >> 8) / 16777216.) / perBox(); if (p.share > 1) return false;
  vec3 q = fract(vec3(h >> 8) / 16777216. + float(n + 1) * vec3(.8191725134, .6710436067, .5497004779) + (vec3(j >> 8) / 16777216. - .5) * pow(float(n + 1), -1. / 3) * 1.2); q = mix(q, 1 - q, vec3(h & 1u)); q = (h.y & 2u) != 0u ? q.yzx : (h.y & 4u) != 0u ? q.zxy : q; if ((h.z & 2u) != 0u) q = q.yxz;
  vec4 at = drift(cornerOf(box >> 7) + (block ? vec3(0) : cellOf(box & 63u)) + q * (block ? BLOCK : CELL)); p.x = at.xyz; p.crowd = at.w;
#ifdef LASER
  if (p.x.y < 0 && P.pos.y < .01) return p.crowd > .01;
#endif
  return p.crowd > .01 && p.x.y > .003 && (P.open == 0 || p.x.y < CUT);
}
#ifdef DRIPS
vec3 fromDrip(int i, vec3 x, vec3 toEye, float delay, uint kind, out float r, out vec3 l) {      // unhindered
  const float w = .02 + .5 * P.motion; vec4 q = dripOf(i); l = x - q.xyz; r = length(l); float u = past(i, q, x, r, 0, delay), on = smoothstep(-w, w, u); u = max(u, 0.); if (on <= 0 || u > A.tail * DARK) return vec3(0); vec3 e = dripTint(u, q, i) * (on * first(i, q, x, r) * fade(u / (A.tail * KINDS[kind])) * fall(r)); l /= r; return e * phase(dot(l, toEye));
}
#endif
// Light that has just come to x, 'delay' metres ago, thrown towards the eye; kind: how fast this mote goes dark
vec3 lightOn(vec3 x, vec3 toEye, float delay, uint kind, uvec2 drips) {
  vec3 s = vec3(0);
#ifdef DRIPS
  for (int k = 0; k < 2; k++) for (uint m = drips[k]; m != 0u; m &= m - 1u) { int i = k * 32 + findLSB(m); float r; vec3 l, e = fromDrip(i, x, toEye, delay, kind, r, l); if (lum(e) > 1e-5 && dripClear(l, i) > r - .03) s += e; }
#else
  vec3 l = x - P.L; float r = length(l), f = r + delay, row = (float(kind) + .5) / 4; l /= r; vec3 e = tex2l(A.pulse, CLAMP, vec2(f / A.reach, row), 0).rgb * (fall(r) * phase(dot(l, toEye)));
  if (lum(e) > 1e-6 && texcl(P.shadow, NEAREST, l, 0).r > r - .03) s = e;
  if (P.L.y > .1) { l = x - vec3(P.L.x, -P.L.y, P.L.z); r = length(l); l /= r; float k = fresnel(max(l.y, 0.), IOR); if (k > .01) { e = tex2l(A.pulse, CLAMP, vec2((r + delay) / A.reach, row), 0).rgb * (k * fall(r) * phase(dot(l, toEye))); if (lum(e) > 1e-6 && texcl(P.shadowM, NEAREST, l, 0).r > r - .05) s += e; } }
#endif
  return s;
}
// the most light there can be if nothing stands in the way; slack: how well the detour is known
float brightest(vec3 x, vec3 toEye, float delay, float slack, uint kind, uvec2 drips) {
  float s = 0;
#ifdef DRIPS
  for (int k = 0; k < 2; k++) for (uint m = drips[k]; m != 0u; m &= m - 1u) { int i = k * 32 + findLSB(m); vec4 q = dripOf(i); vec3 l = x - q.xyz; float r = length(l), u = past(i, q, x, r, 0, delay); if (u > -.02 - .5 * P.motion - slack) { u = max(u - slack, 0.); s += lum(dripTint(u, q, i)) * first(i, q, x, r) * fade(u / (A.tail * KINDS[kind])) * fall(r) * (slack > 0 ? 1. : phase(dot(l, toEye) / r)); } }
#else
  for (int k = 0; k < 2; k++) {
    vec3 l = x - vec3(P.L.x, k == 0 ? P.L.y : -P.L.y, P.L.z); if (k == 1 && P.L.y < .1) break; float r = length(l), f = r + delay, j = ceil(log2(max(2 * slack / A.reach * float(textureSize(T2[A.crest], 0).x), 1.)));
    s += max(tex2l(A.crest, NEAREST, vec2((f - slack) / A.reach, .5), j).r, tex2l(A.crest, NEAREST, vec2((f + slack) / A.reach, .5), j).r) * (k == 0 ? 4. : fresnel(max(l.y / r, 0.), IOR)) * fall(r) * (slack > 0 ? 1. : phase(dot(l, toEye) / r)); }
#endif
  return s;
}
// What this mote is worth among those that are drawn here, 0: it is not one of them. Of a crowd that stands so near that its motes are wide discs only some are drawn, or it would be a cloud of milk
float worthOf(Place p, uint box, float total, bool image, float one, float lens) {
  const bool block = (box & 64u) != 0u; float most = shareAt(total, image), far = coarse(most), s = shareIn(most, one, image) * (block ? 1 / FEW : 1.), drawn = s * (1 - .8 * p.crowd * smoothstep(8., 24., lens / UNIT)); far = block ? far : 1 - far; if (far <= 0 || p.share >= drawn) return 0.;
  return far * worth(p.share) * (s < 1 ? (1 - smoothstep(.6, 1., p.share / drawn)) * instead(s) : 1.) * (block ? 1 / FEW : 1.);
}
bool maybe(uint box, uint n, bool image, uvec2 drips) {
  Place p; if (!place(box, n, p)) return false; vec3 v = (image ? vec3(p.x.x, -p.x.y, p.x.z) : p.x) - P.pos; float z = dot(v, P.fwd), total = length(v), f = focal(), lens = circle(z, image), R = (sqrt(1.3 * sq(UNIT) + lens * lens) + 40 * UNIT) / f; if (z < .2 * A.near || lens / UNIT > A.most || abs(dot(v, P.right)) > z * (P.tx + R) || abs(dot(v, P.up)) > z * (P.ty + R)) return false;
  float d = image ? total * p.x.y / (p.x.y + P.pos.y) : 0., e = brightest(p.x, -v / total, d, image ? .1 + .05 * d : 0., p.seed & 3u, drips) * (image ? 1.5 * fresnel((p.x.y + P.pos.y) / total, IOR) : 1.);
  return worthOf(p, box, total, image, oneOf(e * p.crowd, z, lens) * 1.9, lens) > 0;
}
bool mote(uint box, uint n, bool image, uvec2 drips, out Mote m) {
  Place p; Spot s; if (!place(box, n, p) || !spot(p.x, image, s)) return false; vec3 e = lightOn(p.x, s.toEye, s.delay, p.seed & 3u, drips); float a = p.crowd * mist(p.x), w = worthOf(p, box, s.total, image, oneOf(lum(e) * s.all * a, s.z, s.lens) * s.slim, s.lens); if (w <= 0) return false;
  m = lit(s, e, a * w * rest * A.gain * P.fog / A.many, p.seed); return true;
}
void main() {
  P = A.b.p; pxAngle = 2 * P.ty / P.h; uint entry = gl_WorkGroupID.y * ROW + gl_WorkGroupID.x; if (entry >= min(A.chunks.count, A.capList)) return; uvec4 it = A.chunks.i[entry]; const uint box = it.x & 0x7fffffffu, first = it.y >> 11 & 4095u, many = it.y & 2047u; rest = float(it.y >> 23) / 60; const bool image = it.x >> 31 != 0u;
  if (gl_LocalInvocationIndex == 0u) kept = 0u; barrier();
  for (uint k = gl_LocalInvocationIndex; k < many; k += 64) if (maybe(box, first + k, image, it.zw)) list[atomicAdd(kept, 1u)] = first + k;
  barrier();
  for (uint k = 0; k < kept; k += 64) {
    uint i = k + gl_LocalInvocationIndex; Mote m; bool lit = i < kept && mote(box, list[i], image, it.zw, m);
    uint n = subgroupAdd(lit ? 1u : 0u), at = subgroupExclusiveAdd(lit ? 1u : 0u), base = 0u; if (n == 0u) continue; if (subgroupElect()) base = atomicAdd(A.motes.vertices, 3 * n) / 3; base = subgroupBroadcastFirst(base);          // one step of the counter for all threads together
    if (lit && base + at < A.cap) A.motes.m[base + at] = m;
  }
}
