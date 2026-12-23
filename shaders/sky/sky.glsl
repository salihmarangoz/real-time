// The storm's sky for shaders. Include after bindless.glsl and light.glsl; optionally define SKY_BLOCKED(o, d, t) first, the
// world's own shadow ray (true: something solid between o and o + d t). Then in main():  skySetup(buf)  with sky.params(slot).
//
//   skyMiss(o, d, uv, px, rnd)            a camera ray that hits nothing: air, clouds, the channel. uv: 0..1 on the screen, px: angle of a pixel
//   skyOver(c, o, d, t, uv, px, rnd)      surface colour c at distance t of a camera ray, seen through air, channel and cloud
//                                         both leave in skyDist how far away it is: write skyDist / length(ray) as depth, for motion blur
//   boltLight(p, n, ng, delay)            irradiance from the lit channels on a surface, with shadows
//   boltShine(p, n, v, alpha, delay)      the channels in a rough mirror (water, wet asphalt), without Fresnel
//   skyLight(p, n, delay)                 irradiance from the lit and the sodium-coloured cloud base
//   skyMirror(p, d, rough, delay)         the sky in a mirror: cloud base, late by its own path (add boltSee or boltShine for the channel)
//   boltSee(o, d, tmax, px, delay, late)  the channel itself along any ray
//   skyAir(o, d, tmax, rnd, L, T)         adds the air's light to L, multiplies T
//   skyView(uv, front), skyAirView(uv)    what skyMiss is made of: clouds alone, and the air before them (rgb light, a what remains)
//   clouds(o, d, tmax, rnd, px, L, T, front)    marches the cloud: dear; camera rays read skyView() instead
//   delay: metres the light has travelled between here and the camera's first surface (0 on that surface). rnd: 0..1, dither
#include "sky/bolt.glsl"
#include "sky/cloud.glsl"
#include "sky/transport.glsl"

