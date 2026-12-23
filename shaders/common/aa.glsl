// Include last in a world's main shader. Before it, define
//   vec3 sampleAt(vec2 px, float rnd, out float depth, out uint id)     px: position in pixels; rnd: 0..1 for jittered steps; id: aaId(object 0..255, normal)
//   void aaSetup()   called first, for globals
//   AA_FRAME (int), AA_W, AA_H, AA_HDR, AA_DEPTH, AA_ID (storage image indices), AA_LIST (PU), AA_EXPOSURE
//   AA_COC(depth)    optional, for Frame::apart: radius of the lens's blur there in pixels, negative before the focus
// main.comp and main_edge.comp both include that shader (main.glsl); the second defines EDGE first. See src/core/aa.h.
float aaNoise(ivec2 p, int n) { return fract(52.9829189 * fract(dot(vec2(p) + 5.588238 * float(n & 63), vec2(.06711056, .00583715)))); }     // interleaved gradient noise
#ifndef AA_MORE
#define AA_MORE 7
#endif
#ifndef AA_BUDGET
#define AA_BUDGET 1.                 // extra rays per pixel of the picture, on average: with very many edges each gets fewer (3 at least)
#endif
#ifdef EDGE
layout(local_size_x = 64) in;
const vec2 AA_OFF[8] = vec2[8](vec2(-.3125, .3125), vec2(.3125, .0625), vec2(-.1875, -.3125), vec2(.1875, .4375), vec2(.4375, -.4375), vec2(-.4375, -.0625), vec2(.0625, -.1875), vec2(-.0625, .1875));      // any first few of them are well spread
int aaMore() { return clamp(int(AA_BUDGET * float(AA_W) * float(AA_H) / float(max(AA_LIST.v[3], 1u))), 3, AA_MORE); }
#ifdef AA_SPREAD
// Every ray in a thread of its own: the pass then lasts as long as the slowest ray, not as the slowest pixel with all its rays one after another. Needs Aa::spread() before
shared vec4 aaPart[64];
void main() {
  aaSetup(); int more = aaMore(), fit = 64 / more, l = int(gl_LocalInvocationIndex), slot = l / more, s = l % more; uint k = gl_WorkGroupID.x * fit + slot; bool on = slot < fit && k < AA_LIST.v[3]; aaPart[l] = vec4(0); ivec2 px = ivec2(0);
  if (on) { uint q = AA_LIST.v[4 + k]; px = ivec2(q & 65535u, q >> 16); float z; uint id; vec3 c = sampleAt(vec2(px) + .5 + AA_OFF[s], fract(aaNoise(px, AA_FRAME) + float(s + 1) * .618034), z, id); if (!any(isnan(c)) && !any(isinf(c))) aaPart[l] = vec4(c, 1) / (1 + lum(c) * AA_EXPOSURE); }
  barrier(); if (!on || s != 0) return; vec3 c = imageLoad(I2[AA_HDR], px).rgb; vec4 sum = vec4(c, 1) / (1 + lum(c) * AA_EXPOSURE); for (int i = 0; i < more; i++) sum += aaPart[l + i];
#ifdef AA_SHOW
  if (AA_SHOW) sum = vec4(8, 0, 8, 1);
#endif
  imageStore(I2[AA_HDR], px, vec4(sum.rgb / sum.a, 1));
}
#else
void main() {
  aaSetup(); uint k = gl_GlobalInvocationID.x; if (k >= AA_LIST.v[3]) return; uint q = AA_LIST.v[4 + k]; ivec2 px = ivec2(q & 65535u, q >> 16); float r = aaNoise(px, AA_FRAME), z; uint id;
  vec3 c = imageLoad(I2[AA_HDR], px).rgb; float w = 1 / (1 + lum(c) * AA_EXPOSURE), ws = w, a = 1; vec3 sum = c * w;
#ifdef AA_COC
  vec4 ray[AA_MORE + 1]; float coc[AA_MORE + 1], deep[AA_MORE + 1]; int n = 1; ray[0] = vec4(sum, w); deep[0] = imageLoad(I2[AA_DEPTH], px).r; coc[0] = AA_COC(deep[0]);
#endif
  int more = aaMore();
  // Letting every thread take its next ray or pixel as soon as it is free sounds better and is 1.2 to 2 times slower (tried with the crown): in step, neighbours do the same kind of work at the same time
  for (int s = 0; s < more; s++) { c = sampleAt(vec2(px) + .5 + AA_OFF[s], fract(r + float(s + 1) * .618034), z, id); if (any(isnan(c)) || any(isinf(c))) continue; w = 1 / (1 + lum(c) * AA_EXPOSURE); sum += c * w; ws += w;
#ifdef AA_COC
    ray[n] = vec4(c * w, w); deep[n] = z; coc[n++] = AA_COC(z);
#endif
  }
#ifdef AA_COC
  // Something nearly sharp before something much more blurred: the colour is only that of the rays that met the first, alpha their share, and focus.comp fills the rest with the blurred background.
  // Mixed here, it would be the unblurred one, and the edge would show stairs.
  int f = -1; for (int i = 0; i < n; i++) if (coc[i] > -3 && (f < 0 || coc[i] < coc[f])) f = i;
  if (f >= 0 && abs(coc[f]) < 4.5) {
    vec4 s = vec4(0); float on = 0, back = 0; for (int i = 0; i < n; i++) if (coc[i] > abs(coc[f]) + 2) back++; else if (coc[i] > -3) { s += ray[i]; on++; }
    sum = s.rgb; ws = s.w; a = on / (on + back); imageStore(I2[AA_DEPTH], px, vec4(deep[f])); }
#endif
#ifdef AA_SHOW
  if (AA_SHOW) sum = vec3(8, 0, 8) * ws;                              // debugging: which pixels were refined
#endif
  imageStore(I2[AA_HDR], px, vec4(sum / ws, 1) * a);
}
#endif
#else
layout(local_size_x = 8, local_size_y = 8) in;
layout(set = 0, binding = 2, r32ui) uniform uimage2D AA_I2U[];
void main() {
  aaSetup(); ivec2 px = ivec2(gl_GlobalInvocationID.xy); if (px.x >= AA_W || px.y >= AA_H) return; float z; uint id; vec3 c = sampleAt(vec2(px) + .5, aaNoise(px, AA_FRAME), z, id); if (any(isnan(c)) || any(isinf(c))) c = vec3(0);
  imageStore(I2[AA_HDR], px, vec4(c, 1)); imageStore(I2[AA_DEPTH], px, vec4(z)); imageStore(AA_I2U[AA_ID], px, uvec4(id));
}
#endif
