#version 460
// A point that moves while the shutter is open: its picture, drawn out exactly along its way, so that the streaks of one frame after the other
// add up to one line. Sharp it is a small dome, 1 - (d / a)^2, as wide as a bell of radius r but with an end; out of focus a disc of nine blades with the rings that the waves of light make in it, and
// towards the corners the lens barrel cuts in. The mean over the disc is 1, whatever the streak.
#include "motes.glsl"
layout(location = 0) in vec2 q; layout(location = 1) flat in vec3 col; layout(location = 2) flat in vec4 spot; layout(location = 3) flat in vec4 way; layout(location = 4) flat in vec2 cat; layout(location = 5) flat in uint number; layout(location = 0) out vec4 o;
// Small discs are plain, a little brighter at the rim: rings in them would look like bubbles. Large ones shall: a lens that bends too much at its edge gathers the light at the rim of the disc,
// and there each colour ends a little farther out than the last. So they stand in the air like spheres of glass
vec3 disc(vec2 p, float r, float turn) {
  float l = length(p) / r, e = 1 / r, s = r / UNIT, edge = smoothstep(1 + e, 1 - e, l), plain = (.857 + .43 * sq(l * l)) * edge, barrel = smoothstep(1.12 + e * 2, 1.12 - e * 2, length(p + cat) / r); if (s < 9) return vec3(plain * barrel);
  float k = cos(PI / 9) / cos(mod(atan(p.y, p.x) + turn, TAU / 9) - PI / 9), n = clamp(min(s * s / 40, s * .3), 1., 32.); vec3 c = l * (1 + vec3(.05, .02, -.01) * min(40 / s, 1.)), c4 = c * c * c * c, ball = (.08 + .9 * c4 + 4.3 * c4 * c4 * c4) * smoothstep(vec3(1 + e), vec3(1 - e), c), rings = tex2l(A.disc, CLAMP, vec2(l / mix(1, k, .4) / 1.3, log2(n) / 5), 0).rgb; float big = smoothstep(9., 20., s);
  return mix(mix(vec3(plain), rings, .5 * smoothstep(9., 30., s)), ball * mix(vec3(1), rings, .25), big) * barrel;
}
void main() {
  float r = spot.x, m = way.z; vec3 v = vec3(0);
  if (spot.y < 1) { float a2 = 3 * r * r, k = 1 - q.y * q.y / a2; if (k > 0) { float h = sqrt(k * a2), x0 = max(q.x - .5 * m, -h), x1 = min(q.x + .5 * m, h); v += (1 - spot.y) * .66667 * (m < .1 ? max(k - q.x * q.x / a2, 0.) : x1 > x0 ? (k * (x1 - x0) - (x1 * x1 * x1 - x0 * x0 * x0) / (3 * a2)) / m : 0.); } }
  if (spot.y > 0) {
    float fast = smoothstep(.6, 1.4, m / r), turn = atan(way.y, way.x) + .21 + 10 * PI; vec3 d = vec3(0);
    if (m < .5) d = disc(q, r, turn); else if (fast < 1) for (int i = 0; i < 3; i++) d += disc(q - vec2(m * (float(i) - 1) / 3, 0), r, turn) / 3;
    if (fast > 0) { float h = sqrt(max(r * r - q.y * q.y, 0.)); d = mix(d, vec3(max(min(q.x + h, .5 * m) - max(q.x - h, -.5 * m), 0.) / m), fast); }          // what of the way crosses this pixel
    v += spot.y * d; }
  if (max(v.r, max(v.g, v.b)) < 1e-3) discard;
  if (spot.w > 0) {
    vec2 uv = gl_FragCoord.xy / vec2(A.b.p.w, A.b.p.h); vec4 g = textureGather(sampler2D(T2[A.depth], SMP[CLAMP]), uv), s = step(vec4(spot.z * .99), g);
    float down = -(A.b.p.fwd.y + A.b.p.right.y * (uv.x * 2 - 1) * A.b.p.tx - A.b.p.up.y * (uv.y * 2 - 1) * A.b.p.ty), w = down > 1e-4 ? A.b.p.pos.y / down : 1e9; vec4 water = step(vec4(w * .99), g);
    s = spot.w > 1.5 ? water * mix(vec4(1), s, step(vec4(w * 1.02 + .05), g)) : max(s, water);          // an image is seen only where there is water, and if the depth is that of something mirrored, before it; a mote is never cut off by the water: its light comes to the lens above it
    v *= dot(s, vec4(.25)); }
  // in whole steps of the scales (motes_sum.comp); chance rounds up or down, so the faintest add up to the right light too
  uvec2 p = uvec2(gl_FragCoord.xy); uint h = (number ^ p.x * 0x9E3779B1u ^ p.y * 0x85EBCA77u) * 0xC2B2AE3Du; h = (h ^ h >> 15) * 0x27D4EB2Fu; v *= col * A.b.p.exposure; o = floor(vec4(v / FINE, lum(v) / COARSE) * 65535 + float(h >> 8) / 16777216.) / 65535;
}