// The pictures that Sky::view made for this frame's camera at half size, read smoothly. skyView: clouds alone, light and in a how
// much of what is behind remains; front: how far away. skyAirView: the same for the air before them, or before nothing
vec4 smooth_(int t, vec2 uv) {                               // cubic B-spline from four bilinear taps
  vec2 R = vec2(textureSize(T2[t], 0)), x = uv * R - .5, f = fract(x), i = x - f; vec2 w0 = (1 - f) * (1 - f) * (1 - f) / 6, w1 = (4 - 6 * f * f + 3 * f * f * f) / 6, w3 = f * f * f / 6, w2 = 1 - w0 - w1 - w3;
  vec2 a = w0 + w1, b = w2 + w3, p = (i - .5 + w1 / a) / R, q = (i + 1.5 + w3 / b) / R;
  return (tex2l(t, CLAMP, p, 0) * a.x + tex2l(t, CLAMP, vec2(q.x, p.y), 0) * b.x) * a.y + (tex2l(t, CLAMP, vec2(p.x, q.y), 0) * a.x + tex2l(t, CLAMP, q, 0) * b.x) * b.y;
}
vec4 skyView(vec2 uv, out float front) { front = tex2l(SKY.front, CLAMP, uv, 0).r; return smooth_(SKY.view, uv); }
vec4 skyAirView(vec2 uv) { return smooth_(SKY.airView, uv); }
float skyDist;                                               // after skyMiss or skyOver: distance of what is seen, a cloud or the channel (1e9: nothing). The post chain blurs motion by depth
vec3 skyMiss(vec3 o, vec3 d, vec2 uv, float px, float rnd) {
  float front; vec4 v = skyView(uv, front), a = skyAirView(uv); boltNear = 1e9;
  if (SKY.thread >= 0) { boltVeil = max(smooth_(SKY.thread, uv), 0.); vec3 b = boltSee(o, d, 40000., px * UNIT, 0, false); skyDist = front; return v.rgb + b; }
  vec3 b = boltSee(o, d, min(front + 30, 40000.), px * UNIT, 0, false); skyDist = boltNear < 150 ? boltAway : front; return a.rgb + a.a * v.rgb + b;
}
vec3 skyOver(vec3 c, vec3 o, vec3 d, float t, vec2 uv, float px, float rnd) {
  vec3 B = vec3(0); float front = 1e9; vec4 v = vec4(0, 0, 0, 1); boltNear = 1e9;
  if (SKY.thread >= 0) { v = skyView(uv, front); boltVeil = max(smooth_(SKY.thread, uv), 0.); skyDist = v.a < .5 ? min(front, t) : t; return v.rgb + v.a * c + boltSee(o, d, t, px * UNIT, 0, false); }
  if (o.y > BASE - 100) { v = skyView(uv, front); if (v.a < .98) B = boltSee(o, d, min(front + 30, t), px * UNIT, 0, false); }      // a channel before the cloud is not dimmed by it
  if (v.a > .01) { vec3 A = vec3(0), T = vec3(1); skyAir(o, d, t, rnd, A, T); c = A + T * c + boltSee(o, d, t, px * UNIT, 0, false) - B; }
  skyDist = boltNear < 150 ? boltAway : t; if (v.a < .5) skyDist = min(skyDist, front); return v.rgb + B + v.a * c;
}
// an impulse response (base.comp) at uv, for light that takes 'late' metres more to where it's needed
vec3 echoOf(int i, int r, float at, vec2 uv, float late) {
  float v = ((at + late) * float(ECHO_ROWS - 1) / ECHO_MAX + .5) / float(ECHO_ROWS); vec3 s = vec3(0); if (v >= 1) return s;
  for (int l = 0; l < 4; l++) { vec4 h = tex3l(r, CLAMP, vec3(uv, (float(l) + .5) / 4), 0); for (int k = 0; k < 3; k++) s[k] += dot(h, tex2l(SKY.s[i].echo, CLAMP, vec2((float(l * 3 + k) + .5) / 12., v), 0)); } return s;
}
vec3 skyMirror(vec3 p, vec3 d, float rough, float delay) {
  if (d.y < 1e-3) return vec3(0); float t = (BASE - p.y) / d.y, late = t + delay; if (t > 40000 || t < 0) return vec3(0); vec3 q = p + d * t, L = vec3(0);
  for (int i = 0; i < SKY.live; i++) { vec2 uv = (q.xz - SKY.s[i].lo.xz) / (SKY.s[i].cell * vec2(SKY.s[i].n.xz)), e = min(uv, 1 - uv); float in_ = smoothstep(0., .08, min(e.x, e.y));
    if (in_ > 0) L += in_ * echoOf(i, SKY.s[i].base, tex2l(SKY.s[i].baseAt, CLAMP, uv, 0).x, uv, late); if (in_ < 1 && SKY.s[i].air != 0) L += (1 - in_) * 2.4 * boltLight1(i, q, vec3(0, -1, 0), 0, late); }
  float lobe = stormDist(vec3(q.x, BASE - 45, q.z)); return (L * SKY.cloudGain / (4 * PI) * exp(-clamp(lobe - 45, -50., 90.) / 90) + baseGlow(q, late)) * exp(-t * airMean());
}
vec3 skyLight(vec3 p, vec3 n, float delay) {
  vec3 E = vec3(0); for (int i = 0; i < SKY.live; i++) { vec2 w = SKY.s[i].cell * vec2(SKY.s[i].n.xz), uv = (p.xz - SKY.s[i].lo.xz - .5 * w) / (GROUND_WIDE * w) + .5, e = max(abs(uv - .5) - .5, 0.); vec3 at = tex2l(SKY.s[i].groundAt, CLAMP, uv, 0).xyz; if (at.x > 9e5) continue;
    E += echoOf(i, SKY.s[i].ground, at.x, uv, delay + length(e * GROUND_WIDE * w)) * (max(.5 + .5 * n.y + .5 * dot(n.xz, at.yz), 0.) * exp(-12 * length(e))); }
  return E * SKY.cloudGain + PI * (.5 + .5 * n.y) * baseGlow(p, BASE + delay);
}
