#version 460
#include "scene.glsl"
#include "surface.glsl"
layout(push_constant, scalar) uniform PC { ParamBuf b; uvec2 wires; int span; } pc;
layout(location = 0) in vec3 at; layout(location = 1) in vec3 c; layout(location = 2) flat in vec4 size; layout(location = 3) flat in uint kind; layout(location = 0) out vec4 o;
void main() {
  float x = at.x + .5 * size.x, y = at.y + .5 * size.y, a = band(x, 0., size.x, size.z) * band(y, 0., size.y, size.w);
  if (kind > 1u) { float bars = every(x, .115, 0., kind == 4u ? .020 : .015, size.z), rails = max(max(band(y, size.y - .045, size.y, size.w), band(y, .06, .09, size.w)), max(band(x, 0., .035, size.z), band(x, size.x - .035, size.x, size.z))); if (kind == 4u) bars = max(bars, every(x, .23, .05, .13, size.z) * .55 * band(y, .30, .66, size.w)); a *= 1 - (1 - bars) * (1 - rails); }
  if (a < .004 || texelFetch(T2[pc.span], ivec2(gl_FragCoord.xy), 0).x < at.z - .2) discard; o = vec4(c * a, a);
}
